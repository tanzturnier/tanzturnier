// Videoausgabe, zweite Schicht: Szene → Bild (siehe videoausgabe.h).
// Gezeichnet wird in einem gedachten Raster von 1080 Zeilen Höhe (Breite nach
// Seitenverhältnis, bei 16:9 also 1920); der QPainter skaliert auf die
// tatsächliche Fläche. Alle Flächen sind deckend, damit Chroma-Key im
// Bildmischer sauber trennt (keine halbtransparenten Ränder auf der Key-Farbe).
#include "videoausgabe.h"
#include "videofernsteuerung.h"

#include "demo.h"
#include "flaggen.h"
#include "kern/gesamtergebnis.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QEvent>
#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QKeyEvent>
#include <QLineEdit>
#include <QJsonObject>
#include <QLinearGradient>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPixmap>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTime>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace tz {

namespace {

constexpr double kHoehe = 1080.0; // gedachte Rasterhöhe
constexpr double kRand = 96.0;    // seitlicher Sicherheitsrand (5 % von 1920)
constexpr double kRandOben = 64.0;
constexpr double kRandUnten = 64.0;

QFont schrift(double pixel, bool fett)
{
    QFont f;
    f.setFamilies({QStringLiteral("Helvetica Neue"), QStringLiteral("Segoe UI"), QStringLiteral("Arial"),
                   QStringLiteral("Liberation Sans")});
    f.setPixelSize(std::max(1, static_cast<int>(std::lround(pixel))));
    f.setBold(fett);
    f.setStyleStrategy(QFont::PreferAntialias);
    return f;
}

// Text in `r` einpassen: zu lang → mit „…“ gekürzt.
void text(QPainter &p, const QRectF &r, const QString &t, const QFont &f, const QColor &farbe,
          Qt::Alignment ausrichtung = Qt::AlignLeft | Qt::AlignVCenter)
{
    if (t.isEmpty() || r.width() <= 0)
        return;
    p.setFont(f);
    p.setPen(farbe);
    const QFontMetricsF fm(f);
    p.drawText(r, static_cast<int>(ausrichtung | Qt::TextSingleLine), fm.elidedText(t, Qt::ElideRight, r.width()));
}

// Schrift verkleinern (bis `kleinste`), bis `t` in `breite` passt; erst danach kürzt text().
QFont passend(QFont f, const QString &t, double breite, double kleinste)
{
    while (f.pixelSize() > kleinste && QFontMetricsF(f).horizontalAdvance(t) > breite)
        f.setPixelSize(f.pixelSize() - 2);
    return f;
}

// Name in `r`: erst die Schrift verkleinern (bis `kleinste`), dann die nächste
// kürzere Fassung nehmen. So bleiben die Nachnamen beider Partner ganz; erst
// wenn auch die kürzeste Fassung bei 24 nicht passt, kürzt text() mit „…“.
void name(QPainter &p, const QRectF &r, const QString &voll, const QStringList &kurz, const QFont &f, double kleinste,
          const QColor &farbe)
{
    QString letzte = voll;
    for (const QString &t : QStringList{voll} + kurz) {
        const QFont g = passend(f, t, r.width(), kleinste);
        if (QFontMetricsF(g).horizontalAdvance(t) <= r.width()) {
            text(p, r, t, g, farbe);
            return;
        }
        letzte = t;
    }
    text(p, r, letzte, passend(f, letzte, r.width(), 24), farbe);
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
    const QSizeF g = QSizeF(bild.size()).scaled(r.size(), Qt::KeepAspectRatio);
    p.drawImage(QRectF(r.center().x() - g.width() / 2, r.center().y() - g.height() / 2, g.width(), g.height()), bild);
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
    case Videohintergrund::Bild: {
        // Zwischenspeicher: Datei nur bei neuem Pfad laden, Skalierung nur bei
        // neuer Größe (der Uhr-Takt zeichnet jede Sekunde).
        static QString geladenerPfad;
        static QImage bild;
        // Zwei Größen vorhalten: Vorschau und Ausgabe zeichnen abwechselnd.
        static QImage skaliertes[2];
        static QSize groessen[2];
        static int naechster = 0;
        if (geladenerPfad != g.bildPfad) {
            geladenerPfad = g.bildPfad;
            bild = QImage(g.bildPfad);
            skaliertes[0] = skaliertes[1] = QImage();
            groessen[0] = groessen[1] = QSize();
        }
        if (bild.isNull()) {
            p.fillRect(flaeche, Qt::black);
            return;
        }
        int platz = groessen[0] == flaeche.size() ? 0 : groessen[1] == flaeche.size() ? 1 : -1;
        if (platz < 0) {
            platz = naechster;
            naechster = 1 - naechster;
            skaliertes[platz] = bild.scaled(flaeche.size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            groessen[platz] = flaeche.size();
        }
        const QImage &skaliert = skaliertes[platz];
        const QRect quelle((skaliert.width() - flaeche.width()) / 2, (skaliert.height() - flaeche.height()) / 2,
                           flaeche.width(), flaeche.height());
        p.drawImage(flaeche, skaliert, quelle);
        return;
    }
    }
}

// --- Formen (Koordinaten im gedachten Raster, Breite b) ----------------------

void bauchbinde(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g)
{
    const double h = s.untertitel.isEmpty() ? 120.0 : 156.0;
    const double y = kHoehe - kRandUnten - 60.0 - h;
    // Vorgabe 1480; lange Namen verbreitern bis zum Sicherheitsrand, erst dann verkleinern/kürzen.
    const double kennungB = s.kennung.isEmpty() ? 0.0 : 260.0;
    const double flaggeB = s.flagge.isEmpty() ? 0.0 : 160.0; // 132 Flagge + 28 Abstand
    const double bedarf = kennungB + flaggeB + 72.0
        + std::max(QFontMetricsF(schrift(62, true)).horizontalAdvance(s.titel),
                   QFontMetricsF(schrift(38, false)).horizontalAdvance(s.untertitel));
    const double breite = std::min(b - 2 * kRand, std::max(1480.0, bedarf));
    double x = kRand;
    if (!s.kennung.isEmpty()) {
        const QFont kf = schrift(s.untertitel.isEmpty() ? 72 : 84, true);
        const double kb = std::max(h, std::min(360.0, QFontMetricsF(kf).horizontalAdvance(s.kennung) + 56.0));
        const QRectF feld(x, y, kb, h);
        p.fillRect(feld, g.akzent);
        text(p, feld, s.kennung, passend(kf, s.kennung, kb - 32.0, 40), g.balkenVon, Qt::AlignCenter);
        x += kb;
    }
    const QRectF bar(x, y, kRand + breite - x, h);
    balken(p, bar, g);
    p.fillRect(QRectF(bar.left(), bar.bottom() - 8.0, bar.width(), 8.0), g.akzent);
    const double innen = 36.0;
    flagge(p, QRectF(bar.left() + innen, bar.top() + 16.0, 132.0, h - 8.0 - 32.0), s.flagge);
    const QRectF textraum(bar.left() + innen + flaggeB, bar.top(), bar.width() - 2 * innen - flaggeB, h - 8.0);
    if (s.untertitel.isEmpty()) {
        name(p, textraum, s.titel, s.titelKurz, schrift(62, true), 44, g.text);
        return;
    }
    name(p, QRectF(textraum.left(), y + 14.0, textraum.width(), 76.0), s.titel, s.titelKurz, schrift(62, true), 44,
         g.text);
    text(p, QRectF(textraum.left(), y + 88.0, textraum.width(), 52.0), s.untertitel, schrift(38, false),
         mische(g.text, g.balkenBis, 0.18));
}

// Kopfbalken für Liste und Nummern; liefert die Unterkante.
double kopf(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g)
{
    const QRectF r(kRand, kRandOben, b - 2 * kRand, 128.0);
    balken(p, r, g);
    p.fillRect(QRectF(r.left(), r.bottom(), r.width(), 8.0), g.akzent);
    const QRectF innen = r.adjusted(36.0, 0, -36.0, 0);
    if (s.untertitel.isEmpty()) {
        text(p, innen, s.titel, schrift(60, true), g.text);
    } else {
        text(p, QRectF(innen.left(), r.top() + 12.0, innen.width(), 66.0), s.titel, schrift(56, true), g.text);
        text(p, QRectF(innen.left(), r.top() + 76.0, innen.width(), 44.0), s.untertitel, schrift(34, false),
             mische(g.text, g.balkenBis, 0.18));
    }
    return r.bottom() + 8.0;
}

void liste(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g)
{
    double y = kopf(p, b, s, g) + 24.0;
    const double zeilenhoehe = 82.0;
    const double abstand = 8.0;
    const double x = kRand;
    const double breite = b - 2 * kRand;
    const double linksB = 190.0;
    const double rechtsB = std::min(620.0, breite * 0.36);
    const QColor zeileA = mische(g.balkenVon, QColor(0, 0, 0), 0.25);
    const QColor zeileB = mische(g.balkenVon, g.balkenBis, 0.35);
    // Spalte für Flaggen nur, wenn eine Zeile eine hat; Namen bleiben bündig.
    const bool mitFlaggen = std::any_of(s.zeilen.begin(), s.zeilen.end(),
                                        [](const Videozeile &z) { return !z.flagge.isEmpty(); });
    const double flaggeB = mitFlaggen ? 108.0 : 0.0;
    for (qsizetype i = 0; i < s.zeilen.size(); ++i) {
        const Videozeile &z = s.zeilen.at(i);
        const QRectF r(x, y, breite, zeilenhoehe);
        p.fillRect(r, i % 2 == 0 ? zeileA : zeileB);
        const QRectF feld(x, y, linksB, zeilenhoehe);
        p.fillRect(feld, g.akzent);
        text(p, feld, z.links, passend(schrift(46, true), z.links, linksB - 20.0, 30), g.balkenVon, Qt::AlignCenter);
        const double mitteB = breite - linksB - rechtsB - 64.0 - flaggeB;
        flagge(p, QRectF(x + linksB + 24.0, y + 13.0, 88.0, zeilenhoehe - 26.0), z.flagge);
        name(p, QRectF(x + linksB + 32.0 + flaggeB, y, mitteB, zeilenhoehe), z.mitte, z.mitteKurz, schrift(44, true), 32, g.text);
        text(p, QRectF(x + breite - rechtsB - 16.0, y, rechtsB - 16.0, zeilenhoehe), z.rechts,
             passend(schrift(36, false), z.rechts, rechtsB - 16.0, 28),
             mische(g.text, g.balkenBis, 0.18), Qt::AlignRight | Qt::AlignVCenter);
        y += zeilenhoehe + abstand;
    }
}

void nummern(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g)
{
    const double oben = kopf(p, b, s, g) + 40.0;
    const double unten = kHoehe - kRandUnten;
    const int n = static_cast<int>(s.nummern.size());
    if (n == 0)
        return;
    const int spalten = n <= 6 ? n : n <= 12 ? 6 : n <= 24 ? 8 : 12;
    const int zeilen = (n + spalten - 1) / spalten;
    const double luecke = 28.0;
    const double verfuegbarB = b - 2 * kRand;
    const double verfuegbarH = unten - oben;
    const double kachelB = std::min(240.0, (verfuegbarB - (spalten - 1) * luecke) / spalten);
    const double kachelH = std::min(160.0, (verfuegbarH - (zeilen - 1) * luecke) / zeilen);
    const double gesamtB = spalten * kachelB + (spalten - 1) * luecke;
    const double gesamtH = zeilen * kachelH + (zeilen - 1) * luecke;
    const double x0 = (b - gesamtB) / 2.0;
    const double y0 = oben + std::max(0.0, (verfuegbarH - gesamtH) / 3.0); // etwas oberhalb der Mitte
    // Eine Schriftgröße für alle Kacheln, nach der breitesten Nummer.
    QFont f = schrift(kachelH * 0.6, true);
    for (const QString &nr : s.nummern)
        f = passend(f, nr, kachelB - 20.0, 20);
    for (int i = 0; i < n; ++i) {
        const int zeile = i / spalten;
        const int spalte = i % spalten;
        // letzte, unvollständige Zeile mittig
        const int inZeile = zeile == zeilen - 1 ? n - zeile * spalten : spalten;
        const double versatz = (spalten - inZeile) * (kachelB + luecke) / 2.0;
        const QRectF r(x0 + versatz + spalte * (kachelB + luecke), y0 + zeile * (kachelH + luecke), kachelB, kachelH);
        balken(p, r, g);
        p.fillRect(QRectF(r.left(), r.top(), r.width(), 8.0), g.akzent);
        text(p, r.adjusted(0, 8.0, 0, 0), s.nummern.at(i), f, g.text, Qt::AlignCenter);
    }
}

void tafel(QPainter &p, double b, const Videoszene &s, const Videogestaltung &g)
{
    const double breite = std::min(1200.0, b - 2 * kRand);
    const double h = s.untertitel.isEmpty() ? 300.0 : 400.0;
    const QRectF r((b - breite) / 2.0, (kHoehe - h) / 2.0, breite, h);
    balken(p, r, g);
    p.fillRect(QRectF(r.left(), r.top(), r.width(), 12.0), g.akzent);
    const QRectF innen = r.adjusted(48.0, 12.0, -48.0, 0);
    if (s.untertitel.isEmpty()) {
        text(p, innen, s.titel, schrift(150, true), g.text, Qt::AlignCenter);
        return;
    }
    text(p, QRectF(innen.left(), r.top() + 50.0, innen.width(), 190.0), s.titel, schrift(150, true), g.text,
         Qt::AlignCenter);
    text(p, QRectF(innen.left(), r.top() + 262.0, innen.width(), 80.0), s.untertitel, schrift(50, false),
         mische(g.text, g.balkenBis, 0.18), Qt::AlignCenter);
}

// Uhr oben rechts (kollidiert nie mit der Bauchbinde im unteren Drittel).
void uhr(QPainter &p, double b, const QString &zeit, const Videogestaltung &g, bool gross)
{
    const double breite = gross ? 300.0 : 210.0;
    const double h = gross ? 120.0 : 80.0;
    const QRectF r(b - kRand - breite, kRandOben, breite, h);
    balken(p, r, g);
    p.fillRect(QRectF(r.left(), r.bottom() - 6.0, r.width(), 6.0), g.akzent);
    text(p, r.adjusted(0, 0, 0, -6.0), zeit, schrift(gross ? 76 : 50, true), g.text, Qt::AlignCenter);
}

QString dateiName(int nr, Videobild b, const QString &zusatz = QString())
{
    QString n = videobildName(b).toLower();
    n.replace(QStringLiteral("ä"), QStringLiteral("ae"))
        .replace(QStringLiteral("ö"), QStringLiteral("oe"))
        .replace(QStringLiteral("ü"), QStringLiteral("ue"))
        .replace(QStringLiteral("ß"), QStringLiteral("ss"));
    if (!zusatz.isEmpty())
        n += QLatin1Char('-') + zusatz;
    return QStringLiteral("%1-%2.png").arg(nr, 2, 10, QLatin1Char('0')).arg(n);
}

} // namespace

