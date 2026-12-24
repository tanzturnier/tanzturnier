#include "webserver.h"

#include "kern/qsatz.h"
#include "kern/stammdaten.h"

#include "daten/speicher.h"
#include "kern/auswertung.h"
#include "kern/skating.h"
#include "kern/verfahren.h"
#include "server/antwortsprache.h"
#include "server/leitungsdaten.h"
#include "server/monitorfolge.h"
#include "server/qr/qrcode.h"
#include "server/zeitplananzeige.h"

#include <algorithm>
#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QHostAddress>
#include <QHttpServerResponse>
#include <QJsonDocument>
#include <QUrlQuery>
#include <QWebSocket>

namespace tz {

namespace {

// Monitor, Tablet und Verwaltung fragen mit ?sprache=en (docs/mehrsprachigkeit.md).
bool aufEnglisch(const QHttpServerRequest &a)
{
    return a.query().queryItemValue(QStringLiteral("sprache")) == QLatin1String("en");
}

QHttpServerResponse antwortFuer(const QHttpServerRequest &a, const QJsonObject &o,
                                QHttpServerResponse::StatusCode status = QHttpServerResponse::StatusCode::Ok)
{
    return QHttpServerResponse(aufEnglisch(a) ? englischeAntwort(o) : o, status);
}

} // namespace

Webserver::Webserver(QObject *eltern)
    : QObject(eltern)
    , m_ws(QStringLiteral("Tanzturnier"), QWebSocketServer::NonSecureMode)
{
    m_http.setParent(this);
    m_ws.setParent(this);

    // Die Rückrufe halten nur `this`; die Veranstaltung wird bei jeder
    // Anfrage aus dem Mitglied gelesen, nicht als Zeiger gemerkt.
    // Feste Routen, nur GET; Dateien kommen ausschließlich aus der Ressource.
    const auto datei = [](const char *pfad, const char *typ) {
        QFile f(QString::fromLatin1(":/web/") + QLatin1String(pfad));
        const QByteArray inhalt = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        return QHttpServerResponse(typ, inhalt, inhalt.isEmpty() ? QHttpServerResponse::StatusCode::NotFound
                                                                 : QHttpServerResponse::StatusCode::Ok);
    };
    const auto html = "text/html; charset=utf-8";
    m_http.route(QStringLiteral("/"), QHttpServerRequest::Method::Get, [=] { return datei("index.html", html); });
    m_http.route(QStringLiteral("/monitor"), QHttpServerRequest::Method::Get, [=] { return datei("monitor.html", html); });
    m_http.route(QStringLiteral("/tablet"), QHttpServerRequest::Method::Get, [=] { return datei("tablet.html", html); });
    m_http.route(QStringLiteral("/app.css"), QHttpServerRequest::Method::Get,
                 [=] { return datei("app.css", "text/css; charset=utf-8"); });
    m_http.route(QStringLiteral("/app.js"), QHttpServerRequest::Method::Get,
                 [=] { return datei("app.js", "text/javascript; charset=utf-8"); });
    m_http.route(QStringLiteral("/zeitplan.js"), QHttpServerRequest::Method::Get,
                 [=] { return datei("zeitplan.js", "text/javascript; charset=utf-8"); });
    m_http.route(QStringLiteral("/api/info"), QHttpServerRequest::Method::Get, [this] {
        return QHttpServerResponse(QJsonObject{{"websocketPort", int(websocketPort())},
                                               {"sprache", QString::fromStdString(grundsprache(m_veranstaltung))}});
    });
    m_http.route(QStringLiteral("/api/turnier/<arg>/ergebnis"), QHttpServerRequest::Method::Get,
                 [this](int id, const QHttpServerRequest &a) {
                     for (const Turnier &t : m_veranstaltung.turniere)
                         if (t.id == id)
                             return antwortFuer(a, oeffentlichesErgebnis(m_veranstaltung, t));
                     return QHttpServerResponse(QHttpServerResponse::StatusCode::NotFound);
                 });
    // Saalmonitor (Rotation): nur die angezeigten Bildschirme, siehe monitorfolge.h.
    m_http.route(QStringLiteral("/api/monitor"), QHttpServerRequest::Method::Get, [this](const QHttpServerRequest &a) {
        Monitorauswahl wahl = monitorauswahlAus(a.query());
        wahl.englisch = aufEnglisch(a);
        const Monitorfolge f = monitorfolge(m_veranstaltung, wahl, jetzt().toStdString());
        QJsonObject o = monitorJson(f);
        o["version"] = monitorVersion(f);
        return antwortFuer(a, o);
    });
    m_http.addAfterRequestHandler(this, [](const QHttpServerRequest &, QHttpServerResponse &antwort) {
        QHttpHeaders kopf = antwort.headers();
        kopf.replaceOrAppend(QByteArrayView("X-Content-Type-Options"), QByteArrayView("nosniff"));
        kopf.replaceOrAppend(QHttpHeaders::WellKnownHeader::CacheControl, QByteArrayView("no-store"));
        antwort.setHeaders(std::move(kopf));
    });
    m_http.route(QStringLiteral("/api/veranstaltung"), QHttpServerRequest::Method::Get, [this](const QHttpServerRequest &a) {
        // Nur Öffentliches (leitungsdaten.h); Wertungen und Weiteres über /api/leitung/….
        return antwortFuer(a, oeffentlicheVeranstaltung(m_veranstaltung));
    });

    connect(&m_ws, &QWebSocketServer::newConnection, this, &Webserver::neueVerbindung);

    routenDigi();
    routenLeitung();
    routenZeitplan();
    m_leitung.setParent(this);
    // Widerruf in der App: Tablets laden neu und fallen ohne Sitzung zur Code-Eingabe zurück.
    connect(&m_leitung, &Leitungszugang::geaendert, this,
            [this] { sendeAnAlle(QStringLiteral("{\"ereignis\":\"leitung\"}")); });
    m_digi.setParent(this);
    connect(&m_digi, &DigiDienst::statusGeaendert, this, [this] {
        sendeAnAlle(QString::fromUtf8(QJsonDocument(QJsonObject{{"ereignis", "digistatus"}, {"status", m_digi.status()}})
                                          .toJson(QJsonDocument::Compact)));
    });
}

Webserver::~Webserver()
{
    stoppe();
}

bool Webserver::starte(quint16 port)
{
    stoppe();

    auto *tcp = new QTcpServer(this);
    if (!tcp->listen(QHostAddress::Any, port)) {
        delete tcp;
        return false;
    }
    if (!m_http.bind(tcp)) {
        delete tcp;
        return false;
    }
    m_tcp = tcp;
    m_port = tcp->serverPort();

    if (!m_ws.listen(QHostAddress::Any, static_cast<quint16>(m_port + 1))) {
        stoppe();
        return false;
    }
    return true;
}

void Webserver::stoppe()
{
    m_ws.close();
    for (QWebSocket *c : std::as_const(m_clients)) {
        c->disconnect(this);
        c->close();
        c->deleteLater();
    }
    m_clients.clear();
    if (m_tcp) {
        m_tcp->close(); // QHttpServer behält den Zeiger, der Server ist nur geschlossen
        m_tcp = nullptr; // Besitz liegt beim Webserver (Kind), Abbau mit ihm
    }
    m_port = 0;
}

void Webserver::setzeVeranstaltung(const Veranstaltung &v)
{
    m_veranstaltung = v;
    m_leitung.setzeVeranstaltung(v);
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
        m_clients.append(c);
        connect(c, &QWebSocket::disconnected, this, [this, c] {
            m_clients.removeAll(c);
            c->deleteLater();
        });
    }
}

