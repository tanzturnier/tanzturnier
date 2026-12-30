// Aufzeichnung der Antworten von ESV und WDSF zur Fehlersuche: je Antwort eine
// Datei mit ihrem Wortlaut. Nur auf Wunsch; eingeschaltet wird sie je
// Schnittstelle im Dialog „Zugangsdaten DTV/WDSF“. Was nicht abgelegt werden
// darf, steht bei der Schnittstelle: esv/esvaufzeichnung.h, wdsf/wdsfaufzeichnung.h.
//
// Die Dateien sind lesbar und enthalten Personendaten. Deshalb werden sie nach
// sieben Tagen gelöscht.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

namespace tz {

inline constexpr int kAntwortTage = 7;

// „<Datenordner des Programms>/<schnittstelle>/antworten“, je Benutzer.
QString antwortOrdner(const QString &schnittstelle);

// Name der Datei: „2026-12-30_141502-123_startliste-veranstaltung-4711_200.json“, Ortszeit. Alles außer
// Buchstaben und Ziffern in `was` wird zu „-“. Was nicht mit { oder [ beginnt, endet auf „.txt“.
QString antwortDateiname(const QString &was, int httpCode, const QByteArray &inhalt, const QDateTime &zeit);

// Legt die Antwort ab, nie über eine vorhandene, und räumt dabei Abgelaufenes weg (je Ordner höchstens
// einmal in der Stunde: Eine Lizenzprüfung bringt Hunderte Antworten). false: nicht geschrieben.
bool schreibeAntwort(const QString &ordner, const QString &was, int httpCode, const QByteArray &inhalt,
                     const QDateTime &zeit = QDateTime::currentDateTime());

// Löscht Antworten, die älter als sieben Tage sind; andere Dateien im Ordner bleiben. Rückgabe: Anzahl.
int loescheAbgelaufeneAntworten(const QString &ordner, const QDateTime &jetzt = QDateTime::currentDateTime());

// Ersetzt `geheim` durch „***“, auch wenn es für JSON („\u002B“, „\/“) oder als Teil einer Adresse („%2B“) umschrieben ist.
void verdeckeGeheimnis(QByteArray &inhalt, const QString &geheim);

} // namespace tz
