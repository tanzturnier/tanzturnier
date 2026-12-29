// Hoffnungsrunde festlegen (kern/ablauf.h, legeHoffnungsrundeAn): Die
// Turnierleitung gibt beide Zahlen selbst ein; das Programm schlägt keine vor.
#pragma once

#include "kern/ablauf.h"

#include <QString>

#include <functional>
#include <optional>

class QWidget;

namespace tz {

struct Hoffnungsrundenwahl {
    int direkt = 0;     // gehen an ihr vorbei
    int aufsteiger = 0; // kommen aus ihr dazu
};

// Zeigt den Dialog (modal) nach Kreuzrunde `ri`; `bisher` belegt ihn beim Ändern vor. nullopt = abgebrochen.
std::optional<Hoffnungsrundenwahl> frageHoffnungsrunde(QWidget *eltern, const Turnier &t, int ri, const Regelwerk &regeln,
                                                       const std::function<QString(const QString &)> &starterwort,
                                                       std::optional<Hoffnungsrundenwahl> bisher = {});
// Für Selbsttest und Tests: statt des Dialogs (leer = Dialog).
using Hoffnungsrundenersatz = std::function<std::optional<Hoffnungsrundenwahl>(const Hoffnungsrundenangebot &)>;
void setzeHoffnungsrundenersatz(Hoffnungsrundenersatz ersatz);

// Kleines und Großes Finale (TAF K.8): Zahl der Paare im Großen Finale, vorbelegt mit `bisher` oder dem Vorschlag der
// Tabelle; leer = abgebrochen. Ersatz für den Selbsttest wie oben.
std::optional<int> frageFinale(QWidget *eltern, const Turnier &t, int ri, const Regelwerk &regeln,
                               const std::function<QString(const QString &)> &starterwort, int bisher = 0);
using Finalersatz = std::function<std::optional<int>(const Finalangebot &)>;
void setzeFinalersatz(Finalersatz e);

} // namespace tz
