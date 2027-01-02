#include "wdsfupload.h"

#include "wdsfimport.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"

#include <QSet>

#include <algorithm>
#include <iterator>
#include <optional>

namespace tz {

namespace {


QString qs(const std::string &s) { return QString::fromStdString(s); }
bool enthaelt(const std::vector<int> &l, int wert) { return std::find(l.begin(), l.end(), wert) != l.end(); }

QString statusText(const QString &status)
{
    return status == QLatin1String("Present")        ? WdsfHochlader::tr("anwesend")
           : status == QLatin1String("Excused")      ? WdsfHochlader::tr("fehlt entschuldigt")
           : status == QLatin1String("Noshow")       ? WdsfHochlader::tr("nicht erschienen")
           : status == QLatin1String("Withdrawn")    ? WdsfHochlader::tr("zurückgezogen")
           : status == QLatin1String("Disqualified") ? WdsfHochlader::tr("disqualifiziert")
                                                     : status;
}

WdsfWertung wertung(const char *art, int offizieller)
{
    WdsfWertung w;
    w.art = QLatin1String(art);
    w.wertungsrichter = offizieller;
    return w;
}

bool hatWertungen(const Runde &r)
{
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            for (int x : zeile)
                if (x != 0)
                    return true;
    return false;
}

// Tanzt das Paar diese Runde gar nicht mehr (Ausfall vor dem ersten Tanz)?
const Rundenausfall *ausfallVorBeginn(const Runde &r, int nummer)
{
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.startnummer == nummer && a.abTanz <= 0)
            return &a;
    return nullptr;
}

// Eine Runde, die gesendet wird.
struct Senderunde {
    int index = 0;      // in Turnier::runden
    QString name;       // 1, R, 2 … 9, F
    int nummer = 0;     // Zählung ohne Redance; die Redance trägt die der Runde davor
    bool redance = false;
    QStringList taenze; // Namen bei der WDSF, Reihenfolge der Runde
    std::vector<int> ausgefallen; // ohne Ersatz, nicht mehr im Wertungsgericht der Runde
};

} // namespace

QString wdsfTanzname(const Turnier &t, const std::string &tanz)
{
    if (t.wettbewerbsart == "Formation")
        return t.turnierart == "Latein"     ? QStringLiteral("FORMATION LATIN")
               : t.turnierart == "Standard" ? QStringLiteral("FORMATION STANDARD")
                                            : QString();
    if (t.turnierart == "Smooth") // die Namen der American-Smooth-Tänze in der Schnittstelle sind nicht belegt
        return {};
    static const QHash<QString, QString> namen{
        {QStringLiteral("Langsamer Walzer"), QStringLiteral("WALTZ")}, {QStringLiteral("Tango"), QStringLiteral("TANGO")},
        {QStringLiteral("Wiener Walzer"), QStringLiteral("VIENNESE WALTZ")}, {QStringLiteral("Slowfox"), QStringLiteral("SLOW FOXTROT")},
        {QStringLiteral("Quickstep"), QStringLiteral("QUICKSTEP")}, {QStringLiteral("Samba"), QStringLiteral("SAMBA")},
        {QStringLiteral("Cha-Cha-Cha"), QStringLiteral("CHA CHA CHA")}, {QStringLiteral("Rumba"), QStringLiteral("RUMBA")},
        {QStringLiteral("Paso Doble"), QStringLiteral("PASO DOBLE")}, {QStringLiteral("Jive"), QStringLiteral("JIVE")}};
    return namen.value(qs(tanz));
}

// --- Planen --------------------------------------------------------------------

namespace {

// Was die Schritte von planeWdsfUpload gemeinsam brauchen.
struct Uploadlauf {
    const Veranstaltung &v;
    const Turnier &t;
    WdsfUploadplan &plan;
    int anzahl = 0;               // Runden im Turnier
    int letzteVollstaendige = -1; // Index in Turnier::runden
    bool redanceOffen = false;
    std::vector<Senderunde> runden;
    QHash<int, int> offizielle; // Wertungsrichter-ID → Kennung bei der WDSF
    int chair = 0;              // Kennung der Chairperson bei der WDSF
    QHash<int, int> plaetze;    // Startnummer → Platz
    std::vector<int> dq;        // Startnummern der Disqualifizierten

