// Versand an HeatDraw gegen die Attrappe: Reihenfolge, Versionen, Störungen, Nachliefern. Spricht nie den echten Dienst an.
#include "heatdrawbeispiele.h"

#include "heatdraw/heatdrawattrappe.h"
#include "heatdraw/heatdrawsender.h"
#include "kern/ablauf.h"

#include <QSignalSpy>
#include <QtTest>

using namespace tz;
using namespace tz::beispiel;
using namespace Qt::StringLiterals;

namespace {

const QString kEvent = u"3f0e8a52-6c1d-4f5e-9a57-2d1b7c9e4a10"_s, kBasis = u"/events/"_s + kEvent, kT = u"/competitions/t7"_s;
using Stand = HeatdrawSender::Stand;

struct Aufbau {
    HeatdrawAttrappe server;
    HeatdrawSender sender{{}};
    HeatdrawStand gesichert;
    Veranstaltung v = veranstaltung(8);

    Aufbau()
    {
        server.oeffne();
        sender.setzeZugang({server.adresse(), server.token()});
        HeatdrawSender::Abstaende a;
        a.wiederholen = 10;
        a.hoechstens = 80;
        a.sekunde = 60;
        a.zeitplan = 150;
        sender.setzeAbstaende(a);
        sender.setzeSicherung([this](const HeatdrawStand &s) { gesichert = s; });
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[0].runden = {runde(Rundenart::Vorrunde, {1, 2, 3, 4, 5, 6, 7, 8}, 4)};
    }
    void soll() { sender.setzeSoll(heatdrawDokumente(v, kUmfeld)); }
    bool da(Stand s = Stand::Aktuell) { return QTest::qWaitFor([&] { return sender.stand() == s; }, 5000); }
    bool los()
    {
        sender.starte(HeatdrawStand(kEvent));
        soll();
        return da();
    }
    // Anfragen ab der i-ten: „PUT /competitions/t7 1 200“
    QStringList seit(std::size_t i) const
    {
        QStringList l;
        for (; i < server.anfragen.size(); ++i) {
            const auto &a = server.anfragen[i];
            l << QStringLiteral("%1 %2 v%3 %4%5").arg(a.methode, a.pfad.mid(kBasis.size())).arg(a.inhalt["version"].toInt()).arg(a.status)
                     .arg(a.code.isEmpty() ? QString() : u' ' + a.code);
        }
        return l;
    }
    qint64 version(const QString &pfad) const { return server.dokumente()[kBasis + pfad].version; }
};

} // namespace

class TstHeatdrawSender : public QObject {
    Q_OBJECT
private slots:
    // Ein ganzes Turnier bis zum Ergebnis: Der Server hat am Ende genau das, was die Abbildung sagt.
    void vollstaendig()
    {
        Aufbau a;
        QVERIFY(a.los());
        QCOMPARE(a.seit(0), (QStringList{u"PUT  v1 201"_s, u"PUT /competitions/t7 v1 201"_s, u"PUT /competitions/t7/rounds/r1 v1 201"_s}));
        Turnier &t = a.v.turniere[0];
        werte(t.runden[0], kVorrunde, kVorrunde);
        t.runden.push_back(runde(Rundenart::Endrunde, {1, 2, 3, 4}, 0));
        werte(t.runden[1], kEndrunde, kEndrunde);
        a.soll();
        QVERIFY(a.da());
        schliesseTurnierAb(t, "2027-03-13T18:30");
        a.soll();
        QVERIFY(a.da());
        const HeatdrawSatz s = heatdrawDokumente(a.v, kUmfeld);
        QStringList soll = pfade(s);
        soll.sort();
        QCOMPARE(a.server.pfade(), soll);
        for (const HeatdrawDokument &d : s.dokumente) {
            QJsonObject o = a.server.inhalt(kBasis + d.pfad);
            o.remove("version");
            QCOMPARE(o, d.inhalt);
        }
        QVERIFY(a.sender.zuletzt().isValid());
        QVERIFY(a.sender.letzterFehler().isEmpty());
    }