QJsonObject oeffentlichesErgebnis(const Veranstaltung &v, const Turnier &t)
{
    QJsonObject o{{"turnier", t.id}, {"titel", QString::fromStdString(t.titel)}, {"vollstaendig", false},
                  {"taenze", QJsonArray()}, {"starter", QJsonArray()}};
    // Öffentlich erst nach Abschluss des Turniers (wie der Saalmonitor);
    // die Vollständigkeit prüft der Rest dieser Funktion.
    if (!turnierAbgeschlossen(t))
        return o;
    // Platzierungsrunde des Turniers (kern/verfahren.h).
    const Runde *runde = platzierungsrunde(t);
    QJsonArray taenze;
    for (const auto &tanz : runde ? effektiveTaenze(t, *runde) : t.taenze)
        taenze.append(QString::fromStdString(tanz));
    o["taenze"] = taenze;
    if (!runde || runde->startnummern.empty())
        return o;

    // Nur Platzerfassung (Skating). Eine AJS-Endrunde passt nicht in die Felder
    // (Tanzplätze, Regel) und bleibt wie bisher unveröffentlicht; ebenso eine
    // Endrunde mit Disqualifikation, deren Platz das Gesamtergebnis festlegt
    // (schalter.dqPlatzEndrunde), nicht die Skating-Tabelle. Beides ist offen.
    if (erfassungsart(*runde) != Erfassungsart::Plaetze)
        return o;
    for (int nr : disqualifizierte(t))
        if (std::find(runde->startnummern.begin(), runde->startnummern.end(), nr) != runde->startnummern.end())
            return o;
    // Gewertet über den Baustein der Runde, wie Druck, HTML und ESV (Entwurf 2.7):
    // mit Lifts und Ausfällen. Öffentlich nur, wenn vollständig und ohne
    // Eingabefehler.
    const Rundenergebnis rg = werteRunde(t, *runde);
    if (!rg.vollstaendig || !rg.auswertbar)
        return o;
    const std::size_t n = runde->startnummern.size();
    const Endergebnis erg = werteEndrundeImTurnier(t, *runde).ergebnis; // Tanzplätze, Summe, Regel
    if (erg.plaetze.size() != n)
        return o;

    std::vector<std::size_t> reihenfolge(n);
    for (std::size_t i = 0; i < n; ++i)
        reihenfolge[i] = i;
    std::stable_sort(reihenfolge.begin(), reihenfolge.end(),
                     [&](std::size_t a, std::size_t b) { return erg.plaetze[a].platz < erg.plaetze[b].platz; });

    const auto q = [](const std::string &s) { return QString::fromStdString(s); };
    QJsonArray starter;
    for (std::size_t i : reihenfolge) {
        const int nummer = runde->startnummern[i];
        QString namen, verein;
        if (const Starter *s = starterMitNummer(v, t, nummer)) {
            namen = q(anzeigename(*s));
            verein = q(s->verein.name);
        }
        QJsonArray plaetze;
        for (const auto &tanz : erg.tanzplaetze)
            plaetze.append(tanz[i]);
        const Endplatz &e = erg.plaetze[i];
        starter.append(QJsonObject{{"startnummer", nummer}, {"namen", namen}, {"verein", verein},
                                   {"tanzplaetze", plaetze}, {"summe", e.summe}, {"platz", e.platz},
                                   {"regel", e.regel}, {"geteilt", e.geteilt}});
    }
    o["starter"] = starter;
    o["vollstaendig"] = true;
    return o;
}


