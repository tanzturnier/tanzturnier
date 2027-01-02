// Videoausgabe, erste Schicht: wer tanzt und wer weiterkommt – Tanz, Gruppen, Startfolge, Paarungen,
// Qualifizierte und Ausgeschiedene (Überblick in videoszene.h). Die letzten beiden nur, wenn die nächste
// Runde angelegt ist.
#include "videoszene_intern.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace tz {

namespace {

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

} // namespace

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

namespace {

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

} // namespace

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

} // namespace tz
