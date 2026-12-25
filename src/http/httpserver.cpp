#include "http/httpserver.h"
#include "http/httpverbindung.h"

#include <QNetworkProxy>
#include <QJsonDocument>
#include <QPointer>
#include <QSslConfiguration>
#include <QSslServer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

#include <algorithm>

namespace tz {

namespace {

constexpr qint64 kLesepuffer = 64 * 1024;
constexpr qint64 kSendestau = 1024 * 1024; // so viel Ungesendetes hält neue Anfragen an

QByteArray statustext(HttpStatus s)
{
    switch (s) {
    case HttpStatus::Ok: return "OK";
    case HttpStatus::NoContent: return "No Content";
    case HttpStatus::TemporaryRedirect: return "Temporary Redirect";
    case HttpStatus::BadRequest: return "Bad Request";
    case HttpStatus::Unauthorized: return "Unauthorized";
    case HttpStatus::Forbidden: return "Forbidden";
    case HttpStatus::NotFound: return "Not Found";
    case HttpStatus::RequestTimeout: return "Request Timeout";
    case HttpStatus::Conflict: return "Conflict";
    case HttpStatus::PayloadTooLarge: return "Payload Too Large";
    case HttpStatus::UnprocessableEntity: return "Unprocessable Entity";
    case HttpStatus::TooManyRequests: return "Too Many Requests";
    case HttpStatus::RequestHeaderFieldsTooLarge: return "Request Header Fields Too Large";
    case HttpStatus::NotImplemented: return "Not Implemented";
    case HttpStatus::ServiceUnavailable: return "Service Unavailable";
    case HttpStatus::VersionNotSupported: return "HTTP Version Not Supported";
    }
    return "Status";
}

std::optional<HttpMethode> methodeAus(QByteArrayView name)
{
    static constexpr std::pair<const char *, HttpMethode> alle[] = {
        {"GET", HttpMethode::Get},       {"HEAD", HttpMethode::Head},       {"POST", HttpMethode::Post},
        {"PUT", HttpMethode::Put},       {"DELETE", HttpMethode::Delete},   {"OPTIONS", HttpMethode::Options},
        {"PATCH", HttpMethode::Patch},
    };
    for (const auto &[n, m] : alle)
        if (name == QByteArrayView(n))
            return m;
    return std::nullopt;
}

bool istNamenszeichen(char c) // „tchar“, RFC 9110 5.6.2
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
           || QByteArrayView("!#$%&'*+-.^_`|~").contains(c);
}

bool istName(QByteArrayView s)
{
    return !s.isEmpty() && std::all_of(s.begin(), s.end(), istNamenszeichen);
}

bool istWert(QByteArrayView s) // Tabulator ist erlaubt, andere Steuerzeichen nicht
{
    return std::all_of(s.begin(), s.end(), [](char c) {
        const auto u = static_cast<unsigned char>(c);
        return u == '\t' || (u >= 0x20 && u != 0x7f);
    });
}

bool gleich(QByteArrayView a, QByteArrayView b)
{
    return a.compare(b, Qt::CaseInsensitive) == 0;
}

// Enthält eine Kommaliste (z. B. Connection) dieses Wort?
bool nennt(const QByteArray &liste, QByteArrayView wort)
{
    for (const QByteArray &teil : liste.split(','))
        if (gleich(teil.trimmed(), wort))
            return true;
    return false;
}

void setze(HttpKoepfe &koepfe, const QByteArray &name, const QByteArray &wert)
{
    if (!istName(name) || !istWert(wert))
        return;
    for (auto &[n, w] : koepfe)
        if (gleich(n, name)) {
            w = wert;
            return;
        }
    koepfe.append({name, wert});
}

QStringList abschnitte(const QString &pfad)
{
    return pfad.mid(1).split(QLatin1Char('/'));
}

} // namespace

// --- Anfrage und Antwort ------------------------------------------------------

QByteArray HttpAnfrage::value(QByteArrayView name) const
{
    for (const auto &[n, w] : m_koepfe)
        if (gleich(n, name))
            return w;
    return {};
}

HttpAntwort::HttpAntwort(const QJsonObject &inhalt, HttpStatus status)
    : HttpAntwort("application/json", QJsonDocument(inhalt).toJson(QJsonDocument::Compact), status)
{
}