    void versionSteigtNurMitInhalt()
    {
        Aufbau a;
        QVERIFY(a.los());
        const std::size_t n = a.server.anfragen.size();
        a.soll();
        QTest::qWait(30);
        QCOMPARE(a.server.anfragen.size(), n); // nichts Neues, nichts gesendet
        a.v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        a.soll();
        QVERIFY(a.da());
        QCOMPARE(a.seit(n), QStringList{u"PUT /competitions/t7 v2 200"_s});
        // Nach einem Neustart geht alles einmal hinaus, mit denselben Versionen.
        const HeatdrawStand s = HeatdrawStand::lies(a.gesichert.alsJson(), kEvent);
        QCOMPARE(s.zuletzt().toSecsSinceEpoch(), a.sender.zuletzt().toSecsSinceEpoch());
        const std::size_t m = a.server.anfragen.size();
        a.sender.starte(s);
        a.soll();
        QVERIFY(a.da());
        QCOMPARE(a.seit(m), (QStringList{u"PUT  v1 200"_s, u"PUT /competitions/t7 v2 200"_s, u"PUT /competitions/t7/rounds/r1 v1 200"_s}));
        QVERIFY(HeatdrawStand::lies(a.gesichert.alsJson(), u"andere"_s).veroeffentlicht().isEmpty());
        QVERIFY(HeatdrawStand::lies("kaputt", kEvent).veroeffentlicht().isEmpty());
    }

    // Abnahme M10: Ohne Netz läuft das Turnier weiter, danach wird nur der letzte Stand nachgeliefert.
    void netzausfall()
    {
        Aufbau a;
        QVERIFY(a.los());
        const quint16 port = a.server.port();
        const std::size_t n = a.server.anfragen.size();
        a.server.schliesse();
        for (int i = 0; i < 3; ++i) {
            a.v.turniere[0].meldungen[static_cast<std::size_t>(i)].anwesenheit = Anwesenheit::Anwesend;
            a.soll();
            QTest::qWait(10);
        }
        QVERIFY(a.da(Stand::Fehler));
        QVERIFY2(a.sender.text().contains(u"weiter versucht"_s), qPrintable(a.sender.text()));
        QVERIFY(a.server.oeffne(port));
        QVERIFY(a.da());
        const QStringList l = a.seit(n);
        QCOMPARE(l.size(), 1);
        QCOMPARE(a.server.inhalt(kBasis + kT)["entries"][2]["status"], u"present"_s);
        QVERIFY(!a.sender.letzterFehler().isEmpty()); // bleibt ablesbar
    }

    void stoerungUndPause()
    {
        Aufbau a;
        a.server.stoerungen = {{503, u"service_unavailable"_s, 0}, {500, u"internal_error"_s, 0}, {429, u"rate_limited"_s, 2}};
        QElapsedTimer t;
        t.start();
        QVERIFY(a.los());
        QVERIFY(t.elapsed() >= 120); // zwei „Sekunden“ Retry-After
        QCOMPARE(a.seit(0).mid(0, 4), (QStringList{u"PUT  v1 503 service_unavailable"_s, u"PUT  v1 500 internal_error"_s,
                                                     u"PUT  v1 429 rate_limited"_s, u"PUT  v1 201"_s}));
    }

    // Der Versionsstand ging verloren oder ein anderer Rechner sendet jetzt: auf der Version des Servers aufsetzen.
    void versionsstreit()
    {
        Aufbau a;
        a.server.setzeDokument(kBasis, 7, {{"version", 7}, {"name", "alt"}, {"endDate", "2027-03-14"}});
        QVERIFY(a.los());
        QCOMPARE(a.seit(0).mid(0, 2), (QStringList{u"PUT  v1 409 version_outdated"_s, u"PUT  v8 200"_s}));
        a.server.setzeDokument(kBasis + kT, 2, {{"entries", QJsonArray()}});
        a.v.turniere[0].titel = "Neuer Titel";
        a.soll();
        QVERIFY(a.da());
        QCOMPARE(a.version(kT), qint64(3)); // version_conflict
    }

