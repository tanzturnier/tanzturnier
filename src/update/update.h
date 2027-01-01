// Updates: signiertes Verzeichnis lesen, Paket herunterladen, einspielen
// (ADR-30, docs/updates.md). Ohne Fenster; die Dialoge stehen in
// app/updateanbindung.*.
//
// Je System liegt auf dem Server ein Verzeichnis <system>/aktuell.json, dazu je Version eins
// unter <system>/<version>.json (ADR-34): eine Hülle
// {"daten","signatur"}, beides Base64: die Angaben und ihre Ed25519-Unterschrift. Ohne gültige Unterschrift
// wird nichts angeboten; der Server allein kann also kein Paket unterschieben.
#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply> // vollständig: QPointer braucht das bis Qt 6.8
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QTemporaryDir>
#include <QUrl>

#include <deque>
#include <memory>

class QNetworkReply;

namespace tz {

struct Updateangebot {
    QString version;
    QUrl url;
    qint64 groesse = 0;
    QByteArray sha256; // 32 Byte
    QString hinweise;  // Änderungen als reiner Text, darf leer sein
    QString system;    // Ordner auf dem Server, siehe updateSystem()
    QByteArray huelle; // unterschriebenes Original, zum Weitergeben im lokalen Netz (spiegel.h)
};

struct Updateauskunft {
    enum class Art {
        Aktuell,
        Neu,
        KeinPaket, // für dieses System liegt nichts bereit
        Fehler
    };
    Art art = Art::Fehler;
    Updateangebot angebot; // bei Neu
    QString fehler;        // bei Fehler, ein Satz für die Oberfläche
};

// Ordner auf dem Server: „mac“ (Apple-Chip), „mac-intel“, „windows-x64“, „windows-arm64“,
// „linux-deb“, „linux-rpm“, „linux-appimage“. Unter macOS und Windows zählt die Bauart
// dieses Programms, nicht die des Rechners. (Daneben: „android“, „ios“ für die Digi-App.)
QString updateSystem();
// Zahlenweise: 26.105.930 < 26.1225.1827. Unlesbares ist nie neuer.
bool neuereVersion(const QString &angebot, const QString &installiert);
// Darf ein Hauptrechner diese Version vorgeben (ADR-34)? Nicht vor der ersten, die Vorgaben
// kennt: Sonst fände der Rechner nicht zurück, und jemand im Netz könnte auf Stände mit
// längst behobenen Fehlern zurückführen.
bool vorgabeErlaubt(const QString &version);
// Hülle für den Server erzeugen (Werkzeug paketablage). privat: 32 Byte. Leer bei Fehler.
QByteArray unterschreibeVerzeichnis(const QByteArray &daten, const QByteArray &privat);

// Tempo und Restzeit eines Downloads aus den letzten Sekunden. In festem Takt melden,
// auch wenn nichts ankommt: Dann sinkt das Tempo bis auf 0, statt stehen zu bleiben.
class Ladetempo {
public:
    void melde(qint64 ms, qint64 bytes); // ms: fortlaufende Uhr
    qint64 bytesJeSekunde() const;       // -1: noch zu wenig gemessen
    qint64 restSekunden(qint64 gesamt) const; // aufgerundet; -1: nicht absehbar

private:
    struct Messung {
        qint64 ms, bytes;
    };
    std::deque<Messung> m_messungen;
};

class Updatedienst final : public QObject {
    Q_OBJECT
public:
    explicit Updatedienst(QObject *eltern = nullptr);
    ~Updatedienst() override;

    // TANZTURNIER_UPDATE_URL ersetzt den Grundordner (Erprobung); die Unterschrift gilt auch dort.
    // `version` leer: das Verzeichnis der neuesten.
    static QUrl verzeichnisUrl(const QString &system = updateSystem(), const QString &version = {});
    static QUrl downloadSeite();
    static Updateauskunft lies(const QByteArray &huelle, const QUrl &quelle, const QString &system,
                               const QString &installiert, const QByteArray &schluessel = {});

