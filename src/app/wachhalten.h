// Hält Rechner und Bildschirme wach, solange ein Objekt davon besteht (laufende Videoausgabe).
#pragma once

#include <memory>

namespace tz {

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

} // namespace tz
