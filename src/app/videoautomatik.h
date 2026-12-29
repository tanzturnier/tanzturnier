// Automatik der Videoausgabe: was ohne Bediener zu sehen ist (docs/videoausgabe.md, „Automatik“).
// Reine Funktion aus dem Modell; wann etwas kommt und geht, entscheidet VideoSteuerung.
//
// Verraten wird höchstens, was der Ablauf schon freigegeben hat:
// - Runden nur bei Turnieren im geführten Ablauf. Sonst steht nicht fest, was entschieden ist.
// - Paare einer Folgerunde sind markiert (`folgerunde`) und warten auf die Durchsage.
// - Nach der Endrunde nichts, bis das Turnier abgeschlossen ist. Dann das Ergebnis.
#pragma once

#include "videoausgabe.h"

namespace tz {

struct Automatikschritt {
    Videowahl wahl;
    int sekunden = 8;
    bool wiederholt = false; // kehrt nach einer Pause wieder; sonst einmal je Lage
    bool folgerunde = false; // nennt, wer weiter ist
};

struct Automatikplan {
    QString lage;     // ändert sich mit allem, was die Einblendungen zeigen; dann von vorn
    int turnier = -1; // Index
    int turnierId = 0;
    int runde = -1;   // aus der die Paare kommen, für die Wartezeit
    QList<Automatikschritt> schritte;
    QString hinweis; // warum nichts zu zeigen ist (nur für die Steuerung)
};

inline constexpr int kAutomatikTafeln = 4;            // längere Einteilungen verdeckten zu lange das Tanzen
inline constexpr int kAutomatikErgebnisMinuten = 30; // so lange nach dem Abschluss

// `gehoertDazu`: Tag- und Flächenfilter des Steuerfensters. Laufen mehrere Turniere, gilt das erste.
Automatikplan videoAutomatik(const Veranstaltung &v, const std::function<bool(const Turnier &)> &gehoertDazu, const QDateTime &jetzt);

} // namespace tz