    const Runde &runde(int i) const { return t.runden[static_cast<std::size_t>(i)]; }
    void halt(const QString &text) const
    {
        if (!plan.hindernisse.contains(text))
            plan.hindernisse << text;
    }
    void hinweis(const QString &text) const
    {
        if (!plan.hinweise.contains(text))
            plan.hinweise << text;
    }
};

// false: Das Turnier geht gar nicht an die WDSF; weiter zu prüfen ist nichts.
bool pruefeVoraussetzungen(const Uploadlauf &l)
{
    const Turnier &t = l.t;
    if (istTestveranstaltung(l.v)) // docs/testmodus.md: Üben ändert nichts beim Verband
        l.halt(WdsfHochlader::tr("Testveranstaltung: Es wird nichts an die WDSF gesendet."));
    if (verbandDesTurniers(t) == Verband::TAF) {
        l.halt(WdsfHochlader::tr("TAF-Turnier: Es wird nicht an die WDSF gesendet."));
        return false;
    }
    if (l.plan.wettbewerb <= 0) {
        l.halt(WdsfHochlader::tr("Das Turnier hat keine WDSF-Nummer. Sie steht in den Turnierdaten."));
        return false;
    }
    if (istKombiniert(l.v, t)) {
        l.halt(WdsfHochlader::tr("Das Turnier ist mit einem anderen kombiniert. Die Schnittstelle der WDSF kennt nur getrennte Wettbewerbe."));
        return false;
    }
    if (t.wdsfZuordnung.wettbewerb != l.plan.wettbewerb) {
        l.halt(t.wdsfZuordnung.wettbewerb == 0
                   ? WdsfHochlader::tr("Zu diesem Turnier fehlen die Kennungen der WDSF. Bitte zuerst „WDSF: Offizielle, Startliste und Ergebnisse "
                           "übernehmen …“ mit Offiziellen und Startliste ausführen.")
                   : WdsfHochlader::tr("Die Kennungen der WDSF gehören zum Wettbewerb %1, das Turnier trägt die Nummer %2. Bitte Offizielle und Startliste neu übernehmen.")
                         .arg(t.wdsfZuordnung.wettbewerb).arg(l.plan.wettbewerb));
        return false;
    }
    return true;
}

enum class Rundenwahl { Weiter, Ende, Abbruch };

// Nimmt Runde i in die Liste auf, wenn sie gesendet werden kann. `nummer` zählt die Runden ohne Redance.
Rundenwahl waehleRunde(Uploadlauf &l, int i, int &nummer)
{
    const Turnier &t = l.t;
    const Runde &r = l.runde(i);
    const QString name = qs(rundenName(t, i));
    if (istGeneralLook(r) && !hatWertungen(r) && !istAjsRunde(r)) {
        l.hinweis(WdsfHochlader::tr("%1: wird nicht gesendet, die WDSF führt diese Runde nicht.").arg(name));
        l.letzteVollstaendige = i;
        return Rundenwahl::Weiter;
    }
    if (istPlatzierungsrunde(r) && i + 1 < l.anzahl) {
        l.halt(WdsfHochlader::tr("Das Turnier hat mehr als eine Endrunde. Die Schnittstelle der WDSF kennt nur eine."));
        return Rundenwahl::Abbruch;
    }
    const Rundenergebnis e = werteRunde(t, r);
    if (!e.vollstaendig || !e.auswertbar) {
        l.hinweis(WdsfHochlader::tr("%1: noch nicht vollständig gewertet, wird nicht gesendet.").arg(name));
        return Rundenwahl::Ende;
    }
    if (!istAjsRunde(r) && !istPlatzierungsrunde(r) && r.eingabeart == Eingabeart::Kreuzsumme) {
        l.halt(WdsfHochlader::tr("%1: Es sind nur Kreuzsummen erfasst. Die WDSF verlangt die Kreuze jedes Wertungsrichters.").arg(name));
        return Rundenwahl::Abbruch;
    }
    Senderunde s;
    s.index = i;
    s.redance = istHoffnungsrunde(t, i);
    if (!s.redance && r.bezeichnung == "Redance") {
        // Wer an ihr vorbei weiterkam, steht erst mit der nächsten Runde fest.
        l.hinweis(WdsfHochlader::tr("%1: wird erst gesendet, wenn die nächste Runde angelegt ist.").arg(name));
        l.redanceOffen = true;
        return Rundenwahl::Ende;
    }
    nummer += !s.redance;
    s.nummer = nummer;
    s.name = s.redance ? QStringLiteral("R") : istPlatzierungsrunde(r) ? QStringLiteral("F") : QString::number(nummer);
    if (s.name.size() > 1) {
        l.halt(WdsfHochlader::tr("Das Turnier hat mehr als neun Runden vor der Endrunde. Die WDSF kennt dafür keinen Namen."));
        return Rundenwahl::Abbruch;
    }
    for (const std::string &tanz : effektiveTaenze(t, r)) {
        const QString wdsf = wdsfTanzname(t, tanz);
        if (wdsf.isEmpty())
            l.halt(WdsfHochlader::tr("Den Tanz „%1“ kann das Programm keinem Namen der WDSF zuordnen.").arg(qs(tanz)));
        s.taenze << wdsf;
    }
    l.runden.push_back(s);
    l.plan.runden << s.name;
    l.letzteVollstaendige = i;
    return Rundenwahl::Weiter;
}

// Welche Runden? Von vorn, so weit sie vollständig gewertet sind. false: nichts zu senden.
bool waehleRunden(Uploadlauf &l)
{
    int nummer = 0;
    for (int i = 0; i < l.anzahl; ++i) {
        const Rundenwahl wahl = waehleRunde(l, i, nummer);
        if (wahl == Rundenwahl::Abbruch)
            return false;
        if (wahl == Rundenwahl::Ende)
            break;
    }
    if (l.runden.empty()) {
        l.halt(WdsfHochlader::tr("Es gibt noch keine vollständig gewertete Runde."));
        return false;
    }
    return true;
}

// Kennungen der Wertungsrichter und der Chairperson.
void ordneOffizielle(Uploadlauf &l)
{
    for (const WdsfOffizielleneintrag &e : l.t.wdsfZuordnung.offizielle) {
        if (e.wertungsrichterId && !l.offizielle.contains(e.wertungsrichterId))
            l.offizielle.insert(e.wertungsrichterId, e.id);
        if (e.funktionaerId && e.funktionaerId == l.t.rollen.chairmanId && !l.chair)
            l.chair = e.id;
    }
}

// Die Zahl der Wertungsrichter soll bei der WDSF gleich bleiben (Annahme, docs/schnittstelle-wdsf.md): Wer ohne Ersatz
// ausfiel, bleibt gemeldet, soweit er in einer der Runden im Wertungsgericht stand.
std::vector<int> gesendeteRichter(const Uploadlauf &l)
{
    std::vector<int> gesendet;
    for (const Senderunde &s : l.runden)
        for (int id : effektiveWertungsrichter(l.t, l.runde(s.index)))
            if (!enthaelt(gesendet, id))
                gesendet.push_back(id);
    for (const Gerichtswechsel &w : l.t.ablauf.gerichtswechsel) // mitten in einer Runde gestrichen: Dort steht er nicht mehr im Gericht
        if (!enthaelt(gesendet, w.altId) && std::ranges::any_of(l.runden, [&](const Senderunde &s) { return s.index == w.gestrichen.runde; }))
            gesendet.push_back(w.altId);
    return gesendet;
}

// Trägt je Runde ein, wer dort schon fehlt, und liefert alle, die ohne Ersatz ausgefallen sind.
std::vector<int> ermittleAusfaelle(Uploadlauf &l, const std::vector<int> &gesendet)
{
    const Turnier &t = l.t;
    std::vector<int> ohneErsatz;
    for (Senderunde &s : l.runden) {
        const Runde &r = l.runde(s.index);
        const std::vector<int> &da = effektiveWertungsrichter(t, r);
        for (int id : ausgefalleneOhneErsatz(t, s.index))
            if (enthaelt(gesendet, id) && !enthaelt(da, id))
                s.ausgefallen.push_back(id);
        std::vector<int> alle = s.ausgefallen;
        if (istAjsRunde(r))
            std::ranges::copy_if(da, std::back_inserter(alle), [&](int id) { return ajsAusgefallen(r.ajs, id); });
        for (int id : alle)
            if (!enthaelt(ohneErsatz, id) && !wertungsrichterErsetzt(t, id))
                ohneErsatz.push_back(id);
    }
    return ohneErsatz;
}

void pruefeRichter(Uploadlauf &l)
{
    const std::vector<Wertungsrichter> &alle = l.v.wertungsrichter;
    const std::vector<int> gesendet = gesendeteRichter(l);
    for (int id : ermittleAusfaelle(l, gesendet))
        if (const auto w = std::ranges::find(alle, id, &Wertungsrichter::id); w != alle.end())
            l.hinweis(WdsfHochlader::tr("Wertungsrichter %1 ist ohne Ersatz ausgefallen und bleibt bei der WDSF gemeldet. Bei absoluter Wertung "
                                        "geht für ihn 0 („nicht gewertet“) hinaus, in Kreuzrunden kein Kreuz, in der Endrunde kein Platz. Ob die WDSF "
                                        "das annimmt, ist nicht bestätigt.").arg(qs(w->kennung + " " + w->name)));
    for (int id : gesendet)
        if (!l.offizielle.contains(id)) {
            const auto w = std::ranges::find(alle, id, &Wertungsrichter::id);
            l.halt(WdsfHochlader::tr("Wertungsrichter %1 ist bei der WDSF für diesen Wettbewerb nicht gemeldet oder noch nicht zugeordnet.")
                       .arg(w == alle.end() ? QString::number(id) : qs(w->kennung + " " + w->name)));
        }
}

// Ist nach der letzten vollständigen Runde schon eine weitere angelegt, stehen die
// Ausgeschiedenen fest. Für die Rechnung tritt an die Stelle aller offenen Runden
// eine leere mit denselben Paaren: Sie belegt die Plätze davor.
Turnier mitOffenerRunde(const Uploadlauf &l)
{
    Turnier k = l.t;
    if (l.letzteVollstaendige + 1 < l.anzahl) {
        const std::vector<int> spaeter = nummernSpaetererRunden(l.t, l.letzteVollstaendige);
        k.stichrunden.clear();
        k.runden.resize(static_cast<std::size_t>(l.letzteVollstaendige) + 1);
        Runde offen;
        offen.art = Rundenart::Zwischenrunde;
        offen.startnummern = spaeter;
        offen.zuQualifizieren = 1;
        k.runden.push_back(offen);
        normalisiere(k);
    }
    return k;
}

void berechnePlaetze(Uploadlauf &l)
{
    const Turnier &t = l.t;
    const int letzte = l.letzteVollstaendige;
    const Regelwerk regeln = regelnDesTurniers(l.v, t);
    // Fehlen in der Runde danach noch die Besten (erst die Redance ist angelegt), wären „ausgeschieden“ und „weiter“ vertauscht.
    const bool weiterOffen = l.redanceOffen || folgerundeOhneBeste(t, letzte);
    const Turnier k = mitOffenerRunde(l);
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(k, regeln).zeilen) {
        if (z.platz.ohnePlatz() || z.letzteRunde < 0 || z.letzteRunde > letzte || (weiterOffen && z.letzteRunde == letzte))
            continue;
        // Nach der letzten angelegten Auswahlrunde ist noch offen, wer weiterkommt.
        if (z.letzteRunde + 1 < l.anzahl || istPlatzierungsrunde(l.runde(z.letzteRunde)))
            l.plaetze.insert(z.startnummer, z.platz.von);
    }
    if (weiterOffen || (letzte + 1 == l.anzahl && !platzierungErreicht(t)))
        l.hinweis(WdsfHochlader::tr("Nach der letzten Runde ist noch nicht entschieden, wer weiterkommt. Ihre Paare werden ohne Platz gesendet."));
}

