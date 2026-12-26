// Örtlicher Bestand aus der ESV: die Gesamtliste der Lizenzträger
// (docs/anforderungen-dtv.md 1.4, 1.4.1; additiv 2026-12-26).
//
// Für den Nutzer nicht einsehbar: Die Datei ist verschlüsselt und gegen
// Änderung gesichert (HMAC-SHA-256 im Zählerbetrieb, dazu eine Prüfsumme mit
// eigenem Schlüssel); der Schlüssel liegt im Geheimspeicher, nie hier. Gesucht
// wird ausschließlich mit der vollständigen DE-Nummer. Es gibt bewusst keine
// Suche nach Namen, keine Liste und keinen Export.
//
// Nach sieben Tagen wird der Bestand gelöscht (Vorgabe der ESV). Der Tag des
// Abrufs steht deshalb lesbar im Kopf: Löschen geht auch ohne Schlüssel.
#pragma once

#include "esvtypen.h"

#include <QDateTime>
#include <QHash>

namespace tz {

class EsvBestand {
public:
    static constexpr int kTage = 7;

    void setzeLizenztraeger(const QList<EsvLizenztraeger> &liste, int lizenzjahr);
    // Zur vollständigen DE-Nummer; nullptr = nicht enthalten.
    const EsvLizenztraeger *lizenztraeger(const QString &deNummer) const;
    bool hatLizenztraeger() const { return !m_lizenztraeger.isEmpty(); }
    int lizenzjahr() const { return m_jahr; }

    QDateTime geladen;

private:
    friend QByteArray verpacke(const EsvBestand &b);
    friend bool entpacke(const QByteArray &daten, EsvBestand &b);
    QHash<QString, EsvLizenztraeger> m_lizenztraeger; // Schlüssel: DE-Nummer
    int m_jahr = 0;
};

QString esvBestandDatei();                      // im Datenordner des Programms
void setzeEsvBestandDatei(const QString &pfad); // Selbsttest; leer = wieder die übliche

// `schluessel`: 32 zufällige Bytes.
bool speichereEsvBestand(const EsvBestand &b, const QByteArray &schluessel, const QString &datei);
// false: keiner da, abgelaufen (dann gelöscht), verändert oder mit anderem Schlüssel geschrieben.
bool ladeEsvBestand(EsvBestand &b, const QByteArray &schluessel, const QString &datei, const QDateTime &jetzt = QDateTime::currentDateTimeUtc());
// Löscht die Datei, wenn sie älter als sieben Tage oder kein Bestand ist. true: gelöscht.
bool loescheAbgelaufenenEsvBestand(const QString &datei, const QDateTime &jetzt = QDateTime::currentDateTimeUtc());

} // namespace tz
