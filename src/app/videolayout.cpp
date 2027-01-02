#include "videolayout.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace tz {

namespace {

constexpr double kBreite = 1920.0, kHoehe = 1080.0;
constexpr double kUnten = 1026.0; // Sicherheitsrand

bool istLogoplatte(const Vorlagenelement &e) { return e.art == Elementart::Flaeche && e.farbe.stil == QLatin1String("logoplatte"); }

// Auf 4 Rasterpunkte; Kanten und Mitte fangen sich am Sicherheitsrand und an der Bildmitte.
double raste(double x, double groesse, double ganz, double rand)
{
    for (const double ziel : {rand, ganz - rand - groesse, (ganz - groesse) / 2, 0.0, ganz - groesse})
        if (std::abs(x - ziel) <= 6)
            return ziel;
    return std::round(x / 4) * 4;
}

// Eine Fläche nach Text: Was gezogen wird, ist ihre Mindestbreite. Linie, Text und Logo gehen mit.
void setzeMindestbreite(Vorlagenlayout &l, int index, const QRectF &feld, const QRectF &alt)
{
    const QString folgt = l.elemente.at(index).folgt;
    const double anfang = l.elemente.at(index).feld.left(), links = feld.left() - alt.left();
    const double mehr = std::abs(links) < 0.5 ? std::max(0.0, feld.width() - l.elemente.at(index).feld.width()) : 0.0;
    for (int i = 0; i < l.elemente.size(); ++i) {
        Vorlagenelement &x = l.elemente[i];
        if (i != index && (folgt.isEmpty() || x.folgt != folgt))
            continue;
        if (x.mindestbreite > 0 && x.feld.left() == anfang) {
            x.feld.adjust(links, 0, mehr, 0);
            x.mindestbreite = std::min(feld.width(), x.feld.width());
        } else if (x.art == Elementart::Text) {
            x.feld.adjust(0, 0, mehr, 0);
        } else {
            x.feld.translate(mehr, 0);
        }
    }
    l.elemente[index].feld.adjust(0, feld.top() - alt.top(), 0, feld.bottom() - alt.bottom());
}

// Eng um die Schrift gelegte Felder behalten ihr Verhältnis, geräumige wachsen erst, wenn es nötig ist.
double mehrHoehe(const Vorlagenelement &e, double groesse)
{
    if (e.zweizeilig)
        return 0;
    const double alt = e.feld.height();
    const double hoch = alt < e.groesse * 1.5 ? std::round(alt * groesse / std::max(1.0, e.groesse)) : std::max(alt, std::ceil(groesse * 1.3));
    return hoch - alt;
}

// Der Text mit der Unterkante `unten` wurde um `d` höher: Platz für die anderen Teile seiner Gruppe.
void rueckeNach(Vorlagenelement &e, double unten, double d)
{
    if (e.feld.top() >= unten - 2)
        e.feld.translate(0, d);
    else if (e.feld.bottom() <= unten + 2)
        return;
    else if (e.art == Elementart::Flaeche || e.art == Elementart::Text)
        e.feld.setHeight(std::max(8.0, e.feld.height() + d));
    else
        e.feld.translate(0, std::round(d / 2));
}

// Das Seitenverhältnis halten: Die Breite bestimmt, an den Griffen oben und unten die Höhe.
void halteVerhaeltnis(QRectF &r, const QRectF &feld, bool seitlich, bool nachOben)
{
    const double v = feld.height() / std::max(1.0, feld.width());
    if (!seitlich)
        r.setWidth(r.height() / v);
    const double h = r.width() * v;
    if (nachOben)
        r.setTop(r.bottom() - h);
    else
        r.setHeight(h);
}

} // namespace

bool Vorlagenlayout::hatBaustein() const
{
    return std::any_of(elemente.begin(), elemente.end(), [](const Vorlagenelement &e) { return e.art == Elementart::Baustein; });
}

QList<int> mitFassungen(const Vorlagenlayout &l, QList<int> welche)
{
    for (int i = 0; i < l.elemente.size(); ++i)
        if (!l.elemente.at(i).fassung.isEmpty() && !welche.contains(i)
            && std::any_of(welche.begin(), welche.end(), [&](int k) { return l.elemente.at(k).fassung == l.elemente.at(i).fassung; }))
            welche << i;
    return welche;
}

