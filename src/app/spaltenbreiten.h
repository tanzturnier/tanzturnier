// Spaltenbreiten der Tabellen: Keine Spalte wird schmaler als ihr Inhalt. Reicht der
// Platz nicht, rollt die Tabelle waagerecht, statt Namen auf „Ha…“ zu kürzen.
#pragma once

class QTableView;

namespace tz {

// Übernimmt die Spalten mit QHeaderView::Stretch und die gestreckte letzte Spalte; Qt gibt
// ihnen nur den Rest, notfalls nichts. Sie teilen sich den Platz weiter, behalten aber
// mindestens die Breite von Kopf und Inhalt (sehr lange Texte: 40 Zeichen) und lassen
// sich ziehen; ein Doppelklick auf die Trennlinie zeigt die Spalte ganz. Spätere Aufrufe
// von setSectionResizeMode gelten weiter. Ein zweiter Aufruf ändert nichts.
//
// Unberührt bleiben Tabellen mit Qt::ScrollBarAlwaysOff und solche mit der Eigenschaft
// kRestKuerzen (true): Dort wird die gestreckte Spalte mit Absicht gekürzt.
void haltSpaltenLesbar(QTableView *t);

inline constexpr char kRestKuerzen[] = "tzRestKuerzen";

} // namespace tz
