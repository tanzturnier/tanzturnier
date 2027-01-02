// Listen für Moderation und Siegerehrung: Siegerehrungsliste je
// Turnier, Vorstellungsliste je Runde, Medaillenspiegel der Veranstaltung.
//
// Keine eigene Auswertung: Plätze kommen aus dem Endstand des Kerns
// (endstandDesTurniers: eigene Plätze auch bei gemeinsam getanzten Turnieren), die Prüfung
// „Endergebnis steht fest“ ist die der Ergebnisliste (endrundeOffen) bzw. der
// AJS-Ergebnisliste, die Auswahl der vorzustellenden Paare die der
// Tablet-Seite (kern/vorstellung.h).
#include "druck.h"
#include "intern.h"
#include "kern/qsatz.h"
#include "kern/equality.h"
#include "kern/verfahren.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/beschluss.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/vorstellung.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

namespace tz {

using namespace druckintern;

namespace {

int endrundenIndex(const Turnier &t)
{
    return indexDerPlatzierungsrunde(t);
}

// Feststehendes Endergebnis für die Siegerehrung: platzierte Paare (ohne
// Disqualifizierte), bester Platz zuerst; sonst `fehler`.
struct Endstand {
    QString fehler;
    int runde = -1;
    std::vector<Ergebniszeile> zeilen;
    bool mitDisqualifikation = false;
    const Turnier *getanzt = nullptr; // wo Runden und Meldungen stehen (führendes Turnier einer Kombination)
};

Endstand endstand(const Veranstaltung &v, const Turnier &eigenes)
{
    Endstand e;
    const Turnierendstand stand = endstandDesTurniers(v, eigenes);
    const Turnier &t = *stand.getanzt;
    e.getanzt = &t;
    if (istSichtung(t)) {
        e.fehler = QSATZ("Eine Sichtung vergibt keine Plätze, eine Siegerehrung gibt es nicht. Die Klassen stehen in der Ergebnisliste.");
        return e;
    }
    e.runde = endrundenIndex(t);
    if (e.runde < 0 || t.runden[static_cast<std::size_t>(e.runde)].startnummern.empty()) {
        e.fehler = QSATZ("Das Turnier hat noch keine Endrunde.");
        return e;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(e.runde)];
    if (istAjsRunde(r)) {
        if (!werteRunde(t, r).auswertbar) {
            e.fehler = QSATZ("Die AJS-Endrunde ist noch nicht auswertbar.");
            return e;
        }
    } else if (const QString f = endrundeOffen(v, t); !f.isEmpty()) {
        e.fehler = f; // dieselbe Prüfung wie die Ergebnisliste
        return e;
    }
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    // Eine angesetzte Stichrunde entscheidet das Endergebnis mit.
    if (const std::string f = stichrundeHaeltErgebnisAuf(t, regeln); !f.empty()) {
        e.fehler = q(f);
        return e;
    }
    for (const Ergebniszeile &z : stand.ergebnis.zeilen) {
        if (!stehtAufSiegerehrungsliste(stand, z))
            continue;
        if (z.status != Ergebnisstatus::Platziert || z.platz.ohnePlatz()) {
            e.mitDisqualifikation = true;
            continue;
        }
        e.zeilen.push_back(z);
    }
    if (e.zeilen.empty())
        e.fehler = mitBezeichnung(QSATZ("Die Endrunde hat keine platzierten Paare."));
    return e;
}

// Spalten LTV und Nation nur, wenn sie etwas unterscheiden: LTV, sobald einer
// erfasst ist; Nation erst bei mindestens zwei verschiedenen.
// WDSF: Die Paare starten für ihre Nation, ein LTV steht dort nie.
// Zentriert, weil solche Spalten so breit werden wie ihr Inhalt: In der großen Schrift wären sie sonst gekürzt (R4-MT-1).
void landSpalten(const Turnier &t, const std::vector<const Starter *> &starter, bool &ltv, bool &nation)
{
    std::set<std::string> nationen;
    ltv = false;
    for (const Starter *s : starter) {
        if (!s)
            continue;
        ltv |= !s->verein.ltv.empty();
        if (!s->verein.nation.empty())
            nationen.insert(s->verein.nation);
    }
    if (verbandDesTurniers(t) == Verband::WDSF)
        ltv = false;
    nation = nationen.size() >= 2;
}

// Vermerk aus erfassten Daten: Sonderstart der Meldung (F I 6.6,
// C 16.3.4) und wirksamer Aufstieg durch Beschluss (F I 7.2.4). Aus dem Platz
// allein wird nie ein Aufstieg abgeleitet.
QString vermerk(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g, int nummer,
                const Beschlussangaben &angaben)
{
    QStringList l;
    if (const Meldung *m = findeMeldung(t, nummer))
        if (const QString s = sonderstartText(m->sonderstart); !s.isEmpty())
            l << s;
    if (beschlussWirksam(t, regeln, g, nummer, angaben))
        l << tx("Aufstieg durch Beschluss");
    return l.join(QStringLiteral(", "));
}

} // namespace

// --- Siegerehrungsliste ------------------------------------------------------

namespace {

// Spalten „LTV“ und „Nation“, soweit sie gebraucht werden (landSpalten).
struct Herkunftsspalten {
    bool ltv = false, nation = false;

