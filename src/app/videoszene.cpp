// Videoausgabe, erste Schicht: aus Modell und Auswahl die Texte der
// Einblendung (siehe videoszene.h). Kein Zeichnen, keine Fenster.
//
// Schutz vor vorzeitiger Veröffentlichung: Qualifizierte und Ausgeschiedene
// nur, wenn die nächste Runde angelegt ist (der Schnitt allein genügt nicht: die
// Ablaufseite belegt ihn schon mit einem Vorschlag vor); Ergebnis und
// Siegerehrung nur, wenn die Endrunde vollständig und fehlerfrei ausgewertet
// ist. In allen anderen Fällen bleibt die Szene leer, mit Hinweis.
#include "flaggen.h"

#include "anzeigenamen.h"
#include "sprache.h"
#include "videoszene.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/namensform.h"
#include "kern/paarsperre.h"
#include "kern/partnerlosung.h"
#include "kern/programm.h"
#include "kern/auswertung.h"
#include "kern/solofinale.h"
#include "kern/begriffe.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/formation.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QLocale>
#include <QCoreApplication>
#include <QDateTime>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTime>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace tz {

namespace {

QString q(const std::string &s)
{
    return QString::fromStdString(s);
}

QString tr(const char *text, const char *wozu = nullptr)
{
    return QCoreApplication::translate("tz", text, wozu);
}

Videoszene leereSzene(const QString &hinweis)
{
    Videoszene s;
    s.hinweis = hinweis;
    return s;
}

// Index in einen Container prüfen (int gegen size_t ohne Verengung).
template <typename C>
bool gueltig(const C &c, int i)
{
    return i >= 0 && static_cast<std::size_t>(i) < c.size();
}

// Leer, wenn der Teamname den Verein schon nennt („TSC Beispielstadt A“).
QString vereinVon(const Starter &s)
{
    const QString verein = q(s.verein.name), team = q(s.teamname);
    if (s.art == StarterArt::Team && (team == verein || team.startsWith(verein + QLatin1Char(' '))))
        return QString();
    return verein;
}

// Kürzere Fassungen des Namens (kern/namensform.h).
QStringList kurzfassungen(const Starter &s)
{
    QStringList aus;
    for (const std::string &x : kurznamen(s))
        aus << q(x);
    return aus;
}

// Flagge und Text der Herkunft in eine Bauchbinde.
void setzeHerkunft(Videoszene &s, const Verein &verein, const Turnier &t)
{
    s.flagge = flaggeFuer(verein, t);
    s.herkunftHinweis = unbekannteHerkunft(verein, t);
}

// Ländercode aus der Kennung der Flagge; ein Landesverband ist keine Nation.
QString nationVon(const QString &flagge)
{
    return flagge.startsWith(QLatin1String("land/")) ? flaggentext(flagge) : QString();
}

// Steht im Feld für Verein oder Landesverband ein Land, ist das die Nation.
std::optional<Verein> mitLandAusVereinsfeld(Verein verein)
{
    for (const auto feld : {&Verein::name, &Verein::ltv}) {
        if ((verein.*feld).size() < 3) // „SC“ im Vereinsfeld meint nicht die Seychellen
            continue;
        if (const QString land = laenderkennung(verein.*feld); !land.isEmpty()) {
            verein.nation = land.toStdString();
            if (feld == &Verein::ltv)
                verein.ltv.clear();
            return verein;
        }
    }
    return std::nullopt;
}

// Füllt Nation und Landesverband aus `x` auf; false, wenn sich beide widersprechen.
bool ergaenzeHerkunft(Verein &verein, const Verein &x)
{
    bool einig = true;
    for (const auto feld : {&Verein::nation, &Verein::ltv}) {
        if ((x.*feld).empty())
            continue;
        if ((verein.*feld).empty())
            verein.*feld = x.*feld;
        else if (verein.*feld != x.*feld)
            einig = false;
    }
    return einig;
}

// Wer neben dem Verein weder Nation noch Landesverband eingetragen hat (Turnierleitung und Protokoll
// oft): das Land aus dem Vereinsfeld selbst („Germany“), sonst die Angaben desselben Vereins an
// anderer Stelle der Veranstaltung. Widersprechen die sich, bleibt es leer.
// Ein Land im Feld für Verein oder Landesverband geht auch vor, wenn unter Nation nur „GER“ steht: Das
// trägt die Übernahme aus der ESV ein, wenn dort keine Nation vermerkt ist.
Verein mitHerkunft(const Veranstaltung &v, const Verein &verein)
{
    const QString nation = laenderkennung(verein.nation);
    const bool inDeutschland = !bundeslandkennung(verein.ltv).isEmpty();
    if (!inDeutschland && (nation.isEmpty() || nation == QLatin1String("GER")))
        if (const std::optional<Verein> mitLand = mitLandAusVereinsfeld(verein))
            return *mitLand;
    if (verein.name.empty() || !verein.nation.empty() || !verein.ltv.empty())
        return verein;
    Verein gefunden = verein;
    bool einig = true;
    const auto pruefe = [&](const Verein &x) {
        if (x.name == verein.name && !ergaenzeHerkunft(gefunden, x))
            einig = false;
    };
    pruefe(v.ausrichter);
    pruefe(v.veranstalter);
    for (const Starter &x : v.starter)
        pruefe(x.verein);
    for (const Wertungsrichter &x : v.wertungsrichter)
        pruefe(x.verein);
    for (const Funktionaer &x : v.funktionaere)
        pruefe(x.verein);
    return einig ? gefunden : verein;
}

// Name des Vereins; leer, wenn dort nur das Land steht, das ohnehin danebensteht.
QString vereinsname(const Verein &verein, const QString &flagge)
{
    const QString land = nationVon(flagge);
    return !land.isEmpty() && laenderkennung(verein.name) == land ? QString() : q(verein.name);
}

Videozeile zeileFuer(const Starter *st, const Turnier &t, Videoszene &s)
{
    Videozeile z;
    if (!st)
        return z;
    z.mitte = q(anzeigename(*st));
    z.mitteKurz = kurzfassungen(*st);
    z.rechts = vereinVon(*st);
    z.flagge = flaggeFuer(st->verein, t);
    z.rechtsUnten = flaggentext(z.flagge);
    z.nation = nationVon(z.flagge);
    if (z.rechts.isEmpty())
        std::swap(z.rechts, z.rechtsUnten);
    if (s.herkunftHinweis.isEmpty())
        s.herkunftHinweis = unbekannteHerkunft(st->verein, t);
    return z;
}

Videozeile zeileFuer(const Veranstaltung &v, const Turnier &t, int nr, Videoszene &s)
{
    Videozeile z = zeileFuer(starterMitNummer(v, t, nr), t, s);
    z.nummer = QString::number(nr);
    return z;
}

// Jack & Jill: „mit Nr. 3 Vorname Nachname“, der Starter aus dem Turnier der anderen Seite.
QString partnerText(const Veranstaltung &v, int turnier, int nr)
{
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnier)];
    const int pi = partnerturnier(v, turnier, regelnDesTurniers(v, t));
    const Starter *s = pi < 0 ? nullptr : starterMitNummer(v, v.turniere[static_cast<std::size_t>(pi)], nr);
    return s ? tr("mit Nr. %1 %2").arg(nr).arg(q(anzeigename(*s))) : QString(); // gesperrt: auch keine Nummer
}

// Das freie Feld `funktion`; bekannte Begriffe auf Englisch, alles andere wie eingetragen.
QString freieFunktion(const Funktionaer &f)
{
    const QString text = q(f.funktion).trimmed();
    const std::string englisch = aktiveSprache() == Oberflaechensprache::Englisch ? englischerBegriff(text.toStdString()) : std::string();
    return englisch.empty() ? text : q(englisch);
}

// Nennt das freie Feld nur eine der Rollen, die das Turnier selbst vergibt?
bool istTurnierrolle(const std::string &funktion)
{
    static const QStringList rollen{
        QStringLiteral("Turnierleiter"), QStringLiteral("Turnierleiterin"), QStringLiteral("Turnierleitung"), QStringLiteral("Beisitzer"),
        QStringLiteral("Beisitzerin"), QStringLiteral("Beisitz"), QStringLiteral("Chairperson"), QStringLiteral("Chairman"),
        QStringLiteral("Protokoll"), QStringLiteral("Protokollführer"), QStringLiteral("Protokollführerin"), QStringLiteral("Auswerter"),
        QStringLiteral("Auswertung"), QStringLiteral("Musik/DJ"), QStringLiteral("Musik"), QStringLiteral("DJ"), QStringLiteral("Supervisor"),
        QStringLiteral("Tournament Director"), QStringLiteral("Assessor"), QStringLiteral("Scrutineer"), QStringLiteral("Music/DJ")};
    return rollen.contains(q(funktion).trimmed(), Qt::CaseInsensitive);
}

// Wer eine eigene Funktion eingetragen hat („MC“), wird damit genannt, auch wenn er im Turnier zugleich als
// Leitung geführt ist; sonst seine Rolle im Turnier.
// Englisch heißt die Aufgabe einer Person anders als das Gremium („Assessor“, nicht „Assessors“), daher eigene Quelltexte.
QString rolleVon(const Turnier &t, const Funktionaer &f)
{
    if (!q(f.funktion).trimmed().isEmpty() && !istTurnierrolle(f.funktion))
        return freieFunktion(f);
    const Rollen &r = t.rollen;
    if (r.turnierleiterId == f.id)
        return tr("Turnierleitung", "Aufgabe einer Person");
    if (std::find(r.beisitzerIds.begin(), r.beisitzerIds.end(), f.id) != r.beisitzerIds.end())
        return tr("Beisitz", "Aufgabe einer Person");
    if (r.chairmanId == f.id)
        return tr("Chairperson");
    if (std::find(r.protokollIds.begin(), r.protokollIds.end(), f.id) != r.protokollIds.end())
        return tr("Protokoll", "Aufgabe einer Person");
    if (std::find(r.musikIds.begin(), r.musikIds.end(), f.id) != r.musikIds.end())
        return tr("Musik/DJ");
    return freieFunktion(f);
}

QString verbinde(const QString &a, const QString &b)
{
    if (a.isEmpty())
        return b;
    if (b.isEmpty())
        return a;
    return a + QStringLiteral(" · ") + b;
}

// Tanzplatz oder Summe: "2" bzw. "2,5" bei geteiltem Tanzplatz.
QString zahl(double x)
{
    return QString::number(x, 'f', x == std::floor(x) ? 0 : 1).replace(QLatin1Char('.'), QLatin1Char(','));
}

// Platzfeld einer Ergebniszeile: "1.", "8.–9.". Wer keinen Platz hat, bekommt ein
// graues „–“ und „ohne Platz“ in Worten; den Grund nennt die Einblendung nicht.
void setzePlatz(Videozeile &zeile, const Ergebniszeile &z)
{
    const bool ohne = z.platz.ohnePlatz(); // bei der WDSF ist auch ein disqualifiziertes Paar platziert (Letzter der Runde)
    zeile.links = ohne ? QStringLiteral("–") : q(platzText(z.platz));
    if (!ohne && z.status == Ergebnisstatus::Disqualifiziert)
        zeile.links += QStringLiteral(" D"); // wie auf den Listen
    zeile.rang = ohne ? kOhnePlatz : z.platz.von;
    if (ohne)
        zeile.rechtsUnten = tr("ohne Platz");
}

// Zeilen ohne Platz ans Ende, sonst liest es sich wie ein fehlender Platz.
void ohnePlatzNachUnten(QList<Videozeile> &alle)
{
    std::stable_partition(alle.begin(), alle.end(), [](const Videozeile &z) { return z.rang != kOhnePlatz; });
}

// Ausschnitt der Seite `seite` von `n` Einträgen, gleichmäßig verteilt (neun als 5 + 4, nicht 8 + 1);
// setzt `s.seiten`. Anzahl 0 = die Seite gibt es nicht.
struct Ausschnitt {
    int von = 0, anzahl = 0;
};
Ausschnitt ausschnitt(Videoszene &s, int n, int jeSeite, int seite)
{
    s.seiten = std::max(1, (n + jeSeite - 1) / jeSeite);
    if (seite < 0 || seite >= s.seiten)
        return {};
    const int grund = n / s.seiten, laenger = n % s.seiten; // so viele Seiten haben einen Eintrag mehr
    return {seite * grund + std::min(seite, laenger), grund + (seite < laenger ? 1 : 0)};
}

// Zeilen seitenweise; false, wenn die Seite nicht existiert.
bool setzeSeite(Videoszene &s, const QList<Videozeile> &alle, int seite, int zusammen = 0)
{
    const int n = static_cast<int>(alle.size());
    // Die ersten `zusammen` Zeilen (Endrunde) bilden eine eigene erste Seite.
    if (zusammen > 0 && zusammen <= kVideoZeilenJeSeite && zusammen < n && n > kVideoZeilenJeSeite) {
        if (seite == 0) {
            s.zeilen = alle.first(zusammen);
            s.seiten = 1 + (n - zusammen + kVideoZeilenJeSeite - 1) / kVideoZeilenJeSeite;
            return true;
        }
        const bool ok = setzeSeite(s, alle.sliced(zusammen), seite - 1);
        ++s.seiten;
        return ok;
    }
    const Ausschnitt a = ausschnitt(s, n, kVideoZeilenJeSeite, seite);
    s.zeilen = alle.mid(a.von, a.anzahl);
    return seite >= 0 && seite < s.seiten;
}

// Startnummern als Raster, seitenweise, damit sie lesbar bleiben; false, wenn die Seite nicht existiert.
template <typename C>
bool setzeNummern(Videoszene &s, const C &nummern, int jeSeite, int seite)
{
    s.form = Videoform::Nummern;
    const Ausschnitt a = ausschnitt(s, static_cast<int>(nummern.size()), jeSeite, seite);
    auto it = nummern.begin();
    std::advance(it, a.von);
    for (int i = 0; i < a.anzahl; ++i, ++it)
        s.nummern << QString::number(*it);
    return a.anzahl > 0;
}

QString seitenText(const Videoszene &s, int seite)
{
    if (s.seiten <= 1)
        return QString();
    return tr("Seite %1 von %2").arg(seite + 1).arg(s.seiten);
}

// Startnummern mit Namen und Verein, seitenweise; große Felder als Nummernraster.
// false, wenn die Seite nicht existiert.
template <typename C>
bool setzeFeld(Videoszene &s, const Veranstaltung &v, const Turnier &t, const C &nummern, int seite)
{
    if (nummern.size() > static_cast<std::size_t>(kVideoNamenHoechstens))
        return setzeNummern(s, nummern, kVideoNummernJeSeite, seite);
    QList<Videozeile> alle;
    for (int nr : nummern) {
        Videozeile z = zeileFuer(v, t, nr, s);
        z.links = QString::number(nr);
        alle.append(z);
    }
    s.form = Videoform::Liste;
    return setzeSeite(s, alle, seite);
}

// Startnummern, die in der Runde disqualifiziert wurden.
bool disqualifiziert(const Runde &r, int nr)
{
    return std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &a) {
        return a.startnummer == nr && a.art == Ausfallart::Disqualifikation;
    }) || std::any_of(r.trickvermerke.begin(), r.trickvermerke.end(), [nr](const Trickvermerk &x) { return x.startnummer == nr && x.disqualifikation; });
}

// Das Turnier, zu dem das Paar gehört: Gemeinsam getanzt steht es beim führenden, zählt aber im eigenen.
const Turnier &turnierDesPaars(const Veranstaltung &v, const Turnier &t, int nr)
{
    for (const Meldung &m : t.meldungen)
        if (m.startnummer == nr)
            for (const Turnier *p : partnerturniere(v, t))
                if (p->id == m.ursprungTurnierId)
                    return *p;
    return t;
}

// Turnier und Runde für die Zeile über einer Bauchbinde; `nr` = das gezeigte Paar, 0 = keines.
QString lage(const Veranstaltung &v, const Turnier &t, int runde, int nr = 0)
{
    return verbinde(nr > 0 ? videoTurnierName(turnierDesPaars(v, t, nr)) : videoKlassenName(v, t), videoRundenName(v, t, runde));
}

