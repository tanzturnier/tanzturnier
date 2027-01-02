// Alle Felder der Einblendungen (videoszene.h) gegen eine Solldatei: viele Turnierlagen, jede mit jedem Bild,
// jeder Runde, jedem Tanz, jeder Gruppe und jeder Seite, auch mit Werten, die es nicht gibt. So fällt auf, wenn
// ein Umbau irgendeine Einblendung oder einen Hinweis ändert.
//
// Solldatei: tests/daten/videoszenen.txt. Neu schreiben nur, wenn sich Einblendungen ändern SOLLEN:
// TANZTURNIER_VIDEOSZENEN_NEU=1, danach die Unterschiede lesen. Bei einer Abweichung liegt die aktuelle Ausgabe
// als videoszenen-ist.txt im Arbeitsordner des Tests.
//
// Aufbau der Datei: je Lage „## Name“, dann je Szene „[Kennung]“ mit allen Auswahlen, die sie ergeben. Wo eine Szene
// zum ersten Mal vorkommt, stehen darunter ihre Felder, soweit sie nicht leer sind. Die Kennung folgt aus den Feldern.
//
// Die Übersetzungen sind nicht geladen: WDSF-Turniere stehen darum deutsch da, nur Datum und feste Begriffe sind
// englisch. Alle Uhrzeiten sind vorgegeben, die Lose haben feste Startwerte. Alle Personen und Turniere sind ERFUNDEN.
#include "../../tests/testregelwerk.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/formation.h"
#include "kern/partnerlosung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"
#include "videoszene.h"

#include <QCryptographicHash>
#include <QFile>
#include <QSet>
#include <QtTest>

#include <algorithm>
#include <functional>
#include <map>
#include <set>

using namespace tz;

