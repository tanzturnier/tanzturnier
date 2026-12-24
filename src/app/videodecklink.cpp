// SDI-Ausgabe über Blackmagic DeckLink und UltraStudio, auf Wunsch mit Key und
// Fill auf zwei Ausgängen (externer Keyer). Die Karte gibt den Takt vor; liegt
// ein Haustakt an, folgt sie ihm. Die Schnittstelle kommt zur Laufzeit aus dem
// Treiber „Desktop Video“, siehe src/extern/decklink/README.md.
#include "videosignal.h"

#include <QtGlobal>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <comdef.h>
#include "extern/decklink/win/DeckLinkAPI.h"
#elif defined(Q_OS_MACOS)
#include "extern/decklink/mac/DeckLinkAPI.h"
#else
#include "extern/decklink/linux/DeckLinkAPI.h"
#include <dlfcn.h>
#endif

#include <QCoreApplication>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <vector>

namespace tz {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("tz::Videosignal", text);
}

// Unterschiede der Systeme: Wahrheitswerte, Texte, Kennungen, Einstieg.
#if defined(Q_OS_WIN)
using Wahr = BOOL;
struct Com {
    Com() : offen(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {}
    ~Com() { if (offen) CoUninitialize(); }
    bool offen; // false auch, wenn der Faden schon anders eingerichtet ist; dann einfach mitbenutzen
};
IDeckLinkIterator *neuerIterator()
{
    IDeckLinkIterator *i = nullptr;
    return SUCCEEDED(CoCreateInstance(__uuidof(CDeckLinkIterator), nullptr, CLSCTX_ALL, __uuidof(IDeckLinkIterator),
                                      reinterpret_cast<void **>(&i))) ? i : nullptr;
}
QString geraetename(IDeckLink *d)
{
    BSTR t = nullptr;
    if (FAILED(d->GetDisplayName(&t)) || !t)
        return QStringLiteral("DeckLink");
    const QString s = QString::fromWCharArray(t);
    SysFreeString(t);
    return s;
}
template <typename T> bool hole(IUnknown *u, T **ziel) { return SUCCEEDED(u->QueryInterface(__uuidof(T), reinterpret_cast<void **>(ziel))); }
#define TZ_HOLE(u, Typ, ziel) hole<Typ>(u, ziel)
#define TZ_RUF STDMETHODCALLTYPE
using Laenge = long;
#else
using Wahr = bool;
struct Com {};
#define TZ_HOLE(u, Typ, ziel) ((u)->QueryInterface(IID_##Typ, reinterpret_cast<void **>(ziel)) == S_OK)
#define TZ_RUF
using Laenge = int32_t;
#if defined(Q_OS_MACOS)
IDeckLinkIterator *neuerIterator()
{
    static IDeckLinkIterator *(*erzeuge)() = nullptr;
    if (!erzeuge) {
        CFURLRef ort = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, CFSTR("/Library/Frameworks/DeckLinkAPI.framework"),
                                                     kCFURLPOSIXPathStyle, true);
        if (!ort)
            return nullptr;
        if (CFBundleRef b = CFBundleCreate(kCFAllocatorDefault, ort))
            erzeuge = reinterpret_cast<IDeckLinkIterator *(*)()>(
                CFBundleGetFunctionPointerForName(b, CFSTR("CreateDeckLinkIteratorInstance_0003")));
        CFRelease(ort);
    }
    return erzeuge ? erzeuge() : nullptr;
}
QString geraetename(IDeckLink *d)
{
    CFStringRef t = nullptr;
    if (d->GetDisplayName(&t) != S_OK || !t)
        return QStringLiteral("DeckLink");
    const QString s = QString::fromCFString(t);
    CFRelease(t);
    return s;
}
#else
IDeckLinkIterator *neuerIterator()
{
    static IDeckLinkIterator *(*erzeuge)() = nullptr;
    if (!erzeuge)
        if (void *b = dlopen("libDeckLinkAPI.so", RTLD_NOW | RTLD_GLOBAL))
            erzeuge = reinterpret_cast<IDeckLinkIterator *(*)()>(dlsym(b, "CreateDeckLinkIteratorInstance_0003"));
    return erzeuge ? erzeuge() : nullptr;
}
QString geraetename(IDeckLink *d)
{
    const char *t = nullptr;
    if (d->GetDisplayName(&t) != S_OK || !t)
        return QStringLiteral("DeckLink");
    const QString s = QString::fromUtf8(t);
    std::free(const_cast<char *>(t));
    return s;
}
#endif
#endif

