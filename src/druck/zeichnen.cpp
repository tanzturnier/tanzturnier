// Darstellung: ein Dokument wird mit QPainter auf ein QPagedPaintDevice
// gesetzt. Die Zeilenhöhe hängt nur vom Text und der Spaltenbreite ab, daher lässt sich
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
    // Zettel der Formationen: Ränder des DTV-Formulars, damit drei auf ein Blatt passen.
    if (!d.zettel.isEmpty() && !d.zettel.front().gebiete.isEmpty())
        return QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(10, 8, 10, 8), QPageLayout::Millimeter);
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
        zellSchrift = schrift(d.grosseSchrift ? 13 : 9);
        fettSchrift = schrift(d.grosseSchrift ? 13 : 9, true);
        hinweisSchrift = schrift(8);
        hinweisSchrift.setItalic(true);
        textSchrift = schrift(9.5);
        fussSchrift = schrift(d.zettel.isEmpty() ? 8 : 7);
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
    int zettel = 0, ohneNummern = 0;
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

    // Teilt ein Wort, das allein nicht in die Zeile passt; liefert den Rest.
    QString teileWort(const QFont &f, QString wort, double platz, QStringList &zeilen) const
    {
        while (wort.size() > 1 && textBreite(f, wort) > platz) {
            qsizetype n = wort.size() - 1;
            while (n > 1 && textBreite(f, wort.left(n)) > platz)
                --n;
            if (n > 1 && wort[n - 1].isHighSurrogate())
                --n;
            zeilen << wort.left(n);
            wort.remove(0, n);
        }
        return wort;
    }

    // Bricht an Zeilenwechseln und Leerzeichen um, ein Wort nur, wenn es allein nicht in die Zeile passt.
    QStringList umbrechen(const QFont &f, const QString &s, double platz) const
    {
        QStringList zeilen;
        for (const QString &absatz : s.split(u'\n')) {
            QString aktuell;
            for (const QString &wort : absatz.simplified().split(u' ', Qt::SkipEmptyParts)) {
                if (const QString probe = aktuell + u' ' + wort; !aktuell.isEmpty() && textBreite(f, probe) <= platz) {
                    aktuell = probe;
                    continue;
                }
                if (!aktuell.isEmpty())
                    zeilen << aktuell;
                aktuell = teileWort(f, wort, platz, zeilen);
            }
            if (!aktuell.isEmpty())
                zeilen << aktuell;
        }
        return zeilen;
    }
    QStringList umbrechen(const QFont &f, const QString &s) const { return umbrechen(f, s, breite); }

    void text(const QFont &f, const QRectF &r, int ausrichtung, const QString &s, const QColor &farbe = Qt::black)
    {
        if (!painter)
            return;
        painter->setFont(f);
        painter->setPen(farbe);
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

    // Graues Turnierkürzel im Kopf der Wertungsrichterzettel; wird vor dem Text gezeichnet.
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
        painter->setPen(QColor(205, 205, 205));
        painter->drawText(r, Qt::AlignCenter | Qt::TextSingleLine, dok.wasserzeichen);
        ++wasserzeichen;
    }

    // Angaben zum Turnier unter dem Kopf der ersten Seite, ohne Kasten; darunter
    // rechts die Kurzzeile, abgeschlossen mit einer feinen grauen Linie.
    double angabenHoehe() const
    {
        if (seite != 1 || (dok.angabenLinks.isEmpty() && dok.angabenRechts.isEmpty() && dok.angabenZusatz.isEmpty()))
            return 0;
        const auto zeilen = std::max(dok.angabenLinks.size(), dok.angabenRechts.size());
        return (zeilen + (dok.angabenZusatz.isEmpty() ? 0 : 1)) * textHoehe + 2 * mm;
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

    // Seitenkopf: Veranstaltung groß, darunter Datum und Ort, dann links das
    // Turnier mit Runde und rechts der Name der Liste über einer Linie.
    void beginneSeite()
    {
        if (dok.ohneKopf) {
            y = 0;
            return;
        }
        const double h1 = QFontMetricsF(titelSchrift, &geraet).height();
        const double h2 = QFontMetricsF(kopfSchrift, &geraet).height() * 1.2;
        const double h3 = QFontMetricsF(listenSchrift, &geraet).height() * 1.1;
        const double ah = angabenHoehe();
        text(titelSchrift, QRectF(0, 0, breite, h1), Qt::AlignLeft, dok.veranstaltung);
        double y0 = h1;
        QString zeile2 = dok.datum;
        if (!dok.ort.isEmpty())
            zeile2 += (zeile2.isEmpty() ? QString() : QStringLiteral("  ·  ")) + dok.ort;
        text(kopfSchrift, QRectF(0, y0, breite, h2), Qt::AlignLeft, zeile2);
        y0 += h2 + 1.5 * mm;
        // Ein eigener Titel („Wertungen der Vorrunde“) nennt die Runde schon.
        const QString name = dok.titel.isEmpty() ? dok.liste : dok.titel;
        const QString wo = dok.titel.isEmpty() ? turnierUndRunde() : dok.turnier;
        QFont f = listenSchrift; // lange Turniernamen kleiner setzen statt kürzen
        while (f.pointSizeF() > 8 && textBreite(f, wo) + textBreite(f, name) > breite - 4 * mm)
            f.setPointSizeF(f.pointSizeF() - 0.5);
        const double lb = textBreite(f, name) + 2 * mm;
        text(f, QRectF(0, y0, breite - lb, h3), Qt::AlignLeft, wo);
        text(f, QRectF(breite - lb, y0, lb, h3), Qt::AlignRight, name);
        y0 += h3 + 1 * mm;
        linie(y0, 0.4);
        if (ah > 0) {
            const double oben = y0 + 2 * mm;
            const double halb = breite / 2;
            const auto zeilen = std::max(dok.angabenLinks.size(), dok.angabenRechts.size());
            angabenSpalte(dok.angabenLinks, 0, halb, oben);
            angabenSpalte(dok.angabenRechts, halb + 1 * mm, halb - 1 * mm, oben);
            if (!dok.angabenZusatz.isEmpty())
                text(kopfSchrift, QRectF(0, oben + zeilen * textHoehe, breite, textHoehe), Qt::AlignRight,
                     dok.angabenZusatz);
            y0 = oben + ah;
            strich({0, y0}, {breite, y0}, 0.2, tabellenGrau());
        }
        y = y0 + 4 * mm;
    }

    // Linien in Tabellen: hellgrau, damit die Zahlen vorn stehen.
    static QColor tabellenGrau() { return QColor(190, 190, 190); }

    QString turnierUndRunde() const
    {
        if (dok.runde.isEmpty())
            return dok.turnier;
        return dok.turnier.isEmpty() ? dok.runde : dok.turnier + QStringLiteral(" · ") + dok.runde;
    }

    // Fuß: links Liste, Turnier und Regelwerk, rechts Druckzeit und Seite. Ohne
    // Listenkopf (Zettel, Streifen je Paar) steht dort auch die Veranstaltung.
    void beendeSeite()
    {
        if (dok.zettel.isEmpty())
            linie(fussOben, 0.2);
        const double h = hoehe - fussOben;
        QString rechts = gesamt > 0 ? tx(dok.sprache, "Seite %1 von %2").arg(seite).arg(gesamt)
                                    : tx(dok.sprache, "Seite %1").arg(seite);
        if (!druckzeit.isEmpty())
            rechts = tx(dok.sprache, "Gedruckt %1  ·  ").arg(druckzeit) + rechts;
        const double rb = textBreite(fussSchrift, rechts) + 2 * mm;
        QStringList links{dok.liste};
        const bool ohneListenkopf = !dok.zettel.isEmpty() || dok.ohneKopf;
        for (const QString &s : {ohneListenkopf ? dok.veranstaltung : QString(), turnierUndRunde(), dok.regelwerk})
            if (!s.isEmpty())
                links << s;
        text(fussSchrift, QRectF(0, fussOben, breite - rb, h), Qt::AlignLeft,
             links.join(QStringLiteral("  ·  ")));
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
    // Text einer Zelle: passt er nicht in die Spalte (lange Paar- und Vereinsnamen),
    // bricht er um; erst was nicht in drei Zeilen passt, wird gekürzt (Abschnitt::vollstaendig: nie).
    QStringList zellZeilen(const Abschnitt &a, const Zeile &z, int i) const
    {
        const QString s = z.zellen.value(i);
        const double platz = spaltenBreiten(a)[i] - 2.4 * mm;
        const QFont &f = z.hervorheben ? fettSchrift : zellSchrift;
        if (a.gitter || zahlenspalte(a.spalten[i]) || (textBreite(f, s) <= platz && !(a.vollstaendig && s.contains(u'\n'))))
            return {s};
        if (a.vollstaendig)
            return umbrechen(f, s, platz);
        QStringList l;
        for (const QString &wort : s.split(u' ', Qt::SkipEmptyParts)) {
            const bool passt = !l.isEmpty() && textBreite(f, l.last() + u' ' + wort) <= platz;
            if (passt || l.size() == 3)
                l.last() += u' ' + wort;
            else
                l << wort;
        }
        return l;
    }
    double zeilenH(const Abschnitt &a, const Zeile &z) const
    {
        qsizetype n = 1;
        if (!z.trenner)
            for (int i = 0; i < a.spalten.size(); ++i)
                n = std::max(n, zellZeilen(a, z, i).size());
        return zeilenHoehe * a.zeilenFaktor + static_cast<double>(n - 1) * umbruchHoehe();
    }
    // Vollständige Zeile, die auch auf eine leere Seite nicht ganz passt: Sie wird über Seiten geteilt.
    bool zuHoch(const Abschnitt &a, const Zeile &z) const
    {
        return a.vollstaendig && !z.trenner && zeilenH(a, z) > platzProSeite() - ueberH(a) - tabellenKopfH(a);
    }
    double mindestH(const Abschnitt &a, const Zeile &z) const
    {
        return zuHoch(a, z) ? zeilenHoehe * a.zeilenFaktor + 2 * umbruchHoehe() : zeilenH(a, z);
    }
    void geteilteZeile(const Abschnitt &a, const Zeile &z, int nr)
    {
        QList<QStringList> zellen;
        qsizetype n = 1;
        for (int i = 0; i < a.spalten.size(); ++i) {
            zellen << zellZeilen(a, z, i);
            n = std::max(n, zellen.last().size());
        }
        for (qsizetype ab = 0; ab < n;) {
            if (y + zeilenHoehe * a.zeilenFaktor + (ab == 0 ? 2 * umbruchHoehe() : 0) > unten()) {
                neueSeite();
                ueberschrift(a, true);
                tabellenKopf(a);
            }
            const auto k = 1 + static_cast<qsizetype>(std::max(0.0, unten() - y - zeilenHoehe * a.zeilenFaktor) / umbruchHoehe());
            Zeile teil = z;
            teil.linieDavor = z.linieDavor && ab == 0;
            for (qsizetype i = 0; i < zellen.size() && i < teil.zellen.size(); ++i)
                teil.zellen[i] = zellen[i].mid(ab, k).join(u'\n');
            obenbuendig = true; // Zeit und Art neben die erste Zeile, nicht in die Blattmitte
            zeile(a, teil, nr);
            obenbuendig = false;
            ab += k;
        }
    }
    double umbruchHoehe() const { return zeilenHoehe * 0.78; }
    double zeilenSumme(const Abschnitt &a) const
    {
        double h = 0;
        for (const Zeile &z : a.zeilen)
            h += zeilenH(a, z);
        return h;
    }
    double ueberH(const Abschnitt &a) const
    {
        return a.ueberschrift.isEmpty() ? 0 : a.gross ? grossHoehe : ueberHoehe;
    }

    double tabBreite(const Abschnitt &a) const
    {
        return a.hoechstBreiteMm > 0 ? std::min(breite, a.hoechstBreiteMm * mm) : breite;
    }

    QList<double> mindestbreiten(const Abschnitt &a) const
    {
        const double pad = 2.6 * mm;
        QList<double> minimum;
        for (int i = 0; i < a.spalten.size(); ++i) {
            double b = textBreite(spaltenSchrift, a.spalten[i].titel) + pad;
            if (zahlenspalte(a.spalten[i]))
                for (const Zeile &z : a.zeilen)
                    if (!z.trenner && i < z.zellen.size())
                        b = std::max(b, textBreite(fettSchrift, z.zellen[i]) + pad + 0.4 * mm);
            minimum << b;
        }
        return minimum;
    }

    // Zahlenspalten werden nie gekürzt: ihre Mindestbreite ist der breiteste
    // tatsächliche Inhalt (Kopf und alle Zellen, fett gemessen). Textspalten
    // (Paar, Verein) teilen sich den Rest und werden notfalls mit „…“ gekürzt.
    QList<double> spaltenBreiten(const Abschnitt &a) const
    {
        if (const auto it = m_breiten.find(&a); it != m_breiten.end())
            return it.value();
        const int n = static_cast<int>(a.spalten.size());
        const QList<double> minimum = mindestbreiten(a);
        QList<double> b(n);
        QList<bool> fest(n, false);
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
    bool obenbuendig = false;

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

    void spaltenLinien(const Abschnitt &a, double y0, double h)
    {
        const auto b = spaltenBreiten(a);
        double x = 0;
        for (int i = 0; i + 1 < b.size(); ++i) {
            x += b[i];
            strich({x, y0}, {x, y0 + h}, 0.15, tabellenGrau());
        }
    }

    double tabellenKopfH(const Abschnitt &a) const { return a.spaltengruppen.isEmpty() ? kopfZeilenHoehe : 2 * kopfZeilenHoehe; }

    // Zweite Kopfzeile über den Spaltentiteln (Abschnitt::spaltengruppen).
    void spaltenGruppen(const Abschnitt &a)
    {
        const auto b = spaltenBreiten(a);
        if (painter)
            painter->fillRect(QRectF(0, y, tabBreite(a), kopfZeilenHoehe), QColor(225, 225, 225));
        double x = 0;
        int i = 0;
        const double pad = 1.2 * mm;
        for (const auto &[titel, anzahl] : a.spaltengruppen) {
            double w = 0;
            for (int k = 0; k < anzahl && i < b.size(); ++k)
                w += b[i++];
            if (x > 0)
                strich({x, y}, {x, y + kopfZeilenHoehe}, 0.15, tabellenGrau());
            text(spaltenSchrift, QRectF(x + pad, y, w - 2 * pad, kopfZeilenHoehe), Qt::AlignHCenter, titel);
            x += w;
        }
        y += kopfZeilenHoehe;
    }

    void tabellenKopf(const Abschnitt &a)
    {
        if (a.spalten.isEmpty())
            return;
        if (!a.spaltengruppen.isEmpty())
            spaltenGruppen(a);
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
        if (a.spaltenlinien)
            spaltenLinien(a, y - kopfZeilenHoehe, kopfZeilenHoehe);
    }

    // Zwischenzeile über die ganze Breite.
    void trennzeile(const Abschnitt &a, const Zeile &z, double h)
    {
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
    }

    // Zelle in Spalte `i` ab `x`, Breite `b`, Zeilenhöhe `h`.
    void zelle(const Abschnitt &a, const Zeile &z, int i, double x, double b, double h)
    {
        const double pad = 1.2 * mm;
        const QStringList l = zellZeilen(a, z, i);
        const double lh = umbruchHoehe(), erste = zeilenHoehe * a.zeilenFaktor;
        const double oben = y + (obenbuendig ? erste - lh : h - static_cast<double>(l.size()) * lh) / 2;
        zahlenZelle = zahlenspalte(a.spalten[i]);
        const Zellstil stil = z.stile.value(i);
        if (painter && stil.ton > 0)
            painter->fillRect(QRectF(x, y, b, h), stil.ton == 1 ? QColor(214, 214, 214) : stil.ton == 2 ? QColor(160, 160, 160) : Qt::black);
        QFont f = z.hervorheben || stil.fett ? fettSchrift : zellSchrift;
        f.setStrikeOut(stil.durchgestrichen);
        for (int k = 0; k < l.size(); ++k)
            text(f,
                 l.size() == 1 ? QRectF(x + pad, y, b - 2 * pad, obenbuendig ? erste : h)
                               : QRectF(x + pad, oben + k * lh, b - 2 * pad, lh),
                 ausrichtung(a.spalten[i]), l[k], stil.ton >= 3 ? Qt::white : Qt::black);
        zahlenZelle = false;
    }

    void zeile(const Abschnitt &a, const Zeile &z, int nr)
    {
        const double h = zeilenH(a, z);
        if (z.trenner) {
            trennzeile(a, z, h);
            return;
        }
        const auto b = spaltenBreiten(a);
        if (painter && nr % 2 == 1 && !a.gitter)
            painter->fillRect(QRectF(0, y, tabBreite(a), h), QColor(244, 244, 244));
        gitterLinien(a, h);
        if (a.spaltenlinien)
            spaltenLinien(a, y, h);
        if (z.linieDavor)
            strich({0, y}, {tabBreite(a), y}, 0.25, QColor(120, 120, 120));
        double x = 0;
        for (int i = 0; i < a.spalten.size(); ++i) {
            zelle(a, z, i, x, b[i], h);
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

    QStringList kopfText(const Abschnitt &a) const
    {
        QStringList l;
        for (const QString &k : a.kopfzeilen) {
            const QStringList teile = umbrechen(textSchrift, k);
            l << (teile.size() > 1 ? teile : QStringList{k});
        }
        return l;
    }

    double abschnittHoehe(const Abschnitt &a) const
    {
        double h = ueberH(a) + kopfText(a).size() * textHoehe;
        if (!a.spalten.isEmpty())
            h += tabellenKopfH(a) + zeilenSumme(a);
        if (!a.hinweise.isEmpty())
            h += 1.5 * mm + hinweisZeilen(a) * hinweisHoehe;
        if (!a.unterschriften.isEmpty())
            h += unterschriftHoehe;
        return h;
    }

    // Neue Seite, wenn der Abschnitt sie verlangt oder hier nicht sinnvoll beginnen kann.
    void beginneAbschnitt(const Abschnitt &a, double kopfH)
    {
        const double h = abschnittHoehe(a);
        // Text über mehr als eine Seite beginnt hier und läuft weiter.
        const double kopfMitZeile = ueberH(a) + (ueberH(a) + kopfH > platzProSeite() ? 3 * textHoehe : kopfH)
                                    + (a.spalten.isEmpty() ? 0 : tabellenKopfH(a) + (a.zeilen.isEmpty() ? zeilenHoehe : mindestH(a, a.zeilen.first())));
        if (!amSeitenanfang()
            && (a.neueSeite || (a.zusammenhalten && y + h > unten() && h <= platzProSeite())
                || y + kopfMitZeile > unten()))
            neueSeite();
    }

    void setzeKopfzeilen(const Abschnitt &a, const QStringList &kopfzeilen)
    {
        for (const QString &k : kopfzeilen) {
            if (y + textHoehe > unten()) {
                neueSeite();
                ueberschrift(a, true);
            }
            text(textSchrift, QRectF(0, y, breite, textHoehe), Qt::AlignLeft, k);
            y += textHoehe;
        }
        if (!a.kopfzeilen.isEmpty())
            y += 1 * mm;
    }

    void setzeTabelle(const Abschnitt &a)
    {
        if (a.spalten.isEmpty())
            return;
        tabellenKopf(a);
        int nr = 0;
        for (const Zeile &z : a.zeilen) {
            if (y + mindestH(a, z) > unten()) {
                neueSeite();
                ueberschrift(a, true);
                tabellenKopf(a);
            }
            if (zuHoch(a, z))
                geteilteZeile(a, z, nr);
            else
                zeile(a, z, nr);
            nr = z.trenner ? 0 : nr + 1; // Streifen beginnen nach jeder Zwischenzeile neu
        }
        if (painter && (a.gitter || a.spaltenlinien)) {
            painter->setPen(QPen(Qt::black, 0.25 * mm));
            painter->drawLine(QPointF(0, y), QPointF(tabBreite(a), y));
        }
    }

    void setzeHinweise(const Abschnitt &a)
    {
        if (!a.hinweise.isEmpty())
            y += 1.5 * mm;
        for (const QString &hw : a.hinweise)
            for (const QString &s : umbrechen(hinweisSchrift, hw)) {
                if (y + hinweisHoehe > unten())
                    neueSeite();
                text(hinweisSchrift, QRectF(0, y, breite, hinweisHoehe), Qt::AlignLeft, s);
                y += hinweisHoehe;
            }
    }

    // Unterschriftslinien nebeneinander; eine am Gerät geleistete Unterschrift steht über der ersten.
    void setzeUnterschriftsfelder(const Abschnitt &a)
    {
        if (a.unterschriften.isEmpty())
            return;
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
        if (painter && !a.unterschriftStriche.empty()) {
            const double mass = std::min(w / 1000, (linieY - y) / 300);
            painter->setPen(QPen(Qt::black, 0.3 * mm, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            for (const std::vector<int> &strich : a.unterschriftStriche) {
                QPolygonF zug;
                for (size_t k = 0; k + 1 < strich.size(); k += 2)
                    zug << QPointF(strich[k] * mass, y + strich[k + 1] * mass);
                painter->drawPolyline(zug);
            }
        }
        y += unterschriftHoehe;
    }

    void setzeAbschnitt(const Abschnitt &a)
    {
        const QStringList kopfzeilen = kopfText(a);
        beginneAbschnitt(a, kopfzeilen.size() * textHoehe);
        ueberschrift(a, false);
        setzeKopfzeilen(a, kopfzeilen);
        if (a.ablaufplan)
            setzeAblaufplan(a);
        setzeTabelle(a);
        setzeHinweise(a);
        setzeUnterschriftsfelder(a);
        y += 5 * mm;
        if (a.schnittlinie && y < unten()) {
            if (painter) {
                painter->setPen(QPen(Qt::black, 0.15 * mm, Qt::DashLine));
                painter->drawLine(QPointF(0, y - 1 * mm), QPointF(breite, y - 1 * mm));
            }
            y += 4 * mm;
        }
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
    // Aufbau: Kennzeile, Kopfkasten, darunter Blöcke zu je
    // `zettelFelder` Startnummern (Kopfzeile, je Tanz eine Zeile, bei
    // Kreuzrunden eine Summenzeile), direkt daran der Fußkasten. Maße in mm
    // aus intern.h (zettelmass), damit der Erzeuger die Höhe vorab kennt.
    int bloecke(const WrZettel &z) const { return druckintern::zettelmass::bloecke(static_cast<int>(z.nummern.size())); }

    int fussZeilen(const WrZettel &z) const
    {
        return 1 + (z.position > 0 ? 1 : 0) + (z.vorgabe.isEmpty() ? 0 : 1);
    }

    double zettelHoehe(const WrZettel &z) const
    {
        using namespace druckintern::zettelmass;
        if (!z.gebiete.isEmpty())
            return rjsHoehe(static_cast<int>(z.gebiete.size())) * mm;
        return (kenn + kopfkasten + bloeckeHoehe(bloecke(z), static_cast<int>(z.taenze.size()), z.summenzeile)
                + fuss(fussZeilen(z)))
               * mm;
    }

    void rahmen(const QRectF &r, double staerke)
    {
        if (!painter)
            return;
        painter->setPen(QPen(Qt::black, staerke * mm));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(r);
    }

    void strich(QPointF a, QPointF b, double staerke, const QColor &farbe = Qt::black)
    {
        if (!painter)
            return;
        painter->setPen(QPen(farbe, staerke * mm));
        painter->drawLine(a, b);
    }

    // Text in einem Feld, notfalls kleiner gesetzt statt gekürzt.
    void eingepasst(QFont f, double kleinste, const QRectF &r, const QString &s)
    {
        while (f.pointSizeF() > kleinste && textBreite(f, s) > r.width())
            f.setPointSizeF(f.pointSizeF() - 0.5);
        text(f, r, Qt::AlignLeft, s);
    }

    // Über dem Rahmen: rechts die Kennzeile, links Vorgabe, Folgeseite, Hinweis und wer fehlt.
    void rjsKennzeile(const WrZettel &z, double y0)
    {
        using namespace druckintern::zettelmass;
        const QFont klein = schrift(7.5), oberhalb = schrift(8.5, true);
        QStringList oben;
        if (!z.vorgabe.isEmpty())
            oben << z.vorgabe;
        if (z.seite > 1)
            oben << tx(dok.sprache, "Seite %1").arg(z.seite);
        if (!z.hinweis.isEmpty())
            oben << z.hinweis;
        const double kennB = textBreite(klein, z.kennzeile) + 2 * mm;
        text(klein, QRectF(breite - kennB, y0, kennB, kenn * mm), Qt::AlignRight, z.kennzeile);
        if (!z.ohne.isEmpty() && textBreite(oberhalb, (oben + QStringList{z.ohne}).join(QStringLiteral("  ·  "))) <= breite - kennB - 3 * mm) {
            oben << z.ohne;
            ++ohneNummern;
        }
        text(oberhalb, QRectF(0, y0, breite - kennB - 3 * mm, kenn * mm), Qt::AlignLeft, oben.join(QStringLiteral("  ·  ")));
    }

    // Kopf: zwei Zeilen rechts vom Platz des Logos, dort das Turnierkürzel
    void rjsKopf(const WrZettel &z, double yk, double kz)
    {
        const QFont bez = schrift(9), wert = schrift(9.5, true);
        const double xl = 16 * mm;
        wasserzeichenText(QRectF(0, yk, xl, 2 * kz));
        strich({xl, yk + kz}, {breite, yk + kz}, 0.5);
        auto feld = [&](double x, double bis, int zeile, const QString &name, const QString &inhalt) {
            const double b = textBreite(bez, name) + 1.5 * mm, platz = bis - x - b - 1 * mm;
            text(bez, QRectF(x, yk + zeile * kz, b, kz), Qt::AlignLeft, name);
            eingepasst(wert, 6, QRectF(x + b, yk + zeile * kz, platz, kz), inhalt);
        };
        const double x0 = 16.8 * mm, xName = 48.2 * mm, xDatum = 81 * mm, xBereich = 124.8 * mm, xArt = 157.4 * mm;
        feld(x0, xName, 0, dok.sprache == DruckSprache::Englisch ? QStringLiteral("Adjudicator") : QStringLiteral("Wertungsrichter"), z.kuerzel);
        feld(xName, xBereich, 0, tx(dok.sprache, "Name"), z.name);
        feld(xBereich, xArt, 0, tx(dok.sprache, "Bereich"), z.bereich);
        feld(xArt, breite, 0, tx(dok.sprache, "Turnierart"), z.turnierart);
        feld(x0, xDatum, 1, tx(dok.sprache, "Turnierort"), z.ort);
        feld(xDatum, xBereich, 1, tx(dok.sprache, "Datum"), z.datum);
        feld(xBereich, xArt, 1, tx(dok.sprache, "Liga"), z.liga);
        feld(xArt, breite, 1, tx(dok.sprache, "Runde"), z.runde);
    }

    // Titel der Rasterzeile `i`: Startnummer, Gebiete, Summe, Kreuz / Platz. `tb`: Breite der Titelspalte.
    void rjsZeilentitel(const WrZettel &z, int i, double yz, double zh, double tb)
    {
        const QFont titel = schrift(11.5);
        const int anzahl = static_cast<int>(z.gebiete.size());
        if (i > 0 && i <= anzahl) {
            const auto &[kurz, name] = z.gebiete[i - 1];
            text(titel, QRectF(1 * mm, yz, 7.5 * mm, zh), Qt::AlignLeft, kurz);
            painter->setFont(schrift(8.5));
            painter->setPen(Qt::black);
            painter->drawText(QRectF(8.8 * mm, yz, tb - 9 * mm, zh), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, name);
            return;
        }
        text(titel, QRectF(1 * mm, yz, tb - 2 * mm, zh), Qt::AlignLeft,
             i == 0            ? tx(dok.sprache, "Startnummer")
             : i == anzahl + 2 ? tx(dok.sprache, "Kreuz / Platz")
                               : tx(dok.sprache, "Summe"));
    }

    // Zettel für Formationen in der Form des DTV-Formulars „Formationen Standard/Latein
    // RJS“ (Stand 1.1.2026), ohne Logo. Was das Formular nicht kennt (Kreuzvorgabe,
    // Folgeseite, Kennzeile), steht klein über dem Rahmen.
    void zeichneRjsZettel(const WrZettel &z, double y0)
    {
        using namespace druckintern::zettelmass;
        ++zettel;
        const double dick = 0.7, mittel = 0.5;
        rjsKennzeile(z, y0);
        const double yk = y0 + kenn * mm, kz = rjsKopfzeile * mm;
        rjsKopf(z, yk, kz);

        // Raster: Startnummer, Gebiete, Summe, Kreuz / Platz
        const QFont nummer = schrift(12, true);
        const double yr = yk + 2 * kz, zh = rjsZeile * mm, tb = rjsTitelspalte * mm, fb = (breite - tb) / rjsFelder;
        const int zeilen = static_cast<int>(z.gebiete.size()) + 3;
        for (int i = 0; i < zeilen; ++i) {
            const double yz = yr + i * zh;
            strich({0, yz}, {breite, yz}, i == 0 ? dick : mittel);
            rjsZeilentitel(z, i, yz, zh, tb);
            const QStringList werte = i == 0 ? z.nummern : i == zeilen - 1 ? z.eintraege.value(0) : QStringList();
            zahlenZelle = true;
            for (int s = 0; s < rjsFelder && s < werte.size(); ++s)
                text(nummer, QRectF(tb + s * fb + 0.4 * mm, yz, fb - 0.8 * mm, zh), Qt::AlignHCenter, werte[s]);
            zahlenZelle = false;
        }
        const double yf = yr + zeilen * zh, fh = rjsFuss * mm;
        for (int s = 0; s < rjsFelder; ++s)
            strich({tb + s * fb, yr}, {tb + s * fb, yf}, mittel);
        strich({0, yf}, {breite, yf}, dick);

        // Fuß: Unterschrift und Standort
        const double yu = yf + fh - 2.8 * mm;
        text(schrift(9), QRectF(0, yu - 5 * mm, tb - 1.8 * mm, 5 * mm), Qt::AlignRight, tx(dok.sprache, "Unterschrift"));
        strich({tb, yu}, {tb + 10 * fb, yu}, mittel);
        text(schrift(12, true), QRectF(tb + 10 * fb, yf, 4 * fb - 4.5 * mm, fh), Qt::AlignRight, z.standort);
        rahmen(QRectF(0, yk, breite, yf + fh - yk), dick);
    }

    // Strichstärken der Zettel in mm
    static constexpr double zettelDick = 0.45, zettelMittel = 0.3, zettelDuenn = 0.15, zettelGruppe = 0.9;

    // Kennzeile rechts über dem Rahmen, Hinweis links
    void zettelKennzeile(const WrZettel &z, double y0)
    {
        using namespace druckintern::zettelmass;
        const QFont klein = schrift(7.5);
        const double kennB = textBreite(klein, z.kennzeile) + 2 * mm;
        text(klein, QRectF(breite - kennB, y0, kennB, kenn * mm), Qt::AlignRight, z.kennzeile);
        if (!z.hinweis.isEmpty()) {
            QFont kursiv = klein;
            kursiv.setItalic(true);
            text(kursiv, QRectF(0, y0, breite - kennB - 3 * mm, kenn * mm), Qt::AlignLeft, z.hinweis);
        } else if (const QFont fett = schrift(8.5, true); !z.ohne.isEmpty() && textBreite(fett, z.ohne) <= breite - kennB - 3 * mm) {
            text(fett, QRectF(0, y0, breite - kennB - 3 * mm, kenn * mm), Qt::AlignLeft, z.ohne); // sonst weglassen: gekürzt wäre es falsch
            ++ohneNummern;
        }
    }

    // Kopfkasten: Turnier am / in | Klasse | Runde / Seite, dahinter das Kürzel
    void zettelKopf(const WrZettel &z, double y0k, double kh)
    {
        const QFont feld = schrift(10);
        const double x1 = breite * 0.30, x2 = breite * 0.67;
        wasserzeichenText(QRectF(x1, y0k, x2 - x1, kh).adjusted(-6 * mm, 0.3 * mm, 6 * mm, -0.3 * mm));
        const double zh = (kh - 2 * mm) / 2;
        auto feldZeile = [&](double x, double b, double y, const QString &bez, const QString &wert, double bezB) {
            text(feld, QRectF(x + 2 * mm, y, bezB, zh), Qt::AlignLeft, bez);
            text(feld, QRectF(x + 2 * mm + bezB, y, 3 * mm, zh), Qt::AlignLeft, QStringLiteral(":"));
            eingepasst(feld, 7, QRectF(x + 4.5 * mm + bezB, y, b - bezB - 6 * mm, zh), wert);
        };
        const QString bAm = tx(dok.sprache, "Turnier am"), bIn = tx(dok.sprache, "in"),
                      bKl = tx(dok.sprache, "Klasse"), bRu = tx(dok.sprache, "Runde"), bSe = tx(dok.sprache, "Seite");
        const double b1 = std::max(textBreite(feld, bAm), textBreite(feld, bIn)) + 1.5 * mm;
        const double b3 = std::max(textBreite(feld, bRu), textBreite(feld, bSe)) + 1.5 * mm;
        feldZeile(0, x1, y0k + 1 * mm, bAm, z.datum, b1);
        feldZeile(0, x1, y0k + 1 * mm + zh, bIn, z.ort, b1);
        feldZeile(x1, x2 - x1, y0k + 1 * mm, bKl, z.klasse, textBreite(feld, bKl) + 1.5 * mm);
        feldZeile(x2, breite - x2, y0k + 1 * mm, bRu, z.runde, b3);
        zahlenZelle = true;
        feldZeile(x2, breite - x2, y0k + 1 * mm + zh, bSe, QString::number(z.seite), b3);
        zahlenZelle = false;
        rahmen(QRectF(0, y0k, breite, kh), zettelDick);
    }

    double zettelTanzspalte() const { return 52 * mm; }
    double zettelFeldbreite() const { return (breite - zettelTanzspalte()) / zettelFelder; }

    // Kopfzeile eines Blocks: bei mehreren Tänzen diagonal „Tanz / Nr.“, dann die Startnummern ab `von`.
    void zettelBlockkopf(const WrZettel &z, int von, double yr, double blockH)
    {
        using namespace druckintern::zettelmass;
        const QFont feld = schrift(10), nummer = schrift(10.5);
        const double tanzB = zettelTanzspalte(), fb = zettelFeldbreite(), rk = rasterKopf * mm;
        if (z.taenze.size() > 1 || z.summenzeile) {
            strich({0, yr}, {tanzB, yr + rk}, zettelMittel);
            text(feld, QRectF(tanzB / 2, yr, tanzB / 2 - 8 * mm, rk * 0.8), Qt::AlignRight, tx(dok.sprache, "Nr."));
            text(feld, QRectF(2 * mm, yr + rk * 0.2, tanzB / 2, rk * 0.8), Qt::AlignLeft, tx(dok.sprache, "Tanz"));
        } else {
            text(feld, QRectF(2 * mm, yr, tanzB - 4 * mm, rk), Qt::AlignLeft, tx(dok.sprache, "Nr."));
        }
        for (int i = 0; i < zettelFelder; ++i) {
            const double x = tanzB + i * fb;
            strich({x, yr}, {x, yr + blockH}, i == 0 ? zettelDick : zettelDuenn);
            if (von + i < z.nummern.size()) {
                zahlenZelle = true;
                text(nummer, QRectF(x + 0.3 * mm, yr, fb - 0.6 * mm, rk), Qt::AlignHCenter, z.nummern[von + i]);
                zahlenZelle = false;
            }
        }
        strich({0, yr + rk}, {breite, yr + rk}, zettelMittel);
    }

    // Je Tanz eine Zeile, in Kreuzrunden darunter die Summe; im ausgefüllten Zettel mit den Wertungen.
    void zettelBlockzeile(const WrZettel &z, int t, int von, double yt)
    {
        using namespace druckintern::zettelmass;
        const QFont feld = schrift(10), nummer = schrift(10.5);
        const double tanzB = zettelTanzspalte(), fb = zettelFeldbreite(), tz = tanzZeile * mm;
        const bool summe = t == static_cast<int>(z.taenze.size());
        text(feld, QRectF(2 * mm, yt, tanzB - 4 * mm, tz), Qt::AlignLeft,
             summe ? tx(dok.sprache, "Summe") : z.taenze[t]);
        if (t > 0)
            strich({0, yt}, {breite, yt}, summe ? zettelMittel : zettelDuenn);
        const QStringList werte = summe ? z.summen : z.eintraege.value(t);
        zahlenZelle = true;
        for (int i = 0; i < zettelFelder && von + i < werte.size(); ++i)
            text(nummer, QRectF(tanzB + i * fb + 0.3 * mm, yt, fb - 0.6 * mm, tz), Qt::AlignHCenter, werte[von + i]);
        zahlenZelle = false;
    }

    // Block `b` mit bis zu `zettelFelder` Startnummern; liefert seine Unterkante.
    double zettelBlock(const WrZettel &z, int b, double yr)
    {
        using namespace druckintern::zettelmass;
        const int von = b * zettelFelder;
        const int zeilen = static_cast<int>(z.taenze.size()) + (z.summenzeile ? 1 : 0);
        const double rk = rasterKopf * mm, tz = tanzZeile * mm, blockH = rk + zeilen * tz;
        zettelBlockkopf(z, von, yr, blockH);
        for (int t = 0; t < zeilen; ++t)
            zettelBlockzeile(z, t, von, yr + rk + t * tz);
        rahmen(QRectF(0, yr, breite, blockH), zettelDick);
        // Dicker als der Rahmen, damit auch ein Wechsel am Anfang eines Blocks auffällt
        for (const int i : z.gruppenwechsel)
            if (i / zettelFelder == b) {
                const double x = zettelTanzspalte() + i % zettelFelder * zettelFeldbreite();
                const double rand = (zettelGruppe - zettelDick) / 2 * mm; // Strichende bündig mit dem Rahmen
                strich({x, yr + rand}, {x, yr + blockH - rand}, zettelGruppe);
            }
        return yr + blockH;
    }

    // Fußkasten direkt am letzten Block: Unterschrift + „Kürzel) Name“ | Paare, Aufstellung, Vorgabe
    void zettelFuss(const WrZettel &z, double yr)
    {
        const QFont feld = schrift(10);
        const double fh = druckintern::zettelmass::fuss(fussZeilen(z)) * mm;
        const double xr = zettelTanzspalte() + 8 * zettelFeldbreite();
        rahmen(QRectF(0, yr, breite, fh), zettelDick);
        strich({xr, yr}, {xr, yr + fh}, zettelMittel);
        const double lh = 4.8 * mm;
        text(feld, QRectF(2 * mm, yr + 1 * mm, xr - 4 * mm, lh), Qt::AlignLeft, tx(dok.sprache, "Unterschrift:"));
        text(feld, QRectF(2 * mm, yr + fh - lh - 1 * mm, xr - 4 * mm, lh), Qt::AlignLeft,
             z.kuerzel + QStringLiteral(") ") + z.name);
        QStringList rechts{z.paareText.isEmpty() ? tx(dok.sprache, "%1 Paare").arg(z.paare) : z.paareText};
        if (!z.vorgabe.isEmpty())
            rechts << z.vorgabe;
        if (z.position > 0)
            rechts << tx(dok.sprache, "Aufstellung an Pos. %1").arg(z.position);
        const double ry = yr + (fh - rechts.size() * lh) / 2;
        zahlenZelle = true;
        for (int i = 0; i < rechts.size(); ++i)
            text(feld, QRectF(xr + 1 * mm, ry + i * lh, breite - xr - 2 * mm, lh), Qt::AlignHCenter, rechts[i]);
        zahlenZelle = false;
    }

    void zeichneZettel(const WrZettel &z, double y0)
    {
        if (!painter)
            return;
        if (!z.gebiete.isEmpty()) {
            zeichneRjsZettel(z, y0);
            return;
        }
        using namespace druckintern::zettelmass;
        ++zettel;
        zettelKennzeile(z, y0);
        const double y0k = y0 + kenn * mm, kh = kopfkasten * mm;
        zettelKopf(z, y0k, kh);
        double yr = y0k + kh;
        const int nb = bloecke(z);
        for (int b = 0; b < nb; ++b)
            yr = zettelBlock(z, b, b > 0 ? yr + blockAbstand * mm : yr);
        zettelFuss(z, yr);
    }

    // Zettel der Reihe nach auf die Blätter: höchstens `zettelJeBlatt` je
    // Blatt und nur, solange der nächste noch ganz darauf passt. Jeder
    // Wertungsrichter beginnt ein neues Blatt.
    int setzeZettel()
    {
        // fünf Endrundenzettel eines Wertungsrichters passen auf ein Blatt
        const double abstand = (dok.zettel.front().gebiete.isEmpty() ? 4 : druckintern::zettelmass::rjsAbstand) * mm;
        const int jeBlatt = std::clamp(dok.zettelJeBlatt, 1, druckintern::zettelmass::hoechstensJeBlatt);
        double yPos = 0;
        int aufBlatt = 0;
        const WrZettel *davor = nullptr;
        for (const WrZettel &z : dok.zettel) {
            const double h = zettelHoehe(z);
            const bool neuerWr = davor && (davor->kuerzel != z.kuerzel || davor->name != z.name);
            davor = &z;
            if (aufBlatt > 0 && (neuerWr || aufBlatt >= jeBlatt || yPos + h > unten())) {
                beendeSeite();
                if (painter)
                    geraet.newPage();
                ++seite;
                yPos = 0;
                aufBlatt = 0;
            }
            if (aufBlatt == 0)
                ++tabellenkoepfe;
            zeichneZettel(z, yPos);
            yPos += h + abstand;
            ++aufBlatt;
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

// Bild (Logo): seitentreu eingepasst, mittig im Feld.
void zeichneBild(QPainter &p, const FreiesFeld &f, const QRectF &r)
{
    const QImage bild = QImage::fromData(f.bild);
    if (bild.isNull())
        return;
    if (f.bildFuellt) {
        p.drawImage(r, bild);
        return;
    }
    const QSizeF g = QSizeF(bild.size()).scaled(r.size(), Qt::KeepAspectRatio);
    p.drawImage(QRectF(r.center().x() - g.width() / 2, r.center().y() - g.height() / 2, g.width(),
                       g.height()),
                bild);
}

// QR-Code: Module als gefüllte Quadrate, mittig im Feld.
void zeichneQrCode(QPainter &p, const FreiesFeld &f, const QRectF &r)
{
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
}

// Strichcode: zusammenhängende Striche als ein Rechteck (keine Haarlinien dazwischen).
void zeichneStrichcode(QPainter &p, const FreiesFeld &f, const QRectF &r)
{
    const double breite = r.width() / static_cast<double>(f.striche.size());
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    for (std::size_t i = 0; i < f.striche.size();) {
        if (!f.striche[i]) {
            ++i;
            continue;
        }
        std::size_t ende = i;
        while (ende < f.striche.size() && f.striche[ende])
            ++ende;
        p.drawRect(QRectF(r.left() + static_cast<double>(i) * breite, r.top(),
                          static_cast<double>(ende - i) * breite, r.height()));
        i = ende;
    }
    p.setBrush(Qt::NoBrush);
}

// Text so groß, wie Breite und Höhe des Felds es erlauben.
void zeichneGrossenText(QPainter &p, const FreiesFeld &f, const QRectF &r, QFont schrift, const QColor &farbe, QPaintDevice &geraet)
{
    // Höhe in Punkt als Start, dann auf Breite und Höhe begrenzen.
    double punkt = std::max(4.0, f.h * 72.0 / 25.4);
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
}

void zeichneText(QPainter &p, const FreiesFeld &f, const QRectF &r, double mm, const QColor &farbe, QPaintDevice &geraet)
{
    if (f.text.isEmpty())
        return;
    if (f.ziffern.hoehe > 0) {
        zeichneZiffern(p, f, r, mm, farbe);
        return;
    }
    QFont schrift = druckintern::druckschrift(f.schrift);
    schrift.setBold(f.fett);
    schrift.setItalic(f.kursiv);
    if (f.punkt <= 0) {
        zeichneGrossenText(p, f, r, schrift, farbe, geraet);
        return;
    }
    schrift.setPointSizeF(f.punkt);
    p.setFont(schrift);
    p.setPen(farbe);
    if (f.text.contains(QLatin1Char('\n'))) { // mehrzeilig (Layout): umbrechen, nicht kürzen
        p.drawText(r, f.ausrichtung | Qt::TextWordWrap, f.text);
        return;
    }
    const QFontMetricsF m(schrift, &geraet);
    p.drawText(r, f.ausrichtung, m.elidedText(f.text, Qt::ElideRight, r.width()));
}

// Ein frei gesetztes Feld; `mm` = Gerätepunkte je Millimeter. Felder mit
// Schriftgröße 0 werden so groß gesetzt, wie Breite und Höhe es erlauben.
void zeichneFeld(QPainter &p, const FreiesFeld &f, double mm, QPaintDevice &geraet)
{
    const QRectF r(f.x * mm, f.y * mm, f.b * mm, f.h * mm);
    const QColor farbe = f.farbe.isEmpty() ? QColor(Qt::black) : QColor(f.farbe);
    const auto stift = [&](double vorgabe) { return QPen(farbe, (f.strichMm > 0 ? f.strichMm : vorgabe) * mm); };
    if (!f.bild.isEmpty()) {
        zeichneBild(p, f, r);
        return;
    }
    if (f.strecke) {
        p.setPen(stift(0.25));
        p.drawLine(r.topLeft(), r.bottomRight());
        return;
    }
    if (f.rahmen) {
        p.setPen(stift(0.4));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
    }
    if (!f.module.empty()) {
        zeichneQrCode(p, f, r);
    } else if (!f.striche.empty()) {
        zeichneStrichcode(p, f, r);
    } else if (f.linie) {
        p.setPen(stift(0.25));
        p.drawLine(QPointF(r.left(), r.bottom()), QPointF(r.right(), r.bottom()));
    } else {
        zeichneText(p, f, r, mm, farbe, geraet);
    }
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
        st.ohneNummern += setzer.ohneNummern;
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
