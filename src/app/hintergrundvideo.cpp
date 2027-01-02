#include "hintergrundvideo.h"

#include <QFileInfo>
#include <QMutexLocker>

#ifdef TANZTURNIER_HINTERGRUNDVIDEO
#include <QMediaPlayer>
#include <QTransform>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <QVideoSink>
#endif

#include <algorithm>
#include <cmath>
#include <optional>

namespace tz {

void Videoquelle::lege(const QImage &bild)
{
    const QMutexLocker halt(&m_sperre);
    m_bild = bild;
    ++m_nummer;
}

quint64 Videoquelle::hole(QImage *bild) const
{
    const QMutexLocker halt(&m_sperre);
    if (bild)
        *bild = m_bild;
    return m_nummer;
}

#ifdef TANZTURNIER_HINTERGRUNDVIDEO

namespace {

// Umrechnung nach RGB in Festkomma (16 Nachkommastellen).
struct Farbmatrix {
    int y, rv, gu, gv, bu, schwarz;
};
Farbmatrix farbmatrix(const QVideoFrameFormat &f)
{
    // Ohne Angabe wie üblich: kleine Bilder BT.601, ab HD BT.709.
    double kr = 0.2126, kb = 0.0722;
    const auto raum = f.colorSpace();
    if (raum == QVideoFrameFormat::ColorSpace_BT601 || (raum == QVideoFrameFormat::ColorSpace_Undefined && f.frameHeight() <= 576)) {
        kr = 0.299;
        kb = 0.114;
    } else if (raum == QVideoFrameFormat::ColorSpace_BT2020) {
        kr = 0.2627;
        kb = 0.0593;
    }
    const double kg = 1.0 - kr - kb;
    const bool voll = f.colorRange() == QVideoFrameFormat::ColorRange_Full;
    const double sy = voll ? 1.0 : 255.0 / 219.0, sc = voll ? 1.0 : 255.0 / 224.0;
    const auto fest = [](double x) { return static_cast<int>(std::lround(x * 65536.0)); };
    return {fest(sy), fest(2 * (1 - kr) * sc), fest(-2 * kb * (1 - kb) / kg * sc), fest(-2 * kr * (1 - kr) / kg * sc),
            fest(2 * (1 - kb) * sc), voll ? 0 : 16};
}

// Eigene Umrechnung für die Formate, die Decoder liefern: QVideoFrame::toImage() nähme dafür die
// Grafikkarte, und die verträgt den Programmfaden des Abspielers nicht auf jedem System.
// Wie ein Bild im Speicher liegt.
struct Yuvlage {
    int teilX = 2, teilY = 2;  // Farbe in halber Auflösung
    int schritt = 1, tief = 0; // Abstand der Farbwerte in einer Ebene; 1 = zwei Byte je Wert, das obere zählt
    int schieb = 0;            // bei zwei Byte je Wert: Bits über acht
    bool verschraenkt = false, vuFolge = false;
};

std::optional<Yuvlage> yuvlage(QVideoFrameFormat::PixelFormat format)
{
    Yuvlage l;
    switch (format) {
    case QVideoFrameFormat::Format_YUV420P: break;
    case QVideoFrameFormat::Format_YV12: l.vuFolge = true; break;
    case QVideoFrameFormat::Format_YUV422P: l.teilY = 1; break;
    case QVideoFrameFormat::Format_NV12: l.verschraenkt = true; l.schritt = 2; break;
    case QVideoFrameFormat::Format_NV21: l.verschraenkt = l.vuFolge = true; l.schritt = 2; break;
    case QVideoFrameFormat::Format_P010:
    case QVideoFrameFormat::Format_P016: l.verschraenkt = true; l.schritt = 2; l.tief = 1; l.schieb = 8; break;
    case QVideoFrameFormat::Format_YUV420P10: l.tief = 1; l.schieb = 2; break;
    default: return std::nullopt;
    }
    return l;
}

QImage rgbAusYuv(const QVideoFrame &bild)
{
    const std::optional<Yuvlage> lage = yuvlage(bild.pixelFormat());
    if (!lage)
        return {};
    const int teilX = lage->teilX, teilY = lage->teilY, schritt = lage->schritt, tief = lage->tief, schieb = lage->schieb;
    const int wertbytes = tief ? 2 : 1;
    const bool verschraenkt = lage->verschraenkt, vuFolge = lage->vuFolge;
    const int b = bild.width(), h = bild.height();
    QImage aus(b, h, QImage::Format_RGB32);
    if (aus.isNull())
        return {};
    const Farbmatrix m = farbmatrix(bild.surfaceFormat());
    const auto begrenzt = [](int x) { return static_cast<quint32>(std::clamp(x >> 16, 0, 255)); };
    const auto male = [&](auto wert) {
        for (int y = 0; y < h; ++y) {
            const uchar *zy = bild.bits(0) + static_cast<qsizetype>(y) * bild.bytesPerLine(0);
            const uchar *c1 = bild.bits(1) + static_cast<qsizetype>(y / teilY) * bild.bytesPerLine(1);
            const uchar *c2 = verschraenkt ? c1 + wertbytes : bild.bits(2) + static_cast<qsizetype>(y / teilY) * bild.bytesPerLine(2);
            const uchar *zu = vuFolge ? c2 : c1, *zv = vuFolge ? c1 : c2;
            auto *ziel = reinterpret_cast<quint32 *>(aus.scanLine(y));
            for (int x = 0; x < b; x += teilX) {
                const int u = wert(zu, x / teilX * schritt) - 128, v = wert(zv, x / teilX * schritt) - 128;
                const int rot = m.rv * v + 32768, gruen = m.gu * u + m.gv * v + 32768, blau = m.bu * u + 32768;
                for (int i = x; i < std::min(x + teilX, b); ++i) {
                    const int hell = m.y * (wert(zy, i) - m.schwarz);
                    ziel[i] = 0xff000000u | begrenzt(hell + rot) << 16 | begrenzt(hell + gruen) << 8 | begrenzt(hell + blau);
                }
            }
        }
    };
    if (tief)
        male([schieb](const uchar *z, int i) { return reinterpret_cast<const quint16 *>(z)[i] >> schieb; });
    else
        male([](const uchar *z, int i) { return static_cast<int>(z[i]); });
    return aus;
}

QImage alsBild(QVideoFrame bild)
{
    if (!bild.isValid() || !bild.map(QVideoFrame::ReadOnly))
        return {};
    QImage aus = rgbAusYuv(bild);
    if (aus.isNull())
        if (const QImage::Format f = QVideoFrameFormat::imageFormatFromPixelFormat(bild.pixelFormat()); f != QImage::Format_Invalid)
            aus = QImage(bild.bits(0), bild.width(), bild.height(), bild.bytesPerLine(0), f).convertToFormat(QImage::Format_RGB32);
    if (aus.constBits() == bild.bits(0))
        aus.detach(); // der Speicher gehört dem Abspieler
    bild.unmap();
    if (aus.isNull())
        return bild.toImage().convertToFormat(QImage::Format_RGB32); // seltene Formate; schon gedreht
    // Hochkant aufgenommen: steht nur als Drehung in der Datei.
    if (const int grad = static_cast<int>(bild.surfaceFormat().rotation()) + static_cast<int>(bild.rotation()); grad % 360)
        aus = aus.transformed(QTransform().rotate(grad)).convertToFormat(QImage::Format_RGB32);
    return aus;
}

} // namespace

bool Hintergrundvideo::vorhanden()
{
    return true;
}

Hintergrundvideo::Hintergrundvideo(const QString &pfad, QObject *eltern) : QObject(eltern), m_pfad(pfad)
{
    if (!QFileInfo(pfad).isFile()) {
        falle(tr("Die Datei fehlt."));
        return;
    }
    // Auf dem Prozessor entpacken: Die Bilder werden dort gebraucht, und es hängt nicht am Grafiktreiber.
    if (!qEnvironmentVariableIsSet("QT_FFMPEG_DECODING_HW_DEVICE_TYPES"))
        qputenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES", ",");
    auto *senke = new QVideoSink(this);
    auto *spieler = new QMediaPlayer(this); // ohne Tonausgabe, also stumm
    if (!spieler->isAvailable()) {
        falle(tr("Die Wiedergabe von Videos ist auf diesem Rechner nicht verfügbar."));
        return;
    }
    // Direkt im Faden des Abspielers: Was im Turnierbüro geschieht, hält das Video nicht an.
    connect(senke, &QVideoSink::videoFrameChanged, senke, [quelle = m_quelle](const QVideoFrame &f) {
        if (const QImage b = alsBild(f); !b.isNull()) // am Ende jedes Durchlaufs kommt ein leeres
            quelle->lege(b);
    }, Qt::DirectConnection);
    connect(spieler, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &text) { falle(text); });
    connect(spieler, &QMediaPlayer::mediaStatusChanged, this, [this, spieler](QMediaPlayer::MediaStatus s) {
        if (s == QMediaPlayer::InvalidMedia)
            falle(spieler->errorString());
        else if (s == QMediaPlayer::LoadedMedia && !spieler->hasVideo())
            falle(tr("Die Datei enthält kein Video."));
    });
    spieler->setVideoOutput(senke);
    spieler->setLoops(QMediaPlayer::Infinite);
    spieler->setSource(QUrl::fromLocalFile(pfad));
    spieler->play();
}

Hintergrundvideo::~Hintergrundvideo()
{
    // Vor der Senke: Danach kommt kein Bild mehr.
    delete findChild<QMediaPlayer *>();
}

#else

bool Hintergrundvideo::vorhanden()
{
    return false;
}

Hintergrundvideo::Hintergrundvideo(const QString &pfad, QObject *eltern)
    : QObject(eltern), m_pfad(pfad), m_fehler(tr("Die Wiedergabe von Videos ist auf diesem Rechner nicht verfügbar."))
{
}

Hintergrundvideo::~Hintergrundvideo() = default;

#endif

void Hintergrundvideo::falle(const QString &grund)
{
    if (!m_fehler.isEmpty())
        return;
    m_fehler = grund.isEmpty() ? tr("Das Format wird nicht unterstützt.") : grund;
    m_quelle->lege(QImage());
    emit gefallen();
}

} // namespace tz
