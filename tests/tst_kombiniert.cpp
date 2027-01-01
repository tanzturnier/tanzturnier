// Kombinierte Turniere nach TSO F I 6.1/6.2 und 7.1.10 (src/kern/kombiniert.*,
// Paket 1, 2026-12-21): Zulässigkeit (6.2.3–6.2.5), Teilergebnisse je
// Ursprungsturnier (welche Liste die Plätze laut Gesamtergebnis behält,
// Neunummerierung mit geteilten Plätzen), Verknüpfen/Lösen, Hindernisse,
// Speichern/Laden (strenge Form, ein Turnier allein wie im Netzabgleich),
// ESV (kombiniertMit, platzTurnier, eigene Starter, Startgruppe des
// Ursprungsturniers), Turnierberichtsvermerk. Personen und Turniere ERFUNDEN.
#include "testregelwerk.h"
#include "daten/speicher.h"
#include "esv/esv.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/checkin.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QJsonArray>
#include "kern/startbuch.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace tz;

namespace {

using Matrix = std::vector<std::vector<std::vector<int>>>;

Matrix kreuze(int taenze, int starter, int wr, int mitKreuz)
{
    Matrix m(taenze, std::vector<std::vector<int>>(starter, std::vector<int>(wr, 0)));
    for (auto &t : m)
        for (int s = 0; s < mitKreuz; ++s)
            t[s].assign(wr, 1);
    return m;
}

Verein verein() { return {"TSC Beispielstadt", "TBW", "GER"}; }

Turnier leeresTurnier(int id, const std::string &gruppe, const std::string &klasse)
{
    Turnier t;
    t.id = id;
    t.titel = gruppe + " " + klasse + " Standard";
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = gruppe;
    t.startklasse = klasse;
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.turnierNummer = std::to_string(5100 + id);
    return t;
}

// Zwei Turniere: führend (Id 1) mit den Startern `fuehrend`, Partner (Id 2) mit
// den übrigen von 1–10 (Nr. 10 fehlt entschuldigt). Gemeinsam: VR (9) → ZwR (7)
// → ER (6, Nr. 5 und 6 geteilt auf 5.–6.). Gesamt: 1, 2, 3, 4, 5.–6., 5.–6., 7,
// 8.–9., 8.–9.
Veranstaltung fall(const std::string &g1, const std::string &k1, const std::string &g2, const std::string &k2,
                   const std::vector<int> &fuehrend = {1, 3, 4, 7, 9}, bool mitRunden = true)
{
    Veranstaltung v;
    v.titel = "Erfundener Kombinationsabend";
    v.datumVon = v.datumBis = "2027-03-13";
    v.regelwerk.tso = "2027";
    v.startnummernModus = StartnummernModus::JeTurnier;
    const char *wrNamen[] = {"Erika Wertmann", "Bodo Kreuzer", "Clara Platzinger"};
    for (int i = 0; i < 3; ++i)
        v.wertungsrichter.push_back({i + 1, std::string(1, char('A' + i)), wrNamen[i], verein(),
                                     "DE10000" + std::to_string(i + 1)});
    v.funktionaere.push_back({1, "Turnierleiter", "Tim Leitner", verein(), "DE1100001"});
    v.funktionaere.push_back({2, "Beisitzer", "Bea Sitzer", verein(), "DE1100002"});
    for (int i = 1; i <= 10; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul" + std::to_string(i), "Probe", "DE20" + std::to_string(1000 + i), ""};
        s.partnerin = {"Paula" + std::to_string(i), "Probe", "DE21" + std::to_string(1000 + i), ""};
        s.verein = verein();
        s.paarId = std::to_string(9000 + i);
        v.starter.push_back(s);
    }
    Turnier a = leeresTurnier(1, g1, k1), b = leeresTurnier(2, g2, k2);
    for (Turnier *t : {&a, &b}) {
        t->wertungsrichterIds = {1, 2, 3};
        t->rollen.turnierleiterId = 1;
        t->rollen.beisitzerIds = {2};
    }
    for (int i = 1; i <= 10; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = i == 10 ? Anwesenheit::FehltEntschuldigt : Anwesenheit::Anwesend;
        (std::find(fuehrend.begin(), fuehrend.end(), i) != fuehrend.end() ? a : b).meldungen.push_back(m);
    }
    v.turniere = {a, b};
    if (!mitRunden)
        return v;
    if (const std::string f = kombiniere(v, 1, 2, "Lena Sportwart (LTV-Sportwartin)", "2027-03-13 09:30"); !f.empty())
        qFatal("%s", f.c_str());
    Turnier &t = v.turniere[0];
    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    vr.zuQualifizieren = 7;
    vr.wertungen = kreuze(2, 9, 3, 7);
    vr.erfassteZettel = {1, 2, 3};
    t.runden.push_back(vr);
    Runde zr;
    zr.art = Rundenart::Zwischenrunde;
    zr.startnummern = {1, 2, 3, 4, 5, 6, 7};
    zr.zuQualifizieren = 6;
    zr.wertungen = kreuze(2, 7, 3, 6);
    zr.erfassteZettel = {1, 2, 3};
    t.runden.push_back(zr);
    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = {1, 2, 3, 4, 5, 6};
    er.wertungen = {
        {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {5, 6, 5}, {6, 5, 6}},
        {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {6, 5, 6}, {5, 6, 5}},
    };
    t.runden.push_back(er);
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    t.ablauf.beginn = "2027-03-13T14:00:00";
    t.ablauf.ende = "2027-03-13T17:30";
    t.ablauf.zuschauer = 80;
    return v;
}

QString plaetze(const Teilergebnis &te)
{
    QStringList l;
    for (const Teilzeile &z : te.zeilen)
        l << QStringLiteral("%1:%2").arg(z.startnummer).arg(QString::fromStdString(platzText(z.turnier)));
    return l.join(u' ');
}

// Nur eine Endrunde, die Plätze in der Reihenfolge von `folge`; `fuehrend` gehören ins führende Turnier.
Veranstaltung nurEndrunde(const std::string &g1, const std::string &g2, const std::vector<int> &fuehrend, const std::vector<int> &folge)
{
    Veranstaltung v = fall(g1, "A", g2, "A", fuehrend);
    Turnier &t = v.turniere[0];
    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = folge;
    er.wertungen.assign(t.taenze.size(), {});
    for (auto &tanz : er.wertungen)
        for (int i = 1; i <= static_cast<int>(folge.size()); ++i)
            tanz.push_back(std::vector<int>(3, i));
    t.runden = {er};
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    return v;
}

void disqualifiziere(Turnier &t, int runde, int nr) // nach dem letzten Tanz der Runde
{
    t.runden[static_cast<std::size_t>(runde)].ausfaelle.push_back({nr, static_cast<int>(t.taenze.size()), Ausfallart::Disqualifikation, false, "Test", {}});
}

QString alle(const std::vector<std::string> &l)
{
    QStringList x;
    for (const auto &s : l)
        x << QString::fromStdString(s);
    return x.join(u'\n');
}

QJsonObject starterMitNr(const QJsonObject &doc, int nr)
{
    for (const QJsonValue &s : doc.value(QStringLiteral("starter")).toArray())
        if (s.toObject().value(QStringLiteral("startNr")).toInt() == nr)
            return s.toObject();
    return {};
}

} // namespace

