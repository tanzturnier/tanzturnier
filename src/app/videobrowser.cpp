#include "videobrowser.h"

#include "http/httpserver.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QMutex>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QTimer>
#include <QUrl>
#include <QWebSocket>
#include <QWebSocketServer>
#include <QtEndian>

#include <algorithm>
#include <atomic>
#include <cstring>

namespace tz {

namespace {

constexpr quint32 kKennungGanz = 0x315a5401;  // „\x01TZ1“
constexpr quint32 kKennungTeil = 0x315a5402;
constexpr quint32 kUnveraendert = 0, kFarbe = 1u << 30, kPunkte = 2u << 30, kZahl = (1u << 30) - 1;
constexpr qsizetype kKopf = 16;
constexpr int kZuschauer = 16;              // gleichzeitig, darüber wird abgewiesen
constexpr qint64 kStau = 6 * 1024 * 1024;   // so viel Ungesendetes, dann lieber Bilder auslassen

// Wort, wie es der Canvas erwartet: R, G, B, A mit einfachem Alpha.
quint32 canvaswort(QRgb p)
{
    const QRgb q = qAlpha(p) == 255 ? p : qUnpremultiply(p);
    return qToLittleEndian(static_cast<quint32>(qRed(q)) | static_cast<quint32>(qGreen(q)) << 8
                           | static_cast<quint32>(qBlue(q)) << 16 | static_cast<quint32>(qAlpha(q)) << 24);
}

// Bis wohin die Zeile ab `x` einfarbig ist (`b`: Breite).
inline int flaechenende(const QRgb *neu, int x, int b)
{
    int bis = x + 1;
    while (bis < b && neu[bis] == neu[x])
        ++bis;
    return bis;
}

// Bis eine Fläche oder ein gegenüber `alt` gleiches Stück beginnt.
inline int punkteende(const QRgb *neu, const QRgb *alt, int x, int b)
{
    int bis = x;
    while (bis < b && neu[bis] != alt[bis] && !(bis + 2 < b && neu[bis] == neu[bis + 1] && neu[bis] == neu[bis + 2]))
        ++bis;
    return bis;
}

} // namespace

QByteArray kodiereBildwechsel(const QImage &vorher, const QImage &bild, double ms)
{
    const bool ganz = vorher.size() != bild.size();
    const int b = bild.width();
    QByteArray aus;
    aus.reserve(64 * 1024);
    auto wort = [&aus](quint32 w) {
        aus.append(reinterpret_cast<const char *>(&w), sizeof w);
    };
    auto zahl = [&wort](quint32 art, qint64 n) { wort(qToLittleEndian(art | static_cast<quint32>(n))); };
    wort(qToLittleEndian(ganz ? kKennungGanz : kKennungTeil));
    wort(qToLittleEndian(static_cast<quint32>(b) | static_cast<quint32>(bild.height()) << 16));
    char zeit[8];
    qToLittleEndian(ms, zeit);
    aus.append(zeit, sizeof zeit);

    const QList<QRgb> leer(ganz ? b : 0, 0u); // ein ganzes Bild ist der Unterschied zu „durchsichtig“
    qint64 gleich = 0;
    bool anders = ganz;
    for (int y = 0; y < bild.height(); ++y) {
        const auto *neu = reinterpret_cast<const QRgb *>(bild.constScanLine(y));
        const auto *alt = ganz ? leer.constData() : reinterpret_cast<const QRgb *>(vorher.constScanLine(y));
        if (std::memcmp(neu, alt, static_cast<std::size_t>(b) * sizeof(QRgb)) == 0) {
            gleich += b;
            continue;
        }
        anders = true;
        for (int x = 0; x < b;) {
            if (neu[x] == alt[x]) {
                ++gleich;
                ++x;
                continue;
            }
            if (gleich > 0)
                zahl(kUnveraendert, std::exchange(gleich, 0));
            int bis = flaechenende(neu, x, b);
            if (bis - x >= 3) {
                zahl(kFarbe, bis - x);
                wort(canvaswort(neu[x]));
                x = bis;
                continue;
            }
            // Einzelne Punkte, bis wieder eine Fläche oder ein gleiches Stück beginnt.
            bis = punkteende(neu, alt, x, b);
            zahl(kPunkte, bis - x);
            for (; x < bis; ++x)
                wort(canvaswort(neu[x]));
        }
    }
    return anders ? aus : QByteArray();
}

bool dekodiereBildwechsel(const QByteArray &nachricht, QImage &bild, double *ms)
{
    if (nachricht.size() < kKopf || nachricht.size() % 4 != 0)
        return false;
    const char *d = nachricht.constData();
    const qsizetype worte = nachricht.size() / 4;
    auto lies = [d](qsizetype i) { return qFromLittleEndian<quint32>(d + i * 4); };
    const QSize g(static_cast<int>(lies(1) & 0xffff), static_cast<int>(lies(1) >> 16));
    if (lies(0) == kKennungGanz) {
        bild = QImage(g, QImage::Format_RGBA8888);
        bild.fill(Qt::transparent);
    } else if (lies(0) != kKennungTeil || bild.size() != g || bild.format() != QImage::Format_RGBA8888) {
        return false;
    }
    if (ms)
        *ms = qFromLittleEndian<double>(d + 8);
    auto *ziel = reinterpret_cast<quint32 *>(bild.bits()); // RGBA8888 hat keine Lücken am Zeilenende
    const qint64 alle = static_cast<qint64>(g.width()) * g.height();
    qint64 p = 0;
    for (qsizetype i = kKopf / 4; i < worte;) {
        const quint32 w = lies(i++);
        const qint64 n = w & kZahl;
        const quint32 art = w & ~kZahl;
        if (p + n > alle || (art == kFarbe && i >= worte) || (art == kPunkte && i + n > worte) || art == (3u << 30))
            return false;
        if (art == kFarbe)
            std::fill_n(ziel + p, n, qToLittleEndian(lies(i++)));
        else if (art == kPunkte)
            for (qint64 k = 0; k < n; ++k)
                ziel[p + k] = qToLittleEndian(lies(i++));
        p += n;
    }
    return true;
}

QString eigeneNetzadresse()
{
    for (const QNetworkInterface &k : QNetworkInterface::allInterfaces()) {
        if (!(k.flags() & QNetworkInterface::IsUp) || !(k.flags() & QNetworkInterface::IsRunning))
            continue;
        for (const QNetworkAddressEntry &e : k.addressEntries())
            if (const QHostAddress a = e.ip(); a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback() && !a.isLinkLocal())
                return a.toString();
    }
    return QStringLiteral("127.0.0.1");
}

QString browserAdresse(const QString &schluessel, bool netz, quint16 port)
{
    return QStringLiteral("http://%1:%2/quelle/%3").arg(netz ? eigeneNetzadresse() : QStringLiteral("127.0.0.1")).arg(port).arg(schluessel);
}

namespace {

// Seite und Bilder in einem eigenen Faden: Weder das Turnierbüro noch ein
// langsamer Empfänger hält die Bewegung oder den Bildgeber auf.
class Quelldienst final : public QObject {
public:
    std::atomic_int zuschauer = 0;
    std::atomic_int rot = -1; // Rotlicht aus OBS, -1 = unbekannt

