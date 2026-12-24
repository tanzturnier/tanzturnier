// Nachgebaute DeckLink-Bibliothek für Prüfungen ohne Karte (nur Linux): spielt
// geplante Bilder im Takt ab, meldet sie zurück und prüft, was ankommt.
// Nicht Teil des Programms. Protokolliert mit TZ_DECKLINK_PROTOKOLL=Datei.
#include "../src/extern/decklink/linux/DeckLinkAPI.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace {

// Gerät „abgezogen“, solange die Datei TZ_DECKLINK_WEG existiert.
bool weg()
{
    const char *d = std::getenv("TZ_DECKLINK_WEG");
    FILE *f = d ? std::fopen(d, "r") : nullptr;
    if (f)
        std::fclose(f);
    return f != nullptr;
}

template <typename Basis>
class Zaehler : public Basis {
public:
    HRESULT QueryInterface(REFIID, LPVOID *z) override { *z = nullptr; return E_NOINTERFACE; }
    ULONG AddRef() override { return ++m_n; }
    ULONG Release() override
    {
        const ULONG n = --m_n;
        if (n == 0)
            delete this;
        return n;
    }

private:
    std::atomic<ULONG> m_n = 1;
};

struct Modus { BMDDisplayMode m; long b, h; BMDTimeValue dauer; BMDTimeScale skala; };
const Modus kModi[] = {{bmdModeHD1080i50, 1920, 1080, 1000, 25000}, {bmdModeHD1080p50, 1920, 1080, 1000, 50000},
                       {bmdMode4K2160p50, 3840, 2160, 1000, 50000}};

class Anzeigemodus final : public Zaehler<IDeckLinkDisplayMode> {
public:
    explicit Anzeigemodus(const Modus &m) : m(m) {}
    HRESULT GetName(const char **n) override { *n = strdup("Modus"); return S_OK; }
    BMDDisplayMode GetDisplayMode() override { return m.m; }
    long GetWidth() override { return m.b; }
    long GetHeight() override { return m.h; }
    HRESULT GetFrameRate(BMDTimeValue *d, BMDTimeScale *s) override { *d = m.dauer; *s = m.skala; return S_OK; }
    BMDFieldDominance GetFieldDominance() override { return bmdProgressiveFrame; }
    BMDDisplayModeFlags GetFlags() override { return 0; }
    Modus m;
};
class Modusliste final : public Zaehler<IDeckLinkDisplayModeIterator> {
public:
    HRESULT Next(IDeckLinkDisplayMode **m) override
    {
        if (i >= std::size(kModi))
            return S_FALSE;
        *m = new Anzeigemodus(kModi[i++]);
        return S_OK;
    }
    std::size_t i = 0;
};

class Bild final : public Zaehler<IDeckLinkMutableVideoFrame> {
public:
    Bild(long b, long h, long z) : b(b), h(h), z(z), daten(static_cast<std::size_t>(z * h)) {}
    long GetWidth() override { return b; }
    long GetHeight() override { return h; }
    long GetRowBytes() override { return z; }
    BMDPixelFormat GetPixelFormat() override { return bmdFormat8BitBGRA; }
    BMDFrameFlags GetFlags() override { return 0; }
    HRESULT GetBytes(void **p) override { *p = daten.data(); return S_OK; }
    HRESULT GetTimecode(BMDTimecodeFormat, IDeckLinkTimecode **) override { return E_FAIL; }
    HRESULT GetAncillaryData(IDeckLinkVideoFrameAncillary **) override { return E_FAIL; }
    HRESULT SetFlags(BMDFrameFlags) override { return S_OK; }
    HRESULT SetTimecode(BMDTimecodeFormat, IDeckLinkTimecode *) override { return S_OK; }
    HRESULT SetTimecodeFromComponents(BMDTimecodeFormat, uint8_t, uint8_t, uint8_t, uint8_t, BMDTimecodeFlags) override { return S_OK; }
    HRESULT SetAncillaryData(IDeckLinkVideoFrameAncillary *) override { return S_OK; }
    HRESULT SetTimecodeUserBits(BMDTimecodeFormat, BMDTimecodeUserBits) override { return S_OK; }
    long b, h, z;
    std::vector<unsigned char> daten;
};

class Karte;
class Ausgang final : public IDeckLinkOutput, public IDeckLinkKeyer, public IDeckLinkAttributes {
public:
    explicit Ausgang(Karte &k) : k(k) {}
    HRESULT QueryInterface(REFIID, LPVOID *) override { return E_NOINTERFACE; }
    ULONG AddRef() override;
    ULONG Release() override;

