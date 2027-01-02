#include "demoturnier.h"

#include "ablaufseite.h"
#include "ajsdialog.h"
#include "seiten.h"

#include "kern/aufstellung.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/solofinale.h"
#include "kern/checkin.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QUuid>

#include <algorithm>
#include <set>

namespace tz {

namespace {

std::string iso(const QDateTime &d)
{
    return d.toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss")).toStdString();
}

QDateTime zeit(const std::string &s)
{
    return QDateTime::fromString(QString::fromStdString(s), Qt::ISODate);
}

// --- Stammdaten (alles erfunden) ---------------------------------------------

const char *const kVornamenM[] = {"Lukas", "Jonas", "Felix", "David", "Tim", "Paul", "Moritz", "Niklas", "Erik", "Jan",
                                  "Ben", "Max", "Simon", "Fabian", "Julian", "Philipp", "Tobias", "Daniel", "Marco",
                                  "Leon", "Noah", "Elias", "Jakob", "Anton", "Emil", "Oskar", "Henri", "Mats", "Theo"};
const char *const kVornamenW[] = {"Mia", "Lea", "Sophie", "Emma", "Hannah", "Clara", "Lina", "Ida", "Nora", "Marie",
                                  "Lotta", "Frieda", "Anna", "Laura", "Julia", "Sarah", "Katharina", "Lisa", "Johanna",
                                  "Pia", "Greta", "Ella", "Paula", "Amelie", "Carla", "Helena", "Jule", "Merle", "Romy",
                                  "Svenja", "Tessa"};
const char *const kNachnamen[] = {"Berger", "Keller", "Brandner", "Sommer", "Albrecht", "Winter", "Frank", "Roth",
                                  "Seidel", "Wolff", "Arnold", "Pohl", "Vogt", "Hartmann", "Lorenz", "Kraus", "Peters",
                                  "Engel", "Schuster", "Baumann", "Fuchs", "Kaiser", "Graf", "Busch", "Lindner", "Brandt",
                                  "Ostermann", "Weidemann", "Haas", "Kühl", "Albers", "Dietrich", "Ebert", "Falk",
                                  "Gerlach", "Heinze", "Jansen", "Krämer", "Lehmann", "Marx", "Neumann"};
const char *const kVereine[][2] = {{"TSC Blau-Gold Musterstadt", "LTV Nord"},  {"TC Rot-Weiß Beispielhausen", "LTV Nord"},
                                   {"Tanzsportclub Am See", "LTV Süd"},        {"Grün-Gold-Club Nordheim", "LTV Nord"},
                                   {"TSZ Weststadt", "LTV West"},              {"Casino Blau-Weiß Lindenau", "LTV West"},
                                   {"TSG Waldrand", "LTV Süd"},                {"Tanzkreis Bergdorf", "LTV Süd"},
                                   {"TSC Rheinufer", "LTV West"},              {"Tanzclub Südstadt", "LTV Süd"},
                                   {"TC Grün-Weiß Talheim", "LTV Nord"},       {"Schwarz-Silber Hafenstadt", "LTV Nord"}};

// International: je Nation eigene Namen, damit Listen und Flaggen stimmig aussehen.
struct Nation {
    const char *kuerzel, *land;
    const char *vornamenM[4], *vornamenW[4], *nachnamen[5];
};
const Nation kNationen[] = {
    {"GER", "Germany", {"Lennart", "Fabio", "Kilian", "Jannis"}, {"Alina", "Mara", "Finja", "Ronja"}, {"Hagemann", "Thiel", "Brückner", "Nolte", "Reuter"}},
    {"ITA", "Italy", {"Matteo", "Luca", "Davide", "Simone"}, {"Giulia", "Chiara", "Elisa", "Sofia"}, {"Bellini", "Conti", "Ferrante", "Moretti", "Riva"}},
    {"POL", "Poland", {"Jakub", "Mateusz", "Kacper", "Piotr"}, {"Zofia", "Maja", "Oliwia", "Natalia"}, {"Kowalczyk", "Zielinski", "Wrona", "Mazur", "Sikora"}},
    {"FRA", "France", {"Louis", "Hugo", "Baptiste", "Clément"}, {"Camille", "Manon", "Léa", "Inès"}, {"Marchand", "Lefèvre", "Girard", "Roussel", "Perrin"}},
    {"ESP", "Spain", {"Álvaro", "Pablo", "Sergio", "Iván"}, {"Lucía", "Paula", "Carmen", "Marta"}, {"Navarro", "Ortega", "Vidal", "Serrano", "Cano"}},
    {"NED", "Netherlands", {"Daan", "Sem", "Bram", "Thijs"}, {"Sanne", "Fleur", "Lotte", "Femke"}, {"de Wit", "Bakker", "Visser", "Mulder", "Bos"}},
    {"CZE", "Czechia", {"Jan", "Tomáš", "Ondřej", "Filip"}, {"Tereza", "Eliška", "Adéla", "Klára"}, {"Novotný", "Dvořák", "Marek", "Pokorný", "Kolář"}},
    {"DEN", "Denmark", {"Mads", "Emil", "Rasmus", "Mikkel"}, {"Freja", "Ida", "Signe", "Astrid"}, {"Holm", "Lund", "Dahl", "Bech", "Krogh"}},
    {"AUT", "Austria", {"Florian", "Lorenz", "Valentin", "Jonas"}, {"Lena", "Marlene", "Theresa", "Magdalena"}, {"Gruber", "Steiner", "Leitner", "Wimmer", "Auer"}},
    {"LTU", "Lithuania", {"Lukas", "Matas", "Dominykas", "Tomas"}, {"Gabija", "Emilija", "Ugnė", "Kotryna"}, {"Kazlauskas", "Petrauskas", "Jankauskas", "Butkus", "Vaitkus"}},
    {"HUN", "Hungary", {"Bence", "Máté", "Ádám", "Dániel"}, {"Hanna", "Luca", "Réka", "Dóra"}, {"Szabó", "Fekete", "Molnár", "Lakatos", "Bodnár"}},
    {"SLO", "Slovenia", {"Luka", "Žan", "Nejc", "Tilen"}, {"Eva", "Nika", "Zala", "Ana"}, {"Kovačič", "Zupan", "Vidmar", "Kralj", "Hribar"}}};

struct Bau {
    Veranstaltung v;
    int paar = 0;  // laufende Nummer für die Namen
    int wdsf = 0;