// Spaltenköpfe der Tänze; bis fünf Tänze ausgeschrieben, sonst die Kürzel.
void setzeSpalten(Videoszene &s, const std::vector<std::string> &taenze)
{
    for (const std::string &tanz : taenze) {
        const std::string kurz = tanzkuerzel(tanz);
        s.spalten << (taenze.size() <= 5 || kurz.empty() ? anzeigeTanz(tanz) : anzeigeTanzkuerzel(tanz));
    }
    s.summenspalte = taenze.size() > 1;
    if (s.summenspalte)
        s.spalten << tr("Summe");
}

// Punkte je Tanz und Gesamt eines Paars, absolute Wertung.
// AJS 24: Tanzplätze und deren Summe, eine Punktsumme gibt es dort nicht.
QStringList ajsWerte(const AjsAuswertung &e, const AjsPaarergebnis &p, bool gesamt)
{
    QStringList aus;
    for (std::size_t i = 0; i < p.taenze.size(); ++i)
        aus << (p.gewertetBis >= 0 && static_cast<int>(i) >= p.gewertetBis ? QStringLiteral("–")
                                                                           : anzeigeZahl(ajsTanzText(e, p.taenze[i])));
    if (gesamt)
        aus << (e.art == AjsErgebnisart::Plaetze
                    ? p.letzter ? QStringLiteral("–")
                                : anzeigeZahl(QString::number(p.skating.summe).replace(QLatin1Char('.'), QLatin1Char(',')).toStdString())
                    : anzeigeZahl(ajsPunkteText(p.gesamt)));
    return aus;
}

const AjsPaarergebnis *ajsPaar(const AjsAuswertung &e, int nr)
{
    const auto it = std::find_if(e.paare.begin(), e.paare.end(), [nr](const AjsPaarergebnis &p) { return p.startnummer == nr; });
    return it == e.paare.end() ? nullptr : &*it;
}

// Beitrag einer Kategorie zur Tanzsumme, gerundet wie in werteAjs.
int ajsGewichtet(int tausendstel, int gewicht)
{
    return gewicht == 1000 ? tausendstel : static_cast<int>((static_cast<long long>(tausendstel) * gewicht + 500) / 1000);
}

// Kiss and Cry: die Kategorien eines Tanzes, dann Gesamt und Platz in diesem Tanz; die ersten
// `w.seite` Felder sind aufgedeckt. Noten einzelner Wertungsrichter stehen nie
// darin, und Punkte gibt es nur im Finale (WDSF Rules E.8.6).
// Finale, das die Mehrheit der Kreuze öffnet („Großes Finale“). Leer, wenn nach
// der erwarteten Zahl erst noch eine Zwischenrunde käme.
QString zielfinale(const Turnier &t, const Phase &p, const Regelwerk &regeln, int erwartet)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    for (const Uebergang &u : p.weiter) {
        if (!b.ablauf || (u.wenn.gewaehlt.bis >= 0 && erwartet > u.wenn.gewaehlt.bis))
            continue;
        for (const Ziel &z : u.ziele)
            if (z.feld == "gewaehlte") {
                const Phase *ziel = b.ablauf->phase(z.ziel);
                return ziel && ziel->typ == Phasentyp::Platzierung ? anzeigeRundenname(q(ziel->name)) : QString();
            }
    }
    return QString();
}

// Plätze einer Endrunde hinter einer anderen (Kleines Finale): „um die Plätze 6 bis 8“, sonst leer.
QString umPlaetze(const Turnier &t, int ri)
{
    if (!videoNachrangig(t, ri))
        return QString();
    const std::vector<int> &hier = t.runden[static_cast<std::size_t>(ri)].startnummern;
    std::size_t davor = 0, doppelt = 0; // doppelt: Sieger des Kleinen Finales, der im Großen mittanzt (TAF „5 + 1“)
    std::string phase = t.runden[static_cast<std::size_t>(ri)].plaetze.anschliessendAn;
    for (std::size_t schritte = 0; !phase.empty() && schritte < t.runden.size(); ++schritte) {
        std::string weiter;
        for (std::size_t i = 0; i < t.runden.size(); ++i)
            if (phaseDerRunde(t, static_cast<int>(i)) == phase) {
                davor += t.runden[i].startnummern.size();
                for (int nr : t.runden[i].startnummern)
                    doppelt += std::find(hier.begin(), hier.end(), nr) != hier.end();
                weiter = t.runden[i].plaetze.anschliessendAn;
            }
        phase = weiter;
    }
    const std::size_t n = hier.size() - std::min(doppelt, hier.size());
    if (davor == 0 || n == 0)
        return QString();
    return n == 1 ? tr("um Platz %1").arg(davor + 1) : tr("um die Plätze %1 bis %2").arg(davor + 1).arg(davor + n);
}

// Nach einer K.-o.-Runde treten in der Endrunde und im Kleinen Finale zwei gegeneinander an. Gelost wird dort nicht,
// die Paarung sind die beiden Antretenden; leer, wenn es keine solche Runde ist.
std::vector<int> finalbattle(const Turnier &t, int ri)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (!istPlatzierungsrunde(r) || r.startnummern.size() != 2
        || std::none_of(t.runden.begin(), t.runden.begin() + ri, [](const Runde &x) { return x.begegnungen; }))
        return {};
    std::vector<int> da = antretendePaare(r);
    return da.size() == 2 ? da : std::vector<int>();
}

// „A gegen B“ für die beiden aus finalbattle().
QString gegenText(const Veranstaltung &v, const Turnier &t, const std::vector<int> &paarung)
{
    QStringList namen;
    for (int nr : paarung) {
        const Starter *x = starterMitNummer(v, t, nr);
        namen << (x ? q(anzeigename(*x)) : tr("Startnummer %1").arg(nr));
    }
    return tr("%1 gegen %2").arg(namen.at(0), namen.at(1));
}

// Hat die Setzliste `nr` keinen Gegner gegeben? Fällt er später aus oder ist er gesperrt, ist das kein Freilos.
bool hatFreilos(const Runde &r, int nr)
{
    const auto &gruppen = (r.voll ? *r.voll : r).auslosung.gruppen; // die öffentliche Fassung streicht Gesperrte
    return !gruppen.empty()
        && std::find(gruppen.front().begin(), gruppen.front().end(), std::vector<int>{nr}) != gruppen.front().end();
}

// Ein Vortrag mit absoluter Wertung (WDSF-Formation)? Dann sind die Summen
// zwischen den Auftritten vergleichbar.
bool vortragMitPunkten(const Turnier &t, const Runde &r)
{
    return r.einzelvortrag && istAjsRunde(r) && istPlatzierungsrunde(r) && effektiveTaenze(t, r).size() == 1;
}

// Höchste Summe der Auftritte vor `startnummer`: was zu schlagen ist. Leer beim ersten.
QString bisherigeFuehrung(const Turnier &t, const Runde &r, int startnummer)
{
    if (!vortragMitPunkten(t, r))
        return QString();
    const std::vector<int> folge = startfolge(t, r);
    const auto bis = std::find(folge.begin(), folge.end(), startnummer);
    const AjsAuswertung e = ajsZwischenstand(t, r, 1);
    if (!e.auswertbar || e.art != AjsErgebnisart::Punkte || bis == folge.end())
        return QString();
    for (std::size_t i : e.rangfolge) {
        const AjsPaarergebnis &p = e.paare[i];
        if (!p.letzter && !p.disqualifiziert && std::find(folge.begin(), bis, p.startnummer) != bis)
            return tr("Bisherige Führung: %1").arg(anzeigeZahl(ajsPunkteText(p.gesamt)));
    }
    return QString();
}

// Wertungsrichter einer offenen Platzwertung in der Folge, in der sie zeigen
// (erst die unteren Plätze, G I 18.4): Spalte in den Wertungen und Kennung.
std::vector<std::pair<std::size_t, QString>> offeneWertung(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    const std::vector<int> &wr = effektiveWertungsrichter(t, r);
    std::vector<int> folge;
    for (const Wrgruppe &gruppe : r.wrGruppen)
        folge.insert(folge.end(), gruppe.wertungsrichterIds.begin(), gruppe.wertungsrichterIds.end());
    if (folge.size() != wr.size())
        folge = wr;
    std::vector<std::pair<std::size_t, QString>> aus;
    for (int id : folge)
        if (const auto it = std::find(wr.begin(), wr.end(), id); it != wr.end()) {
            const Wertungsrichter *x = findeWertungsrichter(v, id);
            aus.emplace_back(static_cast<std::size_t>(it - wr.begin()), x && !x->kennung.empty() ? q(x->kennung) : QString::number(aus.size() + 1));
        }
    return aus;
}

// Zweite Zeile der Bauchbinde: Rolle, Verein, Land. Ist sie zu breit, entfällt der Verein.
void setzeUntertitel(Videoszene &s, const QString &rolle, const QString &verein)
{
    const QString land = flaggentext(s.flagge);
    s.untertitel = verbinde(verbinde(rolle, verein), land);
    if (const QString ohne = verbinde(rolle, land); !verein.isEmpty() && !ohne.isEmpty())
        s.untertitelKurz = {ohne};
}

// Kopf der Punktetafel: wer, woher, der wievielte Auftritt.
Videoszene punktekopf(const Veranstaltung &v, const Turnier &t, const Runde &r, const Starter &st, const Videowahl &w)
{
    Videoszene s;
    s.form = Videoform::Punkte;
    s.kennung = QString::number(w.startnummer);
    s.titel = q(anzeigename(st));
    s.titelKurz = kurzfassungen(st);
    setzeHerkunft(s, st.verein, t);
    s.untertitel = verbinde(vereinVon(st), flaggentext(s.flagge));
    s.oberzeile = verbinde(lage(v, t, w.runde, w.startnummer), umPlaetze(t, w.runde));
    if (r.einzelvortrag) {
        const std::vector<int> folge = startfolge(t, r);
        if (const auto it = std::find(folge.begin(), folge.end(), w.startnummer); it != folge.end())
            s.oberzeile = verbinde(s.oberzeile, starterText(v, t, tr("Paar %1 von %2")).arg(it - folge.begin() + 1).arg(folge.size()));
        s.oberzeile = verbinde(s.oberzeile, bisherigeFuehrung(t, r, w.startnummer));
    }
    return s;
}

// Die ersten `w.seite` Felder sind offen, der Rest bleibt verdeckt.
Videoszene verdecke(Videoszene s, const Videowahl &w)
{
    s.seiten = static_cast<int>(s.zeilen.size()) + 1;
    if (w.seite < 0 || w.seite >= s.seiten)
        return leereSzene(tr("Diesen Schritt gibt es nicht."));
    for (qsizetype i = w.seite; i < s.zeilen.size(); ++i) {
        s.zeilen[i].rechts.clear();
        s.zeilen[i].rechtsUnten.clear();
        s.zeilen[i].rang = 0;
    }
    return s;
}

// Dieselben Werte einzeln für eigene Vorlagen; was verdeckt ist, bleibt auch hier leer.
// `kategorien`: so viele Zeilen am Anfang sind Kategorien (0 = Plätze der Wertungsrichter).
Videoszene mitEinzelwerten(Videoszene s, qsizetype kategorien)
{
    if (kategorien <= 0 || s.zeilen.size() < kategorien + 2)
        return s;
    for (qsizetype i = 0; i < kategorien; ++i) {
        s.felder.insert(QStringLiteral("komponente%1").arg(i + 1), s.zeilen.at(i).links);
        s.felder.insert(QStringLiteral("punkte%1").arg(i + 1), s.zeilen.at(i).rechts);
    }
    const auto setze = [&s](const QString &name, const Videozeile &z) {
        s.felder.insert(name + QStringLiteral("Wort"), z.mitte);
        s.felder.insert(name, z.rechts);
    };
    setze(QStringLiteral("platz"), s.zeilen.last());
    setze(QStringLiteral("gesamt"), s.zeilen.at(s.zeilen.size() - 2));
    return s;
}

// Offene Platzwertung einer Formation (G I 18): je Wertungsrichter sein Platz, dann der Platz.
Videoszene platzszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const Starter *st = starterMitNummer(v, t, w.startnummer);
    const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), w.startnummer);
    if (!st || it == r.startnummern.end())
        return leereSzene(tr("Keine Startnummer dieser Runde gewählt."));
    const auto i = static_cast<std::size_t>(it - r.startnummern.begin());
    if (disqualifiziert(r, w.startnummer))
        return leereSzene(tr("Diese Startnummer hat keinen Platz."));
    const std::vector<int> &wertung = r.wertungen[0].at(i);
    if (wertung.empty() || std::any_of(wertung.begin(), wertung.end(), [](int x) { return x <= 0; }))
        return leereSzene(tr("Startnummer %1: Die Wertungsrichter haben noch nicht alle gewertet.").arg(w.startnummer));
    // Die Wertung wird im Saal offen gezeigt, sobald sie für eine Formation da ist;
    // den Platz gibt es erst, wenn das ganze Finale gewertet ist.
    const bool steht = videoWertungSteht(t, w.runde);
    const Gesamtergebnis g = steht ? gesamtergebnisImTurnier(t) : Gesamtergebnis();
    const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &x) { return x.startnummer == w.startnummer; });
    if (steht && z != g.zeilen.end() && z->letzteRunde == w.runde && z->status == Ergebnisstatus::Disqualifiziert && !z->platz.ohnePlatz())
        return leereSzene(tr("Für diese Startnummer wird keine Wertung gezeigt."));
    if (steht && (z == g.zeilen.end() || z->letzteRunde != w.runde || z->status == Ergebnisstatus::Disqualifiziert || z->platz.ohnePlatz()))
        return leereSzene(tr("Diese Startnummer hat keinen Platz."));
    Videoszene s = punktekopf(v, t, r, *st, w);
    for (const auto &[spalte, kennung] : offeneWertung(v, t, r)) {
        Videozeile feld;
        feld.links = kennung;
        feld.mitte = tr("Wertungsrichter %1").arg(kennung);
        feld.rechts = QString::number(wertung.at(spalte));
        s.zeilen << feld;
    }
    Videozeile platz;
    platz.mitte = tr("Platz");
    if (steht) {
        platz.rechts = q(platzText(z->platz));
        platz.rang = z->platz.von;
    }
    s.zeilen << platz;
    if (!steht && w.seite >= s.zeilen.size())
        return leereSzene(tr("Den Platz gibt es erst, wenn dieses Finale vollständig gewertet ist."));
    s = verdecke(s, w);
    if (!steht)
        --s.seiten;
    return s;
}

void haengeAn(Videoszene &s, const QString &kurz, const QString &name, const QString &wert)
{
    Videozeile z;
    z.links = kurz;
    z.mitte = name;
    z.rechts = wert;
    s.zeilen << z;
}

// AJS 24: Mittel der Wertungsrichter je Komponente und der Platz in diesem Tanz unter den schon
// gewerteten Paaren, gerechnet nach dem Skatingsystem. Keine Punktsumme.
Videoszene mitKomponenten(Videoszene s, const Runde &r, const AjsAuswertung &e, const AjsTanzergebnis &te, const Videowahl &w)
{
    const std::vector<AjsSpalte> spalten = ajsSpalten(r.ajs, w.tanz);
    for (std::size_t i = 0; i < te.komponenten.size() && i < spalten.size(); ++i)
        haengeAn(s, q(spalten[i].kuerzel), q(spalten[i].name), anzeigeZahl(ajsPunkteText(te.komponenten[i].ergebnis)));
    haengeAn(s, QString(), tr("Platz"), anzeigeZahl(ajsTanzText(e, te)));
    const auto im = std::count_if(e.paare.begin(), e.paare.end(), [&w](const AjsPaarergebnis &x) { return !x.taenze[static_cast<std::size_t>(w.tanz)].komponenten.empty(); });
    s.zeilen.last().rechtsUnten = tr("von %1").arg(im);
    s.zeilen.last().rang = te.tanzplatz == 1 ? 1 : kNeutralerPlatz; // Medaillen gibt es erst im Endergebnis
    return verdecke(s, w);
}