    HRESULT DoesSupportVideoMode(BMDDisplayMode m, BMDPixelFormat f, BMDVideoOutputFlags, BMDDisplayModeSupport *r, IDeckLinkDisplayMode **) override
    {
        *r = bmdDisplayModeNotSupported;
        for (const Modus &x : kModi)
            if (x.m == m && f == bmdFormat8BitBGRA)
                *r = bmdDisplayModeSupported;
        return S_OK;
    }
    HRESULT GetDisplayModeIterator(IDeckLinkDisplayModeIterator **i) override { *i = new Modusliste; return S_OK; }
    HRESULT SetScreenPreviewCallback(IDeckLinkScreenPreviewCallback *) override { return S_OK; }
    HRESULT EnableVideoOutput(BMDDisplayMode m, BMDVideoOutputFlags) override
    {
        for (const Modus &x : kModi)
            if (x.m == m)
                modus = x;
        return S_OK;
    }
    HRESULT DisableVideoOutput() override
    {
        std::lock_guard l(sperre);
        protokoll();
        geplant.clear();
        return S_OK;
    }
    HRESULT SetVideoOutputFrameMemoryAllocator(IDeckLinkMemoryAllocator *) override { return S_OK; }
    HRESULT CreateVideoFrame(int32_t b, int32_t h, int32_t z, BMDPixelFormat, BMDFrameFlags, IDeckLinkMutableVideoFrame **f) override
    {
        *f = new Bild(b, h, z);
        return S_OK;
    }
    HRESULT CreateAncillaryData(BMDPixelFormat, IDeckLinkVideoFrameAncillary **) override { return E_FAIL; }
    HRESULT DisplayVideoFrameSync(IDeckLinkVideoFrame *) override { return S_OK; }
    HRESULT ScheduleVideoFrame(IDeckLinkVideoFrame *f, BMDTimeValue t, BMDTimeValue, BMDTimeScale) override
    {
        std::lock_guard l(sperre);
        geplant[t] = f;
        return S_OK;
    }
    HRESULT SetScheduledFrameCompletionCallback(IDeckLinkVideoOutputCallback *c) override { std::lock_guard l(sperre); rueckruf = c; return S_OK; }
    HRESULT GetBufferedVideoFrameCount(uint32_t *n) override { std::lock_guard l(sperre); *n = static_cast<uint32_t>(geplant.size()); return S_OK; }
    HRESULT EnableAudioOutput(BMDAudioSampleRate, BMDAudioSampleType, uint32_t, BMDAudioOutputStreamType) override { return S_OK; }
    HRESULT DisableAudioOutput() override { return S_OK; }
    HRESULT WriteAudioSamplesSync(void *, uint32_t, uint32_t *) override { return S_OK; }
    HRESULT BeginAudioPreroll() override { return S_OK; }
    HRESULT EndAudioPreroll() override { return S_OK; }
    HRESULT ScheduleAudioSamples(void *, uint32_t, BMDTimeValue, BMDTimeScale, uint32_t *) override { return S_OK; }
    HRESULT GetBufferedAudioSampleFrameCount(uint32_t *) override { return S_OK; }
    HRESULT FlushBufferedAudioSamples() override { return S_OK; }
    HRESULT SetAudioCallback(IDeckLinkAudioOutputCallback *) override { return S_OK; }
    HRESULT StartScheduledPlayback(BMDTimeValue, BMDTimeScale, double) override
    {
        beginn = std::chrono::steady_clock::now();
        laeuft = true;
        faden = std::thread([this] { spiele(); });
        return S_OK;
    }
    HRESULT StopScheduledPlayback(BMDTimeValue, BMDTimeValue *, BMDTimeScale) override
    {
        laeuft = false;
        if (faden.joinable())
            faden.join();
        return S_OK;
    }
    HRESULT IsScheduledPlaybackRunning(bool *a) override { *a = laeuft; return S_OK; }
    HRESULT GetScheduledStreamTime(BMDTimeScale s, BMDTimeValue *t, double *) override
    {
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count();
        *t = static_cast<BMDTimeValue>(sek * static_cast<double>(s));
        return S_OK;
    }
    HRESULT GetReferenceStatus(BMDReferenceStatus *s) override { *s = bmdReferenceLocked; return S_OK; }
    HRESULT GetHardwareReferenceClock(BMDTimeScale, BMDTimeValue *, BMDTimeValue *, BMDTimeValue *) override { return E_FAIL; }
    HRESULT GetFrameCompletionReferenceTimestamp(IDeckLinkVideoFrame *, BMDTimeScale, BMDTimeValue *) override { return E_FAIL; }

    HRESULT Enable(bool extern_) override { key = extern_; return S_OK; }
    HRESULT SetLevel(uint8_t) override { return S_OK; }
    HRESULT RampUp(uint32_t) override { return S_OK; }
    HRESULT RampDown(uint32_t) override { return S_OK; }
    HRESULT Disable() override { return S_OK; }

