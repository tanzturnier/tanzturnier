// Ergebnisse eines Wettbewerbs der WDSF als Runden ins Turnier übernehmen
// (wdsfimport.h, uebernimmWdsfErgebnisse).
#include "wdsfimport.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QDateTime>
#include <QHash>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace tz {

namespace {


enum class Art { Kreuze, Plaetze, Ajs, Unbekannt };

// Was die WDSF zu einer Runde liefert, über alle Teilnehmer zusammengetragen.
struct Quellrunde {
    QString name; // 1, R, 2 … 9, F
    Art art = Art::Unbekannt;
    QString wertungsart; // „mark“, „final“, „onScale3“ …
    double maxAbweichung = 0;
    int kreuze = 0; // verlangt, soweit die WDSF es nennt
    bool mitSkating() const { return wertungsart.compare(QLatin1String("onScaleSkating"), Qt::CaseInsensitive) == 0; }
    std::vector<int> feld; // Startnummern, aufsteigend; ohne Gesetzte, die nicht tanzen
    QHash<int, const WdsfRunde *> jeStarter; // Startnummer → Runde des Teilnehmers
    QSet<int> gesetzt; // mussten die Runde nicht tanzen: lauter „set“-Kreuze (Sternregel, in der Redance die direkt Qualifizierten)
};

// Reihenfolge der Rundennamen: 1, R (Redance), 2 … 9, F.
double lage(const QString &name)
{
    if (name.compare(QLatin1String("F"), Qt::CaseInsensitive) == 0)
        return 1000;
    if (name.compare(QLatin1String("R"), Qt::CaseInsensitive) == 0)
        return 1.5;
    bool ok = false;
    const int n = name.toInt(&ok);
    return ok ? n : 999;
}

Art artAus(const QString &wertungsart)
{
    const QString a = wertungsart.toLower();
    if (a == QLatin1String("mark"))
        return Art::Kreuze;
    if (a == QLatin1String("final"))
        return Art::Plaetze;
    if (a.startsWith(QLatin1String("onscale"))) // „onScale3“ oder „onScaleSkating“ (AJS 24)
        return Art::Ajs;
    return Art::Unbekannt;
}

// Tanz der WDSF („SLOW FOXTROT“) → Index in den Tänzen der Runde; -1 = unbekannt.
int tanzindex(const QString &wdsf, const std::vector<std::string> &taenze)
{
    static const QHash<QString, QString> namen{
        {QStringLiteral("WALTZ"), QStringLiteral("Langsamer Walzer")}, {QStringLiteral("SLOW WALTZ"), QStringLiteral("Langsamer Walzer")},
        {QStringLiteral("TANGO"), QStringLiteral("Tango")},            {QStringLiteral("VIENNESE WALTZ"), QStringLiteral("Wiener Walzer")},
        {QStringLiteral("SLOW FOXTROT"), QStringLiteral("Slowfox")},   {QStringLiteral("QUICKSTEP"), QStringLiteral("Quickstep")},
        {QStringLiteral("SAMBA"), QStringLiteral("Samba")},            {QStringLiteral("CHA CHA CHA"), QStringLiteral("Cha-Cha-Cha")},
        {QStringLiteral("RUMBA"), QStringLiteral("Rumba")},            {QStringLiteral("PASO DOBLE"), QStringLiteral("Paso Doble")},
        {QStringLiteral("JIVE"), QStringLiteral("Jive")}};
    const QString gross = wdsf.simplified().toUpper();
    const QString unser = namen.value(gross);
    for (std::size_t i = 0; i < taenze.size(); ++i) {
        const QString t = QString::fromStdString(taenze[i]);
        if ((!unser.isEmpty() && t.compare(unser, Qt::CaseInsensitive) == 0) || t.compare(gross, Qt::CaseInsensitive) == 0)
            return static_cast<int>(i);
    }
    // Formation: ein Vortrag, bei der WDSF nach der Disziplin benannt („FORMATION LATIN“).
    return taenze.size() == 1 ? 0 : -1;
}

int hundertstel(double wert) { return static_cast<int>(std::lround(wert * 100)); }
int hundertstel(const WdsfWertung &w, const char *komponente) { return hundertstel(w.komponenten.value(QLatin1String(komponente))); }

// Was die Schritte von uebernimmWdsfErgebnisse gemeinsam brauchen.
struct Ergebnislauf {
    Turnier &t;
    const WdsfWettbewerbsdaten &d;
    const Regelwerk &regeln;
    WdsfImportbericht &b;
    QString kurz;
    QList<Quellrunde> quelle;

