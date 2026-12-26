#pragma once
// Verschlüsselte Ablage der WDSF-Prüfsummen (WDSF 7.23): je Wertungsrichter ein
// Block, AES-256-GCM, Schlüssel mit PBKDF2-HMAC-SHA-256 aus seiner PIN.
//
// Grenze: Der Turnierrechner vergibt die PINs und kennt die Wertungen, aus denen
// die Prüfsummen entstehen. Der Schutz gilt gegen andere Wertungsrichter und gegen
// unbemerktes Ändern des Blocks, nicht gegen den, der den Rechner bedient.
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>

#include <optional>

namespace tz {

struct Summenschluessel {
    QByteArray salz, schluessel;
    QString pin; // für die er gilt
};

// Neuer Schlüssel; ohne `salz` mit einem neuen zufälligen.
Summenschluessel summenschluessel(const QString &pin, const QByteArray &salz = {});

// {"wr", "salz", "daten"}; leer, wenn sich nicht verschlüsseln ließ.
QJsonObject verschluessleSummen(const Summenschluessel &s, int wertungsrichterId, const QJsonArray &summen);
// Nichts bei falscher PIN oder verändertem Block.
std::optional<QJsonArray> entschluessleSummen(const Summenschluessel &s, const QJsonObject &block);
QByteArray salzVon(const QJsonObject &block);

} // namespace tz
