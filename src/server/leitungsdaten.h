// Daten für die Tablet-Seite der Turnierleitung (Turnierleiter, Beisitzer).
// Reine Funktionen ohne HTTP: Sie lesen das Modell über die vorhandenen
// Kernfunktionen (Auswertung, Rundenablauf, Gesamtergebnis) und rechnen
// nichts neu. Unvollständige Runden werden als „Wertung läuft, x von y
// Wertungsrichtern erfasst“ gekennzeichnet; Teilergebnisse erscheinen nie als
// Ergebnis. Die Antworten sind nur über geschützte Routen erreichbar
// (/api/leitung/…, siehe leitungszugang.h und docs/tablet-turnierleitung.md).
#pragma once

#include "kern/checkin.h"
#include "kern/modell.h"

#include <QJsonObject>
#include <QString>

#include <string>

namespace tz {

// Tag der Übersicht: heute, wenn es Turniere gibt; vor der Veranstaltung der
// erste, danach der letzte Turniertag; zwischen zwei Tagen der nächste.
std::string leitungsTag(const Veranstaltung &v, const std::string &heute);

// Turniere des Tages mit Bezeichnung, Startzeit, Fläche, Zustand, aktueller
// Runde, Zahl der Starter und Anwesenden; `flaecheId` > 0 filtert.
QJsonObject leitungUebersicht(const Veranstaltung &v, const std::string &heute, int flaecheId);

// Veranstalter, Ausrichter, Funktionäre nach Aufgabe, Wertungsgericht je Turnier.
QJsonObject leitungBesetzung(const Veranstaltung &v);

// Kopf eines Turniers: Runden (mit Stand) und welche Reiter Daten haben.
QJsonObject leitungTurnier(const Veranstaltung &v, const Turnier &t);

// Teil eines Turniers: starter | vorstellung | auslosung | zwischenstand |
// wertung | ergebnis; unbekannter Teil = starter. `runde` < 0 = laufende Runde.
// `anwesenheitSetzen`: Der Reiter „starter“ nennt je Zeile, was sich vermerken
// lässt (`id`, `vermerk`) und wo das Paar noch offen ist (`weitere`), oder in
// `hinweis`, warum nichts geht.
QJsonObject leitungTeil(const Veranstaltung &v, const Turnier &t, const QString &teil, int runde, bool anwesenheitSetzen = false);

// Anwesenheit vom Tablet: nur bis zur ersten Runde, danach entscheidet der
// Turnierrechner. `vorher`: Stand, den das Tablet zeigte; hat inzwischen jemand
// etwas Drittes eingetragen, wird abgelehnt. Rückgabe: Grund der Ablehnung, leer =
// `buchung` ist auszuführen; ohne Einträge gilt der gewünschte Stand schon.
std::string leitungAnwesenheit(const Veranstaltung &v, int turnierId, int starterId, const QString &vorher,
                               const QString &neu, const std::string &jetzt, Checkinbuchung &buchung);

// Öffentliche Fassung der Veranstaltung für /api/veranstaltung: Titel,
// Zeitraum, Flächen, Turniere mit Bezeichnung, Datum, Uhrzeit, Fläche,
// Zustand und Startliste (Nummer, Namen, Verein). Keine Wertungen,
// Kreuzsummen, Verbands-IDs, Check-in-Daten oder Funktionäre.
QJsonObject oeffentlicheVeranstaltung(const Veranstaltung &v);

} // namespace tz
