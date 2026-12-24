// Lizenzen ausstellen (Lizenzgenerator). Nicht mit dem Turnierprogramm verbinden.
//
// Ordner des Ausstellers:
//   lizenz-geheim.pem   geheimer Schlüssel (PKCS#8, AES-256 mit Kennwort)
//   lizenzen.csv        Verzeichnis der ausgestellten Lizenzen
#pragma once

#include "lizenz/lizenz.h"

#include <memory>

struct evp_pkey_st;

namespace tz {

class Aussteller {
public:
    // Legt ein Schlüsselpaar an. Überschreibt nie: Ohne den alten Schlüssel gäbe
    // es zu den verkauften Lizenzen keine neuen mehr.
    static bool erzeuge(const QString &ordner, const QString &kennwort, QString *fehler);
    static bool vorhanden(const QString &ordner);
    static constexpr int kKennwortMindestens = 12;

    bool oeffne(const QString &ordner, const QString &kennwort, QString *fehler);
    bool offen() const { return m_geheim != nullptr; }

    QByteArray oeffentlich() const;     // 32 Byte
    QString oeffentlichText() const;    // für TANZTURNIER_LIZENZ_OEFFENTLICH

    QString naechsteNummer(int jahr) const; // „2027-0001“, fortlaufend laut Verzeichnis
    // Unterschreibt und trägt ins Verzeichnis ein; leer bei Fehler. Ohne Nummer
    // vergibt sie die nächste.
    QString stelleAus(Lizenz l, QString *fehler);
    QString verzeichnis() const;

private:
    struct Frei {
        void operator()(evp_pkey_st *p) const;
    };
    QString m_ordner;
    std::unique_ptr<evp_pkey_st, Frei> m_geheim;
};

// Letzter Tag bei Laufzeit in Monaten bzw. Tagen (12 Monate ab 1.1. → 31.12.).
QDate lizenzendeNachMonaten(const QDate &ab, int monate);
QDate lizenzendeNachTagen(const QDate &ab, int tage);

} // namespace tz
