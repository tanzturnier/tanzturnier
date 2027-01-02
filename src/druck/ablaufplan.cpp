// Ablaufplan als Zeichnung und als Druckstück (2026-12-21).
//
// Eine Zeichenfunktion für Bildschirm (App), Druck/PDF (zeichnen.cpp über
// Abschnitt::ablaufplan) und PNG: die Geometrie kommt fertig aus dem Kern
// (kern/ablaufplan.h, mm); hier wird nur eingepasst, gefärbt und die Schrift
// in die Kästen gesetzt. Kein Katalogeintrag (Vergleichslauf unverändert):
// eigene Erzeuger wie die Startgeldquittung, gedruckt nur über die Vorschau.
#include "druck.h"
#include "intern.h"

#include "kern/regelfassung.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>

#include <algorithm>
#include <cmath>

namespace tz {

using namespace druckintern;

namespace {

constexpr double kTitelEm = 3.0;      // mm, Schrift der Kastentitel
constexpr double kZeileEm = 2.25;     // mm, Detailzeilen
constexpr double kBeschriftungEm = 2.05;
constexpr double kLegendeEm = 2.4;

struct Farben {
    QColor fuellung, rand;
};

Farben farbenFuer(const Planknoten &k)
{
    switch (k.art) {
    case Planknotenart::Phase:
        if (k.typ == Phasentyp::Auswahl)
            return {QColor(0xDD, 0xEA, 0xF8), QColor(0x2E, 0x6D, 0xB4)};
        if (k.typ == Phasentyp::Platzierung)
            return {QColor(0xDF, 0xF1, 0xE2), QColor(0x2B, 0x8A, 0x3E)};
        return {QColor(0xEF, 0xEF, 0xEF), QColor(0x80, 0x80, 0x80)};
    case Planknotenart::Entscheidung:
        return {QColor(0xFF, 0xF1, 0xD6), QColor(0xC2, 0x76, 0x0C)};
    case Planknotenart::Ende:
        return {QColor(0xE4, 0xE4, 0xE4), QColor(0x30, 0x30, 0x30)};
    default:
        return {QColor(0xF3, 0xF3, 0xF3), QColor(0x60, 0x60, 0x60)};
    }
}

const QColor kKante(0x3A, 0x3A, 0x3A);
const QColor kKanteEntscheidung(0xC2, 0x76, 0x0C);
const QColor kKantePlanung(0x8A, 0x8A, 0x8A);

class Zeichner {
public:
    Zeichner(QPainter &p, const Ablaufplan &plan, const QRectF &ziel)
        : m_p(p), m_plan(plan)
    {
        const QSizeF g = ablaufplanGroesse(plan);
        m_u = std::min(ziel.width() / g.width(), ziel.height() / g.height());
        m_o = QPointF(ziel.left() + (ziel.width() - g.width() * m_u) / 2, ziel.top());
        m_dpi = p.device() ? p.device()->logicalDpiY() : 96;
    }

    void zeichne()
    {
        m_p.save();
        m_p.setRenderHint(QPainter::Antialiasing, true);
        m_p.setRenderHint(QPainter::TextAntialiasing, true);
        for (const Plankante &k : m_plan.kanten)
            kante(k);
        for (const Planknoten &k : m_plan.knoten)
            if (k.art != Planknotenart::Spur)
                knoten(k);
        for (const Plankante &k : m_plan.kanten)
            beschriftung(k);
        legende();
        m_p.restore();
    }

private:
    QPointF P(double x, double y) const { return {m_o.x() + x * m_u, m_o.y() + y * m_u}; }
    QRectF R(double x, double y, double b, double h) const { return {P(x, y), QSizeF(b * m_u, h * m_u)}; }
    double L(double mm) const { return mm * m_u; }

    QFont schrift(double emMm, bool fett = false, bool kursiv = false) const
    {
        QFont f = druckintern::druckschrift();
        f.setPointSizeF(std::max(0.5, emMm * m_u * 72.0 / m_dpi));
        f.setBold(fett);
        f.setItalic(kursiv);
        return f;
    }

