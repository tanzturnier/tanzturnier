// Regelwerk als Konfiguration: welche Wettbewerbsarten es gibt und was je
// Wettbewerbsart wählbar ist. Der Aufbau (Wettbewerbsart → Startgruppen,
// Startklassen, Turnierarten mit Tänzen, Turnierformen mit Wertungsrichterzahl)
// entspricht dem, was Turniersoftware für die TSO braucht. Die Inhalte werden
// selbst aus der öffentlichen TSO erfasst (regelwerk/*.json).
#pragma once

#include "kern/ablaufdefinition.h"
#include "kern/ajsregeln.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace tz {

// Tempo eines Tanzes in Schlägen je Minute (TAF F.2.5), Angabe für die Musik.
struct Musiktempo {
    std::string tanz;
    int von = 0, bis = 0;
};

struct Turnierart {
    std::string name; // "Standard", "Latein"
    std::vector<std::string> taenze;
    std::vector<Musiktempo> tempo; // „tempo“, nur zur Anzeige (additiv 2026-12-29)
};

// Startklassen, die eine Turnierform zulässt (optional; TSO F III 73.2, 73.5).
struct Formklassen {
    std::vector<std::string> startgruppen; // leer = alle
    std::vector<std::string> klassen;
    std::vector<std::string> turnierarten; // leer = alle (F I 4.2 ff.: eigene Spalten)
};

// Starter einer anderen Klasse, die ein Einzeltanzwettbewerb in diesem Tanz
// zulässt (F I 4.9.4, F III 73.5.4: D-Klasse im Paso Doble und Wiener Walzer).
struct WeitereStarter {
    std::string klasse;
    std::string turnierart;
    std::string tanz;
};

struct Turnierform {
    std::string kuerzel; // "OT"
    std::string name;    // "Offenes Turnier"
    int wertungsrichterMin = 3;
    int wertungsrichterSoll = 0; // regelmäßige Zahl nach D 8.1 (0 = wie Minimum)
    // Zahlen, die D 8.1 ohne Genehmigung zulässt (z. B. LM {7, 5}, OT {5},
    // EL {5, 3}); leer = nicht hinterlegt (alte Regeldateien: keine Prüfung).
    std::vector<int> wertungsrichterZulaessig;
    // D 8.1.8: andere ungerade Zahl mit Genehmigung möglich (nur 8.1.3–8.1.5).
    bool wertungsrichterGenehmigungMoeglich = false;
    int wertungsrichterAusland = 0; // so viele aus dem Ausland mindestens (D 8.1.4.1, additiv 2026-12-31)
    std::vector<Formklassen> klassen; // leer = keine Einschränkung
    // Vom DTV-Präsidium ausgeschrieben (C 5.1, additiv 2026-12-29), bei `praesidiumKlassen` nur in diesen
    // Startklassen (Bundesligen): Jeder Wertungsrichter kommt aus einem anderen LTV (D 8.3.1).
    bool praesidium = false;
    std::vector<std::string> praesidiumKlassen;
    std::vector<WeitereStarter> weitereStarter;
    // In diesen Startklassen kommt die Turnierform `andereForm` in Frage, weil dort eine andere Zahl der
    // Wertungsrichter gilt (D 8.1.9: 1. Bundesliga acht statt sechs, additiv 2026-12-29); leer = keine.
    std::string andereForm;
    std::vector<std::string> andereFormKlassen;
    std::string andereFormFundstelle; // ohne Präfix
};

// Zusammen durchgeführte Startgruppen oder Startklassen (TSO F III 70.6, 70.7,
// 71.6, 71.7): „Kinder“ aus Unter 8, Kinder I und II; „B/A/S“ aus B, A und S.
struct Zusammenlegung {
    std::string name;
    std::vector<std::string> aus;
    std::string fundstelle;  // ohne Präfix; leer = keine Vorschrift, nur Auswahl
    std::vector<std::string> nichtBei; // Turnierformen ohne Hinweis auf die Zusammenlegung (DM)
    std::vector<std::string> nurBei;   // Hinweis nur in diesen Turnierformen (F I 4.9.5: ET); leer = alle
};

// Tänze je Startklasse (F I 3.2): in `klasse` der Turnierart entfallen `ohne`.
// `anzahl` > 0: Getanzt werden nur so viele der übrigen Tänze; welche, legt das
// Turnier fest (Klasse E: „ein Tanz aus …“). 0 = alle übrigen.
struct Klassentaenze {
    std::string klasse;
    std::string turnierart;
    std::vector<std::string> ohne;
    std::string startgruppe; // leer = alle (WDSF: „Juvenile I“ tanzt nur drei Tänze)
    int anzahl = 0;
};

// Zulässige Startklassen je Startgruppe (F I 2.1).
struct Gruppenklassen {
    std::string startgruppe;
    std::vector<std::string> klassen;
    std::string turnierart; // leer = alle (F III 71.1: Senioren V nur Standard)
};

// Zahl der Startenden, unter oder über der das Regelwerk ein Turnier nicht vorsieht (I 5, 54.5.4; additiv
// 2026-12-29). Leere Listen = alle; 0 = keine Grenze.
struct Starterzahl {
    std::vector<std::string> turnierformen, startgruppen, startklassen;
    int mindestens = 0;
    int hoechstens = 0;
    std::string fundstelle; // ohne Präfix
};