// --- Runden je Paar ------------------------------------------------------------

// Ein Paar in einer Runde, die gesendet wird.
struct Paarrunde {
    const Senderunde &s;
    const Runde &r;
    int startnummer;
    bool gesetzt;
    const std::vector<int> &richter;
    std::size_t stelle; // des Paares in Runde::startnummern; nicht dabei: dahinter
    bool ajs, skating, platz;
    const char *artAjs;
    std::vector<TanzWertungen> endrunde;

    bool ausgefallen(int ti) const { return feldDurchAusfall(r, ti, static_cast<int>(stelle)); }
};

Paarrunde paarrunde(const Uploadlauf &l, const Senderunde &s, const Meldung &m, bool gesetzt)
{
    const Runde &r = l.runde(s.index);
    const bool ajs = istAjsRunde(r);
    const bool platz = istPlatzierungsrunde(r) && !ajs;
    const bool skating = ajs && ajsMitSkating(r.ajs.regeln);
    const auto stelle = std::find(r.startnummern.begin(), r.startnummern.end(), m.startnummer) - r.startnummern.begin();
    return {s, r, m.startnummer, gesetzt, effektiveWertungsrichter(l.t, r), static_cast<std::size_t>(stelle), ajs, skating, platz,
            skating ? "onScaleSkating" : "onScale3", platz ? werteEndrundeImTurnier(l.t, r).wertungen : std::vector<TanzWertungen>()};
}

