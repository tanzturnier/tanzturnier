// Bögen der Digis und das Veranstaltungsmodell: eintragen, zur Korrektur herausnehmen, vergleichen, Prüfsummen.
#pragma once

#include "server/digidaten.h"

#include <QJsonObject>
#include <QString>

#include <string>
#include <vector>

namespace tz {

// Kurze, gut lesbare Prüfsumme zum Vergleichen zwischen Gerät und
// Turnierrechner: vier Gruppen zu je vier Zeichen aus den ersten 10 Byte der
// SHA-256-Prüfsumme ("sha256:<hex>"), Alphabet ohne 0/O, 1/I/L, 5/S, 8/B
// ("K7MQ-3RXT-9WAE-4PZC"). Leer bei leerer oder ungültiger Eingabe.
QString kurzePruefsumme(const QString &pruefsumme);

// Musikdauer eines AJS-Tanzes in Sekunden (WDSF Chairpersons’ Handbook 3.0, 4.2).
int ajsMusikdauer(const Runde &r, int tanz);

// Fingerabdruck der AJS-Festlegung einer Runde (leer, wenn keine AJS-Runde).
std::string digiAjsAbdruck(const Runde &r);
// Steht der abgesendete AJS-Bogen unverändert in der Runde (Korrektur nur
// am unveränderten Original)?
bool ajsBogenStehtImModell(const Runde &r, const DigiBogen &b);
// Entfernt die AJS-Werte eines Wertungsrichters für einen Tanz (-1 = alle
// Tänze) aus der Runde (Korrektur über den Turnierrechner).
void entferneAjsDigiWerte(Runde &r, int wertungsrichterId, int tanz);

// Trägt einen abgesendeten Bogen in die Veranstaltung ein (Wertungen der
// Spalte des Wertungsrichters, `erfassteZettel` ohne Doppel). Prüft vorher,
// dass Startnummern, Tänze und Wertungsrichter der Runde noch zum Bogen
// passen; sonst bleibt die Veranstaltung unverändert und `fehler` sagt warum.
// Mehrfaches Eintragen ändert nichts weiter (idempotent).
// Zur Korrektur geöffneter Bogen: seine Werte wieder heraus, mit Vermerk (nach dem Rundenende auch je geändertem Wert).
void nimmBogenHeraus(Veranstaltung &v, int turnierId, int rundenIndex, int wertungsrichterId, int tanz, const std::string &zeit,
                     const std::string &begruendung, const std::string &wer);
bool trageBogenEin(Veranstaltung &v, const DigiBogen &b, std::string *fehler = nullptr);

namespace digi {

// Werte eines Paars auf einem AJS-Bogen, so viele, wie der Tanz verlangt; -1 = offen.
std::vector<int> ajsBogenwerte(const DigiBogen &b, std::size_t starter, std::size_t spalten);

// Bogen, wie er mit seiner Prüfsumme im Protokoll steht: absolute Wertung (ein Tanz) und Kreuze/Plätze (ganze Runde).
QJsonObject ajsBogenJson(const DigiBogen &b);
QJsonObject bogenJson(const DigiBogen &b);
// "sha256:…" über genau diese Angaben.
QString pruefsummeUeber(const QJsonObject &bogen);

// Prüfsumme der WDSF über die ganze Runde, 0..9999; -1, solange nicht alles abgesendet ist.
int wdsfPruefsummeDerRunde(const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId);

} // namespace digi
} // namespace tz