// Zeiger mit Release am Ende.
template <typename T>
class Halter {
public:
    Halter() = default;
    ~Halter() { leere(); }
    Halter(const Halter &) = delete;
    Halter &operator=(const Halter &) = delete;
    T **ziel() { leere(); return &m_p; }
    T *operator->() const { return m_p; }
    T *get() const { return m_p; }
    explicit operator bool() const { return m_p != nullptr; }
    void leere()
    {
        if (m_p)
            m_p->Release();
        m_p = nullptr;
    }

private:
    T *m_p = nullptr;
};

bool merkmal(IDeckLink *d, BMDDeckLinkAttributeID was)
{
    Halter<IDeckLinkAttributes> a;
    Wahr ja = false;
    return TZ_HOLE(d, IDeckLinkAttributes, a.ziel()) && a->GetFlag(was, &ja) == S_OK && ja;
}

// Ruft `f` für jede Karte mit Ausgang; f liefert true, um aufzuhören.
template <typename F>
bool jedeKarte(F &&f)
{
    IDeckLinkIterator *i = neuerIterator();
    if (!i)
        return false;
    IDeckLink *d = nullptr;
    for (bool fertig = false; !fertig && i->Next(&d) == S_OK; d->Release()) {
        Halter<IDeckLinkOutput> aus;
        if (TZ_HOLE(d, IDeckLinkOutput, aus.ziel()))
            fertig = f(d);
    }
    i->Release();
    return true;
}

BMDDisplayMode modus(const Videoformat &f)
{
    static const std::pair<const char *, BMDDisplayMode> alle[] = {
        {"1080p25", bmdModeHD1080p25},     {"1080p29,97", bmdModeHD1080p2997}, {"1080p50", bmdModeHD1080p50},
        {"1080p59,94", bmdModeHD1080p5994}, {"1080p60", bmdModeHD1080p6000},    {"1080i50", bmdModeHD1080i50},
        {"1080i59,94", bmdModeHD1080i5994}, {"2160p25", bmdMode4K2160p25},      {"2160p29,97", bmdMode4K2160p2997},
        {"2160p50", bmdMode4K2160p50},     {"2160p59,94", bmdMode4K2160p5994}, {"2160p60", bmdMode4K2160p60},
    };
    for (const auto &[name, m] : alle)
        if (f.name == QLatin1String(name))
            return m;
    return bmdModeUnknown;
}

constexpr int kPuffer = 4; // Bilder im Voraus; bei 50p 80 ms Verzögerung

class DecklinkSenke final : public Videosenke, public IDeckLinkVideoOutputCallback {
public:
    DecklinkSenke(int geraet, bool keyFill) : m_geraet(geraet), m_keyFill(keyFill) {}
    ~DecklinkSenke() override { schliesse(); }

