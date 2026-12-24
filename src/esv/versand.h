// Schmale Schnittstelle für den Versand an die ESV, ohne Netzwerkcode.
// Die Umsetzung über das Netz ist EsvClient (esv/esvclient.h, Bibliothek esvnetz).
//
// Ablauf laut Doku („Ergebnisse (schreibend)“, 1.6.2 und 2.0.0-wip):
//   POST /api/v1/ergebnis/{turnierId}
//   Authorization: Basic …           (Vereinsportal-Zugang; nie in Projektdateien)
//   User-Agent: Software/Version; Token=<Kennschlüssel des Programms>
//   Content-Type: Ergebnisdatei::mediaType (Level 2 Pflicht)
//   X-DTV-Pruefsumme: Ergebnisdatei::pruefsumme (nur 1.6.2, nur Endergebnis)
//   Rumpf: Ergebnisdatei::daten – genau diese Bytes (Prüfsumme gilt für sie)
// Freischaltung: Versand (und Abruf) nur mit Lizenz, vor dem Absenden prüfen:
//   eingetrageneLizenz(turniertag).erlaubt(Lizenzmodul::Dtv)   (lizenz/lizenzablage.h)
// Das Erzeugen der Datei bleibt frei (ADR-26).
// Antwort: {code, fehler, detail?}; Codes 200, 400, 403, 404, 405, 406, 415,
// 601–606, 610 (Anhang „Ergebniscodes“).
#pragma once

#include "esv/esv.h"

#include <QByteArray>
#include <QString>

namespace tz::esv {

struct Versandantwort {
    int code = 0;      // HTTP-/ESV-Code
    QString fehler;
    QString detail;
};

// Abstrakt: nimmt Bytes, nicht QJsonDocument, damit die Prüfsumme zu den
// gesendeten Bytes passt.
class Ergebnisversand
{
public:
    virtual ~Ergebnisversand() = default;
    virtual Versandantwort sende(int turnierId, const QByteArray &daten, const QString &mediaType,
                                 const QString &pruefsumme) = 0;
};

} // namespace tz::esv