    double breiteVon(const QFont &f, const QString &s) const
    {
        return QFontMetricsF(f, m_p.device()).horizontalAdvance(s);
    }

    // Zeilen in Breite `b` (mm): Schrift höchstens auf 60 % verkleinern, dann kürzen.
    QFont eingepasst(QFont f, double emMm, const QStringList &zeilen, double b) const
    {
        double breiteste = 0;
        for (const QString &z : zeilen)
            breiteste = std::max(breiteste, breiteVon(f, z));
        if (breiteste > L(b)) {
            const double faktor = std::max(0.6, L(b) / breiteste);
            f.setPointSizeF(std::max(0.5, emMm * faktor * m_u * 72.0 / m_dpi));
        }
        return f;
    }

    void textZeile(const QFont &f, const QRectF &r, int ausrichtung, const QString &s, const QColor &farbe = Qt::black)
    {
        m_p.setFont(f);
        m_p.setPen(farbe);
        const QString kurz = QFontMetricsF(f, m_p.device()).elidedText(s, Qt::ElideRight, r.width());
        m_p.drawText(r, ausrichtung | Qt::AlignVCenter | Qt::TextSingleLine, kurz);
    }

    void pfeilspitze(QPointF von, QPointF bis, const QColor &farbe)
    {
        const double dx = bis.x() - von.x(), dy = bis.y() - von.y();
        const double len = std::hypot(dx, dy);
        if (len < 1e-9)
            return;
        const double ux = dx / len, uy = dy / len, l = L(2.4), b = L(1.1);
        QPolygonF spitze;
        spitze << bis << QPointF(bis.x() - ux * l + uy * b, bis.y() - uy * l - ux * b)
               << QPointF(bis.x() - ux * l - uy * b, bis.y() - uy * l + ux * b);
        m_p.setPen(Qt::NoPen);
        m_p.setBrush(farbe);
        m_p.drawPolygon(spitze);
    }

    void kante(const Plankante &k)
    {
        if (k.weg.size() < 2)
            return;
        const QColor farbe = k.entscheidung ? kKanteEntscheidung : k.planung ? kKantePlanung : kKante;
        QPen stift(farbe, L(0.32));
        stift.setStyle(k.entscheidung ? Qt::DashLine : Qt::SolidLine);
        stift.setCapStyle(Qt::FlatCap);
        stift.setJoinStyle(Qt::RoundJoin);
        m_p.setPen(stift);
        m_p.setBrush(Qt::NoBrush);
        QPolygonF linie;
        for (const Planpunkt &x : k.weg)
            linie << P(x.x, x.y);
        // Linie endet vor der Spitze, damit die Spitze sauber sitzt
        const QPointF a = linie[linie.size() - 2], b = linie.back();
        const double len = std::hypot(b.x() - a.x(), b.y() - a.y());
        if (len > L(2.4))
            linie.back() = QPointF(b.x() - (b.x() - a.x()) / len * L(2.0), b.y() - (b.y() - a.y()) / len * L(2.0));
        m_p.drawPolyline(linie);
        pfeilspitze(a, b, farbe);
    }

    // Kreispfeil (Markierung „wiederholbar“), ohne Schriftzeichen.
    void kreispfeil(QPointF mitte, double radiusMm, const QColor &farbe)
    {
        const double r = L(radiusMm);
        const QRectF kreis(mitte.x() - r, mitte.y() - r, 2 * r, 2 * r);
        QPen stift(farbe, L(0.3));
        m_p.setPen(stift);
        m_p.setBrush(Qt::NoBrush);
        m_p.drawArc(kreis, 60 * 16, 290 * 16);
        const double w = 60.0 * M_PI / 180.0;
        const QPointF ende(mitte.x() + r * std::cos(w), mitte.y() - r * std::sin(w));
        QPolygonF spitze;
        const double s = L(0.9);
        spitze << QPointF(ende.x() + s, ende.y() + s * 0.2) << QPointF(ende.x() - s * 0.6, ende.y() - s)
               << QPointF(ende.x() - s * 0.4, ende.y() + s);
        m_p.setPen(Qt::NoPen);
        m_p.setBrush(farbe);
        m_p.drawPolygon(spitze);
    }

