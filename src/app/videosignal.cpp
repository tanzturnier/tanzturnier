#include "videosignal.h"

#include <QGuiApplication>
#include <QCoreApplication>
#include <QCloseEvent>
#include <QElapsedTimer>
#include <QMutexLocker>
#include <QPainter>
#include <QPointer>
#include <QScreen>
#include <QSemaphore>
#include <QThreadPool>
#include <QTime>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>

#ifdef Q_OS_WIN
#include <windows.h>
#include <timeapi.h>
#endif

namespace tz {

const QList<Videoformat> &videoformate()
{
    static const QList<Videoformat> alle = [] {
        QList<Videoformat> l;
        for (const auto &[h, b] : {std::pair(1080, 1920), std::pair(2160, 3840)}) {
            const QString p = QString::number(h);
            l << Videoformat{p + QStringLiteral("p50"), b, h, 50, 1, false}
              << Videoformat{p + QStringLiteral("p59,94"), b, h, 60000, 1001, false}
              << Videoformat{p + QStringLiteral("p60"), b, h, 60, 1, false}
              << Videoformat{p + QStringLiteral("p25"), b, h, 25, 1, false}
              << Videoformat{p + QStringLiteral("p29,97"), b, h, 30000, 1001, false};
        }
        l << Videoformat{QStringLiteral("1080i50"), 1920, 1080, 25, 1, true}
          << Videoformat{QStringLiteral("1080i59,94"), 1920, 1080, 30000, 1001, true};
        return l;
    }();
    return alle;
}

Videoformat videoformat(const QString &name)
{
    for (const Videoformat &f : videoformate())
        if (f.name == name)
            return f;
    return videoformate().first();
}

void zeichneInStreifen(QImage &bild, const std::function<void(QPainter &, const QRect &)> &male)
{
    // Ein eigener Vorrat: Der allgemeine ist vielleicht mit Druck oder Export belegt.
    // Kein Elternobjekt: Er entsteht im Faden, der zuerst zeichnet.
    static QThreadPool *vorrat = [] {
        auto *p = new QThreadPool;
        p->setMaxThreadCount(std::clamp(QThread::idealThreadCount() - 1, 1, 7));
        p->setExpiryTimeout(-1);
        return p;
    }();
    const int n = std::min(vorrat->maxThreadCount() + 1, std::max(1, bild.height() / 128));
    uchar *daten = bild.bits(); // löst eine geteilte Kopie hier, nicht in den Streifen
    const QRect ganz(QPoint(0, 0), bild.size());
    const qsizetype zeile = bild.bytesPerLine();
    // Schmale Streifen reihum: Einblendungen liegen oft nur unten oder nur oben.
    const int streifen = n == 1 ? 1 : n * 4;
    std::atomic_int naechster = 0;
    auto arbeite = [&] {
        for (int i = naechster++; i < streifen; i = naechster++) {
            const int von = bild.height() * i / streifen;
            const int bis = bild.height() * (i + 1) / streifen;
            QImage teil(daten + von * zeile, bild.width(), bis - von, zeile, bild.format());
            QPainter p(&teil);
            p.translate(0, -von);
            male(p, ganz);
        }
    };
    QSemaphore fertig;
    int helfer = 0;
    for (int i = 1; i < n; ++i) {
        // Ist kein Faden frei, macht der eigene die Arbeit mit.
        if (vorrat->tryStart([&] { arbeite(); fertig.release(); }))
            ++helfer;
    }
    arbeite();
    fertig.acquire(helfer);
}

// ---------------------------------------------------------------------------
// Senke: Takt nach der Uhr des Rechners
// ---------------------------------------------------------------------------

namespace {

// Auf die Millisekunde genau warten. Windows weckt sonst nur in Stufen von bis zu
// 15,6 ms; bei 50 Bildern je Sekunde ruckelte es, ohne dass ein Bild fehlt.
void schlafeBis(std::chrono::steady_clock::time_point ziel)
{
#ifdef Q_OS_WIN
    struct Wecker {
        // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION = 2, ab Windows 10 Fassung 1803.
        HANDLE h = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002, TIMER_ALL_ACCESS);
        bool grob = h == nullptr;
        Wecker()
        {
            if (grob)
                timeBeginPeriod(1);
        }
        ~Wecker()
        {
            if (h)
                CloseHandle(h);
            if (grob)
                timeEndPeriod(1);
        }
    };
    thread_local Wecker wecker;
    if (wecker.h) {
        const auto rest = std::chrono::duration_cast<std::chrono::nanoseconds>(ziel - std::chrono::steady_clock::now()).count();
        LARGE_INTEGER wann;
        wann.QuadPart = -std::max<long long>(1, rest / 100); // relativ, in 100 ns
        if (rest > 0 && SetWaitableTimer(wecker.h, &wann, 0, nullptr, nullptr, FALSE)) {
            WaitForSingleObject(wecker.h, INFINITE);
            return;
        }
    }
#endif
    std::this_thread::sleep_until(ziel);
}

} // namespace