QPointF vorlagenversatz(const Vorlagenlayout &l, int i)
{
    if (l.umbruchNach <= 0)
        return QPointF(l.zeileDx * i, l.zeileDy * i);
    return QPointF(l.zeileDx * (i % l.umbruchNach) + l.umbruchDx * (i / l.umbruchNach),
                   l.zeileDy * (i % l.umbruchNach) + l.umbruchDy * (i / l.umbruchNach));
}

QList<int> elementgruppe(const Vorlagenlayout &l, int index)
{
    if (index < 0 || index >= l.elemente.size())
        return {};
    const QString g = l.elemente.at(index).gruppe;
    if (g.isEmpty())
        return {index};
    QList<int> alle;
    for (int i = 0; i < l.elemente.size(); ++i)
        if (l.elemente.at(i).gruppe == g)
            alle << i;
    return alle;
}

Elementauswahl auswahlAus(const QList<int> &indizes, int haupt, int anzahl)
{
    Elementauswahl a;
    for (const int i : indizes)
        if (i >= 0 && i < anzahl)
            a.mit << i;
    if (a.mit.isEmpty())
        return a;
    a.haupt = a.mit.contains(haupt) ? haupt : *std::min_element(a.mit.begin(), a.mit.end());
    a.mit.remove(a.haupt);
    return a;
}

Elementauswahl bereinigt(Elementauswahl a, int anzahl)
{
    if (a.haupt < 0 || a.haupt >= anzahl)
        return {};
    a.mit.removeIf([&](int i) { return i < 0 || i == a.haupt || i >= anzahl; });
    return a;
}

QList<int> umgeschaltet(QList<int> gewaehlt, const QList<int> &gruppe, bool dazu)
{
    for (const int i : gruppe) {
        gewaehlt.removeAll(i);
        if (dazu)
            gewaehlt << i;
    }
    return gewaehlt;
}

QList<Videobild> layoutquellen(const Videovorlage &v, Videobild bild)
{
    QList<Videobild> quellen;
    for (auto it = v.layouts.constBegin(); it != v.layouts.constEnd(); ++it)
        if (const auto b = static_cast<Videobild>(it.key()); b != bild && istRandstueck(b) == istRandstueck(bild))
            quellen << b;
    return quellen;
}

Bewegungsangaben bewegungsangaben(const Vorlagenelement &e)
{
    if (e.art == Elementart::Baustein || e.bewegung == Bewegungsart::Keine)
        return {};
    const bool frei = e.bewegung == Bewegungsart::Frei;
    return {.zeiten = !frei, .stuetzpunkte = frei, .richtung = frei || e.bewegung == Bewegungsart::Wischen || e.bewegung == Bewegungsart::Schieben};
}

Editorschritt naechsterSchritt(const Vorlagenlayout *l, const Elementauswahl &a, bool randstueck)
{
    if (!l && randstueck)
        return Editorschritt::RandstueckZerlegen;
    if (!l || a.haupt < 0)
        return Editorschritt::Anklicken;
    const Vorlagenelement &e = l->elemente.at(a.haupt);
    if (!a.mit.isEmpty()) {
        const QList<int> gruppe = elementgruppe(*l, a.haupt);
        const bool ganz = !e.gruppe.isEmpty() && QSet<int>(gruppe.begin(), gruppe.end()) == QSet<int>(a.mit) << a.haupt;
        return ganz ? Editorschritt::GruppeAufloesen : Editorschritt::Gruppieren;
    }
    return e.art == Elementart::Baustein ? Editorschritt::BausteinZerlegen : Editorschritt::Bearbeiten;
}

QSet<int> sichtbareElemente(const Vorlagenlayout &l, const Videoszene &daten, bool logo)
{
    const int zeilen = vorlagenzeilen(daten);
    const auto gezeigt = [&](const Vorlagenelement &e) {
        if (e.art == Elementart::Baustein)
            return true;
        if ((e.art == Elementart::Logo && !logo) || (e.art == Elementart::Flagge && !e.jeZeile && daten.flagge.isEmpty()))
            return false;
        if (!e.jeZeile)
            return elementGezeigt(e, daten, -1, logo);
        for (int z = 0; z < zeilen; ++z)
            if (elementGezeigt(e, daten, z, logo))
                return true;
        return false;
    };
    QSet<int> sichtbar;
    for (int i = 0; i < l.elemente.size(); ++i)
        if (gezeigt(l.elemente.at(i)))
            sichtbar << i;
    return sichtbar;
}