void zeichneVideoszene(QPainter &p, const QRect &flaeche, const Videoszene &s, const Videogestaltung &g)
{
    if (flaeche.isEmpty())
        return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    hintergrund(p, flaeche, g);
    const double k = flaeche.height() / kHoehe;
    const double b = flaeche.width() / k; // gedachte Breite (1920 bei 16:9)
    p.translate(flaeche.topLeft());
    p.scale(k, k);
    p.setClipRect(QRectF(0, 0, b, kHoehe));
    switch (s.form) {
    case Videoform::Leer: break;
    case Videoform::Bauchbinde: bauchbinde(p, b, s, g); break;
    case Videoform::Liste: liste(p, b, s, g); break;
    case Videoform::Nummern: nummern(p, b, s, g); break;
    case Videoform::Tafel: tafel(p, b, s, g); break;
    case Videoform::Uhr: uhr(p, b, s.titel, g, true); break;
    }
    // Zusatzuhr nicht über Kopfbalken (Liste/Nummern) und nicht doppelt.
    if (g.uhrZusatz && (s.form == Videoform::Leer || s.form == Videoform::Bauchbinde || s.form == Videoform::Tafel))
        uhr(p, b, QTime::currentTime().toString(QStringLiteral("HH:mm")), g, false);
    p.restore();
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

    // Langtext-Probe: erfundene lange Namen und ein geteilter Platz.
    {
        Veranstaltung lang = v;
        Turnier &lt = lang.turniere[0];
        const int nr = lt.runden.at(static_cast<std::size_t>(endrunde)).startnummern.at(0);
        for (Starter &st : lang.starter)
            if (const Meldung *m = meldungVon(lt, st.id); m && m->startnummer == nr) {
                st.partner.vorname = "Maximilian-Alexander";
                st.partner.nachname = "von Hohenberg-Schwarzenfeld";
                st.partnerin.vorname = "Annemarie-Charlotte";
                st.partnerin.nachname = "Müller-Lüdenscheidt";
                st.verein.name = "Tanzsportgemeinschaft Blau-Weiß-Rot Beispielstadt-Nord e. V.";
            }
        Videowahl w = basis;
        w.bild = Videobild::Paar;
        w.startnummer = nr;
        schreibe(lang, w, QStringLiteral("lang-paar.png"));
        w.bild = Videobild::Ergebnis;
        w.seite = 0;
        schreibe(lang, w, QStringLiteral("lang-ergebnis.png"));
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
        probe({"Club", "TBW", "XXX"}, ft, QString(), QStringLiteral("unbekannte Nation wird nicht geraten"));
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

    // Fernsteuerung (Stream Deck): Befehle über echtes HTTP am eigenen Rechner.
    {
        VideoSteuerung st(v);
        st.setzeTurnier(0);
        VideoFernsteuerung fern(st, QStringLiteral("probe"));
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
        probe(rufe(QStringLiteral("probe/umschalten/paar")) == 200 && st.sendewahl().bild == Videobild::Nichts,
              QStringLiteral("Umschalten blendet die laufende Einblendung aus"));
        probe(rufe(QStringLiteral("probe/infotext?zeile1=Gr%C3%BC%C3%9Fe%20%26%20Dank")) == 200
                  && st.szene().titel == QStringLiteral("Grüße & Dank"),
              QStringLiteral("Infotext mit Umlauten"));
        st.waehle(Videobild::Nichts);
        probe(rufe(QStringLiteral("probe/senden")) == 409, QStringLiteral("leere Vorschau lässt sich nicht senden"));
        probe(rufe(QStringLiteral("probe/umschalten/quatsch")) == 404 && rufe(QStringLiteral("probe/quatsch")) == 404,
              QStringLiteral("unbekannte Befehle"));
    }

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
    return fehler;
}

} // namespace tz
