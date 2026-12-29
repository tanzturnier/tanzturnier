// OMT-Ausgabe (Open Media Transport, https://openmediatransport.org). Aufrufe und
// Strukturen entsprechen der Kopfdatei libomt.h, die unter der MIT-Lizenz steht
// (Copyright (c) 2025 Open Media Transport Contributors); hier steht nur, was
// gebraucht wird. Die Bibliotheken libomt und libvmx liegen den Paketen bei (paket/omt)
// und werden zur Laufzeit gesucht; ein Bau ohne sie läuft auch.
#include "videosignal.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QLibrary>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace tz {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("tz", text);
}

struct Medienbild { // OMTMediaFrame
    std::int32_t art;
    std::int64_t zeitstempel; // 1 Sekunde = 10 000 000
    std::int32_t farbformat;  // FourCC
    std::int32_t breite, hoehe, zeilenlaenge;
    std::int32_t merkmale;
    std::int32_t zaehler, nenner;
    float seitenverhaeltnis;
    std::int32_t farbraum;
    std::int32_t abtastrate, kanaele, abtastwerte;
    void *daten;
    std::int32_t laenge;
    void *gepackt;
    std::int32_t gepacktLaenge;
    void *metadaten;
    std::int32_t metadatenLaenge;
};
static_assert(sizeof(void *) != 8 || (sizeof(Medienbild) == 112 && offsetof(Medienbild, daten) == 64));

struct Rotlicht { // OMTTally
    std::int32_t vorschau;
    std::int32_t sendung;
};

constexpr std::int32_t kVideo = 2;
constexpr std::int32_t kBgra = 0x41524742;
constexpr std::int32_t kHalbbilder = 1;
constexpr std::int32_t kAlpha = 2; // ohne „PreMultiplied“ (4): einfaches Alpha
constexpr std::int32_t kRec709 = 709;
constexpr std::int32_t kGueteNachEmpfaenger = 0;

struct Omt {
    void *(*sendCreate)(const char *, std::int32_t) = nullptr;
    void (*sendDestroy)(void *) = nullptr;
    int (*send)(void *, Medienbild *) = nullptr;
    int (*sendConnections)(void *) = nullptr;
    int (*sendTally)(void *, int, Rotlicht *) = nullptr;
    void (*setLoggingFilename)(const char *) = nullptr;
    // Nur für die Probe des Pakets (OmtRueckweg), dürfen fehlen.
    void *(*receiveCreate)(const char *, int, int, int) = nullptr;
    void (*receiveDestroy)(void *) = nullptr;
    Medienbild *(*receive)(void *, int, int) = nullptr;
    bool bereit = false;
    QString grund;
};

// Hierhin legt der Anwender die Bibliotheken, wenn sie dem Programm nicht beiliegen; Programmupdates lassen den Ordner in Ruhe.
// Unter Linux findet libomt ihre Schwester libvmx nur neben dem Programm oder über die
// Suche des Systems, ein eigener Ordner ginge dort nicht.
QString eigenerOrdner()
{
#ifdef Q_OS_LINUX
    return QStringLiteral("/usr/local/lib");
#else
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/omt");
#endif
}

// Pfad für das Steuerfenster: darf hinter jedem Ordner umbrechen, sonst macht er die Zeile zu breit.
QString umbrechbar(const QString &pfad)
{
    QString p = QDir::toNativeSeparators(QDir::cleanPath(pfad));
    return p.replace(QDir::separator(), QString(QDir::separator()) + QChar(0x200B));
}

QString dateiname(const char *stamm)
{
#if defined(Q_OS_WIN)
    return QLatin1String(stamm) + QStringLiteral(".dll");
#elif defined(Q_OS_MACOS)
    return QLatin1String(stamm) + QStringLiteral(".dylib");
#else
    return QLatin1String(stamm) + QStringLiteral(".so");
#endif
}

// Ordner mit beiden Bibliotheken; leer = Suche des Systems (nur Linux, dort nie im Arbeitsordner).
QStringList ordnerliste()
{
    const QString programm = QCoreApplication::applicationDirPath();
#if defined(Q_OS_LINUX)
    return {programm, QString()};
#elif defined(Q_OS_MACOS)
    return {programm, programm + QStringLiteral("/../Frameworks"), eigenerOrdner(), QStringLiteral("/usr/local/lib"), QStringLiteral("/opt/homebrew/lib")};
#else
    return {programm, eigenerOrdner()};
#endif
}

