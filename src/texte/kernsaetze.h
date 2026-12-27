// Meldungen des Kerns auf Englisch (docs/mehrsprachigkeit.md, Schritt 4), für
// Oberfläche, Server und Druck. Hängt nicht an der Sprache der Oberfläche: wer
// aufruft, will Englisch. Die Übersetzung (":/i18n/tanzturnier_en.qm") steckt in
// dieser Bibliothek; fehlt sie, bleiben die Sätze deutsch.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

// Erkennt einen fertigen deutschen Satz an seiner Vorlage (kern/satz.h) und
// setzt ihn mit der übersetzten Vorlage neu zusammen; die Werte darin (Runden,
// Tänze, Teilsätze) werden ebenso übersetzt. Unbekanntes bleibt, wie es ist.
// In der Oberfläche kernText aufrufen (app/anzeigenamen.h).
QString uebersetzeKernsatz(const QString &deutsch);

// Alle Vorlagen, für den Test auf Vollständigkeit.
QStringList kernvorlagen();

// Zerlegt einen deutschen Satz in Vorlage und Werte, für alle Vorlagen, die passen, die genaueste
// zuerst. Für Stellen, die Werte nur einzeln weitergeben dürfen (app/assistentdiagnose.*).
struct Kernzerlegung {
    QString vorlage;           // wie in kernvorlagen()
    QStringList fest;          // feste Stücke; zwischen fest[i] und fest[i + 1] steht der Wert nummern[i]
    QList<int> nummern;        // 90 und 91: Text vor und hinter einem Bruchstück
    QStringList werte;         // gleiche Reihenfolge wie nummern
};
QList<Kernzerlegung> zerlegeKernsatz(const QString &deutsch);

} // namespace tz
