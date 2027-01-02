// Tests für den Aufstieg durch Beschluss (TSO 2027 D 5.5.6, F I 7.2.4;
// src/kern/beschluss.*): Zulässigkeit je Turnierform, Setzen/Rücknahme,
// ESV-Feld `aufstieg`, Speichern/Laden. Das Turnier ist ERFUNDEN.
#include "testregelwerk.h"
#include "daten/speicher.h"
#include "esv/esv.h"
#include "kern/beschluss.h"
#include "kern/stammdaten.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include <ranges>

using namespace tz;

namespace {

using Matrix = std::vector<std::vector<std::vector<int>>>;

// VR mit 8 Paaren (Nr. 7, 8 scheiden aus) → ER mit 6 Paaren, Plätze 1–6
// eindeutig; mit `geteilt34` teilen Nr. 3 und 4 den Platz 3.–4.
Veranstaltung turnier(const std::string &form, const std::string &klasse, bool geteilt34 = false)
{
    Veranstaltung v;
    v.titel = "Erfundene Meisterschaft";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    for (int i = 0; i < 3; ++i)
        v.wertungsrichter.push_back({i + 1, std::string(1, char('A' + i)), "WR " + std::to_string(i + 1), {}, ""});
    for (int i = 1; i <= 8; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul" + std::to_string(i), "Probe", "", ""};
        s.partnerin = {"Paula" + std::to_string(i), "Probe", "", ""};
        v.starter.push_back(s);
    }
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.startgruppe = "Hgr.";
    t.startklasse = klasse;
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.turnierNummer = "4711";
    t.wertungsrichterIds = {1, 2, 3};
    for (int i = 1; i <= 8; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
    vr.zuQualifizieren = 6;
    vr.wertungen = Matrix(2, std::vector<std::vector<int>>(8, std::vector<int>(3, 0)));
    for (auto &tanz : vr.wertungen)
        for (int s = 0; s < 6; ++s)
            tanz[static_cast<std::size_t>(s)].assign(3, 1);
    vr.erfassteZettel = {1, 2, 3};
    t.runden.push_back(vr);
    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = {1, 2, 3, 4, 5, 6};
    if (geteilt34)
        er.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 4, 3}, {4, 3, 4}, {5, 5, 5}, {6, 6, 6}},
                        {{1, 1, 1}, {2, 2, 2}, {4, 3, 4}, {3, 4, 3}, {5, 5, 5}, {6, 6, 6}}};
    else
        er.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}},
                        {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}}};
    t.runden.push_back(er);
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    v.turniere.push_back(t);
    return v;
}

Gesamtergebnis ergebnis(const Veranstaltung &v)
{
    const Turnier &t = v.turniere.at(0);
    return gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
}

void disqualifiziere(Turnier &t, int nr) // nach dem letzten Tanz seiner letzten Runde
{
    for (Runde &r : t.runden | std::views::reverse)
        if (std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end()) {
            r.ausfaelle.push_back({nr, static_cast<int>(t.taenze.size()), Ausfallart::Disqualifikation, false, "Erfunden"});
            return;
        }
}

QJsonObject starterMitNr(const QJsonObject &doc, int nr)
{
    for (const QJsonValue &s : doc.value("starter").toArray())
        if (s.toObject().value("startNr").toInt() == nr)
            return s.toObject();
    return {};
}

int esvWert(const Veranstaltung &v, int nr, QStringList *befunde = nullptr)
{
    esv::Optionen o;
    o.endergebnis = true;
    const auto d = esv::erzeugeErgebnis(v, 0, o);
    if (befunde)
        for (const auto &b : d.befunde)
            *befunde << b.text;
    return starterMitNr(d.dokument.object(), nr).value("ergebnis").toObject().value("aufstieg").toInt(-1);
}

} // namespace

