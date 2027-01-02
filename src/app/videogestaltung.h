// Gestaltung der Videoausgabe: Hintergrund, Farben, Schrift, Logo und Vorlage, ohne Oberfläche.
#pragma once

#include <QColor>
#include <QImage>
#include <QString>

#include <memory>

namespace tz {

class Videoquelle;
struct Videovorlage;

enum class Videohintergrund { Schwarz, Keyfarbe, Bild, Durchsichtig };

struct Videogestaltung {
    Videohintergrund hintergrund = Videohintergrund::Keyfarbe;
    // Magenta statt Grün: Ein grüner Key stanzt das Grün aus Flaggen (Italien, Sachsen …).
    QColor keyfarbe = QColor(255, 0, 255);
    QString bildPfad;
    QColor balkenVon = QColor(18, 40, 86);
    QColor balkenBis = QColor(36, 84, 160);
    QColor akzent = QColor(232, 176, 32);
    QColor text = QColor(255, 255, 255);
    QString logoPfad;       // Logo auf weißer Platte in Köpfen, Tafeln und Bauchbinden; leer = keins
    // Aus der Vorlage (videovorlage.h): Schrift der Einblendungen (leer = Inter),
    // Farben für Platz 2 und 3, Logo aus der Vorlage (Bildkennung, geht logoPfad vor),
    // Farbe der Platte unter dem Logo (durchsichtig = keine Platte).
    QString schrift;
    QColor silber = QColor(200, 206, 214);
    QColor bronze = QColor(205, 137, 80);
    QString logoBild;
    QColor logoplatte = QColor(255, 255, 255);
    // Gewählte Vorlage; ihre Layouts kommen über mitVorlage() in die Szene, ihr Stil über mitStil().
    std::shared_ptr<const Videovorlage> vorlage;
    bool bewegung = true;   // Ein- und Ausblenden animiert
    bool uhrZusatz = false; // kleine Uhr oben rechts zu jeder Einblendung
    // Hintergrundvideo der Vorlage. Wer zeichnet, holt sich vor jedem Bild einmal `videobild`, damit alle
    // Streifen dasselbe zeigen. Ohne `videobild` steht das Bild der Vorlage.
    std::shared_ptr<const Videoquelle> video;
    QImage videobild;
};

} // namespace tz
