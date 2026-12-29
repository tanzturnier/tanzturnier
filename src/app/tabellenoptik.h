// Tabellen nach Art des Systems: ohne Gitter und Kasten, Kopfzeile linksbündig,
// Trennung über Zeilenfarben, Spalten nie schmaler als ihr Inhalt
// (spaltenbreiten.h). Ausgenommen sind die Erfassungstabellen für
// Wertungen: Dort muss jede Zelle klar begrenzt sein.
#pragma once

namespace tz {

// Einmal nach dem Anlegen der QApplication; wirkt auf alle später gezeigten Tabellen.
void richteTabellenoptikEin();

} // namespace tz
