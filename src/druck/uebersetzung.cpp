// Sprache der Ausdrucke: Sprachrahmen, `tx` und die Begriffstabelle
// der festen Drucktexte Deutsch → Englisch.
//
// Eine Tabelle für den ganzen Druck. Schlüssel ist der deutsche Text, wie er
// im Erzeuger steht (Platzhalter %1 … vor `.arg()`); Fachbegriffe aus den
// Daten (Tänze, Startgruppen, Rundennamen, Rollen) kommen aus
// kern/begriffe.h. Wortwahl nach dem HTML-Export (src/html/htmlexport.cpp,
// „Couple“, „Marks“, „Adjudicators“ …) und den WDSF-Unterlagen
// (docs/anforderungen-wdsf.md, docs/wdsf-regeln-abgleich.md).
#include "druck.h"
#include "intern.h"
#include "kern/verfahren.h"

#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/fundstellen.h"
#include "kern/rundenablauf.h"
#include "kern/stichrunde.h"
#include "texte/kernsaetze.h"

#include <QLocale>
#include <QMutex>
#include <QSet>

#include <string_view>
#include <unordered_map>

namespace tz {

namespace {

thread_local DruckSprache t_sprache = DruckSprache::Deutsch;
// Starterbezeichnung des Bezeichnungsrahmens; Standard („Paar/Paare“) = keine Ersetzung.
thread_local Starterbezeichnung t_bezeichnung;

QMutex &fehlendeSperre()
{
    static QMutex m;
    return m;
}

QStringList &fehlende()
{
    static QStringList l;
    return l;
}

// Deutsch → Englisch. Gleiche deutsche Texte mit anderer Bedeutung tragen
// einen Kontext vor dem Text: "Kontext|Text" (siehe txk).
const std::unordered_map<std::string_view, const char *> &tabelle()
{
    static const std::unordered_map<std::string_view, const char *> t = {
        // --- Kopf, Fuß, Zettel (zeichnen.cpp) --------------------------------
        {"Seite %1 von %2", "Page %1 of %2"},
        {"Seite %1", "Page %1"},
        {"Seite: %1/%2", "Page: %1/%2"},
        {"Veranstaltung", "Event"},
        {"Gedruckt %1  ·  ", "Printed %1  ·  "},
        {" (Fortsetzung)", " (continued)"},
        {"Turnier am", "Competition on"},
        {"in", "at"},
        {"Klasse", "Class"},
        {"Runde", "Round"},
        {"Seite", "Page"},
        {"Nr.", "No."},
        {"Tanz", "Dance"},
        {"Unterschrift:", "Signature:"},
        {"%1 Paare", "%1 couples"},
        {"etwa %1", "about %1"},
        {"Aufstellung an Pos. %1", "Line-up position %1"},
        {"Fortsetzung", "continued"},

        // --- Angaben im Kopf ---------------------------------------------------
        {"Form", "Type"},
        {"Startgruppe", "Age group"},
        {"Startklasse", "Class"},
        {"Turnierart", "Discipline"},

        // --- Listennamen (Dokument::liste) -------------------------------------
        {"Startliste", "Start list"},
        {"Korrigierte Startliste", "Corrected start list"},
        {"Ergebnisliste", "Result list"},
        {"Wertungstabelle Endrunde", "Final marking sheet"},
        {"Wertungsrichterzettel", "Adjudicator marking sheet"},
        {"Rundenauslosung nach Gruppen", "Draw by heats"},
        {"Rundenauslosung nach Paaren", "Draw by couples"},
        {"Qualifizierte Paare", "Qualified couples"},
        {"Ausgeschiedene Paare", "Eliminated couples"},
        {"Wertungen der Runde", "Marks of the round"},
        {"Nationen und Vereine", "Nations and clubs"},
        {"Wertungsrichter", "Adjudicators"},
        {"Wertungspanels", "Adjudicator panels"},
        {"Turnierleitung und Offizielle", "Officials"},
        {"Wertungsrichter-Einsatzplan", "Adjudicator schedule"},
        {"Einsatzplan Turnierleitung", "Officials schedule"},
        {"Gesamte Startliste", "Complete start list"},
        {"Programm", "Programme"},
        // Zeitplan
        {"Zeitplan", "Timetable"},
        {"Programmpunkt", "Item"},
        {"Pause", "Break"},
        {"Siegerehrung", "Prize-giving"},
        {"Ende", "End"},
        {"Gruppen", "Heats"},
        {"Tänze", "Dances"},
        {"Stand: Entwurf", "Status: draft"},
        {"Stand: Entwurf, geändert seit der Veröffentlichung am %1", "Status: draft, changed since publication on %1"},
        {"Stand: veröffentlicht am %1", "Status: published on %1"},
        {"Blanko-Endrundentabelle", "Blank final marking sheet"},
        {"Turnierbericht", "Competition report"},
        {"Startliste mit Ergebnis", "Start list with results"},
        {"Wertungstabelle gesamt", "Complete marking sheet"},
        {"Qualifikationsübersicht", "Qualification overview"},
        {"Deckblatt", "Cover sheet"},
        {"Urkunden", "Certificates"},
        {"Startnummern", "Start numbers"},
        {"Wertungsrichterzettel Stichrunde", "Adjudicator marking sheet dance-off"},
        {"Wertung der Stichrunde", "Dance-off marks"},
        {"Wertungsrichterzettel AJS", "Adjudicator marking sheet AJS"},
        {"Ergebnisliste AJS", "Result list AJS"},
        {"Einzelwertungen AJS", "Individual marks AJS"},
        {"Wertungsabweichungen AJS (vertraulich)", "Score deviations AJS (confidential)"},
        {"Wertungsabweichungen Endrunde (vertraulich)", "Place deviations final (confidential)"},
        // Wertungsabweichungen (abweichungslisten.cpp)
        {"Eigener LTV", "Own regional association"},
        {"Verglichen wird jeder Platz mit dem Median der Plätze der anderen Wertungsrichter für dasselbe Paar und denselben "
         "Tanz. Die Differenz ist das Mittel dieser Abstände in Plätzen, + heißt besser gesetzt als von den anderen.",
         "Each place is compared with the median place given by the other adjudicators for the same couple and dance. The "
         "difference is the average of these gaps in places; + means placed better than by the others."},
        {"Hinterlegt: hellgrau ab %1, grau ab %2, schwarz ab %3 Plätzen. Diese Schwellen sind eine Annahme des Programms, "
         "eine Vorgabe des Verbands liegt nicht vor.",
         "Shaded: light grey from %1, grey from %2, black from %3 places. These thresholds are an assumption of this program; "
         "no specification by the federation is available to us."},
        {"Der Bericht stellt Abweichungen fest und sagt nichts über ihren Grund. Jeder Platz wird nur einmal vergeben: Setzt "
         "jemand ein Paar weit nach vorn, rücken die überholten Paare bei ihm um einen Platz nach hinten.",
         "This report states deviations and says nothing about their cause. Each place is given only once: if an adjudicator "
         "places a couple far ahead, the couples overtaken move back one place on that adjudicator's sheet."},
        {"Bei mindestens einem Paar oder Wertungsrichter ist kein LTV erfasst; dort fehlt der Vergleich mit dem eigenen LTV.",
         "For at least one couple or adjudicator no regional association is recorded; the comparison with the own one is missing there."},
        {"LTV fett: eigener LTV des Wertungsrichters, hinterlegt wie die Differenz.",
         "Regional association in bold: the adjudicator's own, shaded like the difference."},
        {"Nation fett: eigene Nation des Wertungsrichters, hinterlegt wie die Differenz.",
         "Nation in bold: the adjudicator's own nation, shaded like the difference."},
        {"L = Lift erkannt, nicht in der Differenz enthalten.", "L = lift detected, not included in the difference."},
        {"Übersicht", "Overview"},
        {"AJS|Gruppe", "Group"},
        {"Niveau", "Level"},
        {"Paare ab %1", "Couples from %1"},
        {"Größte Abweichung", "Largest deviation"},
        {"Differenz", "Difference"},
        {"bei Nr.", "for No."},
        {"Eigene Nation", "Own nation"},
        {"bereinigt", "adjusted"},
        {"Bereinigt", "Adjusted"},
        {"Außer Toleranz", "Outside tolerance"},
        {"%1 von %2", "%1 of %2"},
        {"Andere", "Others"},
        {"Eigene", "Own"},
        {"Mittelwerte", "Averages"},
        {"Gruppe: %1", "Group: %1"},
        {"Niveau: %1", "Level: %1"},
        {"Paare ab %1: %2 von %3", "Couples from %1: %2 of %3"},
        {"außerhalb der Toleranz: %1 von %2 Wertungen", "outside the tolerance: %1 of %2 marks"},
        {"eigene Nation: %1 (Paare: %2)", "own nation: %1 (couples: %2)"},
        {"Ausgewertet: %1.", "Included: %1."},
        {"Noch nicht auswertbar und nicht enthalten: %1.", "Cannot be evaluated yet and not included: %1."},
        {"Verglichen wird jede Wertung mit dem Median der anderen Wertungsrichter derselben Gruppe für dasselbe Paar, "
         "denselben Tanz und dieselbe Komponente. Die Differenz ist das Mittel dieser Abstände, + heißt höher als die anderen.",
         "Each mark is compared with the median of the other adjudicators in the same group for the same couple, dance and "
         "component. The difference is the average of these gaps; + means higher than the others."},
        {"Niveau: Median der Differenzen über alle Paare, je Runde bestimmt. So viel höher oder tiefer wertet der "
         "Wertungsrichter durchgehend. Die bereinigte Differenz ist die Differenz ohne dieses Niveau.",
         "Level: median of the differences over all couples, determined per round. This is how much higher or lower the "
         "adjudicator marks throughout. The adjusted difference is the difference without this level."},
        {"Hinterlegt ist die bereinigte Differenz: hellgrau ab %1, grau ab %2, schwarz ab %3. Diese Schwellen sind eine "
         "Annahme des Programms, eine Vorgabe der WDSF liegt nicht vor.",
         "The adjusted difference is shaded: light grey from %1, grey from %2, black from %3. These thresholds are an "
         "assumption of this program; no WDSF specification is available to us."},
        {"Der Bericht stellt Abweichungen fest und sagt nichts über ihren Grund. Wer die Skala weiter ausnutzt als die "
         "anderen, liegt bei vorderen Paaren im Plus und bei hinteren im Minus.",
         "This report states deviations and says nothing about their cause. Adjudicators who use a wider part of the scale "
         "than the others show plus for the leading couples and minus for the last ones."},
        {"Bei mindestens einem Paar oder Wertungsrichter ist keine Nation erfasst; dort fehlt der Vergleich mit der eigenen Nation.",
         "For at least one couple or adjudicator no nation is recorded; the comparison with the own nation is missing there."},
        {"Vertraulich: nur für die Chairperson. Nicht aushängen, nicht veröffentlichen.",
         "Confidential: for the chairperson only. Do not post or publish."},
        {"AJS 24 kennt keine Gruppen: Verglichen wird mit allen übrigen Wertungsrichtern.",
         "AJS 24 has no groups: each adjudicator is compared with all other adjudicators."},
        {"Andere: Median der übrigen Wertungsrichter der Gruppe. Bereinigt: Differenz ohne das Niveau dieses "
         "Wertungsrichters. Hinterlegt ab %1, %2 und %3 (Annahme des Programms).",
         "Others: median of the other adjudicators in the group. Adjusted: difference without this adjudicator's level. "
         "Shaded from %1, %2 and %3 (assumption of this program)."},
        {"Nation fett: eigene Nation des Wertungsrichters, hinterlegt wie die bereinigte Differenz.",
         "Nation in bold: the adjudicator's own nation, shaded like the adjusted difference."},
        {"Durchgestrichen: außerhalb der Toleranz, zählt nicht für das Ergebnis des Paares, hier aber für die Differenz.",
         "Struck through: outside the tolerance, not counted in the couple's result but included in the difference here."},
        {"In den Mittelwerten enthalten, aber aus Platzgründen ohne Einzelwertungen: %1.",
         "Included in the averages, individual marks omitted for lack of space: %1."},
        {"Check-in-Liste mit Codes", "Check-in list with codes"},
        {"WR-PIN-Liste", "Adjudicator PIN list"},
        {"Protokoll der digitalen Wertung", "Electronic marking log"},

        // --- Vermerke, Status ----------------------------------------------------
        {"mittanzender Sieger", "winner dancing on"},
        {"Aufsteiger", "promoted couple"},
        {"Nr. %1 (%2): %3", "No. %1 (%2): %3"},
        {"Startliste der ESV", "ESV start list"},
        {"Disqualifikation wegen Schrittbegrenzung", "disqualification for figure restrictions"},
        {"Verwarnung wegen Schrittbegrenzung", "warning for figure restrictions"},
        {"Disqualifikation wegen Trickbegrenzung", "disqualification for trick restrictions"},
        {"Verwarnung wegen Trickbegrenzung", "warning for trick restrictions"},
        {"Probe", "rehearsal"},
        {"Trickbegrenzung (Turnierleitung)", "Trick restrictions (officials)"},
        {"Vermerke der Turnierleitung (Trickbegrenzung)", "Notes of the officials (trick restrictions)"},
        {"ausgelost (Startwert %1)", "drawn (seed %1)"},
        {"von Hand festgelegt", "set manually"},
        {"extern übernommen", "imported"},
        {"keine", "none"},
        {"offen", "open"},
        {"nachgemeldet", "late entry"},
        {"anwesend", "present"},
        {"abgemeldet", "withdrawn"},
        {"entschuldigt", "excused"},
        {"fehlt unentschuldigt", "absent without excuse"},
        {"fehlt (entsch.)", "absent (excused)"},
        {"fehlt (unentsch.)", "absent (not excused)"},
        {"startet nicht", "not starting"},
        {"nicht angetreten", "did not start"},
        {"Aufgabe", "retired"},
        {"Verletzung", "injury"},
        {"Disqualifikation", "disqualification"},
        {" (abgemeldet)", " (withdrawn)"},
        {" (entschuldigt)", " (excused)"},
        {" (entsch.)", " (excused)"},
        {" (unentsch.)", " (not excused)"},
        {" abgem.", " withdrawn"},
        {"ausgeschieden ", "eliminated "},
        {"disqualifiziert", "disqualified"},
        {"disq.", "DSQ"},
        {"%1, %2, %3: %4 statt %5", "%1, %2, %3: %4 instead of %5"},
        {"Wertungszettel mit abweichender Kreuzzahl, gewertet wie abgegeben: %1.",
         "Marking sheets with a deviating number of marks, counted as submitted: %1."},
        {"weiter", "qualified"},
        {"Weiter", "Qualified"},
        {"Erreicht", "Reached"},
        {"Status", "Status"},
        {"Zustand", "Status"},
        {"Turnier fällt aus", "Competition cancelled"},
        {" – fällt aus", " – cancelled"},
        {"Keine.", "None."},
        {"Keine weiteren als die oben genannten.", "None other than those listed above."},
        {"%1: Alle Kreuze zusammen %2 statt %3, gewertet wie eingegeben.", "%1: %2 marks in total instead of %3, counted as entered."},

        // --- Skating, Endrunde ------------------------------------------------------
        {"R10: Platz bei gleicher Summe nach Regel 10 entschieden (Mehrheit des umstrittenen Platzes).",
         "R10: place with equal totals decided by rule 10 (majority for the place in question)."},
        {"R11: Platz nach Regel 11 entschieden (alle Wertungen der betroffenen Paare wie ein Tanz).",
         "R11: place decided by rule 11 (all marks of the couples concerned taken as one dance)."},
        {"Geteilter Platz: auch Regel 11 trennt die Paare nicht.", "Shared place: rule 11 does not separate the couples."},
        {"R%1", "R%1"},
        {"geteilt", "shared"},
        {" geteilt", " shared"},
        {"Platz", "Place"},
        {"Kreuz", "Mark"},
        {"Platz %1", "Place %1"},
        {"Platzzelle|D", "DQ"},
        {"Summe", "Total"},
        {"Kreuze aus %1 Runden", "Marks from %1 rounds"},
        {"In Klammern stehen die Kreuze der einzelnen Runden; für Weiterkommen und Platz zählt die Summe.",
         "The marks of each round are shown in brackets; advancing and places are decided by the total."},
        {"Gesamtergebnis", "Overall result"},
        {"Paar", "Couple"},
        {"Einzelstarter", "Singles"},
        {"Teams", "Teams"},
        {"Team", "Team"},
        {"Einzel", "Single"},
        {" (Solo, Gruppe)", " (solo, group)"},
        {"Paare", "Couples"},
        {"Regel", "Rule"},
        {"Rang", "Rank"},
        {"Tanzplatz", "Place in dance"},
        {"Ergebnis", "Result"},
        {"Gesamt", "Overall"},
        {"Wertungsrichter: ", "Adjudicators: "},
        {"Wertungsrichter: (%1)", "Adjudicators: (%1)"},
        {"Wertungsrichter %1%2", "Adjudicator %1%2"},
        {"Spalten 1, 1–2, …: Anzahl der Wertungsrichter, die das Paar auf diesen oder einen besseren Platz gesetzt haben "
         "(Mehrheit: %1); in Klammern die Summe dieser Plätze bei gleicher Mehrheit.",
         "Columns 1, 1–2, …: number of adjudicators who placed the couple in this or a better place (majority: %1); "
         "in brackets the sum of these places for equal majorities."},
        {"D = disqualifiziert, letzter Platz der Runde; die übrigen Paare rücken auf.",
         "DQ = disqualified, last place of the round; the other couples move up."},
        {"D = disqualifiziert, ohne Platz; die dahinter platzierten Paare rücken auf.",
         "DQ = disqualified, without place; the couples placed behind move up."},
        {"D = disqualifiziert, ohne Platz; die dahinter platzierten Paare rücken auf, der letzte Platz der Runde wird nicht vergeben.",
         "DQ = disqualified, without place; the couples placed behind move up, the last place of the round is not awarded."},
        {"%1 (max. %2)", "%1 (max. %2)"},
        {"%1: Platz", "%1: place"},
        {"Technik", "Technique"},
        {"Choreografie", "Choreography"},
        {"Image", "Image"},
        {"Show", "Show"},
        {"Musik", "Music"},
        {"D = disqualifiziert, ohne Platz; der frei gewordene Platz bleibt unbesetzt (TSO C 19.1).",
         "DQ = disqualified, without place; the vacated place remains unfilled (TSO C 19.1)."},
        {"Die Endrunde ist noch nicht auswertbar.", "The final cannot be evaluated yet."},
        {"Je Tanz die Wertungen in WR-Reihenfolge und der Tanzplatz.",
         "Per dance the marks in adjudicator order and the place in the dance."},
        {"Plätze 1 bis %1 je Tanz, jeder Platz genau einmal", "Places 1 to %1 per dance, each place exactly once"},

        // --- Wertungsrichterzettel, Stichrunde, AJS -----------------------------------
        {"Turnierort", "Venue"},
        {"Datum", "Date"},
        {"Bereich", "Region"},
        {"Liga", "League"},
        {"Startnummer", "Number"},
        {"Kreuz / Platz", "Mark / place"},
        {"Unterschrift", "Signature"},
        {"UNTEN", "LOWER"},
        {"OBEN", "UPPER"},
        {"%1 Kreuze je Tanz", "%1 marks per dance"},
        {"%1 Kreuze", "%1 marks"},
        {"Kreuzvorgabe", "Marks required"},
        {"Majorität bei", "Majority at"},
        {"Wertungen der %1", "Marks of the %1"},
        {"Rundenauslosung für die %1", "Heats for the %1"},
        {"Startfolge der Solotänze: %1", "Solo starting order: %1"},
        {"Tanzfolge: ", "Order of dances: "},
        {"Platz eigene Gruppe", "Rank own group"},
        {"Baustein|absolute Wertung nach Regelwerk", "absolute judging as ruled"},
        {"Baustein|absolute Wertung mit Skating", "absolute judging with skating"},
        {"Baustein|Aufsteiger", "promoted couples"},
        {"Baustein|Begegnungen im K.-o.-System", "knock-out encounters"},
        {"Baustein|Buchstabenwertung", "letter marks"},
        {"Baustein|Einstufung in Klassen", "grading into classes"},
        {"Baustein|Rundenfolge für Einzel nach TSO", "round sequence for couples"},
        {"Baustein|Auswahl der Weiterkommenden nach TSO", "selection of couples going through"},
        {"Baustein|Entscheidung der Turnierleitung", "decision of the officials"},
        {"Baustein|Startfolge auf- oder absteigend", "ascending or descending order"},
        {"Baustein|Startfolge je Runde gelost", "order drawn per round"},
        {"Baustein|geteilte Plätze", "shared places"},
        {"Baustein|geloste Gruppen", "drawn heats"},
        {"Baustein|Kreuzmehrheit", "majority of marks"},
        {"Baustein|Schnitt nach Kreuzen", "cut by marks"},
        {"Baustein|Summe der Kreuze", "sum of marks"},
        {"Baustein|Majoritätssystem", "skating majority"},
        {"Baustein|Summe der Noten", "sum of scores"},
        {"Baustein|Platzierung nach Rangfolge", "places by ranking"},
        {"Baustein|Schnitt nach Punkten", "cut by points"},
        {"Baustein|Schnitt nach Rangfolge", "cut by ranking"},
        {"Baustein|Rundenstärke", "couples per round"},
        {"Baustein|Rundentabelle", "round table"},
        {"Baustein|Setzliste", "seeding"},
        {"Baustein|Skatingsystem", "skating system"},
        {"Baustein|Stichrunde nach Skating", "run-off by skating"},
        {"Baustein|untere Wertungen", "lower marks"},
        {"Baustein|Rundenfolge nach WDSF Open", "WDSF Open round sequence"},
        {"Baustein|Zielzahl", "target number"},
        {"Baustein|Ziffernsumme", "sum of figures"},
        {"Freilos", "Bye"},
        {"Dazu %1 mit Freilos.", "Plus %1 with a bye."},
        {"Im Kleinen Finale: Nr. %1.", "In the small final: No. %1."},
        {"%1 (ausgefallen)", "%1 (withdrawn)"},
        {"Tänze: %1", "Dances: %1"},
        {" (Gruppe)", " (Group)"},
        {"Startfolge der Solotänze", "Solo starting order"},
        {" Pos.", " pos."},
        {"Pos. = Startposition des Paares im Solotanz.", "Pos. = starting position of the couple in the solo dance."},
        {"Je Solotanz die Startposition des Paares. ", "Per solo dance the starting position of the couple. "},
        {"Startfolge: %1", "Starting order: %1"},
        {"Qualifizierte Paare für die %1", "Couples qualified for the %1"},
        {"Ausgeschiedene Paare der %1", "Couples eliminated in the %1"},
        {"Namen der Wertungsrichter", "Names of adjudicators"},
        {"Ergebnis der %1", "Result of the %1"},
        {"Ergebnis: %1", "Result: %1"},
        {"Qual. für die %1", "Qual. for the %1"},
        {"Qualifiziert: %1", "Qualified: %1"},
        {"Platz von", "Place from"},
        {"Platz bis", "Place to"},
        {"Geschlagene Paare", "Couples beaten"},
        {"Individuelle Wertungen", "Individual marks"},
        {"Platz: %1", "Place: %1"},
        {"Platz: %1 von %2 Paaren · geschlagene Paare: %3", "Place: %1 of %2 couples · couples beaten: %3"},
        {"Vorläufige Wertungstabelle", "Preliminary marking sheet"},
        {"Wertungstabelle Skating", "Skating table"},
        {"Platz in Tanz", "Place in dance"},
        {"Regel 10 (Anzahl der Tanzplätze und deren Summe)", "Rule 10 (number of dance places and their sum)"},
        {"Regel 11 (Anzahl der Einzelwertungen und deren Summe)", "Rule 11 (number of individual marks and their sum)"},
        {"Kein Gleichstand in der Summe; Regel 10 und 11 wurden nicht gebraucht.", "No tie in the total; rules 10 and 11 were not needed."},
        {"Ergebnis nach LTV", "Result by regional federation"},
        {"Ohne LTV", "No regional federation"},
        {"Punkte und Aufstieg", "Points and promotion"},
        {"geschlagen", "beaten"},
        {"ja", "yes"},
        {"Platzierung", "Placing"},
        {"Punkte neu", "New points"},
        {"Platzierungen neu", "New placings"},
        {"Punkte: %1 je geschlagenem, nicht platzgleichem Paar, höchstens %2; für vordere Plätze gelten Mindestpunkte. Der höhere Wert zählt.", "Points: %1 per couple beaten (ties excluded), %2 at most; minimum points apply to the leading places. The higher value counts."},
        {"Platzierung: Teilnahme am Finale und mindestens %1 % von %2 Teilnehmern geschlagen.", "Placing: took part in the final and beat at least %1 % of %2 participants."},
        {"In dieser Altersgruppe wird kein Startbuch geführt.", "No start book is kept in this age group."},
        {"Aufstieg in die %1-Klasse: %2. Er gilt sofort.", "Promotion to class %1: %2. It takes effect immediately."},
        {"„Neu“ rechnet mit dem Stand, der beim Check-in aus dem Startbuch eingetragen wurde, und mit früheren Turnieren dieser Veranstaltung. Bei Abweichungen gilt die offizielle Rangliste.", "“New” is based on the start book as entered at check-in and on earlier competitions of this event. If in doubt, the official ranking list applies."},
        {"Platz LTV", "Place in federation"},
        {"Platz gesamt", "Overall place"},
        {"Platz LTV: Reihenfolge der Paare desselben Verbands im Gesamtergebnis.", "Place in federation: order of the couples of the same federation in the overall result."},
        {"Ausgefüllte Wertungsrichterzettel", "Completed adjudicator sheets"},
        {"Ausgefüllt aus den erfassten Wertungen", "Completed from the recorded marks"},
        {"WDSF-Turnierbericht", "WDSF competition report"},
        {"___ Kreuze", "___ marks"},
        {"___ Kreuze je Tanz", "___ marks per dance"},
        {"Stichrunde", "Dance-off"},
        {"Stichrunde um Platz 1", "Dance-off for 1st place"},
        {"Stichrunde um Platz %1", "Dance-off for place %1"},
        {"Stichrunde um Platz %1 (Skating): ", "Dance-off for place %1 (skating): "},
        {"Eine Stichrunde um Platz %1 ist angesetzt, aber noch nicht ausgewertet; dieser Platz steht noch nicht fest.",
         "A dance-off for place %1 is scheduled but not yet evaluated; this place is not yet final."},
        {"Platzierungsrunde zur Qualifikation", "Placement round for qualification"},
        {"Relegation", "Relegation"},
        {"Platzierungsrunde zur Relegation", "Placement round for relegation"},
        {"Platzierungsrunde zur Relegation: Rang %1. Startplatz in der 1. Bundesliga: %2",
         "Placement round for relegation: rank %1. Place in the 1st division: %2"},
        {"Die Platzierungsrunde zur Qualifikation ist noch nicht ausgewertet; die Plätze ab %1 stehen noch nicht fest.",
         "The placement round for qualification has not been evaluated yet; the places from %1 are not final."},
        {"Platzierungsrunde zur Qualifikation: Platz %1. Qualifiziert: %2", "Placement round for qualification: place %1. Qualified: %2"},
        {"; weiterhin gleich um den letzten Platz: %1", "; still equal for the last place: %1"},
        {" Auch nach der Stichrunde gleich: Der Platz bleibt geteilt.", " Still equal after the dance-off: the place remains shared."},
        {"Stichrunde Meisterschaftsqualifikation", "Dance-off for championship qualification"},
        {"Angesetzt durch: ", "Ordered by: "},
        {"Gruppe %1: Sie werten %2.", "Group %1: you mark %2."},
        {"Finale: In jeder Spalte bekommt jedes Paar einen eigenen Wert, kein Wert doppelt.",
         "Final: in each column every couple gets its own score, no score twice."},
        {"%1 Kreuze je Spalte für die höchsten Werte. Gleiche Werte sind erlaubt, nicht aber an der Grenze zwischen Kreuz und keinem Kreuz.",
         "%1 marks per column for the highest scores. Equal scores are allowed, but not at the limit between mark and no mark."},
        {"In Klammern der Platz beim Wertungsrichter; – = nicht getanzt", "In brackets the place given by the adjudicator; – = not danced"},
        {"x = Kreuz; – = nicht getanzt", "x = mark; – = not danced"},
        {"Gruppentanz: ein Wert je Paar (zählt für beide Komponenten). Solotanz: je Komponente ein Wert.",
         "Group dance: one score per couple (counts for both components). Solo dance: one score per component."},
        {"Erlaubte Werte: %1 bis %2 in Schritten von %3.", "Permitted scores: %1 to %2 in steps of %3."},
        {" Solo ", " Solo "},
        {" (S)", " (S)"},
        {" (Solo)", " (Solo)"},
        {"Unterschrift Wertungsrichter", "Adjudicator's signature"},
        {"Ergebnis (absolute Wertung)", "Result (absolute judging system)"},
        {"Je Auftritt eine Note, die beste ist %1. Erlaubte Werte: %1 bis %2 in Schritten von %3.",
         "One mark per performance, the best is %1. Permitted marks: %1 to %2 in steps of %3."},
        {"Noten je Auftritt", "Marks per performance"},
        {"Auftritt", "Performance"},
        {"Mannschaft", "Team"},
        {"Abzug", "Deduction"},
        {"* kein Wert im Toleranzfenster: Mittel aller Werte der Gruppe",
         "* no score within the tolerance window: mean of all scores of the group"},
        {"ausg.", "out"},
        {"Je Vortrag und Komponente ein Wert.", "One mark per performance and component."},
        {"nach der Runde", "after the round"},
        {"[ ] = außerhalb des Toleranzfensters gestrichen; ausg. = für diese Runde ausgefallen",
         "[ ] = discarded, outside the tolerance window; out = dropped out in this round"},
        {"Stichrunden", "Dance-offs"},
        {"Anlass", "Reason"},
        {"Platz 1 (Gleichstand nach Skating)", "1st place (tie after skating)"},
        {"Meisterschaftsqualifikation", "Championship qualification"},
        {"Wertung noch nicht vollständig", "Marking not yet complete"},
        {"Zählt nicht: Das Ergebnis der Endrunde wurde geändert, die Paare teilen den Platz nicht mehr",
         "Not counted: the result of the final was changed, the couples no longer share the place"},
        {"Zählt nicht: Das Ergebnis wurde geändert, die Stichrunde passt nicht mehr dazu",
         "Not counted: the result was changed, the dance-off no longer matches it"},

        // --- Auslosung, Runden ---------------------------------------------------------
        {"Alle Tänze", "All dances"},
        {"Pos.", "Pos."},
        {"Gruppe", "Heat"},
        {"%1 Paare · Auslosung: %2.", "%1 couples · draw: %2."},
        {"Je Tanz die Startposition des Paares. ", "Per dance the starting position of the couple. "},
        {"Je Tanz die Gruppe, in der das Paar tanzt. ", "Per dance the heat in which the couple dances. "},
        {"Auslosung: ", "Draw: "},
        {"%1: %2 Paare", "%1: %2 couples"},
        {"Kombiniertes Turnier: gemeinsam getanzt in „%1“, gezählt nur die Paare dieses Turniers. Die Kreuze gelten für das gemeinsame Feld.",
         "Combined competition: danced jointly in “%1”, only the couples of this competition are counted. The marks apply to the joint field."},
        {"Weiter in die %1", "Qualified for the %1"},
        {"Weiter in das %1", "Qualified for the %1"},
        {"nächste Runde", "next round"},
        {"Redance am Schnitt", "Re-dance at the cut"},
        {"Punkte von %1 bis %2, dazu für die Besten einen Buchstaben: je %3-mal A, B, C und D, den übrigen X.", "Points from %1 to %2, plus a letter for the best: A, B, C and D %3 times each, X for the others."},
        {"Bitte je Starter genau eine Klasse eintragen: %1.", "Please enter exactly one class per competitor: %1."},
        {"%1: %2 bis %3 Punkte", "%1: %2 to %3 points"},
        {"Setzliste", "Seeding list"},
        {"Ergebnis der Sichtung", "Result of the classification round"},
        {"Buchstaben", "Letters"},
        {"Anzahl", "Number"},
        {"Redance", "Re-dance"},
        {"Jeder mit jedem, in allen Tänzen gleich", "Everyone with everyone, the same in all dances"},
        {"Durchgang", "Turn"},
        {"Wertung", "Judged"},
        {"Nr. %1 ohne Wertung", "No. %1 not judged"},
        {"ohne Nr. %1", "without No. %1"},
        {"Wer mehrfach tanzt, wird nur im ersten Durchgang gewertet (TAF F.4).", "Those dancing more than once are judged in their first turn only (TAF F.4)."},
        {"In der Präsentation tanzen die Partner des ersten Tanzes.", "In the presentation round the partners of the first dance dance together."},
        {"Im Kleinen Finale: Nr. %1. Dessen Sieger tanzt auch im Großen Finale.", "In the small final: No. %1. Its winner also dances in the grand final."},
        {"Vorläufig: Der Sieger ist disqualifiziert, die beiden Nächsten tanzen noch um Platz 1.", "Provisional: the winner is disqualified, the next two still dance for 1st place."},
        {" Auch nach der Stichrunde gleich.", " Still equal after the dance-off."},
        {"Redance am Schnitt nach der %1 (Skating): Rang %2. Weiter: %3", "Re-dance at the cut after the %1 (skating): rank %2. Qualified: %3"},
        {"; weiterhin gleich: %1.", "; still equal: %1."},
        {"%1 im Großen Finale, %2 im Kleinen Finale", "%1 in the grand final, %2 in the small final"},
        {"Verwarnungen (TAF H.9)", "Warnings (TAF H.9)"},
        {"Kreuzgleichstand am Schnitt", "Equal marks at the cut"},
        {"In der Hoffnungsrunde: Nr. %1.", "In the re-dance: No. %1."},
        {"Direkt qualifiziert: Nr. %1.", "Qualified directly: No. %1."},
        {"%1 direkt weiter, %2 in der Hoffnungsrunde", "%1 advance directly, %2 in the re-dance"},
        {"dazu %1 direkt Qualifizierte", "plus %1 qualified directly"},
        {"%1 von %2 Paaren erreichen das %3.", "%1 of %2 couples reach the %3."},
        {"%1 von %2 Paaren erreichen die %3.", "%1 of %2 couples reach the %3."},
        {"Kreuze", "Marks"},
        {"Kreuze je Tanz", "Marks per dance"},
        {"Punkte", "Points"},
        {"Geschl.", "Beaten"},
        {"Geschl. = Zahl der geschlagenen Teilnehmenden (%1); disqualifizierte Paare zählen nicht mit.",
         "Beaten = number of competitors beaten (%1); disqualified couples are not counted."},
        {"Angabe des Programms", "provided by the program"},
        {"Ausgefallene Paare erhalten ab dem betroffenen Tanz kein Kreuz.",
         "Withdrawn couples receive no mark from the affected dance onwards."},
        {"Angabe des Programms, nach dieser TSO-Fassung keine Pflicht",
         "provided by the program, not required by this version of the TSO"},
        {"In dieser Runde ist kein Paar ausgeschieden.", "No couple was eliminated in this round."},
        {"%1 Paare ausgeschieden. Kreuze dieser Runde liegen nicht vor; angegeben ist der Platzbereich der Runde.",
         "%1 couples eliminated. The marks of this round are not available; the range of places of the round is given."},
        {"%1 Paare ausgeschieden; gleich viele Kreuze ergeben denselben Platzbereich.",
         "%1 couples eliminated; equal marks give the same range of places."},
        {"Kreuzvorgabe: %1 Kreuze je Wertungsrichter und Tanz.", "Marks required: %1 per adjudicator and dance."},
        {"Eingabe als Kreuzsumme je Paar; Einzelkreuze liegen nicht vor.",
         "Entered as total marks per couple; individual marks are not available."},
        {"Ausgefallene Paare erhalten ab dem betroffenen Tanz kein Kreuz (TSO F I 6.7.4).",
         "Couples who dropped out receive no marks from the dance concerned onwards (TSO F I 6.7.4)."},
        {"Runde vor dem Finale", "Round before the final"},
        {"Vor- und Zwischenrunden", "First and intermediate rounds"},
        // --- Kombiniertes Turnier (TSO F I 6.1/6.2, 7.1.10) --------------------
        {"Teilergebnis %1", "Partial result %1"},
        {"Gesamtergebnis (gemeinsam mit „%1“)", "Overall result (together with “%1”)"},
        {"Die Plätze dieses Turniers stehen unter „%1“.", "The places of this competition are listed under “%1”."},
        {"Plätze laut Gesamtergebnis (%1).", "Places as in the overall result (%1)."},
        {"Plätze nach der Platzierung in der eigenen Startgruppe bzw. Startklasse, neu durchnummeriert; geteilte Plätze "
         "bleiben geteilt (%1).",
         "Places by ranking within the own age group or class, renumbered; shared places stay shared (%1)."},
        {"Kombiniert mit „%1“: das Teilergebnis gibt es erst nach dessen Endrunde.",
         "Combined with “%1”: the partial result is available after its final."},
        {"Kombiniertes Turnier: gemeinsam getanzt in „%1“, Plätze getrennt je Ursprungsturnier.",
         "Combined competition: danced together in “%1”, places determined separately for each original competition."},
        {"Kombiniertes Turnier: gemeinsam getanzt, Plätze getrennt je Ursprungsturnier.",
         "Combined competition: danced together, places determined separately for each original competition."},
        {"Ausgeschiedene Paare nach Kreuzen; gleich viele Kreuze ergeben denselben Platzbereich.",
         "Eliminated couples by marks; equal marks give the same range of places."},
        {"Absolut gewertete Runden (AJS): ausgeschiedene Paare nach Punkten; gleiche Punktzahl ergibt denselben Platzbereich.",
         "Rounds judged with the absolute judging system (AJS): eliminated couples by points; equal points give the same range of places."},
        {"Geteilter Platz: gleiche Gesamtpunktzahl.", "Shared place: equal total points."},
        {"Kreuze dieser Runde liegen nicht vor (%1): angegeben ist der Platzbereich aller in der Runde ausgeschiedenen "
         "Paare.",
         "The marks of this round are not available (%1): the range of places of all couples eliminated in the round "
         "is given."},
        {"Je Tanz die Kennungen der Wertungsrichter mit Kreuz (· = kein Kreuz); fett = weiter.",
         "Per dance the codes of the adjudicators who marked the couple (· = no mark); bold = qualified."},
        {"Erfasst wurden nur Kreuzsummen.", "Only total marks were entered."},
        {"%1 Paare, Kreuzvorgabe %2, weiter: %3 Paare", "%1 couples, marks required %2, qualified: %3 couples"},
        {"Runden", "Rounds"},
        {"Ergebnis liegt noch nicht vor.", "Result not yet available."},
        {"* gesetzt für die 1. Zwischenrunde, ** für die 2. Zwischenrunde (Sternchenpaare).",
         "* seeded into intermediate round 1, ** into intermediate round 2 (star couples)."},

        // --- Nationen, Vereine, Startlisten -------------------------------------------
        {"Nationen", "Nations"},
        {"Nation", "Nation"},
        {"%1 Paare aus %2 Nationen.", "%1 couples from %2 nations."},
        {"Verein", "Club"},
        {"Vereine", "Clubs"},
        {"%1 Vereine.", "%1 clubs."},
        {"LTV", "Regional association"},
        {"Duelle: %1", "Duels: %1"},
        {"Duell", "Duel"},
        {"gegen", "versus"},
        {"tanzt allein", "dances alone"},
        {"Club", "Club"},
        {"Startende Paare", "Starting couples"},
        {"Nicht startend", "Not starting"},
        {"Vermerk", "Note"},
        {"%1 von %2 gemeldeten Paaren starten.", "%1 of %2 entered couples are starting."},
        {"%1 entschuldigt", "%1 excused"},
        {"%1 abgemeldet", "%1 withdrawn"},
        {"%1 Paare gemeldet", "%1 couples entered"},
        {", davon ", ", of which "},
        {"Veranstalter", "Organiser"},
        {"Ausrichter", "Host"},
        {"Veranstalter:", "Organiser:"},
        {"Ausrichter:", "Host:"},
        {"TL:%1", "TD:%1"},
        {"BS:%1", "Ass.:%1"},
        {"Aufstieg durch Beschluss", "Promotion by decision"},
        {"%1: Equality-Paar, ohne Aufstiegswertung (Pilot DVET, %2)",
         "%1: equality couple, no promotion points or placings (DVET pilot, %2)"},
        {"Bemerkung", "Remark"},
        {"nicht zulässig: ", "not permitted: "},
        {"Plätze 1 bis 3 müssen aufsteigen (%1); nicht erfasst bei Nr. %2.",
         "Places 1 to 3 must be promoted (%1); not entered for No. %2."},
        {"; eingetragen über die Erfassungsmaske (TSO D 5.5.6).", "; entered via the entry form (TSO D 5.5.6)."},

        // --- Turnierbericht, Unterlagen ----------------------------------------------
        {"Angabe", "Item"},
        {"Wert", "Value"},
        {"Wertungsgericht", "Adjudicators"},
        {"WR", "Adj."},
        {"WR %1", "Adj. %1"},
        {"%1 (ausgefallen)", "%1 (withdrawn)"},
        {"%1 (ersetzt)", "%1 (replaced)"},
        {"Name", "Name"},
        {"Verein / Land", "Club / Country"},
        {"Lizenznummer", "License no."},
        {"Wertungsrichter %1", "Adjudicator %1"},
        {"Offizielle des Turniers", "Officials of the Competition"},
        {"feste Gruppen nach Startnummer", "fixed heats by number"},
        {"WDSF-Prüfsummen", "WDSF Checksums"},
        {"Dem Turnier sind weder Turnierleitung noch Wertungsrichter zugeteilt.", "No officials or adjudicators are assigned to the competition."},
        {"Prüfsummen werden nur bei WDSF-Turnieren vereinbart.", "Checksums are agreed at WDSF competitions only."},
        {"Turnierleiter", "Tournament Director"},
        {"Supervisor", "Supervisor"},
        {"Supervisor: ", "Supervisor: "},
        {"Supervisor:", "Supervisor:"},
        {"Begründung des Supervisors: ", "Reason given by the Supervisor: "},
        {"WR:%1", "Adj.:%1"},
        {"Beisitzer", "Assessor"},
        {"Turnierleiter: ", "Tournament Director: "},
        {"Beisitzer: ", "Assessor: "},
        {"Turnierleiter:", "Tournament Director:"},
        {"Beisitzer:", "Assessor:"},
        {"Turnierleitung", "Officials"},
        {"Chairperson:", "Chairperson:"},
        {"Chairperson", "Chairperson"},
        {"Chairman", "Chairperson"},
        {"Protokoll", "Scrutineer"},
        {"Musik/DJ", "Music/DJ"},
        {" – Signatur digital in der ESV (TSO D 7.2)", " – signed digitally in the ESV (TSO D 7.2)"},
        {"Turnier", "Competition"},
        {"Turnier %1", "Competition %1"},
        {"Turniere", "Competitions"},
        {"Turniere: ", "Competitions: "},
        {"Turniernummer", "Competition number"},
        {"Turniernummer ", "Competition number "},
        {"Regelwerk", "Rules"},
        {"Angesetzt", "Scheduled"},
        {" Uhr", ""},
        {"Beginn / Ende", "Start / end"},
        {"Beginn", "Start"},
        {"Zuschauer", "Spectators"},
        {"Paare gemeldet", "Couples entered"},
        {"%1 (davon %2 nachgemeldet), %3 abgemeldet", "%1 (of which %2 late entries), %3 withdrawn"},
        {"Paare angetreten", "Couples started"},
        {"Nicht angetreten", "Did not start"},
        {"Nicht übernommen", "Not transferred"},
        {"Nr. %1 noch im Partnerturnier gemeldet, nicht mitgetanzt", "No. %1 still entered in the partner competition, did not dance"},
        {"%1 entschuldigt, %2 unentschuldigt", "%1 excused, %2 not excused"},
        {"Allgemeine Angaben", "General information"},
        {"Entscheidung / Begründung", "Decision / reason"},
        {"Eingesetzte Aktive: Nr. %1 %2", "Dancers used: No. %1 %2"},
        {"Aktive nicht erfasst: %1", "Dancers not recorded: %1"},
        {"DTV-ID", "DTV ID"},
        {"MIN", "MIN"},
        {"alle", "all"},
        {"Ausfälle und Disqualifikationen", "Withdrawals and disqualifications"},
        {"Art", "Type"},
        {"ab Tanz", "from dance"},
        {"Begründung", "Reason"},
        {"Begründung der Chairperson: ", "Reason given by the Chairperson: "},
        {"Begründung des Turnierleiters: ", "Reason given by the Tournament Director: "},
        {"Mittanzende Sieger und Aufsteiger", "Winners dancing on and promoted couples"},
        {"Schrittbegrenzung (Kontrollkommission)", "Figure restrictions (invigilator)"},
        {"Vermerke der Kontrollkommission", "Invigilator's notes"},
        {"Hinweis: ", "Note: "},
        {"Anlage: Protokoll der Kontrollkommission (TSO F I 10.1.3) ☐ beigefügt",
         "Enclosure: invigilator's report (TSO F I 10.1.3) ☐ attached"},
        {"Entscheidungen und Vermerke", "Decisions and notes"},
        {"Zeit", "Time"},
        {"Text", "Text"},
        {"Besondere Vorkommnisse", "Special incidents"},
        {"am %1, dem %2", "on %1, %2"},
        {"in %1.", "in %1."},
        {"Nummer", "Number"},
        {"Kürzel", "Code"},
        {"Inhalt der Unterlagen", "Contents of the documents"},
        {"Unterlage", "Document"},
        {"Beigefügt", "Attached"},
        {"Wertungszettel der Wertungsrichter", "Adjudicators' marking sheets"},

        // --- Urkunden, Startnummern -------------------------------------------------
        {", den ", ", "},
        {"Nr. %1", "No. %1"},
        {"Vorläufig gesperrt", "Provisionally blocked"},
        {"Urkunde", "Certificate"},

        // --- Veranstaltungslisten ------------------------------------------------------
        {"Kennung", "Code"},
        {"%1 Wertungsrichter.", "%1 adjudicators."},
        {"Wertungspanel %1", "Panel %1"},
        {"Funktion", "Role"},
        {"Es sind keine Wertungsrichter erfasst.", "No adjudicators have been entered."},
        {" (Nr. %1)", " (No. %1)"},
        {"%1 Starter.", "%1 competitors."},
        {"Ohne Datum", "No date"},
        {"Fläche", "Floor"},
        {"Meldungen", "Entries"},
        {"%1 Turniere, %2 Meldungen.", "%1 competitions, %2 entries."},
        {"Tanz %1: ______________________", "Dance %1: ______________________"},
        {"Auswertung", "Scrutineering"},

        // --- Check-in ---------------------------------------------------------------
        {"Check-in-Liste mit Codes – %1%2", "Check-in list with codes – %1%2"},
        {" (Seite %1)", " (page %1)"},
        {"Code mit dem Handscanner ins Suchfeld des Check-ins scannen; der Dialog öffnet sich sofort.",
         "Scan the code with the hand scanner into the check-in search field; the dialog opens immediately."},
        {"Nr. ", "No. "},
        {"An diesem Tag sind keine Paare gemeldet und keine Wertungsrichter eingesetzt.",
         "No couples are entered and no adjudicators are assigned on this day."},

        // --- Digitale Wertung (digilisten.cpp) ---------------------------------------
        {"WR-PIN-Liste · %1", "Adjudicator PIN list · %1"},
        {"Vertraulich: Karten ausschneiden, persönlich übergeben, Restliste einsammeln. Der QR-Code meldet einmal an, "
         "danach gilt die PIN.",
         "Confidential: cut out the cards, hand them over in person, collect the rest of the list. The QR code signs in "
         "once, after that the PIN applies."},
        {"Vertraulich: Karten ausschneiden, persönlich übergeben, Restliste einsammeln.",
         "Confidential: cut out the cards, hand them over in person, collect the rest of the list."},
        {"Findet die Digi-App den Turnierrechner nicht: %1", "If the Digi app does not find the competition computer: %1"},
        {"Gerät mit dem Turnier-WLAN verbinden, in der Digi-App das Turnier wählen und PIN eingeben.",
         "Connect the device to the competition Wi-Fi, choose the competition in the Digi app and enter the PIN."},
        {"Adresse: siehe Turnierrechner, „Digis einrichten …“", "Address: see the competition computer, “Set up Digis …”"},
        {"Adresse für die Eingabe von Hand: %1", "Address for manual entry: %1"},
        {"Seite %1 von %2 · gedruckt %3", "Page %1 of %2 · printed %3"},
        {"PIN", "PIN"},
        {"QR: einmalige Anmeldung", "QR: one-time sign-in"},
        {"Gerät mit dem Turnier-WLAN verbinden, QR-Code scannen oder Adresse öffnen und PIN eingeben.",
         "Connect the device to the competition Wi-Fi, scan the QR code or open the address and enter the PIN."},
        {"Kettenprüfung: %1", "Chain check: %1"},
        {"nicht geprüft", "not checked"},
        {"Protokolldatei: %1 (vollständige Bögen mit Prüfsumme)", "Log file: %1 (complete sheets with checksum)"},
        {"Ereignis", "Event"},
        {"Wertungsbögen der digitalen Wertung", "Adjudicators’ sheets of the digital judging"},
        {"Abgegeben: %1 · WDSF-Prüfsumme: %2", "Submitted: %1 · WDSF checksum: %2"},
        {"Unterschrift: %1", "Signature: %1"},
        {"Am Gerät unterschrieben: %1", "Signed on the device: %1"},
        {"Beschreibung", "Description"},
        {"Keine Einträge für diese Auswahl.", "No entries for this selection."},
        {"Jede Zeile der Protokolldatei trägt den SHA-256-Hash ihrer Vorzeile; nachträgliche Änderungen unterbrechen die "
         "Kette.",
         "Each line of the log file carries the SHA-256 hash of the previous line; later changes break the chain."},

        // Abgleich der digitalen Wertung
        {"Abgleich der digitalen Wertung", "Check of electronic marks"},
        {"Übersicht", "Overview"},
        {"kein Kreuz", "no mark"},
        {"leer", "blank"},
        {"nicht festgehalten", "not recorded"},
        {"Verglichene Bögen", "Sheets compared"},
        {"ohne Abweichung", "no difference"},
        {"mit Abweichung", "with differences"},
        {"Abweichende Wertungen", "Differing marks"},
        {"Vom Papier erfasst", "Entered from paper"},
        {"Sonst nicht verglichen", "Otherwise not compared"},
        {"Korrekturen am Gerät", "Corrections on the device"},
        {"%1 Nr. %2: %3 → %4", "%1 No. %2: %3 → %4"},
        {"Kein Bogen verglichen.", "No sheet compared."},
        {"Keine Abweichung. Verglichene Bögen: %1.", "No difference. Sheets compared: %1."},
        {"Keine Abweichung. Verglichene Bögen: %1, Runden: %2.", "No difference. Sheets compared: %1, rounds: %2."},
        {"Abweichende Wertungen: %1, in %2 von %3 verglichenen Bögen.", "Differing marks: %1, in %2 of %3 sheets compared."},
        {"Vom Papier erfasst, nicht verglichen: %1", "Entered from paper, not compared: %1"},
        {"Digital gewertet, aber die Abgabe liegt auf diesem Rechner nicht vor, nicht verglichen: %1",
         "Judged electronically, but the submission is not on this computer, not compared: %1"},
        {"Digital abgegeben, gewertet ist die Eingabe am Turnierrechner, nicht verglichen: %1",
         "Submitted electronically, but the entry on the competition computer counts, not compared: %1"},
        {"Tänze oder Art der Wertung nach der Abgabe geändert, nicht verglichen: %1",
         "Dances or judging method changed after submission, not compared: %1"},
        {"Zur Korrektur geöffnet, neue Abgabe fehlt noch: %1", "Reopened for correction, new submission still missing: %1"},
        {"Digital abgegeben, aber ohne Wertung in der Runde: %1", "Submitted electronically, but no marks in the round: %1"},
        {"Noch ohne Abgabe und Wertung: %1", "No submission and no marks yet: %1"},
        {"Digital abgegeben, gehört nicht mehr zum Wertungsgericht dieser Runde: %1",
         "Submitted electronically, no longer on the panel of this round: %1"},
        {"%1: auf dem Bogen, aber nicht mehr in der Runde: Nr. %2", "%1: on the sheet but no longer in the round: No. %2"},
        {"%1: in der Runde, aber nicht auf dem Bogen: Nr. %2", "%1: in the round but not on the sheet: No. %2"},
        {"Abgegeben", "Submitted"},
        {"Gültig", "Valid"},
        {"Geändert", "Changed"},
        {"Durch", "By"},
        {"bis %1", "by %1"},
        {"am Turnierrechner erfasst, nachdem %1 den Bogen zur Korrektur geöffnet hat: %2", "entered on the competition computer after %1 had reopened the sheet for correction: %2"},
        {"nach %1", "after %1"},
        {"Rechner „%1“", "Computer “%1”"},
        {"nur Punkte je Wertungsgebiet", "points per judging area only"},
        {"Startnummern der Runde nach der Abgabe geändert, nur zum Teil vergleichbar: %1", "Numbers in the round changed after submission, only partly comparable: %1"},
        {"In dieser Runde ausgefallen, nicht verglichen: %1", "Dropped out in this round, not compared: %1"},
        {"Nicht enthalten: %1 digital abgegebene Bögen aus stornierten oder neu angelegten Runden. Sie stehen im Protokoll der digitalen Wertung.",
         "Not included: %1 electronically submitted sheets from cancelled or recreated rounds. They are in the electronic marking log."},
        {"%1: Korrekturen am Gerät", "%1: corrections on the device"},
        {"Geöffnet", "Reopened"},
        {"Neu abgegeben", "Resubmitted"},
        {"Unterschied zur vorigen Abgabe", "Difference from the previous submission"},
        {"noch nicht", "not yet"},
        {"keiner", "none"},
        {"%1: Änderungen am Turnierrechner, die nicht mehr gelten", "%1: changes on the competition computer that no longer apply"},
        {"Änderung", "Change"},
        {"Vertraulich: nur für Turnierleitung und Chairperson. Nicht aushängen und nicht veröffentlichen.",
         "Confidential: for the officials and the chairperson only. Do not display or publish."},
        {"Nicht verglichen: %1 vom Papier erfasst, %2 aus anderen Gründen (siehe Runde).",
         "Not compared: %1 entered from paper, %2 for other reasons (see round)."},
        {"Protokoll der digitalen Wertung: %1", "Electronic marking log: %1"},
        {"liegt auf diesem Rechner nicht vor", "not on this computer"},
        {"Das Protokoll ist nicht vollständig nachweisbar. Der Abgleich zeigt nur, was noch vorhanden ist.",
         "The log cannot be verified completely. This check only shows what is still available."},
        {"Verglichen ist der zuletzt am Gerät abgegebene Bogen jedes Wertungsrichters mit der Wertung, die beim Druck gilt.",
         "Compared: the last sheet each adjudicator submitted on the device with the marks valid at the time of printing."},
        {"„nicht festgehalten“: Dazu liegt kein Eintrag vor. Gründe für Änderungen am Turnierrechner werden nicht abgefragt.", "“not recorded”: there is no entry for this. Reasons for changes on the competition computer are not requested."},
        {"„bis …“: Die Änderung ist erst beim Öffnen der Veranstaltung aufgefallen, sie kann älter sein.",
         "“by …”: the change was only noticed when the event was opened; it may be older."},

        // --- Vom Kern als Daten gelieferte Sätze (Schrittbegrenzung, Stichrunde) -------
        {"Startnummer %1: mehr als ein Schrittvermerk in %2 (je Runde höchstens einer)",
         "Start number %1: more than one figure restriction note in %2 (at most one per round)"},
        {"Schrittvermerk ohne vorausgehende Vorrunde oder General Look: eine Schrittkontrolle ist dann nicht "
         "vorgesehen (TSO F I 10.1.4)",
         "Figure restriction note without a preceding first round or general look: no figure check is provided for "
         "in that case (TSO F I 10.1.4)"},
        {"Startnummer %1: zweite Verwarnung wegen Schrittbegrenzung im selben Turnier – nach %2 ist das Paar zu "
         "disqualifizieren",
         "Start number %1: second warning for figure restrictions in the same competition – according to %2 the "
         "couple must be disqualified"},
        {"%1 Nr. %2", "%1 No. %2"},
        {"Stichrunde um Platz 1 (Skating): %1.", "Dance-off for 1st place (skating): %1."},
        {" Auch nach der Stichrunde gleich: Platz bleibt geteilt (Annahme wie %1).",
         " Still equal after the dance-off: the place remains shared (assumption as %1)."},
        {"Stichrunde zur Meisterschaftsqualifikation (Skating): Rang %1. Berechtigt: %2",
         "Dance-off for championship qualification (skating): rank %1. Qualified: %2"},
        {"; weiterhin geteilt (%1): %2", "; still shared (%1): %2"},
        {". Im Ergebnis bleibt der geteilte Platz %1 stehen; die Stichrunde entscheidet nur die Berechtigung (%2 und "
         "folgende Ziffer).",
         ". The shared place %1 remains in the result; the dance-off only decides the qualification (%2 and the "
         "following clause)."},

        // --- Arten der Vermerke im Turnierbericht (kern/ablauf.h, vermerke) ----------
        // Den Text übersetzt kernsatz() aus seiner Vorlage; Begründungen bleiben, wie sie erfasst wurden.
        {"Vermerkart|AJS", "AJS"},
        {"Vermerkart|Assistent", "Assistant"},
        {"Vermerkart|Wiederherstellung", "Restore"},
        {"Vermerkart|Abschluss", "Completion"},
        {"Vermerkart|Auslosung", "Draw"},
        {"Vermerkart|Testmodus", "Test mode"},
        {"Vermerkart|Aufstieg durch Beschluss", "Promotion by decision"},
        {"Vermerkart|Ausfall", "Withdrawal"},
        {"Vermerkart|Chairperson", "Chairperson"},
        {"Vermerkart|Entscheidung", "Decision"},
        {"Regelgrundlage", "Rules basis"},
        {"Regelwerk: %1, Revision %2", "Rules: %1, revision %2"},
        {"Ablauf: %1 (aus den Regeln der Fassung abgeleitet)", "Procedure: %1 (derived from the rules of this version)"},
        {"Ablauf: %1", "Procedure: %1"},
        {"Ablauf gesperrt: %1", "Procedure blocked: %1"},
        // Ablaufplan (2026-12-21): Vorlagen aus kern/ablaufplan.cpp
        {"Ablaufplan|1 Paar", "1 couple"},
        {"Ablaufplan| bzw. ", " or "},
        {"Ablaufplan|%1 (erneut)", "%1 (again)"},
        {"Ablaufplan|%1 (offen)", "%1 (open)"},
        {"Ablaufplan|%1 Paare", "%1 couples"},
        {"Ablaufplan|%1 ab Platz %2", "%1 from place %2"},
        {"Ablaufplan|%1 anschließend an %2", "%1 following %2"},
        {"Ablaufplan|%1 bis %2", "%1 to %2"},
        {"Ablaufplan|%1 getanzt: %2", "%1 danced: %2"},
        {"Ablaufplan|%1–%2 Paare", "%1–%2 couples"},
        {"Ablaufplan|(Turnierform %1)", "(competition form %1)"},
        {"Ablaufplan|(zuständig: %1)", "(responsible: %1)"},
        {"Ablaufplan|Ablauf %1", "Procedure %1"},
        {"Ablaufplan|Ablaufplan", "Procedure chart"},
        {"Ablaufplan|Ausgang %1", "Outcome %1"},
        {"Ablaufplan|Ausgeschiedene: %1", "Eliminated: %1"},
        {"Ablaufplan|Auswahl: %1", "Selection: %1"},
        {"Ablaufplan|Auswahlrunde", "Selection round"},
        {"Ablaufplan|Baustein: %1", "Building block: %1"},
        {"Ablaufplan|Beginn", "Start"},
        {"Ablaufplan|Begründung ist Pflicht", "Reason required"},
        {"Ablaufplan|Chairperson", "Chairperson"},
        {"Ablaufplan|Der Ablauf trägt den Status offen", "The procedure has status open"},
        {"Ablaufplan|Disqualifikation", "disqualification"},
        {"Ablaufplan|Ende", "End"},
        {"Ablaufplan|Entscheidung der Turnierleitung", "Decision of the competition management"},
        {"Ablaufplan|Entscheidung", "Decision"},
        {"Ablaufplan|Feld: %1", "Field: %1"},
        {"Ablaufplan|Gesamtergebnis", "Overall result"},
        {"Ablaufplan|Gesperrt: nach diesem Ablauf kann kein Turnier beginnen", "Blocked: no competition can start with this procedure"},
        {"Ablaufplan|Hinweis", "Note"},
        {"Ablaufplan|Keine Stichrunde vorgesehen", "No play-off round provided"},
        {"Ablaufplan|Kreuze nach Tabelle", "Marks according to table"},
        {"Ablaufplan|Kreuze: %1/%2 der Paare", "Marks: %1/%2 of the couples"},
        {"Ablaufplan|Kreuze: fest %1", "Marks: fixed %1"},
        {"Ablaufplan|Mehrheit nicht eindeutig", "Majority not clear"},
        {"Ablaufplan|Offen: %1", "Open: %1"},
        {"Ablaufplan|Pflichtschritt %1 vor %2; fehlt er: %3", "Mandatory step %1 before %2; if missing: %3"},
        {"Ablaufplan|Platzbereiche: %1", "Place ranges: %1"},
        {"Ablaufplan|Platzierungsrunde", "Placing round"},
        {"Ablaufplan|Plätze ab %1", "Places from %1"},
        {"Ablaufplan|Plätze anschließend an %1", "Places following %1"},
        {"Ablaufplan|Runde kann sich wiederholen", "Round can repeat"},
        {"Ablaufplan|Rundenplanung", "Round planning"},
        {"Ablaufplan|Rundentabelle: %1 Paare", "Round table: %1 couples"},
        {"Ablaufplan|Rundentabelle: %1", "Round table: %1"},
        {"Ablaufplan|Schnitt nicht eindeutig", "Cut not clear"},
        {"Ablaufplan|Schnitt: Endrunde", "Cut: final"},
        {"Ablaufplan|Schnitt: weitere Zwischenrunde", "Cut: further intermediate round"},
        {"Ablaufplan|Sichtungsrunde", "Viewing round"},
        {"Ablaufplan|Startfolge: %1", "Running order: %1"},
        {"Ablaufplan|Status offen", "Status open"},
        {"Ablaufplan|Stichrunde Meisterschaft: %1", "Championship play-off: %1"},
        {"Ablaufplan|Platzierungsrunde zur Relegation: %1", "Placement round for relegation: %1"},
        {"Ablaufplan|Stich- oder Platzierungsrunde zur Qualifikation: %1", "Dance-off or placement round for qualification: %1"},
        {"Ablaufplan|Stichrunde um Platz 1: %1", "Play-off for place 1: %1"},
        {"Ablaufplan|Stichrunde um die Plätze %1–%2: %3", "Play-off for places %1–%2: %3"},
        {"Ablaufplan|Stichrunde: %1", "Play-off: %1"},
        {"Ablaufplan|Turnierform %1", "Competition form %1"},
        {"Ablaufplan|Turnierleiter", "Chairperson"},
        {"Ablaufplan|Turnierleitung (Schnittgrenze)", "competition management (cut-off)"},
        {"Ablaufplan|Veranstalter", "Organiser"},
        {"Ablaufplan|Wertung je Runde: %1", "Scoring per round: %1"},
        {"Ablaufplan|Wertung: %1", "Scoring: %1"},
        {"Ablaufplan|oder Wertung: %1", "or scoring: %1"},
        {"Ablaufplan|damit Auswahl: %1", "with selection: %1"},
        {"Ablaufplan|Wertung %1", "scoring %1"},
        {"Ablaufplan| oder ", " or "},
        {"Ablaufplan|Wettbewerbsart %1", "Competition type %1"},
        {"Ablaufplan|Zuständige bei Gleichstand um Platz 1", "Responsible for a tie for place 1"},
        {"Ablaufplan|weiter: %1, bei Gleichstand mehr", "advancing: %1, more if tied"},
        {"Ablaufplan|alle kommen weiter", "all advance"},
        {"Ablaufplan|Kreuze aus %1 Runden zusammengezählt", "marks from %1 rounds added together"},
        {"Ablaufplan|Startgruppe %1", "Age group %1"},
        {"Ablaufplan|ab %1 Paare", "from %1 couples"},
        {"Ablaufplan|ab %1 Paaren %2", "from %1 couples %2"},
        {"Ablaufplan|ab %1", "from %1"},
        {"Ablaufplan|alle Paare des Turniers", "all couples of the competition"},
        {"Ablaufplan|alle", "all"},
        {"Ablaufplan|aus den Regeln der Fassung abgeleitet", "derived from the rules of this version"},
        {"Ablaufplan|bis %1", "up to %1"},
        {"Ablaufplan|der ersten Runde", "the first round"},
        {"Ablaufplan|durch %1", "by %1"},
        {"Ablaufplan|erneut: %1", "again: %1"},
        {"Ablaufplan|genau %1", "exactly %1"},
        {"Ablaufplan|gestrichelt: nach Wahl der Turnierleitung", "dashed: chosen by the competition management"},
        {"Ablaufplan|gewählt: %1", "chosen: %1"},
        {"Ablaufplan|gewählte", "chosen"},
        {"Ablaufplan|grau: Weg nach der Rundentabelle", "grey: path per round table"},
        {"Ablaufplan|höchstens %1", "at most %1"},
        {"Ablaufplan|immer", "always"},
        {"Ablaufplan|legt die Zahl der Weiterkommenden fest", "sets the number advancing"},
        {"Ablaufplan|mehr Paare: Vorrunde", "more couples: first round"},
        {"Ablaufplan|mindestens %1", "at least %1"},
        {"Ablaufplan|nach Wahl der Turnierleitung", "chosen by the competition management"},
        {"Ablaufplan|nach Wahl", "as chosen"},
        {"Ablaufplan|oder: %1", "or: %1"},
        {"Ablaufplan|offen", "open"},
        {"Ablaufplan|sonst", "otherwise"},
        {"Ablaufplan|wenige Paare: gleich Endrunde", "few couples: straight to final"},
        {"Ablaufplan|wiederholbar", "repeatable"},
        {"Ablaufplan|wiederholbar, Höchstzahl aus den Regeln", "repeatable, maximum from the rules"},
        {"Ablaufplan|wiederholbar, höchstens %1-mal", "repeatable, at most %1 times"},
        {"Ablaufplan|wiederholt sich", "repeats"},
        {"Ablaufplan|wählt: %1", "chooses: %1"},
        {"Ablaufplan|zugleich mit %1", "together with %1"},
        {"Ablaufplan|Übrige: %1", "Remaining: %1"},
        {"Ablaufplan|übrig: %1", "remaining: %1"},
        {"Ablaufplan|übrige", "remaining"},
        {"Die Gründe stehen unter dem Plan (Anzahl: %1).", "The reasons are listed below the chart (count: %1)."},
        {"Bedingung", "Condition"},
        {"Nach", "To"},
        {"Von", "From"},
        {"Sperrgründe (Meldungen der Regelprüfung, deutsch)", "Blocking reasons (rule check messages, German)"},
        {"Weitere Angaben des Ablaufs", "Further procedure details"},
        {"Übergänge", "Transitions"},
        {"Ablaufplan", "Procedure chart"},
        {"nach Wahl der Turnierleitung", "chosen by the competition management"},
        {"Bausteine", "Building blocks"},
        {"Facette|Auswertung", "Scoring"},
        {"Facette|Planung", "Planning"},
        {"Facette|Auswahl", "Selection"},
        {"Facette|Platzierung", "Placing"},
        {"Facette|Startfolge", "Running order"},
        {"Facette|Gleichstand", "Tie"},
        {"Vermerkart|Regelstand", "Rules version"},
        {"Vermerkart|Kontrollkommission", "Invigilator"},
        {"Vermerkart|Korrektur", "Correction"},
        {"Vermerkart|Kreuzvorgabe", "Marks required"},
        {"Vermerkart|Nachmeldung", "Late entry"},
        {"Vermerkart|Nachrücken", "Moving up"},
        {"Vermerkart|Schnitt", "Cut"},
        {"Vermerkart|Sternchenpaare", "Seeded couples"},
        {"Vermerkart|Stichrunde", "Dance-off"},
        {"Vermerkart|Tanzfolge", "Order of dances"},
        {"Ohne %1, Entscheidung der Chairperson nicht eingetragen.", "Without %1, decision of the Chairperson not recorded."},
        {"Ohne %1, entschieden von %2.", "Without %1, decided by %2."},
        {"Vermerkart|Turnierleitung", "Officials"},
        {"Vermerkart|Wertungsgericht", "Adjudicators"},

        // --- Moderation und Siegerehrung (moderationslisten.cpp) ---------------------
        {"Siegerehrungsliste", "Award ceremony list"},
        {"Vorstellungsliste", "Presentation list"},
        {"Zugeloste Partner", "Drawn partners"},
        {"Medaillenspiegel", "Medal table"},
        {"Errechnete Kombination", "Calculated combined result"},
        {"Kombination|Std.", "Std."},
        {"Kombination|Lat.", "Lat."},
        {"Kombination|bereinigt", "adjusted"},
        {"Standard: %1", "Standard: %1"},
        {"Latein: %1", "Latin: %1"},
        {"Noch kein Ergebnis: %1", "No result yet: %1"},
        {"Nr. = Startnummer im Standard- und im Lateinturnier, wo sie verschieden sind.",
         "No. = start number in the Standard and in the Latin competition where they differ."},
        {"Siegerehrung vom letzten Platz zu Platz 1.", "Award ceremony from the last place to 1st place."},
        {"Errechnet nach %1: gewertet sind nur Paare, die in beiden Turnieren gestartet sind. Std. und Lat. = Platz im "
         "Turnier, bereinigt = Reihenfolge nur dieser Paare. Die bereinigten Plätze werden addiert, die kleinste "
         "Summe gewinnt; gleiche Summe = geteilter Platz (kein Skating).",
         "Calculated according to %1: only couples who started in both competitions count. Std. and Lat. = place in the "
         "competition, adjusted = order of these couples only. The adjusted places are added, the lowest total wins; equal "
         "total = shared place (no skating)."},
        {"Geteilte bereinigte Plätze gehen mit ihrem Mittelwert in die Summe ein.",
         "Shared adjusted places count towards the total with their average."},
        {"Nicht gewertet: Nr. %1 %2 (%3).", "Not counted: No. %1 %2 (%3)."},
        {"Siegerehrung vom letzten Endrundenplatz zu Platz 1.", "Award ceremony from the last place in the final to 1st place."},
        {"Siegerehrung von Platz 1 abwärts.", "Award ceremony from 1st place downwards."},
        {"Disqualifizierte Paare stehen nicht auf der Liste.", "Disqualified couples are not listed."},
        {"Vermerk = erfasste Angabe (Sonderstart, Aufstieg durch Beschluss); ohne Angabe kein Vermerk.",
         "Note = recorded information (special start, promotion by decision); no note without recorded information."},
        {"Aufruf in der ausgelosten Startreihenfolge.", "Called in the drawn starting order."},
        {"Reihenfolge nach Startnummer.", "Order by start number."},
        {"Ohne Wertungen und Plätze.", "Without marks and places."},
        {"%1 Paare.", "%1 couples."},
        {"Gold", "Gold"},
        {"Silber", "Silver"},
        {"Bronze", "Bronze"},
        {"Nach Vereinen", "By club"},
        {"Nach Landesverbänden", "By regional association"},
        {"Nach Nationen", "By nation"},
        {"(ohne Verein)", "(no club)"},
        {"Eingeflossene Turniere: ", "Competitions included: "},
        {"Nicht berücksichtigt (Ergebnis liegt vor, Turnierende noch offen): ", "Not included (result available, competition still to be completed): "},
        {"Nicht berücksichtigt (nicht abgeschlossen oder Endergebnis offen): ",
         "Not included (not completed or final result open): "},
        {"Gold = Platz 1, Silber = Platz 2, Bronze = Platz 3 der Endrunde; geteilte Plätze zählen für jedes Paar "
         "(zwei Paare auf Platz 3 = zwei Bronze). Sortiert nach Gold, Silber, Bronze.",
         "Gold = 1st place, silver = 2nd place, bronze = 3rd place in the final; shared places count for each couple "
         "(two couples in 3rd place = two bronze). Sorted by gold, silver, bronze."},

        // --- Ergebnisliste nach Stichrunde um Platz 1 (listen.cpp) -------------------
        {"Regelzelle|SR", "DO"},
        {"SR = Platz durch Stichrunde entschieden. ", "DO = place decided by dance-off. "},
        {"Eine Stichrunde um Platz 1 ist angesetzt, aber noch nicht ausgewertet; Platz 1 steht noch nicht fest.",
         "A dance-off for 1st place has been scheduled but not yet evaluated; 1st place is not yet final."},

        // --- Ligatabelle (ligatabelle.cpp) -------------------------------------------
        {"Liga|Ligatabelle", "League table"},
        {"Liga|Formation", "Formation"},
        {"Liga|Turnier %1", "Competition %1"},
        {"Liga|Turnier", "Competition"},
        {"Liga|Ort", "Place"},
        {"Liga|Quelle", "Source"},
        {"Liga|Ligaturniere", "League competitions"},
        {"Liga|von Hand ergänzt", "entered by hand"},
        {"Liga|Veranstaltungsdatei", "event file"},
        {"Liga|Gleichstände (Skating, die Ligaturniere als Tänze)", "Ties (Skating, league competitions as dances)"},
        {"Liga|Gezählt sind die Platzziffern (Regel 10) bzw. Wertungen (Regel 11), in Klammern steht ihre Summe.",
         "Counted are the place marks (rule 10) or the judges' marks (rule 11), their sum in brackets."},
        {"Liga|n = nicht angetreten, D = disqualifiziert, A = abgebrochen, – = Platzziffer fehlt, ? = Reihenfolge offen",
         "n = did not start, D = disqualified, A = stopped, – = place mark missing, ? = order undecided"},

        // --- Serienwertung (serienwertung.cpp) ---------------------------------------
        {"Serie|Serienwertung", "Series standings"},
        {"Serie|Paar", "Couple"},
        {"Serie|Abschluss", "Final event"},
        {"Serie|Turnier %1", "Competition %1"},
        {"Serie|Turnier", "Competition"},
        {"Serie|Turniere der Serie", "Competitions of the series"},
        {"Serie|Ort", "Place"},
        {"Serie|Quelle", "Source"},
        {"Serie|von Hand ergänzt", "entered by hand"},
        {"Serie|Veranstaltungsdatei", "event file"},
        {"Serie|Je Turnier Platz / Punkte. In Klammern: zählt nicht, weil bessere Wertungen vorliegen. D = disqualifiziert.",
         "Place / points per competition. In brackets: not counted because better results exist. D = disqualified."},
        {"Serie|Es zählen die besten %1 Qualifikationsturniere, das Abschlussturnier doppelt.",
         "The best %1 qualifying competitions count, the final event counts double."},

        // --- Startgeld (startgeldlisten.cpp) -----------------------------------------
        {"Startgeld-Abrechnung", "Entry fee statement"},
        {"Startgeld|%1 Paare mit offenem Betrag.", "%1 couples with an outstanding amount."},
        {"Startgeld|(Starter %1 gelöscht)", "(entrant %1 deleted)"},
        {"Startgeld|Abrechnung ohne Unterschrift; maßgeblich sind die gespeicherten Buchungen.", "Statement without signature; the stored payments are authoritative."},
        {"Startgeld|Betrag", "Amount"},
        {"Startgeld|Buchungen", "Payments"},
        {"Startgeld|Buchungsjournal", "Payment journal"},
        {"Startgeld|Datum", "Date"},
        {"Startgeld|Für diese Veranstaltung ist kein Startgeld festgelegt und nichts gebucht.", "No entry fee has been set for this event and no payment has been recorded."},
        {"Startgeld|Gebühr", "Fee"},
        {"Startgeld|Gesamt", "Totals"},
        {"Startgeld|Je Turnier", "By competition"},
        {"Startgeld|Kasse gesamt (alle Buchungen)", "Cash total (all payments)"},
        {"Startgeld|Kasse gesamt = bezahlt (den Turnieren zugeordnet) + Überzahlungen.", "Cash total = paid (allocated to competitions) + overpayments."},
        {"Startgeld|Kasse nach Zahlart", "Cash by payment method"},
        {"Startgeld|Kassiert von", "Received by"},
        {"Startgeld|Keine offenen Beträge.", "No outstanding amounts."},
        {"Startgeld|Kennung der Buchungen", "Payment IDs"},
        {"Startgeld|Kennung", "ID"},
        {"Startgeld|Maschinell erstellter Beleg; gültig ohne Unterschrift.", "Computer-generated receipt; valid without signature."},
        {"Startgeld|Meldungen", "Entries"},
        {"Startgeld|Noch keine Zahlung gebucht.", "No payment recorded yet."},
        {"Startgeld|Nr.", "No."},
        {"Startgeld|Offene Beträge", "Outstanding amounts"},
        {"Startgeld|Paar", "Couple"},
        {"Startgeld|Rücknahme von #%1", "Reversal of #%1"},
        {"Startgeld|Rücknahme der Buchung vom %1", "Reversal of the payment of %1"},
        {"Startgeld|Rücknahme", "Reversal"},
        {"Startgeld|Rücknahmen sind bei der Zahlart der zurückgenommenen Buchung abgezogen.", "Reversals are deducted under the payment method of the reversed payment."},
        {"Startgeld|Soll gesamt", "Total due"},
        {"Startgeld|Soll", "Due"},
        {"Startgeld|Stand", "Balance"},
        {"Startgeld|Starter", "Entrant"},
        {"Startgeld|Startgeld mit Nachmeldezuschlag", "entry fee with late entry surcharge"},
        {"Startgeld|Startgeld", "entry fee"},
        {"Startgeld|Startgeldquittung", "Entry fee receipt"},
        {"Startgeld|Startnummer", "Start number"},
        {"Startgeld|Summe", "Total"},
        {"Startgeld|Turnier", "Competition"},
        {"Startgeld|Verein", "Club"},
        {"Startgeld|Vermerk", "Note"},
        {"Startgeld|Zahlart", "Payment method"},
        {"Startgeld|abgemeldet", "withdrawn"},
        {"Startgeld|abweichender Betrag", "individual amount"},
        {"Startgeld|bar", "cash"},
        {"Startgeld|befreit", "exempt"},
        {"Startgeld|bezahlt (Zahlungen abzüglich Rücknahmen)", "paid (payments less reversals)"},
        {"Startgeld|bezahlt", "paid"},
        {"Startgeld|bezahlt, den Turnieren zugeordnet", "paid, allocated to competitions"},
        {"Startgeld|davon offen", "of which outstanding"},
        {"Startgeld|offen", "outstanding"},
        {"Startgeld|sonstige", "other"},
        {"Startgeld|zurückgenommen", "reversed"},
        {"Startgeld|Anzahl", "Number"},
        {"Startgeld|ohne Verein", "no club"},
        {"Startgeld|Je Verein", "Per club"},
        {"Startgeld|Einnahmen je Kasse", "Takings per cash desk"},
        {"Startgeld|Einnahmen je Tag", "Takings per day"},
        {"Startgeld|teilweise erstattet", "partly refunded"},
        {"Startgeld|Überweisung", "bank transfer"},
        {"Startgeld|Überzahlungen sind keinem Turnier zugeordnet.", "Overpayments are not allocated to any competition."},
        {"Startgeld|Überzahlungen", "Overpayments"},
        {"Startgeld|überzahlt", "overpaid"},
        {"Startgeld|Ein Paar zahlt einmal für alle seine Meldungen; „bezahlt“ je Meldung ist der Anteil "
         "der Zahlungen in der Reihenfolge der Turniere.",
         "A couple pays once for all its entries; “paid” per entry is the share of the payments in the order of "
         "the competitions."},
        {"Startgeld|Meldungen ohne Abmeldungen. „bezahlt“ je Turnier: Zahlungen eines Paares füllen seine "
         "Meldungen in der Reihenfolge der Turniere, jede bis zu ihrem Soll.",
         "Entries without withdrawals. “Paid” per competition: a couple's payments fill its entries in the order of "
         "the competitions, each up to the amount due."},
        {"Startgeld|Alle Buchungen in zeitlicher Reihenfolge; Rücknahmen als Gegenbuchung mit negativem Betrag. "
         "Die Kennung jeder Buchung steht auf der Quittung des Paares.",
         "All payments in chronological order; reversals as counter-entries with a negative amount. "
         "The ID of each payment is shown on the couple's receipt."},
    };
    return t;
}

} // namespace

namespace druckintern {

DruckSprache sprache() { return t_sprache; }

Sprachrahmen::Sprachrahmen(DruckSprache s)
    : m_vorher(t_sprache)
{
    t_sprache = s;
}

Sprachrahmen::~Sprachrahmen() { t_sprache = m_vorher; }

Bezeichnungsrahmen::Bezeichnungsrahmen(const Veranstaltung &v, int turnierIndex)
    : m_vorher(t_bezeichnung)
{
    if (turnierIndex >= 0 && turnierIndex < static_cast<int>(v.turniere.size())) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
        t_bezeichnung = starterbezeichnung(t, regelnDesTurniers(v, t));
    }
}

Bezeichnungsrahmen::~Bezeichnungsrahmen() { t_bezeichnung = m_vorher; }

bool abweichendeBezeichnung() { return t_bezeichnung.eigeneWoerter(); }

QString mitBezeichnung(const QString &text)
{
    if (t_bezeichnung.standard())
        return text;
    return QString::fromStdString(
        mitStarterbezeichnung(text.toStdString(), t_bezeichnung, t_sprache == DruckSprache::Englisch));
}

namespace {
QString nachschlagen(DruckSprache s, std::string_view schluessel, std::string_view deutsch)
{
    if (s == DruckSprache::Deutsch)
        return QString::fromUtf8(deutsch.data(), static_cast<qsizetype>(deutsch.size()));
    const auto &t = tabelle();
    if (const auto it = t.find(schluessel); it != t.end())
        return QString::fromUtf8(it->second);
    const QString k = QString::fromUtf8(schluessel.data(), static_cast<qsizetype>(schluessel.size()));
    {
        QMutexLocker sperre(&fehlendeSperre());
        if (!fehlende().contains(k))
            fehlende() << k;
    }
    return QString::fromUtf8(deutsch.data(), static_cast<qsizetype>(deutsch.size()));
}
} // namespace

QString tx(DruckSprache s, const char *deutsch) { return nachschlagen(s, deutsch, deutsch); }

QString tx(const char *deutsch) { return mitBezeichnung(nachschlagen(t_sprache, deutsch, deutsch)); }

QString txOhneBezeichnung(const QString &deutsch)
{
    if (t_sprache == DruckSprache::Deutsch)
        return deutsch;
    const QByteArray b = deutsch.toUtf8();
    return nachschlagen(t_sprache, std::string_view(b.constData(), static_cast<std::size_t>(b.size())),
                        std::string_view(b.constData(), static_cast<std::size_t>(b.size())));
}

QString tx(const QString &deutsch) { return mitBezeichnung(txOhneBezeichnung(deutsch)); }

QString txk(const char *kontext, const char *deutsch)
{
    if (t_sprache == DruckSprache::Deutsch)
        return mitBezeichnung(QString::fromUtf8(deutsch));
    const std::string schluessel = std::string(kontext) + '|' + deutsch;
    return mitBezeichnung(nachschlagen(t_sprache, schluessel, deutsch));
}

QString begriffOderWert(const std::string &deutsch)
{
    if (t_sprache == DruckSprache::Englisch)
        if (const std::string e = englischerBegriff(deutsch); !e.empty())
            return q(e);
    return q(deutsch);
}

QString tanzName(const std::string &tanz) { return begriffOderWert(tanz); }

QString bezeichnung(const QString &deutsch)
{
    if (t_sprache == DruckSprache::Deutsch)
        return deutsch;
    return q(englischeBezeichnung(deutsch.toStdString()));
}

QString rundeText(const std::string &deutsch, bool vorEndrunde)
{
    if (t_sprache == DruckSprache::Deutsch)
        return q(deutsch);
    return q(englischerRundenname(deutsch, vorEndrunde));
}

QString rundeText(const Turnier &t, int index, const Regelwerk &regeln)
{
    const QString de = rundenBezeichnung(t, index, regeln);
    if (t_sprache == DruckSprache::Deutsch || de.isEmpty())
        return de;
    const auto eintraege = rundenEintraege(t, regeln);
    bool vorEndrunde = false;
    for (std::size_t i = 0; i + 1 < eintraege.size(); ++i)
        if (eintraege[i].index == index)
            vorEndrunde = eintraege[i + 1].name == QStringLiteral("Endrunde");
    return rundeText(de.toStdString(), vorEndrunde);
}

QString rundeText(const Turnier &t, int index)
{
    const std::string de = rundenName(t, index);
    if (t_sprache == DruckSprache::Deutsch || de.empty())
        return q(de);
    const bool vorEndrunde = index + 1 < static_cast<int>(t.runden.size())
                             && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(index) + 1]);
    return rundeText(de, vorEndrunde);
}

