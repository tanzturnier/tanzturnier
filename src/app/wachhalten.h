#pragma once

#include <memory>

namespace tz {

// Hält Rechner und Bildschirme wach, solange ein Objekt davon besteht (laufende Videoausgabe).
class Wachhalter {
public:
    Wachhalter();
    ~Wachhalter();
    Wachhalter(const Wachhalter &) = delete;
    Wachhalter &operator=(const Wachhalter &) = delete;

private:
    struct Teil;
    std::unique_ptr<Teil> m;
};

// macOS drosselt Programme im Hintergrund (App Nap): Zeitgeber kommen dann Sekunden zu spät,
// Digis und Arbeitsplätze hielten den Rechner für tot. Gilt bis zum Programmende; der Rechner
// darf weiter in den Ruhezustand gehen. Auf anderen Systemen ohne Wirkung.
void verhindereDrosselung();

} // namespace tz
