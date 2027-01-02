// Nachbau der WDSF-API v2 für Tests und zum Ausprobieren ohne Token der WDSF
// (wdsf_testserver). Alle Namen, Nummern und Ergebnisse sind erfunden.
//
// Schreibend: Was in `teilnehmer`, `offizielle` und `wettbewerbsstatus` steht,
// lässt sich ändern und danach wieder lesen. Die Prüfungen und Meldungsnummern
// folgen der Wiki und dem OpenAPI-Dokument der WDSF; ob die echte API in jedem
// Fall genauso antwortet, ist nicht erprobt.
#pragma once

#include "http/httpserver.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QUrlQuery>

namespace tz {

class WdsfAttrappe {
public:
    // Wie die Attrappe Seiten zählt; die Doku der WDSF lässt das offen.
    enum class Seiten { AbNull, AbEinsNullWieEins, AbEinsNullAbgelehnt };

    explicit WdsfAttrappe(const QByteArray &token);
    bool starte(quint16 port = 0);
    quint16 port() const { return m_http.port(); }
    // Nicht „localhost“: Windows versucht erst ::1 und verliert je Verbindung Sekunden.
    QString basis() const { return QStringLiteral("http://127.0.0.1:%1/api/2").arg(port()); }

    // Stellschrauben
    Seiten seiten = Seiten::AbNull;
    int wettbewerbe = 250;    // so viele liefert /competition ohne Filter
    int groessteSeite = 100;  // mehr gibt es je Seite nie
    int antworte429 = 0;      // so viele Anfragen lang 429 mit Retry-After
    int retryAfter = 0;       // Sekunden
    QSet<int> serverfehlerBei; // Änderungen dieser Teilnehmer scheitern mit 500
    int antworteMit = 0;      // > 0: jede Anfrage mit diesem Status
    bool leiteWeiter = false; // 307 auf /api/2/fremd

    QJsonObject wettbewerbsangaben; // überschreibt Felder jedes Wettbewerbs, z. B. „country“
    QMap<int, QJsonObject> wettbewerbeDerGruppe; // Kennung → Felder darüber; gesetzt: genau diese führen Kalender und Suche, ohne Seiten
    QJsonObject gruppenangaben;     // überschreibt Felder der Veranstaltung, z. B. „location“, „country“
    QMap<QByteArray, QJsonArray> listen; // Medienname („ranking“) → Einträge statt der erfundenen

    bool erfundeneOffizielle = true; // ohne eigene in `offizielle` vier erfundene statt einer leeren Liste
    bool nurLesen = false;    // das Token darf nicht schreiben: 403, Meldung 101

    // Bestand für das Schreiben, nach Kennung; jeder Eintrag nennt seine „competitionId“.
    // Teilnehmer tragen dazu „art“: couple, team oder single.
    QMap<int, QJsonObject> teilnehmer;
    QMap<int, QJsonObject> offizielle;
    QMap<int, QJsonObject> teams; // Antworten auf /team/<id>; ohne Eintrag ein erfundenes Team mit einem Mitglied
    QMap<int, QString> wettbewerbsstatus; // Wettbewerb → Status

    // Beobachtet
    struct Geschrieben {
        QString zeile; // „PUT /participant/200“
        QByteArray typ;
        QByteArray roh;
        QJsonObject inhalt;
    };
    QList<Geschrieben> geschrieben; // jede schreibende Anfrage, auch abgelehnte
    QStringList anfragen; // Pfad mit Parametern, in der Reihenfolge des Eingangs
    int fremd = 0;        // Aufrufe des Weiterleitungsziels
    int ohneAccept = 0;   // Anfragen ohne „Accept: application/json“

private:
    HttpAntwort antwort(const QByteArray &typ, const QByteArray &json) const;
    std::optional<HttpAntwort> vorab(const QString &pfad, const HttpAnfrage &a);
    std::optional<HttpAntwort> vorabSchreibend(const QString &zeile, const QString &typ, const HttpAnfrage &a);
    std::optional<HttpAntwort> pruefeTeilnehmer(int wettbewerb, int id, const QJsonObject &o, const QByteArray &roh) const;
    std::optional<HttpAntwort> pruefeRunde(int wettbewerb, const QJsonObject &runde) const;
    std::optional<HttpAntwort> pruefeWertung(int wettbewerb, const QJsonObject &wertung, QSet<int> &schon) const;
    QJsonObject gruppe() const;
    HttpAntwort wettbewerbsliste(const QUrlQuery &q) const;
    HttpAntwort aendereTeilnehmer(int id, const HttpAnfrage &a);
    HttpAntwort meldeTeilnehmer(const HttpAnfrage &a);
    HttpAntwort meldeOffiziellen(const HttpAnfrage &a);
    HttpAntwort aendereStatus(int id, const HttpAnfrage &a);

    template <typename F> void get(const QString &pfad, F handler) { m_http.route(QStringLiteral("/api/2") + pfad, HttpMethode::Get, handler); }
    void stammdatenrouten();
    void veranstaltungsrouten();
    void teilnehmerrouten();
    void offiziellenrouten();
    void personenrouten();
    void paarrouten();
    void teamrouten(); // und Ranglisten
    void schreibrouten();

    HttpServer m_http;
    QByteArray m_token;
};

} // namespace tz
