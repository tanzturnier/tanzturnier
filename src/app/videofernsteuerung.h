// Fernsteuerung der Videoausgabe über HTTP, gedacht für das Elgato Stream Deck
// (Aktion „Website“ mit GET im Hintergrund) und ähnliche Steuerpulte.
// Beschreibung der Adressen: docs/videoausgabe.md.
//
// Sicherheit: erreichbar nur vom eigenen Rechner (127.0.0.1), auf ausdrücklichen
// Wunsch auch aus dem Netz der Produktion, und immer nur mit dem
// Schlüssel in der Adresse; sonst könnte jede im Browser geöffnete Webseite
// Einblendungen auslösen. Alle Sperren gegen vorzeitige Veröffentlichung gelten
// unverändert, denn gesendet wird über VideoSteuerung::sende(). Ergebnis,
// Wertung und Siegerehrung brauchen zusätzlich die Freigabe im Steuerfenster oder,
// wenn dort erlaubt, die Rückfrage auf der Bedienseite.
#pragma once

#include "http/httpserver.h"

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrlQuery>

#include <optional>
#include <utility>

namespace tz {

enum class Videobild;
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
    // Bedienung im Browser mit Vorschau und Sendebild (web/bedienen.html).
    QString seitenadresse() const;
    // Darf die Bedienseite nach Rückfrage Ergebnisse freigeben? Vorgabe nein. Nur mit der Marke
    // aus dem Stand der Seite, eine feste Taste am Stream Deck kann es deshalb nie.
    void erlaubeFreigabe(bool an) { m_freigabeErlaubt = an; }
    // Senden nur bei laufender Ausgabe (Vorgabe); aus nur für Prüfungen.
    void fordereAusgabe(bool an) { m_ausgabeNoetig = an; }

private:
    QJsonObject stand() const;
    QJsonObject seitenstand() const; // stand() und alles, was die Bedienseite sonst zeigt
    QString basis() const;
    // `seite`: Der Befehl kommt von der Bedienseite, sie bekommt den ganzen Stand.
    Antwort gut(bool seite) const;
    Antwort gehtNicht(bool seite, const QString &grund);
    Antwort sende(bool seite);
    Antwort einzelbefehl(const QString &was, const QUrlQuery &angaben, bool seite);
    Antwort sendeVorschau(const QString &was, const QUrlQuery &angaben, bool seite);
    Antwort pause(const QUrlQuery &angaben, bool seite);
    Antwort naechstes(const QString &womit, bool seite);
    std::optional<Antwort> schalte(const QString &was, const QString &womit, bool seite);
    Antwort bildbefehl(const QString &was, Videobild bild, bool seite);

    VideoSteuerung &m_steuerung;
    QString m_schluessel;
    HttpServer m_http;
    quint16 m_port = 0;
    bool m_ausgabeNoetig = true;
    bool m_netz = false;
    bool m_freigabeErlaubt = false;
};

} // namespace tz
