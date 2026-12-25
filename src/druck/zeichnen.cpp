// Darstellung: ein Dokument wird mit QPainter auf ein QPagedPaintDevice
// gesetzt. Alle Zeilen haben feste Höhe (Text wird gekürzt), daher lässt sich
// der Umbruch vorab berechnen: ein erster Durchlauf ohne Painter zählt die
// Seiten, der zweite zeichnet mit "Seite x von y".
#include "druck.h"
#include "intern.h"

#include <QHash>
#include <QImage>

#include <QDateTime>
#include <QFont>
#include <QFontMetricsF>
#include <QPageLayout>
#include <QPagedPaintDevice>
#include <QPainter>
#include <QPainterPath>
#include <QPrinter>
#include <QPdfWriter>

#include <algorithm>

namespace tz {

using druckintern::tx;

namespace {

QPageLayout seitenLayout(const Dokument &d)
{
    return QPageLayout(QPageSize(QPageSize::A4), d.querformat ? QPageLayout::Landscape : QPageLayout::Portrait,
                       QMarginsF(18, 14, 15, 12), QPageLayout::Millimeter);
}

class Setzer
{
public:
    Setzer(const Dokument &d, QPagedPaintDevice &g, QPainter *p, int seitenGesamt, const QString &zeit)
        : dok(d), geraet(g), painter(p), gesamt(seitenGesamt), druckzeit(zeit)
    {
        const int dpi = g.logicalDpiY();
        mm = dpi / 25.4;
        const QRect r = seitenLayout(d).paintRectPixels(dpi);
        breite = r.width();
        hoehe = r.height();

        titelSchrift = schrift(13, true);
        listenSchrift = schrift(11.5, true);
        kopfSchrift = schrift(9);
        ueberSchrift = schrift(10.5, true);
        spaltenSchrift = schrift(8.5, true);
        zellSchrift = schrift(9);
        fettSchrift = schrift(9, true);
        hinweisSchrift = schrift(8);
        hinweisSchrift.setItalic(true);
        textSchrift = schrift(9.5);
        fussSchrift = schrift(8);
        grossSchrift = schrift(22, true);
        grossHoehe = QFontMetricsF(grossSchrift, &geraet).height() * 1.3;

        zeilenHoehe = QFontMetricsF(zellSchrift, &geraet).height() * 1.45;
        kopfZeilenHoehe = QFontMetricsF(spaltenSchrift, &geraet).height() * 1.6;
        hinweisHoehe = QFontMetricsF(hinweisSchrift, &geraet).height() * 1.25;
        textHoehe = QFontMetricsF(textSchrift, &geraet).height() * 1.35;
        ueberHoehe = QFontMetricsF(ueberSchrift, &geraet).height() * 1.5;
        fussOben = hoehe - QFontMetricsF(fussSchrift, &geraet).height() - 2.5 * mm;
        unterschriftHoehe = 14 * mm;

        // Höhe des Seitenkopfs (wie beginneSeite rechnet)
        QPainter *merk = painter;
        painter = nullptr;
        beginneSeite();
        inhaltOben = y;
        painter = merk;
    }

    int setze()
    {
        seite = 1;
        if (!dok.zettel.isEmpty())
            return setzeZettel();
        beginneSeite();
        for (const Abschnitt &a : dok.abschnitte)
            setzeAbschnitt(a);
        beendeSeite();
        return seite;
    }

    int tabellenkoepfe = 0;
    int wasserzeichen = 0;
    int zettel = 0;
    int gekuerzteZahlen = 0;  // gekürzte Zellen in Zahlenspalten (soll 0 sein)
    int gekuerzteTexte = 0;

private:
    // Zahlenspalte: rechtsbündig oder zentriert (Startnummer, Platz, Summe, Kreuze …).
    static bool zahlenspalte(const Spalte &s) { return s.rechtsbuendig || s.zentriert; }

    QFont schrift(double punkt, bool fett = false) const
    {
        QFont f = druckintern::druckschrift();
        f.setPointSizeF(punkt);
        f.setBold(fett);
        return f;
    }

    double textBreite(const QFont &f, const QString &s) const
    {
        return QFontMetricsF(f, &geraet).horizontalAdvance(s);
    }

    QStringList umbrechen(const QFont &f, const QString &s) const
    {
        QStringList zeilen;
        QString aktuell;
        for (const QString &wort : s.split(u' ', Qt::SkipEmptyParts)) {
            const QString probe = aktuell.isEmpty() ? wort : aktuell + u' ' + wort;
            if (!aktuell.isEmpty() && textBreite(f, probe) > breite) {
                zeilen << aktuell;
                aktuell = wort;
            } else {
                aktuell = probe;
            }
        }
        if (!aktuell.isEmpty())
            zeilen << aktuell;
        return zeilen;
    }

    void text(const QFont &f, const QRectF &r, int ausrichtung, const QString &s)
    {
        if (!painter)
            return;
        painter->setFont(f);
        painter->setPen(Qt::black);
        const QString kurz = QFontMetricsF(f, &geraet).elidedText(s, Qt::ElideRight, r.width());
        if (kurz != s)
            ++(zahlenZelle ? gekuerzteZahlen : gekuerzteTexte);
        painter->drawText(r, ausrichtung | Qt::AlignVCenter | Qt::TextSingleLine, kurz);
    }

    void linie(double y0, double staerke, double x0 = 0, double x1 = -1)
    {
        if (!painter)
            return;
        painter->setPen(QPen(Qt::black, staerke * mm));
        painter->drawLine(QPointF(x0, y0), QPointF(x1 < 0 ? breite : x1, y0));
    }