WdsfWertung gesetzteWertung(const Paarrunde &p, int offizieller)
{
    WdsfWertung e = wertung(p.ajs ? p.artAjs : "mark", offizieller);
    e.gesetzt = true;
    return e;
}

std::optional<WdsfWertung> absoluteWertung(const Uploadlauf &l, const Paarrunde &p, int ti, int richter, bool zweiWerte)
{
    const Runde &r = p.r;
    const AjsEintrag *e = ajsWertung(r.ajs, ti, p.startnummer, richter);
    const bool aus = ajsAusgefallen(r.ajs, richter); // ohne Ersatz: 0 heißt bei der WDSF „nicht gewertet“ und zählt nicht mit
    if ((!e && !aus) || p.ausgefallen(ti))
        return {};
    WdsfWertung x = wertung(p.artAjs, l.offizielle.value(richter));
    for (const AjsKomponentenregel &regel : r.ajs.regeln.komponenten) {
        if (!p.skating && (regel.gruppe != ajsGruppeVon(r.ajs, richter) || (!zweiWerte && regel.wert != 0)))
            continue; // im Gruppentanz ein Wert für beide Komponenten, bei der WDSF unter der ersten
        // AJS 24: alle vier Komponenten, zusammengefasste mit demselben Wert.
        const int wert = aus ? 0 : ajsWert(e, p.skating ? ajsSpalteDerKomponente(r.ajs, ti, regel) : regel.wert);
        static const QHash<QString, QString> namen{{QStringLiteral("TQ"), QStringLiteral("tq")}, {QStringLiteral("MM"), QStringLiteral("mm")},
                                                   {QStringLiteral("PS"), QStringLiteral("ps")}, {QStringLiteral("TS"), QStringLiteral("ps")},
                                                   {QStringLiteral("CP"), QStringLiteral("cp")}};
        const QString name = namen.value(qs(regel.kuerzel));
        if (name.isEmpty())
            l.halt(WdsfHochlader::tr("Die Komponente „%1“ der absoluten Wertung kann das Programm der WDSF nicht zuordnen.").arg(qs(regel.kuerzel)));
        else if (wert >= 0)
            x.komponenten.insert(name, wert / 100.0);
    }
    if (x.komponenten.isEmpty())
        return {};
    return x;
}

