// Updates im lokalen Netz teilen (ADR-33, docs/updates.md): Jeder Rechner hebt
// geprüfte Pakete auf, meldet sie per Rundruf und gibt sie über HTTP weiter.
// So kommt ein Paket nur einmal aus dem Internet, auch wenn viele Rechner es brauchen.
//
// Meldungen und Übertragung sind nicht geschützt und müssen es nicht sein: Es zählt
// allein das unterschriebene Verzeichnis mit seiner Prüfsumme (update.h). Ein fremder
// Rechner kann höchstens aufhalten, kein Paket unterschieben.
#pragma once

#include "update/update.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <QThread>
#include <QTimer>

#include <optional>

namespace tz {

namespace netz {
class Rundruf;
}
class Auslieferung;

// Alle Systeme mit Paketen, auch die Digi-App für Android: Die Digis holen sie beim Turnierrechner
// (Webserver::digiApp, ADR-40). iOS fehlt, dort verteilt nur TestFlight.
QStringList updateSysteme();

// Was ein Rechner den anderen mitteilt.
struct Spiegelmeldung {
    enum class Zustand {
        Da,
        Neustart, // installiert gerade ein Update und ist gleich mit denselben Paketen zurück
        Ende
    };
    struct Laden {
        QString version;
        int prozent = -1; // -1: angemeldet, noch nicht begonnen
        bool operator==(const Laden &) const = default;
    };
    QString rechner; // zufällig bei jedem Programmstart, kein Name
    quint16 port = 0;
    Zustand zustand = Zustand::Da;
    bool frage = false;            // bitte gleich antworten
    QMap<QString, QStringList> pakete; // System -> Versionen, die neueste zuerst
    QMap<QString, Laden> laedt;    // gerade aus dem Internet

    QByteArray kodiere() const;
    static std::optional<Spiegelmeldung> dekodiere(const QByteArray &daten);
};

class Updatespiegel final : public QObject {
    Q_OBJECT
public:
    static constexpr quint16 kPort = 47802; // UDP für Meldungen, TCP für Pakete

    struct Zeiten { // ms, für Tests verkürzbar
        int takt = 2000;          // Meldung, solange geladen wird
        int meldung = 15000;      // sonst
        int verschollen = 50000;  // so lange gilt die letzte Meldung
        int neustart = 120000;    // so lange wird auf einen neu startenden Rechner gewartet
        int stillstand = 90000;   // so lange darf ein anderer Download stehen
        int anmeldung = 1500;     // vor jedem Download aus dem Internet: Will es noch jemand laden?
    };

    // `ordner`: Ablage der Pakete, leer = Zwischenspeicher dieses Benutzers.
    explicit Updatespiegel(const QString &ordner = {}, QObject *eltern = nullptr);
    ~Updatespiegel() override;

    // Ist der TCP-Port belegt (zweites Programm), nimmt der Rechner einen anderen und meldet ihn.
    // udpPort 0: kein Rundruf (Tests verbinden gesendet() und empfange() selbst).
    bool starte(quint16 udpPort = kPort, quint16 tcpPort = kPort);
    void stoppe();
    bool aktiv() const { return m_thread.isRunning(); }

    // Ablage. nimmAuf legt das geprüfte Paket dazu. Je System bleiben die neueste Version, die
    // dieses Programms und die eben aufgenommene: Ein Hauptrechner, der bewusst auf einer
    // älteren bleibt, muss sie den anderen weitergeben können (ADR-34).
    QString ordner() const { return m_ordner; }
    bool nimmAuf(const Updateangebot &a, const QString &paket);
    bool hat(const QString &system, const QString &version) const;
    QString neueste(const QString &system) const; // leer: kein Paket
    // Die neueste Datei, die nicht neuer ist als `hoechstens`.
    struct Datei {
        QString version, pfad;
        QByteArray sha256;
    };
    std::optional<Datei> datei(const QString &system, const QString &hoechstens) const;

    // Wer hat dieses Paket? Zuerst dieser Rechner selbst, die übrigen in zufälliger Folge.
    struct Quelle {
        QString rechner;
        QUrl url;
    };
    QList<Quelle> quellen(const Updateangebot &a) const;
    // Verzeichnisse der Nachbarn mit einer neueren Version als `installiert`, die neueste zuerst.
    QList<QUrl> verzeichnisse(const QString &system, const QString &installiert) const;

    // Verzeichnisse mit genau dieser Version, das dieses Rechners zuerst.
    QList<QUrl> verzeichnisseFuer(const QString &system, const QString &version) const;

    // Absprache, wer aus dem Internet lädt.
    void beanspruche(const QString &system, const QString &version, int prozent = -1);
    void gibFrei(const QString &system);
    // Lädt ein anderer dieses Paket oder ist er damit gleich zurück? Dann dessen Stand in
    // Prozent, -1 wenn unbekannt. Melden sich zwei zugleich an, geht die kleinere Kennung vor.
    std::optional<int> andererLaedt(const QString &system, const QString &version) const;

    void meldeNeustart(); // unmittelbar vor dem Beenden für ein Update
    void frage();         // alle sollen sich melden
    void empfange(const QByteArray &daten, const QString &adresse);

    const Zeiten &zeiten() const { return m_zeiten; }
    void setzeZeiten(const Zeiten &z) { m_zeiten = z; } // vor starte()
    void setzeSchluessel(const QByteArray &s) { m_schluessel = s; } // nur für Tests, vor starte()
    const QByteArray &schluessel() const { return m_schluessel; }

signals:
    void gesendet(const QByteArray &daten);

private:
    struct Paket {
        QString version, datei;
        QByteArray huelle, sha256;
    };
    struct Nachbar {
        Spiegelmeldung meldung;
        QString adresse;
        qint64 gehoert = 0;
        QMap<QString, qint64> bewegt; // je System: letzter Fortschritt beim Laden
    };
    const Paket *paket(const QString &system, const QString &version) const;
    void raeumeAuf(const QString &system, const QString &dazu = {});
    void liesAblage();
    void gibBestandWeiter();
    void verwirf(const QString &system, const QString &version);
    void melde(bool frage = false);
    void takt();

    QString m_ordner;
    QByteArray m_schluessel;
    Zeiten m_zeiten;
    QMap<QString, QList<Paket>> m_pakete; // die neueste zuerst
    QHash<QString, Nachbar> m_nachbarn;
    Spiegelmeldung m_ich;
    QThread m_thread; // Ausliefern darf die Oberfläche nicht bremsen
    Auslieferung *m_auslieferung = nullptr;
    netz::Rundruf *m_rundruf = nullptr;
    QTimer m_takt, m_antwort;
    QElapsedTimer m_uhr;
    qint64 m_gemeldet = 0;
};

} // namespace tz