void bildeRahmenAb(Vorlagenlayout &l, const QList<int> &welche, const QRectF &von, const QRectF &nach)
{
    const double k = von.width() > 0 ? nach.width() / von.width() : 1;
    const bool gleich = std::abs(k - 1) < 1e-6;
    bool zeilen = false;
    for (const int i : welche) {
        Vorlagenelement &e = l.elemente[i];
        zeilen = zeilen || e.jeZeile;
        if (gleich) {
            e.feld.translate(nach.topLeft() - von.topLeft());
            continue;
        }
        e.feld = QRectF(nach.topLeft() + (e.feld.topLeft() - von.topLeft()) * k, e.feld.size() * k);
        e.groesse = std::max(8.0, std::round(e.groesse * k));
        e.kleinste = std::clamp(std::round(e.kleinste * k), 8.0, e.groesse);
        e.radius *= k;
        e.mindestbreite *= k;
        e.spaltenbreite *= k;
        for (Vorlagenkeyframe &x : e.keyframes) {
            x.dx *= k;
            x.dy *= k;
        }
    }
    if (zeilen && !gleich) {
        l.zeileDx *= k;
        l.zeileDy *= k;
        l.umbruchDx *= k;
        l.umbruchDy *= k;
    }
}

void setzeElementfeld(Vorlagenlayout &l, int index, const QRectF &feld, const QRectF &alt)
{
    if (index < 0 || index >= l.elemente.size() || feld.width() < 1 || feld.height() < 1)
        return;
    Vorlagenelement &e = l.elemente[index];
    if (e.art == Elementart::Flaeche && e.mindestbreite > 0 && std::abs(feld.width() - alt.width()) >= 0.5) {
        setzeMindestbreite(l, index, feld, alt);
        return;
    }
    for (const int i : mitFassungen(l, {index})) { // die andere Fassung rückt um dasselbe Maß
        QRectF &f = l.elemente[i].feld;
        f.adjust(feld.left() - alt.left(), feld.top() - alt.top(), feld.right() - alt.right(), feld.bottom() - alt.bottom());
        if (i != index)
            f.setSize(f.size().expandedTo(QSizeF(8, 8)));
    }
    if (alt.size() == e.feld.size().expandedTo(alt.size()) && e.folgt.isEmpty() && e.mindestbreite <= 0 && e.art != Elementart::Text)
        e.feld = feld; // ohne Rundungsreste
}

void setzeElementschrift(Vorlagenlayout &l, int index, double groesse)
{
    if (index < 0 || index >= l.elemente.size())
        return;
    const QList<int> welche = mitFassungen(l, {index});
    const Vorlagenelement haupt = l.elemente.at(index);
    const double d = mehrHoehe(haupt, groesse);
    const bool imVerbund = !haupt.gruppe.isEmpty() && !haupt.jeZeile && !haupt.nachZeilen;
    for (const int i : welche) {
        Vorlagenelement &e = l.elemente[i];
        e.groesse = groesse;
        e.kleinste = std::min(e.kleinste, groesse);
        if (imVerbund)
            e.feld.setHeight(std::max(8.0, e.feld.height() + d));
        else if (d > 0)
            e.feld.adjust(0, -d / 2, 0, d / 2);
    }
    if (!imVerbund || d == 0)
        return;
    double unterkante = 0;
    const QList<int> gruppe = elementgruppe(l, index);
    for (const int i : gruppe) {
        if (!welche.contains(i))
            rueckeNach(l.elemente[i], haupt.feld.bottom(), d);
        unterkante = std::max(unterkante, l.elemente.at(i).feld.bottom());
    }
    // Unten am Rand wächst der Balken nach oben.
    if (const double ueber = unterkante - kUnten; d > 0 && ueber > 0)
        for (const int i : gruppe)
            l.elemente[i].feld.translate(0, -std::min(ueber, d));
}

QList<int> dupliziereElemente(Vorlagenlayout &l, const QList<int> &welche, const QString &gruppe, const std::function<QRectF(int)> &gezeigt,
                              const std::function<QString(const QString &)> &kopiename)
{
    const QString eigene = welche.size() > 1 ? gruppe : QString();
    QList<Vorlagenelement> neu;
    for (const int i : welche) {
        Vorlagenelement e = l.elemente.at(i);
        if (e.art == Elementart::Baustein)
            continue;
        if (eigene.isEmpty() && !e.folgt.isEmpty()) { // allein: so breit und dort, wo es zu sehen war
            e.feld = gezeigt(i);
            e.mindestbreite = 0;
            e.folgt.clear();
        } else if (!e.folgt.isEmpty()) {
            e.folgt += QLatin1Char('+') + eigene;
        }
        e.feld.translate(24, 24);
        e.gruppe = eigene;
        if (!eigene.isEmpty() && !e.fassung.isEmpty())
            e.fassung += QLatin1Char('+') + eigene;
        else
            e.fassung.clear();
        if (!e.name.isEmpty())
            e.name = kopiename(e.name);
        neu << e;
    }
    QList<int> stellen;
    for (const Vorlagenelement &e : std::as_const(neu)) {
        stellen << welche.last() + 1 + static_cast<int>(stellen.size());
        l.elemente.insert(stellen.last(), e);
    }
    return stellen;
}

