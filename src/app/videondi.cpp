// NDI-Ausgabe. Die Aufrufe und Strukturen entsprechen den Kopfdateien des NDI SDK,
// die unter der MIT-Lizenz stehen (Copyright NewTek, inc / Vizrt NDI AB); hier
// steht nur, was gebraucht wird. Die Laufzeit selbst ist nicht dabei.
// NDI ist eine eingetragene Marke der Vizrt NDI AB, https://ndi.video.
#include "videosignal.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QImage>
#include <QLibrary>
#include <QMutex>
#include <QMutexLocker>

#include <atomic>
#include <cstdint>
#include <limits>

namespace tz {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("tz", text);
}

struct SendErzeugung {
    const char *name;
    const char *gruppen;
    bool taktBild;
    bool taktTon;
};
struct Videobildpaket {
    int breite, hoehe;
    std::uint32_t art; // FourCC
    int zaehler, nenner;
    float seitenverhaeltnis;
    int bildart; // 1 = Vollbild, 0 = zwei Halbbilder
    std::int64_t zeitcode;
    std::uint8_t *daten;
    int zeilenlaenge;
    const char *metadaten;
    std::int64_t zeitstempel;
};
struct Rotlicht {
    bool sendung;
    bool vorschau;
};

constexpr std::uint32_t kBgra = 'B' | ('G' << 8) | ('R' << 16) | (std::uint32_t('A') << 24);

struct Ndi {
    bool (*initialize)() = nullptr;
    void *(*sendCreate)(const SendErzeugung *) = nullptr;
    void (*sendDestroy)(void *) = nullptr;
    void (*sendVideoAsync)(void *, const Videobildpaket *) = nullptr;
    bool (*sendTally)(void *, Rotlicht *, std::uint32_t) = nullptr;
    int (*sendConnections)(void *, std::uint32_t) = nullptr;
    bool bereit = false;
    QString grund;
};

QStringList orte()
{
    QStringList l;
#if defined(Q_OS_WIN)
    const QString name = QStringLiteral("Processing.NDI.Lib.x64.dll");
#elif defined(Q_OS_MACOS)
    const QString name = QStringLiteral("libndi.dylib");
#else
    const QString name = QStringLiteral("libndi.so");
#endif
    for (const char *v : {"NDI_RUNTIME_DIR_V6", "NDI_RUNTIME_DIR_V5"})
        if (const QString ordner = qEnvironmentVariable(v); !ordner.isEmpty())
            l << QDir(ordner).filePath(name);
#if defined(Q_OS_WIN)
    l << name;
#elif defined(Q_OS_MACOS)
    l << QStringLiteral("/usr/local/lib/libndi.dylib") << QStringLiteral("/Library/NDI SDK for Apple/lib/macOS/libndi.dylib");
#else
    l << QStringLiteral("libndi.so.6") << QStringLiteral("libndi.so.5") << name;
#endif
    return l;
}

// Einmal laden und behalten; die Laufzeit lässt sich nicht sauber entladen.
const Ndi &ndi()
{
    static QMutex sperre;
    static Ndi n;
    const QMutexLocker halt(&sperre);
    if (n.bereit)
        return n;
    n = Ndi();
    for (const QString &ort : orte()) {
        QLibrary b(ort);
        if (!b.load())
            continue;
        auto hole = [&b](auto &ziel, const char *name) {
            ziel = reinterpret_cast<std::remove_reference_t<decltype(ziel)>>(b.resolve(name));
            return ziel != nullptr;
        };
        const bool alle = hole(n.initialize, "NDIlib_initialize") && hole(n.sendCreate, "NDIlib_send_create")
            && hole(n.sendDestroy, "NDIlib_send_destroy") && hole(n.sendVideoAsync, "NDIlib_send_send_video_async_v2")
            && hole(n.sendTally, "NDIlib_send_get_tally") && hole(n.sendConnections, "NDIlib_send_get_no_connections");
        if (!alle) {
            n.grund = tr("Die gefundene NDI-Laufzeit ist zu alt.");
            continue;
        }
        if (!n.initialize()) {
            n.grund = tr("Die NDI-Laufzeit läuft auf diesem Prozessor nicht.");
            return n;
        }
        n.bereit = true;
        n.grund.clear();
        return n;
    }
    if (n.grund.isEmpty())
        n.grund = tr("Die NDI-Laufzeit ist nicht installiert. Sie ist kostenlos: https://ndi.video/tools („NDI Tools“).");
    return n;
}

