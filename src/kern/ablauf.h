// Geführter Turnierablauf ohne Oberfläche: Schritte, Sperrgründe für „Weiter",
// Übergänge (Turnier beginnen, Runden anlegen, abschließen) und Hilfen
// (Nachrücken, Pausenhinweis, Vermerke). Das Turnierfenster zeigt die Schritte
// nur an; Rückfragen und Uhrzeit kommen von außen (Parameter `jetzt`), damit
// alles ohne Dialoge prüfbar ist.
//
// „Zurück/Korrektur" ist reine Navigation: gespeicherte Runden werden nur
// ersetzt, wenn beim erneuten „Weiter" die Eingaben davor ein anderes
// Starterfeld ergeben (die Oberfläche fragt dann nach).
#pragma once

#include "kern/auswertung.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tz {

// Anzeigename des Schritts ("Prüfung vor dem Start", …).
const char *schrittName(Ablaufschritt s);

// --- Übergänge -----------------------------------------------------------------

// Ausgefallene Turniere aus der ESV, die ihr noch nicht gemeldet sind (Index in v.turniere; docs/anforderungen-dtv.md
// 1.8, additiv 2026-12-26). `tag` leer = alle Tage. Gemeldet heißt: Ausfallmeldung gesendet oder gespeichert.
std::vector<int> ungemeldeteAusfaelle(const Veranstaltung &v, const std::string &tag = {});

// Prüfung bestanden: Zustand „läuft", Schritt Check-in. Den Beginn setzt erst beginneErsteRunde; nur wenn schon
// gewertet ist (Import, ältere Dateien), gilt `jetzt`.
void beginneTurnier(Turnier &t, const std::string &jetzt);
// Die erste Runde geht in die Wertung (turnierHatBegonnen): Beginn für Turnierbericht und ESV, falls noch leer.
void beginneErsteRunde(Turnier &t, const std::string &jetzt);
// Auf den freien Seiten (Reiter „Runden“) angelegte Runde `ri`: Das Turnier läuft und der Ablauf steht bei dieser Runde.
// Sonst bliebe er an der Runde davor hängen, oder das Turnier gälte mit der letzten Wertung als abgeschlossen.
void beginneMitRunde(Turnier &t, int ri);
// „Turnier ausfallen lassen": Zustand ausgefallen, Vermerk mit Grund.
void lasseTurnierAusfallen(Turnier &t, const std::string &jetzt, const std::string &grund);
// Ausfall zurücknehmen: wieder „läuft“ bzw. „noch nicht begonnen“, mit Vermerk.
void nimmAusfallZurueck(Turnier &t, const std::string &jetzt, const std::string &grund);
// Abschluss: Ende = jetzt (falls leer), Zustand abgeschlossen.
void schliesseTurnierAb(Turnier &t, const std::string &jetzt);
// Abschluss trotz offener Punkte: nur mit Begründung (nicht leer), Vermerk
// „Abschluss“ mit den offenen Punkten und der Begründung (steht im
// Turnierbericht). false: Begründung leer, nichts geändert.
bool schliesseTurnierTrotzdemAb(Turnier &t, const std::string &jetzt, const std::string &begruendung,
                                const std::vector<std::string> &offenePunkte);
// Korrektur nach Abschluss: wieder „läuft", Vermerk; Schritt Turnierende.
void oeffneTurnierWieder(Turnier &t, const std::string &jetzt, const std::string &grund);

void vermerke(Turnier &t, const std::string &jetzt, const std::string &art, const std::string &text);
// Das Turnier entstand aus einem übernommenen Vorschlag des KI-Assistenten (ADR-37).
void vermerkeAssistent(Turnier &t, const std::string &jetzt);

// Startnummern der ersten Runde: nur anwesende Paare (Annahme F10) bzw. alle
// startenden (nicht abgemeldet, nicht fehlend), aufsteigend.
std::vector<int> nummernErsteRunde(const Turnier &t, bool nurAnwesende);
std::vector<int> starterfeldErsteRunde(const Turnier &t, bool nurAnwesende, const Regelwerk &regeln);
// Meldung, wenn das Regelwerk fehlt oder für `paare` keine Rundenfolge
// kennt („für dieses Regelwerk noch nicht umgesetzt“); sonst leer.
std::string rundenfolgeNichtUmgesetzt(const Regelwerk &regeln, const Turnier &t, int paare);
bool brauchtManuelleKreuzvorgabe(const Regelwerk &regeln, const Turnier &t, int paare);
// Legt die erste Runde an (alle Runden werden ersetzt): mehr als 6 Paare
// Vorrunde mit Kreuzvorgabe aus der Rundentabelle oder manueller WDSF-Vorgabe, sonst Endrunde.
// Sieht das Regelwerk AJS für die Runde vor, wird AJS vorbelegt.
// Regel-Engine (Schritt 5): die Phase kommt aus dem Ablauf des Turniers
// (kern/engine.h, ersterSchritt) und steht in Runde::phase/phasentyp/plaetze.
// Abgelehnt mit den Sperrgründen, wenn der Ablauf nicht startbar oder von der
// Engine nicht ausführbar ist (ablaufsperre); kein Rückfall auf Einzel.
// `regeln`: Regelwerk des Turniers (regelnDesTurniers).
int mindestpaareAmTurniertag(const Turnier &t, const Regelwerk &regeln); // 2; 1, wo das Regelwerk ein übrig gebliebenes Paar tanzen lässt
bool legeErsteRundeAn(Turnier &t, bool nurAnwesende, const Regelwerk &regeln,
                      std::string *fehler = nullptr, int manuelleKreuzvorgabe = 0, const std::string &option = {});