bool Videosenke::oeffne(const Videoformat &f, QString *)
{
    m_format = f;
    m_beginn = std::chrono::steady_clock::now();
    return true;
}

qint64 Videosenke::warte(qint64 nr)
{
    // Aus dem Beginn gerechnet, nicht aufaddiert: So entsteht über Stunden kein Versatz.
    const auto zeitpunkt = [this](qint64 n) {
        return m_beginn + std::chrono::nanoseconds(static_cast<qint64>(std::llround(static_cast<double>(n) * m_format.dauerMs() * 1e6)));
    };
    const auto jetzt = std::chrono::steady_clock::now();
    if (jetzt < zeitpunkt(nr)) {
        schlafeBis(zeitpunkt(nr));
        m_abweichungMs = std::max(m_abweichungMs, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - zeitpunkt(nr)).count());
        return nr;
    }
    const double her = std::chrono::duration<double, std::milli>(jetzt - m_beginn).count();
    return std::max(nr, static_cast<qint64>(her / m_format.dauerMs()));
}

// ---------------------------------------------------------------------------
// Senke: Key und Fill auf zwei Bildschirmen
// ---------------------------------------------------------------------------

QImage keybild(const QImage &bild)
{
    QImage k(bild.size(), QImage::Format_RGB32);
    for (int y = 0; y < bild.height(); ++y) {
        const auto *von = reinterpret_cast<const quint32 *>(bild.constScanLine(y));
        auto *nach = reinterpret_cast<quint32 *>(k.scanLine(y));
        for (int x = 0; x < bild.width(); ++x)
            nach[x] = 0xff000000u | (von[x] >> 24) * 0x010101u;
    }
    return k;
}

namespace {

class Schirmfenster final : public QWidget {
public:
    explicit Schirmfenster(QScreen *schirm)
    {
        setAttribute(Qt::WA_OpaquePaintEvent);
        setAttribute(Qt::WA_QuitOnClose, false);
        setWindowFlag(Qt::FramelessWindowHint);
        setCursor(Qt::BlankCursor);
        setGeometry(schirm->geometry());
        showFullScreen();
    }
    QImage bild;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        // 16:9 eingepasst, Rest schwarz; bei passender Auflösung Punkt für Punkt.
        const QSize g = QSize(16, 9).scaled(size(), Qt::KeepAspectRatio);
        const QRect r(QPoint((width() - g.width()) / 2, (height() - g.height()) / 2), g);
        if (r != rect() || bild.isNull())
            p.fillRect(rect(), Qt::black);
        p.setRenderHint(QPainter::SmoothPixmapTransform, bild.size() != (QSizeF(g) * devicePixelRatio()).toSize());
        p.drawImage(r, bild);
    }
    void closeEvent(QCloseEvent *e) override { e->ignore(); } // beendet wird im Steuerfenster
};

