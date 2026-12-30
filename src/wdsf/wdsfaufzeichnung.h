// Welche Antworten der WDSF aufgezeichnet werden (abgleich/antwortaufzeichnung.h,
// docs/schnittstelle-wdsf.md, „Antworten aufzeichnen“).
//
// Nie abgelegt werden das Token und die Gesamtlisten der Personen und Paare
// (wdsfbestand.h): die beiden Exporte und die Listen `person` und `couple`,
// solange sie nicht auf Namen oder MIN eingegrenzt sind. Von ihnen bleibt nur
// eine Fehlerantwort.
#pragma once

#include <QString>
#include <QUrlQuery>

namespace tz {

QString wdsfAntwortOrdner();

// Darf die Antwort auf diesen Pfad (ohne „/api/2“) mit diesem HTTP-Code abgelegt werden?
bool wdsfAntwortAufzeichenbar(const QString &pfad, const QUrlQuery &filter, int httpCode);

// Für den Dateinamen: Pfad und die Filter, ohne die sich Listen nicht unterscheiden
// lassen („/participant-competitionId-4711“). Namen und MIN stehen nie im Dateinamen von Suchen.
QString wdsfAntwortBezeichnung(const QString &pfad, const QUrlQuery &filter);

} // namespace tz