    bool starte(const QString &schluessel, bool netz, quint16 port)
    {
        m_schluessel = schluessel;
        const QHostAddress adresse(netz ? QHostAddress::AnyIPv4 : QHostAddress::LocalHost);
        m_http = new HttpServer(this);
        m_ws = new QWebSocketServer(QStringLiteral("Tanzturnier"), QWebSocketServer::NonSecureMode, this);
        m_ws->setProxy(QNetworkProxy::NoProxy);
        m_http->setzeStandardkopf("Cache-Control", "no-store");
        m_http->setzeStandardkopf("Referrer-Policy", "no-referrer");
        m_http->setzeStandardkopf("X-Content-Type-Options", "nosniff");
        m_http->route(QStringLiteral("/quelle/<arg>"), HttpMethode::Get, [this](const QString &s) {
            if (s != m_schluessel)
                return HttpAntwort(HttpStatus::Forbidden);
            QFile f(QStringLiteral(":/videoweb/quelle.html"));
            if (!f.open(QIODevice::ReadOnly))
                return HttpAntwort(HttpStatus::NotFound);
            return HttpAntwort("text/html; charset=utf-8", f.readAll());
        });
        connect(m_ws, &QWebSocketServer::newConnection, this, [this] { nimmAn(); });
        if (!m_http->oeffne(adresse, port) || !m_ws->listen(adresse, static_cast<quint16>(m_http->port() + 1)))
            return false;
        // Lebenszeichen: Die Seite wird leer, wenn das Programm nicht mehr da ist.
        auto *puls = new QTimer(this);
        connect(puls, &QTimer::timeout, this, [this] {
            for (auto it = m_offen.begin(); it != m_offen.end(); ++it)
                it.key()->sendTextMessage(QStringLiteral("da"));
        });
        puls->start(1000);
        return true;
    }

