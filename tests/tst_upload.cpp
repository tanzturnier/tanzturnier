// Hochladen des Webseiten-Exports (src/upload): Abgleich gegen eine
// Attrappe statt eines echten Servers – kein Netz.
#include "upload/upload.h"
#include "upload/zugangsdaten.h"
#ifdef TANZTURNIER_MIT_UPLOAD
#include "upload/curltransport.h"
#endif

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <map>
#include <memory>
#include <set>

using namespace tz;

namespace {

// Zustand des „Servers“, geteilt zwischen den Läufen.
struct Server {
    std::map<QString, QByteArray> dateien;
    std::set<QString> verzeichnisse;
    QStringList ablauf;            // "verbinde", "lege <pfad>", "entferne <pfad>"
    int transporte = 0;            // erzeugte Verbindungen
    QString schluessel = QStringLiteral("SCHLUESSEL-A"); // Hostschlüssel des Servers
    QString erwartet;              // vom Ziel bestätigter Fingerabdruck
    bool verbindungScheitert = false;
    QString dateiScheitert;        // Pfad, dessen Ablage abgelehnt wird
    int abbrechenNach = -1;        // nach so vielen Ablagen abbrechen() am Ziel auslösen
    ExportZiel *ziel = nullptr;
};

class Attrappe final : public UploadTransport {
public:
    explicit Attrappe(Server &s) : m_s(s) { ++m_s.transporte; }
    bool verbinde(UploadFehler &f) override
    {
        m_s.ablauf << QStringLiteral("verbinde");
        if (m_s.verbindungScheitert) {
            f = {UploadFehler::Art::Verbindung, QStringLiteral("Zeitlimit"), {}};
            return false;
        }
        // Wie CurlTransport: Identität vor der Anmeldung prüfen.
        switch (pruefeHostschluessel(m_s.erwartet, hostschluesselFingerabdruck(m_s.schluessel.toUtf8()))) {
        case Hostschluesselpruefung::Bestaetigt:
            return true;
        case Hostschluesselpruefung::Unbekannt:
            f = {UploadFehler::Art::HostschluesselUnbekannt, QStringLiteral("unbekannt"), {}};
            return false;
        case Hostschluesselpruefung::Geaendert:
            f = {UploadFehler::Art::HostschluesselGeaendert, QStringLiteral("geändert"), {}};
            return false;
        }
        return false;
    }
    bool legeAb(const QString &pfad, const QByteArray &inhalt, UploadFehler &f) override
    {
        m_s.ablauf << QStringLiteral("lege ") + pfad;
        if (pfad == m_s.dateiScheitert) {
            f = {UploadFehler::Art::Datei, QStringLiteral("Zugriff verweigert"), {}};
            return false;
        }
        const QStringList teile = pfad.split(QLatin1Char('/'));
        for (int i = 1; i < teile.size(); ++i)
            m_s.verzeichnisse.insert(teile.mid(0, i).join(QLatin1Char('/')));
        m_s.dateien[pfad] = inhalt;
        if (m_s.abbrechenNach > 0 && --m_s.abbrechenNach == 0 && m_s.ziel)
            m_s.ziel->abbrechen();
        return true;
    }
    bool entferne(const QString &pfad, UploadFehler &) override
    {
        m_s.ablauf << QStringLiteral("entferne ") + pfad;
        m_s.dateien.erase(pfad);
        return true;
    }
    bool lies(const QString &pfad, QByteArray &inhalt, bool &vorhanden, UploadFehler &) override
    {
        const auto it = m_s.dateien.find(pfad);
        vorhanden = it != m_s.dateien.end();
        inhalt = vorhanden ? it->second : QByteArray();
        return true;
    }
    void abbrechen() override {}

private:
    Server &m_s;
};

UploadZugang zugang(const QString &server = QStringLiteral("web.example"))
{
    UploadZugang z;
    z.protokoll = UploadProtokoll::Sftp;
    z.server = server;
    z.benutzer = QStringLiteral("verein");
    z.verzeichnis = QStringLiteral("htdocs/ergebnisse");
    z.veranstaltungAnhaengen = false;
    return z;
}

std::unique_ptr<ServerZiel> ziel(Server &s, const UploadZugang &z = zugang(), QString fingerabdruck = {})
{
    if (fingerabdruck.isNull())
        fingerabdruck = hostschluesselFingerabdruck(s.schluessel.toUtf8());
    s.erwartet = fingerabdruck;
    auto zl = std::make_unique<ServerZiel>(z, fingerabdruck, QStringLiteral("Herbstpokal"),
                                           [&s]() -> std::unique_ptr<UploadTransport> { return std::make_unique<Attrappe>(s); });
    s.ziel = zl.get();
    return zl;
}

// Plan wie aus planeHtmlExport, aber ohne Modell: geschrieben werden nur
// `neu`, `bleibt` steht schon im Ordner, `weg` wird entfernt.
HtmlExportPlan plan(const QString &ordner, const std::map<QString, QByteArray> &neu, const QStringList &bleibt = {},
                    const QStringList &weg = {})
{
    HtmlExportPlan p;
    p.zielordner = ordner;
    p.dateien = neu;
    p.behalten = bleibt;
    p.veraltet = weg;
    p.verzeichnis = "{}";
    return p;
}

const QString kPfad = QStringLiteral("htdocs/ergebnisse/");

} // namespace