QString regelwerkText(const std::string &deutsch)
{
    QString s = q(deutsch);
    if (t_sprache == DruckSprache::Deutsch)
        return s;
    if (s == QStringLiteral("Regeldatei des TAF nicht geladen"))
        return QStringLiteral("TAF rules file not loaded");
    if (s.startsWith(QStringLiteral("ausgewertet mit Regeldatei ")))
        return QStringLiteral("evaluated with rules file ") + s.mid(27);
    if (s.startsWith(QStringLiteral("nach angepasstem ")))
        s = QStringLiteral("according to adapted ") + s.mid(17);
    else if (s.startsWith(QStringLiteral("nach ")))
        s = QStringLiteral("according to ") + s.mid(5);
    s.replace(QStringLiteral(" (nicht geladen)"), QStringLiteral(" (not loaded)"));
    return s;
}

QString geschlagenHinweisText(const Regelwerk &r)
{
    if (t_sprache == DruckSprache::Deutsch)
        return mitBezeichnung(q(geschlagenHinweis(r))); // fester Satz des Kerns
    const std::string f = r.regeln.schalter.geschlageneAusweisen
                              ? tsoFundstelle(r, Fundstelle::GeschlageneTeilnehmende)
                              : std::string();
    return tx("Geschl. = Zahl der geschlagenen Teilnehmenden (%1); disqualifizierte Paare zählen nicht mit.")
        .arg(!f.empty() ? q(f) : r.verband != "DTV" ? tx("Angabe des Programms") : tx("Angabe des Programms, nach dieser TSO-Fassung keine Pflicht"));
}

