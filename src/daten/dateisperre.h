// Schutz der Veranstaltungsdatei vor zwei Programmen, die sie zugleich offen haben:
// Dateisperre hält „<Datei>.sperre“ neben der Datei (QLockFile: Prozessnummer, Programm,
// Rechner), Dateistand erkennt vor dem Schreiben, dass ein anderer die Datei geändert hat.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

#include <memory>

class QLockFile;

namespace tz {

class Dateisperre
{
public:
    enum class Ergebnis {
        Gesperrt,       // gehört jetzt diesem Fenster
        OhneSperre,     // Sperrdatei nicht anlegbar (schreibgeschützter Ordner): Öffnen bleibt erlaubt
        HierOffen,      // auf diesem Rechner in einem laufenden Programm offen
        AndererRechner, // Eintrag eines anderen Rechners; ob er noch läuft, ist von hier nicht feststellbar
    };

    Dateisperre();
    ~Dateisperre(); // gibt die Sperre frei
    Dateisperre(const Dateisperre &) = delete;
    Dateisperre &operator=(const Dateisperre &) = delete;

    // Die Sperre eines beendeten Programms auf diesem Rechner gilt nicht mehr und wird ersetzt.
    // `uebernehmen`: auch den Eintrag eines anderen Rechners ersetzen (nach Rückfrage).
    Ergebnis nimm(const QString &pfad, bool uebernehmen = false);
    void gib();
    bool haelt() const { return m_sperre != nullptr; }
    bool gehoertZu(const QString &pfad) const; // zuletzt für diese Datei genommen?
    QString rechner() const { return m_rechner; } // bei AndererRechner

    static QString sperrdatei(const QString &pfad);
    // Hat ein anderes Fenster, Programm oder ein anderer Rechner die Datei offen?
    static bool belegt(const QString &pfad);

private:
    std::unique_ptr<QLockFile> m_sperre;
    QString m_datei; // Sperrdatei, auch bei OhneSperre
    QString m_rechner;
};

// Stand der Datei, wie dieses Fenster ihn zuletzt gelesen oder geschrieben hat.
struct Dateistand {
    bool bekannt = false;
    qint64 groesse = 0;
    QDateTime zeit;
    QByteArray pruefsumme;
};
Dateistand dateistand(const QString &pfad);                                   // liest die Datei
Dateistand dateistandNach(const QString &pfad, const QByteArray &geschrieben); // nach dem eigenen Schreiben

enum class Dateivergleich { Unveraendert, Fremd, Unlesbar };
// Größe und Zeit gleich: unverändert. Sonst entscheidet der Inhalt – Netzlaufwerke und
// Abgleichdienste setzen die Zeit auch ohne Änderung neu. Eine fehlende Datei ist keine fremde Änderung.
Dateivergleich vergleicheDatei(Dateistand &stand, const QString &pfad, QString *fehler = nullptr);

} // namespace tz
