// Verschlüsselung der Berichte (docs/diagnose.md): Jeder Rechner kann einen Bericht
// verschließen, öffnen kann ihn nur, wer den privaten Schlüssel hat. Damit dürfen
// Berichte über fremde Server, fremde Rechner im Hallennetz und USB-Sticks gehen.
//
// Aufbau: „TZBERICHT1\n“, eine Zeile JSON im Klartext (Nummer, Version, Art …, nichts
// aus dem Turnier), öffentlicher Einmalschlüssel (32 Byte), AES-256-GCM, Marke (16).
// Schlüssel: X25519 mit Einmalschlüssel, HKDF-SHA-256. Die JSON-Zeile ist mitgeschützt.
#pragma once

#include <QByteArray>
#include <QJsonObject>

#include <optional>

namespace tz {

struct Schluesselpaar {
    QByteArray oeffentlich, privat; // je 32 Byte
};
Schluesselpaar neuesSchluesselpaar();
QByteArray oeffentlicherSchluessel(const QByteArray &privat);

QByteArray versiegele(const QJsonObject &kopf, const QByteArray &inhalt, const QByteArray &oeffentlich);

struct Geoeffnet {
    QJsonObject kopf;
    QByteArray inhalt;
};
std::optional<Geoeffnet> entsiegele(const QByteArray &datei, const QByteArray &privat);
// Nur der Klartextkopf; leer, wenn es kein Bericht ist.
QJsonObject siegelkopf(const QByteArray &datei);

} // namespace tz
