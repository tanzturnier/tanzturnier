// Schickt die Ergebnisdaten an einen Empfänger, je Dokument ein HTTP POST
// (docs/live-ergebnisdaten.md, Abschnitt „Versand“).
//
// Der Sender bekommt immer den ganzen Satz und schickt davon, was der Empfänger
// noch nicht bestätigt hat, eines nach dem anderen. Wartet ein Dokument und
// kommt eine neuere Fassung, geht nur die neuere hinaus. Was bestätigt ist, gilt
// nur für diesen Programmlauf: Nach dem Start geht der volle Satz hinaus, der
// Empfänger erkennt Bekanntes an `stream` und Version.
//
// Fehler: Weist der Empfänger ein einzelnes Dokument ab, wartet es auf eine neue
// Fassung und die übrigen gehen weiter. Alles andere (Netz weg, Schlüssel
// abgelehnt, falsche Adresse, 5xx) wird mit wachsendem Abstand wiederholt, damit
// eine Korrektur beim Empfänger ohne Zutun wirkt. Weiterleitungen werden nicht
// befolgt, sie könnten den Schlüssel an einen fremden Server tragen.
//
// Alles läuft asynchron im Thread der Oberfläche, der Turnierablauf wartet nie.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <functional>
#include <map>

class QNetworkReply;

namespace tz {

struct FeedZiel {
    QString adresse;    // wie eingegeben
    QString schluessel; // nie speichern außer im Geheimspeicher, nie anzeigen
    bool xml = false;   // XML-Nachrichten: gzip und „X-API-KEY“; sonst JSON und „Authorization: Bearer“
    bool operator==(const FeedZiel &) const = default;
};

// Ein vollständiger Satz, nur Dokumente im Format des Ziels.
struct FeedSendung {
    QString veranstaltung, stream, zugang;
    bool test = false;
    std::map<QString, QByteArray> dokumente; // nach Dateiname
};

// Inhalt eines Lebenszeichens, unverpackt.
QByteArray feedLebenszeichen(const FeedZiel &ziel, const FeedSendung &sendung);
// Vollständige Adresse; ungültig mit Grund. Verlangt https, http nur auf diesem Rechner.
QUrl feedAdresse(const QString &eingabe, QString *grund = nullptr);

class FeedSender : public QObject {
    Q_OBJECT
public:
    enum class Stand { Aus, Sendet, Aktuell, Fehler };

    explicit FeedSender(QObject *eltern = nullptr);
    ~FeedSender() override;

    // Neuer Stand. Anderes Ziel, andere Veranstaltung oder anderer `stream`: alles von vorn.
    void sende(const FeedZiel &ziel, const FeedSendung &sendung);
    void halteAn();
    void vonVorn() { m_bestaetigt.clear(); m_abgelehnt.clear(); } // mit dem nächsten Stand alles schicken
    // Wartet, bis alles bestätigt oder die Verbindung gestört ist, höchstens `ms`; danach ist der Sender aus.
    void schliesseAb(int ms);
    // Schickt ein Lebenszeichen an ein vielleicht noch nicht gespeichertes Ziel; Antwort über geprueft().
    void pruefe(const FeedZiel &ziel, const FeedSendung &sendung);

    Stand stand() const { return m_stand; }
    QString text() const { return m_text; }
    QDateTime zuletzt() const { return m_zuletzt; } // letzte Bestätigung

    void setzeErlaubnis(std::function<bool()> f) { m_erlaubt = std::move(f); } // nur der Hauptrechner sendet
    void setzeAbstaende(int lebenszeichen, const QList<int> &wiederholen);     // Tests, ms

signals:
    void standGeaendert();
    void geprueft(bool ok, const QString &text);
    void pause(); // eine Sendung ist beantwortet, keine weitere unterwegs

private:
    void weiter(bool lebenszeichen);
    void fertig(QNetworkReply *a, const QString &name, const QByteArray &inhalt);
    QString naechstes() const; // leer = nichts offen
    void melde(Stand s, const QString &text);
    void meldeRuhe();
    void brichAb(QPointer<QNetworkReply> &p);
    QNetworkReply *schicke(const FeedZiel &ziel, const QUrl &url, const QByteArray &inhalt);

    QNetworkAccessManager m_netz;
    bool m_an = false;
    FeedZiel m_ziel;
    FeedSendung m_sendung;
    std::map<QString, QByteArray> m_bestaetigt, m_abgelehnt;
    QString m_ablehnung; // Grund der letzten Ablehnung
    QPointer<QNetworkReply> m_laufend, m_pruefung;
    QTimer m_wiederholen, m_leben;
    QList<int> m_abstaende{5000, 5000, 15000, 30000};
    int m_versuche = 0;
    Stand m_stand = Stand::Aus;
    QString m_text;
    QDateTime m_zuletzt;
    std::function<bool()> m_erlaubt;
};

} // namespace tz
