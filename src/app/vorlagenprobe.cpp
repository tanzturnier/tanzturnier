// Vorschau und Prüfung einer Videovorlage mit Beispieldaten (siehe vorlagenprobe.h).
#include "vorlagenprobe.h"

#include <QCoreApplication>
#include <QBuffer>
#include <QCryptographicHash>
#include <QFontMetricsF>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <map>

namespace tz {

namespace {

// Nur deutsch wie videoformat.cpp: Leser ist der Assistent, nicht der Anwender.
QString befund(const char *t) { return QString::fromUtf8(t); }

// Graues Feld mit den Maßen des Originals; `wort` steht darin.
Vorlagenbild platzhalterbild(QSize g, const QString &wort)
{
    g = g.isEmpty() ? QSize(480, 240) : g.scaled(480, 480, Qt::KeepAspectRatio).expandedTo(QSize(8, 8));
    QImage b(g, QImage::Format_ARGB32_Premultiplied);
    b.fill(QColor(150, 154, 160));
    QPainter p(&b);
    p.setPen(QPen(QColor(90, 94, 100), 6));
    p.drawRect(b.rect().adjusted(3, 3, -4, -4));
    QFont f;
    f.setFamilies({QStringLiteral("Inter"), QStringLiteral("Arial")});
    f.setBold(true);
    f.setPixelSize(std::max(6, std::min(g.height() / 3, g.width() / 5)));
    p.setFont(f);
    p.drawText(b.rect(), Qt::AlignCenter, wort);
    p.end();
    Vorlagenbild v;
    v.typ = QStringLiteral("png");
    QBuffer puffer(&v.daten);
    puffer.open(QIODevice::WriteOnly);
    b.save(&puffer, "PNG");
    v.kennung = QString::fromLatin1(QCryptographicHash::hash(v.daten, QCryptographicHash::Sha256).toHex());
    return v;
}

std::shared_ptr<const Videovorlage> hergerichtet(const std::shared_ptr<const Videovorlage> &v, const Vorschauwunsch &w)
{
    auto x = std::make_shared<Videovorlage>(v ? *v : Videovorlage());
    if (!w.bilderZeigen) {
        QMap<QString, QString> neu;
        for (Vorlagenbild &b : x->bilder) {
            const QString alt = b.kennung;
            b = platzhalterbild(QImage::fromData(b.daten).size(), alt == x->stil.logo ? QStringLiteral("LOGO") : befund("BILD"));
            neu[alt] = b.kennung;
        }
        x->stil.logo = neu.value(x->stil.logo);
        for (Vorlagenlayout &l : x->layouts)
            for (Vorlagenelement &e : l.elemente)
                e.bild = neu.value(e.bild);
    }
    if (!w.logo) {
        x->stil.logo.clear();
    } else if (x->stil.logo.isEmpty()) {
        const Vorlagenbild b = platzhalterbild({}, QStringLiteral("LOGO"));
        x->bilder << b;
        x->stil.logo = b.kennung;
    }
    meldeVorlageAn(*x);
    return x;
}

double helligkeit(const QColor &c)
{
    const auto k = [](double x) { return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4); };
    return 0.2126 * k(c.redF()) + 0.7152 * k(c.greenF()) + 0.0722 * k(c.blueF());
}

double kontrast(const QColor &a, const QColor &b)
{
    const double x = helligkeit(a), y = helligkeit(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

QColor farbeBei(const Zeichenteil &f, const QPointF &p)
{
    const double t = std::clamp(f.senkrecht ? (p.y() - f.feld.top()) / std::max(1.0, f.feld.height()) : (p.x() - f.feld.left()) / std::max(1.0, f.feld.width()), 0.0, 1.0);
    const auto m = [t](int a, int b) { return static_cast<int>(std::lround(a + (b - a) * t)); };
    return QColor(m(f.farbe.red(), f.farbeBis.red()), m(f.farbe.green(), f.farbeBis.green()), m(f.farbe.blue(), f.farbeBis.blue()));
}

} // namespace

Videoszene probeszene(const std::shared_ptr<const Videovorlage> &v, const Vorschauwunsch &w)
{
    Videoszene s = videoBeispielszene(w.einblendung, w.langeNamen, w.zeilen);
    static const QString laender[] = {QStringLiteral("land/GER"), QStringLiteral("land/ITA"), QStringLiteral("land/POL"), QStringLiteral("land/AUT")};
    const bool mitFlaggen = s.form == Videoform::Bauchbinde || s.form == Videoform::Liste || s.form == Videoform::Podest;
    if (mitFlaggen && w.einblendung != Videobild::Infotext && w.einblendung != Videobild::Tanz && w.einblendung != Videobild::AlsNaechstes
        && w.einblendung != Videobild::Zeitplan) {
        if (s.form == Videoform::Bauchbinde)
            s.flagge = !w.flagge ? QString() : s.flagge.isEmpty() ? laender[0] : s.flagge;
        for (qsizetype i = 0; i < s.zeilen.size(); ++i)
            s.zeilen[i].flagge = !w.flagge ? QString() : s.zeilen.at(i).flagge.isEmpty() ? laender[i % 4] : s.zeilen.at(i).flagge;
    }
    return mitVorlage(s, hergerichtet(v, w));
}

QImage vorlagenvorschau(const std::shared_ptr<const Videovorlage> &v, const Vorschauwunsch &w)
{
    const int b = std::clamp(w.breite, 320, 1920);
    QImage bild(b, b * 9 / 16, QImage::Format_RGB32);
    Videogestaltung g;
    g.hintergrund = Videohintergrund::Keyfarbe;
    g.keyfarbe = QColor(118, 122, 128);
    const Videoszene s = probeszene(v, w);
    QPainter p(&bild);
    if (w.ms < 0)
        zeichneVideoszene(p, bild.rect(), s, g);
    else
        zeichneVideouebergang(p, bild.rect(), Videoszene(), s, w.ms, g);
    return bild;
}

QList<Probebefund> pruefeDarstellung(const std::shared_ptr<const Videovorlage> &v, Videobild b)
{
    QList<Probebefund> aus;
    const Vorlagenlayout mitgeliefert = elementlayout(b);
    QStringList bekannteTexte;
    for (const Vorlagenelement &e : mitgeliefert.elemente)
        if (e.art == Elementart::Text)
            bekannteTexte << e.text;

    // Je Art und Element nur der schlimmste Fall, mit dem Umstand, unter dem er auftritt.
    struct Fall {
        double wert = 0;
        QString text;
        bool schwer = false, normal = false;
    };
    std::map<std::pair<int, int>, Fall> faelle;
    enum { Klein, Gekuerzt, Hoch, Kontrast, Frei, Verdeckt, Ueberlappt, Rand, Leer, Doppelnummer };

    for (int lauf = 0; lauf < 4; ++lauf) {
        Vorschauwunsch w;
        w.einblendung = b;
        w.langeNamen = lauf % 2 == 1;
        w.logo = w.flagge = lauf < 2;
        const Videoszene s = probeszene(v, w);
        const Videoszene t = istRandstueck(b) ? randszene(s, b) : s;
        const Vorlagenlayout *l = layoutDer(t);
        if (!l)
            break;
        const QList<Zeichenteil> teile = zeichenliste(s, Videogestaltung());
        const auto nummer = [l](const Zeichenteil &z) {
            const qsizetype i = z.element - l->elemente.constData();
            return i >= 0 && i < l->elemente.size() ? static_cast<int>(i) : -1;
        };
        const auto merke = [&](int art, int nr, double wert, bool schwer, const QString &text) {
            const auto [it, neu] = faelle.try_emplace({art, nr});
            if (neu || wert > it->second.wert)
                it->second = {wert, text, schwer, it->second.normal};
            it->second.normal |= !w.langeNamen;
        };
        const auto name = [&](int nr) {
            const Vorlagenelement &e = l->elemente.at(nr);
            return befund("Element %1 („%2“)").arg(nr).arg(e.name.isEmpty() ? elementartName(e.art) : e.name);
        };
        const QRectF sicher(96, 54, 1728, 972);
        for (qsizetype i = 0; i < teile.size(); ++i) {
            const Zeichenteil &z = teile.at(i);
            const int nr = nummer(z);
            if (nr < 0) // Tafel oder Uhr am Rand neben einer anderen Einblendung
                continue;
            const Vorlagenelement &e = *z.element;
            if (e.art != Elementart::Flaeche && e.art != Elementart::Bild && !sicher.adjusted(-1, -1, 1, 1).contains(z.feld)
                && !(e.art == Elementart::Flagge && !w.flagge) && !(e.art == Elementart::Logo && !w.logo))
                merke(Rand, nr, 1, false, befund("%1 steht außerhalb des Sicherheitsrands (x 96 bis 1824, y 54 bis 1026). Dort schneiden manche Bildschirme ab.").arg(name(nr)));
            if (!z.text)
                continue;
            const bool haupttext = e.text.contains(QLatin1String("{titel}")) || e.text.contains(QLatin1String("{mitte}"));
            // 1080 Zeilen auf einem Fernseher: Unter 18 liest es niemand, Namen brauchen mehr.
            if (const int klein = haupttext && s.form != Videoform::Punkte ? 24 : 18; z.groesse < klein)
                merke(Klein, nr, 1000 - z.groesse, z.groesse < 14, befund("%1 erscheint in Schriftgröße %2, das ist am Bildschirm kaum lesbar (mindestens %3). Mehr Breite, „zweizeilig“ oder ein größerer Wert für die kleinste Schrift hilft.").arg(name(nr)).arg(z.groesse).arg(klein));
            if (z.gekuerzt)
                merke(Gekuerzt, nr, 1, !w.langeNamen, befund("%1 passt nicht und endet mit „…“.").arg(name(nr)));
            if (z.groesse * 1.21 > z.feld.height() + 4)
                merke(Hoch, nr, z.groesse, false, befund("%1: Schriftgröße %2 braucht etwa %3 Höhe, das Feld hat %4. Die Schrift ragt über ihr Feld.").arg(name(nr)).arg(z.groesse).arg(std::ceil(z.groesse * 1.21)).arg(std::round(z.feld.height())));
            // Untergrund links, in der Mitte und rechts der Schrift.
            double schwach = 99;
            int frei = 0, verdeckt = 0;
            for (const double x : {0.03, 0.5, 0.97}) {
                const QPointF p(z.feld.left() + z.feld.width() * x, z.feld.center().y());
                const Zeichenteil *unter = nullptr;
                for (qsizetype k = 0; k < i; ++k)
                    if (!teile.at(k).text && teile.at(k).feld.contains(p) && teile.at(k).element->deckkraft > 0.5 && teile.at(k).farbe.alpha() > 127)
                        unter = &teile.at(k);
                const bool baustein = std::any_of(l->elemente.begin(), l->elemente.end(), [&](const Vorlagenelement &q) { return q.art == Elementart::Baustein && q.feld.contains(p); });
                if (!unter)
                    frei += !baustein;
                else if (unter->element->art == Elementart::Flaeche)
                    schwach = std::min(schwach, kontrast(z.farbe, farbeBei(*unter, p)));
                for (qsizetype k = i + 1; k < teile.size(); ++k)
                    if (teile.at(k).element->art == Elementart::Flaeche && teile.at(k).feld.contains(p) && teile.at(k).element->deckkraft > 0.5 && teile.at(k).farbe.alpha() > 127) {
                        ++verdeckt;
                        break;
                    }
            }
            if (schwach < 3.0)
                merke(Kontrast, nr, 100 - schwach, schwach < 1.8, befund("%1 hebt sich kaum vom Untergrund ab (Kontrast %2 zu 1, nötig sind 3).").arg(name(nr)).arg(schwach, 0, 'f', 1));
            if (frei > 0)
                merke(Frei, nr, frei, false, befund("%1 steht ganz oder teilweise ohne Fläche dahinter. Über einem Videobild ist das schlecht lesbar, und eine Key-Farbe lässt farbige Säume.").arg(name(nr)));
            if (verdeckt > 0)
                merke(Verdeckt, nr, verdeckt, true, befund("%1 wird von einer Fläche verdeckt, die weiter vorn liegt.").arg(name(nr)));
            for (qsizetype k = 0; k < i; ++k) {
                const Zeichenteil &y = teile.at(k);
                if (!y.text || y.element == z.element || nummer(y) < 0)
                    continue;
                // Von der Höhe zählt nur, was die Schrift einnimmt.
                const auto kern = [](const Zeichenteil &q) { const double h = std::min(q.feld.height(), q.groesse * 0.75); return QRectF(q.feld.left(), q.feld.center().y() - h / 2, q.feld.width(), h); };
                if (const QRectF schnitt = kern(z) & kern(y); schnitt.width() > 4 && schnitt.height() > 4)
                    merke(Ueberlappt, nr, schnitt.width(), true, befund("%1 überdeckt den Text von %2.").arg(name(nr), name(nummer(y))));
            }
            if (e.text.contains(QLatin1String("{nr}")) && z.zeile >= 0 && !fuellePlatzhalter(QStringLiteral("{links}"), t, z.zeile).isEmpty()
                && std::any_of(teile.begin(), teile.end(), [&](const Zeichenteil &q) { return q.text && q.zeile == z.zeile && q.element->text.contains(QLatin1String("{links}")); }))
                merke(Doppelnummer, nr, 1, false, befund("%1 zeigt die Zeilennummer {nr} neben {links}. In {links} steht schon der Platz oder die Startnummer; so erscheinen zwei Nummern nebeneinander.").arg(name(nr)));
        }
        if (lauf == 0)
            for (int nr = 0; nr < l->elemente.size(); ++nr) {
                const Vorlagenelement &e = l->elemente.at(nr);
                if (e.art == Elementart::Text && e.bedingung == Zeigebedingung::Immer && !bekannteTexte.contains(e.text)
                    && fuellePlatzhalter(e.text, t, e.jeZeile ? 0 : -1).trimmed().isEmpty())
                    merke(Leer, nr, 1, false, befund("%1 bleibt in dieser Einblendung leer: „%2“ hat hier keinen Inhalt.").arg(name(nr), e.text));
            }
        if (lauf == 0)
            for (const QString &m : vorlagenmaengel(s))
                aus << Probebefund{true, m};
    }
    for (const auto &[k, f] : faelle)
        aus << Probebefund{f.schwer, f.normal ? f.text : f.text + QLatin1Char(' ') + befund("Nur bei langen Namen.")};
    // Über den Alphakanal entscheidet das gezeichnete Bild, mit den Bildern der Vorlage und ohne Platzhalterlogo.
    if (v) {
        Vorschauwunsch w;
        w.einblendung = b;
        w.logo = !v->stil.logo.isEmpty();
        if (videoBrauchtAlpha(probeszene(v, w), Videogestaltung()))
            aus << Probebefund{false, befund("Ränder sind weich oder Teile durchscheinend. Das geht nur über NDI oder SDI sauber, nicht über eine Key-Farbe.")};
    }
    std::stable_sort(aus.begin(), aus.end(), [](const Probebefund &a, const Probebefund &c) { return a.schwer > c.schwer; });
    return aus;
}

} // namespace tz