// Punkte je Kategorie, dazu Summe und Platz in diesem Tanz.
Videoszene mitKategorien(Videoszene s, const Turnier &t, const Runde &r, const AjsAuswertung &e, const AjsPaarergebnis &p, const Videowahl &w)
{
    const AjsTanzergebnis &te = p.taenze[static_cast<std::size_t>(w.tanz)];
    for (std::size_t i = 0; i < te.komponenten.size(); ++i) {
        const AjsKomponentenergebnis &k = te.komponenten[i];
        const AjsKomponentenregel &regel = r.ajs.regeln.komponenten[i];
        haengeAn(s, q(k.kuerzel), q(regel.name), anzeigeZahl(ajsPunkteText(ajsGewichtet(k.ergebnis, regel.gewicht))));
    }
    const qsizetype kategorien = s.zeilen.size();
    if (kAjsAbzugSichtbar && te.abzug > 0)
        haengeAn(s, QString(), tr("Abzug"), QStringLiteral("−") + anzeigeZahl(ajsPunkteText(te.abzug)));
    // Summe und Platz gelten für diesen Tanz allein; den Stand über alle Tänze zeigt der Zwischenstand.
    const std::map<int, Platzbereich> plaetze = ajsPlaetzeImTanz(t, r, w.tanz);
    const auto hier = plaetze.find(w.startnummer);
    const Platzbereich platz = hier == plaetze.end() ? p.platz : hier->second;
    haengeAn(s, QString(), tr("Gesamt"), anzeigeZahl(ajsPunkteText(te.summe)));
    haengeAn(s, QString(), tr("Platz"), q(platzText(platz)));
    const auto im = std::count_if(e.paare.begin(), e.paare.end(), [&plaetze](const AjsPaarergebnis &x) { return plaetze.contains(x.startnummer); });
    s.zeilen.last().rechtsUnten = tr("von %1").arg(im);
    // Nur der erste Platz in Gold: Medaillen gibt es erst am Ende, und mit mehreren Tänzen nicht für einen davon.
    const bool ende = e.vollstaendig && effektiveTaenze(t, r).size() == 1;
    s.zeilen.last().rang = ende || platz.von == 1 ? platz.von : kNeutralerPlatz;
    s = mitEinzelwerten(verdecke(s, w), kategorien);
    if (kAjsAbzugSichtbar && te.abzug > 0 && kategorien < s.zeilen.size() && !s.zeilen.at(kategorien).rechts.isEmpty()) {
        s.felder.insert(QStringLiteral("abzugWort"), s.zeilen.at(kategorien).mitte);
        s.felder.insert(QStringLiteral("abzug"), s.zeilen.at(kategorien).rechts);
    }
    return s;
}

Videoszene punkteszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    if (videoOffenePlaetze(r))
        return platzszene(v, t, r, w);
    if (!istAjsRunde(r))
        return leereSzene(tr("Kiss and Cry gibt es nur in Runden mit absoluter Wertung (AJS)."));
    if (!istPlatzierungsrunde(r))
        return leereSzene(tr("Punkte dürfen nur in der Endrunde gezeigt werden (WDSF Rules E.8.6)."));
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    if (!gueltig(taenze, w.tanz))
        return leereSzene(tr("Kein Tanz gewählt."));
    const Starter *st = starterMitNummer(v, t, w.startnummer);
    if (!st || std::find(r.startnummern.begin(), r.startnummern.end(), w.startnummer) == r.startnummern.end())
        return leereSzene(tr("Keine Startnummer dieser Runde gewählt."));
    const AjsAuswertung e = ajsZwischenstand(t, r, w.tanz + 1);
    const AjsPaarergebnis *p = e.auswertbar ? ajsPaar(e, w.startnummer) : nullptr;
    const QString tanz = anzeigeTanz(taenze[static_cast<std::size_t>(w.tanz)]);
    if (!p)
        return leereSzene(tr("Startnummer %1: Die Wertungen bis einschließlich %2 sind noch nicht vollständig.").arg(w.startnummer).arg(tanz));
    if (p->letzter || (p->gewertetBis >= 0 && w.tanz >= p->gewertetBis))
        return leereSzene(tr("Startnummer %1 hat in diesem Tanz keine Wertung.").arg(w.startnummer));

    Videoszene s = punktekopf(v, t, r, *st, w);
    if (!r.einzelvortrag)
        s.oberzeile = verbinde(s.oberzeile, taenze.size() > 1 ? tr("%1, Tanz %2 von %3").arg(tanz).arg(w.tanz + 1).arg(taenze.size()) : tanz);
    if (e.art == AjsErgebnisart::Plaetze)
        return mitKomponenten(s, r, e, p->taenze[static_cast<std::size_t>(w.tanz)], w);
    return mitKategorien(s, t, r, e, *p, w);
}

// Bis zum letzten Tanz sind Medaillenfarben zu früh: nur die Führung in Gold.
int rangBisher(int platz, bool ende)
{
    return ende || platz == 1 ? platz : kNeutralerPlatz;
}

// Zeile im Tanz `ti` nach AJS 24: Mittel je Komponente.
Videozeile komponentenzeile(Videoszene &s, const Veranstaltung &v, const Turnier &t, const AjsAuswertung &e, const AjsPaarergebnis &p, std::size_t ti)
{
    Videozeile z = zeileFuer(starterMitNummer(v, t, p.startnummer), t, s);
    if (z.mitte.isEmpty())
        z.mitte = tr("Startnummer %1").arg(p.startnummer);
    const AjsTanzergebnis &te = p.taenze[ti];
    if (te.komponenten.empty()) { // nicht mehr am Start
        z.links = QStringLiteral("–");
        z.rang = kOhnePlatz;
        z.rechts = p.disqualifiziert ? tr("ohne Platz") : tr("ohne Wertung");
        z.rechtsUnten.clear();
        return z;
    }
    z.links = anzeigeZahl(ajsTanzText(e, te));
    z.rang = te.tanzplatz == 1 ? 1 : kNeutralerPlatz;
    for (const AjsKomponentenergebnis &k : te.komponenten)
        z.werte << anzeigeZahl(ajsPunkteText(k.ergebnis));
    return z;
}

// AJS 24: Mittel je Komponente, gereiht nach dem Platz in diesem Tanz; Spalten in `s`.
QList<Videozeile> komponentenListe(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e, int tanz)
{
    const auto ti = static_cast<std::size_t>(tanz);
    for (const AjsSpalte &k : ajsSpalten(r.ajs, tanz))
        s.spalten << q(k.kuerzel);
    s.summenspalte = false;
    std::vector<std::size_t> folge = e.rangfolge;
    std::stable_sort(folge.begin(), folge.end(), [&](std::size_t a, std::size_t b) {
        const AjsTanzergebnis &x = e.paare[a].taenze[ti], &y = e.paare[b].taenze[ti];
        return x.komponenten.empty() != y.komponenten.empty() ? y.komponenten.empty() : x.tanzplatz < y.tanzplatz;
    });
    QList<Videozeile> alle;
    for (std::size_t i : folge)
        alle << komponentenzeile(s, v, t, e, e.paare[i], ti);
    return alle;
}

// Gewichtete Punkte je Kategorie, ab dem zweiten Tanz die Summe des Tanzes, dann Gesamt.
QStringList kategorienwerte(const Runde &r, const AjsPaarergebnis &p, std::size_t ti, bool abzug)
{
    const AjsTanzergebnis &te = p.taenze[ti];
    QStringList werte;
    for (std::size_t k = 0; k < te.komponenten.size(); ++k)
        werte << anzeigeZahl(ajsPunkteText(ajsGewichtet(te.komponenten[k].ergebnis, r.ajs.regeln.komponenten[k].gewicht)));
    if (abzug)
        werte << (te.abzug > 0 ? QStringLiteral("−") + anzeigeZahl(ajsPunkteText(te.abzug)) : QStringLiteral("–"));
    if (ti > 0)
        werte << anzeigeZahl(ajsPunkteText(te.summe));
    werte << anzeigeZahl(ajsPunkteText(p.gesamt));
    return werte;
}

// Je Startendem die Kategorien eines Tanzes, dann Gesamt; Spalten in `s`.
QList<Videozeile> kategorienListe(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e, int tanz)
{
    if (e.art == AjsErgebnisart::Plaetze)
        return komponentenListe(s, v, t, r, e, tanz);
    const auto ti = static_cast<std::size_t>(tanz);
    for (const AjsKomponentenregel &k : r.ajs.regeln.komponenten)
        s.spalten << q(k.kuerzel);
    const bool abzug = kAjsAbzugSichtbar && std::any_of(e.paare.begin(), e.paare.end(), [ti](const AjsPaarergebnis &p) { return p.taenze[ti].abzug > 0; });
    if (abzug)
        s.spalten << tr("Abzug");
    if (tanz > 0)
        s.spalten << tr("Tanz");
    s.spalten << tr("Gesamt");
    s.summenspalte = true;
    const bool ende = e.vollstaendig && ti + 1 >= effektiveTaenze(t, r).size();
    QList<Videozeile> alle;
    for (std::size_t i : e.rangfolge) {
        const AjsPaarergebnis &p = e.paare[i];
        Videozeile z = zeileFuer(v, t, p.startnummer, s);
        if (z.mitte.isEmpty())
            z.mitte = tr("Startnummer %1").arg(p.startnummer);
        z.links = p.disqualifiziert ? QStringLiteral("–") : q(platzText(p.platz));
        z.rang = p.disqualifiziert ? kOhnePlatz : rangBisher(p.platz.von, ende);
        if (p.taenze[ti].komponenten.empty()) { // nicht mehr am Start
            z.rechts = p.disqualifiziert ? tr("ohne Platz") : tr("ohne Wertung");
            z.rechtsUnten.clear();
        } else {
            z.werte = kategorienwerte(r, p, ti, abzug);
        }
        if (r.einzelvortrag && z.flagge.startsWith(QLatin1String("land/")))
            z.kuerzel = flaggentext(z.flagge);
        alle << z;
    }
    return alle;
}

// Je Startendem der Platz und die Punkte in einem einzelnen Tanz, ohne die Kategorien dahinter.
// AJS 24 kennt je Tanz nur den Platz, dort bleibt die Liste ohne Zahlen.
QList<Videozeile> tanzpunkteListe(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e, int tanz)
{
    if (e.art == AjsErgebnisart::Plaetze) {
        QList<Videozeile> alle = kategorienListe(s, v, t, r, e, tanz);
        s.spalten.clear();
        for (Videozeile &z : alle)
            z.werte.clear();
        return alle;
    }
    s.spalten << tr("Punkte");
    s.summenspalte = false;
    const std::map<int, Platzbereich> plaetze = ajsPlaetzeImTanz(t, r, tanz);
    const bool ende = e.vollstaendig && effektiveTaenze(t, r).size() == 1; // Platz in einem von mehreren Tänzen: keine Medaillen
    std::vector<const AjsPaarergebnis *> folge;
    for (std::size_t i : e.rangfolge)
        folge.push_back(&e.paare[i]);
    const auto von = [&](const AjsPaarergebnis *p) {
        const auto it = plaetze.find(p->startnummer);
        return it == plaetze.end() ? kOhnePlatz : it->second.von;
    };
    std::stable_sort(folge.begin(), folge.end(), [&](const AjsPaarergebnis *a, const AjsPaarergebnis *b) {
        if ((von(a) == kOhnePlatz) != (von(b) == kOhnePlatz))
            return von(b) == kOhnePlatz;
        return von(a) != von(b) ? von(a) < von(b) : a->startnummer < b->startnummer;
    });
    QList<Videozeile> alle;
    for (const AjsPaarergebnis *p : folge) {
        Videozeile z = zeileFuer(v, t, p->startnummer, s);
        if (z.mitte.isEmpty())
            z.mitte = tr("Startnummer %1").arg(p->startnummer);
        if (const auto it = plaetze.find(p->startnummer); it != plaetze.end()) {
            z.links = q(platzText(it->second));
            z.rang = rangBisher(it->second.von, ende);
            z.werte << anzeigeZahl(ajsPunkteText(p->taenze[static_cast<std::size_t>(tanz)].summe));
        } else { // disqualifiziert oder nicht mehr am Start
            z.links = QStringLiteral("–");
            z.rang = kOhnePlatz;
            z.rechts = p->disqualifiziert ? tr("ohne Platz") : tr("ohne Wertung");
            z.rechtsUnten.clear();
        }
        alle << z;
    }
    return alle;
}

// „TQ Technical Quality · MM …“ unter die Liste; nur wenn sie auf eine Seite passt.
void setzeLegende(Videoszene &s, const Runde &r)
{
    if (s.seiten > 1 || s.zeilen.size() >= kVideoZeilenJeSeite)
        return; // darunter ist kein Platz mehr
    QStringList teile;
    for (const AjsKomponentenregel &k : r.ajs.regeln.komponenten)
        teile << q(k.kuerzel) + QLatin1Char(' ') + q(k.name);
    s.legende = teile.join(QStringLiteral("  ·  "));
}

// Mehr als fünf Tänze: jede Seite zweimal, erst die vordere, dann die hintere
// Hälfte der Tänze, dafür mit ausgeschriebenen Namen und lesbaren Zahlen.
struct Tanzteil {
    std::size_t von = 0, bis = 0;
    bool geteilt = false;
    std::size_t alle = 0; // so viele Tänze stecken in der Summe
    QString text() const { return QCoreApplication::translate("tz", "Tanz %1 bis %2").arg(von + 1).arg(bis); }
};

// Ohne Tanzspalten im Layout (`w.tanzspalten`) zeigten beide Hälften dasselbe: dann ungeteilt.
Tanzteil setzeTanzspalten(Videoszene &s, const std::vector<std::string> &taenze, const Videowahl &w)
{
    const std::size_t n = taenze.size(), haelfte = (n + 1) / 2;
    Tanzteil t{0, n, n > 5 && w.tanzspalten, n};
    if (t.geteilt)
        (w.seite % 2 == 1 ? t.von : t.bis) = haelfte;
    setzeSpalten(s, {taenze.begin() + static_cast<std::ptrdiff_t>(t.von), taenze.begin() + static_cast<std::ptrdiff_t>(t.bis)});
    return t;
}

// Neben fünf Tänzen steht die Summe aller: Der Spaltenkopf sagt, wie vieler. Umbrechen darf er nur
// vor der Zahl („Summe aus“ „10 Tänzen“), die übrigen Leerzeichen sind geschützt.
void beschrifteSumme(Videoszene &s, const Tanzteil &t)
{
    if (!t.geteilt || !s.summenspalte)
        return;
    const QChar fest(QChar::Nbsp);
    const QString zahl = QString::number(t.alle);
    QString kopf = tr("%1 aus %2 Tänzen").arg(s.spalten.last(), zahl);
    s.spalten.last() = kopf.replace(QLatin1Char(' '), fest).replace(fest + zahl, QLatin1Char(' ') + zahl);
}

// Wie setzeSeite; `alle` trägt die Werte aller Tänze und die Summe.
bool setzeTanzseite(Videoszene &s, QList<Videozeile> alle, const Tanzteil &t, int seite)
{
    if (!t.geteilt)
        return setzeSeite(s, alle, seite);
    const auto von = static_cast<qsizetype>(t.von), n = static_cast<qsizetype>(t.bis - t.von);
    for (Videozeile &z : alle)
        if (z.werte.size() > von + n)
            z.werte = z.werte.sliced(von, n) + QStringList{z.werte.last()};
    const bool ok = setzeSeite(s, alle, seite / 2);
    s.seiten *= 2;
    return ok;
}

QString datumText(const Veranstaltung &v)
{
    const QLocale de = anzeigeLocale();
    const QDate von = QDate::fromString(q(v.datumVon), Qt::ISODate);
    const QDate bis = QDate::fromString(q(v.datumBis), Qt::ISODate);
    if (!von.isValid())
        return QString();
    if (!bis.isValid() || bis == von)
        return de.toString(von, datumsmuster(QStringLiteral("d. MMMM yyyy")));
    return de.toString(von, von.year() != bis.year()  ? datumsmuster(QStringLiteral("d. MMMM yyyy"))
                            : von.month() != bis.month() ? datumsmuster(QStringLiteral("d. MMMM"))
                                                         : datumsmuster(QStringLiteral("d.")))
        + (aktiveSprache() == Oberflaechensprache::Englisch ? QStringLiteral(" – ") : QStringLiteral(" bis ")) + de.toString(bis, datumsmuster(QStringLiteral("d. MMMM yyyy")));
}