    Runde &runde(int ri) const { return t.runden[static_cast<std::size_t>(ri)]; }
    void hinweis(const QString &text) const { b.hinweise << QStringLiteral("%1: %2").arg(kurz, text); }
    bool istRedance(qsizetype i) const { return i >= 0 && i < quelle.size() && lage(quelle[i].name) == 1.5; }
    const Meldung *meldungZu(const WdsfTeilnehmer &p) const
    {
        const int starter = b.starterZuTeilnehmer.value(p.id);
        return starter ? meldungVon(t, starter) : nullptr;
    }
};

// --- Runden der WDSF zusammentragen ------------------------------------------

void nimmRundeAuf(QList<Quellrunde> &quelle, int startnummer, const WdsfRunde &r)
{
    QString wertungsart;
    bool nurGesetzt = true, irgendeine = false;
    for (const WdsfTanz &tanz : r.taenze)
        for (const WdsfWertung &w : tanz.wertungen) {
            if (wertungsart.isEmpty())
                wertungsart = w.art;
            irgendeine = true;
            nurGesetzt = nurGesetzt && w.gesetzt;
        }
    auto it = std::find_if(quelle.begin(), quelle.end(), [&](const Quellrunde &q) { return q.name == r.name; });
    if (it == quelle.end()) {
        quelle << Quellrunde{};
        it = quelle.end() - 1;
        it->name = r.name;
    }
    if (it->wertungsart.isEmpty() && !wertungsart.isEmpty()) {
        it->wertungsart = wertungsart;
        it->art = artAus(wertungsart);
    }
    it->maxAbweichung = std::max(it->maxAbweichung, r.maxAbweichung);
    it->kreuze = std::max(it->kreuze, r.kreuzeVerlangt > 0 ? r.kreuzeVerlangt : r.weiter);
    // Wer eine Runde nicht tanzen musste, steht dort mit lauter „set“-Kreuzen: Paare mit Freilos
    // (Sternregel, Runde 1 oder 1 und 2) und in der Redance die schon Qualifizierten.
    if (irgendeine && nurGesetzt) {
        it->gesetzt.insert(startnummer);
        return;
    }
    it->feld.push_back(startnummer);
    it->jeStarter.insert(startnummer, &r);
}

// false: Ein Paar mit Wertungen ist hier nicht gemeldet.
bool sammleRunden(Ergebnislauf &l)
{
    QHash<int, int> freilose; // Startnummer → so viele Runden ab Runde 1 gesetzt (Sternregel)
    for (const WdsfTeilnehmer &p : l.d.teilnehmer) {
        if (p.runden.isEmpty())
            continue;
        const Meldung *m = l.meldungZu(p);
        if (!m) {
            l.b.nichtZugeordnet = WdsfVeranstaltungslader::tr("%1 ist hier nicht gemeldet").arg(p.name);
            l.hinweis(WdsfVeranstaltungslader::tr("%1 hat bei der WDSF Wertungen, ist im Turnier aber nicht gemeldet; ohne dieses Paar sind die Runden "
                          "unvollständig. Ergebnisse nicht übernommen.").arg(p.name));
            return false;
        }
        for (const WdsfRunde &r : p.runden)
            nimmRundeAuf(l.quelle, m->startnummer, r);
    }
    std::stable_sort(l.quelle.begin(), l.quelle.end(), [](const Quellrunde &x, const Quellrunde &y) { return lage(x.name) < lage(y.name); });
    for (Quellrunde &q : l.quelle)
        std::sort(q.feld.begin(), q.feld.end());
    return true;
}

// Wer getanzt hat, war da. Freilose: in Runde 1 gesetzt = im Programm „gesetzt für Runde 2“,
// in Runde 1 und 2 gesetzt = „für Runde 3“. Die Redance zählt dabei nicht als Runde.
void setzeAnwesenheitUndFreilose(const Ergebnislauf &l)
{
    for (Meldung &m : l.t.meldungen) {
        bool dabei = false;
        int frei = 0;
        bool luecke = false;
        for (qsizetype i = 0; i < l.quelle.size(); ++i) {
            const Quellrunde &q = l.quelle[i];
            dabei = dabei || q.gesetzt.contains(m.startnummer) || std::binary_search(q.feld.begin(), q.feld.end(), m.startnummer);
            if (l.istRedance(i))
                continue;
            if (!luecke && q.gesetzt.contains(m.startnummer))
                ++frei;
            else
                luecke = true;
        }
        if (dabei && m.anwesenheit == Anwesenheit::Offen)
            m.anwesenheit = Anwesenheit::Anwesend;
        if (frei > 0)
            m.gesetztFuerRunde = frei + 1;
    }
}

// --- Runde anlegen ----------------------------------------------------------------

// So viele aus Runde i kommen weiter.
int weiterAus(const Ergebnislauf &l, qsizetype i)
{
    const QList<Quellrunde> &quelle = l.quelle;
    if (i + 1 >= quelle.size())
        return 0;
    int n = 0;
    if (l.istRedance(i + 1)) {
        // Vor der Redance: direkt weiter ist, wer in der Redance gesetzt ist.
        for (int nr : quelle[i].feld)
            n += quelle[i + 1].gesetzt.contains(nr);
        return n;
    }
    for (int nr : quelle[i + 1].feld)
        n += std::binary_search(quelle[i].feld.begin(), quelle[i].feld.end(), nr);
    return n;
}

// Runde so anlegen, wie die WDSF sie führt, ohne den Rundenplan des Regelwerks.
void legeRohAn(const Ergebnislauf &l, qsizetype i, const QString &grund)
{
    const Quellrunde &q = l.quelle[i];
    Runde r;
    const bool endrunde = q.art == Art::Plaetze || lage(q.name) >= 1000;
    r.art = endrunde ? Rundenart::Endrunde : i == 0 ? Rundenart::Vorrunde : Rundenart::Zwischenrunde;
    r.startnummern = q.feld;
    r.zuQualifizieren = endrunde ? 0 : weiterAus(l, i);
    if (l.istRedance(i))
        r.bezeichnung = "Redance";
    l.t.runden.push_back(r);
    normalisiere(l.t);
    ++l.b.rundenRoh;
    l.hinweis(grund.isEmpty() ? WdsfVeranstaltungslader::tr("Runde %1 mit %2 Startern sieht der Rundenplan des Regelwerks so nicht vor; sie steht, wie die WDSF sie führt.")
                                    .arg(q.name).arg(q.feld.size())
                              : WdsfVeranstaltungslader::tr("Runde %1 mit %2 Startern steht, wie die WDSF sie führt (%3).").arg(q.name).arg(q.feld.size()).arg(grund));
}

void legeFolgerundeAn(const Ergebnislauf &l, qsizetype i)
{
    Turnier &t = l.t;
    const Quellrunde &q = l.quelle[i], &davor = l.quelle[i - 1];
    const int ri = static_cast<int>(t.runden.size()) - 1;
    const int anzahl = weiterAus(l, i - 1);
    const bool redance = l.istRedance(i) || l.istRedance(i - 1);
    std::string fehler;
    bool ok = false;
    if (redance) {
        fehler = WdsfVeranstaltungslader::tr("Redance").toStdString();
    } else {
        const Rundenart art = q.art == Art::Plaetze || lage(q.name) >= 1000 ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
        ok = davor.art == Art::Ajs ? legeFolgerundeNachAjsAn(t, ri, anzahl, art, l.regeln, &fehler)
                                   : legeNaechsteRundeAn(t, ri, anzahl, art, l.regeln, &fehler);
        // Mehr als eine Folgerunde (parallele Phasen) oder gar keine: nicht das, was die WDSF führt.
        if (ok && static_cast<int>(t.runden.size()) != ri + 2) {
            ok = false;
            fehler = WdsfVeranstaltungslader::tr("andere Rundenfolge").toStdString();
        }
    }
    if (!ok) {
        t.runden.resize(static_cast<std::size_t>(ri) + 1);
        l.runde(ri).schnitt = anzahl;
        // Die Begründung des Kerns gilt seinem eigenen Plan und führt hier in die Irre.
        legeRohAn(l, i, redance ? QString::fromStdString(fehler) : QString());
    }
}

// Erst über den Ablauf des Programms, sonst roh.
void legeRundeAn(const Ergebnislauf &l, qsizetype i)
{
    if (i == 0) {
        std::string fehler;
        if (!legeErsteRundeAn(l.t, true, l.regeln, &fehler))
            legeRohAn(l, i, QString::fromStdString(fehler));
    } else if (static_cast<qsizetype>(l.t.runden.size()) < i + 1) {
        legeFolgerundeAn(l, i);
    }
}

// Art und Feld sind Tatsachen der WDSF; weicht der Plan ab, gilt die WDSF.
void gleicheArtUndFeldAb(const Ergebnislauf &l, qsizetype i, int ri)
{
    const Quellrunde &q = l.quelle[i];
    Runde &r = l.runde(ri);
    // Bei absoluter Wertung sagt nur der Name, ob die Runde die Plätze vergibt; Kreuze oder Plätze sagen es selbst.
    const bool andereArt = q.art == Art::Ajs ? (lage(q.name) >= 1000) != istPlatzierungsrunde(r)
                                             : (q.art == Art::Plaetze) != (istPlatzierungsrunde(r) && !istAjsRunde(r));
    if (andereArt) {
        l.t.runden.pop_back();
        legeRohAn(l, i, WdsfVeranstaltungslader::tr("andere Rundenart"));
    } else if (r.startnummern != q.feld) {
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1: Das Starterfeld der WDSF (%2) weicht von dem ab, das das Programm errechnet (%3); es gilt das der WDSF.")
                      .arg(q.name).arg(q.feld.size()).arg(r.startnummern.size()));
        r.feldBehalten = r.startnummern; // so entschieden: Es hat niemand nachträglich korrigiert (kern/ablauf.h, folgefeldWarnung)
        std::sort(r.feldBehalten.begin(), r.feldBehalten.end());
        r.startnummern = q.feld;
        r.wertungen.clear();
        normalisiere(l.t);
    }
}

