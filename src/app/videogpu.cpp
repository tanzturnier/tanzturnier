// Anzeige über die Grafikkarte, siehe videogpu.h.
#include "videogpu.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QPlatformSurfaceEvent>
#include <QSize>

#include <rhi/qrhi.h>

#include <utility>

namespace tz {

namespace {

QShader shader(const QString &name)
{
    QFile f(QStringLiteral(":/video/") + name);
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}

constexpr QSurface::SurfaceType kFlaechenart =
#if defined(Q_OS_MACOS)
    QSurface::MetalSurface;
#elif defined(Q_OS_WIN)
    QSurface::Direct3DSurface;
#else
    QSurface::OpenGLSurface;
#endif

} // namespace

// Reihenfolge der Mitglieder: Alles Spätere gehört zu `rhi` und muss vorher weg.
struct Gpukern {
#if !defined(Q_OS_MACOS) && !defined(Q_OS_WIN)
    std::unique_ptr<QOffscreenSurface> ersatzflaeche; // OpenGL ohne Fenster
#endif
    std::unique_ptr<QRhi> rhi;
    std::unique_ptr<QRhiSwapChain> kette;
    std::unique_ptr<QRhiRenderPassDescriptor> ketteArt;
    bool ketteSteht = false;

    std::unique_ptr<QRhiBuffer> ecken;
    std::unique_ptr<QRhiSampler> abtaster;
    std::unique_ptr<QRhiTexture> textur;
    std::unique_ptr<QRhiShaderResourceBindings> bindung;
    std::unique_ptr<QRhiGraphicsPipeline> ablauf;

    static std::unique_ptr<Gpukern> erzeuge(bool softwareErlaubt, QString *grund);
    QString name() const;
    bool bereite(const QSize &g, QRhiRenderPassDescriptor *art, QRhiResourceUpdateBatch *u);
    void lade(const QImage &bild, QRhiResourceUpdateBatch *u);
    void zeichne(QRhiCommandBuffer *cb, QRhiRenderTarget *ziel, QRhiResourceUpdateBatch *u);
    // Füllt das begonnene Bild der Kette, vorher mit neuem Inhalt (`bild`, sonst nullptr). false: passt nicht auf die Karte.
    bool fuelle(const QSize &g, const QImage *bild);
    bool ketteAnpassen(QWindow *fenster);
    void ketteWeg();
};

std::unique_ptr<Gpukern> Gpukern::erzeuge(bool softwareErlaubt, QString *grund)
{
    const QByteArray schalter = qgetenv("TANZTURNIER_VIDEO_GPU");
    auto k = std::make_unique<Gpukern>();
    if (schalter != "aus") {
#if defined(Q_OS_MACOS)
        QRhiMetalInitParams p;
        k->rhi.reset(QRhi::create(QRhi::Metal, &p));
#elif defined(Q_OS_WIN)
        QRhiD3D11InitParams p;
        k->rhi.reset(QRhi::create(QRhi::D3D11, &p));
#else
        k->ersatzflaeche.reset(QRhiGles2InitParams::newFallbackSurface());
        QRhiGles2InitParams p;
        p.fallbackSurface = k->ersatzflaeche.get();
        k->rhi.reset(QRhi::create(QRhi::OpenGLES2, &p));
#endif
    }
    if (!k->rhi) {
        *grund = QCoreApplication::translate("tz::VideoAusgabe", "Es ist kein nutzbarer Grafiktreiber da.");
        return nullptr;
    }
    // Ein Treiber, der selbst nur den Prozessor nimmt, wäre langsamer als der direkte Weg.
    const QRhiDriverInfo info = k->rhi->driverInfo();
    const QByteArray geraet = info.deviceName.toLower();
    bool software = info.deviceType == QRhiDriverInfo::CpuDevice;
    for (const char *s : {"llvmpipe", "softpipe", "swiftshader", "swrast", "basic render", "gdi generic"})
        software = software || geraet.contains(s);
    if (software && !softwareErlaubt && schalter != "software") {
        *grund = QCoreApplication::translate("tz::VideoAusgabe", "Der Treiber „%1“ rechnet nur auf dem Prozessor.")
                     .arg(QString::fromUtf8(info.deviceName));
        return nullptr;
    }
    return k;
}

QString Gpukern::name() const
{
    return QStringLiteral("%1, %2").arg(QLatin1String(rhi->backendName()), QString::fromUtf8(rhi->driverInfo().deviceName));
}

// Textur in Bildgröße und, beim ersten Mal, alles Übrige anlegen.
bool Gpukern::bereite(const QSize &g, QRhiRenderPassDescriptor *art, QRhiResourceUpdateBatch *u)
{
    if (!textur || textur->pixelSize() != g) {
        const int grenze = rhi->resourceLimit(QRhi::TextureSizeMax);
        if (g.width() > grenze || g.height() > grenze)
            return false;
        if (textur)
            textur->setPixelSize(g);
        else
            textur.reset(rhi->newTexture(QRhiTexture::RGBA8, g));
        if (!textur->create())
            return false;
    }
    if (ablauf)
        return true;
    // Lage und Texturkoordinate; die erste Bildzeile gehört nach oben.
    const float oben = rhi->isYUpInNDC() ? 1.0f : -1.0f;
    const float werte[] = {-1, oben, 0, 0, -1, -oben, 0, 1, 1, oben, 1, 0, 1, -oben, 1, 1};
    ecken.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(werte)));
    // Größe von Bild und Fläche sind gleich, also nächster Punkt statt Mitteln.
    abtaster.reset(rhi->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None, QRhiSampler::ClampToEdge,
                                   QRhiSampler::ClampToEdge));
    bindung.reset(rhi->newShaderResourceBindings());
    if (!ecken->create() || !abtaster->create())
        return false;
    bindung->setBindings({QRhiShaderResourceBinding::sampledTexture(0, QRhiShaderResourceBinding::FragmentStage, textur.get(),
                                                                    abtaster.get())});
    if (!bindung->create())
        return false;
    u->uploadStaticBuffer(ecken.get(), werte);
    std::unique_ptr<QRhiGraphicsPipeline> neu(rhi->newGraphicsPipeline());
    neu->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    neu->setShaderStages({{QRhiShaderStage::Vertex, shader(QStringLiteral("anzeige.vert.qsb"))},
                          {QRhiShaderStage::Fragment, shader(QStringLiteral("anzeige.frag.qsb"))}});
    QRhiVertexInputLayout form;
    form.setBindings({{4 * sizeof(float)}});
    form.setAttributes({{0, 0, QRhiVertexInputAttribute::Float2, 0}, {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)}});
    neu->setVertexInputLayout(form);
    neu->setShaderResourceBindings(bindung.get());
    neu->setRenderPassDescriptor(art);
    if (!neu->create())
        return false;
    ablauf = std::move(neu);
    return true;
}