namespace {

const std::string kTag = "2027-03-13";
const std::string kJetzt = "2027-03-13T12:00:00";
const std::vector<std::string> kFuenf{"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
const std::vector<std::string> kZehn{"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep", "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
constexpr int kAlle = 999;

// --- Abzug --------------------------------------------------------------------------------------

QString text(const QString &s) { return s; }
QString text(const QStringList &l) { return l.join(u'¦'); }
QString text(bool b) { return b ? QStringLiteral("ja") : QString(); }
QString text(int i) { return i ? QString::number(i) : QString(); }
QString text(const QMap<QString, QString> &m)
{
    QStringList l;
    for (auto it = m.begin(); it != m.end(); ++it)
        l << it.key() + u'=' + it.value();
    // Steht in fast jeder Szene: kurz.
    return l.join(u'¦').replace(QStringLiteral("ort=Musterstadt¦ortNation=GER"), QStringLiteral("ORT"))
        .replace(QStringLiteral("veranstaltung=Erfundener Abend"), QStringLiteral("VERANSTALTUNG"));
}

// Nur was nicht leer ist, mit dem Namen des Felds davor.
struct Abzug {
    QStringList teile;
    template <typename T>
    Abzug &feld(const char *name, const T &wert)
    {
        if (const QString s = text(wert); !s.isEmpty())
            teile << QLatin1String(name) + u':' + s;
        return *this;
    }
};

QString abzug(const Videozeile &z)
{
    // Ein neues Feld bricht hier den Bau: Es gehört in den Abzug.
    const auto &[links, mitte, rechts, rechtsUnten, rang, flagge, kuerzel, hervor, mitteKurz, nummer, nation, werte] = z;
    Abzug a;
    a.feld("links", links).feld("mitte", mitte).feld("rechts", rechts).feld("rechtsUnten", rechtsUnten).feld("rang", rang);
    a.feld("flagge", flagge).feld("kuerzel", kuerzel).feld("hervor", hervor).feld("mitteKurz", mitteKurz).feld("nummer", nummer);
    a.feld("nation", nation).feld("werte", werte);
    return a.teile.join(QStringLiteral(" | "));
}

QStringList abzug(const Videoszene &s)
{
    const auto &[form, kennung, titel, titelKurz, oberzeile, untertitel, untertitelKurz, untertitelOhneLogo, hervorgehoben, flagge, zeilen,
                 ecke1, ecke2, zusatzuhr, spalten, legende, summenspalte, rang, sieger, herkunftHinweis, nummern, danachTitel, danach,
                 kopfImLayout, seiten, hinweis, bild, felder, randfelder, vorlage] = s;
    Abzug a;
    a.feld("form", static_cast<int>(form)).feld("bild", static_cast<int>(bild)).feld("kennung", kennung).feld("titel", titel);
    a.feld("titelKurz", titelKurz).feld("oberzeile", oberzeile).feld("untertitel", untertitel).feld("untertitelKurz", untertitelKurz);
    a.feld("untertitelOhneLogo", untertitelOhneLogo).feld("hervorgehoben", hervorgehoben).feld("flagge", flagge);
    a.feld("ecke1", ecke1).feld("ecke2", ecke2).feld("zusatzuhr", zusatzuhr).feld("spalten", spalten).feld("legende", legende);
    a.feld("summenspalte", summenspalte).feld("rang", rang).feld("sieger", sieger).feld("herkunftHinweis", herkunftHinweis);
    a.feld("nummern", nummern).feld("danachTitel", danachTitel).feld("danach", danach).feld("kopfImLayout", kopfImLayout);
    a.feld("seiten", seiten).feld("hinweis", hinweis).feld("felder", felder).feld("randfelder", randfelder).feld("vorlage", vorlage.p != nullptr);
    for (const Videozeile &z : zeilen)
        a.teile << QStringLiteral("- ") + abzug(z);
    return a.teile;
}

// --- Auswahl ------------------------------------------------------------------------------------

const std::vector<std::pair<Videobild, const char *>> kBilder{
    {Videobild::Nichts, "Nichts"}, {Videobild::Tanz, "Tanz"}, {Videobild::Paar, "Paar"}, {Videobild::Offizieller, "Offizieller"},
    {Videobild::Einteilung, "Einteilung"}, {Videobild::Qualifizierte, "Qualifizierte"}, {Videobild::Ausgeschiedene, "Ausgeschiedene"},
    {Videobild::Ergebnis, "Ergebnis"}, {Videobild::Wertung, "Wertung"}, {Videobild::Siegerehrung, "Siegerehrung"}, {Videobild::Pause, "Pause"},
    {Videobild::Infotext, "Infotext"}, {Videobild::Uhr, "Uhr"}, {Videobild::Eroeffnung, "Eroeffnung"}, {Videobild::Wertungsgericht, "Wertungsgericht"},
    {Videobild::Zwischenstand, "Zwischenstand"}, {Videobild::Podest, "Podest"}, {Videobild::Zeitplan, "Zeitplan"},
    {Videobild::AlsNaechstes, "AlsNaechstes"}, {Videobild::KissAndCry, "KissAndCry"}, {Videobild::Tanzpunkte, "Tanzpunkte"}};

Videowahl grundwahl()
{
    Videowahl w;
    w.turnier = 0;
    w.jetzt = QDateTime::fromString(QString::fromStdString(kJetzt), Qt::ISODate);
    return w;
}

// Schreibt zu jeder Auswahl die Szene; gleiche Szenen nur einmal.
class Schreiber
{
public:
    explicit Schreiber(const Veranstaltung &v) : m_v(v) {}

    // Zahl der Seiten, 0 bei einem Hinweis.
    int szene(const Videowahl &w)
    {
        const Videoszene s = baueVideoszene(m_v, w);
        QStringList l = abzug(s);
        if (l != abzug(baueVideoszene(m_v, w)))
            m_ungleich = true;
        if (w.bild == Videobild::Uhr) { // die einzige Einblendung mit der Uhr des Rechners
            static const QRegularExpression uhr(QStringLiteral("\\d\\d:\\d\\d"));
            l.replaceInStrings(uhr, QStringLiteral("HH:MM"));
        }
        const QString inhalt = l.join(QStringLiteral("\n  "));
        QStringList &auswahlen = m_auswahlen[inhalt];
        if (auswahlen.isEmpty())
            m_folge << inhalt;
        auswahlen << kopf(w);
        return s.hinweis.isEmpty() ? s.seiten : 0;
    }
    // Alle Seiten und je eine davor und dahinter; ohne Seiten (Hinweis) nur die erste.
    void seiten(Videowahl w)
    {
        w.seite = 0;
        const int n = szene(w);
        if (n == 0)
            return;
        while (w.seite < n && w.seite < 40) {
            ++w.seite;
            szene(w);
        }
        w.seite = -1;
        szene(w);
    }
    // `bekannt`: Szenen, die schon weiter oben in der Datei stehen.
    QStringList zeilen(QSet<QString> &bekannt) const
    {
        QStringList l;
        for (const QString &inhalt : m_folge) {
            const QByteArray kennung = QCryptographicHash::hash(inhalt.toUtf8(), QCryptographicHash::Sha1).toHex().left(10);
            l << u'[' + QString::fromLatin1(kennung) + QStringLiteral("] ") + m_auswahlen.at(inhalt).join(QStringLiteral("; "));
            if (!bekannt.contains(inhalt))
                l << QStringLiteral("  ") + inhalt;
            bekannt << inhalt;
        }
        return l;
    }
    bool ungleich() const { return m_ungleich; }

private:
    static QString kopf(const Videowahl &w)
    {
        const auto it = std::find_if(kBilder.begin(), kBilder.end(), [&](const auto &b) { return b.first == w.bild; });
        QString s = QLatin1String(it->second);
        const auto zahl = [&](char kurz, int wert, int sonst) {
            if (wert != sonst)
                s += QStringLiteral(" %1%2").arg(QLatin1Char(kurz)).arg(wert);
        };
        zahl('T', w.turnier, 0);
        zahl('R', w.runde, -1);
        zahl('D', w.tanz, 0);
        zahl('G', w.gruppe, 0);
        zahl('N', w.startnummer, 0);
        zahl('O', w.offizieller, 0);
        zahl('P', w.platz, 0);
        zahl('S', w.seite, 0);
        if (w.namen)
            s += QStringLiteral(" namen");
        if (!w.tanzspalten)
            s += QStringLiteral(" ohne Tanzspalten");
        for (const QString &x : {w.text1, w.text2, w.pauseMit, w.pauseBis.toString(QStringLiteral("HH:mm"))})
            if (!x.isEmpty())
                s += QStringLiteral(" „") + x + u'“';
        return s;
    }

    const Veranstaltung &m_v;
    std::map<QString, QStringList> m_auswahlen;
    QStringList m_folge;
    bool m_ungleich = false;
};

// Die ersten drei, der letzte und zwei, die es nicht gibt; `kurz`: nur der dritte.
std::vector<int> einige(const std::vector<int> &alle, bool kurz)
{
    if (kurz)
        return alle.size() > 2 ? std::vector<int>{alle[2]} : alle;
    std::vector<int> n{0, 998};
    for (std::size_t i = 0; i < alle.size(); ++i)
        if (i < 3 || i + 1 == alle.size())
            n.push_back(alle[i]);
    return n;
}

void bilderDerRunde(Schreiber &o, Videowahl w, const Turnier &t, const Runde *r)
{
    const int taenze = r ? static_cast<int>(effektiveTaenze(t, *r).size()) : 0;
    std::vector<int> nummern;
    for (const Meldung &m : t.meldungen)
        nummern.push_back(m.startnummer);
    for (Videobild b : {Videobild::Qualifizierte, Videobild::Ausgeschiedene, Videobild::Wertungsgericht, Videobild::Wertung, Videobild::Zwischenstand}) {
        w.bild = b;
        o.seiten(w);
    }
    for (Videobild b : {Videobild::Wertung, Videobild::Zwischenstand}) {
        w.bild = b;
        w.tanzspalten = false;
        o.szene(w);
    }
    w.tanzspalten = true;
    for (w.tanz = -1; w.tanz <= taenze; ++w.tanz) {
        if (w.tanz > 2 && w.tanz < taenze - 2)
            continue;
        w.bild = Videobild::Tanz;
        o.szene(w);
        w.bild = Videobild::Tanzpunkte;
        o.seiten(w);
        for (int nr : einige(r ? r->startnummern : nummern, w.tanz != 0 && w.tanz != taenze - 1)) {
            w.startnummer = nr;
            w.bild = Videobild::Paar;
            o.szene(w);
            w.bild = Videobild::KissAndCry;
            o.seiten(w);
        }
        w.startnummer = 0;
        const int gruppen = r ? videoGruppen(t, *r) : 0;
        w.bild = Videobild::Einteilung;
        for (w.gruppe = -1; w.gruppe <= gruppen; ++w.gruppe) {
            if (w.gruppe > 1 && w.gruppe < gruppen - 1)
                continue;
            for (bool namen : {false, true}) {
                w.namen = namen;
                o.seiten(w);
            }
        }
        w.gruppe = 0;
        w.namen = false;
    }
}

void bilderDesTurniers(Schreiber &o, const Veranstaltung &v, Videowahl w)
{
    const Turnier &t = v.turniere.at(static_cast<std::size_t>(w.turnier));
    w.runde = static_cast<int>(t.runden.size()) - 1;
    for (Videobild b : {Videobild::Nichts, Videobild::Eroeffnung, Videobild::Ergebnis, Videobild::Podest}) {
        w.bild = b;
        o.seiten(w);
    }
    w.bild = Videobild::Siegerehrung;
    for (int platz : {-1, 0, 1, 2, 3, 4, 5, static_cast<int>(t.meldungen.size()) - 1, static_cast<int>(t.meldungen.size())}) {
        w.platz = platz;
        o.szene(w);
    }
    w.platz = 0;
    w.bild = Videobild::Offizieller;
    std::vector<int> ids{0, 997, -997};
    for (const Funktionaer &f : v.funktionaere)
        ids.push_back(f.id);
    for (std::size_t i = 0; i < std::min<std::size_t>(v.wertungsrichter.size(), 5); ++i)
        ids.push_back(-v.wertungsrichter[i].id);
    for (int id : ids) {
        w.offizieller = id;
        o.szene(w);
    }
    w.offizieller = 0;
    for (w.runde = -1; w.runde <= static_cast<int>(t.runden.size()); ++w.runde) {
        const bool da = w.runde >= 0 && w.runde < static_cast<int>(t.runden.size());
        bilderDerRunde(o, w, t, da ? &t.runden[static_cast<std::size_t>(w.runde)] : nullptr);
    }
}

QStringList alleBilder(const Veranstaltung &v, QSet<QString> &bekannt, bool *ungleich)
{
    Schreiber o(v);
    for (int ti = 0; ti < static_cast<int>(v.turniere.size()); ++ti) {
        Videowahl w = grundwahl();
        w.turnier = ti;
        bilderDesTurniers(o, v, w);
    }
    for (const auto &[bild, name] : kBilder)
        for (int ti : {-1, static_cast<int>(v.turniere.size())}) {
            Videowahl w = grundwahl();
            w.bild = bild;
            w.turnier = ti;
            w.runde = 0;
            o.szene(w);
        }
    *ungleich = o.ungleich();
    return o.zeilen(bekannt);
}

// --- Bausteine der Lagen ------------------------------------------------------------------------

const Regelwerk &regeln(Verband verband)
{
    meldeTestRegelwerkeAn();
    const Regelwerk *r = findeRegelwerk(verband, "2027");
    if (!r)
        qFatal("Regelwerk 2027 fehlt");
    return *r;
}

void gelungen(bool ok, const std::string &fehler)
{
    if (!ok)
        qFatal("Lage lässt sich nicht herstellen: %s", fehler.c_str());
}

Starter starter(int id, StarterArt art)
{
    static const std::vector<Verein> vereine{{"TSC Musterstadt", "TBW", "GER"}, {"TC Probedorf", "Bayern", ""}, {"Italy", "", ""},
                                             {"", "", "ITA"}, {"TSG Beispielheim", "", "XXX"}, {"", "", ""}};
    Starter s;
    s.id = id;
    s.art = art;
    s.verein = vereine[static_cast<std::size_t>(id) % vereine.size()];
    if (art == StarterArt::Team) {
        s.verein.name = "TSC Beispielstadt " + std::to_string(id);
        s.teamname = id % 3 ? s.verein.name + " A" : "Team " + std::to_string(id);
        s.musikthema = id % 4 == 0 ? "" : "Tanz der Beispiele";
        s.trainer = id % 4 == 1 ? "" : "Alex Beispiel, Kim Muster";
        return s;
    }
    s.partner = {"Paul", "Probe" + std::to_string(id), "", ""};
    if (art == StarterArt::Paar)
        s.partnerin = {"Paula", "Muster" + std::to_string(id), "", ""};
    if (id == 2) {
        s.partner = {"Maximilian-Alexander", "von Hohenberg-Schwarzenfeld", "", ""};
        s.kurzname = "Max Beispiel";
    }
    return s;
}

Veranstaltung veranstaltung(int wertungsrichter)
{
    Veranstaltung v;
    v.titel = "Erfundener Abend";
    v.datumVon = v.datumBis = kTag;
    v.turnierstaette.ort = "Musterstadt, Germany";
    v.regelwerk.tso = v.regelwerk.wdsf = v.regelwerk.taf = "2027";
    v.startnummernModus = StartnummernModus::JeTurnier;
    for (int i = 1; i <= wertungsrichter; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('A' + i - 1));
        w.name = "Richter " + w.kennung;
        w.verein = i == 1 ? Verein{"TSC Musterstadt", "", ""} : i == 2 ? Verein{"Poland", "", "GER"} : i == 3 ? Verein{"TSC Nord", "Denmark", "GER"} : Verein{"TC Probedorf", "TBW", "GER"};
        v.wertungsrichter.push_back(w);
    }
    for (const auto &[id, funktion] : std::vector<std::pair<int, std::string>>{{1, "Turnierleiter"}, {2, ""}, {3, "Moderation"}, {4, ""}, {5, ""}, {6, ""}, {7, "Hallensprecher"}}) {
        Funktionaer f;
        f.id = id;
        f.funktion = funktion;
        f.name = "Kim Beispiel" + std::to_string(id);
        f.verein = id == 1 ? Verein{"TSC Musterstadt", "", ""} : id == 2 ? Verein{"", "", "AUT"} : id == 3 ? Verein{"TC Probedorf", "", ""} : id == 4 ? Verein{"", "", "YYY"} : Verein{};
        v.funktionaere.push_back(f);
    }
    return v;
}

struct Art {
    std::string verband, wettbewerbsart, turnierform, startgruppe, startklasse, turnierart;
    std::vector<std::string> taenze;
    StarterArt starter = StarterArt::Paar;
};

const Art kDtv{"", "Einzel", "OT", "Hauptgruppe", "B", "Standard", kFuenf, StarterArt::Paar};

// Hängt ein Turnier mit den Startnummern 1 bis `n` an.
Turnier &turnier(Veranstaltung &v, const Art &art, int n)
{
    Turnier t;
    t.id = static_cast<int>(v.turniere.size()) + 1;
    t.verband = art.verband;
    t.zulassung = art.verband == "WDSF" ? "WDSF Open" : art.verband;
    if (art.verband == "WDSF")
        t.verband.clear();
    t.wettbewerbsart = art.wettbewerbsart;
    t.turnierform = art.turnierform;
    t.startgruppe = art.startgruppe;
    t.startklasse = art.startklasse;
    t.turnierart = art.turnierart;
    t.taenze = art.taenze;
    t.datum = kTag;
    for (const Wertungsrichter &w : v.wertungsrichter)
        t.wertungsrichterIds.push_back(w.id);
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2, 3};
    t.rollen.chairmanId = 4;
    t.rollen.protokollIds = {5};
    t.rollen.musikIds = {6};
    const int versatz = 100 * static_cast<int>(v.turniere.size());
    for (int nr = 1; nr <= n; ++nr) {
        v.starter.push_back(starter(versatz + nr, art.starter));
        Meldung m;
        m.starterId = versatz + nr;
        m.startnummer = nr;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    return v.turniere.back();
}

// Starter in der Reihenfolge, in der sie dieser Wertungsrichter in diesem Tanz sieht: nach Startnummer, mit kleinen Abweichungen.
std::vector<std::size_t> reihung(std::size_t n, std::size_t wr, std::size_t tanz)
{
    std::vector<std::pair<std::size_t, std::size_t>> x;
    for (std::size_t i = 0; i < n; ++i)
        x.emplace_back(4 * i + (5 * i + 3 * wr + 7 * tanz) % 9, i);
    std::sort(x.begin(), x.end());
    std::vector<std::size_t> folge;
    for (const auto &[schluessel, i] : x)
        folge.push_back(i);
    return folge;
}

// Punkte der ersten `bis` Starter der Startfolge in einem Tanz.
void werteAjsTanz(const Turnier &t, Runde &r, int tanz, int bis)
{
    const AjsRegeln &g = r.ajs.regeln;
    if (!g.toleranzen.empty())
        r.ajs.toleranz = *std::max_element(g.toleranzen.begin(), g.toleranzen.end());
    const std::vector<int> folge = r.einzelvortrag && !r.auslosung.gruppen.empty() ? startfolge(t, r) : r.startnummern;
    for (std::size_t w = 0; w < t.wertungsrichterIds.size(); ++w) {
        const int id = t.wertungsrichterIds[w], gruppe = ajsGruppeVon(r.ajs, id);
        if (gruppe < 0)
            continue;
        const std::vector<std::size_t> platz = reihung(r.startnummern.size(), w, static_cast<std::size_t>(tanz));
        for (std::size_t p = 0; p < platz.size(); ++p) {
            const int nr = r.startnummern[platz[p]];
            if (std::find(folge.begin(), folge.end(), nr) - folge.begin() >= bis)
                continue;
            std::vector<int> werte;
            for (std::size_t k = 0; k < ajsSpalten(r.ajs, tanz, gruppe).size(); ++k) {
                const auto regel = std::find_if(g.komponenten.begin(), g.komponenten.end(), [k](const AjsKomponentenregel &x) { return x.wert == static_cast<int>(k); });
                const int hoechstens = regel != g.komponenten.end() && regel->hoechstens > 0 ? regel->hoechstens : g.wertMax;
                const int stufen = (hoechstens - g.wertMin) / g.schritt; // gleichmäßig verteilt, im kleinen Feld mit höchstens drei Stufen Abstand
                if (!ajsMitSkating(g) && regel != g.komponenten.end() && !regel->stufen.empty())
                    werte.push_back(regel->stufen[std::min(regel->stufen.size() - 1, p * regel->stufen.size() / platz.size())].second);
                else
                    werte.push_back(hoechstens - std::min({stufen, static_cast<int>(3 * p + k % 2), static_cast<int>(p) * stufen / static_cast<int>(platz.size())}) * g.schritt);
            }
            setzeAjsWerte(r.ajs, tanz, nr, id, werte);
        }
    }
}

// Wertet die ersten `taenze` Tänze einer Runde, beim Einzelvortrag die ersten `bis` Auftritte.
void werte(Turnier &t, int ri, int taenze = kAlle, int bis = kAlle)
{
    Runde &r = t.runden.at(static_cast<std::size_t>(ri));
    const std::size_t alle = effektiveTaenze(t, r).size(), n = r.startnummern.size(), wr = effektiveWertungsrichter(t, r).size();
    const std::size_t d = std::min(alle, static_cast<std::size_t>(taenze));
    if (istAjsRunde(r)) {
        for (std::size_t i = 0; i < d; ++i)
            werteAjsTanz(t, r, static_cast<int>(i), bis);
        return;
    }
    r.wertungen.assign(alle, std::vector<std::vector<int>>(n, std::vector<int>(wr, 0)));
    const std::vector<int> folge = r.einzelvortrag && !r.auslosung.gruppen.empty() ? startfolge(t, r) : r.startnummern;
    for (std::size_t i = 0; i < d; ++i)
        for (std::size_t w = 0; w < wr; ++w) {
            if (r.begegnungen) { // der Wertungsrichter ist für die kleinere Nummer, der letzte dagegen
                for (const std::vector<int> &paarung : r.auslosung.gruppen.at(std::min(i, r.auslosung.gruppen.size() - 1))) {
                    const int sieger = w + 1 < wr ? *std::min_element(paarung.begin(), paarung.end()) : *std::max_element(paarung.begin(), paarung.end());
                    r.wertungen[i][static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), sieger) - r.startnummern.begin())][w] = 1;
                }
                continue;
            }
            const std::vector<std::size_t> platz = reihung(n, w, i);
            for (std::size_t p = 0; p < n; ++p)
                if (std::find(folge.begin(), folge.end(), r.startnummern[platz[p]]) - folge.begin() < bis)
                    r.wertungen[i][platz[p]][w] = erfassungsart(r) == Erfassungsart::Plaetze ? static_cast<int>(p) + 1 : static_cast<int>(p) < r.zuQualifizieren;
        }
    if (d == alle && bis >= static_cast<int>(n)) {
        r.erfassteZettel = effektiveWertungsrichter(t, r);
        r.zettelstandBekannt = true;
    }
}

