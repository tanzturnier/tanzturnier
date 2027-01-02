// Zugang des KI-Assistenten auf der Seite des laufenden Programms: lauscht auf einem Sockel,
// den nur dieses Benutzerkonto erreicht, fragt bei jeder neuen Verbindung nach und leitet
// Aufrufe zugelassener Verbindungen weiter. Einen Netzwerkport gibt es nicht.
//
// Zwischen Brücke und Programm läuft eine JSON-Zeile je Nachricht (`m` = Art):
//   Brücke → Programm  hallo {protokoll, client, marke?} · aufruf {id, name, eingabe} · abbruch {id}
//   Programm → Brücke  stand {zustand, werkzeuge, marke?} · antwort {id, ergebnis | unbekannt}
#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>

#include <functional>
#include <memory>

class QLocalServer;
class QLocalSocket;

namespace tz::assistent {

inline constexpr int kZwischenprotokoll = 1; // Brücke und Programm können nach einem Update verschieden alt sein
inline constexpr char kStatuswerkzeug[] = "tanzturnier_status";
inline constexpr int kVerbindungenHoechstens = 4; // manche KI-Programme starten die Brücke mehrfach
inline constexpr int kAufrufeJeMinute = 60;

// Sammelt Bytes zu Zeilen; was länger ist als erlaubt, wird bis zum Zeilenende verworfen.
class Zeilensammler {
public:
    explicit Zeilensammler(qsizetype hoechstens) : m_hoechstens(hoechstens) {}
    // `zeile` je fertiger Zeile, `zuLang` einmal je verworfener.
    void nimm(const QByteArray &daten, const std::function<void(const QByteArray &)> &zeile, const std::function<void()> &zuLang);

private:
    qsizetype m_hoechstens;
    QByteArray m_puffer;
    bool m_verwirft = false;
};

class Zugang final : public QObject {
    Q_OBJECT
public:
    enum class Zustand { Neu, Wartet, Verbunden, Abgelehnt };
    struct Ergebnis {
        QJsonObject ergebnis;
        bool unbekannt = false;
    };
    using Antworte = std::function<void(const Ergebnis &)>;

    explicit Zugang(QObject *eltern = nullptr);
    ~Zugang() override;

    // Werkzeuge, die jetzt freigegeben sind (MCP-Form), und ihre Ausführung.
    std::function<QJsonArray()> werkzeuge;
    std::function<void(const QString &name, const QJsonObject &eingabe, Antworte)> rufe;

    bool starte(QString *fehler = nullptr); // vorher gibt es weder Sockel noch Zeitgeber
    void beende();
    bool laeuft() const { return m_server != nullptr; }

    // Offene Rückfragen: Nummer der Verbindung und der Name, den das KI-Programm nennt.
    struct Anfrage {
        int nr = 0;
        QString name;
    };
    QList<Anfrage> anfragen() const;
    void lasseZu(int nr);
    void lehneAb(int nr); // auch keine weiteren Rückfragen, bis erlaubeWieder()
    void trenneAlle();    // ebenso
    void erlaubeWieder();
    bool gesperrt() const { return m_gesperrt; }
    QStringList verbundene() const; // Namen der zugelassenen Verbindungen

    void werkzeugeGeaendert(); // nach jeder Änderung an Rechten oder Veranstaltung

signals:
    void geaendert(); // Anfragen oder Verbindungen

private:
    struct Verbindung {
        int nr = 0;
        QLocalSocket *sockel = nullptr;
        Zeilensammler sammler;
        Zustand zustand = Zustand::Neu;
        QString name;
        QSet<QString> offen; // IDs laufender Aufrufe
    };
    void neueVerbindung();
    void begruesse(Verbindung &v, const QJsonObject &o);
    void nimm(Verbindung &v, const QByteArray &zeile);
    void sendeStand(Verbindung &v, const QString &marke = QString());
    static void sende(QLocalSocket *s, const QJsonObject &o);
    Verbindung *finde(int nr);
    void vergiss(int nr);
    bool zuViele();

    std::unique_ptr<QLocalServer> m_server;
    std::vector<std::unique_ptr<Verbindung>> m_verbindungen;
    QSet<QString> m_marken; // zugelassene Brücken dieses Programmlaufs
    QList<qint64> m_aufrufe; // Zeiten der letzten Minute
    bool m_gesperrt = false;
    int m_nr = 0;
};

} // namespace tz::assistent