HttpAntwort::HttpAntwort(const QByteArray &typ, const QByteArray &inhalt, HttpStatus status)
    : m_status(status), m_inhalt(inhalt)
{
    setzeKopf("Content-Type", typ);
}

void HttpAntwort::setzeKopf(const QByteArray &name, const QByteArray &wert)
{
    setze(m_koepfe, name, wert);
}

// --- Server -------------------------------------------------------------------

HttpServer::HttpServer(QObject *eltern) : QObject(eltern) {}

HttpServer::~HttpServer()
{
    // Verbindungen greifen auf den Server zu: vor seinen Mitgliedern abbauen.
    qDeleteAll(findChildren<HttpVerbindung *>(Qt::FindDirectChildrenOnly));
}

void HttpServer::setzeStandardkopf(const QByteArray &name, const QByteArray &wert)
{
    setze(m_standard, name, wert);
}

bool HttpServer::oeffne(const QHostAddress &adresse, quint16 port)
{
    schliesse();
    auto *tcp = new QTcpServer(this);
    tcp->setProxy(QNetworkProxy::NoProxy);
    if (!tcp->listen(adresse, port)) {
        delete tcp;
        return false;
    }
    m_tcp = tcp;
    connect(tcp, &QTcpServer::newConnection, this, [this, tcp] { neueVerbindung(tcp); });
    return true;
}

bool HttpServer::oeffneTls(const QHostAddress &adresse, quint16 port, const QSslConfiguration &konfiguration)
{
    if (m_tls)
        return false;
    auto *tls = new QSslServer(this);
    tls->setProxy(QNetworkProxy::NoProxy);
    tls->setSslConfiguration(konfiguration);
    if (!tls->listen(adresse, port)) {
        delete tls;
        return false;
    }
    m_tls = tls;
    // Erst nach dem Handshake (nicht newConnection): vorher ist nichts zu lesen.
    connect(tls, &QTcpServer::pendingConnectionAvailable, this, [this, tls] { neueVerbindung(tls); });
    return true;
}

quint16 HttpServer::tlsPort() const
{
    return m_tls ? m_tls->serverPort() : 0;
}

void HttpServer::gibFrei(QTcpServer *&s)
{
    if (!s)
        return;
    s->close();
    s->disconnect();
    s->deleteLater();
    s = nullptr;
}

void HttpServer::schliesseTls()
{
    gibFrei(m_tls);
}

void HttpServer::schliesse()
{
    gibFrei(m_tcp);
    gibFrei(m_tls);
    const auto offen = findChildren<HttpVerbindung *>(Qt::FindDirectChildrenOnly);
    for (HttpVerbindung *v : offen)
        v->beende();
}

quint16 HttpServer::port() const
{
    return m_tcp ? m_tcp->serverPort() : 0;
}

void HttpServer::trageEin(const QString &pfad, HttpMethode methode, int angaben, Handler handler)
{
    const QStringList teile = abschnitte(pfad);
    Q_ASSERT_X(pfad.startsWith(QLatin1Char('/')) && teile.count(QStringLiteral("<arg>")) == angaben, "HttpServer::route",
               "Zahl der <arg> passt nicht zum Handler");
    if (teile.count(QStringLiteral("<arg>")) != angaben) {
        qWarning("HTTP-Route %s verworfen: Zahl der <arg> passt nicht zum Handler", qPrintable(pfad));
        return;
    }
    m_routen.append({teile, methode, std::move(handler)});
}

HttpAntwort HttpServer::beantworte(const HttpAnfrage &a) const
{
    // Der Handler darf eine Ereignisschleife öffnen, in der der Server gelöscht
    // wird: Danach fasst diese Funktion keine Mitglieder mehr an.
    const QList<Route> routen = m_routen;
    for (const Route &r : routen) {
        if (r.methode != a.m_methode || r.pfad.size() != a.m_pfad.size())
            continue;
        QStringList angaben;
        bool passt = true;
        for (qsizetype i = 0; passt && i < r.pfad.size(); ++i) {
            if (r.pfad[i] == QLatin1String("<arg>")) {
                angaben.append(a.m_pfad[i]);
                passt = !a.m_pfad[i].isEmpty();
            } else {
                passt = r.pfad[i] == a.m_pfad[i];
            }
        }
        if (!passt)
            continue;
        if (std::optional<HttpAntwort> antwort = r.handler(angaben, a))
            return *antwort;
    }
    return HttpStatus::NotFound;
}

