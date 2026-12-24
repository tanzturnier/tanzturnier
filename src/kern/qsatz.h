// Meldungen aus den Qt-Bibliotheken unterhalb der Oberfläche (daten, esv, netz,
// upload): bleiben deutsch und werden wie satz() erst zur Anzeige übersetzt.
//
//     QSATZ("Ordner „%1“ lässt sich nicht anlegen.").arg(ordner)
#pragma once

#include <QString>

#define QSATZ(vorlage) QStringLiteral(vorlage)
