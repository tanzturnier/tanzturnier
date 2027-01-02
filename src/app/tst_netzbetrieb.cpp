// Kopplungsschicht Veranstaltung <-> Netz (Stufe 2a) ohne Oberfläche: zwei
// bzw. drei Netzbetriebe im selben Prozess, Ankündigungen über das
// In-Speicher-Netz, Verbindungen über TLS auf localhost (Port 0).
#include "netzbetrieb.h"
#include "selbstbereitstellung.h"
#include "pruefliste.h"

#include "daten/speicher.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "kern/startnummern.h"
#include "netz/ankuendigung.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QCryptographicHash>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QSslConfiguration>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QWebSocket>
#include <QWebSocketServer>

#include <functional>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif
#include <memory>
#include <optional>
#include <vector>

using namespace tz;

namespace {

netz::Zeiten kurz()
{
    netz::Zeiten z;
    z.ankuendigungMs = 100;
    z.hauptrechnerVerlorenMs = 400;
    z.herzschlagMs = 50;
    z.gelbAbMs = 150;
    z.rotAbMs = 400;
    z.sperreHaengendAbMs = 300;
    z.wiederverbindenMs = 50;
    z.sperreVerfaelltAbMs = 800; // Stufe 2b: Verfall der Sperre ohne Verbindung
    return z;
}

Veranstaltung probe(const char *kennung, const char *titel)
{
    Veranstaltung v;
    v.kennung = kennung;
    v.titel = titel;
    v.datumVon = v.datumBis = "2027-03-14";
    Starter s;
    s.id = 1;
    s.partner = {"Max", "Muster", {}, {}};
    s.partnerin = {"Erika", "Beispiel", {}, {}};
    v.starter.push_back(s);
    return v;
}

quint16 freierPort()
{
    QTcpServer s;
    return s.listen(QHostAddress::LocalHost) ? s.serverPort() : 0;
}

struct Feld {
    QTemporaryDir dir;
    netz::Speichernetz netz;
    std::vector<std::unique_ptr<Netzbetrieb>> betriebe;
    quint16 hauptPort = 0; // fester Port für „HR“, 0 = irgendeiner
    netz::Zeiten zeiten = kurz();

    Netzbetrieb *neu(const QString &name, bool mitCode = false, const QString &kennung = {})
    {
        Netzeinstellungen e = Netzeinstellungen::laden(dir.filePath(name));
        e.rechnerName = name;
        if (!kennung.isEmpty())
            e.rechnerKennung = kennung; // derselbe Rechner nach einem Neustart
        e.kopplungscodeVerlangen = mitCode;
        e.dienstPort = name == QStringLiteral("HR") ? hauptPort : 0;
        auto b = std::make_unique<Netzbetrieb>(e);
        auto *k = netz.neuerKanal(b.get());
        b->setzeKanal(k);
        b->setzeDienstAdresse(QHostAddress::LocalHost);
        b->setzeZeiten(zeiten);
        b->setzeNichtErreichbarNachMs(1500);
        b->setzeFluechtig(true);
        b->setzeProtokolldatei(dir.filePath(name + QStringLiteral(".log")));
        if (!b->starte())
            return nullptr;
        betriebe.push_back(std::move(b));
        return betriebe.back().get();
    }
    ~Feld() { betriebe.clear(); }
};

// Was die Automatik vom Hauptfenster sieht, ohne Fenster.
struct Programm {
    explicit Programm(Netzbetrieb *netz) : b(netz) {}
    Netzbetrieb *b;
    Veranstaltung v;
    QString pfad;
    bool auswahl = false, sucht = false, speichernGeht = true, antwort = false;
    int gespeichert = 0, gefragt = 0, gemeldet = 0, angezeigt = 0;
    QStringList verbunden;

    SelbstBereitstellung::Umgebung umgebung()
    {
        SelbstBereitstellung::Umgebung u;
        u.veranstaltung = [this]() -> const Veranstaltung & { return v; };
        u.pfad = [this] { return pfad; };
        u.zeigtAuswahl = [this] { return auswahl; };
        u.nurAnsicht = [] { return false; };
        u.sucht = [this] { return sucht; };
        u.speichere = [this] {
            ++gespeichert;
            if (speichernGeht)
                v.kennung = "kennung-neu";
            return speichernGeht;
        };
        u.vorhanden = u.betrieb = [this] { return b; };
        u.frage = [this](const QString &, const QString &) { return ++gefragt > 0 && antwort; };
        u.melde = [this](const QString &, const QString &) { ++gemeldet; };
        u.verbinde = [this](const Netzziel &z) { verbunden << z.kennung; };
        u.anzeigen = [this] { ++angezeigt; };
        return u;
    }
};

// Leitung mit Laufzeit: reicht alles weiter, in jeder Richtung um `ms` verzögert.
class LangsameLeitung : public QTcpServer {
public:
    LangsameLeitung(quint16 ziel, int ms)
    {
        connect(this, &QTcpServer::newConnection, this, [this, ziel, ms] {
            while (QTcpSocket *hier = nextPendingConnection()) {
                auto *dort = new QTcpSocket(this);
                dort->connectToHost(QHostAddress::LocalHost, ziel);
                reicheWeiter(hier, dort, ms);
                reicheWeiter(dort, hier, ms);
            }
        });
        listen(QHostAddress::LocalHost);
    }

private:
    void reicheWeiter(QTcpSocket *von, QTcpSocket *nach, int ms)
    {
        auto wartet = std::make_shared<QByteArrayList>(); // der Reihe nach, gleich welcher Zeitgeber zuerst feuert
        connect(von, &QTcpSocket::readyRead, nach, [von, nach, ms, wartet] {
            wartet->append(von->readAll());
            QTimer::singleShot(ms, Qt::PreciseTimer, nach, [nach, wartet] { nach->write(wartet->takeFirst()); });
        });
        connect(von, &QTcpSocket::disconnected, nach, [nach, ms] { QTimer::singleShot(ms, nach, [nach] { nach->disconnectFromHost(); }); });
    }
};

// Leitung, die auf Wunsch verstummt: Beide Seiten bleiben verbunden, hören aber nichts mehr. Was in dieser Zeit gesendet wird,
// ist verloren, und die Verbindung bleibt danach stumm, wie eine, deren Wiederholungen erst nach Minuten kämen.
class Schluckleitung : public QTcpServer {
public:
    explicit Schluckleitung(quint16 ziel)
    {
        connect(this, &QTcpServer::newConnection, this, [this, ziel] {
            while (QTcpSocket *hier = nextPendingConnection()) {
                auto *dort = new QTcpSocket(this);
                auto tot = std::make_shared<bool>(stumm);
                dort->connectToHost(QHostAddress::LocalHost, ziel);
                for (const auto &[von, nach] : {std::pair(hier, dort), std::pair(dort, hier)}) {
                    connect(von, &QTcpSocket::readyRead, nach, [this, von, nach, tot] {
                        const QByteArray d = von->readAll();
                        *tot = *tot || stumm;
                        if (!*tot)
                            nach->write(d);
                    });
                    connect(von, &QTcpSocket::disconnected, nach, [nach] { nach->disconnectFromHost(); });
                }
            }
        });
        listen(QHostAddress::LocalHost);
    }
    bool stumm = false;
};

// Programmweiter Proxy, den niemand erreicht; zählt mit, wer nach ihm fragt.
struct ToterProxy : QNetworkProxyFactory {
    explicit ToterProxy(int *n) : fragen(n) {}
    QList<QNetworkProxy> queryProxy(const QNetworkProxyQuery &) override
    {
        ++*fragen;
        return {QNetworkProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), 1)};
    }
    int *fragen;
};

// Eigene Adresse im Netz. Loopback taugt für Proxy-Prüfungen nicht: Qt
// umgeht dort jeden Proxy von selbst.
QHostAddress eigeneNetzadresse()
{
    for (const QNetworkInterface &n : QNetworkInterface::allInterfaces())
        if (n.flags().testFlag(QNetworkInterface::IsUp) && n.flags().testFlag(QNetworkInterface::IsRunning))
            for (const QNetworkAddressEntry &e : n.addressEntries())
                if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.ip().isLoopback() && !e.ip().isLinkLocal())
                    return e.ip();
    return {};
}

// Stufe 2b: Veranstaltung mit Turnieren (IDs 1 und 2) und Meldungen.
Veranstaltung probe2b(const char *kennung, int turniere = 2, int starter = 6)
{
    Veranstaltung v = probe(kennung, "Herbstpokal");
    v.starter.clear();
    for (int i = 1; i <= starter; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul", "Probe" + std::to_string(i), {}, {}};
        s.partnerin = {"Paula", "Probe" + std::to_string(i), {}, {}};
        s.verein = {"TSC Beispiel", "LTV"};
        v.starter.push_back(s);
    }
    for (int t = 1; t <= turniere; ++t) {
        Turnier tu;
        tu.id = t;
        tu.titel = "Turnier " + std::to_string(t);
        tu.startgruppe = "Hgr.";
        tu.startklasse = "D";
        tu.turnierart = "Standard";
        tu.taenze = {"LW", "TG", "QS"};
        tu.datum = "2027-03-14";
        for (int i = 1; i <= starter; ++i)
            if ((i + t) % 3 != 0 || starter < 10)
                tu.meldungen.push_back({i, 100 * t + i, Meldestatus::Regulaer, Anwesenheit::Offen, 0, {}, Sonderstart::Keine});
        v.turniere.push_back(tu);
    }
    return v;
}

// Ein Rechner wie das Hauptfenster: Arbeitsstand, Übernahme vom Netz
// (gehaltene Turniere bleiben lokal), am Hauptrechner: fremde Turniere
// übernehmen und speichern.
struct Platz {
    Netzbetrieb *b = nullptr;
    Veranstaltung v;
    QString datei;
    int gespeichert = 0;

    void alsHauptrechner()
    {
        b->setzeArbeitsquelle([this] { return &v; });
        QObject::connect(b, &Netzbetrieb::starterEmpfangen, b, [this](const Starter &s) {
            if (!findeStarter(v, s.id))
                v.starter.push_back(s);
        });
        QObject::connect(b, &Netzbetrieb::netzstandGeaendert, b, [this](const Netzstand &n) { v.netz = n; });
        QObject::connect(b, &Netzbetrieb::turnierEmpfangen, b, [this](const Turnier &t, const QString &) {
            for (Turnier &x : v.turniere)
                if (x.id == t.id)
                    x = t;
            if (!datei.isEmpty() && speichere(v, datei))
                ++gespeichert;
            b->standGeaendert(); // wie Hauptfenster::bearbeitet
        });
        QObject::connect(b, &Netzbetrieb::teamEmpfangen, b, [this](const Starter &team, const Teamaenderung &a) { // wie Hauptfenster::uebernehmeTeam
            uebernimmTeamaenderung(v, team, a);
            b->standGeaendert();
        });
        // Kopf-Ausschnitt eines Sperrinhabers (2026-12-21): wie NetzAnbindung.
        QObject::connect(b, &Netzbetrieb::kopfteilEmpfangen, b,
                         [this](const QString &bereich, const QJsonObject &teil, const QString &,
                                const QString &vonKennung) {
                             QSet<int> gesperrt;
                             for (const netz::Sperre &s : b->sperren())
                                 if (s.turnier > 0 && s.inhaber != vonKennung)
                                     gesperrt.insert(s.turnier);
                             if (!wendeKopfteilAn(v, bereich, teil, gesperrt))
                                 return;
                             if (!datei.isEmpty() && speichere(v, datei))
                                 ++gespeichert;
                             b->standGeaendert();
                         });
        // Startgeld: wie NetzAnbindung (buchen, speichern, verteilen).
        QObject::connect(b, &Netzbetrieb::zahlungEmpfangen, b, [this](const Zahlung &z, const QString &) {
            bool neu = false;
            if (!bucheZahlung(v, z, &neu).empty() || !neu)
                return;
            if (!datei.isEmpty() && speichere(v, datei))
                ++gespeichert;
            b->standGeaendert();
        });
        // Check-in: wie Hauptfenster::bucheCheckin.
        QObject::connect(b, &Netzbetrieb::checkinEmpfangen, b, [this](const Checkinbuchung &c, const QString &) {
            if (!bucheCheckin(v, c).empty())
                return;
            if (!datei.isEmpty() && speichere(v, datei))
                ++gespeichert;
            b->standGeaendert();
        });
    }
    void alsArbeitsplatz()
    {
        b->setzeArbeitsquelle([this] { return &v; });
        QObject::connect(b, &Netzbetrieb::laufenderStand, b, [this](const Turnier &t, const QList<Starter> &neu) {
            for (const Starter &s : neu)
                if (!findeStarter(v, s.id))
                    v.starter.push_back(s);
            if (Turnier *x = turnier(t.id))
                *x = t;
        });
        QObject::connect(b, &Netzbetrieb::teamEmpfangen, b, [this](const Starter &team, const Teamaenderung &a) { // wie Hauptfenster::uebernehmeTeam
            uebernimmTeamaenderung(v, team, a);
        });
        QObject::connect(b, &Netzbetrieb::checkinEintragen, b, [this](int id, const Checkinbuchung &c) {
            if (Turnier *t = turnier(id))
                trageCheckinEin(*t, c);
        });
        QObject::connect(b, &Netzbetrieb::veranstaltungEmpfangen, b, [this](const Veranstaltung &neu) {
            Veranstaltung m = neu;
            for (Turnier &t : m.turniere)
                if (b->haeltSperre(t.id) || b->nichtUebertragen() > 0)
                    for (const Turnier &alt : v.turniere)
                        if (alt.id == t.id && b->haeltSperre(t.id))
                            t = alt;
            // Gehaltene Kopf-Ausschnitte bleiben aus dem Arbeitsstand (2026-12-21).
            QSet<int> bekannt;
            for (const Turnier &t : m.turniere)
                bekannt.insert(t.id);
            for (const QString &k : {kSperreVeranstaltung, kSperreFlaechen, kSperreTurniere})
                if (b->haeltBereich(k) && b->nichtUebertragen() > 0)
                    wendeKopfteilAn(m, k, kopfteil(v, k, bekannt));
            v = m;
            b->arbeitsstandUebernommen();
        });
    }
    bool bereich(const QString &k)
    {
        QSignalSpy s(b, &Netzbetrieb::bereichErgebnis);
        b->bereichAnfordern(k);
        if (s.isEmpty() && !s.wait(3000))
            return false;
        return s.last().at(1).toBool();
    }
    Turnier *turnier(int id)
    {
        for (Turnier &t : v.turniere)
            if (t.id == id)
                return &t;
        return nullptr;
    }
    bool sperre(int id)
    {
        QSignalSpy s(b, &Netzbetrieb::sperreErgebnis);
        b->sperreAnfordern(id);
        if (s.isEmpty() && !s.wait(3000))
            return false;
        return s.first().at(1).toBool();
    }
};

std::optional<Netzziel> finde(const Netzbetrieb *b, const QString &kennung)
{
    for (const Netzziel &z : b->gefunden())
        if (z.kennung == kennung)
            return z;
    return std::nullopt;
}

} // namespace

class TestNetzbetrieb : public QObject {
    Q_OBJECT
private slots:
    // ---------------------------------------------------------------- Stufe 2b

    // Gemeinsamer Aufbau: Hauptrechner + zwei Arbeitsplätze, verbunden.
    static bool aufbau(Feld &f, Platz &hr, Platz &a1, Platz &a2, Veranstaltung v)
    {
        hr.b = f.neu(QStringLiteral("HR"));
        a1.b = f.neu(QStringLiteral("AP1"));
        a2.b = f.neu(QStringLiteral("AP2"));
        hr.v = std::move(v);
        hr.datei = f.dir.filePath(QStringLiteral("hr.turnier.json"));
        hr.alsHauptrechner();
        a1.alsArbeitsplatz();
        a2.alsArbeitsplatz();
        if (hr.b->bereitstellen([&hr] { return &hr.v; }) != Netzbetrieb::Bereitstellung::Ok)
            return false;
        const QString kennung = QString::fromStdString(hr.v.kennung);
        for (Platz *p : {&a1, &a2}) {
            if (!QTest::qWaitFor([&] { return finde(p->b, kennung).has_value(); }, 3000))
                return false;
            if (p->b->verbinden(*finde(p->b, kennung)) != Netzbetrieb::Verbinden::Ok)
                return false;
            if (!QTest::qWaitFor([&] { return p->b->empfangen().has_value() && p->b->ampel() == netz::Ampelfarbe::Gruen; }, 5000))
                return false;
        }
        // Alle Plätze laufen hier in einem Thread: Während a2 einen großen Stand entpackt, schweigt auch a1 und gilt nach
        // den kurzen Testzeiten (rotAbMs) als getrennt. Erst weiter, wenn beide wieder verbunden sind.
        if (!QTest::qWaitFor([&] { return a1.b->ampel() == netz::Ampelfarbe::Gruen && a2.b->ampel() == netz::Ampelfarbe::Gruen; }, 5000))
            return false;
        return a1.v.turniere.size() == hr.v.turniere.size() && a2.v.turniere.size() == hr.v.turniere.size();
    }

