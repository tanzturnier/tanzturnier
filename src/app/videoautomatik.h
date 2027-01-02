// Automatik der Videoausgabe: was ohne Bediener zu sehen ist (docs/videoausgabe.md, „Automatik“).
// Reine Funktion aus dem Modell; wann etwas kommt und geht, entscheidet VideoAutomatiklauf.
//
// Verraten wird höchstens, was der Ablauf schon freigegeben hat:
// - Runden nur bei Turnieren im geführten Ablauf. Sonst steht nicht fest, was entschieden ist.
// - Paare einer Folgerunde und das Ergebnis warten (`wartetAuf`), bis der Saal es weiß.
// - Nach der Endrunde nichts, bis das Turnier abgeschlossen ist. Dann das Ergebnis.
#pragma once

#include "videoszene.h"

#include <QDateTime>
#include <QList>
#include <QString>

#include <functional>

namespace tz {

struct Automatikschritt {
    Videowahl wahl;
    int sekunden = 8;
    bool wiederholt = false; // kehrt nach einer Pause wieder; sonst einmal je Lage
    int wartetAuf = -1;      // Runde, deren Paare er nennt, oder kAutomatikErgebnis; -1 = darf sofort
    int turnierId = 0;       // zu wahl.turnier
    QString merkmal;         // Ergebnis: kommt mit diesem Inhalt nur einmal, auch wenn sich die Lage ändert
    int abschlussVor = 0;    // Ergebnis: Sekunden seit „Turnier abschließen“
};

struct Automatikplan {
    QString lage;     // ändert sich mit allem, was die Einblendungen zeigen; dann von vorn
    int turnier = -1; // Index
    bool laeuft = false; // es wird getanzt: höchstens kAutomatikTafeln Ergebnisseiten am Stück
    QList<Automatikschritt> schritte;
    QString hinweis; // warum nichts zu zeigen ist (nur für die Steuerung)
};

inline constexpr int kAutomatikErgebnis = 1 << 20; // für wartetAuf
inline constexpr int kAutomatikTafeln = 4;            // mehr am Stück verdeckte zu lange das Tanzen
inline constexpr int kAutomatikErgebnisMinuten = 30; // so lange nach dem Abschluss

// `gehoertDazu`: Tag- und Flächenfilter des Steuerfensters. Laufen mehrere Turniere, geht das
// vor, in dem getanzt wird, sonst das erste.
Automatikplan videoAutomatik(const Veranstaltung &v, const std::function<bool(const Turnier &)> &gehoertDazu, const QDateTime &jetzt,
                              bool einteilungNamen = false);

} // namespace tz