    // Aus dem Faden des Bildgebers. Kommt der Dienst nicht nach, zählt nur das neueste Bild.
    void lege(const QImage &bild, double ms)
    {
        const QMutexLocker halt(&m_sperre);
        m_neu = bild;
        m_neuMs = ms;
        if (!std::exchange(m_gemeldet, true))
            QMetaObject::invokeMethod(this, [this] { hole(); }, Qt::QueuedConnection);
    }

private:
    struct Zuschauer {
        bool ganz = true; // hat noch kein Bild oder eins ausgelassen
        int aktiv = -1;   // in OBS gerade auf Sendung?
    };

    void hole()
    {
        QImage neu;
        double ms = 0;
        {
            const QMutexLocker halt(&m_sperre);
            m_gemeldet = false;
            neu = std::exchange(m_neu, {});
            ms = m_neuMs;
        }
        if (neu.isNull())
            return;
        const QByteArray teil = m_offen.isEmpty() ? QByteArray() : kodiereBildwechsel(m_bild, neu, ms);
        const bool ganz = m_bild.isNull();
        m_bild = neu;
        m_ms = ms;
        if (teil.isEmpty())
            return;
        for (auto it = m_offen.begin(); it != m_offen.end(); ++it) {
            if (it->ganz && !ganz) {
                bringeGanz(it.key(), *it);
            } else if (it.key()->bytesToWrite() > kStau) {
                it->ganz = true; // zu langsam: auslassen, danach das ganze Bild
            } else {
                it.key()->sendBinaryMessage(teil);
                it->ganz = false;
            }
        }
    }

    void bringeGanz(QWebSocket *s, Zuschauer &z)
    {
        if (m_bild.isNull() || s->bytesToWrite() > kStau)
            return;
        s->sendBinaryMessage(kodiereBildwechsel(QImage(), m_bild, m_ms));
        z.ganz = false;
    }

    void nimmAn()
    {
        while (QWebSocket *s = m_ws->nextPendingConnection()) {
            s->setParent(this);
            s->setMaxAllowedIncomingMessageSize(64);
            connect(s, &QWebSocket::disconnected, this, [this, s] {
                m_offen.remove(s);
                zaehle();
                s->deleteLater();
            });
            if (s->requestUrl().path().mid(1) != m_schluessel || m_offen.size() >= kZuschauer) {
                s->close(QWebSocketProtocol::CloseCodePolicyViolated);
                continue;
            }
            m_offen.insert(s, {});
            connect(s, &QWebSocket::textMessageReceived, this, [this, s](const QString &t) {
                const auto it = m_offen.find(s);
                if (it == m_offen.end())
                    return;
                if (t == QLatin1String("aktiv") || t == QLatin1String("inaktiv"))
                    it->aktiv = t == QLatin1String("aktiv") ? 1 : 0;
                zaehle();
            });
            // Nach einem Stau das Ausgelassene nachholen, auch wenn das Bild inzwischen steht.
            connect(s, &QWebSocket::bytesWritten, this, [this, s] {
                if (const auto it = m_offen.find(s); it != m_offen.end() && it->ganz && s->bytesToWrite() == 0)
                    bringeGanz(s, *it);
            });
            zaehle();
            bringeGanz(s, m_offen[s]);
        }
    }