// `bild` muss bis zum Ende des Bildes (endFrame) unverändert bleiben.
void Gpukern::lade(const QImage &bild, QRhiResourceUpdateBatch *u)
{
    QRhiTextureSubresourceUploadDescription d(
        QByteArray::fromRawData(reinterpret_cast<const char *>(bild.constBits()), bild.sizeInBytes()));
    d.setDataStride(static_cast<quint32>(bild.bytesPerLine()));
    u->uploadTexture(textur.get(), QRhiTextureUploadDescription({0, 0, d}));
}

void Gpukern::zeichne(QRhiCommandBuffer *cb, QRhiRenderTarget *ziel, QRhiResourceUpdateBatch *u)
{
    const QSize g = ziel->pixelSize();
    cb->beginPass(ziel, Qt::black, {1.0f, 0}, u);
    cb->setGraphicsPipeline(ablauf.get());
    cb->setViewport({0, 0, static_cast<float>(g.width()), static_cast<float>(g.height())});
    cb->setShaderResources();
    const QRhiCommandBuffer::VertexInput ein(ecken.get(), 0);
    cb->setVertexInput(0, 1, &ein);
    cb->draw(4);
    cb->endPass();
}

bool Gpukern::fuelle(const QSize &g, const QImage *bild)
{
    QRhiResourceUpdateBatch *u = rhi->nextResourceUpdateBatch();
    const bool bereit = bereite(g, ketteArt.get(), u);
    if (bereit) {
        if (bild)
            lade(*bild, u);
        zeichne(kette->currentFrameCommandBuffer(), kette->currentFrameRenderTarget(), u);
    } else {
        u->release();
    }
    return bereit;
}

bool Gpukern::ketteAnpassen(QWindow *fenster)
{
    if (!kette) {
        kette.reset(rhi->newSwapChain());
        kette->setWindow(fenster);
        ketteArt.reset(kette->newCompatibleRenderPassDescriptor());
        kette->setRenderPassDescriptor(ketteArt.get());
    }
    ketteSteht = kette->createOrResize();
    return ketteSteht;
}