void HttpServer::neueVerbindung(QTcpServer *von)
{
    while (QTcpSocket *s = von == m_tcp || von == m_tls ? von->nextPendingConnection() : nullptr) {
        const auto offen = findChildren<HttpVerbindung *>(Qt::FindDirectChildrenOnly);
        const auto vonHier = std::count_if(offen.begin(), offen.end(), [&](const HttpVerbindung *v) {
            return v->gegenstelle() == s->peerAddress();
        });
        if (offen.size() >= 2 * m_grenzen.verbindungen) { // auch zum Absagen kein Platz mehr
            s->abort();
            s->deleteLater();
            continue;
        }
        auto *v = new HttpVerbindung(s, this);
        if (offen.size() >= m_grenzen.verbindungen || vonHier >= m_grenzen.verbindungenJeAdresse)
            v->weiseAb(HttpStatus::ServiceUnavailable);
    }
}

// --- Verbindung ---------------------------------------------------------------

HttpVerbindung::HttpVerbindung(QTcpSocket *socket, HttpServer *server)
    : QObject(server), m_server(server), m_socket(socket), m_gegenstelle(socket->peerAddress())
{
    m_socket->setParent(this);
    m_socket->setReadBufferSize(kLesepuffer);
    m_socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    m_frist.setSingleShot(true);
    connect(&m_frist, &QTimer::timeout, this, &HttpVerbindung::abgelaufen);
    connect(m_socket, &QTcpSocket::readyRead, this, &HttpVerbindung::plane);
    connect(m_socket, &QTcpSocket::disconnected, this, &QObject::deleteLater);
    connect(m_socket, &QTcpSocket::bytesWritten, this, [this] {
        if (m_stand != Stand::Senden)
            return;
        if (m_socket->bytesToWrite() > 0)
            setzeFrist(m_server->m_grenzen.sendenMs); // es geht voran
        if (m_socket->bytesToWrite() <= kSendestau)
            plane();
    });
    setzeFrist(m_server->m_grenzen.leerlaufMs);
    // Was vor dem Verbinden der Signale ankam, meldet readyRead nicht mehr.
    if (m_socket->bytesAvailable() > 0)
        plane();
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        deleteLater();
}

HttpVerbindung::~HttpVerbindung()
{
    m_socket->disconnect(this); // abort() meldet sonst noch „disconnected“
}

// Handler laufen nie im Signal des Sockets: Löscht einer in einer eigenen
// Ereignisschleife den Server, stünde der Socket sonst noch auf dem Stapel.
void HttpVerbindung::plane()
{
    if (!std::exchange(m_geplant, true))
        QMetaObject::invokeMethod(this, &HttpVerbindung::verarbeite, Qt::QueuedConnection);
}

void HttpVerbindung::beende()
{
    m_beenden = true;
    if (m_stand != Stand::Arbeit && m_stand != Stand::Schluss)
        schluss();
}

void HttpVerbindung::schluss()
{
    m_stand = Stand::Schluss;
    m_puffer.clear();
    setzeFrist(m_socket->bytesToWrite() > 0 ? m_server->m_grenzen.sendenMs : m_server->m_grenzen.nachlaufMs);
    m_socket->disconnectFromHost(); // schreibt vorher zu Ende
}

void HttpVerbindung::weiseAb(HttpStatus status)
{
    sende(HttpAntwort(status), false);
    // Noch nicht trennen: Ungelesenes beim Schließen verwirft die Antwort auf
    // dem Weg (RST). Bis zur Frist annehmen und wegwerfen.
    m_stand = Stand::Schluss;
    m_puffer.clear();
    setzeFrist(m_server->m_grenzen.nachlaufMs);
    m_socket->readAll();
}

void HttpVerbindung::abgelaufen()
{
    switch (m_stand) {
    case Stand::Arbeit: return; // der Handler wartet, nicht die Gegenstelle
    case Stand::Empfang: weiseAb(HttpStatus::RequestTimeout); return;
    case Stand::Leerlauf: schluss(); return;
    case Stand::Senden:
    case Stand::Schluss: m_socket->abort(); return; // „disconnected“ räumt auf
    }
}