// Fläche des gewählten Turniers; ohne Turnier oder ohne Block dort die erste.
const Programmflaeche *flaecheZu(const Programm &p, const Veranstaltung &v, int turnier)
{
    if (gueltig(v.turniere, turnier)) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(turnier)];
        for (const Programmflaeche &f : p.flaechen)
            if (std::any_of(f.punkte.begin(), f.punkte.end(), [&](const Programmpunkt &x) { return x.turnierId == t.id; }))
                return &f;
        for (const Programmflaeche &f : p.flaechen)
            if (f.flaecheId == t.flaecheId)
                return &f;
    }
    return p.flaechen.empty() ? nullptr : &p.flaechen.front();
}

QString uhrzeitAus(const std::string &iso) { return q(iso.substr(std::min<std::size_t>(11, iso.size()), 5)); }

// Name des Turniers im Programmpunkt, sonst leer.
QString turnierImPunkt(const Veranstaltung &v, const Programmpunkt &x)
{
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
    return t == v.turniere.end() ? QString() : videoKlassenName(v, *t); // R4-TV-1: gemeinsam getanzt beide Klassen
}

Videoszene naechsterPunkt(const Veranstaltung &v, const Programmflaeche &f, const QString &wo)
{
    const auto x = std::find_if(f.punkte.begin(), f.punkte.end(),
                                [](const Programmpunkt &y) { return y.stand == Prognosezeit::Stand::Kommt; });
    if (x == f.punkte.end())
        return leereSzene(tr("Im Zeitplan kommt auf dieser Fläche nichts mehr."));
    const QString name = turnierImPunkt(v, *x);
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    s.kennung = uhrzeitAus(x->start);
    s.titel = name.isEmpty() ? q(x->text) : name;
    s.untertitel = verbinde(verbinde(tr("Als Nächstes"), name.isEmpty() ? QString() : q(x->text)), wo);
    return s;
}

Videoszene zeitplanliste(const Veranstaltung &v, const Programmflaeche &f, const QString &wo, int seite)
{
    QList<Videozeile> alle;
    for (const Programmpunkt &x : f.punkte) {
        if (x.stand == Prognosezeit::Stand::Beendet)
            continue;
        Videozeile z;
        const bool laeuft = x.stand == Prognosezeit::Stand::Laeuft;
        z.links = laeuft ? tr("Jetzt") : uhrzeitAus(x.start);
        z.mitte = turnierImPunkt(v, x);
        z.rechts = z.mitte.isEmpty() ? QString() : q(x.text);
        if (z.mitte.isEmpty())
            z.mitte = q(x.text);
        alle.append(z);
    }
    if (alle.isEmpty())
        return leereSzene(tr("Im Zeitplan kommt auf dieser Fläche nichts mehr."));
    Videoszene s;
    s.form = Videoform::Liste;
    s.titel = tr("Zeitplan");
    if (!setzeSeite(s, alle, seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.untertitel = verbinde(wo, seitenText(s, seite));
    return s;
}

Videoszene zeitplanSzene(const Veranstaltung &v, const Videowahl &w)
{
    const QDateTime jetzt = w.jetzt.isValid() ? w.jetzt : QDateTime::currentDateTime();
    const std::string zeit = jetzt.toString(Qt::ISODate).left(19).toStdString();
    const Programm p = berechneProgramm(v, programmtag(v, zeit), zeit, aktiveSprache() == Oberflaechensprache::Englisch);
    const Programmflaeche *f = flaecheZu(p, v, w.turnier);
    if (!f)
        return leereSzene(tr("Der Zeitplan ist noch nicht veröffentlicht."));
    // Fläche nur nennen, wenn es mehrere gibt; ein anderer Tag gehört immer dazu.
    QString wo = p.flaechen.size() > 1 && !f->name.empty() ? tr("Fläche %1").arg(q(f->name)) : QString();
    if (!p.prognose && p.tag != zeit.substr(0, 10))
        wo = verbinde(wo, anzeigeLocale().toString(QDate::fromString(q(p.tag), Qt::ISODate), datumsmuster(QStringLiteral("dddd, d. MMMM"))));
    return w.bild == Videobild::AlsNaechstes ? naechsterPunkt(v, *f, wo) : zeitplanliste(v, *f, wo, w.seite);
}

} // namespace

QString videobildName(Videobild b)
{
    switch (b) {
    case Videobild::Nichts: return tr("Nichts");
    case Videobild::Tanz: return tr("Tanz");
    case Videobild::Paar: return tr("Paar");
    case Videobild::Offizieller: return tr("Offizielle");
    case Videobild::Einteilung: return tr("Einteilung");
    case Videobild::Qualifizierte: return tr("Qualifizierte");
    case Videobild::Ausgeschiedene: return tr("Ausgeschiedene");
    case Videobild::Ergebnis: return tr("Ergebnis");
    case Videobild::Wertung: return tr("Wertung");
    case Videobild::Siegerehrung: return tr("Siegerehrung");
    case Videobild::Pause: return tr("Pause");
    case Videobild::Infotext: return tr("Infotext");
    case Videobild::Uhr: return tr("Uhr");
    case Videobild::Eroeffnung: return tr("Eröffnung");
    case Videobild::Wertungsgericht: return tr("Wertungsgericht");
    case Videobild::Zwischenstand: return tr("Zwischenstand");
    case Videobild::Podest: return tr("Podest");
    case Videobild::Zeitplan: return tr("Zeitplan");
    case Videobild::KissAndCry: return tr("Kiss and Cry");
    case Videobild::Tanzpunkte: return tr("Ergebnis nach Tanz");
    case Videobild::AlsNaechstes: return tr("Als Nächstes");
    }
    return QString();
}

QString videoRundenName(const Veranstaltung &v, const Turnier &t, int runde)
{
    if (gueltig(t.runden, runde)) {
        const Runde &r = t.runden[static_cast<std::size_t>(runde)];
        if (r.bezeichnung.empty() && istPlatzierungsrunde(r) && r.feldAus.runde >= 0 && r.feldAus.liste == Feldliste::Uebrige)
            return tr("Kleines Finale");
    }
    return anzeigeRunde(v, t, runde);
}

bool videoDurchgaenge(const Runde &r)
{
    return istPlatzierungsrunde(r) && !r.partner.empty();
}

int videoGruppen(const Turnier &t, const Runde &r)
{
    int n = 1;
    if (videoDurchgaenge(r)) { // auch mit gesperrtem Starter zählen wie gelost
        for (const auto &tanz : (r.voll ? *r.voll : r).partner)
            for (const Partnerzuteilung &p : tanz)
                n = std::max(n, p.gruppe);
    } else if (!hatSolotaenze(t, r)) { // Finale mit Solotänzen: eine Liste je Tanz
        for (const auto &g : r.auslosung.gruppen)
            n = std::max(n, static_cast<int>(g.size()));
    }
    return n;
}

bool videoNachrangig(const Turnier &t, int runde)
{
    return gueltig(t.runden, runde) && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(runde)])
        && !t.runden[static_cast<std::size_t>(runde)].plaetze.anschliessendAn.empty();
}

bool videoOffenePlaetze(const Runde &r)
{
    return r.einzelvortrag && erfassungsart(r) == Erfassungsart::Plaetze && r.wertungen.size() == 1;
}

bool videoWertungSteht(const Turnier &t, int runde)
{
    return endergebnisSteht(t) || (videoNachrangig(t, runde) && werteRunde(t, t.runden[static_cast<std::size_t>(runde)]).auswertbar);
}

bool videoIstEndstand(const Veranstaltung &v, const Videowahl &w)
{
    if (w.bild != Videobild::Zwischenstand || !gueltig(v.turniere, w.turnier))
        return false;
    const Turnier &t = v.turniere[static_cast<std::size_t>(w.turnier)];
    if (!gueltig(t.runden, w.runde))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(w.runde)];
    return r.einzelvortrag && istPlatzierungsrunde(r) && werteRunde(t, r).auswertbar;
}

QString videoStarterName(const Veranstaltung &v, const Turnier &t, int startnummer)
{
    const Starter *s = starterMitNummer(v, t, startnummer);
    return s ? q(anzeigename(*s)) : QString();
}

QString videoKlassenName(const Veranstaltung &v, const Turnier &t)
{
    const std::vector<const Turnier *> partner = partnerturniere(v, t);
    if (partner.empty())
        return videoTurnierName(t);
    // Unterscheiden sich nur Startgruppe oder Klasse: „Hauptgruppe C / B Standard“, sonst die Namen hintereinander.
    Turnier zusammen = t;
    for (auto feld : {&Turnier::startgruppe, &Turnier::startklasse}) {
        const auto anders = feld == &Turnier::startgruppe ? &Turnier::startklasse : &Turnier::startgruppe;
        std::vector<std::string> werte{t.*feld};
        bool passt = t.titel.empty();
        for (const Turnier *p : partner) {
            passt = passt && p->titel.empty() && p->*anders == t.*anders && p->turnierart == t.turnierart && artzusatz(*p) == artzusatz(t);
            if (std::find(werte.begin(), werte.end(), p->*feld) == werte.end())
                werte.push_back(p->*feld);
        }
        if (!passt || werte.size() < 2)
            continue;
        zusammen.*feld = werte.front();
        for (std::size_t i = 1; i < werte.size(); ++i)
            zusammen.*feld += " / " + werte[i];
        return videoTurnierName(zusammen);
    }
    QStringList namen{videoTurnierName(t)};
    for (const Turnier *p : partner)
        namen << videoTurnierName(*p);
    namen.removeDuplicates();
    return namen.join(QStringLiteral(" / "));
}

QString videoTurnierName(const Turnier &t)
{
    if (!t.titel.empty())
        return anzeigeBezeichnung(q(t.titel));
    QStringList teile;
    const std::string art = artzusatz(t), turnierart = artImNamen(t);
    for (const std::string *x : {&art, &t.startgruppe, &t.startklasse, &turnierart})
        if (!x->empty())
            teile << q(*x);
    return anzeigeBezeichnung(teile.join(QLatin1Char(' ')));
}

namespace {
const Turnier &getanzt(const Veranstaltung &v, const Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t);
    return f ? *f : t;
}
} // namespace

bool videoErgebnisSteht(const Veranstaltung &v, const Turnier &t)
{
    return endergebnisSteht(getanzt(v, t));
}

bool videoStichrundeOffen(const Veranstaltung &v, const Turnier &t) { return stichrundeUmPlatzEinsOffen(getanzt(v, t)); }

namespace {
Videoszene baueSzene(const Veranstaltung &v, const Videowahl &w);
}

// Dazu, was eigene Vorlagen brauchen: welche Einblendung es ist und Platzhalter,
// die nicht in jeder Szene stehen.
QString videoRundeTanz(const Veranstaltung &v, const Turnier &t, int runde, int tanz)
{
    if (!gueltig(t.runden, runde))
        return {};
    const QString name = videoRundenName(v, t, runde);
    const auto n = effektiveTaenze(t, t.runden[static_cast<std::size_t>(runde)]).size();
    return n > 1 ? verbinde(name, tr("Tanz %1 von %2").arg(tanz + 1).arg(n)) : name;
}

bool videoEnglisch(const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF; }

namespace {

// Land am Ende der Ortsangabe: „Stuttgart, Germany“, „Stuttgart (GER)“, „Stuttgart GER“.
struct Ortsangabe {
    QString ort, land; // Kürzel; leer, wenn keins dabeisteht
};

Ortsangabe zerlegeOrt(const QString &text)
{
    static const QRegularExpression mitZeichen(QStringLiteral("^(.*\\S)\\s*(?:[,/|(]|\\s[-–])\\s*([^,/|()]+?)\\s*\\)?$"));
    static const QRegularExpression mitKuerzel(QStringLiteral("^(.*\\S)\\s+([A-Z]{3})$"));
    const QString ganz = text.trimmed();
    for (const QRegularExpression *muster : {&mitZeichen, &mitKuerzel})
        if (const QRegularExpressionMatch m = muster->match(ganz); m.hasMatch() && m.capturedView(2).size() > 2)
            if (const QString land = laenderkennung(m.captured(2).toStdString()); !land.isEmpty())
                return {m.captured(1), land};
    return {ganz, ganz.size() > 3 ? laenderkennung(ganz.toStdString()) : QString()}; // „Luxemburg“ ist beides
}

// Runde und Tanz nur, wo die Einblendung selbst davon abhängt: Sonst gälte ein
// Bild als neu, bloß weil im Steuerfenster eine andere Runde gewählt ist.
void setzeRundenfelder(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Videowahl &w, const QString &disziplin)
{
    const bool jeTanz = s.bild == Videobild::Tanz || s.bild == Videobild::KissAndCry || s.bild == Videobild::Tanzpunkte;
    const bool jeRunde = jeTanz || s.bild == Videobild::Einteilung || s.bild == Videobild::Qualifizierte
        || s.bild == Videobild::Ausgeschiedene || s.bild == Videobild::Wertungsgericht;
    if (!jeRunde || !gueltig(t.runden, w.runde))
        return;
    const Runde &r = t.runden[static_cast<std::size_t>(w.runde)];
    const QString runde = videoRundenName(v, t, w.runde);
    s.felder.insert(QStringLiteral("runde"), runde);
    if (s.form == Videoform::Nummern) { // „Standard / Vorrunde“, dahinter, was die Unterzeile sonst noch sagt
        const QString vorn = verbinde(videoKlassenName(v, t), runde);
        s.felder.insert(QStringLiteral("disziplinRunde"),
                        (disziplin.isEmpty() ? QString() : disziplin + QStringLiteral(" / ")) + runde + (s.untertitel.startsWith(vorn) ? s.untertitel.sliced(vorn.size()) : QString()));
    }
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    if (jeTanz && gueltig(taenze, w.tanz))
        s.felder.insert(QStringLiteral("tanz"), anzeigeTanz(taenze[static_cast<std::size_t>(w.tanz)]));
    if (s.bild == Videobild::Tanzpunkte && s.felder.contains(QStringLiteral("tanz")))
        s.felder.insert(QStringLiteral("disziplinTitel"), s.felder.value(QStringLiteral("tanz")));
    if (s.bild == Videobild::Tanz) // beim Einzelvortrag ist die Runde schon der Titel
        s.felder.insert(QStringLiteral("rundeTanz"), r.einzelvortrag ? videoKlassenName(v, t) : videoRundeTanz(v, t, w.runde, w.tanz));
}

// Felder, die vom gewählten Turnier abhängen; `land` steht in der Ortsangabe.
void setzeTurnierfelder(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Videowahl &w, QString land)
{
    // Ergebnisse gelten je Turnier, ein Paar läuft unter seiner Klasse, alles Übrige unter allen.
    const bool jeTurnier = w.bild == Videobild::Ergebnis || w.bild == Videobild::Podest || w.bild == Videobild::Siegerehrung || w.bild == Videobild::Wertung;
    const bool jePaar = w.startnummer > 0 && (w.bild == Videobild::Paar || w.bild == Videobild::KissAndCry);
    s.felder.insert(QStringLiteral("turnier"), jePaar      ? videoTurnierName(turnierDesPaars(v, t, w.startnummer))
                                               : jeTurnier ? videoTurnierName(t)
                                                           : videoKlassenName(v, t));
    const QString disziplin = anzeigeBezeichnung(q(t.turnierart));
    // Land des Austragungsorts: das der Ortsangabe, sonst das des Ausrichters oder Veranstalters.
    for (const Verein *x : {&v.ausrichter, &v.veranstalter})
        if (land.isEmpty())
            land = nationVon(flaggeFuer(*x, t));
    if (!land.isEmpty())
        s.felder.insert(QStringLiteral("ortNation"), land);
    setzeRundenfelder(s, v, t, w, disziplin);
    if (!disziplin.isEmpty()) // Kopf der WDSF-Listen: „Latin / Cha Cha Cha“, sonst die Überschrift statt des Tanzes
        s.felder.insert(QStringLiteral("disziplinTitel"), disziplin + QStringLiteral(" / ") + s.felder.value(QStringLiteral("disziplinTitel")));
}

Videoszene baueInSprache(const Veranstaltung &v, const Videowahl &w)
{
    Videoszene s = baueSzene(v, w);
    if (s.form == Videoform::Leer)
        return s;
    s.bild = videoIstEndstand(v, w) ? Videobild::Wertung : w.bild; // dort steht dann die Wertung
    s.felder.insert(QStringLiteral("veranstaltung"), q(v.titel));
    s.felder.insert(QStringLiteral("disziplinTitel"), s.titel);
    // Das Land hat neben dem Ort ein eigenes Feld und steht darum nicht auch noch hinter der Stadt.
    const Ortsangabe wo = zerlegeOrt(q(v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort));
    s.felder.insert(QStringLiteral("ort"), wo.ort);
    if (const QString nation = nationVon(s.flagge); !nation.isEmpty())
        s.felder.insert(QStringLiteral("nation"), nation);
    if (w.startnummer > 0 && (s.bild == Videobild::Paar || s.bild == Videobild::KissAndCry))
        s.felder.insert(QStringLiteral("startnummer"), QString::number(w.startnummer));
    if (gueltig(v.turniere, w.turnier))
        setzeTurnierfelder(s, v, v.turniere[static_cast<std::size_t>(w.turnier)], w, wo.land);
    return s;
}

} // namespace