void Gpukern::ketteWeg()
{
    if (kette && ketteSteht)
        kette->destroy();
    ketteSteht = false;
}

// ---------------------------------------------------------------------------
// VideoGpuflaeche
// ---------------------------------------------------------------------------

VideoGpuflaeche *VideoGpuflaeche::erzeuge(Maler maler, QObject *tastenziel, QString *grund)
{
#if defined(Q_OS_MACOS)
    // Metal zeigt nur in Cocoa-Fenstern. Unter „offscreen“ entstünde die Fläche,
    // zeigte aber nie ein Bild und fiele erst nach zwei Sekunden aus.
    if (QGuiApplication::platformName() != QLatin1String("cocoa")) {
        *grund = QCoreApplication::translate("tz::VideoAusgabe", "Es ist kein nutzbarer Grafiktreiber da.");
        return nullptr;
    }
#endif
    std::unique_ptr<Gpukern> kern = Gpukern::erzeuge(false, grund);
    return kern ? new VideoGpuflaeche(std::move(kern), std::move(maler), tastenziel) : nullptr;
}

VideoGpuflaeche::VideoGpuflaeche(std::unique_ptr<Gpukern> kern, Maler maler, QObject *tastenziel)
    : m_kern(std::move(kern))
    , m_maler(std::move(maler))
    , m_tastenziel(tastenziel)
{
    setSurfaceType(kFlaechenart);
}

VideoGpuflaeche::~VideoGpuflaeche() = default;

QString VideoGpuflaeche::name() const
{
    return m_kern->name();
}

void VideoGpuflaeche::fordereBild()
{
    if (m_ausgefallen)
        return;
    m_neu = true;
    m_wartet = true;
    requestUpdate();
}

void VideoGpuflaeche::pruefe(bool sichtbar)
{
    if (m_ausgefallen)
        return;
    // Takte zählen statt Uhrzeit: Hängt das Programm selbst, ist nicht der Treiber schuld.
    if (!sichtbar) {
        m_warteTakte = 0;
        return;
    }
    if (m_wartet && ++m_warteTakte >= 8) {
        falleAus(tr("Die Grafikkarte zeigt seit zwei Sekunden kein neues Bild."));
        return;
    }
    if (!m_wartet && ++m_stehTakte >= 4) {
        m_stehTakte = 0;
        m_wartet = true;
        requestUpdate();
    }
}

void VideoGpuflaeche::falleAus(const QString &grund)
{
    if (m_ausgefallen)
        return;
    m_ausgefallen = true;
    emit ausgefallen(grund);
}

bool VideoGpuflaeche::event(QEvent *e)
{
    switch (e->type()) {
    case QEvent::UpdateRequest:
        zeige();
        break;
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
        // Esc und alles andere behandelt die VideoAusgabe.
        return QCoreApplication::sendEvent(m_tastenziel, e);
    case QEvent::PlatformSurface:
        if (static_cast<QPlatformSurfaceEvent *>(e)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed)
            m_kern->ketteWeg();
        break;
    default:
        break;
    }
    return QWindow::event(e);
}

void VideoGpuflaeche::exposeEvent(QExposeEvent *)
{
    zeige();
}

// Größenwechsel und Ähnliches: beim nächsten Bildwechsel noch einmal.
void VideoGpuflaeche::versucheNochmal()
{
    m_neu = true;
    m_wartet = true;
    if (++m_fehlversuche >= 5)
        falleAus(tr("Die Grafikkarte nimmt keine Bilder mehr an."));
    else
        requestUpdate();
}

