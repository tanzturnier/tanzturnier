// Eingebetteter Webserver: liefert die Veranstaltung an Tablets und Monitore
// im lokalen Netz (HTTP) und meldet Änderungen per WebSocket (Port + 1).
#pragma once

#include "http/httpserver.h"
#include "kern/checkin.h"
#include "kern/modell.h"
#include "server/checkinterminal.h"
#include "server/digidienst.h"
#include "server/digiverbindungen.h"
#include "server/leitungszugang.h"
#include "server/oeffentlichesergebnis.h"

#include <QByteArray>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QHash>
#include <QSet>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QWebSocketServer>

#include <functional>
#include <optional>

class QWebSocket;

namespace tz {

class Webserver : public QObject {
    Q_OBJECT
public:
    explicit Webserver(QObject *eltern = nullptr);
    ~Webserver() override;

    // Öffnet HTTP auf `port` und WebSocket auf `port + 1`. Scheitert eines
    // von beidem, bleibt nichts offen.
    bool starte(quint16 port);
    void stoppe();
    // Verschlüsselter Zugang für die Digi-App (HTTPS und WebSocket über TLS auf
    // dem Port danach), nach `starte`. `ordner`: Schlüssel und Zertifikat des
    // Rechners, wie im Mehrplatzbetrieb. false: Die App bleibt außen vor, der
    // Browserweg läuft weiter.
    bool starteApp(const QString &ordner, QString *fehler = nullptr);
    void setzeRechnername(const QString &n) { m_rechner = n; } // vor starteApp, sonst der Name des Rechners im Netz
    quint16 appPort() const { return m_http.tlsPort(); }
    DigiVerbindungen &verbindungen() { return m_verbindungen; }
    quint16 port() const { return m_port; }
    quint16 websocketPort() const { return m_port ? static_cast<quint16>(m_port + 1) : 0; }

    // Hält eine Kopie und benachrichtigt alle verbundenen WebSocket-Clients.
    void setzeVeranstaltung(const Veranstaltung &v);

    // Lebenszeichen an alle WebSocket-Clients, damit ein lautlos abgerissenes WLAN auffällt (MT3-2).
    void setzePulsMs(int ms) { m_puls.start(ms); }

    // Digitale Wertung (Geräte der Wertungsrichter, /digi und /api/digi/v1/…).
    DigiDienst &digi() { return m_digi; }
    const DigiDienst &digi() const { return m_digi; }

    // Werten im Browser über das unverschlüsselte HTTP. Aus: Nur die Digi-App
    // (TLS) wertet noch; die Geräteschnittstelle antwortet sonst 403 `nur_app`.
    // Beim Ausschalten enden die Sitzungen im Browser.
    void setzeBrowserwertung(bool an);
    bool browserwertung() const { return m_browserwertung; }
    int browserDigis() const; // Sitzungen, die zuletzt über den Browserweg Kontakt hatten
    int gegenstellen() const { return static_cast<int>(m_clients.size()); } // Monitore und Tablets mit offener Verbindung

    // Zugang der Turnierleitung zur Tablet-Seite (Kopplungscode, Sitzungen).
    Leitungszugang &leitung() { return m_leitung; }

    // Self-Service-Check-in (/checkin, docs/checkin-terminal.md): eigene Kopplung,
    // damit ein Terminal nie Wertungen lesen kann.
    Leitungszugang &terminals() { return m_terminals; }
    void setzeTerminal(const Terminaleinstellung &e) { m_terminal = e; }
    const Terminaleinstellung &terminal() const { return m_terminal; }
    // Terminals mit Kontakt in der letzten Minute. Sie fragen nur über HTTP an, in gegenstellen() stehen sie nicht (R4-DB-1).
    int checkinTerminals() const;
    // Anwesenheit vom Tablet der Turnierleitung setzen (docs/tablet-turnierleitung.md);
    // aus, bis es am Turnierrechner eingeschaltet wird. Gebucht wird über `bucheCheckin`.
    void setzeTabletAnwesenheit(bool an);
    bool tabletAnwesenheit() const { return m_tabletAnwesenheit; }
    // Bucht am Hauptrechner. Rückgabe: Grund der Ablehnung, leer = gebucht.
    // Nicht gesetzt = hier kann niemand einchecken.
    std::function<QString(const Checkinbuchung &)> bucheCheckin;