    int naechsteNummer = 1;

    int neuesPaar()
    {
        Starter s;
        s.id = naechsteId(v.starter);
        const int n = paar++;
        s.partner.vorname = kVornamenM[n % std::size(kVornamenM)];
        s.partner.nachname = kNachnamen[(n * 7 + 3) % std::size(kNachnamen)];
        s.partnerin.vorname = kVornamenW[(n * 5 + 1) % std::size(kVornamenW)];
        s.partnerin.nachname = kNachnamen[(n * 11 + 17) % std::size(kNachnamen)];
        const auto &verein = kVereine[(n * n + n / 3) % std::size(kVereine)];
        s.verein = {verein[0], verein[1], "GER"};
        s.globaleNummer = naechsteNummer++;
        v.starter.push_back(s);
        return s.id;
    }
    int neuesWdsfPaar()
    {
        Starter s;
        s.id = naechsteId(v.starter);
        const int n = wdsf++;
        const Nation &land = kNationen[(n * 5 + n / 12) % std::size(kNationen)];
        const int k = n / static_cast<int>(std::size(kNationen));
        s.partner.vorname = land.vornamenM[(n + k) % 4];
        s.partner.nachname = land.nachnamen[(n + 2 * k) % 5];
        s.partnerin.vorname = land.vornamenW[(n + 3 * k + 1) % 4];
        s.partnerin.nachname = land.nachnamen[(n + 3 * k + 2) % 5];
        s.verein = {land.land, {}, land.kuerzel};
        s.partner.wdsfId = std::to_string(10100000 + 137 * n);
        s.partnerin.wdsfId = std::to_string(10200000 + 151 * n);
        s.globaleNummer = naechsteNummer++;
        v.starter.push_back(s);
        return s.id;
    }
    int neuesTeam(const std::string &name, const std::string &verein, const std::string &nation,
                  const std::string &trainer, const std::string &thema)
    {
        Starter s;
        s.id = naechsteId(v.starter);
        s.art = StarterArt::Team;
        s.teamname = name;
        s.trainer = trainer;
        s.musikthema = thema;
        s.verein = {verein, {}, nation};
        // Acht Paare und vier Ersatzleute
        const auto land = std::ranges::find(kNationen, std::string_view(nation), [](const Nation &n) { return std::string_view(n.kuerzel); });
        for (int i = 0; i < 20 && land != std::end(kNationen); ++i) {
            const bool herr = i % 2 == 0;
            const int k = i / 2;
            Aktiver a;
            a.person.vorname = (herr ? land->vornamenM : land->vornamenW)[k % 4];
            a.person.nachname = land->nachnamen[(k + k / 4 + (herr ? 0 : 2)) % 5];
            a.person.wdsfId = std::to_string(10300000 + 100 * s.id + i);
            a.geschlecht = herr ? "m" : "w";
            a.nationalitaet = nation;
            a.startet = i < 16;
            a.vonHand = true;
            s.aufstellung.push_back(a);
        }
        s.globaleNummer = naechsteNummer++;
        v.starter.push_back(s);
        return s.id;
    }

