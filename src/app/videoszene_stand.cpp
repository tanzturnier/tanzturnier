// Videoausgabe, erste Schicht: Zahlen, solange die Endrunde läuft – Punkte eines Paars (Kiss and Cry),
// Ergebnis nach jedem Tanz, Zwischenstand (Überblick in videoszene.h).
#include "videoszene_intern.h"

#include "anzeigenamen.h"
#include "flaggen.h"
#include "starterbezeichnung.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/formation.h"
#include "kern/gesamtergebnis.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace tz {

namespace {

// Beitrag einer Kategorie zur Tanzsumme, gerundet wie in werteAjs.
int ajsGewichtet(int tausendstel, int gewicht)
{
    return gewicht == 1000 ? tausendstel : static_cast<int>((static_cast<long long>(tausendstel) * gewicht + 500) / 1000);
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

} // namespace

// Kiss and Cry: die Kategorien eines Tanzes, dann Gesamt und Platz in diesem Tanz; die ersten
// `w.seite` Felder sind aufgedeckt. Noten einzelner Wertungsrichter stehen nie
// darin, und Punkte gibt es nur im Finale (WDSF Rules E.8.6).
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

namespace {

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

} // namespace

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

namespace {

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

} // namespace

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

namespace {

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

} // namespace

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

} // namespace tz