// --- Wertungsrichter und Verfahren --------------------------------------------------

// Wertungsrichter dieser Runde: wer bei der WDSF gewertet hat. Wer hier schon vorher ohne Ersatz ausgefallen ist, steht
// dort nur mit Nullen („nicht gewertet“) oder einem Freilos: Die hat das Programm selbst gesendet.
QList<int> richterDerRunde(const Ergebnislauf &l, const Quellrunde &q, int ri)
{
    const std::vector<int> ausgefallen = ausgefalleneOhneErsatz(l.t, ri);
    const auto nurGemeldet = [&](int id, const WdsfWertung &w) {
        return std::ranges::find(ausgefallen, id) != ausgefallen.end()
               && (w.gesetzt || (!w.komponenten.isEmpty() && std::ranges::all_of(w.komponenten, [](double x) { return x == 0; })));
    };
    QList<int> richter;
    QSet<int> unbekannt; // Offiziellen-IDs ohne Person im Programm
    for (const WdsfRunde *wr : q.jeStarter)
        for (const WdsfTanz &tanz : wr->taenze)
            for (const WdsfWertung &w : tanz.wertungen) {
                const int id = l.b.richterZuOffiziellem.value(w.wertungsrichter);
                if (!id)
                    unbekannt.insert(w.wertungsrichter);
                else if (!richter.contains(id) && !nurGemeldet(id, w))
                    richter << id;
            }
    if (!unbekannt.isEmpty()) {
        l.b.nichtZugeordnet = WdsfVeranstaltungslader::tr("Wertungsrichter fehlen in der Liste der Offiziellen");
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1: Die WDSF nennt Wertungen von %2 Wertungsrichter(n), die nicht in ihrer Liste der Offiziellen stehen; "
                      "diese Wertungen fehlen, das Ergebnis kann abweichen.").arg(q.name).arg(unbekannt.size()));
    }
    return richter;
}

