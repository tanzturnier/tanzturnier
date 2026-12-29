// Browserquelle: das Sendebild als HTML5-Seite mit Alphakanal für OBS und vMix
// (ADR-38). Senke des Bildgebers (videosignal.h) wie NDI und SDI: dieselben
// Bilder, derselbe Takt. Übertragen wird nur, was sich ändert.
#pragma once

#include "videosignal.h"

#include <QByteArray>

namespace tz {

// Seite auf kQuelleport, Bilder als WebSocket auf dem Port darüber.
inline constexpr quint16 kQuelleport = 8794;

// `netz`: auch von anderen Rechnern erreichbar, sonst nur von diesem. Der
// Schlüssel steht in der Adresse und erlaubt nur das Ansehen.
std::unique_ptr<Videosenke> browserSenke(const QString &schluessel, bool netz, quint16 port = kQuelleport);
// Adresse für die Browserquelle; im Netz die, unter der dieser Rechner dort heißt.
QString browserAdresse(const QString &schluessel, bool netz, quint16 port = kQuelleport);
// Eigene IPv4-Adresse im Netz, sonst 127.0.0.1.
QString eigeneNetzadresse();

// Unterschied zweier gleich großer Bilder (ARGB32_Premultiplied) als Nachricht für
// die Seite; `vorher` leer = ganzes Bild. Kopf 16 Byte: Kennung, Breite, Höhe,
// Zeit in ms. Danach Wörter aus Art (2 Bit) und Zahl der Bildpunkte (30 Bit), alles
// Little Endian: 0 = unverändert, 1 = eine Farbe (ein RGBA-Wort folgt),
// 2 = einzelne Bildpunkte (je ein RGBA-Wort). Leer, wenn nichts anders ist.
QByteArray kodiereBildwechsel(const QImage &vorher, const QImage &bild, double ms);
// Gegenstück für Prüfungen; false bei kaputter Nachricht.
bool dekodiereBildwechsel(const QByteArray &nachricht, QImage &bild, double *ms = nullptr);

} // namespace tz
