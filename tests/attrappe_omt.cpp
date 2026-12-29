// Nachgebaute OMT-Bibliothek für Prüfungen ohne libomt (nur Linux): tut so, als sähe
// ein Empfänger zu, und prüft jedes Bild. Rotlicht gibt sie nur, solange alle stimmen.
// Nicht Teil des Programms. Die Struktur steht hier noch einmal nach libomt.h, damit
// ein Fehler in videoomt.cpp auffällt.
#include <cstdint>
#include <cstdio>

extern "C" {

struct OMTMediaFrame {
    int Type;
    int64_t Timestamp;
    int Codec, Width, Height, Stride, Flags, FrameRateN, FrameRateD;
    float AspectRatio;
    int ColorSpace, SampleRate, Channels, SamplesPerChannel;
    void *Data;
    int DataLength;
    void *CompressedData;
    int CompressedLength;
    void *FrameMetadata;
    int FrameMetadataLength;
};
struct OMTTally {
    int preview, program;
};
struct Sender {
    int64_t letzter = -1;
    int bilder = 0;
    bool gut = true;
};

void omt_setloggingfilename(const char *) {}
Sender *omt_send_create(const char *name, int) { return name && *name ? new Sender : nullptr; }
void omt_send_destroy(Sender *s) { delete s; }
int omt_send_connections(Sender *) { return 2; } // Bild und Ton desselben Empfängers

int omt_send(Sender *s, OMTMediaFrame *f)
{
    // Erwartet: 1080p50 in BGRA mit einfachem Alpha, Zeitstempel im Raster von 20 ms.
    bool gut = f->Type == 2 && f->Codec == 0x41524742 && f->Width == 1920 && f->Height == 1080 && f->Stride == 7680
        && f->Flags == 2 && f->FrameRateN == 50 && f->FrameRateD == 1 && f->AspectRatio > 1.77f && f->AspectRatio < 1.78f
        && f->ColorSpace == 709 && f->Data && f->DataLength == 7680 * 1080 && !f->CompressedData && !f->FrameMetadata
        && f->Timestamp > s->letzter && f->Timestamp % 200000 == 0;
    // Die Probe legt in die Mitte Rot mit halber Deckung: einfach (255), nicht vormultipliziert (128).
    if (gut) {
        const auto *p = static_cast<const uint8_t *>(f->Data) + 540 * 7680 + 960 * 4;
        gut = p[0] == 0 && p[1] == 0 && p[2] == 255 && p[3] == 128;
    }
    if (!gut && s->gut)
        std::fprintf(stderr, "Attrappe OMT: Bild %d falsch\n", s->bilder);
    s->gut = s->gut && gut;
    s->letzter = f->Timestamp;
    ++s->bilder;
    return 1;
}

int omt_send_gettally(Sender *s, int, OMTTally *t)
{
    t->preview = 0;
    t->program = s->gut && s->bilder > 0;
    return 0;
}

} // extern "C"