    // Großes graues Kürzel hinter dem Kopf; wird vor dem Kopf gezeichnet.
    void wasserzeichenText(const QRectF &r)
    {
        if (!painter || dok.wasserzeichen.isEmpty())
            return;
        QFont f = schrift(10, true);
        const QFontMetricsF m0(f, &geraet);
        const double faktor = std::min(r.width() * 0.6 / std::max(1.0, m0.horizontalAdvance(dok.wasserzeichen)),
                                       r.height() / std::max(1.0, m0.height()));
        f.setPointSizeF(std::max(10.0, 10 * faktor));
        painter->setFont(f);
        painter->setPen(QColor(222, 222, 222));
        painter->drawText(r, Qt::AlignCenter | Qt::TextSingleLine, dok.wasserzeichen);
        ++wasserzeichen;
    }

    double angabenHoehe() const
    {
        if (seite != 1 || (dok.angabenLinks.isEmpty() && dok.angabenRechts.isEmpty()))
            return 0;
        const auto zeilen = std::max(dok.angabenLinks.size(), dok.angabenRechts.size());
        return zeilen * textHoehe + (dok.angabenZusatz.isEmpty() ? 0 : textHoehe) + 2 * mm;
    }

    void angabenSpalte(const QList<QPair<QString, QString>> &l, double x0, double b, double y0)
    {
        double lb = 0;
        for (const auto &p : l)
            lb = std::max(lb, textBreite(fettSchrift, p.first + u':'));
        for (const auto &p : l) {
            text(fettSchrift, QRectF(x0, y0, lb + 1 * mm, textHoehe), Qt::AlignLeft, p.first + u':');
            text(textSchrift, QRectF(x0 + lb + 2 * mm, y0, b - lb - 3 * mm, textHoehe), Qt::AlignLeft, p.second);
            y0 += textHoehe;
        }
    }

    void beginneSeite()
    {
        const double h1 = QFontMetricsF(titelSchrift, &geraet).height();
        const double h2 = QFontMetricsF(kopfSchrift, &geraet).height() * 1.2;
        const double h3 = QFontMetricsF(listenSchrift, &geraet).height() * 1.1;
        const double kopfEnde = h1 + h2 + 1.5 * mm + h3 + 1 * mm;
        const double ah = angabenHoehe();
        wasserzeichenText(QRectF(0, 0, breite, kopfEnde + (ah > 0 ? ah + 2 * mm : 0)));
        double y0 = 0;
        text(titelSchrift, QRectF(0, y0, breite, h1), Qt::AlignLeft, dok.veranstaltung);
        y0 += h1;
        QString zeile2 = dok.datum;
        if (!dok.ort.isEmpty())
            zeile2 += (zeile2.isEmpty() ? QString() : QStringLiteral("  ·  ")) + dok.ort;
        text(kopfSchrift, QRectF(0, y0, breite, h2), Qt::AlignLeft, zeile2);
        y0 += h2 + 1.5 * mm;
        const double lb = textBreite(listenSchrift, dok.liste) + 2 * mm;
        text(listenSchrift, QRectF(0, y0, breite - lb, h3), Qt::AlignLeft, turnierUndRunde());
        text(listenSchrift, QRectF(breite - lb, y0, lb, h3), Qt::AlignRight, dok.liste);
        y0 += h3 + 1 * mm;
        linie(y0, 0.4);
        if (ah > 0) {
            const double oben = y0 + 2 * mm;
            const double halb = breite / 2;
            angabenSpalte(dok.angabenLinks, 1 * mm, halb - 1 * mm, oben + 1 * mm);
            angabenSpalte(dok.angabenRechts, halb + 1 * mm, halb - 2 * mm, oben + 1 * mm);
            if (!dok.angabenZusatz.isEmpty()) {
                const auto zeilen = std::max(dok.angabenLinks.size(), dok.angabenRechts.size());
                text(kopfSchrift, QRectF(0, oben + 1 * mm + zeilen * textHoehe, breite - 1 * mm, textHoehe),
                     Qt::AlignRight, dok.angabenZusatz);
            }
            if (painter) {
                painter->setPen(QPen(Qt::black, 0.2 * mm));
                painter->setBrush(Qt::NoBrush);
                painter->drawRect(QRectF(0, oben, breite, ah));
            }
            y0 = oben + ah;
        }
        y = y0 + 4 * mm;
    }

    QString turnierUndRunde() const
    {
        if (dok.runde.isEmpty())
            return dok.turnier;
        return dok.turnier.isEmpty() ? dok.runde : dok.turnier + QStringLiteral(" · ") + dok.runde;
    }

    void beendeSeite()
    {
        linie(fussOben, 0.2);
        const double h = hoehe - fussOben;
        QString rechts = gesamt > 0 ? tx(dok.sprache, "Seite %1 von %2").arg(seite).arg(gesamt)
                                    : tx(dok.sprache, "Seite %1").arg(seite);
        if (!druckzeit.isEmpty())
            rechts = tx(dok.sprache, "Gedruckt %1  ·  ").arg(druckzeit) + rechts;
        const double rb = textBreite(fussSchrift, rechts) + 2 * mm;
        const QString wo = turnierUndRunde();
        text(fussSchrift, QRectF(0, fussOben, breite - rb, h), Qt::AlignLeft,
             (wo.isEmpty() ? dok.liste : dok.liste + QStringLiteral(" – ") + wo)
                 + (dok.regelwerk.isEmpty() ? QString() : QStringLiteral("  ·  ") + dok.regelwerk));
        text(fussSchrift, QRectF(breite - rb, fussOben, rb, h), Qt::AlignRight, rechts);
    }

    void neueSeite()
    {
        beendeSeite();
        if (painter)
            geraet.newPage();
        ++seite;
        beginneSeite();
    }

    bool amSeitenanfang() const { return y <= inhaltOben + 0.01; }
    double unten() const { return fussOben - 2 * mm; }
    double platzProSeite() const { return unten() - inhaltOben; }
    double zeilenH(const Abschnitt &a) const { return zeilenHoehe * a.zeilenFaktor; }
    double ueberH(const Abschnitt &a) const
    {
        return a.ueberschrift.isEmpty() ? 0 : a.gross ? grossHoehe : ueberHoehe;
    }

