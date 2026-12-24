// Lizenzschlüssel: Aufbau und Prüfung ohne Internet (docs/lizenzschluessel.md).
//
//   K7Q2M-9XH4T-…   25 Zeichen Crockford-Base32 in Fünfergruppen, 125 Bit:
//   Fassung (2) | Angaben (40, überdeckt) | Prüfwert (78) | Tippfehler (5)
//   Angaben: Module (10) | Beginn in Tagen ab 2026-01-01 (15) | Laufzeit in Tagen, 0 = unbefristet (15)
//
// Der Name des Inhabers steht nicht im Schlüssel, er wird mit eingetragen und
// geht in den Prüfwert ein (HMAC-SHA-256 mit dem beim Bau eingebauten
// Geheimnis). Wer das Geheimnis aus einem Paket ausliest, kann Schlüssel
// erzeugen; das ist der Preis für die Kürze (ADR-28).
#pragma once

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

// Freischaltbare Teile. Ein neues Modul: hier und in lizenzmodule() mit einem
// freien Bit (0–9) ergänzen. Bits bleiben fest, sonst ändern alte Schlüssel ihre Bedeutung.
enum class Lizenzmodul { Dtv, Wdsf };

struct Lizenzmodulinfo {
    Lizenzmodul modul;
    int bit;
    QString kennung;
    QString name;
};
const QList<Lizenzmodulinfo> &lizenzmodule();

struct Lizenz {
    QString inhaber;    // wie eingetragen
    QStringList module; // Kennungen in Bitfolge; unbekannte als „modul-<bit>“
    QDate ab;           // erster Tag
    QDate bis;          // letzter Tag; ungültig = unbefristet

    bool enthaelt(Lizenzmodul m) const;
    bool operator==(const Lizenz &) const = default;
};

enum class Lizenzbefund {
    Gueltig,
    Fehlt,         // kein Schlüssel eingetragen
    NameFehlt,
    KeinGeheimnis, // Bau ohne Geheimnis
    Unlesbar,      // falsche Länge oder Zeichen
    Tippfehler,    // Prüfzeichen stimmt nicht
    PasstNicht,    // Name und Schlüssel gehören nicht zusammen (oder Schlüssel nicht echt)
    NeueresFormat, // Programm zu alt
    NochNicht,     // Beginn liegt in der Zukunft
    Abgelaufen,
};

struct Lizenzpruefung {
    Lizenzbefund befund = Lizenzbefund::Fehlt;
    Lizenz lizenz; // nur bei echtem Schlüssel gefüllt (Gueltig, NochNicht, Abgelaufen)

    bool echt() const
    {
        return befund == Lizenzbefund::Gueltig || befund == Lizenzbefund::NochNicht || befund == Lizenzbefund::Abgelaufen;
    }
    // Freigeschaltet an dem Tag, für den geprüft wurde?
    bool erlaubt(Lizenzmodul m) const { return befund == Lizenzbefund::Gueltig && lizenz.enthaelt(m); }
};

constexpr int kLizenzGeheimnisBytes = 32;
const QDate &lizenzBeginnFruehestens(); // 2026-01-01; Grenze nach oben: 2115

// Groß-/Kleinschreibung, Leerzeichen und Satzzeichen zählen nicht:
// „TSC Musterstadt e. V.“ = „tsc musterstadt e.v.“
QString vergleichsname(const QString &name);

// Leer bei unzulässigen Angaben (kein Inhaber, kein oder unbekanntes Modul,
// Ende vor Beginn, Beginn außerhalb 2026–2115, Laufzeit über 89 Jahre).
// `fassung` ≠ 1 nur für Tests.
QString lizenzschluessel(const Lizenz &l, const QByteArray &geheimnis, int fassung = 1);

// `schluessel`: Kleinbuchstaben, ohne Striche, O statt 0 und I/L statt 1 gehen auch.
// Mehrere Geheimnisse, solange alte Schlüssel nach einem Wechsel weiter gelten sollen.
Lizenzpruefung pruefeLizenz(const QString &inhaber, const QString &schluessel, const QList<QByteArray> &geheimnisse,
                            const QDate &tag);

} // namespace tz