class SchirmSenke final : public Videosenke {
public:
    SchirmSenke(QScreen *fill, QScreen *key)
        : m_fill(new Schirmfenster(fill)), m_key(new Schirmfenster(key))
    {
        // Kabel gezogen: sofort verstecken, sonst schiebt das System die Vollbilder
        // über die Bedienung. Der Weg gilt dann als gefallen und wird neu versucht.
        m_wache = QObject::connect(qApp, &QGuiApplication::screenRemoved, m_fill, [this, fill, key](QScreen *weg) {
            if (weg != fill && weg != key)
                return;
            m_weg = true;
            m_fill->hide();
            m_key->hide();
        });
    }
    ~SchirmSenke() override
    {
        // Stirbt mit dem Bildgeber, also in der Oberfläche.
        QObject::disconnect(m_wache);
        delete m_fill;
        delete m_key;
    }
    bool sende(const QImage &bild, qint64, QString *fehler) override
    {
        if (m_weg) {
            *fehler = QCoreApplication::translate("tz::VideoSignalzeile", "Einer der beiden Bildschirme ist weg.");
            return false;
        }
        if (bild.cacheKey() == m_letztes || m_unterwegs.exchange(true))
            return true; // unverändert, oder die Oberfläche hat das vorige noch nicht gezeigt
        m_letztes = bild.cacheKey();
        // Eigene Kopie: Die Oberfläche zeichnet, wann sie dazu kommt. Durchsichtig ist
        // dabei schwarz, so wie ein Fill-Signal aussehen muss.
        QImage fill = bild.copy();
        fill.reinterpretAsFormat(QImage::Format_RGB32);
        const QImage key = keybild(bild);
        QMetaObject::invokeMethod(m_fill, [this, fill, key] {
            m_unterwegs = false;
            m_fill->bild = fill;
            m_key->bild = key;
            m_fill->repaint();
            m_key->repaint();
        }, Qt::QueuedConnection);
        return true;
    }

private:
    Schirmfenster *m_fill;
    Schirmfenster *m_key;
    qint64 m_letztes = 0;
    std::atomic_bool m_unterwegs = false;
    std::atomic_bool m_weg = false;
    QMetaObject::Connection m_wache;
};

} // namespace

std::unique_ptr<Videosenke> schirmSenke(QScreen *fill, QScreen *key)
{
    return std::make_unique<SchirmSenke>(fill, key);
}

