// Der Eintrag „tanzturnier“ in der Einstellungsdatei der ChatGPT-App (`~/.codex/config.toml`,
// ADR-37). Die Datei ist oft von Hand gepflegt: Geändert werden nur die Zeichen der eigenen
// Tabelle, alles andere bleibt Byte für Byte. Arbeitet auf dem Inhalt, ohne Zugriff auf Dateien.
#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

namespace tz::assistent {

enum class Tomlstand {
    Fehlt,
    Vorhanden,
    Anders,    // da, aber anderer Programmort, andere Argumente oder abgeschaltet
    Unlesbar,  // kein gültiges TOML
    Fremdform, // gültig, aber in einer Schreibweise, die sich nicht sicher ergänzen lässt
};

Tomlstand tomlStand(const QByteArray &inhalt, const QString &programm);
// Setzt command, args und, falls abgeschaltet, enabled; weitere Angaben in der Tabelle bleiben.
// Leer = nicht sicher möglich.
std::optional<QByteArray> tomlEintragen(const QByteArray &inhalt, const QString &programm);
// Nimmt die Tabelle samt Untertabellen heraus. Kommentare nach ihrer letzten Angabe bleiben,
// weil sie meist zur nächsten Tabelle gehören.
std::optional<QByteArray> tomlAustragen(const QByteArray &inhalt);

} // namespace tz::assistent