class TstUpload : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("TanzturnierTest"));
        QCoreApplication::setApplicationName(QStringLiteral("tst_upload"));
        QSettings().clear();
        setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
    }
    void cleanupTestCase() { QSettings().clear(); }

    void verzeichnisse()
    {
        QCOMPARE(uploadVerzeichnisName(QStringLiteral("Großer Preis von Köln 2026!")),
                 QStringLiteral("grosser-preis-von-koeln-2026"));
        QCOMPARE(uploadVerzeichnisName(QStringLiteral("Café Élan")), QStringLiteral("cafe-elan"));
        QCOMPARE(uploadVerzeichnisName(QStringLiteral("  //  ")), QStringLiteral("veranstaltung"));
        UploadZugang z = zugang();
        z.verzeichnis = QStringLiteral("/var/www/../ergebnisse/./");
        QCOMPARE(uploadZielverzeichnis(z, {}), QStringLiteral("/var/www/ergebnisse"));
        z.verzeichnis = QStringLiteral("ergebnisse\\2026");
        z.veranstaltungAnhaengen = true;
        QCOMPARE(uploadZielverzeichnis(z, QStringLiteral("Herbst Pokal")), QStringLiteral("ergebnisse/2026/herbst-pokal"));
        z.verzeichnis.clear();
        z.veranstaltungAnhaengen = false;
        QCOMPARE(uploadZielverzeichnis(z, {}), QString());
        QCOMPARE(z.konto(), QStringLiteral("sftp://verein@web.example:22"));
        z.protokoll = UploadProtokoll::Ftpes;
        z.port = 2121;
        QCOMPARE(z.konto(), QStringLiteral("ftpes://verein@web.example:2121"));
    }

    void fingerabdruck()
    {
        const QString f = hostschluesselFingerabdruck("schluessel");
        QCOMPARE(f.size(), 44);
        QVERIFY(f.endsWith(QLatin1Char('=')));
        QVERIFY(hostschluesselAnzeige(f).startsWith(QStringLiteral("SHA256:")));
        QVERIFY(!hostschluesselAnzeige(f).endsWith(QLatin1Char('=')));
        QCOMPARE(pruefeHostschluessel({}, f), Hostschluesselpruefung::Unbekannt);
        QCOMPARE(pruefeHostschluessel(f, f), Hostschluesselpruefung::Bestaetigt);
        QCOMPARE(pruefeHostschluessel(f, hostschluesselFingerabdruck("anderer")), Hostschluesselpruefung::Geaendert);
        // Ablage je Server und Port (QSettings, kein Geheimnis).
        QVERIFY(bestaetigterHostschluessel(QStringLiteral("Web.Example"), 22).isEmpty());
        bestaetigeHostschluessel(QStringLiteral("Web.Example"), 22, f);
        QCOMPARE(bestaetigterHostschluessel(QStringLiteral("web.example"), 22), f);
        QVERIFY(bestaetigterHostschluessel(QStringLiteral("web.example"), 2222).isEmpty());
        vergissHostschluessel(QStringLiteral("web.example"), 22);
        QVERIFY(bestaetigterHostschluessel(QStringLiteral("web.example"), 22).isEmpty());
    }

    void geheimspeicherNurSitzung()
    {
        Geheimspeicher &g = geheimspeicher();
        QVERIFY(!g.dauerhaftMoeglich());
        const QString konto = zugang().konto();
        QVERIFY(!g.lies(konto, false));
        QVERIFY(g.schreibe(konto, QStringLiteral("geheim"), true, nullptr));
        QCOMPARE(*g.lies(konto, false), QStringLiteral("geheim"));
        g.entferne(konto);
        QVERIFY(!g.lies(konto, false));
        // Das Kennwort steht nirgends in den Einstellungen.
        QSettings s;
        for (const QString &k : s.allKeys())
            QVERIFY2(!s.value(k).toString().contains(QStringLiteral("geheim")), qPrintable(k));
    }

    // Rückmeldung aus dem Betrieb: Testläufe öffneten auf dem Mac Fenster für das Kennwort des Schlüsselbunds.
    // Der Selbsttest setzt den Speicher zwischendurch zurück; auch dann darf es nicht der des Systems sein.
    void testlaufOhneSchluesselbund()
    {
        qputenv("TANZTURNIER_OHNE_SCHLUESSELBUND", "1");
        setzeGeheimspeicher(nullptr);
        const bool dauerhaft = geheimspeicher().dauerhaftMoeglich(); // liest und schreibt nichts
        qunsetenv("TANZTURNIER_OHNE_SCHLUESSELBUND");
        setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
        QVERIFY(!dauerhaft);
    }

    void ersterAbgleichUndNichtsZuTun()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        const HtmlExportErgebnis erg = z->uebernimm(
            plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "t1"}, {"turnier-1.txt", "x1"}, {"ergebnisse.css", "c"}}));
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(QLatin1Char('\n'))));
        QCOMPARE(erg.hochgeladen.size(), 4);
        QCOMPARE(s.dateien.size(), std::size_t(5)); // samt Kennungsdatei
        const QByteArray kennung = s.dateien[kPfad + uploadKennungsDatei()];
        QVERIFY(!kennung.isEmpty() && !kennung.contains("Herbstpokal") && !kennung.contains("verein"));
        QCOMPARE(s.dateien[kPfad + "turnier-1.html"], QByteArray("t1"));
        QVERIFY(s.verzeichnisse.count(QStringLiteral("htdocs")) && s.verzeichnisse.count(QStringLiteral("htdocs/ergebnisse")));
        QCOMPARE(s.ablauf.first(), QStringLiteral("verbinde"));
        QCOMPARE(s.ablauf.last(), QStringLiteral("lege ") + kPfad + "index.html"); // Übersicht zuletzt
        QVERIFY(QFile::exists(QDir(d.path()).filePath(uploadAbgleichDatei())));
        QVERIFY(!erg.server.isEmpty());
        // Der Abgleichstand nennt weder Server noch Benutzer im Klartext.
        QFile f(QDir(d.path()).filePath(uploadAbgleichDatei()));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray stand = f.readAll();
        QVERIFY(!stand.contains("web.example") && !stand.contains("verein"));

        // Zweiter Lauf ohne Änderung („nur geänderte“: alles bleibt): keine Verbindung.
        s.ablauf.clear();
        const int vorher = s.transporte;
        const HtmlExportErgebnis zweiter = z->uebernimm(
            plan(d.path(), {{"index.html", "i"}}, {"turnier-1.html", "turnier-1.txt", "ergebnisse.css"}));
        QVERIFY(zweiter.ok);
        QVERIFY(zweiter.hochgeladen.isEmpty());
        QCOMPARE(s.transporte, vorher);
        QVERIFY(s.ablauf.isEmpty());
    }

    void fehlschlagWirdNachgeholt()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        s.dateiScheitert = kPfad + "turnier-2.html";
        HtmlExportErgebnis erg = z->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}, {"turnier-2.html", "b"}}));
        QVERIFY(!erg.ok);
        QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QStringLiteral("Zugriff verweigert")));
        QVERIFY(s.dateien.count(kPfad + "turnier-1.html"));
        QVERIFY(s.dateien.count(kPfad + "index.html")); // ein Dateifehler beendet den Lauf nicht
        QVERIFY(!s.dateien.count(kPfad + "turnier-2.html"));

        // Nächster Lauf mit „nur geänderte“: turnier-2.html wurde lokal nicht neu
        // geschrieben, steht aber nicht im Abgleichstand → wird nachgeholt.
        s.dateiScheitert.clear();
        s.ablauf.clear();
        erg = z->uebernimm(plan(d.path(), {{"index.html", "i"}}, {"turnier-1.html", "turnier-2.html"}));
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(QLatin1Char('\n'))));
        QCOMPARE(erg.hochgeladen, QStringList{QStringLiteral("turnier-2.html")});
        QCOMPARE(s.dateien[kPfad + "turnier-2.html"], QByteArray("b"));
    }

    void verbindungsfehlerLaesstStandUnveraendert()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        s.verbindungScheitert = true;
        HtmlExportErgebnis erg = z->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}}));
        QVERIFY(!erg.ok);
        QVERIFY(QFile::exists(QDir(d.path()).filePath(QStringLiteral("index.html")))); // lokal trotzdem geschrieben
        QVERIFY(s.dateien.empty());
        QVERIFY(!QFile::exists(QDir(d.path()).filePath(uploadAbgleichDatei())));
        s.verbindungScheitert = false;
        erg = z->uebernimm(plan(d.path(), {}, {"index.html", "turnier-1.html"}));
        QVERIFY(erg.ok);
        QCOMPARE(erg.hochgeladen.size(), 2);
    }

    void veralteteDateienWerdenEntfernt()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        QVERIFY(z->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}, {"turnier-2.html", "b"}})).ok);
        s.ablauf.clear();
        const HtmlExportErgebnis erg = z->uebernimm(plan(d.path(), {{"index.html", "i2"}}, {"turnier-1.html"}, {"turnier-2.html"}));
        QVERIFY(erg.ok);
        QCOMPARE(erg.serverEntfernt, QStringList{QStringLiteral("turnier-2.html")});
        QVERIFY(!s.dateien.count(kPfad + "turnier-2.html"));
        // Erst hochladen, dann entfernen.
        QCOMPARE(s.ablauf.last(), QStringLiteral("entferne ") + kPfad + "turnier-2.html");
        // Fremde Dateien auf dem Server bleiben unberührt.
        s.dateien[kPfad + "impressum.html"] = "fremd";
        QVERIFY(z->uebernimm(plan(d.path(), {{"index.html", "i3"}}, {"turnier-1.html"})).ok);
        QVERIFY(s.dateien.count(kPfad + "impressum.html"));
    }

    void ohneBestaetigtenHostschluesselKeineVerbindung()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s, zugang(), QStringLiteral(""));
        const HtmlExportErgebnis erg = z->uebernimm(plan(d.path(), {{"index.html", "i"}}));
        QVERIFY(!erg.ok);
        QCOMPARE(s.transporte, 0); // nicht einmal verbunden
        QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QStringLiteral("nicht bestätigt")));
        QVERIFY(QFile::exists(QDir(d.path()).filePath(QStringLiteral("index.html"))));
    }

    void geaenderterHostschluesselBrichtAb()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        QVERIFY(z->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}})).ok);
        const auto vorher = s.dateien;
        s.schluessel = QStringLiteral("SCHLUESSEL-B"); // Server (oder Angreifer) zeigt einen anderen Schlüssel
        s.ablauf.clear();
        const HtmlExportErgebnis erg = z->uebernimm(plan(d.path(), {{"index.html", "neu"}}, {}, {"turnier-1.html"}));
        QVERIFY(!erg.ok);
        QCOMPARE(s.ablauf, QStringList{QStringLiteral("verbinde")}); // nichts übertragen, nichts entfernt
        QVERIFY(s.dateien == vorher);
        QVERIFY(erg.hochgeladen.isEmpty() && erg.serverEntfernt.isEmpty());
        // Nach erneuter Bestätigung im Dialog holt der nächste Lauf alles nach.
        auto z2 = ziel(s, zugang(), hostschluesselFingerabdruck("SCHLUESSEL-B"));
        const HtmlExportErgebnis danach = z2->uebernimm(plan(d.path(), {}, {"index.html"}));
        QVERIFY(danach.ok);
        QCOMPARE(s.dateien[kPfad + "index.html"], QByteArray("neu"));
        QVERIFY(!s.dateien.count(kPfad + "turnier-1.html"));
    }

    void abbrechen()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        s.abbrechenNach = 2; // Kennungsdatei und eine Seite
        const HtmlExportErgebnis erg =
            z->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}, {"turnier-2.html", "b"}}));
        QVERIFY(!erg.ok);
        QCOMPARE(erg.hochgeladen.size(), 1);
        QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QStringLiteral("abgebrochen")));
    }

    // Fremdes im Zielverzeichnis bleibt stehen, bis jemand im Dialog zustimmt.
    void fremderInhaltWirdNichtUeberschrieben()
    {
        QTemporaryDir d, d2, d3;
        // Startseite des Vereins, kein Abgleichstand.
        Server verein;
        verein.dateien[kPfad + "index.html"] = "Verein";
        const auto vorher = verein.dateien;
        HtmlExportErgebnis erg = ziel(verein)->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}}, {}, {"alt.html"}));
        QVERIFY(!erg.ok && !erg.erneutVersuchen);
        QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QStringLiteral("nicht von diesem Export")));
        QVERIFY(verein.dateien == vorher);

        // Zweite Veranstaltung ins selbe Verzeichnis, auch aus demselben Ordner.
        Server s;
        auto a = ziel(s);
        a->setzeHerkunft(QStringLiteral("A"), QStringLiteral("r1"));
        QVERIFY(a->uebernimm(plan(d2.path(), {{"index.html", "A"}, {"turnier-1.html", "A1"}})).ok);
        const auto standA = s.dateien;
        auto b = ziel(s);
        b->setzeHerkunft(QStringLiteral("B"), QStringLiteral("r1"));
        erg = b->uebernimm(plan(d2.path(), {{"index.html", "B"}}, {}, {"turnier-1.html"}));
        QVERIFY(!erg.ok && s.dateien == standA);
        QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QStringLiteral("andere Veranstaltung")));
        // Dieselbe Veranstaltung vom zweiten Rechner.
        auto zweiter = ziel(s);
        zweiter->setzeHerkunft(QStringLiteral("A"), QStringLiteral("r2"));
        erg = zweiter->uebernimm(plan(d3.path(), {{"index.html", "A2"}}));
        QVERIFY(!erg.ok && s.dateien == standA);
        QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QStringLiteral("anderen Rechner")));
        // Nach Bestätigung im Dialog übernimmt er; danach ohne Rückfrage weiter.
        zweiter->setzeUeberschreiben(true);
        QVERIFY(zweiter->uebernimm(plan(d3.path(), {{"index.html", "A2"}})).ok);
        QCOMPARE(s.dateien[kPfad + "index.html"], QByteArray("A2"));
        auto wieder = ziel(s);
        wieder->setzeHerkunft(QStringLiteral("A"), QStringLiteral("r2"));
        QVERIFY(wieder->uebernimm(plan(d3.path(), {{"index.html", "A3"}})).ok);
        // Der erste Rechner ist jetzt außen vor.
        QVERIFY(!a->uebernimm(plan(d2.path(), {{"index.html", "A4"}})).ok);
        QCOMPARE(s.dateien[kPfad + "index.html"], QByteArray("A3"));
    }

    // Nur lokal entfernte Dateien ohne Abgleichstand rührt der Abgleich nicht an.
    void entferntNurSelbstHochgeladenes()
    {
        QTemporaryDir d;
        Server s;
        s.dateien[kPfad + "turnier-1.html"] = "fremd";
        QVERIFY(ziel(s)->uebernimm(plan(d.path(), {{"index.html", "i"}}, {}, {"turnier-1.html"})).ok);
        QCOMPARE(s.dateien[kPfad + "turnier-1.html"], QByteArray("fremd"));
    }

    // Andere Startseiten und gleichnamige Dateien schützen ebenso wie index.html.
    void fremdeStartseiten()
    {
        for (const char *name : {"index.php", "index.htm", "default.html", "ergebnisse.css"}) {
            QTemporaryDir d;
            Server s;
            s.dateien[kPfad + name] = "Verein";
            const auto vorher = s.dateien;
            const HtmlExportErgebnis erg = ziel(s)->uebernimm(plan(d.path(), {{"index.html", "i"}, {"ergebnisse.css", "c"}}));
            QVERIFY2(!erg.ok && s.dateien == vorher, name);
            QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QString::fromLatin1(name)));
        }
    }

    // Übernahme von einem anderen Rechner: der eigene Abgleichstand gilt nicht
    // mehr, alles geht neu hinaus, auch nach einem Abbruch mittendrin.
    void uebernahmeUebertraegtAlles()
    {
        QTemporaryDir d1, d2;
        Server s;
        auto a = ziel(s);
        a->setzeHerkunft(QStringLiteral("A"), QStringLiteral("r1"));
        QVERIFY(a->uebernimm(plan(d1.path(), {{"index.html", "1"}, {"turnier-1.html", "1"}})).ok);
        auto b = ziel(s);
        b->setzeHerkunft(QStringLiteral("A"), QStringLiteral("r2"));
        b->setzeUeberschreiben(true);
        QVERIFY(b->uebernimm(plan(d2.path(), {{"index.html", "2"}, {"turnier-1.html", "2"}})).ok);
        // Der erste holt zurück; turnier-1 ist bei ihm unverändert, auf dem Server aber nicht.
        auto a2 = ziel(s);
        a2->setzeHerkunft(QStringLiteral("A"), QStringLiteral("r1"));
        a2->setzeUeberschreiben(true);
        s.dateiScheitert = kPfad + "turnier-1.html";
        QVERIFY(!a2->uebernimm(plan(d1.path(), {{"index.html", "3"}}, {"turnier-1.html"})).ok);
        s.dateiScheitert.clear();
        auto a3 = ziel(s);
        a3->setzeHerkunft(QStringLiteral("A"), QStringLiteral("r1"));
        QVERIFY(a3->uebernimm(plan(d1.path(), {{"index.html", "3"}}, {"turnier-1.html"})).ok);
        QCOMPARE(s.dateien[kPfad + "turnier-1.html"], QByteArray("1"));
        QCOMPARE(s.dateien[kPfad + "index.html"], QByteArray("3"));
    }

    // Kennung der ersten Fassung, abgerissene Kennung, vom Verein neu belegtes Verzeichnis.
    void kennungUndNeueBelegung()
    {
        QTemporaryDir d;
        Server s;
        const auto lauf = [&](const char *inhalt) {
            auto z = ziel(s);
            z->setzeHerkunft(QStringLiteral("A"), QStringLiteral("r1"));
            return z->uebernimm(plan(d.path(), {{"index.html", QByteArray("<header class=\"kopf\">") + inhalt}, {"ergebnisse.css", "c"}}));
        };
        const QString k = kPfad + "tanzturnier-kennung.txt";
        QVERIFY(lauf("1").ok);
        const QByteArray richtig = s.dateien[k];
        s.ablauf.clear();
        QVERIFY(lauf("2").ok);
        QVERIFY(!s.ablauf.contains(QStringLiteral("lege ") + k)); // liegt schon richtig dort
        const auto prefix = richtig.left(richtig.indexOf("rechner ") + 8);
        const auto alt = QCryptographicHash::hash("rechner|r1", QCryptographicHash::Sha256).toHex().left(32);
        for (const QByteArray &x : {QByteArray(), richtig.left(30), prefix + alt + '\n'}) {
            s.dateien[k] = x;
            QVERIFY2(lauf(("3" + x.toHex()).constData()).ok, x.constData());
            QCOMPARE(s.dateien[k], richtig);
        }
        s.dateien.clear();
        s.dateien[kPfad + "ergebnisse.css"] = "Verein";
        const auto vorher = s.dateien;
        QVERIFY(!lauf("4").ok);
        QVERIFY(s.dateien == vorher);
    }

    // Umbenannte Veranstaltung: die einmal veröffentlichte Adresse bleibt.
    void unterverzeichnisBleibt()
    {
        UploadZugang z = zugang();
        z.veranstaltungAnhaengen = true;
        z.webadresse = QStringLiteral("https://www.verein.example/ergebnisse");
        z.unterverzeichnis = uploadVerzeichnisName(QStringLiteral("Herbstpokal"));
        QCOMPARE(uploadZielverzeichnis(z, QStringLiteral("Herbstpokal 2026")), QStringLiteral("htdocs/ergebnisse/herbstpokal"));
        QCOMPARE(uploadWebadresse(z, QStringLiteral("Herbstpokal 2026")), QStringLiteral("https://www.verein.example/ergebnisse/herbstpokal/"));
    }

    void geleerterServerUndVomServerNehmen()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        QVERIFY(z->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}})).ok);
        s.dateien.clear(); // beim Anbieter aufgeräumt
        QVERIFY(z->uebernimm(plan(d.path(), {{"index.html", "i2"}}, {"turnier-1.html"})).ok);
        QVERIFY(s.dateien.count(kPfad + "turnier-1.html"));
        s.dateien[kPfad + "impressum.html"] = "fremd";
        const UploadAbgleich a = z->nimmVomServer(d.path());
        QVERIFY2(!a.fehler, qPrintable(a.fehler.text));
        QCOMPARE(a.entfernt.size(), 2);
        QCOMPARE(s.dateien.size(), std::size_t(1));
        QVERIFY(s.dateien.count(kPfad + "impressum.html"));
    }

    // Ohne neue Übersicht bleibt die zurückgezogene Seite liegen: Die alte Übersicht zeigt noch darauf.
    void entferntErstNachNeuerUebersicht()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        QVERIFY(z->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}})).ok);
        s.dateiScheitert = kPfad + "index.html";
        HtmlExportErgebnis erg = z->uebernimm(plan(d.path(), {{"index.html", "i2"}}, {}, {"turnier-1.html"}));
        QVERIFY(!erg.ok && erg.serverEntfernt.isEmpty());
        QVERIFY(s.dateien.count(kPfad + "turnier-1.html"));
        s.dateiScheitert.clear();
        erg = z->uebernimm(plan(d.path(), {}, {"index.html"}));
        QVERIFY(erg.ok);
        QCOMPARE(erg.serverEntfernt, QStringList{QStringLiteral("turnier-1.html")});
        QVERIFY(!s.dateien.count(kPfad + "turnier-1.html"));
    }

    // Eine nicht lesbare Seite hält die übrigen nicht auf, der Lauf gilt aber nicht als vollständig.
    void nichtLesbareSeiteWirdGemeldet()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        for (const char *inhalt : {"i", "i"}) { // beim zweiten Mal gibt es sonst nichts zu tun
            const HtmlExportErgebnis erg = z->uebernimm(plan(d.path(), {{"index.html", inhalt}}, {"turnier-1.html"}));
            QVERIFY(!erg.ok);
            QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QStringLiteral("ließ sich nicht lesen")));
            QCOMPARE(s.dateien[kPfad + "index.html"], QByteArray("i"));
        }
    }

    // Liegt inzwischen eine andere Veranstaltung dort, fasst „Vom Server nehmen“ deren Seiten nicht an,
    // auch nicht mit der Erlaubnis zum Überschreiben.
    void vomServerNehmenBeiAndererVeranstaltung()
    {
        QTemporaryDir d;
        Server s;
        auto z = ziel(s);
        QVERIFY(z->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "a"}})).ok);
        s.dateien[kPfad + uploadKennungsDatei()] = "Tanzturnier-Export\nveranstaltung andere\nrechner anderer\n";
        s.dateien[kPfad + "turnier-1.html"] = "andere";
        z->setzeUeberschreiben(true);
        QVERIFY(z->nimmVomServer(d.path()).entfernt.isEmpty());
        QCOMPARE(s.dateien[kPfad + "turnier-1.html"], QByteArray("andere"));
    }

    void schreibrechtUndWebadresse()
    {
        Server s;
        auto z0 = ziel(s);
        Attrappe t(s);
        UploadFehler f;
        QVERIFY(pruefeSchreibrecht(t, QStringLiteral("htdocs"), f) && s.dateien.empty());
        s.dateiScheitert = QStringLiteral("htdocs/tanzturnier-probe.txt");
        QVERIFY(!pruefeSchreibrecht(t, QStringLiteral("htdocs"), f));
        UploadZugang z = zugang();
        QCOMPARE(uploadWebadresse(z, QStringLiteral("Pokal")), QString());
        z.webadresse = QStringLiteral("www.verein.example/ergebnisse");
        QCOMPARE(uploadWebadresse(z, QStringLiteral("Pokal")), QStringLiteral("https://www.verein.example/ergebnisse/"));
        z.veranstaltungAnhaengen = true;
        QCOMPARE(uploadWebadresse(z, QStringLiteral("Großer Pokal")), QStringLiteral("https://www.verein.example/ergebnisse/grosser-pokal/"));
        z.webadresse = QStringLiteral("https://www.verein.example/grosser-pokal/index.html");
        QCOMPARE(uploadWebadresse(z, QStringLiteral("Großer Pokal")), QStringLiteral("https://www.verein.example/grosser-pokal/"));
        z.webadresse = QStringLiteral("javascript:alert(1)");
        QCOMPARE(uploadWebadresse(z, {}), QString());
    }

    void andererServerEigenerAbgleich()
    {
        QTemporaryDir d;
        Server a, b;
        QVERIFY(ziel(a)->uebernimm(plan(d.path(), {{"index.html", "i"}, {"turnier-1.html", "x"}})).ok);
        // Gleicher lokaler Ordner, anderer Server: dort fehlt noch alles.
        const HtmlExportErgebnis erg = ziel(b, zugang(QStringLiteral("zweiter.example")))
                                           ->uebernimm(plan(d.path(), {{"index.html", "i"}}, {"turnier-1.html"}));
        QVERIFY(erg.ok);
        QCOMPARE(erg.hochgeladen.size(), 2);
    }

    // Echter SFTP-Transfer gegen einen lokal gestarteten sshd (127.0.0.1), nur
    // wenn TZ_SFTP_PORT, TZ_SFTP_BENUTZER, TZ_SFTP_SCHLUESSEL (private
    // Schlüsseldatei) und TZ_SFTP_ZIEL (Verzeichnis, absolut) gesetzt sind;
    // sonst übersprungen. Anleitung: docs/html-export.md, „Hochladen“.
    void echterSftpServer()
    {
#ifndef TANZTURNIER_MIT_UPLOAD
        QSKIP("ohne libcurl gebaut");
#else
        const QString port = qEnvironmentVariable("TZ_SFTP_PORT");
        if (port.isEmpty())
            QSKIP("TZ_SFTP_PORT nicht gesetzt (kein lokaler Testdienst)");
        QString grund;
        QVERIFY2(CurlTransport::verfuegbar(&grund), qPrintable(grund));
        UploadZugang z;
        z.protokoll = UploadProtokoll::Sftp;
        z.server = QStringLiteral("127.0.0.1");
        z.port = port.toInt();
        z.benutzer = qEnvironmentVariable("TZ_SFTP_BENUTZER");
        z.schluesseldatei = qEnvironmentVariable("TZ_SFTP_SCHLUESSEL");
        z.verzeichnis = qEnvironmentVariable("TZ_SFTP_ZIEL") + QStringLiteral("/neu er/ordner");
        z.veranstaltungAnhaengen = true;

        // 1. Hostschlüssel lesen, ohne sich anzumelden.
        UploadFehler f;
        const QString fp = CurlTransport::holeHostschluessel(z, f);
        QVERIFY2(!fp.isEmpty(), qPrintable(f.text));
        QCOMPARE(fp.size(), 44);
        const QString erwartet = qEnvironmentVariable("TZ_SFTP_FINGERABDRUCK");
        if (!erwartet.isEmpty())
            QCOMPARE(hostschluesselAnzeige(fp), erwartet);

        // 2. Ohne Bestätigung: keine Verbindung.
        {
            CurlTransport t(z, {}, {});
            UploadFehler g;
            QVERIFY(!t.verbinde(g));
            QCOMPARE(g.art, UploadFehler::Art::HostschluesselUnbekannt);
        }
        // 3. Falscher (geänderter) Schlüssel: Abbruch vor der Anmeldung.
        {
            CurlTransport t(z, {}, hostschluesselFingerabdruck("anderer Schluessel"));
            UploadFehler g;
            QVERIFY(!t.verbinde(g));
            QVERIFY2(g.art == UploadFehler::Art::HostschluesselGeaendert, qPrintable(g.text));
        }
        // 4. Bestätigter Schlüssel: Abgleich über ServerZiel.
        QTemporaryDir d;
        ServerZiel ziel(z, fp, QStringLiteral("Test Pokal"), curlTransportFabrik(z, {}, fp));
        HtmlExportErgebnis erg = ziel.uebernimm(plan(d.path(), {{"index.html", "<p>i</p>"}, {"turnier-1.html", "t"}, {"turnier-2.html", "x"}}));
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(QLatin1Char('\n'))));
        const QDir server(ziel.zielverzeichnis());
        QFile i(server.filePath(QStringLiteral("index.html")));
        QVERIFY2(i.open(QIODevice::ReadOnly), qPrintable(server.path()));
        QCOMPARE(i.readAll(), QByteArray("<p>i</p>"));
        erg = ziel.uebernimm(plan(d.path(), {{"index.html", "<p>2</p>"}}, {"turnier-1.html"}, {"turnier-2.html"}));
        QVERIFY2(erg.ok, qPrintable(erg.fehler.join(QLatin1Char('\n'))));
        QCOMPARE(erg.serverEntfernt, QStringList{QStringLiteral("turnier-2.html")});
        QVERIFY(!QFile::exists(server.filePath(QStringLiteral("turnier-2.html"))));
        QVERIFY(QFile::exists(server.filePath(QStringLiteral("turnier-1.html"))));
        // Relativ zum Anmeldeverzeichnis: Entfernen muss dort wirklich wirken.
        if (const QString relativ = qEnvironmentVariable("TZ_SFTP_ZIEL_RELATIV"); !relativ.isEmpty()) {
            QTemporaryDir d2;
            UploadZugang zr = z;
            zr.verzeichnis = relativ;
            ServerZiel zielR(zr, fp, QStringLiteral("Test Pokal"), curlTransportFabrik(zr, {}, fp));
            erg = zielR.uebernimm(plan(d2.path(), {{"index.html", "a"}, {"turnier-1.html", "b"}}));
            QVERIFY2(erg.ok, qPrintable(erg.fehler.join(QLatin1Char('\n'))));
            const QDir dort(QDir::home().filePath(zielR.zielverzeichnis()));
            QVERIFY2(dort.exists(QStringLiteral("turnier-1.html")), qPrintable(dort.path()));
            erg = zielR.uebernimm(plan(d2.path(), {{"index.html", "a2"}}, {}, {"turnier-1.html"}));
            QVERIFY2(erg.ok, qPrintable(erg.fehler.join(QLatin1Char('\n'))));
            QVERIFY(!dort.exists(QStringLiteral("turnier-1.html")));
            const UploadAbgleich weg = zielR.nimmVomServer(d2.path());
            QVERIFY2(!weg.fehler, qPrintable(weg.fehler.text));
            QVERIFY(dort.isEmpty());
            // Schon fehlende Datei gilt als entfernt.
            CurlTransport t(zr, {}, fp);
            UploadFehler g;
            QVERIFY2(t.verbinde(g) && t.entferne(zielR.zielverzeichnis() + QStringLiteral("/gibtsnicht.html"), g), qPrintable(g.text));
            QVERIFY2(pruefeSchreibrecht(t, zielR.zielverzeichnis(), g), qPrintable(g.text));
        }
        // 5. Falsche Schlüsseldatei: Anmeldung abgelehnt, lesbare Meldung.
        UploadZugang falsch = z;
        falsch.schluesseldatei = qEnvironmentVariable("TZ_SFTP_FALSCHER_SCHLUESSEL");
        if (!falsch.schluesseldatei.isEmpty()) {
            CurlTransport t(falsch, {}, fp);
            UploadFehler g;
            QVERIFY(!t.verbinde(g));
            QVERIFY2(g.art == UploadFehler::Art::Anmeldung, qPrintable(g.text));
        }
#endif
    }

    void ohneTransportKlareMeldung()
    {
        QTemporaryDir d;
        ServerZiel z(zugang(), hostschluesselFingerabdruck("x"), {}, {});
        const HtmlExportErgebnis erg = z.uebernimm(plan(d.path(), {{"index.html", "i"}}));
        QVERIFY(!erg.ok);
        QVERIFY(erg.fehler.join(QLatin1Char(' ')).contains(QStringLiteral("nicht verfügbar")));
    }
};

QTEST_GUILESS_MAIN(TstUpload)
#include "tst_upload.moc"