    // `installiert`: leer = Version dieses Programms.
    void pruefe(const QString &system = updateSystem(), const QString &installiert = {}); // -> geprueft
    // Genau diese Version, auch eine ältere als die installierte -> geprueft (Neu oder KeinPaket).
    void pruefeVersion(const QString &system, const QString &version);
    // Dasselbe Verzeichnis von einem Rechner im lokalen Netz. Die Unterschrift gilt auch hier,
    // Updateangebot::url zeigt weiter auf den Server.
    void pruefeNachbar(const QUrl &verzeichnis, const QString &system, const QString &installiert = {}); // -> geprueft
    void pruefeNachbarVersion(const QUrl &verzeichnis, const QString &system, const QString &version); // -> geprueft
    void lade(const Updateangebot &a) { lade(a, a.url, false); } // -> geladen oder fehlgeschlagen
    void ladeVonNachbar(const Updateangebot &a, const QUrl &paket) { lade(a, paket, true); }
    void brichAb();                    // Download verwerfen, ohne Signal
    // Nach starteTausch: Die Datei überlebt dieses Programm, aufräumen wird der Tausch.
    void behalteDatei();
    bool beschaeftigt() const { return m_antwort != nullptr; }
    // Ort für den Download-Ordner; Vorgabe ist der Ordner für temporäre Dateien.
    void setzeAblage(const QString &ordner) { m_ablage = ordner; }
    void setzeSchluessel(const QByteArray &s) { m_schluessel = s; } // nur für Tests

signals:
    void geprueft(const tz::Updateauskunft &auskunft);
    void fortschritt(qint64 bytes, qint64 gesamt);
    void geladen(const QString &pfad); // Größe und Prüfsumme stimmen
    void fehlgeschlagen(const QString &fehler);

private:
    // `genau`: nur diese Version gilt, sonst jede neuere als `installiert`.
    void frage(const QUrl &url, bool nachbar, const QString &system, const QString &installiert, const QString &genau = {});
    void lade(const Updateangebot &a, const QUrl &quelle, bool nachbar);
    void schreibe();
    void beendet();

    QNetworkAccessManager m_netz;
    QPointer<QNetworkReply> m_antwort;
    std::unique_ptr<QTemporaryDir> m_ordner;
    QFile m_datei;
    QCryptographicHash m_summe{QCryptographicHash::Sha256};
    Updateangebot m_angebot;
    QString m_ablage;
    QByteArray m_schluessel;
};

// Einspielen in zwei Schritten, damit ein Fehler noch bei laufendem Programm auffällt:
//   bereiteVor  macOS: Programm aus der DMG neben das alte legen und prüfen
//   starteTausch wartet in einem eigenen Prozess auf das Ende dieses Programms,
//               tauscht (macOS) bzw. startet den Installer (Windows) und danach
//               das Programm neu. Aufrufen, wenn das Fenster zu ist; danach beenden.
class Updateinstallation final : public QObject {
    Q_OBJECT
public:
    explicit Updateinstallation(QObject *eltern = nullptr);
    ~Updateinstallation() override;

    // Lässt sich das Programm an diesem Ort ersetzen? Sonst in `grund` ein Satz für die Oberfläche.
    static bool moeglich(QString *grund);
    // Testbar mit eigenem Ort: macOS Pfad der .app, Windows Programmordner.
    static bool moeglich(const QString &ort, QString *grund);
    static QString ort();
    // Wohin das Update kommt: gewöhnlich ort(). Läuft das Programm unter macOS aus der DMG oder aus dem
    // Zufallsordner für geladene Apps (App Translocation), der Ordner „Programme“.
    static QString ziel();
    // Leer, wenn es nicht geht; dann steht der Grund in `grund`. Auf jedem System übersetzt, damit die Tests es prüfen.
    static QString macZiel(const QString &ort, const QString &programme, QString *grund);
    static QString macAnleitung(); // Installieren von Hand
    static QByteArray skript();
    static QByteArray windowsSkript();    // Tausch in eigenem Prozess; nur für Tests öffentlich
    static bool ausPaket(); // false: Entwicklungsbau

    void bereiteVor(const QString &paket, const QString &ort = {}); // -> bereit oder fehlgeschlagen
    bool starteTausch(QString *fehler, qint64 prozess = 0);

signals:
    void bereit();
    void fehlgeschlagen(const QString &fehler);

private:
    bool schreibeSkript(QString *fehler);

    QString m_paket, m_ort, m_neu, m_skript;
    QPointer<QProcess> m_vorbereitung;
    bool m_uebergeben = false;
};

} // namespace tz