    double tabBreite(const Abschnitt &a) const
    {
        return a.hoechstBreiteMm > 0 ? std::min(breite, a.hoechstBreiteMm * mm) : breite;
    }

    // Zahlenspalten werden nie gekürzt: ihre Mindestbreite ist der breiteste
    // tatsächliche Inhalt (Kopf und alle Zellen, fett gemessen). Textspalten
    // (Paar, Verein) teilen sich den Rest und werden notfalls mit „…“ gekürzt.
    QList<double> spaltenBreiten(const Abschnitt &a) const
    {
        if (const auto it = m_breiten.find(&a); it != m_breiten.end())
            return it.value();
        const int n = static_cast<int>(a.spalten.size());
        QList<double> minimum(n), b(n);
        QList<bool> fest(n, false);
        const double pad = 2.6 * mm;
        for (int i = 0; i < n; ++i) {
            minimum[i] = textBreite(spaltenSchrift, a.spalten[i].titel) + pad;
            if (zahlenspalte(a.spalten[i]))
                for (const Zeile &z : a.zeilen)
                    if (!z.trenner && i < z.zellen.size())
                        minimum[i] = std::max(minimum[i], textBreite(fettSchrift, z.zellen[i]) + pad + 0.4 * mm);
        }
        for (bool geaendert = true; geaendert;) {
            geaendert = false;
            double frei = tabBreite(a), gewicht = 0;
            for (int i = 0; i < n; ++i) {
                if (fest[i])
                    frei -= minimum[i];
                else
                    gewicht += a.spalten[i].breite;
            }
            for (int i = 0; i < n; ++i) {
                b[i] = fest[i] ? minimum[i] : (gewicht > 0 ? frei * a.spalten[i].breite / gewicht : 0);
                if (!fest[i] && b[i] < minimum[i]) {
                    fest[i] = true;
                    geaendert = true;
                }
            }
        }
        m_breiten.insert(&a, b);
        return b;
    }
    mutable QHash<const Abschnitt *, QList<double>> m_breiten;
    bool zahlenZelle = false;

    static int ausrichtung(const Spalte &s)
    {
        return s.rechtsbuendig ? Qt::AlignRight : s.zentriert ? Qt::AlignHCenter : Qt::AlignLeft;
    }

    void ueberschrift(const Abschnitt &a, bool fortsetzung)
    {
        if (a.ueberschrift.isEmpty())
            return;
        QString s = a.ueberschrift;
        if (fortsetzung)
            s += tx(dok.sprache, " (Fortsetzung)");
        text(a.gross ? grossSchrift : ueberSchrift, QRectF(0, y, breite, ueberH(a)), Qt::AlignLeft, s);
        y += ueberH(a);
    }

    void gitterLinien(const Abschnitt &a, double hoeheZeile)
    {
        if (!painter || !a.gitter)
            return;
        const auto b = spaltenBreiten(a);
        painter->setPen(QPen(Qt::black, 0.15 * mm));
        double x = 0;
        painter->drawLine(QPointF(0, y), QPointF(0, y + hoeheZeile));
        for (double w : b) {
            x += w;
            painter->drawLine(QPointF(x, y), QPointF(x, y + hoeheZeile));
        }
        painter->drawLine(QPointF(0, y + hoeheZeile), QPointF(tabBreite(a), y + hoeheZeile));
    }

    void tabellenKopf(const Abschnitt &a)
    {
        if (a.spalten.isEmpty())
            return;
        const auto b = spaltenBreiten(a);
        if (painter) {
            painter->fillRect(QRectF(0, y, tabBreite(a), kopfZeilenHoehe), QColor(225, 225, 225));
            ++tabellenkoepfe;
        }
        gitterLinien(a, kopfZeilenHoehe);
        double x = 0;
        const double pad = 1.2 * mm;
        for (int i = 0; i < a.spalten.size(); ++i) {
            text(spaltenSchrift, QRectF(x + pad, y, b[i] - 2 * pad, kopfZeilenHoehe), ausrichtung(a.spalten[i]),
                 a.spalten[i].titel);
            x += b[i];
        }
        y += kopfZeilenHoehe;
        if (painter) {
            painter->setPen(QPen(Qt::black, 0.25 * mm));
            painter->drawLine(QPointF(0, y), QPointF(tabBreite(a), y));
        }
    }

    void zeile(const Abschnitt &a, const Zeile &z, int nr)
    {
        const double h = zeilenH(a);
        if (z.trenner) {
            if (painter)
                painter->fillRect(QRectF(0, y, tabBreite(a), h), QColor(235, 235, 235));
            gitterLinien(a, h);
            if (painter && a.gitter) {
                // Zwischenzeile über die ganze Breite: senkrechte Linien überdecken
                painter->fillRect(QRectF(0.2 * mm, y + 0.2 * mm, tabBreite(a) - 0.4 * mm, h - 0.4 * mm),
                                  QColor(235, 235, 235));
            }
            text(fettSchrift, QRectF(1.2 * mm, y, tabBreite(a) - 2.4 * mm, h), Qt::AlignLeft,
                 z.zellen.value(0));
            y += h;
            return;
        }
        const auto b = spaltenBreiten(a);
        if (painter && nr % 2 == 1 && !a.gitter)
            painter->fillRect(QRectF(0, y, tabBreite(a), h), QColor(244, 244, 244));
        gitterLinien(a, h);
        double x = 0;
        const double pad = 1.2 * mm;
        for (int i = 0; i < a.spalten.size(); ++i) {
            const QString s = i < z.zellen.size() ? z.zellen[i] : QString();
            zahlenZelle = zahlenspalte(a.spalten[i]);
            text(z.hervorheben ? fettSchrift : zellSchrift, QRectF(x + pad, y, b[i] - 2 * pad, h),
                 ausrichtung(a.spalten[i]), s);
            zahlenZelle = false;
            x += b[i];
        }
        y += h;
    }

