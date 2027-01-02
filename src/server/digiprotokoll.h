// Protokoll der digitalen Wertung: nur anhängend, zeilenweise JSON in einer
// Begleitdatei neben der Veranstaltungsdatei (`<name>.digiprotokoll`).
//
// Jede Zeile ist ein kompaktes JSON-Objekt mit
//   nr     laufende Nummer ab 1
//   zeit   ISO-8601 mit Millisekunden und Zeitzone, ms: dasselbe als Zahl
//   art    Ereignis ("anmeldung", "entwurf", "absendung", "entsperrt", …)
//   text   lesbare Zusammenfassung für Anzeige und Druck
//   vorher SHA-256 (hex) über die Rohbytes der Vorzeile, leer in Zeile 1
// und den Daten des Ereignisses. Wird eine Zeile nachträglich geändert,
// gelöscht oder eingefügt, passt `vorher` der Folgezeile nicht mehr. Das Ende
// (letzte Nummer, Hash der letzten Zeile) wird zusätzlich im Digi-Zustand
// (`<name>.digi`) verankert, damit auch ein abgeschnittenes oder geändertes
// Ende auffällt.
//
// Nur Qt Core, keine Widgets.
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace tz {

struct DigiProtokollPruefung {
    bool ok = true;
    int eintraege = 0;     // gelesene Zeilen
    int fehlerZeile = 0;   // erste fehlerhafte Zeile (ab 1), 0 = keine
    QString text;          // Ergebnis in Worten
};

// SHA-256 (hex, klein) über die Rohbytes einer Zeile ohne Zeilenende.
QString digiZeilenHash(const QByteArray &zeile);

// Prüft die Kette einer vollständigen Protokolldatei. `ankerNr`/`ankerHash`
// (aus dem Digi-Zustand) prüfen zusätzlich das Ende; ankerNr < 0: ohne Anker.
DigiProtokollPruefung pruefeDigiProtokoll(const QByteArray &inhalt, qint64 ankerNr = -1,
                                          const QString &ankerHash = {});

class DigiProtokoll {
public:
    // Datei setzen. Gibt es sie, wird sie gelesen (eine beim Absturz
    // abgerissene letzte Zeile wird abgetrennt und als eigenes Ereignis
    // vermerkt); Einträge, die vorher nur im Speicher lagen, werden danach
    // neu verkettet angehängt. Gibt es sie nicht, wird der Speicherstand
    // hineingeschrieben. Leerer Pfad: nur im Speicher.
    bool setzeDatei(const QString &pfad, qint64 jetztMs);
    QString pfad() const { return m_pfad; }
    void leere();

    // Hängt ein Ereignis an (Speicher und, falls gesetzt, Datei) und liefert
    // die geschriebene Zeile als Objekt.
    QJsonObject haengeAn(const QString &art, const QString &text, QJsonObject daten, qint64 ms);

    // Trägt nach, was sich nicht schreiben ließ (Platte voll). false: Es fehlt weiter etwas in der Datei.
    bool schreibeOffene();

    const QList<QJsonObject> &eintraege() const { return m_eintraege; }
    qint64 letzteNr() const { return m_nr; }
    QString letzterHash() const { return m_hash; }
    // Letzter Schreib- oder Lesefehler (leer: keiner).
    QString fehler() const { return m_fehler; }

    // Prüft die Datei (oder ohne Datei den Speicherstand) samt Anker.
    DigiProtokollPruefung pruefe(qint64 ankerNr = -1, const QString &ankerHash = {}) const;

private:
    QByteArray baueZeile(const QString &art, const QString &text, QJsonObject daten, qint64 ms) const;
    void merke(const QByteArray &zeile);
    bool schreibe(const QByteArray &zeilen, bool neu);
    QByteArray m_offen; // noch nicht in der Datei (Platte voll)

    QString m_pfad;
    QList<QByteArray> m_zeilen;
    QList<QJsonObject> m_eintraege;
    qint64 m_nr = 0;
    QString m_hash;
    QString m_fehler;
};

} // namespace tz
