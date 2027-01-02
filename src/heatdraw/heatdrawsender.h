// Hält den Stand beim Server HeatDraw auf dem der Veranstaltung (docs/heatdraw.md).
//
// Keine Warteschlange einzelner Änderungen: Der Sender vergleicht, was veröffentlicht sein soll, mit dem, was der
// Server bestätigt hat, und schickt den Unterschied, immer ein Dokument zur Zeit und nur dessen neueste Fassung.
// War das Netz weg oder das Programm aus, geht danach genau das Fehlende hinaus. Alles läuft asynchron im Thread der
// Oberfläche (Qt Network); der Turnierablauf wartet nie.
#pragma once

#include "heatdrawdokumente.h"
#include "heatdrawstand.h"

#include <QElapsedTimer>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QUrl>

#include <functional>
#include <optional>

class QNetworkReply;

namespace tz {

struct HeatdrawZugang {
    QUrl adresse;  // https, http nur auf diesem Rechner (Attrappe)
    QString token; // nie anzeigen; leer: nicht nutzbar
};
HeatdrawZugang heatdrawZugang(); // der echte Dienst mit dem eingebauten Token

class HeatdrawSender : public QObject {
    Q_OBJECT
public:
    enum class Stand { Aus, Wartet, Uebertraegt, Aktuell, Fehler };

    explicit HeatdrawSender(const HeatdrawZugang &zugang, QObject *eltern = nullptr);
    ~HeatdrawSender() override;

    void setzeZugang(const HeatdrawZugang &z); // hält an
    bool moeglich() const { return !m_zugang.token.isEmpty(); }

    // Ab jetzt für diese Veranstaltung. Bestätigt ist zunächst nichts: Alle Dokumente gehen einmal hinaus.
    void starte(const HeatdrawStand &stand);
    void halteAn();
    bool laeuft() const { return m_an; }
    // Was beim Server stehen soll. Gesendet wird nur, was er noch nicht so bestätigt hat.
    void setzeSoll(const HeatdrawSatz &soll);

    // Eine ganze Veranstaltung samt allem darunter, unabhängig von der laufenden. Ein Versuch; Antwort über
    // veranstaltungZurueckgezogen().
    void zieheVeranstaltungZurueck(const QString &eventId);

    // GET /v1/client; Antwort über geprueft().
    void pruefeVerbindung();

    Stand stand() const { return m_stand; }
    QString text() const { return m_text; }           // Satz zum Stand
    QDateTime zuletzt() const { return m_versionen.zuletzt(); }
    QString letzterFehler() const { return m_fehler; } // bleibt stehen, auch wenn es wieder klappt
    QDateTime fehlerUm() const { return m_fehlerUm; }

    // Vor jedem Senden, damit nach einem Absturz keine Version doppelt vergeben ist.
    void setzeSicherung(std::function<void(const HeatdrawStand &)> f) { m_sichere = std::move(f); }
    struct Abstaende {
        int wiederholen = 2000;      // ms, verdoppelt sich je Versuch …
        int hoechstens = 60'000;     // … bis hierher
        int sekunde = 1000;          // für Retry-After
        int zeitplan = 60'000;       // Zeitplan höchstens so oft
        int frist = 30'000;          // je Anfrage
    };
    void setzeAbstaende(const Abstaende &a) { m_abstaende = a; } // Tests

signals:
    void standGeaendert();
    void geprueft(bool ok, const QString &text);
    void fremdeKennung(); // die eventId gehört einem anderen Hersteller: Es braucht eine neue
    void kennzeichenFest(); // unter dieser eventId gilt beim Server das andere Testkennzeichen, für immer
    void veranstaltungZurueckgezogen(const QString &eventId, bool weg, int warteSekunden); // weg: dort steht nichts mehr

private:
    struct Auftrag {
        enum class Art { Senden, Zurueckziehen, Nachsehen } art = Art::Senden;
        HeatdrawDokument dokument;
        bool uebergang = false; // Zwischenfassung mit noch gebrauchten Startern oder Flächen
    };
    struct Uebergang {
        QByteArray soll; // Prüfsumme der Fassung, die der Server so nicht nahm
        HeatdrawDokument zwischen;
        bool versucht = false; // das Soll ging danach noch einmal hinaus
    };
    struct Antwort {
        int status = 0;
        int netzfehler = 0;
        QString code, stelle;
        qint64 aktuelle = 0;
        int retryAfter = 0;
        QJsonObject inhalt;
    };

    void weiter();
    std::optional<Auftrag> naechster();
    std::optional<Auftrag> rueckzug() const;
    std::optional<Auftrag> nachUebergang();
    void sende(const Auftrag &a);
    bool beendet(const Antwort &r);
    bool meldeErneut(const Auftrag &a, const Antwort &r);
    void fertig(const Auftrag &a, const Antwort &r);
    void bestaetigt(const Auftrag &a);
    void versionsstreit(const Auftrag &a, const Antwort &r);
    void nochGebraucht(const Auftrag &a);
    void fuehreZusammen(const Auftrag &a, const QJsonObject &gespeichert);
    void lehneAb(const Auftrag &a, const QString &grund);
    void warte(int ms, const QString &text);
    void sperre(const QString &text);
    void allesDa();
    void melde(Stand s, const QString &text);
    void merkeFehler(const QString &text);
    static Antwort lies(QNetworkReply *r);
    QNetworkRequest anfrage(const QString &pfad) const;
    QString dokumentPfad(const QString &pfad) const;

    HeatdrawZugang m_zugang;
    QNetworkAccessManager m_netz;
    QPointer<QNetworkReply> m_laufend, m_pruefung, m_ruecknahme;
    QTimer m_warten, m_zeitplan;
    QElapsedTimer m_zeitplanZuletzt;
    Abstaende m_abstaende;
    std::function<void(const HeatdrawStand &)> m_sichere;

    bool m_an = false, m_gesperrt = false, m_sollDa = false;
    HeatdrawStand m_versionen;
    HeatdrawSatz m_soll;
    QHash<QString, QByteArray> m_bestaetigt; // Pfad -> Prüfsumme
    QHash<QString, QByteArray> m_abgelehnt;  // ebenso; erst nach einer Änderung wieder senden
    QHash<QString, QString> m_gruende;       // zu m_abgelehnt
    QHash<QString, Uebergang> m_uebergang;
    QSet<QString> m_gehoben; // Version seit dem letzten vollständigen Stand schon einmal angehoben
    QHash<QString, QByteArray> m_nachgemeldet; // Dokumente, derentwegen Übergeordnetes noch einmal hinausging
    int m_versuche = 0;

    Stand m_stand = Stand::Aus;
    QString m_text, m_fehler;
    QDateTime m_fehlerUm;
};

} // namespace tz