    int hinweisZeilen(const Abschnitt &a) const
    {
        int n = 0;
        for (const QString &h : a.hinweise)
            n += umbrechen(hinweisSchrift, h).size();
        return n;
    }

    double abschnittHoehe(const Abschnitt &a) const
    {
        double h = ueberH(a) + a.kopfzeilen.size() * textHoehe;
        if (!a.spalten.isEmpty())
            h += kopfZeilenHoehe + a.zeilen.size() * zeilenH(a);
        if (!a.hinweise.isEmpty())
            h += 1.5 * mm + hinweisZeilen(a) * hinweisHoehe;
        if (!a.unterschriften.isEmpty())
            h += unterschriftHoehe;
        return h;
    }

    void setzeAbschnitt(const Abschnitt &a)
    {
        const double h = abschnittHoehe(a);
        const double kopfMitZeile = ueberH(a) + a.kopfzeilen.size() * textHoehe
                                    + (a.spalten.isEmpty() ? 0 : kopfZeilenHoehe + zeilenH(a));
        if (!amSeitenanfang()
            && (a.neueSeite || (a.zusammenhalten && y + h > unten() && h <= platzProSeite())
                || y + kopfMitZeile > unten()))
            neueSeite();

        ueberschrift(a, false);
        for (const QString &k : a.kopfzeilen) {
            text(textSchrift, QRectF(0, y, breite, textHoehe), Qt::AlignLeft, k);
            y += textHoehe;
        }
        if (!a.kopfzeilen.isEmpty())
            y += 1 * mm;
        if (a.ablaufplan)
            setzeAblaufplan(a);
        if (!a.spalten.isEmpty()) {
            tabellenKopf(a);
            int nr = 0;
            for (const Zeile &z : a.zeilen) {
                if (y + zeilenH(a) > unten()) {
                    neueSeite();
                    ueberschrift(a, true);
                    tabellenKopf(a);
                }
                zeile(a, z, nr++);
            }
            if (painter) {
                painter->setPen(QPen(Qt::black, 0.25 * mm));
                painter->drawLine(QPointF(0, y), QPointF(tabBreite(a), y));
            }
        }
        if (!a.hinweise.isEmpty())
            y += 1.5 * mm;
        for (const QString &hw : a.hinweise)
            for (const QString &s : umbrechen(hinweisSchrift, hw)) {
                if (y + hinweisHoehe > unten())
                    neueSeite();
                text(hinweisSchrift, QRectF(0, y, breite, hinweisHoehe), Qt::AlignLeft, s);
                y += hinweisHoehe;
            }
        if (!a.unterschriften.isEmpty()) {
            if (y + unterschriftHoehe > unten())
                neueSeite();
            const int n = static_cast<int>(a.unterschriften.size());
            const double abstand = 10 * mm;
            const double w = std::min(75 * mm, (breite - (n - 1) * abstand) / n);
            const double linieY = y + unterschriftHoehe - hinweisHoehe - 1 * mm;
            for (int i = 0; i < n; ++i) {
                const double x0 = i * (w + abstand);
                linie(linieY, 0.2, x0, x0 + w);
                text(fussSchrift, QRectF(x0, linieY + 0.5 * mm, w, hinweisHoehe), Qt::AlignLeft,
                     a.unterschriften[i]);
            }
            y += unterschriftHoehe;
        }
        y += 5 * mm;
    }

    // Ablaufplan: auf Breite und Rest der Seite eingepasst (höchstens 1,4-fach);
    // wäre er dort viel kleiner als auf einer leeren Seite, auf die nächste.
    void setzeAblaufplan(const Abschnitt &a)
    {
        const QSizeF g = ablaufplanGroesse(*a.ablaufplan);
        if (g.isEmpty())
            return;
        auto massstab = [&](double frei) { return std::min({breite / (g.width() * mm), frei / (g.height() * mm), 1.4}); };
        double s = massstab(unten() - y);
        if (!amSeitenanfang() && s < 0.75 * massstab(platzProSeite())) {
            neueSeite();
            s = massstab(unten() - y);
        }
        const double h = g.height() * mm * s;
        if (painter)
            zeichneAblaufplan(*painter, *a.ablaufplan, QRectF(0, y, breite, h));
        y += h + 2 * mm;
    }

    // --- Wertungsrichterzettel ------------------------------------------------
    // Feste Maße in mm; ein Zettel mit fünf Tänzen belegt etwa ein Drittel
    // der Seite, darunter bleibt Platz (abtrennbar) oder für weitere Zettel.
    static constexpr double kennMm = 4.5, kopfkastenMm = 12, rasterKopfMm = 10, tanzZeileMm = 7, luecke = 2;

    double fussMm(bool vorgabe) const { return vorgabe ? 15 : 12; }

    double zettelHoehe(int taenze, bool vorgabe) const
    {
        return (kennMm + kopfkastenMm + luecke + rasterKopfMm + taenze * tanzZeileMm + luecke + fussMm(vorgabe)) * mm;
    }

    void rahmen(const QRectF &r, double staerke)
    {
        if (!painter)
            return;
        painter->setPen(QPen(Qt::black, staerke * mm));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(r);
    }

    void strich(QPointF a, QPointF b, double staerke)
    {
        if (!painter)
            return;
        painter->setPen(QPen(Qt::black, staerke * mm));
        painter->drawLine(a, b);
    }