// Verlangt der Ablauf vor der ersten Runde eine Wahl (JMC bis sieben Starter:
// Verzicht auf die Vorrunde, TSO I 17.9)? Die erste Option ist der Regelfall und
// gilt, wenn legeErsteRundeAn keine `option` (Phasen-id) bekommt.
struct Ablaufentscheidung;
Ablaufentscheidung entscheidungErsteRunde(const Turnier &t, bool nurAnwesende, const Regelwerk &regeln);
// Verlangte Kreuze der Runde nach Runde `ri`, wenn sie `anzahl` Paare hat und eine Auswahlrunde ist.
int zielgroesseFolgerunde(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln);
// Nächste Runde aus Kreuzrunde `ri`: die ersten `anzahl` Paare der Reihenfolge
// (muss ein möglicher Schnitt sein). Folgende Runden werden ersetzt.
// Sieht das Regelwerk AJS für die neue Runde vor, wird AJS vorbelegt.
// `art` ist die Wahl des Aufrufers; die Engine bildet sie auf die Zielphase
// des Ablaufs ab (naechsterSchritt mit Wunsch) und setzt Phase und Feldherkunft.
bool legeNaechsteRundeAn(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln,
                         std::string *fehler = nullptr);
// Entscheidung der Turnierleitung nach Kreuzrunde `ri` (Regel-Engine Schritt 8):
// Verlangt der Ablauf (nur Schema 2, nie Einzel/Schema 1) nach der Runde mit
// `anzahl` Weiterkommenden eine Entscheidung mit Optionen (Ziel „entscheidung“,
// Entwurf 2.4), ist `noetig` gesetzt. Ohne Optionen (Schnitt der
// Turnierleitung in Einzel) nicht: dort wählt sie wie bisher die Zahl.
struct Ablaufentscheidung {
    bool noetig = false;
    std::string phase, phaseName;      // Phase, nach der entschieden wird
    std::string durch;                 // Rolle bzw. Schlüssel aus regeln.zustaendig
    std::vector<std::pair<std::string, std::string>> optionen; // Phasen-id, Anzeigename
    bool begruendungPflicht = false;
};
Ablaufentscheidung offeneEntscheidung(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln);
// Legt die nächste Runde nach der gewählten Option an (wie legeNaechsteRundeAn)
// und vermerkt die Entscheidung im Turnierbericht (Vermerkart „Entscheidung“,
// mit Begründung). Abgelehnt: keine Entscheidung vorgesehen, Option nicht zur
// Wahl, Pflichtbegründung leer. legeNaechsteRundeAn lehnt eine Runde ab, vor der
// eine solche Entscheidung nötig ist (keine stille Wahl).
bool legeNaechsteRundeNachEntscheidungAn(Turnier &t, int ri, int anzahl, const std::string &option,
                                         const std::string &begruendung, const std::string &jetzt,
                                         const Regelwerk &regeln, std::string *fehler = nullptr);