    Herkunftsspalten(const Turnier &t, const std::vector<const Starter *> &starter) { landSpalten(t, starter, ltv, nation); }
    void setzeSpalten(Abschnitt &a) const
    {
        if (ltv)
            a.spalten.append({tx("LTV"), 0.9, false, true});
        if (nation)
            a.spalten.append({tx("Nation"), 0.9, false, true});
    }
    void setzeZellen(Zeile &z, const Starter *s) const
    {
        if (ltv)
            z.zellen << (s ? q(s->verein.ltv) : QString());
        if (nation)
            z.zellen << (s ? q(s->verein.nation) : QString());
    }
};

} // namespace

Dokument siegerehrungsliste(const Veranstaltung &v, int turnierIndex, bool abPlatzEins, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, turnierIndex);
    Dokument d = kopf(v, turnierIndex, Liste::Siegerehrungsliste);
    if (!d.fehler.isEmpty())
        return d;
    d.grosseSchrift = true;
    Endstand e = endstand(v, v.turniere[static_cast<std::size_t>(turnierIndex)]);
    if (!e.fehler.isEmpty()) {
        d.fehler = e.fehler;
        return d;
    }
    const Turnier &t = *e.getanzt;
    d.runde = rundeText(t, e.runde);
    std::stable_sort(e.zeilen.begin(), e.zeilen.end(), [abPlatzEins](const Ergebniszeile &a, const Ergebniszeile &b) {
        if (a.platz.von != b.platz.von)
            return abPlatzEins ? a.platz.von < b.platz.von : a.platz.von > b.platz.von;
        return a.startnummer < b.startnummer;
    });
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln); // Aufstiege wie bei der Erfassung (gemeinsames Ergebnis)
    std::vector<const Starter *> starter;
    QStringList vermerke;
    const Beschlussangaben angaben = beschlussangaben(v, t);
    for (const Ergebniszeile &z : e.zeilen) {
        starter.push_back(starterMitNummer(v, t, z.startnummer));
        vermerke << vermerk(t, regeln, g, z.startnummer, angaben);
    }
    const Herkunftsspalten herkunft(t, starter);
    const bool mitVermerk = std::any_of(vermerke.begin(), vermerke.end(), [](const QString &s) { return !s.isEmpty(); });

    Abschnitt a;
    a.zeilenFaktor = 1.4; // zum Ablesen am Mikrofon
    a.spalten = {{tx("Platz"), 0.9, true}, {tx("Nr."), 0.6, true}, {tx("Paar"), 4.6}, {tx("Verein"), 3.6}};
    herkunft.setzeSpalten(a);
    if (mitVermerk)
        a.spalten.append({tx("Vermerk"), 3.2}); // „mittanzender“ passt in der großen Schrift in eine Zeile
    for (std::size_t i = 0; i < e.zeilen.size(); ++i) {
        const Ergebniszeile &z = e.zeilen[i];
        const Starter *s = starter[i];
        Zeile zeile;
        zeile.hervorheben = z.platz.von == 1;
        zeile.zellen << platzAusgabe(platzText(z.platz)) << QString::number(z.startnummer)
                     << (s ? paar(*s) : QString()) << vereinOderNation(t, s);
        herkunft.setzeZellen(zeile, s);
        if (mitVermerk)
            zeile.zellen << vermerke.at(static_cast<qsizetype>(i));
        a.zeilen << zeile;
    }
    a.hinweise << (abPlatzEins ? tx("Siegerehrung von Platz 1 abwärts.")
                               : tx("Siegerehrung vom letzten Endrundenplatz zu Platz 1."));
    if (e.mitDisqualifikation)
        a.hinweise << tx("Disqualifizierte Paare stehen nicht auf der Liste.");
    if (mitVermerk)
        a.hinweise << tx("Vermerk = erfasste Angabe (Sonderstart, Aufstieg durch Beschluss); ohne Angabe kein "
                         "Vermerk.");
    d.abschnitte << a;
    return d;
}