class TstKombiniert : public QObject
{
    Q_OBJECT

private slots:
    // F I 6.2.4/6.2.5: Urteil je Paar von Turnieren, Fundstelle im Grund.
    void zulaessigkeit_data()
    {
        QTest::addColumn<QString>("g1");
        QTest::addColumn<QString>("k1");
        QTest::addColumn<QString>("g2");
        QTest::addColumn<QString>("k2");
        QTest::addColumn<int>("urteil");
        QTest::addColumn<QString>("fundstelle");
        using U = Kombinationsurteil;
        QTest::newRow("Jun I/Jun II D") << "Jun. I" << "D" << "Jun. II" << "D" << int(U::Zulaessig) << "TSO F I 6.2.4";
        QTest::newRow("Jun I/Jug D") << "Jun. I" << "D" << "Jug." << "D" << int(U::MitAusnahme) << "TSO F I 6.2.4";
        QTest::newRow("Kin I/Jug D") << "Kin. I" << "D" << "Jug." << "D" << int(U::Unzulaessig) << "TSO F I 6.2.4";
        QTest::newRow("Hgr C/B") << "Hgr." << "C" << "Hgr." << "B" << int(U::Zulaessig) << "TSO F I 6.2.5";
        QTest::newRow("Hgr A/S") << "Hgr." << "S" << "Hgr." << "A" << int(U::Zulaessig) << "TSO F I 6.2.5";
        QTest::newRow("Hgr D/C") << "Hgr." << "D" << "Hgr." << "C" << int(U::Unzulaessig) << "TSO F I 6.2.5";
        QTest::newRow("Hgr E/D") << "Hgr." << "E" << "Hgr." << "D" << int(U::Unzulaessig) << "TSO F I 6.2.5";
        QTest::newRow("Hgr C/A") << "Hgr." << "C" << "Hgr." << "A" << int(U::Unzulaessig) << "TSO F I 6.2.5";
        QTest::newRow("beides") << "Hgr." << "C" << "Hgr. II" << "B" << int(U::Unzulaessig) << "TSO F I 6.2.4";
        QTest::newRow("gleich") << "Hgr." << "C" << "Hauptgruppe" << "C" << int(U::Unzulaessig) << "TSO F I 6.1";
        QTest::newRow("Sen I/Sen II") << "Sen. I" << "B" << "Sen. II" << "B" << int(U::Zulaessig) << "TSO F I 6.2.4";
        QTest::newRow("U21") << "U21" << "A" << "Hgr." << "A" << int(U::NichtPruefbar) << "TSO F I 6.2.4";
    }
    void zulaessigkeit()
    {
        QFETCH(QString, g1);
        QFETCH(QString, k1);
        QFETCH(QString, g2);
        QFETCH(QString, k2);
        QFETCH(int, urteil);
        QFETCH(QString, fundstelle);
        const Veranstaltung v = fall(g1.toStdString(), k1.toStdString(), g2.toStdString(), k2.toStdString(), {1, 3}, false);
        const Kombinationspruefung p = pruefeKombination(v, v.turniere[0], v.turniere[1]);
        QVERIFY2(int(p.urteil) == urteil, p.zeile.c_str());
        QVERIFY2(QString::fromStdString(p.zeile).contains(fundstelle), p.zeile.c_str());
    }

    // Jugend + Hauptgruppe: zulässig benachbart, aber verschiedene Altersbereiche
    // (Zusatzhinweis). Rückmeldung vom 31.12.2026: Die Jugend bekommt Punkte für die Hauptgruppe, nicht umgekehrt: 7.1.10.1 (AP1.22).
    void altersbereicheUebergreifend()
    {
        Veranstaltung v = fall("Jug.", "A", "Hgr.", "A");
        const Kombinationspruefung p = pruefeKombination(v, v.turniere[0], v.turniere[1]);
        QCOMPARE(int(p.urteil), int(Kombinationsurteil::Zulaessig));
        QVERIFY2(alle(p.zusatz).contains(QStringLiteral("verschiedenen Altersbereichen")), alle(p.zusatz).toUtf8());
        const auto te = teilergebnisse(v, v.turniere[0]);
        QCOMPARE(te.size(), std::size_t(2));
        QVERIFY(!te[0].lautGesamt && te[1].lautGesamt);
        QCOMPARE(QString::fromStdString(te[0].fundstelle), QStringLiteral("TSO F I 7.1.10.1.2"));
        QCOMPARE(QString::fromStdString(te[1].fundstelle), QStringLiteral("TSO F I 7.1.10.1.1"));
        QCOMPARE(plaetze(te[0]), QStringLiteral("1:1. 3:2. 4:3. 7:4. 9:5."));
        QCOMPARE(plaetze(te[1]), QStringLiteral("2:2. 5:5.–6. 6:5.–6. 8:8.–9."));
        // Sieger der Jugend schlägt alle acht anderen, der beste der Hauptgruppe nur die drei eigenen.
        QCOMPARE(endstandDesTurniers(v, v.turniere[0]).ergebnis.zeilen.front().geschlagen, 8);
        QCOMPARE(endstandDesTurniers(v, v.turniere[1]).ergebnis.zeilen.front().geschlagen, 3);
        // Umgekehrt angelegt dasselbe.
        Veranstaltung u = fall("Hgr.", "A", "Jug.", "A");
        const auto tu = teilergebnisse(u, u.turniere[0]);
        QVERIFY(tu[0].lautGesamt && !tu[1].lautGesamt);
    }

    // Ohne Regelblock (TSO 2026): nicht prüfbar, Teillisten neu durchnummeriert.
    void ohneRegelblock()
    {
        Veranstaltung v = fall("Jun. I", "D", "Jun. II", "D");
        v.regelwerk.tso = "2026";
        const Kombinationspruefung p = pruefeKombination(v, v.turniere[0], v.turniere[1]);
        QCOMPARE(int(p.urteil), int(Kombinationsurteil::NichtPruefbar));
        QVERIFY2(QString::fromStdString(p.zeile).contains(QStringLiteral("keine Regeln für kombinierte Turniere")), p.zeile.c_str());
        for (const Teilergebnis &te : teilergebnisse(v, v.turniere[0]))
            QVERIFY(!te.lautGesamt);
        QVERIFY(kombinationshindernis(v, v.turniere[0]).empty()); // Genehmigungspflicht steht in den Regeldaten
    }