Runde kreuzrunde(Rundenart art, std::vector<int> nummern, int weiter)
{
    Runde r;
    r.art = art;
    r.startnummern = std::move(nummern);
    r.zuQualifizieren = weiter;
    return r;
}

std::vector<int> bereich(int von, int bis)
{
    std::vector<int> n;
    for (int i = von; i <= bis; ++i)
        n.push_back(i);
    return n;
}

// Die `n` Starter mit den meisten Kreuzen, aufsteigend.
std::vector<int> beste(const Runde &r, std::size_t n)
{
    std::vector<std::pair<int, int>> x;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        int summe = 0;
        for (const auto &tanz : r.wertungen)
            for (int w : tanz[i])
                summe += w;
        x.emplace_back(-summe, r.startnummern[i]);
    }
    std::sort(x.begin(), x.end());
    std::vector<int> nummern;
    for (std::size_t i = 0; i < std::min(n, x.size()); ++i)
        nummern.push_back(x[i].second);
    std::sort(nummern.begin(), nummern.end());
    return nummern;
}

Rundenausfall ausfall(int nr, Ausfallart art, int abTanz = 0)
{
    Rundenausfall a;
    a.startnummer = nr;
    a.art = art;
    a.abTanz = abTanz;
    a.begruendung = "Test";
    return a;
}