// --- Vorstellungsliste -------------------------------------------------------

namespace {

// „Tänze: Langsamer Walzer, …“
QString tanzfolge(const std::vector<std::string> &taenze)
{
    QStringList l; // R2-MT-6
    for (const auto &tanz : taenze)
        l << tanzName(tanz);
    return tx("Tänze: %1").arg(l.join(QStringLiteral(", ")));
}

Abschnitt vorstellungDerPaare(const Veranstaltung &v, const Turnier &t, const Vorstellung &vor)
{
    std::vector<const Starter *> starter;
    for (int nr : vor.startnummern)
        starter.push_back(starterMitNummer(v, t, nr));
    const Herkunftsspalten herkunft(t, starter);
    Abschnitt a;
    a.zeilenFaktor = 1.4; // zum Ablesen am Mikrofon
    a.spalten = {{tx("Nr."), 0.7, true}, {tx("Paar"), 5}, {tx("Verein"), 4}};
    herkunft.setzeSpalten(a);
    for (std::size_t i = 0; i < vor.startnummern.size(); ++i) {
        const Starter *s = starter[i];
        Zeile z;
        z.zellen << QString::number(vor.startnummern[i]) << (s ? paar(*s) : QString())
                 << vereinOderNation(t, s);
        herkunft.setzeZellen(z, s);
        a.zeilen << z;
    }
    a.hinweise << (vor.aufrufreihenfolge ? tx("Aufruf in der ausgelosten Startreihenfolge.")
                                         : tx("Reihenfolge nach Startnummer."))
                      + u' ' + tx("%1 Paare.").arg(vor.startnummern.size()) + u' ' + tx("Ohne Wertungen und Plätze.");
    return a;
}

Abschnitt vorstellungDerStichrunde(const Veranstaltung &v, const Turnier &t, const Stichrunde &s)
{
    Abschnitt x;
    x.ueberschrift = q(stichrundenName(s));
    x.zeilenFaktor = 1.4;
    x.zusammenhalten = true;
    x.spalten = {{tx("Nr."), 0.7, true}, {tx("Paar"), 5}, {tx("Verein"), 4}};
    for (int nr : s.startnummern) {
        const Starter *st = starterMitNummer(v, t, nr);
        x.zeilen.append({{QString::number(nr), st ? paar(*st) : QString(), vereinOderNation(t, st)}});
    }
    x.hinweise << tanzfolge(taenzeDerStichrunde(t, s));
    return x;
}

// Duell-Finale: je Tanz, wer gegen wen antritt, mit Namen zum Ansagen. `da`: wer antritt.
QList<Abschnitt> duellabschnitte(const Veranstaltung &v, const Turnier &t, const Runde &r, const std::vector<int> &da)
{
    const auto &taenze = effektiveTaenze(t, r);
    const auto name = [&](int nr) {
        const Starter *s = starterMitNummer(v, t, nr);
        return QString::number(nr) + (s ? QStringLiteral("  ") + paar(*s) : QString());
    };
    QList<Abschnitt> l;
    for (std::size_t ti = 0; ti < taenze.size() && ti < r.auslosung.gruppen.size(); ++ti) {
        Abschnitt x;
        x.ueberschrift = tx("Duelle: %1").arg(tanzName(taenze[ti]));
        x.zeilenFaktor = 1.4;
        x.zusammenhalten = true;
        x.spalten = {{tx("Duell"), 0.7, true}, {tx("Paar"), 5}, {tx("gegen"), 5}};
        for (std::vector<int> duell : r.auslosung.gruppen[ti]) {
            std::erase_if(duell, [&](int nr) { return std::find(da.begin(), da.end(), nr) == da.end(); });
            if (!duell.empty())
                x.zeilen.append({{QString::number(x.zeilen.size() + 1), name(duell[0]), duell.size() > 1 ? name(duell[1]) : tx("tanzt allein")}});
        }
        l << x;
    }
    return l;
}

} // namespace