    // Reine Neunummerierung: geteilte Plätze bleiben unter den eigenen Paaren geteilt.
    void neunummerierung()
    {
        Gesamtergebnis g;
        auto z = [](int nr, int von, int bis) {
            Ergebniszeile e;
            e.startnummer = nr;
            e.platz = {von, bis};
            return e;
        };
        g.zeilen = {z(1, 1, 1), z(2, 2, 3), z(3, 2, 3), z(4, 4, 6), z(5, 4, 6), z(6, 4, 6), z(7, 7, 7), z(8, 0, 0)};
        auto text = [](const std::vector<Teilzeile> &l) {
            QStringList x;
            for (const Teilzeile &t : l)
                x << QStringLiteral("%1:%2").arg(t.startnummer).arg(QString::fromStdString(platzText(t.turnier)));
            return x.join(u' ');
        };
        QCOMPARE(text(teilzeilen(g, {2, 3, 5, 6, 7, 8}, false)), QStringLiteral("2:1.–2. 3:1.–2. 5:3.–4. 6:3.–4. 7:5. 8:"));
        QCOMPARE(text(teilzeilen(g, {1, 3, 4, 7}, false)), QStringLiteral("1:1. 3:2. 4:3. 7:4."));
        QCOMPARE(text(teilzeilen(g, {1, 3, 4, 7}, true)), QStringLiteral("1:1. 3:2.–3. 4:4.–6. 7:7."));
    }

    // F I 7.1.10.1: Kinder bis Jugend – die ältere Gruppe behält das Gesamtergebnis.
    void teilergebnisKinderBisJugend()
    {
        // Führend Jun II (1, 3, 4, 7, 9), Partner Jun I (2, 5, 6, 8, 10).
        const Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        const auto te = teilergebnisse(v, v.turniere[0]);
        QCOMPARE(te.size(), std::size_t(2));
        QCOMPARE(te[0].turnierId, 1);
        QVERIFY(te[0].lautGesamt);
        QCOMPARE(QString::fromStdString(te[0].fundstelle), QStringLiteral("TSO F I 7.1.10.1.1"));
        QCOMPARE(plaetze(te[0]), QStringLiteral("1:1. 3:3. 4:4. 7:7. 9:8.–9."));
        QVERIFY(!te[1].lautGesamt);
        QCOMPARE(QString::fromStdString(te[1].fundstelle), QStringLiteral("TSO F I 7.1.10.1.2"));
        QCOMPARE(plaetze(te[1]), QStringLiteral("2:1. 5:2.–3. 6:2.–3. 8:4."));
    }

    // F I 7.1.10.2: Hauptgruppe und Senioren – spiegelbildlich, die jüngere behält es.
    void teilergebnisSenioren()
    {
        const Veranstaltung v = fall("Sen. II", "B", "Sen. I", "B");
        const auto te = teilergebnisse(v, v.turniere[0]);
        QVERIFY(!te[0].lautGesamt);
        QCOMPARE(QString::fromStdString(te[0].fundstelle), QStringLiteral("TSO F I 7.1.10.2.2"));
        QCOMPARE(plaetze(te[0]), QStringLiteral("1:1. 3:2. 4:3. 7:4. 9:5."));
        QVERIFY(te[1].lautGesamt);
        QCOMPARE(QString::fromStdString(te[1].fundstelle), QStringLiteral("TSO F I 7.1.10.2.1"));
        QCOMPARE(plaetze(te[1]), QStringLiteral("2:2. 5:5.–6. 6:5.–6. 8:8.–9."));
    }

    // C 19.1: Auch in der neu durchnummerierten Liste bleibt der Platz eines eigenen Disqualifizierten frei; einer des
    // anderen Turniers ändert sie nicht. Befunde BC3-1 und R3-DTV-2 vom 1.1.2027.
    void disqualifizierterLaesstPlatzFrei()
    {
        const auto liste = [](Veranstaltung v, int runde, int nr) { // die neu durchnummerierte des führenden Turniers
            disqualifiziere(v.turniere[0], runde, nr);
            const auto te = teilergebnisse(v, v.turniere[0]);
            return te[0].lautGesamt ? QStringLiteral("laut Gesamtergebnis") : plaetze(te[0]);
        };
        // Gesamt: 1, 5, 2, 6, 3, 4
        const Veranstaltung v = nurEndrunde("Sen. II", "Sen. I", {1, 2, 3, 4}, {1, 5, 2, 6, 3, 4});
        QCOMPARE(liste(v, 0, 1), QStringLiteral("2:2. 3:3. 4:4. 1:"));
        QCOMPARE(liste(v, 0, 2), QStringLiteral("1:1. 3:3. 4:4. 2:"));
        QCOMPARE(liste(v, 0, 4), QStringLiteral("1:1. 2:2. 3:3. 4:"));
        QCOMPARE(liste(v, 0, 5), QStringLiteral("1:1. 2:2. 3:3. 4:4.")); // gehört zum anderen Turnier
        // Ausgeschieden in der Zwischenrunde (Nr. 7), dahinter eines aus der Vorrunde (Nr. 9)
        const Veranstaltung w = fall("Sen. II", "B", "Sen. I", "B");
        QCOMPARE(liste(w, 1, 7), QStringLiteral("1:1. 3:2. 4:3. 7: 9:5."));
        // Gleichstand in der Endrunde: Der letzte der geteilten Plätze bleibt frei.
        Veranstaltung g = nurEndrunde("Sen. II", "Sen. I", {1, 2, 3, 4}, {1, 2, 3, 4, 5, 6});
        g.turniere[0].runden[0].wertungen = {{{1, 1, 1}, {2, 3, 2}, {3, 2, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}},
                                             {{1, 1, 1}, {3, 2, 3}, {2, 3, 2}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}}};
        QCOMPARE(plaetze(teilergebnisse(g, g.turniere[0])[0]), QStringLiteral("1:1. 2:2.–3. 3:2.–3. 4:4."));
        QCOMPARE(liste(g, 0, 2), QStringLiteral("1:1. 3:2. 4:4. 2:"));