Videoszene baueVideoszene(const Veranstaltung &alle, const Videowahl &w)
{
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    const bool englisch = gueltig(v.turniere, w.turnier) && videoEnglisch(v.turniere[static_cast<std::size_t>(w.turnier)])
        && aktiveSprache() != Oberflaechensprache::Englisch;
    if (!englisch)
        return baueInSprache(v, w);
    Videoszene s;
    {
        const Englischbereich bereich;
        s = baueInSprache(v, w);
    }
    if (s.form == Videoform::Leer || !s.herkunftHinweis.isEmpty()) { // das liest der Bediener
        const Videoszene hier = baueInSprache(v, w);
        s.hinweis = hier.hinweis;
        s.herkunftHinweis = hier.herkunftHinweis;
    }
    return s;
}

namespace {

// Die Runde mit ihren ersten Tänzen, in der öffentlichen Fassung samt der vollen Runde dahinter (kern/paarsperre.h).
struct Teilrunde {
    Runde voll, runde;
    Teilrunde(const Runde &r, const std::vector<std::string> &taenze, std::size_t anzahl)
        : runde(r)
    {
        const auto kuerze = [&](Runde &x) {
            x.taenze.assign(taenze.begin(), taenze.begin() + static_cast<std::ptrdiff_t>(anzahl));
            x.wertungen.resize(anzahl);
            std::erase_if(x.ausfaelle, [&](const Rundenausfall &a) { return a.abTanz >= static_cast<int>(anzahl); });
        };
        kuerze(runde);
        if (r.voll) {
            voll = *r.voll;
            kuerze(voll);
            runde.voll = &voll;
        }
    }
    Teilrunde(const Teilrunde &) = delete;
    Teilrunde &operator=(const Teilrunde &) = delete;
};

// Skatingsystem: die Plätze im gewählten Tanz. Wertungen einzelner Wertungsrichter
// stehen nicht darin, bei geschlossener Wertung dürfen sie nicht gezeigt werden (WDSF Rules E.8.6).
Videoszene tanzergebnis(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    if (!gueltig(taenze, w.tanz))
        return leereSzene(tr("Kein Tanz gewählt."));
    if (taenze.size() == 1)
        return leereSzene(tr("Diese Endrunde hat nur einen Tanz; dafür „Wertung“ wählen."));
    const auto ti = static_cast<std::size_t>(w.tanz);
    const QString tanz = anzeigeTanz(taenze[ti]);
    // Gerechnet wie im Zwischenstand: mit den Tänzen bis hierher.
    Endrundenauswertung e;
    if (ti < r.wertungen.size()) {
        const Teilrunde halb(r, taenze, ti + 1);
        const Runde &teil = halb.runde;
        e = werteEndrundeImTurnier(t, teil);
    }
    if (!e.auswertbar || ti >= e.ergebnis.tanzplaetze.size())
        return leereSzene(w.tanz == 0 ? tr("%1 ist noch nicht für alle vollständig gewertet.").arg(tanz)
                                      : tr("%1 oder ein Tanz davor ist noch nicht für alle vollständig gewertet.").arg(tanz));
    const std::vector<double> &plaetze = e.ergebnis.tanzplaetze[ti];
    std::vector<std::size_t> folge = endrundenAnzeigefolge(t, r, e.ergebnis.plaetze); // ohne Paare, die nie auf der Fläche standen
    std::stable_sort(folge.begin(), folge.end(), [&](std::size_t a, std::size_t b) {
        return plaetze[a] != plaetze[b] ? plaetze[a] < plaetze[b] : r.startnummern[a] < r.startnummern[b];
    });
    Videoszene s;
    QList<Videozeile> alle;
    for (std::size_t i : folge) {
        const int nr = r.startnummern[i];
        Videozeile z = zeileFuer(v, t, nr, s);
        if (z.mitte.isEmpty())
            z.mitte = tr("Startnummer %1").arg(nr);
        Platzbereich platz; // leer = ohne Platz
        if (!disqualifiziert(r, nr)) {
            // Geteilte Plätze stehen als Mittel darin: 1,5 bei zwei Paaren heißt 1.–2.
            const auto gleich = std::count(plaetze.begin(), plaetze.end(), plaetze[i]);
            platz.von = static_cast<int>(std::lround(plaetze[i] - static_cast<double>(gleich - 1) / 2));
            platz.bis = platz.von + static_cast<int>(gleich) - 1;
        }
        z.links = platz.ohnePlatz() ? QStringLiteral("–") : q(platzText(platz));
        z.rang = platz.ohnePlatz() ? kOhnePlatz : rangBisher(platz.von, false); // Platz in einem Tanz, nie das Endergebnis
        if (platz.ohnePlatz())
            z.rechtsUnten = tr("ohne Platz");
        alle << z;
    }
    ohnePlatzNachUnten(alle);
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Ergebnis %1, Tanz %2 von %3").arg(tanz).arg(w.tanz + 1).arg(taenze.size());
    s.untertitel = verbinde(verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), umPlaetze(t, w.runde)), seitenText(s, w.seite));
    return s;
}

Videoszene pauseszene(const Veranstaltung &v, const Videowahl &w)
{
    Videoszene s;
    s.form = Videoform::Tafel;
    s.titel = tr("Pause");
    if (w.pauseBis.isValid())
        s.hervorgehoben = pauseVorbei(w.pauseBis, w.jetzt.isValid() ? w.jetzt.time() : QTime::currentTime())
            ? tr("Gleich geht es weiter")
            : tr("Weiter um %1 Uhr").arg(w.pauseBis.toString(QStringLiteral("HH:mm")));
    if (const QString mit = w.pauseMit.trimmed(); mit.isEmpty())
        s.untertitel = q(v.titel);
    else
        s.untertitel = w.pauseBis.isValid() ? tr("mit %1").arg(mit) : tr("Weiter mit %1").arg(mit);
    return s;
}

Videoszene eroeffnungsszene(const Veranstaltung &v, const Videowahl &w)
{
    if (v.titel.empty())
        return leereSzene(tr("Die Veranstaltung hat keinen Titel."));
    Videoszene s;
    s.form = Videoform::Tafel;
    s.titel = q(v.titel);
    if (gueltig(v.turniere, w.turnier))
        s.hervorgehoben = videoKlassenName(v, v.turniere[static_cast<std::size_t>(w.turnier)]);
    s.untertitel = verbinde(q(v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort), datumText(v));
    return s;
}

Videoszene infotextszene(const Videowahl &w)
{
    const QString a = w.text1.trimmed();
    const QString b = w.text2.trimmed();
    if (a.isEmpty() && b.isEmpty())
        return leereSzene(tr("Infotext: Beide Zeilen sind leer."));
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    s.titel = a.isEmpty() ? b : a;
    s.untertitel = a.isEmpty() ? QString() : b;
    return s;
}

// Bilder, die kein Turnier brauchen; ohne Wert, wenn `w.bild` eines braucht.
std::optional<Videoszene> freieSzene(const Veranstaltung &v, const Videowahl &w)
{
    Videoszene s;
    switch (w.bild) {
    case Videobild::Nichts:
        return s;
    case Videobild::Pause:
        return pauseszene(v, w);
    case Videobild::Uhr:
        s.form = Videoform::Uhr;
        s.titel = QTime::currentTime().toString(QStringLiteral("HH:mm"));
        return s;
    case Videobild::Eroeffnung:
        return eroeffnungsszene(v, w);
    case Videobild::Infotext:
        return infotextszene(w);
    case Videobild::Zeitplan:
    case Videobild::AlsNaechstes:
        return zeitplanSzene(v, w);
    default:
        return std::nullopt;
    }
}

// Formation: was zu hören ist und wer es einstudiert hat.
void setzeMusikUndTraining(Videoszene &s, const Starter &st)
{
    // Zu breit: lieber ein Teil weniger als „…“, zuerst der Trainer, dann die Musik.
    // Neben einem Logo steht immer nur die Musik, damit nicht jede Formation etwas anderes zeigt.
    const QString musik = st.musikthema.empty() ? QString() : tr("Musik: %1").arg(q(st.musikthema));
    const QString training = st.trainer.empty() ? QString() : tr("Training: %1").arg(q(st.trainer));
    QStringList fassungen{verbinde(verbinde(s.untertitel, musik), training), verbinde(s.untertitel, musik), s.untertitel};
    s.untertitelOhneLogo = !musik.isEmpty() && !training.isEmpty();
    fassungen << s.untertitelKurz;
    fassungen.removeDuplicates();
    s.untertitel = fassungen.takeFirst();
    s.untertitelKurz = fassungen;
}

// Jack & Jill: mit wem im gewählten Tanz getanzt wird. Im Finale tanzt jeder mit jedem, dann wird keiner genannt.
void setzePartner(Videoszene &s, const Veranstaltung &v, const Runde &r, const Videowahl &w)
{
    if (r.partner.empty())
        return;
    const auto &paarungen = r.partner[static_cast<std::size_t>(gueltig(r.partner, w.tanz) ? w.tanz : 0)];
    const auto seine = [&](const Partnerzuteilung &p) { return p.startnummer == w.startnummer; };
    const auto erste = std::find_if(paarungen.begin(), paarungen.end(), seine);
    const bool wechselt = videoDurchgaenge(r) && std::count_if(paarungen.begin(), paarungen.end(), seine) > 1;
    if (erste != paarungen.end() && !wechselt) {
        const QString mit = partnerText(v, w.turnier, erste->partner);
        s.untertitelKurz = QStringList{mit};
        s.untertitel = verbinde(mit, s.untertitel);
    }
}

// Einzelvorträge (Formation): der Wievielte tritt auf, in der gelosten Folge.
void setzeAuftritt(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const std::vector<int> folge = startfolge(t, r);
    if (const auto it = std::find(folge.begin(), folge.end(), w.startnummer); it != folge.end())
        s.oberzeile = verbinde(s.oberzeile, starterText(v, t, tr("Paar %1 von %2")).arg(it - folge.begin() + 1).arg(folge.size()));
    s.oberzeile = verbinde(s.oberzeile, bisherigeFuehrung(t, r, w.startnummer));
}

Videoszene paarszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    const Starter *st = w.startnummer > 0 ? starterMitNummer(v, t, w.startnummer) : nullptr;
    if (!st)
        return leereSzene(starterAbweichend(v, t) ? tr("Keine Startnummer gewählt.") : tr("Kein Paar gewählt."));
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    s.kennung = QString::number(w.startnummer);
    s.titel = q(anzeigename(*st));
    s.titelKurz = kurzfassungen(*st);
    setzeHerkunft(s, st->verein, t);
    setzeUntertitel(s, QString(), vereinVon(*st));
    if (st->art == StarterArt::Team)
        setzeMusikUndTraining(s, *st);
    const Runde *r = gueltig(t.runden, w.runde) ? &t.runden[static_cast<std::size_t>(w.runde)] : nullptr;
    if (r)
        setzePartner(s, v, *r, w);
    s.oberzeile = lage(v, t, w.runde, w.startnummer);
    if (r && r->einzelvortrag)
        setzeAuftritt(s, v, t, *r, w);
    return s;
}

Videoszene offiziellenszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    Videoszene s;
    if (w.offizieller > 0) {
        const Funktionaer *f = findeFunktionaer(v, w.offizieller);
        if (!f)
            return leereSzene(tr("Kein Offizieller gewählt."));
        s.form = Videoform::Bauchbinde;
        s.titel = q(f->name);
        const Verein verein = mitHerkunft(v, f->verein);
        setzeHerkunft(s, verein, t);
        setzeUntertitel(s, rolleVon(t, *f), vereinsname(verein, s.flagge));
        return s;
    }
    if (w.offizieller < 0) {
        const Wertungsrichter *wr = findeWertungsrichter(v, -w.offizieller);
        if (!wr)
            return leereSzene(tr("Kein Wertungsrichter gewählt."));
        s.form = Videoform::Bauchbinde;
        s.titel = q(wr->name);
        const Verein verein = mitHerkunft(v, wr->verein);
        setzeHerkunft(s, verein, t);
        // Ohne den Buchstaben: Der sagt nur in der Liste des Wertungsgerichts etwas.
        setzeUntertitel(s, tr("Wertungsgericht", "Aufgabe einer Person"), vereinsname(verein, s.flagge));
        return s;
    }
    return leereSzene(tr("Kein Offizieller gewählt."));
}

Videoszene wertungsgerichtsszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    Videoszene s;
    const std::vector<int> &wr = gueltig(t.runden, w.runde)
        ? effektiveWertungsrichter(t, t.runden[static_cast<std::size_t>(w.runde)])
        : t.wertungsrichterIds;
    QList<Videozeile> alle;
    for (int id : wr) {
        const Wertungsrichter *x = findeWertungsrichter(v, id);
        if (!x)
            continue;
        Videozeile z;
        z.links = q(x->kennung);
        z.mitte = q(x->name);
        const Verein verein = mitHerkunft(v, x->verein);
        z.flagge = flaggeFuer(verein, t);
        z.rechts = vereinsname(verein, z.flagge);
        z.rechtsUnten = flaggentext(z.flagge);
        z.nation = nationVon(z.flagge);
        if (z.rechts.isEmpty())
            std::swap(z.rechts, z.rechtsUnten);
        if (s.herkunftHinweis.isEmpty())
            s.herkunftHinweis = unbekannteHerkunft(verein, t);
        alle.append(z);
    }
    if (alle.isEmpty())
        return leereSzene(tr("Dem Turnier sind keine Wertungsrichter zugeteilt."));
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Wertungsgericht");
    s.untertitel = verbinde(lage(v, t, w.runde), seitenText(s, w.seite));
    return s;
}