// Die Wertung des k-ten Wertungsrichters; ohne: Es wird nichts gesendet.
std::optional<WdsfWertung> wertungVon(const Uploadlauf &l, const Paarrunde &p, int ti, std::size_t k, bool zweiWerte)
{
    const Runde &r = p.r;
    const auto d = static_cast<std::size_t>(ti);
    const std::size_t si = p.stelle;
    const int offizieller = l.offizielle.value(p.richter[k]);
    if (p.gesetzt) // ein Eintrag von jedem Wertungsrichter für jeden Tanz
        return gesetzteWertung(p, offizieller);
    if (p.ajs)
        return absoluteWertung(l, p, ti, p.richter[k], zweiWerte);
    if (p.platz) {
        WdsfWertung e = wertung("final", offizieller);
        e.platz = d < p.endrunde.size() && si < p.endrunde[d].size() && k < p.endrunde[d][si].size() ? p.endrunde[d][si][k] : 0;
        return e;
    }
    if (d < r.wertungen.size() && si < r.wertungen[d].size() && k < r.wertungen[d][si].size() && r.wertungen[d][si][k] != 0 && !p.ausgefallen(ti))
        return wertung("mark", offizieller);
    return {};
}

// Auch von denen, die nicht mehr im Wertungsgericht stehen.
void ergaenzeAusgefallene(const Uploadlauf &l, const Paarrunde &p, int ti, WdsfTanz &tanz)
{
    if (p.gesetzt) {
        for (int id : p.s.ausgefallen)
            tanz.wertungen << gesetzteWertung(p, l.offizielle.value(id));
    } else if (p.skating && !p.ausgefallen(ti)) { // vor der Runde ausgefallen: 0 wie bei einem Ausfall mittendrin
        for (int id : p.s.ausgefallen) {
            WdsfWertung e = wertung(p.artAjs, l.offizielle.value(id));
            e.komponenten = {{"tq", 0.0}, {"mm", 0.0}, {"ps", 0.0}, {"cp", 0.0}};
            tanz.wertungen << e;
        }
    }
}

void ergaenzeAbzug(const Uploadlauf &l, const Paarrunde &p, int ti, WdsfTanz &tanz)
{
    const int abzug = p.ajs && !p.gesetzt ? ajsAbzug(p.r.ajs, ti, p.startnummer) : 0;
    if (abzug <= 0)
        return;
    if (!l.chair)
        l.halt(WdsfHochlader::tr("%1: Es gibt Abzüge der Chairperson, sie ist aber keinem Offiziellen der WDSF zugeordnet.").arg(qs(rundenName(l.t, p.s.index))));
    WdsfWertung e = wertung("onScale3", l.chair);
    e.komponenten.insert(QStringLiteral("reduction"), abzug / 1000.0);
    tanz.wertungen << e;
    l.hinweis(WdsfHochlader::tr("Abzüge der Chairperson gehen als eigene Wertung mit ihrer Kennung mit. Bitte auf der Seite der WDSF nachsehen."));
}

WdsfRunde baueRunde(const Uploadlauf &l, const Senderunde &s, const Meldung &m, bool gesetzt)
{
    const Paarrunde p = paarrunde(l, s, m, gesetzt);
    const Runde &r = p.r;
    WdsfRunde w;
    w.name = s.name;
    if (p.ajs && !p.skating)
        w.maxAbweichung = r.ajs.toleranz / 100.0;
    if (p.skating && !istPlatzierungsrunde(r)) {
        w.weiter = r.schnitt;
        if (r.zuQualifizieren != r.schnitt) // nur wenn ein Gleichstand mehr oder weniger Paare weiterbringt
            w.kreuzeVerlangt = r.zuQualifizieren;
    }
    for (int ti = 0; ti < s.taenze.size(); ++ti) {
        WdsfTanz tanz;
        tanz.name = s.taenze.at(ti);
        const bool zweiWerte = p.ajs && (r.ajs.regeln.immerZweiWerte || ajsTanzart(r, ti) == AjsTanzart::Solo);
        tanz.gruppentanz = p.ajs && !zweiWerte;
        for (std::size_t k = 0; k < p.richter.size(); ++k)
            if (const std::optional<WdsfWertung> e = wertungVon(l, p, ti, k, zweiWerte))
                tanz.wertungen << *e;
        ergaenzeAusgefallene(l, p, ti, tanz);
        ergaenzeAbzug(l, p, ti, tanz);
        w.taenze << tanz;
    }
    return w;
}

void meldeAusfaelle(const Uploadlauf &l, const Senderunde &s, int startnummer, const QString &wer)
{
    const Runde &r = l.runde(s.index);
    for (const Rundenausfall &x : r.ausfaelle)
        if (x.startnummer == startnummer)
            l.hinweis(istPlatzierungsrunde(r) && !istAjsRunde(r)
                          ? WdsfHochlader::tr("%1 ist in der Endrunde ausgefallen; gesendet werden ab dann die letzten Plätze, wie das Programm sie rechnet.").arg(wer)
                          : WdsfHochlader::tr("%1 ist in Runde %2 ausgefallen; für die Tänze ab dann werden keine Wertungen gesendet.").arg(wer, s.name));
    if (!r.lifts.empty())
        l.hinweis(WdsfHochlader::tr("Die Wertung „L“ (Lift) kennt die Schnittstelle nicht; gesendet wird der letzte Platz, wie das Programm ihn rechnet."));
}