void passeLogoplatteAn(Vorlagenlayout &teile, const QSizeF &logo)
{
    for (Vorlagenelement &e : teile.elemente) {
        if (e.art != Elementart::Logo)
            continue;
        const double rand = 2 * (e.feld.left() - 1376.0), hoch = 156.0; // Platte: Rand links und rechts, Höhe
        const double b = std::min(300.0, std::round(std::clamp(e.feld.height() * logo.width() / std::max(1.0, logo.height()) + rand, hoch, 3 * hoch))) - rand;
        for (Vorlagenelement &platte : teile.elemente)
            if (istLogoplatte(platte))
                platte.feld.setWidth(b + e.feld.left() * 2 - platte.feld.left() * 2);
        e.feld.setWidth(b);
    }
    for (const Vorlagenelement &platte : std::as_const(teile.elemente)) {
        if (!istLogoplatte(platte))
            continue;
        const double breite = std::round(platte.feld.width());
        for (Vorlagenelement &e : teile.elemente)
            if (!e.folgt.isEmpty() && e.mindestbreite > 0)
                e.mindestbreite = std::max(200.0, e.mindestbreite - breite);
    }
}

int ersetzeBaustein(const Vorlagenlayout &alt, Vorlagenlayout &teile)
{
    const auto baustein = std::find_if(alt.elemente.begin(), alt.elemente.end(), [](const Vorlagenelement &e) { return e.art == Elementart::Baustein; });
    const int stelle = static_cast<int>(baustein - alt.elemente.begin());
    QList<int> alle;
    for (int i = 0; i < teile.elemente.size(); ++i)
        alle << i;
    bildeRahmenAb(teile, alle, QRectF(0, 0, kBreite, kHoehe), baustein->feld);
    QList<Vorlagenelement> neu = alt.elemente;
    neu.removeAt(stelle);
    for (const int i : std::as_const(alle))
        neu.insert(stelle + i, teile.elemente.at(i));
    teile.elemente = neu;
    return stelle;
}

QRectF freierPlatz(QRectF platz, const QList<QRectF> &belegt)
{
    constexpr double oben = 54, schritt = 24;
    for (double y = oben; y + platz.height() < kUnten; y += schritt) {
        platz.moveTop(y);
        if (std::none_of(belegt.begin(), belegt.end(), [&platz](const QRectF &r) { return r.intersects(platz); }))
            return platz;
    }
    platz.moveTop(oben);
    return platz;
}

QRectF gezogenerRahmen(const QRectF &feld, int griff, const QPointF &d, bool frei, Seitenverhaeltnis verhaeltnis)
{
    QRectF r = feld;
    if (griff < 0) {
        r.translate(d);
        if (!frei)
            r.moveTo(raste(r.left(), r.width(), kBreite, 96), raste(r.top(), r.height(), kHoehe, 54));
        return r;
    }
    // Griffe: 0 lo, 1 o, 2 ro, 3 r, 4 ru, 5 u, 6 lu, 7 l
    const bool links = griff == 0 || griff == 6 || griff == 7, rechts = griff >= 2 && griff <= 4;
    const bool oben = griff <= 2, unten = griff >= 4 && griff <= 6;
    const auto kante = [frei](double x) { return frei ? x : std::round(x / 4) * 4; };
    if (links)
        r.setLeft(std::min(kante(feld.left() + d.x()), r.right() - 8));
    if (rechts)
        r.setRight(std::max(kante(feld.right() + d.x()), r.left() + 8));
    if (oben)
        r.setTop(std::min(kante(feld.top() + d.y()), r.bottom() - 8));
    if (unten)
        r.setBottom(std::max(kante(feld.bottom() + d.y()), r.top() + 8));
    const bool ecke = (links || rechts) && (oben || unten);
    if (verhaeltnis == Seitenverhaeltnis::Immer || (ecke && verhaeltnis == Seitenverhaeltnis::AnDenEcken))
        halteVerhaeltnis(r, feld, links || rechts, oben);
    return r;
}

} // namespace tz