    void rueckzugUndWiederaufnahme()
    {
        Aufbau a;
        QVERIFY(a.los());
        const auto runden = a.v.turniere[0].runden;
        a.v.turniere[0].runden.clear();
        std::size_t n = a.server.anfragen.size();
        a.soll();
        QVERIFY(QTest::qWaitFor([&] { return !a.server.pfade().contains(kT + u"/rounds/r1"_s); }));
        QCOMPARE(a.seit(n).first(), u"DELETE /competitions/t7/rounds/r1 v0 204"_s);
        QVERIFY(a.da());
        a.v.turniere[0].runden = runden;
        n = a.server.anfragen.size();
        a.soll();
        QVERIFY(QTest::qWaitFor([&] { return a.server.pfade().contains(kT + u"/rounds/r1"_s); }));
        QCOMPARE(a.seit(n), QStringList{u"PUT /competitions/t7/rounds/r1 v2 201"_s});
    }

    // Ein Paar wird gegen ein anderes getauscht, das alte steht beim Server noch in der Runde (409 reference_in_use):
    // erst beide melden, dann die Runde, dann das alte streichen.
    void starterNochGebraucht()
    {
        Aufbau a;
        QVERIFY(a.los());
        a.v.starter[7].id = 199;
        a.v.turniere[0].meldungen[7].starterId = 199;
        const std::size_t n = a.server.anfragen.size();
        a.soll();
        QVERIFY(QTest::qWaitFor([&] { return a.server.anfragen.size() >= n + 5; }, 5000));
        QVERIFY(a.da());
        QCOMPARE(a.seit(n), (QStringList{u"PUT /competitions/t7 v2 409 reference_in_use /entries"_s, u"GET /competitions/t7 v0 200"_s,
                                         u"PUT /competitions/t7 v3 200"_s, u"PUT /competitions/t7/rounds/r1 v2 200"_s, u"PUT /competitions/t7 v4 200"_s}));
        const QByteArray json = QJsonDocument(a.server.inhalt(kBasis + kT)).toJson();
        QVERIFY(json.contains("s199") && !json.contains("s108"));
        QVERIFY(a.sender.letzterFehler().isEmpty()); // kein Fehler, sondern der vorgesehene Weg
    }

    // 422: nicht unverändert wiederholen, die übrigen Dokumente gehen trotzdem hinaus.
    void abgelehntesDokument()
    {
        Aufbau a;
        HeatdrawSatz s = heatdrawDokumente(a.v, kUmfeld);
        QJsonObject gut = s.dokumente[2].inhalt;
        s.dokumente[2].inhalt["kind"] = "UNGÜLTIG";
        s.dokumente[2].pruefsumme = heatdrawPruefsumme(s.dokumente[2].inhalt);
        HeatdrawDokument ergebnis{HeatdrawDokument::Art::Ergebnis, kT + u"/result"_s, u"X"_s,
                                  {{"status", "official"}, {"entries", QJsonArray{QJsonObject{{"entryId", "s101"}, {"rank", 1}}}}}};
        ergebnis.pruefsumme = heatdrawPruefsumme(ergebnis.inhalt);
        s.dokumente.push_back(ergebnis);
        a.sender.starte(HeatdrawStand(kEvent));
        a.sender.setzeSoll(s);
        QVERIFY(QTest::qWaitFor([&] { return a.server.pfade().contains(kT + u"/result"_s); }));
        QVERIFY(a.da(Stand::Fehler));
        QVERIFY2(a.sender.text().contains(s.dokumente[2].titel), qPrintable(a.sender.text()));
        QTest::qWait(50);
        const std::size_t n = a.server.anfragen.size();
        QCOMPARE(n, std::size_t(4));
        a.sender.setzeSoll(s);
        QTest::qWait(50);
        QCOMPARE(a.server.anfragen.size(), n);
        s.dokumente[2].inhalt = gut;
        s.dokumente[2].pruefsumme = heatdrawPruefsumme(gut);
        a.sender.setzeSoll(s);
        QVERIFY(a.da());
    }