// Die eingestuften Paare einer Sichtung mit ihrer Klasse, nach Startnummern.
Videoszene sichtungsliste(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    const AjsAuswertung e = werteAjsRunde(t, t.runden.back());
    if (!videoErgebnisSteht(v, t) || !e.auswertbar)
        return leereSzene(tr("Das Ergebnis steht erst nach der vollständigen und fehlerfreien Auswertung "
                             "der Endrunde."));
    Videoszene s;
    QList<Videozeile> alle;
    for (const AjsPaarergebnis &p : e.paare) {
        if (p.letzter || p.klasse.empty())
            continue;
        Videozeile z = zeileFuer(v, t, p.startnummer, s);
        if (z.mitte.isEmpty())
            z.mitte = tr("Startnummer %1").arg(p.startnummer);
        z.links = z.nummer;
        z.rechtsUnten = z.rechts;
        z.rechts = anzeigeBezeichnung(q(p.klasse));
        alle.append(z);
    }
    std::stable_sort(alle.begin(), alle.end(), [](const Videozeile &x, const Videozeile &y) { return x.nummer.toInt() < y.nummer.toInt(); });
    s.form = Videoform::Liste;
    if (alle.isEmpty() || !setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Ergebnis der Sichtung");
    s.untertitel = verbinde(videoTurnierName(t), seitenText(s, w.seite));
    return s;
}

// Sichtung (TAF): Das Ergebnis ist die Klasse, es gibt weder Plätze noch Sieger. Die Stufenwerte sind intern.
// Ohne Wert: Das Bild sieht aus wie bei jedem anderen Turnier.
std::optional<Videoszene> sichtungsszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    if (w.bild == Videobild::Ergebnis)
        return sichtungsliste(v, t, w);
    for (Videobild b : {Videobild::Podest, Videobild::Siegerehrung, Videobild::Wertung, Videobild::Zwischenstand, Videobild::Tanzpunkte, Videobild::KissAndCry})
        if (w.bild == b)
            return leereSzene(tr("Eine Sichtung vergibt keine Plätze; dafür „Ergebnis“ wählen."));
    return std::nullopt;
}

// Was gegen Ergebnis, Podest und Siegerehrung spricht; leer = nichts.
QString ergebnissperre(const Veranstaltung &v, const Turnier &t, const Turnier &getanzt, Videobild bild)
{
    // Die Liste nennt auch die Ausgeschiedenen; ihr Platz kommt aus den Kreuzen, ihr Fehlen aus dem alten Feld.
    if (bild == Videobild::Ergebnis)
        for (int ri = 0; ri + 1 < static_cast<int>(getanzt.runden.size()); ++ri)
            if (const std::string warnung = folgefeldWarnung(getanzt, ri, regelnDesTurniers(v, getanzt)); !warnung.empty())
                return tr("Ergebnis wird geprüft. %1").arg(q(warnung));
    if (videoStichrundeOffen(v, t))
        return tr("Eine Stichrunde ist noch nicht ausgewertet.");
    if (!videoErgebnisSteht(v, t))
        return tr("Das Ergebnis steht erst nach der vollständigen und fehlerfreien Auswertung "
                  "der Endrunde.");
    return QString();
}

Videoszene siegerehrungsszene(const Veranstaltung &v, const Turnier &t, const Turnierendstand &stand, const Videowahl &w)
{
    const Gesamtergebnis &g = stand.ergebnis;
    if (!gueltig(g.zeilen, w.platz))
        return leereSzene(tr("Kein Platz gewählt."));
    const Ergebniszeile &z = g.zeilen[static_cast<std::size_t>(w.platz)];
    const bool abweichend = starterAbweichend(v, t);
    if (z.status == Ergebnisstatus::Disqualifiziert && !z.platz.ohnePlatz())
        return leereSzene(abweichend ? tr("Diese Startnummer gehört nicht zur Siegerehrung.") : tr("Dieses Paar gehört nicht zur Siegerehrung."));
    if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz())
        return leereSzene(abweichend ? tr("Diese Startnummer hat keinen Platz.") : tr("Dieses Paar hat keinen Platz."));
    const Starter *st = starterMitNummer(v, *stand.getanzt, z.startnummer);
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    s.kennung = q(platzText(z.platz));
    s.rang = z.platz.von;
    s.sieger = z.platz.von == 1; // auch bei geteiltem ersten Platz
    s.titel = st ? q(anzeigename(*st)) : tr("Startnummer %1").arg(z.startnummer);
    s.titelKurz = st ? kurzfassungen(*st) : QStringList();
    if (st)
        setzeHerkunft(s, st->verein, t);
    // Wofür, steht über dem Balken; darunter, woher das Paar kommt.
    s.oberzeile = verbinde(s.sieger ? tr("Sieger") : QString(), videoTurnierName(t));
    if (st)
        setzeUntertitel(s, QString(), vereinVon(*st));
    return s;
}

Videoszene podestszene(const Veranstaltung &v, const Turnier &t, const Turnierendstand &stand)
{
    const Turnier &getanzt = *stand.getanzt;
    Videoszene s;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen) {
        if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz() || z.platz.von > 3)
            continue;
        const Starter *st = starterMitNummer(v, getanzt, z.startnummer);
        Videozeile zeile = zeileFuer(v, getanzt, z.startnummer, s);
        setzePlatz(zeile, z);
        if (!st)
            zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
        s.zeilen.append(zeile);
    }
    if (s.zeilen.size() > 4)
        return leereSzene(tr("Mehr als vier auf den ersten drei Plätzen; dafür „Ergebnis“ wählen."));
    s.form = Videoform::Podest;
    s.titel = tr("Siegerehrung");
    s.untertitel = videoTurnierName(t);
    return s;
}

Videoszene ergebnisliste(const Veranstaltung &v, const Turnier &t, const Turnierendstand &stand, const Videowahl &w)
{
    const Turnier &getanzt = *stand.getanzt;
    Videoszene s;
    QList<Videozeile> alle;
    int endrunde = 0;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen) {
        const Starter *st = starterMitNummer(v, getanzt, z.startnummer);
        Videozeile zeile = zeileFuer(v, getanzt, z.startnummer, s);
        setzePlatz(zeile, z);
        if (!st)
            zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
        alle.append(zeile);
        if (gehoertZurSiegerehrung(stand, z) && zeile.rang != kOhnePlatz) // auch Platz 3 aus der Battle davor
            ++endrunde;
    }
    ohnePlatzNachUnten(alle);
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite, endrunde))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Ergebnis");
    s.untertitel = verbinde(videoTurnierName(t), seitenText(s, w.seite));
    return s;
}

// Ergebnis, Podest und Siegerehrung.
Videoszene ergebnisszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    // Gemeinsam getanzte Turniere: jedes mit seinen Paaren und Plätzen (TSO F I 7.1.10).
    const Turnierendstand stand = endstandDesTurniers(v, t);
    if (const QString sperre = ergebnissperre(v, t, *stand.getanzt, w.bild); !sperre.isEmpty())
        return leereSzene(sperre);
    if (stand.ergebnis.zeilen.empty())
        return leereSzene(tr("Das Gesamtergebnis ist leer."));
    if (w.bild == Videobild::Siegerehrung)
        return siegerehrungsszene(v, t, stand, w);
    return w.bild == Videobild::Podest ? podestszene(v, t, stand) : ergebnisliste(v, t, stand, w);
}

// Nach einem Tanz der Endrunde: Plätze oder Punkte aller, die ihn getanzt haben.
Videoszene tanzpunkteszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    if (!istAjsRunde(r) && erfassungsart(r) == Erfassungsart::Plaetze)
        return tanzergebnis(v, t, r, w);
    if (!istAjsRunde(r) || !istPlatzierungsrunde(r))
        return leereSzene(tr("Ein Ergebnis nach jedem Tanz gibt es nur in Endrunden."));
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    if (!gueltig(taenze, w.tanz))
        return leereSzene(tr("Kein Tanz gewählt."));
    const auto ti = static_cast<std::size_t>(w.tanz);
    const AjsAuswertung e = ajsZwischenstand(t, r, w.tanz + 1);
    if (!e.auswertbar || !e.vollstaendig)
        return leereSzene(tr("%1 ist noch nicht für alle vollständig gewertet.").arg(anzeigeTanz(taenze[ti])));
    Videoszene s;
    QList<Videozeile> alle = tanzpunkteListe(s, v, t, r, e, w.tanz);
    ohnePlatzNachUnten(alle);
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    const QString rname = videoRundenName(v, t, w.runde);
    s.titel = r.einzelvortrag ? tr("Punkte %1").arg(rname)
        : e.art == AjsErgebnisart::Plaetze && taenze.size() > 1
            ? tr("Ergebnis %1, Tanz %2 von %3").arg(anzeigeTanz(taenze[ti])).arg(w.tanz + 1).arg(taenze.size())
        : taenze.size() > 1 ? tr("Punkte %1, Tanz %2 von %3").arg(anzeigeTanz(taenze[ti])).arg(w.tanz + 1).arg(taenze.size())
                                : tr("Punkte %1").arg(anzeigeTanz(taenze[ti]));
    s.untertitel = verbinde(verbinde(videoKlassenName(v, t), rname), seitenText(s, w.seite));
    return s;
}

// Ein Vortrag je Starter (Formation): der Stand nach den bisherigen Auftritten.
Videoszene vortragsstand(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const AjsAuswertung e = ajsZwischenstand(t, r, 1);
    if (!e.auswertbar)
        return leereSzene(tr("In dieser Runde ist noch keine Wertung vollständig."));
    Videoszene s;
    QList<Videozeile> alle = kategorienListe(s, v, t, r, e, 0);
    // Wer eben getanzt hat, ist hervorgehoben. Medaillenfarben gibt es
    // erst am Ende: Der Platz kann mit jedem Auftritt noch sinken.
    int zuletzt = 0;
    for (int nr : startfolge(t, r))
        if (ajsPaar(e, nr))
            zuletzt = nr;
    for (std::size_t i = 0; i < e.rangfolge.size(); ++i) {
        Videozeile &z = alle[static_cast<qsizetype>(i)];
        z.hervor = e.paare[e.rangfolge[i]].startnummer == zuletzt;
        if (z.rang > 0)
            z.rang = kNeutralerPlatz;
    }
    ohnePlatzNachUnten(alle);
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = starterText(v, t, tr("Stand nach %1 von %2 Paaren")).arg(e.paare.size()).arg(r.startnummern.size());
    s.untertitel = verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), seitenText(s, w.seite));
    setzeLegende(s, r);
    return s;
}

// Zeile im Zwischenstand einer absoluten Wertung.
Videozeile punktestandzeile(Videoszene &s, const Veranstaltung &v, const Turnier &t, const AjsAuswertung &e, const AjsPaarergebnis &p)
{
    Videozeile z = zeileFuer(v, t, p.startnummer, s);
    if (z.mitte.isEmpty())
        z.mitte = tr("Startnummer %1").arg(p.startnummer);
    z.links = p.disqualifiziert ? QStringLiteral("–") : q(platzText(p.platz));
    z.rang = p.disqualifiziert ? kOhnePlatz : rangBisher(p.platz.von, false);
    if (p.disqualifiziert) {
        z.rechts = tr("ohne Platz");
        z.rechtsUnten.clear();
    } else {
        z.werte = ajsWerte(e, p, s.summenspalte);
    }
    return z;
}

// Stand der absoluten Wertung `e` nach den ersten `k` Tänzen.
Videoszene punktestandNach(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w, const AjsAuswertung &e, std::size_t k)
{
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    Videoszene s;
    const Tanzteil teil = setzeTanzspalten(s, {taenze.begin(), taenze.begin() + static_cast<std::ptrdiff_t>(k)}, w);
    if (s.summenspalte && e.art == AjsErgebnisart::Punkte)
        s.spalten.last() = tr("Gesamt");
    beschrifteSumme(s, teil);
    QList<Videozeile> alle;
    for (std::size_t i : e.rangfolge)
        alle << punktestandzeile(s, v, t, e, e.paare[i]);
    s.form = Videoform::Liste;
    if (!setzeTanzseite(s, alle, teil, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Zwischenstand nach Tanz %1 von %2").arg(k).arg(taenze.size());
    s.untertitel = verbinde(verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), teil.geteilt ? tr("Punkte in %1").arg(teil.text()) : tr("Punkte je Tanz")), seitenText(s, w.seite));
    return s;
}

// Zwischenstand einer Endrunde mit absoluter Wertung: nach den Tänzen, die für alle gewertet sind.
Videoszene punktestand(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    if (werteAjsRunde(t, r).auswertbar)
        return leereSzene(tr("Alle Tänze sind gewertet; dafür „Wertung“ wählen."));
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    if (r.einzelvortrag && taenze.size() == 1)
        return vortragsstand(v, t, r, w);
    for (std::size_t k = taenze.size() - 1; !taenze.empty() && k > 0; --k)
        if (const AjsAuswertung e = ajsZwischenstand(t, r, static_cast<int>(k)); e.auswertbar && e.vollstaendig)
            return punktestandNach(v, t, r, w, e, k);
    return leereSzene(tr("Noch kein Tanz dieser Endrunde ist vollständig gewertet."));
}

// Zeile im Zwischenstand nach dem Skatingsystem, `i` ist die Stelle im Starterfeld.
Videozeile skatingstandzeile(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Runde &r, const Endrundenauswertung &e, std::size_t i)
{
    const int nr = r.startnummern[i];
    Videozeile z = zeileFuer(v, t, nr, s);
    z.links = QString::number(nr);
    if (z.mitte.isEmpty())
        z.mitte = tr("Startnummer %1").arg(nr);
    if (disqualifiziert(r, nr)) {
        z.rang = kOhnePlatz;
        z.rechts = tr("ohne Platz");
        z.rechtsUnten.clear();
    } else {
        for (const std::vector<double> &tanz : e.ergebnis.tanzplaetze)
            z.werte << zahl(tanz[i]);
        if (s.summenspalte)
            z.werte << zahl(e.ergebnis.plaetze[i].summe);
    }
    return z;
}

// Stand nach dem Skatingsystem nach den ersten `k` Tänzen, gewertet in `e`.
Videoszene skatingstandNach(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w, const Endrundenauswertung &e, std::size_t k)
{
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    Videoszene s;
    const Tanzteil spalten = setzeTanzspalten(s, {taenze.begin(), taenze.begin() + static_cast<std::ptrdiff_t>(k)}, w);
    beschrifteSumme(s, spalten);
    std::vector<std::size_t> folge = endrundenAnzeigefolge(t, r, e.ergebnis.plaetze);
    std::stable_sort(folge.begin(), folge.end(), [&](std::size_t a, std::size_t b) {
        return e.ergebnis.plaetze[a].summe != e.ergebnis.plaetze[b].summe
            ? e.ergebnis.plaetze[a].summe < e.ergebnis.plaetze[b].summe
            : r.startnummern[a] < r.startnummern[b];
    });
    QList<Videozeile> alle;
    for (std::size_t i : folge)
        alle.append(skatingstandzeile(s, v, t, r, e, i));
    ohnePlatzNachUnten(alle);
    s.form = Videoform::Liste;
    if (!setzeTanzseite(s, alle, spalten, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Zwischenstand nach Tanz %1 von %2").arg(k).arg(taenze.size());
    s.untertitel = verbinde(verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), spalten.geteilt ? tr("Plätze in %1").arg(spalten.text()) : tr("Plätze je Tanz")), seitenText(s, w.seite));
    return s;
}

Videoszene zwischenstandszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    if (istAjsRunde(r) && istPlatzierungsrunde(r))
        return punktestand(v, t, r, w);
    if (erfassungsart(r) != Erfassungsart::Plaetze)
        return leereSzene(tr("Einen Zwischenstand gibt es nur in Endrunden."));
    if (werteEndrundeImTurnier(t, r).vollstaendig)
        return leereSzene(tr("Alle Tänze sind gewertet; dafür „Wertung“ wählen."));
    // Dieselbe Rechnung wie am Ende, nur mit den Tänzen, die schon vollständig sind.
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    for (std::size_t k = std::min(taenze.size(), r.wertungen.size()); k > 0; --k) {
        if (k == taenze.size())
            continue;
        const Teilrunde halb(r, taenze, k);
        const Runde &teil = halb.runde;
        const Endrundenauswertung e = werteEndrundeImTurnier(t, teil);
        if (e.auswertbar)
            return skatingstandNach(v, t, r, w, e, k);
    }
    return leereSzene(tr("Noch kein Tanz dieser Endrunde ist vollständig gewertet."));
}