void HttpVerbindung::verarbeite()
{
    m_geplant = false;
    if (m_stand == Stand::Arbeit || !m_socket->isOpen())
        return; // Ereignisschleife im Handler: erst diese Anfrage zu Ende
    if (m_stand == Stand::Schluss) {
        m_socket->readAll();
        return;
    }
    const QPointer<HttpVerbindung> selbst(this);
    for (;;) {
        if (m_socket->bytesToWrite() > kSendestau)
            return; // bytesWritten macht weiter
        if (m_puffer.size() < qMax<qsizetype>(kLesepuffer, m_rumpfLaenge))
            m_puffer += m_socket->readAll();
        if (m_puffer.isEmpty()) {
            if (m_stand == Stand::Senden && m_socket->bytesToWrite() == 0) {
                m_stand = Stand::Leerlauf;
                setzeFrist(m_server->m_grenzen.leerlaufMs);
            }
            return;
        }
        if (m_stand != Stand::Empfang) {
            m_stand = Stand::Empfang;
            setzeFrist(m_server->m_grenzen.anfrageMs);
        }
        if (m_rumpfLaenge < 0) {
            switch (liesKopf()) {
            case Gelesen::Unvollstaendig: return;
            case Gelesen::Fehler: weiseAb(m_fehler); return;
            case Gelesen::Fertig: break;
            }
        }
        if (m_puffer.size() < m_rumpfLaenge) {
            if (m_socket->bytesAvailable() > 0)
                continue; // der Lesepuffer ist kleiner als der Rumpf
            return;
        }
        m_anfrage.m_rumpf = m_puffer.first(m_rumpfLaenge);
        m_puffer.remove(0, m_rumpfLaenge);
        m_rumpfLaenge = -1;
        m_gesucht = 0;

        m_stand = Stand::Arbeit;
        m_frist.stop();
        const HttpAnfrage anfrage = std::exchange(m_anfrage, {});
        const HttpAntwort antwort = m_server->beantworte(anfrage);
        if (!selbst)
            return; // im Handler abgebaut
        if (m_socket->state() != QAbstractSocket::ConnectedState) {
            m_stand = Stand::Schluss;
            return;
        }
        const bool offen = m_offenHalten && !m_beenden;
        sende(antwort, offen);
        if (!offen)
            schluss();
        else if (!m_puffer.isEmpty() || m_socket->bytesAvailable() > 0) // nächste Anfrage, andere kommen auch dran
            plane();
        return;
    }
}

