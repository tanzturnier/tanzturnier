// Örtlicher Bestand aus der ESV: die Gesamtliste der Lizenzträger und, wenn ein
// Turnier Nachmeldungen erlaubt, die Starterliste seiner Wettbewerbsart
// (docs/anforderungen-dtv.md 1.4, 1.4.1, 5.1; additiv 2026-12-26). Die
// Starterliste dient nur der Nachmeldung (Ablauf und Check-in).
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

    // `gefragt`: Jahr der Anfrage, wenn die ESV nur für ein anderes (`lizenzjahr`) geantwortet hat.
    void setzeLizenztraeger(const QList<EsvLizenztraeger> &liste, int lizenzjahr, int gefragt = 0);
    // Zur vollständigen DE-Nummer; nullptr = nicht enthalten.
    const EsvLizenztraeger *lizenztraeger(const QString &deNummer) const;
    bool hatLizenztraeger() const { return !m_lizenztraeger.isEmpty(); }
    int lizenzjahr() const { return m_jahr; } // gilt für dieses Jahr, auch wenn nach einem anderen gefragt war
    // Bringt ein neuer Abruf für `jahr` nichts anderes? Auch dann, wenn die ESV für `jahr` nur mit dem laufenden
    // geantwortet hat und das laufende noch dasselbe ist. Ob die Lizenzen für `jahr` gelten, sagt nur `lizenzjahr`.
    bool beantwortet(int jahr, int laufendes = QDate::currentDate().year()) const;

    void setzeNachmelder(const QString &wettbewerbsart, const QList<EsvStarter> &liste) { m_nachmelder.insert(wettbewerbsart, liste); }
    bool hatNachmelder() const { return !m_nachmelder.isEmpty(); }
    bool hatNachmelder(const QString &wettbewerbsart) const { return !m_nachmelder.value(wettbewerbsart).isEmpty(); }
    // Zur vollständigen DE-Nummer einer Person oder zur Starter-ID der ESV; mehrere, wenn jemand mehrfach geführt wird.
    QList<EsvStarter> nachmelder(const QString &wettbewerbsart, const QString &nummer) const;

    // Ältester Abruf im Bestand; danach richtet sich das Löschen.
    QDateTime geladen;
    // Abruf der Lizenzträger, wenn sie später als die Starterlisten neu geholt wurden; ungültig = `geladen`.
    QDateTime lizenzenGeladen;
    QDate lizenzstand() const { return (lizenzenGeladen.isValid() ? lizenzenGeladen : geladen).toLocalTime().date(); }

private:
    friend QByteArray verpacke(const EsvBestand &b);
    friend bool entpacke(const QByteArray &daten, EsvBestand &b);
    QHash<QString, EsvLizenztraeger> m_lizenztraeger; // Schlüssel: DE-Nummer
    QHash<QString, QList<EsvStarter>> m_nachmelder; // Wettbewerbsart (Schlüssel der ESV) → Starter ohne Meldungen
    int m_jahr = 0, m_gefragt = 0;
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
