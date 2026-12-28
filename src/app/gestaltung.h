#pragma once

// Schriftstufen und Abstände der Desktop-Oberfläche (docs/design-system.md, Typografie und Abstände).
// Nicht für Druck, HTML-Export, Webseiten und Videoeinblendungen.

#include <QApplication>
#include <QFont>
#include <QString>


namespace tz {

// Vier Stufen, alle relativ zur Systemschrift. Hervorgehoben wird innerhalb einer Stufe mit Fettdruck,
// nicht mit einer Zwischengröße. Ausnahme: Codes zum Abtippen (Kopplung) sind größer.
enum class Schriftstufe {
    Klein, // Zusatz, Statusleiste
    Text,  // Systemschrift
    Titel, // Seite, Turnier, Zettel
    Zahl,  // die eine Zahl, auf die es im Schritt ankommt
};

constexpr double schriftfaktor(Schriftstufe s)
{
    switch (s) {
    case Schriftstufe::Klein: return 0.87;
    case Schriftstufe::Text: break;
    case Schriftstufe::Titel: return 1.3;
    case Schriftstufe::Zahl: return 2.0;
    }
    return 1.0;
}

inline double schriftgroesse(Schriftstufe s)
{
    const double basis = QApplication::font().pointSizeF();
    return (basis > 0 ? basis : 13.0) * schriftfaktor(s);
}

// Für Stylesheets und HTML: „16.9pt“.
inline QString schriftmass(Schriftstufe s) { return QString::number(schriftgroesse(s), 'f', 1) + QStringLiteral("pt"); }

inline QFont schrift(QFont f, Schriftstufe s, bool fett = false)
{
    f.setPointSizeF(schriftgroesse(s));
    f.setBold(fett);
    return f;
}

// Abstände im 4er-Raster, in Pixeln. Was hier nicht steht, überlässt das Layout dem Systemstil.
namespace abstand {
constexpr int kEng = 4;     // zusammengehörende Zeilen
constexpr int kKlein = 8;   // Teile einer Gruppe
constexpr int kMittel = 12; // Karten, Felder nebeneinander
constexpr int kGruppe = 16; // zwischen Gruppen, Fensterrand
constexpr int kWeit = 24;   // Einrückung, freistehende Meldungen
} // namespace abstand

} // namespace tz