// Einmal laden und behalten; in libomt steckt eine .NET-Laufzeit, die sich nicht
// entladen lässt. Sie läuft erst mit dem ersten Aufruf an, das Suchen allein startet nichts.
const Omt &omt()
{
    static QMutex sperre;
    static Omt o;
    const QMutexLocker halt(&sperre);
    if (o.bereit)
        return o;
    o = Omt();
    for (const QString &ordner : ordnerliste()) {
        const auto datei = [&ordner](const char *stamm) { return ordner.isEmpty() ? dateiname(stamm) : QDir(ordner).filePath(dateiname(stamm)); };
        const QString pfad = datei("libomt");
        QLibrary b(pfad);
        if (ordner.isEmpty() ? !b.load() : !QFileInfo::exists(pfad))
            continue;
        // Ohne libvmx (Bildkompression) nähme libomt Bilder an und sendete nie etwas.
        QLibrary vmx(datei("libvmx"));
        if (!vmx.load()) {
            o.grund = tr("Neben libomt fehlt libvmx, oder sie passt nicht zu diesem Rechner: %1").arg(vmx.errorString());
            continue;
        }
        auto hole = [&b](auto &ziel, const char *name) {
            ziel = reinterpret_cast<std::remove_reference_t<decltype(ziel)>>(b.resolve(name));
            return ziel != nullptr;
        };
        if (!b.load() || !hole(o.sendCreate, "omt_send_create") || !hole(o.sendDestroy, "omt_send_destroy") || !hole(o.send, "omt_send")
            || !hole(o.sendConnections, "omt_send_connections") || !hole(o.sendTally, "omt_send_gettally")
            || !hole(o.setLoggingFilename, "omt_setloggingfilename")) {
            o.grund = tr("Die gefundene OMT-Bibliothek passt nicht zu diesem Programm: %1").arg(umbrechbar(pfad));
            continue;
        }
        hole(o.receiveCreate, "omt_receive_create");
        hole(o.receiveDestroy, "omt_receive_destroy");
        hole(o.receive, "omt_receive");
        o.bereit = true;
        o.grund.clear();
        return o;
    }
    if (o.grund.isEmpty())
        o.grund = tr("Es fehlen %1 und %2 (frei: github.com/openmediatransport). Beide ablegen in: %3")
                      .arg(dateiname("libomt"), dateiname("libvmx"), umbrechbar(eigenerOrdner()));
    return o;
}

#ifdef Q_OS_LINUX
void keinRueckruf(void *, int, void *) {}

// Unter Linux meldet libomt das Signal über Avahi im Netz an und prüft nicht, ob der
// Dienst läuft: Ohne ihn bricht libavahi-client das ganze Programm ab. Deshalb vorher
// dieselbe Verbindung probeweise aufbauen.
bool avahiLaeuft()
{
    QLibrary gemeinsam(QStringLiteral("libavahi-common.so.3")), client(QStringLiteral("libavahi-client.so.3"));
    const auto pollNew = reinterpret_cast<void *(*)()>(gemeinsam.resolve("avahi_simple_poll_new"));
    const auto pollGet = reinterpret_cast<const void *(*)(void *)>(gemeinsam.resolve("avahi_simple_poll_get"));
    const auto pollFree = reinterpret_cast<void (*)(void *)>(gemeinsam.resolve("avahi_simple_poll_free"));
    const auto neu = reinterpret_cast<void *(*)(const void *, int, void (*)(void *, int, void *), void *, int *)>(client.resolve("avahi_client_new"));
    const auto frei = reinterpret_cast<void (*)(void *)>(client.resolve("avahi_client_free"));
    if (!pollNew || !pollGet || !pollFree || !neu || !frei)
        return false;
    void *poll = pollNew();
    if (!poll)
        return false;
    int fehler = 0;
    void *c = neu(pollGet(poll), 0, keinRueckruf, nullptr, &fehler);
    if (c)
        frei(c);
    pollFree(poll);
    return c != nullptr;
}
#endif

class OmtSenke final : public Videosenke {
    Q_DECLARE_TR_FUNCTIONS(tz::OmtSenke)
public:
    OmtSenke(const QString &name, bool durchsichtig) : m_name(name.toUtf8()), m_durchsichtig(durchsichtig) {}
    ~OmtSenke() override { schliesse(); }

    bool oeffne(const Videoformat &f, QString *fehler) override
    {
        const Omt &o = omt();
        if (!o.bereit) {
            *fehler = o.grund;
            return false;
        }
#ifdef Q_OS_LINUX
        // Die Attrappe aus tests/ braucht kein Avahi; im Container der CI läuft keins.
        if (!qEnvironmentVariableIsSet("TZ_OMT_ATTRAPPE") && !avahiLaeuft()) {
            *fehler = tr("OMT braucht unter Linux den Dienst „avahi-daemon“. Er läuft nicht oder ist nicht installiert.");
            return false;
        }
#endif
        o.setLoggingFilename(nullptr); // sonst legt libomt eigene Protokolldateien an
        m_sender = o.sendCreate(m_name.constData(), kGueteNachEmpfaenger);
        if (!m_sender) {
            *fehler = tr("OMT kann nicht senden. Entweder ist IPv6 auf diesem Rechner abgeschaltet, oder die Ports 6400 bis 6600 sind belegt.");
            return false;
        }
        return Videosenke::oeffne(f, fehler);
    }