// --- Digitale Wertung ---------------------------------------------------------

namespace {

QHttpServerResponse jsonAntwort(const DigiDienst::Antwort &a)
{
    return QHttpServerResponse(a.inhalt, static_cast<QHttpServerResponse::StatusCode>(a.status));
}

QHttpServerResponse jsonFehler(QHttpServerResponse::StatusCode status, const char *code)
{
    return QHttpServerResponse(QJsonObject{{"fehler", QString::fromLatin1(code)}}, status);
}

QString sitzungAus(const QHttpServerRequest &anfrage)
{
    const QByteArray kopf = anfrage.headers().value(QHttpHeaders::WellKnownHeader::Authorization).toByteArray();
    return kopf.startsWith("Bearer ") ? QString::fromLatin1(kopf.mid(7).trimmed()) : QString();
}

QJsonObject koerper(const QHttpServerRequest &anfrage)
{
    return QJsonDocument::fromJson(anfrage.body()).object();
}

// Verwaltung nur vom Turnierrechner selbst; schreibende Aufrufe zusätzlich
// mit eigenem Kopf (erzwingt bei fremden Webseiten eine Vorabprüfung, die
// dieser Server nie beantwortet).
bool verwaltungErlaubt(const QHttpServerRequest &anfrage, bool schreibend)
{
    if (!istLokaleAdresse(anfrage.remoteAddress()))
        return false;
    return !schreibend || anfrage.headers().value(QByteArrayView("X-Tz-Verwaltung")) == QByteArrayView("1");
}

} // namespace

