// Personalplanung (src/kern/personalplan.*, docs/personalplanung.md): Lizenztabelle
// TSO K 1, Einsatzzeiten aus Zeitplan und Schätzung, Verfügbarkeit, gleichzeitige
// Einsätze, Regeln zum Wertungsgericht, Reihenfolge der Vorschläge, Speichern.
// Turniere und Personen ERFUNDEN.
#include "testregelwerk.h"
#include "daten/speicher.h"
#include "kern/auswertung.h"
#include "kern/checkin.h"
#include "kern/personalplan.h"
#include "kern/zeitplan.h"

#include <QtTest>

using namespace tz;
using S = Eignungsstufe;
using Lizenzen = std::vector<std::string>;

namespace {

const std::string kTag = "2027-03-13";

Turnier turnier(int id, const std::string &klasse = "A", const std::string &art = "Standard", int flaeche = 1, const std::string &form = "OT")
{
    Turnier t;
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.startgruppe = "Hauptgruppe";
    t.startklasse = klasse;
    t.turnierart = art;
    t.taenze = {"LW", "TG", "WW", "SF", "QU"};
    t.datum = kTag;
    t.uhrzeit = "10:00";
    t.flaecheId = flaeche;
    for (int i = 1; i <= 12; ++i) {
        Meldung m;
        m.starterId = id * 1000 + i;
        m.startnummer = i;
        t.meldungen.push_back(m);
    }
    return t;
}
Wertungsrichter richter(int id, const std::string &name, Lizenzen l, const std::string &verein = {}, const std::string &ltv = {})
{
    Wertungsrichter w;
    w.id = id;
    w.kennung = std::string(1, static_cast<char>('A' + id - 1));
    w.name = name;
    w.verein = {verein, ltv, "GER"};
    w.verbandsId = "DE" + std::to_string(100000000 + id);
    w.esvLizenzen = {std::move(l), "2027-03-01", 2027, false};
    return w;
}
Veranstaltung veranstaltung(std::vector<Turnier> turniere)
{
    Veranstaltung v;
    v.datumVon = v.datumBis = kTag;
    v.regelwerk.tso = "2027";
    v.flaechen = {{1, "A", "", 0, 0, "", 0}, {2, "B", "", 0, 0, "", 0}};
    v.turniere = std::move(turniere);
    v.wertungsrichter = {richter(1, "Anna Ahorn", {"WR-A-Std", "WR-A-Lat"}, "TSC Eins", "TBW"), richter(2, "Bernd Birke", {"WR-C"}, "TSC Zwei", "HTV"),
                         richter(3, "Clara Castanie", {"WR-S-Std"}, "TSC Drei", "NTV")};
    return v;
}
S urteil(const Veranstaltung &v, const Turnier &t, const Lizenzen &l) { return beurteileWrLizenz(lizenzbedarf(v, t), l).stufe; }
QString texte(const Eignung &e)
{
    QStringList l;
    for (const auto &b : e.befunde)
        l << QString::fromStdString(b.text);
    return l.join(QStringLiteral(" | "));
}

} // namespace