// false: Jemand hat gewertet, der nicht im Wertungsgericht des Turniers steht.
bool setzeRichter(const Ergebnislauf &l, const Quellrunde &q, int ri)
{
    const QList<int> richter = richterDerRunde(l, q, ri);
    Runde &r = l.runde(ri);
    std::vector<int> ids;
    for (int id : l.t.wertungsrichterIds)
        if (richter.contains(id))
            ids.push_back(id);
    if (ids.size() != static_cast<std::size_t>(richter.size())) {
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1: Wertungen von Personen, die nicht im Wertungsgericht des Turniers stehen; ab hier nicht übernommen.").arg(q.name));
        return false;
    }
    if (ids != effektiveWertungsrichter(l.t, r)) {
        r.wertungsrichterIds = ids;
        r.wertungen.clear();
        normalisiere(l.t);
    }
    return true;
}

// Die Fassung des Regelwerks, die so rechnet wie die WDSF in dieser Runde; leer = keine.
std::string ajsFassungFuer(const Ergebnislauf &l, const Quellrunde &q, int ri)
{
    if (q.art == Art::Ajs)
        for (const std::string &x : ajsFassungen(l.regeln, l.t, ri))
            if (ajsMitSkating(ajsRegelnDerFassung(l.regeln, l.t, ri, x)) == q.mitSkating() && !x.empty())
                return x;
    return {};
}

// Verfahren der Runde wie bei der WDSF. false: Das Programm kann es nicht.
bool stelleVerfahrenUm(const Ergebnislauf &l, const Quellrunde &q, int ri)
{
    Turnier &t = l.t;
    std::string fehler;
    const bool ajs = q.art == Art::Ajs;
    std::vector<std::string> tanzfolge = l.runde(ri).taenze;
    if (istAjsRunde(l.runde(ri)) && std::is_permutation(tanzfolge.begin(), tanzfolge.end(), t.taenze.begin(), t.taenze.end()))
        tanzfolge.clear(); // gleich als Finale mit absoluter Wertung angelegt und dabei vorbelegt
    const std::string fassung = ajsFassungFuer(l, q, ri);
    const Runde &bisher = l.runde(ri);
    if (ajs && fassung.empty() && !(istAjsRunde(bisher) && ajsMitSkating(bisher.ajs.regeln) == q.mitSkating())) {
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1: Das Regelwerk des Turniers kennt die absolute Wertung „%2“ nicht; ab hier nicht übernommen.").arg(q.name, q.wertungsart));
        return false;
    }
    if ((ajs != istAjsRunde(bisher) || (ajs && ajsMitSkating(bisher.ajs.regeln) != q.mitSkating()))
        && !(ajs ? stelleRundeAufAjsUm(t, ri, l.regeln, &fehler, fassung) : stelleRundeAufKreuzeUm(t, ri, &fehler))) {
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1 lässt sich nicht auf das Wertungsverfahren der WDSF umstellen (%2); ab hier nicht übernommen.")
                      .arg(q.name, QString::fromStdString(fehler)));
        return false;
    }
    l.runde(ri).taenze = tanzfolge; // welche Tänze solo waren, steht in den Daten; keine Vorgabe des Programms
    return true;
}

// Vier Tänze in frühen Runden (Rules E.8.1.1): es gilt, was gewertet ist, nicht der Vorschlag des Programms.
void gleicheTaenzeAb(const Ergebnislauf &l, const Quellrunde &q, Runde &r)
{
    const Turnier &t = l.t;
    if (!istAuswahlrunde(r))
        return;
    std::vector<std::string> gewertet;
    for (std::size_t i = 0; i < t.taenze.size(); ++i)
        if (std::ranges::any_of(q.jeStarter, [&](const WdsfRunde *wr) {
                return std::ranges::any_of(wr->taenze, [&](const WdsfTanz &x) { return !x.wertungen.isEmpty() && tanzindex(x.name, t.taenze) == static_cast<int>(i); });
            }))
            gewertet.push_back(t.taenze[i]);
    const std::vector<std::string> bisherige = effektiveTaenze(t, r);
    if (!gewertet.empty() && !std::is_permutation(gewertet.begin(), gewertet.end(), bisherige.begin(), bisherige.end())) {
        r.taenze = gewertet == t.taenze ? std::vector<std::string>{} : std::move(gewertet);
        r.wertungen.clear();
        normalisiere(l.t);
    }
}

// --- Wertungen ----------------------------------------------------------------------

// Eine angelegte Runde, in die Wertungen kommen.
struct Zielrunde {
    const Quellrunde &q;
    Runde &r;
    const QHash<int, int> &personen; // Offizieller der WDSF → Wertungsrichter-ID
    std::vector<std::string> taenze; // Kopien: Die Runde ändert sich beim Füllen
    std::vector<int> richter;
    QStringList fremdeTaenze;

    int person(const WdsfWertung &w) const { return personen.value(w.wertungsrichter); }
    int spalte(const WdsfWertung &w) const
    {
        const auto it = std::find(richter.begin(), richter.end(), person(w));
        return it == richter.end() ? -1 : static_cast<int>(it - richter.begin());
    }
};