HttpVerbindung::Gelesen HttpVerbindung::liesKopf()
{
    const auto fehler = [this](HttpStatus s) {
        m_fehler = s;
        return Gelesen::Fehler;
    };
    while (m_puffer.startsWith("\r\n")) { // RFC 9112 2.2: Leerzeilen davor übergehen
        m_puffer.remove(0, 2);
        m_gesucht = 0;
    }
    const qsizetype ende = m_puffer.indexOf("\r\n\r\n", m_gesucht);
    const qsizetype grenze = m_server->m_grenzen.kopfBytes;
    if (ende > grenze || (ende < 0 && m_puffer.size() > grenze))
        return fehler(HttpStatus::RequestHeaderFieldsTooLarge);
    if (ende < 0) {
        m_gesucht = qMax<qsizetype>(0, m_puffer.size() - 3);
        return Gelesen::Unvollstaendig;
    }
    const QByteArray kopf = m_puffer.first(ende);
    m_puffer.remove(0, ende + 4);

    QList<QByteArray> zeilen = kopf.split('\n');
    for (qsizetype i = 0; i < zeilen.size(); ++i) {
        if (i + 1 < zeilen.size()) {
            if (!zeilen[i].endsWith('\r'))
                return fehler(HttpStatus::BadRequest); // einzelnes LF
            zeilen[i].chop(1);
        }
        if (!istWert(zeilen[i])) // auch einzelnes CR und NUL
            return fehler(HttpStatus::BadRequest);
    }

    // Anfragezeile: genau „METHODE /ziel HTTP/1.x“
    const QList<QByteArray> erste = zeilen.takeFirst().split(' ');
    if (erste.size() != 3 || !istName(erste[0]) || !erste[1].startsWith('/') || !erste[2].startsWith("HTTP/"))
        return fehler(HttpStatus::BadRequest);
    if (erste[2] != "HTTP/1.1" && erste[2] != "HTTP/1.0")
        return fehler(HttpStatus::VersionNotSupported);

    HttpAnfrage a;
    a.m_gegenstelle = m_gegenstelle;
    a.m_verschluesselt = qobject_cast<QSslSocket *>(m_socket) != nullptr;
    for (const QByteArray &zeile : std::as_const(zeilen)) {
        const qsizetype p = zeile.indexOf(':');
        // Fortsetzungszeilen und Leerzeichen vor dem Doppelpunkt fallen hier durch.
        if (p < 0 || !istName(QByteArrayView(zeile).first(p)))
            return fehler(HttpStatus::BadRequest);
        a.m_koepfe.append({zeile.first(p), zeile.mid(p + 1).trimmed()});
    }

    // Länge des Rumpfs: Unklares wird abgelehnt, nie geraten.
    qsizetype laenge = 0;
    bool genannt = false;
    bool verlaengert = false;
    for (const auto &[name, wert] : std::as_const(a.m_koepfe)) {
        if (gleich(name, "Transfer-Encoding"))
            return fehler(HttpStatus::NotImplemented);
        if (gleich(name, "Expect") && gleich(wert, "100-continue"))
            verlaengert = true;
        if (!gleich(name, "Content-Length"))
            continue;
        if (wert.isEmpty() || !std::all_of(wert.begin(), wert.end(), [](char c) { return c >= '0' && c <= '9'; }))
            return fehler(HttpStatus::BadRequest);
        bool ok = false;
        const qulonglong n = wert.toULongLong(&ok);
        if (!ok || n > static_cast<qulonglong>(m_server->m_grenzen.rumpfBytes))
            return fehler(HttpStatus::PayloadTooLarge);
        if (genannt && laenge != static_cast<qsizetype>(n))
            return fehler(HttpStatus::BadRequest);
        laenge = static_cast<qsizetype>(n);
        genannt = true;
    }

    const std::optional<HttpMethode> methode = methodeAus(erste[0]);
    if (!methode)
        return fehler(HttpStatus::NotImplemented);
    a.m_methode = *methode;

    // Erst zerlegen, dann entschlüsseln: %2F bleibt innerhalb eines Abschnitts.
    const QByteArray ziel = erste[1].first(erste[1].contains('#') ? erste[1].indexOf('#') : erste[1].size());
    const qsizetype frage = ziel.indexOf('?');
    const QByteArray pfad = frage < 0 ? ziel : ziel.first(frage);
    for (const QByteArray &teil : pfad.mid(1).split('/'))
        a.m_pfad.append(QString::fromUtf8(QByteArray::fromPercentEncoding(teil)));
    if (frage >= 0)
        a.m_query = QUrlQuery(QUrl::fromEncoded("http://x/" + ziel.mid(frage)));

    const QByteArray verbindung = a.value("Connection");
    m_offenHalten = erste[2] == "HTTP/1.1" ? !nennt(verbindung, "close") : nennt(verbindung, "keep-alive");
    if (verlaengert && laenge > m_puffer.size())
        m_socket->write("HTTP/1.1 100 Continue\r\n\r\n");
    m_anfrage = std::move(a);
    m_rumpfLaenge = laenge;
    return Gelesen::Fertig;
}

void HttpVerbindung::sende(const HttpAntwort &a, bool offenHalten)
{
    HttpKoepfe koepfe = a.koepfe();
    for (const auto &[name, wert] : std::as_const(m_server->m_standard))
        setze(koepfe, name, wert);
    if (a.status() != HttpStatus::NoContent)
        setze(koepfe, "Content-Length", QByteArray::number(a.inhalt().size()));
    setze(koepfe, "Connection", offenHalten ? "keep-alive" : "close");

    QByteArray aus = "HTTP/1.1 " + QByteArray::number(static_cast<int>(a.status())) + ' ' + statustext(a.status()) + "\r\n";
    for (const auto &[name, wert] : std::as_const(koepfe))
        aus += name + ": " + wert + "\r\n";
    aus += "\r\n";
    if (a.status() != HttpStatus::NoContent)
        aus += a.inhalt();
    m_stand = Stand::Senden;
    setzeFrist(m_server->m_grenzen.sendenMs);
    m_socket->write(aus);
}

} // namespace tz
