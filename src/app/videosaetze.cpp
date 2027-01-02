#include "videosaetze.h"

#include "kern/modell.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("tz", text); }

QByteArray inhaltVon(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QString satzordner(const QString &kennung)
{
    return QStringLiteral(":/videosaetze/") + kennung.mid(static_cast<int>(sizeof(kVideosatz)) - 1);
}

QJsonObject satzdatei(const QString &kennung)
{
    return QJsonDocument::fromJson(inhaltVon(satzordner(kennung) + QStringLiteral("/vorlage.json"))).object();
}

struct Geladen {
    QString kennung;
    QRect inhalt; // im Original
    QSize voll;
};

// Bild lesen, bereinigen und in die Vorlage nehmen; leere Kennung bei Fehler oder leerem Bild.
Geladen nimmGrafik(Videovorlage &v, const QString &pfad, QString *fehler)
{
    const QImage roh(pfad);
    if (roh.isNull()) {
        if (fehler)
            *fehler = tr("„%1“ lässt sich nicht als Bild lesen.").arg(QFileInfo(pfad).fileName());
        return {};
    }
    Geladen g;
    g.voll = roh.size();
    if (!roh.hasAlphaChannel()) {
        g.inhalt = roh.rect();
        g.kennung = nimmBildAuf(v, pfad, fehler);
        return g;
    }
    QImage bild = bereinigeGrafik(roh, &g.inhalt);
    if (g.inhalt.isEmpty())
        return g;
    if (bild.width() > 3840 || bild.height() > 2160) // wie nimmBildAuf: mehr als 4K nützt nichts
        bild = bild.scaled(3840, 2160, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray daten;
    QBuffer puffer(&daten);
    puffer.open(QIODevice::WriteOnly);
    bild.save(&puffer, "PNG");
    g.kennung = nimmBildAuf(v, daten, QStringLiteral("png"), bild);
    return g;
}

const Grafikdatei *dateiNamens(const QList<Grafikdatei> &dateien, const QString &name)
{
    const auto it = std::find_if(dateien.begin(), dateien.end(), [&name](const Grafikdatei &d) {
        return QFileInfo(d.pfad).fileName().compare(name, Qt::CaseInsensitive) == 0;
    });
    return it == dateien.end() ? nullptr : &*it;
}

// Vorschlag nach dem Dateinamen; deutsche und englische Wörter, wie sie in Grafiksätzen vorkommen.
void ordneZu(Grafikdatei &d)
{
    const QString n = QFileInfo(d.pfad).completeBaseName().toLower();
    const auto hat = [&n](std::initializer_list<const char *> worte) {
        return std::any_of(worte.begin(), worte.end(), [&n](const char *w) { return n.contains(QString::fromUtf8(w)); });
    };
    const auto nimm = [&d](Videobild b) {
        d.ziel = Grafikziel::Einblendung;
        d.einblendung = b;
    };
    const bool grund = hat({"background", "hintergrund"});
    d.ebene = grund ? 0 : 1;
    if (hat({"kiss", "cry"}))
        nimm(Videobild::KissAndCry);
    else if (hat({"podest", "podium"}))
        nimm(Videobild::Podest);
    else if (hat({"official", "offiziell"}))
        nimm(Videobild::Offizieller);
    else if (hat({"couple", "paar"}))
        nimm(Videobild::Paar);
    else if (hat({"locator", "tafel"}))
        nimm(kRandTafel);
    else if (hat({"free text", "freitext", "infotext"}))
        nimm(Videobild::Infotext);
    else if (hat({"standing", "wertung", "score"}))
        nimm(Videobild::Wertung);
    else if (hat({"result", "ergebnis"}))
        nimm(Videobild::Ergebnis);
    else if (hat({"starting", "startliste", "qualifi"}))
        nimm(Videobild::Qualifizierte);
    else if (hat({"dance", "tanz"}))
        nimm(Videobild::Tanz);
    else if (hat({"clock", "uhr"}))
        nimm(Videobild::Uhr);
    else if (grund)
        d.ziel = Grafikziel::AlleListen;
    else if (hat({"mainbar", "lower", "bauchbinde"}))
        d.ziel = Grafikziel::AlleBauchbinden;
    const bool liste = d.ziel == Grafikziel::Einblendung && videoformVon(d.einblendung) == Videoform::Liste;
    d.jeZeile = liste && !grund && !hat({"title", "titel", "kopf", "head"}) && hat({"bar", "zeile", "row", "balken"});
}

} // namespace

const QList<Videosatz> &videosaetze()
{
    // Eigennamen der Verbände, in jeder Sprache gleich.
    static const QList<Videosatz> liste{
        {QStringLiteral("satz:dtv"), QStringLiteral("DTV")},
        {QStringLiteral("satz:wdsf-world-european"), QStringLiteral("WDSF World and European Championship")},
        {QStringLiteral("satz:wdsf-grandslam"), QStringLiteral("WDSF GrandSlam")},
        {QStringLiteral("satz:wdsf-open"), QStringLiteral("WDSF Open")},
        {QStringLiteral("satz:wdsf-pd"), QStringLiteral("WDSF Professional Division")},
    };
    return liste;
}

std::shared_ptr<const Videovorlage> videosatz(const QString &kennung)
{
    static QHash<QString, std::shared_ptr<const Videovorlage>> geladen;
    if (const auto it = geladen.constFind(kennung); it != geladen.constEnd())
        return *it;
    if (std::none_of(videosaetze().begin(), videosaetze().end(), [&kennung](const Videosatz &s) { return s.kennung == kennung; }))
        return nullptr;
    // Bilder und Schriften stehen in der Datei nur mit Namen; ab hier ist sie eine gewöhnliche Vorlage.
    QJsonObject o = satzdatei(kennung);
    const auto fuelle = [&o](const char *feld, const QString &ordner) {
        QJsonArray neu;
        for (const QJsonValue &w : o[QLatin1String(feld)].toArray()) {
            QJsonObject x = w.toObject();
            const QString datei = x["datei"].toString();
            x["typ"] = QFileInfo(datei).suffix();
            x["daten"] = QString::fromLatin1(inhaltVon(ordner + QLatin1Char('/') + datei).toBase64());
            neu.append(x);
        }
        o[QLatin1String(feld)] = neu;
    };
    fuelle("bilder", satzordner(kennung));
    fuelle("schriften", QStringLiteral(":/schrift"));
    auto v = std::make_shared<Videovorlage>();
    if (!vorlageAusJson(o, *v)) {
        qWarning("Mitgelieferte Videovorlage %s nicht lesbar", qPrintable(kennung));
        return nullptr;
    }
    meldeVorlageAn(*v);
    geladen.insert(kennung, v);
    return v;
}

QString vorgeschlagenerVideosatz(const Turnier &t)
{
    if (verbandDesTurniers(t) == Verband::TAF)
        return {}; // kein mitgelieferter Satz passt
    if (verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
        return QStringLiteral("satz:dtv");
    const std::string f = wdsfGrundform(t.turnierform);
    const QStringList worte = QString::fromStdString(t.turnierform + ' ' + t.titel + ' ' + t.startgruppe).toUpper().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (worte.contains(QLatin1String("PD")) || worte.join(QLatin1Char(' ')).contains(QLatin1String("PROFESSIONAL DIVISION")))
        return QStringLiteral("satz:wdsf-pd");
    if (f == "WDSF Grand Slam")
        return QStringLiteral("satz:wdsf-grandslam");
    if (f == "WDSF WM" || f == "WDSF KM" || f == "WDSF SubKM" || f == "WDSF World Cup" || f == "WDSF Continental Cup")
        return QStringLiteral("satz:wdsf-world-european");
    return QStringLiteral("satz:wdsf-open");
}

QImage bereinigeGrafik(const QImage &bild, QRect *inhalt)
{
    QImage b = bild.convertToFormat(QImage::Format_RGBA8888);
    int links = b.width(), rechts = -1, oben = b.height(), unten = -1;
    for (int y = 0; y < b.height(); ++y) {
        uchar *z = b.scanLine(y);
        for (int x = 0; x < b.width(); ++x) {
            uchar *p = z + 4 * x;
            if (p[3] <= 2) {
                p[0] = p[1] = p[2] = p[3] = 0;
                continue;
            }
            links = std::min(links, x);
            rechts = std::max(rechts, x);
            oben = std::min(oben, y);
            unten = y;
        }
    }
    const QRect r = rechts < 0 ? QRect() : QRect(QPoint(links, oben), QPoint(rechts, unten));
    if (inhalt)
        *inhalt = r;
    return r.isEmpty() ? QImage() : b.copy(r);
}

QList<Grafikdatei> grafikenIn(const QString &ordner)
{
    QList<Grafikdatei> liste;
    const QDir d(ordner);
    for (const QFileInfo &f : d.entryInfoList({QStringLiteral("*.png"), QStringLiteral("*.jpg"), QStringLiteral("*.jpeg")}, QDir::Files | QDir::Readable,
                                              QDir::Name | QDir::IgnoreCase)) {
        Grafikdatei g;
        g.pfad = f.absoluteFilePath();
        g.groesse = QImageReader(g.pfad).size();
        if (g.groesse.isEmpty())
            continue;
        ordneZu(g);
        liste << g;
    }
    return liste;
}

QStringList saetzeMitDateinamen(const QList<Grafikdatei> &dateien)
{
    QStringList aus;
    for (const Videosatz &s : videosaetze()) {
        const QJsonArray bilder = satzdatei(s.kennung)["bilder"].toArray();
        const auto da = std::count_if(bilder.begin(), bilder.end(), [&dateien](const QJsonValue &b) { return dateiNamens(dateien, b["original"].toString()); });
        const auto originale = std::count_if(bilder.begin(), bilder.end(), [](const QJsonValue &b) { return !b["original"].toString().isEmpty(); });
        if (originale > 0 && 2 * da >= originale)
            aus << s.kennung;
    }
    return aus;
}

namespace {

// Setzt das neue Bild überall dorthin, wo das Bild `alt` des Satzes stand (`w`: dessen Angaben in der Satzdatei).
void ersetzeBild(Videovorlage &v, const QString &alt, double altBreite, const QJsonValue &w, const Geladen &neu)
{
    // Beide Bilder sind beschnitten: über das ganze Original zurückrechnen, wohin der neue Ausschnitt gehört.
    for (Vorlagenlayout &l : v.layouts) {
        for (Vorlagenelement &e : l.elemente) {
            if (e.art != Elementart::Bild || e.bild != alt)
                continue;
            const double k = e.feld.width() / altBreite;
            const QPointF ursprung(e.feld.x() - w["x"].toDouble() * k, e.feld.y() - w["y"].toDouble() * k);
            const double kNeu = k * w["breite"].toDouble() / neu.voll.width();
            e.feld = QRectF(ursprung.x() + neu.inhalt.x() * kNeu, ursprung.y() + neu.inhalt.y() * kNeu, std::max(1.0, neu.inhalt.width() * kNeu),
                            std::max(1.0, neu.inhalt.height() * kNeu));
            e.bild = neu.kennung;
        }
        l.elemente.removeIf([](const Vorlagenelement &e) { return e.art == Elementart::Bild && e.bild.isEmpty(); }); // ganz durchsichtig
    }
}

QList<Videobild> zieleVon(const Grafikdatei &d)
{
    QList<Videobild> ziele;
    if (d.ziel == Grafikziel::Einblendung)
        ziele << d.einblendung;
    else
        for (const Videobild b : alleVideobilder())
            if (videoformVon(b) == (d.ziel == Grafikziel::AlleListen ? Videoform::Liste : Videoform::Bauchbinde))
                ziele << b;
    if (d.ziel == Grafikziel::AlleListen && !d.jeZeile)
        ziele << kStartnummern;
    return ziele;
}

// Ein Bildelement mit dieser Grafik, an seinem Platz in der Einblendung.
Vorlagenelement grafikelement(const Grafikdatei &d, const Geladen &g, Videobild b)
{
    // Im Seitenverhältnis des Bildes = ganzes Bild, die Lage stimmt schon. Sonst ein Einzelteil in seiner Größe.
    const bool ganz = std::abs(g.voll.width() * 9.0 - g.voll.height() * 16.0) < 16.0 && g.voll.width() >= 1280;
    const double k = ganz ? 1920.0 / g.voll.width() : std::min(1.0, 1728.0 / g.inhalt.width());
    Vorlagenelement e = neuesElement(Elementart::Bild);
    e.name = QFileInfo(d.pfad).completeBaseName();
    e.bild = g.kennung;
    e.einpassen = Einpassen::Strecken;
    e.jeZeile = d.jeZeile && vorlagenzeilen(videoBeispielszene(b)) > 0;
    const QSizeF gr(g.inhalt.width() * k, g.inhalt.height() * k);
    const bool unten = videoformVon(b) == Videoform::Bauchbinde && !istRandstueck(b);
    e.feld = ganz ? QRectF(g.inhalt.x() * k, g.inhalt.y() * k, gr.width(), gr.height())
                  : QRectF(QPointF(96, unten ? 1016 - gr.height() : e.jeZeile ? 200 : 64), gr);
    return e;
}

} // namespace

bool vorlageWieSatz(const QString &satz, const QList<Grafikdatei> &dateien, Videovorlage &v, QStringList *uebernommen, QString *fehler)
{
    const std::shared_ptr<const Videovorlage> muster = videosatz(satz);
    if (!muster)
        return false;
    v = *muster;
    for (const QJsonValue &w : satzdatei(satz)["bilder"].toArray()) {
        const QString original = w["original"].toString(), alt = w["kennung"].toString();
        if (original.isEmpty()) // vom Programm ergänzt, in den Grafiken der Verbände gibt es dieses Bild nicht
            continue;
        const Grafikdatei *d = dateiNamens(dateien, original);
        if (!d) {
            if (uebernommen)
                *uebernommen << original;
            continue;
        }
        const Geladen neu = nimmGrafik(v, d->pfad, fehler);
        if (neu.kennung.isEmpty() && !neu.inhalt.isEmpty())
            return false;
        if (neu.voll.isEmpty())
            return false;
        const auto altesBild = std::find_if(muster->bilder.begin(), muster->bilder.end(), [&alt](const Vorlagenbild &b) { return b.kennung == alt; });
        const double altBreite = altesBild == muster->bilder.end() ? 0 : vorlagenbild(alt, muster.get()).width();
        if (altBreite <= 0)
            continue;
        ersetzeBild(v, alt, altBreite, w, neu);
    }
    entferneUnbenutzteBilder(v);
    v.kennung.clear();
    v.name.clear();
    return true;
}

bool vorlageAusGrafiken(const QList<Grafikdatei> &dateien, Videovorlage &v, QString *fehler)
{
    v = Videovorlage();
    QList<Grafikdatei> folge = dateien;
    std::stable_sort(folge.begin(), folge.end(), [](const Grafikdatei &a, const Grafikdatei &b) { return a.ebene < b.ebene; });
    QMap<int, QList<Vorlagenelement>> bilder; // Einblendung → hinten nach vorn
    for (const Grafikdatei &d : std::as_const(folge)) {
        if (d.ziel == Grafikziel::Keins)
            continue;
        const Geladen g = nimmGrafik(v, d.pfad, fehler);
        if (g.voll.isEmpty() || (g.kennung.isEmpty() && !g.inhalt.isEmpty()))
            return false;
        if (g.kennung.isEmpty())
            continue; // ganz durchsichtig
        for (const Videobild b : zieleVon(d))
            bilder[static_cast<int>(b)] << grafikelement(d, g, b);
    }
    if (bilder.isEmpty()) {
        if (fehler)
            *fehler = tr("Keiner Grafik ist eine Einblendung zugeordnet.");
        return false;
    }
    for (auto it = bilder.constBegin(); it != bilder.constEnd(); ++it) {
        Vorlagenlayout l = elementlayout(static_cast<Videobild>(it.key()));
        l.elemente.removeIf([](const Vorlagenelement &e) { return e.art != Elementart::Text && e.art != Elementart::Flagge; });
        for (Vorlagenelement &e : l.elemente)
            e.folgt.clear(); // die Balken, denen die Texte folgten, gibt es nicht mehr
        l.elemente = it.value() + l.elemente;
        v.layouts.insert(it.key(), l);
    }
    return true;
}

} // namespace tz