// Hoffnungsrunde (Phase::hoffnungsrunde, 2026-12-29): Sieht der Ablauf sie nach Kreuzrunde `ri` vor, KANN die
// Turnierleitung sie einschieben. `starter`: wer weitertanzen darf (ohne Ausfälle und Disqualifikationen);
// `direkt`: mögliche Zahlen direkt Qualifizierter (kein Gleichstand geteilt, mindestens zwei bleiben für die
// Hoffnungsrunde). Eine Vorgabe macht das Programm nicht.
struct Hoffnungsrundenangebot {
    bool vorgesehen = false;
    std::string phase, name;
    int starter = 0;
    std::vector<int> direkt;
};
Hoffnungsrundenangebot hoffnungsrundenangebot(const Turnier &t, int ri, const Regelwerk &regeln);
// Legt sie an: die ersten `direkt` gehen an ihr vorbei (Runde::direktWeiter), alle übrigen tanzen sie, `aufsteiger`
// davon kommen in die nächste Runde (jeder Wertungsrichter gibt so viele Kreuze). Folgende Runden werden ersetzt. Die
// Runde danach legt legeNaechsteRundeAn mit der Zahl der Aufsteiger an: direkt Qualifizierte und Aufsteiger zusammen.
bool legeHoffnungsrundeAn(Turnier &t, int ri, int direkt, int aufsteiger, const Regelwerk &regeln, std::string *fehler = nullptr);
// Hoffnungsrunde nach Runde `ri` samt allem danach löschen; die Wahl nach `ri` steht wieder offen. Schon erfasste
// Wertungen nennt der Turnierbericht. false: keine da oder Turnier abgeschlossen.
bool nimmHoffnungsrundeZurueck(Turnier &t, int ri, const std::string &jetzt);
// Passt die angelegte Hoffnungsrunde nach einer Korrektur der Runde davor nicht mehr zu deren Kreuzen und Ausfällen?
bool hoffnungsrundeWeichtAb(const Turnier &t, int ri);
// Kleines und Großes Finale (Phase::finalaufteilung, 2026-12-29): Sieht der Ablauf es nach Kreuzrunde `ri` vor und
// nennt er die Zahl der Starter, KANN die Turnierleitung alle übrigen auf beide verteilen. `vorschlag`: Größe des
// Großen Finales nach der Tabelle; `grosse`: mögliche Größen (kein Gleichstand geteilt, mindestens zwei je Finale).
struct Finalangebot {
    bool vorgesehen = false;
    std::string kleinesFinale, grossesFinale; // Anzeigenamen
    int starter = 0;
    int vorschlag = 0;
    std::vector<int> grosse;
};
Finalangebot finalangebot(const Turnier &t, int ri, const Regelwerk &regeln);
// Legt beide an, das Kleine zuerst. Folgende Runden werden ersetzt.
bool legeFinaleAn(Turnier &t, int ri, int grosses, const Regelwerk &regeln, std::string *fehler = nullptr);
bool nimmFinaleZurueck(Turnier &t, int ri, const std::string &jetzt);
// Fehlt im Großen Finale der Sieger des Kleinen Finales `ri`, oder steht dort nach einer Korrektur der falsche?
bool siegerFehltImGrossenFinale(const Turnier &t, int ri);
// Trägt ihn ein („+1“, als Letzten der Startfolge). Hat im Großen Finale schon jemand Wertungen, fallen sie weg:
// Der Aufrufer fragt vorher. Ohne ausgewertetes Kleines Finale: nichts.
void trageSiegerInsGrosseFinale(Turnier &t, int ri, const std::string &jetzt);
// Starterfeld der Folgerunde von Kreuzrunde `ri` mit den ersten `anzahl` Paaren
// der Reihenfolge, dazu WDSF-Freilose und Sternchenpaare (aufsteigend). Feld
// „gewaehlte“ des Bausteins einzel-tso-schnitt@1 (kern/engine.h).
std::vector<int> feldDerFolgerunde(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln);
// Anzeige der Qualifikation nach Kreuzrunde `ri`, wenn die ersten `anzahl` Paare
// weiterkommen (< 2 = Schnitt noch offen). Rechnet keine Plätze selbst: die der
// Ausgeschiedenen kommen aus ausgeschiedenePaare (wie Druck und HTML), die der
// übrigen sind die in der Runde; gleiche Kreuzzahl = geteilter Platz.
struct Qualifikationszeile {
    int startnummer = 0;
    int kreuze = 0;
    Platzbereich platz;
    enum class Lage {
        Offen,         // Schnitt noch nicht gewählt
        Weiter,        // in der Folgerunde
        AndereRunde,   // nicht gewählt, tanzt aber in `runde` weiter (z. B. Kleines Finale)
        Ausgeschieden,
        NichtAngetreten, // stand nie auf der Fläche: ohne Platz (nieGestartet)
        Disqualifiziert, // C 19.1: ohne Platz am Ende, zählt beim Schnitt nicht mit
    } lage = Lage::Offen;
    std::string runde;                 // nur AndereRunde: Name der Phase
    // Steht mit gleicher Kreuzzahl über den Teiler hinweg (F I 6.5.4.3); nicht
    // bei Auswahl nach Mehrheit der Kreuze, dort gibt es keinen Teiler.
    bool gleichstandAmSchnitt = false;
    int gleichstehende = 0;            // Paare mit dieser Kreuzzahl
};
// Rückzug vor der Runde: `nachruecker` übernimmt in der Auslosung den Platz von `zurueck`; das
// zurückgezogene Paar bleibt mit seinem Ausfall in der Runde.
void rueckeFuerNach(Turnier &t, int rundenIndex, int zurueck, int nachruecker);
// Trägt den Rückzug vor der Runde ein (nicht angetreten ab dem ersten Tanz) und nimmt das Paar aus der Auslosung;
// mit `nachruecker` > 0 übernimmt der dessen Platz.
void zieheVorRundeZurueck(Turnier &t, int rundenIndex, int startnummer, bool entschuldigt, int nachruecker);
// Das Paar tritt doch an: Ausfall weg, Nachrücker wieder heraus, Platz in der Auslosung wie vorher. Leer, wenn es
// geht, sonst der Grund (für den Nachrücker ist schon etwas erfasst); `nur` prüft, ohne zu ändern.
std::string nimmRueckzugZurueck(Turnier &t, int rundenIndex, int startnummer, bool nurPruefen = false);
// Mit dem Knopf Nachgerückte (Nachruecker::fuer == 0) wieder heraus; die übrige Auslosung bleibt. Leer = ging, sonst der Grund.
std::string nimmNachrueckenZurueck(Turnier &t, int rundenIndex, int startnummer, bool nurPruefen = false);
// Fällt ein Wertungsrichter mitten in einer Runde aus: seine Wertungen dieser Runde streichen, die übrigen
// werten sie zu Ende (Entscheidung der Turnierleitung). Bei Kreuzsummen werden die Summen geleert, sie enthalten seine
// Kreuze; bei absoluter Wertung bleibt er als ausgefallen in seiner Gruppe. Der Wechsel des Gerichts merkt sich das
// Gestrichene für die Rücknahme. false: nicht im Gericht oder zu wenige übrig.
bool streicheAusLaufenderRunde(Turnier &t, int rundenIndex, int wertungsrichterId);
// Die laufende Stichrunde, in der seine Wertungen noch nicht vollständig sind: Fällt er aus oder wird er ersetzt, wird
// dort seine Spalte gestrichen und mit den übrigen zu Ende gewertet (BC3-4). -1 = keine, oder es blieben zu wenige.
int stichrundeOhneWertungsrichter(const Turnier &t, int wertungsrichterId);
// Ergebnis nachträglich geändert (Wertung, Ausfall, Schrittvermerk): Ergebnisliste, Turnierbericht,
// ESV-Datei und Unterschriften gelten nicht mehr. In einem kombinierten Turnier gilt das auch für die ESV-Datei des
// Partners: Den Merker dafür löst setzePartnermerkerZurueck (kern/kombiniert.h) nach jeder Änderung ein.
void unterlagenVeraltet(Turnier &t);
// Ein Ausdruck von Turnierbericht oder Ergebnisliste gilt als „erstellt“. false: Mitten in den Runden ist er nur ein Zwischenstand.
bool ausdruckZaehlt(const Turnier &t);
// Bausteine für vermerkeKorrektur: „B, Tango, Nr. 105“ (Indizes wie in Runde::wertungen) und die Werte.
std::string wertungsfeld(const Veranstaltung &v, const Turnier &t, const Runde &r, int wr, int tanz, int starter);
std::string kreuzText(bool kreuz);
std::string platzwertText(int platz); // 0 = leer, -1 = Lift
// Vermerk über eine geänderte Wertung nach dem Ende der Runde; `feld` z. B. „B, Tango, Nr. 105“.
// Vorher: nichts. Mehrere Änderungen desselben Felds hintereinander ergeben einen Vermerk.
void vermerkeKorrektur(Turnier &t, int rundenIndex, const std::string &jetzt, const std::string &feld,
                       const std::string &alt, const std::string &neu);