    bool sende(const QImage &bild, qint64 nr, QString *) override
    {
        const Omt &o = omt();
        m_verbindungen = o.sendConnections(m_sender);
        if (nr % 25 == 0) {
            Rotlicht r{};
            o.sendTally(m_sender, 0, &r); // Rückgabe heißt nur „geändert“, der Stand gilt immer
            m_rot = r.sendung ? 1 : 0;
        }
        // libomt komprimiert auch ohne Empfänger; das spart sich der Rechner.
        if (m_verbindungen <= 0) {
            m_abgerufen = nr;
            return true;
        }
        // Wie bei NDI einfaches Alpha: Das versteht jeder Empfänger, und wo alles ganz
        // deckt oder ganz durchsichtig ist, kostet es nichts.
        if (bild.cacheKey() != m_schluessel) {
            m_schluessel = bild.cacheKey();
            m_teilalpha = m_durchsichtig && bild.format() == QImage::Format_ARGB32_Premultiplied && hatTeilalpha(bild);
            if (m_teilalpha)
                m_gerade = bild.convertToFormat(QImage::Format_ARGB32);
        }
        const QImage &quelle = m_teilalpha ? m_gerade : bild;
        Medienbild b{};
        b.art = kVideo;
        b.zeitstempel = nr * 10'000'000 * m_format.nenner / m_format.zaehler;
        b.farbformat = kBgra;
        b.breite = quelle.width();
        b.hoehe = quelle.height();
        b.zeilenlaenge = static_cast<std::int32_t>(quelle.bytesPerLine());
        b.merkmale = (m_durchsichtig ? kAlpha : 0) | (m_format.halbbilder ? kHalbbilder : 0);
        b.zaehler = m_format.zaehler;
        b.nenner = m_format.nenner;
        b.seitenverhaeltnis = static_cast<float>(quelle.width()) / static_cast<float>(quelle.height());
        b.farbraum = kRec709;
        b.daten = const_cast<uchar *>(quelle.constBits()); // wird nur gelesen, und nur bis zur Rückkehr
        b.laenge = static_cast<std::int32_t>(quelle.sizeInBytes());
        // Nur wer das Bild abonniert hat, bekommt Bytes.
        if (o.send(m_sender, &b) > 0)
            m_abgerufen = nr;
        m_ohneBild = nr - m_abgerufen > 2 * m_format.zaehler / m_format.nenner;
        return true;
    }

    void schliesse() override
    {
        if (!m_sender)
            return;
        omt().sendDestroy(m_sender);
        m_sender = nullptr;
    }

    // Ein Empfänger baut für Bild und Ton je eine Verbindung auf; ihre Zahl sagt deshalb nicht, wie viele zusehen.
    QString stand() const override
    {
        return m_verbindungen <= 0 ? tr("kein Empfänger") : m_ohneBild ? tr("Empfänger verbunden, ruft aber kein Bild ab") : tr("Empfänger verbunden");
    }
    int aufSendung() const override { return m_verbindungen > 0 ? m_rot.load() : -1; }

private:
    QByteArray m_name;
    const bool m_durchsichtig;
    void *m_sender = nullptr;
    QImage m_gerade; // unvormultipliziertes Bild
    qint64 m_schluessel = -1;
    bool m_teilalpha = false;
    qint64 m_abgerufen = 0; // letztes Bild, das jemand bekommen hat
    std::atomic_bool m_ohneBild = false;
    std::atomic_int m_verbindungen = 0;
    std::atomic_int m_rot = 0;
};

} // namespace

bool omtVorhanden(QString *grund)
{
    const Omt &o = omt();
    if (grund)
        *grund = o.grund;
    return o.bereit;
}

std::unique_ptr<Videosenke> omtSenke(const QString &name, bool durchsichtig)
{
    return std::make_unique<OmtSenke>(name, durchsichtig);
}

OmtRueckweg::OmtRueckweg()
{
    const Omt &o = omt();
    if (o.bereit && o.receiveCreate && o.receiveDestroy && o.receive)
        m_empfaenger = o.receiveCreate("omt://127.0.0.1:6400", kVideo, 2 /* BGRA */, 0);
}

OmtRueckweg::~OmtRueckweg()
{
    if (m_empfaenger)
        omt().receiveDestroy(m_empfaenger);
}

bool OmtRueckweg::hole(QRgb *mitte)
{
    const Medienbild *b = m_empfaenger ? omt().receive(m_empfaenger, kVideo, 1) : nullptr;
    if (!b || !b->daten || b->farbformat != kBgra)
        return false;
    const auto *p = static_cast<const uchar *>(b->daten) + qsizetype(b->zeilenlaenge) * (b->hoehe / 2) + qsizetype(4) * (b->breite / 2);
    *mitte = qRgba(p[2], p[1], p[0], p[3]);
    return true;
}

} // namespace tz