    HRESULT GetFlag(BMDDeckLinkAttributeID a, bool *w) override { *w = a == BMDDeckLinkSupportsExternalKeying; return S_OK; }
    HRESULT GetInt(BMDDeckLinkAttributeID, int64_t *) override { return E_FAIL; }
    HRESULT GetFloat(BMDDeckLinkAttributeID, double *) override { return E_FAIL; }
    HRESULT GetString(BMDDeckLinkAttributeID, const char **) override { return E_FAIL; }

private:
    // Jede Bilddauer das fällige Bild zeigen, das vorige zurückgeben; zu spät Geplantes verwerfen.
    void spiele()
    {
        IDeckLinkVideoFrame *steht = nullptr;
        for (BMDTimeValue t = 0; laeuft; t += modus.dauer) {
            std::this_thread::sleep_until(beginn + std::chrono::duration<double>(static_cast<double>(t) / static_cast<double>(modus.skala)));
            if (weg())
                continue;
            std::vector<std::pair<IDeckLinkVideoFrame *, BMDOutputFrameCompletionResult>> zurueck;
            IDeckLinkVideoOutputCallback *c;
            {
                std::lock_guard l(sperre);
                while (!geplant.empty() && geplant.begin()->first < t) {
                    zurueck.push_back({geplant.begin()->second, bmdOutputFrameDropped});
                    geplant.erase(geplant.begin());
                    ++verworfen;
                }
                if (!geplant.empty() && geplant.begin()->first == t) {
                    if (steht)
                        zurueck.push_back({steht, bmdOutputFrameCompleted});
                    steht = geplant.begin()->second;
                    geplant.erase(geplant.begin());
                    ++gezeigt;
                    void *d;
                    steht->GetBytes(&d);
                    const auto *px = static_cast<const uint32_t *>(d);
                    for (long i = 0; i < steht->GetWidth() * steht->GetHeight(); i += 997)
                        deckt += (px[i] >> 24) == 255;
                } else {
                    ++fehlend;
                }
                c = rueckruf;
            }
            if (c)
                for (const auto &[f, r] : zurueck)
                    c->ScheduledFrameCompleted(f, r);
        }
    }
    void protokoll()
    {
        const char *datei = std::getenv("TZ_DECKLINK_PROTOKOLL");
        if (FILE *f = datei ? std::fopen(datei, "a") : nullptr) {
            std::fprintf(f, "%ldx%ld gezeigt=%d fehlend=%d verworfen=%d key=%d gedeckt=%s\n", modus.b, modus.h, gezeigt, fehlend,
                         verworfen, key ? 1 : 0, deckt ? "ja" : "nein");
            std::fclose(f);
        }
        gezeigt = fehlend = verworfen = 0;
        deckt = 0;
    }

    Karte &k;
    Modus modus = kModi[0];
    std::mutex sperre;
    std::map<BMDTimeValue, IDeckLinkVideoFrame *> geplant;
    IDeckLinkVideoOutputCallback *rueckruf = nullptr;
    std::thread faden;
    std::atomic_bool laeuft = false;
    std::chrono::steady_clock::time_point beginn;
    bool key = false;
    int gezeigt = 0, fehlend = 0, verworfen = 0;
    long deckt = 0;
};

class Karte final : public Zaehler<IDeckLink> {
public:
    HRESULT QueryInterface(REFIID iid, LPVOID *z) override
    {
        const auto ist = [&iid](REFIID x) { return std::memcmp(&iid, &x, sizeof(REFIID)) == 0; };
        if (ist(IID_IDeckLinkOutput))
            *z = static_cast<IDeckLinkOutput *>(&aus);
        else if (ist(IID_IDeckLinkKeyer))
            *z = static_cast<IDeckLinkKeyer *>(&aus);
        else if (ist(IID_IDeckLinkAttributes))
            *z = static_cast<IDeckLinkAttributes *>(&aus);
        else {
            *z = nullptr;
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    HRESULT GetModelName(const char **n) override { *n = strdup("Attrappe"); return S_OK; }
    HRESULT GetDisplayName(const char **n) override { *n = strdup("DeckLink Attrappe"); return S_OK; }
    Ausgang aus{*this};
};
ULONG Ausgang::AddRef() { return k.AddRef(); }
ULONG Ausgang::Release() { return k.Release(); }

class Liste final : public Zaehler<IDeckLinkIterator> {
public:
    HRESULT Next(IDeckLink **d) override
    {
        if (fertig || weg())
            return S_FALSE;
        fertig = true;
        *d = new Karte;
        return S_OK;
    }
    bool fertig = false;
};

} // namespace

extern "C" __attribute__((visibility("default"))) IDeckLinkIterator *CreateDeckLinkIteratorInstance_0003()
{
    return new Liste;
}