// Meiste Kreuze zuerst; leer, wenn `ri` keine Kreuzrunde ist.
std::vector<Qualifikationszeile> qualifikationszeilen(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln);
// Würde die Folgerunde von `ri` mit `anzahl` Paaren ein anderes Starterfeld
// ergeben als die vorhandene? Nachgerückte zählen nicht als Abweichung, ein schon mit Begründung behaltenes Feld auch
// nicht. (false, wenn es keine Folgerunde gibt.)
bool folgerundeWeichtAb(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln);
// Eine im Ablauf entschiedene Kreuzrunde wurde danach korrigiert, und ihre Folgerunde hat jetzt ein anderes Feld, als
// die Wahl ergäbe: Das muss die Turnierleitung entscheiden (ersetzen oder mit Begründung behalten).
// Passt das Feld der schon angelegten Runde zu `soll` (Nachgerückte und eine begründet behaltene Abweichung zählen mit)?
bool feldPasst(const Runde &r, std::vector<int> soll);
bool feldNachKorrekturOffen(const Turnier &t, int ri, const Regelwerk &regeln);
// Warnung für Listen und Tablet, die Weitergekommene oder Ausgeschiedene der Runde nennen: Die Wertungen ergeben ein
// anderes Feld als das der angelegten Folgerunde. Anders als feldNachKorrekturOffen auch, solange die Runde nach
// „Zurück“ noch offen ist. Leer = passt oder mit Begründung behalten (additiv 2026-12-31).
std::string folgefeldWarnung(const Turnier &t, int ri, const Regelwerk &regeln);
// OP-1: Das Feld der Runde `ri` widerspricht den Wertungen davor und wird öffentlich zurückgehalten.
bool feldZurueckgehalten(const Turnier &t, int ri, const Regelwerk &regeln);

