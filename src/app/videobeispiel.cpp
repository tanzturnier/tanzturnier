// Beispielszenen für den Editor der Videovorlagen (videovorlage.h): aus der Demo, sonst von Hand gefüllt.
#include "videovorlage.h"

#include "demodaten.h"
#include "kern/namensform.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>
#include <QDate>
#include <QTime>

namespace tz {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("tz", text); }

Videozeile zeile(const QString &links, const QString &mitte, const QString &rechts, int rang, const QString &flagge = QString())
{
    Videozeile z;
    z.links = links;
    z.mitte = mitte;
    z.rechts = rechts;
    z.rang = rang;
    z.flagge = flagge;
    z.nummer = links;
    z.nation = flagge.startsWith(QLatin1String("land/")) ? flagge.mid(5) : QString();
    return z;
}

// Kennungen, zu denen es ein Flaggenbild gibt, wie sie auch die Sendung liefert.
QString beispielland(int i)
{
    static const QStringList laender = {QStringLiteral("land/GER"), QStringLiteral("land/AUT"), QStringLiteral("land/SUI"),
                                        QStringLiteral("land/ITA"), QStringLiteral("land/FRA"), QStringLiteral("land/NED")};
    return laender.at(i);
}

QString beispielname(int i)
{
    static const QStringList namen = {QStringLiteral("Anna Muster / Ben Beispiel"), QStringLiteral("Clara Probe / David Test"),
                                      QStringLiteral("Eva Entwurf / Felix Vorlage"), QStringLiteral("Greta Raster / Henri Feld"),
                                      QStringLiteral("Ida Zeile / Jonas Spalte"), QStringLiteral("Kira Balken / Lars Linie")};
    return namen.at(i);
}

QString beispielverein(int i)
{
    static const QStringList vereine = {QStringLiteral("TSC Musterstadt"), QStringLiteral("Tanzclub Beispielhausen"), QStringLiteral("TSG Probeheim"),
                                        QStringLiteral("TC Entwurf"), QStringLiteral("TSA Rasterfeld"), QStringLiteral("TSV Vorlage")};
    return vereine.at(i);
}

void wertungstafel(Videoszene &s)
{
    const bool tanzpunkte = s.bild == Videobild::Tanzpunkte;
    s.titel = tanzpunkte ? tr("Punkte Tango") : s.bild == Videobild::Wertung ? tr("Wertung") : tr("Zwischenstand nach 3 von 5 Tänzen");
    s.untertitel = tr("Hauptgruppe S Standard · Endrunde");
    s.spalten = {QStringLiteral("LW"), QStringLiteral("TG"), QStringLiteral("WW"), QStringLiteral("Σ")};
    s.summenspalte = true;
    for (int i = 0; i < 6; ++i) {
        Videozeile z = zeile(QString::number(i + 1), beispielname(i), QString(), i + 1, beispielland(i));
        z.werte = {QString::number(i + 1), QString::number((i + 1) % 6 + 1), QString::number(i + 1), QString::number(3 * i + 4)};
        if (tanzpunkte)
            z.werte = {QStringLiteral("%1,250").arg(38 - i)};
        s.zeilen << z;
    }
    if (tanzpunkte) { // je Paar nur die Punkte in diesem Tanz
        s.spalten = {tr("Punkte")};
        s.summenspalte = false;
    }
}

void zeitplantafel(Videoszene &s)
{
    s.titel = tr("Zeitplan");
    s.untertitel = tr("Fläche A");
    s.zeilen << zeile(tr("Jetzt"), tr("Hauptgruppe S Standard · Endrunde"), QString(), 0) << zeile(QStringLiteral("15:10"), tr("Siegerehrung"), QString(), 0)
             << zeile(QStringLiteral("15:20"), tr("Pause"), QString(), 0) << zeile(QStringLiteral("15:40"), tr("Hauptgruppe S Latein · Vorrunde"), QString(), 0);
}

void paarzeile(Videoszene &s, const QString &oberzeile)
{
    s.kennung = QStringLiteral("42");
    s.titel = beispielname(0);
    s.untertitel = beispielverein(0);
    s.flagge = beispielland(0);
    s.oberzeile = oberzeile;
}

void punktetafel(Videoszene &s)
{
    paarzeile(s, tr("Hauptgruppe S Standard · Endrunde · Tango"));
    s.zeilen << zeile(QStringLiteral("TQ"), tr("Technical Quality"), QStringLiteral("9,25"), 0) << zeile(QStringLiteral("MM"), tr("Movement to Music"), QStringLiteral("9,00"), 0)
             << zeile(QStringLiteral("PS"), tr("Partnering Skill"), QStringLiteral("9,25"), 0) << zeile(QStringLiteral("CP"), tr("Choreography"), QStringLiteral("9,50"), 0)
             << zeile(QString(), tr("Gesamt"), QStringLiteral("37,00"), 0) << zeile(QString(), tr("Platz"), QStringLiteral("1."), 0);
}