// Wer in dieser Art nicht werten darf (additiv 2026-12-29).
struct Wertungsrichtereinsatz {
    // Kein Wertungsrichter mit Lizenz für einen teilnehmenden Verein (G I 11.13.2): in diesen
    // Turnierformen und, wenn genannt, Startklassen.
    struct Bereich {
        std::vector<std::string> turnierformen, startklassen;
    };
    std::vector<Bereich> neutral;
    std::string neutralFundstelle; // ohne Präfix
    std::string trainerFundstelle; // Trainer eines teilnehmenden Teams (G I 11.13.2, I 31.1); leer = keine Regel
};

// Kombinierte Turniere nach eigenen Regeln der Art statt nach F I 6 und Anhang 5 (I 12, 52.5, 57; additiv 2026-12-29).
struct Artkombination {
    bool vorhanden = false;
    std::vector<std::pair<std::string, std::string>> gruppenpaare; // nur diese; leer = alle Startgruppen
    std::vector<std::string> startklassen;                         // nur in diesen; leer = in allen
    bool klassen = false;                                          // verschiedene Startklassen kombinierbar
    std::string genehmigung;                                       // wer zustimmt („DTV-Sportwart“)
    // Ohne Präfix: „kombiniert“ (Pflicht), „startgruppen“, „startklassen“, „geschlecht“, „genehmigung“, „entscheidung“.
    std::map<std::string, std::string> fundstellen;
    std::string fundstelle(const std::string &schluessel) const
    {
        const auto it = fundstellen.find(schluessel);
        return it != fundstellen.end() ? it->second : fundstellen.count("kombiniert") ? fundstellen.at("kombiniert") : std::string();
    }
};

struct Regeldaten;

// Startbuch der Art: Punkte, Platzierung und Aufstieg (TAF-Reglement F.2.8.8, F.2.8.15; kern/startbuchpunkte.h).
struct Startbuchregel {
    struct Punkte {
        std::vector<std::string> formen;  // Kürzel der Turnierformen
        int jeGeschlagenes = 1;
        int hoechstens = 0;               // 0 = ohne Grenze
        std::vector<int> mindestens;      // Mindestpunkte für Platz 1, 2, …
    };
    struct Grenze { int platzierungen = 0, punkte = 0; }; // 0 Platzierungen = nur die Punkte zählen
    std::vector<std::string> klassenfolge;     // aufsteigend
    std::vector<std::string> ohneStartgruppen; // führen kein Startbuch
    std::vector<Punkte> punkte;
    int platzierungAbProzent = 50;             // Finalteilnehmer mit mindestens so vielen Geschlagenen
    std::vector<Grenze> aufstieg;              // eine davon genügt
    std::vector<std::string> direktaufstiegFormen;
    int direktaufstiegBisPlatz = 1;            // ist der Beste schon aufgestiegen, geht er bis hierher über
};

struct Wettbewerbsart {
    std::string name; // "Einzel"
    std::vector<std::string> startgruppen;
    std::vector<std::string> startklassen;
    std::vector<Turnierart> turnierarten;
    std::vector<Turnierform> turnierformen;
    std::vector<Klassentaenze> taenzeJeKlasse;
    std::vector<Gruppenklassen> startklassenJeGruppe;
    std::vector<Zusammenlegung> gruppenZusammen; // „zusammenlegungen“ (optional)
    std::vector<Zusammenlegung> klassenZusammen;
    // Zusätzliche Startgruppen ohne Wechsel (F I 1.4: Unter 21, Senioren Gold, Senioren Diamond):
    // Zugang nach dem Alter, die Klassen der Gruppe tanzen zusammen.
    std::vector<std::string> zusatzgruppen;
    std::vector<Starterzahl> starterzahlen;
    Wertungsrichtereinsatz wertungsrichtereinsatz;
    Artkombination kombination;
    bool istZusatzgruppe(const std::string &gruppe) const
    {
        return std::find(zusatzgruppen.begin(), zusatzgruppen.end(), gruppe) != zusatzgruppen.end();
    }
    // Eigene Regeln der Art („regeln“ an der Art, optional): vollständiger Satz,
    // beim Laden aus den Regeln der Fassung und den Abweichungen zusammengesetzt.
    std::shared_ptr<const Regeldaten> eigeneRegeln;
    std::shared_ptr<const Startbuchregel> startbuch; // leer = keine
    // Fundstellen in festen Texten des Programms (F I …) → Fundstelle der Art
    // (F III …), längster Anfang zuerst.
    std::vector<std::pair<std::string, std::string>> fundstellenErsatz;