// Paare, deren Anwesenheit vor der ersten Runde noch offen ist (ohne Sternchenpaare
// und Freilose, die erst in einer späteren Runde einsteigen).
int offeneAnwesenheiten(const Turnier &t, const Regelwerk &regeln);

// Rundenart der Folgerunde für eine gewählte Paarzahl (Engine: Auswahlbaustein
// der Phase, Einzel: beste Einstufung der Schnittanalyse).
Rundenart zielFuerSchnitt(const Turnier &t, int ri, int paare, const Regelwerk &regeln);

// --- Steuerung -----------------------------------------------------------------

struct Ablaufkontext {
    int sollWertungsrichter = 0;  // aus dem Regelwerk (Turnierform)
    const Wettbewerbsart *wettbewerbsart = nullptr; // für Klassen-/Tanzprüfung (Warnungen)
    Abschlussangaben abschluss;
};

// F1 (D 8.1, D 8.1.8, D 8.1.9): Zahl der Wertungsrichter des Turniers gegen die
// Regeldaten der Turnierform (wertungsrichterZulaessig). GenehmigungNoetig
// sperrt den Start, bis die Genehmigung bestätigt ist, Unzulaessig ganz.
WrZahlPruefung wertungsrichterzahlImTurnier(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k);
// Genehmigung bestätigt: Haken gesetzt, „wer/wann“ ausgefüllt und für die heutige Zahl der
// Wertungsrichter erteilt. Ältere Dateien nennen keine Zahl; dort ließ sich nur eine ungerade
// genehmigen.
bool genehmigungWrZahlBestaetigt(const Turnier &t);
// Wo die Regel zur Genehmigung steht: TSO D 8.1.8, bei Formationen D 8.1.9.
std::string genehmigungsFundstelle(const Turnier &t, const Regelwerk &regeln);
// Eine unzulässige oder nicht genehmigte Zahl sperrt in Prüfung und Check-in, solange nichts gewertet ist: Bis dahin
// lässt sich das Wertungsgericht noch ändern. Danach steht sie nur noch als Fehler daneben, damit kein Turnier hängen bleibt.
bool wrZahlGeduldet(const Turnier &t);
// Vermerk „Wertungsgericht“, wenn die erste Runde trotzdem mit einer solchen, einer geraden Zahl (Einzel) oder unter der
// Mindestzahl der WDSF gewertet ist; beim Auswerten der ersten Runde, einmal je Wortlaut.
void vermerkeAbweichendeWrZahl(const Veranstaltung &v, Turnier &t, const Ablaufkontext &k, const std::string &jetzt);
// Bestätigt bzw. widerruft die Genehmigung mit Vermerk „Wertungsgericht“.
void bestaetigeGenehmigungWrZahl(Turnier &t, const std::string &jetzt, const std::string &durch,
                                 const Regelwerk &regeln);
void widerrufeGenehmigungWrZahl(Turnier &t, const std::string &jetzt);

