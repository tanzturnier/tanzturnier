// Equality-Paare (DVET) in Einzelturnieren – TSO 2027 Anhang 8, Pilot
// 01.01.2026 bis 31.12.2027 (Paket 1, 2026-12-21).
//
// Equality ist KEINE eigene Wettbewerbsart: die Paare tanzen in gewöhnlichen
// Einzelturnieren mit, die Auswertung (Kreuze, Skating) bleibt unverändert.
// Neu sind nur:
//  - das Kennzeichen am Starter (Starter::zulassung = DvetEquality),
//  - Zulassungshinweise aus den Regeldaten (Regeldaten::equality), nie eine
//    harte Sperre: Melden, Check-in und Hinweisliste vor dem Start,
//  - keine Aufstiegswertung (keine Aufstiegspunkte/-platzierungen, kein
//    Aufstieg durch Beschluss, ESV `aufstieg` = 0).
//
// Alles, was befristet oder fassungsabhängig ist (Zeitraum, Turnierformen,
// Startgruppen, Mindestalter, Fundstellen), steht in der Regeldatei. Fehlt
// der Block (z. B. TSO 2026, WDSF), ist keine Equality-Prüfung möglich: es
// gibt einen Hinweis, keinen Fehler (Annahme AP1.1).
//
// Wiederverwendung (Doppelstart u. a.): `zulassungshinweise` liefert je
// Meldung die Hinweise; Melden, Check-in und `schrittHinweise` rufen nur das.
#pragma once

#include "kern/checkin.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <string>
#include <vector>

namespace tz {

inline bool istEquality(const Starter &s) { return s.zulassung == Startzulassung::DvetEquality; }

// Kurzzeichen am Starter in Listen, Druck und HTML (deutsch und englisch gleich).
constexpr const char *kEqualityKennzeichen = "Equality";

// Sind Equality-Paare in diesem Turnier zugelassen (aus den Regeldaten)?
enum class Equalityzulassung { Ja, Nein, NichtPruefbar };
struct Equalitystatus {
    Equalityzulassung zulassung = Equalityzulassung::NichtPruefbar;
    // Gründe in eigenen Worten mit Fundstelle, z. B. „in einer
    // Landesmeisterschaft nicht startberechtigt (TSO F I 5.2.2.1 i. V. m. Anhang 8)“.
    // Bei Ja: kurze Begründung („Offenes Turnier, Hauptgruppe“).
    std::vector<std::string> gruende;
    // Eine Zeile für die Oberfläche: „Equality-Paare zugelassen: ja (…)“.
    std::string zeile() const;
};
Equalitystatus equalityImTurnier(const Veranstaltung &v, const Turnier &t);

// Hinweise zu einer Meldung (leer, wenn der Starter kein Equality-Paar ist):
// Zulassung im Turnier, Altersgruppe laut Startbuch („ab Hauptgruppe II auch
// die nächstjüngere“), Mindestalter bestätigen. `mitAlter`: den Hinweis zum
// Mindestalter mitliefern (in Sammellisten fasst der Aufrufer ihn zusammen).
std::vector<std::string> zulassungshinweise(const Veranstaltung &v, const Turnier &t, const Starter &s, int startnummer,
                                            bool mitAlter = true);

// Alle Hinweise eines Turniers für die Hinweisliste vor dem Start bzw. den
// Check-in-Schritt (nur startende Meldungen); Mindestalter in einer Zeile.
std::vector<std::string> zulassungshinweiseImTurnier(const Veranstaltung &v, const Turnier &t);

// Check-in eines Paars über den Bereich: Hinweise je gemeldetem Turnier mit
// Turniertitel davor; leer bei gewöhnlichen Startern.
std::vector<std::string> zulassungshinweiseImBereich(const Veranstaltung &v, const Checkinbereich &b, int starterId);

// Hinweis „Mindestalter … am 31.12.<Jahr> bestätigen“ (leer ohne Regeldaten).
std::string mindestalterHinweis(const Veranstaltung &v, const Turnier &t);

// Startnummern im Turnier ohne Aufstiegswertung (Equality-Paare; auch ohne
// Regeldaten, im Zweifel gesperrt). Für beschluss.h und aufstiegImTurnier.
std::vector<int> startnummernOhneAufstieg(const Veranstaltung &v, const Turnier &t);
bool ohneAufstieg(const Veranstaltung &v, const Turnier &t, int startnummer);

// Ist im Turnier mindestens ein (startendes oder gewertetes) Equality-Paar?
// Druck/HTML zeigen Kennzeichen und Legende nur dann (Einzel bytegleich).
bool equalityImTurnierGemeldet(const Veranstaltung &v, const Turnier &t);

// Fundstelle des Pilots für die Legende, z. B. „TSO Anhang 8“ (Druck/HTML
// setzen den Satz drumherum in ihrer Sprache).
std::string equalityFundstelle(const Veranstaltung &v, const Turnier &t);

} // namespace tz
