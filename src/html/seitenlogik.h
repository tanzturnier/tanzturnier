// Rechnen und Ordnen für die HTML-Seiten, ohne Ausgabe: testbar ohne Export
// (tests/tst_htmllogik.cpp). Nur für src/html.
#pragma once

#include <QString>

#include <vector>

namespace tz::htmlseiten {

// Rechenweg des Skatingsystems für einen Tanz (Regeln 5 bis 8), wie ihn die
// Wertungstabelle zeigt. Je Paar (Index wie in `wertungen`) und Spalte c − 1:
// Anzahl der Wertungsrichter, die es auf Platz c oder besser gesetzt haben, und
// die Summe dieser Plätze.
struct Skatingweg {
    std::vector<std::vector<int>> anzahl, summe;
    std::vector<int> bis;                     // letzte gezeigte Spalte: dort ist das Paar entschieden
    std::vector<std::vector<bool>> mitSumme;  // die Summe hat in dieser Spalte gezählt
};
// `wertungen[paar][wertungsrichter]`; `paare`: die Indizes, die auf der Fläche standen.
Skatingweg skatingweg(const std::vector<std::vector<int>> &wertungen, const std::vector<int> &paare, int wertungsrichter);

// Kleinste Summe unter den Weitergekommenen; −1, wenn keiner dabei ist.
int kleinsteSumme(const std::vector<int> &startnummern, const std::vector<int> &summen, const std::vector<int> &weiter);

// „VR“, „2. ZR“, „ER“; `name` wie rundenName, `ersteAuswahl`: erste Runde und kein Finale.
QString rundenkuerzel(const QString &name, bool ersteAuswahl, bool englisch);

// Ohne Groß-/Kleinschreibung und Akzente, „ß“ wie „ss“.
QString sortierschluessel(QString text);
// A bis Z, alles andere „#“.
QString anfangsbuchstabe(const QString &schluessel);

// „läuft – Vorrunde, geplant 15:00 Uhr“ statt die Runde zweimal zu nennen.
QString mitNaechsterRunde(const QString &zustand, const QString &naechste);

} // namespace tz::htmlseiten