    static std::vector<std::string> teile(const std::vector<Zusammenlegung> &l, const std::string &name)
    {
        for (const auto &z : l)
            if (z.name == name)
                return z.aus;
        return {name};
    }
    // Einzelne Startgruppen/Startklassen hinter einem Namen; ohne Zusammenlegung der Name selbst.
    std::vector<std::string> einzelgruppen(const std::string &gruppe) const { return teile(gruppenZusammen, gruppe); }
    std::vector<std::string> einzelklassen(const std::string &klasse) const { return teile(klassenZusammen, klasse); }
    // Vorgeschriebene Zusammenlegung, zu der ein einzelner Wert gehört; nullptr = keine.
    // Bei Startklassen mit `gruppe` und `art`: nur, wenn die Gruppe sie so tanzt.
    static const Zusammenlegung *zusammenMit(const std::vector<Zusammenlegung> &l, const std::string &einzeln, const std::string &form,
                                             const std::string &gruppe = {}, const Wettbewerbsart *art = nullptr)
    {
        const auto hat = [](const std::vector<std::string> &x, const std::string &y) { return std::find(x.begin(), x.end(), y) != x.end(); };
        for (const auto &z : l)
            if (!z.fundstelle.empty() && hat(z.aus, einzeln) && !hat(z.nichtBei, form) && (z.nurBei.empty() || hat(z.nurBei, form)) && (!art || art->klasseZulaessig(gruppe, z.name)))
                return &z;
        return nullptr;
    }

    const Turnierform *turnierform(const std::string &k) const
    {
        for (const auto &f : turnierformen)
            if (f.kuerzel == k)
                return &f;
        return nullptr;
    }
    // Soll-Zahl der Wertungsrichter für die Turnierform (0 = unbekannt).
    int sollWertungsrichter(const std::string &form) const
    {
        const Turnierform *f = turnierform(form);
        return f ? (f->wertungsrichterSoll > 0 ? f->wertungsrichterSoll : f->wertungsrichterMin) : 0;
    }
    // Tänze der Turnierart für die Startklasse (F I 3.2); leer = Turnierart unbekannt.
    // Bei tanzanzahl() > 0 sind es die wählbaren, nicht die getanzten.
    std::vector<std::string> taenzeFuer(const std::string &art, const std::string &klasse, const std::string &gruppe = {}) const
    {
        const Turnierart *a = turnierart(art);
        if (!a)
            return {};
        std::vector<std::string> l;
        for (const auto &t : a->taenze) {
            bool raus = false;
            for (const auto &k : taenzeJeKlasse)
                if (k.klasse == klasse && k.turnierart == art && (k.startgruppe.empty() || k.startgruppe == gruppe))
                    for (const auto &o : k.ohne)
                        raus = raus || o == t;
            if (!raus)
                l.push_back(t);
        }
        return l;
    }
    // Zahl der Tänze, wenn die Klasse nur eine Auswahl tanzt (E: 1); 0 = alle aus taenzeFuer.
    int tanzanzahl(const std::string &art, const std::string &klasse, const std::string &gruppe = {}) const
    {
        for (const auto &k : taenzeJeKlasse)
            if (k.anzahl > 0 && k.klasse == klasse && k.turnierart == art && (k.startgruppe.empty() || k.startgruppe == gruppe))
                return k.anzahl;
        return 0;
    }
    // Vorbelegung eines neuen Turniers. Leer, wenn unter mehr Tänzen zu wählen ist:
    // Die TSO sagt nicht, welcher Tanz es ist, also rät das Programm auch nicht.
    std::vector<std::string> vorbelegteTaenze(const std::string &art, const std::string &klasse, const std::string &gruppe = {}) const
    {
        const auto l = taenzeFuer(art, klasse, gruppe);
        const int n = tanzanzahl(art, klasse, gruppe);
        return n > 0 && static_cast<std::size_t>(n) < l.size() ? std::vector<std::string>{} : l;
    }
    // Entsprechen die Tänze eines Turniers der Klasse? Die Reihenfolge ist verbindlich (F I 3.3).
    bool taenzeRegelgerecht(const std::vector<std::string> &taenze, const std::string &art, const std::string &klasse,
                            const std::string &gruppe = {}) const
    {
        const auto l = taenzeFuer(art, klasse, gruppe);
        const int n = tanzanzahl(art, klasse, gruppe);
        if (n <= 0)
            return taenze == l;
        if (taenze.size() != static_cast<std::size_t>(n))
            return false;
        std::size_t i = 0; // Teilfolge von l
        for (const auto &t : l)
            if (i < taenze.size() && taenze[i] == t)
                ++i;
        return i == taenze.size();
    }
    // Ist die Klasse in der Startgruppe zulässig? true, wenn die Gruppe nicht erfasst ist.
    // Mit `turnierart` zählen nur die Angaben für diese Turnierart (oder für alle).
    bool klasseZulaessig(const std::string &gruppe, const std::string &klasse, const std::string &turnierart = {}) const
    {
        bool erfasst = false;
        for (const auto &g : startklassenJeGruppe) {
            if (g.startgruppe != gruppe)
                continue;
            erfasst = true;
            if (!turnierart.empty() && !g.turnierart.empty() && g.turnierart != turnierart)
                continue;
            if (std::find(g.klassen.begin(), g.klassen.end(), klasse) != g.klassen.end())
                return true;
        }
        return !erfasst;
    }
    // Lässt die Turnierform die Klasse in der Startgruppe (und Turnierart) zu? true ohne Angabe.
    bool klasseInFormZulaessig(const std::string &form, const std::string &gruppe, const std::string &klasse,
                               const std::string &turnierart = {}) const
    {
        const Turnierform *f = turnierform(form);
        if (!f || f->klassen.empty())
            return true;
        for (const auto &k : f->klassen)
            if ((k.startgruppen.empty() || std::find(k.startgruppen.begin(), k.startgruppen.end(), gruppe) != k.startgruppen.end())
                && (turnierart.empty() || k.turnierarten.empty()
                    || std::find(k.turnierarten.begin(), k.turnierarten.end(), turnierart) != k.turnierarten.end())
                && std::find(k.klassen.begin(), k.klassen.end(), klasse) != k.klassen.end())
                return true;
        return false;
    }
    bool gruppeErfasst(const std::string &gruppe) const
    {
        for (const auto &g : startklassenJeGruppe)
            if (g.startgruppe == gruppe)
                return true;
        return false;
    }

