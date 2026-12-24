// Schickt den Zeitplan an das Online-Tool (Phase 2, docs/online-tool.md).
//
// Immer der ganze Stand, nie einzelne Änderungen: Geht etwas verloren, stimmt
// nach der nächsten Übertragung alles wieder. Es läuft höchstens eine
// Übertragung; Änderungen in der Zwischenzeit gehen danach als ein Stand
// hinaus. Alles läuft asynchron im Thread der Oberfläche (Qt Network), der
// Turnierablauf wartet nie.
//
// Fehler: Netz weg, Zeitüberschreitung, 429 und 5xx werden mit wachsendem
// Abstand wiederholt, der Rest erst nach einer Änderung von Plan oder
// Einstellungen. Weiterleitungen werden nicht befolgt, sie könnten den
// Zugangsschlüssel an einen fremden Server tragen.
#pragma once

#include "kern/modell.h"

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <functional>

class QNetworkReply;

namespace tz {

struct OnlineZugang {
    bool an = false;
    QString adresse;   // wie eingegeben, z. B. „https://plan.example.org“
    QString schluessel; // nie speichern außer im Geheimspeicher, nie anzeigen
};

// Vollständige Adresse des Aufrufs; ungültig mit Grund. Verlangt https, http
// nur auf diesem Rechner (Testserver).
QUrl onlineAdresse(const QString &eingabe, QString *grund = nullptr);

class OnlineSender : public QObject {
    Q_OBJECT
public:
    enum class Stand { Aus, Wartet, Uebertraegt, Aktuell, Fehler };

    // `v` muss länger leben als dieses Objekt.
    explicit OnlineSender(const Veranstaltung &v, QObject *eltern = nullptr);
    ~OnlineSender() override;

    // Andere Veranstaltung oder neue Einstellungen: Laufendes verfällt. Gilt nur
    // für die Veranstaltung, die gerade offen ist (Kennung).
    void setzeZugang(const OnlineZugang &z);
    // Der Stand könnte neu sein; übertragen wird kurz darauf und nur Neues.
    void aenderung();
    // Fragt, zu welcher Veranstaltung der Schlüssel gehört; Antwort über geprueft().
    void pruefeVerbindung(const OnlineZugang &z);

    Stand stand() const { return m_stand; }
    QString text() const { return m_text; } // Satz zum Stand
    QDateTime zuletzt() const { return m_zuletzt; }

    void setzeErlaubnis(std::function<bool()> f) { m_erlaubt = std::move(f); } // nur der Hauptrechner sendet
    void setzeUhr(std::function<QDateTime()> f) { m_uhr = std::move(f); }       // Tests
    void setzeAbstaende(int sammeln, const QList<int> &wiederholen);             // Tests, ms

signals:
    void standGeaendert();
    void geprueft(bool ok, const QString &text);

private:
    void uebertrage();
    void fertig(QNetworkReply *a, const QByteArray &inhalt);
    void melde(Stand s, const QString &text);
    QNetworkRequest anfrage(const QUrl &url, const QString &schluessel) const;

    const Veranstaltung &m_v;
    QNetworkAccessManager m_netz;
    OnlineZugang m_zugang;
    std::string m_kennung; // Veranstaltung, zu der m_zugang gehört
    QPointer<QNetworkReply> m_laufend, m_pruefung;
    QByteArray m_bestaetigt, m_abgelehnt; // zuletzt angenommener bzw. abgewiesener Inhalt
    QTimer m_sammeln, m_wiederholen, m_minute;
    QList<int> m_abstaende{5000, 15000, 30000, 60000};
    int m_versuche = 0;
    Stand m_stand = Stand::Aus;
    QString m_text;
    QDateTime m_zuletzt;
    std::function<bool()> m_erlaubt;
    std::function<QDateTime()> m_uhr;
};

} // namespace tz