// F2: Ersatzwertungsrichter `neuId` für `altId` ab gerichtswechselAbRunde
// (Spalte bleibt gleich); Runden mit Wertungen behalten ihr Wertungsgericht.
// Prüft nur die Ids; ob der Ersatz zulässig ist, entscheidet vorher
// pruefeWertungsrichterErsatz. `altId` darf auch schon ohne Ersatz ausgefallen
// sein (ausgefalleneOhneErsatz): `neuId` rückt dann an seiner Stelle ein, das
// Gericht hat wieder einen mehr. false: `altId` ist keines von beiden oder
// `neuId` schon im Wertungsgericht. `entschiedenVon`: wer den Ersatz nach Turnierbeginn
// entschieden hat (Chairperson, ohne sie die angegebene Person); dann nennt
// auch die Rücknahme, wer entschieden hat.
bool setzeErsatzwertungsrichter(Turnier &t, int altId, int neuId, const std::string &entschiedenVon = {});
// Ausfall ohne Ersatz, gleicher Geltungsbeginn. false (nichts geändert): `id` nicht im
// Wertungsgericht oder es blieben weniger als kMindestWertungsrichter.
bool nimmWertungsrichterHeraus(Turnier &t, int id);
// Wertungsrichter des Turniers ohne die bei absoluter Wertung als ausgefallen vermerkten.
int aktiveWertungsrichter(const Turnier &t);
// Letzter Ausfall oder Ersatz, der noch das heutige Wertungsgericht bestimmt; sonst nullptr.
const Gerichtswechsel *letzterGerichtswechsel(const Turnier &t);
// Leer = Rücknahme möglich, sonst der Grund: In einer Runde oder Stichrunde ist mit dem
// geänderten Wertungsgericht schon etwas erfasst (oder es gibt keinen Wechsel).
std::string gerichtswechselRuecknahmeGesperrt(const Turnier &t);
// Stellt das Wertungsgericht vor dem letzten Wechsel wieder her, samt Spalten, AJS- und
// WR-Gruppen, und vermerkt es samt Begründung unter „Wertungsgericht“. false (nichts geändert):
// gesperrt, ohne Begründung oder ohne `entschiedenVon`, wenn der Ersatz eines nennt.
bool nimmGerichtswechselZurueck(const Veranstaltung &v, Turnier &t, const std::string &jetzt, const std::string &begruendung,
                                const std::string &entschiedenVon = {});
// Regelverstöße des Wertungsgerichts nach diesem Ersatz (D 8.3.3 u. a.), wie in
// der Prüfung vor dem Start; leer = keine oder Ersatz nicht möglich.
std::vector<std::string> verstoesseNachErsatz(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k, int altId, int neuId);

// F7a: Gleichstand um Platz 1 nach Skating. TSO 2027: der Veranstalter
// entscheidet über Stichrunde oder geteilten Platz (Anhang 2 Regel 11); TSO
// 2026: wie bisher (Vorgabe geteilt, Turnierleiter kann eine Stichrunde
// ansetzen). Hinweistext für den Knopf und Vermerk für den Turnierbericht.
std::string gleichstandPlatzEinsHinweis(const Regelwerk &regeln);
// Vermerk, wenn der Platz geteilt bleibt (keine Stichrunde).
std::string gleichstandPlatzEinsVermerk(const Regelwerk &regeln);

// Art eines Hindernisses vor „Weiter“ (docs/design-system.md, Zustandsmodell).
enum class Hindernisart {
    Keins,     // Weiter möglich
    Wartet,    // normaler Arbeitsstand: eine Eingabe fehlt noch (Anwesenheit, Zettel, Auslosung, Begründung …)
    Blockiert, // Fehler oder Regelverstoß: erst Daten korrigieren bzw. Genehmigung einholen
};

struct Hindernis {
    Hindernisart art = Hindernisart::Keins;
    std::string text;  // Grund; leer bei Keins
    // Stand des Schritts, z. B. „5 von 5 Zetteln erfasst“ (auch bei Keins; leer = keiner). Runde und
    // Paarzahl gehören nicht hinein: sie stehen in der Überschrift des geführten Ablaufs.
    std::string stand;
    // Derselbe Stand in Teilen: die Zahl steht groß im Kopf, der Rest neben „Weiter“. soll == 0: keine Zahl.
    enum class Einheit { Paare, Zettel, Kreuzsummen, Taenze };
    std::size_t ist = 0, soll = 0;
    Einheit einheit = Einheit::Zettel;
    std::string rest; // Grund bzw. Stand ohne die Zahl; nur mit soll > 0
};

// Wozu ein Befund der Prüfung vor dem Start gehört; danach richtet sich, wo man ihn behebt.
enum class Startthema {
    Turnierdaten,    // Regelwerk, Klasse, Rundenfolge
    Taenze,
    Meldungen,
    Startnummern,
    Wertungsgericht,
    Genehmigung,     // Zahl der Wertungsrichter nach D 8.1.8/8.1.9, bestätigt im Turnierfenster
    Anwesenheit,     // Wertungsrichter-Check-in, erst am Turniertag
    Turnierleitung,
    Kombination,
};
// Alles, was den Start im Schritt Prüfung aufhält, unabhängig vom gespeicherten Schritt.
// weiterHindernis nennt davon das erste.
struct Starthindernis {
    Startthema thema = Startthema::Turnierdaten;
    Hindernisart art = Hindernisart::Blockiert;
    std::string text;
};
// Nur die Zahl der Wertungsrichter: zu wenige, unzulässig oder ohne bestätigte Genehmigung (Thema Genehmigung).
std::optional<Starthindernis> wrZahlHindernis(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k);
std::vector<Starthindernis> starthindernisse(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k);
// Hinweise der Prüfung vor dem Start (schrittHinweise im Schritt Prüfung) mit Thema und Schwere.
struct Starthinweis {
    Startthema thema = Startthema::Turnierdaten;
    Pruefhinweis::Schwere schwere = Pruefhinweis::Schwere::Warnung;
    std::string text;
    bool wrZahl = false; // andere Zahl von Wertungsrichtern als vorgesehen
};
std::vector<Starthinweis> starthinweise(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k);

