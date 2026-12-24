// Lizenzschlüssel: Aufbau und Prüfung ohne Internet (docs/lizenzschluessel.md).
//
//   TZ1.<Angaben als JSON, base64url>.<Ed25519-Unterschrift, base64url>
//
// Unterschrieben ist alles vor dem letzten Punkt. Das Programm kennt nur den
// öffentlichen Schlüssel des Ausstellers; ausstellen kann nur ausgabe.h mit dem
// geheimen.
#pragma once

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

// Freischaltbare Teile. Ein neues Modul: hier und in lizenzmodule() ergänzen.
// Ältere Programme zeigen unbekannte Kennungen einer Lizenz nur an.
enum class Lizenzmodul { Dtv, Wdsf };

struct Lizenzmodulinfo {
    Lizenzmodul modul;
    QString kennung; // steht in der Lizenz, bleibt fest
    QString name;
};
const QList<Lizenzmodulinfo> &lizenzmodule();

struct Lizenz {
    QString nummer;
    QString inhaber;    // Name oder Verein
    QStringList module; // Kennungen, auch unbekannte
    QDate ab;           // erster Tag
    QDate bis;          // letzter Tag; ungültig = unbefristet

    bool enthaelt(Lizenzmodul m) const;
    bool operator==(const Lizenz &) const = default;
};

enum class Lizenzbefund {
    Gueltig,
    Fehlt,          // nichts eingetragen
    KeinAussteller, // Bau ohne öffentlichen Schlüssel
    Unlesbar,       // kein Lizenzschlüssel, unvollständig kopiert
    NeueresFormat,  // TZ2 …: Programm zu alt
    Unterschrift,   // verändert oder von jemand anderem ausgestellt
    NochNicht,      // Beginn liegt in der Zukunft
    Abgelaufen,
};

struct Lizenzpruefung {
    Lizenzbefund befund = Lizenzbefund::Fehlt;
    Lizenz lizenz; // nur bei echter Unterschrift gefüllt (Gueltig, NochNicht, Abgelaufen)

    bool echt() const { return !lizenz.inhaber.isEmpty(); }
    // Freigeschaltet an dem Tag, für den geprüft wurde?
    bool erlaubt(Lizenzmodul m) const { return befund == Lizenzbefund::Gueltig && lizenz.enthaelt(m); }
};

// `text` darf Umbrüche, Leerzeichen und Text drumherum enthalten (Mail).
// `oeffentlich`: je 32 Byte; mehrere, solange alte Lizenzen nach einem
// Schlüsselwechsel weiter gelten sollen.
Lizenzpruefung pruefeLizenz(const QString &text, const QList<QByteArray> &oeffentlich, const QDate &tag);

// Angaben ↔ JSON, gemeinsam mit dem Ausstellen. Leer bei fehlenden Angaben.
QByteArray lizenzAngaben(const Lizenz &l);

} // namespace tz