// `erste`: erste Runde des Paares; `namen` nennt danach die gesendeten Runden.
QList<WdsfRunde> rundenDesPaares(const Uploadlauf &l, const Meldung &m, int erste, const QString &wer, QStringList &namen)
{
    QList<WdsfRunde> liste;
    for (const Senderunde &s : l.runden) {
        const bool tanzt = enthaelt(l.runde(s.index).startnummern, m.startnummer);
        // Freilos der Sternregel: vor dem Einstieg; in der Redance auch, wer direkt qualifiziert ist.
        const bool gesetzt = !tanzt
                             && ((startet(m) && m.gesetztFuerRunde > s.nummer && (erste < 0 || erste > s.index))
                                 || (s.redance && enthaelt(nummernSpaetererRunden(l.t, s.index), m.startnummer)));
        if (!tanzt && !gesetzt)
            continue;
        liste << baueRunde(l, s, m, gesetzt);
        namen << (gesetzt ? WdsfHochlader::tr("%1 (gesetzt)").arg(s.name) : s.name);
        if (tanzt)
            meldeAusfaelle(l, s, m.startnummer, wer);
    }
    return liste;
}

// --- Teilnehmer ------------------------------------------------------------------

// Erste Runde des Paares, auch eine noch offene; -1 = keine.
int ersteRunde(const Uploadlauf &l, int startnummer)
{
    for (int i = 0; i < l.anzahl; ++i)
        if (enthaelt(l.runde(i).startnummern, startnummer))
            return i;
    return -1;
}

// Status bei der WDSF; leer, wenn das Paar in keiner Runde steht und auch sonst nichts über es bekannt ist.
QString statusVon(const Uploadlauf &l, const Meldung &m, int erste)
{
    // Gestartet ist, wer in irgendeiner Runde steht und zu ihr angetreten ist. Aufgabe oder Verletzung im ersten Tanz ist ein
    // Abbruch mit Platz (Chairperson's Handbook 1.22), ebenso wie im Kern (nieGestartet).
    const Rundenausfall *vorBeginn = erste >= 0 ? ausfallVorBeginn(l.runde(erste), m.startnummer) : nullptr;
    const bool nichtDa = vorBeginn && vorBeginn->art == Ausfallart::NichtAngetreten;
    const bool freilos = erste < 0 && startet(m) && m.gesetztFuerRunde >= 2; // steigt erst später ein

    if (enthaelt(l.dq, m.startnummer)) {
        l.hinweis(WdsfHochlader::tr("Disqualifizierte Paare: Die WDSF löscht mit diesem Status Platz und Wertungen des Paares. Welchen Platz sie dort "
                      "bekommen, beschreibt die Schnittstelle nicht."));
        return QStringLiteral("Disqualified");
    }
    if (nichtDa)
        return vorBeginn->entschuldigt ? QStringLiteral("Excused") : QStringLiteral("Noshow");
    if (erste >= 0 || freilos)
        return QStringLiteral("Present");
    if (m.status == Meldestatus::Abgemeldet)
        return QStringLiteral("Withdrawn");
    if (m.anwesenheit == Anwesenheit::FehltEntschuldigt)
        return QStringLiteral("Excused");
    if (m.anwesenheit == Anwesenheit::FehltUnentschuldigt)
        return QStringLiteral("Noshow");
    return {};
}

// Ohne eigene Kennung bei der WDSF lässt sich das Paar nicht senden.
bool pruefeKennung(const Uploadlauf &l, const WdsfTeilnehmeraenderung &a, const QString &wer, QSet<int> &kennungen)
{
    if (a.id <= 0) {
        if (a.status == QLatin1String("Present"))
            l.halt(WdsfHochlader::tr("%1 hat bei der WDSF keine Kennung in diesem Wettbewerb. Bitte dort melden und die Startliste neu übernehmen.").arg(wer));
        else
            l.hinweis(WdsfHochlader::tr("%1 (%2) hat bei der WDSF keine Kennung in diesem Wettbewerb; wird nicht gesendet.").arg(wer, statusText(a.status)));
        return false;
    }
    if (kennungen.contains(a.id)) {
        l.halt(WdsfHochlader::tr("%1 teilt sich die Kennung der WDSF mit einem anderen Starter. Bitte die Startliste neu übernehmen.").arg(wer));
        return false;
    }
    kennungen.insert(a.id);
    return true;
}

QString schrittText(const WdsfTeilnehmeraenderung &a, const QString &wer, const QStringList &namen)
{
    if (a.status != QLatin1String("Present"))
        return QStringLiteral("%1: %2").arg(wer, statusText(a.status));
    return *a.platz > 0 ? WdsfHochlader::tr("%1: Platz %2, Runden %3").arg(wer).arg(*a.platz).arg(namen.join(QStringLiteral(", ")))
                        : WdsfHochlader::tr("%1: noch ohne Platz, Runden %2").arg(wer, namen.join(QStringLiteral(", ")));
}

