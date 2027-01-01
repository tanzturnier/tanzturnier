// Updates im lokalen Netz: mehrere Rechner in einem Prozess, dazu ein kleiner
// Server als „Internet“, der seine Abrufe zählt. Darauf kommt es an: ein Paket,
// ein Abruf. Der Rundruf ist hier eine direkte Verbindung, nur ein Test nimmt UDP.
#include "update/updateholer.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <openssl/evp.h>

using namespace tz;
using Art = Updateauskunft::Art;

namespace {

const QByteArray kPrivat(32, 'k');
const QString kNeu = QStringLiteral("26.1226.900");

// „Internet“: liefert Dateien langsam genug, dass andere warten müssen.
class Server : public QTcpServer {
public:
    QHash<QByteArray, QByteArray> dateien;
    QHash<QByteArray, int> abrufe;
    int verzoegerung = 0;

    Server()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] {
                const QByteArray pfad = s->readAll().split(' ').value(1);
                ++abrufe[pfad];
                const bool da = dateien.contains(pfad);
                const QByteArray b = dateien.value(pfad);
                s->write((da ? "HTTP/1.1 200 OK" : "HTTP/1.1 404 Not Found") + QByteArray("\r\nConnection: close\r\nContent-Length: ")
                         + QByteArray::number(b.size()) + "\r\n\r\n" + b.left(b.size() / 2));
                QTimer::singleShot(pfad.endsWith(".json") ? 0 : verzoegerung, s, [s, b] {
                    s->write(b.mid(b.size() / 2));
                    s->disconnectFromHost();
                });
            });
        });
    }
};

} // namespace

class TstUpdatespiegel : public QObject {
    Q_OBJECT

    QByteArray m_offen;
    std::unique_ptr<QTemporaryDir> m_ordner;
    std::unique_ptr<Server> m_server;
    std::vector<std::unique_ptr<Updatespiegel>> m_rechner;

    Updateangebot biete(const QString &system, const QByteArray &inhalt, const QString &version = kNeu)
    {
        const QString datei = "paket-" + system + "-" + version + ".bin";
        const QByteArray h = unterschreibeVerzeichnis(
            QJsonDocument(QJsonObject{{"programm", "tanzturnier"}, {"system", system}, {"version", version}, {"datei", datei},
                                      {"groesse", inhalt.size()},
                                      {"sha256", QString::fromLatin1(QCryptographicHash::hash(inhalt, QCryptographicHash::Sha256).toHex())}})
                .toJson(), kPrivat);
        m_server->dateien.insert(QStringLiteral("/%1/aktuell.json").arg(system).toLatin1(), h);
        m_server->dateien.insert(QStringLiteral("/%1/%2.json").arg(system, version).toLatin1(), h);
        m_server->dateien.insert(QStringLiteral("/%1/%2").arg(system, datei).toLatin1(), inhalt);
        const Updateauskunft r = Updatedienst::lies(h, Updatedienst::verzeichnisUrl(system), system, "0", m_offen);
        Q_ASSERT(r.art == Art::Neu);
        return r.angebot;
    }
    int abrufe(const Updateangebot &a) const { return m_server->abrufe.value(a.url.path().toLatin1()); }