void paarliste(Videoszene &s, int anzahl, bool mitPlatz)
{
    for (int i = 0; i < anzahl; ++i)
        s.zeilen << zeile(QString::number(i + 1), beispielname(i), beispielverein(i), mitPlatz ? i + 1 : 0, beispielland(i));
}

void fuelleBeispiel(Videoszene &s)
{
    switch (s.bild) {
    case Videobild::Zwischenstand:
    case Videobild::Wertung:
    case Videobild::Tanzpunkte:
        wertungstafel(s);
        break;
    case Videobild::Zeitplan:
        zeitplantafel(s);
        break;
    case Videobild::AlsNaechstes:
        s.kennung = QStringLiteral("15:10");
        s.titel = tr("Siegerehrung");
        s.untertitel = tr("Als Nächstes · Fläche A");
        break;
    case Videobild::KissAndCry:
        punktetafel(s);
        break;
    case Videobild::Podest:
        s.titel = tr("Siegerehrung");
        s.untertitel = tr("Hauptgruppe S Standard");
        paarliste(s, 3, true);
        break;
    case Videobild::Uhr:
        s.titel = QStringLiteral("15:30");
        break;
    case Videobild::Pause:
    case Videobild::Eroeffnung:
        s.titel = s.bild == Videobild::Pause ? tr("Pause") : tr("Tanzturnier");
        s.hervorgehoben = s.bild == Videobild::Pause ? tr("Weiter um 15:30 Uhr") : QString();
        s.untertitel = tr("Hauptgruppe S Standard");
        break;
    default:
        if (s.form == Videoform::Bauchbinde) {
            paarzeile(s, tr("Hauptgruppe S Standard · Endrunde"));
        } else {
            s.titel = videobildName(s.bild);
            s.untertitel = tr("Hauptgruppe S Standard · Endrunde");
            paarliste(s, 6, s.bild == Videobild::Ergebnis);
        }
        break;
    }
}

// Kategorien, Summe und Platz der absoluten Wertung als einzelne Platzhalter.
void fuellePunktefelder(Videoszene &s)
{
    const qsizetype n = s.zeilen.size();
    for (qsizetype i = 0; i < n - 2; ++i) {
        s.felder.insert(QStringLiteral("komponente%1").arg(i + 1), s.zeilen.at(i).links);
        s.felder.insert(QStringLiteral("punkte%1").arg(i + 1), s.zeilen.at(i).rechts);
    }
    s.felder.insert(QStringLiteral("gesamtWort"), s.zeilen.at(n - 2).mitte);
    s.felder.insert(QStringLiteral("gesamt"), s.zeilen.at(n - 2).rechts);
    s.felder.insert(QStringLiteral("platzWort"), s.zeilen.at(n - 1).mitte);
    s.felder.insert(QStringLiteral("platz"), s.zeilen.at(n - 1).rechts);
}

// Von Hand gefüllt, wo die Demo nichts hergibt (Zeitplan, absolute Wertung).
Videoszene handszene(Videobild b)
{
    Videoszene s;
    s.bild = b;
    s.form = videoformVon(b);
    fuelleBeispiel(s);
    s.felder = {{QStringLiteral("turnier"), tr("Hauptgruppe S Standard")}, {QStringLiteral("runde"), tr("Endrunde")},
                {QStringLiteral("tanz"), tr("Tango")}, {QStringLiteral("rundeTanz"), tr("Endrunde · Tanz 2 von 5")}, {QStringLiteral("veranstaltung"), tr("Tanzturnier")},
                {QStringLiteral("ort"), tr("Musterstadt")}, {QStringLiteral("nation"), QStringLiteral("GER")},
                {QStringLiteral("ortNation"), QStringLiteral("GER")}, {QStringLiteral("startnummer"), QStringLiteral("42")},
                {QStringLiteral("disziplinTitel"), tr("Standard") + QStringLiteral(" / ") + (b == Videobild::Tanzpunkte ? tr("Tango") : s.titel)}};
    if (b == Videobild::KissAndCry && s.zeilen.size() > 2)
        fuellePunktefelder(s);
    return s;
}