class TestBeschluss : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    void rahmenJeTurnierform()
    {
        const Regelwerk &r27 = tso("2027");
        auto rahmen = [&](const char *form, const char *klasse, const char *gruppe = "Hgr.",
                          const char *art = "Einzel", const Regelwerk *r = nullptr) {
            Turnier t;
            t.turnierform = form;
            t.startklasse = klasse;
            t.startgruppe = gruppe;
            t.turnierart = "Latein";
            t.wettbewerbsart = art;
            return beschlussrahmen(t, r ? *r : r27);
        };
        QVERIFY(!rahmen("OT", "A").erlaubt);
        QVERIFY(!rahmen("RLT", "S").erlaubt);
        QVERIFY(!rahmen("LM", "S").erlaubt);
        QVERIFY(!rahmen("LM", "E").erlaubt);
        const Beschlussrahmen lmA = rahmen("LM", "A");
        QVERIFY(lmA.erlaubt && !lmA.pflicht);
        QCOMPARE(lmA.bisPlatz, 3);
        QCOMPARE(lmA.fundstelle, std::string("TSO F I 7.2.4"));
        const Beschlussrahmen lmC = rahmen("LM", "C", "Sen. II");
        QVERIFY(lmC.erlaubt);
        QCOMPARE(lmC.bisPlatz, 0);
        const Beschlussrahmen dc = rahmen("DC", "A");
        QVERIFY(dc.erlaubt && dc.pflicht);
        QCOMPARE(dc.bisPlatz, 3);
        QVERIFY(!rahmen("DC", "A", "Hgr. II").erlaubt); // Annahme AdB3
        QVERIFY(!rahmen("DC", "B").erlaubt);
        QCOMPARE(dc.ersatzbestaetigung, std::string("TSO F I 7.2.4.4"));
        // Solo/Synchro Duo (F III 76.2.4): LM wie Paare, kein DC; andere Arten gesperrt (AdB4).
        const Beschlussrahmen soloA = rahmen("LM", "A", "Hgr.", "Solo");
        QVERIFY(soloA.erlaubt && !soloA.pflicht);
        QCOMPARE(soloA.bisPlatz, 3);
        QCOMPARE(soloA.fundstelle, std::string("TSO F III 76.2.4"));
        QCOMPARE(soloA.ersatzbestaetigung, std::string("TSO F III 76.2.4.3"));
        QVERIFY(rahmen("LM", "C", "Jug.", "Synchro Duo").erlaubt);
        QVERIFY(rahmen("LM", "B", "Hgr.", "SoloWeiblich").erlaubt);
        QVERIFY(!rahmen("DC", "A", "Hgr.", "Duo").erlaubt);
        QVERIFY(!rahmen("LM", "A", "Hgr.", "FormationStdLat").erlaubt);
        QVERIFY(!rahmen("LM", "A", "Hgr.", "Mannschaft").erlaubt);
        // TSO 2026 (Online-TSO 2026: F I 7.2.3, F III 76.2.3): gleiche Regel, ohne
        // LTV-Ersatzbestätigung (die gibt es erst 2027).
        const Beschlussrahmen alt = rahmen("LM", "A", "Hgr.", "Einzel", &tso("2026"));
        QVERIFY(alt.erlaubt);
        QCOMPARE(alt.fundstelle, std::string("TSO F I 7.2.3"));
        QVERIFY(alt.ersatzbestaetigung.empty());
        QVERIFY(rahmen("DC", "A", "Hgr.", "Einzel", &tso("2026")).pflicht);
        const Beschlussrahmen altSolo = rahmen("LM", "D", "Hgr.", "Duo", &tso("2026"));
        QVERIFY(altSolo.erlaubt);
        QCOMPARE(altSolo.fundstelle, std::string("TSO F III 76.2.3"));
        QVERIFY(altSolo.ersatzbestaetigung.empty());
    }

    // Gemeinsame Landesmeisterschaft (F I 4.7.6.3): Platz 1 bis 3 zählt je Landesverband. Befund RW-1 vom 2026-12-31.
    void gemeinsameLandesmeisterschaft()
    {
        Veranstaltung v = turnier("LM", "A");
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = ergebnis(v);
        const auto ltv = [&](std::vector<const char *> l) {
            for (std::size_t i = 0; i < l.size(); ++i)
                v.starter[i].verein.ltv = l[i];
            return beschlussangaben(v, t);
        };
        // Platz 5 ist im eigenen Landesverband der zweite, Platz 6 der vierte.
        const Beschlussangaben a = ltv({"Nord", "Süd", "Nord", "Nord", "Süd", "Nord", "Süd", "Nord"});
        QCOMPARE(beschlussKandidaten(t, r, g, a), (std::vector<int>{1, 2, 3, 4, 5}));
        QCOMPARE(beschlussplatz(g, 5, a), (Platzbereich{2, 2}));
        const std::string grund = beschlussUnzulaessig(t, r, g, 6, a);
        QVERIFY2(grund.find("im eigenen Landesverband auf Platz 4.") != std::string::npos, grund.c_str());
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, g, 5, "", "2027-03-06T20:00", a), std::string());
        QCOMPARE(esvAufstieg(t, r, g, 5, nullptr, a), 2);
        // Ohne Landesverband zählt ein Paar überall mit; für das Paar selbst gilt der Gesamtplatz.
        QCOMPARE(beschlussKandidaten(t, r, g, ltv({"", "Süd", "Nord", "Nord", "", "Nord", "Süd", "Nord"})), (std::vector<int>{1, 2, 3, 4}));
        // Nur ein Landesverband: wie immer.
        QCOMPARE(beschlussKandidaten(t, r, g, ltv({"Nord", "Nord", "Nord", "Nord", "Nord", "Nord", "Nord", ""})), (std::vector<int>{1, 2, 3}));
        // Geteilter Platz 3.–4.: über die Grenze geht nur, wer im eigenen Landesverband teilt.
        Veranstaltung w = turnier("LM", "A", true);
        for (Starter &s : w.starter)
            s.verein.ltv = s.id == 1 ? "Süd" : "Nord"; // im Norden: 2 auf 1, 3 und 4 auf 2 bis 3, 5 auf 4
        QVERIFY(beschlussGeteilterGrenzplatz(w.turniere[0], r, ergebnis(w), beschlussangaben(w, w.turniere[0])).empty());
        // Deutschland-Cup: Gesamtplatz, auch mit mehreren Landesverbänden.
        Veranstaltung dc = turnier("DC", "A");
        for (Starter &s : dc.starter)
            s.verein.ltv = "LV " + std::to_string(s.id);
        QVERIFY(beschlussangaben(dc, dc.turniere[0]).ltv.empty());
    }

    // Ein Disqualifizierter lässt seinen Platz nur für die hinter ihm frei, auch im eigenen Landesverband. Befund R4-SE-1.
    void disqualifizierteJeLandesverband()
    {
        const auto mit = [](const std::vector<int> &dq, const std::vector<int> &sued = {1, 6}) {
            Veranstaltung v = turnier("LM", "A");
            for (Starter &s : v.starter)
                s.verein.ltv = std::find(sued.begin(), sued.end(), s.id) != sued.end() ? "Süd" : "Nord";
            for (int nr : dq)
                disqualifiziere(v.turniere[0], nr);
            return v;
        };
        const auto platz = [](const Veranstaltung &v, int nr) { return beschlussplatz(ergebnis(v), nr, beschlussangaben(v, v.turniere[0])); };
        // Nur der fremde Platz 1 liegt davor; der eigene Disqualifizierte steht dahinter (Endrunde: 5, Vorrunde: 7).
        for (const std::vector<int> &dq : {std::vector<int>{1}, {5}, {1, 5}, {1, 7}}) {
            const Veranstaltung v = mit(dq);
            for (int nr : {2, 3, 4})
                QCOMPARE(platz(v, nr), (Platzbereich{nr - 1, nr - 1}));
            QCOMPARE(beschlussUnzulaessig(v.turniere[0], regelnDesTurniers(v, v.turniere[0]), ergebnis(v), 4, beschlussangaben(v, v.turniere[0])), std::string());
        }
        // Der eigene Disqualifizierte davor lässt seinen Platz frei, auch neben einem fremden.
        QCOMPARE(platz(mit({2}), 4), (Platzbereich{3, 3}));
        QCOMPARE(platz(mit({1, 2}), 4), (Platzbereich{3, 3}));
        QCOMPARE(platz(mit({1, 2}), 6), (Platzbereich{2, 2})); // Süd: Platz 1 blieb frei

        // Schon erfasst, dann die zweite Disqualifikation: Der Aufstieg bleibt und geht an die ESV.
        Veranstaltung v = mit({1});
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, ergebnis(v), 4, "", "2027-03-06T20:00", beschlussangaben(v, t)), std::string());
        disqualifiziere(t, 7);
        QVERIFY(beschlussWirksam(t, r, ergebnis(v), 4, beschlussangaben(v, t)));
        QCOMPARE(esvAufstieg(t, r, ergebnis(v), 4, nullptr, beschlussangaben(v, t)), 2);

        // Gemeinsam getanzt, Plätze je Turnier: Verglichen wird im gemeinsamen Ergebnis, nicht mit dem eigenen Platz.
        Veranstaltung k = mit({1, 3}, {1});
        Turnier &f = k.turniere[0];
        f.startgruppe = "Hauptgruppe";
        f.startklasse = "B";
        Turnier p = f;
        p.id = 2;
        p.startklasse = "A";
        p.meldungen.clear();
        p.runden.clear();
        f.kombination.mitTurnierIds = {2};
        for (Meldung &m : f.meldungen)
            if (m.startnummer == 2 || m.startnummer == 3 || m.startnummer == 4)
                m.ursprungTurnierId = 2;
        k.turniere.push_back(p);
        QCOMPARE(platz(k, 2), (Platzbereich{1, 1}));
        QCOMPARE(platz(k, 4), (Platzbereich{3, 3}));
    }

    // Gemeinsam getanzte Landesmeisterschaften: Es zählen Klasse und Platz des eigenen Turniers. Befund R3-DTV-3.
    void gemeinsamGetanzteMeisterschaften()
    {
        const auto gemeinsam = [](const std::string &g1, const std::string &k1, const std::string &g2, const std::string &k2, const std::vector<int> &partner) {
            Veranstaltung v = turnier("LM", k1);
            Turnier &t = v.turniere[0];
            t.startgruppe = g1;
            Turnier p = t;
            p.id = 2;
            p.startgruppe = g2;
            p.startklasse = k2;
            p.meldungen.clear();
            p.runden.clear();
            t.kombination.mitTurnierIds = {2};
            for (Meldung &m : t.meldungen)
                if (std::find(partner.begin(), partner.end(), m.startnummer) != partner.end())
                    m.ursprungTurnierId = 2;
            v.turniere.push_back(p);
            return v;
        };
        const auto grund = [](const Veranstaltung &v, int nr) {
            const Turnier &t = v.turniere[0];
            return beschlussUnzulaessig(t, regelnDesTurniers(v, t), ergebnis(v), nr, beschlussangaben(v, t));
        };
        {   // Senioren I A mit Senioren II A: Nr. 5 ist gesamt Fünfter, in der eigenen Gruppe Zweiter
            Veranstaltung v = gemeinsam("Senioren I", "A", "Senioren II", "A", {2, 5, 6});
            QCOMPARE(grund(v, 5), std::string());
            QVERIFY(!grund(v, 4).empty());         // Senioren I behalten die Plätze laut Gesamtergebnis (F I 7.1.10): Platz 4
            QCOMPARE(grund(v, 6), std::string());  // Dritter der Senioren II
            Turnier &t = v.turniere[0];
            QCOMPARE(setzeAufstiegDurchBeschluss(t, regelnDesTurniers(v, t), ergebnis(v), 5, "", "2027-03-06T18:00:00", beschlussangaben(v, t)), std::string());
            QVERIFY(t.ablauf.vermerke.back().text.find("Nr. 5 (Platz 2.)") != std::string::npos);
            QVERIFY(beschlussWirksam(t, regelnDesTurniers(v, t), ergebnis(v), 5, beschlussangaben(v, t)));
        }
        {   // Hauptgruppe B (führend) mit A: aus der A-Klasse nur die ersten drei
            const Veranstaltung v = gemeinsam("Hauptgruppe", "B", "Hauptgruppe", "A", {1, 2, 3, 5});
            QVERIFY2(grund(v, 5).find("zulässig sind nur die Plätze 1 bis 3") != std::string::npos, grund(v, 5).c_str());
            QCOMPARE(grund(v, 3), std::string());
            QCOMPARE(grund(v, 6), std::string()); // B: alle Endrundenteilnehmer
            QCOMPARE(beschlussKandidaten(v.turniere[0], regelnDesTurniers(v, v.turniere[0]), ergebnis(v), beschlussangaben(v, v.turniere[0])),
                     (std::vector<int>{1, 2, 3, 4, 6}));
        }
        {   // Führend S (kein Aufstieg), Partner A: Die Maske gibt es trotzdem.
            const Veranstaltung v = gemeinsam("Hauptgruppe", "S", "Hauptgruppe", "A", {2, 4});
            QVERIFY(!beschlussrahmen(v.turniere[0], regelnDesTurniers(v, v.turniere[0])).erlaubt);
            QVERIFY(beschlussrahmen(v, v.turniere[0]).erlaubt);
            QCOMPARE(grund(v, 4), std::string());
            QVERIFY(!grund(v, 1).empty());
        }
        {   // Mehrere Landesverbände: Platz im eigenen Landesverband und im eigenen Turnier
            Veranstaltung v = gemeinsam("Senioren I", "A", "Senioren II", "A", {5, 6});
            for (Starter &s : v.starter)
                s.verein.ltv = s.id == 1 || s.id == 6 ? "TBW" : "LTVB";
            QCOMPARE(beschlussplatz(ergebnis(v), 4, beschlussangaben(v, v.turniere[0])), (Platzbereich{3, 3}));
            QCOMPARE(beschlussplatz(ergebnis(v), 6, beschlussangaben(v, v.turniere[0])), (Platzbereich{1, 1}));
            v.turniere[0].meldungen[1].ursprungTurnierId = 2; // Nr. 2: zählt bei Plätzen laut Gesamtergebnis weiter mit
            QCOMPARE(beschlussplatz(ergebnis(v), 4, beschlussangaben(v, v.turniere[0])), (Platzbereich{3, 3}));
        }
    }

    void soloLmAUndDuoLmC()
    {
        Veranstaltung v = turnier("LM", "A");
        Turnier &t = v.turniere[0];
        t.wettbewerbsart = "Solo";
        const Regelwerk &r = regelnDesTurniers(v, t);
        Gesamtergebnis g = ergebnis(v);
        QCOMPARE(beschlussKandidaten(t, r, g), (std::vector<int>{1, 2, 3}));
        QVERIFY(!setzeAufstiegDurchBeschluss(t, r, g, 4, "", "t").empty());
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, g, 3, "", "t"), std::string());
        QVERIFY(QString::fromStdString(t.ablauf.vermerke.back().text).contains("F III 76.2.4"));
        QCOMPARE(esvWert(v, 3), 2); // gleicher Weg in der ESV-Datei wie bei Paaren

        Veranstaltung w = turnier("LM", "C", true);
        Turnier &u = w.turniere[0];
        u.wettbewerbsart = "Duo";
        const Regelwerk &ru = regelnDesTurniers(w, u);
        g = ergebnis(w);
        QCOMPARE(beschlussKandidaten(u, ru, g), (std::vector<int>{1, 2, 3, 4, 5, 6}));
        QVERIFY(!beschlussUnzulaessig(u, ru, g, 7).empty());
        QCOMPARE(setzeAufstiegDurchBeschluss(u, ru, g, 6, "", "t"), std::string());
        QCOMPARE(esvWert(w, 6), 2);
    }

    void tso2026Freigeschaltet()
    {
        Veranstaltung v = turnier("LM", "A", true);
        v.datumVon = v.datumBis = "2026-12-12";
        v.regelwerk.tso = "2026";
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = ergebnis(v);
        QCOMPARE(beschlussKandidaten(t, r, g), (std::vector<int>{1, 2, 3, 4}));
        QCOMPARE(beschlussGeteilterGrenzplatz(t, r, g), (std::vector<int>{3, 4}));
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, g, 1, "", "2026-12-12T20:00"), std::string());
        QVERIFY(QString::fromStdString(t.ablauf.vermerke.back().text).contains("F I 7.2.3"));
        QCOMPARE(esvWert(v, 1), 2);
    }

    // Abgleich (d) Nr. 7: Platz 4 einer LM A abgelehnt, Platz 2 → ESV 2.
    void lmAPlatzVierAbgelehntPlatzZweiEsvZwei()
    {
        Veranstaltung v = turnier("LM", "A");
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = ergebnis(v);
        QCOMPARE(beschlussKandidaten(t, r, g), (std::vector<int>{1, 2, 3}));
        QVERIFY(!setzeAufstiegDurchBeschluss(t, r, g, 4, "", "2027-03-06T20:00").empty());
        QVERIFY(!t.meldungen[3].beschluss.erfasst);
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, g, 2, "Beschluss LTV", "2027-03-06T20:00"), std::string());
        QVERIFY(t.meldungen[1].beschluss.erfasst);
        QCOMPARE(t.meldungen[1].beschluss.bemerkung, std::string("Beschluss LTV"));
        QCOMPARE(t.ablauf.vermerke.back().art, std::string("Aufstieg durch Beschluss"));
        QCOMPARE(esvWert(v, 2), 2);
        QCOMPARE(esvWert(v, 1), 0);
        QCOMPARE(esvWert(v, 4), 0);
    }

    void lmCEndrundeZulaessigAusgeschiedeneNicht()
    {
        Veranstaltung v = turnier("LM", "C");
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = ergebnis(v);
        QCOMPARE(beschlussKandidaten(t, r, g), (std::vector<int>{1, 2, 3, 4, 5, 6}));
        QVERIFY(beschlussUnzulaessig(t, r, g, 6).empty());
        QVERIFY(!beschlussUnzulaessig(t, r, g, 7).empty()); // in der Vorrunde ausgeschieden
        QVERIFY(!beschlussUnzulaessig(t, r, g, 99).empty());
    }

    void offenesTurnierGesperrt()
    {
        Veranstaltung v = turnier("OT", "C");
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = ergebnis(v);
        QVERIFY(beschlussKandidaten(t, r, g).empty());
        QVERIFY(!setzeAufstiegDurchBeschluss(t, r, g, 1, "", "x").empty());
        QCOMPARE(esvWert(v, 1), 0);
    }

    // AdB1: geteilter Platz über die Grenze erfassbar, die Oberfläche fragt nach (Rückmeldung vom 30.12.2026; Dialog: beschlussselbsttest.cpp).
    void geteilterPlatzUeberDieGrenze()
    {
        Veranstaltung v = turnier("LM", "A", true);
        const Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = ergebnis(v);
        QCOMPARE(beschlussKandidaten(t, r, g), (std::vector<int>{1, 2, 3, 4}));
        QCOMPARE(beschlussGeteilterGrenzplatz(t, r, g), (std::vector<int>{3, 4}));
        Veranstaltung ohne = turnier("LM", "A");
        QVERIFY(beschlussGeteilterGrenzplatz(ohne.turniere[0], r, ergebnis(ohne)).empty());
        Veranstaltung dc = turnier("DC", "A", true); // hier zählen beide zu den Pflichtaufstiegen
        const Regelwerk &rd = regelnDesTurniers(dc, dc.turniere[0]);
        QCOMPARE(fehlendePflichtaufstiege(dc.turniere[0], rd, ergebnis(dc)), (std::vector<int>{1, 2, 3, 4}));
    }

    void ohneEndrundenergebnisGesperrt()
    {
        Veranstaltung v = turnier("LM", "C");
        Turnier &t = v.turniere[0];
        t.runden.back().wertungen[1][0] = {0, 0, 0}; // Wertung fehlt
        const Regelwerk &r = regelnDesTurniers(v, t);
        QVERIFY(beschlussKandidaten(t, r, ergebnis(v)).empty());
    }

    void ruecknahmeUndSperren()
    {
        Veranstaltung v = turnier("LM", "B");
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = ergebnis(v);
        QCOMPARE(beschlusssperre(t), Beschlusssperre::Frei);
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, g, 5, "", "t1"), std::string());
        t.ablauf.esvErstellt = true;
        QCOMPARE(beschlusssperre(t), Beschlusssperre::EsvDateiErstellt);
        QCOMPARE(nimmAufstiegDurchBeschlussZurueck(t, 5, "t2"), std::string());
        QVERIFY(!t.meldungen[4].beschluss.erfasst);
        QVERIFY(!t.ablauf.esvErstellt); // Datei muss neu gespeichert werden (AdB5)
        QCOMPARE(t.ablauf.vermerke.size(), std::size_t(2));
        QVERIFY(QString::fromStdString(t.ablauf.vermerke.back().text).contains("zurückgenommen"));
        QVERIFY(!nimmAufstiegDurchBeschlussZurueck(t, 5, "t3").empty()); // nichts erfasst
        QCOMPARE(esvWert(v, 5), 0);

        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, g, 5, "", "t4"), std::string());
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(beschlusssperre(t), Beschlusssperre::Abgeschlossen);
        QVERIFY(!nimmAufstiegDurchBeschlussZurueck(t, 5, "t5").empty());
        QVERIFY(!setzeAufstiegDurchBeschluss(t, r, g, 4, "", "t5").empty());
        QVERIFY(t.meldungen[4].beschluss.erfasst);
    }

    // Ergebnis ändert sich nach der Erfassung: ESV schreibt 0 und meldet einen Fehler.
    void beschlussNachErgebnisaenderungUnzulaessig()
    {
        Veranstaltung v = turnier("LM", "A");
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, ergebnis(v), 3, "", "t"), std::string());
        // Korrektur: Nr. 3 und Nr. 5 tauschen in beiden Tänzen die Plätze.
        for (auto &tanz : t.runden.back().wertungen)
            std::swap(tanz[2], tanz[4]);
        std::string befund;
        QCOMPARE(esvAufstieg(t, r, ergebnis(v), 3, &befund), 0);
        QVERIFY(!befund.empty());
        QStringList befunde;
        QCOMPARE(esvWert(v, 3, &befunde), 0);
        QVERIFY2(befunde.filter("nicht (mehr) zulässig").size() == 1, qPrintable(befunde.join('\n')));
    }

    void deutschlandCupPflicht()
    {
        Veranstaltung v = turnier("DC", "A");
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = ergebnis(v);
        QCOMPARE(fehlendePflichtaufstiege(t, r, g), (std::vector<int>{1, 2, 3}));
        QStringList befunde;
        esvWert(v, 1, &befunde);
        QCOMPARE(befunde.filter("müssen aufsteigen (TSO F I 7.2.4)").size(), 1);
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, g, 1, "", "t"), std::string());
        QCOMPARE(fehlendePflichtaufstiege(t, r, g), (std::vector<int>{2, 3}));
        QCOMPARE(esvWert(v, 1), 2);
        // LM: keine Pflicht.
        Veranstaltung w = turnier("LM", "A");
        QVERIFY(fehlendePflichtaufstiege(w.turniere[0], regelnDesTurniers(w, w.turniere[0]), ergebnis(w)).empty());
    }

    void speichernUndAlteDatei()
    {
        Veranstaltung v = turnier("LM", "A");
        Turnier &t = v.turniere[0];
        QCOMPARE(setzeAufstiegDurchBeschluss(t, regelnDesTurniers(v, t), ergebnis(v), 1, "Beschluss LTV-Präsidium",
                                             "2027-03-06T21:15"),
                 std::string());
        const QJsonObject json = nachJson(v);
        Veranstaltung w;
        QVERIFY(ausJson(json, w));
        QCOMPARE(QJsonDocument(nachJson(w)), QJsonDocument(json));
        const Meldung &m = w.turniere.at(0).meldungen.at(0);
        QVERIFY(m.beschluss.erfasst);
        QCOMPARE(m.beschluss.bemerkung, std::string("Beschluss LTV-Präsidium"));
        QCOMPARE(m.beschluss.erfasstUm, std::string("2027-03-06T21:15"));
        QVERIFY(!w.turniere.at(0).meldungen.at(1).beschluss.erfasst);

        // Alte Datei ohne das Feld: lädt, kein Beschluss.
        QJsonObject alt = nachJson(turnier("LM", "A"));
        // Nur die Turniere prüfen: die eingebettete Regelfassung nennt den Fundstellen-Schlüssel.
        QVERIFY(!QJsonDocument(alt["turniere"].toArray()).toJson().contains("aufstiegDurchBeschluss"));
        Veranstaltung x;
        QVERIFY(ausJson(alt, x));
        for (const Meldung &me : x.turniere.at(0).meldungen)
            QVERIFY(!me.beschluss.erfasst);
    }
};

QTEST_GUILESS_MAIN(TestBeschluss)
#include "tst_beschluss.moc"