    const Turnierart *turnierart(const std::string &n) const
    {
        for (const auto &t : turnierarten)
            if (t.name == n)
                return &t;
        return nullptr;
    }
};

// --- Regeldaten je Fassung (ADR „Regelwerk als Daten, Verfahren als Code“) ---
// Alles, was sich zwischen Fassungen unterscheiden kann, steht hier und wird
// aus der Regeldatei gelesen (Schema: docs/regelwerk-format.md). Der Kern
// fragt nie nach der Fassungskennung, sondern nur nach diesen Werten.

// Zeile der Rundentabelle (TSO F I 6.5.4.6): Paarzahl von–bis, Zielgröße der
// ersten und zweiten Folgerunde (0 = keine).
struct Rundenzeile {
    int von = 0;
    int bis = 0;
    int ersteRunde = 0;
    int zweiteRunde = 0;
    bool annahme = false; // weicht von der Vorschrift ab oder ergänzt sie: Hinweis vor dem Start
};

struct WdsfOpenRundenzeile {
    int von = 0;
    int bis = 0;
    std::vector<int> zielgroessen; // geplante Paarzahlen ab Runde 2, einschließlich Finalfeld
    int sterne = 0;                // nur wdsfTabelle: höchstens so viele Paare mit Freilos
    bool vorschlag = false;        // nicht aus der Tabelle der WDSF, sondern abgeleitet: Hinweis an die Turnierleitung
};

// Höchstzahl der Zwischenrunden ab einer Paarzahl der ersten Runde (TSO F I 6.5.1.1).
struct Zwischenrundengrenze {
    int abPaare = 0;
    int hoechstens = 2;
};

// Gleichstand an der Endrundengrenze (TSO F I 6.5.4.4/6.5.4.5). Die Vorgaben
// entsprechen dem bis 2026-12-19 fest einprogrammierten Verhalten (beide
// DTV-Fassungen gleich); die Regeldatei kann jedes Feld setzen.
struct Endrundengleichstand {
    // Endrunde mit endrundePaare + 1 Paaren, wenn der Gleichstand genau bis
    // dorthin reicht: nach mindestens einer Zwischenrunde (Pflicht) …
    bool erweiterungNachZwischenrunde = true;
    // … oder sofort nach einer Vorrunde mit höchstens so vielen Paaren ("kann"; 0 = nie).
    int erweiterungBeiVorrundeHoechstens = 12;
    // Vorrunde mit genau diesen Paarzahlen, Gleichstand weiter: Zwischenrunde Pflicht.
    std::vector<int> zwischenrundeBeiVorrunde{11, 12};
    // Ab so vielen getanzten Zwischenrunden: größtmögliche Endrunde mit
    // höchstens endrundePaare Paaren (0 = nie, dann entscheidet die Zuständige).
    int groesstmoeglicheNachZwischenrunden = 2;
    // Freie Auswahl durch den Turnierleiter (6.5.4.5): Endrunde von–bis.
    int auswahlVon = 3;
    int auswahlBis = 7;
    std::vector<std::string> auswahlFormen{"IT", "EL"}; // Turnierformen mit freier Auswahl
};

// Heats nach WDSF Competition Management 2027: Fläche je Paar und Höchstzahl je Heat.
struct Heatregel {
    std::vector<std::string> arten;   // Wettbewerbsarten mit eigenem Ablauf; leer = Paare nach der Rundentabelle
    std::vector<std::string> formen;  // leer = alle (nur mit arten)
    int quadratmeterJePaar = 0;
    int hoechstens = 0;               // Starter je Heat; 0 = keine Grenze (nur mit arten)
    int hoechstensHalbfinale = 0;     // … im Halbfinale; 0 = hoechstens
    int hoechstensAb48 = 0;           // … sobald höchstens 48 Paare in der Runde sind
    int halbfinale = 1;               // mindestens so viele Heats im Halbfinale
    bool halbfinaleEinHeatErlaubt = false; // auch ein Heat ist erlaubt …
    int einHeatAbQuadratmeter = 0;    // … ab dieser Fläche; 0 = auf jeder
    std::string fundstelle;           // für den Hinweis; leer = Rules B.3.5 und E.8.1.4
};

