// Nachbau des HeatDraw-Servers für Tests und Selbsttest: nimmt Dokumente an, prüft sie gegen die Schemata und hält sich
// bei Reihenfolge, Versionen und Verweisen an die Beschreibung der Schnittstelle. Nur auf diesem Rechner erreichbar.
#pragma once

#include "heatdrawschema.h"
#include "http/httpserver.h"

#include <QDate>
#include <QMap>
#include <QUrl>

#include <vector>

namespace tz {

class HeatdrawAttrappe : public QObject {
    Q_OBJECT
public:
    struct Anfrage {
        QString methode, pfad; // hinter /v1
        int status = 0;
        QString code;          // Fehlercode der Antwort
        QJsonObject inhalt;
    };
    struct Dokument {
        qint64 version = 0;
        QJsonObject inhalt;
        bool zurueckgezogen = false;
    };
    struct Stoerung {
        int status = 503;
        QString code = QStringLiteral("service_unavailable");
        int retryAfter = 0; // Sekunden, 0 = ohne
    };

    explicit HeatdrawAttrappe(QObject *eltern = nullptr);

    bool oeffne(quint16 port = 0); // derselbe Port nach schliesse(): Netz ist wieder da
    void schliesse() { m_http.schliesse(); }
    quint16 port() const { return m_http.port(); }
    QUrl adresse() const { return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(m_http.port())); }
    QString token() const { return m_token; } // bei jedem Lauf ein anderes, gilt nur hier

    // Gespeicherter Stand, Schlüssel „/events/<id>/competitions/t7“; ohne zurückgezogene.
    const QMap<QString, Dokument> &dokumente() const { return m_dokumente; }
    QJsonObject inhalt(const QString &pfad) const { return m_dokumente.value(pfad).inhalt; }
    QStringList pfade() const; // nur veröffentlichte, sortiert, ab der Veranstaltung: "", "/competitions/t7" …
    void setzeDokument(const QString &pfad, qint64 version, const QJsonObject &inhalt) { m_dokumente[pfad] = {version, inhalt, false}; }
    void vergissAlles() { m_dokumente.clear(); }

    std::vector<Anfrage> anfragen;
    QList<Stoerung> stoerungen; // je Anfrage eine, der Reihe nach
    bool gesperrt = false;      // Token angehalten
    QStringList fremd;          // eventIds eines anderen Herstellers
    QDate heute{2027, 3, 13};   // für die Aufbewahrungsfrist

signals:
    void angefragt();

private:
    struct Fehler {
        int status = 0; // 0 = keiner
        QString code, stelle;
        qint64 aktuelle = 0;
        int retryAfter = 0;
    };

    void route(const QString &pfad, HttpMethode m);
    HttpAntwort beantworte(const QString &pfad, const HttpAnfrage &a);
    Fehler zugang(const HttpAnfrage &a);
    Fehler schreibe(const QString &pfad, const HttpAnfrage &a, QJsonObject *antwort, int *status);
    Fehler besitz(const QString &pfad) const;
    Fehler verweise(const QString &pfad, const QJsonObject &o) const;
    Fehler offizielle(const QString &pfad, const QJsonObject &o) const;
    Fehler rundenverweise(const QString &pfad, const QJsonObject &o) const;
    Fehler nochGebraucht(const QString &pfad, const QJsonObject &o) const;

    HttpServer m_http;
    HeatdrawSchema m_schema;
    QString m_token;
    QMap<QString, Dokument> m_dokumente;
};

} // namespace tz