    void form(const Planknoten &k, const Farben &f, const QRectF &r)
    {
        QPen stift(k.offen ? QColor(0xB0, 0x1E, 0x1E) : f.rand, L(k.art == Planknotenart::Phase ? 0.45 : 0.35));
        if (k.offen)
            stift.setStyle(Qt::DashLine);
        m_p.setPen(stift);
        m_p.setBrush(f.fuellung);
        switch (k.art) {
        case Planknotenart::Entscheidung: {
            const double e = std::min(L(3.5), r.height() / 2);
            QPolygonF sechseck;
            sechseck << QPointF(r.left() + e, r.top()) << QPointF(r.right() - e, r.top())
                     << QPointF(r.right(), r.center().y()) << QPointF(r.right() - e, r.bottom())
                     << QPointF(r.left() + e, r.bottom()) << QPointF(r.left(), r.center().y());
            m_p.drawPolygon(sechseck);
            break;
        }
        case Planknotenart::Planung:
        case Planknotenart::Beginn:
            m_p.drawRoundedRect(r, L(4), L(4));
            break;
        case Planknotenart::Ende:
            m_p.drawRoundedRect(r, L(2), L(2));
            m_p.setBrush(Qt::NoBrush);
            m_p.drawRoundedRect(r.adjusted(L(0.8), L(0.8), -L(0.8), -L(0.8)), L(1.5), L(1.5));
            break;
        default:
            m_p.drawRoundedRect(r, L(1.5), L(1.5));
        }
    }

    void knoten(const Planknoten &k)
    {
        const Farben f = farbenFuer(k);
        const QRectF r = R(k.x, k.y, k.breite, k.hoehe);
        form(k, f, r);
        const double innen = k.art == Planknotenart::Entscheidung ? 7 : 4; // mm Rand links + rechts
        const double b = k.breite - innen;
        double y = k.y + 1.5;
        const QStringList titel = QString::fromStdString(k.titel).split(u'\n');
        const QFont tf = eingepasst(schrift(kTitelEm, true), kTitelEm, titel, b);
        for (const QString &t : titel) {
            textZeile(tf, R(k.x + innen / 2, y, b, kPlanTitelHoehe), Qt::AlignHCenter, t, f.rand.darker(140));
            y += kPlanTitelHoehe;
        }
        QStringList zeilen;
        for (const auto &z : k.zeilen)
            zeilen << QString::fromStdString(z);
        const QFont zf = eingepasst(schrift(kZeileEm), kZeileEm, zeilen, b);
        for (const QString &z : zeilen) {
            textZeile(zf, R(k.x + innen / 2, y, b, kPlanZeilenHoehe), Qt::AlignHCenter, z, QColor(0x22, 0x22, 0x22));
            y += kPlanZeilenHoehe;
        }
        if (k.wiederholbar) {
            y += 0.5;
            const QStringList w = QString::fromStdString(k.wiederholung).split(u'\n');
            const QFont wf = eingepasst(schrift(kZeileEm, true, true), kZeileEm, w, b - 5);
            double tb = 0;
            for (const QString &z : w)
                tb = std::max(tb, std::min(breiteVon(wf, z) / m_u, b - 5));
            const double x0 = k.x + (k.breite - tb - 4.5) / 2;
            kreispfeil(P(x0 + 1.6, y + kPlanZeilenHoehe / 2), 1.3, f.rand);
            for (const QString &z : w) {
                textZeile(wf, R(x0 + 4.5, y, tb + 0.5, kPlanZeilenHoehe), Qt::AlignLeft, z, f.rand.darker(130));
                y += kPlanZeilenHoehe;
            }
        }
    }