    void zaehle()
    {
        zuschauer = static_cast<int>(m_offen.size());
        int r = -1;
        for (const Zuschauer &z : std::as_const(m_offen))
            r = std::max(r, z.aktiv);
        rot = r;
    }

    QString m_schluessel;
    HttpServer *m_http = nullptr;
    QWebSocketServer *m_ws = nullptr;
    QHash<QWebSocket *, Zuschauer> m_offen;
    QImage m_bild; // was die Zuschauer sehen
    double m_ms = 0;

    QMutex m_sperre; // für die drei darunter
    QImage m_neu;
    double m_neuMs = 0;
    bool m_gemeldet = false;
};

class BrowserSenke final : public Videosenke {
    Q_DECLARE_TR_FUNCTIONS(tz::BrowserSenke)
public:
    BrowserSenke(const QString &schluessel, bool netz, quint16 port) : m_schluessel(schluessel), m_netz(netz), m_port(port) {}
    ~BrowserSenke() override { schliesse(); }

    bool oeffne(const Videoformat &f, QString *fehler) override
    {
        m_dienst = new Quelldienst;
        m_dienst->moveToThread(&m_faden);
        QObject::connect(&m_faden, &QThread::finished, m_dienst, &QObject::deleteLater);
        m_faden.start(QThread::HighPriority);
        bool gut = false;
        QMetaObject::invokeMethod(m_dienst, [&] { gut = m_dienst->starte(m_schluessel, m_netz, m_port); }, Qt::BlockingQueuedConnection);
        if (!gut) {
            *fehler = tr("Port %1 oder %2 ist belegt. Läuft das Programm zweimal?").arg(m_port).arg(m_port + 1);
            return false;
        }
        return Videosenke::oeffne(f, fehler);
    }

    bool sende(const QImage &bild, qint64 nr, QString *) override
    {
        if (bild.cacheKey() == m_letztes)
            return true;
        m_letztes = bild.cacheKey();
        // Eigene Kopie: In dieses Bild zeichnet der Bildgeber beim übernächsten Mal wieder.
        m_dienst->lege(bild.copy(), static_cast<double>(nr) * m_format.dauerMs());
        return true;
    }

    void schliesse() override
    {
        m_faden.quit();
        m_faden.wait();
        m_dienst = nullptr;
    }

    QString stand() const override
    {
        const int n = m_dienst ? m_dienst->zuschauer.load() : 0;
        return n <= 0 ? tr("nirgends geöffnet") : n == 1 ? tr("1-mal geöffnet") : tr("%1-mal geöffnet").arg(n);
    }
    bool kannVideo() const override { return false; } // jedes Bild wäre ganz neu, unkomprimiert 8 MB
    int aufSendung() const override { return m_dienst ? m_dienst->rot.load() : -1; }

private:
    const QString m_schluessel;
    const bool m_netz;
    const quint16 m_port;
    QThread m_faden;
    Quelldienst *m_dienst = nullptr; // lebt in m_faden
    qint64 m_letztes = -1;
};

} // namespace

std::unique_ptr<Videosenke> browserSenke(const QString &schluessel, bool netz, quint16 port)
{
    return std::make_unique<BrowserSenke>(schluessel, netz, port);
}

} // namespace tz