Dokument vorstellungsliste(const Veranstaltung &v, int turnierIndex, int rundenIndex, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    const Bezeichnungsrahmen bezeichnungsrahmen(v, turnierIndex);
    Dokument d = kopf(v, turnierIndex, Liste::Vorstellungsliste);
    if (!d.fehler.isEmpty())
        return d;
    d.grosseSchrift = true;
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
    if (rundenIndex < 0) {
        d.fehler = QSATZ("Bitte eine Runde wählen.");
        return d;
    }
    if (rundenIndex >= static_cast<int>(t.runden.size())) {
        d.fehler = QSATZ("Die Runde ist erst geplant und noch nicht angelegt.");
        return d;
    }
    static const Regelwerk ohnePlan; // angelegte Runde: Name hängt nicht von der Rundentabelle ab
    d.runde = rundeText(t, rundenIndex, ohnePlan);
    const Vorstellung vor = vorstellung(t, rundenIndex);
    if (vor.startnummern.empty()) {
        d.fehler = mitBezeichnung(QSATZ("Die Runde hat keine Paare."));
        return d;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(rundenIndex)];
    d.abschnitte << vorstellungDerPaare(v, t, vor);
    d.abschnitte.last().hinweise << tanzfolge(effektiveTaenze(t, r));
    // MT3-4: Angesetzte, noch offene Stichrunden mit Paaren und Tänzen zum Aufrufen.
    for (const Stichrunde &s : t.stichrunden)
        if (!stichrundeUeberholt(t, s) && !werteStichrundeImTurnier(t, s, regelnDesTurniers(v, t)).auswertbar)
            d.abschnitte << vorstellungDerStichrunde(v, t, s);
    if (istDuellfinale(r) && duelleGelost(t, r))
        d.abschnitte << duellabschnitte(v, t, r, vor.startnummern);
    return d;
}

// --- Medaillenspiegel --------------------------------------------------------

namespace druckintern {

namespace {

struct Medaillen {
    int gold = 0, silber = 0, bronze = 0;
    void zaehle(int platz) { ++(platz == 1 ? gold : platz == 2 ? silber : bronze); }
    auto rangfolge() const { return std::make_tuple(-gold, -silber, -bronze); }
};

using Medaillenstand = std::map<QString, Medaillen>;

struct Medaillenwertung {
    Medaillenstand vereine, ltvs, nationen;
    QStringList eingeflossen, offen, ohneEnde; // Turniere für die Legende

    void nimm(const Veranstaltung &v, std::size_t ti);
    void zaehle(const Veranstaltung &v, const Turnier &t, const std::vector<Ergebniszeile> &zeilen);
};

// `t`: getanztes Turnier, bei gemeinsam getanzten das führende.
void Medaillenwertung::zaehle(const Veranstaltung &v, const Turnier &t, const std::vector<Ergebniszeile> &zeilen)
{
    for (const Ergebniszeile &z : zeilen) {
        const int platz = z.platz.von; // geteilter Platz 3.–4.: Bronze für jedes Paar
        if (platz < 1 || platz > 3)
            continue;
        const Starter *s = starterMitNummer(v, t, z.startnummer);
        vereine[s && !s->verein.name.empty() ? q(s->verein.name) : tx("(ohne Verein)")].zaehle(platz);
        if (s && !s->verein.ltv.empty() && !(verbandDesTurniers(t) == Verband::WDSF))
            ltvs[q(s->verein.ltv)].zaehle(platz);
        if (s && !s->verein.nation.empty())
            nationen[q(s->verein.nation)].zaehle(platz);
    }
}

void Medaillenwertung::nimm(const Veranstaltung &v, std::size_t ti)
{
    const Turnier &eigenes = v.turniere[ti];
    const Turnier *fuehrend = fuehrendesTurnier(v, eigenes);
    const Turnier &t = fuehrend ? *fuehrend : eigenes; // gemeinsam getanzt: Stand und Meldungen des führenden
    const bool gemeldet = std::any_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) { return ursprungDerMeldung(t, m) == eigenes.id; });
    const Turnierzustand stand = turnierstand(t).zustand;
    if (stand == Turnierzustand::Ausgefallen || !gemeldet || istSichtung(t))
        return;
    const QString legende = QStringLiteral("%1 = %2").arg(ti + 1).arg(kurzTitel(eigenes, static_cast<int>(ti)));
    const bool abgeschlossen = stand == Turnierzustand::Abgeschlossen;
    const Endstand e = abgeschlossen ? endstand(v, eigenes) : Endstand{QStringLiteral("offen"), -1, {}, false, nullptr};
    if (e.fehler.isEmpty()) {
        eingeflossen << legende;
        zaehle(v, t, e.zeilen);
        return;
    }
    // Ergebnis da, aber nicht abgeschlossen: vor der Siegerehrung nicht in die Moderation.
    const bool steht = abgeschlossen || (stand == Turnierzustand::Laeuft && endergebnisSteht(t));
    (steht ? ohneEnde : offen) << legende;
}