QStringList schrittHinweisZeilen(const Turnier &t, const Regelwerk &regeln)
{
    QStringList l;
    for (const Schritthinweis &x : schritthinweise(t, regeln)) {
        switch (x.art) {
        case Schritthinweis::Art::MehrereVermerke:
            l << tx("Startnummer %1: mehr als ein Schrittvermerk in %2 (je Runde höchstens einer)")
                     .arg(x.startnummer)
                     .arg(rundeText(t, x.rundenIndex));
            break;
        case Schritthinweis::Art::OhneVorrunde:
            l << tx("Schrittvermerk ohne vorausgehende Vorrunde oder General Look: eine Schrittkontrolle ist dann "
                    "nicht vorgesehen (TSO F I 10.1.4)");
            break;
        case Schritthinweis::Art::ZweiteVerwarnung:
            l << tx("Startnummer %1: zweite Verwarnung wegen Schrittbegrenzung im selben Turnier – nach %2 ist das "
                    "Paar zu disqualifizieren")
                     .arg(x.startnummer)
                     .arg(q(x.fundstelle));
            break;
        }
    }
    return l;
}

QString stichrundenSatz(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    const Stichrundenbericht b = stichrundenBericht(t, s, regeln);
    if (!b.vorhanden)
        return {};
    auto nummern = [](const std::vector<int> &l) {
        QStringList n;
        for (int nr : l)
            n << QString::number(nr);
        return tx("Nr. ") + n.join(QStringLiteral(", "));
    };
    QStringList reihe;
    for (const auto &[p, nr] : b.reihe)
        reihe << tx("%1 Nr. %2").arg(platzAusgabe(platzText(p))).arg(nr);
    const QString f = q(b.fundstelleGeteilt);
    if (b.zweck == Stichrundenzweck::PlatzEins) {
        QString x = (b.imErgebnis.von > 1 ? tx("Stichrunde um Platz %1 (Skating): ").arg(b.imErgebnis.von) + QStringLiteral("%1.")
                                    : tx("Stichrunde um Platz 1 (Skating): %1.")).arg(reihe.join(QStringLiteral(", ")));
        if (b.nochEine)
            x += tx(" Auch nach der Stichrunde gleich.");
        else if (b.platzEinsGeteilt && f.isEmpty())
            x += tx(" Auch nach der Stichrunde gleich: Der Platz bleibt geteilt.");
        else if (b.platzEinsGeteilt)
            x += tx(" Auch nach der Stichrunde gleich: Platz bleibt geteilt (Annahme wie %1).").arg(f);
        return x;
    }
    if (b.zweck == Stichrundenzweck::Schnitt) {
        QString x = tx("Redance am Schnitt nach der %1 (Skating): Rang %2. Weiter: %3")
                        .arg(rundeText(rundenName(t, s.nachRunde)), reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
        return x + (b.weiterGeteilt.empty() ? QStringLiteral(".") : tx("; weiterhin gleich: %1.").arg(nummern(b.weiterGeteilt)));
    }
    if (b.zweck == Stichrundenzweck::Qualifikation) {
        QString x = tx("Platzierungsrunde zur Qualifikation: Platz %1. Qualifiziert: %2")
                        .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
        if (!b.weiterGeteilt.empty())
            x += tx("; weiterhin gleich um den letzten Platz: %1").arg(nummern(b.weiterGeteilt));
        return x + u'.';
    }
    if (b.zweck == Stichrundenzweck::Relegation) {
        QString x = tx("Platzierungsrunde zur Relegation: Rang %1. Startplatz in der 1. Bundesliga: %2")
                        .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
        if (!b.weiterGeteilt.empty())
            x += tx("; weiterhin gleich um den letzten Platz: %1").arg(nummern(b.weiterGeteilt));
        return x + u'.';
    }
    QString x = tx("Stichrunde zur Meisterschaftsqualifikation (Skating): Rang %1. Berechtigt: %2")
                    .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
    if (!b.weiterGeteilt.empty())
        x += tx("; weiterhin geteilt (%1): %2").arg(f, nummern(b.weiterGeteilt));
    x += tx(". Im Ergebnis bleibt der geteilte Platz %1 stehen; die Stichrunde entscheidet nur die Berechtigung (%2 "
            "und folgende Ziffer).")
             .arg(platzAusgabe(platzText(b.imErgebnis)), f);
    return x;
}

QString kernsatz(const QString &deutsch)
{
    if (t_sprache == DruckSprache::Englisch)
        return mitBezeichnung(uebersetzeKernsatz(deutsch));
    if (t_bezeichnung.fundstellenErsatz.empty() && !t_bezeichnung.taf)
        return deutsch;
    Starterbezeichnung b = t_bezeichnung; // eigene Fundstellen der Art (TSO F III)
    b.nurMehrzahl = true;
    return QString::fromStdString(mitStarterbezeichnung(deutsch.toStdString(), b, false));
}

QString ordnungszahl(const QString &zahl)
{
    return t_sprache == DruckSprache::Englisch ? zahl : zahl + u'.';
}

QString platzAusgabe(const std::string &platz)
{
    QString s = q(platz);
    if (t_sprache == DruckSprache::Englisch)
        s.remove(u'.');
    return s;
}

QString dezimal(const std::string &zahl)
{
    QString s = q(zahl);
    if (t_sprache == DruckSprache::Englisch)
        s.replace(u',', u'.');
    return s;
}

QString zeitpunkt(const QDateTime &z, DruckSprache s)
{
    return s == DruckSprache::Englisch ? QLocale(QLocale::English).toString(z, QStringLiteral("d MMM yyyy, HH:mm"))
                                       : z.toString(QStringLiteral("dd.MM.yyyy HH:mm"));
}

} // namespace druckintern

QStringList fehlendeDruckuebersetzungen()
{
    QMutexLocker sperre(&fehlendeSperre());
    return fehlende();
}

void leereFehlendeDruckuebersetzungen()
{
    QMutexLocker sperre(&fehlendeSperre());
    fehlende().clear();
}

} // namespace tz