// Ruft `uebernimm` für jeden Starter und Tanz der Runde auf; Tänze, die das Turnier nicht hat, kommen auf die Liste.
template <typename F>
void fuerJedenTanz(Zielrunde &z, const F &uebernimm)
{
    for (std::size_t s = 0; s < z.r.startnummern.size(); ++s) {
        const WdsfRunde *wr = z.q.jeStarter.value(z.r.startnummern[s]);
        if (!wr)
            continue;
        for (const WdsfTanz &tanz : wr->taenze) {
            const int ti = tanzindex(tanz.name, z.taenze);
            if (ti >= 0)
                uebernimm(s, ti, tanz);
            else if (!z.fremdeTaenze.contains(tanz.name))
                z.fremdeTaenze << tanz.name;
        }
    }
}

// Kreuzrunde: Die WDSF liefert je Kreuz einen Eintrag. Endrunde: den Platz.
void uebernimmKreuzeOderPlaetze(Zielrunde &z)
{
    fuerJedenTanz(z, [&](std::size_t s, int ti, const WdsfTanz &tanz) {
        for (const WdsfWertung &w : tanz.wertungen)
            if (const int k = z.spalte(w); k >= 0)
                z.r.wertungen[static_cast<std::size_t>(ti)][s][static_cast<std::size_t>(k)] = z.q.art == Art::Plaetze ? w.platz : 1;
    });
    z.r.eingabeart = Eingabeart::Einzelkreuze;
}

void meldeNichtAuswertbar(const Ergebnislauf &l, const Zielrunde &z)
{
    if (const AjsAuswertung e = werteAjsRunde(l.t, z.r); !e.auswertbar)
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1: Die absolute Wertung ist im Programm noch nicht auswertbar (%2).")
                      .arg(z.q.name, e.fehler.empty() ? WdsfVeranstaltungslader::tr("Wertungen fehlen") : QString::fromStdString(e.fehler.front())));
}

const char *const kKomponenten[] = {"tq", "mm", "ps", "cp"};

// Lauter Nullen („nicht gewertet“): ohne Ersatz ausgefallen.
void ajs24Ausfaelle(const Zielrunde &z)
{
    const auto nullen = [](const WdsfWertung &w) { return std::ranges::all_of(kKomponenten, [&](const char *n) { return hundertstel(w, n) == 0; }); };
    QSet<int> genannt, wertend;
    for (const WdsfRunde *wr : z.q.jeStarter)
        for (const WdsfTanz &tanz : wr->taenze)
            for (const WdsfWertung &w : tanz.wertungen)
                if (const int id = z.person(w); z.spalte(w) >= 0 && !w.komponenten.isEmpty())
                    (nullen(w) ? genannt : wertend).insert(id);
    for (int id : std::as_const(genannt))
        if (!wertend.contains(id))
            setzeAjsAusgefallen(z.r.ajs, id, true);
}

// Solotänze, und wie viele Werte ein Wertungsrichter im Gruppentanz gegeben hat.
void ajs24Kriterien(const Zielrunde &z)
{
    AjsRunde &ajs = z.r.ajs;
    for (const WdsfRunde *wr : z.q.jeStarter)
        for (const WdsfTanz &tanz : wr->taenze) {
            const int ti = tanzindex(tanz.name, z.taenze);
            if (ti >= 0 && !tanz.gruppentanz)
                ajs.tanzarten[static_cast<std::size_t>(ti)] = AjsTanzart::Solo;
            for (const WdsfWertung &w : tanz.wertungen) {
                if (!tanz.gruppentanz || !z.person(w))
                    continue;
                if (hundertstel(w, "tq") != hundertstel(w, "ps") || hundertstel(w, "mm") != hundertstel(w, "cp"))
                    ajs.kriterien = 4;
                else if (ajs.kriterien == 1 && hundertstel(w, "tq") != hundertstel(w, "mm"))
                    ajs.kriterien = 2;
            }
        }
}

std::vector<int> ajs24Werte(const Runde &r, int ti, const WdsfWertung &w)
{
    std::vector<int> werte(ajsSpalten(r.ajs, ti).size(), -1);
    for (const AjsKomponentenregel &k : r.ajs.regeln.komponenten)
        for (const char *n : kKomponenten)
            if (QString::fromStdString(k.kuerzel).compare(QLatin1String(n), Qt::CaseInsensitive) == 0)
                werte[static_cast<std::size_t>(ajsSpalteDerKomponente(r.ajs, ti, k))] = hundertstel(w, n);
    return werte;
}

// AJS 24: jeder Wertungsrichter meldet alle vier Komponenten. Wie viele Werte er wirklich gegeben hat,
// sagt die Meldung nicht; zusammengefasste Komponenten haben dort denselben Wert.
void uebernimmAjs24(const Ergebnislauf &l, Zielrunde &z, qsizetype i)
{
    Runde &r = z.r;
    r.ajs.gruppen = {z.richter};
    r.ajs.kriterien = 1;
    r.ajs.tanzarten.assign(z.taenze.size(), AjsTanzart::Gruppe);
    ajs24Ausfaelle(z);
    ajs24Kriterien(z);
    fuerJedenTanz(z, [&](std::size_t s, int ti, const WdsfTanz &tanz) {
        for (const WdsfWertung &w : tanz.wertungen)
            if (const int id = z.person(w); z.spalte(w) >= 0 && !ajsAusgefallen(r.ajs, id))
                setzeAjsWerte(r.ajs, ti, r.startnummern[s], id, ajs24Werte(r, ti, w));
    });
    if (!istPlatzierungsrunde(r))
        r.zuQualifizieren = z.q.kreuze > 0 ? z.q.kreuze : weiterAus(l, i);
    meldeNichtAuswertbar(l, z);
}

