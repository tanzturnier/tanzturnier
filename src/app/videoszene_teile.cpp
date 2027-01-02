// Videoausgabe, erste Schicht: Bausteine, die mehrere Einblendungen brauchen – Zeilen mit Name, Herkunft und
// Flagge, Seiten, Spaltenköpfe, Rundenangaben (Überblick in videoszene.h).
#include "videoszene_intern.h"

#include "anzeigenamen.h"
#include "flaggen.h"

#include "kern/ajs.h"
#include "kern/begriffe.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/namensform.h"
#include "kern/partnerlosung.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace tz {

Videoszene leereSzene(const QString &hinweis)
{
    Videoszene s;
    s.hinweis = hinweis;
    return s;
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

// Zeilen ohne Platz ans Ende, sonst liest es sich wie ein fehlender Platz.
void ohnePlatzNachUnten(QList<Videozeile> &alle)
{
    std::stable_partition(alle.begin(), alle.end(), [](const Videozeile &z) { return z.rang != kOhnePlatz; });
}

Ausschnitt ausschnitt(Videoszene &s, int n, int jeSeite, int seite)
{
    s.seiten = std::max(1, (n + jeSeite - 1) / jeSeite);
    if (seite < 0 || seite >= s.seiten)
        return {};
    const int grund = n / s.seiten, laenger = n % s.seiten; // so viele Seiten haben einen Eintrag mehr
    return {seite * grund + std::min(seite, laenger), grund + (seite < laenger ? 1 : 0)};
}

// Zeilen seitenweise; false, wenn die Seite nicht existiert.
bool setzeSeite(Videoszene &s, const QList<Videozeile> &alle, int seite, int zusammen)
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

QString seitenText(const Videoszene &s, int seite)
{
    if (s.seiten <= 1)
        return QString();
    return tr("Seite %1 von %2").arg(seite + 1).arg(s.seiten);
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
QString lage(const Veranstaltung &v, const Turnier &t, int runde, int nr)
{
    return verbinde(nr > 0 ? videoTurnierName(turnierDesPaars(v, t, nr)) : videoKlassenName(v, t), videoRundenName(v, t, runde));
}

namespace {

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

} // namespace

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

namespace {

// Ein Vortrag mit absoluter Wertung (WDSF-Formation)? Dann sind die Summen
// zwischen den Auftritten vergleichbar.
bool vortragMitPunkten(const Turnier &t, const Runde &r)
{
    return r.einzelvortrag && istAjsRunde(r) && istPlatzierungsrunde(r) && effektiveTaenze(t, r).size() == 1;
}

} // namespace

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

} // namespace tz