        // Urkunden, Siegerehrung, Webseite und ESV-Datei nehmen dieselben Plätze.
        Veranstaltung x = v;
        disqualifiziere(x.turniere[0], 0, 2);
        QString ehrung;
        for (const Ergebniszeile &z : endstandDesTurniers(x, x.turniere[0]).ergebnis.zeilen)
            ehrung += QStringLiteral("%1:%2 ").arg(z.startnummer).arg(z.platz.von);
        QCOMPARE(ehrung, QStringLiteral("1:1 3:3 4:4 2:0 "));
        const QJsonObject doc = esv::erzeugeErgebnis(x, 0, esv::Optionen{}).dokument.object();
        const QJsonObject e = starterMitNr(doc, 3).value(QStringLiteral("ergebnis")).toObject();
        QCOMPARE(e.value(QStringLiteral("platzTurnierVon")).toInt(), 3);
        QCOMPARE(e.value(QStringLiteral("platzTurnierBis")).toInt(), 3);
    }

    // Eine Stichrunde um Platz 1 ist getanzt, danach wird ihr Sieger disqualifiziert: Sein Platz bleibt auch in der Teilliste frei.
    void disqualifiziertNachStichrunde()
    {
        Veranstaltung v = nurEndrunde("Sen. II", "Sen. I", {1, 2, 3, 4}, {1, 2, 3, 4, 5, 6});
        Turnier &t = v.turniere[0];
        t.runden[0].wertungen = {{{1, 2, 1}, {2, 1, 2}, {3, 3, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}},
                                 {{2, 1, 2}, {1, 2, 1}, {3, 3, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}}};
        Stichrunde s;
        s.nachRunde = 0;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.startnummern = {1, 2};
        s.platzVon = 1;
        s.platzBis = 2;
        s.taenze = {"Langsamer Walzer"};
        s.wertungsrichterIds = {1, 2, 3};
        s.wertungen = {{{1, 1, 1}, {2, 2, 2}}};
        s.erfassteZettel = {1, 2, 3};
        t.stichrunden = {s};
        QCOMPARE(plaetze(teilergebnisse(v, t)[0]), QStringLiteral("1:1. 2:2. 3:3. 4:4."));
        disqualifiziere(t, 0, 1);
        QCOMPARE(plaetze(teilergebnisse(v, t)[0]), QStringLiteral("2:2. 3:3. 4:4. 1:"));
    }

    // R2-VW-1: Mit der alten Zählung abgeschlossen (Feld „dqPlatzFrei“ fehlt) bleiben auch die Teillisten, wie sie ausgehängt
    // wurden, auch nach dem Speichern. Erst nach dem Wiederöffnen gilt die neue Zählung.
    void abgeschlosseneTeillisteBehaeltPlaetze()
    {
        Veranstaltung v = nurEndrunde("Sen. II", "Sen. I", {1, 2, 3, 4}, {1, 5, 2, 6, 3, 4});
        disqualifiziere(v.turniere[0], 0, 2);
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QJsonObject o = nachJson(v);
        QJsonArray l = o["turniere"].toArray();
        QJsonObject alt = l[0].toObject();
        QVERIFY(alt.contains("dqPlatzFrei"));
        alt.remove("dqPlatzFrei");
        l[0] = alt;
        o["turniere"] = l;
        Veranstaltung w, x;
        QString f;
        QVERIFY2(ausJson(o, w, &f) && ausJson(nachJson(w), x, &f), qPrintable(f));
        QCOMPARE(plaetze(teilergebnisse(x, x.turniere[0])[0]), QStringLiteral("1:1. 3:2. 4:3. 2:"));
        oeffneTurnierWieder(x.turniere[0], "2027-03-13T19:00:00", "Test");
        QCOMPARE(plaetze(teilergebnisse(x, x.turniere[0])[0]), QStringLiteral("1:1. 3:3. 4:4. 2:"));
    }

    // Startklassen: in beiden Bereichen behält die höhere Klasse das Gesamtergebnis.
    void teilergebnisKlassen()
    {
        for (const char *g : {"Jug.", "Hgr."}) {
            const Veranstaltung v = fall(g, "C", g, "B");
            const auto te = teilergebnisse(v, v.turniere[0]);
            QVERIFY2(!te[0].lautGesamt, g);
            QVERIFY2(te[1].lautGesamt, g);
        }
    }

    // Verknüpfen und Lösen: Meldungen wandern mit Ursprung und zurück.
    void verknuepfenUndLoesen()
    {
        Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D", {1, 3, 4, 7, 9}, false);
        QCOMPARE(kombiniere(v, 1, 1, "", ""), std::string("Ein Turnier lässt sich nicht mit sich selbst kombinieren."));
        QVERIFY(kombiniere(v, 1, 2, "", "").empty());
        QCOMPARE(v.turniere[0].meldungen.size(), std::size_t(10));
        QVERIFY(v.turniere[1].meldungen.empty());
        QVERIFY(fuehrendesTurnier(v, v.turniere[1]) == &v.turniere[0]);
        QVERIFY(istKombiniert(v, v.turniere[0]) && istKombiniert(v, v.turniere[1]));
        QCOMPARE(findeMeldung(v.turniere[0], 2)->ursprungTurnierId, 2);
        QCOMPARE(findeMeldung(v.turniere[0], 1)->ursprungTurnierId, 0);
        // Partner nicht startbar, führendes Turnier ohne Genehmigung blockiert.
        Ablaufkontext k;
        QVERIFY2(weiterHindernis(v, v.turniere[1], k).text.find("kombiniert") != std::string::npos,
                 weiterHindernis(v, v.turniere[1], k).text.c_str());
        QCOMPARE(int(weiterHindernis(v, v.turniere[1], k).art), int(Hindernisart::Blockiert));
        QVERIFY2(kombinationshindernis(v, v.turniere[0]).find("TSO F I 6.2.7") != std::string::npos,
                 kombinationshindernis(v, v.turniere[0]).c_str());
        // Nachmeldung im Partner: Hindernis, dann übernehmen.
        Meldung nach;
        nach.starterId = 10;
        nach.startnummer = 30;
        v.turniere[1].meldungen.push_back(nach);
        v.turniere[0].kombination.genehmigtVon = "Lena Sportwart";
        QVERIFY2(kombinationshindernis(v, v.turniere[0]).find("noch im Partnerturnier") != std::string::npos,
                 kombinationshindernis(v, v.turniere[0]).c_str());
        // Auch nach „Turnier beginnen“ zu sehen, aber ohne Sperre: Übernehmen kann nur der Hauptrechner, und der ist
        // vielleicht nicht erreichbar. Vor der ersten Runde fragt das Programm (Ablauf dtv-kombiniert).
        v.turniere[0].ablauf.schritt = Ablaufschritt::Checkin;
        for (Meldung &m : v.turniere[0].meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        v.turniere[0].wertungsrichterIds = {1, 2, 3};
        const Hindernis h = weiterHindernis(v, v.turniere[0], k);
        QVERIFY2(h.stand.find("noch im Partnerturnier") != std::string::npos, (h.stand + h.text).c_str());
        QVERIFY2(h.art == Hindernisart::Keins, h.text.c_str());
        v.turniere[0].ablauf.schritt = Ablaufschritt::Pruefung;
        QVERIFY(kombiniere(v, 1, 2, "Lena Sportwart", "").find("in beiden Turnieren gemeldet") != std::string::npos);
        v.turniere[1].meldungen.back().starterId = 99;
        QVERIFY(kombiniere(v, 1, 2, "Lena Sportwart", "").empty());
        QCOMPARE(v.turniere[0].kombination.mitTurnierIds, std::vector<int>{2});
        QVERIFY(kombinationshindernis(v, v.turniere[0]).empty());
        QVERIFY(loeseKombination(v, 1).empty());
        QCOMPARE(v.turniere[0].meldungen.size(), std::size_t(5));
        QCOMPARE(v.turniere[1].meldungen.size(), std::size_t(6));
        for (const Turnier &t : v.turniere)
            for (const Meldung &m : t.meldungen)
                QCOMPARE(m.ursprungTurnierId, 0);
        QVERIFY(!istKombiniert(v, v.turniere[1]));
    }

    // Meldungen zum Partner (Startliste, Starter, Check-in, WDSF): Wer schon im führenden steht, hätte doppeltes Startgeld,
    // wer nach dessen erster Runde dazukommt, tanzte ohne Hinweis nicht mit.
    // Wer schon gemeldet ist, wird zu keinem der beiden noch einmal gemeldet; neue Paare stehen sofort im führenden
    // (alle Wege: src/druck/tst_kombimeldungen.cpp).
    void meldungZumPartnerGesperrt()
    {
        Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D", {1, 3, 4, 7, 9}, false);
        QVERIFY(nachmeldungGesperrt(v, v.turniere[1], 99).empty());
        QVERIFY(kombiniere(v, 1, 2, "", "").empty());
        const int gewandert = findeMeldung(v.turniere[0], 2)->starterId;
        for (const bool runde : {false, true}) {
            if (runde)
                v.turniere[0].runden.resize(1);
            for (const int t : {0, 1}) {
                QVERIFY(nachmeldungGesperrt(v, v.turniere[t], gewandert).find("Schon gemeldet") != std::string::npos);
                QVERIFY(nachmeldungGesperrt(v, v.turniere[t], 99).empty());
                std::string f;
                QCOMPARE(meldeNachImCheckin(v, t, gewandert, &f), 0);
            }
            QVERIFY(nachmeldbareTurniere(v, {}, gewandert).empty());
            QVERIFY(v.turniere[1].meldungen.empty());
        }
    }

    // Im einen Turnier abgemeldet, im anderen starten: geht nach Rückfrage, sonst führte der Hinweis in eine Sackgasse. KG-3.
    void abgemeldeteWechselnDasTurnier()
    {
        Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D", {1, 3, 4, 7, 9}, false);
        QVERIFY(kombiniere(v, 1, 2, "", "").empty());
        Meldung *m = findeMeldung(v.turniere[0], 2);
        const int id = m->starterId;
        m->ausEsv = true;
        QVERIFY(!bisherigesTurnierDerAbmeldung(v, v.turniere[0], id)); // noch gemeldet
        QVERIFY(!setzeMeldungUm(v, v.turniere[0], id));
        m->status = Meldestatus::Abgemeldet;
        QVERIFY(!bisherigesTurnierDerAbmeldung(v, v.turniere[1], id)); // gehört schon dorthin
        QCOMPARE(bisherigesTurnierDerAbmeldung(v, v.turniere[0], id), &v.turniere[1]);
        const std::string f = kombinationSperrtMeldung(v, v.turniere[0], id);
        QVERIFY2(f.find("dort abgemeldet") != std::string::npos && f.find("zuerst dort") == std::string::npos, f.c_str());
        Veranstaltung getanzt = v;
        getanzt.turniere[0].runden.resize(1);
        getanzt.turniere[0].runden[0].startnummern = {2};
        QVERIFY(!bisherigesTurnierDerAbmeldung(getanzt, getanzt.turniere[0], id));

        const std::size_t vorher = v.turniere[0].meldungen.size();
        QVERIFY(setzeMeldungUm(v, v.turniere[0], id));
        m = findeMeldung(v.turniere[0], 2);
        QCOMPARE(ursprungDerMeldung(v.turniere[0], *m), 1);
        QVERIFY(!m->ausEsv);
        QVERIFY(kombinationSperrtMeldung(v, v.turniere[0], id).empty());
        QCOMPARE(&melde(v, v.turniere[0], id), m);
        QCOMPARE(v.turniere[0].meldungen.size(), vorher);
        for (const Meldung *x : meldungenDesTurniers(v, v.turniere[1]))
            QVERIFY(x->starterId != id);
        QVERIFY(setzeMeldungUm(v, v.turniere[1], id)); // und zurück
        QCOMPARE(ursprungDerMeldung(v.turniere[0], *m), 2);
    }

    void verknuepfenAbgelehnt()
    {
        {
            Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D", {1, 3}, false);
            v.turniere[1].meldungen[0].startnummer = 1; // gleiche Nummer wie im führenden Turnier
            const std::string f = kombiniere(v, 1, 2, "", "");
            QVERIFY2(f.find("Startnummer 1 in beiden Turnieren") != std::string::npos, f.c_str());
            QCOMPARE(v.turniere[0].meldungen.size(), std::size_t(2));
        }
        {
            Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
            QVERIFY(loeseKombination(v, 1).find("schon Runden") != std::string::npos);
            v.turniere.push_back(leeresTurnier(3, "Jugend", "D"));
            QVERIFY(kombiniere(v, 1, 3, "", "").find("schon Runden") != std::string::npos);
            QVERIFY(kombiniere(v, 3, 2, "", "").find("schon mit") != std::string::npos);
        }
    }

    // DTV-Anforderungen 2.1.2, 2.1.3: Gruppen, Formationen, Solo männlich mit weiblich.
    // Plätze je Turnier für sich, nicht nach Anhang 5; dazu die Startfolge (1.6.3).
    // Gemeinsam getanzt zählt die Klasse des eigenen Turniers, nicht die des führenden. Befund KO-5.
    void klassenangabeNachDemEigenenTurnier()
    {
        Veranstaltung v = fall("Hauptgruppe", "B", "Hauptgruppe", "A");
        for (Starter &s : v.starter) {
            const bool fuehrend = s.id == 1 || s.id == 3 || s.id == 4 || s.id == 7 || s.id == 9;
            s.startbuch.push_back({});
            s.startbuch.back().turnierart = "Standard";
            s.startbuch.back().startklasse = fuehrend ? "B" : "A";
        }
        QCOMPARE(abweichendeKlassen(v, v.turniere[0]), std::vector<int>{});
        v.starter[1].startbuch[0].startklasse = "B"; // Nr. 2 tanzt im Turnier der A-Klasse
        v.starter[2].startbuch[0].startklasse = "A"; // Nr. 3 in dem der B-Klasse
        QCOMPARE(abweichendeKlassen(v, v.turniere[0]), (std::vector<int>{2, 3}));
    }

    void nichtNachAnhang5_data()
    {
        QTest::addColumn<QString>("a");
        QTest::addColumn<QString>("b");
        QTest::newRow("Solo") << "SoloMaennlich" << "SoloWeiblich";
        QTest::newRow("Small Group") << "SmallGroup" << "SmallGroup";
        QTest::newRow("Formation JMC") << "FormationJMC" << "FormationJMC";
    }
    void nichtNachAnhang5()
    {
        QFETCH(QString, a);
        QFETCH(QString, b);
        {
            Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D", {1, 3, 4, 7, 9}, false);
            v.turniere[0].wettbewerbsart = a.toStdString();
            QVERIFY(!kombiniere(v, 1, 2, "Lena Sportwart", "").empty()); // Einzel gehört nicht dazu
            v.turniere[1].wettbewerbsart = b.toStdString();
            if (a == QStringLiteral("FormationJMC")) { // I 12.2: nur Kinder/Jugend und Jugend/Hauptgruppe
                v.turniere[0].startgruppe = "Jugend";
                v.turniere[1].startgruppe = "Kinder";
                v.turniere[0].startklasse = v.turniere[1].startklasse = "Landesliga";
            }
            const std::string f = kombiniere(v, 1, 2, "Lena Sportwart", "");
            QVERIFY2(f.empty(), f.c_str());
            QVERIFY(pruefeKombination(v, v.turniere[0], v.turniere[1]).urteil != Kombinationsurteil::Unzulaessig);
        }
        Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        v.turniere[0].wettbewerbsart = a.toStdString();
        v.turniere[1].wettbewerbsart = b.toStdString();
        loseStartfolge(v.turniere[0], 0, 4711, "2027-03-13T14:00:00");
        const std::vector<int> folge = startfolge(v.turniere[0], v.turniere[0].runden[0]);
        QCOMPARE(folge.size(), std::size_t(9));
        const auto te = teilergebnisse(v, v.turniere[0]);
        QCOMPARE(te.size(), std::size_t(2));
        QVERIFY(!te[0].lautGesamt && !te[1].lautGesamt);
        QCOMPARE(plaetze(te[0]), QStringLiteral("1:1. 3:2. 4:3. 7:4. 9:5."));
        QCOMPARE(plaetze(te[1]), QStringLiteral("2:1. 5:2.–3. 6:2.–3. 8:4."));
        for (int i : {0, 1}) {
            const QJsonObject doc = esv::erzeugeErgebnis(v, i, esv::Optionen{}).dokument.object();
            const QJsonObject s = starterMitNr(doc, i == 0 ? 3 : 5);
            const QJsonObject e = s.value(QStringLiteral("ergebnis")).toObject();
            QCOMPARE(e.value(QStringLiteral("platzGesamtVon")).toInt(), i == 0 ? 3 : 5);
            QCOMPARE(e.value(QStringLiteral("platzTurnierVon")).toInt(), 2);
            QCOMPARE(e.value(QStringLiteral("platzTurnierBis")).toInt(), i == 0 ? 2 : 3);
            if (a.startsWith(QStringLiteral("Solo")))
                QCOMPARE(s.value(QStringLiteral("wettbewerbsart")).toString(), i == 0 ? a : b);
            const QJsonArray ablauf = doc.value(QStringLiteral("ablauf")).toArray();
            QCOMPARE(ablauf.size(), 3);
            QJsonArray erwartet;
            for (int nr : folge)
                erwartet.append(nr);
            QCOMPARE(ablauf[0].toObject().value(QStringLiteral("startreihenfolge")).toArray(), erwartet);
            QVERIFY(ablauf[1].toObject().value(QStringLiteral("startreihenfolge")).isNull()); // nicht gelost
        }
        // Einzelwettbewerb: nie
        v.turniere[0].wettbewerbsart = v.turniere[1].wettbewerbsart = "Einzel";
        const QJsonObject doc = esv::erzeugeErgebnis(v, 0, esv::Optionen{}).dokument.object();
        QVERIFY(doc.value(QStringLiteral("ablauf")).toArray()[0].toObject().value(QStringLiteral("startreihenfolge")).isNull());
    }

    // Hinweise: Urteil, Zahl der Turniere (6.2.3), fehlende Genehmigung.
    void hinweise()
    {
        Veranstaltung v = fall("Jun. I", "D", "Jug.", "D", {1, 3}, false);
        QVERIFY(kombinationshinweise(v, v.turniere[0]).empty());
        QVERIFY(kombiniere(v, 1, 2, "", "").empty());
        const QString h = alle(kombinationshinweise(v, v.turniere[0]));
        QVERIFY2(h.contains(QStringLiteral("nur mit Ausnahmegenehmigung")), h.toUtf8());
        QVERIFY2(h.contains(QStringLiteral("nicht vermerkt, wer genehmigt hat")), h.toUtf8());
        QVERIFY2(alle(kombinationshinweise(v, v.turniere[1])).contains(QStringLiteral("Kombiniert mit")),
                 alle(kombinationshinweise(v, v.turniere[1])).toUtf8());
        v.turniere.push_back(leeresTurnier(3, "Jun. II", "D"));
        QVERIFY(kombiniere(v, 1, 3, "", "").empty());
        QVERIFY2(alle(kombinationshinweise(v, v.turniere[0])).contains(QStringLiteral("immer nur 2 (TSO F I 6.2.3)")),
                 alle(kombinationshinweise(v, v.turniere[0])).toUtf8());
    }

    // Turnierbericht (F I 6.2.7): Vermerk mit Namen; nicht kombiniert: leer.
    void vermerk()
    {
        const Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        const QString d = QString::fromStdString(kombinationsvermerk(v, v.turniere[1]));
        QVERIFY2(d.contains(QStringLiteral("Genehmigt von Lena Sportwart (LTV-Sportwartin) am 2027-03-13 09:30 (TSO F I 6.2.7)")),
                 d.toUtf8());
        QVERIFY2(d.contains(QStringLiteral("„Jun. II D Standard“ und „Jun. I D Standard“")), d.toUtf8());
        const QString e = QString::fromStdString(kombinationsvermerk(v, v.turniere[0], true));
        QVERIFY2(e.startsWith(QStringLiteral("Combined competition (TSO F I 6.1)")) && e.contains(QStringLiteral("Approved by")),
                 e.toUtf8());
        const Veranstaltung ohne = fall("Jun. II", "D", "Jun. I", "D", {1}, false);
        QVERIFY(kombinationsvermerk(ohne, ohne.turniere[0]).empty());
    }

    // Speichern/Laden: Felder überleben, alte Dateien ohne Felder; strenge Form;
    // ein Turnier allein (Netzabgleich) lädt ohne Verweisprüfung.
    void speichernUndLaden()
    {
        const Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        const QJsonObject j = nachJson(v);
        Veranstaltung w;
        QString f;
        QVERIFY2(ausJson(j, w, &f), qPrintable(f));
        QCOMPARE(w.turniere[0].kombination.mitTurnierIds, std::vector<int>{2});
        QCOMPARE(w.turniere[0].kombination.genehmigtVon, std::string("Lena Sportwart (LTV-Sportwartin)"));
        QCOMPARE(w.turniere[0].kombination.genehmigtAm, std::string("2027-03-13 09:30"));
        QCOMPARE(findeMeldung(w.turniere[0], 5)->ursprungTurnierId, 2);
        QCOMPARE(QJsonDocument(nachJson(w)).toJson(), QJsonDocument(j).toJson());
        // Nicht kombiniert: keine neuen Felder in der Datei.
        const Veranstaltung ohne = fall("Jun. II", "D", "Jun. I", "D", {1, 3}, false);
        const QByteArray roh = QJsonDocument(nachJson(ohne)[QStringLiteral("turniere")].toArray()).toJson();
        QVERIFY(!roh.contains("kombination") && !roh.contains("ursprung"));
        // Ein Turnier allein (wie netzbetrieb turnierAus): Partner fehlt, lädt trotzdem.
        const QJsonObject teil = turnierNachJson(v.turniere[0]);
        Veranstaltung einzeln;
        QVERIFY2(ausJson(QJsonObject{{"format", kFormatVersion}, {"turniere", QJsonArray{teil}}}, einzeln, &f), qPrintable(f));
        QCOMPARE(einzeln.turniere[0].kombination.mitTurnierIds, std::vector<int>{2});
        QVERIFY(alle(kombinationshinweise(einzeln, einzeln.turniere[0])).contains(QStringLiteral("Partnerturnier 2 fehlt")));
        // Strenge Form.
        struct Fall {
            std::function<void(QJsonObject &)> f;
            const char *erwartet;
        };
        auto turnier0 = [&](const std::function<void(QJsonObject &)> &g) {
            return [g](QJsonObject &o) {
                QJsonArray ts = o["turniere"].toArray();
                QJsonObject t = ts[0].toObject();
                g(t);
                ts[0] = t;
                o["turniere"] = ts;
            };
        };
        const Fall faelle[] = {
            {turnier0([](QJsonObject &t) { t["kombination"] = 2; }), "Feld turniere[0].kombination: Objekt erwartet"},
            {turnier0([](QJsonObject &t) { t["kombination"] = QJsonObject{{"mit", QJsonArray{1}}}; }),
             "Feld turniere[0].kombination.mit[0]: Turnier-ID"},
            {turnier0([](QJsonObject &t) { t["kombination"] = QJsonObject{{"mit", QJsonArray{}}}; }),
             "Feld turniere[0].kombination.mit: Liste von Turnier-IDs erwartet"},
            {turnier0([](QJsonObject &t) { t["kombination"] = QJsonObject{{"mit", QJsonArray{2, 2}}}; }),
             "Feld turniere[0].kombination.mit[1]: Turnier 2 doppelt"},
            {turnier0([](QJsonObject &t) { t["kombination"] = QJsonObject{{"mit", QJsonArray{2}}, {"wer", "x"}}; }),
             "Feld turniere[0].kombination.wer: unbekanntes Feld"},
            {turnier0([](QJsonObject &t) {
                 QJsonArray m = t["meldungen"].toArray();
                 QJsonObject x = m[0].toObject();
                 x["ursprung"] = "2";
                 m[0] = x;
                 t["meldungen"] = m;
             }),
             "Feld turniere[0].meldungen[0].ursprung: Turnier-ID"},
        };
        for (const Fall &x : faelle) {
            QJsonObject o = j;
            x.f(o);
            Veranstaltung z;
            QString fz;
            QVERIFY2(!ausJson(o, z, &fz), x.erwartet);
            QVERIFY2(fz.contains(QString::fromUtf8(x.erwartet)), qPrintable(fz));
        }
    }

    // ESV: je Ursprungsturnier ein Upload mit eigenen Startern, kombiniertMit,
    // platzTurnier nach F I 7.1.10, Startgruppe des Ursprungsturniers.
    void esv()
    {
        const Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        esv::Optionen o;
        const esv::Ergebnisdatei a = esv::erzeugeErgebnis(v, 0, o);
        const esv::Ergebnisdatei b = esv::erzeugeErgebnis(v, 1, o);
        QCOMPARE(a.turnierId.value_or(0), 5101);
        QCOMPARE(b.turnierId.value_or(0), 5102);
        const QJsonObject da = a.dokument.object(), db = b.dokument.object();
        QCOMPARE(da.value(QStringLiteral("kombiniertMit")).toInt(), 5102);
        QCOMPARE(db.value(QStringLiteral("kombiniertMit")).toInt(), 5101);
        QCOMPARE(da.value(QStringLiteral("starter")).toArray().size(), 5);
        QCOMPARE(db.value(QStringLiteral("starter")).toArray().size(), 5); // inkl. Nr. 10 (fehlt entschuldigt)
        QVERIFY(db.value(QStringLiteral("vorkommnisse")).toString().contains(QStringLiteral("Genehmigt von Lena Sportwart")));
        const QJsonObject s5 = starterMitNr(db, 5);
        const QJsonObject e5 = s5.value(QStringLiteral("ergebnis")).toObject();
        QCOMPARE(e5.value(QStringLiteral("platzGesamtVon")).toInt(), 5);
        QCOMPARE(e5.value(QStringLiteral("platzGesamtBis")).toInt(), 6);
        QCOMPARE(e5.value(QStringLiteral("platzTurnierVon")).toInt(), 2);
        QCOMPARE(e5.value(QStringLiteral("platzTurnierBis")).toInt(), 3);
        QCOMPARE(s5.value(QStringLiteral("startgruppe")).toString(), QStringLiteral("JunI"));
        const QJsonObject e9 = starterMitNr(da, 9).value(QStringLiteral("ergebnis")).toObject();
        QCOMPARE(e9.value(QStringLiteral("platzTurnierVon")).toInt(), 8); // laut Gesamtergebnis (F I 7.1.10.1.1)
        QCOMPARE(starterMitNr(da, 9).value(QStringLiteral("startgruppe")).toString(), QStringLiteral("JunII"));
        QVERIFY(starterMitNr(da, 5).isEmpty());
        // Tabellen: nur Zeilen der eigenen Starter (führend: 1, 3, 4 in der Endrunde; Partner: 2, 5, 6).
        for (const QJsonObject *d : {&da, &db}) {
            const QJsonArray tab = d->value(QStringLiteral("endrundentabellen")).toArray();
            QCOMPARE(tab.size(), 1);
            QCOMPARE(tab[0].toArray()[0].toArray().size(), 3);
            for (const QJsonValue &sk : d->value(QStringLiteral("skatingtabellen")).toArray())
                QCOMPARE(sk.toObject().value(QStringLiteral("regel10")).toArray().size(), 3);
        }
        QStringList fehlerA;
        for (const auto &x : a.befunde)
            if (x.schwere == esv::Schwere::Fehler)
                fehlerA << x.text;
        QVERIFY2(fehlerA.isEmpty(), qPrintable(fehlerA.join(u'\n')));
        // Nicht kombiniert: kombiniertMit bleibt null, platzTurnier null.
        Veranstaltung ohne = fall("Jun. II", "D", "Jun. I", "D");
        QVERIFY(loeseKombination(ohne, 1).find("schon Runden") != std::string::npos);
        ohne.turniere[0].kombination = {};
        for (Meldung &m : ohne.turniere[0].meldungen)
            m.ursprungTurnierId = 0;
        const QJsonObject dn = esv::erzeugeErgebnis(ohne, 0, o).dokument.object();
        QVERIFY(dn.value(QStringLiteral("kombiniertMit")).isNull());
        QVERIFY(starterMitNr(dn, 5).value(QStringLiteral("ergebnis")).toObject().value(QStringLiteral("platzTurnierVon")).isNull());
    }

    // Prüfrunde 2026-12-31, R2-ESV-2 (a): War nur das führende Turnier abgegeben, fehlte in dessen Abschlussliste der Partner.
    void esvDateiDesPartnersInDerAbschlussliste()
    {
        Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        const auto offen = [&] {
            std::vector<int> l;
            for (const Abschlusspunkt &p : offeneAbschlusspunkte(abschlusslageImTurnier(v, v.turniere[0], {})))
                if (p.aktion == Abschlussaktion::EsvDatei) {
                    l.push_back(p.turnierId);
                    if (p.turnierId != 0 && p.text.find(v.turniere[1].titel) == std::string::npos)
                        l.push_back(-1); // der Punkt muss sagen, um welches Turnier es geht
                }
            return l;
        };
        QCOMPARE(offen(), (std::vector<int>{0, 2}));
        v.turniere[0].ablauf.esvErstellt = true;
        QCOMPARE(offen(), std::vector<int>{2});
        v.turniere[1].ablauf.esvErstellt = true;
        QVERIFY(offen().empty());
        v.turniere[1].ablauf.esvErstellt = false;
        v.turniere[0].ablauf.papierhaft = true;
        QVERIFY(offen().empty());
    }

    // R2-ESV-2 (b): Nach einer Korrektur blieb beim Verband das alte Ergebnis des Partners stehen.
    void korrekturVerwirftAuchDieEsvDateiDesPartners()
    {
        Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        v.turniere.push_back(leeresTurnier(3, "Hgr.", "D")); // unbeteiligt
        Turnier &f = v.turniere[0];
        bool &partner = v.turniere[1].ablauf.esvErstellt;
        const auto abgeben = [&](bool fuehrend) {
            f.ablauf.esvErstellt = fuehrend;
            partner = v.turniere[2].ablauf.esvErstellt = true;
            QVERIFY(!setzePartnermerkerZurueck(v)); // ohne Änderung bleibt alles
            QVERIFY(partner);
        };
        for (const bool fuehrend : {true, false}) { // auch wenn erst der Partner abgegeben ist
            abgeben(fuehrend);
            unterlagenVeraltet(f);
            QVERIFY(setzePartnermerkerZurueck(v));
            QVERIFY(!f.ablauf.esvErstellt && !partner && v.turniere[2].ablauf.esvErstellt);
            abgeben(fuehrend); // neu abgegeben: gilt wieder
        }
        oeffneTurnierWieder(f, "2027-03-13T18:00:00", "Platz berichtigt");
        QVERIFY(setzePartnermerkerZurueck(v));
        QVERIFY(!partner);
    }

    // R2-ESV-2 (b) über das Netz: Der Arbeitsplatz überträgt nur das führende Turnier.
    void korrekturAmArbeitsplatzTrifftDenPartner()
    {
        Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        Turnier neu = v.turniere[0];
        neu.runden.back().wertungen[0][0] = {2, 2, 2};
        neu.runden.back().wertungen[0][1] = {1, 1, 1};
        QVERIFY(!esv::partnerdateiVeraltet(v, neu)); // noch nichts abgegeben
        v.turniere[1].ablauf.esvErstellt = true;
        QVERIFY(esv::partnerdateiVeraltet(v, neu)); // auch wenn das führende selbst noch nicht abgegeben war
        Turnier gleich = v.turniere[0];
        gleich.ablauf.zettelZurEinsendung = true; // steht nicht in der Datei
        QVERIFY(!esv::partnerdateiVeraltet(v, gleich));
        v.turniere[0].ablauf.esvErstellt = true;
        QVERIFY(esv::partnerdateiVeraltet(v, gleich)); // dort zurückgesetzt
        v.turniere[0].kombination = {};
        QVERIFY(!esv::partnerdateiVeraltet(v, neu));
    }

    // Gegenprüfung zu R2-ESV-2: Beim ausgefallenen Partner steht der Merker für die Ausfallmeldung. Er braucht keine
    // Ergebnisdatei, und eine Korrektur am führenden Turnier nimmt die Meldung nicht zurück.
    void ausgefallenerPartnerBehaeltAusfallmeldung()
    {
        Veranstaltung v = fall("Jun. II", "D", "Jun. I", "D");
        Turnier &p = v.turniere[1];
        lasseTurnierAusfallen(p, "2027-03-13T10:00:00", "");
        QVERIFY(abschlusslageImTurnier(v, v.turniere[0], {}).esvPartnerOffen.empty());
        p.ablauf.esvErstellt = true; // Ausfall gemeldet
        unterlagenVeraltet(v.turniere[0]);
        QVERIFY(!setzePartnermerkerZurueck(v));
        QVERIFY(p.ablauf.esvErstellt);
        v.turniere[0].ablauf.esvErstellt = true;
        Turnier neu = v.turniere[0];
        neu.ablauf.esvErstellt = false;
        QVERIFY(esv::ersetzeTurnier(v, neu));
        QVERIFY(p.ablauf.esvErstellt);
    }
};

QTEST_GUILESS_MAIN(TstKombiniert)
#include "tst_kombiniert.moc"
