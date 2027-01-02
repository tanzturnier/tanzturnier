// Vorgaben für eigene Layouts: neue Elemente und die Einblendungen aus einzelnen Elementen nachgebaut (videovorlage.h). Ohne Oberfläche.
#include "videovorlage.h"

#include <QCoreApplication>

#include <algorithm>

namespace tz {

namespace {
QString tr(const char *text) { return QCoreApplication::translate("tz", text); }
} // namespace

bool istRandstueck(Videobild b)
{
    return b == kRandTafel || b == kRandUhr;
}

Videoform videoformVon(Videobild b)
{
    if (b == kRandTafel)
        return Videoform::Bauchbinde;
    if (b == kRandUhr)
        return Videoform::Uhr;
    if (b == kStartnummern)
        return Videoform::Nummern;
    switch (b) {
    case Videobild::Nichts: return Videoform::Leer;
    case Videobild::Tanz:
    case Videobild::Paar:
    case Videobild::Offizieller:
    case Videobild::Siegerehrung:
    case Videobild::Infotext:
    case Videobild::AlsNaechstes: return Videoform::Bauchbinde;
    case Videobild::Pause:
    case Videobild::Eroeffnung: return Videoform::Tafel;
    case Videobild::Uhr: return Videoform::Uhr;
    case Videobild::Podest: return Videoform::Podest;
    case Videobild::KissAndCry: return Videoform::Punkte;
    default: return Videoform::Liste;
    }
}

QString elementartName(Elementart a)
{
    switch (a) {
    case Elementart::Baustein: return tr("Baustein (mitgelieferte Einblendung)");
    case Elementart::Flaeche: return tr("Fläche");
    case Elementart::Text: return tr("Text");
    case Elementart::Bild: return tr("Bild");
    case Elementart::Flagge: return tr("Flagge");
    case Elementart::Logo: return tr("Logo");
    }
    return {};
}

Vorlagenelement neuesElement(Elementart a)
{
    Vorlagenelement e;
    e.art = a;
    switch (a) {
    case Elementart::Baustein:
        e.feld = QRectF(0, 0, 1920, 1080);
        e.bewegung = Bewegungsart::Keine;
        break;
    case Elementart::Flaeche:
        e.feld = QRectF(96, 860, 900, 156);
        break;
    case Elementart::Text:
        e.feld = QRectF(132, 880, 820, 76);
        e.text = QStringLiteral("{titel}");
        e.bewegung = Bewegungsart::Schieben;
        e.richtung = Richtung::Unten;
        e.verzoegerung = 200;
        e.dauer = 250;
        break;
    case Elementart::Bild:
        e.feld = QRectF(1500, 80, 320, 180);
        break;
    case Elementart::Flagge:
        e.feld = QRectF(132, 884, 132, 100);
        e.bewegung = Bewegungsart::Keine;
        break;
    case Elementart::Logo:
        e.feld = QRectF(1560, 870, 240, 130);
        e.bewegung = Bewegungsart::Keine;
        break;
    }
    return e;
}

Vorlagenlayout bausteinlayout()
{
    Vorlagenlayout l;
    l.elemente << neuesElement(Elementart::Baustein);
    return l;
}

namespace {

Vorlagenelement flaeche(const QString &name, const QRectF &r, const QString &stil, double ab = 0, Richtung von = Richtung::Links)
{
    Vorlagenelement e = neuesElement(Elementart::Flaeche);
    e.name = name;
    e.feld = r;
    e.farbe.stil = stil;
    e.verzoegerung = ab;
    e.richtung = von;
    return e;
}

Vorlagenelement balken(const QString &name, const QRectF &r, double ab = 0, Richtung von = Richtung::Links)
{
    Vorlagenelement e = flaeche(name, r, QStringLiteral("balkenVon"), ab, von);
    e.verlauf = true;
    return e;
}

Vorlagenelement text(const QString &name, const QRectF &r, const QString &t, double groesse, double kleinste, bool fett,
                     int ausrichtung = 0, const QString &stil = QStringLiteral("text"), double ab = 180)
{
    Vorlagenelement e = neuesElement(Elementart::Text);
    e.name = name;
    e.feld = r;
    e.text = t;
    e.groesse = groesse;
    e.kleinste = kleinste;
    e.fett = fett;
    e.ausrichtung = ausrichtung;
    e.textfarbe.stil = stil;
    e.verzoegerung = ab;
    return e;
}

Vorlagenelement wennGefuellt(Vorlagenelement e, const QString &feld)
{
    e.bedingung = Zeigebedingung::WennGefuellt;
    e.bedingungFeld = feld;
    return e;
}

Vorlagenelement wennLeer(Vorlagenelement e, const QString &feld)
{
    e.bedingung = Zeigebedingung::WennLeer;
    e.bedingungFeld = feld;
    return e;
}

// Dasselbe Teil in zwei Fassungen, von denen die Bedingung eine wählt: Der Editor ändert beide zusammen.
Vorlagenelement fassung(Vorlagenelement e, const char *kennung)
{
    e.fassung = QLatin1String(kennung);
    return e;
}

Vorlagenelement jeZeile(Vorlagenelement e)
{
    e.jeZeile = true;
    return e;
}

void kopf(Vorlagenlayout &l)
{
    l.elemente << balken(tr("Kopf"), QRectF(96, 64, 1728, 128)) << flaeche(tr("Kopf, Linie"), QRectF(96, 192, 1728, 8), QStringLiteral("akzent"))
               << text(tr("Überschrift"), QRectF(132, 74, 1656, 66), QStringLiteral("{titel}"), 56, 36, true)
               << text(tr("Unterzeile"), QRectF(132, 138, 1656, 44), QStringLiteral("{untertitel}"), 34, 26, false);
}

// Name einer Listenzeile, an der Stelle `x` und nur unter der Bedingung `nur`.
Vorlagenelement listenname(const QString &n, double x, double b, const QString &nur, bool zweizeilig = false)
{
    Vorlagenelement e = text(n, QRectF(x, 200, b, 82), QStringLiteral("{mitte}"), 44, 30, true, 0, QStringLiteral("text"), 300);
    e.zweizeilig = zweizeilig; // lange Paare neben Zahlen untereinander statt klein
    return jeZeile(wennGefuellt(e, nur));
}

// Zahlen und ihre Köpfe: Spalten bis 130 breit, rechts im Feld, sodass wenige Spalten dem Namen Platz lassen.
Vorlagenelement spalten(Vorlagenelement e)
{
    e.spaltenbreite = 130;
    e.ausrichtung = 2;
    return e;
}

// Maße der Bauchbinde.
struct Bauchbindenmass {
    bool ohneFeld;  // Tanz, Offizielle und Infotext haben nie ein Feld für Nummer, Platz oder Uhrzeit, ihr Text beginnt am Rand
    bool mitLinie;  // neben einem Platz steht keine
    double feldB;   // wie die mitgelieferte mit „11“ und „15:10“
    double links, mindestens; // Anfang und kleinste Breite des Balkens
};

Bauchbindenmass bauchbindenmass(Videobild b)
{
    Bauchbindenmass m;
    m.ohneFeld = b == Videobild::Tanz || b == Videobild::Offizieller || b == Videobild::Infotext;
    m.feldB = m.ohneFeld ? 0 : b == Videobild::AlsNaechstes ? 296 : b == Videobild::Paar ? 165 : 156;
    m.mitLinie = b == Videobild::Paar || b == Videobild::AlsNaechstes;
    m.links = 96 + m.feldB;
    m.mindestens = 860 - m.feldB;
    return m;
}

// Balken und Linie sind so breit wie der längere Text, wie in der mitgelieferten Einblendung; das Logo folgt ihnen.
Vorlagenelement mitBalken(Vorlagenelement e, double mindestens = 0)
{
    e.folgt = QStringLiteral("balken");
    e.mindestbreite = mindestens;
    return e;
}

void bauchbindenfelder(Vorlagenlayout &l, const Bauchbindenmass &m)
{
    Vorlagenelement oben = wennGefuellt(flaeche(tr("Oberzeile, Feld"), QRectF(96, 812, 760, 48), QStringLiteral("dunkel"), 200), QStringLiteral("oberzeile"));
    oben.mindestbreite = 200;
    l.elemente << oben
               << wennGefuellt(text(tr("Oberzeile"), QRectF(124, 812, 704, 48), QStringLiteral("{oberzeile}"), 28, 20, true, 0,
                                    QStringLiteral("akzent"), 300),
                               QStringLiteral("oberzeile"));
    if (!m.ohneFeld)
        l.elemente << wennGefuellt(flaeche(tr("Feld links"), QRectF(96, 860, m.feldB, 156), QStringLiteral("platz")), QStringLiteral("kennung"))
               << wennGefuellt(text(tr("Nummer oder Platz"), QRectF(102, 860, m.feldB - (m.mitLinie ? 20 : 12), 156), QStringLiteral("{kennung}"), 84, 40, true, 1,
                                    QStringLiteral("platztext"), 80),
                               QStringLiteral("kennung"))
               // Ohne Nummer oder Platz beginnt der Balken am Rand.
               << wennLeer(flaeche(tr("Balken, Anfang"), QRectF(96, 860, m.feldB, 156), QStringLiteral("balkenVon")), QStringLiteral("kennung"))
               << wennLeer(flaeche(tr("Linie, Anfang"), QRectF(96, 1008, m.feldB, 8), QStringLiteral("akzent")), QStringLiteral("kennung"));
    if (m.mitLinie)
        l.elemente << wennGefuellt(flaeche(tr("Linie, Feld links"), QRectF(m.links - 8, 860, 8, 156), QStringLiteral("akzent")), QStringLiteral("kennung"));
    l.elemente << mitBalken(balken(tr("Balken"), QRectF(m.links, 860, 1376 - m.links, 156), 100), m.mindestens)
               << mitBalken(flaeche(tr("Linie"), QRectF(m.links, 1008, 1376 - m.links, 8), QStringLiteral("akzent"), 100), m.mindestens);
}

void bauchbindenlogo(Vorlagenlayout &l)
{
    // Das Logo des Stils rechts neben dem Balken, auf seiner Platte.
    Vorlagenelement logo = neuesElement(Elementart::Logo);
    logo.feld = QRectF(1396, 874, 408, 128);
    logo.bewegung = Bewegungsart::Wischen;
    logo.verzoegerung = 280;
    logo.dauer = 250;
    l.elemente << mitBalken(wennGefuellt(flaeche(tr("Logo, Platte"), QRectF(1376, 860, 448, 156), QStringLiteral("logoplatte"), 200), QStringLiteral("logo")))
               << mitBalken(wennGefuellt(logo, QStringLiteral("logo")));
}

void bauchbindentexte(Vorlagenlayout &l, const Bauchbindenmass &m)
{
    // Ohne Flagge rückt die Schrift an ihren Platz; je eine Fassung, die Bedingung wählt.
    const QString flagge = QStringLiteral("flagge");
    l.elemente << mitBalken(fassung(wennGefuellt(text(tr("Name (mit Flagge)"), QRectF(m.links + 196, 876, 1136 - m.links, 72), QStringLiteral("{titel}"), 62, 40, true, 0, QStringLiteral("text"), 280), flagge), "name"))
               << mitBalken(fassung(wennGefuellt(text(tr("Verein, Zusatz (mit Flagge)"), QRectF(m.links + 196, 948, 1136 - m.links, 52), QStringLiteral("{untertitel}"), 38, 28, false, 0, QStringLiteral("text"), 330), flagge), "zusatz"))
               << mitBalken(fassung(wennLeer(text(tr("Name (ohne Flagge)"), QRectF(m.links + 36, 876, 1296 - m.links, 72), QStringLiteral("{titel}"), 62, 40, true, 0, QStringLiteral("text"), 280), flagge), "name"))
               << mitBalken(fassung(wennLeer(text(tr("Verein, Zusatz (ohne Flagge)"), QRectF(m.links + 36, 948, 1296 - m.links, 52), QStringLiteral("{untertitel}"), 38, 28, false, 0, QStringLiteral("text"), 330), flagge), "zusatz"));
}

void bauchbinde(Vorlagenlayout &l, Videobild b)
{
    const Bauchbindenmass m = bauchbindenmass(b);
    bauchbindenfelder(l, m);
    Vorlagenelement fl = neuesElement(Elementart::Flagge);
    fl.feld = QRectF(m.links + 36, 876, 132, 116);
    fl.bewegung = Bewegungsart::Schieben;
    fl.richtung = Richtung::Unten;
    fl.verzoegerung = 280;
    fl.dauer = 250;
    bauchbindenlogo(l);
    l.elemente << fl;
    bauchbindentexte(l, m);
}

void tafel(Vorlagenlayout &l)
{
    Vorlagenelement grund = balken(tr("Tafel"), QRectF(360, 330, 1200, 420), 0, Richtung::Mitte);
    grund.dauer = 400;
    l.elemente << grund << flaeche(tr("Linie"), QRectF(360, 330, 1200, 12), QStringLiteral("akzent"), 100)
               << text(tr("Titel"), QRectF(408, 372, 1104, 180), QStringLiteral("{titel}"), 140, 60, true, 1)
               << text(tr("Hervorgehoben"), QRectF(408, 552, 1104, 100), QStringLiteral("{hervorgehoben}"), 76, 44, true, 1, QStringLiteral("akzent"), 260)
               << text(tr("Unterzeile"), QRectF(408, 652, 1104, 70), QStringLiteral("{untertitel}"), 48, 30, false, 1, QStringLiteral("text"), 320);
}

void uhr(Vorlagenlayout &l)
{
    l.elemente << balken(tr("Feld"), QRectF(1524, 64, 300, 120), 0, Richtung::Oben)
               << flaeche(tr("Linie"), QRectF(1524, 178, 300, 6), QStringLiteral("akzent"), 100)
               << text(tr("Uhrzeit"), QRectF(1524, 64, 300, 114), QStringLiteral("{titel}"), 76, 40, true, 1, QStringLiteral("text"), 100);
}

void listenkopf(Vorlagenlayout &l)
{
    kopf(l);
    l.zeileDy = 90;
    // Mit Zahlenspalten stehen ihre Köpfe rechts im Kopf, genau über den Zahlen der Zeilen.
    // Die Überschrift macht ihnen Platz, die Unterzeile behält die ganze Breite für Leseregel und Seitenzahl.
    l.elemente[l.elemente.size() - 2] = fassung(wennLeer(l.elemente.at(l.elemente.size() - 2), QStringLiteral("spalte1")), "titel");
    l.elemente << fassung(wennGefuellt(text(tr("Überschrift neben den Spaltenköpfen"), QRectF(132, 74, 868, 66), QStringLiteral("{titel}"), 56, 32, true),
                                       QStringLiteral("spalte1")), "titel")
               << wennGefuellt(spalten(text(tr("Spaltenköpfe"), QRectF(1020, 72, 780, 66), QStringLiteral("{spalten}"), 28, 20, true, 1, QStringLiteral("blass"))),
                               QStringLiteral("spalte1"));
}

void listenfelder(Vorlagenlayout &l)
{
    l.elemente << jeZeile(flaeche(tr("Zeile"), QRectF(96, 200, 1728, 82), QStringLiteral("dunkel"), 200))
               << jeZeile(wennGefuellt(flaeche(tr("Zeile, jede zweite"), QRectF(96, 200, 1728, 82), QStringLiteral("zeileHell"), 200), QStringLiteral("gerade")))
               << jeZeile(wennGefuellt(flaeche(tr("Zeile, hervorgehoben"), QRectF(96, 200, 1728, 82), QStringLiteral("hervor"), 200), QStringLiteral("hervor")))
               << jeZeile(flaeche(tr("Zeile, Feld"), QRectF(96, 200, 190, 82), QStringLiteral("platz"), 200))
               << jeZeile(wennGefuellt(flaeche(tr("Zeile, Marke"), QRectF(286, 200, 10, 82), QStringLiteral("akzent"), 200), QStringLiteral("hervor")))
               << jeZeile(text(tr("Platz oder Nummer"), QRectF(106, 200, 170, 82), QStringLiteral("{links}"), 46, 30, true, 1,
                               QStringLiteral("platztext"), 260));
    Vorlagenelement fl = neuesElement(Elementart::Flagge);
    fl.feld = QRectF(310, 213, 88, 56);
    fl.jeZeile = true;
    fl.bewegung = Bewegungsart::Wischen;
    fl.verzoegerung = 320;
    fl.dauer = 200;
    l.elemente << fl;
}

void listennamen(Vorlagenlayout &l)
{
    // Der Name beginnt neben den Flaggen; hat keine Zeile eine, rückt er an ihren Platz.
    l.elemente << listenname(tr("Name"), 424, 760, QStringLiteral("flaggen,!wert1"))
               << listenname(tr("Name ohne Flaggen"), 316, 868, QStringLiteral("!flaggen,!wert1"))
               // Neben Zahlen reicht das Feld bis an den Rand; das Programm lässt es vor der ersten Spalte enden.
               << listenname(tr("Name neben den Zahlen"), 424, 1376, QStringLiteral("flaggen,wert1"), true)
               << listenname(tr("Name neben den Zahlen, ohne Flaggen"), 316, 1484, QStringLiteral("!flaggen,wert1"), true);
}

void listenwerte(Vorlagenlayout &l)
{
    // Rechts je nach Inhalt: Verein allein, Verein über dem Land, oder die Zahlen.
    l.elemente << jeZeile(wennLeer(text(tr("Verein"), QRectF(1204, 200, 596, 82), QStringLiteral("{rechts}"), 34, 24, false, 2, QStringLiteral("blass"), 340),
                                   QStringLiteral("wert1,rechtsUnten")))
               << jeZeile(wennGefuellt(text(tr("Verein über dem Land"), QRectF(1204, 205, 596, 38), QStringLiteral("{rechts}"), 32, 24, false, 2,
                                                        QStringLiteral("blass"), 340),
                                       QStringLiteral("rechtsUnten,!wert1")))
               << jeZeile(wennGefuellt(text(tr("Land"), QRectF(1204, 243, 596, 34), QStringLiteral("{rechtsUnten}"), 28, 22, false, 2,
                                                        QStringLiteral("blass"), 340),
                                       QStringLiteral("rechtsUnten,!wert1")))
               // Zahlen in Spalten: so viele, wie die Tabelle Köpfe hat.
               << jeZeile(wennGefuellt(spalten(text(tr("Zahlen"), QRectF(1020, 200, 780, 82), QStringLiteral("{werte}"), 40, 20, true, 1, QStringLiteral("text"), 340)),
                                       QStringLiteral("wert1")));
}

void listenlegende(Vorlagenlayout &l)
{
    // Erklärung der Spalten unter der letzten Zeile.
    // Tritt im Takt der Zeilen auf, als wäre sie die nächste.
    Vorlagenelement feld = wennGefuellt(flaeche(tr("Legende, Feld"), QRectF(96, 192, 1728, 48), QStringLiteral("balkenVon"), 200), QStringLiteral("legende"));
    Vorlagenelement schrift = wennGefuellt(text(tr("Legende"), QRectF(124, 192, 1672, 48), QStringLiteral("{legende}"), 28, 22, false, 0, QStringLiteral("blass"), 300),
                                           QStringLiteral("legende"));
    feld.nachZeilen = schrift.nachZeilen = true;
    l.elemente << feld << schrift;
}

void liste(Vorlagenlayout &l)
{
    listenkopf(l);
    listenfelder(l);
    listennamen(l);
    listenwerte(l);
    listenlegende(l);
}

void nummern(Vorlagenlayout &l)
{
    kopf(l);
    l.zeileDx = 268;
    l.zeileDy = 0;
    l.umbruchNach = 6;
    l.umbruchDy = 188;
    l.zeilentakt = 50;
    l.elemente << jeZeile(balken(tr("Kachel"), QRectF(168, 280, 240, 160), 200, Richtung::Oben))
               << jeZeile(flaeche(tr("Kachel, Linie"), QRectF(168, 280, 240, 8), QStringLiteral("akzent"), 200, Richtung::Oben))
               << jeZeile(text(tr("Nummer"), QRectF(178, 288, 220, 152), QStringLiteral("{links}"), 96, 40, true, 1, QStringLiteral("text"), 260))
               << wennGefuellt(flaeche(tr("Nächste Gruppe, Feld"), QRectF(96, 880, 1728, 136), QStringLiteral("dunkel"), 500), QStringLiteral("danach"))
               << wennGefuellt(text(tr("Nächste Gruppe"), QRectF(132, 890, 1656, 48), QStringLiteral("{danachTitel}"), 36, 26, false, 1, QStringLiteral("blass"), 600), QStringLiteral("danach"))
               << wennGefuellt(text(tr("Nummern der nächsten Gruppe"), QRectF(132, 944, 1656, 60), QStringLiteral("{danach}"), 46, 24, true, 1, QStringLiteral("text"), 600), QStringLiteral("danach"));
}

void podest(Vorlagenlayout &l)
{
    kopf(l);
    l.zeileDx = 580;
    l.zeileDy = 0;
    l.zeilentakt = 400;
    Vorlagenelement karte = jeZeile(balken(tr("Karte"), QRectF(96, 340, 560, 676), 250, Richtung::Unten));
    karte.dauer = 500;
    Vorlagenelement fl = neuesElement(Elementart::Flagge);
    fl.feld = QRectF(256, 546, 240, 150);
    fl.jeZeile = true;
    fl.bewegung = Bewegungsart::Wischen;
    fl.verzoegerung = 600;
    l.elemente << karte << jeZeile(flaeche(tr("Karte, Platzfarbe"), QRectF(96, 340, 560, 190), QStringLiteral("platz"), 250, Richtung::Unten))
               << jeZeile(text(tr("Platz"), QRectF(110, 350, 532, 170), QStringLiteral("{links}"), 140, 60, true, 1, QStringLiteral("platztext"), 500))
               << fl;
    Vorlagenelement n = jeZeile(text(tr("Name"), QRectF(120, 720, 512, 140), QStringLiteral("{mitte}"), 46, 28, true, 1, QStringLiteral("text"), 600));
    n.zweizeilig = true;
    l.elemente << n << jeZeile(text(tr("Verein"), QRectF(120, 880, 512, 50), QStringLiteral("{rechts}"), 30, 22, false, 1, QStringLiteral("text"), 650));
}

void punkte(Vorlagenlayout &l)
{
    l.zeileDx = 216;
    l.zeileDy = 0;
    l.zeilentakt = 50;
    l.elemente << wennGefuellt(flaeche(tr("Oberzeile, Feld"), QRectF(96, 660, 900, 48), QStringLiteral("dunkel")), QStringLiteral("oberzeile"))
               << text(tr("Oberzeile"), QRectF(124, 660, 844, 48), QStringLiteral("{oberzeile}"), 28, 20, true, 0, QStringLiteral("akzent"), 100)
               << balken(tr("Namensbalken"), QRectF(96, 708, 1728, 116)) << flaeche(tr("Nummer, Feld"), QRectF(96, 708, 140, 116), QStringLiteral("dunkel"))
               << text(tr("Nummer"), QRectF(100, 708, 132, 116), QStringLiteral("{kennung}"), 62, 30, true, 1, QStringLiteral("text"), 100)
               << text(tr("Name"), QRectF(264, 708, 1000, 116), QStringLiteral("{titel}"), 56, 36, true, 0, QStringLiteral("text"), 150)
               << text(tr("Verein"), QRectF(1284, 708, 512, 116), QStringLiteral("{untertitel}"), 32, 24, false, 2, QStringLiteral("text"), 200)
               << jeZeile(flaeche(tr("Punktefeld"), QRectF(96, 824, 212, 192), QStringLiteral("dunkel"), 250, Richtung::Oben))
               << jeZeile(flaeche(tr("Punktefeld, Linie"), QRectF(96, 824, 212, 4), QStringLiteral("akzent"), 250, Richtung::Oben))
               << jeZeile(text(tr("Kategorie"), QRectF(102, 832, 200, 72), QStringLiteral("{mitte}"), 26, 18, false, 1, QStringLiteral("text"), 300))
               << jeZeile(text(tr("Wert"), QRectF(102, 908, 200, 100), QStringLiteral("{rechts}"), 64, 34, true, 1, QStringLiteral("akzent"), 350));
}

void randtafel(Vorlagenlayout &l)
{
    // So breit wie der längere Text, zwischen 260 und 700 wie die mitgelieferte Tafel.
    l.elemente << balken(tr("Tafel"), QRectF(96, 64, 700, 100)) << flaeche(tr("Tafel, Kante"), QRectF(96, 64, 8, 100), QStringLiteral("akzent"))
               << text(tr("Tanz"), QRectF(124, 72, 652, 48), QStringLiteral("{titel}"), 38, 26, true)
               << text(tr("Runde"), QRectF(124, 120, 652, 34), QStringLiteral("{untertitel}"), 26, 20, false, 0, QStringLiteral("blass"));
    l.elemente.first().mindestbreite = 260;
    for (Vorlagenelement &e : l.elemente)
        e.dauer = 300;
}

void randuhr(Vorlagenlayout &l)
{
    l.elemente << balken(tr("Feld"), QRectF(1614, 64, 210, 80), 0, Richtung::Oben)
               << flaeche(tr("Linie"), QRectF(1614, 138, 210, 6), QStringLiteral("akzent"), 0, Richtung::Oben)
               << text(tr("Uhrzeit"), QRectF(1614, 64, 210, 74), QStringLiteral("{uhrzeit}"), 50, 30, true, 1);
    for (Vorlagenelement &e : l.elemente)
        e.dauer = 300;
}

Vorlagenlayout rohlayout(Videobild b)
{
    Vorlagenlayout l;
    if (b == kRandTafel) {
        randtafel(l);
        return l;
    }
    if (b == kRandUhr) {
        randuhr(l);
        return l;
    }
    switch (videoformVon(b)) {
    case Videoform::Leer: break;
    case Videoform::Bauchbinde: bauchbinde(l, b); break;
    case Videoform::Tafel: tafel(l); break;
    case Videoform::Uhr: uhr(l); break;
    case Videoform::Liste: liste(l); break;
    case Videoform::Nummern: nummern(l); break;
    case Videoform::Podest: podest(l); break;
    case Videoform::Punkte: punkte(l); break;
    }
    return l;
}

} // namespace

Vorlagenlayout elementlayout(Videobild b)
{
    Vorlagenlayout l = rohlayout(b);
    // Schrift, Flaggen und Bilder kommen erst, wenn ihre Fläche steht: Über einer halb
    // aufgedeckten Fläche stünde geglättete Schrift frei, und das trennt keine Key-Farbe.
    // Getrennt für die festen Elemente, die je Zeile und die unter der letzten Zeile.
    double ende[3] = {0, 0, 0};
    const auto klasse = [](const Vorlagenelement &e) { return e.jeZeile ? 1 : e.nachZeilen ? 2 : 0; };
    for (const Vorlagenelement &e : l.elemente)
        if (e.art == Elementart::Flaeche && e.bewegung != Bewegungsart::Keine)
            ende[klasse(e)] = std::max(ende[klasse(e)], e.verzoegerung + e.dauer);
    for (Vorlagenelement &e : l.elemente)
        if (e.art != Elementart::Flaeche && e.art != Elementart::Baustein)
            e.verzoegerung = std::max(e.verzoegerung, ende[klasse(e)]);
    if (videoformVon(b) == Videoform::Podest)
        l.zeilenVonHinten = true; // Bronze zuerst, der Sieger zuletzt
    return l;
}

} // namespace tz