    void beschriftung(const Plankante &k)
    {
        if (k.beschriftung.empty())
            return;
        QStringList zeilen;
        for (const auto &z : k.beschriftung)
            zeilen << QString::fromStdString(z);
        const double b = k.beschriftungsbreite, h = k.beschriftungshoehe;
        const double x = k.beschriftungsmitte.x - b / 2, y = k.beschriftungsmitte.y - h / 2;
        m_p.setPen(QPen(k.entscheidung ? kKanteEntscheidung : QColor(0xC8, 0xC8, 0xC8), L(0.15)));
        m_p.setBrush(QColor(255, 255, 255, 240));
        m_p.drawRoundedRect(R(x, y, b, h), L(0.8), L(0.8));
        const QFont f = eingepasst(schrift(kBeschriftungEm), kBeschriftungEm, zeilen, b - 1.2);
        double zy = y + 0.6;
        for (const QString &z : zeilen) {
            textZeile(f, R(x + 0.6, zy, b - 1.2, 2.9), Qt::AlignHCenter, z, QColor(0x20, 0x20, 0x20));
            zy += 2.9;
        }
    }

    void legendenmuster(const Legendeneintrag &e, const QRectF &muster)
    {
        if (e.art == "kante-entscheidung" || e.art == "planung") {
            QPen s(e.art == "planung" ? kKantePlanung : kKanteEntscheidung, L(0.32));
            s.setStyle(e.art == "planung" ? Qt::SolidLine : Qt::DashLine);
            m_p.setPen(s);
            m_p.drawLine(QPointF(muster.left(), muster.center().y()), QPointF(muster.right() - L(1.5), muster.center().y()));
            pfeilspitze(QPointF(muster.left(), muster.center().y()), QPointF(muster.right(), muster.center().y()),
                        s.color());
        } else if (e.art == "wiederholbar") {
            kreispfeil(muster.center(), 1.4, QColor(0x2E, 0x6D, 0xB4));
        } else {
            Planknoten k;
            k.art = e.art == "entscheidung" ? Planknotenart::Entscheidung : Planknotenart::Phase;
            k.typ = e.art == "platzierung" ? Phasentyp::Platzierung
                    : e.art == "sichtung"  ? Phasentyp::Sichtung
                                           : Phasentyp::Auswahl;
            form(k, farbenFuer(k), muster);
        }
    }

    void legende()
    {
        if (m_plan.legende.empty())
            return;
        const QFont f = schrift(kLegendeEm);
        double x = kPlanRand, y = m_plan.hoehe + 2;
        const double zeile = 5.5;
        m_p.setPen(QPen(QColor(0xB0, 0xB0, 0xB0), L(0.15)));
        m_p.drawLine(P(kPlanRand, m_plan.hoehe), P(m_plan.breite - kPlanRand, m_plan.hoehe));
        for (const Legendeneintrag &e : m_plan.legende) {
            const QString t = QString::fromStdString(e.text);
            const double tb = breiteVon(f, t) / m_u;
            const double gesamt = 9 + tb + 6;
            if (x + gesamt > m_plan.breite - kPlanRand && x > kPlanRand) {
                x = kPlanRand;
                y += zeile;
            }
            const QRectF muster = R(x, y + 0.8, 7, 3.6);
            legendenmuster(e, muster);
            textZeile(f, R(x + 9, y, tb + 1, 5.2), Qt::AlignLeft, t, QColor(0x22, 0x22, 0x22));
            x += gesamt;
        }
    }