// Absolute Wertung 3.0. Gruppe 0 wertet TQ (Solotanz: und PS), Gruppe 1 MM (und CP);
// Formation: Gruppe 0 TQ und MM, Gruppe 1 TS (bei der WDSF „ps“) und CP.
struct Ajs3Gruppen {
    bool formation = false;
    QHash<int, int> jeRichter; // WR-ID → Gruppe
    QHash<int, int> nurNullen; // ebenso, aber ohne Ersatz ausgefallen
    std::vector<AjsTanzart> tanzarten;
};

// -1: Die Wertung verrät die Gruppe nicht.
int ajs3GruppeAusWertung(const WdsfWertung &w, bool formation)
{
    const auto hat = [&](const char *k) { return w.komponenten.value(QLatin1String(k)) > 0; };
    if (formation)
        return hat("tq") || hat("mm") ? 0 : hat("ps") || hat("cp") ? 1 : -1;
    return hat("tq") || hat("ps") ? 0 : hat("mm") || hat("cp") ? 1 : -1;
}

// Lauter Nullen: Die Gruppe verrät nur, welche Komponente dasteht. -1: auch das nicht.
int ajs3GruppeAusNullen(const WdsfWertung &w, bool formation)
{
    const auto da = [&](const char *k) { return w.komponenten.contains(QLatin1String(k)); };
    const bool erste = da("tq") || (formation ? da("mm") : da("ps")), zweite = da("cp") || (formation ? da("ps") : da("mm"));
    return erste == zweite ? -1 : erste ? 0 : 1;
}

Ajs3Gruppen ajs3Gruppen(const Zielrunde &z, bool formation)
{
    Ajs3Gruppen g;
    g.formation = formation;
    g.tanzarten.assign(z.taenze.size(), formation ? AjsTanzart::Solo : AjsTanzart::Gruppe);
    for (const WdsfRunde *wr : z.q.jeStarter)
        for (const WdsfTanz &tanz : wr->taenze) {
            if (const int ti = tanzindex(tanz.name, z.taenze); ti >= 0 && !formation)
                g.tanzarten[static_cast<std::size_t>(ti)] = tanz.gruppentanz ? AjsTanzart::Gruppe : AjsTanzart::Solo;
            for (const WdsfWertung &w : tanz.wertungen)
                if (const int id = z.person(w), gruppe = ajs3GruppeAusWertung(w, formation); id && gruppe >= 0)
                    g.jeRichter.insert(id, gruppe);
        }
    return g;
}

// Lauter Nullen („nicht gewertet“): ohne Ersatz ausgefallen.
void ajs3Ausfaelle(const Zielrunde &z, Ajs3Gruppen &g)
{
    for (const WdsfRunde *wr : z.q.jeStarter)
        for (const WdsfTanz &tanz : wr->taenze)
            for (const WdsfWertung &w : tanz.wertungen) {
                const int id = z.person(w);
                if (!id || g.jeRichter.contains(id))
                    continue;
                if (const int gruppe = ajs3GruppeAusNullen(w, g.formation); gruppe >= 0)
                    g.nurNullen.insert(id, gruppe);
            }
    for (auto it = g.nurNullen.cbegin(); it != g.nurNullen.cend(); ++it) {
        g.jeRichter.insert(it.key(), it.value());
        setzeAjsAusgefallen(z.r.ajs, it.key(), true);
    }
}

// true: mit Abzug der Chairperson.
bool uebernimmAjs3Tanz(const Zielrunde &z, const Ajs3Gruppen &g, int startnummer, int ti, const WdsfTanz &tanz)
{
    AjsRunde &ajs = z.r.ajs;
    const bool solo = g.tanzarten[static_cast<std::size_t>(ti)] == AjsTanzart::Solo;
    double abzugPunkte = 0;
    for (const WdsfWertung &w : tanz.wertungen) {
        const int id = z.person(w);
        abzugPunkte = std::max(abzugPunkte, w.komponenten.value(QStringLiteral("reduction")));
        if (!id || !g.jeRichter.contains(id) || g.nurNullen.contains(id))
            continue;
        const bool erste = g.jeRichter.value(id) == 0;
        const int w1 = hundertstel(w, erste ? "tq" : g.formation ? "ps" : "mm");
        const int w2 = hundertstel(w, !erste ? "cp" : g.formation ? "mm" : "ps");
        setzeAjsWertung(ajs, ti, startnummer, id, w1, solo ? w2 : -1);
    }
    if (abzugPunkte <= 0)
        return false;
    setzeAjsAbzug(ajs, ti, startnummer, static_cast<int>(std::lround(abzugPunkte * 1000)),
                  WdsfVeranstaltungslader::tr("von der WDSF übernommen").toStdString());
    return true;
}