class TstPersonalplan : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    // TSO K 1, Zeilen „Paare“ und „Solo, Synchro Duo“.
    void lizenzPaartanz()
    {
        const Veranstaltung v = veranstaltung({});
        const auto u = [&](const char *klasse, const char *art, const Lizenzen &l) { return urteil(v, turnier(1, klasse, art), l); };
        for (const char *k : {"E", "D", "C"}) {
            QCOMPARE(u(k, "Standard", {"WR-C"}), S::Passt);
            QCOMPARE(u(k, "Kombination", {"WR-C"}), S::Passt);
        }
        for (const char *k : {"B", "A"}) {
            QCOMPARE(u(k, "Standard", {"WR-C"}), S::Nein);
            QCOMPARE(u(k, "Standard", {"WR-A-Std"}), S::Passt);
            QCOMPARE(u(k, "Latein", {"WR-A-Std"}), S::Nein);      // falsche Turnierart
            QCOMPARE(u(k, "Latein", {"WR-C", "WR-A-Std"}), S::Nein);
            QCOMPARE(u(k, "Kombination", {"WR-A-Std"}), S::Nein); // braucht beide
            QCOMPARE(u(k, "Kombination", {"WR-A-Std", "WR-S-Lat"}), S::Passt);
        }
        QCOMPARE(u("S", "Standard", {"WR-A-Std"}), S::Nein);
        QCOMPARE(u("S", "Standard", {"WR-S-Std"}), S::Passt);
        QCOMPARE(u("S", "Standard", {"WR-S-RL-Std"}), S::Passt);
        QCOMPARE(u("A/S", "Standard", {"WR-A-Std"}), S::Nein); // die höhere Klasse zählt
        QCOMPARE(u("C", "Standard", {}), S::Nein);
        QCOMPARE(u("C", "Standard", {"TL"}), S::Nein);
        QCOMPARE(u("B", "Standard", {"WR-B-Std"}), S::Klaeren); // B und D kennt K 1 nicht mehr
        QCOMPARE(u("C", "Standard", {"WR-B-Std"}), S::Passt);
        QCOMPARE(u("D", "Standard", {"WR-D"}), S::Klaeren);
        QCOMPARE(u("?", "Standard", {"WR-A-Std"}), S::Klaeren);
        QCOMPARE(u("?", "Standard", {"WR-S-Std"}), S::Passt);
        Turnier solo = turnier(1, "S");
        solo.wettbewerbsart = "Solo";
        QCOMPARE(urteil(v, solo, {"WR-A-Std"}), S::Passt);
        // Ohne Klasse gilt die höchste der Startgruppe.
        Turnier junioren = turnier(1, "");
        junioren.startgruppe = "Junioren II";
        QCOMPARE(urteil(v, junioren, {"WR-C"}), S::Nein);
        QCOMPARE(urteil(v, junioren, {"WR-A-Std"}), S::Passt);
    }

    // Ohne Uhrzeiten darf ein zweiter Einsatz am selben Tag nicht als geprüft gelten.
    void ohneUhrzeit()
    {
        Turnier a = turnier(1), b = turnier(2, "A", "Standard", 2);
        a.uhrzeit = b.uhrzeit = "";
        a.wertungsrichterIds = {1};
        Veranstaltung v = veranstaltung({a, b});
        QCOMPARE(Personalplan(v).pruefe(v.turniere[1], Planrolle::Wertungsrichter, 1).stufe(Eignungsbefund::Art::Zeit), S::Klaeren);
        v.turniere[0].wertungsrichterIds.clear();
        QCOMPARE(Personalplan(v).pruefe(v.turniere[1], Planrolle::Wertungsrichter, 1).stufe(Eignungsbefund::Art::Zeit), S::Passt);
    }

    void lizenzNominierung()
    {
        const Veranstaltung v = veranstaltung({});
        const auto u = [&](const char *form, const Lizenzen &l) { return urteil(v, turnier(1, "S", "Standard", 1, form), l); };
        QCOMPARE(u("RLT", {"WR-S-Std"}), S::Nein);
        QCOMPARE(u("RLT", {"WR-S-RL-Std"}), S::Passt);
        QCOMPARE(u("RLT", {"WR-S-RL-Lat", "WR-S-Std"}), S::Nein);
        QCOMPARE(u("DM", {"WR-S-DM-Std"}), S::Passt);
        QCOMPARE(u("DM", {"WR-S-RL-Std"}), S::Klaeren);
        QCOMPARE(u("LM", {"WR-S-Std"}), S::Passt);
    }

    void lizenzFormationUndJmc()
    {
        const Veranstaltung v = veranstaltung({});
        Turnier t = turnier(1, "Regionalliga", "Latein");
        t.wettbewerbsart = "Formation";
        QCOMPARE(urteil(v, t, {"WR-F2"}), S::Passt);
        QCOMPARE(urteil(v, t, {"WR-S-Lat"}), S::Nein); // Paartanzlizenz gilt nicht für Formationen
        t.startklasse = "1. Bundesliga";
        QCOMPARE(urteil(v, t, {"WR-F2"}), S::Nein);
        QCOMPARE(urteil(v, t, {"WR-F1"}), S::Passt);
        QCOMPARE(urteil(v, t, {"WR-F-BL"}), S::Passt);
        t.wettbewerbsart = "Solo-Formation";
        t.startklasse = "Landesliga";
        QCOMPARE(urteil(v, t, {"WR-F2"}), S::Nein);
        t.wettbewerbsart = "FormationJMC";
        t.turnierart = "JMC";
        QCOMPARE(urteil(v, t, {"WR-J2"}), S::Nein);
        QCOMPARE(urteil(v, t, {"WR-J1"}), S::Passt);
        QCOMPARE(leitungslizenz(t), std::string("TL-JMC"));
        t.wettbewerbsart = "Duo";
        QCOMPARE(urteil(v, t, {"WR-J2"}), S::Passt);
        QCOMPARE(leitungslizenz(turnier(1)), std::string("TL"));
    }

    void herkunftDerLizenz()
    {
        Veranstaltung v = veranstaltung({turnier(1)});
        const Turnier &t = v.turniere[0];
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 1).stufe(), S::Passt);
        v.wertungsrichter[0].esvLizenzen.jahr = 2026; // Vorjahr: nur noch ein Anhalt
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 1).stufe(), S::Klaeren);
        // … es sei denn, der örtliche Bestand kennt das richtige Jahr.
        Lizenzquellen q;
        q.esv = [](const std::string &id, int jahr) { return id == "DE100000001" ? EsvLizenzstand{{"WR-S-Std"}, "2027-03-01", jahr, false} : EsvLizenzstand{}; };
        QCOMPARE(Personalplan(v, q).pruefe(t, Planrolle::Wertungsrichter, 1).stufe(), S::Passt);
        v.wertungsrichter[0].esvLizenzen = {};
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 1).stufe(), S::Klaeren);
        v.wertungsrichter[0].esvLizenzen = {{}, "2027-03-01", 2027, true};
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 1).stufe(), S::Nein);
        v.wertungsrichter[0].verbandsId.clear();
        v.wertungsrichter[0].verein.nation = "DEN";
        const Eignung e = Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 1);
        QCOMPARE(e.stufe(), S::Klaeren);
        QVERIFY2(texte(e).contains(QStringLiteral("D 9.6")), qPrintable(texte(e)));

        Funktionaer f;
        f.id = 7;
        f.name = "Theo Tanne";
        f.verbandsId = "DE100000077";
        f.esvLizenzen = {{"WR-C"}, "2027-03-01", 2027, false};
        v.funktionaere = {f};
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Turnierleiter, 7).stufe(), S::Nein);
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Protokoll, 7).stufe(), S::Passt); // ohne Lizenz
        v.funktionaere[0].esvLizenzen.lizenzen = {"TL"};
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Beisitzer, 7).stufe(), S::Passt);
    }

    void verfuegbarkeit()
    {
        Veranstaltung v = veranstaltung({turnier(1)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        const Turnier &t = v.turniere[0];
        auto &l = v.wertungsrichter[0].verfuegbar;
        const auto stufe = [&] { return Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 1).stufe(); };
        setzeVerfuegbarkeit(l, {kTag, false, "10:00", "22:00"});
        QCOMPARE(stufe(), S::Passt);
        setzeVerfuegbarkeit(l, {kTag, false, "10:01", ""});
        QCOMPARE(l.size(), std::size_t(1));
        QCOMPARE(stufe(), S::Nein);
        setzeVerfuegbarkeit(l, {kTag, false, "", "10:15"});
        QCOMPARE(stufe(), S::Nein);
        setzeVerfuegbarkeit(l, {kTag, false, "09:00", "01:00"}); // über Mitternacht
        QCOMPARE(stufe(), S::Passt);
        setzeVerfuegbarkeit(l, {kTag, true, "", ""});
        QCOMPARE(stufe(), S::Nein);
        entferneVerfuegbarkeit(l, kTag);
        setzeVerfuegbarkeit(l, {"2027-03-14", false, "", ""}); // nur ein anderer Tag angegeben
        QCOMPARE(stufe(), S::Klaeren);
        l.clear();
        checkeWrEin(v, 1, kTag, WrAnwesenheit::Abgemeldet);
        // Der Check-in führt nur Eingesetzte; ein Vermerk gilt aber für jeden.
        v.wrCheckin = {{1, kTag, WrAnwesenheit::Abgemeldet, {}}};
        QCOMPARE(stufe(), S::Nein);
        v.wrCheckin.clear();
        // Dieselbe Person steht auch in der Turnierleitung und hat dort abgesagt.
        Funktionaer f;
        f.id = 1;
        f.name = "Anna Ahorn";
        f.verfuegbar = {{kTag, true, "", ""}};
        v.funktionaere = {f};
        QCOMPARE(stufe(), S::Nein);
    }

    void gleichzeitig()
    {
        Veranstaltung v = veranstaltung({turnier(1), turnier(2, "A", "Standard", 2), turnier(3, "A", "Standard", 1)});
        v.turniere[2].uhrzeit = "10:30";
        v.turniere[1].wertungsrichterIds = {1};
        // Noch kein Zeitplan: nur Verdacht.
        QCOMPARE(Personalplan(v).pruefe(v.turniere[0], Planrolle::Wertungsrichter, 1).stufe(), S::Klaeren);
        QVERIFY(Personalplan(v).zeit(1)->geschaetzt);
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(planeTurnierEin(v, 2, kTag, 2));
        const Eignung e = Personalplan(v).pruefe(v.turniere[0], Planrolle::Wertungsrichter, 1);
        QCOMPARE(e.stufe(), S::Nein);
        QCOMPARE(e.einsaetze, 1);
        QVERIFY2(texte(e).contains(QStringLiteral("Turnier 2")), qPrintable(texte(e)));
        // Nacheinander auf derselben Fläche, auch mit verschränkten Runden: möglich.
        QVERIFY(planeTurnierEin(v, 3, kTag, 1));
        v.turniere[1].wertungsrichterIds = {};
        v.turniere[2].wertungsrichterIds = {1};
        QCOMPARE(Personalplan(v).pruefe(v.turniere[0], Planrolle::Wertungsrichter, 1).stufe(), S::Passt);
        // Turnierleiter auf der anderen Fläche: derselbe Mensch, andere Liste.
        v.turniere[2].wertungsrichterIds = {};
        Funktionaer f;
        f.id = 9;
        f.name = "anna ahorn";
        v.funktionaere = {f};
        v.turniere[1].rollen.turnierleiterId = 9;
        QCOMPARE(Personalplan(v).pruefe(v.turniere[0], Planrolle::Wertungsrichter, 1).stufe(), S::Nein);
        v.turniere[1].ablauf.zustand = Ablaufzustand::Ausgefallen;
        QCOMPARE(Personalplan(v).pruefe(v.turniere[0], Planrolle::Wertungsrichter, 1).stufe(), S::Passt);
    }

    void verspaetungVerschiebtEinsatz()
    {
        Veranstaltung v = veranstaltung({turnier(1)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        const auto plan = einsatzzeiten(v);
        const auto spaet = einsatzzeiten(v, kTag + "T11:00:00");
        QCOMPARE(plan[0].runden.front().von, kTag + "T10:00:00");
        QVERIFY(spaet[0].runden.front().von >= kTag + "T11:00:00");
        QVERIFY(plan[0].mitEhrung.size() > plan[0].runden.size());
    }

    void regelnImWertungsgericht()
    {
        Veranstaltung v = veranstaltung({turnier(1)});
        Turnier &t = v.turniere[0];
        v.wertungsrichter.push_back(richter(4, "Dora Douglasie", {"WR-A-Std"}, "TSC Eins", "TBW"));
        t.wertungsrichterIds = {1};
        QCOMPARE(besetzungssoll(v, t), 5);
        // D 8.3.3: ab fünf genau einmal zwei eines Vereins …
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 4).stufe(), S::Klaeren);
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 4, 1).stufe(), S::Passt); // tritt an ihre Stelle
        // … aber nicht, wenn aus dem Verein jemand startet.
        Starter s;
        s.id = 1001;
        s.partner = {"Bernd", "Birke", "", ""};
        s.verein.name = "TSC Eins";
        v.starter = {s};
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 4).stufe(), S::Nein);
        // D 11.10: Bernd Birke tanzt am selben Tag.
        t.startklasse = "C";
        const Eignung e = Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 2);
        QVERIFY2(e.stufe() == S::Nein && texte(e).contains(QStringLiteral("D 11.10")), qPrintable(texte(e)));
        // Breitensport (Anhang 8 I): dieselben Fälle nur als Hinweis, die Lizenz ist nur empfohlen.
        Turnier bsw = t;
        bsw.turnierform = "BSW";
        v.wertungsrichter[1].esvLizenzen.lizenzen.clear();
        for (int id : {2, 4}) {
            const Eignung b = Personalplan(v).pruefe(bsw, Planrolle::Wertungsrichter, id);
            QVERIFY2(b.stufe() == S::Klaeren && !texte(b).contains(QStringLiteral("TSO")), qPrintable(texte(b)));
        }
        QVERIFY(texte(Personalplan(v).pruefe(bsw, Planrolle::Wertungsrichter, 2)).contains(QStringLiteral("nur empfohlen")));
        v.wertungsrichter[1].esvLizenzen.lizenzen = {"WR-C"};
        // D 8.3.1: vergebene Turniere je Landesverband nur einer.
        v.starter.clear();
        t.turnierform = "RLT";
        v.wertungsrichter[3].esvLizenzen.lizenzen = {"WR-S-RL-Std"};
        v.wertungsrichter[3].verein.name = "TSC Vier";
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 4).stufe(), S::Nein);
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 4, 1).stufe(), S::Passt);
    }

    // Derselbe Verein in anderer Schreibweise: klären statt „passt“. Befund BC-08 vom 2026-12-31.
    // R2-GV-5: Sammelersatz für den Tag als Vorschau; Begonnenes und Gesperrtes bleibt, Verstöße und Doppeleinsätze werden genannt.
    void sammelersatz()
    {
        Veranstaltung v = veranstaltung({turnier(1), turnier(2), turnier(3), turnier(4), turnier(5)});
        v.turniere[1].flaecheId = 2; // gleichzeitig mit Turnier 1
        for (Turnier &t : v.turniere)
            t.wertungsrichterIds = {1};
        v.turniere.push_back(turnier(6));
        v.turniere[5].wertungsrichterIds = {1};
        v.turniere[5].ablauf.zustand = Ablaufzustand::Abgeschlossen; // vorbei: wird nicht genannt
        v.turniere[2].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[2].ablauf.runde = 0;
        v.turniere[2].ablauf.schritt = Ablaufschritt::Wertung;
        v.turniere[2].runden.emplace_back();
        v.turniere[4].wertungsrichterIds = {1, 3};
        const auto l = planeSammelersatz(v, kTag, 1, 3, [](int id) { return id == 4 ? std::string("AP2") : std::string(); });
        using St = Ersatzzeile::Stand;
        QCOMPARE(l.size(), size_t(5));
        QCOMPARE(l[0].stand, St::Uebernehmen);
        QCOMPARE(l[1].stand, St::Uebernehmen);
        QCOMPARE(l[2].stand, St::Begonnen);
        QVERIFY(l[3].stand == St::Gesperrt && l[3].rechner == "AP2");
        QCOMPARE(l[4].stand, St::SchonImGericht);
        QVERIFY(!l[0].bedenken.empty() && !l[1].bedenken.empty()); // zwei Flächen zur selben Zeit
        QCOMPARE(v.turniere[0].wertungsrichterIds, (std::vector<int>{1})); // nur Vorschau
        // Verstoß gegen das Wertungsgericht (D 8.3.1, wie beim Ersatz im Turnier)
        v.turniere[0].turnierform = "DM";
        v.turniere[0].wertungsrichterIds = {1, 2};
        v.wertungsrichter[2].verein.nation = "GER";
        v.wertungsrichter[2].verein.ltv = "TBW"; // wie Nr. 1
        const auto m = planeSammelersatz(v, kTag, 2, 3);
        QString gesagt;
        for (const std::string &x : m.at(0).bedenken)
            gesagt += QString::fromStdString(x) + QStringLiteral(" | ");
        QVERIFY2(gesagt.contains(QStringLiteral("Landesverband TBW")), qPrintable(gesagt));
        QVERIFY(planeSammelersatz(v, "2027-01-01", 1, 3).empty());
    }

    // R4-BC-1: Wer wertet und zugleich leitet, stand weder in der Prüfung vor dem Start noch beim Ersatz noch im Turnierbericht.
    void wertetUndLeitetZugleich()
    {
        Veranstaltung v = veranstaltung({turnier(1)});
        Turnier &t = v.turniere[0];
        t.wertungsrichterIds = {1, 2};
        v.funktionaere.clear();
        Funktionaer f;
        f.id = 50;
        f.name = v.wertungsrichter[2].name; // Nr. 3 wertet hier noch nicht
        f.verbandsId = v.wertungsrichter[2].verbandsId;
        v.funktionaere.push_back(f);
        const Ablaufkontext k;
        const auto genannt = [](const std::vector<std::string> &l) {
            return std::any_of(l.begin(), l.end(), [](const std::string &x) { return x.find("leitet es zugleich") != std::string::npos; });
        };
        const auto vorStart = [&] {
            std::vector<std::string> l;
            for (const Starthinweis &h : starthinweise(v, t, k))
                if (h.schwere == Pruefhinweis::Schwere::Warnung) // sperrt nicht
                    l.push_back(h.text);
            return genannt(l);
        };
        const auto warnung = [&] {
            const auto l = startwarnungen(v, t, k);
            return std::any_of(l.begin(), l.end(), [](const Startwarnung &w) { return w.text.find("leitet es zugleich") != std::string::npos; });
        };
        for (const char *rolle : {"Turnierleiter", "Beisitzer", "Chairperson"}) {
            t.rollen = {};
            if (rolle[0] == 'T')
                t.rollen.turnierleiterId = 50;
            else if (rolle[0] == 'B')
                t.rollen.beisitzerIds = {50};
            else
                t.rollen.chairmanId = 50;
            t.wertungsrichterIds = {1, 2};
            QVERIFY(!vorStart() && !warnung());
            const auto ersatz = verstoesseNachErsatz(v, t, k, 2, 3); // Nr. 3 soll einspringen
            QVERIFY(genannt(ersatz) && !genannt(verstoesseNachErsatz(v, t, k, 2, 4)));
            const auto sammel = planeSammelersatz(v, kTag, 2, 3);
            QCOMPARE(sammel.size(), size_t(1));
            QVERIFY(genannt(sammel[0].bedenken));
            t.wertungsrichterIds = {1, 3};
            QVERIFY(vorStart() && warnung());
            const auto l = doppelrollenHinweise(v, t);
            QVERIFY(l.size() == 1 && l[0].find(rolle) != std::string::npos && l[0].find("TSO") == std::string::npos);
            QVERIFY(!genannt(verstoesseNachErsatz(v, t, k, 1, 4))); // bestand schon vorher
        }
        // Protokoll und Musik sind keine Leitung; ein Namensvetter mit anderer Nummer ist eine andere Person.
        t.rollen = {0, {}, {50}, 0, {50}};
        QVERIFY(!vorStart());
        t.rollen = {50, {}, {}, 0, {}};
        v.wertungsrichter[2].verbandsId = "DE100000001";
        v.funktionaere[0].verbandsId = "DE100000002";
        QVERIFY(!vorStart());
        v.funktionaere[0].verbandsId.clear();
        QVERIFY(vorStart());
        // Gewertet: ein Vermerk im Turnierbericht, nicht doppelt.
        t.runden.emplace_back();
        t.runden[0].erfassteZettel.push_back({});
        t.runden[0].wertungsrichterIds = t.wertungsrichterIds;
        for (int i = 0; i < 2; ++i)
            vermerkeAbweichendeWrZahl(v, t, k, "2027-03-13T10:00:00");
        QCOMPARE(std::count_if(t.ablauf.vermerke.begin(), t.ablauf.vermerke.end(), [](const auto &x) { return x.text.find("leitet es zugleich") != std::string::npos; }), 1);
    }

    void vereinInAndererSchreibweise()
    {
        Veranstaltung v = veranstaltung({turnier(1)});
        Turnier &t = v.turniere[0];
        t.wertungsrichterIds = {1};
        v.wertungsrichter.push_back(richter(4, "Dora Douglasie", {"WR-A-Std"}, "TSC Eins e.V.", v.wertungsrichter[0].verein.ltv.c_str()));
        const Eignung e = Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 4);
        QVERIFY2(e.stufe() == S::Klaeren && texte(e).contains(QStringLiteral("anderer Schreibweise")), qPrintable(texte(e)));
        v.wertungsrichter[3].verein.ltv = "Anderer LTV";
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 4).stufe(), S::Passt);
    }

    // Turnierleiter und Beisitzer in einer Person sind erlaubt (TSO D 4.4), also nichts zu klären.
    // Rückmeldung aus der Praxis vom 2027-01-01. Andere Doppelrollen der Leitung bleiben „klären“, Wertung und Leitung „nein“.
    void turnierleiterIstBeisitzer()
    {
        Veranstaltung v = veranstaltung({turnier(1)});
        Funktionaer f;
        f.id = 7;
        f.name = "Theo Tanne";
        f.verbandsId = "DE100000077";
        f.esvLizenzen = {{"TL"}, "2027-03-01", 2027, false};
        v.funktionaere = {f};
        Turnier &t = v.turniere[0];
        t.rollen.turnierleiterId = 7;
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Beisitzer, 7).stufe(), S::Passt);
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Protokoll, 7).stufe(), S::Klaeren);
        t.rollen.beisitzerIds = {7};
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Turnierleiter, 7).stufe(), S::Passt);
        const auto b = Personalplan(v).besetzung(t);
        QCOMPARE(b.klaeren, 0);
        QCOMPARE(b.nein, 0);
        t.rollen.protokollIds = {7}; // die dritte Aufgabe wird wieder nachgefragt
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Beisitzer, 7).stufe(), S::Klaeren);
        t.rollen.protokollIds.clear();
        v.wertungsrichter[0].name = f.name;
        v.wertungsrichter[0].verbandsId = f.verbandsId;
        QCOMPARE(Personalplan(v).pruefe(t, Planrolle::Wertungsrichter, 1).stufe(), S::Nein);
    }

    // Turnierleitung in andere Turniere kopieren, wie die Wertungsrichter. Rückmeldung aus der Praxis vom 2027-01-01.
    void turnierleitungKopieren()
    {
        Veranstaltung v = veranstaltung({turnier(1), turnier(2), turnier(3), turnier(4), turnier(5)});
        v.turniere[0].rollen = {1, {2, 3}, {4, 5}, 6, {7}};
        v.turniere[1].rollen = {8, {8}, {8}, 8, {8}};
        v.turniere[2].zulassung = "WDSF";
        v.turniere[3].verband = "TAF";
        v.turniere[4].rollen.turnierleiterId = 8;
        v.turniere[4].runden.emplace_back();
        v.turniere[4].ablauf.schritt = Ablaufschritt::Wertung;
        QVERIFY(turnierHatBegonnen(v.turniere[4]));
        const Veranstaltung vorher = v;
        const auto rollen = [&v](int i) { return v.turniere[static_cast<std::size_t>(i)].rollen; };

        // Nur die gewählten Rollen, das Ausgangsturnier und ungültige Ziele zählen nicht.
        QCOMPARE(kopiereTurnierleitung(v, 0, {0, 1, -1, 99}, {Planrolle::Turnierleiter, Planrolle::Protokoll}), 1);
        QCOMPARE(rollen(1).turnierleiterId, 1);
        QCOMPARE(rollen(1).protokollIds, (std::vector<int>{4, 5}));
        QCOMPARE(rollen(1).beisitzerIds, std::vector<int>{8});
        QCOMPARE(rollen(1).chairmanId, 8);
        QCOMPARE(rollen(1).musikIds, std::vector<int>{8});

        // Alle Rollen: Jeder Verband bekommt, was er kennt; das begonnene Turnier bleibt (TSO D 2.2).
        v = vorher;
        const std::vector<Planrolle> alle(std::begin(kLeitungsrollen), std::end(kLeitungsrollen));
        QCOMPARE(kopiereTurnierleitung(v, 0, {1, 2, 3, 4}, alle), 3);
        QCOMPARE(rollen(1).turnierleiterId, 1);
        QCOMPARE(rollen(1).beisitzerIds, (std::vector<int>{2, 3}));
        QCOMPARE(rollen(1).chairmanId, 6);
        QCOMPARE(rollen(1).musikIds, std::vector<int>{7});
        QCOMPARE(rollen(2).turnierleiterId, 0); // WDSF: Chairperson statt Turnierleiter und Beisitzer
        QVERIFY(rollen(2).beisitzerIds.empty());
        QCOMPARE(rollen(2).chairmanId, 6);
        QCOMPARE(rollen(2).protokollIds, (std::vector<int>{4, 5}));
        QCOMPARE(rollen(3).turnierleiterId, 1); // TAF: der Supervisor, sonst keine Leitung
        QVERIFY(rollen(3).beisitzerIds.empty());
        QCOMPARE(rollen(3).chairmanId, 0);
        QCOMPARE(rollen(3).musikIds, std::vector<int>{7});
        QCOMPARE(rollen(4).turnierleiterId, 8);
        QVERIFY(rollen(4).beisitzerIds.empty());

        // Eine im Ausgangsturnier unbesetzte Rolle leert das Ziel nicht; nichts zu ändern heißt nichts geändert.
        v.turniere[0].rollen.beisitzerIds.clear();
        QCOMPARE(kopiereTurnierleitung(v, 0, {1}, alle), 0);
        QCOMPARE(rollen(1).beisitzerIds, (std::vector<int>{2, 3}));
        QCOMPARE(kopiereTurnierleitung(v, 9, {1}, alle), 0);
    }

    void vorschlaegeUndBesetzung()
    {
        Veranstaltung v = veranstaltung({turnier(1), turnier(2)});
        v.turniere[1].uhrzeit = "15:00";
        v.turniere[1].wertungsrichterIds = {1};
        const Turnier &t = v.turniere[0];
        auto l = Personalplan(v).kandidaten(t, Planrolle::Wertungsrichter);
        QCOMPARE(l.size(), std::size_t(3));
        QCOMPARE(l[0].personId, 3); // S-Lizenz, noch ohne Einsatz
        QCOMPARE(l[1].personId, 1);
        QCOMPARE(l[2].personId, 2); // C reicht nicht
        v.wrCheckin = {{1, kTag, WrAnwesenheit::Anwesend, {}}};
        QCOMPARE(Personalplan(v).kandidaten(t, Planrolle::Wertungsrichter)[0].personId, 1); // wer schon da ist, zuerst

        v.turniere[0].wertungsrichterIds = wertungsgerichtMit(v, t, 2, 0);
        v.turniere[0].wertungsrichterIds = wertungsgerichtMit(v, t, 1, 0);
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2})); // Reihenfolge der Liste
        const auto b = Personalplan(v).besetzung(t);
        QCOMPARE(b.ist, 2);
        QCOMPARE(b.nein, 1);
        QVERIFY(b.ohneLeitung && !b.vollstaendig());
        Turnier wdsf = t; // dort genügt die Chairperson
        wdsf.zulassung = "WDSF";
        QVERIFY(Personalplan(v).besetzung(wdsf).ohneLeitung);
        wdsf.rollen.chairmanId = 1;
        QVERIFY(!Personalplan(v).besetzung(wdsf).ohneLeitung);
        QCOMPARE(wertungsgerichtMit(v, t, 3, 2), (std::vector<int>{1, 3}));

        Rollen r = rollenMit({}, Planrolle::Beisitzer, 5, 0);
        r = rollenMit(r, Planrolle::Beisitzer, 6, 0);
        QCOMPARE(r.beisitzerIds, (std::vector<int>{5, 6}));
        QCOMPARE(rollenMit(r, Planrolle::Beisitzer, 7, 5).beisitzerIds, (std::vector<int>{7, 6}));
        QCOMPARE(rollenMit(r, Planrolle::Beisitzer, 6, 5).beisitzerIds, (std::vector<int>{6}));
        QCOMPARE(rollenMit(r, Planrolle::Beisitzer, 0, 5).beisitzerIds, (std::vector<int>{6}));
    }

    void speichern()
    {
        Veranstaltung v = veranstaltung({turnier(1)});
        v.wertungsrichter[0].verfuegbar = {{kTag, false, "09:00", "18:30"}, {"2027-03-14", true, "", ""}};
        Funktionaer f;
        f.id = 1;
        f.name = "Theo Tanne";
        f.verfuegbar = {{kTag, false, "", "14:00"}};
        v.funktionaere = {f};
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QVERIFY(w.wertungsrichter[0].verfuegbar == v.wertungsrichter[0].verfuegbar);
        QVERIFY(w.wertungsrichter[1].verfuegbar.empty());
        QVERIFY(w.funktionaere[0].verfuegbar == v.funktionaere[0].verfuegbar);
    }
};

QTEST_GUILESS_MAIN(TstPersonalplan)
#include "tst_personalplan.moc"