    void serverVergisstVeranstaltung()
    {
        Aufbau a;
        QVERIFY(a.los());
        a.server.vergissAlles();
        a.v.turniere[0].titel = "Neuer Titel";
        a.soll();
        QVERIFY(QTest::qWaitFor([&] { return a.server.pfade().size() == 3 && a.sender.stand() == Stand::Aktuell; }, 5000));
    }

    void testkennzeichenFest()
    {
        Aufbau a;
        QVERIFY(a.los());
        a.v.heatdraw.test = true;
        QSignalSpy fest(&a.sender, &HeatdrawSender::kennzeichenFest);
        const std::size_t n = a.server.anfragen.size();
        a.soll();
        QVERIFY(a.da(Stand::Fehler));
        QCOMPARE(fest.size(), 1);
        QTest::qWait(50);
        QCOMPARE(a.server.anfragen.size(), n + 1); // nicht wiederholen
    }

    // Der Dienst überging die Offiziellen beim Anlegen und wertet sie inzwischen aus (M16): Die Veranstaltung muss mit
    // höherer Version noch einmal hinaus, sonst bliebe das Turnier abgelehnt.
    void offizielleNachtraeglichAusgewertet()
    {
        Aufbau a;
        mitOffiziellen(a.v);
        QVERIFY(a.los());
        for (const QString &p : {QString(), kT}) {
            QJsonObject alt = a.server.inhalt(kBasis + p);
            alt.remove("officials");
            a.server.setzeDokument(kBasis + p, 1, alt);
        }
        a.v.turniere[0].titel = "Neuer Titel";
        const std::size_t n = a.server.anfragen.size();
        a.soll();
        QVERIFY(QTest::qWaitFor([&] { return a.version(kT) == 2; }, 5000));
        QVERIFY(a.da());
        QCOMPARE(a.seit(n), (QStringList{u"PUT /competitions/t7 v2 422 unknown_reference /officials"_s, u"PUT  v1 409 version_conflict"_s,
                                         u"PUT  v2 200"_s, u"PUT /competitions/t7 v2 200"_s}));
        QCOMPARE(a.server.inhalt(kBasis)["officials"].toArray().size(), 3);
    }

    void offizielleWiederAusgeschaltet()
    {
        Aufbau a;
        mitOffiziellen(a.v);
        QVERIFY(a.los());
        a.v.heatdraw.offizielle = false;
        a.soll();
        QVERIFY(QTest::qWaitFor([&] { return !a.server.inhalt(kBasis).contains("officials") && a.sender.stand() == Stand::Aktuell; }, 5000));
        QVERIFY(!a.server.inhalt(kBasis + kT).contains("officials"));
    }

    void gesperrtUndAbgelaufen()
    {
        {
            Aufbau a;
            a.sender.setzeZugang({a.server.adresse(), u"falsch"_s});
            a.sender.starte(HeatdrawStand(kEvent));
            a.soll();
            QVERIFY(a.da(Stand::Fehler));
            a.soll();
            QTest::qWait(50);
            QCOMPARE(a.seit(0), QStringList{u"PUT  v1 401 unauthenticated"_s}); // kein zweiter Versuch
            QVERIFY(!a.sender.text().contains(u"falsch"_s));
        }
        { // Der Zugang gilt wieder: „Verbindung prüfen“ setzt das Senden fort, mit dem inzwischen neueren Stand.
            Aufbau a;
            a.server.gesperrt = true;
            a.sender.starte(HeatdrawStand(kEvent));
            a.soll();
            QVERIFY(a.da(Stand::Fehler));
            a.v.titel = "Inzwischen neu";
            a.soll();
            a.server.gesperrt = false;
            a.sender.pruefeVerbindung();
            QVERIFY(a.da(Stand::Aktuell));
            QCOMPARE(a.server.inhalt(u"/events/"_s + kEvent)["name"].toString(), u"Inzwischen neu"_s);
        }
        {
            Aufbau a;
            a.server.heute = QDate(2027, 5, 1);
            a.sender.starte(HeatdrawStand(kEvent));
            a.soll();
            QVERIFY(a.da(Stand::Fehler));
            QTest::qWait(50);
            QCOMPARE(a.server.anfragen.size(), std::size_t(1));
        }
        {
            Aufbau a;
            a.server.fremd = QStringList{kEvent};
            QSignalSpy neu(&a.sender, &HeatdrawSender::fremdeKennung);
            a.sender.starte(HeatdrawStand(kEvent));
            a.soll();
            QVERIFY(neu.wait(5000));
        }
    }