// Worum es in der Runde geht, für `n` antretende Paare; leer = nichts zu sagen. Formation (G I 17): Es entscheidet
// die Mehrheit der Kreuze, die Zahl zu vergebender Kreuze ist kein Ziel. „Ziel“ sonst, denn über den Schnitt
// entscheidet die Turnierleitung.
QString feldziel(const Veranstaltung &v, const Turnier &t, const Runde &r, int runde, int n)
{
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    if (const Phase *p = mehrheitsphase(t, runde, regeln); p && istAuswahlrunde(r)) {
        const QString ziel = zielfinale(t, *p, regeln, r.zuQualifizieren);
        return ziel.isEmpty() ? tr("Mehrheit der Kreuze entscheidet") : tr("Mehrheit der Kreuze: %1").arg(ziel);
    }
    if (const QString um = umPlaetze(t, runde); !um.isEmpty())
        return um;
    const Phase *ko = punkteschnittphase(t, runde, regeln);
    if (ko && ko->auswahl && std::any_of(ko->auswahl->parameter.begin(), ko->auswahl->parameter.end(),
                                         [](const auto &x) { return x.first == "turnierbaum"; }))
        return QString(); // K.-o.: Wie viele in den Turnierbaum kommen (Zweierpotenz), steht erst mit der Setzliste fest.
    if ((!r.einzelvortrag || kreuzphase(t, runde, regeln)) && istAuswahlrunde(r) && zielDerRunde(r) > 0 && zielDerRunde(r) < n)
        return tr("Ziel: %1 weiter").arg(zielDerRunde(r));
    return QString();
}

Videoszene tanzszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    if (!gueltig(taenze, w.tanz))
        return leereSzene(tr("Kein Tanz gewählt."));
    const QString rname = videoRundenName(v, t, w.runde);
    Videoszene s;
    s.form = Videoform::Bauchbinde;
    // Worum es geht: Fortschritt und Feld. Bei Einzelvorträgen gibt es keinen
    // Tanz zu nennen, dann trägt die Runde den Titel.
    s.titel = r.einzelvortrag ? rname : anzeigeTanz(taenze[static_cast<std::size_t>(w.tanz)]);
    s.untertitel = r.einzelvortrag ? videoKlassenName(v, t)
                                   : verbinde(verbinde(videoKlassenName(v, t), rname),
                                              tr("Tanz %1 von %2").arg(w.tanz + 1).arg(static_cast<int>(taenze.size())));
    if (const std::vector<int> battle = finalbattle(t, w.runde); !battle.empty()) { // wer gegen wen statt „2 Soli“
        const QString gegen = gegenText(v, t, battle);
        s.untertitelKurz = QStringList{verbinde(rname, gegen), gegen}; // eher ohne das Turnier als mit gekapptem Namen
        s.untertitel = verbinde(s.untertitel, gegen);
    } else if (const int n = static_cast<int>(antretendePaare(r).size()); n > 1) { // wie „Einteilung“
        s.untertitel = verbinde(s.untertitel, starterText(v, t, tr("%1 Paare").arg(n)));
        s.untertitel = verbinde(s.untertitel, feldziel(v, t, r, w.runde, n));
    }
    return s;
}

// Gehört die Zuteilung ins Bild? Mit `gruppe` nach den Nummern: Die öffentliche Fassung streicht leere Gruppen,
// `p.gruppe` zählt weiter wie gelost.
bool partnerImBild(const Partnerzuteilung &p, const std::vector<int> *gruppe, bool durchgang, int nr)
{
    if (gruppe)
        return p.gewertet && std::find(gruppe->begin(), gruppe->end(), p.startnummer) != gruppe->end();
    return !durchgang || p.gruppe == nr + 1;
}

// Jack & Jill: wer mit wem, je Tanz und Gruppe, im Finale je Durchgang.
Videoszene partnereinteilung(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const Rundenauslosung &a = r.auslosung;
    const int d = gueltig(r.partner, w.tanz) ? w.tanz : 0;
    const bool durchgang = videoDurchgaenge(r);
    const bool inGruppen = !durchgang && a.herkunft != Losherkunft::Keine && !a.gruppen.empty();
    const int durchgaenge = durchgang ? videoGruppen(t, r) : 0;
    if (durchgang && (w.gruppe < 0 || w.gruppe >= durchgaenge))
        return leereSzene(tr("Diesen Durchgang gibt es nicht."));
    if (inGruppen && !(gueltig(a.gruppen, d) && gueltig(a.gruppen[static_cast<std::size_t>(d)], w.gruppe)))
        return leereSzene(tr("Diese Gruppe gibt es nicht."));
    const std::vector<int> *gruppe = inGruppen ? &a.gruppen[static_cast<std::size_t>(d)][static_cast<std::size_t>(w.gruppe)] : nullptr;
    Videoszene s;
    QList<Videozeile> alle;
    for (const Partnerzuteilung &p : r.partner[static_cast<std::size_t>(d)]) {
        if (!partnerImBild(p, gruppe, durchgang, w.gruppe))
            continue;
        Videozeile z = zeileFuer(v, t, p.startnummer, s);
        z.links = QString::number(p.startnummer);
        if (z.mitte.isEmpty())
            z.mitte = tr("Startnummer %1").arg(p.startnummer);
        z.rechts = partnerText(v, w.turnier, p.partner);
        z.rechtsUnten.clear();
        alle.append(z);
    }
    if (alle.isEmpty())
        return leereSzene(tr("Die Gruppe ist leer."));
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    const QString tanz = gueltig(taenze, d) ? anzeigeTanz(taenze[static_cast<std::size_t>(d)]) : QString();
    s.titel = verbinde(tanz, inGruppen ? tr("Gruppe %1 von %2").arg(w.gruppe + 1).arg(static_cast<int>(a.gruppen[static_cast<std::size_t>(d)].size()))
                             : durchgang ? tr("Durchgang %1 von %2").arg(w.gruppe + 1).arg(durchgaenge)
                                         : tr("Paarungen"));
    s.untertitel = verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), seitenText(s, w.seite));
    return s;
}

// Ein Battle im Finale: wer gegen wen.
Videoszene battleszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w, const std::vector<int> &battle)
{
    Videoszene s;
    if (!setzeFeld(s, v, t, battle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    const QString tanz = gueltig(taenze, w.tanz) ? anzeigeTanz(taenze[static_cast<std::size_t>(w.tanz)]) : QString();
    s.titel = verbinde(tanz, videoRundenName(v, t, w.runde)); // „Battle um Platz 1“
    s.untertitel = videoKlassenName(v, t); // wer gegen wen, sagen die beiden Zeilen
    return s;
}

// Einzelvorträge: eine Liste in Auftrittsfolge statt „Gruppe 3 von 8“ mit je einer Zeile.
Videoszene startfolgeszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const std::vector<int> folge = startfolge(t, r);
    if (folge.empty())
        return leereSzene(tr("Für diese Runde gibt es keine Auslosung."));
    Videoszene s;
    QList<Videozeile> alle;
    for (std::size_t i = 0; i < folge.size(); ++i) {
        Videozeile z = zeileFuer(v, t, folge[i], s);
        z.links = tr("%1.").arg(static_cast<int>(i) + 1);
        if (z.mitte.isEmpty())
            z.mitte = tr("Startnummer %1").arg(folge[i]);
        alle.append(z);
    }
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = tr("Startfolge");
    s.untertitel = verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), seitenText(s, w.seite));
    return s;
}

// Finale mit Solotänzen: je Solotanz die geloste Startfolge.
Videoszene solofolgeszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    if (!gueltig(taenze, w.tanz))
        return leereSzene(tr("Kein Tanz gewählt."));
    if (!istSoloauftritt(t, r, w.tanz))
        return leereSzene(starterText(v, t, tr("In diesem Tanz tanzen alle Paare gemeinsam. Eine Startfolge haben nur die Solotänze.")));
    const std::vector<int> folge = solofolge(t, r, w.tanz);
    if (folge.empty())
        return leereSzene(tr("Für diese Runde gibt es keine Auslosung."));
    Videoszene s;
    QList<Videozeile> alle;
    for (std::size_t i = 0; i < folge.size(); ++i) {
        Videozeile z = zeileFuer(starterMitNummer(v, t, folge[i]), t, s);
        z.links = tr("%1.").arg(static_cast<int>(i) + 1);
        if (z.mitte.isEmpty())
            z.mitte = tr("Startnummer %1").arg(folge[i]);
        alle.append(z);
    }
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = verbinde(anzeigeTanz(taenze[static_cast<std::size_t>(w.tanz)]), tr("Startfolge im Solo"));
    s.untertitel = verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), seitenText(s, w.seite));
    return s;
}

bool ohneAuslosung(const Runde &r) { return r.auslosung.herkunft == Losherkunft::Keine || r.auslosung.gruppen.empty(); }

// In der Endrunde tanzen alle gemeinsam, auch ohne Auslosung. Nicht nach einer K.-o.-Runde: Fehlt dort in der
// öffentlichen Fassung ein Gesperrter, stünde sonst sein Gegner allein da.
bool alleZusammen(const Turnier &t, const Runde &r, int runde)
{
    const bool nachBattles = std::any_of(t.runden.begin(), t.runden.begin() + runde + 1, [](const Runde &x) { return x.begegnungen; });
    return ohneAuslosung(r) && istPlatzierungsrunde(r) && !r.einzelvortrag && !nachBattles && !hatSolotaenze(t, r);
}

// Gruppen eines Tanzes ohne die Ausgefallenen; leer, wenn es den Tanz nicht gibt.
std::vector<std::vector<int>> gruppenIm(const Turnier &t, const Runde &r, int runde, int tanz)
{
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    const Rundenauslosung &a = r.auslosung;
    const std::vector<int> da = antretendePaare(r); // Ausgefallene behalten nur ihren Platz für die Rücknahme
    std::vector<std::vector<int>> g;
    if (alleZusammen(t, r, runde)) {
        if (gueltig(taenze, tanz))
            g.push_back(da);
    } else if (const int ti = a.jeTanz ? tanz : 0; gueltig(a.gruppen, ti) && (!a.jeTanz || gueltig(taenze, tanz))) {
        g = a.gruppen[static_cast<std::size_t>(ti)];
    }
    for (std::vector<int> &x : g)
        std::erase_if(x, [&](int nr) { return std::find(da.begin(), da.end(), nr) == da.end(); });
    return g;
}

QString gruppentitel(const Turnier &t, const Runde &r, int tanz, int nr, std::size_t anzahl)
{
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    const QString name = gueltig(taenze, tanz) ? anzeigeTanz(taenze[static_cast<std::size_t>(tanz)]) : QString();
    if (r.begegnungen)
        return verbinde(name, tr("Battle %1 von %2").arg(nr + 1).arg(static_cast<int>(anzahl)));
    const QString gruppe = tr("Gruppe %1 / %2").arg(nr + 1).arg(static_cast<int>(anzahl));
    return name.isEmpty() ? gruppe : name + QStringLiteral(", ") + gruppe;
}

// Wer als Nächstes tanzt: die nächste Gruppe, nach der letzten die erste im nächsten Tanz.
// Beide Felder teilen sich das Bild; ist die nächste Gruppe dafür zu groß, steht nur, wer jetzt tanzt.
void setzeDanach(Videoszene &s, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    for (int d = w.tanz, g = w.gruppe + 1; gueltig(taenze, d) && s.danach.isEmpty(); ++d, g = 0) {
        const auto folgende = gruppenIm(t, r, w.runde, d);
        while (gueltig(folgende, g) && folgende[static_cast<std::size_t>(g)].empty())
            ++g;
        if (!gueltig(folgende, g))
            continue;
        s.danachTitel = tr("Danach: %1").arg(gruppentitel(t, r, d, g, folgende.size()));
        for (int nr : folgende[static_cast<std::size_t>(g)])
            s.danach << QString::number(nr);
    }
    if (s.danach.size() > kVideoNummernGeteilt) {
        s.danach.clear();
        s.danachTitel.clear();
    }
}

Videoszene gruppenszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const auto gruppen = gruppenIm(t, r, w.runde, w.tanz);
    if (gruppen.empty())
        return leereSzene(tr("Kein Tanz gewählt."));
    if (!gueltig(gruppen, w.gruppe))
        return leereSzene(tr("Diese Gruppe gibt es nicht."));
    const std::vector<int> &gruppe = gruppen[static_cast<std::size_t>(w.gruppe)];
    if (gruppe.empty())
        return leereSzene(tr("Die Gruppe ist leer."));
    Videoszene s;
    if (w.namen || r.begegnungen) { // im Battle zählt, wer gegen wen
        if (!setzeFeld(s, v, t, gruppe, w.seite))
            return leereSzene(tr("Diese Seite gibt es nicht."));
    } else {
        s.form = Videoform::Nummern;
    }
    if (s.form == Videoform::Nummern) {
        setzeDanach(s, t, r, w);
        s.nummern.clear();
        if (!setzeNummern(s, gruppe, s.danach.isEmpty() ? kVideoNummernJeSeite : kVideoNummernGeteilt, w.seite))
            return leereSzene(tr("Diese Seite gibt es nicht."));
    }
    s.titel = gruppentitel(t, r, w.tanz, w.gruppe, gruppen.size());
    s.untertitel = verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), seitenText(s, w.seite));
    if (r.begegnungen && gruppe.size() == 1 && hatFreilos(r, gruppe.front()))
        s.untertitel = verbinde(tr("Freilos"), s.untertitel);
    return s;
}

Videoszene einteilungsszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    if (!r.partner.empty())
        return partnereinteilung(v, t, r, w);
    if (const std::vector<int> battle = finalbattle(t, w.runde); !battle.empty())
        return battleszene(v, t, r, w, battle);
    if (ohneAuslosung(r) && !alleZusammen(t, r, w.runde))
        return leereSzene(tr("Für diese Runde gibt es keine Auslosung."));
    if (r.einzelvortrag)
        return startfolgeszene(v, t, r, w);
    return hatSolotaenze(t, r) ? solofolgeszene(v, t, r, w) : gruppenszene(v, t, r, w);
}

// Was dagegen spricht, Qualifizierte oder Ausgeschiedene zu zeigen; leer = nichts.
QString weiterkommenssperre(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    if (istPlatzierungsrunde(r))
        return tr("Nach der Endrunde gibt es keine Qualifikation; dafür „Ergebnis“ wählen.");
    // Erst die angelegte nächste Runde ist die Entscheidung des Turnierleiters.
    // `r.schnitt` taugt dafür nicht: die Ablaufseite belegt ihn beim Anzeigen
    // des Schritts Qualifikation mit dem Vorschlag vor.
    if (static_cast<std::size_t>(w.runde) + 1 >= t.runden.size())
        return tr("Die Entscheidung über die nächste Runde steht noch aus. Gezeigt wird erst, "
                  "wenn die nächste Runde angelegt ist.");
    // Nach einer Korrektur passt das angelegte Feld nicht mehr zu den Kreuzen: nichts davon auf Sendung.
    for (int ri = istHoffnungsrunde(t, w.runde) ? w.runde - 1 : w.runde; ri <= w.runde; ++ri)
        if (const std::string warnung = folgefeldWarnung(t, ri, regelnDesTurniers(v, t)); !warnung.empty())
            return tr("Ergebnis wird geprüft. %1").arg(q(warnung));
    const bool direkt = folgtHoffnungsrunde(t, w.runde); // angelegt: die direkt Qualifizierten stehen fest
    if (istHoffnungsrunde(t, w.runde + 1) && !(direkt && w.bild == Videobild::Qualifizierte))
        return tr("Nach dieser Runde folgt eine Hoffnungsrunde; Qualifizierte und Ausgeschiedene "
                  "erst aus der Hoffnungsrunde zeigen.");
    if (!direkt && folgerundeOhneBeste(t, w.runde))
        return tr("In der nächsten Runde fehlen noch die Besten dieser Runde, vermutlich ist es eine "
                  "Hoffnungsrunde. Gezeigt wird erst, wenn auch die Runde danach angelegt ist.");
    return QString();
}

