// Meldungen als Vorlage plus Werte (docs/mehrsprachigkeit.md, Schritt 4).
//
//     satz("Noch %1 von %2 Zetteln offen.", offen, alle)
//
// Der Kern liefert und speichert weiter den fertigen deutschen Satz. Die
// Oberfläche erkennt ihn an seiner Vorlage wieder und setzt ihn auf Englisch
// zusammen (texte/kernsaetze.h). Dafür steht jede Vorlage dort in der Tabelle;
// tst_sprache liest die Quellen und meldet, was fehlt.
//
// Deshalb: die Vorlage immer als Zeichenkette direkt in den Aufruf schreiben,
// keine Logik am Wortlaut aufhängen und Sätze nicht aus Bruchstücken bauen.
#pragma once

#include <initializer_list>
#include <string>
#include <string_view>
#include <type_traits>

// Fester Text, der `const char *` bleiben muss (Namen von Zuständen); sonst wie satz().
#define SATZTEXT(text) text

namespace tz {

// %1, %2 … durch die Werte ersetzen; in den Werten wird nicht weiter ersetzt.
std::string satzAus(std::string_view vorlage, std::initializer_list<std::string> werte);

template <typename T>
std::string satzwert(const T &x)
{
    if constexpr (std::is_same_v<T, char>)
        return std::string(1, x);
    else if constexpr (std::is_arithmetic_v<T>)
        return std::to_string(x);
    else
        return std::string(x);
}

template <typename... Werte>
std::string satz(std::string_view vorlage, const Werte &...werte)
{
    return satzAus(vorlage, {satzwert(werte)...});
}

} // namespace tz
