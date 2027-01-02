// Integration des Mehrplatzbetriebs auf localhost: echte WebSocket-
// Verbindungen (Port 0 = vom System vergeben), Ankündigungen über das
// In-Speicher-Netz (UDP wird in tst_netzudp getrennt geprüft).
#include "netz/knoten.h"

#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <memory>
#include <vector>
#include <QWebSocket>

using namespace tz::netz;

namespace {
Zeiten kurz()
{
    Zeiten z;
    z.ankuendigungMs = 100;
    z.hauptrechnerVerlorenMs = 400;
    z.herzschlagMs = 50;
    z.gelbAbMs = 150;
    z.rotAbMs = 400;
    z.sperreHaengendAbMs = 300;
    z.wiederverbindenMs = 50;
    return z;
}

const Veranstaltungsangabe kA{QStringLiteral("uuid-A"), QStringLiteral("Ball"), QStringLiteral("2027-03-14")};
const Veranstaltungsangabe kB{QStringLiteral("uuid-B"), QStringLiteral("Ball"), QStringLiteral("2027-03-14")};
const QString kCodeA = QStringLiteral("ABC-DEF-GHJ-KMN");
const QString kCodeB = QStringLiteral("PQR-STU-VWX-YZ2");

struct Feld {
    Speichernetz netz;
    Systemuhr uhr;
    Zeiten z = kurz();
    std::vector<std::unique_ptr<Knoten>> knoten;

    Knoten *neu(const QString &name, Speichernetz *anderesNetz = nullptr)
    {
        Speicherkanal *k = (anderesNetz ? anderesNetz : &netz)->neuerKanal();
        auto kn = std::make_unique<Knoten>(name, name, k, uhr, z);
        k->setParent(kn.get());
        kn->setzeDienstAdresse(QHostAddress::LocalHost, 0);
        kn->setzeIdentitaet(*identitaetErzeugen(name));
        knoten.push_back(std::move(kn));
        return knoten.back().get();
    }
    ~Feld() { knoten.clear(); }
};

// Leitung, deren beide Richtungen sich anhalten und Stück für Stück freigeben lassen: ein sehr langsames WLAN ohne Warten.
class Drosselleitung : public QTcpServer {
public:
    struct Richtung {
        QTcpSocket *nach = nullptr;
        QByteArray wartet;
        bool offen = true;
        void weiter(qsizetype n)
        {
            if (nach && !wartet.isEmpty()) {
                nach->write(wartet.first(std::min(n, wartet.size())));
                wartet.remove(0, std::min(n, wartet.size()));
            }
        }
    };
    explicit Drosselleitung(quint16 ziel)
    {
        connect(this, &QTcpServer::newConnection, this, [this, ziel] {
            while (QTcpSocket *hier = nextPendingConnection()) {
                ++verbindungen;
                auto *dort = new QTcpSocket(this);
                dort->connectToHost(QHostAddress::LocalHost, ziel);
                verbinde(hier, dort, hin);
                verbinde(dort, hier, her);
            }
        });
        listen(QHostAddress::LocalHost);
    }
    int verbindungen = 0;
    Richtung hin, her; // zum Hauptrechner, zum Arbeitsplatz

private:
    void verbinde(QTcpSocket *von, QTcpSocket *nach, Richtung &r)
    {
        r.nach = nach;
        r.wartet.clear();
        connect(von, &QTcpSocket::readyRead, nach, [von, nach, &r] {
            const QByteArray d = von->readAll();
            if (r.nach != nach)
                return;
            r.wartet += d;
            if (r.offen)
                r.weiter(r.wartet.size());
        });
        connect(von, &QTcpSocket::disconnected, nach, [nach] { nach->disconnectFromHost(); });
    }
};

quint64 stand(const Knoten *k) { return k->protokoll()->position().nummer; }

// Ohne die Ampel: Die wird mit den kurzen Zeiten hier schon nach 150 ms ohne Antwort gelb.
bool haengtAn(const Knoten *w, const QString &hr)
{
    const auto h = w->automat()->gefolgterHauptrechner();
    return w->rolle() == Rolle::Arbeitsplatz && h && h->rechner == hr && w->verbindung() && w->verbindung()->angemeldet();
}
bool folgt(const Knoten *w, const QString &hr) { return haengtAn(w, hr) && w->ampel() == Ampelfarbe::Gruen; }
} // namespace

class TestNetzverbindung : public QObject {
    Q_OBJECT
private slots:
    // Diagnose für Läufe auf anderen Plattformen (Windows: Schannel): Backend
    // und Schlüsseltyp stehen im Protokoll; TLS-Fehler meldet verbindung.cpp
    // selbst als „Netz: …“-Warnung (je Text einmal).
    void initTestCase() { qInfo().noquote() << tlsUmgebung(); }
    void cleanup()
    {
        if (QTest::currentTestFailed())
            qWarning().noquote() << "Fehlgeschlagen mit" << tlsUmgebung()
                                 << "– Ursache siehe „Netz: … [TLS-Backend …]“-Zeilen oben";
    }