void planeTeilnehmer(const Uploadlauf &l, const Meldung &m, QSet<int> &kennungen)
{
    const Starter *starter = findeStarter(l.v, m.starterId);
    const QString wer = QStringLiteral("%1 %2").arg(m.startnummer).arg(starter ? qs(anzeigename(*starter)) : QString()).trimmed();
    WdsfTeilnehmeraenderung a;
    a.art = !starter || starter->art == StarterArt::Paar ? WdsfTeilnehmerart::Paar
            : starter->art == StarterArt::Team           ? WdsfTeilnehmerart::Team
                                                         : WdsfTeilnehmerart::Einzel;
    a.id = m.wdsfTeilnehmer;
    a.wettbewerb = l.plan.wettbewerb;
    a.startnummer = m.startnummer;
    const int erste = ersteRunde(l, m.startnummer);
    a.status = statusVon(l, m, erste);
    if (a.status.isEmpty()) {
        l.hinweis(WdsfHochlader::tr("%1 ist gemeldet, steht aber in keiner Runde; wird nicht gesendet.").arg(wer));
        return;
    }
    if (!pruefeKennung(l, a, wer, kennungen))
        return;
    if (istGesperrt(l.v, m.starterId))
        l.hinweis(WdsfHochlader::tr("%1 ist vorläufig gesperrt und wird trotzdem mit Namen gemeldet. Soll der Name vorerst nicht erscheinen, bitte vor dem Hochladen mit der WDSF sprechen.").arg(wer));

    QStringList namen;
    if (a.status == QLatin1String("Present")) {
        a.runden = rundenDesPaares(l, m, erste, wer, namen);
        a.platz = l.plaetze.value(m.startnummer, 0);
    }
    l.plan.teilnehmer << a;
    l.plan.schritte << schrittText(a, wer, namen);
}

} // namespace

WdsfUploadplan planeWdsfUpload(const Veranstaltung &v, const Turnier &t)
{
    WdsfUploadplan plan;
    plan.wettbewerb = wdsfWettbewerbsnummer(t);
    Uploadlauf l{v, t, plan};
    l.anzahl = static_cast<int>(t.runden.size());
    if (!pruefeVoraussetzungen(l) || !waehleRunden(l))
        return plan;
    ordneOffizielle(l);
    pruefeRichter(l);
    berechnePlaetze(l);
    l.dq = disqualifizierte(t);
    QSet<int> kennungen;
    for (const Meldung &m : t.meldungen)
        planeTeilnehmer(l, m, kennungen);
    if (!plan.hindernisse.isEmpty()) {
        plan.teilnehmer.clear();
        plan.schritte.clear();
    }
    return plan;
}

// --- Senden -------------------------------------------------------------------

bool wdsfFehlerNurEintrag(const WdsfFehler &f)
{
    // Wettbewerb abgeschlossen (3002, 3003) oder Auswerter ohne Rechte (9500 bis 9503): trifft alle.
    const int n = f.nummer;
    return (f.art == WdsfFehler::Art::Abgewiesen && n != 3002 && n != 3003 && !(n >= 9500 && n <= 9503))
           || f.art == WdsfFehler::Art::NichtGefunden;
}

WdsfNummernpruefung pruefeStartnummern(const WdsfUploadplan &plan, const QList<WdsfTeilnehmer> &beiDerWdsf)
{
    WdsfNummernpruefung p;
    QHash<int, WdsfTeilnehmer> dort;
    QSet<int> imPlan;
    for (const WdsfTeilnehmeraenderung &a : plan.teilnehmer)
        imPlan.insert(a.id);
    for (const WdsfTeilnehmer &t : beiDerWdsf) {
        dort.insert(t.id, t);
        if (!imPlan.contains(t.id) && (t.platz > 0 || t.status == QLatin1String("Registered") || t.status == QLatin1String("Present")))
            p.nurBeiDerWdsf << t;
    }
    const auto halter = [&](const WdsfTeilnehmeraenderung &a) -> const WdsfTeilnehmer * {
        if (a.startnummer > 0)
            for (auto it = dort.cbegin(); it != dort.cend(); ++it)
                if (it->startnummer == a.startnummer && it->id != a.id)
                    return &*it;
        return nullptr;
    };
    QList<int> offen;
    for (int i = 0; i < plan.teilnehmer.size(); ++i)
        offen << i;
    for (bool weiter = true; weiter;) {
        weiter = false;
        QList<int> spaeter;
        for (int i : std::as_const(offen)) {
            const WdsfTeilnehmeraenderung &a = plan.teilnehmer.at(i);
            if (halter(a)) {
                spaeter << i;
                continue;
            }
            WdsfTeilnehmer &t = dort[a.id];
            t.id = a.id;
            if (a.startnummer > 0)
                t.startnummer = a.startnummer;
            p.reihenfolge << i;
            weiter = true;
        }
        offen = spaeter;
    }
    for (int i : std::as_const(offen)) {
        const WdsfTeilnehmeraenderung &a = plan.teilnehmer.at(i);
        const WdsfTeilnehmer *h = halter(a);
        p.konflikte << WdsfNummernkonflikt{a.id, a.startnummer,
                                           WdsfHochlader::tr("Startnummer %1 trägt bei der WDSF: %2. Nicht gesendet: %3")
                                               .arg(QString::number(a.startnummer), h->name.isEmpty() ? QString::number(h->id) : h->name,
                                                    plan.schritte.value(i))};
    }
    return p;
}