    void zeichneZettel(const WrZettel &z, double y0, bool vorgabe)
    {
        if (!painter)
            return;
        ++zettel;
        const QFont klein = schrift(7.5);
        const QFont feld = schrift(10);
        const QFont feldFett = schrift(10, true);
        const QFont nummer = schrift(11, true);

        // Kennzeile rechts über dem Rahmen, Hinweis links
        const double kennB = textBreite(klein, z.kennzeile) + 2 * mm;
        text(klein, QRectF(breite - kennB, y0, kennB, kennMm * mm), Qt::AlignRight, z.kennzeile);
        if (!z.hinweis.isEmpty()) {
            QFont kursiv = klein;
            kursiv.setItalic(true);
            text(kursiv, QRectF(0, y0, breite - kennB - 3 * mm, kennMm * mm), Qt::AlignLeft, z.hinweis);
        }
        double y0k = y0 + kennMm * mm;

        // Kopfkasten: Turnier am / in | Klasse | Runde / Seite
        const double kh = kopfkastenMm * mm;
        const double x1 = breite * 0.30, x2 = breite * 0.74;
        const QRectF mitte(x1, y0k, x2 - x1, kh);
        wasserzeichenText(mitte.adjusted(1 * mm, 0.5 * mm, -1 * mm, -0.5 * mm));
        rahmen(QRectF(0, y0k, breite, kh), 0.35);
        strich({x1, y0k}, {x1, y0k + kh}, 0.2);
        strich({x2, y0k}, {x2, y0k + kh}, 0.2);
        const double zh = (kh - 2 * mm) / 2;
        auto feldZeile = [&](double x, double b, double y, const QString &bez, const QString &wert) {
            const double lb = textBreite(feld, bez + QStringLiteral(" : "));
            text(feld, QRectF(x + 1.5 * mm, y, lb, zh), Qt::AlignLeft, bez + QStringLiteral(" : "));
            // Wert notfalls kleiner setzen statt kürzen
            QFont f = feldFett;
            const double platz = b - lb - 3 * mm;
            while (f.pointSizeF() > 7 && textBreite(f, wert) > platz)
                f.setPointSizeF(f.pointSizeF() - 0.5);
            text(f, QRectF(x + 1.5 * mm + lb, y, platz, zh), Qt::AlignLeft, wert);
        };
        feldZeile(0, x1, y0k + 1 * mm, tx(dok.sprache, "Turnier am"), z.datum);
        feldZeile(0, x1, y0k + 1 * mm + zh, tx(dok.sprache, "in"), z.ort);
        feldZeile(x1, x2 - x1, y0k + 1 * mm + zh / 2, tx(dok.sprache, "Klasse"), z.klasse);
        feldZeile(x2, breite - x2, y0k + 1 * mm, tx(dok.sprache, "Runde"), z.runde);
        zahlenZelle = true;
        feldZeile(x2, breite - x2, y0k + 1 * mm + zh, tx(dok.sprache, "Seite"), QString::number(z.seite));
        zahlenZelle = false;

        // Raster: diagonal geteilte Kopfzelle, 15 Felder, je Tanz eine Zeile
        double yr = y0k + kh + luecke * mm;
        double tanzB = 30 * mm;
        for (const QString &t : z.taenze)
            tanzB = std::max(tanzB, textBreite(feld, t) + 4 * mm);
        tanzB = std::min(tanzB, 48 * mm);
        const double fb = (breite - tanzB) / zettelFelder;
        const double rk = rasterKopfMm * mm, tz = tanzZeileMm * mm;
        const double rasterH = rk + z.taenze.size() * tz;
        ++tabellenkoepfe;
        strich({0, yr}, {tanzB, yr + rk}, 0.2);
        text(klein, QRectF(tanzB / 2, yr + 0.3 * mm, tanzB / 2 - 1.2 * mm, rk / 2), Qt::AlignRight, tx(dok.sprache, "Nr."));
        text(klein, QRectF(1.2 * mm, yr + rk / 2, tanzB / 2, rk / 2 - 0.3 * mm), Qt::AlignLeft, tx(dok.sprache, "Tanz"));
        for (int i = 0; i < zettelFelder; ++i) {
            const double x = tanzB + i * fb;
            strich({x, yr}, {x, yr + rasterH}, i == 0 ? 0.35 : 0.15);
            if (i < z.nummern.size()) {
                zahlenZelle = true;
                text(nummer, QRectF(x + 0.3 * mm, yr, fb - 0.6 * mm, rk), Qt::AlignHCenter, z.nummern[i]);
                zahlenZelle = false;
            }
        }
        strich({0, yr + rk}, {breite, yr + rk}, 0.35);
        const QFont gruppe = schrift(6.5);
        for (int t = 0; t < z.taenze.size(); ++t) {
            const double yt = yr + rk + t * tz;
            text(feld, QRectF(1.5 * mm, yt, tanzB - 3 * mm, tz), Qt::AlignLeft, z.taenze[t]);
            if (t > 0)
                strich({0, yt}, {breite, yt}, 0.15);
            if (t < z.gruppen.size()) {
                painter->setFont(gruppe);
                painter->setPen(QColor(120, 120, 120));
                for (int i = 0; i < z.gruppen[t].size() && i < zettelFelder; ++i)
                    painter->drawText(QRectF(tanzB + i * fb + 0.6 * mm, yt + 0.3 * mm, fb, tz / 2),
                                      Qt::AlignLeft | Qt::AlignTop, z.gruppen[t][i]);
            }
        }
        rahmen(QRectF(0, yr, breite, rasterH), 0.35);

        // Fußkasten: Unterschrift + „Kürzel) Name“ | Paare, Aufstellung, Vorgabe
        yr += rasterH + luecke * mm;
        const double fh = fussMm(vorgabe) * mm;
        const double xr = breite * 0.62;
        rahmen(QRectF(0, yr, breite, fh), 0.35);
        strich({xr, yr}, {xr, yr + fh}, 0.2);
        const double lh = 4.5 * mm;
        text(feld, QRectF(1.5 * mm, yr + 0.5 * mm, xr - 3 * mm, lh), Qt::AlignLeft, tx(dok.sprache, "Unterschrift:"));
        text(feldFett, QRectF(1.5 * mm, yr + fh - lh - 0.5 * mm, xr - 3 * mm, lh), Qt::AlignLeft,
             z.kuerzel + QStringLiteral(") ") + z.name);
        QStringList rechts{z.paareText.isEmpty() ? tx(dok.sprache, "%1 Paare").arg(z.paare) : z.paareText, tx(dok.sprache, "Aufstellung an Pos. %1").arg(z.position)};
        if (!z.vorgabe.isEmpty())
            rechts << z.vorgabe;
        const double ry = yr + (fh - rechts.size() * lh) / 2;
        zahlenZelle = true;
        for (int i = 0; i < rechts.size(); ++i)
            text(i == 0 ? feldFett : feld, QRectF(xr + 1 * mm, ry + i * lh, breite - xr - 2 * mm, lh), Qt::AlignHCenter,
                 rechts[i]);
        zahlenZelle = false;
    }