    bool oeffne(const Videoformat &f, QString *fehler) override
    {
        m_com = std::make_unique<Com>();
        m_format = f;
        int nr = 0;
        const bool treiber = jedeKarte([&](IDeckLink *d) {
            if (nr++ != m_geraet)
                return false;
            d->AddRef();
            *m_karte.ziel() = d;
            return true;
        });
        if (!treiber || !m_karte) {
            *fehler = treiber ? tr("Die DeckLink-Karte ist nicht mehr da.") : tr("Der Treiber „Desktop Video“ antwortet nicht.");
            return false;
        }
        if (!TZ_HOLE(m_karte.get(), IDeckLinkOutput, m_aus.ziel())) {
            *fehler = tr("Die DeckLink-Karte hat keinen Ausgang.");
            return false;
        }
        const BMDDisplayMode m = modus(f);
        // Dauer eines Bildes, wie die Karte sie zählt.
        {
            Halter<IDeckLinkDisplayModeIterator> modi;
            IDeckLinkDisplayMode *x = nullptr;
            if (m_aus->GetDisplayModeIterator(modi.ziel()) == S_OK)
                while (modi->Next(&x) == S_OK) {
                    if (x->GetDisplayMode() == m)
                        x->GetFrameRate(&m_dauer, &m_skala);
                    x->Release();
                }
        }
        BMDDisplayModeSupport geht = bmdDisplayModeNotSupported;
        if (m_dauer <= 0 || m_aus->DoesSupportVideoMode(m, bmdFormat8BitBGRA, bmdVideoOutputFlagDefault, &geht, nullptr) != S_OK
            || geht == bmdDisplayModeNotSupported) {
            *fehler = tr("Diese Karte kann %1 nicht ausgeben.").arg(f.name);
            return false;
        }
        const HRESULT an = m_aus->EnableVideoOutput(m, bmdVideoOutputFlagDefault);
        if (an != S_OK) {
            *fehler = an == E_ACCESSDENIED ? tr("Ein anderes Programm benutzt die DeckLink-Karte.")
                                           : tr("Der SDI-Ausgang lässt sich nicht einschalten.");
            return false;
        }
        m_an = true;
        if (m_keyFill) {
            if (!merkmal(m_karte.get(), BMDDeckLinkSupportsExternalKeying) || !TZ_HOLE(m_karte.get(), IDeckLinkKeyer, m_keyer.ziel())
                || m_keyer->Enable(true) != S_OK || m_keyer->SetLevel(255) != S_OK) {
                *fehler = tr("Diese Karte kann in %1 kein Key und Fill getrennt ausgeben. Anderes Format wählen oder ohne Key senden.")
                              .arg(f.name);
                return false;
            }
        }
        m_aus->SetScheduledFrameCompletionCallback(this);
        for (int i = 0; i < kPuffer + 1; ++i) {
            IDeckLinkMutableVideoFrame *b = nullptr;
            if (m_aus->CreateVideoFrame(f.breite, f.hoehe, f.breite * 4, bmdFormat8BitBGRA, bmdFrameFlagDefault, &b) != S_OK) {
                *fehler = tr("Die DeckLink-Karte hat zu wenig Speicher für %1.").arg(f.name);
                return false;
            }
            m_alle.push_back(b);
            m_frei.push_back(b);
        }
        return true;
    }

    // Die Karte gibt den Takt: warten, bis sie ein Bild zurückgibt.
    qint64 warte(qint64 nr) override
    {
        std::unique_lock halt(m_sperre);
        m_wieder.wait_for(halt, std::chrono::seconds(1), [this] { return !m_frei.empty(); });
        if (!m_laeuft)
            return nr;
        BMDTimeValue zeit = 0;
        double tempo = 0;
        halt.unlock();
        if (m_aus->GetScheduledStreamTime(m_skala, &zeit, &tempo) == S_OK)
            nr = std::max<qint64>(nr, zeit / m_dauer + 1); // Verpasste Bilder überspringen
        return nr;
    }

    bool sende(const QImage &bild, qint64 nr, QString *fehler) override
    {
        IDeckLinkMutableVideoFrame *b = nullptr;
        {
            const std::lock_guard halt(m_sperre);
            if (m_frei.empty()) {
                *fehler = tr("Die DeckLink-Karte antwortet nicht mehr.");
                return false;
            }
            b = m_frei.back();
            m_frei.pop_back();
        }
        void *ziel = nullptr;
        if (b->GetBytes(&ziel) != S_OK || !ziel) {
            *fehler = tr("Die DeckLink-Karte nimmt keine Bilder an.");
            return false;
        }
        std::memcpy(ziel, bild.constBits(), static_cast<std::size_t>(bild.sizeInBytes()));
        if (m_aus->ScheduleVideoFrame(b, nr * m_dauer, m_dauer, m_skala) != S_OK) {
            *fehler = tr("Die DeckLink-Karte nimmt keine Bilder an.");
            return false;
        }
        if (!m_laeuft && nr + 1 >= kPuffer) {
            if (m_aus->StartScheduledPlayback(0, m_skala, 1.0) != S_OK) {
                *fehler = tr("Die SDI-Ausgabe startet nicht.");
                return false;
            }
            m_laeuft = true;
        }
        if (nr % 25 == 0) {
            BMDReferenceStatus s{};
            m_takt = m_aus->GetReferenceStatus(&s) != S_OK || (s & bmdReferenceNotSupportedByHardware) ? -1 : (s & bmdReferenceLocked) ? 1 : 0;
        }
        return true;
    }

