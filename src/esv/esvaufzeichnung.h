// Aufzeichnung der Antworten der ESV zur Fehlersuche: je Abruf eine Datei mit
// dem Wortlaut der Antwort (docs/schnittstelle-esv.md 9.2a). Nur auf Wunsch;
// eingeschaltet wird sie im Dialog „Zugangsdaten DTV/WDSF“.
//
// Die Dateien sind lesbar und enthalten Namen und DTV-Nummern. Deshalb werden
// sie nach sieben Tagen gelöscht, und nie abgelegt werden die Zugangsdaten sowie
// die beiden Listen, die das Programm sonst nur verschlüsselt hält (esvbestand.h):
// alle Lizenzträger und alle Starter einer Wettbewerbsart. Von ihnen bleibt nur
// eine Fehlerantwort.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

namespace tz {

inline constexpr int kEsvAntwortTage = 7;

QString esvAntwortOrdner(); // im Datenordner des Programms, je Benutzer

// Darf die Antwort auf diesen Pfad (ohne „/api/v1“) mit diesem HTTP-Code abgelegt werden?
bool esvAntwortAufzeichenbar(const QString &pfad, int httpCode);

// Name der Datei: „2026-12-30_141502-123_startliste-veranstaltung-4711_200.json“, Ortszeit. Was nicht mit
// { oder [ beginnt, endet auf „.txt“.
QString esvAntwortDateiname(const QString &pfad, int httpCode, const QByteArray &inhalt, const QDateTime &zeit);

// Legt die Antwort ab und räumt dabei Abgelaufenes weg. false: nicht geschrieben.
bool schreibeEsvAntwort(const QString &ordner, const QString &pfad, int httpCode, const QByteArray &inhalt,
                        const QDateTime &zeit = QDateTime::currentDateTime());

// Löscht Antworten, die älter als sieben Tage sind; andere Dateien im Ordner bleiben. Rückgabe: Anzahl.
int loescheAbgelaufeneEsvAntworten(const QString &ordner, const QDateTime &jetzt = QDateTime::currentDateTime());

} // namespace tz
