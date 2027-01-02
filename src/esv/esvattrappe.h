// Nachbau der ESV-Schnittstelle „Turnierprogramme“ für Tests und zum
// Ausprobieren ohne Kennschlüssel (esv_testserver). Bildet nur ab, was die
// Doku 2.0.0-wip sagt; wie die echte ESV in Zweifelsfällen
// antwortet, weiß der Nachbau nicht. Alle Namen, Nummern und Vereine sind
// erfunden.
//
// Nur Fassung 2.0: Ohne Level-2-Medientyp in Accept bzw. Content-Type antwortet
// er mit 406.
#pragma once

#include "http/httpserver.h"

#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QUrlQuery>

#include <functional>
#include <optional>

namespace tz {

class EsvAttrappe {
public:
    EsvAttrappe(const QByteArray &benutzer, const QByteArray &kennwort, const QByteArray &token);
    bool starte(quint16 port = 0);
    quint16 port() const { return m_http.port(); }
    QString basis() const { return QStringLiteral("http://localhost:%1").arg(port()); }

    // Feste Kennungen der erfundenen Daten
    static constexpr int kVeranstaltung = 4711;
    static constexpr int kTurnierStandard = 9001, kTurnierLatein = 9002, kTurnierFormation = 9003;
    // JMC (Formation, Solo, Duo) und ein Mannschaftswettbewerb, den der Import nicht übernimmt.
    static constexpr int kTurnierJmcFormation = 9004, kTurnierJmcSolo = 9005, kTurnierJmcDuo = 9006, kTurnierMannschaft = 9007;

    // Vorlagen für `ersatz`: die erfundenen Antworten, zum Ändern
    static QJsonObject vorlageVeranstaltung();
    static QJsonObject vorlageStartliste();

    // Stellschrauben
    QString fehlertextFuer403;  // nicht leer: Wortlaut bei 403 (das Arbeitssystem: „Kein gültiges API-Token“)
    bool lehneJahrAb = false;   // Lizenzträger mit Jahr im Pfad: 400 (wie das Testsystem, docs/schnittstelle-esv.md 9.3)
    int antworteMit = 0;        // > 0: jede Anfrage mit diesem Code (z. B. 602, 610, 500)
    bool leiteWeiter = false;   // 307 auf /api/v1/fremd
    bool fehlerImRumpf = false; // Schreibzugriffe: HTTP 200, der Code 604 steht nur im Antwortobjekt
    std::optional<QByteArray> schreibantwort; // Schreibzugriffe: HTTP 200 mit genau diesem Rumpf
    QMap<QByteArray, QByteArray> ersatz; // Medienname („startliste“, „veranstaltung“ …; „starterliste“: Liste für Nachmeldungen) → JSON statt der erfundenen Daten

    // Startaufstellung (docs/schnittstelle-esv.md 9.5c): Team kTeamFormation, Turnier kTurnierFormation.
    static constexpr int kTeamFormation = 80001;
    int startkarte = 3;                 // aktuelle Version
    int startkarteGenuegt = 2;          // ab dieser Version standen alle Aufgestellten schon darauf
    int aufstellungVersion = 2;         // 0 = das Team hat keine gespeichert
    QStringList einsatz{QStringLiteral("DE300000000"), QStringLiteral("DE300000001")}, ersatzleute{QStringLiteral("DE300000003")};
    QStringList gelesen;                // Rundenkürzel, die als gelesen vermerkt wurden
    QStringList abfragen;               // Teil nach dem „?“, wie er ankam (entschlüsselt)
    QByteArray xToken;                  // Kopf X-Token der letzten Anfrage

    // Beobachtet
    QStringList anfragen;       // „GET /api/v1/…“, in der Reihenfolge des Eingangs
    QList<QByteArray> userAgents;
    int fremd = 0;              // Aufrufe des Weiterleitungsziels
    QByteArray rumpf;           // Rumpf des letzten Schreibzugriffs
    QByteArray inhaltstyp;      // dessen Content-Type
    QByteArray annehmen;        // Accept der letzten Anfrage
    int endergebnisse = 0;      // Uploads, die als Endergebnis galten

private:
    std::optional<HttpAntwort> vorab(const QString &zeile, const HttpAnfrage &a, const QByteArray &name, bool schreiben);
    HttpAntwort daten(const QByteArray &name, const QByteArray &json) const;
    HttpAntwort startaufstellung(int turnier, int team, const QUrlQuery &q);
    HttpAntwort ranglisten(const QString &stichtag, const QString &ids, const HttpAnfrage &a);
    HttpAntwort funktionaer(const QString &id, const QString &jahr, const HttpAnfrage &a);
    HttpAntwort funktionaere(const QString &jahr, const HttpAnfrage &a);
    HttpAntwort aufstiegstabelle(const QString &art, int jahr, const HttpAnfrage &a);
    HttpAntwort schreibe(const QString &zeile, const HttpAnfrage &a, const QByteArray &name, int turnier,
                         const std::function<std::optional<HttpAntwort>()> &pruefe);

    template <typename F> void get(const QString &pfad, F handler) { m_http.route(QStringLiteral("/api/v1") + pfad, HttpMethode::Get, handler); }
    template <typename F> void post(const QString &pfad, F handler) { m_http.route(QStringLiteral("/api/v1") + pfad, HttpMethode::Post, handler); }
    void veranstaltungsrouten(); // und Startlisten
    void ranglistenrouten();
    void funktionaersrouten(); // und Aufstiegstabellen
    void schreibrouten();

    HttpServer m_http;
    QByteArray m_anmeldung, m_token;
};

} // namespace tz