    // Digi-App für Android zum Weitergeben an die Digis (docs/digi-app.md „Updates“).
    // Nicht gesetzt oder leer = hier gibt es keine.
    struct AppPaket {
        QString version, pfad;
        QByteArray sha256; // 32 Byte
    };
    static constexpr qint64 kAppStueck = 128 * 1024; // je Abruf, das Digi holt eins je Sekunde
    std::function<std::optional<AppPaket>()> digiApp;

    // Logo und Sponsoren der Zeitplan-Displays, fertig gelesen (nur PNG, JPEG,
    // GIF, WebP; sonst bleibt der Platz leer). Gelten bis zum nächsten Aufruf.
    void setzeAnzeigebilder(const QByteArray &logo, const QList<QByteArray> &sponsoren);

    // „Läuft jetzt“ und „Start zurücknehmen“ vom Tablet der Turnierleitung.
    // Rückgabe: Grund der Ablehnung, leer = ausgeführt. Nicht gesetzt = nur Anzeige.
    std::function<QString(int positionId, bool zurueck)> starteBlock;

    // Fingerabdruck des Zertifikats, daran erkennt die Digi-App den Rechner.
    QString kennung() const { return m_kennung; }

    // "de"/"en": Sprache des Programms, Vorgabe für die Verwaltungsseite der Digis.
    void setzeSprache(const QString &kennung) { m_sprache = kennung; }

    void setzeUhr(std::function<QDateTime()> f) { m_uhr = std::move(f); } // Tests, Beispielbilder

private:
    QString jetzt() const; // ISO 8601, Ortszeit
    std::string heute() const; // ISO 8601; am Terminal nur heute, nicht wie am Tablet der nächste Turniertag: Dort wird gebucht
    void routenZeitplan();
    void neueVerbindung();
    void routenAnzeige();
    void routenDigi();
    void routenDigiGeraet();
    void routenDigiApp();
    void routenDigiVerwaltung();
    void routenLeitung();
    void routenTerminal();
    void routenKopplung(const QString &pfad, Leitungszugang &zugang);
    // Ohne Browserweg nur verschlüsselt: PINs, Sitzungen und Wertungen sollen
    // dann nicht mehr offen durchs WLAN gehen.
    bool nurApp(const HttpAnfrage &a) const;
    HttpAntwort monitorantwort(const HttpAnfrage &a) const;
    HttpAntwort digiAuftrag(const HttpAnfrage &a);
    HttpAntwort nimmGeraeteprotokoll(const HttpAnfrage &a);
    HttpAntwort digiStatus(const HttpAnfrage &a) const;
    HttpAntwort digiPins(const HttpAnfrage &a);
    HttpAntwort digiFreigabe(const HttpAnfrage &a);
    HttpAntwort digiEntsperren(const HttpAnfrage &a);
    HttpAntwort leitungTurnierantwort(int id, const HttpAnfrage &a);
    HttpAntwort leitungTeilantwort(int id, const QString &teil, const HttpAnfrage &a);
    HttpAntwort bucheAnwesenheit(const HttpAnfrage &a);
    HttpAntwort terminalSuchen(const HttpAnfrage &a);
    HttpAntwort terminalEinchecken(const HttpAnfrage &a);
    HttpAntwort digiAppAngaben() const;
    HttpAntwort digiAppStueck(const QString &version, int stueck) const;
    void sendeAnAlle(const QString &nachricht);

    Veranstaltung m_veranstaltung;
    DigiDienst m_digi;
    DigiVerbindungen m_verbindungen{m_digi};
    bool m_browserwertung = true;
    QHash<QString, QDeadlineTimer> m_browserSitzungen; // Kennung → gilt so lange als verbunden
    QHash<QString, QDeadlineTimer> m_geraeteprotokolle; // Adresse → so lange kein weiteres annehmen
    Leitungszugang m_leitung;
    Leitungszugang m_terminals;
    Terminaleinstellung m_terminal;
    bool m_tabletAnwesenheit = false;
    // Sitzung → Paare der letzten Suche. Nur sie darf das Terminal zeigen und
    // einchecken, sonst ließen sich an der Suche vorbei alle Nummern abfragen.
    QHash<QString, QSet<int>> m_terminalGefunden;
    HttpServer m_http;
    QWebSocketServer m_ws;
    QList<QWebSocket *> m_clients;
    QTimer m_puls;
    QByteArray m_logo;
    QList<QByteArray> m_sponsoren;
    std::function<QDateTime()> m_uhr;
    QString m_sprache = QStringLiteral("de");
    QString m_kennung, m_rechner;
    quint16 m_port = 0;
};

} // namespace tz
