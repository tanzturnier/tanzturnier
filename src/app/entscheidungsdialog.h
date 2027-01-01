// Einheitlicher Entscheidungsdialog der Turnierleitung für Entscheidungen der
// Regel-Engine (Regel-Engine-Entwurf 2.4/5.3, Schritt 8, 2026-12-21).
//
// Verlangt der Ablauf einer Schema-2-Regeldatei nach einer Runde eine
// Entscheidung (Ziel „entscheidung“ mit Optionen, kern/ablauf.h
// offeneEntscheidung), wählt die Turnierleitung hier eine Option und gibt –
// wenn die Datei es verlangt – eine Begründung an. Angelegt wird danach über
// legeNaechsteRundeNachEntscheidungAn; der Vermerk steht im Turnierbericht
// („Entscheidungen und Vermerke“). Einzel (Schema 1) kennt solche
// Entscheidungen nicht: der Dialog erscheint dort nie.
#pragma once

#include "kern/ablauf.h"
#include "kern/formation.h"

#include <QString>

#include <functional>
#include <optional>
#include <string>

class QWidget;

namespace tz {

struct Entscheidungsantwort {
    std::string option;      // Phasen-id
    std::string begruendung;
};

// Zeigt den Dialog (modal). nullopt = abgebrochen. `nachRunde` leer: Wahl vor der ersten Runde.
std::optional<Entscheidungsantwort> frageEntscheidung(QWidget *eltern, const Ablaufentscheidung &e,
                                                      const QString &nachRunde);
// Für Selbsttest und Tests: statt des Dialogs (leer = Dialog).
using Entscheidungsersatz = std::function<std::optional<Entscheidungsantwort>(const Ablaufentscheidung &)>;
void setzeEntscheidungsersatz(Entscheidungsersatz ersatz);

// Hälfte und Höchstzahl schließen sich aus: Die Chairperson wählt die Zahl, mit Begründung und Namen (beides Pflicht).
struct Abwaegungsantwort {
    int paare = 0;
    std::string begruendung; // samt „(entschieden von …)“, so steht sie im Turnierbericht
};
std::optional<Abwaegungsantwort> frageAbwaegung(QWidget *eltern, const Punkteschnittabwaegung &x, const QString &text, const QString &name);

// Legt die nächste Runde nach Runde `ri` an und fragt vorher, falls der Ablauf
// eine Entscheidung verlangt. Ohne Entscheidung: legeNaechsteRundeAn bzw. nach
// einer AJS-Runde legeFolgerundeNachAjsAn wie bisher. false mit leerem
// `fehler`: abgebrochen. Vorher fragt sie, wenn gesetzte Paare (Freilos, Sternchen) ohne Check-in in der neuen Runde
// fehlen würden; `frage(Titel, Text)` ersetzt diese Rückfrage, ohne sichtbares Fenster entfällt sie.
bool legeNaechsteRundeMitEntscheidungAn(QWidget *eltern, Turnier &t, int ri, int anzahl, Rundenart art,
                                        const Regelwerk &regeln, const std::string &jetzt, std::string *fehler,
                                        const std::function<bool(const QString &, const QString &)> &frage = {});

} // namespace tz
