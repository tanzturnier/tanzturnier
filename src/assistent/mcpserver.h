// MCP-Protokoll eines Servers, der nur Werkzeuge anbietet. Ohne Transport: Zeilen gehen
// über nimm() hinein und über `sende` hinaus.
//
// Bedient die Fassung 2026-07-28 (zustandslos, jede Anfrage nennt ihre Fassung in `_meta`)
// und für ältere KI-Programme den Beginn mit `initialize` (2025-11-25, 2025-06-18).
#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>

#include <functional>

namespace tz::assistent {

inline constexpr char kFassung[] = "2026-07-28";
inline constexpr qsizetype kHoechstlaenge = 1024 * 1024; // Bytes je Nachricht vom KI-Programm

class McpServer final : public QObject {
    Q_OBJECT
public:
    struct Antwort {
        QJsonObject ergebnis;   // `content`, `isError`
        bool unbekannt = false; // kein solches Werkzeug (oder nicht freigegeben)
    };
    // Beide antworten irgendwann genau einmal, auch sofort.
    using Liste = std::function<void(std::function<void(const QJsonArray &werkzeuge)>)>;
    using Aufruf = std::function<void(const QString &name, const QJsonObject &eingabe, std::function<void(const Antwort &)>)>;

    McpServer(QString version, QString anleitung, Liste liste, Aufruf aufruf, QObject *eltern = nullptr);

    void nimm(const QByteArray &zeile);
    void meldeZuLang(); // die Zeile war länger als kHoechstlaenge und ist verworfen
    void werkzeugeGeaendert();
    // Was das KI-Programm über sich sagt; unbelegt, nur zur Anzeige.
    QString clientname() const { return m_client; }

    static QJsonObject textergebnis(const QString &text, bool fehler = false);

signals:
    void sende(const QByteArray &zeile); // ohne Zeilenende

private:
    void fuehreEin(const QJsonValue &id, const QJsonObject &params);
    bool beantworteSofort(const QJsonValue &id, const QString &methode, bool neu);
    bool vergeben(const QString &k) const;
    bool pruefeFassung(const QJsonValue &id, const QJsonObject &meta);
    void abonniere(const QJsonValue &id, const QJsonObject &params);
    void anfrage(const QJsonValue &id, const QString &methode, const QJsonObject &params);
    void mitteilung(const QString &methode, const QJsonObject &params);
    void antworte(const QJsonValue &id, QJsonObject ergebnis, bool neu);
    void fehler(const QJsonValue &id, int code, const QString &text, const QJsonObject &daten = {});
    void schicke(const QJsonObject &o);
    void merkeClient(const QJsonObject &info);
    QJsonObject faehigkeiten() const;
    QJsonObject serverInfo() const;

    QString m_version, m_anleitung, m_client;
    Liste m_liste;
    Aufruf m_aufruf;
    bool m_alt = false;            // mit `initialize` begonnen
    QSet<QString> m_offen;         // laufende Anfragen; fehlt eine beim Antworten, wurde sie abgebrochen
    QList<QJsonValue> m_abos;      // subscriptions/listen mit toolsListChanged
};

} // namespace tz::assistent