    void ohneTokenUndOhneSicheresNetz()
    {
        Aufbau a;
        for (const HeatdrawZugang &z : {HeatdrawZugang{a.server.adresse(), {}}, HeatdrawZugang{QUrl(u"http://heatdraw.example"_s), u"x"_s}}) {
            a.sender.setzeZugang(z);
            a.sender.starte(HeatdrawStand(kEvent));
            a.soll();
            QCOMPARE(a.sender.stand(), Stand::Fehler);
            QSignalSpy geprueft(&a.sender, &HeatdrawSender::geprueft);
            a.sender.pruefeVerbindung();
            QCOMPARE(geprueft.size(), 1);
            QCOMPARE(geprueft[0][0].toBool(), false);
        }
        QTest::qWait(50);
        QCOMPARE(a.server.anfragen.size(), std::size_t(0));
    }

    void verbindungspruefung()
    {
        Aufbau a;
        QSignalSpy s(&a.sender, &HeatdrawSender::geprueft);
        a.sender.pruefeVerbindung();
        QVERIFY(s.wait(5000));
        QCOMPARE(s[0][0].toBool(), true);
        a.server.gesperrt = true;
        a.sender.pruefeVerbindung();
        QVERIFY(s.wait(5000));
        QCOMPARE(s[1][0].toBool(), false);
        a.server.schliesse();
        a.sender.pruefeVerbindung();
        QVERIFY(s.wait(5000));
        QCOMPARE(s[2][0].toBool(), false);
        QVERIFY(a.server.pfade().isEmpty());
    }

    void zeitplanHoechstensSoOft()
    {
        Aufbau a;
        HeatdrawSatz s = heatdrawDokumente(a.v, kUmfeld);
        HeatdrawDokument z{HeatdrawDokument::Art::Zeitplan, u"/schedule"_s, {}, {{"items", QJsonArray()}}};
        const auto punkt = [&](int i) {
            z.inhalt = {{"items", QJsonArray{QJsonObject{{"itemId", "p1"}, {"kind", "break"}, {"state", "upcoming"}, {"expectedMinutes", i},
                                                           {"plannedStart", "2027-03-13T10:00:00+01:00"}}}}};
            z.pruefsumme = heatdrawPruefsumme(z.inhalt);
            HeatdrawSatz x = s;
            x.dokumente.push_back(z);
            a.sender.setzeSoll(x);
        };
        a.sender.starte(HeatdrawStand(kEvent));
        punkt(1);
        QVERIFY(a.da());
        for (int i = 2; i < 6; ++i)
            punkt(i);
        QTest::qWait(20);
        QCOMPARE(a.version(u"/schedule"_s), qint64(1));
        QVERIFY(QTest::qWaitFor([&] { return a.version(u"/schedule"_s) == 2; }, 5000));
        QCOMPARE(a.server.inhalt(kBasis + u"/schedule"_s)["items"][0]["expectedMinutes"].toInt(), 5); // nur der neueste
    }
};

QTEST_GUILESS_MAIN(TstHeatdrawSender)
#include "tst_heatdrawsender.moc"
