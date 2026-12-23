// Eigener QR-Code-Erzeuger (ISO/IEC 18004) für die Anmeldung der
// Wertungsrichter-Geräte: Byte-Modus, Fehlerkorrektur M, Versionen 1 bis 10
// (bis 213 Bytes, reicht für eine Adresse mit Token).
// Ohne Fremdcode; die Teilschritte sind einzeln aufrufbar, damit die Tests sie
// gegen Norm-Beispiele prüfen können.
#pragma once

#include <QByteArray>
#include <QString>

#include <cstdint>
#include <vector>

namespace tz::qr {

// Fertiger Code: quadratische Modulmatrix, true = dunkles Modul.
struct QrCode {
    int version = 0;  // 1..10, 0 = ungültig (Text zu lang)
    int maske = -1;   // 0..7
    int groesse = 0;  // 17 + 4·version
    std::vector<std::vector<bool>> module; // [zeile][spalte]

    bool gueltig() const { return version > 0; }
    bool dunkel(int zeile, int spalte) const { return module[zeile][spalte]; }
};

// Größte Version und Byte-Kapazität bei Fehlerkorrektur M.
constexpr int kMaxVersion = 10;
int byteKapazitaet(int version);

// Erzeugt den Code für `daten` (Bytes, z. B. UTF-8). Kleinste passende
// Version; `maske` -1 wählt die Maske mit der geringsten Strafpunktzahl,
// 0..7 erzwingt eine (für reproduzierbare Tests).
QrCode erzeuge(const QByteArray &daten, int maske = -1);

// Ausgabe als SVG (skalierbar, mit 4 Modulen Ruhezone) bzw. als PNG
// (Graustufen, `modulPixel` Pixel je Modul, ebenfalls mit Ruhezone).
QString alsSvg(const QrCode &code, const QString &titel = {});
QByteArray alsPng(const QrCode &code, int modulPixel = 8);

// --- Teilschritte (für Tests) ------------------------------------------------

// Reed-Solomon-Prüfwerte über GF(256) mit Polynom 0x11D.
std::vector<std::uint8_t> reedSolomon(const std::vector<std::uint8_t> &daten, int pruefzahl);

// 15 Formatbits (Stufe M, Maske), BCH(15,5) und XOR 101010000010010,
// höchstwertiges Bit zuerst.
int formatBits(int maske);

// 18 Versionsbits (ab Version 7), BCH(18,6).
int versionsBits(int version);

// Datencodewörter (mit Modus, Länge, Endmarke und Füllbytes) vor der
// Fehlerkorrektur, für die gegebene Version.
std::vector<std::uint8_t> datenCodewoerter(const QByteArray &daten, int version);

// Blockaufbau bei Stufe M: Prüfwörter je Block und Datenwörter je Block.
struct Blockaufbau {
    int pruefwoerterJeBlock = 0;
    int bloeckeGruppe1 = 0;
    int datenGruppe1 = 0;
    int bloeckeGruppe2 = 0;
    int datenGruppe2 = 0;
    int datenGesamt() const { return bloeckeGruppe1 * datenGruppe1 + bloeckeGruppe2 * datenGruppe2; }
    int bloecke() const { return bloeckeGruppe1 + bloeckeGruppe2; }
};
Blockaufbau blockaufbau(int version);

// Zahl der Module, die nach Funktionsmustern und Format-/Versionsfeldern für
// Codewörter frei bleiben (aus dem Aufbau der Matrix gezählt).
int freieModule(int version);

} // namespace tz::qr
