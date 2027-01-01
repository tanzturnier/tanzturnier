#include "webserver.h"

#include "diagnose/flugschreiber.h"
#include "kern/paarsperre.h"
#include "kern/qsatz.h"
#include "kern/stammdaten.h"

#include "daten/speicher.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/regelfassung.h"
#include "kern/skating.h"
#include "kern/verfahren.h"
#include "netz/identitaet.h"
#include "server/antwortsprache.h"
#include "server/leitungsdaten.h"
#include "server/monitorfolge.h"
#include "server/digifilm.h"
#include "server/qr/qrcode.h"
#include "server/zeitplananzeige.h"

#include <algorithm>
#include <QDate>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QHostAddress>
#include <QJsonDocument>
#include <QNetworkProxy>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QSysInfo>
#include <QUrl>
#include <QUrlQuery>
#include <QWebSocket>

namespace tz {

namespace {

// Ereigniskanal der Anzeigen. Jede Verbindung kostet einen Deskriptor, gehen sie aus, stürzt das Programm ab.
// Weniger als bei HTTP: Eine Anzeige hält hier nur eine. Hinter einer Adresse können viele Tablets stehen.
constexpr int kEreigniskanaele = 256;
constexpr int kEreigniskanaeleJeAdresse = 128;
constexpr quint64 kEreignisBytes = 1024; // Anzeigen hören nur zu

// Monitor, Tablet und Verwaltung fragen mit ?sprache=en (docs/mehrsprachigkeit.md).
bool aufEnglisch(const HttpAnfrage &a)
{
    return a.query().queryItemValue(QStringLiteral("sprache")) == QLatin1String("en");
}

HttpAntwort antwortFuer(const HttpAnfrage &a, const QJsonObject &o,
                                HttpStatus status = HttpStatus::Ok)
{
    return HttpAntwort(aufEnglisch(a) ? englischeAntwort(o) : o, status);
}

} // namespace

Webserver::Webserver(QObject *eltern)
    : QObject(eltern)
    , m_ws(QStringLiteral("Tanzturnier"), QWebSocketServer::NonSecureMode)
{
    m_http.setParent(this);
    m_ws.setParent(this);
    m_ws.setProxy(QNetworkProxy::NoProxy); // wie HttpServer::oeffne
    m_ws.setMaxPendingConnections(64);
    m_ws.setHandshakeTimeout(3000);

    // Die Rückrufe halten nur `this`; die Veranstaltung wird bei jeder
    // Anfrage aus dem Mitglied gelesen, nicht als Zeiger gemerkt.
    // Feste Routen, nur GET; Dateien kommen ausschließlich aus der Ressource.
    const auto datei = [](const char *pfad, const char *typ) {
        QFile f(QString::fromLatin1(":/web/") + QLatin1String(pfad));
        const QByteArray inhalt = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        return HttpAntwort(typ, inhalt, inhalt.isEmpty() ? HttpStatus::NotFound
                                                                 : HttpStatus::Ok);
    };
    const auto html = "text/html; charset=utf-8";
    m_http.route(QStringLiteral("/"), HttpMethode::Get, [=] { return datei("index.html", html); });
    m_http.route(QStringLiteral("/monitor"), HttpMethode::Get, [=] { return datei("monitor.html", html); });
    m_http.route(QStringLiteral("/tablet"), HttpMethode::Get, [=] { return datei("tablet.html", html); });
    m_http.route(QStringLiteral("/app.css"), HttpMethode::Get,
                 [=] { return datei("app.css", "text/css; charset=utf-8"); });
    m_http.route(QStringLiteral("/app.js"), HttpMethode::Get,
                 [=] { return datei("app.js", "text/javascript; charset=utf-8"); });
    m_http.route(QStringLiteral("/flaggen/GER.png"), HttpMethode::Get, [=] { return datei("flaggen/GER.png", "image/png"); });
    m_http.route(QStringLiteral("/flaggen/GBR.png"), HttpMethode::Get, [=] { return datei("flaggen/GBR.png", "image/png"); });
    m_http.route(QStringLiteral("/zeitplan.js"), HttpMethode::Get,
                 [=] { return datei("zeitplan.js", "text/javascript; charset=utf-8"); });
    m_http.route(QStringLiteral("/api/info"), HttpMethode::Get, [this] {
        return HttpAntwort(QJsonObject{{"websocketPort", int(websocketPort())},
                                               {"sprache", QString::fromStdString(grundsprache(m_veranstaltung))}});
    });
    m_http.route(QStringLiteral("/api/turnier/<arg>/ergebnis"), HttpMethode::Get,
                 [this](int id, const HttpAnfrage &a) {
                     for (const Turnier &t : m_veranstaltung.turniere)
                         if (t.id == id)
                             return antwortFuer(a, oeffentlichesErgebnis(m_veranstaltung, t, aufEnglisch(a)));
                     return HttpAntwort(HttpStatus::NotFound);
                 });
    // Saalmonitor (Rotation): nur die angezeigten Bildschirme, siehe monitorfolge.h.
    m_http.route(QStringLiteral("/api/monitor"), HttpMethode::Get, [this](const HttpAnfrage &a) {
        Monitorauswahl wahl = monitorauswahlAus(a.query());
        wahl.englisch = aufEnglisch(a);
        const Monitorfolge f = monitorfolge(m_veranstaltung, wahl, jetzt().toStdString());
        QJsonObject o = monitorJson(f);
        o["version"] = monitorVersion(f);
        // R2-MOD-3: Ohne gewählte Sprache sind die Bildschirme der WDSF-Turniere englisch.
        if (!a.query().hasQueryItem(QStringLiteral("sprache"))
            && std::any_of(f.bildschirme.begin(), f.bildschirme.end(), [](const Bildschirm &b) { return b.englisch; })) {
            wahl.englisch = true;
            const QJsonArray en = englischeAntwort(monitorJson(monitorfolge(m_veranstaltung, wahl, jetzt().toStdString())))["bildschirme"].toArray();
            QJsonArray liste = o["bildschirme"].toArray();
            for (int i = 0; i < liste.size() && i < en.size(); ++i)
                if (f.bildschirme[static_cast<std::size_t>(i)].englisch) {
                    QJsonObject b = en[i].toObject();
                    b["sprache"] = QStringLiteral("en");
                    liste[i] = b;
                }
            o["bildschirme"] = liste;
        }
        return antwortFuer(a, o);
    });
    m_http.setzeStandardkopf("X-Content-Type-Options", "nosniff");
    m_http.setzeStandardkopf("Cache-Control", "no-store");
    m_http.route(QStringLiteral("/api/veranstaltung"), HttpMethode::Get, [this](const HttpAnfrage &a) {
        // Nur Öffentliches (leitungsdaten.h); Wertungen und Weiteres über /api/leitung/….
        return antwortFuer(a, oeffentlicheVeranstaltung(m_veranstaltung));
    });

    connect(&m_ws, &QWebSocketServer::newConnection, this, &Webserver::neueVerbindung);
    connect(&m_puls, &QTimer::timeout, this, [this] { sendeAnAlle(QStringLiteral("{\"ereignis\":\"puls\"}")); });
    m_puls.start(5000);

    routenDigi();
    routenLeitung();
    routenTerminal();
    routenZeitplan();
    m_leitung.setParent(this);
    m_terminals.setParent(this);
    m_terminals.setzeBisVeranstaltungsende(true);
    // Widerruf in der App: Tablets laden neu und fallen ohne Sitzung zur Code-Eingabe zurück.
    connect(&m_leitung, &Leitungszugang::geaendert, this,
            [this] { sendeAnAlle(QStringLiteral("{\"ereignis\":\"leitung\"}")); });
    m_digi.setParent(this); // sein Status geht nie über diesen WebSocket: Er steht jedem im Netz offen
}

Webserver::~Webserver()
{
    stoppe();
}

bool Webserver::starte(quint16 port)
{
    // Port 0 (Prüfungen): Der nächste nach dem freien kann belegt sein, dann ein anderes Paar.
    for (int versuch = port == 0 ? 20 : 1; versuch > 0; --versuch) {
        stoppe();
        if (!m_http.oeffne(QHostAddress::Any, port))
            return false;
        m_port = m_http.port();
        if (m_ws.listen(QHostAddress::Any, static_cast<quint16>(m_port + 1)))
            return true;
    }
    stoppe();
    return false;
}

bool Webserver::starteApp(const QString &ordner, QString *fehler)
{
    const QString rechner = !m_rechner.isEmpty() ? m_rechner : QSysInfo::machineHostName().section(QLatin1Char('.'), 0, 0);
    const auto ich = netz::identitaetLadenOderErzeugen(ordner, rechner, fehler);
    if (!ich)
        return false;
    QSslConfiguration tls = QSslConfiguration::defaultConfiguration();
    tls.setProtocol(QSsl::TlsV1_2OrLater);
    tls.setPeerVerifyMode(QSslSocket::VerifyNone); // die Digis weisen sich über Schein und Sitzung aus
    tls.setLocalCertificate(ich->zertifikat);
    tls.setPrivateKey(ich->schluessel);
    m_kennung = ich->fingerabdruck();
    // Feste Ports statt freier: Die Wertungsseite hält Ungesendetes im Speicher
    // ihres Ursprungs, nach einem Neustart muss sie es wiederfinden.
    for (int i = 0; i < 20; ++i) {
        const int port = m_port + 100 + 2 * i;
        if (port > 65534)
            break;
        if (!m_http.oeffneTls(QHostAddress::Any, static_cast<quint16>(port), tls))
            continue;
        if (m_verbindungen.starte(static_cast<quint16>(port + 1), tls, m_kennung, rechner)) {
            m_digi.setzeRechnerkennung(m_kennung);
            return true;
        }
        m_http.schliesseTls();
    }
    if (fehler)
        *fehler = QSATZ("Kein freier Port für die Digi-App.");
    return false;
}

void Webserver::stoppe()
{
    m_verbindungen.stoppe();
    m_ws.close();
    for (QWebSocket *c : std::as_const(m_clients)) {
        c->disconnect(this);
        c->close();
        c->deleteLater();
    }
    m_clients.clear();
    m_http.schliesse();
    m_port = 0;
}

void Webserver::setzeVeranstaltung(const Veranstaltung &v)
{
    m_veranstaltung = v;
    m_leitung.setzeVeranstaltung(v);
    m_terminals.setzeVeranstaltung(v);
    sendeAnAlle(QStringLiteral("{\"ereignis\":\"geaendert\"}"));
    m_digi.setzeVeranstaltung(v);
}

void Webserver::sendeAnAlle(const QString &nachricht)
{
    for (QWebSocket *c : std::as_const(m_clients))
        c->sendTextMessage(nachricht);
}

void Webserver::neueVerbindung()
{
    while (QWebSocket *c = m_ws.nextPendingConnection()) {
        const auto vonDort = std::count_if(m_clients.cbegin(), m_clients.cend(), [c](const QWebSocket *x) { return x->peerAddress() == c->peerAddress(); });
        if (m_clients.size() >= kEreigniskanaele || vonDort >= kEreigniskanaeleJeAdresse) {
            c->abort();
            c->deleteLater();
            continue;
        }
        c->setMaxAllowedIncomingFrameSize(kEreignisBytes);
        c->setMaxAllowedIncomingMessageSize(kEreignisBytes);
        m_clients.append(c);
        connect(c, &QWebSocket::disconnected, this, [this, c] {
            m_clients.removeAll(c);
            c->deleteLater();
        });
    }
}

QJsonObject oeffentlichesErgebnis(const Veranstaltung &alle, const Turnier &dieses, bool englisch)
{
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    const Turnier &gefragt = fassung.turnier(dieses);
    // Kombiniertes Turnier: getanzt und gewertet wird im führenden, gezeigt
    // werden nur die Starter und Plätze des gefragten Turniers (F I 7.1.10).
    const Turnier *fuehrend = fuehrendesTurnier(v, gefragt);
    const Turnier &t = fuehrend ? *fuehrend : gefragt;
    QJsonObject o{{"turnier", gefragt.id}, {"titel", QString::fromStdString(gefragt.titel)}, {"vollstaendig", false},
                  {"taenze", QJsonArray()}, {"starter", QJsonArray()}};
    // Öffentlich erst nach Abschluss des Turniers (wie der Saalmonitor);
    // die Vollständigkeit prüft der Rest dieser Funktion.
    if (!turnierAbgeschlossen(t))
        return o;
    // Platzierungsrunde des Turniers (kern/verfahren.h).
    const Runde *runde = platzierungsrunde(t);
    QJsonArray taenze, kurz; // Kurzzeichen für die Spalten am Bildschirm
    for (const auto &tanz : runde ? effektiveTaenze(t, *runde) : t.taenze) {
        taenze.append(QString::fromStdString(tanz));
        const std::string k = englisch ? englischesTanzkuerzel(tanz) : tanzkuerzel(tanz);
        kurz.append(QString::fromStdString(k.empty() ? tanz : k));
    }
    o["taenze"] = taenze;
    o["taenzeKurz"] = kurz;
    if (!runde || !ergebnisFreigegeben(t))
        return o;

    // Tanzwerte aus der Runde wie Druck, HTML und ESV (mit Lifts und Ausfällen),
    // absolute Wertung als Punkte. Nur Summen, keine Einzelwertungen.
    const Rundenergebnis rg = werteRunde(t, *runde);
    if (!rg.vollstaendig || !rg.auswertbar)
        return o;
    const std::size_t n = runde->startnummern.size();
    const bool ajs = erfassungsart(*runde) == Erfassungsart::AjsWerte;
    const AjsAuswertung punkte = ajs ? werteAjsRunde(t, *runde) : AjsAuswertung();
    // AJS 24: Im Finale zählen Plätze nach dem Skatingsystem, Punkte gibt es dort nicht.
    const bool ajsPlaetze = ajs && punkte.art == AjsErgebnisart::Plaetze;
    const Endergebnis erg = ajs ? Endergebnis() : werteEndrundeImTurnier(t, *runde).ergebnis;
    if ((ajs ? punkte.paare.size() : erg.plaetze.size()) != n)
        return o;

    // Platz und Reihenfolge aus dem Gesamtergebnis wie Saalmonitor und
    // Ergebnisliste: Dort sind Disqualifikation (je Regelwerk ohne Platz,
    // Letzter der Runde oder aufgerückt) und Stichrunden eingearbeitet.
    const auto q = [](const std::string &s) { return QString::fromStdString(s); };
    QJsonArray starter;
    const Gesamtergebnis gesamt = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
    std::vector<Teilzeile> eigene;
    if (istSichtung(t)) { // Nur Klassen: Punkte und Plätze sind Rechenwerte und bleiben intern (TAF F.2.8.10, D.9.2)
        const std::map<int, std::string> klassen = sichtungsklassen(t);
        for (const Ergebniszeile &e : nachKlassen(t, gesamt).zeilen) {
            const auto k = klassen.find(e.startnummer);
            QJsonObject z{{"startnummer", e.startnummer}, {"klasse", k == klassen.end() ? QStringLiteral("–") : q(k->second)}};
            if (const Starter *s = starterMitNummer(v, t, e.startnummer)) {
                z["namen"] = q(anzeigename(*s));
                z["verein"] = q(s->verein.name);
            }
            starter.append(z);
        }
        o["art"] = QStringLiteral("sichtung");
        o["taenze"] = o["taenzeKurz"] = QJsonArray();
        o["starter"] = starter;
        o["vollstaendig"] = !starter.isEmpty();
        return o;
    }
    const std::vector<Teilergebnis> teile = vollstaendigeTeilergebnisse(v, t, gesamt);
    for (const Teilergebnis &te : teile)
        if (te.turnierId == gefragt.id)
            eigene = te.zeilen;
    for (const Ergebniszeile &e : gesamt.zeilen) {
        const auto teil = std::find_if(eigene.begin(), eigene.end(), [&](const Teilzeile &x) { return x.startnummer == e.startnummer; });
        if (!teile.empty() && teil == eigene.end())
            continue; // Starter des anderen Turniers
        const Platzbereich platz = teile.empty() ? e.platz : teil->turnier;
        const auto it = std::find(runde->startnummern.begin(), runde->startnummern.end(), e.startnummer);
        if (it == runde->startnummern.end())
            continue; // früher ausgeschieden
        const auto i = static_cast<std::size_t>(it - runde->startnummern.begin());
        QJsonObject z{{"startnummer", e.startnummer}, {"platzText", q(teile.empty() ? platzMitStatus(e) : teilplatzText(gesamt, *teil))},
                      {"disqualifiziert", e.status == Ergebnisstatus::Disqualifiziert}, {"geteilt", platz.geteilt()}};
        if (const Starter *s = starterMitNummer(v, t, e.startnummer)) {
            z["namen"] = q(anzeigename(*s));
            z["verein"] = q(s->verein.name);
        }
        if (!platz.ohnePlatz())
            z["platz"] = (platz.von + platz.bis) / 2.0;
        if (ajs && e.status == Ergebnisstatus::Disqualifiziert) {
            // Ohne Punkte: Nullen ab einem Tanz verrieten, wann es geschah.
        } else if (ajsPlaetze && punkte.paare[i].letzter) {
            // Vor der Endrunde zurückgezogen: letzter Platz, keine Tanzplätze.
        } else if (ajsPlaetze) {
            QJsonArray je;
            for (const AjsTanzergebnis &d : punkte.paare[i].taenze)
                je.append(d.tanzplatz);
            z["tanzplaetze"] = je;
            z["summe"] = punkte.paare[i].skating.summe;
            z["regel"] = punkte.paare[i].skating.regel;
        } else if (ajs) {
            QJsonArray je;
            for (const AjsTanzergebnis &d : punkte.paare[i].taenze)
                je.append(q(ajsPunkteText(d.summe)));
            z["tanzpunkte"] = je;
            z["punkte"] = q(ajsPunkteText(punkte.paare[i].gesamt));
        } else {
            QJsonArray je;
            for (const auto &tanz : erg.tanzplaetze)
                je.append(tanz[i]);
            z["tanzplaetze"] = je;
            z["summe"] = erg.plaetze[i].summe;
            z["regel"] = erg.plaetze[i].regel;
        }
        starter.append(z);
    }
    if (starter.isEmpty())
        return o;
    o["art"] = ajs && !ajsPlaetze ? QStringLiteral("absolut") : QStringLiteral("skating");
    if (!teile.empty())
        o["gemeinsam"] = true; // Tanzplätze und Summen gelten im gemeinsamen Feld
    o["starter"] = starter;
    o["vollstaendig"] = true;
    return o;
}


// --- Digitale Wertung ---------------------------------------------------------

namespace {

HttpAntwort jsonAntwort(const DigiDienst::Antwort &a)
{
    return HttpAntwort(a.inhalt, static_cast<HttpStatus>(a.status));
}

// Anmeldungen, Abgaben und alles Abgelehnte ins Protokoll; ohne Inhalte.
DigiDienst::Antwort vermerkt(const char *was, const HttpAnfrage &a, const DigiDienst::Antwort &e, bool immer)
{
    if (immer || e.status >= 400)
        Flugschreiber::vermerke(QStringLiteral("digis"),
                                QStringLiteral("%1 von %2%3: %4 %5").arg(QLatin1String(was), lesbareAdresse(a.remoteAddress()),
                                                                          a.verschluesselt() ? QStringLiteral(" (App)") : QStringLiteral(" (Browser)"))
                                    .arg(e.status).arg(e.inhalt["fehler"].toString()));
    return e;
}

HttpAntwort jsonFehler(HttpStatus status, const char *code)
{
    return HttpAntwort(QJsonObject{{"fehler", QString::fromLatin1(code)}}, status);
}

QString sitzungAus(const HttpAnfrage &anfrage)
{
    const QByteArray kopf = anfrage.value("Authorization");
    return kopf.startsWith("Bearer ") ? QString::fromLatin1(kopf.mid(7).trimmed()) : QString();
}

QJsonObject koerper(const HttpAnfrage &anfrage)
{
    return QJsonDocument::fromJson(anfrage.body()).object();
}

// Seite meldet sich alle 3 s; so lange nach dem letzten Kontakt gilt sie als verbunden.
constexpr int kBrowserKontaktMs = 30'000;

// Verwaltung nur vom Turnierrechner selbst; schreibende Aufrufe zusätzlich
// mit eigenem Kopf (erzwingt bei fremden Webseiten eine Vorabprüfung, die
// dieser Server nie beantwortet).
bool verwaltungErlaubt(const HttpAnfrage &anfrage, bool schreibend)
{
    if (!istLokaleAdresse(anfrage.remoteAddress()))
        return false;
    // Nur unter Adresse oder „localhost“: Eine fremde Webseite, die ihren Namen auf
    // diesen Rechner umbiegt (DNS-Rebinding), nennt im Kopf weiter ihren Namen.
    const QString host = QUrl(QStringLiteral("http://") + QString::fromLatin1(anfrage.value("Host"))).host();
    if (host != QLatin1String("localhost") && QHostAddress(host).isNull())
        return false;
    return !schreibend || anfrage.value("X-Tz-Verwaltung") == "1";
}

} // namespace

void Webserver::setzeBrowserwertung(bool an)
{
    if (m_browserwertung == an)
        return;
    m_browserwertung = an;
    if (!an) // ihre Kennungen gingen offen durchs WLAN und würden sonst auch über TLS noch gelten
        for (auto it = m_browserSitzungen.cbegin(); it != m_browserSitzungen.cend(); ++it)
            m_digi.abmelden(it.key());
    m_browserSitzungen.clear();
}

int Webserver::browserDigis() const
{
    return static_cast<int>(std::count_if(m_browserSitzungen.cbegin(), m_browserSitzungen.cend(),
                                          [](const QDeadlineTimer &t) { return !t.hasExpired(); }));
}

int Webserver::checkinTerminals() const
{
    constexpr qint64 kKontaktMs = 60'000; // die Seite fragt alle 8 s an
    const QList<Leitungszugang::Sitzung> l = m_terminals.sitzungen();
    const qint64 seit = QDateTime::currentMSecsSinceEpoch() - kKontaktMs;
    return static_cast<int>(std::count_if(l.cbegin(), l.cend(), [seit](const Leitungszugang::Sitzung &s) { return s.letzterKontakt >= seit; }));
}

void Webserver::routenDigi()
{
    using Methode = HttpMethode;
    using Status = HttpStatus;
    const char *kCsp = "default-src 'self'; img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'";
    const auto datei = [kCsp](const char *pfad, const char *typ) {
        QFile f(QString::fromLatin1(":/web/digi/") + QLatin1String(pfad));
        const QByteArray inhalt = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        HttpAntwort antwort(typ, inhalt, inhalt.isEmpty() ? Status::NotFound : Status::Ok);
        antwort.setzeKopf("Content-Security-Policy", kCsp);
        antwort.setzeKopf("Referrer-Policy", "no-referrer");
        return antwort;
    };
    const char *html = "text/html; charset=utf-8";
    m_http.route(QStringLiteral("/digi"), Methode::Get, [=] { return datei("digi.html", html); });
    // Ohne Anmeldung: Sprache der Anmeldeseite; prüft zugleich die Erreichbarkeit.
    m_http.route(QStringLiteral("/api/digi/v1/start"), Methode::Get, [this](const HttpAnfrage &a) {
        if (!m_browserwertung && !a.verschluesselt())
            return HttpAntwort(QJsonObject{{"fehler", "nur_app"}, {"sprache", m_digi.spracheVorAnmeldung()}}, Status::Forbidden);
        return jsonAntwort({200, QJsonObject{{"version", kDigiSchnittstelle}, {"sprache", m_digi.spracheVorAnmeldung()}}});
    });
    m_http.route(QStringLiteral("/digi/digi.css"), Methode::Get, [=] { return datei("digi.css", "text/css; charset=utf-8"); });
    m_http.route(QStringLiteral("/digi/digi.js"), Methode::Get,
                 [=] { return datei("digi.js", "text/javascript; charset=utf-8"); });
    m_http.route(QStringLiteral("/verwaltung/digis"), Methode::Get, [=](const HttpAnfrage &a) {
        return verwaltungErlaubt(a, false) ? datei("verwaltung.html", html) : HttpAntwort(Status::Forbidden);
    });
    m_http.route(QStringLiteral("/verwaltung/verwaltung.js"), Methode::Get, [=](const HttpAnfrage &a) {
        return verwaltungErlaubt(a, false) ? datei("verwaltung.js", "text/javascript; charset=utf-8")
                                           : HttpAntwort(Status::Forbidden);
    });

    // Geräte. Ohne Browserweg nur verschlüsselt: PINs, Sitzungen und Wertungen
    // sollen dann nicht mehr offen durchs WLAN gehen.
    const auto gesperrt = [this](const HttpAnfrage &a) { return !m_browserwertung && !a.verschluesselt(); };
    m_http.route(QStringLiteral("/api/digi/v1/anmelden"), Methode::Post, [this, gesperrt](const HttpAnfrage &a) {
        const QJsonObject k = koerper(a);
        // Einmal-Tokens stehen nur in QR-Codes für den Browser. Ein alter Ausdruck
        // schickt sie offen durchs Netz, also gelten sie dann auch über TLS nicht.
        if (gesperrt(a) || (!m_browserwertung && k.contains(QStringLiteral("token"))))
            return jsonFehler(Status::Forbidden, "nur_app");
        return jsonAntwort(vermerkt("Anmeldung", a, m_digi.anmelden(k, a.remoteAddress()), true));
    });
    m_http.route(QStringLiteral("/api/digi/v1/abmelden"), Methode::Post,
                 [this](const HttpAnfrage &a) {
                     m_browserSitzungen.remove(sitzungAus(a));
                     return jsonAntwort(m_digi.abmelden(sitzungAus(a)));
                 });
    m_http.route(QStringLiteral("/api/digi/v1/auftrag"), Methode::Get, [this, gesperrt](const HttpAnfrage &a) {
        if (gesperrt(a))
            return jsonFehler(Status::Forbidden, "nur_app");
        const QUrlQuery q = a.query();
        bool ok1 = false, ok2 = false;
        const int akku = q.queryItemValue(QStringLiteral("akku")).toInt(&ok1);
        const int laedt = q.queryItemValue(QStringLiteral("laedt")).toInt(&ok2);
        const DigiDienst::Antwort e = m_digi.auftrag(sitzungAus(a), ok1 ? akku : -1, ok2 ? laedt : -1);
        vermerkt("Auftrag", a, e, false);
        if (e.status == 401)
            m_browserSitzungen.remove(sitzungAus(a)); // abgemeldet oder von einem anderen Gerät verdrängt
        else if (!a.verschluesselt())
            m_browserSitzungen.insert(sitzungAus(a), QDeadlineTimer(kBrowserKontaktMs));
        return jsonAntwort(e);
    });
    m_http.route(QStringLiteral("/api/digi/v1/runde/<arg>/entwurf"), Methode::Put,
                 [this, gesperrt](const QString &freigabe, const HttpAnfrage &a) {
                     if (gesperrt(a))
                         return jsonFehler(Status::Forbidden, "nur_app");
                     return jsonAntwort(vermerkt("Entwurf", a, m_digi.speichereEntwurf(sitzungAus(a), freigabe, koerper(a)), false));
                 });
    m_http.route(QStringLiteral("/api/digi/v1/runde/<arg>/paar"), Methode::Post,
                 [this, gesperrt](const QString &freigabe, const HttpAnfrage &a) {
                     if (gesperrt(a))
                         return jsonFehler(Status::Forbidden, "nur_app");
                     return jsonAntwort(vermerkt("Fehlendes Paar", a, m_digi.meldePaar(sitzungAus(a), freigabe, koerper(a)), true));
                 });
    m_http.route(QStringLiteral("/api/digi/v1/runde/<arg>/absenden"), Methode::Post,
                 [this, gesperrt](const QString &freigabe, const HttpAnfrage &a) {
                     if (gesperrt(a))
                         return jsonFehler(Status::Forbidden, "nur_app");
                     QJsonObject k = koerper(a);
                     k.remove(QStringLiteral("_entwurf"));
                     return jsonAntwort(vermerkt("Abgabe", a, m_digi.sendeAb(sitzungAus(a), freigabe, k), true));
                 });
    m_http.route(QStringLiteral("/api/digi/v1/film"), Methode::Post, [this, gesperrt](const HttpAnfrage &a) {
        if (gesperrt(a))
            return jsonFehler(Status::Forbidden, "nur_app");
        if (a.body().size() > 2 * kFilmHoechstens)
            return HttpAntwort(Status::PayloadTooLarge);
        return jsonAntwort(vermerkt("QR-Film", a, m_digi.oeffneFilmVon(sitzungAus(a), koerper(a)), true));
    });
    // Update der Android-App. Ohne Anmeldung: Das Paket steht auch öffentlich auf der Download-Seite. In Stücken, damit
    // dreißig Digis weder das WLAN noch diesen Faden aufhalten.
    m_http.route(QStringLiteral("/api/digi/v1/app"), Methode::Get, [this] {
        const auto p = digiApp ? digiApp() : std::nullopt;
        const qint64 groesse = p ? QFileInfo(p->pfad).size() : 0;
        if (groesse <= 0)
            return jsonFehler(Status::NotFound, "kein_paket");
        return HttpAntwort(QJsonObject{{"version", p->version}, {"groesse", groesse}, {"sha256", QString::fromLatin1(p->sha256.toHex())}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/app/<arg>/<arg>"), Methode::Get, [this](const QString &version, int stueck) {
        const auto p = digiApp ? digiApp() : std::nullopt;
        if (!p || p->version != version || stueck < 0)
            return jsonFehler(Status::NotFound, "kein_paket");
        QFile f(p->pfad);
        if (!f.open(QIODevice::ReadOnly) || stueck * kAppStueck >= f.size() || !f.seek(stueck * kAppStueck))
            return jsonFehler(Status::NotFound, "kein_paket");
        return HttpAntwort("application/octet-stream", f.read(kAppStueck));
    });
    // Eigenes Protokoll der Seite im Browser. Ohne Sitzung, denn auch eine
    // gescheiterte Anmeldung soll sich nachvollziehen lassen; dafür knapp bemessen.
    m_http.route(QStringLiteral("/api/digi/v1/geraeteprotokoll"), Methode::Post, [this, gesperrt](const HttpAnfrage &a) {
        if (gesperrt(a))
            return jsonFehler(Status::Forbidden, "nur_app");
        constexpr int kBytes = 16 * 1024, kAbstandMs = 2000, kJeZeileMs = 150, kAdressen = 500;
        if (a.body().size() > kBytes)
            return HttpAntwort(Status::PayloadTooLarge);
        m_geraeteprotokolle.removeIf([](auto it) { return it.value().hasExpired(); });
        const QString adresse = lesbareAdresse(a.remoteAddress());
        if (m_geraeteprotokolle.contains(adresse) || m_geraeteprotokolle.size() >= kAdressen)
            return jsonFehler(Status::TooManyRequests, "zu_oft");
        const QJsonObject k = koerper(a);
        // Wer viel schickt, wartet länger: höchstens 400 Zeilen je Minute wie ein Digi mit der App. Sonst verdrängte ein
        // Gerät, das niemand angemeldet hat, die Protokolle der anderen.
        m_geraeteprotokolle.insert(adresse, QDeadlineTimer(std::max<qint64>(kAbstandMs, kJeZeileMs * std::min<qint64>(100, k["zeilen"].toArray().size()))));
        vermerkeGeraeteprotokoll(QStringLiteral("Browser %1 (%2)").arg(k["geraet"].toString().simplified().left(8), adresse), k["zeilen"].toArray());
        return HttpAntwort(QJsonObject{{"ok", true}});
    });
    // Eine App, die eine andere Fassung der Schnittstelle spricht, erfährt die hiesige und kann sagen, welche Seite zu alt ist.
    const auto andereVersion = [](const QString &, const HttpAnfrage &) {
        return jsonAntwort({404, QJsonObject{{"fehler", "version"}, {"version", kDigiSchnittstelle}}});
    };
    m_http.route(QStringLiteral("/api/digi/<arg>/anmelden"), Methode::Post, andereVersion);
    m_http.route(QStringLiteral("/api/digi/<arg>/auftrag"), Methode::Get, andereVersion);

    // Turnierrechner (nur lokal)
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/status"), Methode::Get, [this](const HttpAnfrage &a) {
        if (!verwaltungErlaubt(a, false))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        QJsonArray adressen;
        if (m_browserwertung)
            for (const QString &url : digiAdressen(m_port))
                adressen.append(url);
        return antwortFuer(a, QJsonObject{{"status", m_digi.status()},
                                          {"runden", m_digi.rundenUebersicht()},
                                          {"sprache", m_sprache},
                                          {"browser", m_browserwertung},
                                          {"adressen", adressen}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/pins"), Methode::Get, [this](const HttpAnfrage &a) {
        if (!verwaltungErlaubt(a, false))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        const QStringList adressen = digiAdressen(m_port);
        const QString basis = adressen.isEmpty() ? QStringLiteral("http://localhost:%1/digi").arg(m_port) : adressen.first();
        QJsonArray liste = m_digi.pinListe();
        for (int i = 0; i < liste.size(); ++i) {
            QJsonObject o = liste[i].toObject();
            if (m_browserwertung)
                o["anmeldeUrl"] = basis + QStringLiteral("#t=") + m_digi.anmeldeToken(o["id"].toInt());
            liste[i] = o;
        }
        return HttpAntwort(QJsonObject{{"pins", liste}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/freigabe"), Methode::Post, [this](const HttpAnfrage &a) {
        if (!verwaltungErlaubt(a, true))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        const QJsonObject k = koerper(a);
        if (!k["frei"].toBool()) {
            m_digi.sperre(k["turnierId"].toInt(), k["runde"].toInt());
            return HttpAntwort(QJsonObject{{"frei", false}});
        }
        QString fehler;
        const QString id = m_digi.gibFrei(k["turnierId"].toInt(), k["runde"].toInt(), &fehler);
        if (id.isEmpty())
            return antwortFuer(a, QJsonObject{{"fehler", "freigabe"}, {"text", fehler}}, Status::UnprocessableEntity);
        return HttpAntwort(QJsonObject{{"frei", true}, {"freigabe", id}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/entsperren"), Methode::Post, [this](const HttpAnfrage &a) {
        if (!verwaltungErlaubt(a, true))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        const QJsonObject k = koerper(a);
        // Begründung ist Pflicht (Protokoll der digitalen Wertung).
        const QString begruendung = k["begruendung"].toString().trimmed().left(500);
        if (begruendung.isEmpty())
            return antwortFuer(a, QJsonObject{{"fehler", "begruendung_fehlt"},
                                              {"text", QSATZ("Bitte eine Begründung für die Korrektur angeben.")}},
                                       Status::UnprocessableEntity);
        // R2-BC-2: Bei WDSF-Turnieren entsperrt nur die Chairperson; ihr Kennwort verlangt das Programm, nicht diese Seite.
        const auto &turniere = m_veranstaltung.turniere;
        if (const auto t = std::ranges::find(turniere, k["turnierId"].toInt(), &Turnier::id);
            t != turniere.end() && verbandDesTurniers(*t) == Verband::WDSF)
            return antwortFuer(a, QJsonObject{{"fehler", "chairperson"},
                                              {"text", QSATZ("Bei WDSF-Turnieren gibt nur die Chairperson einen abgegebenen Bogen zur Korrektur frei. "
                                                             "Bitte im Programm am Turnierrechner entsperren, dort wird ihr Kennwort verlangt.")}},
                               Status::Forbidden);
        const QString wer = k["wer"].toString().trimmed().left(100);
        const bool ok = m_digi.entsperreBogen(k["turnierId"].toInt(), k["runde"].toInt(), k["wertungsrichterId"].toInt(),
                                              begruendung, wer.isEmpty() ? QSATZ("Verwaltungsseite (lokal)") : wer,
                                              k["tanz"].toInt(-1));
        return HttpAntwort(QJsonObject{{"entsperrt", ok}}, ok ? Status::Ok : Status::NotFound);
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/pins/neu"), Methode::Post, [this](const HttpAnfrage &a) {
        if (!verwaltungErlaubt(a, true))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        m_digi.erzeugePins();
        return HttpAntwort(QJsonObject{{"neu", true}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/aktion"), Methode::Post, [this](const HttpAnfrage &a) {
        if (!verwaltungErlaubt(a, true))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        const DigiDienst::Antwort e = m_digi.verwaltungsAktion(koerper(a));
        return antwortFuer(a, e.inhalt, static_cast<Status>(e.status));
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/qr"), Methode::Get, [](const HttpAnfrage &a) {
        if (!verwaltungErlaubt(a, false))
            return HttpAntwort(Status::Forbidden);
        const QUrlQuery q = a.query();
        const qr::QrCode code = qr::erzeuge(q.queryItemValue(QStringLiteral("text"), QUrl::FullyDecoded).toUtf8());
        if (!code.gueltig())
            return HttpAntwort(Status::BadRequest);
        if (q.queryItemValue(QStringLiteral("format")) == QLatin1String("png"))
            return HttpAntwort("image/png", qr::alsPng(code, 8));
        return HttpAntwort("image/svg+xml", qr::alsSvg(code).toUtf8());
    });
}

// --- Turnierleitung (Tablet) ------------------------------------------------

// Kopplung: Code gegen Sitzungskennung (Muster der digitalen Wertung).
void Webserver::routenKopplung(const QString &pfad, Leitungszugang &zugang)
{
    using Methode = HttpMethode;
    using Status = HttpStatus;
    m_http.route(pfad, Methode::Post, [&zugang](const HttpAnfrage &a) {
        const QJsonObject k = koerper(a);
        const Leitungszugang::Kopplung e = zugang.koppeln(k["code"].toString(), k["geraet"].toString(), a.remoteAddress());
        switch (e.ergebnis) {
        case Leitungszugang::Ergebnis::Ok: return HttpAntwort(QJsonObject{{"sitzung", e.sitzung}});
        case Leitungszugang::Ergebnis::Gesperrt:
            return HttpAntwort(QJsonObject{{"fehler", "zu_viele_versuche"}, {"sekunden", e.sekunden}},
                                       Status::TooManyRequests);
        case Leitungszugang::Ergebnis::CodeFalsch: return jsonFehler(Status::Unauthorized, "code_falsch");
        case Leitungszugang::Ergebnis::Ungueltig: break;
        }
        return jsonFehler(Status::BadRequest, "code_fehlt");
    });
    m_http.route(pfad + QStringLiteral("/abmelden"), Methode::Post, [&zugang](const HttpAnfrage &a) {
        zugang.abmelden(sitzungAus(a));
        return HttpAntwort(Status::NoContent);
    });
}

void Webserver::routenLeitung()
{
    using Methode = HttpMethode;
    using Status = HttpStatus;

    routenKopplung(QStringLiteral("/api/kopplung/leitung"), m_leitung);

    // Geschützte Daten: ohne gültige Sitzung 401 mit leerem Rumpf.
    const auto flaecheAus = [](const HttpAnfrage &a) {
        bool ok = false;
        const int f = a.query().queryItemValue(QStringLiteral("flaeche")).toInt(&ok);
        return ok && f > 0 ? f : 0;
    };
    m_http.route(QStringLiteral("/api/leitung/uebersicht"), Methode::Get, [this, flaecheAus](const HttpAnfrage &a) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        QJsonObject o = leitungUebersicht(m_veranstaltung, QDate::currentDate().toString(Qt::ISODate).toStdString(), flaecheAus(a));
        o["tagText"] = tagestext(o["tag"].toString().toStdString(), aufEnglisch(a));
        return antwortFuer(a, o);
    });
    m_http.route(QStringLiteral("/api/leitung/besetzung"), Methode::Get, [this](const HttpAnfrage &a) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        return antwortFuer(a, leitungBesetzung(m_veranstaltung));
    });
    m_http.route(QStringLiteral("/api/leitung/turnier/<arg>"), Methode::Get, [this](int id, const HttpAnfrage &a) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        for (const Turnier &t : m_veranstaltung.turniere)
            if (t.id == id) {
                QJsonObject o = leitungTurnier(m_veranstaltung, t);
                if (const QJsonObject b = leitungBlock(m_veranstaltung, t, jetzt()); !b.isEmpty() && starteBlock)
                    o["block"] = b;
                return antwortFuer(a, o);
            }
        return HttpAntwort(Status::NotFound);
    });
    m_http.route(QStringLiteral("/api/leitung/turnier/<arg>/<arg>"), Methode::Get,
                 [this](int id, const QString &teil, const HttpAnfrage &a) {
                     if (!m_leitung.pruefe(sitzungAus(a)))
                         return HttpAntwort(Status::Unauthorized);
                     bool ok = false;
                     const int runde = a.query().queryItemValue(QStringLiteral("runde")).toInt(&ok);
                     for (const Turnier &t : m_veranstaltung.turniere)
                         if (t.id == id)
                             return antwortFuer(a, leitungTeil(m_veranstaltung, t, teil.left(20), ok ? runde : -1,
                                                               m_tabletAnwesenheit && bucheCheckin));
                     return HttpAntwort(Status::NotFound);
                 });
    m_http.route(QStringLiteral("/api/leitung/anwesenheit"), Methode::Post, [this](const HttpAnfrage &a) {
        const QString sitzung = sitzungAus(a);
        if (!m_leitung.pruefe(sitzung))
            return HttpAntwort(Status::Unauthorized);
        const QJsonObject k = koerper(a);
        const int turnier = k["turnier"].toInt(), starter = k["starter"].toInt();
        const QString vorher = k["vorher"].toString(), neu = k["neu"].toString();
        Checkinbuchung b;
        QString grund = !m_tabletAnwesenheit || !bucheCheckin
                            ? QSATZ("Anwesenheit vom Tablet ist am Turnierrechner ausgeschaltet.")
                            : QString::fromStdString(leitungAnwesenheit(m_veranstaltung, turnier, starter, vorher, neu, jetzt().toStdString(), b));
        if (grund.isEmpty() && !b.eintraege.empty())
            grund = bucheCheckin(b);
        // Vom Gerät kommt nur sein Name ins Protokoll; alles in einem Zug einsetzen,
        // damit ein „%1“ darin nichts verschiebt.
        Flugschreiber::vermerke(QStringLiteral("Anwesenheit vom Tablet %1 (%2), Turnier %3, Starter %4%5: %6")
                                    .arg(m_leitung.bezeichnung(sitzung), lesbareAdresse(a.remoteAddress()), QString::number(turnier), QString::number(starter),
                                         b.eintraege.empty() ? QString() : QStringLiteral(", %1 → %2").arg(vorher, neu),
                                         grund.isEmpty() ? QStringLiteral("ok") : grund));
        return grund.isEmpty() ? HttpAntwort(QJsonObject{{"ok", true}})
                               : antwortFuer(a, QJsonObject{{"grund", grund}}, Status::Conflict);
    });
}

void Webserver::setzeTabletAnwesenheit(bool an)
{
    if (m_tabletAnwesenheit == an)
        return;
    m_tabletAnwesenheit = an;
    sendeAnAlle(QStringLiteral("{\"ereignis\":\"geaendert\"}")); // die Tablets zeigen oder verstecken die Knöpfe
}

// --- Self-Service-Check-in (docs/checkin-terminal.md) -------------------------

void Webserver::routenTerminal()
{
    using Methode = HttpMethode;
    using Status = HttpStatus;
    const auto datei = [](const char *pfad, const char *typ) {
        QFile f(QString::fromLatin1(":/web/") + QLatin1String(pfad));
        const QByteArray inhalt = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        HttpAntwort antwort(typ, inhalt, inhalt.isEmpty() ? Status::NotFound : Status::Ok);
        antwort.setzeKopf("Content-Security-Policy", "default-src 'self'; frame-ancestors 'none'");
        antwort.setzeKopf("Referrer-Policy", "no-referrer");
        return antwort;
    };
    m_http.route(QStringLiteral("/checkin"), Methode::Get, [=] { return datei("checkin.html", "text/html; charset=utf-8"); });
    m_http.route(QStringLiteral("/checkin.css"), Methode::Get, [=] { return datei("checkin.css", "text/css; charset=utf-8"); });
    m_http.route(QStringLiteral("/checkin.js"), Methode::Get, [=] { return datei("checkin.js", "text/javascript; charset=utf-8"); });
    routenKopplung(QStringLiteral("/api/kopplung/terminal"), m_terminals);

    // Nur heute, nicht wie am Tablet der nächste Turniertag: Hier wird gebucht.
    const auto tag = [this] { return jetzt().left(10).toStdString(); };
    m_http.route(QStringLiteral("/api/terminal/start"), Methode::Get, [this, tag](const HttpAnfrage &a) {
        if (!m_terminals.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        return HttpAntwort(QJsonObject{{"veranstaltung", QString::fromStdString(m_veranstaltung.titel)},
                                       {"tag", QString::fromStdString(tag())},
                                       {"nurKennung", m_terminal.nurKennung},
                                       {"sprache", QString::fromStdString(grundsprache(m_veranstaltung))}});
    });
    // Eingaben gehen im Rumpf, nicht in der Adresse: Namen und IDs gehören in kein Protokoll.
    m_http.route(QStringLiteral("/api/terminal/suche"), Methode::Post, [this, tag](const HttpAnfrage &a) {
        if (!m_terminals.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        const QJsonObject o = terminalSuche(m_veranstaltung, tag(), m_terminal, koerper(a)["eingabe"].toString());
        QSet<int> gefunden;
        for (const QJsonValue &t : o["treffer"].toArray())
            gefunden.insert(t["id"].toInt());
        if (const int id = o["paar"]["id"].toInt())
            gefunden.insert(id);
        m_terminalGefunden.insert(sitzungAus(a), gefunden);
        return antwortFuer(a, o);
    });
    m_http.route(QStringLiteral("/api/terminal/paar"), Methode::Post, [this, tag](const HttpAnfrage &a) {
        if (!m_terminals.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        const int id = koerper(a)["id"].toInt();
        if (!m_terminalGefunden.value(sitzungAus(a)).contains(id))
            return HttpAntwort(Status::NotFound);
        const QJsonObject p = terminalPaar(m_veranstaltung, tag(), m_terminal, id);
        return p.isEmpty() ? HttpAntwort(Status::NotFound) : antwortFuer(a, p);
    });
    m_http.route(QStringLiteral("/api/terminal/einchecken"), Methode::Post, [this, tag](const HttpAnfrage &a) {
        if (!m_terminals.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        const QJsonObject k = koerper(a);
        const int id = k["id"].toInt();
        if (!m_terminalGefunden.value(sitzungAus(a)).contains(id))
            return jsonFehler(Status::Conflict, "nicht_gebucht");
        std::vector<int> turniere;
        for (const QJsonValue &t : k["turniere"].toArray())
            turniere.push_back(t.toInt());
        const auto b = terminalBuchung(m_veranstaltung, tag(), m_terminal, id, turniere, jetzt().toStdString());
        const auto stand = [&] {
            QJsonObject p = terminalPaar(m_veranstaltung, tag(), m_terminal, id);
            p["hinweis"] = m_terminal.hinweis;
            return p;
        };
        // Inzwischen am Schalter oder an einem anderen Terminal eingecheckt: auch gut.
        if (const QJsonArray zeilen = stand()["turniere"].toArray();
            !b && std::any_of(zeilen.begin(), zeilen.end(), [&](const QJsonValue &z) {
                return z["lage"].toString() == QLatin1String("da") && std::find(turniere.begin(), turniere.end(), z["id"].toInt()) != turniere.end();
            }))
            return antwortFuer(a, stand());
        // Der Grund ist für das Protokoll; am Terminal steht nur „bitte zum Schalter“.
        const QString grund = !b ? QStringLiteral("nichts offen") : !bucheCheckin ? QStringLiteral("nicht am Hauptrechner") : bucheCheckin(*b);
        Flugschreiber::vermerke(QStringLiteral("Check-in am Terminal %1, Starter %2: %3")
                                    .arg(lesbareAdresse(a.remoteAddress())).arg(id).arg(grund.isEmpty() ? QStringLiteral("ok") : grund));
        if (!grund.isEmpty())
            return jsonFehler(Status::Conflict, "nicht_gebucht");
        return antwortFuer(a, stand());
    });
}

// --- Zeitplan (docs/zeitplan.md, Schritt 4) -----------------------------------

QString Webserver::jetzt() const
{
    return (m_uhr ? m_uhr() : QDateTime::currentDateTime()).toString(Qt::ISODate).left(19);
}

void Webserver::setzeAnzeigebilder(const QByteArray &logo, const QList<QByteArray> &sponsoren)
{
    m_logo = bildtyp(logo).isEmpty() ? QByteArray() : logo;
    m_sponsoren.clear();
    for (const QByteArray &b : sponsoren)
        if (!bildtyp(b).isEmpty())
            m_sponsoren.append(b);
    sendeAnAlle(QStringLiteral("{\"ereignis\":\"geaendert\"}"));
}

void Webserver::routenZeitplan()
{
    using Methode = HttpMethode;
    using Status = HttpStatus;
    m_http.route(QStringLiteral("/zeitplan"), Methode::Get, [] {
        QFile f(QStringLiteral(":/web/zeitplan.html"));
        const QByteArray inhalt = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        return HttpAntwort("text/html; charset=utf-8", inhalt, inhalt.isEmpty() ? Status::NotFound : Status::Ok);
    });
    m_http.route(QStringLiteral("/api/zeitplan"), Methode::Get, [this](const HttpAnfrage &a) {
        return HttpAntwort(zeitplanAnzeige(m_veranstaltung, a.query(), jetzt(), m_logo, m_sponsoren));
    });
    // Bilder liegen im Speicher; die Nummer wählt nur aus dieser Liste.
    const auto bild = [](const QByteArray &b) {
        const QByteArray typ = bildtyp(b);
        return typ.isEmpty() ? HttpAntwort(Status::NotFound) : HttpAntwort(typ, b);
    };
    m_http.route(QStringLiteral("/api/zeitplan/logo"), Methode::Get, [this, bild] { return bild(m_logo); });
    m_http.route(QStringLiteral("/api/zeitplan/sponsor/<arg>"), Methode::Get, [this, bild](int nr) {
        return bild(nr >= 0 && nr < m_sponsoren.size() ? m_sponsoren.at(nr) : QByteArray());
    });

    // Tablet der Turnierleitung: Zeitplan des Tages, „Läuft jetzt“ und Rücknahme.
    m_http.route(QStringLiteral("/api/leitung/zeitplan"), Methode::Get, [this](const HttpAnfrage &a) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        return antwortFuer(a, leitungZeitplan(m_veranstaltung, jetzt(), static_cast<bool>(starteBlock), aufEnglisch(a)));
    });
    const auto melde = [this](const HttpAnfrage &a, bool zurueck) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return HttpAntwort(Status::Unauthorized);
        const int id = koerper(a)["position"].toInt();
        const QString grund = !starteBlock ? QSATZ("Hier ist nur Anzeige.")
                              : id <= 0    ? QSATZ("Der Block steht nicht im Zeitplan.")
                                           : starteBlock(id, zurueck);
        return grund.isEmpty() ? HttpAntwort(QJsonObject{{"ok", true}})
                               : antwortFuer(a, QJsonObject{{"grund", grund}}, Status::Conflict);
    };
    m_http.route(QStringLiteral("/api/leitung/zeitplan/start"), Methode::Post,
                 [melde](const HttpAnfrage &a) { return melde(a, false); });
    m_http.route(QStringLiteral("/api/leitung/zeitplan/zurueck"), Methode::Post,
                 [melde](const HttpAnfrage &a) { return melde(a, true); });
}

} // namespace tz