// --- Lagen --------------------------------------------------------------------------------------

// DTV mit drei Runden: zwölf, acht und sechs Paare, Auslosung in den ersten beiden, alles gewertet.
Veranstaltung dtv(const std::vector<std::string> &taenze = kFuenf)
{
    Veranstaltung v = veranstaltung(5);
    Art art = kDtv;
    art.taenze = taenze;
    Turnier &t = turnier(v, art, 12);
    t.runden = {kreuzrunde(Rundenart::Vorrunde, bereich(1, 12), 8)};
    werte(t, 0);
    t.runden.push_back(kreuzrunde(Rundenart::Zwischenrunde, beste(t.runden[0], 8), 6));
    werte(t, 1);
    t.runden.push_back(kreuzrunde(Rundenart::Endrunde, beste(t.runden[1], 6), 0));
    werte(t, 2);
    loseRunde(t, t.runden[0], Losart::JeTanz, 3, 4711, kJetzt);
    loseRunde(t, t.runden[1], Losart::AlleTaenzeGleich, 2, 4712, kJetzt);
    return v;
}

// Letzte Runde mit nur so vielen gewerteten Tänzen.
Veranstaltung endrundeNachTanz(int n, const std::vector<std::string> &taenze = kFuenf)
{
    Veranstaltung v = dtv(taenze);
    Turnier &t = v.turniere[0];
    t.runden[2].erfassteZettel.clear();
    werte(t, 2, n);
    return v;
}

// Disqualifiziert in der Endrunde: Alle setzen ihn auf den letzten Platz.
void disqualifiziere(Runde &r, std::size_t i)
{
    r.ausfaelle.push_back(ausfall(r.startnummern[i], Ausfallart::Disqualifikation));
    for (auto &tanz : r.wertungen)
        for (std::size_t w = 0; w < tanz[i].size(); ++w) {
            if (tanz[i][w] == 0)
                continue;
            for (std::vector<int> &zeile : tanz)
                if (zeile[w] > tanz[i][w])
                    --zeile[w];
            tanz[i][w] = static_cast<int>(tanz.size());
        }
}

// Die ersten beiden der Endrunde teilen sich Platz 1.
void teilePlatzEins(Turnier &t)
{
    t.taenze = {"Langsamer Walzer", "Tango"};
    for (Runde &r : t.runden) {
        r.wertungen.resize(2);
        r.auslosung = {};
    }
    auto &w = t.runden.back().wertungen;
    for (std::size_t d = 0; d < 2; ++d)
        for (std::size_t i = 0; i < w[d].size(); ++i)
            std::fill(w[d][i].begin(), w[d][i].end(), i > 1 ? static_cast<int>(i) + 1 : (i + d) % 2 == 0 ? 1 : 2);
}

Veranstaltung mitStichrunde(bool gewertet)
{
    Veranstaltung v = dtv();
    Turnier &t = v.turniere[0];
    teilePlatzEins(t);
    std::string f = "kein Anlass";
    const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln(Verband::DTV));
    gelungen(a.moeglich && legeStichrundeAn(t, a, kJetzt, "Kim Beispiel1", regeln(Verband::DTV), &f), f);
    if (gewertet)
        for (auto &tanz : t.stichrunden.back().wertungen)
            for (std::size_t i = 0; i < tanz.size(); ++i)
                std::fill(tanz[i].begin(), tanz[i].end(), static_cast<int>(tanz.size() - i));
    return v;
}

