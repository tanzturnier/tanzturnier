// Layouts für Urkunden und Startnummern (Designer, additiv 2026-12-20).
//
// Ein Layout ist ein Blatt mit frei gesetzten Objekten: Text mit
// Platzhaltern ({platz}, {name1} …), Bild (Logo), Linie, Rahmen. Lage und
// Größe in mm ab der linken oberen Blattecke. Die Reihenfolge in `objekte`
// ist die Ebene: zuerst gezeichnet = ganz hinten.
//
// Layouts gehören zur Veranstaltung (wandern mit der Datei, auch im
// Mehrplatzbetrieb). Bilder liegen eingebettet (Base64) einmal je Inhalt in
// `Veranstaltung::layoutBilder` und werden über ihre Kennung (Prüfsumme)
// angesprochen, damit kopierte Layouts das Bild nicht verdoppeln.
//
// Ohne gewähltes Layout druckt das Programm Urkunden in der festen Ausgabe
// (Urkundeneinstellung) und Startnummern nach der Standardvorlage. Rein fachlich, ohne Qt (ADR-03).
#pragma once

#include <string>
#include <vector>

namespace tz {

enum class LayoutArt { Urkunde, Startnummer };
enum class LayoutObjektArt { Text, Bild, Linie, Rahmen };
enum class Seitenformat { A4, A5, Eigen };

// Ausrichtung als Bits wie Qt::Alignment (der Kern kennt Qt nicht).
namespace layoutausrichtung {
constexpr int links = 0x0001, rechts = 0x0002, mitte = 0x0004;
constexpr int oben = 0x0020, unten = 0x0040, vmitte = 0x0080;
constexpr int waagrecht = links | rechts | mitte;
constexpr int senkrecht = oben | unten | vmitte;
} // namespace layoutausrichtung

struct LayoutObjekt {
    LayoutObjektArt art = LayoutObjektArt::Text;
    double x = 0, y = 0, b = 60, h = 10; // mm; Linie: Strecke von (x, y) nach (x + b, y + h)
    std::string text;                    // Text mit Platzhaltern; Zeilenumbruch erlaubt
    // Fester Text des Standardlayouts („Urkunde“): folgt der Drucksprache.
    // Vom Nutzer geschriebener Text bleibt, wie er ist (false); der Designer
    // löscht die Marke, sobald der Text geändert wird.
    bool uebersetzbar = false;
    std::string schrift = "Helvetica";
    double punkt = 12;                   // Schriftgröße; 0 = so groß, wie das Feld erlaubt
    bool fett = false;
    bool kursiv = false;
    int ausrichtung = layoutausrichtung::mitte | layoutausrichtung::vmitte;
    std::string farbe = "#000000";       // Text, Linie, Rahmen
    double strichMm = 0;                 // Linie/Rahmen; 0 = Vorgabe (Linie 0,25, Rahmen 0,4)
    std::string bild;                    // Bild: Kennung in Veranstaltung::layoutBilder
};

struct Layout {
    std::string kennung;                 // eindeutig in der Veranstaltung
    std::string name;                    // Profilname, frei
    LayoutArt art = LayoutArt::Urkunde;
    Seitenformat format = Seitenformat::A4;
    bool quer = false;                   // A4/A5
    double breiteMm = 210, hoeheMm = 297; // nur bei Seitenformat::Eigen
    std::vector<LayoutObjekt> objekte;   // Reihenfolge = Ebene (hinten → vorn)
    std::string hintergrund;             // Bild über das ganze Blatt (Kennung), leer = keins
    // false: Hintergrund nur im Designer (eingescannter Vordruck als
    // Lagehilfe), true: wird mitgedruckt (weißes Papier).
    bool hintergrundDrucken = false;
};

struct LayoutBild {
    std::string kennung;                 // SHA-256 (hex) der Bilddaten
    std::string typ;                     // "png" oder "jpg"
    std::string daten;                   // Base64
};

// Startnummern ohne Designer-Layout: feste Vorlagen (Maße in druck/urkunden.cpp)
// und die formatfüllende feste Ausgabe. Die Werte stehen wie eine
// Layout-Kennung in Veranstaltung::startnummernLayout; leer = kNummerStandard.
constexpr const char *kNummerStandard = "vorlage:standard";       // A5 quer, bis vier Ziffern
constexpr const char *kNummerWdsf = "vorlage:wdsf";               // WDSF „large“, A5 quer
constexpr const char *kNummerWdsfKinder = "vorlage:wdsf-kinder";  // WDSF „small“, 17 × 13 cm
// Dieselben Karten mit Werbefläche darüber (WDSF: 21 × 18 bzw. 17 × 15 cm).
constexpr const char *kNummerWdsfWerbung = "vorlage:wdsf-werbung";
constexpr const char *kNummerWdsfKinderWerbung = "vorlage:wdsf-kinder-werbung";
constexpr const char *kNummerFest = "-";                          // wie kFesteAusgabe (druck.h)
bool istStartnummernVorlage(const std::string &kennung);
bool istWdsfVorlage(const std::string &kennung);
bool hatWerbeflaeche(const std::string &kennung);

// Blattgröße in mm (ausgerichtet: bei quer Breite > Höhe).
void layoutSeitenmass(const Layout &l, double &breite, double &hoehe);
// Layout mit der Kennung oder nullptr.
const Layout *findeLayout(const std::vector<Layout> &layouts, const std::string &kennung);
// Lässt sich die gespeicherte Startnummernwahl drucken (Vorlage, feste Ausgabe
// oder vorhandenes Startnummern-Layout)?
bool gueltigeStartnummernWahl(const std::vector<Layout> &layouts, const std::string &kennung);
const LayoutBild *findeLayoutBild(const std::vector<LayoutBild> &bilder, const std::string &kennung);
// Nur die Bilder, auf die eines der Layouts verweist (beim Speichern), dazu das
// Werbebild der Startnummern (Veranstaltung::startnummernWerbebild).
std::vector<LayoutBild> benutzteLayoutBilder(const std::vector<Layout> &layouts, const std::vector<LayoutBild> &bilder,
                                             const std::string &werbebild = {});

} // namespace tz