    Turnier &turnier(const char *art, const char *form, const char *gruppe, const char *klasse, const char *turnierart,
                     std::vector<std::string> taenze, int flaeche, std::vector<int> wr)
    {
        Turnier t;
        t.id = naechsteId(v.turniere);
        t.wettbewerbsart = art;
        t.turnierform = form;
        t.startgruppe = gruppe;
        t.startklasse = klasse;
        t.turnierart = turnierart;
        t.taenze = std::move(taenze);
        t.datum = v.datumVon;
        t.flaecheId = flaeche;
        t.wertungsrichterIds = std::move(wr);
        const bool wdsf = std::string_view(form).starts_with("WDSF");
        t.zulassung = wdsf ? "WDSF" : "offen";
        t.turnierNummer = std::to_string((wdsf ? 91000 : 52000) + 10 * t.id);
        t.rollen.turnierleiterId = wdsf ? 5 : 1;
        t.rollen.beisitzerIds = {wdsf ? 6 : 2};
        t.rollen.protokollIds = {3};
        t.rollen.chairmanId = wdsf ? 4 : 0;
        if (!wdsf) {
            t.startgeld = 1500;
            t.nachmeldezuschlag = 500;
        }
        v.turniere.push_back(std::move(t));
        return v.turniere.back();
    }
    void melde(Turnier &t, int starterId)
    {
        Meldung &m = tz::melde(v, t, starterId);
        if (const Starter *s = findeStarter(v, starterId); s && s->art == StarterArt::Team) {
            std::vector<std::string> ersatz;
            for (const Aktiver &a : s->aufstellung)
                if (!a.startet)
                    ersatz.push_back(aktivenschluessel(a));
            meldeErsatz(t, *s, ersatz);
        }
        m.meldedatum = QDate::fromString(QString::fromStdString(v.datumVon), Qt::ISODate).addDays(-9 - starterId % 12).toString(Qt::ISODate).toStdString();
    }
    void meldePaare(Turnier &t, int anzahl)
    {
        for (int i = 0; i < anzahl; ++i)
            melde(t, t.zulassung == "WDSF" ? neuesWdsfPaar() : neuesPaar());
    }
};

const std::vector<std::string> kStandard = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
const std::vector<std::string> kLatein = {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};

std::vector<std::string> zehnTaenze()
{
    std::vector<std::string> alle = kStandard;
    alle.insert(alle.end(), kLatein.begin(), kLatein.end());
    return alle;
}

// IDs der Turniere, an denen die Uhr ausgerichtet wird (siehe demoturnier.h).
struct Demoturniere {
    int ankerA = 0, ankerB = 0;
    std::vector<int> flaecheA, flaecheB; // in Tanzfolge, nur führende Turniere
};

Bau baueStammdaten(const QDate &tag, Demoturniere &ids)
{
    Bau b;
    Veranstaltung &v = b.v;
    v.kennung = v.heatdraw.fuer = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(); // geht nicht von selbst an HeatDraw
    v.titel = "Test: Demo-Turniertag";
    v.datumVon = v.datumBis = tag.toString(Qt::ISODate).toStdString();
    // Kombinierte Turniere und Solo-Formationen gibt es erst in der TSO 2027, die absolute
    // Wertung in den WDSF-Regeln 2027: die Fassungen sind hier fest, nicht aus dem Datum.
    v.regelwerk.tso = "2027";
    v.regelwerk.wdsf = "2027";
    v.turnierstaette = {"Sporthalle am Lindenpark", "Lindenallee 12", "12345", "Musterstadt"};
    v.veranstalter = {"TSC Blau-Gold Musterstadt", "LTV Nord", "GER"};
    v.ausrichter = v.veranstalter;
    v.startnummernModus = StartnummernModus::Einheitlich;
    v.flaechen = {{1, "A", "Parkett", 18, 14, "Große Halle", 8}, {2, "B", "Parkett", 20, 14, "Große Halle", 8}};

    const char *const offizielle[][3] = {{"Turnierleiter", "Gerd Sommerfeld", "TSC Rheinufer"},
                                         {"Beisitzer", "Karin Wendt", "Tanzclub Südstadt"},
                                         {"Protokoll", "Bernd Ahlers", "TSC Blau-Gold Musterstadt"},
                                         {"Chairperson", "Ingrid Vossberg", "Tanzkreis Bergdorf"},
                                         {"Turnierleiter", "Rolf Mertens", "TSZ Weststadt"},
                                         {"Beisitzer", "Heike Tannert", "Grün-Gold-Club Nordheim"}};
    for (const auto &o : offizielle) {
        Funktionaer f;
        f.id = naechsteId(v.funktionaere);
        f.funktion = o[0];
        f.name = o[1];
        f.verein.name = o[2];
        f.verein.nation = "GER";
        v.funktionaere.push_back(f);
    }

    // Wertungsrichter: sieben nach TSO (je ein Verein, D 8.3.3), zwölf international (je eine Nation).
    const char *const dtv[][2] = {{"Petra Lindner", "Tanzclub Südstadt"},      {"Holger Brandt", "TSC Rheinufer"},
                                  {"Sabine Ostermann", "TC Grün-Weiß Talheim"}, {"Frank Weidemann", "TSG Waldrand"},
                                  {"Ulrike Haas", "Tanzkreis Bergdorf"},       {"Martin Kühl", "Schwarz-Silber Hafenstadt"},
                                  {"Doris Albers", "Casino Blau-Weiß Lindenau"}};
    const char *const international[][2] = {{"Annika Sørensen", "DEN"}, {"Paolo Benedetti", "ITA"}, {"Marta Wiśniewska", "POL"},
                                            {"Jean-Luc Fournier", "FRA"}, {"Isabel Romero", "ESP"}, {"Pieter van Dam", "NED"},
                                            {"Jana Horáková", "CZE"},   {"Thomas Reinhardt", "GER"}, {"Eva Pichler", "AUT"},
                                            {"Rasa Baltrūnienė", "LTU"}, {"Gábor Kelemen", "HUN"},   {"Maja Oblak", "SLO"}};
    std::vector<int> wrDtv, wrWdsf;
    for (const auto &w : dtv) {
        Wertungsrichter r;
        r.id = naechsteId(v.wertungsrichter);
        r.name = w[0];
        r.verein = {w[1], {}, "GER"};
        v.wertungsrichter.push_back(r);
        wrDtv.push_back(r.id);
    }
    for (const auto &w : international) {
        Wertungsrichter r;
        r.id = naechsteId(v.wertungsrichter);
        r.name = w[0];
        r.verein.nation = w[1];
        v.wertungsrichter.push_back(r);
        wrWdsf.push_back(r.id);
    }
    vergebeKennungen(v);
    const std::vector<int> fuenf(wrDtv.begin(), wrDtv.begin() + 5), sechs(wrDtv.begin(), wrDtv.begin() + 6);
    const std::vector<int> zehn(wrWdsf.begin(), wrWdsf.begin() + 10), sieben(wrWdsf.begin() + 3, wrWdsf.begin() + 10);
    v.panels = {{1, "TSO, 5 Wertungsrichter", fuenf}, {2, "Formation, 6 Wertungsrichter", sechs},
                {3, "WDSF absolute Wertung, 10 Wertungsrichter", zehn}, {4, "WDSF Open, 7 Wertungsrichter", sieben}};

    // --- Fläche A: TSO -------------------------------------------------------
    const std::string genehmigt = tag.addDays(-1).toString(QStringLiteral("dd.MM.yyyy")).toStdString(); // F I 6.2.6: vor Turnierbeginn
    {
        Turnier &t = b.turnier("Einzel", "OT", "Hauptgruppe", "D", "Standard", {"Langsamer Walzer", "Tango", "Slowfox", "Quickstep"}, 1, fuenf);
        ids.flaecheA.push_back(t.id);
        b.meldePaare(t, 14);
    }
    {
        const int jun = b.turnier("Einzel", "OT", "Junioren II", "B", "Latein", kLatein, 1, fuenf).id;
        b.meldePaare(v.turniere.back(), 7);
        const int jug = b.turnier("Einzel", "OT", "Jugend", "B", "Latein", kLatein, 1, fuenf).id;
        b.meldePaare(v.turniere.back(), 8);
        kombiniere(v, jun, jug, "Karin Wendt, Beisitzerin", genehmigt);
        ids.flaecheA.push_back(jun);
    }
    {
        Turnier &t = b.turnier("Einzel", "OT", "Hauptgruppe", "C", "Latein", kLatein, 1, fuenf);
        ids.flaecheA.push_back(t.id);
        b.meldePaare(t, 22);
    }
    {
        const int hb = b.turnier("Einzel", "OT", "Hauptgruppe", "B", "Standard", kStandard, 1, fuenf).id;
        b.meldePaare(v.turniere.back(), 11);
        const int ha = b.turnier("Einzel", "OT", "Hauptgruppe", "A", "Standard", kStandard, 1, fuenf).id;
        b.meldePaare(v.turniere.back(), 9);
        kombiniere(v, hb, ha, "Karin Wendt, Beisitzerin", genehmigt);
        ids.flaecheA.push_back(hb);
        ids.ankerA = hb;
    }
    {
        Turnier &t = b.turnier("Einzel", "LM", "Hauptgruppe", "S", "Kombination", zehnTaenze(), 1, fuenf);
        ids.flaecheA.push_back(t.id);
        b.meldePaare(t, 12);
    }
    {
        Turnier &t = b.turnier("Formation", "LT", "Hauptgruppe", "Regionalliga", "Latein", {"Vortrag"}, 1, sechs);
        ids.flaecheA.push_back(t.id);
        const int id = t.id;
        const char *const teams[][4] = {{"TSC Blau-Gold Musterstadt A", "TSC Blau-Gold Musterstadt", "Anke Riedel", "Nachtzug nach Havanna"},
                                        {"Grün-Gold-Club Nordheim A", "Grün-Gold-Club Nordheim", "Sven Harms", "Karneval der Farben"},
                                        {"TSZ Weststadt A", "TSZ Weststadt", "Milena Kranz", "Zeitreise"},
                                        {"Tanzsportclub Am See A", "Tanzsportclub Am See", "Jörg Petersen", "Sturm und Stille"},
                                        {"TC Rot-Weiß Beispielhausen A", "TC Rot-Weiß Beispielhausen", "Carola Finke", "Großstadtlichter"},
                                        {"TSG Waldrand A", "TSG Waldrand", "Dirk Lohse", "Feuer und Eis"},
                                        {"TSC Blau-Gold Musterstadt B", "TSC Blau-Gold Musterstadt", "Anke Riedel", "Der letzte Vorhang"}};
        for (const auto &x : teams)
            b.melde(*std::ranges::find(v.turniere, id, &Turnier::id), b.neuesTeam(x[0], x[1], "GER", x[2], x[3]));
    }
    {
        Turnier &t = b.turnier("Einzel", "OT", "Senioren I", "S", "Standard", kStandard, 1, fuenf);
        ids.flaecheA.push_back(t.id);
        b.meldePaare(t, 16);
    }

    // --- Fläche B: WDSF ------------------------------------------------------
    {
        Turnier &t = b.turnier("Einzel", "WDSF World Open", "Adult", "", "Latein", kLatein, 2, zehn);
        ids.flaecheB.push_back(t.id);
        b.meldePaare(t, 14);
    }
    {
        Turnier &t = b.turnier("Einzel", "WDSF World Open", "Adult", "", "Standard", kStandard, 2, zehn);
        ids.flaecheB.push_back(t.id);
        ids.ankerB = t.id;
        b.meldePaare(t, 28); // 25 tanzen: vier Gruppen wie gemeldet, der Zeitplan bleibt beim veröffentlichten
    }
    {
        Turnier &t = b.turnier("Einzel", "WDSF Open", "Youth", "", "Latein", kLatein, 2, sieben);
        ids.flaecheB.push_back(t.id);
        b.meldePaare(t, 20);
    }
    {
        Turnier &t = b.turnier("Einzel", "WDSF Open", "Adult", "", "Kombination", zehnTaenze(), 2, sieben);
        ids.flaecheB.push_back(t.id);
        b.meldePaare(t, 12);
    }
    {
        Turnier &t = b.turnier("Formation", "WDSF WM", "Adult", "", "Latein", {"Vortrag"}, 2, zehn);
        ids.flaecheB.push_back(t.id);
        const int id = t.id;
        const char *const teams[][4] = {{"Formation Team Musterstadt", "GER", "Anke Riedel", "Nachtzug nach Havanna"},
                                        {"Grün-Gold Nordheim Latin Team", "GER", "Sven Harms", "Karneval der Farben"},
                                        {"Vilnius Latin Formation", "LTU", "Rūta Stankutė", "Amber Coast"},
                                        {"Budapest Dance Ensemble", "HUN", "Zoltán Barta", "Danube Nights"},
                                        {"Formation Lowlands", "NED", "Marloes Kuipers", "Tulip Fever"},
                                        {"Team Vienna Latin", "AUT", "Georg Haider", "Ballhaus"},
                                        {"Bohemia Latin Team", "CZE", "Petra Šimková", "Golden City"},
                                        {"Formazione Adriatica", "ITA", "Enzo Bassi", "La Dolce Vita"},
                                        {"Warsaw Latin Formation", "POL", "Agata Lis", "Vistula"}};
        for (const auto &x : teams) {
            const auto land = std::ranges::find(kNationen, std::string_view(x[1]), [](const Nation &n) { return std::string_view(n.kuerzel); });
            b.melde(*std::ranges::find(v.turniere, id, &Turnier::id), b.neuesTeam(x[0], land->land, x[1], x[2], x[3]));
        }
    }
    {
        Turnier &t = b.turnier("Einzel", "WDSF International Open", "Junior II", "", "Standard", kStandard, 2, sieben);
        ids.flaecheB.push_back(t.id);
        b.meldePaare(t, 16);
    }
    // Abmeldung und Nachmeldung, wie sie an jedem Turniertag vorkommen.
    for (Turnier &t : v.turniere) {
        if (t.meldungen.size() < 12)
            continue;
        t.meldungen[t.meldungen.size() / 2].status = Meldestatus::Abgemeldet;
        t.meldungen.back().status = Meldestatus::Nachgemeldet;
        t.meldungen.back().meldedatum = v.datumVon;
    }
    v.zeitplan.hinweise = {{"Eintanzen auf Fläche B nur in den Pausen", "Practice on floor B during breaks only", {}}};
    return b;
}

// --- Turniertag ------------------------------------------------------------

Turnier *findeTurnierMitId(Veranstaltung &v, int id)
{
    const auto it = std::ranges::find(v.turniere, id, &Turnier::id);
    return it == v.turniere.end() ? nullptr : &*it;
}

// Runde, bei deren Beginn der Probelauf anhält und ihre Zeiten meldet.
struct Anker {
    int turnierId = 0;
    int runde = 0;
    QDateTime start, ende; // Ergebnis
};

class Turniertag {
public:
    Turniertag(Veranstaltung &v, const QDateTime &jetzt, QStringList *bericht)
        : m_v(v), m_jetzt(jetzt), m_bericht(bericht), m_kontext(kontextFuer(v)), m_seite(m_kontext, nullptr)
    {
        m_seite.setzeRueckfrage([](const QString &, const QString &) { return true; });
        m_seite.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Demo"); });
        m_seite.setzeMeldung([this](const QString &titel, const QString &text) { melde(titel + QStringLiteral(": ") + text); });
        m_seite.setzeUhr([this] { return m_uhr; });
    }