    int setzeZettel()
    {
        int taenze = 0;
        bool vorgabe = false;
        for (const WrZettel &z : dok.zettel) {
            taenze = std::max(taenze, static_cast<int>(z.taenze.size()));
            vorgabe = vorgabe || !z.vorgabe.isEmpty();
        }
        const double h = zettelHoehe(taenze, vorgabe);
        const double abstand = 8 * mm;
        int jeBlatt = std::clamp(dok.zettelJeBlatt, 1, 3);
        while (jeBlatt > 1 && jeBlatt * h + (jeBlatt - 1) * abstand > unten())
            --jeBlatt;
        for (int i = 0; i < dok.zettel.size(); ++i) {
            if (i > 0 && i % jeBlatt == 0) {
                beendeSeite();
                if (painter)
                    geraet.newPage();
                ++seite;
            }
            const int platz = i % jeBlatt;
            const double y0 = platz * (h + abstand);
            if (platz > 0 && painter) {
                // Schnittlinie zwischen zwei Zetteln
                QPen pen(QColor(150, 150, 150), 0.2 * mm, Qt::DashLine);
                painter->setPen(pen);
                painter->drawLine(QPointF(0, y0 - abstand / 2), QPointF(breite, y0 - abstand / 2));
            }
            zeichneZettel(dok.zettel[i], y0, vorgabe);
        }
        beendeSeite();
        return seite;
    }