struct Rundenregeln {
    std::vector<Rundenzeile> tabelle;
    std::vector<WdsfOpenRundenzeile> wdsfOpen;    // Open und International Open (Alternative)
    std::vector<WdsfOpenRundenzeile> wdsfTabelle; // Meisterschaften, Cups, Ranglistenturniere, Ten Dance
    // Verfahren nach den Tabellenschritten: "halbieren" oder "teiler"
    // (kleinster bevorzugter Teiler, der die Hälfteregel erfüllt).
    std::string fortsetzung;
    std::vector<int> teiler;          // für "teiler", aufsteigend
    int mindestpaare = 2;             // F I 6.5.1.1
    int mindestpaareTurniertag = 2;   // so viele Anwesende genügen am Turniertag (TAF F.2.8.4: 1; additiv 2026-12-29)
    int endrundePaare = 6;            // F I 6.7.3 (Regelgröße)
    int endrundeHoechstens = 8;       // höchstens so viele Paare in der Endrunde
    bool generalLook = true;          // bis endrundePaare Paare General Look möglich
    std::vector<Zwischenrundengrenze> zwischenrundenHoechstens{{0, 2}, {49, 3}, {97, 4}};
    // Höchstzahl aller Runden je Turnierart (F I 6.5.1.2: Kombination vier).
    struct Rundengrenze {
        std::string turnierart;
        int runden = 0;
        std::string fundstelle; // ohne Präfix
    };
    std::vector<Rundengrenze> rundenHoechstens;
    const Rundengrenze *rundengrenze(const std::string &turnierart) const
    {
        for (const Rundengrenze &g : rundenHoechstens)
            if (g.turnierart == turnierart)
                return &g;
        return nullptr;
    }
    Endrundengleichstand gleichstand;
    std::vector<Heatregel> heats;     // leer = nur die Vorgabe des Zeitplans
    int vierTaenzeAbPaare = 0;        // ab so vielen Paaren im Turnier darf die Chairperson einen Tanz weglassen; 0 = nicht genannt …
    int alleTaenzeAb = 0;             // … bis höchstens so viele Paare in der Runde sind
    int alleTaenzeGleichAb = 0;       // ab so vielen Paaren in der Runde dieselben Heats in allen Tänzen; 0 = nie
    std::vector<std::string> alleTaenzeGleichNicht; // außer in diesen Turnierformen
    const Heatregel *heatregel(const std::string &wettbewerbsart, const std::string &turnierform) const // Art leer = Paare
    {
        const auto nennt = [](const std::vector<std::string> &l, const std::string &s) { return std::find(l.begin(), l.end(), s) != l.end(); };
        for (const Heatregel &h : heats)
            if ((wettbewerbsart.empty() ? h.arten.empty() : nennt(h.arten, wettbewerbsart)) && (h.formen.empty() || nennt(h.formen, turnierform)))
                return &h;
        return nullptr;
    }
};

// Finale mit Solotänzen unter Skating („Revised Format“ der WDSF): Auf jeden
// Solotanz folgt derselbe Tanz in der Gruppe, beide zusammen ergeben eine Wertung.
struct Solofinalort {
    std::string ort;                       // „Blackpool“
    std::vector<std::string> formen;
    std::vector<Klassentaenze> folge;      // je Turnierart die Tanzfolge (Feld „ohne“ = Tänze), 2. und 4. solo
    bool duell = false;                    // Finale als Duell statt mit Solotänzen; dann ohne `folge`
};
struct Solofinalregeln {
    bool vorhanden = false;
    std::vector<std::string> formen;       // Vorgabe in diesen Turnierformen …
    std::vector<std::string> startgruppen; // … und Startgruppen; sonst wählbar
    std::vector<Klassentaenze> taenze;     // je Turnierart die Solotänze (Feld „ohne“ = Tänze)
    int jahr = 0;                          // Kalenderjahr der Liste, sie wechselt jährlich; 0 = nicht genannt
    std::vector<Solofinalort> orte;        // Grand Slams: Tanzfolge und Solotänze je Ort
};

struct Pausenregeln {
    int minuten = 10;                 // zwischen den Runden
    int nachGeneralLook = 0;          // 0 = wie `minuten`
    // "alle" = Pflicht in jedem Turnier; "vergebene" = nur in den Turnierformen
    // unter `pflichtFormen`, sonst Empfehlung.
    std::string pflicht = "alle";
    std::vector<std::string> pflichtFormen;
};

struct Sternchenregeln {
    bool vorhanden = false;           // gesetzte Paare (Sternchen) vorgesehen
    int mindestpaare = 0;             // erst ab so vielen Paaren …
    std::vector<std::string> formen;  // … in diesen Turnierformen
    std::string kreuzformel;          // "abzug": Kreuzvorgabe minus gesetzte Paare
    // Vergabetabelle (TSO 2027 F I 4.2.4.5): Paare im Turnier → Zahl der Paare
    // mit einem Stern (gesetzt für die erste Zwischenrunde) und mit zwei
    // Sternen (zweite Zwischenrunde). Leer = keine Tabelle (nur Hinweis fehlt).
    struct Zeile {
        int von = 0;
        int bis = 0;
        int einStern = 0;
        int zweiSterne = 0;
    };
    std::vector<Zeile> tabelle;
};