// Aus der Demo; leer, wo sie nichts hergibt.
Videoszene demoszene(Videobild b)
{
    static const Veranstaltung demo = druckDemo();
    // Der Zwischenstand zeigte nach dem letzten Tanz die Wertung, „Ergebnis nach Tanz“ nur bei absoluter Wertung Zahlenspalten.
    if (demo.turniere.empty() || demo.turniere.front().runden.empty() || b == Videobild::Zwischenstand || b == Videobild::Tanzpunkte)
        return {};
    const Turnier &t = demo.turniere.front();
    Videowahl w;
    w.bild = b == kStartnummern ? Videobild::Einteilung : b;
    w.namen = b == Videobild::Einteilung; // das Layout der Einteilung ist für Zeilen, das der Nummern liegt unter kStartnummern
    w.turnier = 0;
    w.runde = static_cast<int>(t.runden.size()) - 1;
    const Runde &er = t.runden.back();
    if (!er.startnummern.empty())
        w.startnummer = er.startnummern.front();
    if (b == kStartnummern || b == Videobild::Einteilung || b == Videobild::Qualifizierte || b == Videobild::Ausgeschiedene)
        w.runde = 0;
    if (b == Videobild::Offizieller)
        w.offizieller = t.rollen.turnierleiterId > 0 ? t.rollen.turnierleiterId : demo.funktionaere.empty() ? 0 : demo.funktionaere.front().id;
    if (b == Videobild::Infotext) {
        w.text1 = tr("Herzlich willkommen");
        w.text2 = QString::fromStdString(demo.titel);
    }
    if (b == Videobild::Pause) {
        w.pauseBis = QTime(15, 30);
        w.jetzt = QDateTime(QDate(2026, 12, 19), QTime(15, 10));
        w.pauseMit = tr("Hauptgruppe S Standard · Endrunde");
    }
    return baueVideoszene(demo, w);
}

// Leeres Bild, an dem nur Tafel und kleine Uhr stehen.
Videoszene randbeispiel(bool langeNamen)
{
    Videoszene r;
    r.ecke1 = langeNamen ? tr("Langsamer Walzer") : tr("Tango");
    r.ecke2 = tr("Endrunde · Tanz 2 von 5");
    r.zusatzuhr = true;
    r.randfelder = {{QStringLiteral("tanz"), r.ecke1},
                    {QStringLiteral("rundeTanz"), r.ecke2},
                    {QStringLiteral("runde"), tr("Endrunde")},
                    {QStringLiteral("turnier"), tr("Hauptgruppe S Standard")},
                    {QStringLiteral("veranstaltung"), tr("Tanzturnier")}};
    return r;
}

template <typename T>
QList<T> wiederholt(const QList<T> &alt, int anzahl)
{
    QList<T> l;
    for (int i = 0; i < anzahl && !alt.isEmpty(); ++i)
        l << alt.at(i % alt.size());
    return l;
}

void setzeZeilenzahl(Videoszene &s, int zeilen)
{
    if (s.form == Videoform::Nummern && !s.nummern.isEmpty())
        s.nummern = wiederholt(s.nummern, zeilen);
    else
        s.zeilen = wiederholt(s.zeilen, zeilen);
}

void setzeLangeNamen(Videoszene &s)
{
    Starter paar;
    paar.partner = {"Maximilian-Alexander", "von Hohenstein-Wittgenberg", "", ""};
    paar.partnerin = {"Anna-Katharina", "Schulze-Delitzsch", "", ""};
    const QString lang = QString::fromStdString(anzeigename(paar));
    QStringList kurz;
    for (const std::string &x : kurznamen(paar))
        kurz << QString::fromStdString(x);
    const QString verein = QStringLiteral("Tanzsportgemeinschaft Schwarz-Weiß Oberhausen-Rheinhausen im TSV 1899 e. V.");
    if (s.form == Videoform::Bauchbinde || s.form == Videoform::Punkte) {
        s.titel = lang;
        s.titelKurz = kurz;
        if (!s.untertitel.isEmpty())
            s.untertitel = verein;
    }
    for (qsizetype i = 0; i < s.zeilen.size(); i += 2) {
        if (s.form == Videoform::Punkte)
            break;
        s.zeilen[i].mitte = lang;
        s.zeilen[i].mitteKurz = kurz;
        if (!s.zeilen[i].rechts.isEmpty())
            s.zeilen[i].rechts = verein;
    }
}

} // namespace

Videoszene videoBeispielszene(Videobild b, bool langeNamen, int zeilen)
{
    if (istRandstueck(b))
        return randbeispiel(langeNamen);
    Videoszene s = demoszene(b);
    if (s.form == Videoform::Leer)
        s = handszene(b);
    if (zeilen > 0)
        setzeZeilenzahl(s, zeilen);
    if (langeNamen)
        setzeLangeNamen(s);
    return s;
}

} // namespace tz