    Updatespiegel &rechner(const QString &name, quint16 udp = 0)
    {
        auto s = std::make_unique<Updatespiegel>(m_ordner->filePath(name));
        Updatespiegel::Zeiten z;
        z.takt = 50;
        z.meldung = 300;
        z.verschollen = 1500;
        z.neustart = 1500;
        z.stillstand = 1000;
        z.anmeldung = 100;
        s->setzeZeiten(z);
        s->setzeSchluessel(m_offen);
        if (!udp)
            for (const auto &r : m_rechner)
                if (r) {
                    connect(s.get(), &Updatespiegel::gesendet, r.get(), [r = r.get()](const QByteArray &d) { r->empfange(d, "127.0.0.1"); }, Qt::QueuedConnection);
                    connect(r.get(), &Updatespiegel::gesendet, s.get(), [s = s.get()](const QByteArray &d) { s->empfange(d, "127.0.0.1"); }, Qt::QueuedConnection);
                }
        s->starte(udp, 0);
        m_rechner.push_back(std::move(s));
        return *m_rechner.back();
    }
    // Legt das Paket in die Ablage, ohne den Server zu berühren.
    void gib(Updatespiegel &s, const Updateangebot &a)
    {
        QFile f(m_ordner->filePath("quelle"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(m_server->dateien.value(a.url.path().toLatin1()));
        f.close();
        QVERIFY(s.nimmAuf(a, f.fileName()));
        QVERIFY(QFile::remove(f.fileName()));
    }
    static QByteArray inhalt(const QString &pfad)
    {
        QFile f(pfad);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

private slots:
    void initTestCase()
    {
        EVP_PKEY *pk =
            EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, nullptr, reinterpret_cast<const unsigned char *>(kPrivat.constData()), 32);
        m_offen.resize(32);
        size_t n = 32;
        QVERIFY(EVP_PKEY_get_raw_public_key(pk, reinterpret_cast<unsigned char *>(m_offen.data()), &n) == 1);
        EVP_PKEY_free(pk);
        QCoreApplication::setApplicationVersion("26.1225.1827");
    }
    void init()
    {
        m_ordner = std::make_unique<QTemporaryDir>();
        m_server = std::make_unique<Server>();
        qputenv("TANZTURNIER_UPDATE_URL", QStringLiteral("http://127.0.0.1:%1").arg(m_server->serverPort()).toLatin1());
    }
    void cleanup() { m_rechner.clear(); }

    void meldung()
    {
        Spiegelmeldung m;
        m.rechner = "0f8fad5b-d9cb-469f-a165-70867728950e";
        m.port = 47802;
        m.frage = true;
        for (const QString &s : updateSysteme()) {
            m.pakete.insert(s, {"26.1226.1859", "26.1225.1859", "26.1224.1859"});
            m.laedt.insert(s, {"26.1226.1900", 100});
        }
        const QByteArray d = m.kodiere();
        QVERIFY2(d.size() <= 1200, qPrintable(QString::number(d.size()))); // der größte Fall passt in ein Paket
        const auto r = Spiegelmeldung::dekodiere(d);
        QVERIFY(r && r->frage && r->port == 47802 && r->pakete == m.pakete && r->laedt == m.laedt);

        const QJsonObject o = QJsonDocument::fromJson(d).object();
        const auto mit = [&](const char *feld, const QJsonValue &w) {
            QJsonObject x = o;
            x.insert(QLatin1String(feld), w);
            return Spiegelmeldung::dekodiere(QJsonDocument(x).toJson(QJsonDocument::Compact));
        };
        QVERIFY(!mit("programm", "anderes") && !mit("format", 2) && !mit("rechner", "") && !mit("port", 0) && !mit("port", 70000)
                && !mit("zustand", 9));
        QVERIFY(!Spiegelmeldung::dekodiere("kein JSON") && !Spiegelmeldung::dekodiere(QByteArray(5000, ' ')));
        QVERIFY(mit("pakete", QJsonObject{{"../x", "26.1.1"}, {"mac", "<b>"}})->pakete.isEmpty());
    }

    // Der Kernfall: einer hat es, die anderen fragen das Internet nicht.
    void vomNachbarn()
    {
        const Updateangebot a = biete("mac", QByteArray(3'000'000, 'm'));
        gib(rechner("a"), a);
        Updatespiegel &b = rechner("b");
        QTRY_COMPARE(b.quellen(a).size(), 1);
        Updateholer h(&b);
        QSignalSpy geladen(&h, &Updateholer::geladen), stand(&h, &Updateholer::fortschritt);
        h.hole(a);
        QTRY_COMPARE(geladen.count(), 1);
        QCOMPARE(inhalt(geladen[0][0].toString()), QByteArray(3'000'000, 'm'));
        QVERIFY(stand.last()[2].toBool());
        QCOMPARE(abrufe(a), 0);
        // Jetzt gibt auch b es weiter, und nach einem Neustart immer noch.
        QVERIFY(b.hat("mac", kNeu));
        QTRY_COMPARE(m_rechner[0]->quellen(a).size(), 2);
        h.brichAb();
        b.stoppe();
        QVERIFY(!b.hat("mac", kNeu));
        QVERIFY(b.starte(0, 0));
        QVERIFY(b.hat("mac", kNeu));
        QTRY_COMPARE(m_rechner[0]->quellen(a).size(), 2);
    }

    // Alle starten gleichzeitig, keiner hat das Paket: Trotzdem lädt nur einer.
    void alleZugleich()
    {
        const Updateangebot a = biete("windows-x64", QByteArray(500'000, 'w'));
        m_server->verzoegerung = 700;
        std::vector<std::unique_ptr<Updateholer>> holer;
        int geladen = 0, gewartet = 0;
        for (int i = 0; i < 6; ++i) {
            rechner(QString::number(i));
            holer.push_back(std::make_unique<Updateholer>(m_rechner.back().get()));
            connect(holer.back().get(), &Updateholer::geladen, this, [&] { ++geladen; });
            connect(holer.back().get(), &Updateholer::wartet, this, [&](int p) { gewartet = std::max(gewartet, p); });
        }
        QTest::qWait(20);
        for (auto &h : holer)
            h->hole(a);
        QTRY_COMPARE_WITH_TIMEOUT(geladen, 6, 15000);
        QCOMPARE(abrufe(a), 1);
        QVERIFY(gewartet >= 50 && gewartet < 100); // die Wartenden sahen den Stand
    }

    void nachbarFaelltAus()
    {
        const Updateangebot a = biete("mac", "hallo");
        m_server->verzoegerung = 60000; // hängt
        Updatespiegel &eins = rechner("a"), &zwei = rechner("b");
        Updateholer h1(&eins), h2(&zwei);
        QTest::qWait(20);
        h1.hole(a);
        QTRY_COMPARE(abrufe(a), 1);
        QSignalSpy wartet(&h2, &Updateholer::wartet), geladen(&h2, &Updateholer::geladen);
        m_server->verzoegerung = 0;
        h2.hole(a);
        QTRY_VERIFY(wartet.count() > 0);
        QCOMPARE(abrufe(a), 1);
        QTRY_COMPARE_WITH_TIMEOUT(geladen.count(), 1, 8000); // Stillstand: nicht ewig warten
        QCOMPARE(abrufe(a), 2);
    }

    // Wer sein Update hat, startet neu und ist kurz weg. Darauf lohnt es zu warten.
    void neustart()
    {
        const Updateangebot a = biete("mac", "hallo");
        gib(rechner("a"), a);
        Updatespiegel &b = rechner("b");
        QTRY_COMPARE(b.quellen(a).size(), 1);
        m_rechner[0]->meldeNeustart();
        QTRY_COMPARE(b.quellen(a).size(), 0);
        m_rechner[0].reset();
        Updateholer h(&b);
        QSignalSpy geladen(&h, &Updateholer::geladen), wartet(&h, &Updateholer::wartet);
        h.hole(a);
        QTRY_VERIFY(wartet.count() > 0);
        rechner("a"); // wieder da, neue Kennung, dieselbe Ablage
        QTRY_COMPARE(geladen.count(), 1);
        QCOMPARE(abrufe(a), 0);
    }

    void neustartOhneRueckkehr()
    {
        const Updateangebot a = biete("mac", "hallo");
        gib(rechner("a"), a);
        Updatespiegel &b = rechner("b");
        QTRY_COMPARE(b.quellen(a).size(), 1);
        m_rechner[0]->meldeNeustart();
        QTRY_COMPARE(b.quellen(a).size(), 0);
        m_rechner[0].reset();
        Updateholer h(&b);
        QSignalSpy geladen(&h, &Updateholer::geladen);
        h.hole(a);
        QTRY_COMPARE_WITH_TIMEOUT(geladen.count(), 1, 8000);
        QCOMPARE(abrufe(a), 1);
    }

    // Ein Nachbar liefert Falsches: verworfen, dann das Internet. Der Nachbar räumt auf.
    void beschaedigt()
    {
        const Updateangebot a = biete("mac", "hallo");
        Updatespiegel &s = rechner("a");
        gib(s, a);
        QFile f(m_ordner->filePath("a/mac/" + a.url.fileName()));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write("hallO") == 5);
        f.close();
        Updatespiegel &b = rechner("b");
        QTRY_COMPARE(b.quellen(a).size(), 1);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("beschädigt"));
        Updateholer h(&b);
        QSignalSpy geladen(&h, &Updateholer::geladen);
        h.hole(a);
        QTRY_COMPARE(geladen.count(), 1);
        QCOMPARE(inhalt(geladen[0][0].toString()), QByteArray("hallo"));
        QCOMPARE(abrufe(a), 1);
        QTRY_VERIFY(!s.hat("mac", kNeu));
    }

    void ohneTeilen()
    {
        const Updateangebot a = biete("mac", "hallo");
        Updatespiegel aus(m_ordner->filePath("aus"));
        Updateholer h(&aus);
        QSignalSpy geladen(&h, &Updateholer::geladen), stand(&h, &Updateholer::fortschritt);
        h.hole(a);
        QTRY_COMPARE(geladen.count(), 1);
        QVERIFY(!stand.last()[2].toBool());
        QVERIFY(!QDir(m_ordner->filePath("aus")).exists());
    }

    void ohneInternet()
    {
        const Updateangebot a = biete(updateSystem(), "hallo");
        if (!updateSysteme().contains(updateSystem()))
            QSKIP("Für dieses System gibt es keine Pakete");
        gib(rechner("a"), a);
        Updatespiegel &b = rechner("b");
        QTRY_COMPARE(b.quellen(a).size(), 1);
        m_server->close();
        Updateholer h(&b);
        QSignalSpy geprueft(&h, &Updateholer::geprueft), geladen(&h, &Updateholer::geladen);
        QVERIFY(h.frageNachbarn());
        QTRY_COMPARE(geprueft.count(), 1);
        const auto r = geprueft[0][0].value<Updateauskunft>();
        QCOMPARE(r.art, Art::Neu);
        QCOMPARE(r.angebot.url, a.url); // zeigt auf den Server, nicht auf den Nachbarn
        h.hole(r.angebot);
        QTRY_COMPARE(geladen.count(), 1);
        // Falsch unterschrieben: Mit dem Schlüssel des Programms gilt das Testverzeichnis nicht.
        b.setzeSchluessel(QByteArray(32, 'x'));
        h.brichAb();
        QVERIFY(h.frageNachbarn());
        QTRY_COMPARE(geprueft.count(), 2);
        QCOMPARE(geprueft[1][0].value<Updateauskunft>().art, Art::Fehler);
        // Niemand hat etwas Neueres.
        QVERIFY(b.verzeichnisse(updateSystem(), kNeu).isEmpty());
    }

    void ablage()
    {
        Updatespiegel &s = rechner("a");
        const Updateangebot alt = biete("mac", "alt", "26.1225.1900"), neu = biete("mac", "neues");
        gib(s, alt);
        gib(s, neu);
        const auto dateien = [&] { return QDir(m_ordner->filePath("a/mac")).entryList(QDir::Files); };
        QCOMPARE(dateien(), (QStringList{kNeu + ".json", neu.url.fileName()})); // die ältere braucht niemand
        gib(s, alt); // ausdrücklich geholt: Ein Hauptrechner gibt sie vor
        QVERIFY(s.hat("mac", "26.1225.1900") && s.hat("mac", kNeu));
        QCOMPARE(dateien().size(), 4);
        s.stoppe(); // nach einem Neustart mit anderer Version hat sie sich erledigt
        QVERIFY(s.starte(0, 0));
        QVERIFY(!s.hat("mac", "26.1225.1900") && s.hat("mac", kNeu));
        QCOMPARE(dateien().size(), 2);
        Updateangebot fremd = neu;
        fremd.system = "../x";
        QVERIFY(!s.nimmAuf(fremd, m_ordner->filePath("a/mac/" + neu.url.fileName())));
        // Unvollständiges Paket zählt nach dem Neustart nicht.
        s.stoppe();
        QVERIFY(QFile::resize(m_ordner->filePath("a/mac/" + neu.url.fileName()), 2));
        QVERIFY(s.starte(0, 0));
        QVERIFY(!s.hat("mac", kNeu));
    }

    // Die Version dieses Programms bleibt neben der neuesten in der Ablage und lässt sich
    // gezielt holen, auch von einem Rechner mit neuerem Programm (ADR-34).
    void bestimmteVersion()
    {
        const QString eigene = QCoreApplication::applicationVersion();
        const auto zurueck = qScopeGuard([eigene] { QCoreApplication::setApplicationVersion(eigene); });
        const Updateangebot alt = biete("mac", "alt", eigene), neu = biete("mac", "neues");
        Updatespiegel &haupt = rechner("haupt");
        gib(haupt, alt);
        gib(haupt, neu);
        QVERIFY(haupt.hat("mac", eigene) && haupt.hat("mac", kNeu));
        haupt.stoppe();
        QVERIFY(haupt.starte(0, 0));
        QVERIFY(haupt.hat("mac", eigene) && haupt.hat("mac", kNeu));

        QCoreApplication::setApplicationVersion(kNeu);
        Updatespiegel &b = rechner("b");
        QTRY_COMPARE(b.verzeichnisseFuer("mac", eigene).size(), 1);
        Updateholer h(&b);
        QSignalSpy geprueft(&h, &Updateholer::geprueft), geladen(&h, &Updateholer::geladen);
        h.frageVersion(eigene, "mac");
        QTRY_COMPARE(geprueft.count(), 1);
        auto r = geprueft[0][0].value<Updateauskunft>();
        QCOMPARE(r.art, Art::Neu);
        QCOMPARE(r.angebot.version, eigene);
        h.hole(r.angebot);
        QTRY_COMPARE(geladen.count(), 1);
        QCOMPARE(inhalt(geladen[0][0].toString()), QByteArray("alt"));
        QVERIFY(m_server->abrufe.isEmpty()); // nichts aus dem Internet
        QVERIFY(b.hat("mac", eigene)); // gibt sie auch weiter
        h.brichAb();

        // Kein Nachbar hat sie: vom Server, unter ihrer Nummer.
        m_rechner.clear();
        Updatespiegel &c = rechner("c");
        Updateholer i(&c);
        QSignalSpy vomServer(&i, &Updateholer::geprueft);
        i.frageVersion(eigene, "mac");
        QTRY_COMPARE(vomServer.count(), 1);
        QCOMPARE(vomServer[0][0].value<Updateauskunft>().angebot.version, eigene);
        // Vor ADR-34 hochgeladen: nur aktuell.json. Gilt, wenn es diese Version ist, sonst nicht.
        m_server->dateien.remove("/mac/" + kNeu.toLatin1() + ".json");
        i.frageVersion(kNeu, "mac");
        QTRY_COMPARE(vomServer.count(), 2);
        QCOMPARE(vomServer[1][0].value<Updateauskunft>().angebot.version, kNeu);
        i.frageVersion("26.1225.1", "mac");
        QTRY_COMPARE(vomServer.count(), 3);
        QCOMPARE(vomServer[2][0].value<Updateauskunft>().art, Art::KeinPaket);
        // Aus dem Netz kommt die Nummer ungeprüft: Sie darf keine andere Adresse ergeben.
        i.frageVersion("../mac/aktuell", "mac");
        QTRY_COMPARE(vomServer.count(), 4);
        QCOMPARE(vomServer[3][0].value<Updateauskunft>().art, Art::Fehler);
    }

    void vorgabe()
    {
        QVERIFY(!vorgabeErlaubt("26.1225.1827") && !vorgabeErlaubt("26.1226.1234") && !vorgabeErlaubt("") && !vorgabeErlaubt("neu"));
        QVERIFY(vorgabeErlaubt("26.1226.1235") && vorgabeErlaubt("27.101.900"));
    }

    // Nur was im Bestand steht, kein anderer Weg auf die Platte.
    void auslieferung_data()
    {
        QTest::addColumn<QByteArray>("anfrage");
        QTest::addColumn<QByteArray>("antwort");
        QTest::newRow("Paket") << QByteArray("GET /mac/paket-mac-26.1226.900.bin HTTP/1.1\r\n\r\n") << QByteArray("HTTP/1.1 200");
        QTest::newRow("Verzeichnis") << QByteArray("GET /mac/aktuell.json HTTP/1.1\r\n\r\n") << QByteArray("HTTP/1.1 200");
        QTest::newRow("anderes System") << QByteArray("GET /mac-intel/aktuell.json HTTP/1.1\r\n\r\n") << QByteArray("HTTP/1.1 404");
        QTest::newRow("Pfad nach oben") << QByteArray("GET /mac/../../geheim HTTP/1.1\r\n\r\n") << QByteArray("HTTP/1.1 404");
        QTest::newRow("Ordner") << QByteArray("GET / HTTP/1.1\r\n\r\n") << QByteArray("HTTP/1.1 404");
        QTest::newRow("andere Methode") << QByteArray("PUT /mac/aktuell.json HTTP/1.1\r\n\r\n") << QByteArray("HTTP/1.1 404");
        QTest::newRow("Unsinn") << QByteArray("\r\n\r\n") << QByteArray("HTTP/1.1 404");
        QTest::newRow("endloser Kopf") << QByteArray(100'000, 'x') << QByteArray();
    }
    void auslieferung()
    {
        QFETCH(QByteArray, anfrage);
        QFETCH(QByteArray, antwort);
        Updatespiegel &s = rechner("a");
        const Updateangebot a = biete("mac", "hallo");
        gib(s, a);
        QFile g(m_ordner->filePath("geheim"));
        QVERIFY(g.open(QIODevice::WriteOnly));
        QTcpSocket k;
        k.connectToHost("127.0.0.1", quint16(s.quellen(a).first().url.port()));
        QVERIFY(k.waitForConnected());
        k.write(anfrage);
        QTRY_COMPARE(k.state(), QAbstractSocket::UnconnectedState);
        const QByteArray r = k.readAll();
        QVERIFY2(antwort.isEmpty() ? r.isEmpty() : r.startsWith(antwort), r.constData());
    }

    // Zwei Rechner füllen ihren Vorrat für alle Systeme, das Internet sieht jedes Paket einmal.
    void vorrat()
    {
        QList<Updateangebot> alle;
        for (const char *s : {"mac", "windows-x64", "linux-deb"})
            alle.append(biete(s, QByteArray(100'000, s[0])));
        m_server->verzoegerung = 100;
        Updatespiegel &a = rechner("a"), &b = rechner("b");
        QTest::qWait(20);
        Updatevorrat va(&a), vb(&b);
        va.setzeSchluessel(m_offen);
        vb.setzeSchluessel(m_offen);
        QSignalSpy fa(&va, &Updatevorrat::fertig), fb(&vb, &Updatevorrat::fertig);
        va.starte();
        vb.starte();
        QTRY_VERIFY_WITH_TIMEOUT(fa.count() == 1 && fb.count() == 1, 15000);
        for (const Updateangebot &x : std::as_const(alle)) {
            QVERIFY(a.hat(x.system, kNeu) && b.hat(x.system, kNeu));
            QCOMPARE(abrufe(x), 1);
        }
        // Stand für die Anzeige: drei liegen bereit, für die übrigen Systeme gibt es nichts.
        using Z = Updatevorrat::Eintrag::Zustand;
        QCOMPARE(va.stand().size(), updateSysteme().size());
        for (const QString &x : updateSysteme())
            QCOMPARE(va.stand().value(x).zustand, x == "mac" || x == "windows-x64" || x == "linux-deb" ? Z::Da : Z::KeinPaket);
        QVERIFY(va.hatGeladen());
        QVERIFY(QDir(m_ordner->filePath("a")).entryList({"tanzturnier-update-*"}, QDir::Dirs).isEmpty());
        va.starte(); // nichts Neues: kein weiterer Abruf der Pakete
        QTRY_COMPARE(fa.count(), 2);
        QCOMPARE(abrufe(alle[0]), 1);
        QVERIFY(!va.hatGeladen());
    }

    // Rückmeldung aus der Praxis: Digis holen ihre App beim Turnierrechner. Sie liegt im Vorrat, ist aber nie neuer als das Programm.
    void digiApp()
    {
        const Updateangebot alt = biete("android", "alte App", "26.1225.900"), neu = biete("android", "neue App");
        Updatespiegel &a = rechner("a");
        Updatevorrat v(&a);
        v.setzeSchluessel(m_offen);
        QSignalSpy f(&v, &Updatevorrat::fertig);
        v.starte();
        QTRY_COMPARE_WITH_TIMEOUT(f.count(), 1, 8000);
        const auto d = a.datei("android", kNeu);
        QVERIFY(d);
        QCOMPARE(d->version, kNeu);
        QCOMPARE(d->sha256, neu.sha256);
        QCOMPARE(inhalt(d->pfad), QByteArray("neue App"));
        QVERIFY(!a.datei("android", "26.1226.859"));
        QVERIFY(!a.datei("mac", kNeu));
        gib(a, alt);
        QCOMPARE(a.datei("android", "26.1226.859")->version, alt.version);
        QCOMPARE(a.datei("android", kNeu)->version, kNeu);
    }

    // Was unterwegs ist und was fehlt, steht im Stand.
    void vorratStand()
    {
        biete("mac", QByteArray(400'000, 'm'));
        const Updateangebot w = biete("windows-x64", "win");
        m_server->dateien.remove(w.url.path().toLatin1());
        m_server->verzoegerung = 300;
        Updatespiegel &a = rechner("a");
        Updatevorrat v(&a);
        v.setzeSchluessel(m_offen);
        using Z = Updatevorrat::Eintrag::Zustand;
        int gesehen = -1;
        connect(&v, &Updatevorrat::geaendert, this, [&] {
            if (v.stand().value("mac").zustand == Z::Laedt && v.stand().value("mac").prozent < 100)
                gesehen = std::max(gesehen, v.stand().value("mac").prozent);
        });
        QSignalSpy f(&v, &Updatevorrat::fertig);
        v.starte();
        QTRY_COMPARE_WITH_TIMEOUT(f.count(), 1, 8000);
        QVERIFY(gesehen > 0);
        QCOMPARE(v.stand().value("mac").zustand, Z::Da);
        QCOMPARE(v.stand().value("windows-x64").zustand, Z::Fehlt);
        QVERIFY(!v.stand().value("windows-x64").grund.isEmpty());
        QCOMPARE(a.neueste("mac"), kNeu);
        v.brichAb();
        QVERIFY(v.stand().isEmpty());
    }

    void ueberUdp()
    {
        // Je Prozess ein anderer Port: Weder eine offene App noch ein zweiter Testlauf stört.
        const quint16 port = quint16(48000 + QCoreApplication::applicationPid() % 10000);
        const Updateangebot a = biete("mac", "hallo");
        gib(rechner("a", port), a);
        Updatespiegel &b = rechner("b", port);
        QVERIFY(b.aktiv());
        if (!QTest::qWaitFor([&] { return b.quellen(a).size() == 1; }, 4000))
            QSKIP("Weder Multicast noch Broadcast kam an (Umgebung lässt UDP nicht zu)");
        Updateholer h(&b);
        QSignalSpy geladen(&h, &Updateholer::geladen);
        h.hole(a);
        QTRY_COMPARE(geladen.count(), 1);
        QCOMPARE(abrufe(a), 0);
        m_rechner[0].reset(); // meldet sich ab
        QTRY_COMPARE(b.quellen(a).size(), 1); // nur noch die eigene Ablage
    }
};

QTEST_GUILESS_MAIN(TstUpdatespiegel)
#include "tst_updatespiegel.moc"
