// Sprache der Programmoberfläche (docs/mehrsprachigkeit.md).
//
// Quellsprache ist Deutsch. Übersetzungen liegen in uebersetzungen/*.ts und
// stecken als ":/i18n/*.qm" im Programm. Die Wahl gilt ab dem nächsten Start:
// Fenster setzen ihre Texte beim Aufbau. Unabhängig davon bleiben die Sprache
// der Ausdrucke (druckoptionen.h), des HTML-Exports und der Digi-Seiten. Die
// Videoausgabe folgt der Oberfläche. Namen aus dem Kern: anzeigenamen.h.
#pragma once

#include <QLocale>
#include <QString>

#include <functional>

class QMenu;
class QWidget;

namespace tz {

enum class Oberflaechensprache { Deutsch, Englisch };

// Gespeicherte Wahl (Vorgabe Deutsch). TANZTURNIER_SPRACHE=de|en geht vor
// (Prüfen, Bildschirmfotos).
Oberflaechensprache gewaehlteSprache();
void setzeGewaehlteSprache(Oberflaechensprache s);
// Ist die englische Übersetzung eingebaut (Qt-Werkzeug lrelease beim Bau)?
bool englischVerfuegbar();

// Lädt die Übersetzungen und stellt Datums- und Zahlenformate um. Einmal beim
// Start, vor dem ersten Fenster. Ohne eingebaute Übersetzung bleibt es Deutsch.
void richteSpracheEin(Oberflaechensprache s);
// Sprache des laufenden Programms.
Oberflaechensprache aktiveSprache();

// Gebietsschema der Anzeige: de_DE oder en_GB (24 Stunden, Tag vor Monat).
QLocale anzeigeLocale();
// Deutsches Datumsmuster in der Sprache der Oberfläche: "ddd dd.MM." →
// "ddd d MMM", "dd.MM.yyyy HH:mm" → "d MMM yyyy HH:mm"; auf Deutsch unverändert.
QString datumsmuster(const QString &deutsch);

// Untermenü „Sprache / Language“.
void baueSprachmenue(QMenu *menue, QWidget *fenster, const std::function<bool()> &sofort = {});

} // namespace tz