    // Tanzt die Fläche bis `jetzt` bzw. bis zum Anker (Probelauf).
    void fahre(int flaecheId, Anker *anker = nullptr);

private:
    static Kontext kontextFuer(Veranstaltung &v)
    {
        Kontext k;
        k.v = &v;
        k.geaendert = [] {};
        return k;
    }
    void melde(const QString &text)
    {
        if (m_bericht)
            m_bericht->append(text);
    }
    void stelleUhr(const QDateTime &z) { m_uhr = iso(std::min(z, m_jetzt)); }
    Turnier *zeige(int turnierId)
    {
        for (std::size_t i = 0; i < m_v.turniere.size(); ++i)
            if (m_v.turniere[i].id == turnierId) {
                m_seite.zeige(static_cast<int>(i));
                return &m_v.turniere[i];
            }
        return nullptr;
    }
    bool weiter(const Turnier &t, const char *wo)
    {
        if (m_seite.weiter())
            return true;
        melde(QStringLiteral("Turnier %1, %2: %3").arg(t.id).arg(QString::fromUtf8(wo), m_seite.statusZeile()->toolTip()));
        return false;
    }
    bool gleicheZeitplanAb(int turnierId);
    bool bisZurWertung(Turnier &t, const QDateTime &start);
    void lose(Turnier &t, int ri);
    bool fuelle(Turnier &t, int ri);
    void fuelleTeilweise(Turnier &t, int ri, double anteil);
    bool schliesseRundeAb(Turnier &t, int ri, const QDateTime &ende);
    bool schliesseTurnierAb(Turnier &t, const QDateTime &ende);