void uebernimmAjs3(const Ergebnislauf &l, Zielrunde &z, int ri)
{
    Runde &r = z.r;
    Ajs3Gruppen g = ajs3Gruppen(z, l.t.wettbewerbsart == "Formation");
    ajs3Ausfaelle(z, g);
    std::vector<std::vector<int>> gruppen(2);
    for (int id : z.richter)
        if (g.jeRichter.contains(id))
            gruppen[static_cast<std::size_t>(g.jeRichter.value(id))].push_back(id);
    r.ajs.gruppen = gruppen;
    r.ajs.tanzarten = g.tanzarten;
    if (z.q.maxAbweichung > 0) {
        r.ajs.toleranz = hundertstel(z.q.maxAbweichung);
        l.b.toleranzGenannt.insert(ri);
    }
    bool abzug = false;
    fuerJedenTanz(z, [&](std::size_t s, int ti, const WdsfTanz &tanz) { abzug |= uebernimmAjs3Tanz(z, g, r.startnummern[s], ti, tanz); });
    if (abzug)
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1: Abzüge der Chairperson übernommen; bitte prüfen.").arg(z.q.name));
    meldeNichtAuswertbar(l, z);
}

void uebernimmWertungen(const Ergebnislauf &l, qsizetype i, int ri)
{
    const Quellrunde &q = l.quelle[i];
    Runde &r = l.runde(ri);
    Zielrunde z{q, r, l.b.richterZuOffiziellem, effektiveTaenze(l.t, r), effektiveWertungsrichter(l.t, r), {}};
    if (q.art != Art::Ajs)
        uebernimmKreuzeOderPlaetze(z);
    else if (q.mitSkating())
        uebernimmAjs24(l, z, i);
    else
        uebernimmAjs3(l, z, ri);
    if (!z.fremdeTaenze.isEmpty())
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1: Tänze der WDSF, die das Turnier nicht hat: %2.").arg(q.name, z.fremdeTaenze.join(QStringLiteral(", "))));
    r.erfassteZettel = z.richter;
    r.zettelstandBekannt = true;
    if (i + 1 < l.quelle.size()) {
        r.schnitt = weiterAus(l, i);
        // Die verlangte Kreuzzahl nennt die WDSF nicht; für eine entschiedene Runde gilt, was weiterkam.
        if (q.art == Art::Kreuze && r.schnitt > 0)
            r.zuQualifizieren = r.schnitt;
    }
}

// false: Ab dieser Runde wird nichts übernommen.
bool uebernimmRunde(const Ergebnislauf &l, qsizetype i)
{
    const Quellrunde &q = l.quelle[i];
    if (q.art == Art::Unbekannt) {
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1 hat die Wertungsart „%2“, die das Programm nicht führt; ab hier nicht übernommen.").arg(q.name, q.wertungsart));
        return false;
    }
    if (q.feld.size() < 2) {
        l.hinweis(WdsfVeranstaltungslader::tr("Runde %1 hat weniger als zwei Starter; ab hier nicht übernommen.").arg(q.name));
        return false;
    }
    legeRundeAn(l, i);
    const int ri = static_cast<int>(l.t.runden.size()) - 1;
    gleicheArtUndFeldAb(l, i, ri);
    if (!setzeRichter(l, q, ri) || !stelleVerfahrenUm(l, q, ri)) {
        l.t.runden.pop_back();
        return false;
    }
    gleicheTaenzeAb(l, q, l.runde(ri));
    uebernimmWertungen(l, i, ri);
    ++l.b.runden;
    return true;
}

// --- Abschluss ------------------------------------------------------------------------

struct Abschluss {
    bool vorbei = false; // der Wettbewerb, laut WDSF oder nach dem Datum
    bool wdsfHatEndrunde = false;
    bool endrundeDa = false; // auch hier, mit allen Runden davor
};

Abschluss pruefeAbschluss(const Ergebnislauf &l, const std::string &jetzt)
{
    const Turnier &t = l.t;
    Abschluss a;
    // Vorbei ist der Wettbewerb, wenn die WDSF es sagt oder der Turniertag um ist. Der endet erst um 6 Uhr: Turniere laufen über Mitternacht.
    const QDateTime zeitpunkt = QDateTime::fromString(QString::fromStdString(jetzt), Qt::ISODate);
    const QDate turniertag = QDate::fromString(QString::fromStdString(t.datum.substr(0, 10)), Qt::ISODate);
    a.vorbei = l.d.wettbewerb.status.compare(QLatin1String("Closed"), Qt::CaseInsensitive) == 0
               || (turniertag.isValid() && zeitpunkt.isValid() && zeitpunkt.addSecs(-6 * 3600).date() > turniertag);
    a.wdsfHatEndrunde = lage(l.quelle.last().name) >= 1000;
    a.endrundeDa = static_cast<qsizetype>(t.runden.size()) == l.quelle.size() && a.wdsfHatEndrunde;
    // Zu Ende, aber ohne vollständiges Ergebnis: Das bleibt offen, und der Bericht sagt, was zu tun ist.
    if ((a.vorbei || a.wdsfHatEndrunde) && !(a.endrundeDa && endergebnisSteht(t))) {
        QString grund = !a.wdsfHatEndrunde ? WdsfVeranstaltungslader::tr("die WDSF führt keine Endrunde") : WdsfVeranstaltungslader::tr("die Endrunde ist nicht übernommen");
        if (a.endrundeDa) {
            const Rundenergebnis e = werteRunde(t, t.runden.back());
            grund = e.fehler.empty() ? WdsfVeranstaltungslader::tr("in der Endrunde fehlen Wertungen") : QString::fromStdString(e.fehler.front());
        }
        l.b.ohneEndergebnis = grund;
        l.hinweis(WdsfVeranstaltungslader::tr("Kein vollständiges Endergebnis (%1); das Turnier bleibt offen. Bitte im Turnierfenster prüfen, fehlende Wertungen "
                      "ergänzen oder den Ausfall erfassen und das Turnier dort abschließen.").arg(grund));
    }
    return a;
}