Abschnitt medaillentabelle(const QString &ueberschrift, const QString &spalte, const Medaillenstand &m)
{
    std::vector<std::pair<QString, Medaillen>> l(m.begin(), m.end());
    std::stable_sort(l.begin(), l.end(), [](const auto &a, const auto &b) { return a.second.rangfolge() < b.second.rangfolge(); });
    Abschnitt a;
    a.ueberschrift = ueberschrift;
    a.spalten = {{tx("Rang"), 0.7, true},  {spalte, 5},
                 {tx("Gold"), 1.0, true},  {tx("Silber"), 1.0, true},
                 {tx("Bronze"), 1.0, true}, {tx("Gesamt"), 1.0, true}};
    int rang = 0;
    for (std::size_t i = 0; i < l.size(); ++i) {
        const Medaillen &z = l[i].second;
        if (i == 0 || l[i - 1].second.rangfolge() != z.rangfolge())
            rang = static_cast<int>(i) + 1; // gleiche Medaillen: gleicher Rang
        a.zeilen.append({{ordnungszahl(QString::number(rang)), l[i].first, QString::number(z.gold),
                          QString::number(z.silber), QString::number(z.bronze),
                          QString::number(z.gold + z.silber + z.bronze)}});
    }
    return a;
}

} // namespace

Dokument medaillenspiegelInhalt(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::Medaillenspiegel);
    Medaillenwertung w;
    for (std::size_t ti = 0; ti < v.turniere.size(); ++ti)
        w.nimm(v, ti);
    if (w.eingeflossen.isEmpty() && !w.ohneEnde.isEmpty()) {
        d.fehler = QSATZ("Es liegen Ergebnisse vor, aber bei keinem Turnier ist das Turnierende gesetzt. Der "
                                  "Medaillenspiegel zählt ein Turnier erst nach „Turnier abschließen“ im Reiter „Abschluss“.");
        return d;
    }
    if (w.eingeflossen.isEmpty()) {
        d.fehler = QSATZ("Noch kein Turnier ist abgeschlossen; der Medaillenspiegel braucht mindestens ein "
                                  "feststehendes Endergebnis.");
        return d;
    }
    d.abschnitte << medaillentabelle(tx("Nach Vereinen"), tx("Verein"), w.vereine);
    d.abschnitte.last().hinweise << tx("Gold = Platz 1, Silber = Platz 2, Bronze = Platz 3 der Endrunde; geteilte Plätze "
                                       "zählen für jedes Paar (zwei Paare auf Platz 3 = zwei Bronze). Sortiert nach Gold, "
                                       "Silber, Bronze.");
    if (!w.ltvs.empty())
        d.abschnitte << medaillentabelle(tx("Nach Landesverbänden"), tx("LTV"), w.ltvs);
    if (w.nationen.size() >= 2)
        d.abschnitte << medaillentabelle(tx("Nach Nationen"), tx("Nation"), w.nationen);
    Abschnitt &letzter = d.abschnitte.last();
    letzter.hinweise << tx("Eingeflossene Turniere: ") + w.eingeflossen.join(QStringLiteral("; "));
    if (!w.offen.isEmpty())
        letzter.hinweise << tx("Nicht berücksichtigt (nicht abgeschlossen oder Endergebnis offen): ")
                                + w.offen.join(QStringLiteral("; "));
    if (!w.ohneEnde.isEmpty())
        letzter.hinweise << tx("Nicht berücksichtigt (Ergebnis liegt vor, Turnierende noch offen): ")
                                + w.ohneEnde.join(QStringLiteral("; "));
    return d;
}

} // namespace druckintern

Dokument medaillenspiegel(const Veranstaltung &v, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    return medaillenspiegelInhalt(v);
}

} // namespace tz
