// Liest die JSON-Antworten der ESV in die Strukturen aus esvtypen.h.
//
// Nachsichtig: Die Doku nennt nicht für jedes Feld einen Namen, und Doku und
// Schema widersprechen sich an einigen Stellen (bemerkung/bemerkungen,
// flaechenID/flaechenId, meldungen/startmeldungen, nachame/nachname). Gelesen
// wird jede dieser Schreibweisen. Zahlen dürfen als Zahl oder Text kommen,
// Längen mit Komma. Fehlendes bleibt leer. Hart geprüft wird nur die Form
// (Liste oder Objekt): Passt sie nicht, ist die Antwort nicht von der ESV und
// `ok` wird false.
#pragma once

#include "esvtypen.h"

#include <QByteArray>
#include <QJsonValue>

namespace tz {

EsvAntwort liesEsvAntwort(const QByteArray &json);

QList<EsvVeranstaltungKurz> liesEsvVeranstaltungen(const QByteArray &json, bool *ok = nullptr);
EsvVeranstaltung liesEsvVeranstaltung(const QByteArray &json, bool *ok = nullptr);
EsvStartliste liesEsvStartliste(const QByteArray &json, bool *ok = nullptr);
EsvStartaufstellung liesEsvStartaufstellung(const QByteArray &json, bool *ok = nullptr);
QList<EsvRangliste> liesEsvRanglisten(const QByteArray &json, bool *ok = nullptr);
EsvLizenztraeger liesEsvFunktionaer(const QByteArray &json, bool *ok = nullptr);
QList<EsvLizenztraeger> liesEsvFunktionaere(const QByteArray &json, bool *ok = nullptr);
QList<EsvAufstiegstabellen> liesEsvAufstiegstabellen(const QByteArray &json, bool *ok = nullptr);

// Bausteine, auch für Tests.
int esvZahl(const QJsonValue &w, int ohne = 0); // Zahl oder Text; `ohne` bei null oder Unlesbarem
double esvKommazahl(const QJsonValue &w);        // „10,5“ und 10.5
QDate esvDatum(const QJsonValue &w);             // mit oder ohne Uhrzeit

} // namespace tz
