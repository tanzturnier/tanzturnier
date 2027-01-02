// Videoausgabe, zweite Schicht: Szene → Bild (siehe videoausgabe.h).
// Gezeichnet wird in einem gedachten Raster von 1080 Zeilen Höhe (Breite nach
// Seitenverhältnis, bei 16:9 also 1920); der QPainter skaliert auf die
// tatsächliche Fläche. Alle Flächen sind deckend, damit Chroma-Key im
// Bildmischer sauber trennt (keine halbtransparenten Ränder auf der Key-Farbe).
#include "videoausgabe.h"
#include "videofernsteuerung.h"
#include "videogpu.h"
#include "videoeditor.h"
#include "videovorlage.h"

#include "demo.h"
#include "flaggen.h"
#include "daten/regelwerkdatei.h"
#include "kern/zeitplan.h"
#include "kern/gesamtergebnis.h"
#include "kern/ajs.h"
#include "kern/regelfassung.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QEvent>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QImage>
#include <QKeyEvent>
#include <QCache>
#include <QLineEdit>
#include <QMutex>
#include <QTabWidget>
#include <QMutexLocker>
#include <QJsonObject>
#include <QLinearGradient>
#include <QMessageBox>
#include <QPushButton>
#include <QWheelEvent>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QScopeGuard>
#include <QPainterPath>
#include <QAbstractButton>
#include <QPixmap>
#include <QRectF>
#include <QScreen>
#include <QSettings>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QTimer>
#include <QVariant>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <functional>
#include <utility>

namespace tz {

namespace {

constexpr double kHoehe = 1080.0; // gedachte Rasterhöhe
constexpr double kRand = 96.0;    // seitlicher Sicherheitsrand (5 % von 1920)
constexpr double kRandOben = 64.0;
constexpr double kRandUnten = 64.0;

// Für Zahlen, die untereinander oder an fester Stelle stehen: gleich breite Ziffern.
// Nicht für Text, sonst wird in Inter auch der Bindestrich so breit wie eine Ziffer.
QFont ziffern(QFont f)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    f.setFeature("tnum", 1);
#endif
    return f;
}

bool istZiffernschrift(const QFont &f)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    return f.isFeatureSet("tnum");
#else
    return false;
#endif
}

// Schrift des Stils für alles, was dieser Faden gerade zeichnet oder misst; leer = Inter.
thread_local QString stilschrift;

// Vorlage, aus der Bilder neu entstehen, die der Bildspeicher verdrängt hat.
thread_local const Videovorlage *stilquelle = nullptr;

struct Stilschrift {
    explicit Stilschrift(const QString &familie, const Videovorlage *quelle = nullptr) : vorher(stilschrift), quelleVorher(stilquelle)
    {
        stilschrift = familie;
        stilquelle = quelle;
    }
    ~Stilschrift()
    {
        stilschrift = vorher;
        stilquelle = quelleVorher;
    }
    Stilschrift(const Stilschrift &) = delete;
    Stilschrift &operator=(const Stilschrift &) = delete;
    QString vorher;
    const Videovorlage *quelleVorher;
};

QStringList schriftfamilien(const QString &zuerst)
{
    QStringList f{QStringLiteral("Inter"), QStringLiteral("Helvetica Neue"), QStringLiteral("Segoe UI"), QStringLiteral("Arial"),
                  QStringLiteral("Liberation Sans")};
    if (!zuerst.isEmpty())
        f.prepend(zuerst);
    return f;
}

QFont schrift(double pixel, bool fett)
{
    QFont f;
    f.setFamilies(schriftfamilien(stilschrift));
    f.setPixelSize(std::max(1, static_cast<int>(std::lround(pixel))));
    f.setBold(fett);
    f.setStyleStrategy(QFont::PreferAntialias);
    return f;
}

// Fertig gezeichnete Schrift und verkleinerte Bilder: In 4K kostet Schrift sonst
// mehr als die Zeit eines Bildes. Von der Oberfläche und vom Bildgeber genutzt.
QImage ausSpeicher(const QString &schluessel, const std::function<QImage()> &erzeuge)
{
    static QMutex sperre;
    static QCache<QString, QImage> speicher(192 * 1024); // KiB
    {
        const QMutexLocker halt(&sperre);
        if (const QImage *b = speicher.object(schluessel))
            return *b;
    }
    const QImage neu = erzeuge();
    const QMutexLocker halt(&sperre);
    speicher.insert(schluessel, new QImage(neu), 1 + static_cast<int>(neu.sizeInBytes() / 1024));
    return neu;
}

// Bild in echten Bildpunkten so setzen, dass seine linke obere Ecke nächst `ort` (Raster) liegt.
void setzeBild(QPainter &p, const QPointF &ort, const QImage &bild)
{
    const QPointF ziel = p.deviceTransform().map(ort);
    const QTransform vorher = p.worldTransform();
    p.setWorldTransform(QTransform());
    const QTransform geraet = p.deviceTransform();
    // Immer aufwärts: std::round rundet halbe Werte unter null anders, und in einem
    // Streifen (zeichneInStreifen) liegt derselbe Text einmal über, einmal unter null.
    const auto runde = [](double x) { return std::floor(x + 0.5 + 1e-6); };
    const QPointF ecke = geraet.inverted().map(QPointF(runde(ziel.x()), runde(ziel.y())));
    p.drawImage(QRectF(ecke, QSizeF(bild.size()) / geraet.m11()), bild);
    p.setWorldTransform(vorher);
}

std::atomic_int gekuerzteTexte = 0; // zählt mit für die Proben in schreibeVideoBeispiele
QMutex gekuerztSperre;
QStringList gekuerztZuletzt; // höchstens 100, für nimmGekuerzteTexte

// Mitschrift für zeichenliste(): was dieser Faden gerade an Flächen und Texten eigener Elemente zeichnet.
thread_local QList<Zeichenteil> *mitschrift = nullptr;
thread_local const Vorlagenelement *mitElement = nullptr;
thread_local int mitZeile = -1;

Zeichenteil *schreibeMit(const QPainter &p, const QRectF &r, bool text)
{
    if (!mitschrift || !mitElement)
        return nullptr;
    const double k = p.deviceTransform().m11();
    const QRectF g = p.deviceTransform().mapRect(r);
    *mitschrift << Zeichenteil{mitElement, mitZeile, text, QRectF(g.topLeft() / k, g.size() / k), {}, {}, false, {}, 0, false};
    return &mitschrift->last();
}

// Text in `r` einpassen: zu lang → mit „…“ gekürzt.
void text(QPainter &p, const QRectF &r, const QString &t, const QFont &f, const QColor &farbe,
          Qt::Alignment ausrichtung = Qt::AlignLeft | Qt::AlignVCenter)
{
    if (t.isEmpty() || r.width() <= 0)
        return;
    const QFontMetricsF fm(f);
    const QString kurz = fm.elidedText(t, Qt::ElideRight, r.width() + 1.0); // ein gerundetes Feld kürzt nicht
    if (Zeichenteil *z = schreibeMit(p, r, true)) {
        z->farbe = farbe;
        z->inhalt = t;
        z->groesse = f.pixelSize();
        z->gekuerzt = kurz != t;
        // Nur so breit wie die Schrift, für Kontrast und Überlappung.
        const double b = std::min(z->feld.width(), fm.horizontalAdvance(kurz));
        const double frei = z->feld.width() - b;
        z->feld.adjust(ausrichtung & Qt::AlignHCenter ? frei / 2 : ausrichtung & Qt::AlignRight ? frei : 0.0, 0.0,
                       ausrichtung & Qt::AlignHCenter ? -frei / 2 : ausrichtung & Qt::AlignRight ? 0.0 : -frei, 0.0);
    }
    if (kurz != t && !mitschrift) { // eine Prüfung zählt nicht als Bild der Oberfläche
        ++gekuerzteTexte;
        const QMutexLocker halt(&gekuerztSperre);
        if (gekuerztZuletzt.size() < 100)
            gekuerztZuletzt << t;
    }
    const double k = p.deviceTransform().m11();
    const double rand = 4.0; // Überhang der Buchstaben
    const double breite = fm.horizontalAdvance(kurz);
    const QImage bild = ausSpeicher(QStringLiteral("t|%1|%2|%3|%4|%5|%6").arg(k).arg(f.pixelSize()).arg(static_cast<int>(f.weight()) * 8 + (istZiffernschrift(f) ? 2 : 0) + (f.italic() ? 4 : 0)).arg(farbe.rgba()).arg(f.families().value(0) + QString::number(f.letterSpacing()), kurz), [&] {
        QImage b(static_cast<int>(std::ceil((breite + 2 * rand) * k)), static_cast<int>(std::ceil((fm.height() + 2 * rand) * k)),
                 QImage::Format_ARGB32_Premultiplied);
        b.fill(Qt::transparent);
        QPainter q(&b);
        q.setRenderHint(QPainter::TextAntialiasing);
        q.setRenderHint(QPainter::Antialiasing);
        q.scale(k, k);
        q.setFont(f);
        q.setPen(farbe);
        q.drawText(QPointF(rand, rand + fm.ascent()), kurz);
        return b;
    });
    const double x = ausrichtung & Qt::AlignHCenter ? r.left() + (r.width() - breite) / 2
        : ausrichtung & Qt::AlignRight              ? r.right() - breite
                                                    : r.left();
    setzeBild(p, QPointF(x - rand, r.top() + (r.height() - fm.height()) / 2 - rand), bild);
}