Videoszene qualifiziertenszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w)
{
    const bool direkt = folgtHoffnungsrunde(t, w.runde);
    const std::vector<int> spaeter = weitergekommene(t, w.runde);
    std::set<int> weiter(spaeter.begin(), spaeter.end());
    int feld = gestartetePaare(t, r);
    // Nach der Hoffnungsrunde alle zeigen, auch die direkt aus der Runde davor Qualifizierten.
    if (istHoffnungsrunde(t, w.runde)) {
        feld = gestartetePaare(t, t.runden[static_cast<std::size_t>(w.runde) - 1]);
        for (int nr : weitergekommene(t, w.runde - 1))
            if (std::find(r.startnummern.begin(), r.startnummern.end(), nr) == r.startnummern.end())
                weiter.insert(nr);
    }
    // Wer vor der nächsten Runde zurückgezogen hat, tanzt dort nicht und wird nicht genannt.
    const std::size_t folgende = std::min(t.runden.size(), static_cast<std::size_t>(w.runde) + (direkt ? 3 : 2));
    for (std::size_t i = static_cast<std::size_t>(w.runde) + 1; i < folgende; ++i)
        for (const Rundenausfall &a : t.runden[i].ausfaelle)
            if (a.art == Ausfallart::NichtAngetreten && a.abTanz <= 0)
                weiter.erase(a.startnummer);
    if (weiter.empty())
        return leereSzene(starterText(v, t, tr("Keine qualifizierten Paare.")));
    Videoszene s;
    if (!setzeFeld(s, v, t, weiter, w.seite)) // std::set: aufsteigend
        return leereSzene(tr("Diese Seite gibt es nicht."));
    const int folge = rundeDerGewaehlten(t, w.runde);
    s.titel = (direkt ? tr("Direkt qualifiziert für %1") : tr("Qualifiziert für %1"))
                  .arg(folge >= 0 ? anzeigeRundeMitArtikel(v, t, folge) : tr("die nächste Runde"));
    s.untertitel = verbinde(verbinde(verbinde(videoKlassenName(v, t), videoRundenName(v, t, w.runde)), tr("%1 von %2 weiter")
                                .arg(static_cast<int>(weiter.size())).arg(feld)), seitenText(s, w.seite));
    return s;
}

Videoszene ausgeschiedenenszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    const std::vector<AusgeschiedenesPaar> raus = ausgeschiedenePaare(t, w.runde);
    if (raus.empty())
        return leereSzene(tr("In dieser Runde ist niemand ausgeschieden."));
    Videoszene s;
    QList<Videozeile> alle;
    for (const AusgeschiedenesPaar &a : raus) {
        Videozeile z = zeileFuer(v, t, a.startnummer, s);
        z.links = QString::number(a.startnummer);
        if (a.platzVon <= 0)
            z.rechtsUnten = tr("ohne Platz");
        else { // erreichter Platz statt des Lands; dafür steht die Flagge
            z.rechtsUnten = a.platzBis > a.platzVon ? tr("Platz %1–%2").arg(a.platzVon).arg(a.platzBis) : tr("Platz %1").arg(a.platzVon);
            if (a.disqualifiziert)
                z.rechtsUnten += QStringLiteral(" D");
            if (!partnerturniere(v, t).empty()) // im eigenen Turnier kann der Platz ein anderer sein
                z.rechtsUnten = tr("gemeinsam %1").arg(z.rechtsUnten);
        }
        alle.append(z);
    }
    s.form = Videoform::Liste;
    if (!setzeSeite(s, alle, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    s.titel = (rundenName(t, w.runde).ends_with("finale") ? tr("Ausgeschieden im %1") : tr("Ausgeschieden in der %1")).arg(videoRundenName(v, t, w.runde));
    s.untertitel = verbinde(videoKlassenName(v, t), seitenText(s, w.seite));
    return s;
}

// Was in der Wertung einer Endrunde zusammengehört.
struct Wertungsdaten {
    Turnierendstand stand; // gemeinsam getanzt: die Paare dieses Turniers mit ihren Plätzen
    int ri = 0;            // die gezeigte Endrunde
    Endrundenauswertung e; // nach dem Skatingsystem …
    AjsAuswertung punkte;  // … oder absolut
    Tanzteil teil;
    bool kategorien = false; // ein Vortrag mit absoluter Wertung: TQ, MM, TS, CP
    QList<Videozeile> kategorienzeilen;
    std::vector<std::size_t> offeneSpalten; // Wertungsrichter einer offenen Platzwertung
    bool gleichstand = false;
    bool stichrunde = false;

    const Turnier &getanzt() const { return *stand.getanzt; }
    const Runde &runde() const { return getanzt().runden[static_cast<std::size_t>(ri)]; }
};

// Was gegen die Wertung spricht; leer = nichts.
QString wertungssperre(const Veranstaltung &v, const Turnier &t, const Turnier &getanzt, int runde)
{
    // Das Kleine Finale zeigt seine Wertung, sobald es selbst gewertet ist.
    if (videoNachrangig(getanzt, runde) && videoWertungSteht(getanzt, runde))
        return QString();
    if (videoStichrundeOffen(v, t))
        return tr("Eine Stichrunde ist noch nicht ausgewertet.");
    if (!videoErgebnisSteht(v, t))
        return tr("Die Wertung wird erst nach der vollständigen und fehlerfreien Auswertung "
                  "der Endrunde gezeigt.");
    return QString();
}

bool rundeMitPlaetzen(const Turnier &t, int i)
{
    if (!gueltig(t.runden, i))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(i)];
    return erfassungsart(r) == Erfassungsart::Plaetze || (istAjsRunde(r) && istPlatzierungsrunde(r));
}

// Spaltenköpfe der Wertung; `d` erhält, was die Zeilen dafür brauchen.
void setzeWertungsspalten(Videoszene &s, Wertungsdaten &d, const Veranstaltung &v, const Videowahl &w)
{
    const Turnier &getanzt = d.getanzt();
    const Runde &r = d.runde();
    const bool ajs = istAjsRunde(r);
    d.teil = setzeTanzspalten(s, effektiveTaenze(getanzt, r), w);
    if (ajs && d.punkte.art == AjsErgebnisart::Punkte && s.summenspalte)
        s.spalten.last() = tr("Gesamt");
    beschrifteSumme(s, d.teil);
    // Ein Vortrag mit offener Platzwertung (Formation, G I 17.2): die Plätze der
    // Wertungsrichter, wie sie im Saal gezeigt werden, erst die unteren
    // (G I 18.4). Eine Spalte „Vortrag“ sagte nichts über den Platz hinaus.
    d.kategorien = ajs && r.einzelvortrag && effektiveTaenze(getanzt, r).size() == 1;
    if (d.kategorien) {
        s.spalten.clear();
        d.kategorienzeilen = kategorienListe(s, v, getanzt, r, d.punkte, 0);
    }
    if (videoOffenePlaetze(r)) {
        s.spalten.clear();
        for (const auto &[spalte, kennung] : offeneWertung(v, getanzt, r)) {
            d.offeneSpalten.push_back(spalte);
            s.spalten << kennung;
        }
    }
}

// Zahlen eines Paars bei absoluter Wertung.
void setzePunktwerte(Videozeile &zeile, const Wertungsdaten &d, int startnummer, bool summenspalte)
{
    if (!d.kategorien) {
        if (const AjsPaarergebnis *x = ajsPaar(d.punkte, startnummer))
            zeile.werte = ajsWerte(d.punkte, *x, summenspalte);
        return;
    }
    for (std::size_t k = 0; k < d.punkte.rangfolge.size(); ++k)
        if (d.punkte.paare[d.punkte.rangfolge[k]].startnummer == startnummer) {
            zeile.werte = d.kategorienzeilen[static_cast<qsizetype>(k)].werte;
            zeile.kuerzel = d.kategorienzeilen[static_cast<qsizetype>(k)].kuerzel;
        }
}

// Zahlen eines Paars nach dem Skatingsystem, `i` ist seine Stelle im Starterfeld.
void setzePlatzwerte(Videozeile &zeile, const Wertungsdaten &d, std::size_t i, bool summenspalte)
{
    const Runde &r = d.runde();
    for (std::size_t k : d.offeneSpalten)
        if (k < r.wertungen[0][i].size())
            zeile.werte << QString::number(r.wertungen[0][i][k]);
    if (d.offeneSpalten.empty())
        for (const std::vector<double> &tanz : d.e.ergebnis.tanzplaetze)
            zeile.werte << zahl(tanz[i]);
    if (summenspalte)
        zeile.werte << zahl(d.e.ergebnis.plaetze[i].summe);
}

// Platz wie in der Ergebnisliste (Disqualifikation, Stichrunde), dazu die Zahlen.
Videozeile wertungszeile(Videoszene &s, Wertungsdaten &d, const Veranstaltung &v, const Ergebniszeile &z, std::size_t i)
{
    Videozeile zeile = zeileFuer(v, d.getanzt(), z.startnummer, s);
    setzePlatz(zeile, z);
    if (zeile.mitte.isEmpty())
        zeile.mitte = tr("Startnummer %1").arg(z.startnummer);
    // Ohne Platz auch keine Zahlen: Tanzsiege oder die niedrigste Summe
    // widersprächen sonst dem Platz am Ende. Kein Grund, nur neutral.
    if (zeile.rang == kOhnePlatz) {
        zeile.rechts = tr("ohne Platz");
        zeile.rechtsUnten.clear();
    } else if (z.status == Ergebnisstatus::Disqualifiziert) { // WDSF: Letzter der Runde, mit Platz, aber ebenso ohne Zahlen
        zeile.rechts.clear(); // sonst stünde der Verein in den Zahlenspalten
        zeile.rechtsUnten.clear();
    } else if (istAjsRunde(d.runde())) {
        setzePunktwerte(zeile, d, z.startnummer, s.summenspalte);
    } else {
        setzePlatzwerte(zeile, d, i, s.summenspalte);
        const Endplatz &p = d.e.ergebnis.plaetze[i];
        d.stichrunde = d.stichrunde || z.nachStichrunde;
        d.gleichstand = d.gleichstand || (p.regel > 9 && !p.geteilt);
    }
    return zeile;
}

// Für Zuschauer: wie die Zahlen zu lesen sind.
QString wertungserklaerung(const Wertungsdaten &d, bool summenspalte)
{
    if (istAjsRunde(d.runde()) && d.punkte.art == AjsErgebnisart::Punkte)
        return tr("Höchste Punktzahl gewinnt");
    if (!d.offeneSpalten.empty())
        return videoNachrangig(d.getanzt(), d.ri) ? tr("1 = bester Platz in diesem Finale, die Mehrheit entscheidet")
                                                  : tr("Plätze der Wertungsrichter, die Mehrheit entscheidet");
    if (!summenspalte)
        return QString();
    if (d.stichrunde)
        return tr("Niedrigste Summe gewinnt, Platz 1 nach Stichrunde");
    return d.gleichstand ? tr("Niedrigste Summe gewinnt, bei Gleichstand die Skatingregel") : tr("Niedrigste Summe gewinnt");
}

void setzeWertungskopf(Videoszene &s, const Wertungsdaten &d, const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    const Turnier &getanzt = d.getanzt();
    s.titel = tr("Wertung %1").arg(videoRundenName(v, getanzt, d.ri));
    if (d.teil.geteilt)
        s.titel += QStringLiteral(", ") + d.teil.text();
    const QString erklaerung = wertungserklaerung(d, s.summenspalte);
    QString worum = verbinde(videoTurnierName(t), umPlaetze(getanzt, d.ri));
    if (!partnerturniere(v, getanzt).empty()) // die Tanzplätze zählen über alle Klassen
        worum = verbinde(worum, tr("gemeinsam gewertet"));
    s.untertitel = verbinde(verbinde(worum, erklaerung), seitenText(s, w.seite));
    // Im schmalen Feld eines Satzes erst die Erklärung kürzen, dann weglassen; die Seitenzahl bleibt.
    if (d.stichrunde || d.gleichstand)
        s.untertitelKurz << verbinde(verbinde(worum, tr("Niedrigste Summe gewinnt")), seitenText(s, w.seite));
    if (!erklaerung.isEmpty())
        s.untertitelKurz << verbinde(worum, seitenText(s, w.seite));
    if (d.kategorien)
        setzeLegende(s, d.runde());
}

Videoszene wertungsszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w)
{
    Wertungsdaten d;
    d.stand = endstandDesTurniers(v, t);
    const Turnier &getanzt = d.getanzt();
    if (const QString sperre = wertungssperre(v, t, getanzt, w.runde); !sperre.isEmpty())
        return leereSzene(sperre);
    // Die gewählte Endrunde (z. B. Kleines Finale), sonst die letzte.
    d.ri = rundeMitPlaetzen(getanzt, w.runde) ? w.runde : static_cast<int>(getanzt.runden.size()) - 1;
    if (!rundeMitPlaetzen(getanzt, d.ri))
        return leereSzene(tr("Die Wertung je Tanz gibt es nur in Endrunden."));
    const Runde &r = d.runde();
    if (istAjsRunde(r))
        d.punkte = werteAjsRunde(getanzt, r);
    else
        d.e = werteEndrundeImTurnier(getanzt, r);
    if (!(istAjsRunde(r) ? d.punkte.auswertbar : d.e.auswertbar))
        return leereSzene(tr("Diese Endrunde ist noch nicht vollständig ausgewertet."));
    Videoszene s;
    setzeWertungsspalten(s, d, v, w);
    QList<Videozeile> alle;
    for (const Ergebniszeile &z : d.stand.ergebnis.zeilen) {
        const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
        if (z.letzteRunde == d.ri && it != r.startnummern.end())
            alle.append(wertungszeile(s, d, v, z, static_cast<std::size_t>(it - r.startnummern.begin())));
    }
    if (alle.isEmpty())
        return leereSzene(tr("Das Gesamtergebnis ist leer."));
    ohnePlatzNachUnten(alle);
    s.form = Videoform::Liste;
    if (!setzeTanzseite(s, alle, d.teil, w.seite))
        return leereSzene(tr("Diese Seite gibt es nicht."));
    setzeWertungskopf(s, d, v, t, w);
    return s;
}

Videoszene baueSzene(const Veranstaltung &v, const Videowahl &w)
{
    if (videoIstEndstand(v, w)) { // nach dem letzten Auftritt steht dort die Wertung
        Videowahl ende = w;
        ende.bild = Videobild::Wertung;
        return baueSzene(v, ende);
    }
    if (const std::optional<Videoszene> frei = freieSzene(v, w))
        return *frei;
    if (!gueltig(v.turniere, w.turnier))
        return leereSzene(tr("Kein Turnier gewählt."));
    const Turnier &t = v.turniere[static_cast<std::size_t>(w.turnier)];
    if (istSichtung(t))
        if (const std::optional<Videoszene> sichtung = sichtungsszene(v, t, w))
            return *sichtung;

    switch (w.bild) {
    case Videobild::Paar:
        return paarszene(v, t, w);
    case Videobild::Offizieller:
        return offiziellenszene(v, t, w);
    case Videobild::Wertungsgericht:
        return wertungsgerichtsszene(v, t, w);
    case Videobild::Ergebnis:
    case Videobild::Podest:
    case Videobild::Siegerehrung:
        return ergebnisszene(v, t, w);
    case Videobild::Wertung:
        return wertungsszene(v, t, w);
    default:
        break;
    }

    if (!gueltig(t.runden, w.runde))
        return leereSzene(tr("Keine Runde gewählt."));
    const Runde &r = t.runden[static_cast<std::size_t>(w.runde)];

    switch (w.bild) {
    case Videobild::KissAndCry:
        return punkteszene(v, t, r, w);
    case Videobild::Tanzpunkte:
        return tanzpunkteszene(v, t, r, w);
    case Videobild::Zwischenstand:
        return zwischenstandszene(v, t, r, w);
    case Videobild::Tanz:
        return tanzszene(v, t, r, w);
    case Videobild::Einteilung:
        return einteilungsszene(v, t, r, w);
    case Videobild::Qualifizierte:
    case Videobild::Ausgeschiedene:
        if (const QString sperre = weiterkommenssperre(v, t, r, w); !sperre.isEmpty())
            return leereSzene(sperre);
        return w.bild == Videobild::Qualifizierte ? qualifiziertenszene(v, t, r, w) : ausgeschiedenenszene(v, t, w);
    default:
        break;
    }
    return leereSzene(tr("Diese Einblendung ist nicht verfügbar."));
}

} // namespace

} // namespace tz