// Wer entscheidet: "turnierleiter", "veranstalter", "chairperson".
struct Zustaendigkeiten {
    std::string gleichstandPlatzEins;
    std::string ersatzVorBeginn;
    std::string ersatzNachBeginn;
    std::string schnittgrenze;
};

struct Regelschalter {
    bool geschlageneAusweisen = false;   // Zahl der geschlagenen Teilnehmenden Pflicht
    bool eigeneAufstiegsberechnung = false;
    std::string aufstiegstabelle;        // Datei der Aufstiegstabelle, leer = keine
    bool wrUnterzahlGenehmigung = false; // weniger WR als vorgesehen nur mit Genehmigung
    bool schrittbegrenzung = false;      // Schrittbegrenzung/Kontrollkommission
    bool sonderstartVermerk = false;
    bool redance = false;
    bool liftVermerkDurchWr = false;
    // Ein Turnier beginnt nur mit einer Wettbewerbs- und Turnierart, die die Datei führt; sonst
    // liefe eine fremde Disziplin mit dem Ablauf der Paare. Fehlt das Feld: nein (ältere Fassungen).
    bool nurGefuehrteArten = false;
    // Platz eines disqualifizierten Paares (kern/auswertung.h, gesamtergebnisImTurnier):
    // "letzter" (TSO C 19.1: ohne Platz hinten; Endrunde nach kern/annahmen.h),
    // "letzterDerRunde" (WDSF HB 1.2/1.11: letzter Platz der Runde, mit Platz),
    // "aufruecken" (WDSF HB 1.4: ohne Platz, alle dahinter rücken auf),
    // "letzterBleibtLeer" (TAF L.3.5: ohne Platz, dahinter rückt auf, der letzte Platz der Runde wird nicht vergeben).
    std::string dqPlatzEndrunde;
    // Voreinstellung der HTML-Seiten: Kreuze und Plätze je Wertungsrichter zeigen (TAF F.2.7: nein; additiv 2026-12-29).
    bool einzelwertungenVeroeffentlichen = true;
};

// Zulassung von Equality-Paaren (DVET) in Einzelturnieren (TSO 2027 Anhang 8,
// Pilot bis 31.12.2027; seit 2026-12-21). Kein eigenes Verfahren: die Paare
// tanzen in gewöhnlichen Turnieren mit; der Kern leitet daraus nur Hinweise
// ab (kern/equality.h). Fehlt der Block (`vorhanden` = false), ist für die
// Fassung keine Equality-Prüfung möglich (Hinweis, kein Fehler).
struct Equalityregeln {
    bool vorhanden = false;
    std::string gueltigAb;                       // Pilotzeitraum, JJJJ-MM-TT oder leer
    std::string gueltigBis;
    std::vector<std::string> turnierformen;      // zulässige Turnierformen (Kürzel), z. B. OT, RLT
    std::vector<std::string> serien;             // Startgruppen der Senioren-Turnierserien (jede Form außer ausgeschlossen)
    std::vector<std::string> ausgeschlosseneFormen; // nie zulässig (Meisterschaften, internationale Turniere)
    std::vector<std::string> startgruppen;       // zulässige Startgruppen
    std::vector<std::string> altersfolge;        // Altersgruppen jung → alt (für „nächstjüngere“)
    std::string naechstjuengereAb;               // ab dieser Altersgruppe auch die nächstjüngere
    int mindestalter = 0;                        // beide Personen, Stichtag 31.12. des Wettkampfjahres
    bool aufstiegswertung = false;               // false: keine Aufstiegspunkte/-platzierungen
    std::vector<std::pair<std::string, std::string>> fundstellen; // Schlüssel → Fundstelle (ohne Präfix)

    std::string fundstelle(const std::string &schluessel) const
    {
        for (const auto &f : fundstellen)
            if (f.first == schluessel)
                return f.second;
        return {};
    }
};

// Doppelstart (TSO F I 5.3, Anhang 6; Paket 1, 2026-12-21): Startmatrix je
// eigener Einstufung, ausgeschlossene Klassen, Klassenausnahmen nach Aufstieg in
// die höhere Altersgruppe (F I 7.1.12). Fehlt der Block, ist keine
// Doppelstart-Prüfung möglich (Hinweis). Prüfung in kern/doppelstart.h.
struct Doppelstartzeile {
    std::string einstufung;                        // eigene Startgruppe (Name wie in der Regeldatei)
    std::vector<std::string> startberechtigt;      // zulässige Startgruppen (auch die eigene)
    std::string fundstelle;                        // z. B. "F I 5.3.1"
    std::vector<std::pair<std::string, std::string>> strittig; // Startgruppe → Hinweistext (zulässig, aber strittig)
};
struct Doppelstartklassenausnahme {
    std::vector<std::string> einstufungen;         // eigene Startgruppen
    std::string klasse;                            // eigene Startklasse
    std::string startgruppe;                       // Startgruppe des Doppelstarts
    std::string startklasse;                       // dort zulässige (höhere) Startklasse
    std::string fundstelle;
};
struct Doppelstartregeln {
    bool vorhanden = false;
    std::vector<std::string> ausgeschlosseneKlassen;  // kein Doppelstart (E)
    std::vector<Doppelstartzeile> matrix;
    std::vector<Doppelstartklassenausnahme> klassenausnahmen;
    std::vector<std::string> meisterschaftsformen;    // Nachmeldung von Doppelstartern zulässig (C 12.4.1)
    std::vector<std::pair<std::string, std::string>> fundstellen; // Schlüssel → Fundstelle (ohne Präfix)