// Hindernis vor „Weiter“ mit Art und Stand. Die Art kommt aus der Prüfung selbst.
Hindernis weiterHindernis(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k);
// Leer = „Weiter" möglich, sonst der Grund (= weiterHindernis(...).text).
std::string weiterGesperrt(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k);
// Hinweise zum Schritt (keine Hindernisse), z. B. WR-Zahl, Kreuzzahl, Pause.
std::vector<std::string> schrittHinweise(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k,
                                         const std::string &jetzt);
// Wer im Turnier wertet und es zugleich als Turnierleiter, Beisitzer oder Chairperson leitet, je Person und Aufgabe ein
// Satz (R4-BC-1). Nur ein Hinweis; er kommt auch in den Turnierbericht.
std::vector<std::string> doppelrollenHinweise(const Veranstaltung &v, const Turnier &t);
// Auffälligkeiten beim Start des Turniers, die groß über dem Schritt stehen
// (Schritte Prüfung und Check-in, dazu bis zur ersten Wertung die Zahl der Wertungsrichter und bis zum
// Abschluss anwesende Paare, die in keiner Runde stehen; sonst leer). Keine Sperre: der Turnierleiter
// entscheidet. Fehler = Regelverstoß im Wertungsgericht (z. B. zwei aus einem
// Verein, TSO D 8.3.3) oder fehlende Wertungsrichter; Warnung = am Turniertag
// ist noch gar kein Wertungsrichter eingecheckt. Was schon als Blocker
// (weiterHindernis) in der Statuszeile steht, fehlt hier. Dieselben Texte stehen
// auch in schrittHinweise; die Oberfläche zeigt sie nur einmal.
struct Startwarnung {
    enum class Thema { Wertungsgericht, Anwesenheit, Chairperson, Nachtrag, Sperre }; // Nachtrag: anwesend, aber nicht in der ersten Runde (kern/nachtrag.h)
    Thema thema = Thema::Wertungsgericht;
    Pruefhinweis::Schwere schwere = Pruefhinweis::Schwere::Fehler;
    std::string text;
};
std::vector<Startwarnung> startwarnungen(const Veranstaltung &v, const Turnier &t, const Ablaufkontext &k);
// Begrenzt den gespeicherten Schritt/Runde auf das, was die Daten hergeben
// (die freien Seiten können Runden geändert haben). Liefert true bei Änderung.
bool begrenzeSchritt(Turnier &t);
// Runden liegen vor, im Check-in ist aber niemand vermerkt (Import, freie Seiten, alte Datei):
// Aus dem Check-in geht es dann mit den vorhandenen Runden weiter.
bool rundenOhneCheckin(const Turnier &t);
// Ohne Check-in hält eine ausstehende Losung (Auslosung, Startfolge, WR-Gruppen) nicht auf: Die Runde kann schon getanzt sein.
// Solange sie keine Wertung hat, nennt dieser Satz, was fehlt; die Oberfläche fragt dann einmal nach. Sonst leer.
std::string losungOhneCheckinOffen(const Turnier &t, const Runde &r);
// Schritt vorwärts/zurück (reine Navigation; das Anlegen von Runden macht die
// Oberfläche vor `weiter` mit den Funktionen oben).
void schrittWeiter(Turnier &t);
void schrittZurueck(Turnier &t);
// Runde stornieren: Die laufende Runde und alles danach fällt weg, und die Wahl davor steht wieder offen, nach der
// ersten Runde der Check-in, sonst die Runde, aus der das Feld kommt. Kleines und Großes Finale entstehen zusammen
// und fallen zusammen weg. `stornoAb`: erste betroffene Runde, -1 = nichts zu stornieren.
int stornoAb(const Turnier &t);
bool storniereRunde(Turnier &t, const std::string &jetzt);

// --- Hilfen --------------------------------------------------------------------