void VideoGpuflaeche::zeige()
{
    if (m_ausgefallen || !isExposed())
        return;
    Gpukern &k = *m_kern;
    // Vor der ersten Kette kennt nur sie selbst die Größe in echten Bildpunkten.
    if ((!k.ketteSteht || k.kette->currentPixelSize() != k.kette->surfacePixelSize()) && !k.ketteAnpassen(this)) {
        if (k.kette && k.kette->surfacePixelSize().isEmpty())
            return; // Fenster ohne Fläche, kein Fehler
        falleAus(tr("Die Grafikkarte kann das Ausgabefenster nicht bedienen."));
        return;
    }
    const QSize g = k.kette->currentPixelSize();
    if (g.isEmpty())
        return;
    const bool laden = m_neu || m_bild.size() != g;
    if (laden) {
        if (m_bild.size() != g)
            m_bild = QImage(g, QImage::Format_RGB32);
        m_maler(m_bild);
        m_neu = false;
    }

    QRhi::FrameOpResult ergebnis = k.rhi->beginFrame(k.kette.get());
    if (ergebnis == QRhi::FrameOpSwapChainOutOfDate && k.ketteAnpassen(this))
        ergebnis = k.rhi->beginFrame(k.kette.get());
    if (ergebnis == QRhi::FrameOpSuccess) {
        const bool bereit = k.fuelle(g, laden ? &m_bild : nullptr);
        ergebnis = k.rhi->endFrame(k.kette.get());
        if (!bereit) {
            falleAus(tr("Die Grafikkarte kann ein Bild mit %1×%2 Bildpunkten nicht aufnehmen.").arg(g.width()).arg(g.height()));
            return;
        }
    }
    if (m_simuliert)
        ergebnis = QRhi::FrameOpDeviceLost;
    if (ergebnis == QRhi::FrameOpDeviceLost || k.rhi->isDeviceLost()) {
        falleAus(tr("Die Verbindung zur Grafikkarte ist abgerissen."));
        return;
    }
    if (ergebnis != QRhi::FrameOpSuccess) {
        versucheNochmal();
        return;
    }
    m_fehlversuche = 0;
    m_warteTakte = 0;
    m_stehTakte = 0;
    m_wartet = false;
    m_gezeigt = true;
    if (laden)
        emit bildGezeigt();
}

// ---------------------------------------------------------------------------
// VideoGpuprobe
// ---------------------------------------------------------------------------

VideoGpuprobe::VideoGpuprobe()
    : m_kern(Gpukern::erzeuge(true, &m_grund))
{
}

VideoGpuprobe::~VideoGpuprobe() = default;

bool VideoGpuprobe::bereit() const
{
    return m_kern != nullptr;
}

QString VideoGpuprobe::name() const
{
    return m_kern ? m_kern->name() : QString();
}

QImage VideoGpuprobe::zeige(const QImage &bild)
{
    QRhi *rhi = m_kern->rhi.get();
    const std::unique_ptr<QRhiTexture> ziel(
        rhi->newTexture(QRhiTexture::RGBA8, bild.size(), 1, QRhiTexture::RenderTarget | QRhiTexture::UsedAsTransferSource));
    if (!ziel->create())
        return {};
    const std::unique_ptr<QRhiTextureRenderTarget> flaeche(rhi->newTextureRenderTarget({{ziel.get()}}));
    const std::unique_ptr<QRhiRenderPassDescriptor> art(flaeche->newCompatibleRenderPassDescriptor());
    flaeche->setRenderPassDescriptor(art.get());
    QRhiCommandBuffer *cb = nullptr;
    if (!flaeche->create() || rhi->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess)
        return {};
    m_kern->ablauf.reset(); // gehört zur Fläche des vorigen Aufrufs
    QRhiReadbackResult gelesen;
    QRhiResourceUpdateBatch *u = rhi->nextResourceUpdateBatch();
    if (m_kern->bereite(bild.size(), art.get(), u)) {
        m_kern->lade(bild, u);
        m_kern->zeichne(cb, flaeche.get(), u);
        QRhiResourceUpdateBatch *lesen = rhi->nextResourceUpdateBatch();
        lesen->readBackTexture({ziel.get()}, &gelesen);
        cb->resourceUpdate(lesen);
    } else {
        u->release();
    }
    if (rhi->endOffscreenFrame() != QRhi::FrameOpSuccess || gelesen.data.isEmpty())
        return {};
    const QImage roh(reinterpret_cast<const uchar *>(gelesen.data.constData()), gelesen.pixelSize.width(),
                     gelesen.pixelSize.height(), QImage::Format_RGBX8888);
    // convertToFormat kopiert, `gelesen` lebt nicht länger als dieser Aufruf.
    const QImage fertig = roh.convertToFormat(QImage::Format_RGB32);
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    return rhi->isYUpInFramebuffer() ? fertig.flipped(Qt::Vertical) : fertig;
#else
    return rhi->isYUpInFramebuffer() ? fertig.mirrored() : fertig;
#endif
}

} // namespace tz
