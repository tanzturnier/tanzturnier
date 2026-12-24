// Lizenzen ausstellen (Lizenzgenerator).
//
// Ordner des Ausstellers:
//   lizenz-geheimnis.tzg   Geheimnis, mit Kennwort verschlüsselt (AES-256-GCM, PBKDF2)
//   lizenzen.csv           Verzeichnis der ausgestellten Lizenzen
#pragma once

#include "lizenz/lizenz.h"

namespace tz {

class Aussteller {
public:
    // Legt ein neues Geheimnis an. Überschreibt nie: Ohne das alte gäbe es für
    // die ausgelieferten Programme keine Lizenzen mehr.
    static bool erzeuge(const QString &ordner, const QString &kennwort, QString *fehler);
    static bool vorhanden(const QString &ordner);
    static constexpr int kKennwortMindestens = 12;

    bool oeffne(const QString &ordner, const QString &kennwort, QString *fehler);
    bool offen() const { return !m_geheimnis.isEmpty(); }

    QByteArray geheimnis() const { return m_geheimnis; }
    QString geheimnisText() const;  // für TANZTURNIER_LIZENZ_GEHEIMNIS (64 Hexziffern)
    QString pruefzeichen() const;   // 8 Zeichen; zeigt auch CMake an, verrät nichts

    QString naechsteNummer(int jahr) const; // „2027-0001“, fortlaufend laut Verzeichnis
    // Trägt ins Verzeichnis ein und gibt den Schlüssel zurück; leer bei Fehler.
    QString stelleAus(Lizenz l, QString *nummer, QString *fehler);
    QString verzeichnis() const;

private:
    QString m_ordner;
    QByteArray m_geheimnis;
};

// Prüfzeichen eines Geheimnisses in Hexschreibweise (wie CMake es rechnet).
QString lizenzPruefzeichen(const QString &hex);

// Letzter Tag bei Laufzeit in Monaten bzw. Tagen (12 Monate ab 1.1. → 31.12.).
QDate lizenzendeNachMonaten(const QDate &ab, int monate);
QDate lizenzendeNachTagen(const QDate &ab, int tage);

} // namespace tz