// Nach der Vorrunde tanzen die Plätze 5 bis 12 eine Hoffnungsrunde, `angelegt` mit den direkt Qualifizierten.
Veranstaltung mitHoffnungsrunde(bool angelegt, bool danach)
{
    Veranstaltung v = dtv();
    Turnier &t = v.turniere[0];
    t.runden.resize(1);
    t.runden[0].zuQualifizieren = 4;
    werte(t, 0);
    const std::vector<int> direkt = beste(t.runden[0], 4);
    std::vector<int> rest;
    for (int nr : t.runden[0].startnummern)
        if (std::find(direkt.begin(), direkt.end(), nr) == direkt.end())
            rest.push_back(nr);
    t.runden.push_back(kreuzrunde(Rundenart::Zwischenrunde, rest, 2));
    if (angelegt)
        t.runden[1].direktWeiter = direkt;
    werte(t, 1);
    if (!danach)
        return v;
    std::vector<int> feld = direkt;
    for (int nr : beste(t.runden[1], 2))
        feld.push_back(nr);
    std::sort(feld.begin(), feld.end());
    t.runden.push_back(kreuzrunde(Rundenart::Endrunde, feld, 0));
    t.runden[2].ausfaelle.push_back(ausfall(feld.front(), Ausfallart::NichtAngetreten));
    return v;
}

Veranstaltung mitKleinemFinale(bool grossesGewertet)
{
    Veranstaltung v = dtv();
    Turnier &t = v.turniere[0];
    t.runden.erase(t.runden.begin() + 1);
    t.runden[0].zuQualifizieren = 6;
    werte(t, 0);
    t.runden[1].startnummern = beste(t.runden[0], 6);
    werte(t, 1, grossesGewertet ? kAlle : 0);
    if (!grossesGewertet)
        t.runden[1].erfassteZettel.clear();
    std::vector<int> rest;
    for (int nr : t.runden[0].startnummern)
        if (std::find(t.runden[1].startnummern.begin(), t.runden[1].startnummern.end(), nr) == t.runden[1].startnummern.end())
            rest.push_back(nr);
    Runde klein = kreuzrunde(Rundenart::Endrunde, rest, 0);
    klein.feldAus.runde = 0;
    klein.feldAus.liste = Feldliste::Uebrige;
    klein.phase = "kleines-finale";
    klein.plaetze.anschliessendAn = t.runden[1].phase = "endrunde";
    t.runden.insert(t.runden.begin() + 1, klein);
    werte(t, 1);
    return v;
}

// Zwei Klassen tanzen gemeinsam, die zweite im ersten Turnier geführt.
Veranstaltung kombiniert(int taenze = kAlle)
{
    Veranstaltung v = endrundeNachTanz(taenze);
    Art art = kDtv;
    art.startklasse = "C";
    turnier(v, art, 0);
    for (Meldung &m : v.turniere[0].meldungen)
        if (m.startnummer % 2 == 0)
            m.ursprungTurnierId = 2;
    v.turniere[0].kombination.mitTurnierIds = {2};
    v.turniere[0].kombination.genehmigtVon = "LTV";
    return v;
}

// Nächste Runde mit der vorgeschlagenen Zahl; `anzahl` 0 = Vorschlag des Regelwerks.
void naechste(Turnier &t, int anzahl, const Regelwerk &g)
{
    const int ri = static_cast<int>(t.runden.size()) - 1;
    const bool ajs = istAjsRunde(t.runden.back());
    const int n = anzahl ? anzahl : ajs ? ajsTestziel(t, ri, g) : t.runden.back().zuQualifizieren;
    t.runden.back().schnittBegruendung = "Test";
    std::string f;
    const Rundenart ziel = zielFuerSchnitt(t, ri, n, g);
    gelungen(ajs ? legeFolgerundeNachAjsAn(t, ri, n, ziel, g, &f) : legeNaechsteRundeAn(t, ri, n, ziel, g, &f), f);
}

Turnier &ersteRunde(Turnier &t, const Regelwerk &g)
{
    std::string f;
    gelungen(legeErsteRundeAn(t, false, g, &f), f);
    return t;
}