    std::string fundstelle(const std::string &schluessel) const
    {
        for (const auto &f : fundstellen)
            if (f.first == schluessel)
                return f.second;
        return {};
    }
    const Doppelstartzeile *zeile(const std::string &einstufung) const
    {
        for (const auto &z : matrix)
            if (z.einstufung == einstufung)
                return &z;
        return nullptr;
    }
};

// Kombinierte Turniere (TSO F I 6.1/6.2, 7.1.10; Paket 1, 2026-12-21):
// zulässige Kombinationen und welche Teilliste die Plätze laut Gesamtergebnis
// behält. Fehlt der Block, ist keine Zulässigkeitsprüfung möglich (Hinweis);
// Teilergebnisse werden dann je Ursprungsturnier neu durchnummeriert.
// Prüfung und Teilergebnisse in kern/kombiniert.h.
struct Kombinationsbereich {
    std::string name;                              // "Kinder bis Jugend"
    std::vector<std::string> startgruppen;
    bool aeltereBehaeltGesamt = false;             // "aeltere" (7.1.10.1) / "juengere" (7.1.10.2)
    std::string fundstelle;
};
struct Kombinationsregeln {
    bool vorhanden = false;
    int hoechstens = 2;                            // F I 6.2.3
    std::vector<std::string> gruppenfolge;         // jung → alt; aufeinanderfolgend = benachbart
    bool ueberEineGruppeMitAusnahme = false;       // F I 6.2.4 Satz 2
    std::vector<std::pair<std::string, std::string>> klassenpaare; // (niedrigere, höhere), F I 6.2.5
    bool hoehereKlasseBehaeltGesamt = true;        // "gesamtergebnisKlasse": "hoehere"
    std::vector<Kombinationsbereich> altersbereiche;
    bool genehmigungPflicht = false;               // F I 6.2.7
    std::vector<std::pair<std::string, std::string>> fundstellen; // Schlüssel → Fundstelle (ohne Präfix)

    std::string fundstelle(const std::string &schluessel) const
    {
        for (const auto &f : fundstellen)
            if (f.first == schluessel)
                return f.second;
        return {};
    }
    const Kombinationsbereich *bereich(const std::string &startgruppe) const
    {
        for (const auto &b : altersbereiche)
            for (const auto &g : b.startgruppen)
                if (g == startgruppe)
                    return &b;
        return nullptr;
    }
};

// Errechnete Kombination (TSO F I 4.2.2, 6.8.3.2; 2026-12-27): Meisterschaften,
// deren Kombination aus Standard und Latein errechnet wird. Fehlt der Block, rechnet
// das Programm genauso, kann aber nicht sagen, wo die Regel es vorsieht.
// Rechnung in kern/errechnetekombination.h.
struct ErrechneteMeisterschaft {
    std::string turnierform;
    std::string startgruppe;
    std::string startklasse; // leer = jede
};
struct Errechnungsregeln {
    bool vorhanden = false;
    std::vector<ErrechneteMeisterschaft> meisterschaften;
    std::vector<std::pair<std::string, std::string>> fundstellen; // "ergebnis", "meisterschaften" (ohne Präfix)

    std::string fundstelle(const std::string &schluessel) const
    {
        for (const auto &f : fundstellen)
            if (f.first == schluessel)
                return f.second;
        return {};
    }
};

// Turnierserien mit Punktwertung (TSO F I 4.12.5 bis 4.12.7, 4.13.2; kern/serienwertung.h, additiv 2027-01-02).
struct Serienregeln {
    bool vorhanden = false;
    std::vector<std::string> startgruppen; // je Startgruppe eine eigene Serie
    std::string abschlussform;             // Kürzel der Turnierform des Abschlussturniers, leer = keine eigene
    int qualifikationen = 0;               // Vorgabe für die Zahl der Qualifikationsturniere (Ausschreibung)
    int teiler = 0;                        // gewertet werden qualifikationen / teiler, abgerundet
    int faktorAbschluss = 0;
    std::vector<int> punkte;               // Platz 1, 2, …
    int punkteDanach = 0;                  // alle Plätze hinter der Tabelle
    std::vector<std::string> fundstellen;
};