    void einHauptrechnerDreiArbeitsplaetze()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w1 = f.neu(QStringLiteral("W1"));
        Knoten *w2 = f.neu(QStringLiteral("W2"));
        Knoten *w3 = f.neu(QStringLiteral("W3"));
        for (Knoten *k : {m, w1, w2, w3})
            QCOMPARE(k->teilnehmen(kA, kCodeA), Knoten::Teilnahme::Ok);
        QCOMPARE(m->rolle(), Rolle::Getrennt);
        QCOMPARE(m->ernennen(), Rollenautomat::Ernennung::Ernannt);
        QCOMPARE(m->rolle(), Rolle::Hauptrechner);
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w1, QStringLiteral("M")) && folgt(w2, QStringLiteral("M"))
                                     && folgt(w3, QStringLiteral("M")), 5000);
        QCOMPARE(m->dienst()->arbeitsplaetze().size(), 3);

        // Änderung eines Arbeitsplatzes wird geordnet und an alle verteilt.
        w1->auftrag(QStringLiteral("starter:1"), "{\"name\":\"Paar 1\"}");
        QTRY_VERIFY_WITH_TIMEOUT(stand(m) == 1 && stand(w1) == 1 && stand(w2) == 1 && stand(w3) == 1, 3000);
        QCOMPARE(w3->protokoll()->aenderungen().at(0).urheber, QStringLiteral("W1"));
        QCOMPARE(w3->protokoll()->aenderungen().at(0).nutzlast, QByteArray("{\"name\":\"Paar 1\"}"));
        m->auftrag(QStringLiteral("veranstaltung"), "{}");
        QTRY_VERIFY_WITH_TIMEOUT(stand(w1) == 2 && stand(w2) == 2 && stand(w3) == 2, 3000);
        QCOMPARE(w2->protokoll()->aenderungen().at(1).urheber, QStringLiteral("M"));

        // Turnier exklusiv.
        QSignalSpy s1(w1, &Knoten::sperreBeantwortet);
        w1->sperreAnfordern(7);
        QTRY_COMPARE_WITH_TIMEOUT(s1.count(), 1, 3000);
        QVERIFY(s1.first().at(1).toBool());
        QSignalSpy s2(w2, &Knoten::sperreBeantwortet);
        w2->sperreAnfordern(7);
        QTRY_COMPARE_WITH_TIMEOUT(s2.count(), 1, 3000);
        QVERIFY(!s2.first().at(1).toBool());
        QCOMPARE(s2.first().at(2).toString(), QStringLiteral("W1"));
        QTRY_VERIFY_WITH_TIMEOUT(w3->sperren().size() == 1
                                     && w3->sperren().first().inhaber == QStringLiteral("W1"), 3000);
        QSignalSpy abgelehnt(w2, &Knoten::auftragAbgelehnt);
        w2->auftrag(QStringLiteral("turnier:7"), "{\"wertung\":1}");
        QTRY_COMPARE_WITH_TIMEOUT(abgelehnt.count(), 1, 3000);
        w1->auftrag(QStringLiteral("turnier:7"), "{\"wertung\":2}");
        QTRY_VERIFY_WITH_TIMEOUT(stand(w2) == 3 && stand(w3) == 3, 3000);
        // Check-in/Stammdaten sind nicht gesperrt.
        w2->auftrag(QStringLiteral("meldung:7/12"), "{\"anwesend\":true}");
        QTRY_VERIFY_WITH_TIMEOUT(stand(w1) == 4, 3000);

        // Abbruch und Nachholen ab letzter bekannter Nummer.
        w3->setzeNetzUnterbrochen(true);
        QCOMPARE(w3->ampel(), Ampelfarbe::Rot);
        for (int i = 0; i < 3; ++i)
            m->auftrag(QStringLiteral("veranstaltung"), QByteArray::number(i));
        QTRY_VERIFY_WITH_TIMEOUT(stand(w1) == 7, 3000);
        QCOMPARE(stand(w3), quint64(4));
        w3->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(stand(w3) == 7 && folgt(w3, QStringLiteral("M")), 5000);
        QVERIFY(w3->uebernahmeliste().isEmpty());

        // Turnierfenster zu: Sperre frei.
        w1->sperreFreigeben(7);
        QTRY_VERIFY_WITH_TIMEOUT(w2->sperren().isEmpty(), 3000);
    }

    // NP-8: Ein stromloser Arbeitsplatz zählte weiter mit, bis TCP ihn nach einer Minute abmeldete.
    void verstummterArbeitsplatzZaehltNicht()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        f.z.herzschlagMs = 600'000; // meldet sich an und schweigt dann, die Verbindung bleibt offen
        Knoten *w = f.neu(QStringLiteral("W"));
        for (Knoten *k : {m, w})
            QCOMPARE(k->teilnehmen(kA, kCodeA), Knoten::Teilnahme::Ok);
        QCOMPARE(m->ernennen(), Rollenautomat::Ernennung::Ernannt);
        QSignalSpy da(m->dienst(), &HauptrechnerDienst::arbeitsplatzVerbunden), weg(m->dienst(), &HauptrechnerDienst::arbeitsplatzGetrennt);
        QTRY_COMPARE_WITH_TIMEOUT(da.count(), 1, 5000);
        QCOMPARE(m->dienst()->arbeitsplaetze(), QStringList{QStringLiteral("W")});
        QTRY_COMPARE_WITH_TIMEOUT(weg.count(), 1, 3000);
        QVERIFY(m->dienst()->arbeitsplaetze().isEmpty());
        QVERIFY(w->verbindung()->angemeldet());
        // Er meldet sich wieder: Die Eingabe kommt an, und er zählt ohne neue Anmeldung.
        w->auftrag(QStringLiteral("starter:1"), "{}");
        QTRY_COMPARE_WITH_TIMEOUT(da.count(), 2, 3000);
        QCOMPARE(m->dienst()->arbeitsplaetze(), QStringList{QStringLiteral("W")});
        QCOMPARE(stand(m), quint64(1));
    }

    void protokolleDerAnderenRechner()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w1 = f.neu(QStringLiteral("W1"));
        Knoten *w2 = f.neu(QStringLiteral("W2"));
        for (Knoten *k : {m, w1, w2})
            QCOMPARE(k->teilnehmen(kA, kCodeA), Knoten::Teilnahme::Ok);
        QCOMPARE(m->ernennen(), Rollenautomat::Ernennung::Ernannt);
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w1, QStringLiteral("M")) && folgt(w2, QStringLiteral("M")), 5000);
        int gefragt = 0;
        w1->setzeDiagnosequelle([&] { ++gefragt; return QByteArray("von\0W1", 6); });
        m->setzeDiagnosequelle([] { return QByteArray("von M"); });
        QSignalSpy beiM(m, &Knoten::diagnoseEmpfangen), beiW1(w1, &Knoten::diagnoseEmpfangen);
        QCOMPARE(m->frageDiagnose(5), 2);
        QTRY_COMPARE_WITH_TIMEOUT(beiM.count(), 2, 3000);
        QList<QByteArray> daten;
        for (const auto &a : beiM) {
            QCOMPARE(a.at(0).toULongLong(), quint64(5));
            daten << a.at(2).toByteArray();
        }
        QVERIFY(daten.contains(QByteArray("von\0W1", 6)) && daten.contains(QByteArray())); // W2 hat nichts, antwortet aber
        QCOMPARE(w1->frageDiagnose(1), 1);
        QTRY_COMPARE_WITH_TIMEOUT(beiW1.count(), 1, 3000);
        QCOMPARE(beiW1.first().at(2).toByteArray(), QByteArray("von M"));
        m->frageDiagnose(6);
        QTRY_COMPARE_WITH_TIMEOUT(beiM.count(), 4, 3000);
        QCOMPARE(gefragt, 1); // gleich noch einmal: dieselbe Zusammenstellung
    }

    void weiterwertenOhneNetzUndAbgleich()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w1 = f.neu(QStringLiteral("W1"));
        Knoten *w2 = f.neu(QStringLiteral("W2"));
        for (Knoten *k : {m, w1, w2})
            k->teilnehmen(kA, kCodeA);
        m->ernennen();
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w1, QStringLiteral("M")) && folgt(w2, QStringLiteral("M")), 5000);
        QSignalSpy s1(w1, &Knoten::sperreBeantwortet);
        w1->sperreAnfordern(7);
        QTRY_COMPARE_WITH_TIMEOUT(s1.count(), 1, 3000);

        // Netz weg: W1 wertet weiter, Aufträge warten im Ausgang.
        w1->setzeNetzUnterbrochen(true);
        w1->auftrag(QStringLiteral("turnier:7"), "{\"kreuze\":1}");
        w1->auftrag(QStringLiteral("turnier:7"), "{\"kreuze\":2}");
        QCOMPARE(w1->verbindung()->ausgang().size(), 2);
        QTRY_VERIFY_WITH_TIMEOUT(m->sperren().size() == 1 && m->sperren().first().haengend, 3000);
        // Hängende Sperre bleibt belegt.
        QSignalSpy s2(w2, &Knoten::sperreBeantwortet);
        w2->sperreAnfordern(7);
        QTRY_COMPARE_WITH_TIMEOUT(s2.count(), 1, 3000);
        QVERIFY(!s2.first().at(1).toBool());
        // Netz zurück: Abgleich in Reihenfolge, Sperre wieder aktiv.
        w1->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(stand(m) == 2 && stand(w2) == 2 && w1->verbindung()
                                     && w1->verbindung()->ausgang().isEmpty(), 5000);
        QCOMPARE(m->protokoll()->aenderungen().at(1).nutzlast, QByteArray("{\"kreuze\":2}"));
        QTRY_VERIFY_WITH_TIMEOUT(!m->sperren().first().haengend, 3000);

        // Zweiter Fall: Turnierleitung löst die hängende Sperre von Hand,
        // ein anderer Rechner übernimmt. Die späten Aufträge werden abgelehnt
        // und aufgelistet, nicht still verworfen.
        w1->setzeNetzUnterbrochen(true);
        w1->auftrag(QStringLiteral("turnier:7"), "{\"kreuze\":3}");
        QCOMPARE(m->sperreVonHandLoesen(7), Sperrverwaltung::Loesung::NichtHaengend);
        QTRY_VERIFY_WITH_TIMEOUT(m->sperren().first().haengend, 3000);
        QCOMPARE(m->sperreVonHandLoesen(7), Sperrverwaltung::Loesung::Geloest);
        QSignalSpy s3(w2, &Knoten::sperreBeantwortet);
        w2->sperreAnfordern(7);
        QTRY_COMPARE_WITH_TIMEOUT(s3.count(), 1, 3000);
        QVERIFY(s3.first().at(1).toBool());
        w1->setzeNetzUnterbrochen(false);
        QTRY_COMPARE_WITH_TIMEOUT(w1->abgelehnt().size(), 1, 5000);
        QCOMPARE(w1->abgelehnt().first().first.nutzlast, QByteArray("{\"kreuze\":3}"));
        QCOMPARE(stand(m), quint64(2));
    }

    // Geistersperre (2026-12-21): Freigabe ohne Verbindung ging nicht hinaus;
    // nach dem Wiederverbinden gibt der Arbeitsplatz die Sperre selbst frei.
    void freigabeOhneVerbindungWirdNachgeholt()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w1 = f.neu(QStringLiteral("W1"));
        for (Knoten *k : {m, w1})
            k->teilnehmen(kA, kCodeA);
        m->ernennen();
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w1, QStringLiteral("M")), 5000);
        QSignalSpy s1(w1, &Knoten::sperreBeantwortet);
        w1->sperreAnfordern(QStringLiteral("flaechen"));
        QTRY_COMPARE_WITH_TIMEOUT(s1.count(), 1, 3000);
        QVERIFY(s1.first().at(1).toBool());
        w1->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(!w1->verbindung() || !w1->verbindung()->angemeldet(), 3000);
        w1->sperreFreigeben(QStringLiteral("flaechen")); // geht nicht hinaus
        QCOMPARE(m->sperren().size(), 1);
        w1->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w1, QStringLiteral("M")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(m->sperren().isEmpty(), 3000);
    }

    void hauptrechnerwechselVonHandUndRueckkehr()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w1 = f.neu(QStringLiteral("W1"));
        Knoten *w2 = f.neu(QStringLiteral("W2"));
        Knoten *w3 = f.neu(QStringLiteral("W3"));
        for (Knoten *k : {m, w1, w2, w3})
            k->teilnehmen(kA, kCodeA);
        m->ernennen();
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w1, QStringLiteral("M")) && folgt(w2, QStringLiteral("M"))
                                     && folgt(w3, QStringLiteral("M")), 5000);
        w2->sperreAnfordern(5);
        m->auftrag(QStringLiteral("veranstaltung"), "gemeinsam");
        QTRY_VERIFY_WITH_TIMEOUT(stand(w1) == 1 && stand(w2) == 1 && stand(w3) == 1
                                     && w1->sperren().size() == 1, 3000);

        // Hauptrechner fällt aus (Netzteilung: er selbst arbeitet weiter).
        m->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(w1->rolle() == Rolle::Getrennt && w2->rolle() == Rolle::Getrennt
                                     && w3->rolle() == Rolle::Getrennt, 3000);
        QCOMPARE(w1->ampel(), Ampelfarbe::Rot);
        QTest::qWait(500);
        for (Knoten *k : {w1, w2, w3})
            QVERIFY(!k->automat()->binHauptrechner()); // keine automatische Übernahme
        m->auftrag(QStringLiteral("veranstaltung"), "isoliert");
        QCOMPARE(stand(m), quint64(2));

        // Turnierleitung ernennt W1 von Hand; die anderen folgen von selbst.
        QCOMPARE(w1->ernennen(), Rollenautomat::Ernennung::Ernannt);
        QCOMPARE(w1->automat()->eigeneAmtszeit(), quint64(2));
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w2, QStringLiteral("W1")) && folgt(w3, QStringLiteral("W1")), 5000);
        QCOMPARE(w1->sperren().size(), 1); // Sperren aus der Kopie übernommen
        QCOMPARE(w1->sperren().first().inhaber, QStringLiteral("W2"));
        w3->auftrag(QStringLiteral("starter:9"), "nach Wechsel");
        QTRY_VERIFY_WITH_TIMEOUT(stand(w1) == 2 && stand(w2) == 2 && stand(w3) == 2, 3000);
        QCOMPARE(w2->protokoll()->aenderungen().at(1).amtszeit, quint64(2));

        // Alter Hauptrechner kommt zurück: abgelöst, nimmt nichts mehr an.
        m->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(m->rolle() == Rolle::Konflikt && m->automat()->abgeloest(), 3000);
        QCOMPARE(m->ampel(), Ampelfarbe::Rot);
        QTest::qWait(300);
        QVERIFY(haengtAn(w2, QStringLiteral("W1")));
        QVERIFY(haengtAn(w3, QStringLiteral("W1")));
        QCOMPARE(w1->rolle(), Rolle::Hauptrechner);
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w2, QStringLiteral("W1")) && folgt(w3, QStringLiteral("W1")), 3000);
        QSignalSpy abgelehnt(m, &Knoten::auftragAbgelehnt);
        m->auftrag(QStringLiteral("veranstaltung"), "im Konflikt");
        QCOMPARE(abgelehnt.count(), 1);

        // Auflösung von Hand: M tritt zurück, folgt W1, seine isolierte
        // Änderung landet in der Übernahmeliste.
        m->zuruecktreten();
        QTRY_VERIFY_WITH_TIMEOUT(folgt(m, QStringLiteral("W1")) && stand(m) == 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(m->uebernahmeliste().size(), 1, 3000);
        QCOMPARE(m->uebernahmeliste().first().nutzlast, QByteArray("isoliert"));
        QCOMPARE(m->protokoll()->aenderungen().at(1).nutzlast, QByteArray("nach Wechsel"));
    }

    void zweiVeranstaltungenImSelbenNetz()
    {
        Feld f;
        Knoten *mA = f.neu(QStringLiteral("MA"));
        Knoten *wA = f.neu(QStringLiteral("WA"));
        Knoten *mB = f.neu(QStringLiteral("MB"));
        Knoten *wB = f.neu(QStringLiteral("WB"));
        mA->teilnehmen(kA, kCodeA);
        wA->teilnehmen(kA, kCodeA);
        mB->teilnehmen(kB, kCodeB);
        wB->teilnehmen(kB, kCodeB);
        mA->ernennen();
        mB->ernennen();
        QTRY_VERIFY_WITH_TIMEOUT(folgt(wA, QStringLiteral("MA")) && folgt(wB, QStringLiteral("MB")), 5000);
        QCOMPARE(mA->rolle(), Rolle::Hauptrechner);
        QCOMPARE(mB->rolle(), Rolle::Hauptrechner);
        // Auswahlliste zeigt beide (gleicher Name, verschiedene Kennung).
        QTRY_COMPARE_WITH_TIMEOUT(wA->uebersicht().veranstaltungen().size(), 2, 3000);

        wA->auftrag(QStringLiteral("starter:1"), "A");
        QTRY_VERIFY_WITH_TIMEOUT(stand(mA) == 1, 3000);
        QSignalSpy sa(wA, &Knoten::sperreBeantwortet), sb(wB, &Knoten::sperreBeantwortet);
        wA->sperreAnfordern(7);
        wB->sperreAnfordern(7); // gleiche Turnier-ID, andere Veranstaltung
        QTRY_VERIFY_WITH_TIMEOUT(sa.count() == 1 && sb.count() == 1, 3000);
        QVERIFY(sa.first().at(1).toBool());
        QVERIFY(sb.first().at(1).toBool());
        QTest::qWait(300);
        QCOMPARE(stand(mB), quint64(0));
        QCOMPARE(stand(wB), quint64(0));
        QCOMPARE(mA->rolle(), Rolle::Hauptrechner);
        QCOMPARE(mB->rolle(), Rolle::Hauptrechner);
        QCOMPARE(mB->dienst()->arbeitsplaetze(), QStringList{QStringLiteral("WB")});

        // Arbeitsplatz von B mit Adresse des Hauptrechners von A: abgelehnt.
        Speichernetz leer;
        Knoten *irr = f.neu(QStringLiteral("IRR"), &leer);
        irr->teilnehmen(kB, kCodeB);
        irr->manuelleAdresse(QStringLiteral("127.0.0.1"), mA->dienst()->port());
        QTest::qWait(400);
        QVERIFY(!irr->verbindung()->angemeldet());
        QCOMPARE(mA->dienst()->arbeitsplaetze(), QStringList{QStringLiteral("WA")});
    }

    void gleicheKennungAufZweiHauptrechnernIstKonflikt()
    {
        Feld f;
        Knoten *m1 = f.neu(QStringLiteral("M1"));
        Knoten *m2 = f.neu(QStringLiteral("M2"));
        Knoten *w = f.neu(QStringLiteral("W"));
        for (Knoten *k : {m1, m2, w})
            k->teilnehmen(kA, kCodeA);
        // Kopie derselben Veranstaltungsdatei auf zwei Rechnern als Hauptrechner,
        // ernannt, während sie sich nicht sehen; danach im selben Netz.
        m2->setzeNetzUnterbrochen(true);
        m1->ernennen();
        m2->ernennen();
        // Beide ordnen isoliert je eine Änderung (gleiche Nummer und Amtszeit).
        m1->auftrag(QStringLiteral("veranstaltung"), "von M1");
        m2->auftrag(QStringLiteral("veranstaltung"), "von M2");
        QTRY_VERIFY_WITH_TIMEOUT(stand(w) == 1, 3000);
        m2->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(m1->rolle() == Rolle::Konflikt && m2->rolle() == Rolle::Konflikt
                                     && w->rolle() == Rolle::Konflikt, 3000);
        QCOMPARE(w->ampel(), Ampelfarbe::Rot);
        QSignalSpy ab(m1, &Knoten::auftragAbgelehnt);
        m1->auftrag(QStringLiteral("veranstaltung"), "x");
        QCOMPARE(ab.count(), 1);
        QCOMPARE(stand(m1), quint64(1));
        QTest::qWait(600); // Konflikt löst sich nicht von selbst
        QCOMPARE(m1->rolle(), Rolle::Konflikt);
        // Auflösung von Hand: M1 neu ernennen (zweite Bestätigung).
        QCOMPARE(m1->ernennen(true), Rollenautomat::Ernennung::Ernannt);
        QTRY_VERIFY_WITH_TIMEOUT(m1->rolle() == Rolle::Hauptrechner && m2->rolle() == Rolle::Konflikt
                                     && folgt(w, QStringLiteral("M1")), 5000);
        m2->zuruecktreten();
        QTRY_VERIFY_WITH_TIMEOUT(folgt(m2, QStringLiteral("M1")), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(m2->uebernahmeliste().size(), 1, 3000);
        QCOMPARE(m2->uebernahmeliste().first().nutzlast, QByteArray("von M2"));
        QCOMPARE(m2->protokoll()->position(), m1->protokoll()->position());
        QCOMPARE(m2->protokoll()->aenderungen().first().nutzlast, QByteArray("von M1"));
        // Sieht ein Rechner einen lebenden Hauptrechner, wird er ohne zweite
        // Bestätigung nicht ernannt.
        QCOMPARE(m2->ernennen(), Rollenautomat::Ernennung::AndererHauptrechnerAktiv);
        QCOMPARE(m2->rolle(), Rolle::Arbeitsplatz);
    }

    // R2-DS-2: Unangemeldete Verbindungen einer Adresse sind begrenzt, 30 Rechner dahinter gehen weiter.
    // R2-NP-03: Zwei Hauptrechner aus demselben Rechnerabbild verwarfen gegenseitig ihre Ankündigungen.
    void zweiHauptrechnerMitGleicherKennung()
    {
        Feld f;
        Knoten *a = f.neu(QStringLiteral("abbild"));
        Knoten *b = f.neu(QStringLiteral("abbild"));
        QSignalSpy beiA(a, &Knoten::gleicheKennung);
        QSignalSpy beiB(b, &Knoten::gleicheKennung);
        for (Knoten *k : {a, b}) {
            QCOMPARE(k->teilnehmen(kA, kCodeA), Knoten::Teilnahme::Ok);
            k->ernennen(true);
        }
        QTRY_VERIFY_WITH_TIMEOUT(!beiA.isEmpty() && !beiB.isEmpty(), 5000);
    }

    // R2-NP-03: Ein zweiter Programmlauf auf demselben Rechner darf die Kennung nicht wechseln lassen.
    void eigeneAdresseIstKeinAbbild()
    {
        QVERIFY(vomEigenenRechner(QStringLiteral("127.0.0.1")));
        QVERIFY(!vomEigenenRechner(QStringLiteral("192.0.2.1")));
    }

    void grenzeJeAdresse()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        m->teilnehmen(kA, kCodeA);
        m->ernennen();
        std::vector<std::unique_ptr<QWebSocket>> l;
        for (int i = 0; i < 60; ++i) {
            l.push_back(std::make_unique<QWebSocket>());
            QWebSocket *ws = l.back().get();
            QObject::connect(ws, &QWebSocket::sslErrors, ws, [ws] { ws->ignoreSslErrors(); });
            ws->open(QUrl(QStringLiteral("wss://127.0.0.1:%1/").arg(m->dienst()->port())));
            QTRY_VERIFY_WITH_TIMEOUT(ws->state() != QAbstractSocket::ConnectingState, 5000);
        }
        const auto offen = [&] {
            return std::ranges::count_if(l, [](const auto &w) { return w->state() == QAbstractSocket::ConnectedState; });
        };
        QTRY_VERIFY_WITH_TIMEOUT(std::ranges::none_of(l, [](const auto &w) { return w->state() == QAbstractSocket::ConnectingState; }), 15000);
        QTRY_COMPARE_WITH_TIMEOUT(offen(), 40, 4000);
        l.clear();
        QList<Knoten *> w;
        for (int i = 0; i < 30; ++i) {
            w << f.neu(QStringLiteral("W%1").arg(i));
            w.last()->teilnehmen(kA, kCodeA);
        }
        QTRY_COMPARE_WITH_TIMEOUT(m->dienst()->arbeitsplaetze().size(), 30, 60000);
    }

    void falscherKopplungscode()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w = f.neu(QStringLiteral("W"));
        m->teilnehmen(kA, kCodeA);
        w->teilnehmen(kA, QStringLiteral("XXX-XXX-XXX-XXX"));
        m->ernennen();
        QTest::qWait(600);
        QVERIFY(!w->verbindung()->angemeldet());
        QCOMPARE(w->ampel(), Ampelfarbe::Rot);
        QVERIFY(m->dienst()->arbeitsplaetze().isEmpty());
    }

    void nurEineVeranstaltungJeRechner()
    {
        Feld f;
        Knoten *k = f.neu(QStringLiteral("K"));
        QCOMPARE(k->teilnehmen(kA, kCodeA), Knoten::Teilnahme::Ok);
        QCOMPARE(k->teilnehmen(kB, kCodeB), Knoten::Teilnahme::SchonInVeranstaltung);
        QCOMPARE(k->teilnehmen(kA, kCodeA), Knoten::Teilnahme::SchonInVeranstaltung);
        QCOMPARE(k->veranstaltung().kennung, kA.kennung);
        k->verlassen();
        QVERIFY(!k->nimmtTeil());
        QCOMPARE(k->teilnehmen(kB, kCodeB), Knoten::Teilnahme::Ok);
        QCOMPARE(k->veranstaltung().kennung, kB.kennung);
        QCOMPARE(k->teilnehmen({QString(), QString(), QString()}, kCodeA),
                 Knoten::Teilnahme::SchonInVeranstaltung);
    }

    void verschluesseltUndAngeheftet()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w = f.neu(QStringLiteral("W"));
        m->teilnehmen(kA, kCodeA);
        w->teilnehmen(kA, kCodeA);
        QSignalSpy angeheftet(w, &Knoten::angehefteteGeaendert);
        m->ernennen();
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w, QStringLiteral("M")), 5000);
        const QString v = w->verbindung()->verschluesselung();
        qInfo("Verschlüsselung: %s", qPrintable(v));
        QVERIFY(!v.isEmpty());
        QVERIFY(v.contains(QStringLiteral("TLS")));
        QCOMPARE(w->angeheftete().value(QStringLiteral("M")), m->identitaet().fingerabdruck());
        QVERIFY(angeheftet.count() >= 1);
        QCOMPARE(m->dienst()->fingerabdruck().size(), 64);
    }

    void falscherFingerabdruckWirdAbgelehnt()
    {
        Feld f;
        Speichernetz anderes;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w = f.neu(QStringLiteral("W"), &anderes);
        m->teilnehmen(kA, kCodeA);
        w->teilnehmen(kA, kCodeA);
        m->ernennen();
        QSignalSpy abgelehnt(w, &Knoten::fingerabdruckAbgelehnt);
        const QString falsch(64, QLatin1Char('a'));
        w->manuelleAdresse(QStringLiteral("127.0.0.1"), m->dienst()->port(), falsch);
        QTRY_COMPARE_WITH_TIMEOUT(abgelehnt.count(), 1, 3000);
        QCOMPARE(abgelehnt.first().at(1).toString(), falsch);
        QCOMPARE(abgelehnt.first().at(2).toString(), m->identitaet().fingerabdruck());
        QTest::qWait(300);
        QVERIFY(!w->verbindung()->angemeldet());
        QCOMPARE(abgelehnt.count(), 1); // kein Dauerversuch
        QVERIFY(m->dienst()->arbeitsplaetze().isEmpty());
        // Richtiger Fingerabdruck (z. B. aus dem QR-Code): verbunden.
        w->manuelleAdresse(QStringLiteral("127.0.0.1"), m->dienst()->port(), m->identitaet().fingerabdruck());
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w, QStringLiteral("M")), 5000);
    }

    void zertifikatswechselWirdAbgelehntBisVergessen()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w = f.neu(QStringLiteral("W"));
        m->teilnehmen(kA, kCodeA);
        w->teilnehmen(kA, kCodeA);
        m->ernennen();
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w, QStringLiteral("M")), 5000);
        const QString alt = m->identitaet().fingerabdruck();
        // Hauptrechner bekommt ein neues Zertifikat (z. B. Neuinstallation).
        QSignalSpy abgelehnt(w, &Knoten::fingerabdruckAbgelehnt);
        m->setzeIdentitaet(*identitaetErzeugen(QStringLiteral("M")));
        QVERIFY(m->identitaet().fingerabdruck() != alt);
        m->setzeNetzUnterbrochen(true);
        m->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(abgelehnt.count() >= 1, 5000);
        QCOMPARE(abgelehnt.last().at(1).toString(), alt);
        QCOMPARE(abgelehnt.last().at(2).toString(), m->identitaet().fingerabdruck());
        QTest::qWait(300);
        QVERIFY(!w->verbindung()->angemeldet());
        QCOMPARE(w->ampel(), Ampelfarbe::Rot);
        // Turnierleitung bestätigt den neuen Fingerabdruck von Hand.
        w->fingerabdruckVergessen(QStringLiteral("M"));
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w, QStringLiteral("M")), 5000);
        QCOMPARE(w->angeheftete().value(QStringLiteral("M")), m->identitaet().fingerabdruck());
    }

    void ankuendigungOhneKopplungscodeZaehltNicht()
    {
        Feld f;
        Knoten *w = f.neu(QStringLiteral("W"));
        w->teilnehmen(kA, kCodeA);
        // Fälscher ohne Kopplungscode kündigt eine höhere Amtszeit an.
        Speicherkanal *faelscher = f.netz.neuerKanal(w);
        Ankuendigung a;
        a.veranstaltung = kA.kennung;
        a.rechner = QStringLiteral("FALSCH");
        a.amtszeit = 99;
        a.port = 1;
        a.signieren(kopplungsschluessel(QStringLiteral("RATEN"), kA.kennung));
        faelscher->senden(a);
        a.mac.clear();
        faelscher->senden(a);
        QCOMPARE(w->unechteAnkuendigungen(), 2);
        QCOMPARE(w->automat()->hoechsteAmtszeit(), quint64(0));
        QCOMPARE(w->rolle(), Rolle::Getrennt);
        QCOMPARE(w->uebersicht().veranstaltungen().size(), 1); // Auswahlliste zeigt sie
    }

    // Hauptrechner mit LAN und WLAN: Seine Ankündigungen kommen abwechselnd von zwei
    // Adressen. Die stehende Verbindung bleibt, statt bei jeder neu aufgebaut zu werden.
    void zweiAdressenTrennenDieVerbindungNicht()
    {
        Feld f;
        Speichernetz eigenes;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w = f.neu(QStringLiteral("W"), &eigenes); // hört M nur über die Weiterleitung
        auto *ohr = f.netz.neuerKanal(w);
        auto *kanal = w->findChild<Speicherkanal *>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(kanal && kanal != ohr);
        int gehoert = 0;
        connect(ohr, &AnkuendigungsKanal::empfangen, w, [&](const Ankuendigung &a, const QString &) {
            emit kanal->empfangen(a, ++gehoert % 2 ? QStringLiteral("127.0.0.1") : QStringLiteral("127.0.0.2"));
        });
        m->teilnehmen(kA, kCodeA);
        w->teilnehmen(kA, kCodeA);
        m->ernennen();
        QTRY_VERIFY_WITH_TIMEOUT(haengtAn(w, QStringLiteral("M")), 5000);
        QSignalSpy wechsel(w->verbindung(), &ArbeitsplatzVerbindung::angemeldetGeaendert);
        const int vorher = gehoert;
        QTRY_VERIFY_WITH_TIMEOUT(gehoert > vorher + 6, 5000);
        QCOMPARE(wechsel.count(), 0);
        QVERIFY(haengtAn(w, QStringLiteral("M")));
    }

    // Andere Protokollversion: in der Auswahlliste, aber nie für die Rollen.
    void anderesProtokollNurZurAnzeige()
    {
        Feld f;
        Knoten *w = f.neu(QStringLiteral("W"));
        w->teilnehmen(kA, kCodeA);
        auto *neuer = f.netz.neuerKanal(w);
        Ankuendigung a;
        a.protokoll = kProtokollVersion + 1;
        a.programm = QStringLiteral("27.101.900");
        a.veranstaltung = kA.kennung;
        a.rechner = QStringLiteral("M");
        a.amtszeit = 9;
        a.port = 4711;
        a.signieren(kopplungsschluessel(kCodeA, kA.kennung));
        neuer->senden(a);
        QCOMPARE(w->automat()->hoechsteAmtszeit(), quint64(0));
        QCOMPARE(w->rolle(), Rolle::Getrennt);
        const auto l = w->uebersicht().veranstaltungen();
        QCOMPARE(l.size(), 1);
        QCOMPARE(l.first().hauptrechner.first().programm, a.programm);
        QCOMPARE(l.first().hauptrechner.first().protokoll, a.protokoll);
        a.programm.clear(); // Top-Turnier-Bridge
        neuer->senden(a);
        QCOMPARE(w->automat()->hoechsteAmtszeit(), quint64(0));
        QCOMPARE(w->rolle(), Rolle::Getrennt);
    }

    void grosseNachrichtUeberLangsameLeitung_data()
    {
        QTest::addColumn<bool>("senden");
        QTest::newRow("Arbeitsplatz empfängt") << false;
        QTest::newRow("Arbeitsplatz sendet") << true;
    }
    // R2-NP-02: Dauert eine große Nachricht länger als rotAbMs, brach der Arbeitsplatz die Verbindung ab und begann von vorn,
    // ohne Ende. Was gerade ankommt, ist ein Lebenszeichen; bleibt es aus, gilt weiter rotAbMs.
    void grosseNachrichtUeberLangsameLeitung()
    {
        QFETCH(bool, senden);
        Testuhr uhr;
        const Zeiten z = kurz();
        const QByteArray schluessel = kopplungsschluessel(kCodeA, kA.kennung);
        Aenderungsprotokoll beiM(kA.kennung), beiW(kA.kennung);
        Sperrverwaltung sperren(uhr, z);
        HauptrechnerDienst m(kA.kennung, QStringLiteral("M"), QStringLiteral("M"), schluessel, *identitaetErzeugen(QStringLiteral("M")),
                             beiM, sperren, uhr, z);
        m.setzeAmtszeit(1);
        QVERIFY(m.starte(QHostAddress::LocalHost, 0));
        Drosselleitung leitung(m.port());
        ArbeitsplatzVerbindung w(kA.kennung, QStringLiteral("W"), QStringLiteral("W"), schluessel, beiW, uhr, z);
        w.verbindeMit(QStringLiteral("127.0.0.1"), leitung.serverPort());
        QTRY_VERIFY_WITH_TIMEOUT(w.ampel() == Ampelfarbe::Gruen, 5000);

        const QByteArray bild(700'000, 'x');
        Drosselleitung::Richtung &enge = senden ? leitung.hin : leitung.her;
        const auto stelle = [&] {
            if (senden) {
                w.auftrag(QStringLiteral("veranstaltung"), bild);
                return;
            }
            Auftrag a;
            a.urheber = QStringLiteral("M");
            a.auftragNr = beiM.position().nummer + 1;
            a.bereich = QStringLiteral("veranstaltung");
            a.nutzlast = bild;
            QCOMPARE(m.auftragAusfuehren(a).art, Anordnung::Angenommen);
        };
        const auto stueck = [&] {
            enge.weiter(50'000);
            QTest::qWait(60); // ankommen lassen; die Schwellen laufen über die Testuhr
            uhr.vor(z.rotAbMs / 4);
            m.verstummtePruefen();
        };
        const Aenderungsprotokoll &ziel = senden ? beiM : beiW;

        enge.offen = false;
        stelle();
        QTRY_VERIFY_WITH_TIMEOUT(enge.wartet.size() > 600'000, 5000);
        int stuecke = 0;
        for (; ziel.position().nummer == 0 && stuecke < 40; ++stuecke) {
            stueck();
            QVERIFY2(w.ampel() != Ampelfarbe::Rot, qPrintable(QStringLiteral("rot nach %1 Stücken").arg(stuecke + 1)));
            QCOMPARE(m.arbeitsplaetze(), QStringList{QStringLiteral("W")});
        }
        QVERIFY(ziel.position().nummer == 1 && stuecke > 8); // also über mehr als zweimal rotAbMs
        QCOMPARE(leitung.verbindungen, 1);
        enge.offen = true;
        enge.weiter(enge.wartet.size());
        QTRY_VERIFY_WITH_TIMEOUT(w.ampel() == Ampelfarbe::Gruen, 5000);

        // Mitten in der nächsten reißt die Strecke wirklich ab: rot nach rotAbMs, wie bei jeder Stille.
        enge.offen = false;
        stelle();
        QTRY_VERIFY_WITH_TIMEOUT(enge.wartet.size() > 600'000, 5000);
        for (int i = 0; i < 6; ++i)
            stueck();
        QVERIFY(w.ampel() != Ampelfarbe::Rot);
        leitung.hin.offen = leitung.her.offen = false;
        QTest::qWait(100);
        uhr.vor(z.rotAbMs + 1);
        QCOMPARE(w.ampel(), Ampelfarbe::Rot);
        m.verstummtePruefen();
        QVERIFY(m.arbeitsplaetze().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(leitung.verbindungen, 2, 5000);
    }

    // Ein Hauptrechner mit älterer Amtszeit wird nicht angenommen, auch wenn Code und Zertifikat stimmen.
    void veralteterHauptrechner()
    {
        Systemuhr uhr;
        const Zeiten z = kurz();
        const QByteArray schluessel = kopplungsschluessel(kCodeA, kA.kennung);
        Aenderungsprotokoll beiM(kA.kennung), beiW(kA.kennung);
        Sperrverwaltung sperren(uhr, z);
        HauptrechnerDienst m(kA.kennung, QStringLiteral("M"), QStringLiteral("M"), schluessel, *identitaetErzeugen(QStringLiteral("M")),
                             beiM, sperren, uhr, z);
        m.setzeAmtszeit(1);
        QVERIFY(m.starte(QHostAddress::LocalHost, 0));
        Drosselleitung leitung(m.port()); // zählt die Versuche
        ArbeitsplatzVerbindung w(kA.kennung, QStringLiteral("W"), QStringLiteral("W"), schluessel, beiW, uhr, z);
        w.setzeHoechsteAmtszeit(2);
        QSignalSpy angemeldet(&w, &ArbeitsplatzVerbindung::angemeldetGeaendert);
        QSignalSpy abgelehnt(&w, &ArbeitsplatzVerbindung::anmeldungAbgelehnt); // er trennt selbst, ohne sich anzumelden
        w.verbindeMit(QStringLiteral("127.0.0.1"), leitung.serverPort());
        QTRY_VERIFY_WITH_TIMEOUT(leitung.verbindungen >= 3, 5000);
        QCOMPARE(angemeldet.count(), 0);
        QCOMPARE(abgelehnt.count(), 0);
        QVERIFY(w.angeheftete().isEmpty());
        m.setzeAmtszeit(2);
        QTRY_VERIFY_WITH_TIMEOUT(w.angemeldet(), 5000);
    }

    // Nimmt der Hauptrechner wieder an, geht der Ausgang mit dem nächsten Puls hinaus. Eine
    // verweigerte Sperre wird nach dem Wiederverbinden nicht von selbst noch einmal angefordert.
    void ausgangUndSperreNachAblehnung()
    {
        Systemuhr uhr;
        const Zeiten z = kurz();
        const QByteArray schluessel = kopplungsschluessel(kCodeA, kA.kennung);
        Aenderungsprotokoll beiM(kA.kennung), beiW(kA.kennung);
        Sperrverwaltung sperren(uhr, z);
        HauptrechnerDienst m(kA.kennung, QStringLiteral("M"), QStringLiteral("M"), schluessel, *identitaetErzeugen(QStringLiteral("M")),
                             beiM, sperren, uhr, z);
        m.setzeAmtszeit(1);
        QVERIFY(m.starte(QHostAddress::LocalHost, 0));
        ArbeitsplatzVerbindung w(kA.kennung, QStringLiteral("W"), QStringLiteral("W"), schluessel, beiW, uhr, z);
        w.verbindeMit(QStringLiteral("127.0.0.1"), m.port());
        QTRY_VERIFY_WITH_TIMEOUT(w.angemeldet(), 5000);

        m.setzeAnnahme(false);
        w.auftrag(QStringLiteral("veranstaltung"), "{}");
        QTest::qWait(200);
        QCOMPARE(w.ausgang().size(), 1);
        QCOMPARE(beiM.position().nummer, quint64(0));
        m.setzeAnnahme(true);
        QTRY_COMPARE_WITH_TIMEOUT(beiM.position().nummer, quint64(1), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(w.ausgang().isEmpty(), 5000);

        m.sperreAnfordern(7, QStringLiteral("M"), QStringLiteral("M"));
        QSignalSpy antwort(&w, &ArbeitsplatzVerbindung::sperreBeantwortet);
        w.sperreAnfordern(turnierSperrbereich(7));
        QTRY_COMPARE_WITH_TIMEOUT(antwort.count(), 1, 5000);
        QVERIFY(!antwort.first().at(1).toBool());
        QVERIFY(m.sperreFreigeben(turnierSperrbereich(7), QStringLiteral("M")));
        w.trennen();
        w.verbindeMit(QStringLiteral("127.0.0.1"), m.port());
        QTRY_VERIFY_WITH_TIMEOUT(w.angemeldet(), 5000);
        QTest::qWait(200);
        QCOMPARE(antwort.count(), 1);
    }

    // Wird ein Arbeitsplatz ohne Verbindung zum Hauptrechner ernannt, ordnet er seinen Ausgang selbst ein.
    void ausgangBeimWechselZumHauptrechner()
    {
        Feld f;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w = f.neu(QStringLiteral("W"));
        m->teilnehmen(kA, kCodeA);
        w->teilnehmen(kA, kCodeA);
        m->ernennen();
        QTRY_VERIFY_WITH_TIMEOUT(haengtAn(w, QStringLiteral("M")), 5000);
        m->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(w->verbindung() && !w->verbindung()->angemeldet(), 5000);
        w->auftrag(QStringLiteral("veranstaltung"), "{\"wartet\":1}");
        QCOMPARE(stand(w), quint64(0));
        w->ernennen(true);
        QTRY_COMPARE_WITH_TIMEOUT(stand(w), quint64(1), 5000);
        QCOMPARE(w->protokoll()->aenderungen().at(0).nutzlast, QByteArray("{\"wartet\":1}"));
    }

    void manuelleAdresseOhneAnkuendigung()
    {
        Feld f;
        Speichernetz anderes;
        Knoten *m = f.neu(QStringLiteral("M"));
        Knoten *w = f.neu(QStringLiteral("W"), &anderes); // hört keine Ankündigung
        m->teilnehmen(kA, kCodeA);
        w->teilnehmen(kA, kCodeA);
        m->ernennen();
        QTest::qWait(300);
        QCOMPARE(w->rolle(), Rolle::Getrennt);
        w->manuelleAdresse(QStringLiteral("127.0.0.1"), m->dienst()->port());
        QTRY_VERIFY_WITH_TIMEOUT(folgt(w, QStringLiteral("M")), 5000);
        QTest::qWait(600); // länger als hauptrechnerVerlorenMs: Puls hält die Rolle
        QVERIFY(folgt(w, QStringLiteral("M")));
    }
};

QTEST_GUILESS_MAIN(TestNetzverbindung)
#include "tst_netzverbindung.moc"