WdsfUploadplan ohneKonflikte(const WdsfUploadplan &plan, const QList<WdsfNummernkonflikt> &konflikte)
{
    WdsfUploadplan p = plan;
    for (qsizetype i = p.teilnehmer.size(); i-- > 0;)
        if (std::ranges::any_of(konflikte, [&](const WdsfNummernkonflikt &k) { return k.teilnehmer == p.teilnehmer.at(i).id; })) {
            p.teilnehmer.removeAt(i);
            if (i < p.schritte.size())
                p.schritte.removeAt(i);
        }
    return p;
}

WdsfHochlader::WdsfHochlader(WdsfClient &client, QObject *eltern) : QObject(eltern), m_client(client) {}

void WdsfHochlader::starte(const WdsfUploadplan &plan)
{
    if (m_laeuft)
        return;
    m_plan = plan;
    m_ergebnis = {};
    m_stelle = 0;
    m_serverfehler = 0;
    m_stopp = false;
    m_laeuft = true;
    if (!plan.moeglich()) {
        m_plan.teilnehmer.clear();
        QMetaObject::invokeMethod(this, [this] { beende(tr("Es gibt nichts zu senden.")); }, Qt::QueuedConnection);
        return;
    }
    emit fortschritt(0, static_cast<int>(m_plan.teilnehmer.size()));
    if (!m_client.schreibenErlaubt())
        return naechster(); // meldet den Grund, ohne etwas abzurufen
    const QPointer<WdsfHochlader> ich(this);
    m_client.teilnehmerliste(m_plan.wettbewerb, [ich, this](const WdsfErgebnis<QList<WdsfTeilnehmer>> &e) {
        if (!ich)
            return;
        if (!e.ok())
            return beende(tr("Die Startnummern bei der WDSF lassen sich nicht prüfen, es wurde nichts gesendet. %1").arg(e.fehler.text));
        ordne(pruefeStartnummern(m_plan, e.wert));
    });
}

void WdsfHochlader::ordne(const WdsfNummernpruefung &pruefung)
{
    m_ergebnis.nurBeiDerWdsf = pruefung.nurBeiDerWdsf;
    if (!pruefung.konflikte.isEmpty()) {
        m_ergebnis.nummernkonflikte = pruefung.konflikte;
        return beende(tr("Startnummern sind bei der WDSF an andere Teilnehmer vergeben, es wurde nichts gesendet."));
    }
    WdsfUploadplan geordnet = m_plan;
    geordnet.teilnehmer.clear();
    geordnet.schritte.clear();
    for (int i : pruefung.reihenfolge) {
        geordnet.teilnehmer << m_plan.teilnehmer.at(i);
        geordnet.schritte << m_plan.schritte.value(i);
    }
    m_plan = geordnet;
    naechster();
}

void WdsfHochlader::abbrechen()
{
    m_stopp = true;
}

void WdsfHochlader::naechster()
{
    if (m_stelle >= m_plan.teilnehmer.size())
        return beende({});
    if (m_stopp)
        return beende(tr("Auf Wunsch abgebrochen."));
    const QPointer<WdsfHochlader> ich(this);
    m_client.aendereTeilnehmer(m_plan.teilnehmer.at(m_stelle), [ich, this](const WdsfErgebnis<WdsfStatus> &e) {
        if (!ich)
            return;
        if (e.ok()) {
            ++m_ergebnis.gesendet;
            m_serverfehler = 0;
        } else {
            const bool server = e.fehler.art == WdsfFehler::Art::Server;
            if (!server && !wdsfFehlerNurEintrag(e.fehler))
                return beende(e.fehler.text);
            m_ergebnis.nummerVergeben = m_ergebnis.nummerVergeben || e.fehler.nummer == 1014;
            const QString zeile = QStringLiteral("%1 – %2").arg(m_plan.schritte.value(m_stelle), e.fehler.text);
            m_ergebnis.fehler << zeile;
            // Ein Serverfehler kann an diesem einen Eintrag liegen; erst drei hintereinander beenden den Lauf.
            m_serverfehler = server ? m_serverfehler + 1 : 0;
            if (m_serverfehler >= 3) {
                ++m_stelle;
                return beende(zeile);
            }
        }
        ++m_stelle;
        emit fortschritt(static_cast<int>(m_stelle), static_cast<int>(m_plan.teilnehmer.size()));
        if (ich)
            naechster();
    });
}

void WdsfHochlader::beende(const QString &abbruch)
{
    m_laeuft = false;
    m_ergebnis.abbruch = abbruch;
    m_ergebnis.offen = static_cast<int>(m_plan.teilnehmer.size() - m_stelle);
    emit fertig(m_ergebnis);
}

} // namespace tz