void Webserver::routenDigi()
{
    using Methode = QHttpServerRequest::Method;
    using Status = QHttpServerResponse::StatusCode;
    const char *kCsp = "default-src 'self'; img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'";
    const auto datei = [kCsp](const char *pfad, const char *typ) {
        QFile f(QString::fromLatin1(":/web/digi/") + QLatin1String(pfad));
        const QByteArray inhalt = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        QHttpServerResponse antwort(typ, inhalt, inhalt.isEmpty() ? Status::NotFound : Status::Ok);
        QHttpHeaders kopf = antwort.headers();
        kopf.replaceOrAppend(QByteArrayView("Content-Security-Policy"), QByteArrayView(kCsp));
        kopf.replaceOrAppend(QByteArrayView("Referrer-Policy"), QByteArrayView("no-referrer"));
        antwort.setHeaders(std::move(kopf));
        return antwort;
    };
    const char *html = "text/html; charset=utf-8";
    m_http.route(QStringLiteral("/digi"), Methode::Get, [=] { return datei("digi.html", html); });
    // Ohne Anmeldung: Sprache der Anmeldeseite; prüft zugleich die Erreichbarkeit.
    m_http.route(QStringLiteral("/api/digi/v1/start"), Methode::Get, [this] {
        return jsonAntwort({200, QJsonObject{{"version", kDigiSchnittstelle}, {"sprache", m_digi.spracheVorAnmeldung()}}});
    });
    m_http.route(QStringLiteral("/digi/digi.css"), Methode::Get, [=] { return datei("digi.css", "text/css; charset=utf-8"); });
    m_http.route(QStringLiteral("/digi/digi.js"), Methode::Get,
                 [=] { return datei("digi.js", "text/javascript; charset=utf-8"); });
    m_http.route(QStringLiteral("/verwaltung/digis"), Methode::Get, [=](const QHttpServerRequest &a) {
        return verwaltungErlaubt(a, false) ? datei("verwaltung.html", html) : QHttpServerResponse(Status::Forbidden);
    });
    m_http.route(QStringLiteral("/verwaltung/verwaltung.js"), Methode::Get, [=](const QHttpServerRequest &a) {
        return verwaltungErlaubt(a, false) ? datei("verwaltung.js", "text/javascript; charset=utf-8")
                                           : QHttpServerResponse(Status::Forbidden);
    });

    // Geräte
    m_http.route(QStringLiteral("/api/digi/v1/anmelden"), Methode::Post, [this](const QHttpServerRequest &a) {
        return jsonAntwort(m_digi.anmelden(koerper(a), a.remoteAddress()));
    });
    m_http.route(QStringLiteral("/api/digi/v1/abmelden"), Methode::Post,
                 [this](const QHttpServerRequest &a) { return jsonAntwort(m_digi.abmelden(sitzungAus(a))); });
    m_http.route(QStringLiteral("/api/digi/v1/auftrag"), Methode::Get, [this](const QHttpServerRequest &a) {
        const QUrlQuery q = a.query();
        bool ok1 = false, ok2 = false;
        const int akku = q.queryItemValue(QStringLiteral("akku")).toInt(&ok1);
        const int laedt = q.queryItemValue(QStringLiteral("laedt")).toInt(&ok2);
        return jsonAntwort(m_digi.auftrag(sitzungAus(a), ok1 ? akku : -1, ok2 ? laedt : -1));
    });
    m_http.route(QStringLiteral("/api/digi/v1/runde/<arg>/entwurf"), Methode::Put,
                 [this](const QString &freigabe, const QHttpServerRequest &a) {
                     return jsonAntwort(m_digi.speichereEntwurf(sitzungAus(a), freigabe, koerper(a)));
                 });
    m_http.route(QStringLiteral("/api/digi/v1/runde/<arg>/absenden"), Methode::Post,
                 [this](const QString &freigabe, const QHttpServerRequest &a) {
                     QJsonObject k = koerper(a);
                     k.remove(QStringLiteral("_entwurf"));
                     return jsonAntwort(m_digi.sendeAb(sitzungAus(a), freigabe, k));
                 });

    // Turnierrechner (nur lokal)
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/status"), Methode::Get, [this](const QHttpServerRequest &a) {
        if (!verwaltungErlaubt(a, false))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        QJsonArray adressen;
        for (const QString &url : digiAdressen(m_port))
            adressen.append(url);
        return antwortFuer(a, QJsonObject{{"status", m_digi.status()},
                                          {"runden", m_digi.rundenUebersicht()},
                                          {"sprache", m_sprache},
                                          {"adressen", adressen}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/pins"), Methode::Get, [this](const QHttpServerRequest &a) {
        if (!verwaltungErlaubt(a, false))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        const QStringList adressen = digiAdressen(m_port);
        const QString basis = adressen.isEmpty() ? QStringLiteral("http://localhost:%1/digi").arg(m_port) : adressen.first();
        QJsonArray liste = m_digi.pinListe();
        for (int i = 0; i < liste.size(); ++i) {
            QJsonObject o = liste[i].toObject();
            o["anmeldeUrl"] = basis + QStringLiteral("#t=") + m_digi.anmeldeToken(o["id"].toInt());
            liste[i] = o;
        }
        return QHttpServerResponse(QJsonObject{{"pins", liste}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/freigabe"), Methode::Post, [this](const QHttpServerRequest &a) {
        if (!verwaltungErlaubt(a, true))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        const QJsonObject k = koerper(a);
        if (!k["frei"].toBool()) {
            m_digi.sperre(k["turnierId"].toInt(), k["runde"].toInt());
            return QHttpServerResponse(QJsonObject{{"frei", false}});
        }
        QString fehler;
        const QString id = m_digi.gibFrei(k["turnierId"].toInt(), k["runde"].toInt(), &fehler);
        if (id.isEmpty())
            return antwortFuer(a, QJsonObject{{"fehler", "freigabe"}, {"text", fehler}}, Status::UnprocessableEntity);
        return QHttpServerResponse(QJsonObject{{"frei", true}, {"freigabe", id}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/entsperren"), Methode::Post, [this](const QHttpServerRequest &a) {
        if (!verwaltungErlaubt(a, true))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        const QJsonObject k = koerper(a);
        // Begründung ist Pflicht (Protokoll der digitalen Wertung).
        const QString begruendung = k["begruendung"].toString().trimmed().left(500);
        if (begruendung.isEmpty())
            return antwortFuer(a, QJsonObject{{"fehler", "begruendung_fehlt"},
                                              {"text", QSATZ("Bitte eine Begründung für die Korrektur angeben.")}},
                                       Status::UnprocessableEntity);
        const QString wer = k["wer"].toString().trimmed().left(100);
        const bool ok = m_digi.entsperreBogen(k["turnierId"].toInt(), k["runde"].toInt(), k["wertungsrichterId"].toInt(),
                                              begruendung, wer.isEmpty() ? QSATZ("Verwaltungsseite (lokal)") : wer);
        return QHttpServerResponse(QJsonObject{{"entsperrt", ok}}, ok ? Status::Ok : Status::NotFound);
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/pins/neu"), Methode::Post, [this](const QHttpServerRequest &a) {
        if (!verwaltungErlaubt(a, true))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        m_digi.erzeugePins();
        return QHttpServerResponse(QJsonObject{{"neu", true}});
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/aktion"), Methode::Post, [this](const QHttpServerRequest &a) {
        if (!verwaltungErlaubt(a, true))
            return jsonFehler(Status::Forbidden, "nur_lokal");
        const DigiDienst::Antwort e = m_digi.verwaltungsAktion(koerper(a));
        return antwortFuer(a, e.inhalt, static_cast<Status>(e.status));
    });
    m_http.route(QStringLiteral("/api/digi/v1/verwaltung/qr"), Methode::Get, [](const QHttpServerRequest &a) {
        if (!verwaltungErlaubt(a, false))
            return QHttpServerResponse(Status::Forbidden);
        const QUrlQuery q = a.query();
        const qr::QrCode code = qr::erzeuge(q.queryItemValue(QStringLiteral("text"), QUrl::FullyDecoded).toUtf8());
        if (!code.gueltig())
            return QHttpServerResponse(Status::BadRequest);
        if (q.queryItemValue(QStringLiteral("format")) == QLatin1String("png"))
            return QHttpServerResponse("image/png", qr::alsPng(code, 8));
        return QHttpServerResponse("image/svg+xml", qr::alsSvg(code).toUtf8());
    });
}

// --- Turnierleitung (Tablet) ------------------------------------------------

void Webserver::routenLeitung()
{
    using Methode = QHttpServerRequest::Method;
    using Status = QHttpServerResponse::StatusCode;

    // Kopplung: Code gegen Sitzungskennung (Muster der digitalen Wertung).
    m_http.route(QStringLiteral("/api/kopplung/leitung"), Methode::Post, [this](const QHttpServerRequest &a) {
        const QJsonObject k = koerper(a);
        const Leitungszugang::Kopplung e =
            m_leitung.koppeln(k["code"].toString(), k["geraet"].toString(), a.remoteAddress());
        switch (e.ergebnis) {
        case Leitungszugang::Ergebnis::Ok: return QHttpServerResponse(QJsonObject{{"sitzung", e.sitzung}});
        case Leitungszugang::Ergebnis::Gesperrt:
            return QHttpServerResponse(QJsonObject{{"fehler", "zu_viele_versuche"}, {"sekunden", e.sekunden}},
                                       Status::TooManyRequests);
        case Leitungszugang::Ergebnis::CodeFalsch: return jsonFehler(Status::Unauthorized, "code_falsch");
        case Leitungszugang::Ergebnis::Ungueltig: break;
        }
        return jsonFehler(Status::BadRequest, "code_fehlt");
    });
    m_http.route(QStringLiteral("/api/kopplung/leitung/abmelden"), Methode::Post, [this](const QHttpServerRequest &a) {
        m_leitung.abmelden(sitzungAus(a));
        return QHttpServerResponse(Status::NoContent);
    });

    // Geschützte Daten: ohne gültige Sitzung 401 mit leerem Rumpf.
    const auto flaecheAus = [](const QHttpServerRequest &a) {
        bool ok = false;
        const int f = a.query().queryItemValue(QStringLiteral("flaeche")).toInt(&ok);
        return ok && f > 0 ? f : 0;
    };
    m_http.route(QStringLiteral("/api/leitung/uebersicht"), Methode::Get, [this, flaecheAus](const QHttpServerRequest &a) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return QHttpServerResponse(Status::Unauthorized);
        return antwortFuer(a, leitungUebersicht(m_veranstaltung,
                                                QDate::currentDate().toString(Qt::ISODate).toStdString(), flaecheAus(a)));
    });
    m_http.route(QStringLiteral("/api/leitung/besetzung"), Methode::Get, [this](const QHttpServerRequest &a) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return QHttpServerResponse(Status::Unauthorized);
        return antwortFuer(a, leitungBesetzung(m_veranstaltung));
    });
    m_http.route(QStringLiteral("/api/leitung/turnier/<arg>"), Methode::Get, [this](int id, const QHttpServerRequest &a) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return QHttpServerResponse(Status::Unauthorized);
        for (const Turnier &t : m_veranstaltung.turniere)
            if (t.id == id) {
                QJsonObject o = leitungTurnier(m_veranstaltung, t);
                if (const QJsonObject b = leitungBlock(m_veranstaltung, t, jetzt()); !b.isEmpty() && starteBlock)
                    o["block"] = b;
                return antwortFuer(a, o);
            }
        return QHttpServerResponse(Status::NotFound);
    });
    m_http.route(QStringLiteral("/api/leitung/turnier/<arg>/<arg>"), Methode::Get,
                 [this](int id, const QString &teil, const QHttpServerRequest &a) {
                     if (!m_leitung.pruefe(sitzungAus(a)))
                         return QHttpServerResponse(Status::Unauthorized);
                     bool ok = false;
                     const int runde = a.query().queryItemValue(QStringLiteral("runde")).toInt(&ok);
                     for (const Turnier &t : m_veranstaltung.turniere)
                         if (t.id == id)
                             return antwortFuer(a, leitungTeil(m_veranstaltung, t, teil.left(20), ok ? runde : -1));
                     return QHttpServerResponse(Status::NotFound);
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
    using Methode = QHttpServerRequest::Method;
    using Status = QHttpServerResponse::StatusCode;
    m_http.route(QStringLiteral("/zeitplan"), Methode::Get, [] {
        QFile f(QStringLiteral(":/web/zeitplan.html"));
        const QByteArray inhalt = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        return QHttpServerResponse("text/html; charset=utf-8", inhalt, inhalt.isEmpty() ? Status::NotFound : Status::Ok);
    });
    m_http.route(QStringLiteral("/api/zeitplan"), Methode::Get, [this](const QHttpServerRequest &a) {
        return QHttpServerResponse(zeitplanAnzeige(m_veranstaltung, a.query(), jetzt(), m_logo, m_sponsoren));
    });
    // Bilder liegen im Speicher; die Nummer wählt nur aus dieser Liste.
    const auto bild = [](const QByteArray &b) {
        const QByteArray typ = bildtyp(b);
        return typ.isEmpty() ? QHttpServerResponse(Status::NotFound) : QHttpServerResponse(typ, b);
    };
    m_http.route(QStringLiteral("/api/zeitplan/logo"), Methode::Get, [this, bild] { return bild(m_logo); });
    m_http.route(QStringLiteral("/api/zeitplan/sponsor/<arg>"), Methode::Get, [this, bild](int nr) {
        return bild(nr >= 0 && nr < m_sponsoren.size() ? m_sponsoren.at(nr) : QByteArray());
    });

    // Tablet der Turnierleitung: Zeitplan des Tages, „Läuft jetzt“ und Rücknahme.
    m_http.route(QStringLiteral("/api/leitung/zeitplan"), Methode::Get, [this](const QHttpServerRequest &a) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return QHttpServerResponse(Status::Unauthorized);
        return antwortFuer(a, leitungZeitplan(m_veranstaltung, jetzt(), static_cast<bool>(starteBlock), aufEnglisch(a)));
    });
    const auto melde = [this](const QHttpServerRequest &a, bool zurueck) {
        if (!m_leitung.pruefe(sitzungAus(a)))
            return QHttpServerResponse(Status::Unauthorized);
        const int id = koerper(a)["position"].toInt();
        const QString grund = !starteBlock ? QSATZ("Hier ist nur Anzeige.")
                              : id <= 0    ? QSATZ("Der Block steht nicht im Zeitplan.")
                                           : starteBlock(id, zurueck);
        return grund.isEmpty() ? QHttpServerResponse(QJsonObject{{"ok", true}})
                               : antwortFuer(a, QJsonObject{{"grund", grund}}, Status::Conflict);
    };
    m_http.route(QStringLiteral("/api/leitung/zeitplan/start"), Methode::Post,
                 [melde](const QHttpServerRequest &a) { return melde(a, false); });
    m_http.route(QStringLiteral("/api/leitung/zeitplan/zurueck"), Methode::Post,
                 [melde](const QHttpServerRequest &a) { return melde(a, true); });
}

} // namespace tz