// Kamen bei der WDSF alle weiter, ohne dass es hier nach Gleichstand aussieht, hat trotzdem niemand etwas nachträglich korrigiert.
void behalteFelder(const Ergebnislauf &l)
{
    Turnier &t = l.t;
    for (std::size_t i = 0; i + 1 < t.runden.size(); ++i)
        if (Runde &folge = t.runden[i + 1]; folge.feldBehalten.empty() && folge.startnummern == t.runden[i].startnummern && !folgefeldWarnung(t, static_cast<int>(i), l.regeln).empty())
            folge.feldBehalten = folge.startnummern;
}

// Der Ablauf steht an der letzten Runde bei der Wertung, mit Endergebnis beim Ergebnis: von dort geht es im Programm weiter.
void setzeAblauf(const Ergebnislauf &l, const Abschluss &a, const std::string &jetzt)
{
    Turnier &t = l.t;
    const std::string beginnVorher = t.ablauf.beginn;
    beginneTurnier(t, jetzt);
    beginneErsteRunde(t, jetzt); // geht gleich in die Wertung
    t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
    t.ablauf.schritt = Ablaufschritt::Wertung;
    begrenzeSchritt(t);
    if (a.endrundeDa && endergebnisSteht(t))
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis; // nichts mehr zu erfassen

    // Beginn und Ende kennt die WDSF nicht. Ist die Endrunde schon getanzt, wäre die Zeit der Übernahme als Beginn erfunden.
    if (a.wdsfHatEndrunde)
        t.ablauf.beginn = beginnVorher;
    // Vorbei und mit Endergebnis: abgeschlossen.
    if (a.endrundeDa && a.vorbei && endergebnisSteht(t)) {
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        // Frühere Fassungen trugen hier die Zeit der Übernahme ein; an einem anderen Tag hat das Turnier nicht begonnen.
        if (!t.datum.empty() && t.ablauf.beginn.substr(0, 10) != t.datum.substr(0, 10))
            t.ablauf.beginn.clear();
        ++l.b.abgeschlossen;
    }
}

// Plätze des Programms gegen die der WDSF, soweit das Turnier dort zu Ende ist.
void vergleichePlaetze(const Ergebnislauf &l)
{
    const Gesamtergebnis g = gesamtergebnisImTurnier(l.t, l.regeln);
    QStringList anders;
    int verglichen = 0;
    for (const WdsfTeilnehmer &p : l.d.teilnehmer) {
        const Meldung *m = l.meldungZu(p);
        if (!m || p.platz <= 0 || p.runden.isEmpty())
            continue;
        ++verglichen;
        const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &e) { return e.startnummer == m->startnummer; });
        if (z == g.zeilen.end() || z->platz.von != p.platz)
            anders << QStringLiteral("%1 (WDSF %2, Programm %3)")
                          .arg(m->startnummer).arg(p.platz).arg(z == g.zeilen.end() ? QStringLiteral("–") : QString::fromStdString(platzText(z->platz)));
    }
    l.b.plaetzeVerglichen += verglichen;
    l.b.plaetzeGleich += verglichen - static_cast<int>(anders.size());
    if (!anders.isEmpty())
        l.hinweis(WdsfVeranstaltungslader::tr("Plätze weichen von der WDSF ab bei Startnummer %1.").arg(anders.join(QStringLiteral(", "))));
}

} // namespace

bool uebernimmWdsfErgebnisse(Veranstaltung &, Turnier &t, const WdsfWettbewerbsdaten &d, const Regelwerk &regeln,
                             WdsfImportbericht &b, const std::string &jetzt)
{
    Ergebnislauf l{t, d, regeln, b, QStringLiteral("%1 %2").arg(QString::fromStdString(t.startgruppe), QString::fromStdString(t.turnierart)).simplified(), {}};
    if (!t.runden.empty()) {
        l.hinweis(WdsfVeranstaltungslader::tr("Das Turnier hat schon Runden; die Ergebnisse der WDSF wurden nicht übernommen."));
        return false;
    }
    b.toleranzGenannt.clear();
    if (!sammleRunden(l))
        return false;
    if (l.quelle.isEmpty())
        return true; // noch nichts getanzt
    setzeAnwesenheitUndFreilose(l);
    for (qsizetype i = 0; i < l.quelle.size(); ++i)
        if (!uebernimmRunde(l, i))
            break;
    const Abschluss a = pruefeAbschluss(l, jetzt);
    if (t.runden.empty())
        return false;
    behalteFelder(l);
    if (l.istRedance(static_cast<qsizetype>(t.runden.size()) - 1))
        l.hinweis(WdsfVeranstaltungslader::tr("Die letzte übernommene Runde ist eine Redance. Das Regelwerk im Programm führt keine Redance mehr; das Feld der "
                      "nächsten Runde (Gesetzte, direkt Qualifizierte und Qualifizierte der Redance) bitte von Hand prüfen."));
    setzeAblauf(l, a, jetzt);
    if (a.endrundeDa && endergebnisSteht(t))
        vergleichePlaetze(l);
    return true;
}

} // namespace tz