// Nachrücken (WDSF ohne Rückzug, TAF): Startnummern der bestplatzierten in
// Runde ri−1 ausgeschiedenen Paare (bei Gleichstand alle Gleichplatzierten).
// Leer bei der ersten Runde, ohne Ausgeschiedene und immer beim DTV: Dort bleibt der Platz frei (F5).
std::vector<int> nachrueckKandidaten(const Turnier &t, int ri);
// Nimmt die Paare in Runde ri auf (Wertungen werden nachgeführt).
void rueckeNach(Turnier &t, int ri, const std::vector<int> &nummern);

// Minuten seit dem Ende der Runde `ri` (Runde::beendet); -1 wenn unbekannt.
int minutenSeitRundenende(const Turnier &t, int ri, const std::string &jetzt);

// Zettel eines Wertungsrichters als vollständig eingegeben markieren/aufheben.
// WDSF-Zertifizierung 1.1: Bei WDSF-Turnieren darf der Auswerter abgegebene Wertungen nicht
// mehr ändern. Gesperrt ist eine Wertung nach dem Ende der Runde und ein digital
// abgegebener Bogen sofort; öffnen kann nur die Chairperson.
// DTV-Turniere (Anforderungen 2014, 4.8): gesperrt sind nur digital abgegebene Bögen. „Korrektur“ öffnet
// sie mit Begründung, die Wertung ist dann heraus. Papierzettel und TAF-Turniere: nie gesperrt.
bool wertungGesperrt(const Turnier &t, const Runde &r, int wertungsrichterId);
// Paar, das der Veranstalter in der Runde vergessen hat (WDSF-Zertifizierung 7.21): wird samt
// Auslosung aufgenommen und gilt als anwesend, vorhandene Wertungen bleiben. Leer: möglich.
std::string paarFehltHindernis(const Turnier &t, int rundenIndex, int startnummer);
// Für die Rückfrage vor der Aufnahme: das Paar ist in einer früheren Runde ausgeschieden, mit deren Namen (R4-BC-2). Leer: nein.
std::string paarFehltHinweis(const Turnier &t, int rundenIndex, int startnummer);
bool nimmFehlendesPaarAuf(Turnier &t, int rundenIndex, int startnummer);
// Andere Reihenfolge der Tänze in dieser Runde (WDSF-Zertifizierung 5.4, 5.12), nur solange
// nichts gewertet ist. Leer: übernommen, sonst der Grund.
// In Kreuzrunden der WDSF über fünf Tänze darf einer davon fehlen (Rules E.8.1.1); die Auslosung
// der Runde entfällt dann.
bool taenzeDerRundeWaehlbar(const Turnier &t, int rundenIndex);
std::string setzeTanzfolge(Turnier &t, int rundenIndex, const std::vector<std::string> &taenze);
// Vier statt fünf Tänze in einer Vor- oder Zwischenrunde (WDSF Rules E.8.1.1: über 60 Paare, die Chairperson
// wählt, der ausgelassene Tanz wechselt je Runde, ab der 48er-Runde alle fünf). Vorgabe sind immer alle fünf
// (Entscheidung des Nutzers 2026-12-30, auch Management-Dokument § 3); vier gibt es nur, wenn die Chairperson es festlegt.
// Tänze des Turniers, die in der Runde nicht getanzt werden (leer = alle).
std::vector<std::string> weggelasseneTaenze(const Turnier &t, const Runde &r);
// Gibt es die Wahl in dieser Runde überhaupt (WDSF, Auswahlrunde, fünf Tänze)?
bool tanzWeglassenMoeglich(const Turnier &t, int rundenIndex);
// Was nach der Regel gegen diese Wahl spricht; die Chairperson darf trotzdem.
std::vector<std::string> tanzWeglassenHinweise(const Turnier &t, int rundenIndex, const std::string &tanz, const Regelwerk &regeln);
// Welcher Tanz wäre in dieser Runde an der Reihe? Der letzte zuerst, dann je Runde einen nach vorn. Nur zum Vorbelegen;
// leer, wenn nach E.8.1.1 alle fünf getanzt werden.
std::string faelligerTanz(const Turnier &t, int rundenIndex, const Regelwerk &regeln);
// `tanz` leer: wieder alle Tänze. Die Auslosung der übrigen Tänze bleibt; ist je Tanz gelost und kommt einer dazu,
// entfällt sie. Leer: übernommen, sonst der Grund.
std::string lasseTanzWeg(Turnier &t, int rundenIndex, const std::string &tanz, const std::string &entschiedenVon);
// Vermerk zur getroffenen Wahl für den Turnierbericht, samt den Hinweisen, die dagegen sprachen.
void vermerkeTanzwahl(Turnier &t, int rundenIndex, const std::string &tanz, const std::string &entschiedenVon, const std::string &jetzt, const Regelwerk &regeln);
void setzeZettelErfasst(Runde &r, int wertungsrichterId, bool erfasst);

} // namespace tz
