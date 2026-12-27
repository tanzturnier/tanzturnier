// Flugschreiber (docs/diagnose.md): schreibt im Betrieb ständig mit, damit sich
// ein Fehler auch ohne Besuch vor Ort nachvollziehen lässt. Je Programmlauf ein
// Ordner unter <basis>/laeufe/, darin je Kanal eine Datei („programm.log“,
// „netz.log“, „digis.log“) mit begrenzter Größe.
//
// Ohne starte() (Tests, Selbsttest, Beispielausgaben) tun alle Aufrufe nichts.
// Fadensicher. Nur Qt Core.
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace tz {

// Kennwörter, PINs, Schlüssel und der Name im Benutzerordner gehören in kein Protokoll.
QString ohneGeheimes(QString text);

class Flugschreiber {
public:
    // Legt den Ordner des Laufs an, räumt alte Läufe auf und nimmt ab jetzt alle
    // Qt-Meldungen auf (bisherige Ausgabe bleibt). false: Ordner nicht beschreibbar.
    static bool starte(const QString &basis, const QString &version);
    // Geordnetes Ende: Der Lauf gilt danach nicht als abgestürzt.
    static void beende();
    static bool laeuft();
    static QString standardBasis();
    static QString basis();
    static QString lauf(); // Ordner dieses Laufs

    static void vermerke(const QString &text) { vermerke(QStringLiteral("programm"), text); }
    static void vermerke(const QString &kanal, const QString &text);

    // Ein früherer Lauf, der nicht geordnet geendet hat.
    struct Abbruch {
        QString ordner;
        QString nummer; // des Berichts, leer: keiner entstanden (Stromausfall, Rechner aus)
    };
    // Einmalig nach dem Start: seit dem letzten Mal unerwartet beendete Läufe.
    static QList<Abbruch> abbrueche();

    // Läufe unter `basis`, neuester zuerst.
    static QStringList laeufe(const QString &basis);
    static void setzeKanalgrenze(qint64 bytes); // Tests

    static constexpr auto kEnde = "ende.txt";
    static constexpr auto kGemeldet = "gemeldet.txt"; // Berichtsnummer, schreibt der Wächter
};

} // namespace tz
