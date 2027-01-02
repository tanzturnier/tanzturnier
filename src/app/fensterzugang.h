// Was die herausgelösten Teile des Hauptfensters von ihm brauchen. Mehr sollen sie nicht kennen.
#pragma once

#include "seitenart.h"

#include <QString>

#include <functional>

class QWidget;

namespace tz {

class Netzbetrieb;
struct Kontext;
struct Veranstaltung;

// Wie die Vorgabe für „Name am Turnierrechner“ (digiseite.cpp).
inline QString anmeldename() { return qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME")); }

struct Fensterzugang {
    QWidget *fenster = nullptr; // Elternteil der Dialoge
    Veranstaltung &v;
    Kontext &kontext;
    std::function<bool()> zeigtAuswahl; // keine Veranstaltung offen
    std::function<bool()> nurAnsicht;
    std::function<Netzbetrieb *()> betrieb; // Mehrplatz; nullptr = noch nie eingeschaltet
    std::function<void()> speichereSofort;  // ohne Datei geschieht nichts
    std::function<void()> alleNachziehen;   // die Änderung kam von außen: auch ein eben bedientes Turnierfenster
    std::function<int()> gewaehltesTurnier;
    std::function<void(Seitenart, int turnier)> zeigeSeite;
    std::function<void(const QString &text, int ms)> melde; // Statuszeile
};

} // namespace tz