// Ohne Sprung in der Schleife, damit der Übersetzer sie in Vektorbefehle fasst:
// (a + 1) & 0xFE ist genau für a = 0 und a = 255 null.
bool hatTeilalpha(const QImage &bild)
{
    for (int y = 0; y < bild.height(); ++y) {
        const auto *z = reinterpret_cast<const QRgb *>(bild.constScanLine(y));
        const int n = bild.width();
        quint32 teil = 0;
        for (int x = 0; x < n; ++x)
            teil |= ((z[x] >> 24) + 1) & 0xFE;
        if (teil)
            return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Bildgeber
// ---------------------------------------------------------------------------

Videosignal::Videosignal(std::unique_ptr<Videosenke> senke, const Videoformat &f, bool durchsichtig, QObject *eltern)
    : QThread(eltern)
    , m_senke(std::move(senke))
    , m_format(f)
    , m_durchsichtig(durchsichtig)
{
}

Videosignal::~Videosignal()
{
    halteAn();
}

void Videosignal::halteAn()
{
    m_halt = true;
    wait();
}

void Videosignal::zeige(const Videoszene &s, const Videogestaltung &g)
{
    const QMutexLocker halt(&m_sperre);
    m_szene = s;
    m_gestaltung = g;
    if (m_durchsichtig)
        m_gestaltung.hintergrund = Videohintergrund::Durchsichtig;
    m_neu = true;
}

void Videosignal::setzeTestbild(bool an, const QString &text)
{
    const QMutexLocker halt(&m_sperre);
    m_testbild = an;
    m_testtext = text;
    m_neu = true;
}

Videosignal::Stand Videosignal::stand() const
{
    const QMutexLocker halt(&m_sperre);
    return m_stand;
}

// Was die Schleife von Bild zu Bild behält.
struct Videosignal::Bildlauf {
    // Zwei Bilder im Wechsel: Das gesendete liest die Senke womöglich noch.
    QImage bilder[2], halb;
    int aktuell = 0;
    Videoablauf ablauf;
    Videogestaltung g;
    bool testbild = false;
    QString testtext;
    QTime uhr;
    double summeMs = 0;
    qint64 gezeichnet = 0;
    quint64 videonummer = 0;
};

void Videosignal::run()
{
    Bildlauf l;
    for (QImage &b : l.bilder) {
        b = QImage(m_format.breite, m_format.hoehe, QImage::Format_ARGB32_Premultiplied);
        b.fill(Qt::transparent);
    }
    QString fehler; // erst nach dem Anlegen der Bilder öffnen: Damit beginnt der Takt
    if (!m_senke->oeffne(m_format, &fehler)) {
        m_senke->schliesse();
        emit gefallen(fehler);
        return;
    }
    emit begonnen();

    for (qint64 nr = 0; !m_halt;) {
        const qint64 faellig = m_senke->warte(nr);
        if (m_halt)
            break;
        const double jetzt = static_cast<double>(faellig) * m_format.dauerMs();
        bool zeichnen = l.ablauf.weiter(jetzt) || l.testbild;
        zeichnen = uebernimm(l, faellig - nr, jetzt) || zeichnen;
        zeichnen = neueUhrzeit(l) || zeichnen;
        if (l.g.video && !l.testbild && l.ablauf.zeigtVideo() && l.g.video->nummer() != l.videonummer)
            zeichnen = true;
        if (zeichnen)
            zeichne(l, faellig, jetzt);
        if (!m_senke->sende(l.bilder[l.aktuell], faellig, &fehler)) {
            m_senke->schliesse();
            emit gefallen(fehler);
            return;
        }
        nr = faellig + 1;
        const QMutexLocker halt(&m_sperre);
        ++m_stand.bilder;
        if (nr % 25 == 0) {
            m_stand.senke = m_senke->stand();
            m_stand.abweichungMs = std::max(m_senke->holeAbweichungMs(), m_stand.abweichungMs * 0.8);
            m_stand.aufSendung = m_senke->aufSendung();
        }
    }
    m_senke->schliesse();
}

// Übernimmt, was seit dem letzten Bild gesetzt wurde. true: neu zeichnen.
bool Videosignal::uebernimm(Bildlauf &l, qint64 ausgefallen, double jetzt)
{
    const QMutexLocker halt(&m_sperre);
    m_stand.ausgefallen += ausgefallen;
    if (!m_neu)
        return false;
    m_neu = false;
    l.g = m_gestaltung;
    if (!m_senke->kannVideo())
        l.g.video.reset();
    l.testbild = m_testbild;
    l.testtext = m_testtext;
    l.ablauf.zeige(m_szene, l.g.bewegung, jetzt);
    return true;
}

// Steht eine Uhr im Bild und ist die Minute um?
bool Videosignal::neueUhrzeit(Bildlauf &l)
{
    const QTime t = QTime::currentTime();
    if (!(l.g.uhrZusatz || vorlageZeigtUhrzeit(l.ablauf.szene())) || (t.minute() == l.uhr.minute() && t.hour() == l.uhr.hour()))
        return false;
    l.uhr = t;
    return true;
}

// Zeichnet ins freie der beiden Bilder und macht es zum aktuellen.
void Videosignal::zeichne(Bildlauf &l, qint64 faellig, double jetzt)
{
    QElapsedTimer z;
    z.start();
    if (l.g.video)
        l.videonummer = l.g.video->hole(&l.g.videobild);
    QImage &ziel = l.bilder[1 - l.aktuell];
    auto male = [&](QImage &b, double ms) {
        zeichneInStreifen(b, [&](QPainter &p, const QRect &r) {
            if (l.testbild)
                zeichneTestbild(p, r, faellig, m_format.bilderJeSekunde(), l.testtext, l.g);
            else
                l.ablauf.male(p, r, l.g, ms);
        });
    };
    male(ziel, jetzt);
    if (m_format.halbbilder && l.ablauf.laeuft() && !l.testbild) {
        // Unteres Halbbild eine halbe Bilddauer später.
        if (l.halb.isNull())
            l.halb = QImage(ziel.size(), ziel.format());
        male(l.halb, jetzt + m_format.dauerMs() / 2);
        for (int y = 1; y < ziel.height(); y += 2)
            std::memcpy(ziel.scanLine(y), l.halb.constScanLine(y), static_cast<std::size_t>(ziel.bytesPerLine()));
    }
    l.aktuell = 1 - l.aktuell;
    const double ms = static_cast<double>(z.nsecsElapsed()) / 1e6;
    l.summeMs += ms;
    ++l.gezeichnet;
    const QMutexLocker halt(&m_sperre);
    m_stand.zeichnenMs = l.summeMs / static_cast<double>(l.gezeichnet);
    m_stand.zeichnenMaxMs = std::max(m_stand.zeichnenMaxMs, ms);
}

} // namespace tz