class NdiSenke final : public Videosenke {
    Q_DECLARE_TR_FUNCTIONS(tz::NdiSenke)
public:
    explicit NdiSenke(const QString &name) : m_name(name.toUtf8()) {}
    ~NdiSenke() override { schliesse(); }

    bool oeffne(const Videoformat &f, QString *fehler) override
    {
        const Ndi &n = ndi();
        if (!n.bereit) {
            *fehler = n.grund;
            return false;
        }
        const SendErzeugung e{m_name.constData(), nullptr, false, false}; // den Takt gibt der Bildgeber
        m_sender = n.sendCreate(&e);
        if (!m_sender) {
            *fehler = tr("Der NDI-Name „%1“ ist schon vergeben.").arg(QString::fromUtf8(m_name));
            return false;
        }
        return Videosenke::oeffne(f, fehler);
    }

    bool sende(const QImage &bild, qint64 nr, QString *) override
    {
        Videobildpaket p{};
        p.breite = bild.width();
        p.hoehe = bild.height();
        p.art = kBgra;
        p.zaehler = m_format.zaehler;
        p.nenner = m_format.nenner;
        p.seitenverhaeltnis = 0; // quadratische Bildpunkte
        p.bildart = m_format.halbbilder ? 0 : 1;
        p.zeitcode = std::numeric_limits<std::int64_t>::max(); // vergibt NDI
        // NDI erwartet in BGRA unvormultipliziertes Alpha, gezeichnet wird vormultipliziert.
        // Solange jeder Bildpunkt ganz deckt oder ganz durchsichtig ist, sind beide gleich;
        // erst halbdurchsichtige Vorlagen (ADR-29) brauchen die Umrechnung. Das Bild bleibt
        // bis zum nächsten Aufruf gültig, wie sendVideoAsync es verlangt.
        const QImage *quelle = &bild;
        if (bild.format() == QImage::Format_ARGB32_Premultiplied) {
            // Nur ein neues Bild prüfen und umrechnen; ein stehendes kostet nichts. Zwei Puffer im
            // Wechsel, weil NDI das vorige Bild noch lesen darf, bis der nächste Aufruf zurückkehrt.
            if (bild.cacheKey() != m_schluessel) {
                m_schluessel = bild.cacheKey();
                m_teilalpha = hatTeilalpha(bild);
                if (m_teilalpha) {
                    m_platz ^= 1;
                    m_gerade[m_platz] = bild.convertToFormat(QImage::Format_ARGB32);
                }
            }
            if (m_teilalpha)
                quelle = &m_gerade[m_platz];
        }
        p.daten = const_cast<std::uint8_t *>(quelle->constBits()); // wird nur gelesen
        p.zeilenlaenge = static_cast<int>(quelle->bytesPerLine());
        ndi().sendVideoAsync(m_sender, &p);
        if (nr % 25 == 0) {
            Rotlicht r{};
            ndi().sendTally(m_sender, &r, 0);
            m_empfaenger = ndi().sendConnections(m_sender, 0);
            m_rot = r.sendung ? 1 : 0;
        }
        return true;
    }

    // Ohne Sprung in der Schleife, damit der Übersetzer sie in Vektorbefehle fasst:
    // (a + 1) & 0xFE ist genau für a = 0 und a = 255 null.
    static bool hatTeilalpha(const QImage &bild)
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

    void schliesse() override
    {
        if (!m_sender)
            return;
        ndi().sendVideoAsync(m_sender, nullptr); // wartet, bis das letzte Bild gelesen ist
        ndi().sendDestroy(m_sender);
        m_sender = nullptr;
    }

    QString stand() const override
    {
        const int n = m_empfaenger;
        return n <= 0 ? tr("kein Empfänger") : n == 1 ? tr("1 Empfänger") : tr("%1 Empfänger").arg(n);
    }
    int aufSendung() const override { return m_empfaenger > 0 ? m_rot.load() : -1; }

private:
    QByteArray m_name;
    void *m_sender = nullptr;
    QImage m_gerade[2]; // unvormultiplizierte Bilder; eines liest NDI gerade
    int m_platz = 0;
    qint64 m_schluessel = -1;
    bool m_teilalpha = false;
    std::atomic_int m_empfaenger = 0;
    std::atomic_int m_rot = 0;
};

} // namespace

bool ndiVorhanden(QString *grund)
{
    const Ndi &n = ndi();
    if (grund)
        *grund = n.grund;
    return n.bereit;
}

std::unique_ptr<Videosenke> ndiSenke(const QString &name)
{
    return std::make_unique<NdiSenke>(name);
}

} // namespace tz