    const Dokument &dok;
    QPagedPaintDevice &geraet;
    QPainter *painter;
    int gesamt;
    QString druckzeit;
    int seite = 1;
    double mm = 1, breite = 0, hoehe = 0, y = 0, inhaltOben = 0;
    double zeilenHoehe = 0, kopfZeilenHoehe = 0, hinweisHoehe = 0, textHoehe = 0, ueberHoehe = 0, fussOben = 0,
           unterschriftHoehe = 0, grossHoehe = 0;
    QFont grossSchrift;
    QFont titelSchrift, listenSchrift, kopfSchrift, ueberSchrift, spaltenSchrift, zellSchrift, fettSchrift,
        hinweisSchrift, textSchrift, fussSchrift;
};

QPageLayout freiesLayout(const Dokument &d)
{
    if (d.seiteBreiteMm > 0 && d.seiteHoeheMm > 0) { // Layout mit eigener Blattgröße
        const QSizeF mass(d.seiteBreiteMm, d.seiteHoeheMm);
        const bool quer = mass.width() > mass.height();
        const QPageSize groesse(quer ? mass.transposed() : mass, QPageSize::Millimeter);
        return QPageLayout(groesse, quer ? QPageLayout::Landscape : QPageLayout::Portrait, QMarginsF(0, 0, 0, 0),
                           QPageLayout::Millimeter);
    }
    return QPageLayout(QPageSize(QPageSize::A4), d.querformat ? QPageLayout::Landscape : QPageLayout::Portrait,
                       QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
}

// Ziffern nach Maß (Ziffernmass): Umriss jeder Ziffer aus der Schrift, einzeln
// auf Höhe und Breite gebracht. Als Fläche statt Text, damit die Millimeter
// auch ohne Arial Narrow am Rechner stimmen.
void zeichneZiffern(QPainter &p, const FreiesFeld &f, const QRectF &r, double mm, const QColor &farbe)
{
    const Ziffernmass &z = f.ziffern;
    QFont schrift;
    schrift.setFamilies({QStringLiteral("Arial Narrow"), QStringLiteral("Arial"), QStringLiteral("Helvetica"),
                         QStringLiteral("Liberation Sans Narrow"), QStringLiteral("Liberation Sans"),
                         QStringLiteral("Nimbus Sans")});
    schrift.setStyleHint(QFont::SansSerif);
    schrift.setBold(true);
    schrift.setPixelSize(500);
    schrift.setHintingPreference(QFont::PreferNoHinting);
    auto umriss = [&](QChar c) {
        QPainterPath w;
        w.addText(0, 0, schrift, QString(c));
        return w;
    };
    const double acht = umriss(QLatin1Char('8')).boundingRect().width();
    if (acht <= 0)
        return;
    QList<QPainterPath> pfade;
    QList<double> breiten;
    double summe = 0;
    for (const QChar c : f.text) {
        const QPainterPath w = umriss(c);
        const bool schmal = c == QLatin1Char('1') || c == QLatin1Char('7');
        const double b = std::clamp(w.boundingRect().width() / acht * z.breite, schmal ? z.schmalMin : z.breiteMin,
                                    z.breiteMax);
        pfade << w;
        breiten << b;
        summe += b;
    }
    const double platz = r.width() / mm;
    const double luecken = static_cast<double>(std::max<qsizetype>(1, pfade.size() - 1));
    const double abstand = pfade.size() < 2 ? 0 : std::clamp((platz - summe) / luecken, z.abstandMin, z.abstand);
    const double stauchung = std::min(1.0, (platz - abstand * luecken) / summe);
    double x = r.center().x() - (summe * stauchung + abstand * static_cast<double>(pfade.size() - 1)) * mm / 2;
    const double y = r.center().y() - z.hoehe * mm / 2;
    for (qsizetype i = 0; i < pfade.size(); ++i) {
        const QRectF u = pfade[i].boundingRect();
        const double b = breiten[i] * stauchung * mm;
        if (u.width() <= 0 || u.height() <= 0)
            continue;
        const QTransform t = QTransform::fromTranslate(x, y)
                                 .scale(b / u.width(), z.hoehe * mm / u.height())
                                 .translate(-u.x(), -u.y());
        p.fillPath(t.map(pfade[i]), farbe);
        x += b + abstand * mm;
    }
}

// Ein frei gesetztes Feld; `mm` = Gerätepunkte je Millimeter. Felder mit
// Schriftgröße 0 werden so groß gesetzt, wie Breite und Höhe es erlauben.
void zeichneFeld(QPainter &p, const FreiesFeld &f, double mm, QPaintDevice &geraet)
{
    const QRectF r(f.x * mm, f.y * mm, f.b * mm, f.h * mm);
    const QColor farbe = f.farbe.isEmpty() ? QColor(Qt::black) : QColor(f.farbe);
    if (!f.bild.isEmpty()) {
        // Bild (Logo): seitentreu eingepasst, mittig im Feld.
        const QImage bild = QImage::fromData(f.bild);
        if (!bild.isNull() && f.bildFuellt) {
            p.drawImage(r, bild);
        } else if (!bild.isNull()) {
            const QSizeF g = QSizeF(bild.size()).scaled(r.size(), Qt::KeepAspectRatio);
            p.drawImage(QRectF(r.center().x() - g.width() / 2, r.center().y() - g.height() / 2, g.width(),
                               g.height()),
                        bild);
        }
        return;
    }
    if (f.strecke) {
        p.setPen(QPen(farbe, (f.strichMm > 0 ? f.strichMm : 0.25) * mm));
        p.drawLine(r.topLeft(), r.bottomRight());
        return;
    }
    if (f.rahmen) {
        p.setPen(QPen(farbe, (f.strichMm > 0 ? f.strichMm : 0.4) * mm));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
    }
    if (!f.module.empty()) {
        // QR-Code: Module als gefüllte Quadrate, mittig im Feld.
        const double n = static_cast<double>(f.module.size());
        const double kante = std::min(r.width(), r.height()) / n;
        const QPointF o(r.center().x() - kante * n / 2, r.center().y() - kante * n / 2);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        for (std::size_t z = 0; z < f.module.size(); ++z)
            for (std::size_t sp = 0; sp < f.module[z].size(); ++sp)
                if (f.module[z][sp])
                    p.drawRect(QRectF(o.x() + sp * kante, o.y() + z * kante, kante + 0.01, kante + 0.01));
        p.setBrush(Qt::NoBrush);
        return;
    }
    if (!f.striche.empty()) {
        // Strichcode: zusammenhängende Striche als ein Rechteck (keine Haarlinien dazwischen).
        const double breite = r.width() / static_cast<double>(f.striche.size());
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        for (std::size_t i = 0; i < f.striche.size();) {
            if (!f.striche[i]) {
                ++i;
                return;
            }
            std::size_t ende = i;
            while (ende < f.striche.size() && f.striche[ende])
                ++ende;
            p.drawRect(QRectF(r.left() + static_cast<double>(i) * breite, r.top(),
                              static_cast<double>(ende - i) * breite, r.height()));
            i = ende;
        }
        p.setBrush(Qt::NoBrush);
        return;
    }
    if (f.linie) {
        p.setPen(QPen(farbe, (f.strichMm > 0 ? f.strichMm : 0.25) * mm));
        p.drawLine(QPointF(r.left(), r.bottom()), QPointF(r.right(), r.bottom()));
        return;
    }
    if (f.text.isEmpty())
        return;
    if (f.ziffern.hoehe > 0) {
        zeichneZiffern(p, f, r, mm, farbe);
        return;
    }
    QFont schrift = druckintern::druckschrift(f.schrift);
    schrift.setBold(f.fett);
    schrift.setItalic(f.kursiv);
    double punkt = f.punkt;
    if (punkt <= 0) {
        // Höhe in Punkt als Start, dann auf Breite und Höhe begrenzen.
        punkt = std::max(4.0, f.h * 72.0 / 25.4);
        schrift.setPointSizeF(punkt);
        const QFontMetricsF m(schrift, &geraet);
        const QRectF t = m.tightBoundingRect(f.text);
        const double faktor = std::min(r.width() / std::max(1.0, m.horizontalAdvance(f.text)),
                                       r.height() / std::max(1.0, t.height()));
        punkt = std::max(4.0, punkt * faktor * 0.97);
        schrift.setPointSizeF(punkt);
        // Ziffern optisch mittig: am engen Umriss ausrichten statt an der Schriftlinie.
        const QFontMetricsF m2(schrift, &geraet);
        const QRectF t2 = m2.tightBoundingRect(f.text);
        p.setFont(schrift);
        p.setPen(farbe);
        const double x = r.left() + (r.width() - m2.horizontalAdvance(f.text)) / 2;
        const double y = r.top() + (r.height() - t2.height()) / 2 - t2.top();
        p.drawText(QPointF(x, y), f.text);
        return;
    }
    schrift.setPointSizeF(punkt);
    p.setFont(schrift);
    p.setPen(farbe);
    if (f.text.contains(QLatin1Char('\n'))) { // mehrzeilig (Layout): umbrechen, nicht kürzen
        p.drawText(r, f.ausrichtung | Qt::TextWordWrap, f.text);
        return;
    }
    const QFontMetricsF m(schrift, &geraet);
    p.drawText(r, f.ausrichtung, m.elidedText(f.text, Qt::ElideRight, r.width()));
}

// Frei gesetzte Blätter (Urkunden, Startnummern).
int zeichneFreieSeiten(const Dokument &d, QPagedPaintDevice &geraet, QPainter &p)
{
    const double mm = geraet.logicalDpiY() / 25.4;
    const QRect blatt = freiesLayout(d).fullRectPixels(geraet.logicalDpiY());
    int seiten = 0;
    for (const FreieSeite &s : d.freieSeiten) {
        if (seiten > 0)
            geraet.newPage();
        ++seiten;
        if (!s.bildPfad.isEmpty()) {
            const QImage bild(s.bildPfad);
            if (!bild.isNull())
                p.drawImage(QRectF(blatt), bild);
        }
        if (!s.bildDaten.isEmpty()) {
            const QImage bild = QImage::fromData(s.bildDaten);
            if (!bild.isNull())
                p.drawImage(QRectF(blatt), bild);
        }
        for (const FreiesFeld &f : s.felder)
            zeichneFeld(p, f, mm, geraet);
    }
    return seiten;
}

} // namespace

void zeichneFreiesFeld(QPainter &p, const FreiesFeld &f, double mm, QPaintDevice &geraet)
{
    zeichneFeld(p, f, mm, geraet);
}

int drucke(const Dokument &dokument, QPagedPaintDevice &geraet, Druckstatistik *statistik)
{
    return drucke(QList<Dokument>{dokument}, geraet, statistik);
}

namespace {
// Blatt setzen. Layouts mit eigener Blattgröße (Designer): QPrinter lehnt setPageLayout mit Rand 0
// am echten Drucker ab (Mindestränder; Blatt bliebe A4). Dann Vollseite und Größe, Lage und Ränder
// einzeln. Die übrigen Listen bleiben unverändert (offen: dasselbe gilt dort für „quer“).
void setzeBlattAufGeraet(QPagedPaintDevice &geraet, const Dokument &d, const QPageLayout &l)
{
    if (geraet.setPageLayout(l) || d.seiteBreiteMm <= 0 || d.seiteHoeheMm <= 0)
        return;
    if (auto *drucker = dynamic_cast<QPrinter *>(&geraet))
        drucker->setFullPage(true);
    geraet.setPageSize(l.pageSize());
    geraet.setPageOrientation(l.orientation());
    geraet.setPageMargins(l.margins(), l.units());
}
} // namespace

int drucke(const QList<Dokument> &dokumente, QPagedPaintDevice &geraet, Druckstatistik *statistik)
{
    if (dokumente.isEmpty())
        return -1;
    for (const Dokument &d : dokumente)
        if (!d.fehler.isEmpty())
            return -1;
    const QDateTime jetzt = QDateTime::currentDateTime();
    auto layout = [](const Dokument &d) { return d.freieSeiten.isEmpty() ? seitenLayout(d) : freiesLayout(d); };
    setzeBlattAufGeraet(geraet, dokumente.front(), layout(dokumente.front()));
    QPainter painter;
    if (!painter.begin(&geraet))
        return -1;
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    Druckstatistik st;
    for (int i = 0; i < dokumente.size(); ++i) {
        const Dokument &d = dokumente[i];
        const QString zeit = d.druckzeit.isEmpty() ? druckintern::zeitpunkt(jetzt, d.sprache) : d.druckzeit;
        if (i > 0) {
            setzeBlattAufGeraet(geraet, d, layout(d));
            geraet.newPage();
        }
        if (!d.freieSeiten.isEmpty()) {
            const int n = zeichneFreieSeiten(d, geraet, painter);
            st.seiten += n;
            st.seitenJeDokument << n;
            continue;
        }
        Setzer zaehler(d, geraet, nullptr, 0, zeit);
        const int seiten = zaehler.setze();
        Setzer setzer(d, geraet, &painter, seiten, zeit);
        const int gezeichnet = setzer.setze();
        st.seiten += gezeichnet;
        st.tabellenkoepfe += setzer.tabellenkoepfe;
        st.gekuerzteZahlen += setzer.gekuerzteZahlen;
        st.gekuerzteTexte += setzer.gekuerzteTexte;
        st.wasserzeichen += setzer.wasserzeichen;
        st.zettel += setzer.zettel;
        st.seitenJeDokument << gezeichnet;
    }
    painter.end();
    if (statistik)
        *statistik = st;
    return st.seiten;
}

int speicherePdf(const Dokument &dokument, const QString &pfad, QString *fehler)
{
    return speicherePdf(QList<Dokument>{dokument}, pfad, fehler);
}

int speicherePdf(const QList<Dokument> &dokumente, const QString &pfad, QString *fehler)
{
    for (const Dokument &d : dokumente)
        if (!d.fehler.isEmpty()) {
            if (fehler)
                *fehler = d.fehler;
            return -1;
        }
    if (dokumente.isEmpty()) {
        if (fehler)
            *fehler = QStringLiteral("Keine Liste gewählt.");
        return -1;
    }
    QPdfWriter pdf(pfad);
    pdf.setResolution(300);
    pdf.setCreator(QStringLiteral("Tanzturnier"));
    const Dokument &erstes = dokumente.front();
    pdf.setTitle(erstes.turnier.isEmpty() ? erstes.liste : erstes.liste + QStringLiteral(" – ") + erstes.turnier);
    const int seiten = drucke(dokumente, pdf);
    if (seiten < 0 && fehler)
        *fehler = QStringLiteral("PDF konnte nicht geschrieben werden: %1").arg(pfad);
    return seiten;
}

} // namespace tz
