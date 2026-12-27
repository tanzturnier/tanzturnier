// Wo sich Brücke und laufendes Programm treffen. Beide Seiten müssen ohne Absprache auf
// denselben Namen kommen: KI-Programme starten die Brücke mit fast leerer Umgebung
// (kein XDG_RUNTIME_DIR), deshalb hängt er nur am Heimordner.
#pragma once

#include <QString>

namespace tz::assistent {

// Ordner nur für dieses Benutzerkonto (Unix: 0700), wird angelegt. TANZTURNIER_ASSISTENT_ORT ersetzt ihn (Tests).
QString standardordner(); // der echte, auch wenn TANZTURNIER_ASSISTENT_ORT einen anderen nennt
QString ordner();
// Name für QLocalServer/QLocalSocket: unter Unix ein Pfad im Ordner, unter Windows eine Pipe.
QString sockelname();

// Vor einem Update: Alle Brücken dieses Benutzerkontos beenden sich binnen weniger Sekunden.
// Unter Windows ließe sich das Programm sonst nicht ersetzen, solange ein KI-Programm läuft.
void halteBrueckenAn();
bool brueckenAngehalten();  // gilt zehn Minuten
void gibBrueckenFrei();     // beim nächsten Programmstart

} // namespace tz::assistent