    QPainter &m_p;
    const Ablaufplan &m_plan;
    double m_u = 1;
    QPointF m_o;
    double m_dpi = 96;
};

// Vorlage aus dem Kern übersetzen: Schlüssel „Ablaufplan|<Vorlage>“ in der
// Begriffstabelle; fehlt er, bleibt die deutsche Vorlage (und wird gemeldet).
std::string uebersetzeVorlage(DruckSprache s, const std::string &deutsch)
{
    if (s == DruckSprache::Deutsch)
        return deutsch;
    const std::string schluessel = "Ablaufplan|" + deutsch;
    const QString e = tx(s, schluessel.c_str());
    if (e == QString::fromStdString(schluessel))
        return deutsch;
    return e.toStdString();
}

// Gute Ausrichtung: die, in der der Plan größer erscheint (Inhaltsfläche A4 grob).
bool querBesser(const Ablaufplan &p)
{
    const QSizeF g = ablaufplanGroesse(p);
    const double hoch = std::min(177.0 / g.width(), 225.0 / g.height());
    const double quer = std::min(264.0 / g.width(), 140.0 / g.height());
    return quer > hoch * 1.05;
}

void fuelleDokument(Dokument &d, const Ablaufplan &plan)
{
    d.kennung = QStringLiteral("ablaufplan");
    d.liste = tx("Ablaufplan");
    if (!plan.fehler.empty()) {
        d.fehler = QStringLiteral("Kein Ablaufplan: %1").arg(q(plan.fehler));
        return;
    }
    d.querformat = querBesser(plan);
    if (!plan.sperrgruende.empty()) {
        Abschnitt s;
        s.ueberschrift = q(plan.sperrtitel);
        s.kopfzeilen << tx("Die Gründe stehen unter dem Plan (Anzahl: %1).").arg(plan.sperrgruende.size());
        d.abschnitte << s;
    }
    Abschnitt bild;
    bild.kopfzeilen << q(plan.kopf);
    bild.ablaufplan = std::make_shared<const Ablaufplan>(plan);
    d.abschnitte << bild;

    Abschnitt kanten;
    kanten.ueberschrift = tx("Übergänge");
    kanten.spalten = {{tx("Von"), 2}, {tx("Nach"), 2}, {tx("Bedingung"), 5}};
    auto titel = [&](int i) {
        return q(plan.knoten[static_cast<std::size_t>(i)].titel).replace(u'\n', u' ');
    };
    for (const Plankante &k : plan.kanten) {
        QStringList b;
        for (const auto &z : k.beschriftung)
            b << q(z);
        QString bed = b.join(u' ');
        if (k.entscheidung)
            bed = bed.isEmpty() ? tx("nach Wahl der Turnierleitung") : bed;
        kanten.zeilen << Zeile{{titel(k.von), titel(k.nach), bed}};
    }
    d.abschnitte << kanten;

    if (!plan.zusatz.empty()) {
        Abschnitt z;
        z.ueberschrift = tx("Weitere Angaben des Ablaufs");
        for (const auto &x : plan.zusatz)
            z.hinweise << q(x);
        d.abschnitte << z;
    }
    if (!plan.sperrgruende.empty()) {
        Abschnitt s;
        s.ueberschrift = tx("Sperrgründe (Meldungen der Regelprüfung, deutsch)");
        for (const auto &x : plan.sperrgruende)
            s.hinweise << q(x);
        d.abschnitte << s;
    }
}

} // namespace

QSizeF ablaufplanGroesse(const Ablaufplan &p)
{
    if (p.knoten.empty())
        return {};
    return {std::max(p.breite, 120.0), p.hoehe + kPlanLegendenHoehe};
}

void zeichneAblaufplan(QPainter &p, const Ablaufplan &plan, const QRectF &ziel)
{
    if (plan.knoten.empty() || ziel.isEmpty())
        return;
    Zeichner(p, plan, ziel).zeichne();
}

Planoptionen planoptionen(DruckSprache s)
{
    Planoptionen o;
    o.englisch = s == DruckSprache::Englisch;
    o.uebersetze = [s](const std::string &de) { return uebersetzeVorlage(s, de); };
    return o;
}

Dokument ablaufplanDokument(const Regelwerk &r, const std::string &art, const std::string &ablauf, DruckSprache s)
{
    const Sprachrahmen rahmen(s);
    Dokument d;
    d.sprache = s;
    d.veranstaltung = q(regelwerkAnzeige(r));
    d.turnier = q(art);
    d.regelwerk = regelwerkText(regelwerkVermerk(r));
    fuelleDokument(d, ablaufplanDerArt(r, art, ablauf, planoptionen(s)));
    return d;
}

Dokument ablaufplanDokument(const Veranstaltung &v, int turnierIndex, DruckSprache s)
{
    const Sprachrahmen rahmen(s);
    Dokument d = kopf(v, turnierIndex, Liste::Startliste);
    d.sprache = s;
    d.angabenLinks.clear();
    d.angabenRechts.clear();
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
    fuelleDokument(d, ablaufplanDesTurniers(t, regelnDesTurniers(v, t), planoptionen(s)));
    return d;
}

} // namespace tz
