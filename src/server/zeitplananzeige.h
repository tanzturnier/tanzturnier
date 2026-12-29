// Zeitplan für Webseiten im Saal: Displays (/zeitplan, öffentlich) und Tablet
// der Turnierleitung (/api/leitung/zeitplan, geschützt). Reine Funktionen über
// kern/programm.h; `jetzt` ISO 8601, Ortszeit.
#pragma once

#include "kern/modell.h"

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QUrlQuery>

namespace tz {

// MIME-Typ nach dem Inhalt: PNG, JPEG, GIF, WebP; sonst leer. SVG nicht, es
// könnte Skripte enthalten.
QByteArray bildtyp(const QByteArray &daten);

// „Dienstag, 29. Dezember“ aus einem ISO-Datum.
QString tagestext(const std::string &iso, bool englisch);

// Antwort von /api/zeitplan. Parameter: flaeche=<id> (leer = alle),
// sprache=en, uhr=0 und logo=0 blenden aus. Ungültiges fällt auf die Vorgabe zurück.
// Mit `version` (Prüfsumme ohne Serverzeit) und fertigen Texten in der Sprache.
QJsonObject zeitplanAnzeige(const Veranstaltung &v, const QUrlQuery &q, const QString &jetzt, const QByteArray &logo,
                            const QList<QByteArray> &sponsoren);

// Programm des Tages für das Tablet, je Block mit `startbar` und `ruecknehmbar`.
// `englisch` betrifft Rundennamen, Tag und Verspätung; den Rest übersetzt antwortsprache.h.
QJsonObject leitungZeitplan(const Veranstaltung &v, const QString &jetzt, bool meldenMoeglich,
                            bool englisch = false);
// Block der laufenden Runde bzw. der Siegerehrung: position, was, geplant,
// seit, startbar. Leer, wenn nicht (für heute) eingeplant.
QJsonObject leitungBlock(const Veranstaltung &v, const Turnier &t, const QString &jetzt);

} // namespace tz
