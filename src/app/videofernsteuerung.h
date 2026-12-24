// Fernsteuerung der Videoausgabe über HTTP, gedacht für das Elgato Stream Deck
// (Aktion „Website“ mit GET im Hintergrund) und ähnliche Steuerpulte.
// Beschreibung der Adressen: docs/videoausgabe.md.
//
// Sicherheit: erreichbar nur vom eigenen Rechner (127.0.0.1), auf ausdrücklichen
// Wunsch auch aus dem Netz der Produktion, und immer nur mit dem
// Schlüssel in der Adresse; sonst könnte jede im Browser geöffnete Webseite
// Einblendungen auslösen. Alle Sperren gegen vorzeitige Veröffentlichung gelten
// unverändert, denn gesendet wird über VideoSteuerung::sende(). Ergebnis,
// Wertung und Siegerehrung brauchen zusätzlich die Freigabe im Steuerfenster.
#pragma once

#include <QHttpServer>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrlQuery>

#include <utility>

class QTcpServer;

namespace tz {

class VideoSteuerung;

class VideoFernsteuerung : public QObject {
    Q_OBJECT
public:
    static constexpr quint16 kPort = 8790;

    VideoFernsteuerung(VideoSteuerung &steuerung, QString schluessel, QObject *eltern = nullptr);

    // Fester Port, damit die Tasten am Stream Deck gültig bleiben (0 = frei wählen,
    // für Prüfungen). false: Port belegt.
    // `netz`: auch von anderen Rechnern erreichbar, sonst nur von diesem.
    bool starte(quint16 port = kPort, bool netz = false);
    quint16 port() const { return m_port; }

    struct Antwort {
        int status = 200;
        QJsonObject inhalt;
    };
    // Ein Befehl ohne Netz, z. B. {"umschalten", "paar"}.
    Antwort fuehreAus(const QStringList &befehl, const QUrlQuery &angaben = {});

    // Beschriftung und Adresse je Taste, für die Liste im Steuerfenster.
    QList<std::pair<QString, QString>> adressen() const;
    static QString neuerSchluessel();
    // Senden nur bei laufender Ausgabe (Vorgabe); aus nur für Prüfungen.
    void fordereAusgabe(bool an) { m_ausgabeNoetig = an; }

private:
    QJsonObject stand() const;

    VideoSteuerung &m_steuerung;
    QString m_schluessel;
    QHttpServer m_http;
    QTcpServer *m_tcp = nullptr;
    quint16 m_port = 0;
    bool m_ausgabeNoetig = true;
    bool m_netz = false;
};

} // namespace tz