    Veranstaltung &m_v;
    QDateTime m_jetzt;
    QStringList *m_bericht;
    Kontext m_kontext;
    AblaufSeite m_seite;
    std::string m_uhr;
};

bool Turniertag::gleicheZeitplanAb(int turnierId)
{
    bool geaendert = false;
    for (int schutz = 0; schutz < 20; ++schutz) {
        const auto abweichungen = pruefeZeitplan(m_v);
        const auto it = std::ranges::find(abweichungen, turnierId, &Planabweichung::turnierId);
        if (it == abweichungen.end() || !uebernimmAbweichung(m_v, *it))
            break;
        geaendert = true;
    }
    return geaendert;
}

void Turniertag::lose(Turnier &t, int ri)
{
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const auto startwert = static_cast<std::uint64_t>(1000 * t.id + ri + 1);
    if (r.einzelvortrag) {
        loseStartfolge(t, ri, startwert, m_uhr);
        loseWrGruppen(t, ri, startwert);
    } else if (hatSolotaenze(t, r)) { // Finale der World Open: zwei Solotänze
        if (!hatAuslosung(r))
            loseSolofolgen(t, r, startwert, m_uhr);
    } else if (istDuellfinale(r)) {
        if (!hatAuslosung(r))
            loseDuelle(t, r, startwert, m_uhr);
    } else if (istAuswahlrunde(r) && !istAjsRunde(r) && !hatAuslosung(r)) {
        r.auslosung.gruppen = loseGruppen(r.startnummern, static_cast<int>(effektiveTaenze(t, r).size()),
                                          gruppenvorschlag(m_v, t, ri), startwert);
        r.auslosung.herkunft = Losherkunft::Ausgelost;
        r.auslosung.jeTanz = true;
        r.auslosung.startwert = static_cast<int>(startwert);
        r.auslosung.zeitpunkt = m_uhr;
    }
    if (istAjsRunde(r)) {
        // Die Toleranz wählt sonst die Chairperson: wie in der Runde davor, sonst eine mittlere der Fassung.
        AjsRunde &ajs = r.ajs;
        if (ajs.toleranz == 0 && ri > 0)
            ajs.toleranz = t.runden[static_cast<std::size_t>(ri - 1)].ajs.toleranz;
        if (ajs.toleranz == 0 && !ajs.regeln.toleranzen.empty())
            ajs.toleranz = ajs.regeln.toleranzen[ajs.regeln.toleranzen.size() / 2];
        if (ajs.gruppen.empty())
            ajs.gruppen = schlageAjsGruppenVor(effektiveWertungsrichter(t, r), ajsMitSkating(ajs.regeln) ? 1 : 2);
    }
}

// Vom jetzigen Schritt bis zur Wertung der aktuellen Runde.
bool Turniertag::bisZurWertung(Turnier &t, const QDateTime &start)
{
    if (t.ablauf.schritt == Ablaufschritt::Pruefung && t.ablauf.zustand != Ablaufzustand::Laeuft) {
        stelleUhr(start.addSecs(-25 * 60));
        if (!weiter(t, "Prüfung"))
            return false;
    }
    if (t.ablauf.schritt == Ablaufschritt::Checkin) {
        // Eines fehlt entschuldigt, eines unentschuldigt; die übrigen sind da.
        stelleUhr(start.addSecs(-40 * 60));
        std::vector<int> offen;
        for (const Meldung &m : t.meldungen)
            if (startet(m) && m.anwesenheit == Anwesenheit::Offen)
                offen.push_back(m.startnummer);
        if (offen.size() >= 14) {
            m_seite.setzeAnwesenheit(offen[3], Anwesenheit::FehltEntschuldigt);
            if (offen.size() >= 20)
                m_seite.setzeAnwesenheit(offen[offen.size() - 4], Anwesenheit::FehltUnentschuldigt);
        }
        const int index = static_cast<int>(&t - m_v.turniere.data());
        for (const Meldung &m : std::vector<Meldung>(t.meldungen))
            if (startet(m) && m.anwesenheit == Anwesenheit::Offen)
                checkeEin(m_v, index, m.starterId, Anwesenheit::Anwesend, iso(start.addSecs(-60 * (35 + m.startnummer % 50))));
        m_seite.auffrischen();
        stelleUhr(start.addSecs(-15 * 60));
        if (!weiter(t, "Check-in"))
            return false;
    }
    if (t.ablauf.schritt == Ablaufschritt::Rundenermittlung) {
        stelleUhr(start.addSecs(-5 * 60));
        lose(t, t.ablauf.runde);
        m_seite.auffrischen();
        if (!weiter(t, "Rundenermittlung"))
            return false;
    }
    return t.ablauf.schritt == Ablaufschritt::Wertung;
}

bool Turniertag::fuelle(Turnier &t, int ri)
{
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const Runde vorher = r;
    // Bei Gleichstand am Schnitt ist manchmal keine Paarzahl zulässig: dann anders würfeln.
    for (unsigned versuch = 0; versuch < 20; ++versuch) {
        r = vorher;
        fuelleRundeZufaellig(t, ri, static_cast<unsigned>(7919 * t.id + 131 * ri + 17 * versuch + 1));
        if (testrundeHatSchnitt(t, ri, regelnDesTurniers(m_v, t)))
            break;
    }
    // Steht im Turnierbericht: die Wertungen stammen nicht von Wertungsrichtern.
    vermerke(t, m_uhr, "Testmodus", satz("%1: offene Wertungen zufällig ausgefüllt.", rundenName(t, ri)));
    return true;
}

// Laufende Runde: Die ersten Wertungsrichter sind erfasst, die übrigen fehlen noch.
void Turniertag::fuelleTeilweise(Turnier &t, int ri, double anteil)
{
    fuelleRundeZufaellig(t, ri, static_cast<unsigned>(7919 * t.id + 131 * ri + 1));
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<int> wr = effektiveWertungsrichter(t, r);
    const std::size_t fertig = std::min(wr.size() - 1, static_cast<std::size_t>(anteil * static_cast<double>(wr.size())));
    if (istAjsRunde(r)) {
        // Absolute Wertung: Die ersten Tänze sind ganz erfasst, der laufende von einem Teil der Wertungsrichter.
        const int taenze = static_cast<int>(effektiveTaenze(t, r).size());
        const double stand = anteil * taenze;
        const int ganz = std::min(taenze - 1, static_cast<int>(stand));
        const std::size_t imTanz = static_cast<std::size_t>((stand - ganz) * static_cast<double>(wr.size()));
        std::erase_if(r.ajs.wertungen, [&](const AjsEintrag &e) {
            const auto stelle = static_cast<std::size_t>(std::ranges::find(wr, e.wertungsrichterId) - wr.begin());
            return e.tanz > ganz || (e.tanz == ganz && stelle >= imTanz);
        });
        r.erfassteZettel.clear();
        return;
    }
    for (std::size_t w = fertig; w < wr.size(); ++w) {
        for (auto &tanz : r.wertungen)
            for (auto &starter : tanz)
                if (w < starter.size())
                    starter[w] = 0;
        std::erase(r.erfassteZettel, wr[w]);
        std::erase_if(r.lifts, [&](const Liftwertung &l) { return l.wertungsrichterId == wr[w]; });
    }
    for (int &summe : r.kreuzsummen)
        summe = -1;
}

// Runde ist gewertet: Schnitt und nächste Runde bzw. Endrundenergebnis.
bool Turniertag::schliesseRundeAb(Turnier &t, int ri, const QDateTime &ende)
{
    stelleUhr(ende);
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (istAjsRunde(r) && istAuswahlrunde(r)) {
        const Regelwerk &regeln = regelnDesTurniers(m_v, t);
        AjsRundenDialog d(m_v, t, ri, regeln); // wird nicht angezeigt
        if (!d.legeFolgerundeAn(ajsTestziel(t, ri, regeln), 1)) {
            melde(QStringLiteral("Turnier %1: Folgerunde nach absoluter Wertung nicht angelegt").arg(t.id));
            return false;
        }
        const int id = t.id;
        const std::vector<std::string> texte = d.vermerke();
        const int neu = d.rundenIndex();
        t = d.turnier();
        for (const std::string &x : texte)
            vermerke(t, m_uhr, "AJS", x);
        if (neu != ri) {
            if (Runde &alt = t.runden[static_cast<std::size_t>(ri)]; alt.beendet.empty())
                alt.beendet = m_uhr;
            t.ablauf.runde = neu;
            t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        }
        zeige(id);
        return neu != ri;
    }
    m_seite.auffrischen();
    if (!weiter(t, "Wertung"))
        return false;
    if (t.ablauf.schritt != Ablaufschritt::Qualifikation)
        return t.ablauf.schritt == Ablaufschritt::Endrundenergebnis;
    // Der Vorschlag ist vorgewählt. Fehlt er oder braucht er eine Begründung, die erste Zahl, die „Weiter“ freigibt.
    for (int i = 0; i < m_seite.schnittWahl()->count() && !m_seite.weiterKnopf()->isEnabled(); ++i) {
        m_seite.waehleSchnitt(m_seite.schnittWahl()->itemData(i).toInt());
        m_seite.begruendung()->setText(QStringLiteral("Demo: automatisch gewählt"));
        emit m_seite.begruendung()->textEdited(m_seite.begruendung()->text());
    }
    return weiter(t, "Qualifikation") && t.ablauf.schritt == Ablaufschritt::Rundenermittlung;
}

bool Turniertag::schliesseTurnierAb(Turnier &t, const QDateTime &ende)
{
    stelleUhr(ende);
    if (t.ablauf.schritt == Ablaufschritt::Endrundenergebnis && !weiter(t, "Endrundenergebnis"))
        return false;
    if (t.ablauf.schritt != Ablaufschritt::Turnierende)
        return false;
    // Was der Turnierleiter nach der Siegerehrung abhakt.
    t.ablauf.berichtErstellt = t.ablauf.esvErstellt = t.ablauf.ergebnislisteErstellt = true;
    t.ablauf.zuschauer = 120 + 15 * t.id;
    m_seite.auffrischen();
    stelleUhr(ende.addSecs(4 * 60));
    if (m_seite.weiter() || m_seite.schliesseTrotzdemAb(QStringLiteral("Demo-Veranstaltung")))
        return true;
    melde(QStringLiteral("Turnier %1: nicht abgeschlossen: %2").arg(t.id).arg(m_seite.statusZeile()->toolTip()));
    return false;
}

void Turniertag::fahre(int flaecheId, Anker *anker)
{
    const std::string tag = m_v.datumVon;
    QDateTime frei; // Ende des vorigen Blocks
    std::set<int> erledigt;
    for (int schutz = 0; schutz < 300; ++schutz) {
        const Zeitplantag &plantag = zeitplantag(m_v.zeitplan, tag, flaecheId);
        const auto offen = std::ranges::find_if(plantag.positionen, [&](const Zeitplanposition &p) { return !erledigt.contains(p.id); });
        if (offen == plantag.positionen.end())
            return;
        const Zeitplanposition p = *offen; // Kopie: der Plan kann sich unten ändern
        const Zeitplanrechnung plan = berechneZeitplan(m_v);
        const Planzeit *z = plan.zeit(p.id);
        if (!z || z->start.empty())
            return;
        if (z->ohneRunde) {
            erledigt.insert(p.id);
            continue;
        }
        QDateTime start = frei.isValid() ? frei : zeit(z->start);
        // Die erste Runde eines Turniers beginnt nicht vor der veröffentlichten Zeit.
        if (p.art == Positionsart::Runde && !p.veroeffentlicht.empty())
            if (const Turnier *t = findeTurnierMitId(m_v, p.turnierId); t && t->runden.empty())
                start = std::max(start, zeit(p.veroeffentlicht));
        if (start > m_jetzt)
            return;
        // Kein Block dauert genau wie geplant: zwischen 4 % kürzer und 14 % länger.
        const int dauer = p.art == Positionsart::FreierBlock ? z->dauer : z->dauer * (96 + (p.id * 37) % 19) / 100;
        const QDateTime ende = start.addSecs(dauer);

        if (p.art == Positionsart::FreierBlock) {
            if (ende > m_jetzt)
                return;
        } else if (p.art == Positionsart::Siegerehrung) {
            Turnier *t = zeige(p.turnierId);
            if (!t || t->ablauf.schritt != Ablaufschritt::Endrundenergebnis) {
                melde(QStringLiteral("Turnier %1: Siegerehrung ohne Endrundenergebnis").arg(p.turnierId));
                return;
            }
            startePosition(m_v, p.id, iso(start));
            if (ende > m_jetzt)
                return;
            beendePosition(m_v, p.id, iso(ende));
            if (!schliesseTurnierAb(*t, ende))
                return;
        } else {
            Turnier *t = zeige(p.turnierId);
            if (!t)
                return;
            if (t->ablauf.schritt != Ablaufschritt::Wertung && !bisZurWertung(*t, start))
                return;
            const int ri = t->ablauf.runde;
            if (positionDerRunde(m_v, t->id, ri) != p.id) {
                // Die Runden sind anders ausgegangen als geplant: Plan nachziehen und neu ansetzen.
                if (!gleicheZeitplanAb(t->id)) {
                    melde(QStringLiteral("Turnier %1: Runde %2 passt nicht zum Zeitplan").arg(t->id).arg(ri + 1));
                    return;
                }
                continue;
            }
            meldeRundenstart(m_v, t->id, ri, -1, iso(start));
            if (anker && anker->turnierId == t->id && anker->runde == ri) {
                anker->start = start;
                anker->ende = ende;
                return;
            }
            if (ende > m_jetzt) {
                stelleUhr(m_jetzt);
                fuelleTeilweise(*t, ri, static_cast<double>(start.secsTo(m_jetzt)) / std::max(1, dauer));
                return;
            }
            stelleUhr(ende);
            fuelle(*t, ri);
            if (!schliesseRundeAb(*t, ri, ende))
                return;
            gleicheZeitplanAb(p.turnierId);
        }
        frei = ende;
        erledigt.insert(p.id);
    }
}

void planeEin(Veranstaltung &v, const Demoturniere &ids)
{
    for (int id : ids.flaecheA)
        planeTurnierEin(v, id, v.datumVon, 1);
    for (int id : ids.flaecheB)
        planeTurnierEin(v, id, v.datumVon, 2);
}

void setzeBeginn(Veranstaltung &v, int flaecheId, const QTime &beginn)
{
    zeitplantag(v.zeitplan, v.datumVon, flaecheId).beginn = beginn.toString(QStringLiteral("HH:mm")).toStdString();
}

// Vorlauf in Minuten: so lange vor `jetzt` beginnt die Fläche, damit `jetzt`
// in der Ankerrunde liegt. Probelauf auf einer Kopie mit festen Zeiten.
int vorlaufMinuten(Veranstaltung v, int flaecheId, int ankerTurnier, int ankerRunde, int prozent, QStringList *bericht)
{
    const QDate tag = QDate::fromString(QString::fromStdString(v.datumVon), Qt::ISODate);
    const QDateTime beginn(tag, QTime(6, 0));
    setzeBeginn(v, flaecheId, beginn.time());
    veroeffentlicheZeitplan(v, iso(beginn.addSecs(-3600)));
    Anker anker{ankerTurnier, ankerRunde, {}, {}};
    Turniertag(v, QDateTime(tag, QTime(23, 59)), bericht).fahre(flaecheId, &anker);
    if (!anker.start.isValid())
        return 180; // Anker nicht erreicht (steht im Bericht): der Tag läuft dann einfach drei Stunden
    return static_cast<int>((beginn.secsTo(anker.start) + anker.start.secsTo(anker.ende) * prozent / 100) / 60);
}

// Anwesenheit und Startgeld der Turniere, die noch kommen: je näher, desto voller.
void checkeKommendeEin(Veranstaltung &v, const QDateTime &jetzt)
{
    const Zeitplanrechnung plan = berechneZeitplan(v);
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        Turnier &t = v.turniere[i];
        if (t.ablauf.zustand != Ablaufzustand::Unbestimmt && t.ablauf.zustand != Ablaufzustand::NichtBegonnen)
            continue;
        QDateTime beginn;
        for (const Zeitplantag &tag : v.zeitplan.tage)
            for (const Zeitplanposition &p : tag.positionen)
                if (p.turnierId == t.id && !beginn.isValid())
                    if (const Planzeit *z = plan.zeit(p.id))
                        beginn = zeit(z->start);
        if (!beginn.isValid())
            continue;
        const qint64 minuten = jetzt.secsTo(beginn) / 60;
        const int prozent = minuten < 45 ? 90 : minuten < 120 ? 60 : minuten < 240 ? 25 : 0;
        int n = 0;
        for (const Meldung &m : std::vector<Meldung>(t.meldungen)) {
            if (startet(m) && (n * 37 + t.id * 11) % 100 < prozent)
                checkeEin(v, static_cast<int>(i), m.starterId, Anwesenheit::Anwesend, iso(jetzt.addSecs(-60 * (3 + (n * 7) % 50))));
            ++n;
        }
    }
}

void bucheStartgeld(Veranstaltung &v, const QDateTime &jetzt)
{
    int n = 0;
    for (const Starter &s : std::vector<Starter>(v.starter)) {
        bool da = false;
        std::string seit;
        for (const Turnier &t : v.turniere)
            if (const Meldung *m = meldungVon(t, s.id); m && m->anwesenheit == Anwesenheit::Anwesend) {
                da = true;
                seit = m->eingechecktUm;
            }
        const Cent offen = da ? startgeldDesStarters(v, s.id).offen : 0;
        if (offen <= 0 || ++n % 9 == 0) // einige zahlen erst später
            continue;
        Zahlung z;
        z.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        z.starterId = s.id;
        z.betrag = offen;
        z.art = n % 5 == 0 ? Zahlart::Ueberweisung : Zahlart::Bar;
        z.zeitpunkt = seit.empty() ? iso(jetzt.addSecs(-3600)) : seit;
        z.rechner = "Check-in 1";
        z.benutzer = "demo";
        bucheZahlung(v, z);
    }
}

void checkeWertungsrichterEin(Veranstaltung &v, const QDateTime &jetzt)
{
    // Wer in einem begonnenen Turnier wertet, ist da; von den übrigen fehlt noch einer.
    std::set<int> gebraucht;
    for (const Turnier &t : v.turniere)
        if (t.ablauf.zustand == Ablaufzustand::Laeuft || t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
            gebraucht.insert(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end());
    for (const Wertungsrichter &w : v.wertungsrichter) {
        if (!gebraucht.contains(w.id) && w.id % 6 == 0)
            continue;
        v.wrCheckin.push_back({w.id, v.datumVon, WrAnwesenheit::Anwesend, iso(jetzt.addSecs(-60 * (200 + 7 * w.id)))});
    }
}

} // namespace

Veranstaltung laufendeDemoVeranstaltung(const QDateTime &jetztGenau, QStringList *bericht)
{
    const QDateTime jetzt(jetztGenau.date(), QTime(jetztGenau.time().hour(), jetztGenau.time().minute()));
    Demoturniere ids;
    Veranstaltung v = baueStammdaten(jetzt.date(), ids).v;
    planeEin(v, ids);

    // Beginn je Fläche so, dass `jetzt` in der Ankerrunde liegt; nie vor Mitternacht.
    const QDateTime mitternacht(jetzt.date(), QTime(0, 0));
    QDateTime frueh = jetzt;
    const struct {
        int flaeche, turnier, runde, prozent;
    } anker[] = {{1, ids.ankerA, 1, 55}, {2, ids.ankerB, 2, 45}};
    for (const auto &a : anker) {
        const int vorlauf = vorlaufMinuten(v, a.flaeche, a.turnier, a.runde, a.prozent, bericht);
        // Auf fünf Minuten abgerundet, wie man einen Turniertag ansetzt.
        const int ab = jetzt.time().hour() * 60 + jetzt.time().minute() - vorlauf;
        const QDateTime beginn = mitternacht.addSecs(60 * std::max(0, ab - ab % 5));
        setzeBeginn(v, a.flaeche, beginn.time());
        frueh = std::min(frueh, beginn);
    }
    veroeffentlicheZeitplan(v, iso(frueh.addSecs(-14 * 3600)));
    {
        Turniertag tag(v, jetzt, bericht);
        tag.fahre(1);
        tag.fahre(2);
    }
    // Uhrzeit der Turniere wie veröffentlicht (Übersicht, Listen).
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen)
            if (Turnier *t = findeTurnierMitId(v, p.turnierId); t && t->uhrzeit.empty() && p.veroeffentlicht.size() >= 16)
                t->uhrzeit = p.veroeffentlicht.substr(11, 5);
    for (Turnier &t : v.turniere)
        if (const Turnier *f = fuehrendesTurnier(v, t))
            t.uhrzeit = f->uhrzeit;
    checkeKommendeEin(v, jetzt);
    checkeWertungsrichterEin(v, jetzt);
    bucheStartgeld(v, jetzt);
    return v;
}

} // namespace tz