// WDSF mit absoluter Wertung: sechs Paare im Finale, auf Wunsch mit Solotänzen.
Veranstaltung wdsf(const std::string &fassung, int taenze, bool solo = true)
{
    Veranstaltung v = veranstaltung(fassung == "24" ? 9 : 10);
    const Regelwerk &g = regeln(Verband::WDSF);
    Turnier &t = ersteRunde(turnier(v, {"WDSF", "Einzel", "WDSF World Open", "Adult", "", "Latein", {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"}}, 6), g);
    std::string f;
    gelungen(stelleRundeAufAjsUm(t, 0, g, &f, fassung), f);
    if (!solo)
        t.runden[0].solotaenze.clear();
    else
        loseSolofolgen(t, t.runden[0], 4711, kJetzt);
    werte(t, 0, taenze);
    return v;
}

Veranstaltung formationen(const Art &art, int anzahl, const std::vector<int> &felder, int letzteWerten)
{
    Veranstaltung v = veranstaltung(art.verband == "WDSF" ? 10 : 7);
    const Regelwerk &g = regeln(art.verband == "WDSF" ? Verband::WDSF : Verband::DTV);
    Turnier &t = ersteRunde(turnier(v, art, anzahl), g);
    loseStartfolge(t, 0, 4711, kJetzt);
    for (int feld : felder) {
        const int ri = static_cast<int>(t.runden.size()) - 1;
        werte(t, ri);
        naechste(t, feld, g);
        for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i)
            loseStartfolge(t, i, 4712 + static_cast<std::uint64_t>(i), kJetzt);
    }
    if (letzteWerten)
        werte(t, static_cast<int>(t.runden.size()) - 1, kAlle, letzteWerten);
    return v;
}

const Art kLiga{"", "Formation", "LT", "Hauptgruppe", "Regionalliga", "Latein", {"Vortrag"}, StarterArt::Team};
const Art kWm{"WDSF", "Formation", "WDSF WM", "Adult", "", "Latein", {"Vortrag"}, StarterArt::Team};

Turnier &tafTurnier(Veranstaltung &v, const std::string &art, int n, StarterArt starterArt)
{
    const Wettbewerbsart *w = regeln(Verband::TAF).wettbewerbsart(art);
    if (!w)
        qFatal("%s fehlt", art.c_str());
    Art a{"TAF", art, w->turnierformen.front().kuerzel, w->startgruppen.empty() ? "" : w->startgruppen.back(),
          w->startklassen.empty() ? "" : w->startklassen.back(), w->turnierarten.front().name, {}, starterArt};
    a.taenze = w->taenzeFuer(a.turnierart, a.startklasse, a.startgruppe);
    return ersteRunde(turnier(v, a, n), regeln(Verband::TAF));
}

// TAF: `runden` Runden gewertet, die nächste angelegt.
Veranstaltung taf(const std::string &art, int n, int runden, StarterArt starterArt = StarterArt::Einzel)
{
    Veranstaltung v = veranstaltung(5);
    Turnier &t = tafTurnier(v, art, n, starterArt);
    for (int i = 0; i < runden; ++i) {
        for (std::size_t ri = 0; ri < t.runden.size(); ++ri)
            if (t.runden[ri].auslosung.gruppen.empty())
                loseStartfolge(t, static_cast<int>(ri), 4711 + ri, kJetzt);
        werte(t, static_cast<int>(t.runden.size()) - 1);
        if (!istPlatzierungsrunde(t.runden.back()))
            naechste(t, 0, regeln(Verband::TAF));
    }
    return v;
}

Veranstaltung jackUndJill(int leader, int follower)
{
    Veranstaltung v = veranstaltung(5);
    tafTurnier(v, "Discofox Jack & Jill Leader", leader, StarterArt::Einzel);
    tafTurnier(v, "Discofox Jack & Jill Follower", follower, StarterArt::Einzel);
    const std::string f = losePartner(v, 0, 0, 6, 42, kJetzt, regeln(Verband::TAF));
    gelungen(f.empty(), f);
    return v;
}

Veranstaltung zeitplan(bool veroeffentlicht, const std::string &tag = kTag)
{
    Veranstaltung v = dtv();
    Art art = kDtv;
    art.startklasse = "C";
    turnier(v, art, 8);
    v.turniere[0].runden.clear();
    Zeitplanposition show;
    show.art = Positionsart::FreierBlock;
    show.titel = "Show";
    show.dauer = 900;
    fuegePositionEin(v, show, tag, 1, 0);
    for (int id : {1, 2})
        planeTurnierEin(v, id, tag, 1);
    zeitplantag(v.zeitplan, tag, 1).beginn = "11:50";
    if (veroeffentlicht) {
        veroeffentlicheZeitplan(v, "2027-03-12T12:00:00");
        if (tag == kTag)
            startePosition(v, zeitplantag(v.zeitplan, tag, 1).positionen.at(0).id, "2027-03-13T11:55:00");
    }
    return v;
}

// Viele Paare, damit Seiten, Felder und das geteilte Bild „Danach“ an ihre Grenzen kommen.
Veranstaltung grossesFeld(int paare, int weiter, int gruppen)
{
    Veranstaltung v = veranstaltung(3);
    Art art = kDtv;
    art.taenze = {"Tango", "Quickstep"};
    Turnier &t = turnier(v, art, paare);
    t.runden = {kreuzrunde(Rundenart::Vorrunde, bereich(1, paare), weiter)};
    werte(t, 0);
    loseRunde(t, t.runden[0], Losart::JeTanz, gruppen, 4711, kJetzt);
    t.runden.push_back(kreuzrunde(Rundenart::Zwischenrunde, beste(t.runden[0], static_cast<std::size_t>(weiter)), weiter / 2));
    return v;
}

Veranstaltung ohneStarter(Veranstaltung v)
{
    v.starter.clear();
    return v;
}

// Vorläufig gesperrt: in keiner Einblendung zu sehen.
Veranstaltung mitSperre(Veranstaltung v, std::size_t starter)
{
    v.starter.at(starter).gesperrt = true;
    return v;
}

struct Lage {
    const char *name;
    std::function<Veranstaltung()> baue;
};

const std::vector<Lage> &lagen()
{
    static const std::vector<Lage> l{
        {"DTV, alles gewertet", [] { return dtv(); }},
        {"DTV, Endrunde ohne Wertung", [] { return endrundeNachTanz(0); }},
        {"DTV, Endrunde nach drei Tänzen", [] { return endrundeNachTanz(3); }},
        {"DTV, zehn Tänze, Endrunde nach neun", [] { return endrundeNachTanz(9, kZehn); }},
        {"DTV, zehn Tänze, alles gewertet", [] { return dtv(kZehn); }},
        {"DTV, Ausfälle und Disqualifikation nach drei Tänzen", [] {
             Veranstaltung v = endrundeNachTanz(3);
             Turnier &t = v.turniere[0];
             t.runden[0].ausfaelle = {ausfall(t.runden[0].auslosung.gruppen[0][0][0], Ausfallart::NichtAngetreten)};
             disqualifiziere(t.runden[2], 1);
             return v;
         }},
        {"DTV, Ausfälle und Disqualifikation, alles gewertet", [] {
             Veranstaltung v = dtv();
             Turnier &t = v.turniere[0];
             disqualifiziere(t.runden[2], 1);
             t.runden[0].ausfaelle = {ausfall(12, Ausfallart::Disqualifikation)};
             for (int nr : t.runden[1].auslosung.gruppen[0][1]) // eine ganze Gruppe fehlt
                 t.runden[1].ausfaelle.push_back(ausfall(nr, Ausfallart::NichtAngetreten));
             return v;
         }},
        {"WDSF mit Kreuzen, in der Vorrunde disqualifiziert", [] {
             Veranstaltung v = dtv();
             Turnier &t = v.turniere[0];
             t.zulassung = "WDSF Open";
             t.turnierform = "WDSF Open";
             t.runden[0].ausfaelle = {ausfall(12, Ausfallart::Disqualifikation)};
             return v;
         }},
        {"DTV, nur die Vorrunde, ohne Auslosung", [] {
             Veranstaltung v = dtv();
             v.turniere[0].runden.resize(1);
             v.turniere[0].runden[0].auslosung = {};
             return v;
         }},
        {"DTV, ohne Runden und ohne Wertungsgericht", [] {
             Veranstaltung v = dtv();
             v.turniere[0].runden.clear();
             v.turniere[0].wertungsrichterIds.clear();
             return v;
         }},
        {"DTV, Vorrunde nach dem Anlegen der nächsten Runde berichtigt", [] {
             Veranstaltung v = dtv();
             Runde &r = v.turniere[0].runden[0];
             for (auto &tanz : r.wertungen)
                 std::reverse(tanz.begin(), tanz.end());
             r.schnitt = 8;
             r.beendet = kJetzt;
             return v;
         }},
        {"DTV, Platz 1 geteilt", [] {
             Veranstaltung v = dtv();
             teilePlatzEins(v.turniere[0]);
             return v;
         }},
        {"DTV, Stichrunde offen", [] { return mitStichrunde(false); }},
        {"DTV, Stichrunde gewertet", [] { return mitStichrunde(true); }},
        {"Hoffnungsrunde angelegt", [] { return mitHoffnungsrunde(true, false); }},
        {"Hoffnungsrunde angelegt, Endrunde danach", [] { return mitHoffnungsrunde(true, true); }},
        {"Hoffnungsrunde aus einem Import, Endrunde fehlt noch", [] { return mitHoffnungsrunde(false, false); }},
        {"Hoffnungsrunde aus einem Import, Endrunde danach", [] { return mitHoffnungsrunde(false, true); }},
        {"Kleines Finale gewertet", [] { return mitKleinemFinale(false); }},
        {"Kleines und Großes Finale gewertet", [] { return mitKleinemFinale(true); }},
        {"DTV, erste drei Plätze gleich, auch der Rest mit gleicher Summe", [] {
             Veranstaltung v = dtv({"Langsamer Walzer", "Tango", "Quickstep"});
             const int plaetze[3][6] = {{1, 2, 3, 4, 6, 5}, {2, 3, 1, 5, 4, 6}, {3, 1, 2, 6, 5, 4}};
             auto &w = v.turniere[0].runden[2].wertungen;
             for (std::size_t d = 0; d < 3; ++d)
                 for (std::size_t i = 0; i < 6; ++i)
                     std::fill(w[d][i].begin(), w[d][i].end(), plaetze[d][i]);
             return v;
         }},
        {"DTV, fünf auf Platz 1", [] {
             Veranstaltung v = dtv();
             auto &w = v.turniere[0].runden[2].wertungen;
             for (std::size_t d = 0; d < 5; ++d)
                 for (std::size_t i = 0; i < 6; ++i)
                     std::fill(w[d][i].begin(), w[d][i].end(), i == 5 ? 6 : static_cast<int>((i + d) % 5) + 1);
             return v;
         }},
        {"DTV, Gleichstand, den die Skatingregel auflöst", [] {
             Veranstaltung v = dtv({"Langsamer Walzer", "Tango", "Quickstep"});
             const int plaetze[3][6] = {{1, 2, 3, 4, 5, 6}, {1, 2, 4, 3, 5, 6}, {4, 2, 1, 3, 5, 6}};
             auto &w = v.turniere[0].runden[2].wertungen;
             for (std::size_t d = 0; d < 3; ++d)
                 for (std::size_t i = 0; i < 6; ++i)
                     std::fill(w[d][i].begin(), w[d][i].end(), plaetze[d][i]);
             return v;
         }},
        {"DTV, niemand tritt zur nächsten Runde an", [] {
             Veranstaltung v = dtv();
             Turnier &t = v.turniere[0];
             t.runden.resize(2);
             for (int nr : t.runden[1].startnummern)
                 t.runden[1].ausfaelle.push_back(ausfall(nr, Ausfallart::NichtAngetreten));
             return v;
         }},
        {"DTV, alle weiter", [] {
             Veranstaltung v = dtv();
             Turnier &t = v.turniere[0];
             t.runden.resize(1);
             t.runden[0].zuQualifizieren = 12;
             werte(t, 0);
             t.runden.push_back(kreuzrunde(Rundenart::Zwischenrunde, bereich(1, 12), 6));
             return v;
         }},
        {"Großes Finale gewertet, Kleines nicht", [] {
             Veranstaltung v = mitKleinemFinale(true);
             Runde &r = v.turniere[0].runden[1];
             for (auto &tanz : r.wertungen)
                 for (auto &zeile : tanz)
                     std::fill(zeile.begin(), zeile.end(), 0);
             r.erfassteZettel.clear();
             return v;
         }},
        {"Kleines Finale ohne auflösbaren Bezug, keine Plätze", [] {
             Veranstaltung v = mitKleinemFinale(true);
             v.turniere[0].runden[1].plaetze.anschliessendAn = "fehlt";
             return v;
         }},
        {"Gemeinsam geführte Klasse ohne Paare", [] {
             Veranstaltung v = kombiniert();
             for (Meldung &m : v.turniere[0].meldungen)
                 m.ursprungTurnierId = 0;
             return v;
         }},
        {"Zwei Klassen gemeinsam", [] { return kombiniert(); }},
        {"Zwei Klassen gemeinsam, nach zwei Tänzen", [] { return kombiniert(2); }},
        {"Zwei Turniere mit eigenem Titel gemeinsam, das Land vom Veranstalter", [] {
             Veranstaltung v = kombiniert();
             v.turniere[0].titel = "Pokal";
             v.turniere[1].titel = "Preis der Beispiele";
             v.turnierstaette.ort = "Musterstadt";
             v.veranstalter = {"Austria", "", "AUT"};
             return v;
         }},
        {"Ohne Angaben zu den Startern, nach drei Tänzen", [] { return ohneStarter(endrundeNachTanz(3)); }},
        {"Ohne Angaben zu den Startern, alles gewertet", [] { return ohneStarter(dtv()); }},
        {"Ohne Angaben zu den Startern, WDSF", [] { return ohneStarter(wdsf("3.0", 2)); }},
        {"Ohne Angaben zu den Startern, Formation", [] { return ohneStarter(formationen(kWm, 8, {8, 6}, 3)); }},
        {"Ohne Angaben zu den Startern, Sichtung", [] { return ohneStarter(taf("Discofox Sichtung", 12, 1, StarterArt::Paar)); }},
        {"Ohne Angaben zu den Startern, Jack & Jill", [] { return ohneStarter(jackUndJill(6, 6)); }},
        {"Ein Paar gesperrt, nach drei Tänzen", [] { return mitSperre(endrundeNachTanz(3), 1); }},
        {"Ein Paar gesperrt, alles gewertet", [] { return mitSperre(dtv(), 1); }},
        {"Ein Paar gesperrt, WDSF", [] { return mitSperre(wdsf("3.0", 2), 1); }},
        {"Ein Starter gesperrt, Battle", [] { return mitSperre(taf("House Battle Solo", 10, 3), 0); }},
        {"Ein Starter gesperrt, Jack & Jill", [] { return mitSperre(jackUndJill(6, 6), 1); }},
        {"Hundert Paare in zwei Gruppen", [] { return grossesFeld(100, 50, 2); }},
        {"Sechzig Paare in zwei Gruppen", [] { return grossesFeld(60, 30, 2); }},
        {"Vierzig Paare in vier Gruppen", [] { return grossesFeld(40, 20, 4); }},
        {"WDSF, AJS 3.0, Solotänze, nach zwei Tänzen", [] { return wdsf("3.0", 2); }},
        {"WDSF, AJS 3.0, Solotänze, alles gewertet, eine Disqualifikation", [] {
             Veranstaltung v = wdsf("3.0", kAlle);
             v.turniere[0].runden[0].ausfaelle = {ausfall(3, Ausfallart::Disqualifikation)};
             return v;
         }},
        {"WDSF, AJS 3.0, Solotänze nicht gelost", [] {
             Veranstaltung v = wdsf("3.0", 0);
             v.turniere[0].runden[0].auslosung = {};
             return v;
         }},
        {"WDSF, AJS 3.0, ohne Solotänze und ohne Wertung", [] { return wdsf("3.0", 0, false); }},
        {"WDSF, AJS 24, nach zwei Tänzen, eine Disqualifikation", [] {
             Veranstaltung v = wdsf("24", 2);
             v.turniere[0].runden[0].ausfaelle = {ausfall(3, Ausfallart::Disqualifikation)};
             return v;
         }},
        {"WDSF, AJS 24, alles gewertet", [] { return wdsf("24", kAlle); }},
        {"WDSF, AJS 3.0, zehn Tänze, nach neun, mit Abzug", [] {
             Veranstaltung v = wdsf("3.0", 0, false);
             Turnier &t = v.turniere[0];
             t.taenze = t.runden[0].taenze = kZehn;
             werte(t, 0, 9);
             setzeAjsAbzug(t.runden[0].ajs, 1, 2, 1000, "Test");
             return v;
         }},
        {"DTV-Formation, Vorrunde offen", [] { return formationen(kLiga, 8, {}, 0); }},
        {"DTV-Formation, Vorrunde, Mehrheit ohne Zielfinale", [] {
             Veranstaltung v = formationen(kLiga, 8, {}, 0);
             v.turniere[0].runden[0].zuQualifizieren = 99;
             return v;
         }},
        {"DTV-Formation, alles gewertet, eine disqualifiziert, Kleines Finale ohne auflösbaren Bezug", [] {
             Veranstaltung v = formationen(kLiga, 8, {5}, kAlle);
             Turnier &t = v.turniere[0];
             werte(t, 1);
             t.runden[2].ausfaelle = {ausfall(t.runden[2].startnummern[1], Ausfallart::Disqualifikation)};
             t.runden[1].plaetze.anschliessendAn = "fehlt";
             return v;
         }},
        {"DTV-Formation, Großes Finale nach zwei Auftritten", [] { return formationen(kLiga, 8, {5}, 2); }},
        {"DTV-Formation, alles gewertet", [] {
             Veranstaltung v = formationen(kLiga, 8, {5}, kAlle);
             werte(v.turniere[0], 1);
             return v;
         }},
        {"WDSF-Formation, Finale ohne Wertung", [] { return formationen(kWm, 8, {8, 6}, 0); }},
        {"WDSF-Formation, Finale nach drei Auftritten", [] { return formationen(kWm, 8, {8, 6}, 3); }},
        {"WDSF-Formation, alles gewertet", [] { return formationen(kWm, 8, {8, 6}, kAlle); }},
        {"WDSF-Formation, alles gewertet, eine disqualifiziert", [] {
             Veranstaltung v = formationen(kWm, 8, {8, 6}, kAlle);
             Runde &r = v.turniere[0].runden.back();
             r.ausfaelle = {ausfall(r.startnummern[1], Ausfallart::Disqualifikation)};
             return v;
         }},
        {"WDSF-Formation, nach drei Auftritten, der zweite disqualifiziert, ein Abzug", [] {
             Veranstaltung v = formationen(kWm, 8, {8, 6}, 3);
             Turnier &t = v.turniere[0];
             Runde &r = t.runden.back();
             const std::vector<int> folge = startfolge(t, r);
             r.ausfaelle = {ausfall(folge[1], Ausfallart::Disqualifikation)};
             setzeAjsAbzug(r.ajs, 0, folge[0], 1000, "Test");
             return v;
         }},
        {"TAF, Sichtung ohne Wertung", [] { return taf("Discofox Sichtung", 12, 0, StarterArt::Paar); }},
        {"TAF, Sichtung gewertet", [] { return taf("Discofox Sichtung", 12, 1, StarterArt::Paar); }},
        {"TAF, Battle mit Freilos", [] {
             Veranstaltung v = taf("House Battle Solo", 20, 1);
             auto &g = v.turniere[0].runden[1].auslosung.gruppen.front();
             std::erase(v.turniere[0].runden[1].startnummern, g.front().back());
             g.front().pop_back();
             return v;
         }},
        {"TAF, Battle, Turnierbaum gelost", [] { return taf("House Battle Solo", 20, 1); }},
        {"TAF, Battle, Finale angelegt", [] { return taf("House Battle Solo", 10, 3); }},
        {"TAF, Battle, alles gewertet", [] { return taf("House Battle Solo", 10, 4); }},
        {"TAF, HipHop Solo, Finale mit einer Disqualifikation und einem nicht Angetretenen", [] {
             Veranstaltung v = taf("HipHop Solo Girl", 6, 1);
             Runde &r = v.turniere[0].runden[0];
             r.ausfaelle = {ausfall(2, Ausfallart::Disqualifikation), ausfall(4, Ausfallart::NichtAngetreten)};
             return v;
         }},
        {"TAF, Discofox Formation", [] { return taf("Discofox Formation", 5, 1, StarterArt::Team); }},
        {"Jack & Jill, Vorrunde", [] { return jackUndJill(14, 12); }},
        {"Jack & Jill, Vorrunde, Gruppen zurückgenommen", [] {
             Veranstaltung v = jackUndJill(14, 12);
             v.turniere[0].runden[0].auslosung = {};
             return v;
         }},
        {"Jack & Jill, Finale", [] { return jackUndJill(6, 6); }},
        {"Zeitplan im Entwurf", [] { return zeitplan(false); }},
        {"Zeitplan auf zwei Flächen", [] {
             Veranstaltung v = zeitplan(true);
             Flaeche a, b;
             a.id = 1;
             a.kuerzel = "A";
             b.id = 2;
             b.kuerzel = "B";
             v.flaechen = {a, b};
             Zeitplanposition show;
             show.art = Positionsart::FreierBlock;
             show.titel = "Show B";
             show.dauer = 900;
             fuegePositionEin(v, show, kTag, 2, 0);
             zeitplantag(v.zeitplan, kTag, 2).beginn = "13:00";
             veroeffentlicheZeitplan(v, "2027-03-12T12:00:00");
             return v;
         }},
        {"Zeitplan, der einzige Block ist vorbei", [] {
             Veranstaltung v = zeitplan(true);
             Zeitplantag &tag = zeitplantag(v.zeitplan, kTag, 1);
             tag.positionen.resize(1);
             beendePosition(v, tag.positionen[0].id, "2027-03-13T11:58:00");
             return v;
         }},
        {"Zeitplan veröffentlicht", [] { return zeitplan(true); }},
        {"Zeitplan veröffentlicht, erst morgen", [] { return zeitplan(true, "2027-03-14"); }},
    };
    return l;
}

// Tafeln und Infotexte hängen an der Auswahl, nicht am Turnier.
QStringList freieBilder(const Veranstaltung &v, QSet<QString> &bekannt)
{
    Schreiber o(v);
    const Videowahl grund = grundwahl();
    for (int ti : {-1, 0}) {
        Videowahl w = grund;
        w.turnier = ti;
        for (Videobild b : {Videobild::Eroeffnung, Videobild::Uhr, Videobild::Zeitplan, Videobild::AlsNaechstes}) {
            w.bild = b;
            o.seiten(w);
        }
        w.bild = Videobild::Pause;
        for (const QTime &bis : {QTime(), QTime(11, 30), QTime(12, 0), QTime(12, 15)})
            for (const QString &mit : {QString(), QStringLiteral("  "), QStringLiteral(" Endrunde ")}) {
                w.pauseBis = bis;
                w.pauseMit = mit;
                o.szene(w);
            }
        w = grund;
        w.turnier = ti;
        w.bild = Videobild::Infotext;
        for (const QString &a : {QString(), QStringLiteral(" "), QStringLiteral(" Zeile A ")})
            for (const QString &b : {QString(), QStringLiteral(" Zeile B ")}) {
                w.text1 = a;
                w.text2 = b;
                o.szene(w);
            }
    }
    return o.zeilen(bekannt);
}

} // namespace

class TestVideoszenen : public QObject
{
    Q_OBJECT
private slots:
    void solldatei()
    {
        QStringList zeilen;
        QSet<QString> bekannt;
        const auto dazu = [&](const QString &name, const QStringList &neu) { zeilen << QStringLiteral("## ") + name << neu << QString(); };
        for (const Lage &l : lagen()) {
            bool ungleich = false;
            const QStringList neu = alleBilder(l.baue(), bekannt, &ungleich);
            QVERIFY2(!ungleich, l.name); // zweimal hintereinander dieselbe Szene
            dazu(QString::fromUtf8(l.name), neu);
        }
        Veranstaltung v = zeitplan(true);
        dazu(QStringLiteral("Tafeln"), freieBilder(v, bekannt));
        for (const char *bis : {"2027-03-14", "2027-04-01", "2028-01-02"}) {
            v.datumBis = bis;
            dazu(QStringLiteral("Tafeln bis ") + QString::fromUtf8(bis), freieBilder(v, bekannt));
        }
        v = Veranstaltung();
        v.turnierstaette.name = "Musterhalle";
        dazu(QStringLiteral("Tafeln einer leeren Veranstaltung"), freieBilder(v, bekannt));
        v.titel = "Erfundener Abend";
        dazu(QStringLiteral("Tafeln ohne Datum und Ort"), freieBilder(v, bekannt));
        vergleiche(zeilen.join(u'\n').toUtf8());
    }

private:
    static void vergleiche(const QByteArray &ist)
    {
        QFile datei(QStringLiteral(TZ_TESTDATEN "/videoszenen.txt"));
        if (qEnvironmentVariableIsSet("TANZTURNIER_VIDEOSZENEN_NEU")) {
            QVERIFY(datei.open(QIODevice::WriteOnly));
            datei.write(ist);
            return;
        }
        QVERIFY2(datei.open(QIODevice::ReadOnly), "tests/daten/videoszenen.txt fehlt");
        const QByteArray soll = datei.readAll().replace("\r\n", "\n");
        if (soll == ist)
            return;
        QFile neu(QStringLiteral("videoszenen-ist.txt"));
        QVERIFY(neu.open(QIODevice::WriteOnly));
        neu.write(ist);
        const QList<QByteArray> a = soll.split('\n'), b = ist.split('\n');
        qsizetype i = 0;
        QByteArray lage;
        for (; i < std::min(a.size(), b.size()) && a[i] == b[i]; ++i)
            if (a[i].startsWith("## "))
                lage = a[i];
        QFAIL(qPrintable(QStringLiteral("Zeile %1, %2\n  Soll: %3\n  Ist:  %4").arg(i + 1).arg(QString::fromUtf8(lage),
            QString::fromUtf8(a.value(i)), QString::fromUtf8(b.value(i)))));
    }
};

QTEST_MAIN(TestVideoszenen)
#include "tst_videoszenen.moc"