    // „Problem melden“ holt die Protokolle der anderen Rechner, in beide Richtungen.
    void protokolleDerAnderenRechner()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-diagnose")));
        for (Platz *p : {&hr, &a1, &a2})
            p->b->setzeDiagnosequelle([p, &hr] { return QByteArray(p == &hr ? "Hauptrechner" : "Arbeitsplatz"); });
        for (Platz *p : {&hr, &a1}) {
            const bool haupt = p == &hr;
            QSignalSpy da(p->b, &Netzbetrieb::diagnoseEmpfangen);
            QCOMPARE(p->b->frageDiagnose(7), haupt ? 2 : 1);
            QTRY_COMPARE_WITH_TIMEOUT(da.size(), haupt ? 2 : 1, 3000);
            QCOMPARE(da[0][0].toULongLong(), 7ULL);
            QVERIFY(!da[0][1].toString().isEmpty());
            QCOMPARE(da[0][2].toByteArray(), QByteArray(haupt ? "Arbeitsplatz" : "Hauptrechner"));
        }
    }

    void sperreHolenAbgebenAbgelehnt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s1")));
        QVERIFY(a1.sperre(1));
        QVERIFY(a1.b->haeltSperre(1));
        // Zweiter Arbeitsplatz und Hauptrechner: abgelehnt, mit Rechnername.
        QSignalSpy s2(a2.b, &Netzbetrieb::sperreErgebnis);
        a2.b->sperreAnfordern(1);
        QTRY_COMPARE_WITH_TIMEOUT(s2.size(), 1, 3000);
        QVERIFY(!s2.first().at(1).toBool());
        QCOMPARE(s2.first().at(2).toString(), QStringLiteral("AP1"));
        QVERIFY(!hr.sperre(1));
        QTRY_COMPARE_WITH_TIMEOUT(a2.b->sperreBei(1), QStringLiteral("AP1"), 3000);
        QCOMPARE(hr.b->sperreBei(1), QStringLiteral("AP1"));
        QVERIFY(hr.b->statusText().contains(QStringLiteral("1 Turnier")));
        bool zeile = false;
        for (const auto &r : hr.b->rechnerliste())
            zeile = zeile || (r.name == QStringLiteral("AP1") && r.zustand.contains(QStringLiteral("Turnier 1")));
        QVERIFY(zeile);
        // Der Hauptrechner braucht die Sperre auch selbst (anderes Turnier).
        QVERIFY(hr.sperre(2));
        QVERIFY(!a1.sperre(2));
        // Abgeben: dann bekommt sie der andere.
        a1.b->sperreFreigeben(1);
        QVERIFY(!a1.b->haeltSperre(1));
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperreBei(1).isEmpty(), 3000);
        QVERIFY(a2.sperre(1));
        hr.b->sperreFreigeben(2);
        QVERIFY(a1.sperre(2));
    }

    void aenderungVomArbeitsplatzKommtAnUndWirdGespeichert()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s2")));
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->titel = "Turnier 1 – Endrunde";
        a1.turnier(1)->meldungen.front().anwesenheit = Anwesenheit::Anwesend;
        a1.b->turnierBearbeitet(1);
        QCOMPARE(a1.b->nichtUebertragen(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->titel == "Turnier 1 – Endrunde", 5000);
        QCOMPARE(hr.turnier(1)->meldungen.front().anwesenheit, Anwesenheit::Anwesend);
        QVERIFY(hr.gespeichert >= 1);
        Veranstaltung geladen;
        QVERIFY(lade(hr.datei, geladen));
        QCOMPARE(geladen.turniere.front().titel, std::string("Turnier 1 – Endrunde"));
        // Zweiter Arbeitsplatz sieht sie; der Absender bekommt die Bestätigung.
        QTRY_VERIFY_WITH_TIMEOUT(a2.turnier(1)->titel == "Turnier 1 – Endrunde", 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        // Kein Echo: der Hauptrechner stellt das Turnier nicht noch einmal ein.
        QTest::qWait(600);
        int turnierAenderungen = 0;
        for (const auto &a : hr.b->knoten()->protokoll()->aenderungen())
            turnierAenderungen += a.bereich == QLatin1String("turnier:1");
        QCOMPARE(turnierAenderungen, 1);
    }

    // R2-ESV-8, R2-WS-3, ESV-1: Die Merker liegen am Turnier; vom Arbeitsplatz kommen sie an, ohne als Stammdaten zu gelten.
    void esvUndWdsfMerkerVomArbeitsplatz()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-merker")));
        QVERIFY(a1.sperre(1));
        QSignalSpy verworfen(a1.b, &Netzbetrieb::stammdatenVerworfen);
        a1.turnier(1)->ablauf.esvErstellt = a1.turnier(1)->ablauf.esvAngenommen = true;
        a1.turnier(1)->ablauf.wdsfHochgeladen = "offen";
        a1.turnier(1)->meldungen.front().abmeldungAusEsv = true;
        a1.turnier(1)->esvWettbewerbsart = "SoloMaennlich"; // Kennung der ESV (SD-1, 2027-01-01)
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        for (Platz *p : {&hr, &a2}) {
            QTRY_VERIFY_WITH_TIMEOUT(p->turnier(1)->ablauf.esvAngenommen, 5000);
            QCOMPARE(p->turnier(1)->ablauf.wdsfHochgeladen, std::string("offen"));
            QVERIFY(p->turnier(1)->meldungen.front().abmeldungAusEsv);
            QCOMPARE(p->turnier(1)->esvWettbewerbsart, std::string("SoloMaennlich"));
        }
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        QCOMPARE(verworfen.size(), 0);
        Veranstaltung geladen;
        QVERIFY(lade(hr.datei, geladen));
        QVERIFY(geladen.turniere.front().ablauf.esvAngenommen && geladen.turniere.front().meldungen.front().abmeldungAusEsv);
        QCOMPARE(geladen.turniere.front().ablauf.wdsfHochgeladen, std::string("offen"));
        QCOMPARE(geladen.turniere.front().esvWettbewerbsart, std::string("SoloMaennlich"));
    }

    // Hoffnungsrunde vom Arbeitsplatz: Alle Rechner kennen die direkt Qualifizierten, die Datei bekommt Format 4.
    void hoffnungsrundeKommtUeberallAn()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-hoffnung")));
        QVERIFY(a1.sperre(1));
        Runde vor, hoffnung;
        vor.art = Rundenart::Vorrunde;
        vor.startnummern = {101, 102, 103, 104, 105, 106};
        vor.schnitt = 2;
        hoffnung.art = Rundenart::Zwischenrunde;
        hoffnung.startnummern = {103, 104, 105, 106};
        hoffnung.zuQualifizieren = 2;
        hoffnung.direktWeiter = {101, 102};
        a1.turnier(1)->runden = {vor, hoffnung};
        a1.b->turnierBearbeitet(1);
        for (Platz *p : {&hr, &a2}) {
            QTRY_VERIFY_WITH_TIMEOUT(p->turnier(1)->runden.size() == 2, 5000);
            QCOMPARE(p->turnier(1)->runden[1].direktWeiter, (std::vector<int>{101, 102}));
        }
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        QFile datei(hr.datei);
        QVERIFY(datei.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("format")).toInt(), kFormatHoffnungsrunde);
        // Zurückgenommen: wieder das bisherige Format.
        a1.turnier(1)->runden.pop_back();
        a1.b->turnierBearbeitet(1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->runden.size() == 1 && a2.turnier(1)->runden.size() == 1, 5000);
        Veranstaltung geladen;
        QVERIFY(lade(hr.datei, geladen));
        QVERIFY(geladen.turniere.front().runden.front().direktWeiter.empty());
    }

    // TAF-Turnier am Arbeitsplatz: Verband und Hoffnungsrunde kommen heil zurück, auch in einer gesicherten Eingabe;
    // ein Turnier des DTV daneben bleibt eines.
    void tafTurnierMitHoffnungsrundeAmArbeitsplatz()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-taf");
        v.turniere[0].verband = "TAF";
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QCOMPARE(a1.turnier(1)->verband, std::string("TAF"));
        QVERIFY(a1.sperre(1));
        Runde vor, hoffnung;
        vor.art = Rundenart::Vorrunde;
        vor.startnummern = {101, 102, 103, 104, 105, 106};
        vor.schnitt = 2;
        hoffnung.art = Rundenart::Zwischenrunde;
        hoffnung.phase = "hoffnungsrunde";
        hoffnung.startnummern = {103, 104, 105, 106};
        hoffnung.zuQualifizieren = 2;
        hoffnung.direktWeiter = {101, 102};
        a1.turnier(1)->runden = {vor, hoffnung};
        a1.b->turnierBearbeitet(1);
        for (Platz *p : {&hr, &a2}) {
            QTRY_VERIFY_WITH_TIMEOUT(p->turnier(1)->runden.size() == 2, 5000);
            QCOMPARE(turnierNachJson(*p->turnier(1)), turnierNachJson(*a1.turnier(1)));
            QCOMPARE(p->turnier(1)->verband, std::string("TAF"));
            QVERIFY(p->turnier(2)->verband.empty());
        }
        Veranstaltung geladen;
        QTRY_VERIFY_WITH_TIMEOUT(lade(hr.datei, geladen) && nachJson(geladen)["format"].toInt() == kFormatTaf, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        // Abgelehnte Eingabe: Der gesicherte Stand trägt beide Felder.
        QSignalSpy abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        const QJsonObject huelle{{QStringLiteral("t"), turnierNachJson(*a1.turnier(1))}};
        a1.b->knoten()->auftrag(QStringLiteral("turnier:1"), qCompress(QJsonDocument(huelle).toJson()), 0);
        QTRY_COMPARE_WITH_TIMEOUT(abgelehnt.size(), 1, 5000);
        const QJsonObject stand = leseGesicherteEingabe(abgelehnt[0][2].toString()).stand;
        QCOMPARE(stand["verband"].toString(), QStringLiteral("TAF"));
        QCOMPARE(stand["runden"].toArray()[1].toObject()["direktWeiter"].toArray().size(), 2);
    }

    void veralteteAenderungWirdAbgelehnt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s3")));
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->titel = "erste Fassung";
        a1.b->turnierBearbeitet(1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->titel == "erste Fassung" && a1.b->nichtUebertragen() == 0, 5000);
        // Auftrag mit veraltetem erwartetem Stand (wie ein nach langer Zeit
        // nachgereichter): abgelehnt, gemeldet und gesichert.
        QSignalSpy abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        QJsonObject huelle{{QStringLiteral("t"), QJsonObject{{QStringLiteral("id"), 1}, {QStringLiteral("titel"), QStringLiteral("alt")}}}};
        a1.b->knoten()->auftrag(QStringLiteral("turnier:1"), qCompress(QJsonDocument(huelle).toJson()), 0);
        QTRY_COMPARE_WITH_TIMEOUT(abgelehnt.size(), 1, 3000);
        QVERIFY(abgelehnt.first().at(1).toString().contains(QStringLiteral("inzwischen")));
        QVERIFY(QFile::exists(abgelehnt.first().at(2).toString()));
        QCOMPARE(hr.turnier(1)->titel, std::string("erste Fassung"));
    }

    void zweiTurniereGleichzeitigOhneVerlust()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s4")));
        QVERIFY(a1.sperre(1));
        QVERIFY(a2.sperre(2));
        // Viele schnelle Eingaben an beiden Plätzen (je höchstens ein Auftrag
        // unterwegs, dazwischen zusammengefasst).
        for (int i = 1; i <= 15; ++i) {
            a1.turnier(1)->uhrzeit = QStringLiteral("10:%1").arg(i, 2, 10, QLatin1Char('0')).toStdString();
            a1.b->turnierBearbeitet(1);
            a2.turnier(2)->uhrzeit = QStringLiteral("14:%1").arg(i, 2, 10, QLatin1Char('0')).toStdString();
            a2.b->turnierBearbeitet(2);
            if (i % 4 == 0) {
                a1.b->standJetztSenden();
                a2.b->standJetztSenden();
            }
            QTest::qWait(20);
        }
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->uhrzeit == "10:15" && hr.turnier(2)->uhrzeit == "14:15", 8000);
        QTRY_VERIFY_WITH_TIMEOUT(a1.turnier(2)->uhrzeit == "14:15" && a2.turnier(1)->uhrzeit == "10:15", 5000);
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->nichtUebertragen() == 0 && a2.b->nichtUebertragen() == 0, 3000);
        QVERIFY(hr.b->knoten()->abgelehnt().isEmpty());
    }

    // Eine Turniersperre verfällt nicht, nur die Turnierleitung löst sie.
    void turniersperreUeberstehtVerbindungsverlust()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s5")));
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().size() == 1 && hr.b->sperren().first().haengend, 3000);
        QTest::qWait(1500); // weit über die Frist der Kopfsperren hinaus
        QVERIFY(!a2.sperre(1));
        QCOMPARE(a2.b->sperreBei(1), QStringLiteral("AP1"));
        QVERIFY(hr.b->sperreAufheben(1));
        QVERIFY(a2.sperre(1));
        // AP1 kommt zurück: Sperre ist vergeben -> klare Meldung.
        QSignalSpy verloren(a1.b, &Netzbetrieb::sperreVerloren);
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        QTRY_COMPARE_WITH_TIMEOUT(verloren.size(), 1, 5000);
        const auto meldung = verloren.first();
        QCOMPARE(meldung.at(0).toInt(), 1);
        QVERIFY(meldung.at(1).toString().contains(QStringLiteral("AP2")));
        QVERIFY(meldung.at(2).toString().isEmpty()); // AP1 hatte keine offenen Eingaben.
        QVERIFY(!a1.b->haeltSperre(1));
        QCOMPARE(a1.b->sperreBei(1), QStringLiteral("AP2"));
        QCOMPARE(a1.b->nichtUebertragen(), 0);
        // Die Sperrmeldung kommt über das Signal. Der Status zeigt wieder die Verbindung.
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->ampel(), netz::Ampelfarbe::Gruen, 3000);
        QVERIFY(a1.b->statusText().contains(QStringLiteral("Hauptrechner „HR“")));
    }

    // Sperre einer Seite bei einer Unterbrechung verfallen, der Hauptrechner ändert dieselben Daten und gibt sie frei: Der
    // Arbeitsplatz bekommt die Sperre nicht still zurück, seine nächste Eingabe überschriebe das sonst. Befund R5-NP-1.
    void rueckkehrNachGeaendertenFlaechen_data()
    {
        QTest::addColumn<bool>("geaendert");
        QTest::addColumn<bool>("mitEingabe");
        QTest::newRow("geaendert") << true << false;
        QTest::newRow("geaendert, Eingabe ohne Netz") << true << true;
        QTest::newRow("unveraendert") << false << false;
        QTest::newRow("unveraendert, Eingabe ohne Netz") << false << true;
    }
    void rueckkehrNachGeaendertenFlaechen()
    {
        QFETCH(bool, geaendert);
        QFETCH(bool, mitEingabe);
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r5np1")));
        QVERIFY(a1.bereich(kSperreFlaechen));
        const auto setze = [](Platz &p, std::vector<std::string> namen) {
            p.v.flaechen.clear();
            for (const std::string &n : namen)
                p.v.flaechen.push_back({static_cast<int>(p.v.flaechen.size()) + 1, n, "Parkett", 20, 14, "Halle"});
        };
        setze(a1, {"AP"});
        a1.b->kopfBearbeitet(kSperreFlaechen);
        QTRY_VERIFY_WITH_TIMEOUT(hr.v.flaechen.size() == 1 && a1.b->nichtUebertragen() == 0, 5000);
        QSignalSpy verloren(a1.b, &Netzbetrieb::bereichVerloren);
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000); // verfallen
        QVERIFY(hr.bereich(kSperreFlaechen));
        if (geaendert)
            setze(hr, {"HR-berichtigt", "HR-neu"});
        hr.b->kopfBearbeitet(kSperreFlaechen);
        hr.b->bereichFreigeben(kSperreFlaechen);
        QVERIFY(hr.b->sperren().isEmpty());
        if (mitEingabe) {
            setze(a1, {"AP-weiter"});
            a1.b->kopfBearbeitet(kSperreFlaechen);
        }
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->kannBuchen(), 5000);
        if (geaendert)
            QTRY_COMPARE_WITH_TIMEOUT(verloren.size(), 1, 5000);
        QTest::qWait(500);
        setze(a1, {"AP-weiter"}); // die Seite zeigt weiter den eigenen Stand
        a1.b->kopfBearbeitet(kSperreFlaechen);
        a1.b->standJetztSenden();
        if (!geaendert) {
            QTRY_VERIFY_WITH_TIMEOUT(hr.v.flaechen.size() == 1 && hr.v.flaechen[0].kuerzel == "AP-weiter", 5000);
            QVERIFY(a1.b->haeltBereich(kSperreFlaechen));
            QCOMPARE(verloren.size(), 0);
            return;
        }
        QTest::qWait(500);
        QCOMPARE(hr.v.flaechen.size(), size_t(2));
        QCOMPARE(hr.v.flaechen[1].kuerzel, std::string("HR-neu"));
        QVERIFY(!a1.b->haeltBereich(kSperreFlaechen));
        QCOMPARE(verloren.size(), 1);
        QCOMPARE(QFile::exists(verloren[0][2].toString()), mitEingabe); // die eigene Eingabe liegt in der Prüfliste
    }

    // Ohne Verbindung und ohne beschreibbare Platte: Die Warnung kommt beim Arbeiten, und beim Beenden heißt es nicht
    // „gesichert“. Befund R5-NP-2.
    void eingabeLaesstSichNichtSichern()
    {
        for (const bool gesperrt : {false, true}) {
            Feld f;
            Platz hr, a1, a2;
            QVERIFY(aufbau(f, hr, a1, a2, probe2b(gesperrt ? "kennung-r5np2" : "kennung-r5np2b")));
            QVERIFY(a1.sperre(1));
            QVERIFY(a1.bereich(kSperreFlaechen));
            a1.b->knoten()->setzeNetzUnterbrochen(true);
            QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 5000);
            // Gewöhnliche Dateien an der Stelle der Ordner: Schreiben scheitert auf jedem System, auch als root.
            const QDir ordner(f.dir.filePath(QStringLiteral("AP1")));
            if (gesperrt)
                for (const char *name : {"laufend", "nicht-uebertragen"}) {
                    QDir(ordner.filePath(QLatin1String(name))).removeRecursively();
                    QFile sperre(ordner.filePath(QLatin1String(name)));
                    QVERIFY(sperre.open(QIODevice::WriteOnly));
                }
            a1.turnier(1)->titel = "ohne Netz";
            a1.b->turnierBearbeitet(1);
            a1.v.flaechen.push_back({1, "A", "Parkett", 20, 14, "ohne Netz"});
            a1.b->kopfBearbeitet(kSperreFlaechen);
            a1.b->standJetztSenden();
            QCOMPARE(a1.b->ungesichert(1), gesperrt);
            QCOMPARE(a1.b->ungesichertes(), gesperrt);
            QSignalSpy verloren(a1.b, &Netzbetrieb::sperreVerloren);
            QSignalSpy flaechen(a1.b, &Netzbetrieb::bereichVerloren);
            a1.b->beenden(QString());
            QVERIFY(std::any_of(flaechen.cbegin(), flaechen.cend(), [&](const QList<QVariant> &x) {
                return x[0].toString() == kSperreFlaechen && x[1].toString().contains(QStringLiteral("ist verloren")) == gesperrt
                       && x[2].toString().isEmpty() == gesperrt;
            }));
            QCOMPARE(verloren.size(), 1);
            const QString text = verloren[0][1].toString();
            QCOMPARE(text.contains(QStringLiteral("nicht speichern und ist verloren")), gesperrt);
            QCOMPARE(text.contains(QStringLiteral("Rechner gesichert")), !gesperrt);
        }
    }

    // Bleibt das Programm offen, kommt die Eingabe nach der Rückkehr des Netzes an, und die Warnung verschwindet.
    void ungesicherteEingabeKommtSpaeterAn()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r5np2c")));
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 5000);
        const QDir ordner(f.dir.filePath(QStringLiteral("AP1")));
        QDir(ordner.filePath(QStringLiteral("laufend"))).removeRecursively();
        QFile sperre(ordner.filePath(QStringLiteral("laufend")));
        QVERIFY(sperre.open(QIODevice::WriteOnly));
        a1.turnier(1)->titel = "ohne Netz";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QVERIFY(a1.b->ungesichert(1));
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("ohne Netz"), 8000);
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->ungesichertes(), 5000);
    }

    // Sperre von Hand gelöst, am Hauptrechner Startnummern neu vergeben, Arbeitsplatz kommt zurück und
    // bearbeitet weiter: Die neuen Nummern bleiben, eine offene Eingabe ist gesichert.
    void rueckkehrNachNummernvergabe()
    {
        for (const bool mitEingabe : {false, true}) {
            Feld f;
            Platz hr, a1, a2;
            QVERIFY(aufbau(f, hr, a1, a2, probe2b(mitEingabe ? "kennung-n2" : "kennung-n1")));
            QVERIFY(a1.sperre(1));
            QSignalSpy verloren(a1.b, &Netzbetrieb::sperreVerloren);
            QSignalSpy abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
            a1.b->knoten()->setzeNetzUnterbrochen(true);
            QVERIFY(hr.b->sperreAufheben(1));
            hr.v.startnummernModus = StartnummernModus::JeTag;
            hr.v.startnummernWdsfZuerst = true;
            QVERIFY(vergebeStartnummern(hr.v).fehler.empty());
            const int neu = hr.turnier(1)->meldungen[0].startnummer;
            QVERIFY(neu != 101);
            hr.b->standGeaendert();
            hr.b->standJetztSenden();
            if (mitEingabe) {
                a1.turnier(1)->titel = "ohne Netz";
                a1.b->turnierBearbeitet(1);
                a1.b->standJetztSenden();
            }
            a1.b->knoten()->setzeNetzUnterbrochen(false);
            QTRY_COMPARE_WITH_TIMEOUT(verloren.size() + abgelehnt.size(), 1, 5000);
            QVERIFY(!a1.b->haeltSperre(1));
            if (mitEingabe)
                QVERIFY(QFile::exists((abgelehnt.isEmpty() ? verloren : abgelehnt).first().at(2).toString()));
            QTRY_COMPARE_WITH_TIMEOUT(a1.b->empfangen()->turniere[0].meldungen[0].startnummer, neu, 3000);
            QVERIFY(a1.b->empfangen()->startnummernModus == StartnummernModus::JeTag);
            QVERIFY(a1.b->empfangen()->startnummernWdsfZuerst);
            // Neu geholt: weiter mit dem Stand des Hauptrechners.
            QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 3000);
            a1.v = *a1.b->empfangen();
            QVERIFY(a1.sperre(1));
            a1.turnier(1)->titel = "danach";
            a1.b->turnierBearbeitet(1);
            QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->titel == "danach", 5000);
            QCOMPARE(hr.turnier(1)->meldungen[0].startnummer, neu);
        }
    }

    void sperreAmHauptrechnerAufheben()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s6")));
        QVERIFY(a1.sperre(1));
        QSignalSpy verloren(a1.b, &Netzbetrieb::sperreVerloren);
        QVERIFY(!a1.b->sperreAufheben(1)); // nur am Hauptrechner
        QVERIFY(hr.b->sperreAufheben(1));  // auch eine aktive (Oberfläche fragt vorher)
        QTRY_COMPARE_WITH_TIMEOUT(verloren.size(), 1, 3000);
        QVERIFY(verloren.first().at(2).toString().isEmpty()); // nichts offen
        QVERIFY(a2.sperre(1));
    }

    void wiederverbindenMitUngesendeterEingabe()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s7")));
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        a1.turnier(1)->titel = "ohne Netz erfasst";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QCOMPARE(a1.b->nichtUebertragen(), 1);
        QVERIFY(a1.b->statusText().contains(QStringLiteral("nicht übertragen")));
        QTest::qWait(300);
        QCOMPARE(hr.turnier(1)->titel, std::string("Turnier 1"));
        // Innerhalb der Frist zurück: Sperre erneut, dann der Ausgang.
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->titel == "ohne Netz erfasst", 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        QVERIFY(a1.b->haeltSperre(1));
        QVERIFY(hr.b->knoten()->abgelehnt().isEmpty());
        // Fenster schließen mit offener Eingabe: erst übertragen, dann frei.
        a1.turnier(1)->titel = "beim Schließen";
        a1.b->turnierBearbeitet(1);
        a1.b->sperreFreigeben(1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->titel == "beim Schließen" && hr.b->sperren().isEmpty(), 5000);
    }

    void wiederverbindenNachVergabeSichertEingabe()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s8")));
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        a1.turnier(1)->titel = "zu spät";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QVERIFY(hr.b->sperreAufheben(1));
        QVERIFY(a2.sperre(1));
        QSignalSpy abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        QSignalSpy verloren(a1.b, &Netzbetrieb::sperreVerloren);
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(abgelehnt.size() + verloren.size() >= 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(abgelehnt.size(), 1, 3000);
        const QString pfad = abgelehnt.first().at(2).toString();
        QVERIFY(QFile::exists(pfad));
        QFile d(pfad);
        QVERIFY(d.open(QIODevice::ReadOnly));
        QVERIFY(d.readAll().contains("zu spät"));
        QCOMPARE(hr.turnier(1)->titel, std::string("Turnier 1"));
        QCOMPARE(a1.b->nichtUebertragen(), 0);
    }

    // Ohne Verbindung wird weitergewertet; danach kommt alles an und steht nirgends mehr als offen.
    void ohneVerbindungWeiterarbeiten()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-o1")));
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 3000);
        for (int i = 1; i <= 3; ++i) {
            a1.turnier(1)->titel = "ohne Netz " + std::to_string(i);
            a1.b->turnierBearbeitet(1);
            a1.b->standJetztSenden();
        }
        QCOMPARE(a1.b->offeneAenderungen(1), 3);
        hr.turnier(2)->titel = "inzwischen";
        hr.b->standGeaendert();
        QTest::qWait(1500);
        QVERIFY(a1.b->haeltSperre(1));
        QCOMPARE(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).size(), 1);
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("ohne Netz 3"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->offeneAenderungen(1), 0, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(2)->titel, std::string("inzwischen"), 5000);
        QVERIFY(a1.b->haeltSperre(1));
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).isEmpty());
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).isEmpty());
    }

    // Absturz ohne Verbindung: Der neu gestartete Rechner nimmt den Stand wieder auf. Hat inzwischen ein
    // anderer das Turnier übernommen, liegt er in der Prüfliste.
    void absturzOhneVerbindung()
    {
        for (const bool uebernommen : {false, true}) {
            Feld f;
            Platz hr, a1, a2, neu;
            Veranstaltung v = probe2b(uebernommen ? "kennung-o3" : "kennung-o2");
            v.startnummernModus = StartnummernModus::JeTurnier;
            QVERIFY(aufbau(f, hr, a1, a2, v));
            const QString id = a1.b->einstellungen().rechnerKennung;
            QVERIFY(a1.sperre(1));
            a1.b->knoten()->setzeNetzUnterbrochen(true);
            Starter s;
            s.id = 4711;
            s.partner = {"Nora", "Nachgemeldet", {}, {}};
            a1.v.starter.push_back(s);
            melde(a1.v, *a1.turnier(1), s.id);
            a1.turnier(1)->titel = "vor dem Absturz";
            a1.b->turnierBearbeitet(1);
            a1.b->standJetztSenden();
            // Absturz: Die Datei bleibt, wie sie ist; beenden() liefe beim ordentlichen Ende.
            const QDir laufend(f.dir.filePath(QStringLiteral("AP1/laufend")));
            QCOMPARE(laufend.entryList(QDir::Files).size(), 1);
            const QString datei = laufend.filePath(laufend.entryList(QDir::Files).first());
            QCOMPARE(QFile::permissions(datei) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
            QVERIFY(QFile::copy(datei, f.dir.filePath(QStringLiteral("absturz.json"))));
            std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == a1.b; });
            QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).removeRecursively();
            QVERIFY(QDir().mkpath(laufend.path()));
            QFile::remove(datei);
            QVERIFY(QFile::copy(f.dir.filePath(QStringLiteral("absturz.json")), datei));
            if (uebernommen) {
                QVERIFY(hr.b->sperreAufheben(1));
                QVERIFY(a2.sperre(1));
            }
            neu.b = f.neu(QStringLiteral("AP1"), false, id);
            QVERIFY(neu.b);
            neu.alsArbeitsplatz();
            QSignalSpy erledigt(neu.b, &Netzbetrieb::laufendErledigt);
            const QString kennung = QString::fromStdString(hr.v.kennung);
            QTRY_VERIFY_WITH_TIMEOUT(finde(neu.b, kennung).has_value(), 3000);
            QCOMPARE(neu.b->verbinden(*finde(neu.b, kennung)), Netzbetrieb::Verbinden::Ok);
            QTRY_COMPARE_WITH_TIMEOUT(erledigt.size(), 1, 8000);
            QVERIFY(!QFile::exists(datei) || !uebernommen);
            const QString gesichert = erledigt.first().at(1).toString();
            if (uebernommen) {
                const GesicherteEingabe e = leseGesicherteEingabe(gesichert);
                QVERIFY(e.lesbar());
                Veranstaltung ziel = hr.v;
                QVERIFY(wendeGesicherteEingabeAn(ziel, e, {}));
                QCOMPARE(ziel.turniere.front().titel, std::string("vor dem Absturz"));
                QVERIFY(findeStarter(ziel, 4711));
                QCOMPARE(hr.turnier(1)->titel, std::string("Turnier 1"));
                QCOMPARE(hr.b->sperreBei(1), QStringLiteral("AP2"));
            } else {
                QVERIFY(gesichert.isEmpty());
                QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("vor dem Absturz"), 5000);
                QVERIFY(findeStarter(hr.v, 4711) && meldungVon(*hr.turnier(1), 4711));
                QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000); // kein Fenster offen: wieder frei
                QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(datei), 3000);
                QTRY_VERIFY_WITH_TIMEOUT(findeStarter(a2.v, 4711) != nullptr, 5000);
            }
        }
    }

    // Der Hauptrechner startet neu, während ein Arbeitsplatz ein Turnier führt: Es bleibt belegt.
    void turniersperreUeberstehtNeustartDesHauptrechners()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-o4")));
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        QTRY_COMPARE_WITH_TIMEOUT(hr.b->sperren().size(), 1, 3000);
        const Netzeinstellungen e = hr.b->einstellungen();
        QCOMPARE(e.turniersperren.value(QStringLiteral("kennung-o4")).value(QStringLiteral("liste")).toArray().size(), 1);
        e.speichern(); // im Test hält der Betrieb seine Einstellungen nur im Speicher
        const Veranstaltung v = hr.v;
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        neu.b = f.neu(QStringLiteral("HR"));
        neu.v = v;
        neu.alsHauptrechner();
        QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }), Netzbetrieb::Bereitstellung::Ok);
        QCOMPARE(neu.b->sperren().size(), 1);
        QCOMPARE(neu.b->sperreBei(1), QStringLiteral("AP1"));
        QVERIFY(!neu.sperre(1));
    }

    // Eigene, bestätigte Eingaben bleiben am Arbeitsplatz sichtbar, wenn das Turnier zu ist oder am
    // Hauptrechner freigegeben wurde; wieder geöffnet, überschreibt er nichts mit altem Stand.
    void eigenerStandBleibtNachDemFreigeben()
    {
        for (const bool vonHand : {false, true}) {
            Feld f;
            Platz hr, a1, a2;
            QVERIFY(aufbau(f, hr, a1, a2, probe2b(vonHand ? "kennung-e2" : "kennung-e1")));
            QVERIFY(a1.sperre(1));
            a1.turnier(1)->titel = "gewertet";
            a1.b->turnierBearbeitet(1);
            QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("gewertet"), 5000);
            QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
            if (vonHand)
                QVERIFY(hr.b->sperreAufheben(1));
            else
                a1.b->sperreFreigeben(1);
            QTRY_VERIFY_WITH_TIMEOUT(!a1.b->haeltSperre(1) && hr.b->sperren().isEmpty(), 3000);
            a1.b->zeigeEmpfangenes();
            QCOMPARE(a1.turnier(1)->titel, std::string("gewertet"));
            QVERIFY(a2.sperre(2)); // ein anderer ändert etwas anderes
            a2.turnier(2)->titel = "nebenan";
            a2.b->turnierBearbeitet(2);
            QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(2)->titel, std::string("nebenan"), 5000);
            QCOMPARE(a1.turnier(1)->titel, std::string("gewertet"));
            a1.turnier(1)->titel = "aus Versehen alt"; // selbst dann gilt beim Übernehmen der Stand des Hauptrechners
            QVERIFY(a1.sperre(1));
            QCOMPARE(a1.turnier(1)->titel, std::string("gewertet"));
        }
    }

    // Hauptrechner startet neu, nachdem er Eingaben bestätigt hat: Was seither gewertet wurde, kommt an.
    void neustartDesHauptrechnersNachBestaetigung()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-n1")));
        QVERIFY(a1.sperre(1));
        for (const char *t : {"eins", "zwei"}) {
            a1.turnier(1)->titel = t;
            a1.b->turnierBearbeitet(1);
            QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string(t), 5000);
        }
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        const QString id = hr.b->einstellungen().rechnerKennung;
        hr.b->einstellungen().speichern();
        neu.v = hr.v;
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        a1.turnier(1)->titel = "während des Neustarts";
        a1.b->turnierBearbeitet(1);
        QTest::qWait(600);
        neu.b = f.neu(QStringLiteral("HR"), false, id);
        QVERIFY(neu.b);
        neu.alsHauptrechner();
        QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(neu.turnier(1)->titel, std::string("während des Neustarts"), 15000);
        // Unter neuer Adresse meldet er sich neu an; das Turnierfenster fordert dann wieder an (Selbsttest), hier der Test.
        QVERIFY(a1.b->haeltSperre(1) || a1.sperre(1));
        a1.turnier(1)->titel = "danach";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(neu.turnier(1)->titel, std::string("danach"), 5000);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).entryList(QDir::Files).isEmpty());
    }

    // Der Hauptrechner fällt aus, danach ist eine ältere Sicherung geöffnet, an ihm selbst oder an einem Ersatzrechner:
    // Was dem Arbeitsplatz schon bestätigt war, geht nicht verloren, es liegt in der Prüfliste. Auch wenn der neue das Turnier
    // schon selbst geöffnet hat („offen“).
    void bestaetigtesUeberstehtAeltereSicherung()
    {
        for (const bool ersatz : {false, true})
            for (const char *stand : {"aktuell", "älter", "anders", "offen"}) {
                qInfo("Fall: %s, Stand %s", ersatz ? "Ersatzrechner" : "derselbe Rechner", stand);
                Feld f;
                Platz hr, a1, a2, neu;
                QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s1")));
                const Veranstaltung sicherung = hr.v;
                QVERIFY(a1.sperre(1));
                a1.turnier(1)->titel = "gewertet";
                a1.b->turnierBearbeitet(1);
                QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("gewertet"), 5000);
                QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
                const QString id = ersatz ? QString() : hr.b->einstellungen().rechnerKennung;
                hr.b->einstellungen().speichern();
                const bool anders = std::string(stand) == "anders";
                neu.v = std::string(stand) == "aktuell" ? hr.v : sicherung;
                if (anders)
                    neu.turnier(1)->titel = "anders";
                std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
                QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 10000);
                if (ersatz) // von Hand getrennt und am Ersatzrechner neu verbunden
                    a1.b->beenden();
                neu.b = f.neu(ersatz ? QStringLiteral("Ersatz") : QStringLiteral("HR"), false, id);
                QVERIFY(neu.b);
                neu.alsHauptrechner();
                QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }, ersatz), Netzbetrieb::Bereitstellung::Ok);
                if (std::string(stand) == "offen") {
                    if (!ersatz) // derselbe Rechner kennt die Sperre des Arbeitsplatzes noch
                        QVERIFY(neu.b->sperreAufheben(1));
                    QVERIFY(neu.sperre(1));
                }
                if (ersatz) {
                    const QString kennung = QStringLiteral("kennung-s1");
                    QTRY_VERIFY_WITH_TIMEOUT(finde(a1.b, kennung).has_value() && finde(a1.b, kennung)->hauptrechner == neu.b->einstellungen().rechnerKennung, 8000);
                    QCOMPARE(a1.b->verbinden(*finde(a1.b, kennung)), Netzbetrieb::Verbinden::Ok);
                }
                QTRY_VERIFY_WITH_TIMEOUT(a1.b->kannBuchen(), 15000);
                const bool pruefliste = std::string(stand) != "aktuell";
                const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
                QTRY_COMPARE_WITH_TIMEOUT(liste.entryList(QDir::Files).size(), pruefliste ? 1 : 0, 8000);
                QTRY_COMPARE_WITH_TIMEOUT(neu.turnier(1)->titel, std::string(anders ? "anders" : pruefliste ? "Turnier 1" : "gewertet"), 8000);
                QTRY_VERIFY_WITH_TIMEOUT(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).isEmpty(), 8000);
                QTest::qWait(500); // auch danach kommt nichts dazu
                QCOMPARE(liste.entryList(QDir::Files).size(), pruefliste ? 1 : 0);
            }
    }

    // Ein bestätigtes, am Arbeitsplatz schon geschlossenes Turnier: Fehlt es nach dem Ausfall in der Datei des neuen
    // Hauptrechners, liegt der letzte Stand in der Prüfliste. Hat dort nur jemand weitergearbeitet, ist nichts zu melden.
    void geschlossenesTurnierUndAeltereFassung()
    {
        for (const bool ersatz : {false, true})
            for (const char *stand : {"aktuell", "weiter", "älter"}) {
                qInfo("Fall: %s, Stand %s", ersatz ? "Ersatzrechner" : "derselbe Rechner", stand);
                Feld f;
                Platz hr, a1, a2, neu;
                QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s3")));
                const Veranstaltung sicherung = hr.v;
                QVERIFY(a1.sperre(1));
                a1.turnier(1)->titel = "gewertet";
                a1.b->turnierBearbeitet(1);
                QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("gewertet"), 5000);
                QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
                a1.b->sperreFreigeben(1);
                const QDir merk(f.dir.filePath(QStringLiteral("AP1/bestaetigt")));
                QTRY_COMPARE_WITH_TIMEOUT(merk.entryList(QDir::Files).size(), 1, 5000);
                QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000);
                const bool aelter = std::string(stand) == "älter";
                if (std::string(stand) == "weiter") {
                    hr.turnier(1)->titel = "am Hauptrechner weiter";
                    hr.b->standGeaendert();
                    QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(1)->titel, std::string("am Hauptrechner weiter"), 5000);
                    QVERIFY(speichere(hr.v, hr.datei));
                }
                const QString id = ersatz ? QString() : hr.b->einstellungen().rechnerKennung;
                hr.b->einstellungen().speichern();
                if (aelter)
                    neu.v = sicherung;
                else
                    QVERIFY(lade(hr.datei, neu.v)); // der Netzstand kommt aus der Datei
                std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
                QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 10000);
                if (ersatz)
                    a1.b->beenden();
                QSignalSpy fehlt(a1.b, &Netzbetrieb::bestaetigtesFehlt);
                neu.b = f.neu(ersatz ? QStringLiteral("Ersatz") : QStringLiteral("HR"), false, id);
                QVERIFY(neu.b);
                neu.alsHauptrechner();
                QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }, ersatz), Netzbetrieb::Bereitstellung::Ok);
                if (ersatz) {
                    const QString kennung = QStringLiteral("kennung-s3");
                    QTRY_VERIFY_WITH_TIMEOUT(finde(a1.b, kennung).has_value() && finde(a1.b, kennung)->hauptrechner == neu.b->einstellungen().rechnerKennung, 8000);
                    QCOMPARE(a1.b->verbinden(*finde(a1.b, kennung)), Netzbetrieb::Verbinden::Ok);
                }
                QTRY_VERIFY_WITH_TIMEOUT(a1.b->kannBuchen(), 15000);
                const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
                QTRY_COMPARE_WITH_TIMEOUT(fehlt.size(), aelter ? 1 : 0, 8000);
                QTest::qWait(500);
                QCOMPARE(fehlt.size(), aelter ? 1 : 0);
                QCOMPARE(liste.entryList(QDir::Files).size(), aelter ? 1 : 0);
                QCOMPARE(merk.entryList(QDir::Files).size(), aelter ? 0 : 1);
                if (aelter) {
                    const GesicherteEingabe e = leseGesicherteEingabe(liste.filePath(liste.entryList(QDir::Files).first()));
                    QCOMPARE(e.stand.value(QStringLiteral("titel")).toString(), QStringLiteral("gewertet"));
                }
            }
    }

    static void neueRunde(Platz &hr, int turnier, Rundenart art = Rundenart::Zwischenrunde)
    {
        Runde r;
        r.art = art;
        for (const Meldung &m : hr.turnier(turnier)->meldungen)
            r.startnummern.push_back(m.startnummer);
        hr.turnier(turnier)->runden.push_back(r);
        hr.b->standGeaendert();
    }
    static std::size_t runden(Platz &p, int turnier) { return p.turnier(turnier) ? p.turnier(turnier)->runden.size() : 0; }

    // R2-GV-1: Ein Turnier wird am Hauptrechner geführt, kein Arbeitsplatz hat es bearbeitet. Der Ersatzrechner öffnet eine alte
    // Kopie: Jeder Arbeitsplatz hatte schon mehr und sagt es. Danach zurück zum neueren Stand: nichts zu melden.
    void amHauptrechnerGefuehrtesTurnierUndAlteKopie()
    {
        for (const bool vonHand : {true, false})
            for (const bool mitVorrunde : {true, false}) { // Stand der Kopie: schon einmal gesehen, oder von vor dem Verbinden
                qInfo("Fall: %s, Kopie %s", vonHand ? "von Hand neu verbunden" : "folgt von selbst", mitVorrunde ? "gesehen" : "unbekannt");
                Feld f;
                Platz hr, a1, a2, neu, wieder;
                Veranstaltung v = probe2b("kennung-r2gv1");
                Veranstaltung kopie = v;
                kopie.turniere[0].titel = "Turnier 1 (früher)";
                QVERIFY(aufbau(f, hr, a1, a2, v));
                neueRunde(hr, 1, Rundenart::Vorrunde);
                QTRY_COMPARE_WITH_TIMEOUT(runden(a1, 1), std::size_t(1), 5000);
                if (mitVorrunde)
                    kopie = hr.v;
                for (std::size_t n = 2; n <= 3; ++n) {
                    neueRunde(hr, 1);
                    QTRY_VERIFY_WITH_TIMEOUT(runden(a1, 1) == n && runden(a2, 1) == n, 5000);
                }
                const Veranstaltung neuer = hr.v;
                QSignalSpy s1(a1.b, &Netzbetrieb::aeltererStandEmpfangen), s2(a2.b, &Netzbetrieb::aeltererStandEmpfangen);
                const auto wechsle = [&](Platz &alt, Platz &zu, const Veranstaltung &stand, const char *name) {
                    zu.v = stand;
                    std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == alt.b; });
                    if (!QTest::qWaitFor([&] { return !a1.b->kannBuchen(); }, 10000))
                        return false;
                    if (vonHand)
                        a1.b->beenden();
                    zu.b = f.neu(QString::fromLatin1(name));
                    zu.alsHauptrechner();
                    if (zu.b->bereitstellen([&zu] { return &zu.v; }, true) != Netzbetrieb::Bereitstellung::Ok)
                        return false;
                    const QString kennung = QString::fromStdString(stand.kennung), ich = zu.b->einstellungen().rechnerKennung;
                    if (vonHand
                        && (!QTest::qWaitFor([&] { return finde(a1.b, kennung) && finde(a1.b, kennung)->hauptrechner == ich; }, 8000)
                            || a1.b->verbinden(*finde(a1.b, kennung)) != Netzbetrieb::Verbinden::Ok))
                        return false;
                    return QTest::qWaitFor([&] {
                        return a1.b->kannBuchen() && a2.b->kannBuchen() && a1.b->empfangen() && a1.b->knoten()->verbindung()->rechnerHauptrechner() == ich;
                    }, 15000);
                };
                QVERIFY(wechsle(hr, neu, kopie, "Ersatz"));
                QTRY_COMPARE_WITH_TIMEOUT(s1.size(), 1, 8000);
                QTRY_COMPARE_WITH_TIMEOUT(s2.size(), 1, 8000);
                QCOMPARE(s1.first().first().toStringList(), QStringList{QStringLiteral("Turnier 1")}); // Turnier 2 ist gleich
                QTRY_COMPARE_WITH_TIMEOUT(runden(a1, 1), kopie.turniere[0].runden.size(), 5000);
                const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
                QCOMPARE(liste.entryList(QDir::Files).size(), 1);
                const GesicherteEingabe e = leseGesicherteEingabe(liste.filePath(liste.entryList(QDir::Files).first()));
                QCOMPARE(e.stand.value(QStringLiteral("runden")).toArray().size(), 3);
                QCOMPARE(e.starter.size(), 6);
                QCOMPARE(prueflisteHindernis(neu.v, e), QString());
                Veranstaltung probe = neu.v;
                QVERIFY(wendeGesicherteEingabeAn(probe, e));
                QCOMPARE(probe.turniere[0].runden.size(), std::size_t(3));

                QVERIFY(wechsle(neu, wieder, neuer, "Zweiter"));
                QTRY_COMPARE_WITH_TIMEOUT(runden(a1, 1), std::size_t(3), 8000);
                QTest::qWait(500);
                QCOMPARE(s1.size(), 1);
                QCOMPARE(liste.entryList(QDir::Files).size(), 1);
            }
    }

    // Zwei Turniere gibt es in der alten Kopie noch gar nicht: Sie liegen so in der Prüfliste, dass sie sich wieder anlegen lassen.
    void inAlterKopieFehlendeTurniere()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2gv1b", 3)));
        Veranstaltung kopie = hr.v;
        kopie.turniere.resize(1);
        for (int id : {2, 3}) {
            neueRunde(hr, id, Rundenart::Vorrunde);
            QTRY_COMPARE_WITH_TIMEOUT(runden(a1, id), std::size_t(1), 5000);
        }
        QSignalSpy s(a1.b, &Netzbetrieb::aeltererStandEmpfangen);
        QVERIFY(startetNeu(f, hr, neu, a1, kopie, [] {}));
        QTRY_COMPARE_WITH_TIMEOUT(s.size(), 1, 8000);
        QCOMPARE(s.first().first().toStringList(), (QStringList{QStringLiteral("Turnier 2"), QStringLiteral("Turnier 3")}));
        const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
        QCOMPARE(liste.entryList(QDir::Files).size(), 1);
        const GesicherteEingabe e = leseGesicherteEingabe(liste.filePath(liste.entryList(QDir::Files).first()));
        QCOMPARE(e.bereich, kSperreTurniere);
        QVERIFY(wendeGesicherteEingabeAn(kopie, e));
        QCOMPARE(kopie.turniere.size(), std::size_t(3));
        QVERIFY(kopie.turniere[1].runden.size() == 1 && kopie.turniere[2].runden.size() == 1);
    }

    // Kein Fehlalarm: neue Bereitstellung mit demselben oder weiterem Stand, und eine Runde, die der Hauptrechner vor den Augen
    // der Arbeitsplätze zurückgenommen hat.
    void neueBereitstellungOhneAelterenStand()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2gv1c")));
        for (std::size_t n = 1; n <= 2; ++n) {
            neueRunde(hr, 1);
            QTRY_COMPARE_WITH_TIMEOUT(runden(a1, 1), n, 5000);
        }
        QSignalSpy s(a1.b, &Netzbetrieb::aeltererStandEmpfangen);
        const auto neuBereit = [&] {
            const quint64 vorher = a1.b->knoten()->verbindung()->amtszeitHauptrechner();
            hr.b->standErsetzt();
            return QTest::qWaitFor([&] { return a1.b->kannBuchen() && a1.b->knoten()->verbindung()->amtszeitHauptrechner() > vorher; }, 15000);
        };
        QVERIFY(neuBereit());
        hr.turnier(1)->runden.pop_back();
        hr.b->standGeaendert();
        QTRY_COMPARE_WITH_TIMEOUT(runden(a1, 1), std::size_t(1), 5000);
        QVERIFY(neuBereit());
        Veranstaltung weiter = hr.v;
        weiter.turniere[0].runden.push_back(weiter.turniere[0].runden[0]);
        QVERIFY(startetNeu(f, hr, neu, a1, weiter, [] {}));
        QTRY_COMPARE_WITH_TIMEOUT(runden(a1, 1), std::size_t(2), 8000);
        QTest::qWait(500);
        QCOMPARE(s.size(), 0);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).entryList(QDir::Files).isEmpty());
    }

    // Was ein älterer Stand ist: weniger Zettel, nicht mehr abgeschlossen, oder gleich weit in einer früheren Fassung.
    void aeltererStandOhneWenigerRunden_data()
    {
        QTest::addColumn<int>("art");
        QTest::newRow("weniger Zettel") << 0;
        QTest::newRow("nicht mehr abgeschlossen") << 1;
        QTest::newRow("gleich weit, frühere Fassung") << 2;
    }
    void aeltererStandOhneWenigerRunden()
    {
        QFETCH(int, art);
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2gv1d")));
        neueRunde(hr, 1, Rundenart::Vorrunde);
        QTRY_COMPARE_WITH_TIMEOUT(runden(a1, 1), std::size_t(1), 5000);
        Veranstaltung kopie = hr.v;
        if (art < 2) // so hat sie der Arbeitsplatz nie gesehen, es zählt allein, wie weit sie ist
            kopie.turniere[0].titel = "Turnier 1 (Kopie)";
        if (art == 0)
            hr.turnier(1)->runden[0].erfassteZettel = {5};
        else if (art == 1)
            hr.turnier(1)->ablauf.zustand = Ablaufzustand::Abgeschlossen;
        else
            hr.turnier(1)->runden[0].startnummern.pop_back();
        const Veranstaltung neuer = hr.v;
        hr.b->standGeaendert();
        const auto da = [&](const Veranstaltung &v) {
            return QTest::qWaitFor([&] { return a1.turnier(1) && turnierNachJson(*a1.turnier(1)) == turnierNachJson(v.turniere[0]) && a1.b->kannBuchen(); }, 15000);
        };
        QVERIFY(da(neuer));
        QSignalSpy s(a1.b, &Netzbetrieb::aeltererStandEmpfangen);
        hr.v = kopie;
        hr.b->standErsetzt();
        QVERIFY(da(kopie));
        QTRY_COMPARE_WITH_TIMEOUT(s.size(), 1, 5000);
        const auto l = gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1")));
        QCOMPARE(l.size(), 1);
        QCOMPARE(l.first().stand, turnierNachJson(neuer.turniere[0]));
    }

    // Der Hauptrechner fällt aus, ein Arbeitsplatz wird im selben Programmlauf selbst Hauptrechner und öffnet eine alte Kopie:
    // Was er schon hatte, kommt in seine Prüfliste, gleich wer es eingegeben hat. Mit dem neueren Stand gibt es nichts zu melden.
    void arbeitsplatzWirdErsatzrechner_data()
    {
        QTest::addColumn<bool>("alt");
        QTest::newRow("alte Kopie") << true;
        QTest::newRow("neuer Stand") << false;
    }
    void arbeitsplatzWirdErsatzrechner()
    {
        QFETCH(bool, alt);
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2gv1e", 3)));
        const Veranstaltung kopie = hr.v;
        neueRunde(hr, 1, Rundenart::Vorrunde);
        QVERIFY(bucheZahlung(hr.v, zahlung("z-hr", 2, 1500)).empty());
        hr.v.flaechen = {{1, "A", "Parkett", 20, 14, "Halle 1"}};
        hr.b->standGeaendert();
        QVERIFY(a1.sperre(2));
        a1.turnier(2)->titel = "hier geführt";
        a1.b->turnierBearbeitet(2);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(2)->titel, std::string("hier geführt"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        a1.b->sperreFreigeben(2);
        QVERIFY(a1.b->zahlungStellen(zahlung("z-ap", 1, 1200)));
        QVERIFY(stelle(a1, checkin("ci-ap", 1, {da(3)})));
        QTRY_VERIFY_WITH_TIMEOUT(hr.v.zahlungen.size() == 2 && a1.v.zahlungen.size() == 2 && runden(a1, 1) == 1 && stand(hr, 3, 1) == Anwesenheit::Anwesend
                                     && stand(a1, 3, 1) == Anwesenheit::Anwesend && a1.b->zahlungenUnterwegs() == 0 && a1.b->checkinsUnterwegs() == 0,
                                 8000);
        const Veranstaltung neuer = hr.v;

        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 10000);
        a1.b->beenden();
        QSignalSpy aelter(a1.b, &Netzbetrieb::aeltererStandEmpfangen), eigene(a1.b, &Netzbetrieb::bestaetigtesFehlt),
            geld(a1.b, &Netzbetrieb::zahlungenFehlen), fremdesGeld(a1.b, &Netzbetrieb::empfangeneZahlungenFehlen),
            checkins(a1.b, &Netzbetrieb::checkinsFehlen), kopfteile(a1.b, &Netzbetrieb::aeltereKopfteileEmpfangen);
        Platz neu;
        neu.b = a1.b;
        neu.v = alt ? kopie : neuer;
        neu.alsHauptrechner();
        QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }, true), Netzbetrieb::Bereitstellung::Ok);
        const auto l = gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1")));
        if (!alt) {
            QCOMPARE(l.size(), 0);
            QCOMPARE(aelter.size() + eigene.size() + geld.size() + fremdesGeld.size() + checkins.size() + kopfteile.size(), 0);
            return;
        }
        QCOMPARE(aelter.size(), 1);
        QCOMPARE(aelter[0][0].toStringList(), QStringList{QStringLiteral("Turnier 1")});
        QCOMPARE(eigene.size(), 1);
        QCOMPARE(eigene[0][0].value<QList<int>>(), QList<int>{2});
        QCOMPARE(geld.size(), 1);
        QCOMPARE(fremdesGeld.size(), 1);
        QCOMPARE(checkins.size(), 1);
        QCOMPARE(kopfteile.size(), 1);
        QCOMPARE(kopfteile[0][0].toStringList(), QStringList{kSperreFlaechen});
        QMap<QString, GesicherteEingabe> je;
        for (const GesicherteEingabe &e : l) {
            QVERIFY2(e.lesbar(), qPrintable(e.fehler));
            QCOMPARE(prueflisteHindernis(neu.v, e), QString());
            je.insert(e.bereich, e);
        }
        QCOMPARE(l.size(), 5);
        QCOMPARE(je.size(), 5);
        QVERIFY(wendeGesicherteEingabeAn(neu.v, je.value(kSperreFlaechen)));
        QCOMPARE(neu.v.flaechen.size(), size_t(1));
        QVERIFY(wendeGesicherteEingabeAn(neu.v, je.value(netz::turnierSperrbereich(1))));
        QVERIFY(wendeGesicherteEingabeAn(neu.v, je.value(netz::turnierSperrbereich(2))));
        QCOMPARE(runden(neu, 1), std::size_t(1));
        QCOMPARE(neu.turnier(2)->titel, std::string("hier geführt"));
        QCOMPARE(offeneZahlungen(neu.v, je.value(kPruefStartgeld)).zahlungen.size(), 2);
        QCOMPARE(offeneCheckins(neu.v, je.value(kPruefCheckin)).buchungen.size(), 1);

        // Einmal gesagt genügt: neu bereitgestellt, etwa nach dem absichtlichen Wiederherstellen einer Sicherung.
        neu.v = kopie;
        neu.b->standErsetzt();
        QCOMPARE(neu.b->modus(), Netzbetrieb::Modus::Hauptrechner);
        QCOMPARE(gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))).size(), 5);
        QCOMPARE(aelter.size() + geld.size() + fremdesGeld.size() + kopfteile.size(), 4);
    }

    // Der Vergleich gilt nur derselben Veranstaltung, auch wenn der Rechner zwischendurch eine andere bereitgestellt hat.
    void ersatzrechnerNachAndererVeranstaltung()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2gv1f")));
        const Veranstaltung kopie = hr.v;
        neueRunde(hr, 1, Rundenart::Vorrunde);
        QTRY_COMPARE_WITH_TIMEOUT(runden(a1, 1), std::size_t(1), 5000);
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 10000);
        a1.b->beenden();
        QSignalSpy aelter(a1.b, &Netzbetrieb::aeltererStandEmpfangen);
        Platz neu;
        neu.b = a1.b;
        neu.v = probe2b("kennung-andere");
        neu.alsHauptrechner();
        QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }, true), Netzbetrieb::Bereitstellung::Ok);
        QCOMPARE(aelter.size(), 0);
        neu.b->beenden();
        neu.v = kopie;
        QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }, true), Netzbetrieb::Bereitstellung::Ok);
        QCOMPARE(aelter.size(), 1);
    }

    // Am Hauptrechner kassiert, dann dort eine alte Kopie geöffnet: Jeder Arbeitsplatz hatte die Buchungen empfangen und legt die
    // fehlenden in die Prüfliste. Zahlung und Rücknahme, die beide fehlen, heben sich auf.
    void amHauptrechnerGebuchteZahlungenUndAlteKopie()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2gv1g")));
        const auto buche = [&](const Zahlung &z) { return bucheZahlung(hr.v, z).empty(); };
        const auto zurueck = [&](const char *kennung, const char *neu) {
            return ruecknahmeVon(*findeZahlung(hr.v, kennung), neu, "2027-03-14T09:40:00", "HR", "kasse");
        };
        QVERIFY(buche(zahlung("z-alt", 1, 1200)) && buche(zahlung("z-alt2", 2, 1200)));
        hr.b->standGeaendert();
        const Veranstaltung kopie = hr.v;
        QVERIFY(buche(zahlung("z-neu", 3, 1500)) && buche(zahlung("z-storniert", 4, 1500)));
        QVERIFY(buche(zurueck("z-storniert", "r-storniert")) && buche(zurueck("z-alt2", "r-alt2")));
        // R2-KW-5: Eine Teilerstattung hebt ihre Zahlung nicht auf, beide fehlen und gehören in die Prüfliste.
        QVERIFY(buche(zahlung("z-teil", 1, 1500)));
        Zahlung teil = zurueck("z-teil", "r-teil");
        teil.betrag = -500;
        QVERIFY(buche(teil));
        hr.b->standGeaendert();
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.zahlungen.size(), std::size_t(8), 5000);
        QVERIFY(QTest::qWaitFor([&] { return a1.b->kannBuchen(); }, 5000));
        QVERIFY(a1.b->zahlungStellen(zahlung("z-ap", 5, 1500))); // hier kassiert, am Hauptrechner storniert
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.zahlungen.size(), std::size_t(9), 5000);
        QVERIFY(buche(zurueck("z-ap", "r-ap")));
        hr.b->standGeaendert();
        QTRY_VERIFY_WITH_TIMEOUT(a1.v.zahlungen.size() == 10 && a2.v.zahlungen.size() == 10, 5000);
        const Veranstaltung neuer = hr.v;

        QSignalSpy eigene(a1.b, &Netzbetrieb::zahlungenFehlen), s1(a1.b, &Netzbetrieb::empfangeneZahlungenFehlen),
            s2(a2.b, &Netzbetrieb::empfangeneZahlungenFehlen);
        hr.v = kopie;
        hr.b->standErsetzt();
        QTRY_VERIFY_WITH_TIMEOUT(s1.size() == 1 && s2.size() == 1, 15000);
        QCOMPARE(s1[0][0].toInt(), 4);
        QCOMPARE(eigene.size(), 0);
        for (const char *name : {"AP1", "AP2"}) {
            const auto l = gesicherteEingaben(f.dir.filePath(QString::fromLatin1(name)));
            QCOMPARE(l.size(), 1);
            QCOMPARE(l.first().bereich, kPruefStartgeld);
            const Zahlungsnachtrag n = offeneZahlungen(hr.v, l.first());
            QVERIFY(n.hindernisse.isEmpty());
            QStringList kennungen;
            for (const Zahlung &z : n.zahlungen)
                kennungen << QString::fromStdString(z.kennung);
            kennungen.sort();
            QCOMPARE(kennungen, (QStringList{QStringLiteral("r-alt2"), QStringLiteral("r-teil"), QStringLiteral("z-neu"), QStringLiteral("z-teil")}));
        }
        // Zurück zum neueren Stand und noch einmal zur Kopie: Der Eintrag liegt schon da, kein zweiter.
        hr.v = neuer;
        hr.b->standErsetzt();
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.zahlungen.size(), std::size_t(10), 15000);
        hr.v = kopie;
        hr.b->standErsetzt();
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.zahlungen.size(), std::size_t(2), 15000);
        QTest::qWait(300);
        QCOMPARE(s1.size(), 1);
        QCOMPARE(gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))).size(), 1);
    }

    // Der Platz folgt dem neu gestarteten Hauptrechner und bucht im selben Augenblick: Er hat noch den Stand des alten. Abgelehnt
    // mit Grund, danach geht es, und nichts davon gilt als „fehlt am Hauptrechner“.
    void buchungGleichNachDemWiederanmelden()
    {
        Feld f;
        f.hauptPort = freierPort();
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2gv1h")));
        QSignalSpy geld(a1.b, &Netzbetrieb::zahlungenFehlen), fremd(a1.b, &Netzbetrieb::empfangeneZahlungenFehlen), checkins(a1.b, &Netzbetrieb::checkinsFehlen);
        std::optional<bool> gezahlt, eingecheckt;
        QString grundZahlung, grundCheckin;
        QVERIFY(startetNeu(f, hr, neu, a1, hr.v, [&] {
            connect(a1.b->knoten()->verbindung(), &netz::ArbeitsplatzVerbindung::angemeldetGeaendert, a1.b, [&](bool da) {
                if (!da || gezahlt)
                    return;
                gezahlt = a1.b->zahlungStellen(zahlung("z-sofort", 1, 1200), &grundZahlung);
                eingecheckt = a1.b->checkinStellen(checkin("ci-sofort", 2, {TestNetzbetrieb::da(1)}), &grundCheckin);
            });
        }));
        QVERIFY(gezahlt && eingecheckt);
        QVERIFY(!*gezahlt && grundZahlung.contains(QStringLiteral("nicht gebucht")));
        QVERIFY(!*eingecheckt && grundCheckin.contains(QStringLiteral("nichts gespeichert")));
        QVERIFY(QTest::qWaitFor([&] { return a1.b->kannBuchen(); }, 5000));
        QVERIFY(a1.b->zahlungStellen(zahlung("z-sofort", 1, 1200)));
        QVERIFY(stelle(a1, checkin("ci-sofort", 2, {da(1)})));
        QTRY_VERIFY_WITH_TIMEOUT(neu.v.zahlungen.size() == 1 && stand(neu, 1, 2) == Anwesenheit::Anwesend && a1.v.zahlungen.size() == 1, 8000);
        QTest::qWait(300);
        QCOMPARE(geld.size() + fremd.size() + checkins.size(), 0);
        QVERIFY(gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))).isEmpty());
    }

    // Vom neuen Hauptrechner bestätigt, bevor sein erster Stand hier angewandt ist (ein Dialog hält die Übernahme auf): Die
    // Buchung fehlt in diesem Stand, ist dort aber gebucht.
    void bestaetigtVorDemErstenStandIstKeinVerlust()
    {
        Feld f;
        f.hauptPort = freierPort();
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2gv1i")));
        bool dialog = false;
        a1.b->setzeAufschub([&] { return dialog; });
        QSignalSpy geld(a1.b, &Netzbetrieb::zahlungenFehlen), gebucht(a1.b, &Netzbetrieb::zahlungBestaetigt);
        QVERIFY(startetNeu(f, hr, neu, a1, hr.v, [&] { dialog = true; }));
        disconnect(neu.b, &Netzbetrieb::zahlungEmpfangen, nullptr, nullptr); // der nächste Stand mit der Buchung lässt auf sich warten
        QVERIFY(a1.b->zahlungStellen(zahlung("z-dialog", 1, 1200)));
        QTRY_COMPARE_WITH_TIMEOUT(gebucht.size(), 1, 5000);
        dialog = false;
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->zahlungenUnterwegs(), 0, 5000);
        QTest::qWait(800);
        QCOMPARE(geld.size(), 0);
    }

    // A, B, wieder A: Die Sicherung dazwischen kennt von AP1 denselben Inhalt, aber einen früheren Auftrag. Das Zurückgehen
    // auf B fällt trotzdem auf.
    void rueckkehrZuFruehererFassungFaelltAuf()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-aba")));
        const auto setze = [&hr](Platz &p, const char *titel) {
            if (!p.sperre(1))
                return false;
            p.turnier(1)->titel = titel;
            p.b->turnierBearbeitet(1);
            if (!QTest::qWaitFor([&] { return hr.turnier(1)->titel == titel && p.b->nichtUebertragen() == 0; }, 5000))
                return false;
            p.b->sperreFreigeben(1);
            return QTest::qWaitFor([&] { return hr.b->sperren().isEmpty(); }, 5000);
        };
        QVERIFY(setze(a1, "A"));
        QVERIFY(setze(a2, "B"));
        const Veranstaltung sicherung = hr.v;
        QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(1)->titel, std::string("B"), 5000);
        QVERIFY(setze(a1, "A"));
        QSignalSpy fehlt(a1.b, &Netzbetrieb::bestaetigtesFehlt), fehltNicht(a2.b, &Netzbetrieb::bestaetigtesFehlt);
        QVERIFY(startetNeu(f, hr, neu, a1, sicherung, [] {}));
        QTRY_COMPARE_WITH_TIMEOUT(fehlt.size(), 1, 8000);
        QTRY_VERIFY_WITH_TIMEOUT(a2.b->kannBuchen(), 15000);
        QTest::qWait(500);
        QCOMPARE(fehltNicht.size(), 0); // B gilt ja
    }

    // Der Hauptrechner fällt aus und startet am selben Port (wie im Programm) mit dem Stand `v`.
    static bool startetNeu(Feld &f, Platz &hr, Platz &neu, Platz &ap, const Veranstaltung &v, const std::function<void()> &waehrenddessen)
    {
        const QString id = hr.b->einstellungen().rechnerKennung;
        hr.b->einstellungen().speichern();
        neu.v = v;
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        if (!QTest::qWaitFor([&] { return !ap.b->kannBuchen(); }, 10000))
            return false;
        waehrenddessen();
        neu.b = f.neu(QStringLiteral("HR"), false, id);
        if (!neu.b)
            return false;
        neu.alsHauptrechner();
        return neu.b->bereitstellen([&neu] { return &neu.v; }) == Netzbetrieb::Bereitstellung::Ok
               && QTest::qWaitFor([&] { return ap.b->kannBuchen(); }, 15000);
    }

    // Stammdaten und Flächen sind bestätigt, danach ist am Hauptrechner eine ältere Fassung geöffnet: Der letzte Stand liegt mit
    // Meldung in der Prüfliste, gleich wer ihn eingegeben hat und ob das Programm am Arbeitsplatz inzwischen neu gestartet ist.
    // Hat der Hauptrechner diesen Stand oder ist er schon weiter, gibt es nichts zu melden.
    void stammdatenUndFlaechenNachAeltererFassung_data()
    {
        QTest::addColumn<QString>("bereich");
        QTest::addColumn<bool>("amHauptrechner");
        QTest::addColumn<bool>("apNeu");
        QTest::addColumn<QString>("stand");
        for (const QString &b : {kSperreVeranstaltung, kSperreFlaechen})
            for (const bool hr : {false, true})
                for (const bool apNeu : {false, true})
                    for (const char *stand : {"älter", "aktuell", "weiter"})
                        QTest::addRow("%s, %s, %s, %s", qPrintable(b), hr ? "am Hauptrechner" : "am Arbeitsplatz", apNeu ? "Neustart" : "läuft weiter", stand)
                            << b << hr << apNeu << QString::fromUtf8(stand);
    }
    void stammdatenUndFlaechenNachAeltererFassung()
    {
        QFETCH(QString, bereich);
        QFETCH(bool, amHauptrechner);
        QFETCH(bool, apNeu);
        QFETCH(QString, stand);
        const QString kennung = QStringLiteral("kennung-kopf-alt");
        Feld f;
        f.hauptPort = freierPort();
        Platz hr, a1, a2, neu, a1neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-kopf-alt")));
        const Veranstaltung sicherung = hr.v;
        const auto aendere = [&bereich](Veranstaltung &v, const char *text) {
            if (bereich == kSperreVeranstaltung)
                v.ausrichter.name = text;
            else
                v.flaechen = {{1, "A", "Parkett", 20, 14, text}};
        };
        if (amHauptrechner) {
            aendere(hr.v, "Halle 1");
            hr.b->standGeaendert();
        } else {
            QVERIFY(a1.bereich(bereich));
            aendere(a1.v, "Halle 1");
            a1.b->kopfBearbeitet(bereich);
            QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
            a1.b->bereichFreigeben(bereich);
        }
        const QJsonObject soll = kopfteil(hr.v, bereich);
        QTRY_VERIFY_WITH_TIMEOUT(kopfteil(hr.v, bereich) != kopfteil(sicherung, bereich) && a1.b->empfangen()
                                     && kopfteil(*a1.b->empfangen(), bereich) == kopfteil(hr.v, bereich), 5000);
        Veranstaltung dort = stand == QStringLiteral("älter") ? sicherung : hr.v;
        if (stand == QStringLiteral("weiter"))
            aendere(dort, "Halle 2");
        Platz &ap = apNeu ? a1neu : a1;
        if (apNeu) {
            const QString id = a1.b->einstellungen().rechnerKennung;
            std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == a1.b; });
            a1neu.b = f.neu(QStringLiteral("AP1"), false, id);
            a1neu.alsArbeitsplatz();
        }
        QSignalSpy gemeldet(ap.b, &Netzbetrieb::aeltereKopfteileEmpfangen);
        QVERIFY(startetNeu(f, hr, neu, apNeu ? a2 : a1, dort, [] {}));
        if (apNeu)
            QVERIFY(verbinde(a1neu, kennung));
        QTRY_VERIFY_WITH_TIMEOUT(ap.b->empfangen() && ap.b->kannBuchen() && kopfteil(*ap.b->empfangen(), bereich) == kopfteil(dort, bereich), 8000);
        QTest::qWait(300);
        const auto l = gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1")));
        QCOMPARE(l.size(), stand == QStringLiteral("älter") ? 1 : 0);
        QCOMPARE(gemeldet.size(), l.size());
        if (l.isEmpty())
            return;
        QCOMPARE(gemeldet.first().first().toStringList(), QStringList{bereich});
        QCOMPARE(l.first().bereich, bereich);
        QCOMPARE(kopfteil(neu.v, bereich), kopfteil(sicherung, bereich)); // nichts von selbst eingetragen
        QCOMPARE(prueflisteHindernis(neu.v, l.first()), QString());
        QVERIFY(!vergleicheMitStand(neu.v, l.first()).isEmpty());
        Veranstaltung probe = neu.v;
        QVERIFY(wendeGesicherteEingabeAn(probe, l.first()));
        QCOMPARE(kopfteil(probe, bereich), soll);
        // Noch einmal dieselbe alte Fassung: kein zweiter Eintrag, keine zweite Meldung.
        const quint64 vorher = ap.b->knoten()->verbindung()->amtszeitHauptrechner();
        neu.b->standErsetzt();
        QTRY_VERIFY_WITH_TIMEOUT(ap.b->kannBuchen() && ap.b->knoten()->verbindung()->amtszeitHauptrechner() > vorher, 15000);
        QTest::qWait(300);
        QCOMPARE(gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))).size(), 1);
        QCOMPARE(gemeldet.size(), 1);
    }

    // Am Hauptrechner zurückgenommen, während der Arbeitsplatz zusah: Nach dem nächsten Start dort ist das kein älterer Stand.
    void zurueckgenommeneFlaecheIstKeinAeltererStand()
    {
        Feld f;
        f.hauptPort = freierPort();
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-kopf-zurueck")));
        hr.v.flaechen = {{1, "A", "Parkett", 20, 14, "Halle 1"}};
        hr.b->standGeaendert();
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.flaechen.size(), size_t(1), 5000);
        hr.v.flaechen.clear();
        hr.b->standGeaendert();
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.flaechen.size(), size_t(0), 5000);
        QSignalSpy gemeldet(a1.b, &Netzbetrieb::aeltereKopfteileEmpfangen);
        QVERIFY(startetNeu(f, hr, neu, a1, hr.v, [] {}));
        QTest::qWait(500);
        QCOMPARE(gemeldet.size(), 0);
        QVERIFY(gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))).isEmpty());
    }

    // Ebenso, wenn der Hauptrechner erst mit dem aktuellen Stand neu startet und die Fläche danach dort zurückgenommen wird.
    void flaecheNachNeustartZurueckgenommen()
    {
        Feld f;
        f.hauptPort = freierPort();
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-kopf-zurueck2")));
        hr.v.flaechen = {{1, "A", "Parkett", 20, 14, "Halle 1"}};
        hr.b->standGeaendert();
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.flaechen.size(), size_t(1), 5000);
        QSignalSpy gemeldet(a1.b, &Netzbetrieb::aeltereKopfteileEmpfangen);
        QVERIFY(startetNeu(f, hr, neu, a1, hr.v, [] {}));
        neu.v.flaechen.clear();
        neu.b->standGeaendert();
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.flaechen.size(), size_t(0), 5000);
        QTest::qWait(300);
        QCOMPARE(gemeldet.size(), 0);
        QVERIFY(gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))).isEmpty());
    }

    // Mit der Bestätigung ist der Stand gemerkt: Der Hauptrechner kann ausfallen, bevor er den neuen Kopf verteilt.
    void bestaetigteFlaecheSofortGemerkt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-kopf-sofort")));
        QVERIFY(a1.bereich(kSperreFlaechen));
        a1.v.flaechen = {{1, "A", "Parkett", 20, 14, "Halle 1"}};
        bool bestaetigt = false, gemerkt = false;
        connect(a1.b, &Netzbetrieb::uebertragungGeaendert, this, [&] {
            if (bestaetigt || a1.b->nichtUebertragen() > 0 || hr.v.flaechen.empty())
                return;
            bestaetigt = true;
            const QDir d(f.dir.filePath(QStringLiteral("AP1/bestaetigt")));
            for (const QString &n : d.entryList({QStringLiteral("*-kopf.json")})) {
                QFile datei(d.filePath(n));
                gemerkt = datei.open(QIODevice::ReadOnly) && datei.readAll().contains("Halle 1");
            }
        });
        a1.b->kopfBearbeitet(kSperreFlaechen);
        QTRY_VERIFY_WITH_TIMEOUT(bestaetigt, 5000);
        QVERIFY(gemerkt);
        disconnect(a1.b, &Netzbetrieb::uebertragungGeaendert, this, nullptr);
    }

    // Wie oben, aber während des Ausfalls ist das Turnierfenster wieder offen und fragt die Sperre an.
    void angefragtesTurnierUndAeltereFassung()
    {
        Feld f;
        f.hauptPort = freierPort();
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s6")));
        const Veranstaltung sicherung = hr.v;
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->titel = "gewertet";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("gewertet"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        a1.b->sperreFreigeben(1);
        QTRY_COMPARE_WITH_TIMEOUT(QDir(f.dir.filePath(QStringLiteral("AP1/bestaetigt"))).entryList(QDir::Files).size(), 1, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000);
        QSignalSpy fehlt(a1.b, &Netzbetrieb::bestaetigtesFehlt);
        QVERIFY(startetNeu(f, hr, neu, a1, sicherung, [&] { a1.b->sperreAnfordern(1); }));
        const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
        QTRY_COMPARE_WITH_TIMEOUT(liste.entryList(QDir::Files).size(), 1, 8000);
        QCOMPARE(fehlt.size(), 1);
        const GesicherteEingabe e = leseGesicherteEingabe(liste.filePath(liste.entryList(QDir::Files).first()));
        QCOMPARE(e.stand.value(QStringLiteral("titel")).toString(), QStringLiteral("gewertet"));
    }

    static bool allesBestaetigt(Platz &p)
    {
        return QTest::qWaitFor([&p] { return p.b->checkinsUnterwegs() == 0; }, 8000);
    }
    static Checkinbuchung::Eintrag setze(int turnier, Anwesenheit vorher, Anwesenheit neu)
    {
        return {turnier, vorher, neu, false, Sonderstart::Keine};
    }

    // Bestätigte Check-ins, danach öffnet der Hauptrechner einen älteren Stand: Prüfliste und Meldung, dort lassen sie
    // sich nachtragen. Was der ältere Stand schon enthält, gehört nicht dazu.
    void bestaetigteCheckinsUndAeltereFassung_data()
    {
        QTest::addColumn<bool>("neustart");
        QTest::newRow("Neustart mit Sicherung") << true;
        QTest::newRow("Stand am laufenden Hauptrechner ersetzt") << false;
    }
    void bestaetigteCheckinsUndAeltereFassung()
    {
        QFETCH(bool, neustart);
        Feld f;
        f.hauptPort = freierPort();
        Platz hr, a1, a2, neu;
        Veranstaltung v = probe2b("kennung-ci1", 2, 9);
        v.checkin.nachmeldung = Nachmeldemodus::NurEintragen;
        v.wertungsrichter.emplace_back();
        v.wertungsrichter.back().id = 77;
        v.wertungsrichter.back().kennung = "A";
        std::erase_if(v.turniere[1].meldungen, [](const Meldung &m) { return m.starterId == 9; });
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QVERIFY(stelle(a1, checkin("ci-1", 1, {da(1)})));
        QVERIFY(stelle(a1, checkin("ci-2", 2, {da(1)})));
        QVERIFY(stelle(a2, checkin("ci-3", 3, {da(1)})));
        QVERIFY(allesBestaetigt(a1) && allesBestaetigt(a2));
        const Veranstaltung sicherung = hr.v;
        QCOMPARE(sicherung.netz.checkins.size(), std::size_t(2));

        for (int s = 4; s <= 8; ++s)
            QVERIFY(stelle(a1, checkin(("ci-" + std::to_string(s)).c_str(), s, {da(1), da(2)})));
        QVERIFY(stelle(a1, checkin("ci-1b", 1, {setze(1, Anwesenheit::Anwesend, Anwesenheit::FehltEntschuldigt)})));
        QVERIFY(stelle(a1, checkin("ci-9", 9, {{2, Anwesenheit::Offen, Anwesenheit::Offen, true, Sonderstart::Keine}})));
        Checkinbuchung wr;
        wr.kennung = "ci-wr";
        wr.zeitpunkt = "2027-03-14T09:30:00";
        wr.wertungsrichterId = 77;
        wr.tag = "2027-03-14";
        QVERIFY(stelle(a1, wr));
        QVERIFY(allesBestaetigt(a1));
        QCOMPARE(wrAnwesenheit(hr.v, 77, wr.tag), WrAnwesenheit::Anwesend);
        QCOMPARE(stand(hr, 1, 1), Anwesenheit::FehltEntschuldigt);
        QVERIFY(meldungVon(hr.v.turniere[1], 9));

        QSignalSpy fehlt(a1.b, &Netzbetrieb::checkinsFehlen), fehltNicht(a2.b, &Netzbetrieb::checkinsFehlen);
        Platz *haupt = &hr;
        if (neustart) {
            QVERIFY(startetNeu(f, hr, neu, a1, sicherung, [] {}));
            haupt = &neu;
        } else {
            hr.v = sicherung;
            hr.b->standErsetzt();
        }
        QTRY_COMPARE_WITH_TIMEOUT(fehlt.size(), 1, 15000);
        QCOMPARE(fehlt[0][0].toInt(), 8);
        const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
        QCOMPARE(liste.entryList(QDir::Files).size(), 1);
        const GesicherteEingabe e = leseGesicherteEingabe(liste.filePath(liste.entryList(QDir::Files).first()));
        QVERIFY2(e.lesbar(), qPrintable(e.fehler));
        QCOMPARE(e.bereich, kPruefCheckin);
        QVERIFY(prueflisteHindernis(a1.v, e).isEmpty());
        QCOMPARE(vergleicheMitStand(a1.v, e).size(), 13); // 5 × 2, eine Änderung, eine Nachmeldung, ein Wertungsrichter
        // Nichts trägt sich von selbst ein.
        QCOMPARE(stand(*haupt, 1, 4), Anwesenheit::Offen);

        // Die ID gehört inzwischen einem anderen Paar: Dessen Check-in bliebe falsch, also nicht buchen, aber nennen.
        Veranstaltung anders = a1.v;
        findeStarter(anders, 5)->partner = {"Max", "Muster", {}, {}};
        findeStarter(anders, 5)->partnerin = {"Erika", "Muster", {}, {}};
        QCOMPARE(offeneCheckins(anders, e).hindernisse.size(), 1);
        QCOMPARE(offeneCheckins(anders, e).buchungen.size(), 11);

        const Checkinnachtrag n = offeneCheckins(a1.v, e);
        QVERIFY(n.hindernisse.isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->checkinMoeglich(), 5000);
        QSignalSpy erledigt(a1.b, &Netzbetrieb::pruefeintragErledigt);
        QVERIFY(a1.b->checkinsNachtragen(e.pfad, n.buchungen, true));
        QVERIFY(!a1.b->pruefeintragUnterwegs(e.pfad).isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(erledigt.size(), 1, 8000);
        QVERIFY2(erledigt[0][1].toBool(), qPrintable(erledigt[0][2].toString()));
        QVERIFY(liste.entryList(QDir::Files).isEmpty());
        for (int s = 4; s <= 8; ++s)
            for (int t : {1, 2})
                QCOMPARE(stand(*haupt, t, s), Anwesenheit::Anwesend);
        QCOMPARE(stand(*haupt, 1, 1), Anwesenheit::FehltEntschuldigt);
        QCOMPARE(stand(*haupt, 1, 2), Anwesenheit::Anwesend);
        QVERIFY(meldungVon(haupt->v.turniere[1], 9));
        QCOMPARE(wrAnwesenheit(haupt->v, 77, wr.tag), WrAnwesenheit::Anwesend);
        QCOMPARE(fehlt.size(), 1);
        if (!neustart) // der zweite Rechner ist sicher wieder da
            QCOMPARE(fehltNicht.size(), 0);
    }

    // Prüfrunde 2026-12-31, NP-2: Bestätigte Zahlungen und am Arbeitsplatz angelegte Turniere verschwanden ohne Meldung, wenn der
    // Hauptrechner danach eine ältere Fassung öffnete.
    void bestaetigteZahlungenUndTurniereUndAeltereFassung_data()
    {
        QTest::addColumn<bool>("neustart");
        QTest::newRow("Neustart mit Sicherung") << true;
        QTest::newRow("Stand am laufenden Hauptrechner ersetzt") << false;
    }
    void bestaetigteZahlungenUndTurniereUndAeltereFassung()
    {
        QFETCH(bool, neustart);
        Feld f;
        f.hauptPort = freierPort();
        Platz hr, a1, a2, neu;
        Veranstaltung v = probe2b("kennung-zt1");
        v.turniere[0].startgeld = 1200;
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QVERIFY(a1.b->zahlungStellen(zahlung("z-alt", 1, 1200)));
        QTRY_VERIFY_WITH_TIMEOUT(hr.v.zahlungen.size() == 1 && a1.b->zahlungenUnterwegs() == 0, 5000);
        const Veranstaltung sicherung = hr.v;
        QVERIFY(a1.b->zahlungStellen(zahlung("z-neu", 2, 1200)));
        QTRY_VERIFY_WITH_TIMEOUT(hr.v.zahlungen.size() == 2 && a1.b->zahlungenUnterwegs() == 0, 5000);
        QVERIFY(a1.bereich(kSperreTurniere));
        Turnier t;
        t.id = 77;
        t.titel = "Zusatzturnier";
        a1.v.turniere.push_back(t);
        a1.b->kopfBearbeitet(kSperreTurniere);
        a1.b->standJetztSenden();
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(77) && a1.b->nichtUebertragen() == 0, 5000);
        a1.b->bereichFreigeben(kSperreTurniere);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(kSperreTurniere).isEmpty(), 5000);

        QSignalSpy geld(a1.b, &Netzbetrieb::zahlungenFehlen), angelegt(a1.b, &Netzbetrieb::angelegteTurniereFehlen),
            andere(a2.b, &Netzbetrieb::zahlungenFehlen);
        Platz *haupt = &hr;
        if (neustart) {
            QVERIFY(startetNeu(f, hr, neu, a1, sicherung, [] {}));
            haupt = &neu;
        } else {
            hr.v = sicherung;
            hr.b->standErsetzt();
        }
        QTRY_COMPARE_WITH_TIMEOUT(geld.size(), 1, 15000);
        QCOMPARE(geld[0][0].toInt(), 1); // „z-alt“ ist ja da
        QTRY_COMPARE_WITH_TIMEOUT(angelegt.size(), 1, 5000);
        QCOMPARE(angelegt[0][0].toStringList(), QStringList{QStringLiteral("Zusatzturnier")});
        QCOMPARE(andere.size(), 0);
        QVERIFY(!haupt->turnier(77));
        QCOMPARE(haupt->v.zahlungen.size(), std::size_t(1)); // nichts trägt sich von selbst ein
        std::optional<GesicherteEingabe> ez, et;
        for (const GesicherteEingabe &e : gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1")))) {
            QVERIFY2(e.lesbar(), qPrintable(e.fehler));
            (e.bereich == kPruefStartgeld ? ez : et) = e;
        }
        QVERIFY(ez && et && et->bereich == kSperreTurniere);
        // Das Turnier lässt sich aus der Prüfliste wieder anlegen, die übrigen bleiben.
        Veranstaltung ziel = haupt->v;
        QString grund;
        QVERIFY(prueflisteHindernis(ziel, *et).isEmpty());
        QVERIFY2(wendeGesicherteEingabeAn(ziel, *et, {}, &grund), qPrintable(grund));
        QCOMPARE(ziel.turniere.size(), haupt->v.turniere.size() + 1);
        QCOMPARE(ziel.turniere.back().titel, std::string("Zusatzturnier"));
        // Die Zahlung nachtragen: einmal gebucht, Eintrag abgelegt.
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->kannBuchen() && a1.v.zahlungen.size() == 1, 8000);
        QCOMPARE(vergleicheMitStand(a1.v, *ez).size(), 1);
        const Zahlungsnachtrag n = offeneZahlungen(a1.v, *ez);
        QVERIFY(n.hindernisse.isEmpty());
        QCOMPARE(n.zahlungen.size(), 1);
        QSignalSpy erledigt(a1.b, &Netzbetrieb::pruefeintragErledigt);
        QVERIFY(a1.b->zahlungenNachtragen(ez->pfad, n.zahlungen, true));
        QTRY_COMPARE_WITH_TIMEOUT(erledigt.size(), 1, 8000);
        QVERIFY2(erledigt[0][1].toBool(), qPrintable(erledigt[0][2].toString()));
        QVERIFY(!QFile::exists(ez->pfad));
        QTRY_COMPARE_WITH_TIMEOUT(haupt->v.zahlungen.size(), std::size_t(2), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.zahlungen.size(), std::size_t(2), 5000);
        QVERIFY(offeneZahlungen(a1.v, *ez).zahlungen.isEmpty());
    }

    // Kein Fehlalarm: Am Hauptrechner wurde das am Arbeitsplatz angelegte Turnier absichtlich gelöscht, dann neu bereitgestellt.
    void angelegtesTurnierAbsichtlichGeloescht()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-zt2")));
        QVERIFY(a1.b->zahlungStellen(zahlung("z-1", 1, 1200)));
        QVERIFY(a1.bereich(kSperreTurniere));
        Turnier t;
        t.id = 77;
        t.titel = "Zusatzturnier";
        a1.v.turniere.push_back(t);
        a1.b->kopfBearbeitet(kSperreTurniere);
        a1.b->standJetztSenden();
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(77) && hr.v.zahlungen.size() == 1 && a1.b->nichtUebertragen() == 0, 5000);
        a1.b->bereichFreigeben(kSperreTurniere);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(kSperreTurniere).isEmpty(), 5000);
        std::erase_if(hr.v.turniere, [](const Turnier &x) { return x.id == 77; });
        hr.b->standGeaendert();
        QSignalSpy geld(a1.b, &Netzbetrieb::zahlungenFehlen), angelegt(a1.b, &Netzbetrieb::angelegteTurniereFehlen);
        const quint64 vorher = a1.b->knoten()->verbindung()->amtszeitHauptrechner();
        hr.b->standErsetzt();
        QVERIFY(QTest::qWaitFor([&] { return a1.b->kannBuchen() && a1.b->knoten()->verbindung()->amtszeitHauptrechner() > vorher; }, 15000));
        QTRY_VERIFY_WITH_TIMEOUT(!a1.turnier(77), 5000);
        QTest::qWait(1000);
        QCOMPARE(geld.size() + angelegt.size(), 0);
    }

    // Kein Fehlalarm: Derselbe Stand nach einem Neustart, auch wenn der Hauptrechner Check-ins inzwischen geändert hat.
    void bestaetigteCheckinsOhneVerlust()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-ci2")));
        for (int s = 1; s <= 4; ++s)
            QVERIFY(stelle(a1, checkin(("ci-" + std::to_string(s)).c_str(), s, {da(1)})));
        QVERIFY(allesBestaetigt(a1));
        QVERIFY(QFile::exists(QDir(f.dir.filePath(QStringLiteral("AP1/bestaetigt"))).filePath(
            QDir(f.dir.filePath(QStringLiteral("AP1/bestaetigt"))).entryList({QStringLiteral("*-checkin.jsonl")}).value(0))));
        QSignalSpy fehlt(a1.b, &Netzbetrieb::checkinsFehlen);
        const auto anders = [&](int starter, Anwesenheit neu) {
            const Checkinbuchung b = checkin(("hr-" + std::to_string(starter)).c_str(), starter, {setze(1, stand(hr, 1, starter), neu)});
            return hr.b->checkinEinordnen(b) && bucheCheckin(hr.v, b).empty();
        };
        const auto neuBereit = [&] {
            const quint64 vorher = a1.b->knoten()->verbindung()->amtszeitHauptrechner();
            hr.b->standErsetzt(); // neue Bereitstellung mit dem Stand, den er jetzt hat
            return QTest::qWaitFor([&] { return a1.b->kannBuchen() && a1.b->knoten()->verbindung()->amtszeitHauptrechner() > vorher; }, 15000);
        };
        QVERIFY(anders(1, Anwesenheit::Offen)); // am Hauptrechner zurückgenommen
        hr.b->standGeaendert();
        QVERIFY(neuBereit());
        QTRY_COMPARE_WITH_TIMEOUT(stand(a1, 1, 1), Anwesenheit::Offen, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(stand(a1, 1, 2), Anwesenheit::Anwesend, 5000);
        // Ein Stand ohne Vermerk, aber mit den Buchungen (z. B. mit einem älteren Programm gespeichert): Inhalt zählt. Dass
        // die erste zurückgenommen ist, sieht man ihm nicht an; er stellt sie hier gleich wieder her.
        QVERIFY(anders(1, Anwesenheit::Anwesend));
        hr.v.netz.checkins.clear();
        QVERIFY(neuBereit());
        QTRY_COMPARE_WITH_TIMEOUT(stand(a1, 1, 1), Anwesenheit::Anwesend, 5000);
        // Einmal darin gesehen: Was danach geändert wird, ist Absicht, auch ohne Vermerk.
        QVERIFY(anders(2, Anwesenheit::Offen));
        QVERIFY(neuBereit());
        QTRY_COMPARE_WITH_TIMEOUT(stand(a1, 1, 2), Anwesenheit::Offen, 5000);
        QTest::qWait(500);
        QCOMPARE(fehlt.size(), 0);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).entryList(QDir::Files).isEmpty());
    }

    // Prüfrunde 4, R4-NP-2 und R4-TQ-5: Von Nachmeldung und Rücknahme desselben Paars gilt nach einer älteren Fassung nur die letzte.
    // Vorher lag die überholte in der Prüfliste und kehrte nachgetragen den letzten Stand um.
    void zurueckgenommeneNachmeldungUndAeltereFassung_data()
    {
        QTest::addColumn<QString>("folge"); // N = nachgemeldet, A = danach eingecheckt, R = zurückgenommen
        QTest::addColumn<int>("sicherungNach");
        QTest::addColumn<int>("fehlend");
        QTest::newRow("aktueller Stand") << QStringLiteral("NR") << 2 << 0;
        QTest::newRow("Sicherung vor der Nachmeldung") << QStringLiteral("NR") << 0 << 0;
        QTest::newRow("dazwischen eingecheckt") << QStringLiteral("NAR") << 0 << 0;
        QTest::newRow("erneut nachgemeldet") << QStringLiteral("NRN") << 1 << 0;
        QTest::newRow("erneut nachgemeldet, Sicherung davor") << QStringLiteral("NRN") << 0 << 1;
        QTest::newRow("erneut nachgemeldet, ohne Check-in von vorher") << QStringLiteral("NARN") << 2 << 0;
        QTest::newRow("R4-TQ-5: Rücknahme fehlt") << QStringLiteral("NR") << 1 << 1;
    }
    void zurueckgenommeneNachmeldungUndAeltereFassung()
    {
        QFETCH(QString, folge);
        QFETCH(int, sicherungNach);
        QFETCH(int, fehlend);
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b(qPrintable(QStringLiteral("kennung-r4np2-%1%2").arg(folge).arg(sicherungNach)), 2, 9);
        v.checkin.nachmeldung = Nachmeldemodus::NurEintragen;
        std::erase_if(v.turniere[1].meldungen, [](const Meldung &m) { return m.starterId == 9; });
        QVERIFY(aufbau(f, hr, a1, a2, v));
        const auto gemeldet = [](const Veranstaltung &x) {
            const Meldung *m = meldungVon(x.turniere[1], 9);
            return m && m->status != Meldestatus::Abgemeldet;
        };
        Veranstaltung sicherung = hr.v;
        for (int i = 0; i < folge.size(); ++i) {
            const QChar was = folge[i];
            const Checkinbuchung::Eintrag e = was == u'N'   ? Checkinbuchung::Eintrag{2, {}, {}, true, Sonderstart::Keine}
                                              : was == u'A' ? da(2)
                                                            : Checkinbuchung::Eintrag{2, {}, {}, false, Sonderstart::Keine, true};
            QVERIFY(stelle(a1, checkin(qPrintable(QStringLiteral("r4-%1").arg(i)), 9, {e})));
            QVERIFY(allesBestaetigt(a1));
            QCOMPARE(gemeldet(hr.v), was != u'R');
            if (i + 1 == sicherungNach)
                QVERIFY(ausJson(nachJson(hr.v), sicherung));
        }
        const bool zuletzt = gemeldet(hr.v);
        QTRY_COMPARE_WITH_TIMEOUT(gemeldet(a1.v), zuletzt, 5000);
        QSignalSpy fehlt(a1.b, &Netzbetrieb::checkinsFehlen);
        const quint64 vorher = a1.b->knoten()->verbindung()->amtszeitHauptrechner();
        hr.v = sicherung;
        hr.b->standErsetzt();
        QVERIFY(QTest::qWaitFor([&] { return a1.b->kannBuchen() && a1.b->knoten()->verbindung()->amtszeitHauptrechner() > vorher; }, 15000));
        QTest::qWait(1200);
        QCOMPARE(fehlt.size(), fehlend);
        QList<GesicherteEingabe> liste;
        for (const GesicherteEingabe &e : gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))))
            if (e.bereich == kPruefCheckin)
                liste << e;
        QCOMPARE(liste.size(), fehlend);
        if (fehlend) {
            QCOMPARE(gemeldet(hr.v), !zuletzt);
            const Checkinnachtrag n = offeneCheckins(a1.v, liste.first());
            QVERIFY(n.hindernisse.isEmpty());
            QTRY_VERIFY_WITH_TIMEOUT(a1.b->checkinMoeglich(), 5000);
            QVERIFY(a1.b->checkinsNachtragen(liste.first().pfad, n.buchungen, true));
        }
        QTRY_COMPARE_WITH_TIMEOUT(gemeldet(hr.v), zuletzt, 8000);
    }

    // Die Sicherung ist älter als der Check-in am Hauptrechner: „offen“ von dort ist keine neuere Buchung.
    void aeltereFassungNimmtCheckinNichtZurueck()
    {
        for (const bool gewertet : {false, true}) {
            Feld f;
            f.hauptPort = freierPort();
            Platz hr, a1, a2, neu;
            QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s7")));
            QVERIFY(a1.sperre(1));
            a1.turnier(1)->titel = "eins";
            a1.b->turnierBearbeitet(1);
            QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("eins"), 5000);
            const Veranstaltung sicherung = hr.v;
            const Checkinbuchung b = checkin("s7-1", 1, {da(1)});
            QVERIFY(hr.b->checkinEinordnen(b));
            QCOMPARE(bucheCheckin(hr.v, b), std::string());
            hr.b->standGeaendert();
            QTRY_COMPARE_WITH_TIMEOUT(stand(a1, 1, 1), Anwesenheit::Anwesend, 5000);
            QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
            QTest::qWait(700);
            QVERIFY(startetNeu(f, hr, neu, a1, sicherung, [&] {
                if (gewertet) {
                    a1.turnier(1)->titel = "zwei";
                    a1.b->turnierBearbeitet(1);
                    QTest::qWait(300);
                }
            }));
            const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
            QTRY_VERIFY_WITH_TIMEOUT(stand(neu, 1, 1) == Anwesenheit::Anwesend || !liste.entryList(QDir::Files).isEmpty(), 8000);
        }
    }

    // Am laufenden Hauptrechner ist eine ältere Sicherung wiederhergestellt: Der Arbeitsplatz merkt, dass Bestätigtes fehlt.
    void wiederhergestelltAmLaufendenHauptrechner()
    {
        for (const bool haelt : {false, true}) {
            Feld f;
            f.hauptPort = freierPort();
            Platz hr, a1, a2;
            QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s9")));
            const Veranstaltung sicherung = hr.v;
            QVERIFY(a1.sperre(1));
            a1.turnier(1)->titel = "gewertet";
            a1.b->turnierBearbeitet(1);
            QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("gewertet"), 5000);
            QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
            if (!haelt) {
                a1.b->sperreFreigeben(1);
                QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000);
                QTRY_COMPARE_WITH_TIMEOUT(QDir(f.dir.filePath(QStringLiteral("AP1/bestaetigt"))).entryList(QDir::Files).size(), 1, 5000);
            }
            hr.v = sicherung;
            hr.b->standErsetzt();
            QCOMPARE(hr.b->modus(), Netzbetrieb::Modus::Hauptrechner);
            const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
            QTRY_COMPARE_WITH_TIMEOUT(liste.entryList(QDir::Files).size(), 1, 15000);
            QTRY_VERIFY_WITH_TIMEOUT(a1.b->kannBuchen(), 15000);
            QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(1)->titel, std::string("Turnier 1"), 8000);
            QCOMPARE(hr.turnier(1)->titel, std::string("Turnier 1"));
        }
    }

    // Nach der älteren Sicherung hat ein anderes Paar dieselbe ID: Die gesicherte Wertung darf es nicht erben.
    void gesicherteEingabeFuerAnderenStarter()
    {
        Veranstaltung v = probe2b("kennung-s8");
        Starter damals = *findeStarter(v, 3), umbenannt = damals;
        damals.partner = {"Max", "Zuerst", {}, {}};
        damals.partnerin = {"Mia", "Zuerst", {}, {}};
        umbenannt.partner.nachname = "Tippfehler"; // die Partnerin ist noch dieselbe
        for (const bool selber : {false, true}) {
            Veranstaltung nur;
            nur.starter = {selber ? umbenannt : damals};
            GesicherteEingabe e;
            e.veranstaltung = QStringLiteral("kennung-s8");
            e.bereich = netz::turnierSperrbereich(1);
            e.stand = turnierNachJson(v.turniere[0]);
            e.starter = nachJson(nur).value(QStringLiteral("starter")).toArray();
            QString fehler;
            QCOMPARE(wendeGesicherteEingabeAn(v, e, {}, &fehler), selber);
            QCOMPARE(fehler.contains(QStringLiteral("Zuerst")), !selber);
        }
    }

    // Der Hauptrechner hat das bestätigte Turnier nach dem Neustart weiterbearbeitet, bevor der Arbeitsplatz zurück ist, der es
    // noch hält: Es fehlt nichts, also kein Eintrag in der Prüfliste.
    void gehaltenesTurnierAmHauptrechnerWeiterbearbeitet()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s4")));
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->titel = "gewertet";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("gewertet"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        const QString id = hr.b->einstellungen().rechnerKennung;
        hr.b->einstellungen().speichern();
        neu.v = hr.v;
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 10000);
        neu.turnier(1)->titel = "am Hauptrechner weiter";
        neu.b = f.neu(QStringLiteral("HR"), false, id);
        QVERIFY(neu.b);
        neu.alsHauptrechner();
        QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }), Netzbetrieb::Bereitstellung::Ok);
        QVERIFY(neu.b->sperreAufheben(1));
        QVERIFY(neu.sperre(1));
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->kannBuchen(), 15000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(1)->titel, std::string("am Hauptrechner weiter"), 8000);
        QTest::qWait(1000);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).entryList(QDir::Files).isEmpty());
        QCOMPARE(neu.turnier(1)->titel, std::string("am Hauptrechner weiter"));
    }

    // Eine Datei aus einer Bereitstellung, deren Uhr vorging: Die nächste zählt trotzdem darüber.
    void amtszeitAusDerDatei()
    {
        Feld f;
        Platz hr;
        hr.b = f.neu(QStringLiteral("HR"));
        hr.v = probe2b("kennung-s5");
        const quint64 vorher = static_cast<quint64>(QDateTime::currentSecsSinceEpoch()) + 400000;
        hr.v.netz.amtszeit = vorher;
        const QString datei = f.dir.filePath(QStringLiteral("a.turnier.json"));
        QVERIFY(speichere(hr.v, datei));
        hr.v = {};
        QVERIFY(lade(datei, hr.v));
        QCOMPARE(hr.v.netz.amtszeit, vorher);
        hr.alsHauptrechner();
        QCOMPARE(hr.b->bereitstellen([&hr] { return &hr.v; }), Netzbetrieb::Bereitstellung::Ok);
        QVERIFY(hr.v.netz.amtszeit > vorher);
        QCOMPARE(hr.b->einstellungen().amtszeiten.value(QStringLiteral("kennung-s5")), static_cast<quint64>(hr.v.netz.amtszeit));
    }

    // Der Hauptrechner hat etwas geändert, das noch im Sendetakt steht: Wer das Turnier jetzt bekommt, beginnt damit.
    void aenderungKommtVorDerSperre()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s6")));
        hr.turnier(1)->kuerzel = "am Hauptrechner";
        hr.b->standGeaendert();
        QVERIFY(a1.sperre(1));
        QCOMPARE(a1.turnier(1)->kuerzel, std::string("am Hauptrechner"));
        a1.turnier(1)->titel = "erste Eingabe";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("erste Eingabe"), 5000);
        QCOMPARE(hr.turnier(1)->kuerzel, std::string("am Hauptrechner"));
    }

    // Trotz fremder Sperre am Hauptrechner geändert: geht hinaus, sobald das Turnier frei ist.
    void zurueckgehalteneAenderungNachFreigabe()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s7")));
        QVERIFY(a2.sperre(1));
        QSignalSpy hinweis(hr.b, &Netzbetrieb::hinweis);
        hr.turnier(1)->kuerzel = "am Hauptrechner";
        hr.b->standGeaendert();
        QTRY_COMPARE_WITH_TIMEOUT(hinweis.size(), 1, 5000);
        QVERIFY(a1.turnier(1)->kuerzel.empty());
        a2.b->sperreFreigeben(1);
        QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(1)->kuerzel, std::string("am Hauptrechner"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a2.turnier(1)->kuerzel, std::string("am Hauptrechner"), 5000);
    }

    // Während der Trennung am Arbeitsplatz gewertet und am Hauptrechner eingecheckt, dann Neustart des Hauptrechners: beides bleibt.
    void checkinUndWertungUeberNeustart()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s8")));
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->titel = "eins";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("eins"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        const QString id = hr.b->einstellungen().rechnerKennung;
        hr.b->einstellungen().speichern();
        neu.v = hr.v;
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 10000);
        a1.turnier(1)->titel = "ohne Verbindung gewertet";
        a1.b->turnierBearbeitet(1);
        QCOMPARE(bucheCheckin(neu.v, checkin("n-1", 1, {da(1)})), std::string());
        neu.b = f.neu(QStringLiteral("HR"), false, id);
        QVERIFY(neu.b);
        neu.alsHauptrechner();
        QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(neu.turnier(1)->titel, std::string("ohne Verbindung gewertet"), 20000);
        QTRY_COMPARE_WITH_TIMEOUT(stand(neu, 1, 1), Anwesenheit::Anwesend, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(stand(a1, 1, 1), Anwesenheit::Anwesend, 5000);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).entryList(QDir::Files).isEmpty());
        // Neuer Port: Findet die Suche den Hauptrechner vor dem Wiederverbinden, meldet sich AP1 neu an und gibt die Sperre nach
        // dem Übertragen frei. Das Turnierfenster fordert sie dann wieder an, hier der Test.
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->titel = "danach";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(neu.turnier(1)->titel, std::string("danach"), 5000);
        QCOMPARE(stand(neu, 1, 1), Anwesenheit::Anwesend);
    }

    // Vom Arbeitsplatz getrennt, der Hauptrechner nimmt eine bestätigte Eingabe zurück: Beim Wiederverbinden bleibt es dabei.
    void korrekturNachTrennungBleibt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s2")));
        QVERIFY(a1.sperre(1));
        for (const char *t : {"eins", "zwei"}) {
            a1.turnier(1)->titel = t;
            a1.b->turnierBearbeitet(1);
            QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string(t), 5000);
        }
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 15000);
        a1.b->beenden();
        hr.b->sperreAufheben(1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 3000);
        hr.turnier(1)->titel = "eins";
        hr.b->standGeaendert();
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        const QString kennung = QStringLiteral("kennung-s2");
        QTRY_VERIFY_WITH_TIMEOUT(finde(a1.b, kennung).has_value(), 8000);
        QCOMPARE(a1.b->verbinden(*finde(a1.b, kennung)), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->kannBuchen(), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).isEmpty(), 8000);
        QTest::qWait(1500);
        QCOMPARE(hr.turnier(1)->titel, std::string("eins"));
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).entryList(QDir::Files).isEmpty());
    }

    // Die Verbindung reißt, nachdem der Hauptrechner den Auftrag angenommen hat, aber vor der Bestätigung. Dort wird das
    // Turnier übernommen und berichtigt; zurück am Netz wird hier gleich weitergearbeitet. Die Berichtigung bleibt.
    // Je länger die Leitung braucht, desto später nach der Berichtigung kommt die Antwort auf den alten Auftrag.
    void korrekturVorVerlorenerBestaetigungBleibt_data()
    {
        QTest::addColumn<int>("laufzeit");
        QTest::addColumn<bool>("dialog");
        for (int ms : {0, 5, 15, 30, 50, 100, 200})
            QTest::addRow("%d ms", ms) << ms << false;
        for (int ms : {0, 100})
            QTest::addRow("%d ms, Dialog offen", ms) << ms << true;
    }
    void korrekturVorVerlorenerBestaetigungBleibt()
    {
        QFETCH(int, laufzeit);
        QFETCH(bool, dialog);
        Feld f, fern; // „fern“ hört keine Ankündigungen und kennt nur die langsame Leitung
        for (Feld *x : {&f, &fern}) {
            x->zeiten.hauptrechnerVerlorenMs = x->zeiten.rotAbMs = 5000;
            x->zeiten.gelbAbMs = 2000;
            x->zeiten.sperreHaengendAbMs = 4000;
        }
        Platz hr, a1, a2, mitleser;
        QVERIFY(aufbau(f, hr, a2, mitleser, probe2b("kennung-vb")));
        LangsameLeitung leitung(hr.b->knoten()->dienst()->port(), laufzeit);
        a1.b = fern.neu(QStringLiteral("AP1"));
        a1.alsArbeitsplatz();
        Netzziel ziel = *finde(a2.b, QStringLiteral("kennung-vb"));
        ziel.port = leitung.serverPort();
        QCOMPARE(a1.b->verbinden(ziel), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->empfangen().has_value() && a1.b->ampel() == netz::Ampelfarbe::Gruen, 10000);
        QVERIFY(a1.sperre(1));
        const auto kappen = connect(hr.b, &Netzbetrieb::turnierEmpfangen, a1.b, [&a1](const Turnier &, const QString &) {
            a1.b->knoten()->setzeNetzUnterbrochen(true); // angenommen, die Antwort kommt nicht mehr an
        });
        a1.turnier(1)->titel = "eins";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("eins"), 5000);
        disconnect(kappen);
        QVERIFY(!a1.b->kannBuchen());
        QCOMPARE(a1.b->nichtUebertragen(), 1); // unbestätigt
        hr.b->sperreAufheben(1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 3000);
        hr.turnier(1)->titel = "berichtigt";
        hr.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(a2.turnier(1)->titel, std::string("berichtigt"), 5000);
        const quint64 nummer = hr.b->knoten()->protokoll()->position().nummer;

        bool offen = dialog;
        a1.b->setzeAufschub([&offen] { return offen; });
        QSignalSpy verloren(a1.b, &Netzbetrieb::sperreVerloren), abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->knoten()->protokoll()->position().nummer >= nummer, 15000);
        const bool eingegeben = a1.b->haeltSperre(1); // sonst zeigt das Fenster schon den Stand von dort
        if (eingegeben) {
            a1.turnier(1)->titel = "weiter";
            a1.b->turnierBearbeitet(1);
        }
        if (dialog) {
            QTest::qWait(700); // länger als der Sendetakt
            offen = false;
        }
        QTRY_VERIFY_WITH_TIMEOUT(verloren.size() + abgelehnt.size() == 1, 8000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        QTest::qWait(400);
        QCOMPARE(hr.turnier(1)->titel, std::string("berichtigt"));
        QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(1)->titel, std::string("berichtigt"), 3000);
        const QDir liste(fern.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
        const QStringList dateien = liste.entryList(QDir::Files);
        QCOMPARE(dateien.size(), eingegeben ? 1 : 0); // die weitere Eingabe liegt zum Vergleichen bereit
        if (eingegeben)
            QCOMPARE(leseGesicherteEingabe(liste.filePath(dateien.first())).stand.value(QStringLiteral("titel")).toString(), QStringLiteral("weiter"));
        // Danach geht es normal weiter.
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->titel = "danach";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("danach"), 5000);
    }

    // Wie oben, aber am Hauptrechner wurde nichts geändert: kein Fehlalarm, die Eingabe geht durch.
    void verloreneBestaetigungOhneKorrektur()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-vo")));
        QVERIFY(a1.sperre(1));
        const auto kappen = connect(hr.b, &Netzbetrieb::turnierEmpfangen, a1.b, [&a1](const Turnier &, const QString &) {
            a1.b->knoten()->setzeNetzUnterbrochen(true);
        });
        a1.turnier(1)->titel = "eins";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("eins"), 5000);
        disconnect(kappen);
        QSignalSpy verloren(a1.b, &Netzbetrieb::sperreVerloren), abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        a1.turnier(1)->titel = "zwei";
        a1.b->turnierBearbeitet(1);
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("zwei"), 15000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        QVERIFY(a1.b->haeltSperre(1));
        QCOMPARE(verloren.size() + abgelehnt.size(), 0);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).entryList(QDir::Files).isEmpty());
    }

    // Der alte Hauptrechner kommt nach dem Ersatzrechner wieder ans Netz: Der später bereitgestellte bleibt es.
    void alterHauptrechnerVerdraengtErsatzNicht()
    {
        Feld f;
        Netzbetrieb *alt = f.neu(QStringLiteral("Alt")), *ersatz = f.neu(QStringLiteral("Ersatz"));
        Veranstaltung v = probe("kennung-r1", "Ball"), w = v;
        for (int i = 0; i < 3; ++i) {
            alt->beenden();
            QCOMPARE(alt->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        }
        alt->knoten()->setzeNetzUnterbrochen(true);
        QTest::qWait(3000); // Sekundenzähler weiter, der alte gilt als weg
        QCOMPARE(ersatz->bereitstellen([&w] { return &w; }, true), Netzbetrieb::Bereitstellung::Ok);
        QVERIFY(ersatz->knoten()->automat()->eigeneAmtszeit() > alt->knoten()->automat()->eigeneAmtszeit());
        alt->knoten()->setzeNetzUnterbrochen(false);
        QTRY_COMPARE_WITH_TIMEOUT(alt->rolle(), netz::Rolle::Konflikt, 5000);
        QCOMPARE(ersatz->rolle(), netz::Rolle::Hauptrechner);
        QVERIFY(alt->konfliktText().contains(QStringLiteral("Hier die Bereitstellung beenden")));
        // Prüfrunde 2026-12-31, NP-1: Der neue Hauptrechner blieb grün und sagte nichts, auch wenn er nur eine alte Kopie hatte.
        QTRY_COMPARE_WITH_TIMEOUT(ersatz->abgeloesteHauptrechner().size(), 1, 5000);
        QVERIFY(ersatz->ampel() != netz::Ampelfarbe::Gruen);
        QVERIFY2(ersatz->statusText().contains(QStringLiteral("Alt")), qPrintable(ersatz->statusText()));
        QVERIFY(ersatz->konfliktText().contains(QStringLiteral("Alt")) && !ersatz->abgeloest());
        // Am abgelösten ist die Bearbeitung zu, auch das Kassieren.
        QVERIFY(alt->abgeloest() && !alt->kannBuchen() && alt->abgeloesteHauptrechner().isEmpty());
        // Dort beendet: wieder alles wie sonst.
        alt->beenden();
        QVERIFY(!alt->abgeloest() && alt->kannBuchen());
        QTRY_COMPARE_WITH_TIMEOUT(ersatz->ampel(), netz::Ampelfarbe::Gruen, 10000);
        QVERIFY(ersatz->konfliktText().isEmpty() && ersatz->abloesungText().isEmpty());
    }

    // Der abgelöste Hauptrechner hört den Ersatz eine Weile nicht (Funkloch, Switch aus): Er bleibt abgelöst.
    void abgeloesterHauptrechnerBleibtEsBeiFunkstille()
    {
        Feld f;
        Netzbetrieb *alt = f.neu(QStringLiteral("Alt")), *ersatz = f.neu(QStringLiteral("Ersatz"));
        Veranstaltung v = probe("kennung-r2", "Ball"), w = v;
        QCOMPARE(alt->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        alt->knoten()->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(!finde(ersatz, QStringLiteral("kennung-r2")), 5000);
        QCOMPARE(ersatz->bereitstellen([&w] { return &w; }, true), Netzbetrieb::Bereitstellung::Ok);
        const quint64 amtszeit = ersatz->knoten()->automat()->eigeneAmtszeit();
        // Beide in derselben Sekunde bereitgestellt: noch einmal, damit die Amtszeit höher ist.
        if (amtszeit <= alt->knoten()->automat()->eigeneAmtszeit()) {
            ersatz->beenden();
            QCOMPARE(ersatz->bereitstellen([&w] { return &w; }, true), Netzbetrieb::Bereitstellung::Ok);
        }
        const quint64 gilt = ersatz->knoten()->automat()->eigeneAmtszeit();
        QVERIFY(gilt > alt->knoten()->automat()->eigeneAmtszeit());
        alt->knoten()->setzeNetzUnterbrochen(false);
        QTRY_COMPARE_WITH_TIMEOUT(alt->rolle(), netz::Rolle::Konflikt, 5000);
        const quint64 alte = alt->knoten()->automat()->eigeneAmtszeit();

        ersatz->knoten()->setzeNetzUnterbrochen(true);
        QTRY_VERIFY_WITH_TIMEOUT(alt->knoten()->automat()->andereHauptrechner().isEmpty(), 5000);
        QTest::qWait(1000); // mehrere Prüfungen des alten
        QCOMPARE(alt->rolle(), netz::Rolle::Konflikt);
        QCOMPARE(alt->knoten()->automat()->eigeneAmtszeit(), alte);
        QVERIFY(alt->konfliktText().contains(QStringLiteral("Hier die Bereitstellung beenden")));

        ersatz->knoten()->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(!alt->knoten()->automat()->andereHauptrechner().isEmpty(), 5000);
        QCOMPARE(ersatz->rolle(), netz::Rolle::Hauptrechner);
        QCOMPARE(ersatz->knoten()->automat()->eigeneAmtszeit(), gilt);

        // Der Ersatz hat inzwischen einen neueren Stand und hört auf: Auch dann macht der alte nicht von selbst weiter.
        w.titel = "Ball, geändert";
        ersatz->standJetztSenden();
        ersatz->beenden();
        QTRY_VERIFY_WITH_TIMEOUT(alt->knoten()->automat()->andereHauptrechner().isEmpty(), 5000);
        QTest::qWait(1000);
        QCOMPARE(alt->rolle(), netz::Rolle::Konflikt);
        // Von Hand geht es.
        alt->beenden();
        QCOMPARE(alt->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QCOMPARE(alt->rolle(), netz::Rolle::Hauptrechner);
        QVERIFY(alt->knoten()->automat()->eigeneAmtszeit() > gilt);
    }

    // Erteilte Sperre wartet auf einen offenen Dialog und wird inzwischen einem anderen gegeben.
    void aufgeschobeneErteilungVerfaellt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-d1")));
        bool dialog = true;
        a1.b->setzeAufschub([&dialog] { return dialog; });
        a1.b->sperreAnfordern(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.b->sperren().size(), 1, 3000);
        QTest::qWait(100);
        QVERIFY(hr.b->sperreAufheben(1));
        QVERIFY(a2.sperre(1));
        QSignalSpy ergebnis(a1.b, &Netzbetrieb::sperreErgebnis);
        dialog = false;
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 1, 3000);
        QVERIFY(!ergebnis[0][1].toBool() && !a1.b->haeltSperre(1) && a2.b->haeltSperre(1));
    }

    // Dialog offen, während der Hauptrechner freigibt: Der Stand darunter bleibt, bis der Dialog zu ist.
    void offenerDialogBehaeltSeinenStand()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-d2")));
        QVERIFY(a1.sperre(1));
        bool dialog = true;
        a1.b->setzeAufschub([&dialog] { return dialog; });
        QSignalSpy stand(a1.b, &Netzbetrieb::veranstaltungEmpfangen);
        QVERIFY(hr.b->sperreAufheben(1));
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->haeltSperre(1), 3000);
        a1.b->zeigeEmpfangenes();
        QTest::qWait(400);
        QCOMPARE(stand.size(), 0);
        a1.turnier(1)->titel = "aus dem Dialog";
        QVERIFY(!a1.b->sichereVerspaetete(1).isEmpty());
        dialog = false;
        QTRY_VERIFY_WITH_TIMEOUT(stand.size() > 0, 3000);
        QVERIFY(a1.turnier(1)->titel != "aus dem Dialog");
    }

    // Vorläufige Sperre eines Paars: kommt überall an, auch wo gerade ein Turnier geführt wird, und dessen Aufträge heben sie nicht auf.
    void vorlaeufigeSperreKommtUeberallAn()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s1")));
        QVERIFY(a1.sperre(1));
        const int id = hr.v.starter.front().id;
        findeStarter(hr.v, id)->gesperrt = true;
        hr.b->standGeaendert();
        QTRY_VERIFY_WITH_TIMEOUT(findeStarter(a2.v, id)->gesperrt, 5000);
        const auto gesperrt = [&] {
            const auto v = a1.b->mitEmpfangenemKopf(a1.v); // Stand, den das Hauptfenster beim Führen zeigt
            return v && findeStarter(*v, id)->gesperrt;
        };
        QTRY_VERIFY_WITH_TIMEOUT(gesperrt(), 5000);
        a1.turnier(1)->titel = "weiter gewertet";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("weiter gewertet"), 5000);
        QVERIFY(findeStarter(hr.v, id)->gesperrt && a1.b->haeltSperre(1));
    }

    // An der Freigabe vorbei: ganze Stände, anders geschriebene Bereiche, Löschen über die Turnierliste.
    void freigabeLaesstSichNichtUmgehen()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-f2")));
        hr.b->setzeFreigabePflicht(true);
        hr.turnier(1)->runden.emplace_back();
        hr.b->standJetztSenden();
        const std::string titel = hr.turnier(1)->titel;
        QTRY_VERIFY_WITH_TIMEOUT(a1.turnier(1) && a1.turnier(1)->runden.size() == 1 && a2.turnier(1)->runden.size() == 1, 5000);
        Veranstaltung falsch = a1.v;
        falsch.turniere.front().titel = "gefälscht";
        const QByteArray voll = qCompress(QJsonDocument(nachJson(falsch)).toJson(QJsonDocument::Compact));
        const QByteArray teil = qCompress(QJsonDocument(QJsonObject{{"t", nachJson(falsch).value("turniere").toArray().first()}}).toJson(QJsonDocument::Compact));
        const auto stand = hr.b->knoten()->protokoll()->position().nummer;
        a1.b->knoten()->auftrag(QStringLiteral("veranstaltung"), voll);
        a1.b->knoten()->auftrag(QStringLiteral("stand:kopf"), voll);
        a1.b->knoten()->auftrag(QStringLiteral("turnier:01"), teil);
        QTest::qWait(500);
        QCOMPARE(hr.b->knoten()->protokoll()->position().nummer, stand);
        QCOMPARE(hr.turnier(1)->titel, titel);
        QCOMPARE(a2.turnier(1)->titel, titel);
        // Löschen über die Turnierliste.
        a1.b->bereichAnfordern(QStringLiteral("turniere"));
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->haeltBereich(QStringLiteral("turniere")), 3000);
        std::erase_if(a1.v.turniere, [](const Turnier &t) { return t.id == 1; });
        a1.b->kopfBearbeitet(QStringLiteral("turniere"));
        QTest::qWait(1000);
        QVERIFY(hr.turnier(1));
    }

    // Unlesbarer laufender Stand: nicht löschen, sondern zur Prüfliste legen.
    void unlesbarerStandBleibtErhalten()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-o4")));
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        a1.turnier(1)->titel = "abgeschnitten";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        const QDir laufend(f.dir.filePath(QStringLiteral("AP1/laufend")));
        QCOMPARE(laufend.entryList(QDir::Files).size(), 1);
        const QString name = laufend.entryList(QDir::Files).first();
        const QString id = a1.b->einstellungen().rechnerKennung;
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == a1.b; });
        const QDir liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
        QDir(liste).removeRecursively();
        QVERIFY(QDir().mkpath(laufend.path()));
        QFile datei(laufend.filePath(name));
        QVERIFY(datei.open(QIODevice::WriteOnly) && datei.write("{\"stand\": {\"id\": 1, \"ti") > 0);
        datei.close();
        Platz neu;
        neu.b = f.neu(QStringLiteral("AP1"), false, id);
        QVERIFY(neu.b);
        neu.alsArbeitsplatz();
        const QString kennung = QString::fromStdString(hr.v.kennung);
        QTRY_VERIFY_WITH_TIMEOUT(finde(neu.b, kennung).has_value(), 3000);
        QCOMPARE(neu.b->verbinden(*finde(neu.b, kennung)), Netzbetrieb::Verbinden::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(liste.entryList(QDir::Files).size(), 1, 5000);
        QVERIFY(laufend.entryList(QDir::Files).isEmpty());
    }

    // Zum ersten Mal ein Turnier führen: Der Hauptrechner wird gefragt und merkt sich das Ja.
    void turniereFuehrenNurMitFreigabe()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-f1")));
        hr.b->setzeFreigabePflicht(true);
        QSignalSpy frage(hr.b, &Netzbetrieb::freigabeErbeten);
        QSignalSpy wartet(a1.b, &Netzbetrieb::freigabeWartet);
        QSignalSpy ergebnis(a1.b, &Netzbetrieb::sperreErgebnis);
        a1.b->sperreAnfordern(1);
        a1.b->sperreAnfordern(2);
        QTRY_COMPARE_WITH_TIMEOUT(wartet.size(), 2, 3000);
        QCOMPARE(frage.size(), 1); // eine Frage je Rechner
        QCOMPARE(frage[0][1].toString(), QStringLiteral("AP1"));
        QVERIFY(a1.b->hindernis(1).contains(QStringLiteral("gefragt")));
        QVERIFY(ergebnis.isEmpty() && hr.b->sperren().isEmpty());
        hr.b->entscheideFreigabe(frage[0][0].toString(), true);
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 2, 3000);
        QVERIFY(ergebnis[0][1].toBool() && ergebnis[1][1].toBool() && a1.b->hindernis(1).isEmpty());
        QVERIFY(hr.b->einstellungen().turnierRechner.value(QStringLiteral("kennung-f1")).contains(a1.b->einstellungen().rechnerKennung));
        // Zurückgenommen: Das laufende Turnier geht zu Ende, ein neues beginnt der Rechner nicht mehr.
        a1.b->sperreFreigeben(2);
        QTRY_COMPARE_WITH_TIMEOUT(hr.b->sperren().size(), 1, 3000);
        hr.b->entscheideFreigabe(frage[0][0].toString(), false);
        a1.turnier(1)->titel = "zu Ende geführt";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("zu Ende geführt"), 5000);
        QVERIFY(!a1.sperre(2));
        QVERIFY(a1.b->hindernis(2).contains(QStringLiteral("keine Turniere führen")));
        // Der andere Rechner: Nein.
        QSignalSpy ergebnis2(a2.b, &Netzbetrieb::sperreErgebnis);
        a2.b->sperreAnfordern(2);
        QTRY_COMPARE_WITH_TIMEOUT(frage.size(), 2, 3000);
        hr.b->entscheideFreigabe(frage[1][0].toString(), false);
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis2.size(), 1, 3000);
        QVERIFY(!ergebnis2[0][1].toBool());
    }

    // R2-NP-01: Ohne Netz gewertet, am Ersatzrechner steht die Frage nach der Freigabe noch offen, inzwischen kassiert der
    // Arbeitsplatz weiter und das Protokoll wird verdichtet. Nach dem „Ja“ galt die Wertung als bestätigt und stand nirgends.
    void zurueckgestellteWertungUeberstehtVerdichten()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2np1")));
        QVERIFY(a1.sperre(1));
        neu.v = hr.v;
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 10000);
        a1.turnier(1)->titel = "ohne Netz gewertet";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QCOMPARE(a1.b->knoten()->verbindung()->ausgang().size(), 1); // wartet mit der kleineren Auftragsnummer
        neu.b = f.neu(QStringLiteral("Ersatz"));
        neu.alsHauptrechner();
        neu.b->setzeFreigabePflicht(true);
        neu.b->setzeVerdichtenAb(4);
        QSignalSpy frage(neu.b, &Netzbetrieb::freigabeErbeten), bezahlt(a1.b, &Netzbetrieb::zahlungBestaetigt);
        QCOMPARE(neu.b->bereitstellen([&neu] { return &neu.v; }, true), Netzbetrieb::Bereitstellung::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(frage.size(), 1, 15000);
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->kannBuchen() && a1.b->empfangen().has_value(), 15000);
        QVERIFY(a1.b->nichtUebertragen() > 0);
        QVERIFY(a1.b->zahlungStellen(zahlung("z-r2np1", 1, 1200)));
        QTRY_COMPARE_WITH_TIMEOUT(bezahlt.size(), 1, 5000);
        for (int i = 0; i < 6; ++i) {
            const std::string titel = "Turnier 2, Stand " + std::to_string(i);
            neu.turnier(2)->titel = titel;
            neu.b->standGeaendert();
            QTRY_COMPARE_WITH_TIMEOUT(a1.turnier(2)->titel, titel, 5000);
        }
        QVERIFY(neu.b->knoten()->protokoll()->aenderungen().size() < 6); // verdichtet
        QCOMPARE(neu.turnier(1)->titel, std::string("Turnier 1"));
        neu.b->entscheideFreigabe(frage[0][0].toString(), true);
        QTRY_COMPARE_WITH_TIMEOUT(neu.turnier(1)->titel, std::string("ohne Netz gewertet"), 8000);
        QCOMPARE(a1.turnier(1)->titel, std::string("ohne Netz gewertet"));
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        QCOMPARE(neu.v.zahlungen.size(), std::size_t(1));
    }

    // Gleich nach dem Verbinden, bevor der erste Stand da ist, kennt der Arbeitsplatz seine früheren Auftragsnummern nicht.
    // Eine Buchung bekam wieder die Nummer 1, galt als doppelt, also als bestätigt, und stand nirgends.
    void buchungVorDemErstenStandGiltNieFaelschlich()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2np1b")));
        QVERIFY(a1.b->zahlungStellen(zahlung("z-frueher", 1, 1200)));
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.zahlungen.size(), std::size_t(1), 5000);
        a1.b->beenden();
        const QString kennung = QStringLiteral("kennung-r2np1b");
        QTRY_VERIFY_WITH_TIMEOUT(finde(a1.b, kennung).has_value(), 5000);
        QCOMPARE(a1.b->verbinden(*finde(a1.b, kennung)), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->knoten() && a1.b->knoten()->verbindung(), 5000);
        QVERIFY(!a1.b->knoten()->verbindung()->angemeldet());
        std::optional<bool> gestellt;
        connect(a1.b->knoten()->verbindung(), &netz::ArbeitsplatzVerbindung::angemeldetGeaendert, a1.b, [&](bool da) {
            if (da && !gestellt)
                gestellt = a1.b->zahlungStellen(zahlung("z-sofort", 2, 1500));
        });
        QTRY_VERIFY_WITH_TIMEOUT(gestellt.has_value(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(a1.b->empfangen().has_value() && a1.b->kannBuchen(), 5000);
        if (!*gestellt) // abgelehnt und so gemeldet: Danach geht es
            QVERIFY(a1.b->zahlungStellen(zahlung("z-sofort", 2, 1500)));
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.zahlungen.size(), std::size_t(2), 5000);
    }

    // Nachmeldung am Arbeitsplatz im selbst geführten Turnier: Der Starter kommt mit, eine inzwischen
    // anderweitig vergebene Startnummer meldet der Hauptrechner, im selben Turnier lehnt er sie ab.
    void nachgemeldeterStarterVomArbeitsplatz()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-f2")));
        QVERIFY(a1.sperre(1));
        const auto nach = [&](int id, int nummer) {
            Starter s;
            s.id = id;
            s.partner = {"Nora", "Nachgemeldet", {}, {}};
            a1.v.starter.push_back(s);
            Meldung &m = melde(a1.v, *a1.turnier(1), id);
            if (nummer)
                m.startnummer = nummer;
            a1.b->turnierBearbeitet(1);
            a1.b->standJetztSenden();
        };
        nach(5000001, 0);
        QTRY_VERIFY_WITH_TIMEOUT(findeStarter(hr.v, 5000001) && meldungVon(*hr.turnier(1), 5000001), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(findeStarter(a2.v, 5000001) && meldungVon(*a2.turnier(1), 5000001), 5000);
        QVERIFY(meldungVon(*a1.turnier(1), 5000001)); // eigener Arbeitsstand unverändert
        // Erst wenn der Starter im Kopf des Hauptrechners zurück ist, gilt er hier nicht mehr als neu.
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
            const auto v = a1.b->mitEmpfangenemKopf(Veranstaltung{});
            return v && findeStarter(*v, 5000001);
        }()), 5000);
        QSignalSpy abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        QSignalSpy doppelt(hr.b, &Netzbetrieb::nummernkonflikt);
        nach(5000002, 201); // hat Starter 1 in Turnier 2
        // In einem anderen Turnier vergeben: Die Eingaben kommen an, die Turnierleitung ändert eine der Nummern.
        QTRY_COMPARE_WITH_TIMEOUT(doppelt.size(), 1, 5000);
        QCOMPARE(doppelt[0][0].toInt(), 1);
        QVERIFY(doppelt[0][1].toString().contains(QStringLiteral("201")));
        QVERIFY(findeStarter(hr.v, 5000002) && meldungVon(*hr.turnier(1), 5000002));
        QVERIFY(abgelehnt.isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
            const auto v = a1.b->mitEmpfangenemKopf(Veranstaltung{});
            return v && findeStarter(*v, 5000002);
        }()), 5000);
        // Im selben Turnier bleibt die Nummer eindeutig.
        nach(5000003, meldungVon(*a1.turnier(1), 1)->startnummer);
        QTRY_COMPARE_WITH_TIMEOUT(abgelehnt.size(), 1, 5000);
        QVERIFY(!findeStarter(hr.v, 5000003));
        QCOMPARE(leseGesicherteEingabe(abgelehnt[0][2].toString()).starter.size(), 1);
    }

    // Prüfrunde 3, R3-NP-1: Aktive und Startende stehen am Starter; am Arbeitsplatz geändert kamen sie nie am Hauptrechner an.
    static Veranstaltung mitTeam(const char *kennung)
    {
        Veranstaltung v = probe2b(kennung);
        Starter &s = v.starter.front();
        s.art = StarterArt::Team;
        s.teamname = "Team Erfunden";
        for (const char *n : {"Alt", "Bleibt"})
            s.aufstellung.push_back({{"Probe", n, {}, {}}, "w", "GER", true});
        v.turniere.front().wettbewerbsart = "FormationJMC";
        return v;
    }
    static void wechsleAktive(Platz &p, const Aktivenaenderung &a, const std::vector<std::string> &startende = {})
    {
        Teamaenderung t;
        if (!startende.empty() && p.turnier(1)->runden.empty())
            t.vorher = {aufgestellte(*findeStarter(p.v, 1))};
        QVERIFY(aendereAktive(p.v, a) == Aktivenfehler::Keiner);
        merkeAenderung(t, a);
        if (!startende.empty()) {
            setzeStartende(p.v, *p.turnier(1), 0, 1, startende);
            t.startende = p.turnier(1)->runden.empty();
        }
        p.b->teamGeaendert(1, 1, t); // wie AblaufSeite::aufstellungen
        p.b->turnierBearbeitet(1);
        p.b->standJetztSenden();
    }
    static QString aktive(const Veranstaltung &v) // „*“ = aufgestellt
    {
        QStringList l;
        for (const Aktiver &a : findeStarter(v, 1)->aufstellung)
            l << QString::fromStdString(a.person.nachname) + (a.startet ? QStringLiteral("*") : QString());
        l.sort();
        return l.join(u' ');
    }
    static Aktiver neuerAktiver(const char *nachname) { return {{"Probe", nachname, {}, {}}, "w", "GER", false}; }

    void aufstellungVomArbeitsplatz()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, mitTeam("kennung-np1a")));
        QVERIFY(a1.sperre(1));
        QSignalSpy nichtDort(a1.b, &Netzbetrieb::teamAbgelehnt);
        const auto beimFuehren = [&] { // was das Hauptfenster beim Führen zeigt
            const auto v = a1.b->mitEmpfangenemKopf(a1.v);
            return v ? aktive(*v) : QString();
        };
        // Vor der ersten Runde: neue Person, und sie tanzt statt „Alt“.
        wechsleAktive(a1, {1, {}, neuerAktiver("Neu")}, {"Bleibt, Probe", "Neu, Probe"});
        const QString soll = QStringLiteral("Alt Bleibt* Neu*");
        QCOMPARE(aktive(a1.v), soll);
        QCOMPARE(beimFuehren(), soll); // auch bevor der Hauptrechner bestätigt hat
        QTRY_COMPARE_WITH_TIMEOUT(aktive(hr.v), soll, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(aktive(a2.v), soll, 5000);
        QCOMPARE(beimFuehren(), soll);
        // Nach Rundenbeginn steht die Aufstellung in der Runde, die Person aber weiter am Team.
        Runde r;
        r.art = Rundenart::Endrunde;
        r.startnummern = {a1.turnier(1)->meldungen.front().startnummer};
        a1.turnier(1)->runden = {r};
        wechsleAktive(a1, {1, {}, neuerAktiver("Spaet")}, {"Bleibt, Probe", "Spaet, Probe"});
        QTRY_VERIFY_WITH_TIMEOUT(aktive(hr.v).contains(QStringLiteral("Spaet")), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(startende(*hr.turnier(1), 0, *findeStarter(hr.v, 1)), (std::vector<std::string>{"Bleibt, Probe", "Spaet, Probe"}), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(aktive(a2.v).contains(QStringLiteral("Spaet")), 5000);
        QVERIFY(beimFuehren().contains(QStringLiteral("Spaet")));
        // Danach gilt wieder der Hauptrechner: Was dort am Team geändert wird, überdeckt hier nichts.
        QVERIFY(aendereAktive(hr.v, {1, "Alt, Probe", neuerAktiver("Berichtigt")}) == Aktivenfehler::Keiner);
        hr.b->standGeaendert();
        QTRY_VERIFY_WITH_TIMEOUT(beimFuehren().contains(QStringLiteral("Berichtigt")), 5000);
        QVERIFY(!beimFuehren().contains(QStringLiteral("Alt")));
        QCOMPARE(nichtDort.size(), 0);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).isEmpty());
    }

    // Trägt der Hauptrechner die Änderung vom Arbeitsplatz nicht ein, ändert sich sein Kopf nicht. Er geht trotzdem hinaus, sonst
    // erführe der Arbeitsplatz davon erst bei der nächsten Änderung dort.
    void aufstellungAbgelehntOhneNeuenKopf()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, mitTeam("kennung-kopferneut")));
        QVERIFY(a1.sperre(1));
        // Eine erste Änderung geht durch: Mit ihr steigt auch die Formatnummer im Kopf, danach ändert sich dort nichts mehr von selbst.
        wechsleAktive(a1, {1, {}, neuerAktiver("Erste")});
        QTRY_COMPARE_WITH_TIMEOUT(aktive(a2.v), QStringLiteral("Alt* Bleibt* Erste"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        const Veranstaltung vorher = a1.v;
        QVERIFY(aendereAktive(hr.v, {1, "Alt, Probe", neuerAktiver("Dort")}) == Aktivenfehler::Keiner);
        hr.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(aktive(a1.v), QStringLiteral("Bleibt* Dort* Erste"), 5000);
        a1.v = vorher; // „Aufstellungen …“ war dort schon offen
        QSignalSpy nichtDort(a1.b, &Netzbetrieb::teamAbgelehnt);
        wechsleAktive(a1, {1, "Alt, Probe", neuerAktiver("Hier")});
        QTRY_COMPARE_WITH_TIMEOUT(nichtDort.size(), 1, 5000);
        QCOMPARE(aktive(hr.v), QStringLiteral("Bleibt* Dort* Erste"));
    }

    // R2-NP-03: Zwei Rechner aus demselben Abbild hatten dieselbe Kennung und erkannten sich nicht.
    void gleicheKennungFaelltAuf()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-r2np3")));
        const auto kennung = [&](const char *n) { return Netzeinstellungen::laden(f.dir.filePath(QLatin1String(n))).rechnerKennung; };
        const QString alt = hr.b->einstellungen().rechnerKennung;
        Platz klon;
        klon.b = f.neu(QStringLiteral("KLON"), false, alt);
        QVERIFY(klon.b);
        klon.alsArbeitsplatz(); // sucht nur
        QSignalSpy fehler(klon.b, &Netzbetrieb::fehler);
        const auto gewarnt = [&] {
            return std::ranges::any_of(fehler, [](const QList<QVariant> &x) { return x.at(1).toString().contains(QStringLiteral("dieselbe Rechnerkennung")); });
        };
        QTRY_VERIFY_WITH_TIMEOUT(gewarnt(), 5000);
        QVERIFY(kennung("KLON") != alt);
        const QString neu = kennung("KLON");
        QCOMPARE(kennung("KLON"), neu); // gespeichert: ein Neustart wechselt sie nicht noch einmal
        QVERIFY(hr.b->einstellungen().neueKennung.isEmpty()); // der Rechner ohne Warnung behält seine
    }

    // G-V5: Eine bestätigte Teamänderung fehlte nach dem Wechsel auf eine ältere Sicherung still.
    void aufstellungNachAeltererSicherung()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, mitTeam("kennung-gv5")));
        const Veranstaltung kopie = hr.v;
        QVERIFY(a1.sperre(1));
        QSignalSpy fehlt(a1.b, &Netzbetrieb::bestaetigtesFehlt);
        wechsleAktive(a1, {1, {}, neuerAktiver("Neu")}, {"Bleibt, Probe", "Neu, Probe"});
        QTRY_COMPARE_WITH_TIMEOUT(aktive(hr.v), QStringLiteral("Alt Bleibt* Neu*"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        a1.b->sperreFreigeben(1);
        QTest::qWait(300);
        QCOMPARE(fehlt.size(), 0);
        hr.v = kopie;
        hr.b->standErsetzt();
        QTRY_COMPARE_WITH_TIMEOUT(fehlt.size(), 1, 15000);
        const auto liste = gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1")));
        QCOMPARE(liste.size(), 1);
        const GesicherteEingabe e = liste.first();
        QVERIFY(e.nurTeam);
        Veranstaltung ziel = hr.v;
        QVERIFY(wendeGesicherteEingabeAn(ziel, e, {}));
        QCOMPARE(aktive(ziel), QStringLiteral("Alt Bleibt* Neu*"));
    }

    static void stelleAuf(Platz &p, const std::vector<std::string> &startende, int ueber = 1) // nur die Auswahl, über Turnier `ueber`
    {
        Teamaenderung t;
        t.vorher = {aufgestellte(*findeStarter(p.v, 1))};
        t.startende = true;
        setzeStartende(p.v, *p.turnier(1), 0, 1, startende);
        p.b->teamGeaendert(ueber, 1, t);
        p.b->turnierBearbeitet(ueber);
        p.b->standJetztSenden();
    }

    // Prüfrunde 4, R4-NP-1: Nach einer zweiten Änderung desselben Teams meldete der Arbeitsplatz beim nächsten Bereitstellen die erste
    // als fehlend, und „Übernehmen“ holte die überholte Aufstellung zurück.
    void aufstellungZweimalGeaendert_data()
    {
        QTest::addColumn<int>("zweite");
        QTest::addColumn<bool>("sicherungDazwischen");
        QTest::addColumn<QString>("soll");
        QTest::newRow("zurück") << 0 << false << QStringLiteral("Alt* Bleibt* Neu");
        QTest::newRow("jemand Drittes") << 1 << false << QStringLiteral("Alt Bleibt* Dritte* Neu");
        QTest::newRow("danach am Hauptrechner") << 2 << false << QStringLiteral("Alt* Bleibt* Neu");
        QTest::newRow("über das zweite Turnier zurück") << 3 << false << QStringLiteral("Alt* Bleibt* Neu");
        QTest::newRow("Sicherung zwischen beiden") << 1 << true << QStringLiteral("Alt Bleibt* Dritte* Neu");
    }
    void aufstellungZweimalGeaendert()
    {
        QFETCH(int, zweite);
        QFETCH(bool, sicherungDazwischen);
        QFETCH(QString, soll);
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, mitTeam(qPrintable(QStringLiteral("kennung-r4np1-%1%2").arg(zweite).arg(sicherungDazwischen)))));
        QVERIFY(a1.sperre(1));
        const auto angekommen = [&](const QString &x) {
            return QTest::qWaitFor([&] { return aktive(hr.v) == x && a1.b->nichtUebertragen() == 0; }, 5000);
        };
        wechsleAktive(a1, {1, {}, neuerAktiver("Neu")}, {"Bleibt, Probe", "Neu, Probe"});
        QVERIFY(angekommen(QStringLiteral("Alt Bleibt* Neu*")));
        QTest::qWait(300); // der Kopf danach
        const Veranstaltung dazwischen = hr.v;
        const std::vector<std::string> wiederAlt{"Alt, Probe", "Bleibt, Probe"};
        if (zweite == 1) {
            wechsleAktive(a1, {1, {}, neuerAktiver("Dritte")}, {"Bleibt, Probe", "Dritte, Probe"});
        } else if (zweite == 2) {
            setzeStartende(hr.v, *hr.turnier(1), 0, 1, wiederAlt);
            hr.b->standGeaendert();
        } else if (zweite == 3) {
            QVERIFY(a1.sperre(2));
            stelleAuf(a1, wiederAlt, 2);
        } else {
            stelleAuf(a1, wiederAlt);
        }
        QVERIFY(angekommen(soll));
        QTest::qWait(300);
        for (int t : {1, 2})
            a1.b->sperreFreigeben(t);
        QTest::qWait(300);
        QSignalSpy fehlt(a1.b, &Netzbetrieb::bestaetigtesFehlt);
        Veranstaltung datei;
        QVERIFY(ausJson(nachJson(sicherungDazwischen ? dazwischen : hr.v), datei)); // gespeichert und wieder geöffnet
        const quint64 vorher = a1.b->knoten()->verbindung()->amtszeitHauptrechner();
        hr.v = datei;
        hr.b->standErsetzt();
        QVERIFY(QTest::qWaitFor([&] { return a1.b->kannBuchen() && a1.b->knoten()->verbindung()->amtszeitHauptrechner() > vorher; }, 15000));
        QTest::qWait(1200);
        QList<GesicherteEingabe> teams;
        for (const GesicherteEingabe &e : gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))))
            if (e.nurTeam)
                teams << e;
        QCOMPARE(fehlt.size(), sicherungDazwischen ? 1 : 0);
        QCOMPARE(teams.size(), sicherungDazwischen ? 1 : 0);
        QCOMPARE(aktive(hr.v), sicherungDazwischen ? QStringLiteral("Alt Bleibt* Neu*") : soll);
        if (sicherungDazwischen) { // nur die zweite fehlt, und sie ergibt den letzten Stand
            Veranstaltung ziel = hr.v;
            QVERIFY(wendeGesicherteEingabeAn(ziel, teams.first(), {}));
            QCOMPARE(aktive(ziel), soll);
        }
    }

    // Gegenprüfung zur Prüfrunde 3, N3: Der Hauptrechner hat dasselbe Team inzwischen selbst geändert und trägt die Änderung vom
    // Arbeitsplatz nicht ein. Dort gilt sie dann nicht als erledigt, sondern liegt in der Prüfliste.
    void aufstellungGleichzeitigGeaendert()
    {
        for (const bool unterbrochen : {false, true}) {
            Feld f;
            Platz hr, a1, a2;
            QVERIFY(aufbau(f, hr, a1, a2, mitTeam(unterbrochen ? "kennung-n3b" : "kennung-n3a")));
            QVERIFY(a1.sperre(1));
            QSignalSpy nichtDort(a1.b, &Netzbetrieb::teamAbgelehnt);
            if (unterbrochen)
                a1.b->knoten()->setzeNetzUnterbrochen(true);
            QVERIFY(aendereAktive(hr.v, {1, "Alt, Probe", neuerAktiver("Dort")}) == Aktivenfehler::Keiner);
            if (unterbrochen)
                hr.b->standJetztSenden(); // sonst erfährt es der Arbeitsplatz erst mit der Antwort
            wechsleAktive(a1, {1, "Alt, Probe", neuerAktiver("Hier")});
            if (unterbrochen)
                a1.b->knoten()->setzeNetzUnterbrochen(false);
            QTRY_COMPARE_WITH_TIMEOUT(nichtDort.size(), 1, 15000);
            QCOMPARE(aktive(hr.v), QStringLiteral("Bleibt* Dort*"));
            QCOMPARE(nichtDort[0][0].toInt(), 1);
            const GesicherteEingabe e = leseGesicherteEingabe(nichtDort[0][2].toString());
            QVERIFY(e.lesbar());
            const auto zeilen = vergleicheMitStand(hr.v, e);
            QVERIFY(std::any_of(zeilen.begin(), zeilen.end(), [](const auto &z) { return z.hinweis.contains(QStringLiteral("Hier")); }));
            // Prüfrunde 3, G-V7: Übernommen wird nur die Aufstellung, das Turnier steht nicht wieder wie beim Sichern.
            QVERIFY(e.nurTeam);
            Veranstaltung ziel = hr.v;
            ziel.turniere.front().titel = "inzwischen geändert";
            ziel.turniere.front().runden = {Runde{}};
            QVERIFY(prueflisteVerlust(ziel, e).isEmpty());
            QVERIFY(wendeGesicherteEingabeAn(ziel, e, {}));
            QCOMPARE(ziel.turniere.front().titel, std::string("inzwischen geändert"));
            QCOMPARE(ziel.turniere.front().runden.size(), size_t(1));
            // Der Arbeitsplatz zeigt wieder den Hauptrechner und führt das Turnier weiter.
            QVERIFY(a1.b->haeltSperre(1));
            QTRY_COMPARE_WITH_TIMEOUT(aktive(*a1.b->mitEmpfangenemKopf(a1.v)), QStringLiteral("Bleibt* Dort*"), 5000);
            QTRY_VERIFY_WITH_TIMEOUT(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).isEmpty(), 5000);
            a1.turnier(1)->titel = "weiter";
            a1.b->turnierBearbeitet(1);
            a1.b->standJetztSenden();
            QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("weiter"), 5000);
            QCOMPARE(nichtDort.size(), 1);
        }
    }

    // Der Hauptrechner gibt frei, während „Aufstellungen …“ offen ist: Was der Dialog dann einträgt, liegt in der Prüfliste.
    void aufstellungNachVerlorenerSperre()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, mitTeam("kennung-np1d")));
        QVERIFY(a1.sperre(1));
        a1.b->setzeAufschub([] { return true; });
        QVERIFY(hr.b->sperreAufheben(1));
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->haeltSperre(1), 3000);
        wechsleAktive(a1, {1, {}, neuerAktiver("Neu")}, {"Bleibt, Probe", "Neu, Probe"});
        const GesicherteEingabe e = leseGesicherteEingabe(a1.b->sichereVerspaetete(1)); // ruft Hauptfenster::bearbeitet
        QVERIFY(e.lesbar());
        Veranstaltung ziel = hr.v;
        QVERIFY(wendeGesicherteEingabeAn(ziel, e, {}));
        QCOMPARE(aktive(ziel), QStringLiteral("Alt Bleibt* Neu*"));
    }

    // Hauptrechner nicht erreichbar, dann Absturz: Die Aufstellung kommt beim nächsten Verbinden an. Führt inzwischen ein
    // anderer Arbeitsplatz das Turnier, liegt sie in der Prüfliste.
    void aufstellungUeberstehtAbsturz()
    {
        for (const int fall : {0, 1, 2}) { // 2: geschrieben gegenüber einer anderen Bereitstellung
            const bool uebernommen = fall > 0;
            Feld f;
            Platz hr, a1, a2, neu;
            const char *kennung = fall == 2 ? "kennung-np1e" : uebernommen ? "kennung-np1c" : "kennung-np1b";
            QVERIFY(aufbau(f, hr, a1, a2, mitTeam(kennung)));
            const QString id = a1.b->einstellungen().rechnerKennung;
            QVERIFY(a1.sperre(1));
            a1.b->knoten()->setzeNetzUnterbrochen(true);
            // Nur das Team, nichts am Turnier selbst.
            wechsleAktive(a1, {1, {}, neuerAktiver("Neu")}, {"Bleibt, Probe", "Neu, Probe"});
            const QDir laufend(f.dir.filePath(QStringLiteral("AP1/laufend")));
            QCOMPARE(laufend.entryList(QDir::Files).size(), 1);
            const QString datei = laufend.filePath(laufend.entryList(QDir::Files).first()), kopie = f.dir.filePath(QStringLiteral("absturz.json"));
            QVERIFY(QFile::copy(datei, kopie));
            std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == a1.b; });
            QDir(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen"))).removeRecursively();
            QVERIFY(QDir().mkpath(laufend.path()));
            QFile::remove(datei);
            QVERIFY(QFile::copy(kopie, datei));
            if (fall == 2) {
                QFile d(datei);
                QVERIFY(d.open(QIODevice::ReadWrite));
                QJsonObject o = QJsonDocument::fromJson(d.readAll()).object();
                QVERIFY(!o.value(QStringLiteral("nurTeam")).toString().isEmpty());
                o.insert(QStringLiteral("nurTeam"), QStringLiteral("1/anderer"));
                QVERIFY(d.resize(0) && d.seek(0) && d.write(QJsonDocument(o).toJson()) > 0);
            }
            if (uebernommen) {
                QVERIFY(hr.b->sperreAufheben(1));
                QVERIFY(a2.sperre(1));
                a2.turnier(1)->titel = "inzwischen geändert";
                a2.b->turnierBearbeitet(1);
                a2.b->standJetztSenden();
                QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("inzwischen geändert"), 5000);
            }
            neu.b = f.neu(QStringLiteral("AP1"), false, id);
            QVERIFY(neu.b);
            neu.alsArbeitsplatz();
            QSignalSpy erledigt(neu.b, &Netzbetrieb::laufendErledigt);
            QTRY_VERIFY_WITH_TIMEOUT(finde(neu.b, QLatin1String(kennung)).has_value(), 3000);
            QCOMPARE(neu.b->verbinden(*finde(neu.b, QLatin1String(kennung))), Netzbetrieb::Verbinden::Ok);
            const QString soll = QStringLiteral("Alt Bleibt* Neu*");
            QTRY_COMPARE_WITH_TIMEOUT(erledigt.size(), 1, 8000);
            if (!uebernommen) {
                QTRY_COMPARE_WITH_TIMEOUT(aktive(hr.v), soll, 8000);
                continue;
            }
            QCOMPARE(aktive(hr.v), QStringLiteral("Alt* Bleibt*"));
            const GesicherteEingabe e = leseGesicherteEingabe(erledigt.first().at(1).toString());
            QVERIFY(e.lesbar());
            const auto zeilen = vergleicheMitStand(hr.v, e);
            QVERIFY(std::any_of(zeilen.begin(), zeilen.end(), [](const auto &z) { return z.was.contains(QStringLiteral("Team Erfunden")); }));
            QCOMPARE(e.nurTeam, fall == 1); // G-V7; sonst fehlt am neuen Hauptrechner womöglich mehr als die Aufstellung
            if (fall == 2)
                continue;
            Veranstaltung ziel = hr.v;
            QVERIFY(wendeGesicherteEingabeAn(ziel, e, {}));
            QCOMPARE(aktive(ziel), soll);
            QCOMPARE(ziel.turniere.front().titel, std::string("inzwischen geändert")); // G-V7
        }
    }

    void stammdatenAmArbeitsplatzGesperrt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-s9")));
        QVERIFY(a1.sperre(1));
        QSignalSpy verworfen(a1.b, &Netzbetrieb::stammdatenVerworfen);
        a1.v.starter.front().partner.nachname = "Geändert";
        a1.turnier(1)->titel = "mit Stammdaten";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QCOMPARE(verworfen.size(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->titel == "mit Stammdaten", 5000);
        QCOMPARE(hr.v.starter.front().partner.nachname, std::string("Probe1"));
        // Arbeitsstand mit empfangenem Kopf: Stammdaten zurück, Turnier bleibt.
        const auto zurueck = a1.b->mitEmpfangenemKopf(a1.v);
        QVERIFY(zurueck);
        QCOMPARE(zurueck->starter.front().partner.nachname, std::string("Probe1"));
        QCOMPARE(zurueck->turniere.front().titel, std::string("mit Stammdaten"));
    }

    // ------------------------------------- Sperrbereiche des Kopfs (2026-12-21)

    void kopfteilNurFelderDesBereichs()
    {
        Veranstaltung v = probe2b("kennung-k0");
        v.titel = "Frühjahrspokal";
        v.flaechen.push_back({1, "A", "Parkett", 20, 14, "Halle 1"});
        v.turniere[0].flaecheId = 1;
        v.zahlungen.push_back([] {
            Zahlung z;
            z.kennung = "z-k0";
            z.starterId = 1;
            z.betrag = 500;
            return z;
        }());
        v.wrCheckin.push_back({7, "2027-03-14", WrAnwesenheit::Anwesend, "09:00"});
        const QJsonObject t = kopfteil(v, kSperreVeranstaltung);
        QCOMPARE(t.value(QStringLiteral("titel")).toString(), QStringLiteral("Frühjahrspokal"));
        for (const char *verboten : {"starter", "zahlungen", "checkin", "flaechen", "turniere", "wertungsrichter", "panels"})
            QVERIFY2(!t.contains(QLatin1String(verboten)), verboten);
        // Anwenden auf einen anderen Stand: nur die Felder des Bereichs.
        Veranstaltung hr = probe2b("kennung-k0");
        hr.zahlungen = v.zahlungen;
        hr.zahlungen.push_back(hr.zahlungen.front());
        hr.zahlungen.back().kennung = "z-hr";
        hr.wrCheckin = v.wrCheckin;
        QVERIFY(wendeKopfteilAn(hr, kSperreVeranstaltung, t));
        QCOMPARE(hr.titel, std::string("Frühjahrspokal"));
        QCOMPARE(hr.zahlungen.size(), size_t(2));
        QCOMPARE(hr.wrCheckin.size(), size_t(1));
        QVERIFY(hr.flaechen.empty());
        // Flächen: entfernte Fläche verliert ihre Zuordnung, außer bei fremd gehaltenen Turnieren.
        hr.flaechen = v.flaechen;
        hr.turniere[0].flaecheId = 1;
        hr.turniere[1].flaecheId = 1;
        // Im Zeitplan bleiben die Blöcke der gelöschten Fläche, ohne Fläche.
        Zeitplanposition block;
        block.id = 1;
        block.art = Positionsart::FreierBlock;
        block.titel = "Show";
        hr.zeitplan.tage = {{"2027-03-14", 1, "10:00", {block}}};
        QVERIFY(wendeKopfteilAn(hr, kSperreFlaechen, QJsonObject{{QStringLiteral("flaechen"), QJsonArray()}}, {2}));
        QVERIFY(hr.flaechen.empty());
        QCOMPARE(hr.turniere[0].flaecheId, 0);
        QCOMPARE(hr.turniere[1].flaecheId, 1);
        QCOMPARE(hr.zeitplan.tage.size(), size_t(1));
        QCOMPARE(hr.zeitplan.tage[0].flaecheId, 0);
        QCOMPARE(hr.zeitplan.tage[0].positionen.size(), size_t(1));
        // Turnierliste: Reihenfolge, neues Turnier, Löschen eines fremd gehaltenen abgelehnt.
        Veranstaltung ap = probe2b("kennung-k0");
        Turnier neu = ap.turniere[0];
        neu.id = 3;
        neu.titel = "Turnier 3";
        ap.turniere.insert(ap.turniere.begin(), neu);
        const QJsonObject liste = kopfteil(ap, kSperreTurniere, {1, 2});
        QCOMPARE(liste.value(QStringLiteral("neu")).toObject().keys(), QStringList{QStringLiteral("3")});
        Veranstaltung ziel = probe2b("kennung-k0");
        QVERIFY(wendeKopfteilAn(ziel, kSperreTurniere, liste));
        QCOMPARE(ziel.turniere.size(), size_t(3));
        QCOMPARE(ziel.turniere.front().id, 3);
        ap.turniere.pop_back(); // Turnier 2 gelöscht
        QString grund;
        QVERIFY(!wendeKopfteilAn(ziel, kSperreTurniere, kopfteil(ap, kSperreTurniere, {1, 2, 3}), {2}, &grund));
        QVERIFY(grund.contains(QStringLiteral("Turnier 2")));
        QCOMPARE(ziel.turniere.size(), size_t(3));
        QCOMPARE(sperrbereichName(ziel, kSperreVeranstaltung), QStringLiteral("Stammdaten der Veranstaltung"));
        QCOMPARE(sperrbereichName(ziel, QStringLiteral("turnier:2")), QStringLiteral("Turnier „Turnier 2“"));
        // Erlaubtes Löschen nimmt das Turnier auch aus dem Zeitplan.
        Zeitplanposition runde;
        runde.id = 1;
        runde.turnierId = 2;
        runde.runde = "endrunde";
        block.id = 2;
        ziel.zeitplan.tage = {{"2027-03-14", 1, "10:00", {runde, block}}};
        QVERIFY(wendeKopfteilAn(ziel, kSperreTurniere, kopfteil(ap, kSperreTurniere, {1, 2, 3})));
        QCOMPARE(ziel.turniere.size(), size_t(2));
        QCOMPARE(ziel.zeitplan.tage[0].positionen.size(), size_t(1));
        QCOMPARE(ziel.zeitplan.tage[0].positionen[0].id, 2);
    }

    // Turnier 2 tanzt gemeinsam mit Turnier 1, seine Paare stehen dort.
    static void kombiniere(Veranstaltung &v)
    {
        Turnier &f = v.turniere[0], &p = v.turniere[1];
        f.kombination.mitTurnierIds = {p.id};
        for (Meldung m : p.meldungen) {
            m.ursprungTurnierId = p.id;
            f.meldungen.push_back(m);
        }
        p.meldungen.clear();
    }

    // Löscht ein Arbeitsplatz ein kombiniertes Turnier, gingen am Hauptrechner die Paare des Partners verloren.
    void kombiniertesTurnierAmArbeitsplatzGeloescht()
    {
        Veranstaltung v = probe2b("kennung-kombi");
        const size_t paare = v.turniere[1].meldungen.size();
        QVERIFY(paare > 0);
        kombiniere(v);
        const size_t alle = v.turniere[0].meldungen.size();
        Veranstaltung ap = v, ziel = v;
        entferneTurnier(ap, 1); // Partner gelöscht: Die Paare bleiben im führenden, das ihn nicht mehr nennt
        QVERIFY(wendeKopfteilAn(ziel, kSperreTurniere, kopfteil(ap, kSperreTurniere, {1, 2})));
        QCOMPARE(ziel.turniere.size(), size_t(1));
        QVERIFY(ziel.turniere[0].kombination.mitTurnierIds.empty());
        QCOMPARE(ziel.turniere[0].meldungen.size(), alle);
        // Führendes gelöscht, der Partner ist anderswo in Arbeit: abgelehnt, nichts geändert.
        ap = ziel = v;
        entferneTurnier(ap, 0);
        QString grund;
        QVERIFY(!wendeKopfteilAn(ziel, kSperreTurniere, kopfteil(ap, kSperreTurniere, {1, 2}), {2}, &grund));
        QVERIFY2(grund.contains(QStringLiteral("gemeinsam")), qPrintable(grund));
        QCOMPARE(ziel.turniere.size(), size_t(2));
        QCOMPARE(ziel.turniere[0].meldungen.size(), alle);

        // Der ganze Weg vom Arbeitsplatz zum Hauptrechner und zurück.
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QVERIFY(a1.bereich(kSperreTurniere));
        entferneTurnier(a1.v, 0);
        a1.b->kopfBearbeitet(kSperreTurniere);
        a1.b->standJetztSenden();
        QTRY_VERIFY_WITH_TIMEOUT(!hr.turnier(1) && a1.b->nichtUebertragen() == 0, 5000);
        QCOMPARE(hr.turnier(2)->meldungen.size(), paare);
        QTRY_VERIFY_WITH_TIMEOUT(!a2.turnier(1), 5000);
        QCOMPARE(a2.turnier(2)->meldungen.size(), paare);
        QCOMPARE(a1.turnier(2)->meldungen.size(), paare);
    }

    void flaechenAmArbeitsplatzHauptrechnerAbgelehnt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-k1")));
        QVERIFY(a1.bereich(kSperreFlaechen));
        QVERIFY(a1.b->haeltBereich(kSperreFlaechen));
        // Hauptrechner und zweiter Arbeitsplatz: abgelehnt, mit Rechnername.
        QSignalSpy hrAntwort(hr.b, &Netzbetrieb::bereichErgebnis);
        hr.b->bereichAnfordern(kSperreFlaechen);
        QCOMPARE(hrAntwort.size(), 1); // am Hauptrechner sofort
        QVERIFY(!hrAntwort.first().at(1).toBool());
        QCOMPARE(hrAntwort.first().at(2).toString(), QStringLiteral("AP1"));
        QVERIFY(!hr.b->haeltBereich(kSperreFlaechen));
        QCOMPARE(hr.b->bereichBei(kSperreFlaechen), QStringLiteral("AP1"));
        QVERIFY(!a2.bereich(kSperreFlaechen));
        QTRY_COMPARE_WITH_TIMEOUT(a2.b->bereichBei(kSperreFlaechen), QStringLiteral("AP1"), 3000);
        QVERIFY(hr.b->statusText().contains(QStringLiteral("Stammdatenbereich")));
        // Andere Bereiche bleiben frei.
        QVERIFY(hr.bereich(kSperreVeranstaltung));
        // Bearbeiten am Arbeitsplatz: nur der Ausschnitt geht hinaus.
        QSignalSpy verworfen(a1.b, &Netzbetrieb::stammdatenVerworfen);
        a1.v.flaechen.push_back({1, "A", "Parkett", 20, 14, "Halle 1"});
        a1.b->kopfBearbeitet(kSperreFlaechen);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.flaechen.size(), size_t(1), 5000);
        QCOMPARE(hr.v.flaechen.front().halle, std::string("Halle 1"));
        QTRY_COMPARE_WITH_TIMEOUT(a2.v.flaechen.size(), size_t(1), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        QCOMPARE(verworfen.size(), 0);
        Veranstaltung geladen;
        QVERIFY(lade(hr.datei, geladen));
        QCOMPARE(geladen.flaechen.size(), size_t(1));
        // Ein Starter am Arbeitsplatz geändert: nicht gehalten -> verworfen.
        a1.v.starter.front().partner.nachname = "Heimlich";
        a1.v.flaechen.front().belag = "Holz";
        a1.b->kopfBearbeitet(kSperreFlaechen);
        a1.b->standJetztSenden();
        QCOMPARE(verworfen.size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.flaechen.front().belag, std::string("Holz"), 5000);
        QCOMPARE(hr.v.starter.front().partner.nachname, std::string("Probe1"));
        // Freigeben: dann bekommt sie der Hauptrechner.
        a1.b->bereichFreigeben(kSperreFlaechen);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(kSperreFlaechen).isEmpty(), 3000);
        QVERIFY(hr.bereich(kSperreFlaechen));
        QVERIFY(!a1.bereich(kSperreFlaechen));
        QCOMPARE(a1.b->bereichBei(kSperreFlaechen), QStringLiteral("HR"));
    }

    // DTV 2.9: Neu geladene Startbuchdaten stehen danach auf allen Rechnern im Netz.
    void startbuchKommtBeimNebenplatzAn()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-startbuch")));
        QVERIFY(!hr.v.starter.empty());
        Startbuchstand s;
        s.turnierart = "Standard";
        s.startklasse = "C";
        s.punkte = 77;
        s.verwarnungSchritt = true;
        QVERIFY(hr.bereich(kSperreVeranstaltung));
        hr.v.starter.front().startbuch = {s};
        hr.b->standGeaendert();
        for (Platz *p : {&a1, &a2}) {
            QTRY_COMPARE_WITH_TIMEOUT(p->v.starter.front().startbuch.size(), std::size_t(1), 5000);
            QCOMPARE(p->v.starter.front().startbuch.front().punkte, 77);
            QVERIFY(p->v.starter.front().startbuch.front().verwarnungSchritt);
        }
    }
    void hauptrechnerHaeltStammdatenUndGibtFrei()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-k2")));
        QVERIFY(hr.bereich(kSperreVeranstaltung));
        QVERIFY(hr.b->haeltBereich(kSperreVeranstaltung));
        QSignalSpy s(a1.b, &Netzbetrieb::bereichErgebnis);
        a1.b->bereichAnfordern(kSperreVeranstaltung);
        QTRY_COMPARE_WITH_TIMEOUT(s.size(), 1, 3000);
        QVERIFY(!s.first().at(1).toBool());
        QCOMPARE(s.first().at(2).toString(), QStringLiteral("HR"));
        // Zwei Halter am selben Rechner: frei erst, wenn beide abgeben.
        hr.b->bereichAnfordern(kSperreVeranstaltung, QStringLiteral("zweite"));
        hr.b->bereichFreigeben(kSperreVeranstaltung);
        QVERIFY(hr.b->haeltBereich(kSperreVeranstaltung));
        hr.b->bereichFreigeben(kSperreVeranstaltung, QStringLiteral("zweite"));
        QVERIFY(!hr.b->haeltBereich(kSperreVeranstaltung));
        QVERIFY(a1.bereich(kSperreVeranstaltung));
        // Turnierfenster und Turnierseite am Hauptrechner teilen sich die Turniersperre.
        QVERIFY(hr.sperre(1));
        QVERIFY(hr.bereich(QStringLiteral("turnier:1")));
        hr.b->sperreFreigeben(1); // Turnierfenster zu
        QVERIFY(hr.b->haeltSperre(1));
        QVERIFY(!a2.sperre(1));
        hr.b->bereichFreigeben(QStringLiteral("turnier:1")); // Seite verlassen
        QVERIFY(!hr.b->haeltSperre(1));
        QVERIFY(a2.sperre(1));
        QCOMPARE(hr.b->bereichBei(QStringLiteral("turnier:1")), QStringLiteral("AP2"));
    }

    // Startgeld-Buchung eines anderen Arbeitsplatzes überlebt einen gleichzeitigen
    // Auftrag „kopf:veranstaltung“ (Zahlungen gehören nicht zum Ausschnitt).
    void zahlungUeberlebtKopfauftrag()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-k3");
        v.turniere[0].startgeld = 1500;
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QVERIFY(a1.bereich(kSperreVeranstaltung));
        a1.v.titel = "Herbstpokal – neu";
        a1.b->kopfBearbeitet(kSperreVeranstaltung);
        QVERIFY(a2.b->zahlungStellen(zahlung("z-k3", 2, 1500)));
        a1.b->standJetztSenden();
        QTRY_VERIFY_WITH_TIMEOUT(hr.v.titel == "Herbstpokal – neu" && hr.v.zahlungen.size() == 1, 5000);
        // Noch einmal bearbeiten: die Buchung bleibt am Hauptrechner, in der Datei und am Sperrinhaber.
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.zahlungen.size(), size_t(1), 5000);
        a1.v.titel = "Herbstpokal – zweimal";
        a1.b->kopfBearbeitet(kSperreVeranstaltung);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.titel, std::string("Herbstpokal – zweimal"), 5000);
        QCOMPARE(hr.v.zahlungen.size(), size_t(1));
        QTRY_COMPARE_WITH_TIMEOUT(a2.v.titel, std::string("Herbstpokal – zweimal"), 5000);
        QCOMPARE(a1.v.zahlungen.size(), size_t(1));
        QCOMPARE(a1.v.titel, std::string("Herbstpokal – zweimal"));
        Veranstaltung geladen;
        QVERIFY(lade(hr.datei, geladen));
        QCOMPARE(geladen.zahlungen.size(), size_t(1));
        QCOMPARE(geladen.titel, std::string("Herbstpokal – zweimal"));
    }

    void sperrenWerdenBeimTrennenFreigegeben()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-k4")));
        QVERIFY(a1.bereich(kSperreFlaechen));
        QVERIFY(a1.sperre(2));
        QTRY_COMPARE_WITH_TIMEOUT(hr.b->sperren().size(), 2, 3000);
        a1.b->beenden();
        // Ausdrücklich freigegeben, nicht erst nach dem Verfall (Testfrist 800 ms).
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 500);
        QVERIFY(hr.bereich(kSperreFlaechen));
        QVERIFY(a2.sperre(2));
    }

    void loeschenEinesFremdGehaltenenTurniersAbgelehnt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-k5")));
        QVERIFY(a2.sperre(1));
        QVERIFY(a1.bereich(kSperreTurniere));
        // Neues Turnier anlegen geht durch und erreicht alle.
        Turnier neu = a1.v.turniere[1];
        neu.id = 3;
        neu.titel = "Turnier 3";
        a1.v.turniere.push_back(neu);
        a1.b->kopfBearbeitet(kSperreTurniere);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.turniere.size(), size_t(3), 5000);
        QCOMPARE(hr.v.turniere.back().titel, std::string("Turnier 3"));
        QTRY_COMPARE_WITH_TIMEOUT(a2.v.turniere.size(), size_t(3), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        // Turnier 1 löschen, das AP2 hält: abgelehnt mit Rechnername.
        QSignalSpy verloren(a1.b, &Netzbetrieb::bereichVerloren);
        a1.v.turniere.erase(a1.v.turniere.begin());
        a1.b->kopfBearbeitet(kSperreTurniere);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(verloren.size(), 1, 5000);
        QCOMPARE(verloren.first().at(0).toString(), kSperreTurniere);
        QVERIFY2(verloren.first().at(1).toString().contains(QStringLiteral("AP2")),
                 qPrintable(verloren.first().at(1).toString()));
        QVERIFY(QFile::exists(verloren.first().at(2).toString())); // Eingabe gesichert
        QCOMPARE(hr.v.turniere.size(), size_t(3));
        QVERIFY(hr.turnier(1));
        QVERIFY(!a1.b->haeltBereich(kSperreTurniere));
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(kSperreTurniere).isEmpty(), 3000);
    }

    // Startliste am Arbeitsplatz (2026-12-21): Seite hält turnier:<id>,
    // die Änderung kommt am Hauptrechner an, dessen Seite wird abgewiesen.
    void startlisteAmArbeitsplatzMitTurniersperre()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-k6")));
        const QString b = QStringLiteral("turnier:1");
        QVERIFY(a1.bereich(b));
        QVERIFY(a1.b->haeltSperre(1));
        // Hauptrechner-Seite und zweiter Arbeitsplatz: abgelehnt mit Name.
        QSignalSpy hrAntwort(hr.b, &Netzbetrieb::bereichErgebnis);
        hr.b->bereichAnfordern(b);
        QCOMPARE(hrAntwort.size(), 1);
        QVERIFY(!hrAntwort.first().at(1).toBool());
        QCOMPARE(hrAntwort.first().at(2).toString(), QStringLiteral("AP1"));
        QCOMPARE(hr.b->bereichBei(b), QStringLiteral("AP1"));
        QVERIFY(!a2.bereich(b));
        // Meldung herausnehmen und Startnummer ändern: kommt am Hauptrechner an.
        const size_t vorher = a1.turnier(1)->meldungen.size();
        a1.turnier(1)->meldungen.pop_back();
        a1.turnier(1)->meldungen.front().startnummer = 77;
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->meldungen.size(), vorher - 1, 5000);
        QCOMPARE(hr.turnier(1)->meldungen.front().startnummer, 77);
        QTRY_COMPARE_WITH_TIMEOUT(a2.turnier(1)->meldungen.size(), vorher - 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 3000);
        // Turnierfenster und Seite am Arbeitsplatz teilen sich die Sperre.
        QVERIFY(a1.sperre(1));
        a1.b->bereichFreigeben(b); // Seite verlassen
        QVERIFY(a1.b->haeltSperre(1));
        a1.b->sperreFreigeben(1); // Fenster zu
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(b).isEmpty(), 3000);
        QVERIFY(hr.bereich(b));
    }

    // ------------------------------- Befunde des Netzwerk-Prüfers (2026-12-21)

    // Befund 1: abgelehnter Turnier-Auftrag – gesichert wird der aktuelle
    // Arbeitsstand, auch die nach dem Senden gemachte Eingabe.
    void abgelehnterTurnierauftragSichertSpaetereEingaben()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-p1")));
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->meldungen.front().startnummer = 11;
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        a1.turnier(1)->meldungen.front().startnummer = 22; // spätere Eingabe
        a1.b->turnierBearbeitet(1);
        QSignalSpy abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        netz::Auftrag a;
        a.bereich = QStringLiteral("turnier:1");
        a.urheber = a1.b->einstellungen().rechnerKennung;
        a.auftragNr = 999999;
        emit a1.b->knoten()->auftragAbgelehnt(a, QStringLiteral("inzwischen von anderer Stelle geändert"));
        QCOMPARE(abgelehnt.size(), 1);
        QFile datei(abgelehnt.first().at(2).toString());
        QVERIFY(datei.open(QIODevice::ReadOnly));
        const QJsonObject stand = QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("stand")).toObject();
        QVERIFY2(QJsonDocument(stand).toJson(QJsonDocument::Compact).contains("\"startnummer\":22"),
                 "spätere Eingabe nicht gesichert");
        QVERIFY(!a1.b->haeltSperre(1));
    }

    // Befund 2: Ein Auftrag „kopf:veranstaltung“ auf veraltetem Stand darf eine
    // Änderung des Hauptrechners nicht überschreiben.
    void veralteterKopfauftragUeberschreibtHauptrechnerNicht()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-p2")));
        QVERIFY(a1.bereich(kSperreVeranstaltung));
        QSignalSpy verloren(a1.b, &Netzbetrieb::bereichVerloren);
        hr.v.titel = "Titel vom Hauptrechner";
        hr.b->standJetztSenden();
        a1.v.turnierstaette.ort = "Ort vom Arbeitsplatz"; // ohne den neuen Stand gesehen zu haben
        a1.b->kopfBearbeitet(kSperreVeranstaltung);
        a1.b->standJetztSenden();
        QTRY_VERIFY_WITH_TIMEOUT(!verloren.isEmpty(), 5000);
        QCOMPARE(hr.v.titel, std::string("Titel vom Hauptrechner"));
        QCOMPARE(verloren.last().at(0).toString(), kSperreVeranstaltung);
        QTRY_COMPARE_WITH_TIMEOUT(a2.v.titel, std::string("Titel vom Hauptrechner"), 5000);
    }

    // Befund 2: Turnierliste – nur Reihenfolge und neue IDs, unbekannte bleiben.
    void turnierlisteBehaeltUnbekannteTurniere()
    {
        Veranstaltung ap = probe2b("kennung-p2b");
        std::reverse(ap.turniere.begin(), ap.turniere.end());
        const QJsonObject teil = kopfteil(ap, kSperreTurniere, {1, 2});
        Veranstaltung hr = probe2b("kennung-p2b");
        Turnier drei = hr.turniere.front();
        drei.id = 3;
        drei.titel = "Am Hauptrechner angelegt";
        hr.turniere.push_back(drei);
        QVERIFY(wendeKopfteilAn(hr, kSperreTurniere, teil));
        QCOMPARE(hr.turniere.size(), size_t(3));
        QCOMPARE(hr.turniere[0].id, 2);
        QCOMPARE(hr.turniere[1].id, 1);
        QCOMPARE(hr.turniere[2].id, 3);
    }

    // Befund 3: Turnier-Auftrag für ein Turnier, das es am Hauptrechner nicht
    // gibt, wird abgelehnt statt still verworfen.
    void auftragFuerUnbekanntesTurnierAbgelehnt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-p3")));
        Turnier neu = a1.v.turniere.front();
        neu.id = 99;
        a1.v.turniere.push_back(neu);
        QVERIFY(a1.sperre(99));
        QSignalSpy abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        a1.turnier(99)->meldungen.front().startnummer = 5;
        a1.b->turnierBearbeitet(99);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(abgelehnt.size(), 1, 5000);
        QVERIFY(QFile::exists(abgelehnt.first().at(2).toString()));
        QCOMPARE(hr.v.turniere.size(), size_t(2));
    }

    // Befund 3: Löschen eines Turniers entfernt dessen Sperre.
    void loeschenEntferntTurniersperre()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-p3b")));
        QVERIFY(a1.sperre(2));
        QVERIFY(a1.bereich(kSperreTurniere));
        a1.v.turniere.pop_back(); // Turnier 2
        a1.b->kopfBearbeitet(kSperreTurniere);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.turniere.size(), size_t(1), 5000);
        for (const netz::Sperre &s : hr.b->sperren())
            QVERIFY2(s.turnier != 2, "Sperre des gelöschten Turniers besteht weiter");
    }

    // Befund 4: Verlust der Sperre mit unbeantwortetem Auftrag – gesichert
    // (und als nicht übertragen gemeldet) wird erst nach der Antwort, einmal.
    void verlustMitUnterwegsAuftragNurNachAntwortGesichert()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-p4")));
        QVERIFY(a1.bereich(kSperreFlaechen));
        QSignalSpy verloren(a1.b, &Netzbetrieb::bereichVerloren);
        a1.v.flaechen.push_back({1, "A", "Parkett", 20, 14, "Halle 1"});
        a1.b->kopfBearbeitet(kSperreFlaechen);
        a1.b->standJetztSenden();             // unterwegs
        QVERIFY(hr.b->bereichAufheben(kSperreFlaechen)); // bevor der Auftrag ankommt
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->nichtUebertragen(), 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!verloren.isEmpty(), 3000);
        QTest::qWait(300);
        const QStringList dateien = QDir(QDir(a1.b->einstellungen().datenOrdner).filePath(QStringLiteral("nicht-uebertragen")))
                                        .entryList({QStringLiteral("*flaechen.json")}, QDir::Files);
        QCOMPARE(dateien.size(), 1);
        int mitPfad = 0;
        for (const auto &z : verloren)
            mitPfad += !z.at(2).toString().isEmpty();
        QCOMPARE(mitPfad, 1);
        QVERIFY(hr.v.flaechen.empty());
    }

    // ------------------------------------------------- Prüfliste (2026-12-21)

    static QString schreibe(const QString &ordner, const QString &name, const QByteArray &inhalt)
    {
        QDir().mkpath(ordner);
        const QString pfad = QDir(ordner).filePath(name);
        QFile d(pfad);
        if (!d.open(QIODevice::WriteOnly) || d.write(inhalt) != inhalt.size())
            return {};
        return pfad;
    }

    static int jsonDateien(const QString &ordner)
    {
        return static_cast<int>(QDir(ordner).entryList({QStringLiteral("*.json")}, QDir::Files).size());
    }

    // Beide Formate, alte Datei ohne Rechner, kaputte Datei, andere Veranstaltung.
    void prueflisteLiestBeideFormate()
    {
        QTemporaryDir dir;
        const QString ordner = nichtUebertragenOrdner(dir.path());
        Veranstaltung v = probe2b("kennung-pl1");
        const QJsonObject t1 = QJsonDocument::fromJson(QJsonDocument(nachJson(v)).toJson())
                                   .object().value(QStringLiteral("turniere")).toArray().at(0).toObject();
        // Turnier, Format vor 2026-12-21 (nur „turnier“, ohne Rechner)
        QVERIFY(!schreibe(ordner, QStringLiteral("20270314-100000-000-turnier1.json"),
                          QJsonDocument(QJsonObject{{QStringLiteral("veranstaltung"), QStringLiteral("kennung-pl1")},
                                                    {QStringLiteral("turnier"), 1},
                                                    {QStringLiteral("grund"), QStringLiteral("Sperre aufgehoben")},
                                                    {QStringLiteral("zeit"), QStringLiteral("2026-01-14T10:00:00")},
                                                    {QStringLiteral("stand"), t1}})
                              .toJson())
                     .isEmpty());
        // Kopf-Ausschnitt mit Rechner
        QVERIFY(!schreibe(ordner, QStringLiteral("20270314-090000-000-veranstaltung.json"),
                          QJsonDocument(QJsonObject{{QStringLiteral("veranstaltung"), QStringLiteral("kennung-pl1")},
                                                    {QStringLiteral("bereich"), kSperreVeranstaltung},
                                                    {QStringLiteral("rechner"), QStringLiteral("AP1")},
                                                    {QStringLiteral("hauptrechner"), QStringLiteral("HR")},
                                                    {QStringLiteral("zeit"), QStringLiteral("2026-01-14T09:00:00")},
                                                    {QStringLiteral("stand"), QJsonObject{{QStringLiteral("titel"), QStringLiteral("Neu")}}}})
                              .toJson())
                     .isEmpty());
        // Andere Veranstaltung
        QVERIFY(!schreibe(ordner, QStringLiteral("20270314-110000-000-flaechen.json"),
                          QJsonDocument(QJsonObject{{QStringLiteral("veranstaltung"), QStringLiteral("andere")},
                                                    {QStringLiteral("bereich"), kSperreFlaechen},
                                                    {QStringLiteral("zeit"), QStringLiteral("2026-01-14T11:00:00")},
                                                    {QStringLiteral("stand"), QJsonObject{{QStringLiteral("flaechen"), QJsonArray()}}}})
                              .toJson())
                     .isEmpty());
        // Kaputt
        QVERIFY(!schreibe(ordner, QStringLiteral("kaputt.json"), "{ nicht json").isEmpty());
        // Unterordner (erledigt) zählen nicht
        QVERIFY(!schreibe(QDir(ordner).filePath(QStringLiteral("verworfen")), QStringLiteral("alt.json"), "{}").isEmpty());

        const QList<GesicherteEingabe> l = gesicherteEingaben(dir.path());
        QCOMPARE(l.size(), 4);
        int kaputt = 0;
        for (const GesicherteEingabe &e : l) {
            if (!e.lesbar()) {
                ++kaputt;
                QVERIFY(!prueflisteHindernis(v, e).isEmpty());
                continue;
            }
            if (e.bereich == QLatin1String("turnier:1")) {
                QVERIFY(e.rechner.isEmpty());
                QVERIFY(prueflisteHindernis(v, e).isEmpty());
            } else if (e.bereich == kSperreVeranstaltung) {
                QCOMPARE(e.rechner, QStringLiteral("AP1"));
                QCOMPARE(e.hauptrechner, QStringLiteral("HR"));
                const auto u = vergleicheMitStand(v, e);
                bool titel = false;
                for (const Pruefunterschied &x : u)
                    titel = titel || (x.aktuell == QStringLiteral("Herbstpokal") && x.gesichert == QStringLiteral("Neu"));
                QVERIFY(titel);
            } else {
                QCOMPARE(e.bereich, kSperreFlaechen);
                QVERIFY(prueflisteHindernis(v, e).contains(QStringLiteral("anderen Veranstaltung")));
                Veranstaltung w = v;
                QVERIFY(!wendeGesicherteEingabeAn(w, e));
            }
        }
        QCOMPARE(kaputt, 1);
        // Älteste zuerst (nach „zeit“, nicht nach Dateiname).
        QCOMPARE(l.at(0).bereich, kSperreVeranstaltung);
    }

    // Turnierliste aus einer Sicherung (ohne „bekannt“): Reihenfolge und neue
    // Turniere übernehmen, seitdem angelegte Turniere nicht löschen.
    void prueflisteTurnierlisteLoeschtNichts()
    {
        Veranstaltung ap = probe2b("kennung-pl2");
        std::reverse(ap.turniere.begin(), ap.turniere.end());
        Turnier fuenf = ap.turniere.front();
        fuenf.id = 5;
        fuenf.titel = "Am Arbeitsplatz angelegt";
        ap.turniere.push_back(fuenf);
        GesicherteEingabe e;
        e.pfad = QStringLiteral("x.json");
        e.veranstaltung = QStringLiteral("kennung-pl2");
        e.bereich = kSperreTurniere;
        e.stand = kopfteil(ap, kSperreTurniere); // wie sichereKopfteil
        Veranstaltung jetzt = probe2b("kennung-pl2");
        Turnier drei = jetzt.turniere.front();
        drei.id = 3;
        drei.titel = "Seitdem am Hauptrechner angelegt";
        jetzt.turniere.push_back(drei);
        const auto u = vergleicheMitStand(jetzt, e);
        bool bleibt = false, angelegt = false;
        for (const Pruefunterschied &x : u) {
            bleibt = bleibt || (x.was.contains(QStringLiteral("Seitdem")) && x.hinweis.contains(QStringLiteral("bleibt")));
            angelegt = angelegt || x.hinweis.contains(QStringLiteral("angelegt"));
        }
        QVERIFY(bleibt);
        QVERIFY(angelegt);
        QString f;
        QVERIFY2(wendeGesicherteEingabeAn(jetzt, e, {}, &f), qPrintable(f));
        QCOMPARE(jetzt.turniere.size(), size_t(4));
        QCOMPARE(jetzt.turniere[0].id, 2);
        QCOMPARE(jetzt.turniere[1].id, 1);
        QCOMPARE(jetzt.turniere[2].id, 5);
        QCOMPARE(jetzt.turniere[3].id, 3);
    }

    // Verwerfen: Datei mit Vermerk beiseite, nie überschreiben.
    void prueflisteVerwerfenLegtAbMitVermerk()
    {
        QTemporaryDir dir;
        const QString ordner = nichtUebertragenOrdner(dir.path());
        const QByteArray inhalt = QJsonDocument(QJsonObject{{QStringLiteral("veranstaltung"), QStringLiteral("k")},
                                                            {QStringLiteral("bereich"), kSperreFlaechen},
                                                            {QStringLiteral("stand"), QJsonObject{{QStringLiteral("flaechen"), QJsonArray()}}}})
                                      .toJson();
#ifndef Q_OS_WIN
        const mode_t maske = umask(022); // sonst verdeckt eine strengere Vorgabe des Kontos den Fehler
        const auto zurueck = qScopeGuard([maske] { umask(maske); });
#endif
        for (int runde = 1; runde <= 2; ++runde) {
            const QString pfad = schreibe(ordner, QStringLiteral("a-flaechen.json"), inhalt);
            QVERIFY(!pfad.isEmpty());
            QString ziel, fehler;
            QVERIFY2(legeGesicherteEingabeAb(pfad, Pruefablage::Verworfen, QStringLiteral("AP1"), QStringLiteral("Test"),
                                             &ziel, &fehler),
                     qPrintable(fehler));
#ifndef Q_OS_WIN
            // Prüfrunde 4, R4-DS-1: Auch erledigt enthält sie Starterdaten.
            QVERIFY(!(QFile::permissions(ziel) & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ReadOther | QFileDevice::WriteOther)));
#endif
            QVERIFY(!QFile::exists(pfad));
            QFile d(ziel);
            QVERIFY(d.open(QIODevice::ReadOnly));
            const QJsonObject o = QJsonDocument::fromJson(d.readAll()).object();
            QCOMPARE(o.value(QStringLiteral("erledigt")).toObject().value(QStringLiteral("aktion")).toString(),
                     QStringLiteral("verworfen"));
            QCOMPARE(o.value(QStringLiteral("erledigt")).toObject().value(QStringLiteral("rechner")).toString(),
                     QStringLiteral("AP1"));
            QCOMPARE(o.value(QStringLiteral("bereich")).toString(), kSperreFlaechen);
            QCOMPARE(jsonDateien(QDir(ordner).filePath(QStringLiteral("verworfen"))), runde);
        }
        QVERIFY(gesicherteEingaben(dir.path()).isEmpty());
    }

    // Abgelehnter Flächen-Auftrag landet in der Prüfliste (mit Rechner).
    static GesicherteEingabe flaechenAbgelehnt(Platz &hr, Platz &a1)
    {
        if (!a1.bereich(kSperreFlaechen))
            return {};
        QSignalSpy verloren(a1.b, &Netzbetrieb::bereichVerloren);
        hr.v.flaechen.push_back({7, "HR", "Parkett", 20, 14, "Halle 2"}); // Hauptrechner ändert selbst
        hr.b->standJetztSenden();
        a1.v.flaechen.push_back({1, "A", "Parkett", 20, 14, "Halle 1"}); // ohne den neuen Stand gesehen zu haben
        a1.b->kopfBearbeitet(kSperreFlaechen);
        a1.b->standJetztSenden();
        if (!QTest::qWaitFor([&] { return !verloren.isEmpty(); }, 5000))
            return {};
        // Oberfläche: nach der Ablehnung wieder der Stand des Hauptrechners.
        a1.v = *a1.b->empfangen();
        const QList<GesicherteEingabe> l = gesicherteEingaben(a1.b->einstellungen().datenOrdner);
        return l.size() == 1 ? l.front() : GesicherteEingabe{};
    }

    void prueflisteUebernehmenNachAblehnung()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-pl3")));
        const GesicherteEingabe e = flaechenAbgelehnt(hr, a1);
        QVERIFY(!e.pfad.isEmpty());
        QCOMPARE(e.bereich, kSperreFlaechen);
        QCOMPARE(e.rechner, QStringLiteral("AP1"));
        QCOMPARE(e.hauptrechner, QStringLiteral("HR"));
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(kSperreFlaechen).isEmpty(), 3000);
        QVERIFY(!vergleicheMitStand(a1.v, e).isEmpty());
        // Übernehmen wie der Dialog: Sperre holen, anwenden, stellen, freigeben.
        QVERIFY(a1.bereich(kSperreFlaechen));
        QString fehler;
        QVERIFY2(wendeGesicherteEingabeAn(a1.v, e, {}, &fehler), qPrintable(fehler));
        QSignalSpy erledigt(a1.b, &Netzbetrieb::pruefeintragErledigt);
        a1.b->pruefeintragGestellt(kSperreFlaechen, e.pfad);
        QCOMPARE(a1.b->pruefeintragUnterwegs(e.pfad), kSperreFlaechen);
        a1.b->kopfBearbeitet(kSperreFlaechen);
        a1.b->bereichFreigeben(kSperreFlaechen);
        QVERIFY(QFile::exists(e.pfad)); // erst nach Bestätigung abgelegt
        QTRY_COMPARE_WITH_TIMEOUT(erledigt.size(), 1, 5000);
        QVERIFY(erledigt.first().at(1).toBool());
        QTRY_VERIFY_WITH_TIMEOUT(hr.v.flaechen.size() == 1 && hr.v.flaechen.front().id == 1, 3000);
        QVERIFY(!QFile::exists(e.pfad));
        QVERIFY(gesicherteEingaben(a1.b->einstellungen().datenOrdner).isEmpty());
        QCOMPARE(jsonDateien(QDir(a1.b->nichtUebertragenOrdner()).filePath(QStringLiteral("uebernommen"))), 1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(kSperreFlaechen).isEmpty(), 3000);
    }

    // Fremde Sperre: Übernehmen geht nicht, die Datei bleibt unberührt.
    void prueflisteFremdeSperreLaesstDateiUnberuehrt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-pl4")));
        const GesicherteEingabe e = flaechenAbgelehnt(hr, a1);
        QVERIFY(!e.pfad.isEmpty());
        QFile d(e.pfad);
        QVERIFY(d.open(QIODevice::ReadOnly));
        const QByteArray vorher = d.readAll();
        d.close();
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(kSperreFlaechen).isEmpty(), 3000);
        QVERIFY(a2.bereich(kSperreFlaechen));
        QSignalSpy s(a1.b, &Netzbetrieb::bereichErgebnis);
        a1.b->bereichAnfordern(kSperreFlaechen, QStringLiteral("pruefliste"));
        QTRY_VERIFY_WITH_TIMEOUT(!s.isEmpty(), 3000);
        QVERIFY(!s.last().at(1).toBool());
        QCOMPARE(s.last().at(2).toString(), QStringLiteral("AP2"));
        QVERIFY(d.open(QIODevice::ReadOnly));
        QCOMPARE(d.readAll(), vorher);
        QCOMPARE(gesicherteEingaben(a1.b->einstellungen().datenOrdner).size(), 1);
    }

    // Erneute Ablehnung während der Übernahme: keine zweite Datei gleichen
    // Inhalts, die offene Datei bleibt in der Liste.
    void prueflisteErneuteAblehnungOhneDuplikat()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-pl5")));
        const GesicherteEingabe e = flaechenAbgelehnt(hr, a1);
        QVERIFY(!e.pfad.isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->bereichBei(kSperreFlaechen).isEmpty(), 3000);
        QVERIFY(a1.bereich(kSperreFlaechen));
        QVERIFY(wendeGesicherteEingabeAn(a1.v, e));
        QSignalSpy erledigt(a1.b, &Netzbetrieb::pruefeintragErledigt);
        a1.b->pruefeintragGestellt(kSperreFlaechen, e.pfad);
        a1.b->kopfBearbeitet(kSperreFlaechen);
        netz::Auftrag a;
        a.bereich = QStringLiteral("kopf:flaechen");
        a.urheber = a1.b->einstellungen().rechnerKennung;
        a.auftragNr = 999999;
        emit a1.b->knoten()->auftragAbgelehnt(a, QStringLiteral("inzwischen von anderer Stelle geändert"));
        QCOMPARE(erledigt.size(), 1);
        QVERIFY(!erledigt.first().at(1).toBool());
        QVERIFY(QFile::exists(e.pfad));
        QCOMPARE(jsonDateien(a1.b->nichtUebertragenOrdner()), 1);
        QVERIFY(a1.b->pruefeintragUnterwegs(e.pfad).isEmpty());
    }

    // Turnier: abgelehnter Auftrag -> Prüfliste -> Vergleich zeigt die
    // geänderte Startnummer -> Übernehmen über turnier:<id> -> Hauptrechner.
    void prueflisteTurnierUeberAuftragsweg()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-pl6")));
        QVERIFY(a1.sperre(1));
        a1.turnier(1)->meldungen.front().startnummer = 77;
        a1.b->turnierBearbeitet(1);
        QSignalSpy abgelehnt(a1.b, &Netzbetrieb::eingabeAbgelehnt);
        netz::Auftrag a;
        a.bereich = QStringLiteral("turnier:1");
        a.urheber = a1.b->einstellungen().rechnerKennung;
        a.auftragNr = 999999;
        emit a1.b->knoten()->auftragAbgelehnt(a, QStringLiteral("inzwischen von anderer Stelle geändert"));
        QCOMPARE(abgelehnt.size(), 1);
        a1.v = *a1.b->empfangen(); // Oberfläche lädt den Stand des Hauptrechners
        const QList<GesicherteEingabe> l = gesicherteEingaben(a1.b->einstellungen().datenOrdner);
        QCOMPARE(l.size(), 1);
        const GesicherteEingabe e = l.front();
        QCOMPARE(e.bereich, QStringLiteral("turnier:1"));
        QCOMPARE(e.rechner, QStringLiteral("AP1"));
        QVERIFY(prueflisteHindernis(a1.v, e).isEmpty());
        bool startnummer = false;
        for (const Pruefunterschied &u : vergleicheMitStand(a1.v, e))
            startnummer = startnummer || (u.was == QStringLiteral("Meldungen") && u.hinweis.contains(QStringLiteral("Startnummer")));
        QVERIFY2(startnummer, "Vergleich zeigt die geänderte Startnummer nicht");
        // Prüfrunde 3, G-V7: Was seit dem Sichern dazukam und beim Übernehmen wegfiele, wird vorher genannt.
        QVERIFY(!e.nurTeam);
        QVERIFY(prueflisteVerlust(a1.v, e).isEmpty());
        Veranstaltung weiter = a1.v;
        Runde neueRunde;
        neueRunde.art = Rundenart::Endrunde;
        weiter.turniere.front().runden = {neueRunde};
        QCOMPARE(prueflisteVerlust(weiter, e), QStringList{QStringLiteral("die ganze Runde „Endrunde“")});
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperreBei(1).isEmpty(), 3000);
        QVERIFY(a1.bereich(QStringLiteral("turnier:1")));
        QVERIFY(wendeGesicherteEingabeAn(a1.v, e));
        QSignalSpy erledigt(a1.b, &Netzbetrieb::pruefeintragErledigt);
        a1.b->pruefeintragGestellt(QStringLiteral("turnier:1"), e.pfad);
        a1.b->turnierBearbeitet(1);
        a1.b->bereichFreigeben(QStringLiteral("turnier:1"));
        QVERIFY(QFile::exists(e.pfad));
        QTRY_COMPARE_WITH_TIMEOUT(erledigt.size(), 1, 5000);
        QVERIFY(erledigt.first().at(1).toBool());
        QCOMPARE(hr.turnier(1)->meldungen.front().startnummer, 77);
        QVERIFY(!QFile::exists(e.pfad));
        QCOMPARE(jsonDateien(QDir(a1.b->nichtUebertragenOrdner()).filePath(QStringLiteral("uebernommen"))), 1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperreBei(1).isEmpty(), 3000);
    }

    // ------------------------------------------------------------- Startgeld

    static Zahlung zahlung(const char *kennung, int starter, Cent betrag)
    {
        Zahlung z;
        z.kennung = kennung;
        z.starterId = starter;
        z.betrag = betrag;
        z.zeitpunkt = "2027-03-14T09:30:00";
        z.rechner = "AP1";
        z.benutzer = "kasse";
        return z;
    }

    void zahlungVomArbeitsplatzKommtAnUndWirdGespeichert()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-z1");
        v.turniere[0].startgeld = 1200;
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QSignalSpy bestaetigt(a1.b, &Netzbetrieb::zahlungBestaetigt);
        QVERIFY(a1.b->kannBuchen());
        QString grund;
        QVERIFY2(a1.b->zahlungStellen(zahlung("z-1", 1, 1200), &grund), qPrintable(grund));
        // Ohne Sperre und ohne lokale Kopf-Änderung: kein Stammdaten-Wächter.
        QVERIFY(a1.v.zahlungen.empty());
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.zahlungen.size(), size_t(1), 5000);
        QCOMPARE(startgeldDesStarters(hr.v, 1).offen, Cent(0));
        Veranstaltung geladen;
        QVERIFY(lade(hr.datei, geladen));
        QCOMPARE(geladen.zahlungen.size(), size_t(1));
        QCOMPARE(geladen.zahlungen[0].rechner, std::string("AP1"));
        // Zurück an beide Arbeitsplätze (über den Kopf), Absender bestätigt.
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.zahlungen.size(), size_t(1), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a2.v.zahlungen.size(), size_t(1), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(bestaetigt.size(), 1, 3000);
        QCOMPARE(a1.b->zahlungenUnterwegs(), 0);
        // Rücknahme vom anderen Arbeitsplatz; dieselbe Buchung erneut: nicht doppelt.
        QVERIFY(a2.b->zahlungStellen(ruecknahmeVon(a2.v.zahlungen[0], "r-1", "2027-03-14T09:40:00", "AP2", "kasse")));
        QVERIFY(a1.b->zahlungStellen(zahlung("z-1", 1, 1200)));
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.zahlungen.size(), size_t(2), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a1.v.zahlungen.size(), size_t(2), 5000);
        QTest::qWait(300);
        QCOMPARE(hr.v.zahlungen.size(), size_t(2));
        QCOMPARE(startgeldDesStarters(hr.v, 1).offen, Cent(1200));
        // Protokolliert an beiden Enden.
        QFile apLog(f.dir.filePath(QStringLiteral("AP1.log"))), hrLog(f.dir.filePath(QStringLiteral("HR.log")));
        QVERIFY(apLog.open(QIODevice::ReadOnly) && hrLog.open(QIODevice::ReadOnly));
        QVERIFY(apLog.readAll().contains("Zahlung gestellt"));
        QVERIFY(hrLog.readAll().contains("Zahlung von „AP1“ empfangen"));
    }

    // Prüfrunde 4, R4-KW-2: Ein Arbeitsplatz zahlt eine Überweisung bar aus. Die Zahlarten stimmen an allen Rechnern.
    void ueberweisungBarErstattet()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-r4kw2");
        v.turniere[0].startgeld = 1200;
        QVERIFY(aufbau(f, hr, a1, a2, v));
        Zahlung u = zahlung("u-1", 1, 1200);
        u.art = Zahlart::Ueberweisung;
        QVERIFY(a1.b->zahlungStellen(u));
        QTRY_COMPARE_WITH_TIMEOUT(a2.v.zahlungen.size(), size_t(1), 5000);
        Zahlung r = ruecknahmeVon(a2.v.zahlungen[0], "r-1", "2027-03-15T09:40:00", "AP2", "kasse");
        r.art = Zahlart::Bar;
        QVERIFY(a2.b->zahlungStellen(r));
        for (const Platz *p : {&hr, &a1, &a2}) {
            QTRY_COMPARE_WITH_TIMEOUT(p->v.zahlungen.size(), size_t(2), 5000);
            const Startgeldabrechnung a = berechneStartgeld(p->v);
            QCOMPARE(a.gesamt.bar, Cent(-1200));
            QCOMPARE(a.gesamt.ueberweisung, Cent(1200));
            QCOMPARE(a.jeTag.at("2027-03-15").bar, Cent(-1200));
            QCOMPARE(a.jeTag.at("2027-03-15").ueberweisung, Cent(0));
            QCOMPARE(a.jeKasse.at("AP2 (kasse)").bar, Cent(-1200));
            QCOMPARE(a.jeKasse.at("AP2 (kasse)").ueberweisung, Cent(0));
        }
    }

    // Eine Buchung, während ein anderer Arbeitsplatz ein Turnier hält und
    // sendet, geht weder am Hauptrechner noch in der Datei noch dort verloren.
    void zahlungUeberlebtTurnierstandEinesSperrinhabers()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-z2");
        v.turniere[0].startgeld = 1500;
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QVERIFY(a2.sperre(1));
        a2.turnier(1)->titel = "Turnier 1 – geändert";
        a2.turnier(1)->meldungen.front().anwesenheit = Anwesenheit::Anwesend;
        a2.b->turnierBearbeitet(1);
        QVERIFY(a1.b->zahlungStellen(zahlung("z-2", 2, 1500)));
        a2.b->standJetztSenden();
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->titel == "Turnier 1 – geändert", 5000);
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.zahlungen.size(), size_t(1), 5000);
        // Der Sperrinhaber sendet weiter: die Buchung bleibt.
        a2.turnier(1)->titel = "Turnier 1 – noch einmal";
        a2.b->turnierBearbeitet(1);
        a2.b->standJetztSenden();
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(1)->titel == "Turnier 1 – noch einmal", 5000);
        QCOMPARE(hr.v.zahlungen.size(), size_t(1));
        QTRY_COMPARE_WITH_TIMEOUT(a2.v.zahlungen.size(), size_t(1), 5000);
        QCOMPARE(a2.turnier(1)->titel, std::string("Turnier 1 – noch einmal"));
        Veranstaltung geladen;
        QVERIFY(lade(hr.datei, geladen));
        QCOMPARE(geladen.zahlungen.size(), size_t(1));
        QCOMPARE(geladen.turniere.front().titel, std::string("Turnier 1 – noch einmal"));
    }

    void ohneVerbindungWirdNichtGebucht()
    {
        Feld f;
        Netzbetrieb *ap = f.neu(QStringLiteral("AP-allein"));
        QVERIFY(ap);
        QVERIFY(ap->kannBuchen()); // nicht im Netz: Einzelplatz bucht selbst
        QString grund;
        QVERIFY(!ap->zahlungStellen(zahlung("z-3", 1, 100), &grund));
        QVERIFY(!grund.isEmpty());
        // Arbeitsplatz, dessen Hauptrechner weg ist: warten auf Verbindung.
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-z3")));
        hr.b->beenden();
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 5000);
        QVERIFY(!a1.b->zahlungStellen(zahlung("z-4", 1, 100), &grund));
        QVERIFY(grund.contains(QStringLiteral("Verbindung")));
    }

    // -------------------------------------------------------------- Check-in

    static Checkinbuchung checkin(const char *kennung, int starter, std::vector<Checkinbuchung::Eintrag> eintraege)
    {
        Checkinbuchung b;
        b.kennung = kennung;
        b.zeitpunkt = "2027-03-14T09:30:00";
        b.starterId = starter;
        b.eintraege = std::move(eintraege);
        return b;
    }
    // Mit den kurzen Zeiten hier ist die Ampel unter Last kurz rot.
    static bool stelle(Platz &p, const Checkinbuchung &b)
    {
        return QTest::qWaitFor([&p] { return p.b->checkinMoeglich(); }, 5000) && p.b->checkinStellen(b);
    }
    static Checkinbuchung::Eintrag da(int turnier, Anwesenheit vorher = Anwesenheit::Offen)
    {
        return {turnier, vorher, Anwesenheit::Anwesend, false, Sonderstart::Keine};
    }
    static Anwesenheit stand(Platz &p, int turnier, int starter)
    {
        const Meldung *m = p.turnier(turnier) ? meldungVon(*p.turnier(turnier), starter) : nullptr;
        return m ? m->anwesenheit : Anwesenheit::Offen;
    }
    // Übertragen, bestätigt und überall gleich, auch in der Datei.
    static bool ueberall(Platz &hr, Platz &a1, Platz &a2, int turnier, int starter, Anwesenheit soll)
    {
        const bool netz = QTest::qWaitFor([&] {
            return stand(hr, turnier, starter) == soll && stand(a1, turnier, starter) == soll && stand(a2, turnier, starter) == soll;
        }, 6000);
        Platz datei;
        return netz && lade(hr.datei, datei.v) && stand(datei, turnier, starter) == soll;
    }

    void checkinVomArbeitsplatz()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-c1");
        Wertungsrichter w;
        w.id = 7;
        v.wertungsrichter.push_back(w);
        v.turniere[0].wertungsrichterIds = {7};
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QSignalSpy ergebnis(a1.b, &Netzbetrieb::checkinErgebnis);
        QVERIFY(stelle(a1, checkin("c-1", 1, {da(1), da(2)})));
        QCOMPARE(stand(a1, 1, 1), Anwesenheit::Offen); // ändert nur der Hauptrechner
        QVERIFY(ueberall(hr, a1, a2, 1, 1, Anwesenheit::Anwesend));
        QVERIFY(ueberall(hr, a1, a2, 2, 1, Anwesenheit::Anwesend));
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 1, 3000);
        QCOMPARE(ergebnis[0][0].toString(), QStringLiteral("c-1"));
        QVERIFY(ergebnis[0][1].toBool());
        // Beide Helfer gleichzeitig, verschiedene Paare.
        QVERIFY(stelle(a1, checkin("c-2", 2, {da(1)})));
        QVERIFY(stelle(a2, checkin("c-3", 3, {da(1)})));
        QVERIFY(ueberall(hr, a1, a2, 1, 2, Anwesenheit::Anwesend));
        QVERIFY(ueberall(hr, a1, a2, 1, 3, Anwesenheit::Anwesend));
        // Wertungsrichter: steht im Kopf.
        Checkinbuchung wr;
        wr.kennung = "c-4";
        wr.zeitpunkt = "2027-03-14T09:30:00";
        wr.wertungsrichterId = 7;
        wr.tag = "2027-03-14";
        QVERIFY(stelle(a1, wr));
        QTRY_COMPARE_WITH_TIMEOUT(wrAnwesenheit(a2.v, 7, wr.tag), WrAnwesenheit::Anwesend, 5000);
    }

    // Zwei Helfer am selben Paar: Der zweite überschreibt nichts, was er nicht gesehen hat.
    void checkinKonfliktWirdAbgelehnt()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-c2")));
        meldungVon(*hr.turnier(1), 1)->anwesenheit = Anwesenheit::FehltEntschuldigt;
        QSignalSpy ergebnis(a1.b, &Netzbetrieb::checkinErgebnis);
        QVERIFY(stelle(a1, checkin("c-1", 1, {da(1)})));
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 1, 5000);
        QCOMPARE(ergebnis[0][0].toString(), QStringLiteral("c-1"));
        QVERIFY(!ergebnis[0][1].toBool());
        QVERIFY(ergebnis[0][2].toString().contains(QStringLiteral("anderen Rechner")));
        QCOMPARE(stand(hr, 1, 1), Anwesenheit::FehltEntschuldigt);
    }

    // Ein anderer Arbeitsplatz hält das Turnier: Check-in und dessen Änderungen bleiben beide.
    void checkinInFremdGehaltenesTurnier()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-c3")));
        QVERIFY(a2.sperre(1));
        a2.turnier(1)->titel = "Turnier 1 – geändert";
        a2.b->turnierBearbeitet(1);
        QVERIFY(stelle(a1, checkin("c-1", 1, {da(1)})));
        a2.b->standJetztSenden(); // kennt den Check-in noch nicht
        QVERIFY(ueberall(hr, a1, a2, 1, 1, Anwesenheit::Anwesend));
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("Turnier 1 – geändert"), 5000);
        a2.turnier(1)->titel = "Turnier 1 – noch einmal";
        a2.b->turnierBearbeitet(1);
        a2.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("Turnier 1 – noch einmal"), 5000);
        QCOMPARE(stand(hr, 1, 1), Anwesenheit::Anwesend);
        // Der Sperrinhaber darf die Anwesenheit danach bewusst ändern.
        meldungVon(*a2.turnier(1), 1)->anwesenheit = Anwesenheit::FehltUnentschuldigt;
        a2.b->turnierBearbeitet(1);
        a2.b->standJetztSenden();
        QVERIFY(ueberall(hr, a1, a2, 1, 1, Anwesenheit::FehltUnentschuldigt));
        a2.b->sperreFreigeben(1);
        QTest::qWait(600);
        QVERIFY(ueberall(hr, a1, a2, 1, 1, Anwesenheit::FehltUnentschuldigt));
    }

    // Self-Service-Terminal: Der Hauptrechner bucht selbst, während ein Arbeitsplatz das Turnier hält.
    void checkinDesHauptrechnersInFremdGehaltenesTurnier()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-c3t")));
        QVERIFY(a2.sperre(1));
        a2.turnier(1)->titel = "Turnier 1 – geändert";
        a2.b->turnierBearbeitet(1);
        const Checkinbuchung c = checkin("t-1", 1, {da(1)});
        QVERIFY(!a1.b->checkinEinordnen(c)); // nur am Hauptrechner
        QVERIFY(hr.b->checkinEinordnen(c));
        QCOMPARE(bucheCheckin(hr.v, c), std::string());
        hr.b->standGeaendert();
        a2.b->standJetztSenden(); // kennt den Check-in noch nicht
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("Turnier 1 – geändert"), 5000);
        QVERIFY(ueberall(hr, a1, a2, 1, 1, Anwesenheit::Anwesend));
        a2.turnier(1)->titel = "Turnier 1 – noch einmal";
        a2.b->turnierBearbeitet(1);
        a2.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("Turnier 1 – noch einmal"), 5000);
        QVERIFY(ueberall(hr, a1, a2, 1, 1, Anwesenheit::Anwesend));
    }

    // Der Sperrinhaber fällt aus, ohne den Check-in zurückzusenden: Er kommt trotzdem überall an.
    void checkinUeberlebtAusfallDesSperrinhabers()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-c4")));
        QVERIFY(a2.sperre(1));
        a2.b->beenden();
        QVERIFY(stelle(a1, checkin("c-1", 1, {da(1)})));
        QTRY_COMPARE_WITH_TIMEOUT(stand(hr, 1, 1), Anwesenheit::Anwesend, 5000);
        hr.b->sperreAufheben(1);
        QTRY_COMPARE_WITH_TIMEOUT(stand(a1, 1, 1), Anwesenheit::Anwesend, 6000);
        QVERIFY(a1.sperre(1)); // beginnt mit dem Check-in
        a1.turnier(1)->titel = "Turnier 1 – übernommen";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("Turnier 1 – übernommen"), 5000);
        QCOMPARE(stand(hr, 1, 1), Anwesenheit::Anwesend);
    }

    void nachmeldungUeberDasNetz()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-c5");
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        std::erase_if(v.turniere[1].meldungen, [](const Meldung &m) { return m.starterId == 1; });
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QSignalSpy ergebnis(a1.b, &Netzbetrieb::checkinErgebnis);
        const auto nach = [](const char *k) { return checkin(k, 1, {{2, {}, {}, true, Sonderstart::Keine}}); };
        QVERIFY(a2.sperre(2)); // vergibt gerade selbst Startnummern
        QVERIFY(stelle(a1, nach("n-1")));
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 1, 5000);
        QVERIFY(!ergebnis[0][1].toBool());
        QVERIFY(ergebnis[0][2].toString().contains(QStringLiteral("AP2")));
        a2.b->sperreFreigeben(2);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000);
        QVERIFY(stelle(a1, nach("n-2")));
        QVERIFY(ueberall(hr, a1, a2, 2, 1, Anwesenheit::Anwesend));
        QCOMPARE(meldungVon(*a1.turnier(2), 1)->startnummer, meldungVon(*hr.turnier(2), 1)->startnummer);
    }

    // R2-CH-4: Die Rücknahme einer Nachmeldung kommt vom Arbeitsplatz an; in ein fremd gehaltenes Turnier nicht.
    void nachmeldungZurueckUeberDasNetz()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-r2ch4");
        meldungVon(v.turniere[1], 1)->status = Meldestatus::Nachgemeldet;
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QSignalSpy ergebnis(a1.b, &Netzbetrieb::checkinErgebnis);
        const auto zurueck = [](const char *k) { return checkin(k, 1, {{2, {}, {}, false, Sonderstart::Keine, true}}); };
        // Ein älterer Hauptrechner kennt „ruecknahme“ nicht: Ohne das Feld ist die Buchung unlesbar, keine Anwesenheit.
        QJsonObject o = checkinbuchungNachJson(zurueck("r-0"));
        Checkinbuchung gelesen;
        QVERIFY(checkinbuchungAusJson(o, gelesen) && gelesen == zurueck("r-0"));
        QJsonObject eintrag = o["eintraege"].toArray()[0].toObject();
        eintrag.remove(QStringLiteral("ruecknahme"));
        o["eintraege"] = QJsonArray{eintrag};
        QVERIFY(!checkinbuchungAusJson(o, gelesen));
        QVERIFY(a2.sperre(2));
        QVERIFY(stelle(a1, zurueck("r-1")));
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 1, 5000);
        QVERIFY(!ergebnis[0][1].toBool());
        QVERIFY(ergebnis[0][2].toString().contains(QStringLiteral("AP2")));
        a2.b->sperreFreigeben(2);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000);
        QVERIFY(stelle(a1, zurueck("r-2")));
        QTRY_VERIFY_WITH_TIMEOUT(!meldungVon(*hr.turnier(2), 1) && !meldungVon(*a1.turnier(2), 1) && !meldungVon(*a2.turnier(2), 1), 5000);
    }

    // Kombiniert: Die Nachmeldung zum Partner steht im führenden Turnier. Wer das gerade hält, verliert sie sonst mit dem
    // nächsten eigenen Stand.
    void nachmeldungZumPartnerUeberDasNetz()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-c9");
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        v.turniere[1].meldungen.clear();
        std::erase_if(v.turniere[0].meldungen, [](const Meldung &m) { return m.starterId == 1; });
        v.turniere[0].kombination.mitTurnierIds = {2};
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QSignalSpy ergebnis(a1.b, &Netzbetrieb::checkinErgebnis);
        const auto nach = [](const char *k) { return checkin(k, 1, {{2, {}, {}, true, Sonderstart::Keine}}); };
        QVERIFY(a2.sperre(1));
        QVERIFY(stelle(a1, nach("p-1")));
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 1, 5000);
        QVERIFY(!ergebnis[0][1].toBool());
        QVERIFY(ergebnis[0][2].toString().contains(QStringLiteral("AP2")));
        a2.b->sperreFreigeben(1);
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000);
        QVERIFY(stelle(a1, nach("p-2")));
        QVERIFY(ueberall(hr, a1, a2, 1, 1, Anwesenheit::Anwesend));
        for (Platz *p : {&hr, &a1, &a2}) {
            QCOMPARE(meldungVon(*p->turnier(1), 1)->ursprungTurnierId, 2);
            QVERIFY(p->turnier(2)->meldungen.empty());
        }
        // Anwesenheit von einem Rechner mit älterem Programmstand: nennt das Partnerturnier.
        QVERIFY(stelle(a1, checkin("p-3", 1, {{2, Anwesenheit::Anwesend, Anwesenheit::FehltEntschuldigt, false, Sonderstart::Keine}})));
        QVERIFY(ueberall(hr, a1, a2, 1, 1, Anwesenheit::FehltEntschuldigt));
        // Prüfliste: Was im führenden Turnier schon steht, fehlt nicht mehr.
        GesicherteEingabe e;
        e.bereich = QStringLiteral("checkin");
        e.stand = QJsonObject{{QStringLiteral("buchungen"), QJsonArray{checkinbuchungNachJson(nach("p-4"))}}};
        QVERIFY(offeneCheckins(hr.v, e).buchungen.isEmpty());
        QVERIFY(offeneCheckins(hr.v, e).hindernisse.isEmpty());
    }

    // Verdichtet der Hauptrechner, erfährt ein neuer Platz trotzdem, dass er Check-ins annimmt.
    void checkinNachVerdichten()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-c7")));
        hr.b->setzeVerdichtenAb(2);
        for (int i = 1; i <= 3; ++i) {
            QVERIFY(stelle(a1, checkin(qPrintable(QStringLiteral("c-%1").arg(i)), i, {da(1)})));
            QVERIFY(ueberall(hr, a1, a2, 1, i, Anwesenheit::Anwesend));
        }
        neu.b = f.neu(QStringLiteral("AP3"));
        neu.alsArbeitsplatz();
        const QString kennung = QString::fromStdString(hr.v.kennung);
        QTRY_VERIFY_WITH_TIMEOUT(finde(neu.b, kennung).has_value(), 3000);
        QCOMPARE(neu.b->verbinden(*finde(neu.b, kennung)), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(neu.b->empfangen().has_value(), 5000);
        QCOMPARE(neu.b->checkinVeraltet(), QString());
        QVERIFY(stelle(neu, checkin("c-9", 4, {da(1)})));
        QVERIFY(ueberall(hr, a1, a2, 1, 4, Anwesenheit::Anwesend));
    }

    // Gleich nach der Bestätigung nimmt sich ein anderer Rechner das Turnier.
    void nachmeldungUeberlebtSofortigeUebernahme()
    {
        Feld f;
        Platz hr, a1, a2;
        Veranstaltung v = probe2b("kennung-c8");
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        std::erase_if(v.turniere[1].meldungen, [](const Meldung &m) { return m.starterId == 1; });
        QVERIFY(aufbau(f, hr, a1, a2, v));
        QSignalSpy gebucht(hr.b, &Netzbetrieb::checkinEmpfangen);
        QVERIFY(stelle(a1, checkin("n-1", 1, {{2, {}, {}, true, Sonderstart::Keine}})));
        QTRY_COMPARE_WITH_TIMEOUT(gebucht.size(), 1, 5000);
        QVERIFY(a2.sperre(2));
        a2.turnier(2)->titel = "Turnier 2 – übernommen";
        a2.b->turnierBearbeitet(2);
        a2.b->standJetztSenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(2)->titel, std::string("Turnier 2 – übernommen"), 5000);
        QVERIFY(meldungVon(*hr.turnier(2), 1));
    }

    // Ein Auftrag aus der Zeit vor einem Neustart des Hauptrechners (Protokoll wieder bei 0)
    // gilt nur, wenn er vom heutigen Stand ausging.
    void auftragVonVorDemNeustart()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-c9")));
        QVERIFY(a2.sperre(1));
        const auto teil = [](const Veranstaltung &v) { return nachJson(v).value(QStringLiteral("turniere")).toArray().first().toObject(); };
        const auto summe = [](const QJsonObject &o) {
            return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(o).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex());
        };
        const QString basisAlt = summe(teil(hr.v));
        Veranstaltung w = hr.v;
        w.turniere[0].titel = "ohne Verbindung geändert";
        const auto stellen = [&](const QString &basis) {
            const QJsonObject h{{QStringLiteral("t"), teil(w)}, {QStringLiteral("bis"), QStringLiteral("0")},
                                {QStringLiteral("amtszeit"), QStringLiteral("0")}, {QStringLiteral("basis"), basis}};
            a2.b->knoten()->auftrag(QStringLiteral("turnier:1"), qCompress(QJsonDocument(h).toJson(QJsonDocument::Compact)), 0);
        };
        meldungVon(*hr.turnier(1), 1)->anwesenheit = Anwesenheit::Anwesend; // inzwischen eingecheckt
        QSignalSpy abgelehnt(a2.b, &Netzbetrieb::eingabeAbgelehnt);
        stellen(basisAlt);
        QTRY_COMPARE_WITH_TIMEOUT(abgelehnt.size(), 1, 5000);
        QCOMPARE(stand(hr, 1, 1), Anwesenheit::Anwesend);
        QCOMPARE(hr.turnier(1)->titel, std::string("Turnier 1"));
        QTRY_VERIFY_WITH_TIMEOUT(hr.b->sperren().isEmpty(), 5000);
        QVERIFY(a2.sperre(1));
        w = hr.v;
        const QString basisNeu = summe(teil(hr.v));
        w.turniere[0].titel = "ohne Verbindung geändert";
        stellen(basisNeu);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("ohne Verbindung geändert"), 5000);
    }

    void checkinOhneVerbindung()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-c6")));
        hr.b->beenden();
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 5000);
        QString grund;
        QVERIFY(!a1.b->checkinStellen(checkin("c-1", 1, {da(1)}), &grund));
        QVERIFY(grund.contains(QStringLiteral("Verbindung")));
    }

    // Größenordnung der realen Veranstaltung: 87 Turniere, ~1400 Starter.
    // ------------------------------------------ Prüfrunde 31.12.2026, P2

    static bool verbinde(Platz &p, const QString &kennung, std::optional<Netzziel> ziel = {})
    {
        if (!ziel && !QTest::qWaitFor([&] { return finde(p.b, kennung).has_value(); }, 3000))
            return false;
        return p.b->verbinden(ziel ? *ziel : *finde(p.b, kennung)) == Netzbetrieb::Verbinden::Ok
               && QTest::qWaitFor([&] { return p.b->empfangen().has_value() && p.b->ampel() == netz::Ampelfarbe::Gruen; }, 5000);
    }

    // NP-3: Stammdaten, Flächen und Turnierliste ohne Verbindung geändert, dann stürzt das Programm ab: Nach dem nächsten
    // Verbinden liegt die Änderung in der Prüfliste. Steht sie schon am Hauptrechner, wird nichts gemeldet.
    void kopfaenderungNachAbsturz_data()
    {
        QTest::addColumn<QString>("bereich");
        QTest::addColumn<bool>("dortSchonDa");
        for (const bool da : {false, true})
            for (const QString &b : {kSperreVeranstaltung, kSperreFlaechen, kSperreTurniere})
                QTest::addRow("%s%s", qPrintable(b), da ? ", schon da" : "") << b << da;
    }
    void kopfaenderungNachAbsturz()
    {
        QFETCH(QString, bereich);
        QFETCH(bool, dortSchonDa);
        Feld f;
        Platz hr, a1, a2, neu;
        const QString kennung = QStringLiteral("kennung-np3");
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-np3")));
        const QString id = a1.b->einstellungen().rechnerKennung;
        QVERIFY(a1.bereich(bereich));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        const auto aendere = [&bereich](Veranstaltung &v) {
            if (bereich == kSperreVeranstaltung) {
                v.titel = "Winterpokal";
            } else if (bereich == kSperreFlaechen) {
                v.flaechen.push_back({1, "A", "Parkett", 20, 14, "Halle 1"});
            } else {
                Turnier t = v.turniere.front();
                t.id = 9;
                t.titel = "Neu angelegt";
                v.turniere.push_back(t);
            }
        };
        aendere(a1.v);
        a1.b->kopfBearbeitet(bereich);
        a1.b->standJetztSenden();
        const QDir laufend(f.dir.filePath(QStringLiteral("AP1/laufend"))), liste(f.dir.filePath(QStringLiteral("AP1/nicht-uebertragen")));
        QCOMPARE(laufend.entryList(QDir::Files).size(), 1);
        const QString datei = laufend.filePath(laufend.entryList(QDir::Files).first());
        QCOMPARE(QFile::permissions(datei) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
        // Absturz: Die Datei bleibt, wie sie ist; beenden() liefe beim ordentlichen Ende.
        QVERIFY(QFile::copy(datei, f.dir.filePath(QStringLiteral("absturz.json"))));
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == a1.b; });
        QDir(liste.path()).removeRecursively();
        QFile::remove(datei);
        QVERIFY(QFile::copy(f.dir.filePath(QStringLiteral("absturz.json")), datei));
        if (dortSchonDa) {
            aendere(hr.v);
            hr.b->standJetztSenden();
        }
        neu.b = f.neu(QStringLiteral("AP1"), false, id);
        QVERIFY(neu.b);
        neu.alsArbeitsplatz();
        QSignalSpy gesichert(neu.b, &Netzbetrieb::kopfteileGesichert);
        QVERIFY(verbinde(neu, kennung));
        QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(datei), 3000);
        QCOMPARE(gesichert.size(), dortSchonDa ? 0 : 1);
        const QStringList dateien = liste.entryList(QDir::Files);
        QCOMPARE(dateien.size(), dortSchonDa ? 0 : 1);
        if (dortSchonDa)
            return;
        QCOMPARE(gesichert.first().first().toStringList(), QStringList{bereich});
        const GesicherteEingabe e = leseGesicherteEingabe(liste.filePath(dateien.first()));
        QVERIFY2(e.lesbar(), qPrintable(e.fehler));
        QCOMPARE(e.bereich, bereich);
        Veranstaltung ziel = hr.v, soll = hr.v;
        QVERIFY(ziel.titel != "Winterpokal" && ziel.flaechen.empty() && ziel.turniere.size() == 2); // nichts von selbst eingetragen
        aendere(soll);
        QVERIFY(wendeGesicherteEingabeAn(ziel, e, {}));
        QCOMPARE(nachJson(ziel), nachJson(soll));
    }

    // Ist die Änderung bestätigt oder zurückgenommen, bleibt nichts auf der Platte.
    void kopfaenderungBestaetigtRaeumtAuf()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-np3b")));
        QVERIFY(a1.bereich(kSperreVeranstaltung));
        a1.v.titel = "Winterpokal";
        a1.b->kopfBearbeitet(kSperreVeranstaltung);
        a1.b->standJetztSenden();
        QCOMPARE(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(hr.v.titel, std::string("Winterpokal"), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).isEmpty(), 3000);
    }

    // NP-6: Ohne Verbindung gewertet und das Programm geschlossen: Der nächste Start überträgt die Eingaben. Passen sie nicht
    // mehr, liegen sie mit Meldung in der Prüfliste.
    void beendenOhneVerbindungBehaeltEingaben_data()
    {
        QTest::addColumn<bool>("dortGeaendert");
        QTest::newRow("unverändert") << false;
        QTest::newRow("dort geändert") << true;
    }
    void beendenOhneVerbindungBehaeltEingaben()
    {
        QFETCH(bool, dortGeaendert);
        Feld f;
        Platz hr, a1, a2, neu;
        const QString kennung = QStringLiteral("kennung-np6");
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-np6")));
        const QString id = a1.b->einstellungen().rechnerKennung;
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        a1.turnier(1)->titel = "ohne Netz";
        a1.b->turnierBearbeitet(1);
        QSignalSpy verloren(a1.b, &Netzbetrieb::sperreVerloren);
        auto modus = Netzbetrieb::Modus::Arbeitsplatz;
        connect(a1.b, &Netzbetrieb::sperreVerloren, a1.b, [&] { modus = a1.b->modus(); });
        a1.b->beenden();
        QCOMPARE(verloren.size(), 1);
        QCOMPARE(modus, Netzbetrieb::Modus::Aus); // die ganze Teilnahme, nicht nur diese Sperre
        QVERIFY(verloren.first().at(1).toString().contains(QStringLiteral("nächsten Verbinden")));
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == a1.b; });
        if (dortGeaendert) {
            hr.b->sperreAufheben(1);
            hr.turnier(1)->titel = "am Hauptrechner";
            hr.b->standJetztSenden();
        }
        neu.b = f.neu(QStringLiteral("AP1"), false, id);
        QVERIFY(neu.b);
        neu.alsArbeitsplatz();
        QSignalSpy erledigt(neu.b, &Netzbetrieb::laufendErledigt);
        QVERIFY(verbinde(neu, kennung));
        QTRY_COMPARE_WITH_TIMEOUT(erledigt.size(), 1, 8000);
        QCOMPARE(erledigt.first().at(1).toString().isEmpty(), !dortGeaendert);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string(dortGeaendert ? "am Hauptrechner" : "ohne Netz"), 5000);
        if (dortGeaendert)
            QCOMPARE(leseGesicherteEingabe(erledigt.first().at(1).toString()).stand.value(QStringLiteral("titel")).toString(), QStringLiteral("ohne Netz"));
    }

    // Offene Einträge der Prüfliste nennt der nächste Programmlauf einmal, auch wenn ihre Meldung niemand gesehen hat.
    void offenePrueflisteWirdGenannt()
    {
        Feld f;
        Platz hr, a1, a2, neu;
        const QString kennung = QStringLiteral("kennung-np6b");
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-np6b")));
        const QString id = a1.b->einstellungen().rechnerKennung;
        QVERIFY(a1.bereich(kSperreVeranstaltung));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        a1.v.titel = "Winterpokal";
        a1.b->kopfBearbeitet(kSperreVeranstaltung);
        a1.b->beenden();
        QCOMPARE(gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))).size(), 1);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).isEmpty()); // nicht doppelt
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == a1.b; });
        neu.b = f.neu(QStringLiteral("AP1"), false, id);
        QVERIFY(neu.b);
        neu.alsArbeitsplatz();
        QSignalSpy offen(neu.b, &Netzbetrieb::prueflisteOffen);
        QVERIFY(verbinde(neu, kennung));
        QTRY_COMPARE_WITH_TIMEOUT(offen.size(), 1, 3000);
        QCOMPARE(offen.first().first().toInt(), 1);
        neu.b->beenden();
        QVERIFY(verbinde(neu, kennung));
        QTest::qWait(200);
        QCOMPARE(offen.size(), 1);
    }

    // Wird der Arbeitsplatz danach selbst Hauptrechner, liegt der nicht übertragene Stand in seiner Prüfliste.
    void nichtUebertragenesAmNeuenHauptrechner()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-np6c")));
        QVERIFY(a1.sperre(1));
        a1.b->knoten()->setzeNetzUnterbrochen(true);
        a1.turnier(1)->titel = "ohne Netz";
        a1.b->turnierBearbeitet(1);
        a1.b->beenden();
        hr.b->beenden();
        a1.b->knoten()->setzeNetzUnterbrochen(false);
        Veranstaltung datei = probe2b("kennung-np6c");
        QSignalSpy offen(a1.b, &Netzbetrieb::prueflisteOffen);
        QCOMPARE(a1.b->bereitstellen([&datei] { return &datei; }), Netzbetrieb::Bereitstellung::Ok);
        const QList<GesicherteEingabe> l = gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1")));
        QCOMPARE(l.size(), 1);
        QCOMPARE(l.first().stand.value(QStringLiteral("titel")).toString(), QStringLiteral("ohne Netz"));
        QCOMPARE(offen.size(), 1);
        QVERIFY(QDir(f.dir.filePath(QStringLiteral("AP1/laufend"))).entryList(QDir::Files).isEmpty());
    }

    // GV-01: Ein Ersatzrechner antwortet unter der Adresse des ausgefallenen Hauptrechners. Das Team wertet weiter, die Meldung
    // nennt den nächsten Schritt, und nach dem Neuverbinden gehen die Wertungen an den Ersatzrechner.
    void ersatzrechnerUnterAlterAdresse()
    {
        Feld f, dort; // „dort“: kein gemeinsames Suchen, nur die Adresse
        Platz hr, a1, a2, ersatz;
        const QString kennung = QStringLiteral("kennung-gv1");
        f.hauptPort = dort.hauptPort = freierPort();
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-gv1")));
        QVERIFY(a1.sperre(1));
        ersatz.v = hr.v;
        std::erase_if(f.betriebe, [&](const auto &b) { return b.get() == hr.b; });
        QTRY_VERIFY_WITH_TIMEOUT(!a1.b->kannBuchen(), 3000);
        a1.turnier(1)->titel = "ohne Netz";
        a1.b->turnierBearbeitet(1);
        a1.b->standJetztSenden();
        QSignalSpy fehler(a1.b, &Netzbetrieb::fehler), verloren(a1.b, &Netzbetrieb::sperreVerloren);
        ersatz.b = dort.neu(QStringLiteral("HR"));
        QVERIFY(ersatz.b);
        ersatz.alsHauptrechner();
        QCOMPARE(ersatz.b->bereitstellen([&ersatz] { return &ersatz.v; }), Netzbetrieb::Bereitstellung::Ok);
        QCOMPARE(ersatz.b->knoten()->dienst()->port(), f.hauptPort);
        QTRY_COMPARE_WITH_TIMEOUT(fehler.size(), 1, 5000);
        QCOMPARE(fehler.first().at(0).value<Netzbetrieb::Fehlerart>(), Netzbetrieb::Fehlerart::AndererHauptrechner);
        QVERIFY(fehler.first().at(1).toString().contains(QStringLiteral("Verbindung trennen")));
        QVERIFY(!fehler.first().at(1).toString().contains(ersatz.b->eigenerFingerabdruck().left(8)));
        QTest::qWait(1500);
        QCOMPARE(fehler.size(), 1); // einmal, nicht bei jedem Versuch
        QCOMPARE(verloren.size(), 0);
        QCOMPARE(a1.b->modus(), Netzbetrieb::Modus::Arbeitsplatz);
        QVERIFY(a1.b->haeltSperre(1));
        a1.turnier(1)->titel = "weiter ohne Netz";
        a1.b->turnierBearbeitet(1);
        QCOMPARE(a1.b->offeneAenderungen(1), 2);
        // Wie in der Meldung: trennen, mit dem Ersatzrechner verbinden.
        Netzziel ziel;
        ziel.kennung = kennung;
        ziel.name = QStringLiteral("Herbstpokal");
        ziel.adresse = QStringLiteral("127.0.0.1");
        ziel.port = ersatz.b->knoten()->dienst()->port();
        ziel.hauptrechner = ersatz.b->einstellungen().rechnerKennung;
        ziel.fingerabdruck = ersatz.b->eigenerFingerabdruck();
        a1.b->beenden();
        QVERIFY(verbinde(a1, kennung, ziel));
        QTRY_COMPARE_WITH_TIMEOUT(ersatz.turnier(1)->titel, std::string("weiter ohne Netz"), 8000);
        QVERIFY(gesicherteEingaben(f.dir.filePath(QStringLiteral("AP1"))).isEmpty());
    }

    // NP-4, NP-5: Der Hauptrechner verstummt, ohne dass die Verbindung abbricht (Kabel, Funkloch, eingefroren). Bei Rot gilt
    // der Platz als nicht verbunden, und sobald die Strecke wieder trägt, verbindet er sich neu, statt auf TCP zu warten.
    void verstummteLeitung()
    {
        Feld f, fern;
        Platz hr, a1, a2, a3;
        QVERIFY(aufbau(f, hr, a2, a3, probe2b("kennung-np4")));
        Schluckleitung leitung(hr.b->knoten()->dienst()->port());
        a1.b = fern.neu(QStringLiteral("AP1"));
        a1.alsArbeitsplatz();
        Netzziel ziel = *finde(a2.b, QStringLiteral("kennung-np4"));
        ziel.port = leitung.serverPort();
        QVERIFY(verbinde(a1, ziel.kennung, ziel));
        QVERIFY(a1.sperre(1));
        QVERIFY(a1.b->kannBuchen());
        leitung.stumm = true;
        a1.turnier(1)->titel = "während der Stille";
        a1.b->turnierBearbeitet(1);
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->ampel(), netz::Ampelfarbe::Rot, 3000);
        QVERIFY(!a1.b->kannBuchen());
        QVERIFY(!a1.b->checkinMoeglich());
        QString grund;
        QVERIFY(!a1.b->zahlungStellen(zahlung("z-np4", 1, 100), &grund));
        QVERIFY(a1.b->haeltSperre(1)); // weiterwerten geht
        QTest::qWait(1200);
        leitung.stumm = false; // was unterwegs verloren ging, bleibt für die alte Verbindung verloren
        QTRY_COMPARE_WITH_TIMEOUT(a1.b->ampel(), netz::Ampelfarbe::Gruen, 4000);
        QTRY_COMPARE_WITH_TIMEOUT(hr.turnier(1)->titel, std::string("während der Stille"), 5000);
        QVERIFY(a1.b->haeltSperre(1));
    }

    // GV-04: Kann der Hauptrechner nicht speichern, ist die Antwort keine uneingeschränkte Bestätigung.
    void ungespeicherteBuchungIstKeineBestaetigung()
    {
        Feld f;
        Platz hr, a1, a2;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-gv4")));
        QString voll = QStringLiteral("Kein Platz auf dem Datenträger");
        hr.b->setzeSpeicherpruefung([&voll] { return voll; });
        QSignalSpy ergebnis(a1.b, &Netzbetrieb::checkinErgebnis), geld(a1.b, &Netzbetrieb::zahlungUngesichert);
        QVERIFY(stelle(a1, checkin("c-gv4", 1, {da(1)})));
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 1, 5000);
        QVERIFY(ergebnis[0][1].toBool());
        QCOMPARE(ergebnis[0][2].toString(), voll);
        QVERIFY(a1.b->zahlungStellen(zahlung("z-gv4", 1, 1200)));
        QTRY_COMPARE_WITH_TIMEOUT(geld.size(), 1, 5000);
        QCOMPARE(geld[0][1].toString(), voll);
        voll.clear();
        QVERIFY(stelle(a1, checkin("c-gv4b", 2, {da(1)})));
        QTRY_COMPARE_WITH_TIMEOUT(ergebnis.size(), 2, 5000);
        QVERIFY(ergebnis[1][1].toBool() && ergebnis[1][2].toString().isEmpty());
    }

    void messungGrosseVeranstaltung()
    {
        Feld f;
        Platz hr, a1, a2;
        QElapsedTimer uhr;
        QVERIFY(aufbau(f, hr, a1, a2, probe2b("kennung-gross", 87, 1400)));
        const qint64 voll = hr.b->letzteNutzlastBytes();
        QVERIFY(a1.sperre(40));
        a1.turnier(40)->meldungen.front().anwesenheit = Anwesenheit::Anwesend;
        uhr.start();
        a1.b->turnierBearbeitet(40);
        a1.b->standJetztSenden();
        const qint64 stellen = uhr.elapsed();
        const qint64 teil = a1.b->letzteNutzlastBytes();
        QTRY_VERIFY_WITH_TIMEOUT(hr.turnier(40)->meldungen.front().anwesenheit == Anwesenheit::Anwesend, 8000);
        const qint64 bisHr = uhr.elapsed();
        QTRY_VERIFY_WITH_TIMEOUT(a2.turnier(40)->meldungen.front().anwesenheit == Anwesenheit::Anwesend, 8000);
        qInfo("MESSUNG 87 Turniere/1400 Starter: vollständiger Stand %lld Byte gepackt; eine Wertung/Änderung "
              "in einem Turnier %lld Byte gepackt; Stellen am Arbeitsplatz %lld ms; bis Hauptrechner übernommen "
              "%lld ms; beim zweiten Arbeitsplatz %lld ms",
              static_cast<long long>(voll), static_cast<long long>(teil), static_cast<long long>(stellen),
              static_cast<long long>(bisHr), static_cast<long long>(uhr.elapsed()));
        QVERIFY(teil > 0);
        QVERIFY(teil * 20 < voll); // weit unter dem ganzen Modell
    }

    void findenKoppelnStandUndAenderung()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        Veranstaltung v = probe("kennung-A", "Frühjahrsball");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QCOMPARE(hr->kopplungscode().size(), 15); // ABC-DEF-GHJ-KMN
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-A")).has_value(), 3000);
        const Netzziel z = *finde(ap, QStringLiteral("kennung-A"));
        QCOMPARE(z.name, QStringLiteral("Frühjahrsball"));
        QCOMPARE(z.hauptrechnerName, QStringLiteral("HR"));
        QCOMPARE(z.fingerabdruck, hr->eigenerFingerabdruck());
        QVERIFY(!ap->istAngeheftet(z.hauptrechner));

        QSignalSpy empfangen(ap, &Netzbetrieb::veranstaltungEmpfangen);
        QCOMPARE(ap->verbinden(z, hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 5000);
        QCOMPARE(ap->empfangen()->titel, std::string("Frühjahrsball"));
        QCOMPARE(ap->empfangen()->starter.size(), std::size_t(1));
        QTRY_VERIFY_WITH_TIMEOUT(ap->ampel() == netz::Ampelfarbe::Gruen, 3000);
        QCOMPARE(ap->modus(), Netzbetrieb::Modus::Arbeitsplatz);
        QVERIFY(ap->istAngeheftet(z.hauptrechner)); // erste Kopplung heftet an
        QTRY_COMPARE_WITH_TIMEOUT(hr->arbeitsplatzAnzahl(), 1, 3000);
        QVERIFY(hr->statusText().contains(QStringLiteral("1 Arbeitsplatz")));
        QVERIFY(ap->statusText().contains(QStringLiteral("„HR“")));

        // Änderung am Hauptrechner kommt an; das Protokoll bleibt verdichtet.
        v.titel = "Frühjahrsball 2027";
        v.starter.push_back(v.starter.front());
        v.starter.back().id = 2;
        v.starter.back().zulassung = Startzulassung::DvetEquality; // Equality-Kennzeichen (Paket 1) reist mit
        hr->standGeaendert();
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen() && ap->empfangen()->titel == "Frühjahrsball 2027", 5000);
        QCOMPARE(ap->empfangen()->starter.size(), std::size_t(2));
        QVERIFY(ap->empfangen()->starter.back().zulassung == Startzulassung::DvetEquality);
        QVERIFY(ap->empfangen()->starter.front().zulassung == Startzulassung::Regulaer);
        // Stufe 2b: nur der geänderte Teil (Kopf) geht hinaus; verdichtet wird
        // erst ab setzeVerdichtenAb Änderungen.
        QCOMPARE(hr->knoten()->protokoll()->aenderungen().size(), qsizetype(2)); // der Kopf, danach die Stand-Marke seines Ausschnitts (R5-NP-1)
        QCOMPARE(hr->knoten()->protokoll()->aenderungen().first().bereich, QStringLiteral("stand:kopf"));
        QCOMPARE(hr->knoten()->protokoll()->aenderungen().last().bereich, QStringLiteral("kopf:") + kSperreVeranstaltung);
        QVERIFY(hr->knoten()->protokoll()->aenderungen().last().nutzlast.isEmpty());
        QVERIFY(ap->knoten()->protokoll()->aenderungen().size() <= 2);
        // Gleicher Stand wird nicht erneut gesendet.
        const quint64 nr = hr->standJetztSenden();
        QCOMPARE(hr->standJetztSenden(), nr);
        QVERIFY(empfangen.size() >= 2);

        // Nachholen nach Abbruch: Änderungen während der Unterbrechung.
        ap->knoten()->setzeNetzUnterbrochen(true);
        v.titel = "Frühjahrsball (nachgeholt)";
        hr->standJetztSenden();
        v.datumBis = "2027-03-15";
        hr->standJetztSenden();
        QTest::qWait(200);
        QCOMPARE(ap->empfangen()->titel, std::string("Frühjahrsball 2027"));
        ap->knoten()->setzeNetzUnterbrochen(false);
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen()->datumBis == "2027-03-15", 5000);
        QCOMPARE(ap->empfangen()->titel, std::string("Frühjahrsball (nachgeholt)"));

        // Ein Rechner, eine Veranstaltung: auch der Hauptrechner kann nicht zusätzlich verbinden.
        QSignalSpy fehlerHr(hr, &Netzbetrieb::fehler);
        QCOMPARE(hr->verbinden(z, hr->kopplungscode()), Netzbetrieb::Verbinden::SchonInVeranstaltung);
        QCOMPARE(fehlerHr.size(), 1);

        // Wechselt am Hauptrechner die Kennung („Speichern unter“), endet die Bereitstellung.
        QSignalSpy beendet(hr, &Netzbetrieb::bereitstellungBeendet);
        v.kennung = "kennung-neu";
        hr->standJetztSenden();
        QCOMPARE(beendet.size(), 1);
        QCOMPARE(hr->modus(), Netzbetrieb::Modus::Aus);
        QTRY_VERIFY_WITH_TIMEOUT(ap->ampel() == netz::Ampelfarbe::Rot, 3000);
        QVERIFY(ap->statusText().contains(QStringLiteral("warten auf Verbindung")));
    }

    void falscherKopplungscode()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        Veranstaltung v = probe("kennung-A", "Ball");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-A")).has_value(), 3000);
        QSignalSpy fehler(ap, &Netzbetrieb::fehler);
        QString falsch = QStringLiteral("ABC-DEF-GHJ-KMN");
        if (netz::kopplungscodeNormalisieren(falsch) == netz::kopplungscodeNormalisieren(hr->kopplungscode()))
            falsch = QStringLiteral("PQR-STU-VWX-YZ2");
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-A")), falsch), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(!fehler.isEmpty(), 5000);
        QCOMPARE(fehler.first().at(0).value<Netzbetrieb::Fehlerart>(), Netzbetrieb::Fehlerart::KopplungscodeFalsch);
        QTRY_COMPARE_WITH_TIMEOUT(ap->modus(), Netzbetrieb::Modus::Aus, 2000);
        QVERIFY(!ap->empfangen().has_value());
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-A")), QStringLiteral("zu-kurz")),
                 Netzbetrieb::Verbinden::CodeUngueltig);
        // Danach mit dem richtigen Code: verbunden.
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-A")), hr->kopplungscode()),
                 Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 5000);
    }

    // Regel-Engine Schritt 6 (Entwurf 5.3): Der Hauptrechner hat Runden mit
    // einem Baustein, den dieser Programmstand nicht kennt (neuerer Stand).
    // Der Arbeitsplatz rechnet dann nicht still weiter, sondern meldet
    // „Programmstand zu alt“ und beendet die Kopplung.
    void programmstandZuAlt()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        Veranstaltung v = probe2b("kennung-neu", 1);
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.startnummern = {101, 102, 103};
        r.zuQualifizieren = 2;
        r.schnappschuss.bausteine = {{Facette::Auswertung, "zauberwert@9", {}}};
        v.turniere[0].runden.push_back(r);
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-neu")).has_value(), 3000);
        QSignalSpy fehler(ap, &Netzbetrieb::fehler);
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-neu")), hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(!fehler.isEmpty(), 5000);
        QCOMPARE(fehler.first().at(0).value<Netzbetrieb::Fehlerart>(), Netzbetrieb::Fehlerart::Sonstiges);
        QVERIFY2(fehler.first().at(1).toString().contains(QStringLiteral("Programmstand zu alt")),
                 qPrintable(fehler.first().at(1).toString()));
        QVERIFY2(fehler.first().at(1).toString().contains(QStringLiteral("zauberwert@9")),
                 qPrintable(fehler.first().at(1).toString()));
        QTRY_COMPARE_WITH_TIMEOUT(ap->modus(), Netzbetrieb::Modus::Aus, 2000);
        QVERIFY(!ap->empfangen().has_value());
    }

    // Bausteinvergleich beim Koppeln (Schritt 8): Die Veranstaltung verwendet
    // einen Baustein, der nur in der Regelfassung steht (hier über die
    // Testliste des Hauptrechners). Der Arbeitsplatz lehnt mit „Programmstand
    // zu alt“ ab und nennt den Baustein; bekannte Bausteine stören nicht.
    void bausteinvergleichBeimKoppeln()
    {
        {
            Feld f;
            Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
            Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
            Veranstaltung v = probe2b("kennung-bekannt", 1);
            hr->setzeZusatzbausteineFuerTest({QStringLiteral("skating@1"), QStringLiteral("einzel-tso-schnitt@1")});
            QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
            QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-bekannt")).has_value(), 3000);
            QSignalSpy fehler(ap, &Netzbetrieb::fehler);
            QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-bekannt")), hr->kopplungscode()),
                     Netzbetrieb::Verbinden::Ok);
            QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 5000);
            QVERIFY(fehler.isEmpty());
        }
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        Veranstaltung v = probe2b("kennung-baustein", 1);
        hr->setzeZusatzbausteineFuerTest({QStringLiteral("ziffernsumme@7")});
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-baustein")).has_value(), 3000);
        QSignalSpy fehler(ap, &Netzbetrieb::fehler);
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-baustein")), hr->kopplungscode()),
                 Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(!fehler.isEmpty(), 5000);
        QVERIFY2(fehler.first().at(1).toString().contains(QStringLiteral("Programmstand zu alt")),
                 qPrintable(fehler.first().at(1).toString()));
        QVERIFY2(fehler.first().at(1).toString().contains(QStringLiteral("ziffernsumme@7")),
                 qPrintable(fehler.first().at(1).toString()));
        QTRY_COMPARE_WITH_TIMEOUT(ap->modus(), Netzbetrieb::Modus::Aus, 2000);
        QVERIFY(!ap->empfangen().has_value());
    }

    // Wie oben, aber erst nach der Kopplung: ein einzelner Turnierteil mit
    // unbekanntem Baustein kommt als Änderung. Der Arbeitsplatz behält den
    // bisherigen Stand, meldet „Programmstand zu alt“ und beendet die Kopplung.
    void programmstandZuAltNachKopplung()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        Veranstaltung v = probe2b("kennung-spaet", 2);
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-spaet")).has_value(), 3000);
        QSignalSpy fehler(ap, &Netzbetrieb::fehler);
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-spaet")), hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 5000);
        QVERIFY(fehler.isEmpty());
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.startnummern = {101, 102, 103};
        r.zuQualifizieren = 2;
        r.schnappschuss.bausteine = {{Facette::Startfolge, "zauberfolge@9", {}}};
        v.turniere[1].runden.push_back(r);
        hr->standGeaendert();
        QTRY_VERIFY_WITH_TIMEOUT(!fehler.isEmpty(), 5000);
        QCOMPARE(fehler.first().at(0).value<Netzbetrieb::Fehlerart>(), Netzbetrieb::Fehlerart::Sonstiges);
        QVERIFY2(fehler.first().at(1).toString().contains(QStringLiteral("Programmstand zu alt")),
                 qPrintable(fehler.first().at(1).toString()));
        QVERIFY2(fehler.first().at(1).toString().contains(QStringLiteral("zauberfolge@9")),
                 qPrintable(fehler.first().at(1).toString()));
        QTRY_COMPARE_WITH_TIMEOUT(ap->modus(), Netzbetrieb::Modus::Aus, 2000);
        // Seit Schritt 8 meldet schon die Bausteinliste im Kopf des Stands den
        // neuen Baustein (oder, je nach Reihenfolge, der einzelne Turnierteil).
        QFile log(f.dir.filePath(QStringLiteral("AP.log")));
        QVERIFY(log.open(QIODevice::ReadOnly));
        const QString protokoll = QString::fromUtf8(log.readAll());
        QVERIFY2(protokoll.contains(QStringLiteral("FEHLER Turnier 2 in Stand"))
                     || protokoll.contains(QStringLiteral("zauberfolge@9 fehlen in diesem Programmstand")),
                 qPrintable(protokoll.right(600)));
    }

    void zweiVeranstaltungenOhneVermischung()
    {
        Feld f;
        Netzbetrieb *hrA = f.neu(QStringLiteral("HR-A"));
        Netzbetrieb *hrB = f.neu(QStringLiteral("HR-B"));
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        Veranstaltung a = probe("kennung-A", "Ball");
        Veranstaltung b = probe("kennung-B", "Ball"); // gleicher Name, andere Kennung
        b.starter.clear();
        QCOMPARE(hrA->bereitstellen([&a] { return &a; }), Netzbetrieb::Bereitstellung::Ok);
        QCOMPARE(hrB->bereitstellen([&b] { return &b; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-A")) && finde(ap, QStringLiteral("kennung-B")), 3000);
        QCOMPARE(ap->gefunden().size(), qsizetype(2));
        QVERIFY(hrA->konfliktText().isEmpty()); // verschiedene Kennungen: kein Konflikt
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-B")), hrB->kopplungscode()),
                 Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 5000);
        QCOMPARE(ap->empfangen()->kennung, std::string("kennung-B"));
        QVERIFY(ap->empfangen()->starter.empty());
        a.titel = "Ball A geändert";
        hrA->standJetztSenden();
        QTest::qWait(300);
        QCOMPARE(ap->empfangen()->kennung, std::string("kennung-B")); // nichts von A
        QCOMPARE(hrA->arbeitsplatzAnzahl(), 0);
        QCOMPARE(hrB->arbeitsplatzAnzahl(), 1);
        // Code von A passt nicht zu B (Schlüssel hängt an Kennung und Code).
        QVERIFY(hrA->kopplungscode() != hrB->kopplungscode());
    }

    void kopierteDateiAufZweitemHauptrechnerWirdAngezeigt()
    {
        Feld f;
        Netzbetrieb *hr1 = f.neu(QStringLiteral("HR-1"));
        Netzbetrieb *hr2 = f.neu(QStringLiteral("HR-2"));
        Veranstaltung v = probe("kennung-A", "Ball");
        Veranstaltung kopie = v; // gleiche Kennung, eigener Code am zweiten Rechner
        QCOMPARE(hr1->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QCOMPARE(hr2->bereitstellen([&kopie] { return &kopie; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(!hr1->konfliktText().isEmpty() && !hr2->konfliktText().isEmpty(), 3000);
        QVERIFY(hr1->konfliktText().contains(QStringLiteral("HR-2")));
        hr2->beenden();
        // Ohne Kopplungscode ist das ein echter Konflikt im Netzmodul; ist der
        // zweite weg, stellt der erste von selbst neu bereit.
        QTRY_VERIFY_WITH_TIMEOUT(hr1->konfliktText().isEmpty(), 4000);
        QCOMPARE(hr1->modus(), Netzbetrieb::Modus::Hauptrechner);
        QTRY_COMPARE_WITH_TIMEOUT(hr1->rolle(), netz::Rolle::Hauptrechner, 3000);
    }

    // Mit Kopplungscode zählt der zweite Hauptrechner im Netzmodul nicht als Konflikt. Beide nehmen weiter an; die
    // Statuszeile jedes Beteiligten sagt es trotzdem und nennt den anderen.
    void zweiterHauptrechnerMitCodeStehtInDerStatuszeile()
    {
        Feld f;
        Netzbetrieb *hr1 = f.neu(QStringLiteral("HR-1"), true), *hr2 = f.neu(QStringLiteral("HR-2"), true);
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        const QString kennung = QStringLiteral("kennung-code2");
        Veranstaltung v = probe("kennung-code2", "Ball"), kopie = v;
        QCOMPARE(hr1->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, kennung).has_value(), 3000);
        QCOMPARE(ap->verbinden(*finde(ap, kennung), hr1->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(ap->ampel(), netz::Ampelfarbe::Gruen, 5000);
        QCOMPARE(hr1->ampel(), netz::Ampelfarbe::Gruen);
        QVERIFY(!hr1->statusText().contains(QStringLiteral("KONFLIKT")) && !ap->statusText().contains(QStringLiteral("KONFLIKT")));

        QTest::qWait(400); // Zustand eingeschwungen
        QSignalSpy zustand(hr1, &Netzbetrieb::zustandGeaendert);
        QCOMPARE(hr2->bereitstellen([&kopie] { return &kopie; }), Netzbetrieb::Bereitstellung::Ok);
        QVERIFY(hr1->kopplungscode() != hr2->kopplungscode());
        QTRY_VERIFY_WITH_TIMEOUT(hr1->statusText().contains(QStringLiteral("KONFLIKT")) && hr1->statusText().contains(QStringLiteral("HR-2")), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(hr2->statusText().contains(QStringLiteral("KONFLIKT")) && hr2->statusText().contains(QStringLiteral("HR-1")), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(ap->statusText().contains(QStringLiteral("KONFLIKT")) && ap->statusText().contains(QStringLiteral("HR-2")), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!zustand.isEmpty(), 3000); // die Oberfläche erfährt es
        for (const Netzbetrieb *b : {hr1, hr2, ap}) {
            QCOMPARE(b->ampel(), netz::Ampelfarbe::Gelb);
            QVERIFY(!b->konfliktText().isEmpty());
            const auto zeilen = b->rechnerliste();
            QCOMPARE(std::count_if(zeilen.begin(), zeilen.end(), [](const auto &z) { return z.rolle == QStringLiteral("weiterer Hauptrechner"); }), 1);
        }
        // Nichts wird angehalten: Wer den Code nicht kennt, darf den Betrieb nicht stören.
        QCOMPARE(hr1->rolle(), netz::Rolle::Hauptrechner);
        QCOMPARE(hr2->rolle(), netz::Rolle::Hauptrechner);

        hr2->beenden();
        QTRY_COMPARE_WITH_TIMEOUT(hr1->ampel(), netz::Ampelfarbe::Gruen, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(ap->ampel(), netz::Ampelfarbe::Gruen, 5000);
        QVERIFY(!hr1->statusText().contains(QStringLiteral("KONFLIKT")) && !ap->statusText().contains(QStringLiteral("KONFLIKT")));
    }

    void fingerabdruckGeaendertUndVerwerfen()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
        Veranstaltung v = probe("kennung-A", "Ball");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        // Arbeitsplatz mit einem früher angehefteten, jetzt falschen Fingerabdruck.
        Netzeinstellungen e = Netzeinstellungen::laden(f.dir.filePath(QStringLiteral("AP")));
        e.dienstPort = 0;
        e.angeheftet.insert(hr->einstellungen().rechnerKennung, QString(64, QLatin1Char('a')));
        Netzbetrieb ap(e);
        ap.setzeKanal(f.netz.neuerKanal(&ap));
        ap.setzeZeiten(kurz());
        ap.setzeFluechtig(true);
        QVERIFY(ap.starte());
        QTRY_VERIFY_WITH_TIMEOUT(finde(&ap, QStringLiteral("kennung-A")).has_value(), 3000);
        const Netzziel z = *finde(&ap, QStringLiteral("kennung-A"));
        QVERIFY(ap.istAngeheftet(z.hauptrechner));
        QVERIFY(ap.angehefteter(z.hauptrechner) != z.fingerabdruck);
        QSignalSpy fehler(&ap, &Netzbetrieb::fehler);
        QCOMPARE(ap.verbinden(z, hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(!fehler.isEmpty(), 5000);
        QCOMPARE(fehler.first().at(0).value<Netzbetrieb::Fehlerart>(), Netzbetrieb::Fehlerart::FingerabdruckGeaendert);
        QTRY_COMPARE_WITH_TIMEOUT(ap.modus(), Netzbetrieb::Modus::Aus, 2000);
        QVERIFY(!ap.empfangen().has_value());
        ap.fingerabdruckVerwerfen(z.hauptrechner);
        QVERIFY(!ap.istAngeheftet(z.hauptrechner));
        QCOMPARE(ap.verbinden(z, hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap.empfangen().has_value(), 5000);
        QCOMPARE(ap.angehefteter(z.hauptrechner), hr->eigenerFingerabdruck());
    }

    void adresseVonHandUeberSondierung()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
        Veranstaltung v = probe("kennung-A", "Ball");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        // Arbeitsplatz in einem anderen (leeren) Netz: findet nichts per Ankündigung.
        netz::Speichernetz leer;
        Netzeinstellungen e = Netzeinstellungen::laden(f.dir.filePath(QStringLiteral("AP")));
        e.dienstPort = 0;
        Netzbetrieb ap(e);
        ap.setzeKanal(leer.neuerKanal(&ap));
        ap.setzeZeiten(kurz());
        ap.setzeFluechtig(true);
        QVERIFY(ap.starte());
        QSignalSpy sondiert(&ap, &Netzbetrieb::sondiert);
        ap.sondieren(QStringLiteral("127.0.0.1"), hr->knoten()->dienst()->port());
        QTRY_COMPARE_WITH_TIMEOUT(sondiert.size(), 1, 5000);
        Netzziel z = sondiert.first().at(0).value<Netzziel>();
        QCOMPARE(z.kennung, QStringLiteral("kennung-A"));
        QCOMPARE(z.fingerabdruck, hr->eigenerFingerabdruck());
        QCOMPARE(z.hauptrechnerName, QStringLiteral("HR"));
        QCOMPARE(ap.verbinden(z, hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap.empfangen().has_value(), 5000);
        QCOMPARE(ap.empfangen()->titel, std::string("Ball"));

        // Verbindungstext (Inhalt des QR-Codes) hin und zurück.
        const auto t = Netzbetrieb::ausVerbindungstext(hr->verbindungstext());
        QVERIFY(t.has_value());
        QCOMPARE(t->kennung, QStringLiteral("kennung-A"));
        QCOMPARE(t->fingerabdruck, hr->eigenerFingerabdruck());
        QCOMPARE(t->port, hr->knoten()->dienst()->port());

        // Nicht erreichbar: niemand lauscht.
        QSignalSpy fehlgeschlagen(&ap, &Netzbetrieb::sondierungFehlgeschlagen);
        QElapsedTimer uhr;
        uhr.start();
        ap.sondieren(QStringLiteral("127.0.0.1"), 1);
        QTRY_COMPARE_WITH_TIMEOUT(fehlgeschlagen.size(), 1, 8000);
        // Abgewiesene Verbindung: sofort und verständlich, nicht erst nach der Zeitgrenze.
        // Windows wiederholt den Verbindungsaufbau zu einem geschlossenen Port selbst
        // mehrfach, bevor es „abgewiesen“ meldet (gemessen gut 4 s); die Grenze liegt
        // deshalb knapp unter den 6 s der Zeitüberschreitung.
        QVERIFY2(uhr.elapsed() < 5500, qPrintable(QString::number(uhr.elapsed())));
        QVERIFY(fehlgeschlagen.at(0).at(0).toString().contains(QStringLiteral("keine Veranstaltung bereitgestellt")));
    }

    // Nutzervorgabe 2026-12-20: von selbst bereitstellen, ohne Kopplungscode.
    void vonSelbstUndOhneCode()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"));
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        hr->setzeAutomatikWarteMs(300);
        Veranstaltung v = probe("kennung-A", "Ball");
        Veranstaltung ohne = probe("", "Demo");
        QCOMPARE(hr->automatischBereitstellen([&ohne] { return &ohne; }), Netzbetrieb::Automatik::NichtGespeichert);
        QCOMPARE(hr->automatischBereitstellen([&v] { return &v; }), Netzbetrieb::Automatik::Wartet);
        QCOMPARE(hr->modus(), Netzbetrieb::Modus::Aus);
        QTRY_COMPARE_WITH_TIMEOUT(hr->automatischBereitstellen([&v] { return &v; }),
                                  Netzbetrieb::Automatik::Bereitgestellt, 3000);
        QVERIFY(!hr->codeVerlangt());
        QCOMPARE(hr->kopplungscode(), Netzbetrieb::offenerCode(QStringLiteral("kennung-A")));
        QVERIFY(Netzbetrieb::offenerCode(QStringLiteral("kennung-B")) != hr->kopplungscode());
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-A")).has_value(), 3000);
        // Arbeitsplatz ohne Code, Fingerabdruck wird still angeheftet.
        const Netzziel z = *finde(ap, QStringLiteral("kennung-A"));
        QVERIFY(!ap->istAngeheftet(z.hauptrechner));
        QCOMPARE(ap->verbinden(z), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(ap->istAngeheftet(z.hauptrechner), 3000);
        QCOMPARE(ap->angehefteter(z.hauptrechner), hr->eigenerFingerabdruck());

        // Wechsel der Veranstaltung: Bereitstellung wechselt mit.
        Veranstaltung w = probe("kennung-W", "Herbstball");
        hr->setzeAutomatikWarteMs(0);
        QCOMPARE(hr->automatischBereitstellen([&w] { return &w; }), Netzbetrieb::Automatik::Bereitgestellt);
        QCOMPARE(hr->kennung(), QStringLiteral("kennung-W"));

        // Abgeschaltet: nichts von selbst.
        hr->beenden();
        hr->setzeVonSelbstBereitstellen(false);
        QCOMPARE(hr->automatischBereitstellen([&v] { return &v; }), Netzbetrieb::Automatik::Abgeschaltet);
        QCOMPARE(hr->modus(), Netzbetrieb::Modus::Aus);
    }

    // Zweite Kopie derselben Veranstaltung stellt nicht von selbst bereit.
    void zweiteKopieStelltNichtSelbstBereit()
    {
        Feld f;
        Netzbetrieb *hr1 = f.neu(QStringLiteral("HR-1"));
        Netzbetrieb *hr2 = f.neu(QStringLiteral("HR-2"));
        Veranstaltung v = probe("kennung-A", "Ball");
        Veranstaltung kopie = v;
        QCOMPARE(hr1->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        hr2->setzeAutomatikWarteMs(500);
        QCOMPARE(hr2->automatischBereitstellen([&kopie] { return &kopie; }), Netzbetrieb::Automatik::Wartet);
        QTRY_COMPARE_WITH_TIMEOUT(hr2->automatischBereitstellen([&kopie] { return &kopie; }),
                                  Netzbetrieb::Automatik::LaeuftSchon, 3000);
        QCOMPARE(hr2->modus(), Netzbetrieb::Modus::Aus);
        QCOMPARE(hr2->laeuftSchonBei().hauptrechnerName, QStringLiteral("HR-1"));
        QCOMPARE(hr2->verbinden(hr2->laeuftSchonBei()), Netzbetrieb::Verbinden::Ok); // „als Arbeitsplatz verbinden“
        QTRY_VERIFY_WITH_TIMEOUT(hr2->empfangen().has_value(), 5000);
    }

    // Dieselbe Automatik aus Sicht des Programms: Speichern, Hinweis in der Statusleiste, von Hand beendet, geschlossen.
    void selbstBereitstellungFolgtDemFenster()
    {
        Feld f;
        Programm p(f.neu(QStringLiteral("HR")));
        p.b->setzeAutomatikWarteMs(0);
        SelbstBereitstellung s(p.umgebung(), nullptr);
        s.setzeVorgabe(false);
        s.pruefe();
        QCOMPARE(p.b->modus(), Netzbetrieb::Modus::Aus);
        p.v = probe("", "Ball");
        s.setzeAn(true); // ohne Datei
        QCOMPARE(s.ruhetext(), QStringLiteral("nicht im Netz – erst speichern"));
        QCOMPARE(p.angezeigt, 1);
        s.pruefe();
        QCOMPARE(p.angezeigt, 1); // nur bei einer Änderung
        QCOMPARE(p.gespeichert, 0);

        p.pfad = QStringLiteral("ball.tzv"); // alte Datei ohne Kennung: genau ein Versuch zu speichern
        p.speichernGeht = false;
        s.pruefe();
        s.pruefe();
        QCOMPARE(p.gespeichert, 1);
        QCOMPARE(p.b->modus(), Netzbetrieb::Modus::Aus);
        p.pfad = QStringLiteral("herbst.tzv");
        p.speichernGeht = true;
        p.sucht = true;
        s.pruefe();
        QCOMPARE(p.gespeichert, 1); // während der Suche geschieht nichts
        p.sucht = false;
        s.pruefe();
        QCOMPARE(p.gespeichert, 2);
        QCOMPARE(p.b->kennung(), QStringLiteral("kennung-neu"));
        QVERIFY(s.ruhetext().isEmpty());

        s.setzeNichtVonSelbst(p.b->kennung()); // von Hand beendet: bleibt aus
        p.b->beenden();
        s.pruefe();
        QCOMPARE(p.b->modus(), Netzbetrieb::Modus::Aus);
        QCOMPARE(s.ruhetext(), QStringLiteral("nicht im Netz bereitgestellt"));
        p.v = probe("kennung-W", "Winterball"); // andere Veranstaltung: wieder von selbst
        s.pruefe();
        QCOMPARE(p.b->kennung(), QStringLiteral("kennung-W"));
        p.auswahl = true; // geschlossen
        s.pruefe();
        QCOMPARE(p.b->modus(), Netzbetrieb::Modus::Aus);
        QVERIFY(s.ruhetext().isEmpty());
        QCOMPARE(p.gefragt + p.gemeldet, 0);
    }

    // Läuft die Veranstaltung schon woanders, fragt das Programm genau einmal, ob es sich verbinden soll.
    void selbstBereitstellungFragtBeiZweiterKopie()
    {
        Feld f;
        Netzbetrieb *hr1 = f.neu(QStringLiteral("HR-1"));
        Programm p(f.neu(QStringLiteral("HR-2")));
        p.v = probe("kennung-A", "Ball");
        p.pfad = QStringLiteral("ball.tzv");
        Veranstaltung original = p.v;
        QCOMPARE(hr1->bereitstellen([&original] { return &original; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(p.b, QStringLiteral("kennung-A")).has_value(), 3000);
        p.b->setzeAutomatikWarteMs(0);
        SelbstBereitstellung s(p.umgebung(), nullptr);
        p.antwort = true;
        s.pruefe();
        QCOMPARE(s.ruhetext(), QStringLiteral("nicht im Netz – läuft auf „HR-1“"));
        QCOMPARE(p.gefragt, 0); // erst nach dem Takt, nicht mitten darin
        QTRY_COMPARE_WITH_TIMEOUT(p.gefragt, 1, 2000);
        QCOMPARE(p.verbunden, QStringList{QStringLiteral("kennung-A")});
        s.pruefe();
        QCoreApplication::processEvents();
        QCOMPARE(p.gefragt, 1);
        QCOMPARE(s.ruhetext(), QStringLiteral("nicht im Netz – läuft auf „HR-1“"));
        QCOMPARE(p.b->modus(), Netzbetrieb::Modus::Aus);
    }

    // Option „Kopplungscode verlangen“: ohne Code abgelehnt, mit Code verbunden.
    void mitCodeVerlangtOhneCodeAbgelehnt()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"), true);
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        Veranstaltung v = probe("kennung-A", "Ball");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QVERIFY(hr->kopplungscode() != Netzbetrieb::offenerCode(QStringLiteral("kennung-A")));
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-A")).has_value(), 3000);
        QSignalSpy fehler(ap, &Netzbetrieb::fehler);
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-A"))), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(!fehler.isEmpty(), 5000);
        QCOMPARE(fehler.at(0).at(0).value<Netzbetrieb::Fehlerart>(), Netzbetrieb::Fehlerart::KopplungscodeFalsch);
        QVERIFY(fehler.at(0).at(1).toString().contains(QStringLiteral("verlangt einen Kopplungscode")));
        QTRY_COMPARE_WITH_TIMEOUT(ap->modus(), Netzbetrieb::Modus::Aus, 3000);
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-A")), hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 5000);
        // Umschalten auf „ohne Code“ stellt sofort neu bereit.
        hr->setzeKopplungscodeVerlangen(false);
        QCOMPARE(hr->modus(), Netzbetrieb::Modus::Hauptrechner);
        QVERIFY(!hr->codeVerlangt());
    }

    // Echte UDP-Ankündigung (Multicast und Broadcast) zwischen zwei Kanälen
    // auf demselben Port; überspringt, wenn die Umgebung UDP nicht zulässt.
    void echteUdpSuche()
    {
        QTemporaryDir dir;
        auto anlegen = [&dir](const QString &name) {
            Netzeinstellungen e = Netzeinstellungen::laden(dir.filePath(name));
            e.rechnerName = name;
            e.ankuendigungsPort = 47930; // nicht 47800: eine offene App stört nicht
            e.dienstPort = 0;
            auto b = std::make_unique<Netzbetrieb>(e);
            b->setzeZeiten(kurz());
            b->setzeFluechtig(true);
            b->setzeProtokolldatei(dir.filePath(name + QStringLiteral(".log")));
            return b;
        };
        auto hr = anlegen(QStringLiteral("HR"));
        auto ap = anlegen(QStringLiteral("AP"));
        QVERIFY(hr->starte());
        QVERIFY(ap->starte());
        Veranstaltung v = probe("kennung-udp", "UDP-Probe");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        if (!QTest::qWaitFor([&] { return finde(ap.get(), QStringLiteral("kennung-udp")).has_value(); }, 6000))
            QSKIP("UDP-Ankündigung kommt in dieser Umgebung nicht an");
        const Netzziel z = *finde(ap.get(), QStringLiteral("kennung-udp"));
        qInfo("UDP: gefunden bei %s:%u, Multicast %s", qPrintable(z.adresse), z.port,
              ap->udpMulticast() ? "aktiv" : "nicht aktiv");
        QCOMPARE(ap->verbinden(z, hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 8000);
        QCOMPARE(ap->empfangen()->titel, std::string("UDP-Probe"));
    }

    // Mehrplatzbetrieb läuft im lokalen Netz und darf keinen eingestellten
    // Proxy benutzen (Suche, Hauptrechnerdienst, Sondierung, Verbindung).
    void proxyWirdImLokalenNetzUmgangen_data()
    {
        QTest::addColumn<bool>("umgebung");
        QTest::newRow("Umgebungsvariablen") << true; // wirkt nur, wo Qt sie auswertet (Linux)
        QTest::newRow("programmweit") << false;
    }
    void proxyWirdImLokalenNetzUmgangen()
    {
        QFETCH(bool, umgebung);
        const QHostAddress adresse = eigeneNetzadresse();
        if (adresse.isNull())
            QSKIP("Keine Netzadresse außer Loopback (Umgebung)");

        int fragen = 0;
        const bool system = QNetworkProxyFactory::usesSystemConfiguration();
        QList<std::pair<QByteArray, QByteArray>> vorher; // nicht gesetzt = Null
        for (const char *n : {"http_proxy", "https_proxy", "all_proxy", "no_proxy"})
            vorher.append({n, qEnvironmentVariableIsSet(n) ? qgetenv(n) : QByteArray()});
        const auto zurueck = qScopeGuard([&] {
            QNetworkProxyFactory::setApplicationProxyFactory(nullptr);
            QNetworkProxyFactory::setUseSystemConfiguration(system);
            for (const auto &[n, w] : vorher)
                w.isNull() ? qunsetenv(n.constData()) : qputenv(n.constData(), w);
        });
        if (umgebung) {
            for (const char *n : {"http_proxy", "https_proxy", "all_proxy"})
                qputenv(n, "http://127.0.0.1:1");
            qunsetenv("no_proxy");
            QNetworkProxyFactory::setUseSystemConfiguration(true);
        } else {
            QNetworkProxyFactory::setApplicationProxyFactory(new ToterProxy(&fragen)); // Qt übernimmt sie
        }

        netz::UdpKanal udp;
        QVERIFY(udp.starte(0));

        Feld f;
        const auto anlegen = [&f](const QString &name, netz::Speichernetz &n) {
            Netzeinstellungen e = Netzeinstellungen::laden(f.dir.filePath(name));
            e.rechnerName = name;
            e.dienstPort = 0;
            auto b = std::make_unique<Netzbetrieb>(e);
            b->setzeKanal(n.neuerKanal(b.get()));
            b->setzeZeiten(kurz());
            b->setzeFluechtig(true);
            return b;
        };
        // Getrennte Ankündigungsnetze: es gilt allein die Adresse von Hand,
        // das In-Speicher-Netz würde 127.0.0.1 melden.
        netz::Speichernetz leer;
        const auto hr = anlegen(QStringLiteral("HR"), f.netz);
        const auto ap = anlegen(QStringLiteral("AP"), leer);
        hr->setzeDienstAdresse(adresse);
        QVERIFY(hr->starte());
        QVERIFY(ap->starte());
        Veranstaltung v = probe("kennung-A", "Ball");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);

        QSignalSpy sondiert(ap.get(), &Netzbetrieb::sondiert);
        ap->sondieren(adresse.toString(), hr->knoten()->dienst()->port());
        // Bei Misserfolg weiter: die eigentliche Verbindung getrennt prüfen.
        const bool sondierungOk = QTest::qWaitFor([&] { return !sondiert.isEmpty(); }, 3000);
        Netzziel z;
        z.kennung = QStringLiteral("kennung-A");
        z.adresse = adresse.toString();
        z.port = hr->knoten()->dienst()->port();
        QCOMPARE(ap->verbinden(z, hr->kopplungscode()), Netzbetrieb::Verbinden::Ok);
        const bool verbunden = QTest::qWaitFor([&] { return ap->empfangen().has_value(); }, 5000);
        QVERIFY2(sondierungOk && verbunden,
                 qPrintable(QStringLiteral("sondiert: %1, verbunden: %2, Proxy-Anfragen: %3")
                                .arg(sondierungOk).arg(verbunden).arg(fragen)));
        QCOMPARE(ap->empfangen()->titel, std::string("Ball"));
        QCOMPARE(fragen, 0);
    }

    void einstellungenBleibenErhalten()
    {
        QTemporaryDir dir;
        Netzeinstellungen e = Netzeinstellungen::laden(dir.path());
        QVERIFY(!e.rechnerKennung.isEmpty());
        QVERIFY(!e.rechnerName.isEmpty());
        e.angeheftet.insert(QStringLiteral("hr"), QStringLiteral("ab"));
        e.amtszeiten.insert(QStringLiteral("v"), 3);
        e.kopplungscodes.insert(QStringLiteral("v"), QStringLiteral("ABC-DEF-GHJ-KMN"));
        QVERIFY(e.speichern());
        const Netzeinstellungen g = Netzeinstellungen::laden(dir.path());
        QCOMPARE(g.rechnerKennung, e.rechnerKennung);
        QCOMPARE(g.angeheftet.value(QStringLiteral("hr")), QStringLiteral("ab"));
        QCOMPARE(g.amtszeiten.value(QStringLiteral("v")), quint64(3));
#ifndef Q_OS_WIN
        QCOMPARE(QFile::permissions(dir.filePath(QStringLiteral("netz.json")))
                     & (QFileDevice::ReadGroup | QFileDevice::ReadOther),
                 QFileDevice::Permissions());
#endif
        const Netzeinstellungen a = Netzeinstellungen::ausArgumenten(
            {QStringLiteral("x"), QStringLiteral("--netz-datenordner"), dir.path(),
             QStringLiteral("--netz-port-ankuendigung"), QStringLiteral("47910")});
        QCOMPARE(a.ankuendigungsPort, quint16(47910));
        QCOMPARE(a.rechnerKennung, e.rechnerKennung);
    }

    void amtszeitSteigtBeiErneuterBereitstellung()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR"), true); // Option „Kopplungscode verlangen“
        Veranstaltung v = probe("kennung-A", "Ball");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QVERIFY(hr->codeVerlangt());
        const quint64 erste = hr->knoten()->automat()->eigeneAmtszeit();
        const QString code = hr->kopplungscode();
        hr->beenden();
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QVERIFY(hr->knoten()->automat()->eigeneAmtszeit() > erste);
        QCOMPARE(hr->kopplungscode(), code); // Code bleibt je Veranstaltung gleich
        QCOMPARE(hr->neuerKopplungscode(), Netzbetrieb::Bereitstellung::Ok);
        QVERIFY(hr->kopplungscode() != code);
        Veranstaltung ohne = probe("", "ungespeichert");
        hr->beenden();
        QCOMPARE(hr->bereitstellen([&ohne] { return &ohne; }), Netzbetrieb::Bereitstellung::NichtGespeichert);
    }

    // ADR-34: Der Hauptrechner gibt die Programmversion vor. Kommt er mit einer anderen
    // zurück (nachts aktualisiert), erfahren es die verbundenen Arbeitsplätze.
    void programmversionVomHauptrechner()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR")), *ap = f.neu(QStringLiteral("AP"));
        hr->setzeProgramm(QStringLiteral("26.1226.2000"));
        ap->setzeProgramm(QStringLiteral("26.1227.900"));
        const Veranstaltung v = probe("kennung-pv", "Herbstpokal");
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-pv")).has_value(), 3000);
        QCOMPARE(finde(ap, QStringLiteral("kennung-pv"))->programm, QStringLiteral("26.1226.2000"));
        QSignalSpy vorgabe(ap, &Netzbetrieb::programmVorgabe), fehler(ap, &Netzbetrieb::fehler);
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-pv"))), Netzbetrieb::Verbinden::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(vorgabe.size(), 1, 5000);
        QCOMPARE(vorgabe[0], (QVariantList{QStringLiteral("26.1226.2000"), true, false}));
        QCOMPARE(ap->programmHauptrechner(), QStringLiteral("26.1226.2000"));
        QTRY_VERIFY_WITH_TIMEOUT(ap->empfangen().has_value(), 3000); // arbeitet trotzdem weiter
        // Beide Seiten zeigen, wer abweicht.
        QTRY_COMPARE_WITH_TIMEOUT(hr->rechnerliste().size(), 2, 3000);
        QCOMPARE(hr->rechnerliste().at(1).programm, QStringLiteral("26.1227.900"));
        QVERIFY(hr->rechnerliste().at(1).andereVersion && !hr->rechnerliste().at(0).andereVersion);
        QVERIFY(ap->rechnerliste().at(0).andereVersion);
        QCOMPARE(ap->rechnerliste().at(1).programm, QStringLiteral("26.1226.2000"));

        hr->beenden();
        hr->setzeProgramm(QStringLiteral("26.1227.900"));
        QTRY_VERIFY_WITH_TIMEOUT(ap->ampel() == netz::Ampelfarbe::Rot, 3000);
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(vorgabe.size(), 2, 5000);
        QCOMPARE(vorgabe[1], (QVariantList{QStringLiteral("26.1227.900"), true, true}));
        QVERIFY(!ap->rechnerliste().at(0).andereVersion);
        QCOMPARE(fehler.size(), 0);
    }

    // Verbunden, aber die Daten setzen einen neueren Stand voraus: Dann gibt es statt der
    // bloßen Ablehnung die Version des Hauptrechners.
    void programmversionBeiZuAltemStand()
    {
        Feld f;
        Netzbetrieb *hr = f.neu(QStringLiteral("HR")), *ap = f.neu(QStringLiteral("AP"));
        hr->setzeProgramm(QStringLiteral("26.1228.900"));
        ap->setzeProgramm(QStringLiteral("26.1227.900"));
        const Veranstaltung v = probe2b("kennung-pz", 1);
        hr->setzeZusatzbausteineFuerTest({QStringLiteral("ziffernsumme@7")});
        QCOMPARE(hr->bereitstellen([&v] { return &v; }), Netzbetrieb::Bereitstellung::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(finde(ap, QStringLiteral("kennung-pz")).has_value(), 3000);
        QSignalSpy vorgabe(ap, &Netzbetrieb::programmVorgabe), fehler(ap, &Netzbetrieb::fehler);
        QCOMPARE(ap->verbinden(*finde(ap, QStringLiteral("kennung-pz"))), Netzbetrieb::Verbinden::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(vorgabe.size(), 2, 5000);
        QCOMPARE(vorgabe[0], (QVariantList{QStringLiteral("26.1228.900"), true, false}));
        QCOMPARE(vorgabe[1], (QVariantList{QStringLiteral("26.1228.900"), false, false}));
        QTRY_COMPARE_WITH_TIMEOUT(ap->modus(), Netzbetrieb::Modus::Aus, 2000);
        QCOMPARE(fehler.size(), 0);
    }

    // Rückmeldung 2027-01-01: Was im Netz ist, aber nicht passt, steht in der Liste und nennt den Grund.
    void andereVersionWirdGezeigtUndBegruendet()
    {
        Feld f;
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        auto *fremd = f.netz.neuerKanal(ap);
        netz::Ankuendigung a;
        a.veranstaltung = a.veranstaltungName = QStringLiteral("kennung-alt");
        a.rechner = QStringLiteral("hr-alt");
        a.rechnerName = QStringLiteral("Bridge auf SAAL1");
        a.amtszeit = 1;
        a.port = 47803;
        const auto gefunden = [&](int protokoll, const QString &programm) {
            a.protokoll = protokoll;
            a.programm = programm;
            fremd->senden(a);
            return finde(ap, a.veranstaltung);
        };
        auto z = gefunden(netz::kProtokollVersion - 1, {});
        QVERIFY(z);
        QVERIFY(!z->vereinbar() && z->nurAnzeige());
        const QString alt = Netzbetrieb::versionshinweis(*z);
        QVERIFY2(alt.contains(a.rechnerName) && alt.contains(QStringLiteral("Bitte dort")), qPrintable(alt));
        z = gefunden(netz::kProtokollVersion + 1, {});
        QVERIFY(z && z->nurAnzeige());
        const QString neu = Netzbetrieb::versionshinweis(*z);
        QVERIFY2(neu.contains(a.rechnerName) && neu.contains(QStringLiteral("Bitte hier")), qPrintable(neu));
        // Mit Programmversion lässt sie sich angleichen: Verbinden bleibt möglich.
        z = gefunden(netz::kProtokollVersion + 1, QStringLiteral("27.101.900"));
        QVERIFY(z && !z->vereinbar() && !z->nurAnzeige());
        QVERIFY(Netzbetrieb::versionshinweis(*z).contains(QStringLiteral("27.101.900")));
        z = gefunden(netz::kProtokollVersion, {});
        QVERIFY(z && z->vereinbar() && !z->nurAnzeige());
        QCOMPARE(Netzbetrieb::versionshinweis(*z), QString());
    }

    // Hauptrechner mit anderer Protokollversion: keine Verbindung, aber die Version kommt an,
    // und zwar nur vom Rechner mit dem erwarteten Zertifikat.
    void programmversionBeiAnderemProtokoll()
    {
        Feld f;
        Netzbetrieb *ap = f.neu(QStringLiteral("AP"));
        const auto id = netz::identitaetErzeugen(QStringLiteral("HR"));
        QVERIFY(id);
        QWebSocketServer server(QStringLiteral("fremd"), QWebSocketServer::SecureMode);
        QSslConfiguration c = QSslConfiguration::defaultConfiguration();
        c.setPeerVerifyMode(QSslSocket::VerifyNone);
        c.setLocalCertificate(id->zertifikat);
        c.setPrivateKey(id->schluessel);
        server.setSslConfiguration(c);
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QJsonObject h{{"typ", "herausforderung"}, {"protokoll", netz::kProtokollVersion + 1}, {"veranstaltung", "kennung-p"},
                      {"rechner", "hr-1"},        {"name", "HR"},                             {"amtszeit", "1"},
                      {"nonce", "00"},            {"programm", "27.101.900"}};
        connect(&server, &QWebSocketServer::newConnection, &server, [&] {
            QWebSocket *ws = server.nextPendingConnection();
            ws->setParent(&server);
            ws->sendTextMessage(QString::fromUtf8(QJsonDocument(h).toJson(QJsonDocument::Compact)));
        });
        Netzziel z;
        z.kennung = z.name = QStringLiteral("kennung-p");
        z.adresse = QStringLiteral("127.0.0.1");
        z.port = server.serverPort();
        z.hauptrechner = QStringLiteral("hr-1");
        z.fingerabdruck = id->fingerabdruck();
        QSignalSpy vorgabe(ap, &Netzbetrieb::programmVorgabe), fehler(ap, &Netzbetrieb::fehler);
        QCOMPARE(ap->verbinden(z), Netzbetrieb::Verbinden::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(vorgabe.size(), 1, 5000);
        QCOMPARE(vorgabe[0], (QVariantList{QStringLiteral("27.101.900"), false, false}));
        QTRY_COMPARE_WITH_TIMEOUT(ap->modus(), Netzbetrieb::Modus::Aus, 3000);
        QCOMPARE(fehler.size(), 0); // die Oberfläche bietet die Version an, statt nur abzulehnen

        z.fingerabdruck = QString(64, QLatin1Char('a'));
        QCOMPARE(ap->verbinden(z), Netzbetrieb::Verbinden::Ok);
        QTRY_VERIFY_WITH_TIMEOUT(fehler.size() == 1, 5000);
        QCOMPARE(vorgabe.size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(ap->modus(), Netzbetrieb::Modus::Aus, 3000);

        z.fingerabdruck = id->fingerabdruck(); // Stand vor ADR-34: bisherige Meldung
        h.remove(QStringLiteral("programm"));
        QCOMPARE(ap->verbinden(z), Netzbetrieb::Verbinden::Ok);
        QTRY_COMPARE_WITH_TIMEOUT(fehler.size(), 2, 5000);
        QCOMPARE(vorgabe.size(), 1);
    }
};

QTEST_MAIN(TestNetzbetrieb)
#include "tst_netzbetrieb.moc"
