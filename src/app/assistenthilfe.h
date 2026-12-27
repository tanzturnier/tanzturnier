// Mitgelieferte Anwenderdokumentation für den KI-Assistenten (ADR-37, Stufe 2).
//
// Zur Wahl stehen nur die Abschnitte, die `kAbschnitte` nennt: Die Dateien in docs/ mischen
// Bedienung und Technik. Der Text ist fest eingebaut und enthält nichts aus der Veranstaltung.
#pragma once

#include <QJsonArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

struct Hilfeabschnitt {
    QString kennung; // „zeitplan#3“
    QString anleitung; // Überschrift der Datei
    QString titel;
    QString text;    // Markdown, ohne die Überschrift
};

const QList<Hilfeabschnitt> &hilfeabschnitte();
const Hilfeabschnitt *hilfeabschnitt(const QString &kennung);
// Höchstens sechs Treffer, der beste zuerst; leer, wenn kein Wort vorkommt.
QJsonArray sucheHilfe(const QString &worte);
// Überschriften, die in keiner Datei stehen; für den Test.
QStringList fehlendeHilfeabschnitte();

} // namespace tz
