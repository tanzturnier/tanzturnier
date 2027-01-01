#pragma once
// Notfallweg eines Digis ohne Netz (docs/architektur/digi-kommunikation.md 6.6a): Es zeigt seine noch nicht
// übertragenen Bögen als Folge von QR-Codes („Film“). Das Ersatzgerät liest sie ab, öffnen kann sie nur der
// Turnierrechner. Gegenstück in den Apps: Film.kt und Film.swift, gemeinsame Testfälle: tests/digi-film.json.
//
// Aufbau: Fassung (1 Byte) | Kennung (8) | Nonce (12) | Inhalt, AES-256-GCM | Prüfmarke (16).
// Fassung und Kennung sind mitgeprüft. Schlüssel und Kennung entstehen aus der Sitzung des alten Geräts:
// Es hat sie schon, niemand muss vorher etwas einrichten. Der Inhalt ist JSON, mit zlib gepackt.
#include <QByteArray>
#include <QJsonObject>
#include <QString>

#include <optional>

namespace tz {

constexpr int kFilmFassung = 1, kFilmKennung = 8;
constexpr int kFilmHoechstens = 64 * 1024; // verschlüsselt; die größte Unterschrift braucht etwa 20 KB

// Woran der Turnierrechner die Sitzung erkennt, ohne dass sie im Film steht.
QByteArray filmKennung(const QString &sitzung);
// Die Kennung aus einem Film; leer, wenn er keiner ist oder eine andere Fassung hat.
QByteArray filmKennungAus(const QByteArray &film);
// Nichts bei falscher Sitzung oder verändertem Film.
std::optional<QJsonObject> oeffneFilm(const QByteArray &film, const QString &sitzung);

} // namespace tz