// `bild` im eigenen Seitenverhältnis mittig in `r`; nur auf deckenden Flächen.
void bildMittig(QPainter &p, const QRectF &r, const QString &schluessel, const QImage &bild)
{
    if (bild.isNull() || r.isEmpty())
        return;
    const double k = p.deviceTransform().m11();
    const QSizeF g = QSizeF(bild.size()).scaled(r.size(), Qt::KeepAspectRatio);
    const QSize echt = (g * k).toSize().expandedTo(QSize(1, 1));
    const QImage klein = ausSpeicher(QStringLiteral("b|%1|%2|%3").arg(echt.width()).arg(echt.height()).arg(schluessel), [&] {
        return bild.scaled(echt, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    });
    setzeBild(p, QPointF(r.center().x() - g.width() / 2, r.center().y() - g.height() / 2), klein);
}

// Logo der Veranstaltung; geladen einmal je Pfad und Änderungszeit.
QImage logobild(const Videogestaltung &g, QString *schluessel)
{
    if (!g.logoBild.isEmpty()) { // aus der Vorlage
        *schluessel = QStringLiteral("vlogo|") + g.logoBild;
        return vorlagenbild(g.logoBild, stilquelle);
    }
    if (g.logoPfad.isEmpty())
        return {};
    const QFileInfo datei(g.logoPfad);
    *schluessel = QStringLiteral("logo|%1|%2").arg(g.logoPfad).arg(datei.lastModified().toMSecsSinceEpoch());
    return ausSpeicher(*schluessel, [&g] { return QImage(g.logoPfad); });
}

// Breite der weißen Logoplatte bei der Höhe `h`, 0 ohne Logo.
double logobreite(const Videogestaltung &g, double h)
{
    QString s;
    const QImage bild = logobild(g, &s);
    return bild.isNull() ? 0.0 : std::round(std::clamp((h - 28.0) * bild.width() / std::max(1, bild.height()) + 40.0, h, 3.0 * h));
}

void logoplatte(QPainter &p, const QRectF &r, const Videogestaltung &g)
{
    QString s;
    const QImage bild = logobild(g, &s);
    if (bild.isNull())
        return;
    if (g.logoplatte.alpha() > 0)
        p.fillRect(r, g.logoplatte);
    bildMittig(p, r.adjusted(20.0, 14.0, -20.0, -14.0), s, bild);
}

// Schrift verkleinern (bis `kleinste`), bis `t` in `breite` passt; erst danach kürzt text().
QFont passend(QFont f, const QString &t, double breite, double kleinste)
{
    while (f.pixelSize() > kleinste && QFontMetricsF(f).horizontalAdvance(t) > breite)
        f.setPixelSize(f.pixelSize() - 2);
    return f;
}

// Fassung und Schrift des Namens für `breite`: erst die Schrift verkleinern (bis
// `kleinste`), dann die nächste kürzere Fassung nehmen. So bleiben die Nachnamen
// beider Partner ganz; erst wenn auch die kürzeste bei 24 nicht passt, kürzt text() mit „…“.
struct Namensfassung {
    QString text;
    QFont schrift;
    bool passt = false; // ohne unter `kleinste` zu gehen
};

Namensfassung waehleName(const QString &voll, const QStringList &kurz, const QFont &f, double breite, double kleinste)
{
    QString letzte = voll;
    for (const QString &t : QStringList{voll} + kurz) {
        const QFont g = passend(f, t, breite, kleinste);
        if (QFontMetricsF(g).horizontalAdvance(t) <= breite)
            return {t, g, true};
        letzte = t;
    }
    return {letzte, passend(f, letzte, breite, 24), false};
}

void name(QPainter &p, const QRectF &r, const QString &voll, const QStringList &kurz, const QFont &f, double kleinste,
          const QColor &farbe)
{
    const Namensfassung n = waehleName(voll, kurz, f, r.width(), kleinste);
    text(p, r, n.text, n.schrift, farbe);
}

// Langer Teamname in zwei Zeilen, an dem Leerzeichen getrennt, das sie am
// gleichmäßigsten füllt. So bleibt der Teambuchstabe am Ende stehen.
QStringList zweiZeilen(const QString &voll, const QStringList &kurz)
{
    const QString t = kurz.isEmpty() ? voll : kurz.first();
    const QStringList w = t.split(QLatin1Char(' '));
    QStringList beste{t};
    qsizetype laenge = t.size();
    for (qsizetype k = 1; k < w.size(); ++k) {
        const QStringList l{w.first(k).join(QLatin1Char(' ')), w.sliced(k).join(QLatin1Char(' '))};
        if (const qsizetype n = std::max(l.at(0).size(), l.at(1).size()); n < laenge) {
            laenge = n;
            beste = l;
        }
    }
    return beste;
}

// Je Partner eine Zeile auf dem Podest: die ausführlichste Fassung, die mit der
// kleinsten Schrift in `breite` passt.
QStringList podestnamen(const Videozeile &z, double breite)
{
    const QFontMetricsF m(schrift(26, true));
    QStringList teile;
    for (const QString &t : QStringList{z.mitte} + z.mitteKurz) {
        teile = t.split(QStringLiteral(" / "));
        if (std::all_of(teile.begin(), teile.end(), [&](const QString &x) { return m.horizontalAdvance(x) <= breite; }))
            break;
    }
    return teile;
}

QColor mische(const QColor &a, const QColor &b, double anteilB)
{
    const auto k = [anteilB](double x, double y) { return static_cast<float>(x * (1.0 - anteilB) + y * anteilB); };
    return QColor::fromRgbF(k(a.redF(), b.redF()), k(a.greenF(), b.greenF()), k(a.blueF(), b.blueF()));
}

void balken(QPainter &p, const QRectF &r, const Videogestaltung &g)
{
    QLinearGradient verlauf(r.topLeft(), r.topRight());
    verlauf.setColorAt(0, g.balkenVon);
    verlauf.setColorAt(1, g.balkenBis);
    p.fillRect(r, verlauf);
}

// Flagge im eigenen Seitenverhältnis mittig in `r` (liegt immer auf einem deckenden Balken).
void flagge(QPainter &p, const QRectF &r, const QString &kennung)
{
    const QImage bild = flaggenbild(kennung);
    if (bild.isNull())
        return;
    bildMittig(p, r, QStringLiteral("flagge|") + kennung, bild);
}

void hintergrund(QPainter &p, const QRect &flaeche, const Videogestaltung &g)
{
    switch (g.hintergrund) {
    case Videohintergrund::Schwarz:
        p.fillRect(flaeche, Qt::black);
        return;
    case Videohintergrund::Keyfarbe:
        p.fillRect(flaeche, g.keyfarbe);
        return;
    case Videohintergrund::Durchsichtig: {
        const QPainter::CompositionMode vorher = p.compositionMode();
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(flaeche, Qt::transparent);
        p.setCompositionMode(vorher);
        return;
    }
    case Videohintergrund::Bild: {
        // Zwischenspeicher: Datei nur bei neuem Pfad laden, Skalierung nur bei
        // neuer Größe (der Uhr-Takt zeichnet jede Sekunde).
        static QMutex sperre; // Fenster und Bildgeber zeichnen nebeneinander
        const QMutexLocker halt(&sperre);
        static QString geladenerPfad;
        static QImage bild;
        // Drei Größen vorhalten: Vorschau, Sendebild und Ausgabe zeichnen abwechselnd.
        static QImage skaliertes[3];
        static QSize groessen[3];
        static int naechster = 0;
        // Der Bildgeber malt Streifen; maßgeblich ist die ganze Fläche.
        if (geladenerPfad != g.bildPfad) {
            geladenerPfad = g.bildPfad;
            bild = QImage(g.bildPfad);
            for (int i = 0; i < 3; ++i) {
                skaliertes[i] = QImage();
                groessen[i] = QSize();
            }
        }
        if (bild.isNull()) {
            p.fillRect(flaeche, Qt::black);
            return;
        }
        // In echten Bildpunkten, sonst würde das Foto auf skalierten Schirmen weich.
        const QSize echt = (QSizeF(flaeche.size()) * p.device()->devicePixelRatio()).toSize();
        int platz = -1;
        for (int i = 0; i < 3; ++i)
            if (groessen[i] == echt)
                platz = i;
        if (platz < 0) {
            platz = naechster;
            naechster = (naechster + 1) % 3;
            skaliertes[platz] = bild.scaled(echt, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            groessen[platz] = echt;
        }
        const QImage &skaliert = skaliertes[platz];
        const QRect quelle((skaliert.width() - echt.width()) / 2, (skaliert.height() - echt.height()) / 2, echt.width(),
                           echt.height());
        p.drawImage(flaeche, skaliert, quelle);
        return;
    }
    }
}

// --- Formen (Koordinaten im gedachten Raster, Breite b) ----------------------

// Bewegung: Jede Form bekommt die Zeit `t` in ms seit Beginn ihres Auftritts
// (kSteht = fertig). Bewegt wird nur durch Aufdecken (Clip) und Schieben
// deckender Flächen. Überblenden mit der Key-Farbe gäbe Farbsäume.
constexpr double kSteht = 1e9;
constexpr double kHinaus = 250.0;    // Abgang jeder Form
constexpr double kRandAuf = 300.0;   // stehende Tafel und kleine Uhr klappen auf
constexpr double kWechsel = 280.0;   // Textwechsel in stehender Bauchbinde
constexpr double kBalkenVorlauf = 80.0; // so viel eher ist der Balken für einen längeren Namen breit genug
constexpr double kZeileAuf = 250.0;  // eine Listenzeile
constexpr double kZeileTakt = 80.0;  // Abstand der Listenzeilen
constexpr double kKachelAuf = 200.0;
constexpr double kKachelnGesamt = 500.0; // Beginn der letzten Kachel
constexpr double kGlanzAb = 600.0;   // Lichtstreif über den Sieger
constexpr double kGlanzDauer = 800.0;
constexpr double kGeduld = 1000.0;   // so lange wartet die nächste Einblendung höchstens auf einen Aufbau

double weichAus(double x) { x = std::clamp(x, 0.0, 1.0); return 1.0 - std::pow(1.0 - x, 3.0); }
double weichEin(double x) { x = std::clamp(x, 0.0, 1.0); return x * x * x; }
double zwischen(double a, double b, double x) { return a + (b - a) * x; }

// Zeichnen auf `r` begrenzen, zusätzlich zur bestehenden Begrenzung.
template <typename F>
void begrenzt(QPainter &p, const QRectF &r, F &&zeichne)
{
    if (r.width() <= 0 || r.height() <= 0)
        return;
    p.save();
    p.setClipRect(r, Qt::IntersectClip);
    zeichne();
    p.restore();
}

// Feld für Platz oder Nummer: Gold nur für den ersten Platz, dann Silber, Bronze,
// Blau; ohne Platz Grau. Startnummern und Kennungen: Blau mit Rand in der Akzentfarbe.
struct Feldfarbe {
    QColor flaeche;
    QColor schrift;
    bool rand = false;
};
Feldfarbe feldfarbe(int rang, const Videogestaltung &g)
{
    switch (rang) {
    case kOhnePlatz: return {QColor(90, 98, 112), g.text};
    case 0: return {mische(g.balkenVon, QColor(0, 0, 0), 0.35), g.text, true};
    case 1: return {g.akzent, mische(g.balkenVon, QColor(0, 0, 0), 0.35)};
    case 2: return {g.silber, mische(g.balkenVon, QColor(0, 0, 0), 0.35)};
    case 3: return {g.bronze, mische(g.balkenVon, QColor(0, 0, 0), 0.35)};
    default: return {g.balkenBis, g.text};
    }
}

void fuelleFeld(QPainter &p, const QRectF &r, int rang, const Videogestaltung &g)
{
    const Feldfarbe f = feldfarbe(rang, g);
    p.fillRect(r, f.flaeche);
    if (f.rand)
        p.fillRect(QRectF(r.right() - 8.0, r.top(), 8.0, r.height()), g.akzent);
}

// Maße einer Bauchbinde.
struct Bindenmass {
    double y = 0, h = 0;
    double kennungB = 0; // Breite des Felds links, 0 = keins
    double rechts = 0;   // rechte Kante
    double flaggeB = 0;
    double oberH = 0;    // Zeile über dem Balken, 0 = keine
    double oberB = 0;
    double logoB = 0;    // Logoplatte am rechten Ende
    double k = 1; // Vergrößerung von Schrift und Zeilen (Sieger)
    QStringList namen;   // Name in einer oder zwei Zeilen
    QFont namensschrift;
    double mehr = 0;     // zusätzliche Höhe für die zweite Namenszeile
    QString untertitel;  // zweite Zeile, so weit sie Platz hat
    QFont unterschrift;
};

QFont kennungsschrift(const Videoszene &s, const Bindenmass &m)
{
    return ziffern(schrift((s.untertitel.isEmpty() ? 72 : 84) * (s.sieger ? 1.7 : m.k), true));
}

constexpr double kBindenLogoHoechstens = 300.0; // sonst bleibt dem Namen zu wenig
constexpr int kBindenUnterKlein = 30; // kleinste Schrift der zweiten Zeile

Bindenmass bindenmass(double b, const Videoszene &s, const Videogestaltung &g)
{
    Bindenmass m;
    m.k = s.sieger ? 1.28 : 1.0;
    m.h = std::round((s.untertitel.isEmpty() ? 120.0 : 156.0) * m.k);
    m.flaggeB = s.flagge.isEmpty() ? 0.0 : 160.0; // 132 Flagge + 28 Abstand
    m.logoB = std::min(kBindenLogoHoechstens, logobreite(g, m.h));
    if (!s.kennung.isEmpty())
        m.kennungB = std::ceil(std::max(m.h, std::min(360.0, QFontMetricsF(kennungsschrift(s, m)).horizontalAdvance(s.kennung) + 56.0)));
    if (!s.oberzeile.isEmpty()) {
        m.oberH = std::round(48.0 * m.k);
        m.oberB = std::ceil(std::min(b - 2 * kRand, QFontMetricsF(schrift(28 * m.k, true)).horizontalAdvance(s.oberzeile) + 56.0));
    }
    // Reicht der Platz auch klein nicht, fallen ganze Teile der zweiten Zeile weg.
    const double platz = b - 2 * kRand - m.kennungB - m.flaggeB - m.logoB - 72.0; // 2 × Innenrand
    // Name: Teams (höchstens eine kürzere Fassung) brechen um, ehe der Name klein wird;
    // der Sieger soll immer das Größte im Balken sein.
    const bool umbrechen = s.titelKurz.size() <= 1 && !s.titel.contains(QStringLiteral(" / "));
    const Namensfassung n = waehleName(s.titel, s.titelKurz, schrift(62 * m.k, true), platz, umbrechen ? 44 * m.k : 44);
    m.namen = {n.text};
    m.namensschrift = n.schrift;
    if (umbrechen && !n.passt)
        if (const QStringList zeilen = zweiZeilen(s.titel, s.titelKurz); zeilen.size() == 2) {
            m.namen = zeilen;
            m.namensschrift = schrift(48 * m.k, true);
            for (const QString &zeile : zeilen)
                m.namensschrift = passend(m.namensschrift, zeile, platz, 24);
            m.mehr = std::round((s.untertitel.isEmpty() ? 28.0 : 52.0) * m.k);
        }
    m.h += m.mehr;
    m.y = kHoehe - kRandUnten - m.h;
    m.untertitel = s.untertitelOhneLogo && m.logoB > 0 && !s.untertitelKurz.isEmpty() ? s.untertitelKurz.first() : s.untertitel;
    for (const QString &kurz : s.untertitelKurz) {
        if (QFontMetricsF(schrift(kBindenUnterKlein, false)).horizontalAdvance(m.untertitel) <= platz)
            break;
        m.untertitel = kurz;
    }
    // Nie größer als der Name.
    m.unterschrift = passend(schrift(std::min(38.0 * m.k, m.namensschrift.pixelSize() - 6.0), false), m.untertitel, platz, kBindenUnterKlein);
    // So breit wie der Inhalt; erst am Sicherheitsrand wird verkleinert und gekürzt.
    double textB = QFontMetricsF(schrift(38 * m.k, false)).horizontalAdvance(m.untertitel);
    if (m.namen.size() == 1)
        textB = std::max(textB, QFontMetricsF(schrift(62 * m.k, true)).horizontalAdvance(s.titel));
    else
        for (const QString &zeile : m.namen)
            textB = std::max(textB, QFontMetricsF(m.namensschrift).horizontalAdvance(zeile));
    const double bedarf = m.kennungB + m.flaggeB + m.logoB + 80.0 + textB;
    // Ganze Rasterpunkte: gebrochene Kanten mischten sich mit der Key-Farbe.
    m.rechts = std::ceil(kRand + std::min(b - 2 * kRand, std::max({860.0, bedarf, m.oberB})));
    return m;
}

void bindenkennung(QPainter &p, const Videoszene &s, const Bindenmass &m, const Videogestaltung &g)
{
    text(p, QRectF(kRand, m.y, m.kennungB - (feldfarbe(s.rang, g).rand ? 8.0 : 0.0), m.h), s.kennung,
         passend(kennungsschrift(s, m), s.kennung, m.kennungB - 40.0, 40), feldfarbe(s.rang, g).schrift, Qt::AlignCenter);
}

// Flagge, Haupt- und zweite Zeile.
void bindentext(QPainter &p, const Videoszene &s, const Bindenmass &m, const Videogestaltung &g)
{
    const double innen = 36.0;
    const double links = kRand + m.kennungB + innen;
    flagge(p, QRectF(links, m.y + 16.0, 132.0, m.h - 8.0 - 32.0), s.flagge);
    const QRectF raum(links + m.flaggeB, m.y, m.rechts - links - innen - m.flaggeB - m.logoB, m.h - 8.0);
    const bool allein = s.untertitel.isEmpty();
    if (m.namen.size() == 1) {
        text(p, allein ? raum : QRectF(raum.left(), m.y + 14.0 * m.k, raum.width(), 76.0 * m.k), m.namen.first(), m.namensschrift, g.text);
    } else {
        for (int i = 0; i < 2; ++i)
            text(p, QRectF(raum.left(), m.y + (12.0 + 56.0 * i) * m.k, raum.width(), 58.0 * m.k), m.namen.at(i), m.namensschrift, g.text);
    }
    if (allein)
        return;
    text(p, QRectF(raum.left(), m.y + 88.0 * m.k + m.mehr, raum.width(), 52.0 * m.k), m.untertitel, m.unterschrift,
         mische(g.text, g.balkenBis, 0.18));
}

void bindenoberzeile(QPainter &p, const Videoszene &s, const Bindenmass &m, double y, const Videogestaltung &g)
{
    if (m.oberH <= 0)
        return;
    p.fillRect(QRectF(kRand, y, m.oberB, m.oberH), mische(g.balkenVon, QColor(0, 0, 0), 0.35));
    text(p, QRectF(kRand + 28.0, y, m.oberB - 56.0, m.oberH), s.oberzeile, schrift(28 * m.k, true), g.akzent);
}

// Ein schräger Lichtstreif läuft einmal über `r` (nur innerhalb der deckenden Fläche).
void glanz(QPainter &p, const QRectF &r, double x)
{
    if (x <= 0 || x >= 1)
        return;
    begrenzt(p, r, [&] {
        const double breite = 260.0;
        const double mitte = zwischen(r.left() - breite, r.right() + breite, x);
        QLinearGradient v(QPointF(mitte - breite / 2, r.top()), QPointF(mitte + breite / 2, r.top() + 60.0));
        v.setColorAt(0, QColor(255, 255, 255, 0));
        v.setColorAt(0.5, QColor(255, 255, 255, 110));
        v.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(r, v);
    });
}

// Inhalt in `maske` wechseln: alt nach oben hinaus, neu von unten herein. `w`: Anteil des Wechsels, ab 1 steht der neue.
template <typename Alt, typename Neu>
void rolleInhalt(QPainter &p, const QRectF &maske, double w, Alt &&zeichneAlt, Neu &&zeichneNeu)
{
    begrenzt(p, maske, [&] {
        if (w >= 1.0) {
            zeichneNeu();
            return;
        }
        p.save();
        p.translate(0, -w * maske.height());
        zeichneAlt();
        p.restore();
        p.translate(0, (1.0 - w) * maske.height());
        zeichneNeu();
    });
}

// Wechsel einer stehenden Bauchbinde: `w` Anteil des Texts, `breite` Anteil der Balkenlänge.
struct Bindenwechsel {
    const Videoszene *von = nullptr; // ohne: Auftritt
    Bindenmass alt, neu;
    double w = 1.0, breite = 1.0;
};

Bindenwechsel bindenwechsel(double b, const Videoszene &s, const Videogestaltung &g, double t, const Videoszene *von)
{
    Bindenwechsel x;
    x.von = von;
    x.neu = bindenmass(b, s, g);
    x.alt = von ? bindenmass(b, *von, g) : x.neu;
    // Wird der Balken länger, wächst er vor dem Textwechsel; sonst wäre das Ende des neuen Namens erst abgeschnitten.
    const double vorlauf = x.neu.rechts > x.alt.rechts ? kBalkenVorlauf : 0.0;
    x.w = von ? weichAus((t - vorlauf) / (kWechsel - vorlauf)) : 1.0;
    x.breite = vorlauf > 0 ? weichAus(t / vorlauf) : x.w;
    return x;
}

// Maße des Balkens mitten im Wechsel.
Bindenmass zwischenmass(const Bindenwechsel &x)
{
    Bindenmass m = x.neu;
    if (x.w >= 1.0)
        return m;
    m.y = std::round(zwischen(x.alt.y, x.neu.y, x.w));
    m.h = kHoehe - kRandUnten - m.y;
    m.kennungB = std::round(zwischen(x.alt.kennungB, x.neu.kennungB, x.w));
    m.rechts = std::round(zwischen(x.alt.rechts, x.neu.rechts, x.breite));
    return m;
}

// Zeile über dem Balken (Oberkante `y`); `auf`: Anteil ihres Auftritts ohne Wechsel.
void bindenoberzeilen(QPainter &p, const Videoszene &s, const Bindenwechsel &x, double y, double auf, const Videogestaltung &g)
{
    if (x.von && x.von->oberzeile == s.oberzeile) { // steht sie schon mit demselben Text, bleibt sie stehen
        bindenoberzeile(p, s, x.neu, std::round(y - x.neu.oberH), g);
        return;
    }
    if (x.von && x.w < 1.0)
        begrenzt(p, QRectF(0, 0, kRand + x.alt.oberB * (1.0 - x.w), kHoehe),
                 [&] { bindenoberzeile(p, *x.von, x.alt, std::round(y - x.alt.oberH), g); });
    begrenzt(p, QRectF(0, 0, kRand + x.neu.oberB * (x.von ? x.w : auf), kHoehe),
             [&] { bindenoberzeile(p, s, x.neu, std::round(y - x.neu.oberH), g); });
}

// `von`: Bauchbinde, die schon steht; dann bleibt der Balken und nur der Inhalt wechselt.
void bauchbinde(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t,
                const Videoszene *von = nullptr)
{
    const Bindenwechsel x = bindenwechsel(b, s, g, t, von);
    const Bindenmass &alt = x.alt, &neu = x.neu;
    const Bindenmass m = zwischenmass(x);
    // Auftritt: goldenes Feld wischt auf, Balken klappt nach rechts, Text schiebt sich hoch.
    const double balkenAb = m.kennungB > 0 ? 100.0 : 0.0;
    const double feldAuf = von ? 1.0 : weichAus(t / 150.0);
    const double balkenAuf = von ? 1.0 : weichAus((t - balkenAb) / 350.0);
    const double textAuf = von ? 1.0 : weichAus((t - balkenAb - 180.0) / 250.0);
    const QRectF feld(kRand, m.y, m.kennungB, m.h);
    const QRectF bar(kRand + m.kennungB, m.y, m.rechts - kRand - m.kennungB, m.h);
    const double textraumH = m.h - 8.0; // ohne Akzentlinie

    begrenzt(p, QRectF(feld.left(), feld.top(), feld.width() * feldAuf, feld.height()), [&] {
        fuelleFeld(p, feld, s.rang, g);
        const bool gleich = von && von->kennung == s.kennung && von->rang == s.rang && alt.h == neu.h;
        rolleInhalt(p, feld, gleich ? 1.0 : x.w, [&] { bindenkennung(p, *von, alt, g); }, [&] { bindenkennung(p, s, neu, g); });
    });
    begrenzt(p, QRectF(bar.left(), bar.top(), bar.width() * balkenAuf, bar.height()), [&] {
        balken(p, bar, g);
        p.fillRect(QRectF(bar.left(), bar.bottom() - 8.0, bar.width(), 8.0), g.akzent);
        const QRectF maske(bar.left(), bar.top(), bar.width(), textraumH);
        begrenzt(p, maske, [&] {
            if (textAuf <= 0)
                return;
            p.translate(0, (1.0 - textAuf) * maske.height());
            const bool gleich = von && von->titel == s.titel && von->untertitel == s.untertitel && von->flagge == s.flagge
                && alt.kennungB == neu.kennungB && alt.h == neu.h;
            rolleInhalt(p, maske, gleich ? 1.0 : x.w, [&] { bindentext(p, *von, alt, g); }, [&] { bindentext(p, s, neu, g); });
        });
        if (m.logoB > 0)
            logoplatte(p, QRectF(bar.right() - m.logoB, bar.top(), m.logoB, bar.height()), g);
        if (s.sieger)
            glanz(p, bar, (t - kGlanzAb) / kGlanzDauer);
    });
    bindenoberzeilen(p, s, x, m.y, weichAus((t - balkenAb - 100.0) / 350.0), g);
}

// Kopfbalken für Liste und Nummern; liefert die Unterkante.
double kopf(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t)
{
    const QRectF r(kRand, kRandOben, b - 2 * kRand, 128.0);
    const double unten = r.bottom() + 8.0;
    begrenzt(p, QRectF(r.left(), r.top(), r.width() * weichAus(t / 350.0), unten - r.top()), [&] {
    balken(p, r, g);
    p.fillRect(QRectF(r.left(), r.bottom(), r.width(), 8.0), g.akzent);
    const double logoB = logobreite(g, r.height());
    logoplatte(p, QRectF(r.right() - logoB, r.top(), logoB, r.height()), g);
    const QRectF innen = r.adjusted(36.0, 0, -36.0 - logoB, 0);
    if (s.untertitel.isEmpty()) {
        text(p, innen, s.titel, schrift(60, true), g.text);
    } else {
        text(p, QRectF(innen.left(), r.top() + 12.0, innen.width(), 66.0), s.titel,
             passend(schrift(56, true), s.titel, innen.width(), 36), g.text);
        text(p, QRectF(innen.left(), r.top() + 76.0, innen.width(), 44.0), s.untertitel,
             passend(schrift(34, false), s.untertitel, innen.width(), 28),
             mische(g.text, g.balkenBis, 0.18));
    }
    });
    return unten;
}

// Wenige Spalten tragen ausgeschriebene Tänze, notfalls in zwei Zeilen.
double spaltenkopfhoehe(const Videoszene &s)
{
    return s.spalten.isEmpty() ? 0.0 : s.spalten.size() <= 6 ? 76.0 : 52.0;
}

// Oberkante der ersten Zeile, ohne Lücke unter Kopf und Spaltenköpfen: Durch
// eine Liste darf nirgends das Kamerabild scheinen.
double zeilenOben(const Videoszene &s)
{
    return kRandOben + 136.0 + spaltenkopfhoehe(s);
}

constexpr double kLegendeH = 48.0;
constexpr double kSummenrand = 20.0; // Luft rechts der Summe bis zur Kante
double summenbreite(const Videoszene &s) { return s.summenspalte ? 165.0 + kSummenrand : 0.0; }

// Gewonnene Tänze stehen in der Akzentfarbe, auch geteilte („1,5“).
bool istGewonnen(const QString &wert)
{
    return wert == QLatin1String("1") || wert == QLatin1String("1,5");
}

// Punkte einer Tafel in einer Größe: Der längste Wert bestimmt sie für alle Spalten (`b` breit, die Summe `summeB`).
QFont zahlenschrift(const Videoszene &s, double b, double summeB)
{
    const qsizetype n = s.spalten.size();
    QString lang, langSumme;
    for (const Videozeile &z : s.zeilen)
        for (qsizetype i = 0; i < z.werte.size(); ++i)
            if (QString &l = s.summenspalte && i == n - 1 ? langSumme : lang; z.werte.at(i).size() > l.size())
                l = z.werte.at(i);
    return passend(passend(ziffern(schrift(44, true)), lang, b - 18.0, 26), langSumme, summeB > 0 ? summeB - kSummenrand - 18.0 : b, 26);
}

// Spaltenkopf in bis zu zwei Zeilen („Langsamer Walzer“); eine Schriftgröße für alle Köpfe.
void spaltenkopf(QPainter &p, const QRectF &feld, const QString &kopf, const Videoszene &s, const QColor &farbe)
{
    QStringList alle;
    for (const QString &x : s.spalten)
        alle << spaltenkopfZeilen(x);
    QFont f = schrift(28, true);
    for (const QString &x : alle)
        f = passend(f, x, feld.width() - 8.0, 22);
    const QStringList teile = spaltenkopfZeilen(kopf);
    const double zeile = feld.height() / 2 - 6.0;
    double y = feld.center().y() - zeile * static_cast<double>(teile.size()) / 2;
    for (const QString &x : teile) {
        text(p, QRectF(feld.left(), y, feld.width(), zeile), x, f, farbe, Qt::AlignCenter);
        y += zeile;
    }
}

// Zahlenspalten rechtsbündig in `r`; `kopf` für die Spaltenköpfe.
void zahlen(QPainter &p, const QRectF &r, const QStringList &werte, const Videoszene &s, const Videogestaltung &g, bool kopf)
{
    const qsizetype n = s.spalten.size();
    if (n == 0)
        return;
    const double summeB = summenbreite(s);
    const double b = (r.width() - summeB) / static_cast<double>(s.summenspalte ? n - 1 : n);
    const QFont wertF = kopf ? QFont() : zahlenschrift(s, b, summeB);
    double x = r.left();
    for (qsizetype i = 0; i < n && i < werte.size(); ++i) {
        const bool summe = s.summenspalte && i == n - 1;
        const QRectF feld(x, r.top(), summe ? summeB - kSummenrand : b, r.height());
        x = feld.right();
        const QString &w = werte.at(i);
        const QColor farbe = !kopf && !summe && istGewonnen(w) ? g.akzent
            : kopf || summe                                    ? g.text
                                                               : mische(g.text, g.balkenBis, 0.18);
        if (kopf && n <= 6) {
            spaltenkopf(p, feld, w, s, farbe);
            continue;
        }
        QFont f = kopf ? passend(schrift(34, true), w, feld.width() - 8.0, 24) : wertF;
        f.setBold(kopf || summe || farbe == g.akzent);
        text(p, feld, w, f, farbe, Qt::AlignCenter);
    }
}

// Breite aller Zahlenspalten; bis fünf Tänze großzügig, bei zehn schmaler.
double zahlenbreite(const Videoszene &s)
{
    if (s.spalten.isEmpty())
        return 0;
    const double n = static_cast<double>(s.spalten.size() - (s.summenspalte ? 1 : 0));
    return std::round(std::min(150.0, 800.0 / n) * n) + summenbreite(s);
}

// Zwei Partner untereinander; ohne Schrägstrich eine Zeile.
void namenZweizeilig(QPainter &p, const QRectF &r, const QString &voll, const QStringList &kurz, const QColor &farbe)
{
    const QStringList teile = voll.split(QStringLiteral(" / "));
    if (teile.size() != 2) {
        const Namensfassung n = waehleName(voll, kurz, schrift(40, true), r.width(), 32);
        if (n.passt) {
            text(p, r, n.text, n.schrift, farbe);
            return;
        }
        if (const QStringList zeilen = zweiZeilen(voll, kurz); zeilen.size() == 2) {
            QFont g = schrift(32, true);
            for (const QString &x : zeilen)
                g = passend(g, x, r.width(), 22);
            const double h = (r.height() - 6.0) / 2;
            text(p, QRectF(r.left(), r.top() + 3.0, r.width(), h), zeilen.at(0), g, farbe);
            text(p, QRectF(r.left(), r.top() + 3.0 + h, r.width(), h), zeilen.at(1), g, farbe);
            return;
        }
        text(p, r, voll, passend(schrift(40, true), voll, r.width(), 28), farbe);
        return;
    }
    // Ein eigener Kurzname ohne Schrägstrich gilt für beide zusammen.
    if (kurz.size() == 1 && !kurz.first().contains(QStringLiteral(" / "))) {
        const QFontMetricsF m(schrift(28, true));
        if (std::any_of(teile.begin(), teile.end(), [&](const QString &x) { return m.horizontalAdvance(x) > r.width(); })) {
            namenZweizeilig(p, r, kurz.first(), {}, farbe);
            return;
        }
    }
    const double h = (r.height() - 6.0) / 2;
    for (int i = 0; i < 2; ++i) {
        // Kürzere Fassungen desselben Partners, falls der Name nicht passt.
        QStringList fassungen;
        for (const QString &x : kurz)
            if (const QStringList k = x.split(QStringLiteral(" / ")); k.size() == 2)
                fassungen << k.at(i);
        name(p, QRectF(r.left(), r.top() + 3.0 + i * h, r.width(), h), teile.at(i), fassungen, schrift(34, true), 28, farbe);
    }
}

constexpr double kListenzeileH = 82.0;
constexpr double kListenfuge = 8.0; // gehört zur Zeile darüber, damit die Tafel überall deckt

// Spalten einer Liste, für alle ihre Zeilen gleich.
struct Listenmass {
    double breite = 0;
    double linksB = 0, flaggeB = 0, kuerzelB = 0, mitteB = 0, rechtsB = 0;
    bool mitZahlen = false;
    bool untereinander = false; // Partner in zwei Zeilen
};

Listenmass listenmass(double b, const Videoszene &s)
{
    Listenmass m;
    m.breite = b - 2 * kRand;
    m.linksB = s.spalten.isEmpty() ? 190.0 : 140.0;
    const double zahlenB = zahlenbreite(s);
    m.mitZahlen = zahlenB > 0;
    m.rechtsB = m.mitZahlen ? zahlenB : std::min(620.0, m.breite * 0.36);
    // Spalte für Flaggen nur, wenn eine Zeile eine hat; Namen bleiben bündig.
    m.flaggeB = std::any_of(s.zeilen.begin(), s.zeilen.end(), [](const Videozeile &z) { return !z.flagge.isEmpty(); }) ? 108.0 : 0.0;
    m.kuerzelB = std::any_of(s.zeilen.begin(), s.zeilen.end(), [](const Videozeile &z) { return !z.kuerzel.isEmpty(); }) ? 104.0 : 0.0;
    m.mitteB = m.breite - m.linksB - m.rechtsB - 64.0 - m.flaggeB - m.kuerzelB;
    // Passt ein Name nicht mehr gut lesbar in eine Zeile, stehen auf der ganzen
    // Tafel die Partner untereinander: ausgeschrieben und überall gleich.
    m.untereinander = std::any_of(s.zeilen.begin(), s.zeilen.end(), [&](const Videozeile &z) {
        return QFontMetricsF(schrift(38, true)).horizontalAdvance(z.mitte) > m.mitteB;
    });
    return m;
}

// Verein und Land rechts in der Zeile.
void listenverein(QPainter &p, const QRectF &rechts, const Videozeile &z, const Videogestaltung &g)
{
    // Langer Verein: zwei Zeilen statt „…“; das Land zeigt dann die Flagge.
    QString oben = z.rechts, unten = z.rechtsUnten;
    const QFontMetricsF fm(schrift(28, false));
    if (fm.horizontalAdvance(oben) > rechts.width() && (unten.isEmpty() || !z.flagge.isEmpty())) {
        const QStringList worte = oben.split(QLatin1Char(' '));
        qsizetype k = worte.size() - 1;
        while (k > 1 && fm.horizontalAdvance(worte.first(k).join(QLatin1Char(' '))) > rechts.width())
            --k;
        oben = worte.first(k).join(QLatin1Char(' '));
        unten = worte.sliced(k).join(QLatin1Char(' '));
    }
    const bool zweizeilig = !unten.isEmpty();
    const QColor blass = mische(g.text, g.balkenBis, 0.18);
    text(p, zweizeilig ? rechts.adjusted(0, 5.0, 0, -37.0) : rechts, oben,
         passend(schrift(zweizeilig ? 32 : 36, false), oben, rechts.width(), 28), blass,
         Qt::AlignRight | Qt::AlignVCenter);
    if (zweizeilig)
        text(p, rechts.adjusted(0, 43.0, 0, -5.0), unten, passend(schrift(28, false), unten, rechts.width(), 24), blass,
             Qt::AlignRight | Qt::AlignVCenter);
}

void listenzeile(QPainter &p, const QRectF &r, const Videozeile &z, const Listenmass &m, const Videoszene &s, const Videogestaltung &g)
{
    const double x = r.left(), y = r.top(), h = r.height();
    const QRectF feld(x, y, m.linksB, h);
    if (z.hervor)
        p.fillRect(QRectF(x + m.linksB, y, 10.0, h), g.akzent);
    const Feldfarbe farbe = feldfarbe(z.rang, g);
    fuelleFeld(p, feld, z.rang, g);
    text(p, feld.adjusted(0, 0, farbe.rand ? -8.0 : 0.0, 0), z.links, passend(ziffern(schrift(46, true)), z.links, m.linksB - 20.0, 30), farbe.schrift, Qt::AlignCenter);
    flagge(p, QRectF(x + m.linksB + 24.0, y + 13.0, 88.0, h - 26.0), z.flagge);
    if (!z.kuerzel.isEmpty())
        text(p, QRectF(x + m.linksB + 28.0 + m.flaggeB, y, 88.0, h), z.kuerzel, schrift(36, false), mische(g.text, g.balkenBis, 0.18));
    const QRectF mitte(x + m.linksB + 32.0 + m.flaggeB + m.kuerzelB, y, m.mitteB, h);
    if (m.untereinander)
        namenZweizeilig(p, mitte, z.mitte, z.mitteKurz, g.text);
    else
        name(p, mitte, z.mitte, z.mitteKurz, schrift(44, true), 36, g.text);
    if (m.mitZahlen && !z.werte.isEmpty())
        zahlen(p, QRectF(x + m.breite - m.rechtsB, y, m.rechtsB, h), z.werte, s, g, false);
    else
        listenverein(p, QRectF(x + m.breite - m.rechtsB - 16.0, y, m.rechtsB - 16.0, h), z, g);
}

// Hat die neue Seite mehr Zeilen als die alte (`alt`), rollt sich der zusätzliche Teil als ein Stück
// auf: Zeile für Zeile schiene zwischen zweien das Kamerabild durch. Liefert, bis wohin er reicht.
double rollkante(double oben, qsizetype alt, qsizetype zeilen, double t)
{
    const double neuOben = oben + static_cast<double>(alt) * (kListenzeileH + kListenfuge) - kListenfuge;
    const double neuUnten = oben + static_cast<double>(zeilen) * (kListenzeileH + kListenfuge) - kListenfuge;
    const double neuAb = static_cast<double>(alt) * kZeileTakt;
    const double neuBis = static_cast<double>(std::max<qsizetype>(zeilen, 1) - 1) * kZeileTakt + kZeileAuf;
    return neuOben + (neuUnten - neuOben) * (neuBis > neuAb ? weichAus((t - neuAb) / (neuBis - neuAb)) : 1.0);
}

// Alle Zeilen ab `oben`; liefert, wo die nächste stünde.
double listenzeilen(QPainter &p, double oben, const Listenmass &m, const Videoszene &s, const Videogestaltung &g, double t, const Videoszene *von)
{
    const QColor zeileA = mische(g.balkenVon, QColor(0, 0, 0), 0.25);
    const QColor zeileB = mische(g.balkenVon, g.balkenBis, 0.35);
    const QColor hervor = mische(g.balkenBis, QColor(255, 255, 255), 0.12); // wer eben getanzt hat
    const QColor grund = mische(g.balkenVon, QColor(0, 0, 0), 0.6);
    const qsizetype alt = von ? von->zeilen.size() : 0;
    const double rolle = rollkante(oben, alt, s.zeilen.size(), t);
    double y = oben;
    for (qsizetype i = 0; i < s.zeilen.size(); ++i) {
        const Videozeile &z = s.zeilen.at(i);
        const QRectF r(kRand, y, m.breite, kListenzeileH);
        const bool zusaetzlich = von && i >= alt;
        const double auf = weichAus((t - static_cast<double>(i) * kZeileTakt) / kZeileAuf);
        const double ganzH = kListenzeileH + (i + 1 < s.zeilen.size() ? kListenfuge : 0.0);
        if (zusaetzlich)
            p.fillRect(QRectF(kRand, y - kListenfuge, m.breite, std::clamp(rolle - y + kListenfuge, 0.0, kListenfuge)), grund);
        else if (von && i > 0 && auf > 0)
            p.fillRect(QRectF(kRand, y - kListenfuge, m.breite, kListenfuge), grund);
        // Auftritt von links nach rechts, Seitenwechsel von oben nach unten.
        const QRectF offen = von ? QRectF(kRand, y, m.breite, zusaetzlich ? std::clamp(rolle - y, 0.0, ganzH) : ganzH * auf)
                                 : QRectF(kRand, y, m.breite * auf, ganzH);
        begrenzt(p, offen, [&] {
            p.fillRect(QRectF(kRand, y + kListenzeileH, m.breite, ganzH - kListenzeileH), grund);
            p.fillRect(r, z.hervor ? hervor : i % 2 == 0 ? zeileA : zeileB);
            listenzeile(p, r, z, m, s, g);
        });
        y += kListenzeileH + kListenfuge;
    }
    return y;
}

// `von`: Liste, die schon steht (vorherige Seite); dann bleibt der Kopf und die
// neuen Zeilen decken die alten nacheinander zu.
void liste(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t, const Videoszene *von = nullptr)
{
    if (von) // neuer Kopf („Seite 2 von 3“) deckt den alten zu
        begrenzt(p, QRectF(kRand, kRandOben, b - 2 * kRand, 136.0 * weichAus(t / kZeileAuf)),
                 [&] { kopf(p, b, s, g, kSteht); });
    else
        kopf(p, b, s, g, t);
    const double oben = zeilenOben(s);
    const Listenmass m = listenmass(b, s);
    if (!s.spalten.isEmpty()) {
        const QRectF r(kRand, oben - spaltenkopfhoehe(s), m.breite, spaltenkopfhoehe(s));
        begrenzt(p, QRectF(r.left(), r.top(), r.width() * (von ? 1.0 : weichAus((t - 120.0) / 300.0)), r.height()), [&] {
            p.fillRect(r, g.balkenVon);
            zahlen(p, QRectF(kRand + m.breite - m.rechtsB, r.top(), m.rechtsB, r.height()), s.spalten, s, g, true);
        });
    }
    const double seitZeilen = t - (von ? 0.0 : 200.0);
    const double unten = listenzeilen(p, oben, m, s, g, seitZeilen, von);
    if (s.legende.isEmpty())
        return;
    // Was die Spaltenköpfe heißen, schmal unter der letzten Zeile.
    const QRectF r(kRand, unten - kListenfuge, m.breite, kLegendeH);
    const double auf = von ? 1.0 : weichAus((seitZeilen - static_cast<double>(s.zeilen.size()) * kZeileTakt) / kZeileAuf);
    begrenzt(p, QRectF(r.left(), r.top(), m.breite * auf, r.height()), [&] {
        p.fillRect(r, g.balkenVon);
        text(p, r.adjusted(28.0, 0, -28.0, 0), s.legende, passend(schrift(28, false), s.legende, m.breite - 56.0, 22), mische(g.text, g.balkenBis, 0.18));
    });
}

// Umriss um Schrift, die ohne Fläche auf dem Kamerabild steht: Auf hellem Parkett wäre Weiß sonst nicht zu lesen.
constexpr double kUmriss = 5.0;
void umriss(QPainter &p, const QRectF &r, const QString &t, const QFont &f, const QColor &schriftfarbe, const Videogestaltung &g)
{
    const QColor farbe = schriftfarbe.lightnessF() < 0.5 ? QColor(255, 255, 255) : mische(g.balkenVon, QColor(0, 0, 0), 0.6);
    const QFontMetricsF fm(f);
    const QString kurz = fm.elidedText(t, Qt::ElideRight, r.width() + 1.0); // wie text()
    const double k = p.deviceTransform().m11(), rand = kUmriss + 4.0, breite = fm.horizontalAdvance(kurz);
    const QImage bild = ausSpeicher(QStringLiteral("u|%1|%2|%3|%4|%5|%6").arg(k).arg(f.pixelSize()).arg(static_cast<int>(f.weight())).arg(farbe.rgba())
                                        .arg(f.families().value(0) + QString::number(f.letterSpacing()), kurz), [&] {
        QImage b(static_cast<int>(std::ceil((breite + 2 * rand) * k)), static_cast<int>(std::ceil((fm.height() + 2 * rand) * k)), QImage::Format_ARGB32_Premultiplied);
        b.fill(Qt::transparent);
        QPainter q(&b);
        q.setRenderHint(QPainter::Antialiasing);
        q.scale(k, k);
        QPainterPath pfad;
        pfad.addText(QPointF(rand, rand + fm.ascent()), f, kurz);
        q.strokePath(pfad, QPen(farbe, 2 * kUmriss, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        return b;
    });
    setzeBild(p, QPointF(r.center().x() - breite / 2 - rand, r.top() + (r.height() - fm.height()) / 2 - rand), bild);
}

// Startnummern unter dem Kopf der Vorlage: Schrift der Überschriften …
QFont halbfett(double pixel)
{
    QFont f = schrift(pixel, false);
    if (stilschrift.isEmpty())
        f.setFamilies(schriftfamilien(QStringLiteral("Barlow Semi Condensed")));
    f.setWeight(QFont::DemiBold);
    return f;
}

// … und der Nummern: Ziffern etwas enger als in der Schrift vorgesehen, sonst liefen lange Reihen breiter als dort.
QFont nummernziffern(double pixel)
{
    QFont f = halbfett(pixel);
    f.setLetterSpacing(QFont::AbsoluteSpacing, -2.4);
    return f;
}

// Zwei Leerzeichen zwischen zwei Nummern, ohne die Enge der Ziffern.
double nummernluecke(const QFontMetricsF &fm)
{
    return fm.horizontalAdvance(QStringLiteral("  ")) + 7.2;
}

constexpr double kNummernrand = 170.0; // so weit bleibt die Schrift vom Rand

// Eine Zeile mittig auf der Grundlinie `basis`.
void nummernzeile(QPainter &p, double b, const QString &x, double basis, double pixel, double auf, const Videogestaltung &g)
{
    const double breite = b - 2 * kNummernrand;
    const QFont f = passend(halbfett(pixel), x, breite, 30);
    const QFontMetricsF fm(f);
    const QRectF r(kNummernrand, basis - fm.ascent(), breite, fm.height());
    begrenzt(p, QRectF(r.left() - kUmriss, r.top() - kUmriss, r.width() + 2 * kUmriss, (r.height() + 2 * kUmriss) * auf), [&] {
        umriss(p, r, x, f, g.text, g);
        text(p, r, x, f, g.text, Qt::AlignCenter);
    });
}

// Nummern in Reihen, höchstens `hoehe` hoch.
struct Nummernblock {
    double pixel = 0, takt = 0, hoehe = 0; // Schriftgröße, Abstand der Reihen
    double basis = 0;                      // Grundlinie der ersten Reihe …
    double mitte = 0;                      // … oder > 0: Mitte des Blocks
};

// Wie viele Nummern je Reihe und wie stark verkleinert: erst mehr je Reihe, dann kleinere Schrift.
std::pair<int, double> nummernraster(const QStringList &nr, const Nummernblock &a, double breite)
{
    const int n = static_cast<int>(nr.size());
    const QFontMetricsF fm(nummernziffern(a.pixel));
    double breiteste = 0.0;
    for (const QString &x : nr)
        breiteste = std::max(breiteste, fm.horizontalAdvance(x));
    for (int jeReihe = 6;; ++jeReihe) {
        const double voll = std::min(jeReihe, n) * breiteste + (std::min(jeReihe, n) - 1) * nummernluecke(fm);
        const int reihen = (n + jeReihe - 1) / jeReihe;
        const double passtHoch = a.hoehe / (reihen * a.takt), passtBreit = breite / voll;
        if (passtHoch >= 1.0 || passtBreit <= passtHoch || jeReihe >= n)
            return {jeReihe, std::min({1.0, passtHoch, passtBreit})};
    }
}

void nummernblock(QPainter &p, double b, const QStringList &nr, const Nummernblock &a, const Videogestaltung &g, const std::function<double(int)> &auftritt)
{
    const int n = static_cast<int>(nr.size());
    const auto [jeReihe, k] = nummernraster(nr, a, b - 2 * kNummernrand);
    const QFont f = nummernziffern(std::floor(a.pixel * k));
    const QFontMetricsF fm(f);
    const double luecke = nummernluecke(fm);
    const int reihen = (n + jeReihe - 1) / jeReihe;
    const double basis = a.mitte > 0.0 ? a.mitte + fm.capHeight() / 2.0 - (reihen - 1) * a.takt * k / 2.0 : a.basis;
    for (int i = 0; i < n;) {
        const int ende = std::min(n, i + jeReihe);
        double gesamt = -luecke;
        for (int j = i; j < ende; ++j)
            gesamt += fm.horizontalAdvance(nr.at(j)) + luecke;
        double x = (b - gesamt) / 2.0;
        const double y = basis + (i / jeReihe) * a.takt * k;
        for (; i < ende; ++i) {
            const QRectF r(x, y - fm.ascent(), fm.horizontalAdvance(nr.at(i)), fm.height());
            begrenzt(p, QRectF(r.left() - 4.0 - kUmriss, r.top() - kUmriss, r.width() + 8.0 + 2 * kUmriss, (r.height() + 2 * kUmriss) * auftritt(i)), [&] {
                umriss(p, r, nr.at(i), f, g.text, g);
                text(p, r, nr.at(i), f, g.text, Qt::AlignCenter);
            });
            x += r.width() + luecke;
        }
    }
}

// Startnummern unter dem Kopf der Vorlage (Sätze der Verbände): nur Schrift mit dunklem Umriss, wie in TopTurnier Video.
// Oben Tanz und Gruppe, in der Mitte die Nummern zu sechst je Reihe, unten kleiner die nächste Gruppe.
void nummernSchrift(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t)
{
    const int n = static_cast<int>(s.nummern.size());
    if (n == 0)
        return;
    nummernzeile(p, b, s.titel, 365.0, 80.0, weichAus((t - 200.0) / kKachelAuf), g);
    const double takt = std::min(kZeileTakt, kKachelnGesamt / std::max(1, n - 1));
    const bool folgt = !s.danach.isEmpty();
    const double oben = 400.0, unten = folgt ? 790.0 : 1010.0; // zwischen Überschrift und nächster Gruppe
    const double mitte = n <= 18 || folgt ? 594.0 : (oben + unten) / 2.0;
    nummernblock(p, b, s.nummern, {94.0, 120.0, unten - oben, 0.0, mitte}, g, [&](int i) { return weichAus((t - 200.0 - i * takt) / kKachelAuf); });
    if (!folgt)
        return;
    const double auf = weichAus((t - 200.0 - kKachelnGesamt) / kKachelAuf);
    nummernzeile(p, b, s.danachTitel, 864.0, 55.0, auf, g);
    nummernblock(p, b, s.danach, {58.0, 65.0, 130.0, 929.0, 0.0}, g, [&](int) { return auf; });
}

void nummern(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t)
{
    if (s.kopfImLayout) {
        nummernSchrift(p, b, s, g, t);
        return;
    }
    const double oben = kopf(p, b, s, g, t) + 40.0;
    double unten = kHoehe - kRandUnten;
    const int n = static_cast<int>(s.nummern.size());
    if (n == 0)
        return;
    if (!s.danach.isEmpty()) { // wer als Nächstes tanzt: Balken am unteren Rand, kleiner als die Kacheln
        const int m = static_cast<int>(s.danach.size()), reihen = (m + 11) / 12, jeReihe = (m + reihen - 1) / reihen;
        const double hoehe = 80.0 + reihen * 56.0;
        const QRectF r(kRand, unten - hoehe, b - 2 * kRand, hoehe);
        const double feld = std::min(140.0, std::floor((r.width() - 72.0) / jeReihe));
        QFont f = ziffern(schrift(46, true));
        for (const QString &nr : s.danach)
            f = passend(f, nr, feld - 16.0, 20);
        begrenzt(p, QRectF(r.left(), r.top(), r.width() * weichAus((t - 200.0 - kKachelnGesamt) / kKachelAuf), r.height()), [&] {
            p.fillRect(r, mische(g.balkenVon, QColor(0, 0, 0), 0.35));
            p.fillRect(QRectF(r.left(), r.top(), r.width(), 4.0), g.akzent);
            const QRectF k(r.left() + 36.0, r.top() + 14.0, r.width() - 72.0, 48.0);
            text(p, k, s.danachTitel, passend(schrift(36, false), s.danachTitel, k.width(), 26), mische(g.text, g.balkenBis, 0.18), Qt::AlignCenter);
            for (int i = 0; i < m; ++i) {
                const int reihe = i / jeReihe, inReihe = std::min(jeReihe, m - reihe * jeReihe);
                const double x = std::round(r.center().x() - inReihe * feld / 2.0) + (i % jeReihe) * feld;
                text(p, QRectF(x, r.top() + 66.0 + reihe * 56.0, feld, 56.0), s.danach.at(i), f, g.text, Qt::AlignCenter);
            }
        });
        unten = r.top() - 28.0;
    }
    const int spalten = n <= 6 ? n : n <= 12 ? 6 : n <= 24 ? 8 : 12;
    const int zeilen = (n + spalten - 1) / spalten;
    const double luecke = 28.0;
    const double verfuegbarB = b - 2 * kRand;
    const double verfuegbarH = unten - oben;
    // Ganze Rasterpunkte, damit die Kanten sich nicht mit der Key-Farbe mischen.
    const double kachelB = std::floor(std::min(240.0, (verfuegbarB - (spalten - 1) * luecke) / spalten));
    const double kachelH = std::floor(std::min(160.0, (verfuegbarH - (zeilen - 1) * luecke) / zeilen));
    const double gesamtB = spalten * kachelB + (spalten - 1) * luecke;
    const double gesamtH = zeilen * kachelH + (zeilen - 1) * luecke;
    const double x0 = std::round((b - gesamtB) / 2.0);
    const double y0 = std::round(oben + std::max(0.0, (verfuegbarH - gesamtH) / 3.0)); // etwas oberhalb der Mitte
    // Eine Schriftgröße für alle Kacheln, nach der breitesten Nummer.
    QFont f = ziffern(schrift(kachelH * 0.6, true));
    for (const QString &nr : s.nummern)
        f = passend(f, nr, kachelB - 20.0, 20);
    for (int i = 0; i < n; ++i) {
        const int zeile = i / spalten;
        const int spalte = i % spalten;
        // letzte, unvollständige Zeile mittig
        const int inZeile = zeile == zeilen - 1 ? n - zeile * spalten : spalten;
        const double versatz = std::round((spalten - inZeile) * (kachelB + luecke) / 2.0);
        const QRectF r(x0 + versatz + spalte * (kachelB + luecke), y0 + zeile * (kachelH + luecke), kachelB, kachelH);
        const double takt = std::min(kZeileTakt, kKachelnGesamt / std::max(1, n - 1));
        const double auf = weichAus((t - 200.0 - i * takt) / kKachelAuf);
        begrenzt(p, QRectF(r.left(), r.top(), r.width(), r.height() * auf), [&] {
            balken(p, r, g);
            p.fillRect(QRectF(r.left(), r.top(), r.width(), 8.0), g.akzent);
            text(p, r.adjusted(0, 8.0, 0, 0), s.nummern.at(i), f, g.text, Qt::AlignCenter);
        });
    }
}

double tafelhoehe(const Videoszene &s, const Videogestaltung &g)
{
    return ((g.logoPfad.isEmpty() && g.logoBild.isEmpty()) || (s.untertitel.isEmpty() && s.hervorgehoben.isEmpty()) ? 0.0 : 160.0) + (s.untertitel.isEmpty() ? 300.0 : 400.0) + (s.hervorgehoben.isEmpty() ? 0.0 : 110.0);
}

void tafel(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t)
{
    const double h = tafelhoehe(s, g);
    // Mindestens 1200, für lange Titel bis zum Sicherheitsrand.
    const double breite = std::ceil(std::min(b - 2 * kRand, std::max(1200.0, QFontMetricsF(schrift(110, true)).horizontalAdvance(s.titel) + 96.0)));
    const QRectF r(std::round((b - breite) / 2.0), std::round((kHoehe - h) / 2.0), breite, h);
    const double logoB = logobreite(g, 150.0);
    const double auf = weichAus(t / 400.0); // klappt aus der Mitte auf
    p.setClipRect(QRectF(r.left(), r.center().y() - h * auf / 2, breite, h * auf), Qt::IntersectClip);
    balken(p, r, g);
    p.fillRect(QRectF(r.left(), r.top(), r.width(), 12.0), g.akzent);
    const QRectF innen = r.adjusted(48.0, 12.0, -48.0, 0);
    if (s.untertitel.isEmpty() && s.hervorgehoben.isEmpty()) {
        text(p, innen, s.titel, schrift(150, true), g.text, Qt::AlignCenter);
        return;
    }
    double y = r.top() + 50.0;
    if (logoB > 0) {
        logoplatte(p, QRectF(std::round(r.center().x() - logoB / 2), r.top() + 40.0, logoB, 150.0), g);
        y += 160.0;
    }
    text(p, QRectF(innen.left(), y, innen.width(), 190.0), s.titel, passend(schrift(150, true), s.titel, innen.width(), 64),
         g.text, Qt::AlignCenter);
    y += 212.0;
    if (!s.hervorgehoben.isEmpty()) {
        text(p, QRectF(innen.left(), y - 14.0, innen.width(), 110.0), s.hervorgehoben,
             passend(schrift(80, true), s.hervorgehoben, innen.width(), 48), g.akzent, Qt::AlignCenter);
        y += 110.0;
    }
    text(p, QRectF(innen.left(), y, innen.width(), 80.0), s.untertitel,
         passend(schrift(50, false), s.untertitel, innen.width(), 32),
         mische(g.text, g.balkenBis, 0.18), Qt::AlignCenter);
}

constexpr double kPodestTakt = 450.0; // Dritter, Zweiter, Sieger nacheinander
constexpr double kPodestAuf = 500.0;
constexpr QSizeF kPodestFlagge(240.0, 150.0);

constexpr double kPodestkarteH = 264.0; // ohne Flagge

// Name auf der Karte: Partner untereinander, ein Teamname in einer oder zwei Zeilen.
QStringList kartenname(const Videozeile &z, double breite)
{
    if (z.mitte.contains(QStringLiteral(" / ")))
        return podestnamen(z, breite);
    if (const Namensfassung n = waehleName(z.mitte, z.mitteKurz, schrift(38, true), breite, 38); n.passt)
        return {n.text};
    return zweiZeilen(z.mitte, z.mitteKurz);
}

// Karte über der Stufe: Flagge, Name und Verein.
void podestkarte(QPainter &p, const QRectF &karte, const Videozeile &z, const Videogestaltung &g)
{
    const QRectF innen = karte.adjusted(28.0, 22.0, -28.0, -12.0);
    const QStringList teile = kartenname(z, innen.width());
    double y = innen.top();
    flagge(p, QRectF(QPointF(innen.center().x() - kPodestFlagge.width() / 2, y), kPodestFlagge), z.flagge);
    y += z.flagge.isEmpty() ? (karte.height() - kPodestkarteH) / 2 + 30.0 : kPodestFlagge.height() + 6.0;
    QFont nf = schrift(z.rang == 1 ? 50 : 46, true);
    for (const QString &x : teile)
        nf = passend(nf, x, innen.width(), 26);
    for (const QString &x : teile) {
        text(p, QRectF(innen.left(), y, innen.width(), 56.0), x, nf, g.text, Qt::AlignCenter);
        y += 56.0;
    }
    text(p, QRectF(innen.left(), y + 2.0, innen.width(), 40.0), z.rechts, passend(schrift(30, false), z.rechts, innen.width(), 26),
         mische(g.text, g.balkenBis, 0.18), Qt::AlignCenter);
}

// Eine Säule aus Karte und Stufe in `ganz`; `fuge`: links trennt ein Streifen sie von der nächsten, damit gleich hohe sich trennen.
// `glanzX`: Lage des Lichtstreifs über der Stufe des Siegers.
void podestsaeule(QPainter &p, const QRectF &ganz, double karteH, const Videozeile &z, bool fuge, double glanzX, const Videogestaltung &g)
{
    const double breite = ganz.width(), stufeH = ganz.height() - karteH;
    const QRectF karte(ganz.left(), ganz.top(), breite, karteH);
    const QRectF stufe(ganz.left(), karte.bottom(), breite, stufeH);
    const Feldfarbe f = feldfarbe(z.rang, g);
    balken(p, karte, g);
    p.fillRect(QRectF(karte.left(), karte.top(), breite, 10.0), f.flaeche);
    p.fillRect(stufe, f.flaeche);
    if (fuge)
        p.fillRect(QRectF(ganz.left(), ganz.top(), 4.0, ganz.height()), mische(g.balkenVon, QColor(0, 0, 0), 0.6));
    podestkarte(p, karte, z, g);
    text(p, stufe, z.links, passend(schrift(std::min(200.0, stufeH * 0.72), true), z.links, breite - 60.0, 40), f.schrift, Qt::AlignCenter);
    if (z.rang == 1)
        glanz(p, stufe, glanzX);
}

// Plätze von links nach rechts: 2, 1, 3; bei vier 3, 1, 2, 4.
QList<int> podestfolge(int n)
{
    switch (n) {
    case 1: return {0};
    case 2: return {1, 0};
    case 3: return {1, 0, 2};
    default: return {2, 0, 1, 3};
    }
}

// Die ersten drei nebeneinander, der Sieger in der Mitte und am höchsten.
void podest(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t)
{
    if (!s.titel.isEmpty()) // leer: Die Vorlage zeigt ihn selbst (bausteinszene)
        kopf(p, b, s, g, t);
    const int n = static_cast<int>(s.zeilen.size());
    if (n == 0)
        return;
    const QList<int> folge = podestfolge(n);
    const double breite = std::floor(std::min(560.0, (b - 2 * kRand) / n));
    const double x0 = std::round((b - n * breite) / 2);
    const double unten = kHoehe - kRandUnten;
    // Die Flagge ist das, was man aus der Ferne erkennt; ohne Flaggen bleibt die Karte niedrig.
    const bool mitFlaggen = std::any_of(s.zeilen.begin(), s.zeilen.end(), [](const Videozeile &z) { return !z.flagge.isEmpty(); });
    const double karteH = mitFlaggen ? kPodestkarteH + kPodestFlagge.height() - 60.0 : kPodestkarteH;
    const double glanzX = (t - 250.0 - (n - 1) * kPodestTakt - kPodestAuf) / kGlanzDauer;
    for (int spalte = 0; spalte < n; ++spalte) {
        const int i = folge.at(spalte);
        const Videozeile &z = s.zeilen.at(i);
        const double stufeH = z.rang == 1 ? 340.0 : z.rang == 2 ? 240.0 : 170.0;
        const QRectF ganz(x0 + spalte * breite, unten - stufeH - karteH, breite, stufeH + karteH);
        const double auf = weichAus((t - 250.0 - (n - 1 - i) * kPodestTakt) / kPodestAuf);
        // Steigt von unten auf: Fläche und Inhalt fahren gemeinsam hoch.
        begrenzt(p, ganz, [&] {
            if (auf <= 0)
                return;
            p.translate(0, std::round((1.0 - auf) * ganz.height()));
            podestsaeule(p, ganz, karteH, z, spalte > 0, glanzX, g);
        });
    }
}

// Punkte in der Kiss-and-Cry-Zone: Name, darunter die Felder. `von` = dieselbe
// Tafel einen Schritt früher; dann bewegt sich nur das neue Feld.
constexpr double kPunkteAuf = 400.0;
constexpr double kPunkteNamenH = 116.0;
constexpr double kPunkteFeldH = 192.0;

// Höchstens zwei Zeilen, umbrochen, wo die breitere am schmalsten wird.
QStringList kategoriezeilen(const QString &t)
{
    const QStringList w = t.split(QLatin1Char(' '));
    QStringList beste{t};
    const auto laenge = [](const QStringList &l) {
        qsizetype m = 0;
        for (const QString &x : l)
            m = std::max(m, x.size());
        return m;
    };
    for (qsizetype k = 1; k < w.size(); ++k)
        if (const QStringList l{w.first(k).join(QLatin1Char(' ')), w.sliced(k).join(QLatin1Char(' '))}; laenge(l) < laenge(beste))
            beste = l;
    return beste;
}

// Startnummer, Flagge, Name, Verein und Logo über den Feldern.
void punktename(QPainter &p, const QRectF &r, const Videoszene &s, const Videogestaltung &g)
{
    const double oben = r.top();
    balken(p, r, g);
    const QRectF nr(kRand, oben, 140.0, kPunkteNamenH);
    fuelleFeld(p, nr, 0, g);
    text(p, nr.adjusted(0, 0, -8.0, 0), s.kennung, passend(ziffern(schrift(62, true)), s.kennung, 116.0, 30), g.text, Qt::AlignCenter);
    const double logoB = logobreite(g, kPunkteNamenH);
    logoplatte(p, QRectF(r.right() - logoB, oben, logoB, kPunkteNamenH), g);
    double x = nr.right() + 28.0;
    if (!s.flagge.isEmpty()) {
        flagge(p, QRectF(x, oben + 24.0, 104.0, kPunkteNamenH - 48.0), s.flagge);
        x += 132.0;
    }
    const double rest = r.right() - logoB - 28.0 - x;
    const double vereinB = std::min(rest * 0.4, QFontMetricsF(schrift(32, false)).horizontalAdvance(s.untertitel) + 4.0);
    name(p, QRectF(x, oben, rest - vereinB - 28.0, kPunkteNamenH), s.titel, s.titelKurz, schrift(56, true), 36, g.text);
    text(p, QRectF(x + rest - vereinB, oben, vereinB, kPunkteNamenH), s.untertitel,
         passend(schrift(32, false), s.untertitel, vereinB, 24), mische(g.text, g.balkenBis, 0.18), Qt::AlignRight | Qt::AlignVCenter);
}

// Der aufgedeckte Wert einer Kategorie in `r`, mit Zusatz („2. Platz“) in zwei Zeilen.
void punktewert(QPainter &p, const QRectF &r, const Videozeile &z, const QFont &werte, const Videogestaltung &g)
{
    if (z.rechts.isEmpty())
        return;
    QColor farbe = z.links.isEmpty() && !z.rechts.startsWith(QStringLiteral("−")) ? g.akzent : g.text;
    if (z.rang > 0) { // Platz in seiner Medaillenfarbe
        fuelleFeld(p, r, z.rang, g);
        farbe = feldfarbe(z.rang, g).schrift;
    }
    if (z.rechtsUnten.isEmpty()) {
        text(p, r, z.rechts, werte, farbe, Qt::AlignCenter);
        return;
    }
    text(p, QRectF(r.left(), r.top(), r.width(), 66.0), z.rechts, passend(ziffern(schrift(std::min(werte.pixelSize(), 54), true)), z.rechts, r.width() - 24.0, 30), farbe,
         Qt::AlignCenter);
    text(p, QRectF(r.left(), r.top() + 64.0, r.width(), 36.0), z.rechtsUnten, schrift(30, false), farbe, Qt::AlignCenter);
}

// Ein Feld: oben die Kategorie, darunter ihr Wert; `aufgedeckt`: so weit ist der Wert zu sehen.
void punktefeld(QPainter &p, const QRectF &r, const Videozeile &z, const QFont &namen, const QFont &werte, double aufgedeckt, const Videogestaltung &g)
{
    const bool ergebnis = z.links.isEmpty();
    p.fillRect(r, ergebnis ? mische(g.balkenVon, g.balkenBis, 0.35) : mische(g.balkenVon, QColor(0, 0, 0), 0.25));
    const QRectF kopfR(r.left() + 6.0, r.top() + 8.0, r.width() - 12.0, 72.0);
    const QStringList zeilen = kategoriezeilen(z.mitte);
    const double zh = 32.0;
    double y = kopfR.center().y() - zh * static_cast<double>(zeilen.size()) / 2;
    for (const QString &x : zeilen) {
        text(p, QRectF(kopfR.left(), y, kopfR.width(), zh), x, namen, ergebnis ? g.text : mische(g.text, g.balkenBis, 0.18), Qt::AlignCenter);
        y += zh;
    }
    const QRectF wertR(r.left(), r.top() + 84.0, r.width(), r.height() - 84.0);
    begrenzt(p, QRectF(wertR.left(), wertR.top(), wertR.width(), wertR.height() * aufgedeckt), [&] { punktewert(p, wertR, z, werte, g); });
}

void punkte(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t, const Videoszene *von = nullptr)
{
    const double breite = b - 2 * kRand;
    const double oben = kHoehe - kRandUnten - kPunkteNamenH - kPunkteFeldH;
    const double auftritt = von ? 1.0 : weichAus(t / 500.0);
    begrenzt(p, QRectF(kRand, oben - 48.0, breite * auftritt, 48.0), [&] {
        const QFont f = passend(schrift(28, true), s.oberzeile, breite - 56.0, 20);
        const double ob = std::ceil(std::min(breite, QFontMetricsF(f).horizontalAdvance(s.oberzeile) + 56.0));
        p.fillRect(QRectF(kRand, oben - 48.0, ob, 48.0), mische(g.balkenVon, QColor(0, 0, 0), 0.35));
        text(p, QRectF(kRand + 28.0, oben - 48.0, ob - 56.0, 48.0), s.oberzeile, f, g.akzent);
    });
    begrenzt(p, QRectF(kRand, oben, breite * auftritt, kPunkteNamenH), [&] { punktename(p, QRectF(kRand, oben, breite, kPunkteNamenH), s, g); });
    const double fy = oben + kPunkteNamenH;
    const auto n = static_cast<double>(s.zeilen.size());
    // Eine Schriftgröße für alle Kategorien und eine für alle Werte.
    const double schmal = std::floor(breite / std::max(1.0, n));
    QFont namen = schrift(26, false), werte = ziffern(schrift(64, true));
    for (const Videozeile &z : s.zeilen) {
        for (const QString &x : kategoriezeilen(z.mitte))
            namen = passend(namen, x, schmal - 16.0, 20);
        werte = passend(werte, z.rechts, schmal - 24.0, 34);
    }
    for (qsizetype i = 0; i < s.zeilen.size(); ++i) {
        const double x0 = std::round(kRand + breite * static_cast<double>(i) / n);
        const double x1 = std::round(kRand + breite * static_cast<double>(i + 1) / n);
        const QRectF r(x0, fy, x1 - x0, kPunkteFeldH);
        const double auf = von ? 1.0 : weichAus((t - 250.0 - static_cast<double>(i) * 50.0) / 300.0);
        const bool neu = von && i < von->zeilen.size() && von->zeilen.at(i).rechts.isEmpty();
        begrenzt(p, QRectF(r.left(), r.top(), r.width(), r.height() * auf), [&] {
            punktefeld(p, r, s.zeilen.at(i), namen, werte, neu ? weichAus(t / kPunkteAuf) : 1.0, g);
            if (i > 0) // Fuge
                p.fillRect(QRectF(r.left(), r.top(), 4.0, r.height()), mische(g.balkenVon, QColor(0, 0, 0), 0.6));
            p.fillRect(QRectF(r.left(), r.top(), r.width(), 4.0), g.akzent);
        });
    }
}

// Uhr oben rechts (kollidiert nie mit der Bauchbinde im unteren Drittel).
void uhr(QPainter &p, double b, const QString &zeit, const Videogestaltung &g, bool gross, double t = kSteht)
{
    const double breite = gross ? 300.0 : 210.0;
    const double h = gross ? 120.0 : 80.0;
    const QRectF r(b - kRand - breite, kRandOben, breite, h);
    p.save();
    p.setClipRect(QRectF(r.left(), r.top(), breite, h * weichAus(t / 300.0)), Qt::IntersectClip);
    balken(p, r, g);
    p.fillRect(QRectF(r.left(), r.bottom() - 6.0, r.width(), 6.0), g.akzent);
    text(p, r.adjusted(0, 0, 0, -6.0), zeit, ziffern(schrift(gross ? 76 : 50, true)), g.text, Qt::AlignCenter);
    p.restore();
}

// Stehende Tafel oben links: Tanz groß, darunter Runde und Fortschritt. `auf` = Teil,
// der schon offen ist; mit `von` bleibt die Fläche und nur der Text wechselt (Anteil `w`).
void ecke(QPainter &p, const Videoszene &s, const Videogestaltung &g, double auf, const Videoszene *von = nullptr, double w = 1.0)
{
    const QFont gross = schrift(38, true), klein = schrift(26, false);
    const auto breite = [&](const Videoszene &x) {
        return std::ceil(std::clamp(56.0 + std::max(QFontMetricsF(gross).horizontalAdvance(x.ecke1),
                                                    QFontMetricsF(klein).horizontalAdvance(x.ecke2)), 260.0, 700.0));
    };
    const QRectF r(kRand, kRandOben, von ? std::round(zwischen(breite(*von), breite(s), w)) : breite(s), 100.0);
    const auto texte = [&](const Videoszene &x) {
        const double tb = breite(x) - 48.0;
        text(p, QRectF(r.left() + 28.0, r.top() + 8.0, tb, 48.0), x.ecke1, passend(gross, x.ecke1, tb, 26), g.text);
        text(p, QRectF(r.left() + 28.0, r.top() + 56.0, tb, 34.0), x.ecke2, passend(klein, x.ecke2, tb, 20), mische(g.text, g.balkenBis, 0.18));
    };
    begrenzt(p, QRectF(r.left(), r.top(), r.width() * auf, r.height()), [&] {
        balken(p, r, g);
        p.fillRect(QRectF(r.left(), r.top(), 8.0, r.height()), g.akzent);
        begrenzt(p, r.adjusted(8.0, 0, 0, 0), [&] {
            if (von) {
                p.save();
                p.translate(0, -w * r.height());
                texte(*von);
                p.restore();
                p.translate(0, (1.0 - w) * r.height());
            }
            texte(s);
        });
    });
}

QString dateiName(int nr, Videobild b, const QString &zusatz = QString())
{
    QString n = videobildName(b).toLower();
    n.replace(QStringLiteral("ä"), QStringLiteral("ae"))
        .replace(QStringLiteral("ö"), QStringLiteral("oe"))
        .replace(QStringLiteral("ü"), QStringLiteral("ue"))
        .replace(QStringLiteral("ß"), QStringLiteral("ss"))
        .replace(QLatin1Char(' '), QLatin1Char('-'));
    if (!zusatz.isEmpty())
        n += QLatin1Char('-') + zusatz;
    return QStringLiteral("%1-%2.png").arg(nr, 2, 10, QLatin1Char('0')).arg(n);
}

// Die mitgelieferte Zeichnung einer Form im Raster; `t` siehe kSteht, `von` nur bei gleicher Form.
void baustein(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t, const Videoszene *von = nullptr)
{
    p.save();
    switch (s.form) {
    case Videoform::Leer: break;
    case Videoform::Bauchbinde: bauchbinde(p, b, s, g, t, von); break;
    case Videoform::Liste: liste(p, b, s, g, t, von); break;
    case Videoform::Nummern: nummern(p, b, s, g, t); break;
    case Videoform::Tafel: tafel(p, b, s, g, t); break;
    case Videoform::Uhr: uhr(p, b, s.titel, g, true, t); break;
    case Videoform::Podest: podest(p, b, s, g, t); break;
    case Videoform::Punkte: punkte(p, b, s, g, t, von); break;
    }
    p.restore();
}

// --- Eigene Layouts (videovorlage.h) ------------------------------------------

constexpr double kBreite = kHoehe * 16 / 9; // eigene Layouts rechnen immer in 1920 × 1080

QColor stilfarbe(const Vorlagenfarbe &f, const Videogestaltung &g, int rang)
{
    if (f.stil == QLatin1String("balkenVon")) return g.balkenVon;
    if (f.stil == QLatin1String("balkenBis")) return g.balkenBis;
    if (f.stil == QLatin1String("akzent")) return g.akzent;
    if (f.stil == QLatin1String("text")) return g.text;
    if (f.stil == QLatin1String("dunkel")) return mische(g.balkenVon, QColor(0, 0, 0), 0.35);
    if (f.stil == QLatin1String("zeileHell")) return mische(g.balkenVon, g.balkenBis, 0.35);
    if (f.stil == QLatin1String("hervor")) return mische(g.balkenBis, QColor(255, 255, 255), 0.12);
    if (f.stil == QLatin1String("blass")) return mische(g.text, g.balkenBis, 0.18);
    if (f.stil == QLatin1String("logoplatte")) return g.logoplatte;
    if (f.stil == QLatin1String("platz")) return feldfarbe(rang, g).flaeche;
    if (f.stil == QLatin1String("platztext")) return feldfarbe(rang, g).schrift;
    return f.farbe;
}

QPointF zeilenversatz(const Vorlagenlayout &l, int i)
{
    if (l.umbruchNach <= 0)
        return QPointF(l.zeileDx * i, l.zeileDy * i);
    return QPointF(l.zeileDx * (i % l.umbruchNach) + l.umbruchDx * (i / l.umbruchNach),
                   l.zeileDy * (i % l.umbruchNach) + l.umbruchDy * (i / l.umbruchNach));
}

// Steht in dem Text nur dieser eine Platzhalter?
bool nurPlatzhalter(const QString &text, const char *name)
{
    return text.trimmed() == QLatin1Char('{') + QLatin1String(name) + QLatin1Char('}');
}

// Der Teil des Felds, den `n` Spalten belegen: das ganze, oder mit `spaltenbreite` so viel wie nötig, nach der Ausrichtung.
// Die Summe am Ende zählt wie im Baustein breiter als eine Spalte.
constexpr double kSummenanteil = 1.4;
double spalteneinheiten(const Videoszene &s, qsizetype n)
{
    return static_cast<double>(n) + (s.summenspalte && n > 1 ? kSummenanteil - 1.0 : 0.0);
}

QRectF spaltenfeld(const QRectF &r, const Vorlagenelement &e, double einheiten)
{
    if (einheiten <= 0 || e.spaltenbreite <= 0 || e.spaltenbreite * einheiten >= r.width())
        return r;
    const double b = e.spaltenbreite * einheiten, frei = r.width() - b;
    return QRectF(r.left() + (e.ausrichtung == 2 ? frei : e.ausrichtung == 1 ? frei / 2 : 0.0), r.top(), b, r.height());
}

QFont elementschrift(const Vorlagenelement &e)
{
    QFont f = schrift(e.groesse, e.fett);
    if (!e.schrift.isEmpty())
        f.setFamilies(schriftfamilien(e.schrift));
    f.setItalic(e.kursiv);
    return f;
}

// Gleich breite Spalten in einem Feld; die Summe steht am Ende und ist breiter.
struct Spaltenraster {
    double links = 0, breite = 0;
    qsizetype anzahl = 0;
    bool mitSumme = false;
    bool istSumme(qsizetype i) const { return mitSumme && anzahl > 1 && i == anzahl - 1; }
    QRectF feld(qsizetype i, double oben, double hoehe) const
    {
        return QRectF(links + static_cast<double>(i) * breite, oben, istSumme(i) ? breite * kSummenanteil : breite, hoehe);
    }
};

// Lange Köpfe („Langsamer Walzer“) stehen in zwei Zeilen, damit die Schrift lesbar bleibt.
QStringList elementkopfZeilen(const QString &t)
{
    const qsizetype strich = t.lastIndexOf(QLatin1Char('-')), leer = t.lastIndexOf(QLatin1Char(' '));
    if (t.size() > 10 && strich > 0)
        return {t.first(strich + 1), t.sliced(strich + 1)}; // „Cha-Cha-“ „Cha“
    return leer > 0 ? QStringList{t.first(leer), t.sliced(leer + 1)} : QStringList{t};
}

// Eine Größe für die ganze Tafel: Der breiteste Eintrag bestimmt sie.
// Die Summe misst sich an ihrer eigenen, breiteren Spalte.
QFont spaltenschrift(const Spaltenraster &a, const Videoszene &s, const Vorlagenelement &e, bool koepfe)
{
    const QFont f = koepfe ? elementschrift(e) : ziffern(elementschrift(e));
    QString lang, langSumme;
    const QFontMetricsF mass(f);
    const auto merke = [&](const QString &eintrag, qsizetype i) {
        const QString x = e.versalien ? eintrag.toUpper() : eintrag;
        if (QString &l = a.istSumme(i) ? langSumme : lang; mass.horizontalAdvance(x) > mass.horizontalAdvance(l))
            l = x;
    };
    if (koepfe) {
        for (qsizetype i = 0; i < s.spalten.size(); ++i)
            for (const QString &x : elementkopfZeilen(s.spalten.at(i)))
                merke(x, i);
    } else {
        for (const Videozeile &z : s.zeilen)
            for (qsizetype i = 0; i < z.werte.size(); ++i)
                merke(z.werte.at(i), i);
    }
    return passend(passend(f, lang, a.breite - 8.0, e.kleinste), langSumme, kSummenanteil * a.breite - 8.0, e.kleinste);
}

// {werte} und {spalten} allein in einem Text: Zahlen und Köpfe in gleich breiten Spalten über das
// Feld, sodass sie untereinander stehen, wenn beide Felder gleich breit sind und gleich weit links beginnen.
void spaltentext(QPainter &p, const QRectF &r, const Videoszene &s, const Vorlagenelement &e, const Videogestaltung &g, int zeile, bool koepfe)
{
    const bool inZeile = zeile >= 0 && zeile < s.zeilen.size();
    const QStringList werte = koepfe ? s.spalten : inZeile ? s.zeilen.at(zeile).werte : QStringList();
    const qsizetype n = std::max(s.spalten.size(), werte.size());
    if (n == 0)
        return;
    const QRectF belegt = spaltenfeld(r, e, spalteneinheiten(s, n));
    const Spaltenraster a{belegt.left(), belegt.width() / spalteneinheiten(s, n), n, s.summenspalte};
    const QFont f = spaltenschrift(a, s, e, koepfe);
    const QColor farbe = stilfarbe(e.textfarbe, g, inZeile ? s.zeilen.at(zeile).rang : s.rang);
    const auto gross = [&](const QString &x) { return e.versalien ? x.toUpper() : x; };
    for (qsizetype i = 0; i < werte.size() && i < n; ++i) {
        const QString &w = werte.at(i);
        if (const QStringList teile = elementkopfZeilen(w); koepfe && teile.size() == 2) {
            for (int k = 0; k < 2; ++k)
                text(p, a.feld(i, r.top() + k * r.height() / 2, r.height() / 2), gross(teile.at(k)), f, farbe, Qt::AlignCenter);
            continue;
        }
        const bool summe = s.summenspalte && i == n - 1;
        // Gewonnene Tänze in der Akzentfarbe, wie in der mitgelieferten Tabelle. Eine feste Schriftfarbe
        // gehört zu einer Grafik, auf der das Gold untergehen kann, und bleibt.
        const bool gewonnen = !e.textfarbe.stil.isEmpty() && !koepfe && !summe && istGewonnen(w);
        text(p, a.feld(i, r.top(), r.height()), gross(w), f, gewonnen ? g.akzent : farbe, Qt::AlignCenter);
    }
}

// Kürzere Fassungen des Texts mit den Namen, wie sie das Programm für diese Zeile kennt.
// Auch, wenn der Name nur ein Teil des Texts ist („{kennung} {titel}“).
QStringList elementfassungen(const Vorlagenelement &e, const Videoszene &s, int zeile)
{
    QStringList kurz;
    const auto fassungen = [&](const char *name, const QStringList &liste) {
        const QString klammer = QLatin1Char('{') + QLatin1String(name) + QLatin1Char('}');
        if (!kurz.isEmpty() || !e.text.contains(klammer))
            return;
        for (const QString &x : liste)
            kurz << fuellePlatzhalter(QString(e.text).replace(klammer, x), s, zeile);
    };
    fassungen("titel", s.titelKurz);
    fassungen("untertitel", s.untertitelKurz);
    if (e.text.contains(QLatin1String("{untertitelOhneLand}"))) {
        QStringList ohne;
        for (const QString &x : s.untertitelKurz)
            ohne << ohneLand(x, s);
        fassungen("untertitelOhneLand", ohne);
    }
    if (zeile >= 0 && zeile < s.zeilen.size())
        fassungen("mitte", s.zeilen.at(zeile).mitteKurz);
    if (e.versalien)
        for (QString &k : kurz)
            k = k.toUpper();
    return kurz;
}

// Steht in dem Text nur eine Zahl oder Uhrzeit? Dann bekommt er gleich breite Ziffern.
bool istZahlentext(const Vorlagenelement &e, const Videoszene &s)
{
    const QString roh = e.text.trimmed();
    return roh == QLatin1String("{kennung}") || roh == QLatin1String("{links}") || roh == QLatin1String("{uhrzeit}")
        || roh == QLatin1String("{nr}") || roh.startsWith(QLatin1String("{wert")) || s.form == Videoform::Uhr;
}

void elementtext(QPainter &p, const QRectF &r, const Videoszene &s, const Vorlagenelement &e, const Videogestaltung &g, int zeile)
{
    if (const bool koepfe = nurPlatzhalter(e.text, "spalten"); koepfe || nurPlatzhalter(e.text, "werte")) {
        spaltentext(p, r, s, e, g, zeile, koepfe);
        return;
    }
    QString t = fuellePlatzhalter(e.text, s, zeile);
    if (e.versalien)
        t = t.toUpper();
    if (t.isEmpty())
        return;
    const QFont f = istZahlentext(e, s) ? ziffern(elementschrift(e)) : elementschrift(e);
    const QStringList kurz = elementfassungen(e, s, zeile);
    const QColor farbe = stilfarbe(e.textfarbe, g, zeile >= 0 && zeile < s.zeilen.size() ? s.zeilen.at(zeile).rang : s.rang);
    const Qt::Alignment aus = (e.ausrichtung == 1 ? Qt::AlignHCenter : e.ausrichtung == 2 ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter;
    // Erst verkleinern, dann die kürzere Fassung, dann zwei Zeilen, zuletzt kürzen.
    QString letzte = t;
    for (const QString &x : QStringList{t} + kurz) {
        const QFont passt = passend(f, x, r.width(), e.kleinste);
        if (QFontMetricsF(passt).horizontalAdvance(x) <= r.width()) {
            text(p, r, x, passt, farbe, aus);
            return;
        }
        letzte = x;
    }
    if (e.zweizeilig)
        if (const QStringList zeilen = zweiZeilen(t, kurz); zeilen.size() == 2) {
            QFont klein = f;
            klein.setPixelSize(std::max(8, std::min(f.pixelSize(), static_cast<int>(r.height() / 2 * 0.8))));
            for (const QString &x : zeilen)
                klein = passend(klein, x, r.width(), std::min(e.kleinste, static_cast<double>(klein.pixelSize())));
            text(p, QRectF(r.left(), r.top(), r.width(), r.height() / 2), zeilen.at(0), klein, farbe, aus);
            text(p, QRectF(r.left(), r.center().y(), r.width(), r.height() / 2), zeilen.at(1), klein, farbe, aus);
            return;
        }
    text(p, r, letzte, passend(f, letzte, r.width(), e.kleinste), farbe, aus);
}

void elementbild(QPainter &p, const QRectF &r, const Vorlagenelement &e)
{
    const QImage bild = vorlagenbild(e.bild, stilquelle);
    if (bild.isNull() || r.isEmpty())
        return;
    if (e.einpassen == Einpassen::Ganz) {
        bildMittig(p, r, QStringLiteral("vb|") + e.bild, bild);
        return;
    }
    const double k = p.deviceTransform().m11();
    const QSize echt = (r.size() * k).toSize().expandedTo(QSize(1, 1));
    const bool fuellen = e.einpassen == Einpassen::Fuellen;
    const QImage fertig = ausSpeicher(QStringLiteral("v%1|%2|%3|%4").arg(fuellen ? 'f' : 's').arg(echt.width()).arg(echt.height()).arg(e.bild), [&] {
        if (!fuellen)
            return bild.scaled(echt, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32_Premultiplied);
        const QImage gross = bild.scaled(echt, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        return gross.copy((gross.width() - echt.width()) / 2, (gross.height() - echt.height()) / 2, echt.width(), echt.height())
            .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    });
    setzeBild(p, r.topLeft(), fertig);
}

void elementflaeche(QPainter &p, const QRectF &r, const Vorlagenelement &e, const Videogestaltung &g, int rang)
{
    QBrush pinsel(stilfarbe(e.farbe, g, rang));
    if (e.verlauf) {
        QLinearGradient v(r.topLeft(), e.verlaufSenkrecht ? r.bottomLeft() : r.topRight());
        v.setColorAt(0, stilfarbe(e.farbe, g, rang));
        v.setColorAt(1, stilfarbe(e.farbeBis, g, rang));
        pinsel = v;
    }
    if (e.radius <= 0) {
        p.fillRect(r, pinsel);
        return;
    }
    // Runde Ecken brauchen eine geglättete Kante, also halbdurchsichtige Bildpunkte.
    QPainterPath pfad;
    pfad.addRoundedRect(r, e.radius, e.radius);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillPath(pfad, pinsel);
    p.setRenderHint(QPainter::Antialiasing, false);
}

// Hintergrundvideo formatfüllend, was übersteht, fällt weg. Bei gleicher Größe Punkt für Punkt.
void elementvideo(QPainter &p, const QRectF &r, const QImage &bild)
{
    const QSizeF ganz = bild.size(), teil = r.size().scaled(ganz, Qt::KeepAspectRatio);
    p.drawImage(r, bild, QRectF(QPointF((ganz.width() - teil.width()) / 2, (ganz.height() - teil.height()) / 2), teil));
}

// Für zeichenliste(): merkt sich das Element und schreibt seine Fläche auf; Texte trägt text() selbst ein.
void schreibeElementMit(const QPainter &p, const QRectF &r, const Vorlagenelement &e, const Videogestaltung &g, int zeile, int rang)
{
    if (!mitschrift)
        return;
    mitElement = &e;
    mitZeile = zeile;
    if (e.art == Elementart::Text)
        return;
    if (Zeichenteil *z = schreibeMit(p, r, false)) {
        z->farbe = stilfarbe(e.farbe, g, rang);
        z->farbeBis = e.verlauf ? stilfarbe(e.farbeBis, g, rang) : z->farbe;
        z->senkrecht = e.verlaufSenkrecht;
    }
}

void elementinhalt(QPainter &p, const QRectF &r, const Videoszene &s, const Vorlagenelement &e, const Videogestaltung &g, int zeile)
{
    const bool inZeile = zeile >= 0 && zeile < s.zeilen.size();
    const int rang = inZeile ? s.zeilen.at(zeile).rang : s.rang;
    schreibeElementMit(p, r, e, g, zeile, rang);
    const auto fertig = qScopeGuard([] { mitElement = nullptr; });
    switch (e.art) {
    case Elementart::Baustein:
        break;
    case Elementart::Flaeche:
        elementflaeche(p, r, e, g, rang);
        break;
    case Elementart::Text:
        elementtext(p, r, s, e, g, zeile);
        break;
    case Elementart::Bild:
        if (e.alsVideo && !g.videobild.isNull())
            elementvideo(p, r, g.videobild);
        else
            elementbild(p, r, e);
        break;
    case Elementart::Flagge:
        flagge(p, r, inZeile ? s.zeilen.at(zeile).flagge : zeile >= 0 ? QString() : s.flagge);
        break;
    case Elementart::Logo: {
        QString k;
        const QImage bild = logobild(g, &k);
        bildMittig(p, r, k, bild);
        break;
    }
    }
}

// Auftritt eines Elements samt aller Zeilen, in ms.
double elementGesamtdauer(const Videoszene &s, const Vorlagenlayout &l, const Vorlagenelement &e)
{
    // Ein Stück unter der letzten Zeile kommt nach ihr, als wäre es die nächste.
    const int n = vorlagenzeilen(s);
    return elementdauer(e) + (e.jeZeile ? std::max(0, n - 1) : e.nachZeilen && !l.zeilenVonHinten ? n : 0) * l.zeilentakt;
}

bool hatLogo(const Videogestaltung &g)
{
    QString k;
    return !logobild(g, &k).isNull();
}

// Steht das Element in dieser Zeile der Szene (`zeile` < 0: ein Element ohne Zeilen)?
bool stehtIn(const Videoszene &s, const Vorlagenelement &e, int zeile, const Videogestaltung &g)
{
    if (e.jeZeile && zeile >= vorlagenzeilen(s))
        return false;
    return elementGezeigt(e, s, zeile, e.bedingungFeld.contains(QLatin1String("logo")) && hatLogo(g));
}

// Wechsel des Inhalts in der stehenden Einblendung: `von` ist die alte Fassung, `w` der
// Anteil des Textwechsels, `ms` die Zeit seit dem Wechsel.
struct Inhaltswechsel {
    const Videoszene *von = nullptr;
    double w = 1.0, ms = 0;
    double abZeile = 0, abFest = 0; // frühester Beginn der Elemente je Zeile und der übrigen
    double gesamtZeile = 0, gesamtFest = 0; // längster Auftritt: Was geht, läuft ihn gemeinsam rückwärts
    double stand = kSteht;                  // so weit war der Auftritt der alten Fassung
};

// Beginn der Bewegung eines Elements im Auftritt.
double anlauf(const Vorlagenelement &e)
{
    const QList<Vorlagenkeyframe> k = bewegungAlsKeyframes(e);
    return k.isEmpty() ? 0.0 : k.first().ms;
}

// Was neu in eine stehende Einblendung kommt, wartet nicht den ganzen Auftritt ab, behält aber
// seine Reihenfolge: erst die Fläche, dann die Schrift darauf.
double fruehesterAnlauf(const Vorlagenlayout &l, bool jeZeile)
{
    double ab = -1;
    for (const Vorlagenelement &e : l.elemente)
        if (e.art != Elementart::Baustein && e.jeZeile == jeZeile && elementdauer(e) > 0)
            ab = ab < 0 ? anlauf(e) : std::min(ab, anlauf(e));
    return std::max(0.0, ab);
}

// Ein Stück eines Elements (eine Zeile oder das Ganze) im Zustand `z`.
void elementstueck(QPainter &p, const QRectF &r, const Videoszene &s, const Vorlagenelement &e, const Videogestaltung &g, int zeile,
                   const Vorlagenkeyframe &z, const Videoszene *von = nullptr, double w = 1.0)
{
    if (z.deckkraft <= 0 || z.aufgedeckt <= 0)
        return;
    p.save();
    if (z.aufgedeckt < 1) {
        QRectF auf = r;
        switch (e.richtung) {
        case Richtung::Links: auf.setWidth(r.width() * z.aufgedeckt); break;
        case Richtung::Rechts: auf.setLeft(r.right() - r.width() * z.aufgedeckt); break;
        case Richtung::Oben: auf.setHeight(r.height() * z.aufgedeckt); break;
        case Richtung::Unten: auf.setTop(r.bottom() - r.height() * z.aufgedeckt); break;
        case Richtung::Mitte: auf = QRectF(r.left(), r.center().y() - r.height() * z.aufgedeckt / 2, r.width(), r.height() * z.aufgedeckt); break;
        }
        p.setClipRect(auf.translated(z.dx, z.dy), Qt::IntersectClip);
    }
    if (e.bewegung == Bewegungsart::Schieben)
        p.setClipRect(r, Qt::IntersectClip); // schiebt sich hinter der eigenen Kante hervor
    p.translate(z.dx, z.dy);
    p.setOpacity(p.opacity() * e.deckkraft * z.deckkraft);
    if (e.art == Elementart::Text && von && w < 1.0 && fuellePlatzhalter(e.text, *von, zeile) != fuellePlatzhalter(e.text, s, zeile)) {
        p.setClipRect(r, Qt::IntersectClip);
        p.save();
        p.translate(0, -w * r.height());
        elementinhalt(p, r, *von, e, g, zeile);
        p.restore();
        p.translate(0, (1.0 - w) * r.height());
    }
    elementinhalt(p, r, s, e, g, zeile);
    p.restore();
}

// Zustand eines Stücks, das beim Wechsel geht: der Auftritt rückwärts; ohne Bewegung wischt es weg.
// Alle Stücke laufen dieselbe Zeit `gesamt` zurück, damit die Schrift vor ihrer Fläche geht;
// `erreicht`: so weit war dieses Stück gekommen (ein unterbrochener Auftritt).
Vorlagenkeyframe geht(const Vorlagenelement &e, double ms, double gesamt, double erreicht)
{
    const double rest = std::clamp(1.0 - ms / kHinaus, 0.0, 1.0);
    if (elementdauer(e) > 0) {
        Vorlagenkeyframe z = elementzustand(e, rest * std::clamp(erreicht, 0.0, std::max(gesamt, elementdauer(e))));
        // Eine freie Bewegung, die sichtbar beginnt, stünde rückwärts am Ende noch im Bild: Sie wischt dabei weg.
        if (const Vorlagenkeyframe anfang = elementzustand(e, 0); e.bewegung == Bewegungsart::Frei && anfang.deckkraft > 0 && anfang.aufgedeckt > 0)
            z.aufgedeckt *= rest;
        return z;
    }
    Vorlagenkeyframe z;
    z.aufgedeckt = erreicht < 0 ? 0.0 : rest;
    return z;
}

double laengsterAuftritt(const Vorlagenlayout &l, bool jeZeile)
{
    double d = 0;
    for (const Vorlagenelement &e : l.elemente)
        if (e.art != Elementart::Baustein && e.jeZeile == jeZeile)
            d = std::max(d, elementdauer(e));
    return d;
}

QRectF elementfeld(const Videoszene &s, const Vorlagenlayout &l, const Vorlagenelement &e, int zeile)
{
    if (e.jeZeile)
        return e.feld.translated(zeilenversatz(l, zeile));
    return e.nachZeilen ? e.feld.translated(zeilenversatz(l, vorlagenzeilen(s))) : e.feld;
}

// Bestimmt der Text `t` die Breite der Fläche `f`? Mit `folgt` die Texte derselben Kennung, sonst die in ihr.
bool misst(const Vorlagenelement &f, const Vorlagenelement &t)
{
    return f.folgt.isEmpty() ? f.feld.contains(t.feld) : t.folgt == f.folgt;
}

// Breite einer Fläche, die sich den Texten in ihr anpasst (`mindestbreite`); sonst die des Felds.
double flaechenbreite(const Videoszene &s, const Vorlagenlayout &l, const Vorlagenelement &e, const Videogestaltung &g, int zeile)
{
    if (e.art != Elementart::Flaeche || e.mindestbreite <= 0)
        return e.feld.width();
    double b = e.mindestbreite;
    for (const Vorlagenelement &t : l.elemente) {
        if (t.art != Elementart::Text || t.jeZeile != e.jeZeile || t.nachZeilen != e.nachZeilen || !misst(e, t) || !stehtIn(s, t, zeile, g))
            continue;
        const QFont f = elementschrift(t);
        const QString inhalt = fuellePlatzhalter(t.text, s, zeile);
        const double rand = t.feld.left() - e.feld.left() + e.feld.right() - t.feld.right();
        b = std::max(b, rand + std::ceil(QFontMetricsF(f).horizontalAdvance(t.versalien ? inhalt.toUpper() : inhalt)));
    }
    return std::min(b, e.feld.width());
}

// Feld, wie es gezeichnet wird: Flächen nach ihrem Text, und was ihnen folgt (Logo), rückt nach.
QRectF passendesFeld(const Videoszene &s, const Vorlagenlayout &l, const Vorlagenelement &e, const Videogestaltung &g, int zeile)
{
    QRectF r = elementfeld(s, l, e, zeile);
    if (e.mindestbreite > 0) {
        r.setWidth(flaechenbreite(s, l, e, g, zeile));
    } else if (!e.folgt.isEmpty() && e.art != Elementart::Text) {
        for (const Vorlagenelement &f : l.elemente)
            if (f.art == Elementart::Flaeche && f.mindestbreite > 0 && f.folgt == e.folgt) {
                r.translate(std::round(flaechenbreite(s, l, f, g, zeile) - f.feld.width()), 0);
                break;
            }
    }
    return r;
}

// Was beim Zeichnen eines Elements für alle seine Zeilen gleich ist.
struct Elementauftrag {
    const Videoszene &s;
    const Vorlagenlayout &l;
    const Vorlagenelement &e;
    const Videogestaltung &g;
    const Inhaltswechsel &wechsel;
    double t = kSteht;  // ms nach Beginn des Auftritts
    double wisch = 1.0; // Anteil, der im Abgang vom erreichten Zustand noch zu sehen ist
};

constexpr double kOhneGrenze = 1e9; // rechte Grenze eines Texts, den nichts einschränkt

// So viele Takte nach dem ersten Stück tritt das Stück `i` auf, wenn die Szene `zeilen` Zeilen hat.
// Podest: Der letzte Platz tritt zuerst auf, der Sieger zuletzt. Ein Stück unter der letzten Zeile kommt nach ihr.
int takteBis(const Vorlagenlayout &l, const Vorlagenelement &e, int i, int zeilen)
{
    if (e.jeZeile)
        return l.zeilenVonHinten ? zeilen - 1 - i : i;
    return e.nachZeilen && !l.zeilenVonHinten ? zeilen : 0;
}

QRectF bisRechts(QRectF r, double grenze)
{
    r.setRight(std::max(r.left() + 1.0, std::min(r.right(), grenze)));
    return r;
}

// Ein Stück, das es nur in der alten Fassung gibt, geht.
void gehendesStueck(QPainter &p, const Elementauftrag &a, int i, double textrechts)
{
    const Videoszene &von = *a.wechsel.von;
    const int zeile = a.e.jeZeile ? i : -1;
    const double versetzt = takteBis(a.l, a.e, i, vorlagenzeilen(von)) * a.l.zeilentakt;
    const double gesamt = a.e.jeZeile ? a.wechsel.gesamtZeile : a.wechsel.gesamtFest;
    elementstueck(p, bisRechts(passendesFeld(von, a.l, a.e, a.g, zeile), textrechts), von, a.e, a.g, zeile,
                  geht(a.e, a.wechsel.ms, gesamt, a.wechsel.stand - versetzt));
}

// Feld eines Stücks, das es auch vorher gab: Beim Wechsel des Texts wächst oder schrumpft die Fläche mit, und was ihr folgt, wandert.
QRectF mitwachsendesFeld(const Elementauftrag &a, int zeile, QRectF r)
{
    const double w = a.wechsel.w;
    if (w < 1.0 && (a.e.mindestbreite > 0 || !a.e.folgt.isEmpty())) {
        const QRectF alt = passendesFeld(*a.wechsel.von, a.l, a.e, a.g, zeile);
        r.moveLeft(std::round(zwischen(alt.left(), r.left(), w)));
        r.setWidth(std::round(zwischen(alt.width(), r.width(), w)));
    }
    return r;
}

// Das Element in der Zeile `i` (oder das eine, das es gibt); `textrechts`: rechte Grenze seines Felds.
void zeichneStueck(QPainter &p, const Elementauftrag &a, int i, double textrechts)
{
    const Videoszene *von = a.wechsel.von;
    const int zeile = a.e.jeZeile ? i : -1;
    const bool jetzt = stehtIn(a.s, a.e, zeile, a.g), vorher = von && stehtIn(*von, a.e, zeile, a.g);
    if (!jetzt) {
        if (vorher)
            gehendesStueck(p, a, i, textrechts);
        return;
    }
    QRectF r = passendesFeld(a.s, a.l, a.e, a.g, zeile);
    if (vorher)
        r = mitwachsendesFeld(a, zeile, r);
    r = bisRechts(r, textrechts);
    if (von && !vorher) { // neu in der stehenden Einblendung: eigener Auftritt, ohne zu warten
        elementstueck(p, r, a.s, a.e, a.g, zeile, elementzustand(a.e, (a.e.jeZeile ? a.wechsel.abZeile : a.wechsel.abFest) + a.wechsel.ms));
        return;
    }
    // Ein Stück unter der letzten Zeile behält beim Blättern den Takt, in dem sein Auftritt begann.
    const int takt = takteBis(a.l, a.e, i, vorlagenzeilen(von && !a.e.jeZeile ? *von : a.s));
    Vorlagenkeyframe z = elementzustand(a.e, a.t - takt * a.l.zeilentakt);
    z.aufgedeckt *= a.wisch;
    // Ein Stück unter der letzten Zeile wandert mit, wenn sich die Zeilenzahl ändert.
    if (von && a.e.nachZeilen && a.wechsel.w < 1.0) {
        const QPointF alt = elementfeld(*von, a.l, a.e, zeile).topLeft();
        p.save();
        p.translate((alt - r.topLeft()) * (1.0 - a.wechsel.w));
        elementstueck(p, r, a.s, a.e, a.g, zeile, z, von, a.wechsel.w);
        p.restore();
        return;
    }
    elementstueck(p, r, a.s, a.e, a.g, zeile, z, von, a.wechsel.w);
}

// Liegen beide Elemente in derselben Reihe: je Zeile, unter den Zeilen oder fest?
bool gleicheReihe(const Vorlagenelement &a, const Vorlagenelement &b)
{
    return a.jeZeile == b.jeZeile && a.nachZeilen == b.nachZeilen;
}

bool istSpaltentext(const Vorlagenelement &e)
{
    return nurPlatzhalter(e.text, "werte") || nurPlatzhalter(e.text, "spalten");
}

// Die Fläche, die sich dem Text `e` anpasst, oder nullptr.
const Vorlagenelement *platteUnter(const Vorlagenlayout &l, const Vorlagenelement &e)
{
    const Vorlagenelement *platte = nullptr;
    if (e.art == Elementart::Text)
        for (const Vorlagenelement &x : l.elemente)
            if (x.art == Elementart::Flaeche && x.mindestbreite > 0 && gleicheReihe(x, e) && misst(x, e))
                platte = &x;
    return platte;
}

// Zahlenspalten, unter die das Feld des Texts `e` reicht.
QList<const Vorlagenelement *> zahlenspaltenIn(const Vorlagenlayout &l, const Vorlagenelement &e)
{
    QList<const Vorlagenelement *> zahlen;
    if (e.art != Elementart::Text || istSpaltentext(e))
        return zahlen;
    for (const Vorlagenelement &x : l.elemente)
        if (x.art == Elementart::Text && gleicheReihe(x, e) && x.spaltenbreite > 0 && x.feld.intersects(e.feld) && x.feld.left() > e.feld.left()
            && istSpaltentext(x))
            zahlen << &x;
    return zahlen;
}

// Ein Text, dessen Feld unter Zahlenspalten reicht, endet vor der ersten Spalte: Bei wenigen Spalten hat er mehr Platz.
double grenzeVorZahlen(const Elementauftrag &a, const QList<const Vorlagenelement *> &zahlen, int i)
{
    const Videoszene *von = a.wechsel.von;
    const int zeile = a.e.jeZeile ? i : -1;
    // Ein Stück, das beim Wechsel geht, misst sich an der Szene, aus der es gezeichnet wird.
    const Videoszene &q = von && !stehtIn(a.s, a.e, zeile, a.g) && stehtIn(*von, a.e, zeile, a.g) ? *von : a.s;
    const qsizetype werte = a.e.jeZeile && i < q.zeilen.size() ? q.zeilen.at(i).werte.size() : 0;
    const qsizetype spalten = std::max(q.spalten.size(), werte);
    double grenze = kOhneGrenze;
    for (const Vorlagenelement *x : zahlen)
        if (spalten > 0 && stehtIn(q, *x, zeile, a.g)) // unsichtbare oder leere Spalten kürzen nichts
            grenze = std::min(grenze, spaltenfeld(elementfeld(q, a.l, *x, zeile), *x, spalteneinheiten(q, spalten)).left() - 20.0);
    return grenze;
}

// Ein Element eines eigenen Layouts. Mit `wechsel` steht die Einblendung schon: Der Text
// rollt, und was es nur in der alten oder nur in der neuen Fassung gibt (Zeilen beim
// Blättern, Elemente mit Bedingung), geht oder kommt.
void element(QPainter &p, const Videoszene &s, const Vorlagenlayout &l, const Vorlagenelement &e, const Videogestaltung &g, double t,
             const Inhaltswechsel &wechsel = {}, double wisch = 1.0)
{
    const Elementauftrag a{s, l, e, g, wechsel, t, wisch};
    const Videoszene *von = wechsel.von;
    const int n = e.jeZeile ? vorlagenzeilen(s) : 1;
    const int alle = e.jeZeile && von ? std::max(n, vorlagenzeilen(*von)) : n;
    const Vorlagenelement *platte = platteUnter(l, e);
    const QList<const Vorlagenelement *> zahlen = zahlenspaltenIn(l, e);
    for (int i = 0; i < alle; ++i) {
        const double textrechts = zahlen.isEmpty() ? kOhneGrenze : grenzeVorZahlen(a, zahlen, i);
        if (!platte) {
            zeichneStueck(p, a, i, textrechts);
            continue;
        }
        // Schrift bleibt in der Fläche, die sich ihr anpasst, auch während diese wächst oder schrumpft.
        const int zeile = e.jeZeile ? i : -1;
        const double neu = flaechenbreite(s, l, *platte, g, zeile);
        const double breite = von && wechsel.w < 1.0 ? std::round(zwischen(flaechenbreite(*von, l, *platte, g, zeile), neu, wechsel.w)) : neu;
        // Das Textfeld behält seinen Abstand zur rechten Kante der Fläche: Zentriertes und Rechtsbündiges folgt ihr.
        const double inFlaeche = elementfeld(s, l, e, zeile).right() - (platte->feld.width() - breite);
        p.save();
        p.setClipRect(QRectF(-kBreite, -kHoehe, kBreite + platte->feld.left() + breite, 3 * kHoehe), Qt::IntersectClip);
        zeichneStueck(p, a, i, std::min(textrechts, inFlaeche));
        p.restore();
    }
}

// So lange dauert der Wechsel des Inhalts bei eigenen Elementen.
double elementwechseldauer(const Videoszene &von, const Videoszene &nach, const Vorlagenlayout &l)
{
    double d = kWechsel;
    const int zeilen = std::max(vorlagenzeilen(von), vorlagenzeilen(nach));
    const double abZeile = fruehesterAnlauf(l, true), abFest = fruehesterAnlauf(l, false);
    for (const Vorlagenelement &e : l.elemente) {
        if (e.art == Elementart::Baustein)
            continue;
        for (int i = 0; i < (e.jeZeile ? zeilen : 1); ++i) {
            const int zeile = e.jeZeile ? i : -1;
            const bool logo = true;
            const bool vorher = !(e.jeZeile && i >= vorlagenzeilen(von)) && elementGezeigt(e, von, zeile, logo);
            const bool jetzt = !(e.jeZeile && i >= vorlagenzeilen(nach)) && elementGezeigt(e, nach, zeile, logo);
            if (jetzt && !vorher)
                d = std::max(d, elementdauer(e) - (e.jeZeile ? abZeile : abFest));
            else if (vorher && !jetzt)
                d = std::max(d, kHinaus);
        }
    }
    return d;
}

// Baustein an seiner Stelle und in seiner Größe.
template <typename F>
void anLage(QPainter &p, const Vorlagenelement &e, F &&zeichne)
{
    p.save();
    p.translate(e.feld.topLeft());
    const double k = e.feld.width() / kBreite;
    p.scale(k, k);
    zeichne();
    p.restore();
}

// Was der Baustein im Layout zeichnet: Podest und Startnummern ohne Kopf, wenn das Layout ihn selbst zeigt.
Videoszene bausteinszene(const Videoszene &s, const Vorlagenlayout &l)
{
    const auto zeigt = [&](const char *name) {
        return std::any_of(l.elemente.begin(), l.elemente.end(), [&](const Vorlagenelement &e) { return e.art == Elementart::Text && nurPlatzhalter(e.text, name); });
    };
    Videoszene b = s;
    if (s.form == Videoform::Nummern)
        b.kopfImLayout = zeigt("titel") || zeigt("turnier");
    if ((s.form == Videoform::Podest || s.form == Videoform::Nummern) && (zeigt("titel") || zeigt("disziplinTitel")))
        b.titel.clear();
    return b;
}

// Eine Einblendung im Raster: nach ihrem Layout, sonst der Baustein allein.
// `stand`: So weit war der Auftritt von `von`, als der Wechsel begann (kSteht = fertig).
void form(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t, const Videoszene *von = nullptr,
          double stand = kSteht)
{
    const Vorlagenlayout *l = layoutDer(s);
    if (!l) {
        baustein(p, b, s, g, t, von);
        return;
    }
    Inhaltswechsel wechsel{von, von ? weichAus(t / kWechsel) : 1.0, t};
    if (von) {
        wechsel.abZeile = fruehesterAnlauf(*l, true);
        wechsel.abFest = fruehesterAnlauf(*l, false);
        wechsel.gesamtZeile = laengsterAuftritt(*l, true);
        wechsel.gesamtFest = laengsterAuftritt(*l, false);
        wechsel.stand = stand;
    }
    for (const Vorlagenelement &e : l->elemente) {
        if (e.art == Elementart::Baustein)
            anLage(p, e, [&] { baustein(p, kBreite, bausteinszene(s, *l), g, t, von); });
        else
            element(p, s, *l, e, g, von ? stand + t : t, wechsel); // ein unterbrochener Auftritt läuft weiter
    }
}

// Abgang des Bausteins: Tafel klappt zur Mitte, Uhr nach oben, alles andere nach links zusammen.
void bausteinAbgang(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double rest, double stand = kSteht)
{
    QRectF r(kRand, 0, (b - 2 * kRand) * rest, kHoehe);
    if (s.form == Videoform::Bauchbinde)
        r.setWidth((bindenmass(b, s, g).rechts - kRand) * rest);
    else if (s.form == Videoform::Tafel)
        r = QRectF(0, (kHoehe - tafelhoehe(s, g) * rest) / 2, b, tafelhoehe(s, g) * rest);
    else if (s.form == Videoform::Uhr)
        r = QRectF(0, kRandOben, b, 120.0 * rest);
    begrenzt(p, r, [&] { baustein(p, b, s, g, stand); });
}

// Abgang: Eigene Elemente laufen ihren Auftritt rückwärts, alle in derselben kurzen Zeit.
// `stand`: So weit war der Auftritt, als die nächste Einblendung ihn unterbrach.
void abgang(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g, double t, double stand = kSteht)
{
    const double rest = 1.0 - weichEin(t / kHinaus);
    const Vorlagenlayout *l = layoutDer(s);
    if (!l) {
        bausteinAbgang(p, b, s, g, rest, stand);
        return;
    }
    // Alle Elemente laufen dieselbe Zeit rückwärts: Schrift, die nach ihrer Fläche kam, geht vor ihr.
    double gesamt = 0;
    for (const Vorlagenelement &e : l->elemente)
        if (e.art != Elementart::Baustein)
            gesamt = std::max(gesamt, elementGesamtdauer(s, *l, e));
    gesamt = std::min(gesamt, stand);
    const auto stehtAmAnfang = [](const Vorlagenelement &e) {
        if (e.bewegung != Bewegungsart::Frei)
            return false;
        const Vorlagenkeyframe a = elementzustand(e, 0);
        return a.deckkraft > 0 && a.aufgedeckt > 0;
    };
    for (const Vorlagenelement &e : l->elemente) {
        if (e.art == Elementart::Baustein) {
            anLage(p, e, [&] { bausteinAbgang(p, kBreite, bausteinszene(s, *l), g, rest, stand); });
        } else if (elementdauer(e) > 0 && stehtAmAnfang(e)) {
            // Sichtbar beginnende freie Bewegung: Jedes Stück wischt aus dem Zustand weg, den es erreicht hat.
            element(p, s, *l, e, g, stand, {}, 1.0 - t / kHinaus);
        } else if (elementdauer(e) <= 0) { // ohne Bewegung: wischt nach links weg
            Vorlagenelement weg = e;
            weg.bewegung = Bewegungsart::Wischen;
            weg.richtung = Richtung::Links;
            weg.verzoegerung = 0;
            weg.dauer = 1;
            Vorlagenlayout ohneTakt = *l; // alle Zeilen gehen zugleich
            ohneTakt.zeilentakt = 0;
            element(p, s, ohneTakt, weg, g, 1.0 - t / kHinaus);
        } else {
            element(p, s, *l, e, g, (1.0 - t / kHinaus) * gesamt);
        }
    }
}

// Beim Blättern die alte Seite; Zeilen, die es auf der neuen nicht mehr gibt,
// klappen von unten nach oben weg.
void listenrest(QPainter &p, double b, const Videoszene &von, const Videoszene &nach, const Videogestaltung &g, double t)
{
    const auto alt = [&](double breite) {
        const double oben = zeilenOben(von);
        const double grenze = oben + static_cast<double>(std::min(von.zeilen.size(), nach.zeilen.size())) * 90.0;
        const double unten = oben + static_cast<double>(von.zeilen.size()) * 90.0;
        begrenzt(p, QRectF(0, 0, breite, grenze + (unten - grenze) * (1.0 - weichEin(t / kZeileAuf))),
                 [&] { baustein(p, breite, von, g, kSteht); });
    };
    const Vorlagenlayout *l = layoutDer(von);
    if (!l) {
        alt(b);
        return;
    }
    for (const Vorlagenelement &e : l->elemente)
        if (e.art == Elementart::Baustein)
            anLage(p, e, [&] { alt(kBreite); });
}

// Sehen beide Szenen gleich aus: dasselbe Layout, dieselben Farben und Schriften?
bool gleicheGestalt(const Videoszene &von, const Videoszene &nach)
{
    // Mit eigenem Layout nur innerhalb derselben Einblendung: „Tanz“ kann anders aussehen als „Paar“.
    const Vorlagenlayout *a = layoutDer(von), *b = layoutDer(nach);
    if ((a || b) && (!a || !b || von.bild != nach.bild || !(*a == *b)))
        return false;
    // Anderer Stil (Farben, Schrift): Das alte Bild geht in seinen Farben, das neue kommt in seinen.
    return bool(von.vorlage.p) == bool(nach.vorlage.p) && (!von.vorlage.p || von.vorlage.p->stil == nach.vorlage.p->stil);
}

// Kann `nach` in der stehenden Einblendung `von` wechseln (ohne Ab- und Auftritt)?
bool wechseltInhalt(const Videoszene &von, const Videoszene &nach)
{
    if (von.form != nach.form || !gleicheGestalt(von, nach))
        return false;
    if (von.form == Videoform::Bauchbinde)
        return von.sieger == nach.sieger; // der Sieger bekommt immer seinen eigenen Auftritt
    if (von.form == Videoform::Punkte) // dasselbe Paar im selben Tanz, ein Schritt weiter
        return von.kennung == nach.kennung && von.titel == nach.titel && von.oberzeile == nach.oberzeile
            && von.zeilen.size() == nach.zeilen.size();
    return von.form == Videoform::Liste && von.titel == nach.titel && von.spalten == nach.spalten; // Blättern
}

double bausteindauer(const Videoszene &s)
{
    switch (s.form) {
    case Videoform::Leer: return 0;
    case Videoform::Bauchbinde: return s.sieger ? kGlanzAb + kGlanzDauer : 550.0;
    case Videoform::Liste:
        return 200.0 + static_cast<double>(std::max<qsizetype>(0, s.zeilen.size() - (s.legende.isEmpty() ? 1 : 0))) * kZeileTakt + kZeileAuf;
    case Videoform::Nummern: return 200.0 + kKachelnGesamt + kKachelAuf;
    case Videoform::Tafel: return 400.0;
    case Videoform::Uhr: return 300.0;
    case Videoform::Podest:
        return 250.0 + static_cast<double>(s.zeilen.size() - 1) * kPodestTakt + kPodestAuf + kGlanzDauer;
    case Videoform::Punkte: return 550.0 + static_cast<double>(s.zeilen.size()) * 50.0;
    }
    return 0;
}

double auftrittsdauer(const Videoszene &s)
{
    const Vorlagenlayout *l = layoutDer(s);
    if (!l)
        return bausteindauer(s);
    double d = 0;
    for (const Vorlagenelement &e : l->elemente)
        d = std::max(d, e.art == Elementart::Baustein ? bausteindauer(s) : elementGesamtdauer(s, *l, e));
    return d;
}

// Um so viel überdauert der Lichtstreif den Aufbau des Bausteins.
double glanzrest(const Videoszene &s)
{
    return s.form == Videoform::Podest ? kGlanzDauer : s.sieger ? kGlanzAb + kGlanzDauer - 550.0 : 0.0;
}

// Auftritt ohne den Lichtstreif, der nur Zierde ist und nichts aufhält. Eigene Elemente zählen ganz.
double aufbaudauer(const Videoszene &s)
{
    const Vorlagenlayout *l = layoutDer(s);
    if (!l)
        return bausteindauer(s) - glanzrest(s);
    double d = 0;
    for (const Vorlagenelement &e : l->elemente)
        d = std::max(d, e.art == Elementart::Baustein ? bausteindauer(s) - glanzrest(s) : elementGesamtdauer(s, *l, e));
    return d;
}

// Zeichnet die mitgelieferte Zeichnung mit (kein Layout oder eines mit Baustein)?
bool mitBaustein(const Videoszene &s)
{
    const Vorlagenlayout *l = layoutDer(s);
    return !l || l->hatBaustein();
}

} // namespace

namespace {

// Listen und große Tafeln haben oben links ihren Kopf, Listen auch oben rechts.
bool zeigtEcke(const Videoszene &s)
{
    return !s.ecke1.isEmpty()
        && (s.form == Videoform::Leer || s.form == Videoform::Bauchbinde || s.form == Videoform::Punkte || s.form == Videoform::Uhr);
}

bool zeigtZusatzuhr(const Videoszene &s)
{
    return s.zusatzuhr
        && (s.form == Videoform::Leer || s.form == Videoform::Bauchbinde || s.form == Videoform::Tafel || s.form == Videoform::Punkte);
}

bool zeigtNichts(const Videoszene &s) { return s.form == Videoform::Leer && !zeigtEcke(s) && !zeigtZusatzuhr(s); }

// Dasselbe Bild, nur Tafel oder kleine Uhr am Rand verschieden?
bool gleichesBild(const Videoszene &von, const Videoszene &nach)
{
    Videoszene a = von;
    a.ecke1 = nach.ecke1;
    a.ecke2 = nach.ecke2;
    a.zusatzuhr = nach.zusatzuhr;
    a.randfelder = nach.randfelder; // gehören zur Tafel am Rand, nicht zum Bild
    // Die laufende Uhr springt nur um, solange sie gleich aussieht.
    return a == nach || (von.form == Videoform::Uhr && nach.form == Videoform::Uhr && gleicheGestalt(von, nach));
}

// So lange räumt das alte Bild, bevor das neue beginnt.
double abgangsdauer(const Videoszene &von, const Videoszene &nach)
{
    if (gleichesBild(von, nach) || wechseltInhalt(von, nach))
        return 0;
    return von.form != Videoform::Leer || (zeigtEcke(von) && !zeigtEcke(nach)) || (zeigtZusatzuhr(von) && !zeigtZusatzuhr(nach)) ? kHinaus : 0.0;
}

// Ein stehendes Randstück bekommt ein anderes Layout oder einen anderen Stil (Vorlage gewechselt): Das alte geht, das neue kommt.
bool randtausch(const Videoszene &von, const Videoszene &nach, Videobild art)
{
    if (!(art == kRandTafel ? zeigtEcke(von) && zeigtEcke(nach) : zeigtZusatzuhr(von) && zeigtZusatzuhr(nach)))
        return false;
    const Videoszene a = randszene(von, art), b = randszene(nach, art);
    const bool ea = a.form != Videoform::Leer, eb = b.form != Videoform::Leer;
    const auto stil = [](const Videoszene &s) { return s.vorlage.p ? s.vorlage.p->stil : Vorlagenstil(); };
    // Ohne Vorlage gelten die Farben des Steuerfensters: Der Wechsel zu oder von einer Vorlage ist immer ein Tausch.
    return ea != eb || (ea && !(*layoutDer(a) == *layoutDer(b))) || !(stil(von) == stil(nach)) || bool(von.vorlage.p) != bool(nach.vorlage.p);
}

bool tafeltausch(const Videoszene &von, const Videoszene &nach)
{
    return randtausch(von, nach, kRandTafel);
}

// So lange dauert der Tausch: Abgang des alten, Auftritt des neuen Stücks.
double tauschdauer(const Videoszene &nach, Videobild art)
{
    const Videoszene r = randszene(nach, art);
    return kHinaus + (r.form != Videoform::Leer ? auftrittsdauer(r) : kRandAuf);
}

// Rest eines unterbrochenen Auftritts, der mit neuem Inhalt weiterläuft. Die alte Zeilenzahl zählt mit,
// weil ein Stück unter der letzten Zeile seinen Takt behält.
double restauftritt(const Videoszene &von, const Videoszene &nach, double stand)
{
    const Vorlagenlayout *l = layoutDer(nach);
    const bool unterZeilen = l && std::any_of(l->elemente.begin(), l->elemente.end(), [](const Vorlagenelement &e) { return e.nachZeilen; });
    return (unterZeilen ? std::max(auftrittsdauer(von), auftrittsdauer(nach)) : auftrittsdauer(nach)) - stand;
}

// Beide Fassungen zeigen dieselben Stücke: gleich viele Zeilen, und jede Bedingung trifft gleich zu.
// Nur dann liegen nach einem Inhaltswechsel alle Elemente auf derselben Zeit und lassen sich noch einmal ablösen.
bool gleicheStuecke(const Videoszene &von, const Videoszene &nach)
{
    const Vorlagenlayout *l = layoutDer(nach);
    if (!l || vorlagenzeilen(von) != vorlagenzeilen(nach))
        return false;
    for (const Vorlagenelement &e : l->elemente)
        for (int i = 0; i < (e.jeZeile ? vorlagenzeilen(nach) : 1); ++i)
            if (e.art != Elementart::Baustein && elementGezeigt(e, von, e.jeZeile ? i : -1, true) != elementGezeigt(e, nach, e.jeZeile ? i : -1, true))
                return false;
    return true;
}

// Die Szene zeigt ein Randstück aus eigenen Elementen.
bool randAusElementen(const Videoszene &s)
{
    return (zeigtEcke(s) && randszene(s, kRandTafel).form != Videoform::Leer) || (zeigtZusatzuhr(s) && randszene(s, kRandUhr).form != Videoform::Leer);
}

// Wechsel des Texts in der stehenden Tafel am Rand; 0 = es ändert sich nichts.
double tafelwechseldauer(const Videoszene &von, const Videoszene &nach)
{
    const Videoszene a = randszene(von, kRandTafel), b = randszene(nach, kRandTafel);
    if (tafeltausch(von, nach))
        return tauschdauer(nach, kRandTafel);
    if (a.form != Videoform::Leer) // Elemente mit Bedingung treten im Wechsel mit ihrer eigenen Bewegung auf
        return a == b ? 0.0 : elementwechseldauer(a, b, *layoutDer(b));
    return von.ecke1 != nach.ecke1 || von.ecke2 != nach.ecke2 ? kWechsel : 0.0;
}

double randdauer(const Videoszene &von, const Videoszene &nach)
{
    double d = 0;
    const auto stueck = [&](bool vorher, bool jetzt, Videobild art) {
        if (vorher == jetzt)
            return;
        // Aus eigenen Elementen dauert der Auftritt so lange wie ihre Bewegungen.
        const Videoszene r = jetzt ? randszene(nach, art) : Videoszene();
        d = std::max(d, vorher ? kHinaus : abgangsdauer(von, nach) + (r.form != Videoform::Leer ? auftrittsdauer(r) : kRandAuf));
    };
    stueck(zeigtEcke(von), zeigtEcke(nach), kRandTafel);
    stueck(zeigtZusatzuhr(von), zeigtZusatzuhr(nach), kRandUhr);
    if (zeigtEcke(von) && zeigtEcke(nach))
        d = std::max(d, tafelwechseldauer(von, nach));
    if (randtausch(von, nach, kRandUhr))
        d = std::max(d, tauschdauer(nach, kRandUhr));
    return d;
}

// `nurAufbau`: ohne den Lichtstreif, der nach dem Aufbau noch läuft.
double bilddauer(const Videoszene &von, const Videoszene &nach, bool nurAufbau = false);

} // namespace

Videobinde videoBinde(const Videoszene &s, const Videogestaltung &g)
{
    if (s.form != Videoform::Bauchbinde)
        return {};
    const Videogestaltung gs = mitStil(g, s.vorlage.p.get());
    const Stilschrift halt(gs.schrift, s.vorlage.p.get());
    const Bindenmass m = bindenmass(kHoehe * 16 / 9, s, gs);
    return {m.namen, m.untertitel, m.namensschrift.pixelSize(), m.unterschrift.pixelSize(), m.logoB};
}

double videouebergangDauer(const Videoszene &von, const Videoszene &nach)
{
    return std::max(bilddauer(von, nach), randdauer(von, nach));
}

namespace {

double bilddauer(const Videoszene &von, const Videoszene &nach, bool nurAufbau)
{
    if (gleichesBild(von, nach))
        return 0;
    if (wechseltInhalt(von, nach)) {
        const Vorlagenlayout *l = layoutDer(nach);
        const double eigen = l ? elementwechseldauer(von, nach, *l) : 0.0;
        if (!mitBaustein(nach))
            return eigen;
        // Beim Sieger ist der Wechsel des Texts der Aufbau, danach läuft der Lichtstreif.
        const double glanz = nurAufbau && nach.sieger ? kGlanzAb + kGlanzDauer - kWechsel : 0.0;
        if (nach.form == Videoform::Liste)
            return std::max(eigen, static_cast<double>(std::max<qsizetype>(0, nach.zeilen.size() - 1)) * kZeileTakt + kZeileAuf - glanz);
        if (nach.form == Videoform::Punkte)
            return std::max(eigen, kPunkteAuf - glanz);
        return std::max(eigen, nach.sieger ? kGlanzAb + kGlanzDauer - glanz : kWechsel);
    }
    return abgangsdauer(von, nach) + (nurAufbau ? aufbaudauer(nach) : auftrittsdauer(nach));
}

} // namespace

double videoaufbauDauer(const Videoszene &von, const Videoszene &nach)
{
    return std::max(bilddauer(von, nach, true), randdauer(von, nach));
}

namespace {

// Ein Bild eines Übergangs: woher, wohin, `ms` nach seinem Beginn. Farben, Schrift und Logo gehören zur Szene: Beim
// Wechsel der Vorlage geht das alte Bild in seinem Stil (`gv`) und das neue kommt in seinem (`g`).
struct Uebergangsbild {
    const Videoszene &von, &nach;
    const Videogestaltung &gv, &g;
    const Videostand &staende;
    double b = 0;  // gedachte Breite (1920 bei 16:9)
    double ms = 0;
    double ab = 0; // so lange räumt das alte Bild
};

double oderSteht(double x) { return x < 0 ? kSteht : x; }

void hauptbild(QPainter &p, const Uebergangsbild &u)
{
    const double stand = oderSteht(u.staende.bild);
    const bool wechselt = wechseltInhalt(u.von, u.nach);
    // Wechselt der Inhalt in einem unterbrochenen Auftritt, läuft der Auftritt erst zu Ende.
    const double rest = stand < kSteht && wechselt && !mitBaustein(u.nach) ? restauftritt(u.von, u.nach, stand) : 0.0;
    if (stand < kSteht && gleichesBild(u.von, u.nach)) {
        form(p, u.b, u.nach, u.g, stand + u.ms); // nur Tafel oder Uhr schalten: Der unterbrochene Auftritt läuft weiter
    } else if (u.ms >= std::max(bilddauer(u.von, u.nach), rest)) {
        form(p, u.b, u.nach, u.g, kSteht);
    } else if (wechselt) {
        if (u.nach.form == Videoform::Liste)
            listenrest(p, u.b, u.von, u.nach, u.g, u.ms); // alte Seite darunter
        form(p, u.b, u.nach, u.g, u.ms, &u.von, stand);
    } else if (u.ms < u.ab) {
        if (u.von.form != Videoform::Leer) {
            const Stilschrift alt(u.gv.schrift, u.von.vorlage.p.get());
            abgang(p, u.b, u.von, u.gv, u.ms, stand);
        }
    } else {
        form(p, u.b, u.nach, u.g, u.ms - u.ab);
    }
}

// Die mitgelieferte kleine Uhr, `t` ms nach Beginn ihres Auftritts.
void kleineUhr(QPainter &p, double b, const Videogestaltung &g, double t)
{
    uhr(p, b, QTime::currentTime().toString(QStringLiteral("HH:mm")), g, false, t);
}

void kleineUhrGeht(QPainter &p, double b, const Videogestaltung &g, double ms)
{
    begrenzt(p, QRectF(0, kRandOben, b, 80.0 * (1.0 - weichEin(ms / kHinaus))), [&] { kleineUhr(p, b, g, kSteht); });
}

// Die Vorlage wechselt, während die Uhr steht: Erst geht die alte, dann kommt die neue.
void tauscheUhr(QPainter &p, const Uebergangsbild &u)
{
    const bool alt = u.ms < kHinaus;
    const Videoszene &s = alt ? u.von : u.nach;
    const Videogestaltung &g = alt ? u.gv : u.g;
    const Stilschrift halt(g.schrift, s.vorlage.p.get());
    const Videoszene rand = randszene(s, kRandUhr);
    const bool eigen = rand.form != Videoform::Leer;
    if (eigen && alt)
        abgang(p, u.b, rand, g, u.ms, oderSteht(u.staende.uhr));
    else if (eigen)
        form(p, u.b, rand, g, u.ms - kHinaus);
    else if (alt)
        kleineUhrGeht(p, u.b, g, u.ms);
    else
        kleineUhr(p, u.b, g, u.ms - kHinaus);
}

void randuhr(QPainter &p, const Uebergangsbild &u)
{
    const bool vorher = zeigtZusatzuhr(u.von), jetzt = zeigtZusatzuhr(u.nach);
    if (randtausch(u.von, u.nach, kRandUhr)) {
        tauscheUhr(p, u);
        return;
    }
    if (!vorher && !jetzt)
        return;
    const Videoszene &s = jetzt ? u.nach : u.von;
    const Videogestaltung &g = jetzt ? u.g : u.gv;
    const Stilschrift halt(g.schrift, s.vorlage.p.get());
    // Hat die Vorlage ein eigenes Layout für die kleine Uhr, zeichnen es ihre Elemente.
    if (const Videoszene rand = randszene(s, kRandUhr); rand.form != Videoform::Leer) {
        if (!jetzt)
            abgang(p, u.b, rand, g, u.ms, oderSteht(u.staende.uhr));
        else if (vorher)
            form(p, u.b, rand, g, oderSteht(u.staende.uhr) + u.ms); // ein unterbrochener Auftritt läuft weiter
        else if (u.ms >= u.ab) // Elemente ohne Bewegung stünden sonst schon während des Abgangs
            form(p, u.b, rand, g, u.ms - u.ab);
    } else if (jetzt) {
        kleineUhr(p, u.b, g, vorher ? kSteht : u.ms - u.ab);
    } else {
        kleineUhrGeht(p, u.b, g, u.ms);
    }
}

// Die Tafel geht; `rand`: ihre Szene aus eigenen Elementen, Form `Leer` = die mitgelieferte.
void tafelGeht(QPainter &p, const Uebergangsbild &u, const Videoszene &rand)
{
    const Stilschrift alt(u.gv.schrift, u.von.vorlage.p.get());
    if (rand.form != Videoform::Leer)
        abgang(p, u.b, rand, u.gv, u.ms, oderSteht(u.staende.tafel));
    else
        ecke(p, u.von, u.gv, 1.0 - weichEin(u.ms / kHinaus));
}

// Die Tafel tritt auf, `t` ms nach Beginn; vorher ist sie nicht zu sehen.
void tafelKommt(QPainter &p, const Uebergangsbild &u, const Videoszene &rand, double t)
{
    if (rand.form == Videoform::Leer)
        ecke(p, u.nach, u.g, weichAus(t / kRandAuf));
    else if (t >= 0) // Elemente ohne Bewegung stünden sonst schon während des Abgangs
        form(p, u.b, rand, u.g, t);
}

// Die Tafel steht, höchstens ihr Text wechselt.
void tafelBleibt(QPainter &p, const Uebergangsbild &u, const Videoszene &randVon, const Videoszene &rand)
{
    const double stand = oderSteht(u.staende.tafel);
    if (rand.form == Videoform::Leer) {
        const double w = u.von.ecke1 == u.nach.ecke1 && u.von.ecke2 == u.nach.ecke2 ? 1.0 : weichAus(u.ms / kWechsel);
        ecke(p, u.nach, u.g, 1.0, w < 1.0 ? &u.von : nullptr, w);
    } else if (u.ms < tafelwechseldauer(u.von, u.nach)) {
        form(p, u.b, rand, u.g, u.ms, &randVon, stand);
    } else {
        form(p, u.b, rand, u.g, stand + u.ms);
    }
}

// Tafel mit Tanz und Runde oben links, mitgeliefert oder aus Elementen der Vorlage.
void randtafel(QPainter &p, const Uebergangsbild &u)
{
    const bool vorher = zeigtEcke(u.von), jetzt = zeigtEcke(u.nach);
    const Videoszene rand = jetzt ? randszene(u.nach, kRandTafel) : Videoszene();
    const Videoszene randVon = vorher ? randszene(u.von, kRandTafel) : Videoszene();
    if (vorher && jetzt && !tafeltausch(u.von, u.nach))
        tafelBleibt(p, u, randVon, rand);
    else if (vorher && (!jetzt || u.ms < kHinaus))
        tafelGeht(p, u, randVon);
    else if (jetzt)
        tafelKommt(p, u, rand, u.ms - (vorher ? kHinaus : u.ab));
}

} // namespace

void zeichneVideouebergang(QPainter &p, const QRect &flaeche, const Videoszene &von, const Videoszene &nach, double ms,
                           const Videogestaltung &basis, const Videostand &staende)
{
    if (flaeche.isEmpty())
        return;
    // `basis` trägt, was ohne Vorlage gilt.
    const Videogestaltung gv = mitStil(basis, von.vorlage.p.get()), g = mitStil(basis, nach.vorlage.p.get());
    const Stilschrift halt(g.schrift, nach.vorlage.p.get());
    p.save();
    // Flächen ohne Kantenglättung: in jeder Ausgabegröße liegt die Kante auf einem
    // Bildpunkt, sonst mischte sie sich mit der Key-Farbe. Die Schrift wird geglättet.
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    hintergrund(p, flaeche, basis);
    const double k = flaeche.height() / kHoehe;
    const double b = flaeche.width() / k;
    p.translate(flaeche.topLeft());
    p.scale(k, k);
    p.setClipRect(QRectF(0, 0, b, kHoehe));
    const Uebergangsbild u{von, nach, gv, g, staende, b, ms, abgangsdauer(von, nach)};
    hauptbild(p, u);
    // Stehende Teile am Rand: weichen, bevor eine große Tafel kommt, und kehren danach zurück.
    randuhr(p, u);
    randtafel(p, u);
    p.restore();
}

bool Videoablauf::zeige(const Videoszene &s, bool bewegt, double jetzt)
{
    if (s == (m_danach ? *m_danach : m_szene))
        return m_laeuft;
    if (m_danach && s == m_szene) { // A, B, A: Es bleibt bei dem, was sich gerade aufbaut
        m_danach.reset();
        return m_laeuft;
    }
    if (!bewegt) {
        m_laeuft = false;
        m_danach.reset();
        m_szene = s;
        return false;
    }
    // Steht das Bild schon (fast), gilt die laufende Bewegung als beendet. Lässt sich ein abgelöster Auftritt
    // nicht noch einmal ablösen, spränge sein Rest ins fertige Bild: Dann zählt erst das Ende.
    const bool bisZumEnde = m_stand.bild >= 0 && wechseltInhalt(m_von, m_szene) && !gleicheStuecke(m_von, m_szene);
    if (m_laeuft && jetzt - m_seit < (bisZumEnde ? 1.0 : 0.8) * dauer(true)) {
        // Steht nur Tafel oder Uhr aus eigenen Elementen auf Sendung, oder tauschen sie gerade, wartet auch das Schalten am Rand.
        const bool nurRand = s.form == Videoform::Leer && m_szene.form == Videoform::Leer
            && (randAusElementen(m_szene) || randAusElementen(s) || randtausch(m_von, m_szene, kRandTafel) || randtausch(m_von, m_szene, kRandUhr))
            && (zeigtEcke(s) || zeigtZusatzuhr(s) || randAusElementen(m_szene));
        // Tafel und Uhr aus eigenen Elementen ganz weg: vermutlich ein Fehlgriff. Sie gehen sofort von ihrem Stand aus ab.
        if (nurRand && zeigtNichts(s) && !raeumtNoch(jetzt)) {
            m_danach.reset();
            beginne(s, jetzt, staende(s, jetzt));
            return m_laeuft;
        }
        if (s.form != Videoform::Leer || nurRand) {
            if (!m_danach)
                m_wartetSeit = jetzt;
            m_danach = s;
            return true;
        }
        // Einblendung oder mitgelieferte Tafel mitten im Auftritt weggenommen: ebenso, mit hartem Schnitt.
        m_laeuft = false;
        m_danach.reset();
        m_szene = s;
        return false;
    }
    m_danach.reset();
    beginne(s, jetzt, m_laeuft ? staende(s, jetzt) : Videostand());
    return m_laeuft;
}

// Geht das vorige Bild oder ein Randstück noch ab? Das dauert höchstens kHinaus; ein neuer Wechsel schnitte es ab,
// und was erst danach auftritt, ist noch gar nicht zu sehen.
bool Videoablauf::raeumtNoch(double jetzt) const
{
    const bool randGeht = randtausch(m_von, m_szene, kRandTafel) || randtausch(m_von, m_szene, kRandUhr)
        || (zeigtEcke(m_von) && !zeigtEcke(m_szene)) || (zeigtZusatzuhr(m_von) && !zeigtZusatzuhr(m_szene));
    return jetzt - m_seit < (randGeht ? kHinaus : abgangsdauer(m_von, m_szene));
}

namespace {

// Wie weit das Hauptbild ist, wenn es abgelöst werden soll.
struct Hauptstand {
    double bild = -1; // ms seit Beginn des Auftritts; < 0 = steht fertig oder nicht ablösbar
    double ende = 0;  // so lange nach dem letzten Wechsel baut es sich auf
};

// `seit`: ms seit dem letzten Wechsel von `von` zu `jetzt`, `alt`: Stand, von dem er begann.
Hauptstand hauptstand(const Videoszene &von, const Videoszene &jetzt, const Videoszene &naechste, double alt, double seit)
{
    Hauptstand h;
    const bool wechsel = wechseltInhalt(von, jetzt), gleich = gleichesBild(von, jetzt), baustein = mitBaustein(jetzt);
    // Als Auftritt, oder als schon einmal abgelöster Auftritt, der weiterläuft
    // (mit neuem Inhalt, oder weil nur Tafel oder Uhr geschaltet wurden).
    const bool laeuftWeiter = alt >= 0 && (gleich || (wechsel && !baustein && gleicheStuecke(von, jetzt)));
    const double ganz = laeuftWeiter && wechsel ? std::max(auftrittsdauer(von), auftrittsdauer(jetzt)) : auftrittsdauer(jetzt);
    const Vorlagenlayout *l = layoutDer(jetzt);
    const bool eigen = l && std::any_of(l->elemente.begin(), l->elemente.end(), [](const Vorlagenelement &e) { return e.art != Elementart::Baustein; });
    if (eigen && !(wechseltInhalt(jetzt, naechste) && baustein && !gleichesBild(jetzt, naechste))) {
        if (!wechsel && !gleich)
            h.bild = seit - abgangsdauer(von, jetzt);
        else if (laeuftWeiter)
            h.bild = alt + seit;
        if (h.bild >= ganz)
            h.bild = -1;
    }
    double rest = 0;
    if (laeuftWeiter)
        rest = ganz - alt;
    else if (alt >= 0 && wechsel && !baustein)
        rest = restauftritt(von, jetzt, alt);
    h.ende = std::max(bilddauer(von, jetzt), rest);
    return h;
}

// Ebenso für Tafel oder kleine Uhr aus eigenen Elementen, die gerade auftritt.
double randstand(const Videoszene &von, const Videoszene &jetzt, Videobild art, double alt, double seit)
{
    const auto zeigt = [art](const Videoszene &s) { return art == kRandTafel ? zeigtEcke(s) : zeigtZusatzuhr(s); };
    if (!zeigt(jetzt))
        return -1;
    double x = -1;
    if (!zeigt(von))
        x = seit - abgangsdauer(von, jetzt);
    else if (randtausch(von, jetzt, art)) // die neue tritt erst nach dem Abgang der alten auf
        x = std::max(0.0, seit - kHinaus);
    else if (alt >= 0)
        x = alt + seit;
    const Videoszene r = randszene(jetzt, art);
    return r.form != Videoform::Leer && x >= 0 && x < auftrittsdauer(r) ? x : -1;
}

} // namespace

// Stand der laufenden Auftritte, von dem aus `naechste` sie ablösen kann; nichts gesetzt = nicht ablösbar.
// Nur für eigene Elemente: Die mitgelieferten Einblendungen bauen sich immer zu Ende auf, wie bisher.
Videostand Videoablauf::staende(const Videoszene &naechste, double jetzt) const
{
    const double seit = jetzt - m_seit;
    if (seit - abgangsdauer(m_von, m_szene) < 0)
        return {};
    const Hauptstand h = hauptstand(m_von, m_szene, naechste, m_stand.bild, seit);
    if (h.bild < 0 && seit < h.ende) // baut sich das Hauptbild noch auf und lässt sich nicht ablösen, wartet alles
        return {};
    Videostand st;
    st.bild = h.bild;
    st.tafel = randstand(m_von, m_szene, kRandTafel, m_stand.tafel, seit);
    st.uhr = randstand(m_von, m_szene, kRandUhr, m_stand.uhr, seit);
    return st;
}

double Videoablauf::dauer(bool nurAufbau) const
{
    double d = nurAufbau ? videoaufbauDauer(m_von, m_szene) : videouebergangDauer(m_von, m_szene);
    // Abgelöste Auftritte laufen zu Ende, wenn ihr Stück stehen bleibt.
    if (m_stand.bild >= 0 && wechseltInhalt(m_von, m_szene) && !mitBaustein(m_szene))
        d = std::max(d, restauftritt(m_von, m_szene, m_stand.bild));
    else if (m_stand.bild >= 0 && gleichesBild(m_von, m_szene))
        d = std::max(d, (nurAufbau ? aufbaudauer(m_szene) : auftrittsdauer(m_szene)) - m_stand.bild);
    const auto rand = [&](bool jetzt, Videobild art, double stand) {
        if (!jetzt || stand < 0)
            return;
        if (const Videoszene r = randszene(m_szene, art); r.form != Videoform::Leer)
            d = std::max(d, auftrittsdauer(r) - stand);
    };
    rand(zeigtEcke(m_szene), kRandTafel, m_stand.tafel);
    rand(zeigtZusatzuhr(m_szene), kRandUhr, m_stand.uhr);
    return d;
}

void Videoablauf::beginne(const Videoszene &s, double jetzt, const Videostand &stand)
{
    m_von = m_szene;
    m_szene = s;
    m_seit = jetzt;
    m_stand = stand;
    m_laeuft = dauer(false) > 0;
}

// Nach der Uhr, nicht nach Bildern: ein langsamer Rechner lässt Bilder aus,
// die Bewegung dauert trotzdem gleich lang.
bool Videoablauf::weiter(double jetzt)
{
    if (!m_laeuft)
        return false;
    const double ende = dauer(m_danach.has_value());
    // Die nächste Einblendung wartet den Aufbau ab, aber nicht beliebig: Ein langer Auftritt aus
    // eigenen Elementen hielte die Sendung sonst auf. Er wird dort abgelöst, wo er steht.
    // Ist alles weggenommen, wartet nur noch der Abgang des vorigen Bilds.
    const bool weg = m_danach && zeigtNichts(*m_danach) && !raeumtNoch(jetzt);
    const Videostand abStand = m_danach && (weg || jetzt - m_wartetSeit >= kGeduld) && jetzt - m_seit < ende ? staende(*m_danach, jetzt) : Videostand();
    if (jetzt - m_seit >= ende || weg || abStand.gesetzt()) {
        m_laeuft = false;
        if (m_danach) {
            const Videoszene naechste = *m_danach;
            m_danach.reset();
            beginne(naechste, jetzt, abStand);
        }
    }
    return true;
}

void Videoablauf::male(QPainter &p, const QRect &flaeche, const Videogestaltung &g, double jetzt) const
{
    if (m_laeuft)
        zeichneVideouebergang(p, flaeche, m_von, m_szene, jetzt - m_seit, g, m_stand);
    else
        zeichneVideoszene(p, flaeche, m_szene, g);
}

// Rahmen bei 3,5 % (Handlung) und 5 % (Grafik) je Seite, nach EBU R 95.
void zeichneSicherheitsraender(QPainter &p, const QRectF &r)
{
    for (const auto &[anteil, farbe] : {std::pair(0.035, QColor(255, 255, 255)), std::pair(0.05, QColor(255, 220, 0))}) {
        const double dx = r.width() * anteil, dy = r.height() * anteil, d = r.height() / 360.0;
        const QRectF a = r.adjusted(dx, dy, -dx, -dy);
        p.fillRect(QRectF(a.left(), a.top(), a.width(), d), farbe);
        p.fillRect(QRectF(a.left(), a.bottom() - d, a.width(), d), farbe);
        p.fillRect(QRectF(a.left(), a.top(), d, a.height()), farbe);
        p.fillRect(QRectF(a.right() - d, a.top(), d, a.height()), farbe);
    }
}

void zeichneTestbild(QPainter &p, const QRect &flaeche, qint64 bildNummer, double bilderJeSekunde, const QString &txt,
                     const Videogestaltung &g)
{
    if (flaeche.isEmpty())
        return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(flaeche, QColor(64, 64, 64));
    const double k = flaeche.height() / kHoehe;
    const double b = flaeche.width() / k;
    p.translate(flaeche.topLeft());
    p.scale(k, k);
    // Farbbalken 75 %.
    const QColor farben[] = {QColor(191, 191, 191), QColor(191, 191, 0), QColor(0, 191, 191), QColor(0, 191, 0),
                             QColor(191, 0, 191), QColor(191, 0, 0), QColor(0, 0, 191)};
    const double balkenB = b / 7;
    for (int i = 0; i < 7; ++i)
        p.fillRect(QRectF(std::round(i * balkenB), 0, std::ceil(balkenB) + 1, 440.0), farben[i]);
    // Graukeil in elf Stufen, daran Schwarz und Weiß mit den Nachbarwerten.
    for (int i = 0; i <= 10; ++i) {
        const int w = static_cast<int>(std::lround(i * 25.5));
        p.fillRect(QRectF(std::round(i * b / 11), 440.0, std::ceil(b / 11) + 1, 130.0), QColor(w, w, w));
    }
    const QRectF schwarz(kRand, 590.0, 400.0, 150.0), weiss(b - kRand - 400.0, 590.0, 400.0, 150.0);
    p.fillRect(schwarz, Qt::black);
    p.fillRect(schwarz.adjusted(150.0, 40.0, -150.0, -40.0), QColor(8, 8, 8));
    p.fillRect(weiss, Qt::white);
    p.fillRect(weiss.adjusted(150.0, 40.0, -150.0, -40.0), QColor(247, 247, 247));
    text(p, QRectF(kRand, 740.0, 400.0, 40.0), QStringLiteral("0 / 8"), schrift(28, true), Qt::white, Qt::AlignCenter);
    text(p, QRectF(b - kRand - 400.0, 740.0, 400.0, 40.0), QStringLiteral("255 / 247"), schrift(28, true), Qt::white, Qt::AlignCenter);
    // Key-Feld: hier muss das Kamerabild erscheinen.
    const QRectF loch(std::round(b / 2 - 300.0), 590.0, 600.0, 150.0);
    p.fillRect(loch.adjusted(-6.0, -6.0, 6.0, 6.0), Qt::white);
    if (g.hintergrund == Videohintergrund::Durchsichtig) {
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(loch, Qt::transparent);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    } else {
        p.fillRect(loch, g.hintergrund == Videohintergrund::Keyfarbe ? g.keyfarbe : QColor(0, 0, 0));
    }
    text(p, QRectF(loch.left(), 746.0, loch.width(), 36.0), QStringLiteral("Hier muss das Kamerabild durchscheinen"), schrift(26, true),
         Qt::white, Qt::AlignCenter);
    // Laufbalken: je Bild ein Schritt, in zwei Sekunden einmal quer. Ruckelt er, fehlen Bilder.
    p.fillRect(QRectF(0, 800.0, b, 60.0), Qt::black);
    const double schritte = std::max(1.0, 2.0 * bilderJeSekunde);
    p.fillRect(QRectF(std::round(std::fmod(static_cast<double>(bildNummer), schritte) / schritte * (b - 40.0)), 800.0, 40.0, 60.0), Qt::white);
    text(p, QRectF(kRand, 875.0, b - 2 * kRand, 70.0), txt, passend(schrift(52, true), txt, b - 2 * kRand, 28), Qt::white, Qt::AlignCenter);
    text(p, QRectF(kRand, 945.0, b - 2 * kRand, 44.0), QStringLiteral("Bild %1").arg(bildNummer % 1000000), schrift(34, false), Qt::white,
         Qt::AlignCenter);
    zeichneSicherheitsraender(p, QRectF(0, 0, b, kHoehe));
    p.restore();
}

void zeichneVideoszene(QPainter &p, const QRect &flaeche, const Videoszene &s, const Videogestaltung &g)
{
    zeichneVideouebergang(p, flaeche, s, s, 0, g);
}

namespace {

// Ereignisse bearbeiten, bis `fertig()` oder die Zeit um ist.
template <typename F>
bool warteBis(F &&fertig, int hoechstensMs = 4000)
{
    QElapsedTimer z;
    z.start();
    while (!fertig() && z.elapsed() < hoechstensMs)
        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 20);
    return fertig();
}

// Umschalten und Rückfall am Steuerfenster mit laufender Ausgabe. Öffnet das
// Ausgabefenster. Liefert die Zahl der Fehler.
int pruefeZeichenwege(QStringList *bericht)
{
    int fehler = 0;
    auto probe = [&](bool gut, const QString &name) {
        if (!gut)
            ++fehler;
        if (bericht)
            *bericht << (gut ? QStringLiteral("Zeichenwegprobe in Ordnung: %1") : QStringLiteral("FEHLER: Zeichenwegprobe %1")).arg(name);
    };
    // Einstellung des Benutzers und Schalter der Umgebung danach wiederherstellen.
    struct Merker {
        QString schluessel = QStringLiteral("video/zeichnenMit");
        QVariant alt = QSettings().value(schluessel);
        QByteArray umgebung = qgetenv("TANZTURNIER_VIDEO_GPU");
        ~Merker()
        {
            if (alt.isValid())
                QSettings().setValue(schluessel, alt);
            else
                QSettings().remove(schluessel);
            if (umgebung.isEmpty())
                qunsetenv("TANZTURNIER_VIDEO_GPU");
            else
                qputenv("TANZTURNIER_VIDEO_GPU", umgebung);
        }
    } merker;
    QSettings().remove(merker.schluessel);

    const Veranstaltung v = druckDemo();
    VideoSteuerung st(v);
    probe(st.zeichenweg() == Zeichenweg::Prozessor, QStringLiteral("Vorgabe ist der Prozessor"));
    st.setzeTurnier(0);
    st.setzeAusgabeAktiv(true);
    VideoAusgabe *a = st.ausgabe();
    st.waehle(Videobild::Tanz);
    st.sende();
    warteBis([&] { return !a->laeuft(); });
    // Was der Prozessor zeigt, muss dem Sendebild entsprechen, nie schwarz oder leer.
    auto zeigtSendung = [&] {
        const QImage ist = a->grab().toImage().convertToFormat(QImage::Format_RGB32);
        QImage soll(ist.size(), QImage::Format_RGB32);
        soll.setDevicePixelRatio(ist.devicePixelRatio());
        VideoAusgabe b;
        b.resize(a->size());
        Videogestaltung g; // Gestaltung wie im Steuerfenster gespeichert
        QSettings e;
        g.uhrZusatz = e.value(QStringLiteral("video/uhrZusatz"), false).toBool();
        g.keyfarbe = QColor(e.value(QStringLiteral("video/keyfarbe"), g.keyfarbe.name()).toString());
        g.hintergrund = static_cast<Videohintergrund>(e.value(QStringLiteral("video/hintergrund"), static_cast<int>(g.hintergrund)).toInt());
        g.bildPfad = e.value(QStringLiteral("video/bild")).toString();
        b.zeige(st.sendeszene(), g);
        b.render(&soll);
        return ist == soll && a->szene() == st.sendeszene();
    };
    probe(zeigtSendung(), QStringLiteral("Prozessor zeigt das Sendebild"));

    // Keine Grafikkarte: Wahl mitten in einer Bewegung, die Sendung läuft weiter.
    qputenv("TANZTURNIER_VIDEO_GPU", "aus");
    st.waehle(Videobild::Paar);
    st.sende();
    st.setzeZeichenweg(Zeichenweg::Grafikkarte);
    probe(st.zeichenweg() == Zeichenweg::Prozessor && a->zeichenweg() == Zeichenweg::Prozessor && !st.zeichenhinweis().isEmpty(),
          QStringLiteral("ohne Grafikkarte bleibt der Prozessor, das Steuerfenster meldet es"));
    probe(a->laeuft() && a->szene() == st.sendeszene(), QStringLiteral("und die laufende Bewegung geht weiter"));
    warteBis([&] { return !a->laeuft(); });
    probe(zeigtSendung(), QStringLiteral("und die Einblendung bleibt stehen"));
    probe(QSettings().value(merker.schluessel).toString() == QLatin1String("prozessor"),
          QStringLiteral("gespeichert bleibt der Prozessor"));

    // Mit Grafikkarte; hier genügt auch ein Software-Treiber.
    qputenv("TANZTURNIER_VIDEO_GPU", "software");
    st.waehle(Videobild::Tanz);
    st.sende();
    st.setzeZeichenweg(Zeichenweg::Grafikkarte);
    if (a->zeichenweg() != Zeichenweg::Grafikkarte) {
        if (bericht)
            *bericht << QStringLiteral("Zeichenwegprobe mit Grafikkarte übersprungen: %1").arg(st.zeichenhinweis());
        return fehler;
    }
    if (bericht)
        *bericht << QStringLiteral("Grafikkarte im Ausgabefenster: %1").arg(a->gpuflaeche()->name());
    auto gpuZeigt = [&] { return a->gpuflaeche() && a->gpuflaeche()->zeigtBild(); };
    probe(a->laeuft() && a->szene() == st.sendeszene() && st.zeichenhinweis().isEmpty(),
          QStringLiteral("Umschalten auf die Grafikkarte mitten in der Bewegung"));
    probe(QSettings().value(merker.schluessel).toString() == QLatin1String("grafikkarte"), QStringLiteral("Wahl gespeichert"));
    probe(warteBis(gpuZeigt), QStringLiteral("Grafikkarte zeigt Bilder"));
    probe(warteBis([&] { return !a->laeuft(); }) && a->szene() == st.sendeszene(),
          QStringLiteral("Bewegung kommt mit der Grafikkarte ans Ende"));
    const Videoszene tanz = st.sendeszene();
    st.waehle(Videobild::Paar);
    st.sende();
    st.waehle(Videobild::Pause);
    st.sende();
    probe(a->laeuft() && !(a->szene() == st.sendeszene()) && !(a->szene() == tanz), QStringLiteral("Warteschlange mit der Grafikkarte"));
    probe(warteBis([&] { return !a->laeuft(); }) && a->szene() == st.sendeszene(), QStringLiteral("und die nächste Einblendung folgt"));
    st.waehle(Videobild::Tanz);
    st.sende();
    st.setzeZeichenweg(Zeichenweg::Prozessor);
    probe(a->laeuft() && !a->gpuflaeche() && a->szene() == st.sendeszene(), QStringLiteral("zurück zum Prozessor mitten in der Bewegung"));
    warteBis([&] { return !a->laeuft(); });
    probe(zeigtSendung(), QStringLiteral("und das Sendebild stimmt"));

    // Gerät geht verloren, während ein Bild steht: niemand sendet etwas Neues.
    st.setzeZeichenweg(Zeichenweg::Grafikkarte);
    probe(warteBis(gpuZeigt), QStringLiteral("erneut auf die Grafikkarte"));
    warteBis([] { return false; }, 400); // bis kein Bild mehr aussteht
    // Die Fläche kann schon von selbst ausgefallen sein; das ist ein Fehler, kein Absturz.
    if (a->gpuflaeche()) {
        a->gpuflaeche()->simuliereAusfall();
        QElapsedTimer z;
        z.start();
        const bool bemerkt = warteBis([&] { return !a->gpuflaeche(); });
        probe(bemerkt, QStringLiteral("Ausfall bei stehendem Bild bemerkt nach %1 ms").arg(z.elapsed()));
        probe(st.zeichenweg() == Zeichenweg::Prozessor && !st.zeichenhinweis().isEmpty() && zeigtSendung(),
              QStringLiteral("Prozessor übernimmt dasselbe Bild, das Steuerfenster meldet es"));
    } else {
        probe(false, QStringLiteral("Grafikkarte vor dem simulierten Ausfall weggefallen: %1").arg(st.zeichenhinweis()));
    }

    // Esc kommt beim Kindfenster der Grafikkarte an und beendet trotzdem die Ausgabe.
    st.setzeZeichenweg(Zeichenweg::Grafikkarte);
    warteBis(gpuZeigt);
    if (a->gpuflaeche()) {
        a->setCursor(Qt::BlankCursor);
        probe(a->gpuflaeche()->cursor().shape() == Qt::BlankCursor, QStringLiteral("Mauszeiger bleibt mit der Grafikkarte verborgen"));
        // Auf Sendung fragt das Steuerfenster nach; die Probe antwortet mit „Beenden“.
        QTimer::singleShot(0, qApp, [] {
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *frage = qobject_cast<QMessageBox *>(w); frage && frage->isVisible())
                    for (QAbstractButton *k : frage->buttons())
                        if (frage->buttonRole(k) == QMessageBox::DestructiveRole)
                            k->click();
        });
        QKeyEvent druck(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(a->gpuflaeche(), &druck);
    }
    probe(!st.ausgabeAktiv(), QStringLiteral("Esc beendet die Ausgabe auch mit der Grafikkarte"));
    // Neu gestartete Ausgabe nimmt die gespeicherte Wahl.
    st.setzeAusgabeAktiv(true);
    probe(st.ausgabe() && st.ausgabe()->gpuflaeche(), QStringLiteral("neu gestartete Ausgabe nutzt die gespeicherte Wahl"));
    st.setzeAusgabeAktiv(false);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return fehler;
}

} // namespace

QStringList messeVideowege(int *fehler)
{
    QStringList bericht;
    *fehler = pruefeZeichenwege(&bericht);
    const Veranstaltung v = druckDemo();
    const Videogestaltung g;
    QList<Videoszene> folge;
    for (const Videobild b : {Videobild::Ergebnis, Videobild::Wertung, Videobild::Siegerehrung, Videobild::Nichts}) {
        Videowahl w;
        w.turnier = 0;
        w.runde = static_cast<int>(v.turniere.at(0).runden.size()) - 1;
        w.bild = b;
        folge << baueVideoszene(v, w);
    }
    for (const QSize &groesse : {QSize(1920, 1080), QSize(3840, 2160)})
        for (const Zeichenweg weg : {Zeichenweg::Prozessor, Zeichenweg::Grafikkarte}) {
            const QString kopf = QStringLiteral("%1 %2×%3")
                                     .arg(weg == Zeichenweg::Prozessor ? QStringLiteral("Prozessor") : QStringLiteral("Grafikkarte"))
                                     .arg(groesse.width())
                                     .arg(groesse.height());
            VideoAusgabe a;
            a.setWindowFlag(Qt::FramelessWindowHint);
            a.setzeBewegt(true);
            a.resize((QSizeF(groesse) / a.devicePixelRatio()).toSize());
            a.show();
            QString grund;
            if (!a.setzeZeichenweg(weg, &grund)) {
                bericht << QStringLiteral("%1: übersprungen, %2").arg(kopf, grund);
                continue;
            }
            a.zeige(Videoszene(), g);
            warteBis([&] { return !a.gpuflaeche() || a.gpuflaeche()->zeigtBild(); });
            const double bildMs = 1000.0 / a.screen()->refreshRate();
            int bilder = 0, ausgelassen = 0;
            double zeichnen = 0, zeichnenMax = 0, luecke = 0;
            for (int runde = 0; runde < 3; ++runde)
                for (const Videoszene &s : folge) {
                    Videomessung m;
                    a.setzeMessung(&m);
                    a.zeige(s, g);
                    warteBis([&] { return !a.laeuft(); });
                    a.setzeMessung(nullptr);
                    for (const qint64 ns : m.zeichnenNs) {
                        const double ms = static_cast<double>(ns) / 1e6;
                        zeichnen += ms;
                        zeichnenMax = std::max(zeichnenMax, ms);
                    }
                    bilder += static_cast<int>(m.zeichnenNs.size());
                    for (qsizetype i = 1; i < m.fertigNs.size(); ++i) {
                        const double ms = static_cast<double>(m.fertigNs.at(i) - m.fertigNs.at(i - 1)) / 1e6;
                        luecke = std::max(luecke, ms);
                        ausgelassen += std::max(0, static_cast<int>(std::lround(ms / bildMs)) - 1);
                    }
                }
            const bool gewechselt = a.zeichenweg() != weg;
            if (gewechselt)
                ++*fehler;
            bericht << QStringLiteral("%1 (%2 Hz): %3 Bilder, Zeichnen im Mittel %4 ms, höchstens %5 ms, ausgelassen %6 (%7 %), längste Lücke %8 ms%9")
                           .arg(kopf)
                           .arg(a.screen()->refreshRate(), 0, 'f', 0)
                           .arg(bilder)
                           .arg(zeichnen / std::max(1, bilder), 0, 'f', 1)
                           .arg(zeichnenMax, 0, 'f', 1)
                           .arg(ausgelassen)
                           .arg(100.0 * ausgelassen / std::max(1, ausgelassen + bilder), 0, 'f', 0)
                           .arg(luecke, 0, 'f', 0)
                           .arg(gewechselt ? QStringLiteral(" – FEHLER: unterwegs auf den Prozessor zurückgefallen") : QString());
        }
    return bericht;
}

QStringList spaltenkopfZeilen(const QString &t)
{
    const qsizetype strich = t.lastIndexOf(QLatin1Char('-'));
    if (t.size() > 10 && strich > 0)
        return {t.first(strich + 1), t.sliced(strich + 1)}; // „Cha-Cha-“ „Cha“
    const QStringList worte = t.split(QLatin1Char(' '));
    if (worte.size() <= 2)
        return worte;
    // Mehr als zwei Zeilen passen nicht in den Kopf („Cha Cha Cha“): dort teilen, wo die längere Zeile am kürzesten wird.
    QStringList beste;
    qsizetype laenge = t.size() + 1;
    for (qsizetype i = 1; i < worte.size(); ++i) {
        const QStringList zeilen{worte.first(i).join(u' '), worte.sliced(i).join(u' ')};
        if (const qsizetype n = std::max(zeilen[0].size(), zeilen[1].size()); n < laenge) {
            laenge = n;
            beste = zeilen;
        }
    }
    return beste;
}

QList<Zeichenteil> zeichenliste(const Videoszene &s, const Videogestaltung &g)
{
    QList<Zeichenteil> liste;
    QImage bild(960, 540, QImage::Format_ARGB32_Premultiplied);
    Videogestaltung durch = g;
    durch.hintergrund = Videohintergrund::Durchsichtig;
    QPainter p(&bild);
    const auto ende = qScopeGuard([] { mitschrift = nullptr; });
    mitschrift = &liste;
    zeichneVideoszene(p, bild.rect(), s, durch);
    return liste;
}

QStringList nimmGekuerzteTexte()
{
    const QMutexLocker halt(&gekuerztSperre);
    return std::exchange(gekuerztZuletzt, {});
}

int schreibeVideoBeispiele(const QString &ordner, QStringList *bericht)
{
    const Veranstaltung v = druckDemo();
    QDir().mkpath(ordner);
    const QDir dir(ordner);
    int fehler = 0;
    const Videogestaltung gestaltung; // Vorgabe: Key-Farbe
    auto melde = [bericht](const QString &z) {
        if (bericht)
            *bericht << z;
    };
    auto schreibe = [&](const Veranstaltung &quelle, const Videowahl &w, const QString &datei) {
        const Videoszene s = baueVideoszene(quelle, w);
        QImage bild(1920, 1080, QImage::Format_RGB32);
        {
            QPainter p(&bild);
            zeichneVideoszene(p, bild.rect(), s, gestaltung);
        }
        if (!bild.save(dir.filePath(datei))) {
            ++fehler;
            melde(QStringLiteral("FEHLER: %1 nicht geschrieben").arg(datei));
            return;
        }
        if (s.form == Videoform::Leer)
            melde(QStringLiteral("%1: leer – %2").arg(datei,
                                                       s.hinweis.isEmpty() ? QStringLiteral("nur Hintergrund")
                                                                           : s.hinweis));
        else
            melde(QStringLiteral("%1").arg(datei));
    };

    const Turnier &t = v.turniere.at(0);
    const int vorrunde = 0;
    const int endrunde = static_cast<int>(t.runden.size()) - 1;
    Videowahl basis;
    basis.turnier = 0;
    basis.runde = endrunde;

    int nr = 1;
    auto bild = [&](Videobild b, auto &&einstellen, const QString &zusatz = QString()) {
        Videowahl w = basis;
        w.bild = b;
        einstellen(w);
        schreibe(v, w, dateiName(nr++, b, zusatz));
    };
    const auto nichts = [](Videowahl &) {};
    bild(Videobild::Nichts, nichts);
    bild(Videobild::Tanz, [](Videowahl &w) { w.tanz = 0; });
    bild(Videobild::Paar, [&](Videowahl &w) {
        w.startnummer = t.runden.at(static_cast<std::size_t>(endrunde)).startnummern.at(0);
    });
    bild(Videobild::Offizieller, [&](Videowahl &w) {
        w.offizieller = t.rollen.turnierleiterId > 0 ? t.rollen.turnierleiterId
            : v.funktionaere.empty()                 ? 0
                                                     : v.funktionaere.front().id;
    }, QStringLiteral("funktionaer"));
    bild(Videobild::Offizieller, [&](Videowahl &w) {
        const auto &wr = effektiveWertungsrichter(t, t.runden.at(static_cast<std::size_t>(endrunde)));
        w.offizieller = wr.empty() ? 0 : -wr.front();
    }, QStringLiteral("wertungsrichter"));
    bild(Videobild::Einteilung, [&](Videowahl &w) { w.runde = vorrunde; w.tanz = 0; w.gruppe = 0; });
    bild(Videobild::Qualifizierte, [&](Videowahl &w) { w.runde = vorrunde; });
    bild(Videobild::Ausgeschiedene, [&](Videowahl &w) { w.runde = vorrunde; });
    bild(Videobild::Ergebnis, [](Videowahl &w) { w.seite = 0; });
    bild(Videobild::Siegerehrung, [](Videowahl &w) { w.platz = 0; });
    bild(Videobild::Pause, nichts);
    bild(Videobild::Infotext, [&](Videowahl &w) {
        w.text1 = QStringLiteral("Herzlich willkommen");
        w.text2 = QString::fromStdString(v.titel);
    });
    bild(Videobild::Uhr, nichts);
    bild(Videobild::Wertung, nichts);
    bild(Videobild::Pause, [&](Videowahl &w) {
        w.pauseBis = QTime(15, 30);
        w.jetzt = QDateTime(QDate(2026, 12, 19), QTime(15, 10));
        w.pauseMit = QStringLiteral("Hauptgruppe C Standard · Endrunde");
    }, QStringLiteral("weiter"));
    bild(Videobild::Eroeffnung, nichts);
    bild(Videobild::Wertungsgericht, nichts);
    bild(Videobild::Podest, nichts);
    // Zwischenstand: dieselbe Endrunde, der letzte Tanz ist noch offen.
    {
        Veranstaltung offen = v;
        Runde &er = offen.turniere[0].runden.back();
        for (auto &zeile : er.wertungen.back())
            for (int &x : zeile)
                x = 0;
        Videowahl w = basis;
        w.bild = Videobild::Zwischenstand;
        schreibe(offen, w, dateiName(nr++, w.bild));
        const Videoszene s = baueVideoszene(offen, w);
        const auto taenze = static_cast<qsizetype>(er.wertungen.size());
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Zwischenstandprobe in Ordnung: %1") : QStringLiteral("FEHLER: Zwischenstandprobe %1")).arg(name));
        };
        probe(s.form == Videoform::Liste && s.spalten.size() == taenze - 1 + (s.summenspalte ? 1 : 0),
              QStringLiteral("zeigt nur die gewerteten Tänze"));
        // Ergebnis nach Tanz: die Plätze eines Tanzes, unabhängig vom Stand der übrigen.
        {
            w.bild = Videobild::Tanzpunkte;
            w.tanz = 0;
            schreibe(offen, w, dateiName(nr++, w.bild));
            const Videoszene erster = baueVideoszene(offen, w);
            const Endrundenauswertung e = werteEndrundeImTurnier(v.turniere[0], v.turniere[0].runden.back());
            bool stimmt = erster.form == Videoform::Liste && erster.zeilen.size() == static_cast<qsizetype>(er.startnummern.size());
            for (const Videozeile &z : erster.zeilen) {
                const auto i = std::find(er.startnummern.begin(), er.startnummern.end(), z.nummer.toInt()) - er.startnummern.begin();
                const std::vector<double> &p = e.ergebnis.tanzplaetze.at(0);
                stimmt = stimmt && z.rang == 1 + std::count_if(p.begin(), p.end(), [&](double x) { return x < p.at(static_cast<std::size_t>(i)); });
            }
            probe(stimmt, QStringLiteral("Ergebnis nach Tanz: Plätze wie in der Auswertung"));
            w.tanz = static_cast<int>(taenze) - 1;
            probe(baueVideoszene(offen, w).form == Videoform::Leer && baueVideoszene(v, w).form == Videoform::Liste,
                  QStringLiteral("Ergebnis nach Tanz erst, wenn der Tanz gewertet ist, auch für den letzten"));
            // Drei Wertungsrichter, die drei Paare reihum setzen: Sie teilen die Plätze 1 bis 3.
            Veranstaltung gleich = offen;
            Runde &gr = gleich.turniere[0].runden.back();
            std::vector<int> drei = effektiveWertungsrichter(gleich.turniere[0], gr);
            drei.resize(3);
            gr.wertungsrichterIds = drei;
            for (auto &tanz : gr.wertungen)
                for (std::size_t i = 0; i < tanz.size(); ++i) {
                    tanz[i].resize(3);
                    for (std::size_t x = 0; x < 3; ++x)
                        tanz[i][x] = static_cast<int>(i < 3 ? (i + x) % 3 : i) + 1;
                }
            w.tanz = 0;
            const Videoszene g = baueVideoszene(gleich, w);
            probe(g.zeilen.size() > 2 && g.zeilen.at(0).links == g.zeilen.at(2).links && g.zeilen.at(2).links == QStringLiteral("1.–3.") && g.zeilen.at(2).rang == 1,
                  QStringLiteral("Ergebnis nach Tanz: geteilte Plätze (%1)").arg(g.zeilen.value(0).links));
            Rundenausfall dq;
            dq.startnummer = er.startnummern.back();
            dq.art = Ausfallart::Disqualifikation;
            gr.ausfaelle.push_back(dq);
            const Videoszene d = baueVideoszene(gleich, w);
            probe(d.form == Videoform::Liste && d.zeilen.last().nummer.toInt() == dq.startnummer && d.zeilen.last().links == QStringLiteral("–"),
                  QStringLiteral("Ergebnis nach Tanz: disqualifiziertes Paar ohne Platz am Ende"));
        }
        w.bild = Videobild::Wertung;
        probe(baueVideoszene(offen, w).form == Videoform::Leer, QStringLiteral("die Wertung bleibt gesperrt"));
        w.bild = Videobild::Podest;
        probe(baueVideoszene(offen, w).form == Videoform::Leer, QStringLiteral("das Podest bleibt gesperrt"));
        er.wertungen[0][0][0] = 0;
        w.bild = Videobild::Zwischenstand;
        probe(baueVideoszene(offen, w).form == Videoform::Leer, QStringLiteral("ein unvollständiger erster Tanz zeigt nichts"));
        probe(baueVideoszene(v, w).form == Videoform::Leer, QStringLiteral("nach dem letzten Tanz verweist er auf die Wertung"));
    }
    {
        // Zeitplan: auf Fläche A Show, Turniere mit Vorrunde und Siegerehrung, Pause; der erste
        // Block läuft 12 Minuten verspätet. Fläche B nur, damit die Fläche dabeisteht.
        Veranstaltung plan = v;
        const std::string tag = "2027-03-13";
        for (Turnier &x : plan.turniere) {
            x.datum = tag;
            x.uhrzeit.clear();
            if (!x.runden.empty()) { // erste Runde ausgelost, noch nicht getanzt
                x.runden.resize(1);
                x.runden.front().wertungen.clear();
                x.runden.front().erfassteZettel.clear();
                x.runden.front().istzeiten.clear();
                x.runden.front().beendet.clear();
            }
            x.ablauf = {};
        }
        plan.flaechen.resize(2);
        plan.flaechen[0].id = 1;
        plan.flaechen[0].kuerzel = "A";
        plan.flaechen[1].id = 2;
        plan.flaechen[1].kuerzel = "B";
        Zeitplanposition show;
        show.art = Positionsart::FreierBlock;
        show.titel = "Show";
        show.dauer = 900;
        const int erster = fuegePositionEin(plan, show, tag, 1, 0);
        for (const Turnier &x : std::vector<Turnier>(plan.turniere))
            planeTurnierEin(plan, x.id, tag, 1);
        show.titel = "Pause";
        fuegePositionEin(plan, show, tag, 1, 0);
        fuegePositionEin(plan, show, tag, 2, 0);
        zeitplantag(plan.zeitplan, tag, 1).beginn = "14:00";
        Videowahl w = basis;
        w.jetzt = QDateTime(QDate(2027, 3, 13), QTime(14, 20));
        w.bild = Videobild::Zeitplan;
        const Videoszene entwurf = baueVideoszene(plan, w);
        veroeffentlicheZeitplan(plan, "2027-03-01T12:00:00");
        startePosition(plan, erster, tag + "T14:12:00");
        const Videoszene s = baueVideoszene(plan, w);
        schreibe(plan, w, dateiName(nr++, w.bild));
        w.seite = 99;
        const bool ohneSeite = baueVideoszene(plan, w).form == Videoform::Leer;
        w.seite = 0;
        w.bild = Videobild::AlsNaechstes;
        const Videoszene n = baueVideoszene(plan, w);
        schreibe(plan, w, dateiName(nr++, w.bild));
        const bool ok = entwurf.form == Videoform::Leer && s.form == Videoform::Liste && s.zeilen.size() > 1
                        && s.zeilen.first().links == QStringLiteral("Jetzt") && s.zeilen.first().mitte == QStringLiteral("Show")
                        && ohneSeite && n.form == Videoform::Bauchbinde && n.kennung == QStringLiteral("14:27")
                        && n.kennung == s.zeilen.at(1).links && n.untertitel.startsWith(QStringLiteral("Als Nächstes"));
        fehler += ok ? 0 : 1;
        melde(ok ? QStringLiteral("Zeitplan: Entwurf bleibt leer, laufender Block zuerst, nächster Block mit voraussichtlicher Zeit")
                 : QStringLiteral("FEHLER: Zeitplan-Einblendungen, als Nächstes %1").arg(n.kennung));
    }

    // Absolute Wertung: Finale mit erfundenen Punkten, Kiss and Cry und Punkte je Tanz.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("AJS-Probe in Ordnung: %1") : QStringLiteral("FEHLER: AJS-Probe %1")).arg(name));
        };
        meldeMitgelieferteRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        Veranstaltung a = v;
        Turnier &at = a.turniere[0];
        at.wertungsrichterIds.clear();
        for (int i = 0; i < 10; ++i) {
            Wertungsrichter x;
            x.id = 9000 + i;
            x.kennung = std::string(1, static_cast<char>('A' + i));
            a.wertungsrichter.push_back(x);
            at.wertungsrichterIds.push_back(x.id);
        }
        const int ri = static_cast<int>(at.runden.size()) - 1;
        // Zehn Tänze, neun gewertet: der engste Zwischenstand.
        {
            Veranstaltung zehn = a;
            Turnier &zt = zehn.turniere[0];
            Runde &zr = zt.runden.back();
            zt.taenze = zr.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep",
                                     "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
            zr.wertungen.clear();
            zr.erfassteZettel.clear();
            zr.wertungsrichterIds.clear();
            std::string f;
            if (wdsf && stelleRundeAufAjsUm(zt, ri, *wdsf, &f, "3.0")) {
                zr.ajs.toleranz = 120;
                for (int d = 0; d < 9; ++d)
                    for (std::size_t i = 0; i < zr.startnummern.size(); ++i)
                        for (int id : zt.wertungsrichterIds)
                            setzeAjsWertung(zr.ajs, d, zr.startnummern[i], id, 925 - static_cast<int>(i) * 25, 900 - static_cast<int>(i) * 25);
            }
            Videowahl w = basis;
            w.bild = Videobild::Zwischenstand;
            w.runde = ri;
            const int vorher = gekuerzteTexte;
            const Videoszene vorn = baueVideoszene(zehn, w);
            schreibe(zehn, w, QStringLiteral("ajs-zehn-zwischenstand-1.png"));
            w.seite = 1;
            const Videoszene hinten = baueVideoszene(zehn, w);
            schreibe(zehn, w, QStringLiteral("ajs-zehn-zwischenstand-2.png"));
            probe(vorn.spalten.size() == 6 && hinten.spalten.size() == 5 && vorn.seiten == 2 && gekuerzteTexte == vorher
                      && vorn.zeilen.first().werte.last() == hinten.zeilen.first().werte.last(),
                  QStringLiteral("Zwischenstand nach neun von zehn Tänzen auf zwei Seiten, keine Zahl gekürzt"));
        }
        Runde &er = at.runden.back();
        er.wertungen.clear();
        er.erfassteZettel.clear();
        er.wertungsrichterIds.clear();
        std::string grund;
        const bool um = wdsf && stelleRundeAufAjsUm(at, ri, *wdsf, &grund, "3.0");
        probe(um, QStringLiteral("Endrunde auf absolute Wertung umgestellt %1").arg(QString::fromStdString(grund)));
        if (um) {
            er.ajs.toleranz = 120;
            const int nt = static_cast<int>(effektiveTaenze(at, er).size());
            auto werte = [&](int tanz, std::size_t paar) {
                for (std::size_t w = 0; w < at.wertungsrichterIds.size(); ++w) {
                    const int wert = 925 - static_cast<int>(paar) * 25 + (static_cast<int>(w + paar) + tanz) % 3 * 25;
                    setzeAjsWertung(er.ajs, tanz, er.startnummern[paar], at.wertungsrichterIds[w], wert, wert - 25);
                }
            };
            // Tanz 1 ganz, im zweiten bisher nur drei Paare.
            for (std::size_t i = 0; i < er.startnummern.size(); ++i)
                werte(0, i);
            for (std::size_t i = 0; i < 3; ++i)
                werte(1, i);
            Videowahl w = basis;
            w.bild = Videobild::KissAndCry;
            w.tanz = 1;
            w.startnummer = er.startnummern[1];
            const Videoszene erste = baueVideoszene(a, w);
            probe(erste.form == Videoform::Punkte && erste.zeilen.first().rechts.isEmpty() && erste.zeilen.last().rechts.isEmpty(),
                  QStringLiteral("Kiss and Cry beginnt mit dem Namen, alle Felder verdeckt"));
            schreibe(a, w, QStringLiteral("ajs-kiss-1-name.png"));
            w.seite = 2;
            schreibe(a, w, QStringLiteral("ajs-kiss-2-kategorien.png"));
            const Videoszene mitte = baueVideoszene(a, w);
            w.seite = erste.seiten - 1;
            schreibe(a, w, QStringLiteral("ajs-kiss-3-platz.png"));
            const Videoszene letzte = baueVideoszene(a, w);
            probe(letzte.zeilen.last().rechtsUnten == QStringLiteral("von 3") && letzte.zeilen.last().rang > 0,
                  QStringLiteral("der Platz zählt nur die schon gewerteten Paare (%1 %2)").arg(letzte.zeilen.last().rechts, letzte.zeilen.last().rechtsUnten));
            // Die Felder ergeben zusammen die Tanzsumme; der erste Tanz zählt nicht mit.
            auto zahl = [](QString x) { return x.replace(QLatin1Char(','), QString()).replace(QStringLiteral("−"), QStringLiteral("-")).toInt(); };
            int summe = 0;
            for (qsizetype i = 0; i < letzte.zeilen.size() - 2; ++i)
                summe += zahl(letzte.zeilen.at(i).rechts);
            probe(letzte.zeilen.size() == 6 && summe == zahl(letzte.zeilen.at(4).rechts),
                  QStringLiteral("Die Kategorien ergeben die Punkte des Tanzes"));
            {
                QImage bogen(1920, 4 * 270, QImage::Format_RGB32);
                QPainter p(&bogen);
                for (int i = 0; i < 12; ++i) {
                    QImage b(1920, 1080, QImage::Format_RGB32);
                    {
                        QPainter q(&b);
                        const Videoszene &von = i < 6 ? Videoszene() : mitte;
                        Videowahl n = w;
                        n.seite = i < 6 ? 0 : 3;
                        zeichneVideouebergang(q, b.rect(), von, baueVideoszene(a, n), i < 6 ? i * 160.0 : (i - 6) * 80.0, gestaltung);
                    }
                    p.drawImage(QRect(i % 4 * 480, i / 4 * 270, 480, 270), b.scaled(480, 270, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
                }
                p.end();
                bogen.save(dir.filePath(QStringLiteral("bewegung-ajs-kiss.png")));
            }
            w.seite = 0;
            w.startnummer = er.startnummern[4];
            probe(baueVideoszene(a, w).form == Videoform::Leer, QStringLiteral("ohne vollständige Wertungen erscheint nichts"));
            w.bild = Videobild::Tanzpunkte;
            probe(baueVideoszene(a, w).form == Videoform::Leer, QStringLiteral("AJS: Ergebnis nach Tanz erst, wenn alle Paare gewertet sind"));
            w.tanz = 0;
            probe(baueVideoszene(a, w).form == Videoform::Liste, QStringLiteral("Punkte im ersten Tanz"));
            w.bild = Videobild::Wertung;
            probe(baueVideoszene(a, w).form == Videoform::Leer, QStringLiteral("die Wertung bleibt bis zum Ende gesperrt"));

            // Steuerfenster: Jedes „Auf Sendung“ deckt ein Feld auf; der Platz bleibt stehen, wenn das nächste Paar dazukommt.
            {
                VideoSteuerung st(a);
                st.setzeTurnier(0);
                while (st.wahl().runde < ri) {
                    const int vor = st.wahl().runde;
                    st.blaettere(QStringLiteral("runde"), 1);
                    if (st.wahl().runde == vor)
                        break;
                }
                while (st.wahl().tanz < 1)
                    st.blaettere(QStringLiteral("tanz"), 1);
                for (int i = 0; i < 20 && st.wahl().startnummer != er.startnummern[1]; ++i)
                    st.blaettere(QStringLiteral("paar"), i < 10 ? -1 : 1);
                st.waehle(Videobild::KissAndCry);
                QList<int> offen;
                for (int i = 0; i < letzte.seiten; ++i) {
                    st.sende();
                    offen << static_cast<int>(std::count_if(st.sendeszene().zeilen.begin(), st.sendeszene().zeilen.end(),
                                                            [](const Videozeile &z) { return !z.rechts.isEmpty(); }));
                }
                bool reihe = offen.size() == letzte.seiten;
                for (int i = 0; reihe && i < offen.size(); ++i)
                    reihe = offen.at(i) == i;
                probe(reihe && st.sendeszene() == letzte, QStringLiteral("jedes „Auf Sendung“ deckt genau ein Feld auf"));
                werte(1, 3);
                st.aktualisiere();
                probe(st.sendeszene() == letzte, QStringLiteral("das nächste Paar ändert die stehende Tafel nicht"));
                setzeAjsAbzug(er.ajs, 1, er.startnummern[1], 1000);
                st.aktualisiere();
                probe(st.sendeszene().form == Videoform::Leer, QStringLiteral("geänderte Punkte nehmen die Tafel weg"));
                setzeAjsAbzug(er.ajs, 1, er.startnummern[1], 0);
                st.blaettere(QStringLiteral("paar"), 1);
                probe(st.wahl().seite == 0, QStringLiteral("das nächste Paar beginnt wieder verdeckt"));
            }
            for (int d = 1; d < nt; ++d)
                for (std::size_t i = 0; i < er.startnummern.size(); ++i)
                    werte(d, i);
            w.bild = Videobild::Tanzpunkte;
            w.tanz = 1;
            schreibe(a, w, QStringLiteral("ajs-punkte-im-tanz.png"));
            w.bild = Videobild::Wertung;
            schreibe(a, w, QStringLiteral("ajs-wertung.png"));
            probe(baueVideoszene(a, w).form == Videoform::Liste, QStringLiteral("Wertung mit Punkten je Tanz nach dem letzten Tanz"));
        }
    }

    // Übliche Turniernamen: Die Zeile über Sieger, Paar und Punkten bleibt ganz.
    {
        const int vorher = gekuerzteTexte;
        int anzahl = 0;
        QImage b(1920, 1080, QImage::Format_RGB32);
        for (const QString &gruppe : {QStringLiteral("Kinder"), QStringLiteral("Junioren I"), QStringLiteral("Junioren II"), QStringLiteral("Jugend"),
                                      QStringLiteral("Hauptgruppe"), QStringLiteral("Hauptgruppe II"), QStringLiteral("Senioren I"),
                                      QStringLiteral("Senioren III"), QStringLiteral("Adult")})
            for (const QString &klasse : {QStringLiteral("D"), QStringLiteral("C"), QStringLiteral("B"), QStringLiteral("A"), QStringLiteral("S")})
                for (const QString &art : {QStringLiteral("Standard"), QStringLiteral("Latein"), QStringLiteral("Kombination")}) {
                    const QString titel = gruppe + QLatin1Char(' ') + klasse + QLatin1Char(' ') + art;
                    Videoszene s;
                    s.form = Videoform::Bauchbinde;
                    s.kennung = QStringLiteral("1.");
                    s.rang = 1;
                    s.titel = QStringLiteral("Felix Brandner / Sophie Lorenz");
                    s.untertitel = QStringLiteral("TC Rot-Weiß Beispielhausen");
                    s.oberzeile = QStringLiteral("Sieger · ") + titel;
                    s.sieger = true;
                    Videoszene paar = s;
                    paar.sieger = false;
                    paar.rang = 0;
                    paar.oberzeile = titel + QStringLiteral(" · Endrunde");
                    Videoszene punkte = paar;
                    punkte.form = Videoform::Punkte;
                    punkte.oberzeile += QStringLiteral(" · Tango, Tanz 2 von 5");
                    for (const Videoszene &x : {s, paar, punkte}) {
                        QPainter p(&b);
                        zeichneVideoszene(p, b.rect(), x, gestaltung);
                        ++anzahl;
                    }
                }
        const int gekuerzt = gekuerzteTexte - vorher;
        fehler += gekuerzt ? 1 : 0;
        melde(gekuerzt ? QStringLiteral("FEHLER: Titelprobe, %1 von %2 Einblendungen gekürzt").arg(gekuerzt).arg(anzahl)
                       : QStringLiteral("Titelprobe in Ordnung: %1 Einblendungen, keine Zeile gekürzt").arg(anzahl));
    }

    // Langtext-Probe: erfundene lange Namen und ein geteilter Platz.
    {
        Veranstaltung lang = v;
        Turnier &lt = lang.turniere[0];
        const int probeNr = lt.runden.at(static_cast<std::size_t>(endrunde)).startnummern.at(0);
        for (Starter &st : lang.starter)
            if (const Meldung *m = meldungVon(lt, st.id); m && m->startnummer == probeNr) {
                st.partner.vorname = "Maximilian-Alexander";
                st.partner.nachname = "von Hohenberg-Schwarzenfeld";
                st.partnerin.vorname = "Annemarie-Charlotte";
                st.partnerin.nachname = "Müller-Lüdenscheidt";
                st.verein.name = "Tanzsportgemeinschaft Blau-Weiß-Rot Beispielstadt-Nord e. V.";
            }
        Videowahl w = basis;
        w.bild = Videobild::Paar;
        w.startnummer = probeNr;
        schreibe(lang, w, QStringLiteral("lang-paar.png"));
        w.bild = Videobild::Ergebnis;
        w.seite = 0;
        schreibe(lang, w, QStringLiteral("lang-ergebnis.png"));
        // Zehn Tänze, lange Namen, Flaggen: engster Fall der Wertungstafel.
        lt.zulassung = "WDSF Open";
        Runde &er = lt.runden.back();
        lt.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep",
                     "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
        er.taenze = lt.taenze;
        const std::vector<TanzWertungen> fuenf = er.wertungen;
        for (std::size_t i = 0; er.wertungen.size() < lt.taenze.size() && !fuenf.empty(); ++i)
            er.wertungen.push_back(fuenf[i % fuenf.size()]);
        for (Starter &st : lang.starter)
            st.verein.nation = "ITA";
        w.bild = Videobild::Wertung;
        schreibe(lang, w, QStringLiteral("lang-wertung.png"));
        // Zwei Seiten mit je fünf ausgeschriebenen Tänzen und der Summe.
        const Videoszene vorn = baueVideoszene(lang, w);
        w.seite = 1;
        const Videoszene hinten = baueVideoszene(lang, w);
        schreibe(lang, w, QStringLiteral("lang-wertung-2.png"));
        if (vorn.spalten.size() != 6 || hinten.spalten.size() != 6 || vorn.seiten % 2 != 0 || hinten.spalten.first() != QStringLiteral("Samba")
            || vorn.zeilen.first().werte.last() != hinten.zeilen.first().werte.last()) {
            ++fehler;
            melde(QStringLiteral("FEHLER: Wertungsprobe zehn Tänze (%1)").arg(vorn.hinweis));
        }
    }
    // Wertung: Spalten und Summe gegen die Auswertung des Kerns, Plätze wie im Ergebnis.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Wertungsprobe in Ordnung: %1") : QStringLiteral("FEHLER: Wertungsprobe %1")).arg(name));
        };
        Videowahl w = basis;
        w.bild = Videobild::Wertung;
        const Videoszene s = baueVideoszene(v, w);
        w.bild = Videobild::Ergebnis;
        Videoszene e = baueVideoszene(v, w);
        for (w.seite = 1; w.seite < e.seiten; ++w.seite)
            e.zeilen += baueVideoszene(v, w).zeilen;
        w.seite = 0;
        bool summen = !s.zeilen.isEmpty();
        bool plaetze = s.zeilen.size() <= e.zeilen.size();
        for (qsizetype i = 0; i < s.zeilen.size(); ++i) {
            const QStringList &x = s.zeilen.at(i).werte;
            double summe = 0;
            for (qsizetype k = 0; k + 1 < x.size(); ++k)
                summe += QString(x.at(k)).replace(QLatin1Char(','), QLatin1Char('.')).toDouble();
            summen = summen && x.size() == s.spalten.size()
                && summe == QString(x.last()).replace(QLatin1Char(','), QLatin1Char('.')).toDouble();
            plaetze = plaetze && s.zeilen.at(i).links == e.zeilen.at(i).links && s.zeilen.at(i).mitte == e.zeilen.at(i).mitte;
        }
        probe(summen, QStringLiteral("Tanzplätze ergeben die Summe"));
        probe(plaetze, QStringLiteral("Plätze und Reihenfolge wie im Ergebnis"));
        w.bild = Videobild::Wertung;
        w.runde = vorrunde;
        probe(baueVideoszene(v, w) == s, QStringLiteral("bei gewählter Vorrunde erscheint die Endrunde"));
        // Disqualifikation in der Endrunde: ohne Platz am Ende, wie im Ergebnis.
        Veranstaltung dq = v;
        Runde &er = dq.turniere[0].runden.back();
        Rundenausfall a;
        a.startnummer = er.startnummern.at(0);
        a.art = Ausfallart::Disqualifikation;
        er.ausfaelle.push_back(a);
        // Die übrigen Paare auf 1…n-1 werten, das disqualifizierte auf n.
        for (TanzWertungen &tanz : er.wertungen)
            for (std::size_t k = 0; k < tanz.at(0).size(); ++k) {
                for (std::size_t i = 1; i < tanz.size(); ++i)
                    if (tanz[i][k] > tanz[0][k])
                        --tanz[i][k];
                tanz[0][k] = static_cast<int>(tanz.size());
            }
        const Videoszene d = baueVideoszene(dq, w);
        if (d.zeilen.isEmpty())
            melde(d.hinweis);
        probe(!d.zeilen.isEmpty() && d.zeilen.size() == s.zeilen.size() && d.zeilen.last().links == QStringLiteral("–") && d.zeilen.last().rang == kOhnePlatz
                  && d.zeilen.last().werte.isEmpty() && feldfarbe(kOhnePlatz, gestaltung).flaeche != gestaltung.akzent,
              QStringLiteral("Disqualifikation steht ohne Platz am Ende, grau und ohne Zahlen"));
        {   // WDSF, nach dem letzten Tanz: letzter Platz der Runde, aber keine Siegerzahlen daneben.
            Veranstaltung wd = v;
            wd.turniere[0].turnierform = "WDSF World Open";
            Runde &letzte = wd.turniere[0].runden.back();
            const Gesamtergebnis vorher = gesamtergebnisImTurnier(wd.turniere[0]);
            Rundenausfall x;
            x.startnummer = vorher.zeilen.empty() ? letzte.startnummern.at(0) : vorher.zeilen.front().startnummer;
            x.abTanz = static_cast<int>(letzte.wertungen.size());
            x.art = Ausfallart::Disqualifikation;
            letzte.ausfaelle.push_back(x);
            const Videoszene b = baueVideoszene(wd, w);
            probe(!b.zeilen.isEmpty() && b.zeilen.last().links == QStringLiteral("%1.").arg(letzte.startnummern.size()) && b.zeilen.last().werte.isEmpty()
                      && b.zeilen.first().links == QStringLiteral("1.") && !b.zeilen.first().werte.isEmpty(),
                  QStringLiteral("WDSF-Disqualifikation steht auf dem letzten Platz ohne Zahlen, die anderen rücken auf"));
        }
        w.runde = endrunde;
        schreibe(dq, w, QStringLiteral("disqualifiziert-wertung.png"));
        w.bild = Videobild::Ergebnis;
        schreibe(dq, w, QStringLiteral("disqualifiziert-ergebnis.png"));
    }
    // Flaggen: WDSF nach Nation, DTV nach Landesverband (erfundene Zuordnung).
    {
        auto probe = [&](const Verein &verein, const Turnier &turnier, const QString &soll, const QString &was) {
            const QString ist = flaggeFuer(verein, turnier);
            const bool gut = ist == soll && (soll.isEmpty() || !flaggenbild(ist).isNull());
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Flaggenprobe in Ordnung: %1") : QStringLiteral("FEHLER: Flaggenprobe %1 (%2)").arg(QStringLiteral("%1"), ist))
                      .arg(was));
        };
        Veranstaltung fv = v;
        Turnier &ft = fv.turniere[0];
        Turnier wdsf = ft;
        wdsf.zulassung = "WDSF Open";
        probe({"Club", "", "ITA"}, wdsf, QStringLiteral("land/ITA"), QStringLiteral("WDSF zeigt die Nation"));
        probe({"Club", "TBW", "GER"}, wdsf, QStringLiteral("land/GER"), QStringLiteral("WDSF zeigt bei deutschen Paaren Deutschland"));
        probe({"Club", "TNW", ""}, wdsf, QStringLiteral("land/GER"), QStringLiteral("WDSF ohne Nation, mit Landesverband"));
        probe({"Club", "TNW", "GER"}, ft, QStringLiteral("ltv/TNW"), QStringLiteral("DTV zeigt das Bundesland"));
        probe({"Club", "Sachsen-Anhalt", ""}, ft, QStringLiteral("ltv/LTVSA"), QStringLiteral("DTV mit ausgeschriebenem Bundesland"));
        probe({"Club", "", "AUT"}, ft, QStringLiteral("land/AUT"), QStringLiteral("DTV zeigt bei Gästen die Nation"));
        probe({"Club", "", "GER"}, ft, QString(), QStringLiteral("DTV ohne Landesverband bleibt ohne Flagge"));
        probe({"Club", "TBW", "Deutschland"}, ft, QStringLiteral("ltv/TBW"), QStringLiteral("DTV mit ausgeschriebener Nation"));
        probe({"Club", "TBW", "ITA"}, ft, QStringLiteral("ltv/TBW"), QStringLiteral("DTV: Landesverband geht vor Nation"));
        probe({"Club", "", "Österreich"}, wdsf, QStringLiteral("land/AUT"), QStringLiteral("WDSF mit Ländernamen"));
        probe({"Club", "", "che"}, wdsf, QStringLiteral("land/SUI"), QStringLiteral("WDSF mit ISO-Code"));
        probe({"Club", "", "XXX"}, wdsf, QString(), QStringLiteral("unbekannte Nation wird nicht geraten"));
        if (unbekannteHerkunft({"Club", "", "XXX"}, wdsf) != QLatin1String("XXX")
            || !unbekannteHerkunft({"Club", "", ""}, wdsf).isEmpty()) {
            ++fehler;
            melde(QStringLiteral("FEHLER: Flaggenprobe Hinweis auf unbekannte Nation"));
        }
        const std::vector<std::string> ltv = {"TBW",   "LTVB", "LTVBerlin", "LTVBr", "LTVBremen", "HATV", "HTV", "TMV",
                                              "NTV",   "TNW",  "TRP",       "SLT",   "LTVS",      "LTVSA", "TSH", "TTSV"};
        for (const std::string &l : ltv)
            if (flaggenbild(QStringLiteral("ltv/") + QString::fromStdString(l)).isNull()) {
                ++fehler;
                melde(QStringLiteral("FEHLER: Flagge für %1 fehlt").arg(QString::fromStdString(l)));
            }

        const std::vector<std::string> nationen = {"ITA", "GER", "POL", "SUI", "DEN", "LTU", "NEP", "JPN", "UKR"};
        for (std::size_t i = 0; i < fv.starter.size(); ++i) {
            fv.starter[i].verein.ltv = ltv[i % ltv.size()];
            fv.starter[i].verein.nation = "GER";
        }
        Videowahl w = basis;
        w.bild = Videobild::Ergebnis;
        schreibe(fv, w, QStringLiteral("flaggen-dtv-ergebnis.png"));
        w.bild = Videobild::Paar;
        w.startnummer = ft.runden.at(static_cast<std::size_t>(endrunde)).startnummern.at(0);
        schreibe(fv, w, QStringLiteral("flaggen-dtv-paar.png"));
        ft.zulassung = "WDSF Open";
        for (std::size_t i = 0; i < fv.starter.size(); ++i)
            fv.starter[i].verein.nation = nationen[i % nationen.size()];
        for (Wertungsrichter &wr : fv.wertungsrichter)
            wr.verein.nation = "SUI";
        schreibe(fv, w, QStringLiteral("flaggen-wdsf-paar.png"));
        w.bild = Videobild::Ergebnis;
        schreibe(fv, w, QStringLiteral("flaggen-wdsf-ergebnis.png"));
        const auto &wr = effektiveWertungsrichter(ft, ft.runden.at(static_cast<std::size_t>(endrunde)));
        w.bild = Videobild::Offizieller;
        w.offizieller = wr.empty() ? 0 : -wr.front();
        schreibe(fv, w, QStringLiteral("flaggen-wdsf-wertungsrichter.png"));
    }
    // Großes Feld mit dreistelligen Startnummern (12 Spalten, schmale Kacheln).
    {
        Videoszene s;
        s.form = Videoform::Nummern;
        s.titel = QStringLiteral("Qualifiziert für die 1. Zwischenrunde");
        s.untertitel = QStringLiteral("Beispielturnier · Vorrunde");
        for (int i = 0; i < 48; ++i)
            s.nummern << QString::number(141 + i);
        QImage b(1920, 1080, QImage::Format_RGB32);
        {
            QPainter p(&b);
            zeichneVideoszene(p, b.rect(), s, gestaltung);
        }
        const QString datei = QStringLiteral("viele-nummern.png");
        if (b.save(dir.filePath(datei))) {
            melde(datei);
        } else {
            ++fehler;
            melde(QStringLiteral("FEHLER: %1 nicht geschrieben").arg(datei));
        }
    }

    // Bewegungen: je Übergang ein Bogen mit 12 Bildern in gleichem Abstand; dazu
    // prüfen, dass Anfang und Ende genau den stehenden Bildern entsprechen.
    {
        auto szene = [&](Videobild b, auto &&einstellen) {
            Videowahl w = basis;
            w.bild = b;
            einstellen(w);
            return baueVideoszene(v, w);
        };
        const std::vector<int> &feld = t.runden.at(static_cast<std::size_t>(endrunde)).startnummern;
        const Videoszene leer;
        const Videoszene paar = szene(Videobild::Paar, [&](Videowahl &w) { w.startnummer = feld.at(0); });
        const Videoszene paar2 = szene(Videobild::Paar, [&](Videowahl &w) { w.startnummer = feld.at(1); });
        const Videoszene sieger = szene(Videobild::Siegerehrung, [](Videowahl &w) { w.platz = 0; });
        const Videoszene ergebnis = szene(Videobild::Ergebnis, [](Videowahl &) {});
        const Videoszene wertung = szene(Videobild::Wertung, [](Videowahl &) {});
        const Videoszene ergebnis2 = szene(Videobild::Ergebnis, [](Videowahl &w) { w.seite = 1; });
        const Videoszene quali = szene(Videobild::Qualifizierte, [&](Videowahl &w) { w.runde = vorrunde; });
        const Videoszene pause = szene(Videobild::Pause, [](Videowahl &w) {
            w.pauseBis = QTime(15, 30);
            w.jetzt = QDateTime(QDate(2026, 12, 19), QTime(15, 10));
        });
        struct Bewegung {
            const char *name;
            const Videoszene &von;
            const Videoszene &nach;
        };
        const Bewegung bewegungen[] = {
            {"paar-ein", leer, paar},          {"paar-wechsel", paar, paar2}, {"paar-aus", paar, leer},
            {"sieger-ein", leer, sieger},      {"ergebnis-ein", leer, ergebnis}, {"ergebnis-seite", ergebnis, ergebnis2},
            {"ergebnis-zurueck", ergebnis2, ergebnis}, {"qualifizierte-ein", leer, quali}, {"pause-ein", leer, pause}, {"pause-aus", pause, leer},
            {"paar-ergebnis", paar, ergebnis}, {"wertung-ein", leer, wertung}, {"ergebnis-wertung", ergebnis, wertung},
        };
        auto male = [&](const QSize &groesse, auto &&zeichne) {
            QImage b(groesse, QImage::Format_RGB32);
            QPainter p(&b);
            zeichne(p, b.rect());
            p.end();
            return b;
        };
        for (const Bewegung &w : bewegungen) {
            const double dauer = videouebergangDauer(w.von, w.nach);
            const QSize g(960, 540);
            auto bei = [&](double ms) {
                return male(g, [&](QPainter &p, const QRect &r) { zeichneVideouebergang(p, r, w.von, w.nach, ms, gestaltung); });
            };
            auto steht = [&](const Videoszene &s) {
                return male(g, [&](QPainter &p, const QRect &r) { zeichneVideoszene(p, r, s, gestaltung); });
            };
            const bool gut = dauer > 0 && dauer <= 1700 && videoaufbauDauer(w.von, w.nach) <= 1300 && bei(0) == steht(w.von) && bei(dauer) == steht(w.nach)
                && !(bei(dauer / 2) == steht(w.von));
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Bewegungsprobe in Ordnung: %1 (%2 ms)")
                       : QStringLiteral("FEHLER: Bewegungsprobe %1 (%2 ms)"))
                      .arg(QLatin1String(w.name))
                      .arg(dauer));
            QImage bogen(4 * 480, 3 * 270, QImage::Format_RGB32);
            QPainter p(&bogen);
            for (int i = 0; i < 12; ++i)
                p.drawImage(QRect((i % 4) * 480, (i / 4) * 270, 480, 270), bei(dauer * i / 11.0));
            p.end();
            const QString datei = QStringLiteral("bewegung-%1.png").arg(QLatin1String(w.name));
            if (!bogen.save(dir.filePath(datei))) {
                ++fehler;
                melde(QStringLiteral("FEHLER: %1 nicht geschrieben").arg(datei));
            }
        }
        // Key-Kanten: in keiner Größe darf ein Bildpunkt halb Key, halb Grafik sein.
        // Kein Ton der Grafik ist magentastichig, eine Mischung mit dem Key schon.
        // Dieselben Bilder gehen auch über die Grafikkarte: gleiche Kanten, jeder Bildpunkt gleich.
        const auto mischpunkte = [&](const QImage &b) {
            int gemischt = 0;
            for (int y = 0; y < b.height(); ++y) {
                const QRgb *zeile = reinterpret_cast<const QRgb *>(b.constScanLine(y));
                for (int x = 0; x < b.width(); ++x)
                    gemischt += zeile[x] != gestaltung.keyfarbe.rgb()
                        && std::min(qRed(zeile[x]), qBlue(zeile[x])) - qGreen(zeile[x]) > 25;
            }
            return gemischt;
        };
        VideoGpuprobe gpu;
        melde(gpu.bereit() ? QStringLiteral("Grafikkarte für die Kantenproben: %1").arg(gpu.name())
                           : QStringLiteral("Kantenprobe Grafikkarte übersprungen: %1").arg(gpu.grund()));
        for (const QSize &g : {QSize(960, 540), QSize(1280, 720), QSize(1366, 768), QSize(1920, 1080), QSize(2560, 1440)}) {
            int gemischt = 0, gemischtGpu = 0, anders = 0;
            for (const Videoszene *s : {&paar, &sieger, &ergebnis, &wertung, &quali, &pause})
                for (const double anteil : {0.4, 1.0}) {
                    const QImage b = male(g, [&](QPainter &p, const QRect &r) {
                        zeichneVideouebergang(p, r, leer, *s, videouebergangDauer(leer, *s) * anteil, gestaltung);
                    });
                    gemischt += mischpunkte(b);
                    if (gpu.bereit()) {
                        const QImage c = gpu.zeige(b);
                        gemischtGpu += mischpunkte(c);
                        anders += c != b;
                    }
                }
            auto kante = [&](const QString &was, int punkte) {
                if (punkte > 0)
                    ++fehler;
                melde((punkte == 0 ? QStringLiteral("%1 in Ordnung: %2×%3")
                                   : QStringLiteral("FEHLER: %1 %2×%3, %4 Mischpunkte").arg(QStringLiteral("%1"), QStringLiteral("%2"), QStringLiteral("%3")).arg(punkte))
                          .arg(was)
                          .arg(g.width())
                          .arg(g.height()));
            };
            kante(QStringLiteral("Kantenprobe"), gemischt);
            if (gpu.bereit()) {
                kante(QStringLiteral("Kantenprobe Grafikkarte"), gemischtGpu);
                if (anders > 0)
                    ++fehler;
                melde((anders == 0 ? QStringLiteral("Farbprobe Grafikkarte in Ordnung: %1×%2, jeder Bildpunkt gleich")
                                   : QStringLiteral("FEHLER: Farbprobe Grafikkarte %1×%2, %3 Bilder anders").arg(QStringLiteral("%1"), QStringLiteral("%2")).arg(anders))
                          .arg(g.width())
                          .arg(g.height()));
            }
        }
        // Rechenzeit je Bild in voller Größe, nur zur Auskunft.
        QImage voll(1920, 1080, QImage::Format_RGB32);
        QElapsedTimer uhrwerk;
        uhrwerk.start();
        constexpr int kBilder = 60;
        for (int i = 0; i < kBilder; ++i) {
            QPainter p(&voll);
            zeichneVideouebergang(p, voll.rect(), leer, ergebnis, videouebergangDauer(leer, ergebnis) * i / kBilder, gestaltung);
        }
        melde(QStringLiteral("Rechenzeit Ergebnisliste 1920×1080: %1 ms je Bild")
                  .arg(static_cast<double>(uhrwerk.nsecsElapsed()) / 1e6 / kBilder, 0, 'f', 1));
    }

    // Sperrproben: hier darf nichts gezeigt werden (vorzeitige Veröffentlichung).
    auto sperrprobe = [&](const Veranstaltung &quelle, Videowahl w, const QString &name) {
        const Videoszene s = baueVideoszene(quelle, w);
        if (s.form == Videoform::Leer && !s.hinweis.isEmpty()) {
            melde(QStringLiteral("Sperrprobe %1: leer – %2").arg(name, s.hinweis));
        } else {
            ++fehler;
            melde(QStringLiteral("FEHLER: Sperrprobe %1 zeigt etwas").arg(name));
        }
    };
    {
        Veranstaltung offen = v; // Endrunde mit einer fehlenden Wertung
        Runde &er = offen.turniere[0].runden[static_cast<std::size_t>(endrunde)];
        if (!er.wertungen.empty() && !er.wertungen[0].empty() && !er.wertungen[0][0].empty())
            er.wertungen[0][0][0] = 0;
        Videowahl w = basis;
        w.bild = Videobild::Ergebnis;
        sperrprobe(offen, w, QStringLiteral("Ergebnis bei unvollständiger Endrunde"));
        w.bild = Videobild::Wertung;
        sperrprobe(offen, w, QStringLiteral("Wertung bei unvollständiger Endrunde"));
        w.bild = Videobild::Siegerehrung;
        sperrprobe(offen, w, QStringLiteral("Siegerehrung bei unvollständiger Endrunde"));
    }
    {
        Veranstaltung offen = v; // nur die Vorrunde, Schnitt noch nicht gewählt
        Turnier &ot = offen.turniere[0];
        ot.runden.resize(1);
        ot.runden[0].schnitt = 0;
        Videowahl w = basis;
        w.runde = 0;
        w.bild = Videobild::Qualifizierte;
        sperrprobe(offen, w, QStringLiteral("Qualifizierte ohne Entscheidung"));
        w.bild = Videobild::Ausgeschiedene;
        sperrprobe(offen, w, QStringLiteral("Ausgeschiedene ohne Entscheidung"));
        // Die Ablaufseite belegt den Schnitt mit dem Vorschlag vor: noch keine Entscheidung.
        ot.runden[0].schnitt = static_cast<int>(t.runden.at(1).startnummern.size());
        w.bild = Videobild::Qualifizierte;
        sperrprobe(offen, w, QStringLiteral("Qualifizierte bei nur vorbelegtem Schnitt"));
        w.bild = Videobild::Ausgeschiedene;
        sperrprobe(offen, w, QStringLiteral("Ausgeschiedene bei nur vorbelegtem Schnitt"));
    }
    {
        Videowahl w = basis;
        w.bild = Videobild::Qualifizierte;
        sperrprobe(v, w, QStringLiteral("Qualifizierte der Endrunde"));
        if (v.turniere.size() > 1) {
            w.turnier = 1;
            w.runde = 0;
            w.bild = Videobild::Ergebnis;
            sperrprobe(v, w, QStringLiteral("Ergebnis eines Turniers ohne Runden"));
        }
    }

    // Hoffnungsrunde: solange die Runde danach fehlt, wären Qualifizierte und Ausgeschiedene vertauscht.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Hoffnungsprobe in Ordnung: %1") : QStringLiteral("FEHLER: Hoffnungsprobe %1")).arg(name));
        };
        Veranstaltung h = v;
        Turnier &ht = h.turniere[0];
        const Runde vr = ht.runden.at(static_cast<std::size_t>(vorrunde));
        const Runde danach = ht.runden.at(static_cast<std::size_t>(vorrunde) + 1);
        Runde hr = danach; // die Ausgeschiedenen der Vorrunde
        hr.art = Rundenart::Zwischenrunde;
        hr.startnummern.clear();
        for (int x : vr.startnummern)
            if (std::find(danach.startnummern.begin(), danach.startnummern.end(), x) == danach.startnummern.end())
                hr.startnummern.push_back(x);
        ht.runden = {vr, hr};
        Videowahl w = basis;
        w.runde = 0;
        w.bild = Videobild::Qualifizierte;
        sperrprobe(h, w, QStringLiteral("Qualifizierte, nur die Hoffnungsrunde angelegt"));
        w.bild = Videobild::Ausgeschiedene;
        sperrprobe(h, w, QStringLiteral("Ausgeschiedene, nur die Hoffnungsrunde angelegt"));
        Runde folge = danach;
        folge.startnummern.push_back(hr.startnummern.at(0));
        ht.runden.push_back(folge);
        w.runde = 1;
        w.bild = Videobild::Qualifizierte;
        const Videoszene s = baueVideoszene(h, w);
        probe(s.form != Videoform::Leer && s.zeilen.size() + s.nummern.size() == static_cast<qsizetype>(folge.startnummern.size()),
              QStringLiteral("nach der Hoffnungsrunde erscheinen alle Qualifizierten"));
    }
    // Stichrunde um Platz 1: angesetzt und offen heißt gesperrt, danach gibt es einen Sieger.
    {
        Veranstaltung sv = v;
        Turnier &st = sv.turniere[0];
        Runde &er = st.runden.back();
        // Die ersten beiden Paare teilen Platz 1: Alle Wertungsrichter werten gleich,
        // die beiden tauschen von Tanz zu Tanz die Plätze 1 und 2 (gerade Zahl von Tänzen).
        if (er.wertungen.size() % 2 == 1) {
            er.taenze = effektiveTaenze(st, er);
            er.taenze.pop_back();
            er.wertungen.pop_back();
        }
        for (std::size_t d = 0; d < er.wertungen.size(); ++d)
            for (std::size_t i = 0; i < er.wertungen[d].size(); ++i)
                for (int &x : er.wertungen[d][i])
                    x = i > 1 ? static_cast<int>(i) + 1 : (i + d) % 2 == 0 ? 1 : 2;
        Stichrunde s;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.nachRunde = static_cast<int>(st.runden.size()) - 1;
        s.startnummern = {er.startnummern.at(0), er.startnummern.at(1)};
        std::sort(s.startnummern.begin(), s.startnummern.end());
        s.platzVon = 1;
        s.platzBis = 2;
        s.freiePlaetze = 1;
        s.taenze = {st.taenze.at(0)};
        s.wertungsrichterIds = effektiveWertungsrichter(st, er);
        s.wertungen.assign(1, TanzWertungen(2, std::vector<int>(s.wertungsrichterIds.size(), 0)));
        Videowahl w = basis;
        w.platz = 0;
        w.bild = Videobild::Siegerehrung;
        const Videoszene geteilt = baueVideoszene(sv, w);
        st.stichrunden.push_back(s);
        sperrprobe(sv, w, QStringLiteral("Siegerehrung bei offener Stichrunde um Platz 1"));
        w.bild = Videobild::Wertung;
        sperrprobe(sv, w, QStringLiteral("Wertung bei offener Stichrunde um Platz 1"));
        w.bild = Videobild::Ergebnis;
        sperrprobe(sv, w, QStringLiteral("Ergebnis bei offener Stichrunde um Platz 1"));
        for (std::size_t i = 0; i < 2; ++i)
            for (int &x : st.stichrunden.back().wertungen[0][i])
                x = static_cast<int>(i) + 1;
        w.bild = Videobild::Siegerehrung;
        const Videoszene danach = baueVideoszene(sv, w);
        const bool gut = geteilt.kennung == QStringLiteral("1.–2.") && danach.sieger && danach.kennung == QStringLiteral("1.");
        if (!gut)
            ++fehler;
        melde((gut ? QStringLiteral("Stichrundenprobe in Ordnung: nach der Stichrunde ein Sieger")
                   : QStringLiteral("FEHLER: Stichrundenprobe (%1, %2 %3)").arg(geteilt.kennung, danach.kennung, danach.hinweis)));
    }

    // Freigabe, Rückfrage, Start der Ausgabe, Mausrad und Hinweis auf die laufende Runde.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Freigabeprobe in Ordnung: %1") : QStringLiteral("FEHLER: Freigabeprobe %1")).arg(name));
        };
        Veranstaltung w = v;
        Turnier &wt = w.turniere[0];
        VideoSteuerung st(w);
        st.setAttribute(Qt::WA_DontShowOnScreen);
        st.show();
        st.setzeTurnier(0);

        st.setzeVorschaumodus(true);

        // Geprobtes geht beim Start der Ausgabe nicht hinaus, Ergebnis proben fragt nicht.
        st.waehle(Videobild::Siegerehrung);
        probe(st.sendeMitRueckfrage() && !st.ergebnisFreigegeben(), QStringLiteral("proben ohne Ausgabe fragt nicht und gibt nichts frei"));
        st.setzeAusgabeAktiv(true);
        probe(st.ausgabeAktiv() && st.ausgabe()->szene().form == Videoform::Leer && st.sendeszene().form == Videoform::Leer,
              QStringLiteral("die Ausgabe beginnt leer"));

        // Rückfrage beantworten: der Knopf mit der gesuchten Rolle.
        int gefragt = 0;
        auto antworte = [&](QMessageBox::ButtonRole rolle, auto &&vorher) {
            QTimer::singleShot(0, &st, [&, rolle] {
                auto *frage = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!frage)
                    return;
                ++gefragt;
                vorher();
                for (QAbstractButton *k : frage->buttons())
                    if (frage->buttonRole(k) == rolle)
                        k->click();
            });
            const bool gesendet = st.sendeMitRueckfrage();
            QCoreApplication::processEvents();
            return gesendet;
        };
        auto nichts = [] {};
        probe(!antworte(QMessageBox::RejectRole, nichts) && gefragt == 1 && st.sendeszene().form == Videoform::Leer
                  && !st.ergebnisFreigegeben(),
              QStringLiteral("Abbrechen zeigt nichts"));
        // Ergebnis nach Tanz: jeder Tanz eigens freigegeben, das Ergebnis bleibt gesperrt.
        {
            st.waehle(Videobild::Tanzpunkte);
            const bool gesperrt = !st.freigegeben(Videobild::Tanzpunkte);
            const bool erster = antworte(QMessageBox::AcceptRole, nichts) && gefragt == 2 && st.sendeszene().form == Videoform::Liste;
            const bool nochmal = antworte(QMessageBox::AcceptRole, nichts) && gefragt == 2;
            st.blaettere(QStringLiteral("tanz"), 1);
            probe(gesperrt && erster && nochmal && st.wahl().tanz == 1 && !st.freigegeben(Videobild::Tanzpunkte) && !st.freigegeben(Videobild::Ergebnis),
                  QStringLiteral("Ergebnis nach Tanz: gefragt wird je Tanz, sonst wird nichts frei"));
            st.nimmWeg();
            st.blaettere(QStringLiteral("tanz"), -1);
            st.waehle(Videobild::Siegerehrung);
            gefragt = 1;
        }
        probe(!antworte(QMessageBox::AcceptRole, [&] { st.blaettere(QStringLiteral("platz"), 1); }) && gefragt == 2
                  && st.sendeszene().form == Videoform::Leer,
              QStringLiteral("wechselt die Vorschau während der Rückfrage, geht nichts hinaus"));
        probe(antworte(QMessageBox::AcceptRole, nichts) && gefragt == 3
                  && st.freigabe() == VideoSteuerung::Freigabe::Siegerehrung,
              QStringLiteral("„Jetzt zeigen“ sendet und gibt die Siegerehrung frei"));
        st.blaettere(QStringLiteral("platz"), 1);
        probe(antworte(QMessageBox::AcceptRole, nichts) && gefragt == 3, QStringLiteral("danach keine weitere Rückfrage"));
        probe(!st.freigegeben(Videobild::Ergebnis) && !st.freigegeben(Videobild::Podest),
              QStringLiteral("vor Platz 1 bleiben Ergebnis und Podest gesperrt"));
        st.blaettere(QStringLiteral("platz"), 99);
        st.sendeMitRueckfrage();
        probe(st.sendeszene().sieger && st.ergebnisFreigegeben(), QStringLiteral("mit Platz 1 ist alles frei"));

        // Startnummer tippen, danach Eingabe.
        const int nummer = wt.runden.back().startnummern.at(1);
        for (const QChar c : QString::number(nummer)) {
            QKeyEvent k(QEvent::KeyPress, Qt::Key_0 + c.digitValue(), Qt::NoModifier, QString(c));
            QCoreApplication::sendEvent(&st, &k);
        }
        QKeyEvent eingabe(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(&st, &eingabe);
        probe(st.wahl().bild == Videobild::Paar && st.wahl().startnummer == nummer && st.sendeszene().sieger,
              QStringLiteral("Startnummer tippen legt das Paar in die Vorschau, die Sendung bleibt"));

        // Beenden fragt nach, solange etwas auf Sendung ist.
        bool gefragtNachEnde = false;
        QTimer::singleShot(0, &st, [&] {
            if (auto *frage = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                gefragtNachEnde = true;
                frage->reject();
            }
        });
        st.ausgabe()->close();
        probe(gefragtNachEnde && st.ausgabeAktiv() && st.sendeszene().sieger,
              QStringLiteral("die Ausgabe schließt nicht ohne Rückfrage, das Bild bleibt stehen"));

        // Testbild: fragt nach, solange etwas auf Sendung ist, und „Ausblenden“ räumt es weg.
        if (auto *testknopf = st.findChild<QPushButton *>(QStringLiteral("videotestbild"))) {
            int testfragen = 0;
            const auto druecke = [&](QMessageBox::ButtonRole rolle) {
                QTimer::singleShot(0, &st, [&, rolle] {
                    if (auto *frage = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                        ++testfragen;
                        for (QAbstractButton *k : frage->buttons())
                            if (frage->buttonRole(k) == rolle)
                                k->click();
                    }
                });
                testknopf->click();
                QCoreApplication::processEvents();
            };
            druecke(QMessageBox::RejectRole);
            probe(testfragen == 1 && !testknopf->isChecked() && st.sendeszene().sieger,
                  QStringLiteral("Testbild über laufender Sendung nur nach Rückfrage"));
            druecke(QMessageBox::DestructiveRole);
            const bool an = testfragen == 2 && testknopf->isChecked();
            st.nimmWeg();
            probe(an && !testknopf->isChecked() && st.sendeszene().form == Videoform::Leer, QStringLiteral("„Ausblenden“ beendet das Testbild"));
            testknopf->click();
            probe(testfragen == 2 && testknopf->isChecked(), QStringLiteral("bei leerem Bild startet das Testbild ohne Rückfrage"));
            st.nimmWeg();
        } else {
            probe(false, QStringLiteral("Testbildknopf fehlt"));
        }

        // Stehende Tafel: beginnt mit dem gewählten Tanz, folgt nur gesendeten Tanz-Einblendungen.
        st.schalteEcke(true);
        const QString tanzVorher = st.ecke();
        st.blaettere(QStringLiteral("tanz"), 1);
        const bool bleibt = !tanzVorher.isEmpty() && st.ecke() == tanzVorher;
        st.waehle(Videobild::Tanz);
        st.sende();
        probe(bleibt && !st.ecke().isEmpty() && st.ecke() != tanzVorher,
              QStringLiteral("die stehende Tafel wechselt erst mit dem gesendeten Tanz"));
        st.schalteEcke(false);

        // Korrektur, während ein Paar auf Sendung ist: die Freigabe erlischt trotzdem.
        st.waehle(Videobild::Paar);
        st.sende();
        for (Starter &x : w.starter)
            x.verein.name += " e. V.";
        st.aktualisiere();
        probe(st.ergebnisFreigegeben(), QStringLiteral("Schreibkorrektur am Verein lässt die Freigabe stehen"));
        for (TanzWertungen &tanz : wt.runden.back().wertungen)
            std::swap(tanz.at(0), tanz.at(1));
        st.aktualisiere();
        probe(!st.ergebnisFreigegeben() && st.sendewahl().bild == Videobild::Paar,
              QStringLiteral("Ergebniskorrektur hebt die Freigabe auf"));

        // Mausrad über jeder Auswahlliste und jedem Zahlenfeld.
        bool still = true;
        auto rad = [](QWidget *x) {
            const QPointF mitte = QRectF(x->rect()).center();
            QWheelEvent e(mitte, x->mapToGlobal(mitte), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(x, &e);
        };
        for (QComboBox *x : st.findChildren<QComboBox *>()) {
            const int alt = x->currentIndex();
            rad(x);
            still = still && x->currentIndex() == alt;
        }
        for (QAbstractSpinBox *x : st.findChildren<QAbstractSpinBox *>()) {
            const QString alt = x->text();
            rad(x);
            still = still && x->text() == alt;
        }
        probe(still, QStringLiteral("Mausrad verstellt nichts"));

        // Der Ablauf geht weiter, die Auswahl bleibt; der Knopf führt dorthin.
        wt.ablauf.zustand = Ablaufzustand::Laeuft;
        wt.ablauf.runde = static_cast<int>(wt.runden.size()) - 1;
        while (st.wahl().runde > 0)
            st.blaettere(QStringLiteral("runde"), -1);
        st.aktualisiere();
        QPushButton *zur = nullptr;
        for (QPushButton *k : st.findChildren<QPushButton *>())
            if (k->isVisibleTo(&st) && k->text() == QStringLiteral("Zur Endrunde"))
                zur = k;
        probe(zur && st.wahl().runde == 0, QStringLiteral("Hinweis auf die laufende Runde, ohne umzuschalten"));
        if (zur)
            zur->click();
        probe(st.wahl().runde == wt.ablauf.runde && zur && !zur->isVisibleTo(&st), QStringLiteral("der Knopf wechselt zur laufenden Runde"));
        st.setzeAusgabeAktiv(false);
    }

    // Sendeproben: Vorschau und Sendung getrennt, nichts erscheint von selbst.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Sendeprobe in Ordnung: %1") : QStringLiteral("FEHLER: Sendeprobe %1")).arg(name));
        };
        Veranstaltung w = v;
        Turnier &wt = w.turniere[0];
        int &wertung = wt.runden.back().wertungen.at(0).at(0).at(0);
        const int alteWertung = wertung;
        wertung = 0; // Endrunde noch unvollständig

        VideoSteuerung st(w);
        st.setzeTurnier(0);
        st.schalte(Videobild::Paar);
        probe(st.sendeszene().form == Videoform::Leer, QStringLiteral("Auswahl allein geht nicht auf Sendung"));
        probe(st.sende() && st.sendeszene() == st.szene() && st.sendeszene().form == Videoform::Bauchbinde,
              QStringLiteral("Senden übernimmt die Vorschau"));
        const Videoszene paar = st.sendeszene();
        st.schalte(Videobild::Tanz);
        probe(st.sendeszene() == paar && !(st.szene() == paar), QStringLiteral("neue Auswahl lässt das Sendebild stehen"));

        st.schalte(Videobild::Siegerehrung);
        probe(!st.sende() && st.sendeszene() == paar, QStringLiteral("gesperrte Einblendung lässt sich nicht senden"));
        st.nimmWeg();
        wertung = alteWertung;
        st.aktualisiere();
        probe(st.sendeszene().form == Videoform::Leer, QStringLiteral("Ergebnis erscheint nach der letzten Wertung nicht von selbst"));

        // Siegerehrung: Vorgabe ist der letzte Platz der Endrunde, der Sieger steht am Ende der Liste.
        const Gesamtergebnis g = gesamtergebnisImTurnier(wt);
        int letzter = -1;
        for (std::size_t i = 0; i < g.zeilen.size(); ++i)
            if (g.zeilen[i].letzteRunde == indexDerPlatzierungsrunde(wt) && !g.zeilen[i].platz.ohnePlatz())
                letzter = static_cast<int>(i);
        probe(letzter > 0 && st.wahl().platz == letzter, QStringLiteral("Siegerehrung beginnt beim letzten Endrundenplatz"));
        probe(st.sende() && st.sendeszene().form == Videoform::Bauchbinde, QStringLiteral("Siegerehrung senden"));
        wertung = 0;
        st.aktualisiere();
        probe(st.sendeszene().form == Videoform::Leer, QStringLiteral("ungültig gewordenes Ergebnis verschwindet"));
        wertung = alteWertung;
        st.aktualisiere();
        probe(st.sendeszene().form == Videoform::Leer, QStringLiteral("und kommt nicht von selbst zurück"));
    }

    // Änderungen während der Sendung: Einteilung und Paar nie stillschweigend austauschen.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Sendeprobe in Ordnung: %1") : QStringLiteral("FEHLER: Sendeprobe %1")).arg(name));
        };
        Veranstaltung w = v;
        Turnier &wt = w.turniere[0];
        VideoSteuerung st(w);
        st.setzeTurnier(0);
        while (st.wahl().runde > 0)
            st.blaettere(QStringLiteral("runde"), -1);
        st.waehle(Videobild::Einteilung);
        const bool gesendet = st.sende();
        auto &gruppe = wt.runden.front().auslosung.gruppen.at(0).at(0);
        std::swap(gruppe.front(), wt.runden.front().auslosung.gruppen.at(0).at(1).front());
        st.aktualisiere();
        probe(gesendet && st.sendeszene().form == Videoform::Leer, QStringLiteral("neue Auslosung nimmt die Einteilung weg"));
        st.waehle(Videobild::Paar);
        st.sende();
        Meldung *a = nullptr;
        for (Meldung &m : wt.meldungen)
            if (m.startnummer == st.sendewahl().startnummer)
                a = &m;
        for (Starter &x : w.starter)
            if (a && x.id == a->starterId)
                x.partner.vorname += "x";
        st.aktualisiere();
        probe(a && st.sendeszene().form == Videoform::Bauchbinde && st.sendeszene() == st.szene(),
              QStringLiteral("Schreibkorrektur am Paar wird nachgeführt"));
        for (Meldung &m : wt.meldungen)
            if (a && &m != a) {
                std::swap(m.starterId, a->starterId);
                break;
            }
        st.aktualisiere();
        probe(st.sendeszene().form == Videoform::Leer, QStringLiteral("anderes Paar unter derselben Nummer wird weggenommen"));
    }
    // Turnierwahl nach Tag und Fläche.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Filterprobe in Ordnung: %1") : QStringLiteral("FEHLER: Filterprobe %1")).arg(name));
        };
        Veranstaltung w = v;
        w.flaechen = {Flaeche{1, "A", "", 0, 0, ""}, Flaeche{2, "B", "", 0, 0, ""}};
        const Turnier vorlage = v.turniere[0];
        w.turniere.clear();
        // Samstag Fläche A, A und B, Sonntag A und ohne Fläche.
        const std::vector<std::pair<std::string, int>> plan = {
            {"2026-12-19", 1}, {"2026-12-19", 1}, {"2026-12-19", 2}, {"2026-12-20", 1}, {"2026-12-20", 0}};
        for (std::size_t i = 0; i < plan.size(); ++i) {
            Turnier t = vorlage;
            t.id = 9001 + static_cast<int>(i);
            t.datum = plan[i].first;
            t.flaecheId = plan[i].second;
            w.turniere.push_back(t);
        }
        w.turniere[4].runden.resize(1);
        VideoSteuerung st(w);
        auto *tag = st.findChild<QComboBox *>(QStringLiteral("videotagfilter"));
        auto *flaeche = st.findChild<QComboBox *>(QStringLiteral("videoflaechenfilter"));
        auto *liste = st.findChild<QComboBox *>(QStringLiteral("videoturnier"));
        auto waehle = [](QComboBox *box, const QVariant &d) { box->setCurrentIndex(box->findData(d)); };
        auto inhalt = [liste] {
            QList<int> l;
            for (int i = 0; i < liste->count(); ++i)
                l << liste->itemData(i).toInt();
            return l;
        };
        probe(inhalt() == QList<int>({0, 1, 2, 3, 4}) && tag->count() == 3 && flaeche->count() == 4,
              QStringLiteral("ohne Filter stehen alle Turniere zur Wahl"));
        st.setzeTurnier(1);
        st.schalte(Videobild::Paar);
        st.sende();
        const Videoszene gesendet = st.sendeszene();
        waehle(tag, QStringLiteral("2026-12-19"));
        probe(inhalt() == QList<int>({0, 1, 2}) && st.wahl().turnier == 1 && flaeche->findData(0) < 0,
              QStringLiteral("Tag gewählt, passendes Turnier bleibt gewählt"));
        waehle(flaeche, 2);
        probe(inhalt() == QList<int>({2}) && st.wahl().turnier == 2, QStringLiteral("Tag und Fläche zusammen"));
        probe(gesendet.form != Videoform::Leer && st.sendeszene() == gesendet && st.sendewahl().turnier == 1,
              QStringLiteral("Filtern ändert die Sendung nicht"));
        st.resize(st.sizeHint().expandedTo(QSize(1100, 700)));
        st.setAttribute(Qt::WA_DontShowOnScreen);
        st.show();
        probe(st.grab().save(dir.filePath(QStringLiteral("steuerfenster-filter.png"))), QStringLiteral("steuerfenster-filter.png"));
        waehle(tag, QStringLiteral("2026-12-20"));
        probe(inhalt() == QList<int>({3, 4}) && flaeche->currentIndex() == 0,
              QStringLiteral("Fläche ohne Turnier an diesem Tag fällt weg"));
        waehle(flaeche, 0);
        probe(inhalt() == QList<int>({4}) && st.wahl().runde == 0,
              QStringLiteral("„Ohne Fläche“, Runde gehört zum neuen Turnier"));
        w.turniere[4].flaecheId = 1;
        st.aktualisiere();
        probe(st.wahl().turnier == 4 && inhalt() == QList<int>({3, 4}),
              QStringLiteral("verlegt auf andere Fläche: nur der Flächenfilter weicht"));
        w.turniere[4].datum = "2026-12-19";
        st.aktualisiere();
        probe(st.wahl().turnier == 4 && liste->count() == 5, QStringLiteral("verlegt auf anderen Tag: bleibt gewählt, Filter aufgehoben"));
        waehle(flaeche, 2);
        st.setzeTurnier(3);
        probe(st.wahl().turnier == 3 && liste->count() == 5, QStringLiteral("verlangtes Turnier hebt den Filter auf"));
        // Auf beiden Flächen läuft etwas: „Zum laufenden“ bleibt auf der gefilterten.
        w.turniere[3].flaecheId = 2;
        for (std::size_t i = 0; i < w.turniere.size(); ++i)
            w.turniere[i].ablauf.zustand = i == 0 || i == 3 ? Ablaufzustand::Laeuft : Ablaufzustand::Abgeschlossen;
        st.setzeTurnier(2);
        st.aktualisiere();
        waehle(flaeche, 2);
        for (QPushButton *k : st.findChildren<QPushButton *>())
            if (k->text() == QStringLiteral("Zum laufenden"))
                k->click();
        probe(st.wahl().turnier == 3 && inhalt() == QList<int>({2, 3}),
              QStringLiteral("„Zum laufenden“ führt zum Turnier der gefilterten Fläche"));
        for (Turnier &t : w.turniere) {
            t.datum = "2026-12-19";
            t.flaecheId = 1;
        }
        st.aktualisiere();
        probe(tag->isHidden() && flaeche->isHidden(), QStringLiteral("ein Tag, eine Fläche: kein Filter"));
    }
    // Fernsteuerung (Stream Deck): Befehle über echtes HTTP am eigenen Rechner.
    {
        VideoSteuerung st(v);
        st.setzeTurnier(0);
        VideoFernsteuerung fern(st, QStringLiteral("probe"));
        fern.fordereAusgabe(false); // die Probe soll kein Fenster öffnen
        QNetworkAccessManager netz;
        netz.setProxy(QNetworkProxy::NoProxy);
        const bool bereit = fern.starte(0);
        auto rufe = [&](const QString &rest) {
            QNetworkRequest anfrage(QUrl(QStringLiteral("http://127.0.0.1:%1/video/%2").arg(fern.port()).arg(rest)));
            anfrage.setTransferTimeout(3000);
            QNetworkReply *antwort = netz.get(anfrage);
            QEventLoop warte;
            QObject::connect(antwort, &QNetworkReply::finished, &warte, &QEventLoop::quit);
            warte.exec();
            const int status = antwort->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            antwort->deleteLater();
            return status;
        };
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Fernprobe in Ordnung: %1") : QStringLiteral("FEHLER: Fernprobe %1")).arg(name));
        };
        probe(bereit && rufe(QStringLiteral("probe/status")) == 200, QStringLiteral("Stand abrufen"));
        probe(rufe(QStringLiteral("falsch/umschalten/paar")) == 403 && st.sendeszene().form == Videoform::Leer,
              QStringLiteral("falscher Schlüssel wird abgewiesen"));
        probe(rufe(QStringLiteral("probe/vorschau/paar")) == 200 && st.wahl().bild == Videobild::Paar
                  && st.sendeszene().form == Videoform::Leer,
              QStringLiteral("Vorschau ändert die Sendung nicht"));
        probe(rufe(QStringLiteral("probe/senden")) == 200 && st.sendewahl().bild == Videobild::Paar, QStringLiteral("Senden"));
        const int nummer = st.wahl().startnummer;
        probe(rufe(QStringLiteral("probe/weiter/paar")) == 200 && st.wahl().startnummer != nummer
                  && st.sendewahl().startnummer == nummer,
              QStringLiteral("Blättern ändert nur die Vorschau"));
        // Erster Druck wechselt zum vorbereiteten Paar, der zweite blendet es aus.
        probe(rufe(QStringLiteral("probe/umschalten/paar")) == 200 && st.sendewahl().startnummer != nummer
                  && rufe(QStringLiteral("probe/umschalten/paar")) == 200 && st.sendewahl().bild == Videobild::Nichts,
              QStringLiteral("Umschalten blendet die laufende Einblendung aus"));
        probe(rufe(QStringLiteral("probe/infotext?zeile1=Gr%C3%BC%C3%9Fe%20%26%20Dank")) == 200
                  && st.szene().titel == QStringLiteral("Grüße & Dank"),
              QStringLiteral("Infotext mit Umlauten"));
        const QString bis = QTime::currentTime().addSecs(3600).toString(QStringLiteral("HH:mm"));
        probe(rufe(QStringLiteral("probe/pause?mit=Endrunde&bis=") + bis) == 200 && st.wahl().bild == Videobild::Pause
                  && st.szene().hervorgehoben == QStringLiteral("Weiter um %1 Uhr").arg(bis)
                  && st.szene().untertitel == QStringLiteral("mit Endrunde") && st.sendeszene().form == Videoform::Leer,
              QStringLiteral("Pause mit Uhrzeit in die Vorschau"));
        const QTime jetzt = QTime::currentTime();
        probe(rufe(QStringLiteral("probe/pause?minuten=10")) == 200
                  && (jetzt.secsTo(st.wahl().pauseBis) + 86400) % 86400 >= 540
                  && (jetzt.secsTo(st.wahl().pauseBis) + 86400) % 86400 <= 610,
              QStringLiteral("Pause in Minuten ab jetzt"));
        probe(rufe(QStringLiteral("probe/pause?bis=27:99")) == 400 && rufe(QStringLiteral("probe/pause?minuten=x")) == 400,
              QStringLiteral("unsinnige Pausenzeit wird abgewiesen"));
        probe(rufe(QStringLiteral("probe/direkt/paar")) == 200 && rufe(QStringLiteral("probe/weiter/paar")) == 200
                  && rufe(QStringLiteral("probe/umschalten/paar")) == 200
                  && st.sendewahl().startnummer == st.wahl().startnummer && st.sendewahl().bild == Videobild::Paar,
              QStringLiteral("Umschalten wechselt zum vorbereiteten Paar"));
        const int vorher = st.sendewahl().startnummer;
        probe(rufe(QStringLiteral("probe/naechstes/paar")) == 200 && st.sendewahl().startnummer > vorher,
              QStringLiteral("nächstes Paar mit einem Druck"));
        const int zweites = st.sendewahl().startnummer;
        probe(rufe(QStringLiteral("probe/ausblenden")) == 200 && rufe(QStringLiteral("probe/naechstes/paar")) == 200
                  && st.sendewahl().startnummer > zweites,
              QStringLiteral("auch nach dem Ausblenden folgt das nächste Paar"));
        probe(rufe(QStringLiteral("probe/umschalten/ergebnis")) == 409 && st.sendewahl().bild == Videobild::Paar
                  && rufe(QStringLiteral("probe/umschalten/wertung")) == 409 && rufe(QStringLiteral("probe/senden")) == 409 && rufe(QStringLiteral("probe/naechstes/platz")) == 409,
              QStringLiteral("Ergebnis ohne Freigabe nur in der Vorschau"));
        st.setzeErgebnisFreigabe(true);
        probe(rufe(QStringLiteral("probe/umschalten/ergebnis")) == 200 && st.sendewahl().bild == Videobild::Ergebnis,
              QStringLiteral("Ergebnis nach Freigabe"));
        st.blaettere(QStringLiteral("seite"), 1);
        st.waehle(Videobild::Paar);
        st.waehle(Videobild::Ergebnis);
        probe(st.wahl().seite == 0, QStringLiteral("neue Einblendung beginnt auf Seite 1"));
        fern.fordereAusgabe(true);
        probe(rufe(QStringLiteral("probe/direkt/paar")) == 409, QStringLiteral("ohne laufende Ausgabe kein Erfolg gemeldet"));
        fern.fordereAusgabe(false);
        st.waehle(Videobild::Nichts);
        probe(rufe(QStringLiteral("probe/senden")) == 409, QStringLiteral("leere Vorschau lässt sich nicht senden"));
        probe(rufe(QStringLiteral("probe/umschalten/quatsch")) == 404 && rufe(QStringLiteral("probe/quatsch")) == 404,
              QStringLiteral("unbekannte Befehle"));
    }

    // Bauchbinden verschwinden von selbst, Listen und Siegerehrung nicht.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Ausblendprobe in Ordnung: %1") : QStringLiteral("FEHLER: Ausblendprobe %1")).arg(name));
        };
        auto warte = [](int ms) {
            QEventLoop schleife;
            QTimer::singleShot(ms, &schleife, &QEventLoop::quit);
            schleife.exec();
        };
        VideoSteuerung st(v);
        st.setzeTurnier(0);
        st.setzeAutoAus(1);
        st.waehle(Videobild::Paar);
        st.sende();
        warte(600);
        st.sende(); // neu gesendet: die Zeit beginnt von vorn
        warte(700);
        probe(st.sendeszene().form == Videoform::Bauchbinde, QStringLiteral("neues Senden beginnt die Zeit von vorn"));
        warte(600);
        probe(st.sendeszene().form == Videoform::Leer && st.szene().form == Videoform::Bauchbinde,
              QStringLiteral("Bauchbinde verschwindet, die Vorschau bleibt"));
        st.sende();
        st.waehle(Videobild::Ergebnis);
        st.sende();
        warte(1300);
        probe(st.sendewahl().bild == Videobild::Ergebnis, QStringLiteral("Ergebnisliste bleibt stehen"));
        st.waehle(Videobild::Siegerehrung);
        st.sende();
        warte(1300);
        probe(st.sendewahl().bild == Videobild::Siegerehrung, QStringLiteral("Siegerehrung bleibt stehen"));
        st.waehle(Videobild::Tanz);
        st.sende();
        st.setzeAutoAus(0);
        warte(1300);
        probe(st.sendewahl().bild == Videobild::Tanz, QStringLiteral("abgeschaltet bleibt die Bauchbinde stehen"));
    }

    // Ablauf im Ausgabefenster: Bewegung läuft, kommt an, Wegnehmen mittendrin schneidet.
    {
        auto probe = [&](bool gut, const QString &name) {
            if (!gut)
                ++fehler;
            melde((gut ? QStringLiteral("Bewegungsprobe in Ordnung: %1") : QStringLiteral("FEHLER: Bewegungsprobe %1")).arg(name));
        };
        auto warte = [](const VideoAusgabe &a) {
            QElapsedTimer z;
            z.start();
            while (a.laeuft() && z.elapsed() < 5000)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        };
        Videowahl w = basis;
        w.bild = Videobild::Tanz;
        const Videoszene tanz = baueVideoszene(v, w);
        w.bild = Videobild::Pause;
        const Videoszene pause = baueVideoszene(v, w);
        VideoAusgabe a;
        a.setAttribute(Qt::WA_DontShowOnScreen);
        a.resize(480, 270);
        a.setzeBewegt(true);
        a.show();
        a.zeige(tanz, gestaltung);
        probe(a.laeuft(), QStringLiteral("Einblenden läuft bewegt"));
        a.zeige(pause, gestaltung);
        probe(a.szene() == tanz, QStringLiteral("nächste Einblendung wartet auf die laufende"));
        warte(a);
        probe(!a.laeuft() && a.szene() == pause, QStringLiteral("und folgt danach"));
        a.zeige(tanz, gestaltung);
        a.zeige(Videoszene(), gestaltung);
        probe(!a.laeuft() && a.szene().form == Videoform::Leer, QStringLiteral("Wegnehmen mitten in der Bewegung wirkt sofort"));
        Videogestaltung still = gestaltung;
        still.bewegung = false;
        a.zeige(tanz, still);
        probe(!a.laeuft() && a.szene() == tanz, QStringLiteral("ohne Animationen steht das Bild sofort"));
    }

    // Umschalten zwischen Prozessor und Grafikkarte braucht ein echtes Ausgabefenster;
    // auf einem Arbeitsplatz soll hier keins aufgehen.
    if (QGuiApplication::platformName() == QLatin1String("offscreen"))
        fehler += pruefeZeichenwege(bericht);
    else
        melde(QStringLiteral("Zeichenwegproben übersprungen: öffnen das Ausgabefenster, dafür --video-messen nehmen"));

    // Steuerfenster einmal ohne Anzeige aufbauen und abfotografieren.
    {
        VideoSteuerung steuerung(v);
        steuerung.setzeTurnier(0);
        steuerung.schalte(Videobild::Paar);
        steuerung.sende();
        steuerung.schalte(Videobild::Ergebnis);
        steuerung.resize(steuerung.sizeHint().expandedTo(QSize(1100, 700)));
        // Eingabetaste in einem Textfeld darf die Einblendung nicht umschalten.
        steuerung.setAttribute(Qt::WA_DontShowOnScreen);
        steuerung.show();
        if (QLineEdit *feld = steuerung.findChild<QLineEdit *>()) {
            const Videobild vorher = steuerung.wahl().bild;
            feld->setFocus();
            QKeyEvent druck(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QCoreApplication::sendEvent(feld, &druck);
            if (steuerung.wahl().bild != vorher) {
                ++fehler;
                melde(QStringLiteral("FEHLER: Eingabetaste im Steuerfenster schaltet die Einblendung um"));
            } else {
                melde(QStringLiteral("Probe Eingabetaste im Steuerfenster: Einblendung unverändert"));
            }
        }
        if (auto *reiter = steuerung.findChild<QTabWidget *>())
            for (int i = 1; i < reiter->count(); ++i) {
                reiter->setCurrentIndex(i);
                steuerung.grab().save(dir.filePath(QStringLiteral("steuerfenster-%1.png").arg(i)));
            }
        {
            QImage b(1920, 1080, QImage::Format_RGB32);
            QPainter p(&b);
            zeichneTestbild(p, b.rect(), 40, 50, QStringLiteral("Beispiel · 1080p50 · SDI"), gestaltung);
            p.end();
            b.save(dir.filePath(QStringLiteral("testbild.png")));
        }
        {
            Videowahl w = basis;
            w.bild = Videobild::Paar;
            w.startnummer = v.turniere[0].runden.back().startnummern.at(0);
            const auto rand = [](Videoszene x, const QString &tanz, int nr) {
                x.ecke1 = tanz;
                x.ecke2 = QStringLiteral("Endrunde · Tanz %1 von 5").arg(nr);
                x.zusatzuhr = true;
                return x;
            };
            const Videoszene paar = baueVideoszene(v, w);
            QImage b(1920, 1080, QImage::Format_RGB32);
            QPainter p(&b);
            zeichneVideoszene(p, b.rect(), rand(paar, QStringLiteral("Tango"), 2), gestaltung);
            p.end();
            w.bild = Videobild::Ergebnis;
            const Videoszene leer = rand({}, QStringLiteral("Tango"), 2), liste = rand(baueVideoszene(v, w), QStringLiteral("Tango"), 2);
            const std::pair<Videoszene, Videoszene> folgen[] = {
                {Videoszene(), leer}, {leer, rand({}, QStringLiteral("Wiener Walzer"), 3)}, {leer, liste}, {liste, leer}};
            QImage bogen(1920, 4 * 270, QImage::Format_RGB32);
            QPainter q(&bogen);
            for (int zeile = 0; zeile < 4; ++zeile) {
                const auto &[von, nach] = folgen[zeile];
                const double dauer = videouebergangDauer(von, nach);
                for (int i = 0; i < 4; ++i) {
                    QImage x(1920, 1080, QImage::Format_RGB32);
                    QPainter m(&x);
                    zeichneVideouebergang(m, x.rect(), von, nach, std::min(dauer, i == 3 ? dauer : 60.0 + i * 90.0), gestaltung);
                    m.end();
                    q.drawImage(QRect(i * 480, zeile * 270, 480, 270), x.scaled(480, 270, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
                }
                if (dauer < 200 || dauer > 1700) {
                    ++fehler;
                    melde(QStringLiteral("FEHLER: stehende Tafel, Folge %1 dauert %2 ms").arg(zeile + 1).arg(dauer));
                }
            }
            q.end();
            bogen.save(dir.filePath(QStringLiteral("bewegung-ecke.png")));
            b.save(dir.filePath(QStringLiteral("ecke-paar.png")));
        }
        // Eigene Farben und Logo.
        {
            QImage logo(600, 300, QImage::Format_ARGB32_Premultiplied);
            logo.fill(Qt::transparent);
            QPainter p(&logo);
            p.setRenderHint(QPainter::Antialiasing);
            p.setBrush(QColor(160, 20, 40));
            p.drawEllipse(10, 10, 280, 280);
            p.setBrush(QColor(40, 40, 40));
            p.drawRect(320, 90, 260, 120);
            p.end();
            const QString pfad = dir.filePath(QStringLiteral("logo-beispiel.png"));
            logo.save(pfad);
            Videogestaltung eigene = gestaltung;
            eigene.logoPfad = pfad;
            eigene.balkenVon = QColor(70, 8, 20);
            eigene.balkenBis = QColor(150, 20, 44);
            eigene.akzent = QColor(240, 200, 90);
            for (const Videobild b : {Videobild::Eroeffnung, Videobild::Paar, Videobild::Wertung, Videobild::Podest, Videobild::Siegerehrung}) {
                Videowahl w = basis;
                w.bild = b;
                w.platz = 0;
                w.startnummer = v.turniere[0].runden.back().startnummern.at(0);
                QImage bild(3840, 2160, QImage::Format_RGB32);
                QPainter q(&bild);
                zeichneVideoszene(q, bild.rect(), baueVideoszene(v, w), eigene);
                q.end();
                bild.save(dir.filePath(QStringLiteral("eigene-%1.png").arg(static_cast<int>(b))));
            }
        }
        if (auto *reiter = steuerung.findChild<QTabWidget *>())
            reiter->setCurrentIndex(0);
        const QString datei = QStringLiteral("steuerfenster.png");
        if (steuerung.grab().save(dir.filePath(datei)))
            melde(QStringLiteral("%1 (Steuerfenster, gezeigt: %2%3)")
                      .arg(datei, videobildName(steuerung.wahl().bild),
                           steuerung.szene().form == Videoform::Leer
                               ? QStringLiteral(", leer – ") + steuerung.szene().hinweis
                               : QString()));
        else {
            ++fehler;
            melde(QStringLiteral("FEHLER: %1 nicht geschrieben").arg(datei));
        }
    }
    fehler += pruefeVideoEditor(ordner, bericht);
    return fehler;
}

QRectF gezeichnetesFeld(const Videoszene &s, const Vorlagenlayout &l, const Vorlagenelement &e, const Videogestaltung &basis)
{
    if (e.art == Elementart::Baustein || (e.mindestbreite <= 0 && e.folgt.isEmpty() && e.art != Elementart::Text))
        return e.feld;
    const Videogestaltung g = mitStil(basis, s.vorlage.p.get());
    const Stilschrift halt(g.schrift, s.vorlage.p.get());
    const int zeile = e.jeZeile ? 0 : -1;
    if (e.art != Elementart::Text)
        return passendesFeld(s, l, e, g, zeile).translated(e.feld.topLeft() - elementfeld(s, l, e, zeile).topLeft());
    QRectF r = e.feld;
    for (const Vorlagenelement &x : l.elemente)
        if (x.art == Elementart::Flaeche && x.mindestbreite > 0 && x.jeZeile == e.jeZeile && x.nachZeilen == e.nachZeilen && misst(x, e)) {
            r.setRight(std::max(r.left() + 1.0, e.feld.right() - x.feld.width() + flaechenbreite(s, l, x, g, zeile)));
            break;
        }
    return r;
}

QColor vorlagenfarbeAls(const Vorlagenfarbe &f, const Videogestaltung &g, int rang) { return stilfarbe(f, g, rang); }

} // namespace tz
