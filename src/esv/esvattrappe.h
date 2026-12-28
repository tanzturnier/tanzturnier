// Nachbau der ESV-Schnittstelle „Turnierprogramme“ für Tests und zum
// Ausprobieren ohne Kennschlüssel (esv_testserver). Bildet nur ab, was die
// Doku 1.6.2 und 2.0.0-wip sagt; wie die echte ESV in Zweifelsfällen
// antwortet, weiß der Nachbau nicht. Alle Namen, Nummern und Vereine sind
// erfunden.
//
// Level: Wer im Kopf Accept bzw. Content-Type einen Level-2-Medientyp nennt,
// bekommt bzw. liefert Level 2 (mit Formation, Trainer, Aufstellung, Jahr bei
// Funktionären); sonst Level 1 wie 1.6.2.
#pragma once

#include "http/httpserver.h"

#include <QJsonObject>
#include <QMap>
#include <QStringList>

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
    // Nur Level 2: JMC (Formation, Solo, Duo) und ein Mannschaftswettbewerb, den der Import nicht übernimmt.
    static constexpr int kTurnierJmcFormation = 9004, kTurnierJmcSolo = 9005, kTurnierJmcDuo = 9006, kTurnierMannschaft = 9007;

    // Stellschrauben
    QString fehlertextFuer403;  // nicht leer: Wortlaut bei 403 (das Arbeitssystem: „Kein gültiges API-Token“)
    int antworteMit = 0;        // > 0: jede Anfrage mit diesem Code (z. B. 602, 610, 500)
    bool leiteWeiter = false;   // 307 auf /api/v1/fremd
    bool fehlerImRumpf = false; // Schreibzugriffe: HTTP 200, der Code 604 steht nur im Antwortobjekt
    bool nurLevel1 = false;     // Level-2-Medientypen werden mit 406 abgelehnt
    QMap<QByteArray, QByteArray> ersatz; // Medienname („startliste“, „veranstaltung“ …) → JSON statt der erfundenen Daten

    // Startaufstellung (Level 2; docs/schnittstelle-esv.md 9.5c): Team kTeamFormation, Turnier kTurnierFormation.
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
    QByteArray pruefsumme;      // dessen X-DTV-Pruefsumme
    QByteArray annehmen;        // Accept der letzten Anfrage
    int endergebnisse = 0;      // Uploads, die als Endergebnis galten

private:
    std::optional<HttpAntwort> vorab(const QString &zeile, const HttpAnfrage &a, const QByteArray &name, bool schreiben, bool *level2);
    HttpAntwort daten(const QByteArray &name, bool level2, const QByteArray &json) const;

    HttpServer m_http;
    QByteArray m_anmeldung, m_token;
};

} // namespace tz