struct Regeldaten {
    Rundenregeln runden;
    Pausenregeln pausen;
    Sternchenregeln sternchen;
    Zustaendigkeiten zustaendig;
    Regelschalter schalter;
    int startnummerVon = 1;
    int startnummerBis = 999;
    int wertungszettelFristTage = 0;
    // Rechenverfahren je Rundenart ("vorrunde", "zwischenrunde", "endrunde",
    // "stichrunde") → Kennung, hinter der Code steht ("kreuze", "skating";
    // "keine" = im Regelwerk nicht vorgesehen, z. B. Stichrunde bei WDSF).
    std::vector<std::pair<std::string, std::string>> verfahren;
    std::string fundstellenPraefix;      // "TSO", "WDSF CR"
    std::vector<std::pair<std::string, std::string>> fundstellen; // Schlüssel → Fundstelle, "" = Regel fehlt
    std::vector<std::string> offen;      // belegte Lücken / Widersprüche der Quellen
    std::vector<std::string> nichtUmgesetzt; // Daten liegen vor, der Kern rechnet sie noch nicht
    AjsRegeln ajs;                       // absolute Wertung (optional, nur WDSF; kern/ajsregeln.h)
    std::vector<AjsRegeln> ajsWeitere;    // weitere, je Runde wählbare Fassungen (regeln.ajsWeitere), z. B. AJS 3.0 neben AJS 24
    Equalityregeln equality;             // Equality-Paare (optional, TSO 2027 Anhang 8)
    Solofinalregeln solofinale;          // Finale mit Solotänzen (optional, WDSF)
    Doppelstartregeln doppelstart;       // Doppelstartmatrix (optional, TSO F I 5.3)
    Serienregeln turnierserien;          // Serienwertung (optional, TSO F I 4.12, 4.13)
    Kombinationsregeln kombiniert;       // kombinierte Turniere (optional, TSO F I 6.1/6.2, 7.1.10)
    Errechnungsregeln errechneteKombination; // errechnete Kombination (optional, TSO F I 4.2.2, 6.8.3.2)

    std::string verfahrenFuer(const std::string &rundenart) const
    {
        for (const auto &v : verfahren)
            if (v.first == rundenart)
                return v.second;
        return {};
    }
};

enum class Regelherkunft { Mitgeliefert, Eigen, Eingebettet };

struct Regelwerk {
    int schema = 0;          // Version des Dateiformats
    std::string verband;     // "DTV", "WDSF"
    std::string fassung;     // Kennung ("2027", "2027-hessen")
    std::string anzeigename; // "TSO 2027"
    std::string gueltigAb;   // ISO 8601, leer = unbegrenzt
    std::string gueltigBis;
    std::string quelle;
    std::string basiertAuf;  // Kennung der Basisfassung bei abgeleiteten Fassungen
    std::string bezeichnung; // z. B. "DTV TSO"
    std::string stand;       // Datum der erfassten Fassung
    // Revision der Fassung (optional, Vorgabe 1). Ausgelieferte Dateien werden
    // nie geändert; eine Korrektur ist eine neue Revision (Regel-Engine-Entwurf
    // 4.1, Entscheidung 4).
    int revision = 1;
    std::vector<Wettbewerbsart> wettbewerbsarten;
    Regeldaten regeln;
    // Abläufe, Wertungsschemata, Angaben je Art, Beispielrechnungen (Schema 2;
    // bei Schema 1 implizit „einzel“, Regel-Engine-Entwurf 2.6, Schritt 4).
    Ablaufdaten ablaeufe;
    // Laufzeit, nicht in der Datei:
    Regelherkunft herkunft = Regelherkunft::Mitgeliefert;
    std::string pruefsumme;  // SHA-256 (hex) über das kanonische JSON
    // SHA-256 über die Rechengrundlage: kanonisches JSON ohne die reinen
    // Textfelder kommentar/hinweis (jede Ebene) und regeln.offen/nichtUmgesetzt
    // (Entscheidung 5). Textpflege ändert sie nicht.
    std::string pruefsummeRechengrundlage;
    std::string inhalt;      // kanonisches JSON (zum Einbetten)
    bool fehlt = false;      // Platzhalter: angeforderte Fassung nicht geladen
    // Eingebettete Kopie eines Stands einer mitgelieferten Fassung (seit
    // 2026-12-21 wird jede Fassung eingebettet). Gilt nicht als eigene Fassung.
    bool mitgeliefertStand = false;
    // Fassungen für Wettbewerbsarten mit eigenen Regeln (registriereRegelwerk):
    // gleiches Regelwerk, `regeln` durch die der Art ersetzt. regelnDesTurniers
    // liefert sie für Turniere dieser Art.
    std::vector<std::shared_ptr<const Regelwerk>> varianten;
    std::string fuerArt;     // nur in einer Variante: Name der Wettbewerbsart

    bool eigen() const
    {
        return herkunft == Regelherkunft::Eigen || (herkunft == Regelherkunft::Eingebettet && !mitgeliefertStand);
    }

    // Regelwerk für Turniere der Art: die Variante, sonst dieses selbst.
    const Regelwerk &fuerWettbewerbsart(const std::string &art) const
    {
        for (const auto &x : varianten)
            if (x->fuerArt == art)
                return *x;
        return *this;
    }
    void bildeVarianten()
    {
        varianten.clear();
        std::vector<std::shared_ptr<const Regelwerk>> neu;
        for (const auto &w : wettbewerbsarten)
            if (w.eigeneRegeln) {
                auto x = std::make_shared<Regelwerk>(*this);
                x->regeln = *w.eigeneRegeln;
                x->fuerArt = w.name;
                neu.push_back(std::move(x));
            }
        varianten = std::move(neu);
    }

    const Wettbewerbsart *wettbewerbsart(const std::string &n) const
    {
        for (const auto &w : wettbewerbsarten)
            if (w.name == n)
                return &w;
        return nullptr;
    }
};

} // namespace tz
