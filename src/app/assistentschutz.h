// Hält Personendaten aus dem heraus, was der KI-Assistent über Videovorlagen erfährt (ADR-37).
//
// Ob ein freier Text einen Namen enthält, lässt sich nicht sicher erkennen, und schon die Antwort
// „dieser ja, jener nein“ verriete, wer gemeldet ist. Deshalb wird in Vorlagen der Veranstaltung
// jeder Text zur Marke „[Text 1]“, der nicht mitgeliefert ist: Name, Elementnamen, feste Texte,
// Gruppen, Schriften. Lesbar bleiben Platzhalter, Bedingungen und Trennzeichen. Der Vorschlag
// enthält die Marke, und erst am Bildschirm des Menschen steht dort wieder der Text.
#pragma once

#include "videovorlage.h"

#include <QStringList>

namespace tz {

// Ersetzt fremde Texte durch Marken und hängt die Originale an `originale` (Marke n = Eintrag n-1).
void verdecke(Videovorlage &v, QStringList &originale);
// Setzt die Originale wieder ein, wo eine Marke steht.
void deckeAuf(Videovorlage &v, const QStringList &originale);
// Nur die Schriften, damit eine Vorschau so breit läuft wie auf Sendung.
void deckeSchriftenAuf(Videovorlage &v, const QStringList &originale);
// Verdeckt in einer Meldung des Programms die Originale, die sie in „…“ nennt.
QString verdeckt(QString meldung, const QStringList &originale);
// Name eines Vorschlags oder KI-Programms: eine Zeile ohne Zeichen, die in einem Dialog wie Text des Programms wirken.
QString saubererName(const QString &t, int laenge);
// Ohne Steuer- und Richtungszeichen, höchstens `laenge` Zeichen.
QString saubererText(const QString &t, int laenge, bool umbruch = false);

} // namespace tz