    void schliesse() override
    {
        if (m_aus && m_an) {
            if (m_laeuft)
                m_aus->StopScheduledPlayback(0, nullptr, m_skala);
            m_aus->SetScheduledFrameCompletionCallback(nullptr);
            if (m_keyer)
                m_keyer->Disable();
            m_aus->DisableVideoOutput();
        }
        m_an = m_laeuft = false;
        for (IDeckLinkMutableVideoFrame *b : m_alle)
            b->Release();
        m_alle.clear();
        m_frei.clear();
        m_keyer.leere();
        m_aus.leere();
        m_karte.leere();
        m_com.reset();
    }

    QString stand() const override
    {
        QString s = m_takt == 1 ? tr("Haustakt gekoppelt") : m_takt == 0 ? tr("ohne Haustakt") : QString();
        if (const int n = m_spaet)
            s += (s.isEmpty() ? QString() : QStringLiteral(", ")) + tr("%1 Bilder verspätet").arg(n);
        return s;
    }

    // IDeckLinkVideoOutputCallback, aus einem Faden des Treibers.
    HRESULT TZ_RUF ScheduledFrameCompleted(IDeckLinkVideoFrame *b, BMDOutputFrameCompletionResult r) override
    {
        if (r == bmdOutputFrameDisplayedLate || r == bmdOutputFrameDropped)
            ++m_spaet;
        const std::lock_guard halt(m_sperre);
        for (IDeckLinkMutableVideoFrame *x : m_alle)
            if (static_cast<IDeckLinkVideoFrame *>(x) == b)
                m_frei.insert(m_frei.begin(), x);
        m_wieder.notify_one();
        return S_OK;
    }
    HRESULT TZ_RUF ScheduledPlaybackHasStopped() override { return S_OK; }
    // Lebt so lange wie die Senke; der Treiber hält nur einen geliehenen Zeiger.
    HRESULT TZ_RUF QueryInterface(REFIID, LPVOID *z) override
    {
        *z = nullptr;
        return E_NOINTERFACE;
    }
    ULONG TZ_RUF AddRef() override { return 1; }
    ULONG TZ_RUF Release() override { return 1; }

private:
    const int m_geraet;
    const bool m_keyFill;
    std::unique_ptr<Com> m_com;
    Halter<IDeckLink> m_karte;
    Halter<IDeckLinkOutput> m_aus;
    Halter<IDeckLinkKeyer> m_keyer;
    BMDTimeValue m_dauer = 0;
    BMDTimeScale m_skala = 0;
    bool m_an = false;
    bool m_laeuft = false;
    std::vector<IDeckLinkMutableVideoFrame *> m_alle; // besitzt
    std::vector<IDeckLinkMutableVideoFrame *> m_frei; // unter m_sperre
    std::mutex m_sperre;
    std::condition_variable m_wieder;
    std::atomic_int m_spaet = 0;
    std::atomic_int m_takt = -1;
};

} // namespace

QList<Decklinkgeraet> decklinkGeraete(QString *grund)
{
    [[maybe_unused]] const Com com;
    QList<Decklinkgeraet> l;
    const bool treiber = jedeKarte([&](IDeckLink *d) {
        l << Decklinkgeraet{geraetename(d), merkmal(d, BMDDeckLinkSupportsExternalKeying)};
        return false;
    });
    if (grund)
        *grund = !treiber       ? tr("Der Treiber „Desktop Video“ von Blackmagic Design ist nicht installiert.")
            : l.isEmpty()       ? tr("Keine DeckLink- oder UltraStudio-Karte mit Ausgang gefunden.")
                                : QString();
    return l;
}

std::unique_ptr<Videosenke> decklinkSenke(int geraet, bool keyFill)
{
    return std::make_unique<DecklinkSenke>(geraet, keyFill);
}

} // namespace tz
