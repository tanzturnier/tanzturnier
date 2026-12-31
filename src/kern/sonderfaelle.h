// Sonderfälle im Turnierablauf nach DTV-TSO (Fassung 2026):
//
// - Paar fällt aus (Nichtantreten, Aufgabe, Verletzung): F I 6.7.4 (Vor-/
//   Zwischenrunde: kein Kreuz im betroffenen Tanz), F I 6.7.5 (End- und
//   Stichrunde: schlechteste Wertung). Die TSO unterscheidet Aufgabe und
//   Verletzung nicht; beides ist „bricht vorzeitig ab“ bzw. „tritt nicht an“.
// - Disqualifikation: Teil C 19 (Ergebnis siehe gesamtergebnis.h), Lift F I
//   6.7.2 (Mehrheit der Wertungsrichter → Disqualifikation Pflicht).
// - Wertungsgericht: Teil D 8.1 (Anzahl), 8.1.8 (andere ungerade Anzahl mit
//   Genehmigung), 8.2 (kein Austausch während des Turniers), 8.3.3 (zwei
//   Wertungsrichter eines Vereins), 11.10 (Wertungsrichter tanzt nicht selbst).
//
// Reine Funktionen auf einfachen Typen (aus modell.h nur Ausfallart).
#pragma once

#include "kern/regelwerk.h"

#include "kern/modell.h"
#include "kern/skating.h"

#include <string>
#include <vector>

namespace tz {

using Kreuzwertungen = std::vector<std::vector<std::vector<int>>>; // [tanz][starter][wr]

// --- Paar fällt aus ------------------------------------------------------------

// Ausfallart: kern/modell.h

struct Ausfall {
    int startnummer = 0;
    int runde = 0;    // Index der Runde
    int abTanz = 0;   // Index des ersten betroffenen Tanzes (0 = ganze Runde)
    Ausfallart art = Ausfallart::NichtAngetreten;
    bool entschuldigt = false; // nur für NichtAngetreten; unentschuldigt = Verstoß (C 12.5)
    std::string begruendung;   // Pflicht bei Disqualifikation (C 19.2)
};

// Vor-/Zwischenrunde: Starter `starter` erhält ab Tanz `abTanz` in allen
// folgenden Tänzen der Runde kein Kreuz (F I 6.7.4). Fehlende Zeilen bleiben
// unberührt.
void trageAusfallInKreuzrundeEin(Kreuzwertungen &wertungen, int starter, int abTanz);

// End- oder Stichrunde: Starter `starter` erhält ab Tanz `abTanz` von jedem
// Wertungsrichter die schlechteste Wertung = Zahl der Starter der Runde
// (F I 6.7.5). Fallen mehrere Paare im selben Tanz aus, erhalten alle diese
// Wertung (Wortlaut 6.7.5; offene Frage in der Abnahmeliste).
void trageAusfallInEndrundeEin(std::vector<TanzWertungen> &wertungen, int starter, int abTanz);

struct Endrundenausfall {
    int starter = 0;  // Index in der Runde
    int abTanz = 0;
};

// Plätze eines Wertungsrichters in einem Tanz, ohne ausgefallene Paare und Lifts:
// m Paare tragen 1..m je einmal; geteilte Plätze gibt es auf dem Zettel nicht.
struct Platzmaengel {
    int paare = 0; // m
    std::vector<int> ausserhalb, doppelt, fehlt;
    bool leer() const { return ausserhalb.empty() && doppelt.empty() && fehlt.empty(); }
    bool operator==(const Platzmaengel &) const = default;
};
Platzmaengel pruefePlaetze(const std::vector<int> &plaetze);
std::string platzmaengelText(const Platzmaengel &m); // „Platz 3 doppelt, Platz 4 fehlt“, leer ohne Mängel

// Wie pruefeEndrunde, aber mit ausgefallenen Paaren: In jedem Tanz und je
// Wertungsrichter haben die ausgefallenen Paare die schlechteste Wertung n,
// die übrigen genau die Plätze 1..(n − Zahl der Ausgefallenen) je einmal.
// Lift-Felder (F I 6.7.2) zählen wie Ausfall-Felder: je Wertungsrichter
// tragen sie die schlechteste Wertung n, die übrigen Paare 1..m lückenlos.
struct Endrundenlift {
    int tanz = 0;
    int starter = 0;
    int wertungsrichter = 0; // Spalte
};
std::vector<std::string> pruefeEndrundeMitAusfaellen(const std::vector<TanzWertungen> &wertungen,
                                                     const std::vector<Endrundenausfall> &ausfaelle,
                                                     const std::vector<Endrundenlift> &lifts = {},
                                                     const std::vector<std::string> &taenze = {}); // sonst „Tanz 1“ …

// Kurzer Ergebnisvermerk, z. B. "Aufgabe ab Tanz 3 (Wiener Walzer)".
// `taenze` darf leer sein, dann ohne Tanzname.
std::string ergebnisvermerk(const Ausfall &a, const std::vector<std::string> &taenze);

// Muss der Ausfall in den Turnierbericht? (C 16.3.2: besondere Vorkommnisse und
// Verstöße; C 19.2: Disqualifikation mit Begründung; C 12.5: unentschuldigtes
// Fehlen nach Startmeldung ist ein Verstoß.) Aufgabe und Verletzung gelten hier
// als besonderes Vorkommnis (Annahme).
bool gehoertInTurnierbericht(const Ausfall &a);

// Prüft einen Ausfall auf Vollständigkeit. Leer = in Ordnung.
std::vector<std::string> pruefeAusfall(const Ausfall &a, int taenzeDerRunde);

// --- Lift (F I 6.7.2) ------------------------------------------------------------

constexpr int kLift = -1; // Wertung "L" in Endrunden-Wertungen

// true, wenn die Mehrheit (mehr als die Hälfte) der Wertungsrichter im Tanz
// einen Lift erkannt hat: der Turnierleiter muss disqualifizieren.
bool liftMehrheit(const std::vector<bool> &liftJeWertungsrichter);

// Endrunde: "L" (kLift) wird wie die schlechteste Wertung (Zahl der Starter)
// behandelt. Liefert die Zahl der ersetzten Wertungen.
int ersetzeLiftInEndrunde(std::vector<TanzWertungen> &wertungen);

// --- Wertungsgericht (Teil D 8) --------------------------------------------------

struct Pruefhinweis {
    enum class Schwere { Fehler, Warnung };
    Schwere schwere = Schwere::Fehler;
    std::string text;
    bool zahl = false; // betrifft die Zahl der Wertungsrichter (der Ablauf sperrt dafür eigens)
    bool abweichung = false; // andere Zahl als vorgesehen, auch eine gerade
    bool vermerk = false; // in den Turnierbericht, wenn die erste Runde so gewertet ist (vermerkeAbweichendeWrZahl)
};

struct WrEintrag {
    std::string kennung;
    std::string verein;
    std::string person; // Schlüssel zum Personenvergleich (z. B. Verbands-ID), optional
    std::string ltv = {}; // Landesverband, leer = nicht erfasst
    std::string nation = {}; // leer = nicht erfasst
};

struct Wertungsgerichtslage {
    int sollAnzahl = 0;               // regelmäßige Zahl nach D 8.1 für die Turnierform
    bool abweichungGenehmigt = false; // D 8.1.8
    std::vector<int> zulaessig;       // D 8.1: Zahlen ohne Genehmigung (Regeldatei), leer = nur Soll
    bool genehmigungMoeglich = true;  // Regeldatei: D 8.1.8/8.1.9 gilt für die Turnierform
    // Gerade Zahl vorgesehen, auch wenn `zulaessig` nichts sagt: zwei gleich große
    // Gruppen bei Formationen (TSO D 8.1.9) und absoluter Wertung (AJS).
    bool geradeVorgesehen = false;
    // WDSF-Turnier: Hinweise zur Zahl ohne Fundstellen der TSO, keine Vereinsregel (D 8.3.3); wer selbst
    // tanzt, ist ein Hinweis auf die Befangenheit (Rules C.4.5) statt eines Fehlers (D 11.10).
    bool taf = false; // TAF-Reglement H.1, H.11
    bool wdsf = false;
    // Breitensport (Anhang 8 I.1): nicht nach der TSO; statt ihrer Fehler neutrale Hinweise.
    bool breitensport = false;
    bool andereVerbaende = false;     // D 8.3.1: jeder aus einem anderen LTV
    int auslandMindestens = 0;        // D 8.1.4.1: so viele ausländische (Regeldatei), 0 = keine Vorgabe
    std::string neutralFundstelle = {}; // gesetzt: kein Wertungsrichter aus einem teilnehmenden Verein (G I 11.13.2)
    struct Trainereinsatz {
        std::string kennung, team, fundstelle;
    };
    std::vector<Trainereinsatz> trainer = {}; // Wertungsrichter, die ein startendes Team trainieren
    std::vector<WrEintrag> wertungsrichter;
    std::vector<std::string> vereineDerStarter;
    std::vector<Verein> startervereine = {}; // dieselben mit Landesverband, nur für ähnliche Schreibweisen
    std::vector<std::string> personenAktivAmTag; // Personenschlüssel aller Tanzenden des Tages (11.10)
};

// Vermutlich derselbe Verein, nur anders geschrieben („TSC Beispiel“, „TSC Beispiel e. V.“)? Gleiche Namen und
// verschiedene Landesverbände: nein. Ob es derselbe ist, bleibt offen, deshalb folgt daraus nur ein Hinweis.
bool vereinAehnlich(const Verein &a, const Verein &b);

std::vector<Pruefhinweis> pruefeWertungsgericht(const Wertungsgerichtslage &lage);

// Mit weniger Wertungsrichtern ist keine Wertung gültig (D 8.1.5): sperrt den Start und das
// Weiterwerten mit den übrigen nach einem Ausfall.
inline constexpr int kMindestWertungsrichter = 3;

// Ein Wertungsrichter fällt während des Turniers aus. Die TSO erlaubt keinen
// Austausch während des Turniers (D 8.2) und regelt den Ausfall selbst nicht;
// Weiterwerten mit den übrigen bleibt möglich, solange mindestens drei bleiben. Die Hinweise beschreiben die
// Lage: Rest unter drei, gerade Zahl (D 8.1 nennt nur ungerade Zahlen für
// Einzelwettbewerbe) oder unter der Sollzahl (D 8.1.8). Vermerk im
// Turnierbericht (C 16.3.2). `regeln` für Fundstellen und Zuständigkeiten.
std::vector<Pruefhinweis> pruefeWertungsrichterAusfall(int anzahlVorher, int ausgefallen,
                                                       int sollAnzahl,
                                                       const Regelwerk &regeln,
                                                       const std::vector<int> &zulaessig = {}, bool genehmigungMoeglich = true,
                                                       bool breitensport = false);

// F2 (Nutzerentscheidung 2026-12-19 „Regelkonform umstellen“): Darf ein
// Ersatzwertungsrichter eingesetzt werden?
// - vor Turnierbeginn: ja, der Turnierleiter setzt ihn ein (D 4.4);
// - nach Beginn: kein Austausch (D 8.2); einen Ersatz setzt nur die
//   Chairperson ein (D 6.2), ihre Entscheidung kommt mit Begründung in den
//   Turnierbericht (D 6.1, C 16.3.2);
// - ohne benannte Chairperson: möglich mit Warnung. Wer dann entscheidet, sagt
//   Teil D nicht. Pflicht sind die Angabe, wer entschieden hat, und eine
//   Begründung (geändert 2026-12-29, vorher gesperrt).
// Gilt auch, wenn der Ersetzte nicht ausgefallen ist (Tausch).
// Gilt in TSO 2026 und 2027 gleich (Ziffern wortgleich, siehe annahmen.h).
enum class Ersatzregel { TurnierleiterDarf, NurDurchChairperson, OhneChairperson };
struct Ersatzpruefung {
    Ersatzregel regel = Ersatzregel::OhneChairperson;
    std::string text; // Erklärung bzw. Warnung mit Fundstelle
};
Ersatzpruefung pruefeWertungsrichterErsatz(bool turnierBegonnen, bool chairpersonBenannt,
                                           const Regelwerk &regeln);

// F1 (D 8.1): Bewertung der Zahl der Wertungsrichter für die Turnierform.
// `zulaessig` = Zahlen ohne Genehmigung (Regeldatei), leer = nicht hinterlegt
// (keine Aussage, ebenso bei WDSF und unter drei).
// - Ungerade geregelt: weniger als die größte zulässige Zahl nur mit
//   Genehmigung nach D 8.1.8. Kennt die Turnierform keine (8.1.1, 8.1.2: DM,
//   Deutschland-Cup, Rangliste), ist weniger unzulässig. Mehr regelt D 8.1.7
//   (Hinweis aus pruefeWertungsgericht).
// - Gerade geregelt (alle zulässigen Zahlen gerade: Formation, D 8.1.9): eine
//   ungerade Zahl ist unzulässig, jede andere gerade braucht eine Genehmigung.
enum class WrZahl { InOrdnung, GenehmigungNoetig, Unzulaessig };
struct WrZahlPruefung {
    WrZahl status = WrZahl::InOrdnung;
    std::string text;
};
WrZahlPruefung pruefeWertungsrichterzahl(int anzahl, const std::vector<int> &zulaessig,
                                         bool genehmigungMoeglich,
                                         const std::string &turnierformName,
                                         const Regelwerk &regeln);
// Fundstelle der Genehmigung: D 8.1.8, bei gerade geregelter Zahl D 8.1.9.
std::string genehmigungsFundstelle(const Regelwerk &regeln, bool geradeGeregelt);

// Prüft, ob in einer Runde alle Wertungen die Spaltenzahl des Wertungsgerichts
// haben. Leer = in Ordnung.
std::vector<std::string> pruefeWertungsrichterSpalten(const Kreuzwertungen &wertungen,
                                                      int wertungsrichter);

// F I 6.7.3: Jeder Wertungsrichter kreuzt je Tanz genau `soll` Paare an
// (Zielgröße der nächsten Runde). Hinweise je Tanz und Wertungsrichter mit
// abweichender Zahl. Ausgefallene Paare ändern die Sollzahl nicht (Annahme).
std::vector<std::string> pruefeKreuzzahl(const Kreuzwertungen &wertungen, int soll);

} // namespace tz
