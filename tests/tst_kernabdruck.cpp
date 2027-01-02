// Abdruck der Rechen- und Prüffunktionen des Kerns: Zufällige, auch unstimmige Eingaben mit festem Startwert, die
// Ergebnisse und Meldungen als Text. Hält das Verhalten fest, bevor und während große Funktionen zerlegt werden.
//
// Je Bereich eine Referenz unter tests/daten/kernabdruck/<bereich>.txt. Ergänzt tst_vergleichslauf: dort regelgerecht
// gespielte Turniere, hier auch Lücken, Widersprüche und Sonderfälle. Alle Daten sind erfunden.
//
// Referenz neu schreiben, nur nach einer gewollten Änderung: TANZTURNIER_KERNABDRUCK_NEU=1, danach den Unterschied
// durchsehen. Bei einer Abweichung liegt die aktuelle Ausgabe im Arbeitsordner (kernabdruck-ist/).
//
// Eigener Zufallsgenerator (splitmix64), damit alle Plattformen dasselbe ausgeben. Zufallszahlen deshalb nie zweimal
// in einer Argumentliste ziehen: Deren Reihenfolge legt C++ nicht fest.

#include "testregelwerk.h"

#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/ablaufplan.h"
#include "kern/abschluss.h"
#include "kern/ajs.h"
#include "kern/ajsabweichung.h"
#include "kern/aufstellung.h"
#include "kern/aufstieg.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/beschluss.h"
#include "kern/checkin.h"
#include "kern/digivergleich.h"
#include "kern/doppelstart.h"
#include "kern/eingabemaske.h"
#include "kern/engine.h"
#include "kern/equality.h"
#include "kern/errechnetekombination.h"
#include "kern/formation.h"
#include "kern/freigabe.h"
#include "kern/kombiniert.h"
#include "kern/ligatabelle.h"
#include "kern/paarsperre.h"
#include "kern/partnerlosung.h"
#include "kern/personalplan.h"
#include "kern/phasenstand.h"
#include "kern/planoptimierung.h"
#include "kern/planregeln.h"
#include "kern/platzabweichung.h"
#include "kern/programm.h"
#include "kern/punktzettel.h"
#include "kern/rundenablauf.h"
#include "kern/serienwertung.h"
#include "kern/skating.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/startbuch.h"
#include "kern/startbuchpunkte.h"
#include "kern/startgeld.h"
#include "kern/startnummern.h"
#include "kern/stichrunde.h"
#include "kern/testmodus.h"
#include "kern/uebersicht.h"
#include "kern/veranstaltungspruefung.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QtTest>

#include <cstdint>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace tz;

namespace {

struct Zufall {
    std::uint64_t s;
    explicit Zufall(std::uint64_t startwert) : s(startwert) {}
    int bis(int n) // 0..n-1
    {
        std::uint64_t z = (s += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        z ^= z >> 31;
        return n <= 0 ? 0 : static_cast<int>(z % static_cast<std::uint64_t>(n));
    }
    bool prozent(int p) { return bis(100) < p; }
    template<class T> auto &aus(T &l) { return l[static_cast<std::size_t>(bis(static_cast<int>(std::size(l))))]; }
    template<class T> void mische(std::vector<T> &l)
    {
        for (std::size_t i = l.size(); i > 1; --i)
            std::swap(l[i - 1], l[static_cast<std::size_t>(bis(static_cast<int>(i)))]);
    }
    std::vector<int> folge(int n, int ab = 1)
    {
        std::vector<int> l(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            l[static_cast<std::size_t>(i)] = ab + i;
        mische(l);
        return l;
    }
};

using Aus = std::ostringstream;

std::string zahl(double d) { return QString::number(d, 'f', 3).toStdString(); }

template<class T> std::string liste(const std::vector<T> &l)
{
    Aus o;
    for (std::size_t i = 0; i < l.size(); ++i)
        o << (i ? "," : "") << l[i];
    return o.str();
}

std::string text(const Platzbereich &p) { return std::to_string(p.von) + "-" + std::to_string(p.bis); }

void saetze(Aus &o, const char *was, const std::vector<std::string> &l)
{
    for (const std::string &x : l)
        o << "  " << was << ": " << x << "\n";
}

std::string abdruck(const Veranstaltung &v)
{
    return QCryptographicHash::hash(QJsonDocument(nachJson(v)).toJson(QJsonDocument::Compact), QCryptographicHash::Md5).toHex().left(12).toStdString();
}

// --- Gesamtergebnis ----------------------------------------------------------------

void zeige(Aus &o, const Gesamtergebnis &g)
{
    for (const Ergebniszeile &z : g.zeilen)
        o << "  " << z.startnummer << " " << text(z.platz) << " r" << z.letzteRunde << " k" << z.kreuze << " e" << zahl(z.endplatz) << " s"
          << static_cast<int>(z.status) << " g" << z.geschlagen << " f" << z.freierPlatz << (z.nachStichrunde ? " stich" : "")
          << (z.richtung == Rangrichtung::NiedrigerBesser ? " niedrig" : "") << "\n";
    saetze(o, "hinweis", g.hinweise);
}

Rundenteilnahme zufallsteilnahme(Zufall &z, const std::vector<int> &feld, int ri, int runden)
{
    Rundenteilnahme r;
    r.startnummern = feld;
    r.endrunde = ri + 1 == runden ? z.prozent(85) : z.prozent(15);
    if (z.prozent(20))
        r.richtung = Rangrichtung::NiedrigerBesser;
    for (std::size_t i = 0; i < feld.size(); ++i) {
        const int kreuze = z.bis(12);
        r.kreuze.push_back(kreuze - (z.prozent(4) ? 12 : 0));
        r.endplaetze.push_back(z.prozent(4) ? 0 : 1 + z.bis(static_cast<int>(feld.size()) * 2) / 2.0);
    }
    if (z.prozent(20))
        r.rangschluessel = r.kreuze;
    if (z.prozent(10) && !r.kreuze.empty())
        r.kreuze.pop_back();
    if (z.prozent(20))
        for (std::size_t i = 0; i < feld.size(); ++i)
            r.feinrang.push_back(z.bis(3));
    if (z.prozent(8))
        r.plaetzeAb = 1 + z.bis(9);
    if (z.prozent(15))
        r.anschliessendAn = z.bis(runden + 1);
    if (z.prozent(10))
        r.feldAus = z.bis(runden);
    if (z.prozent(15))
        r.direktWeiter = {z.bis(20), 21};
    if (z.prozent(25) && !feld.empty())
        r.letzte = {z.aus(feld)};
    return r;
}

void gesamtergebnis(Aus &o, Zufall &z)
{
    const int runden = z.bis(6);
    std::vector<int> feld = z.folge(1 + z.bis(14));
    const std::vector<int> alle = feld;
    std::vector<Rundenteilnahme> l;
    for (int ri = 0; ri < runden; ++ri) {
        l.push_back(zufallsteilnahme(z, feld, ri, runden));
        feld.resize(feld.size() - static_cast<std::size_t>(z.bis(static_cast<int>(feld.size() + 1) / 2 + 1)));
        if (z.prozent(10))
            feld.push_back(20 + ri);
    }
    std::vector<int> dq;
    for (int i = z.bis(4); i > 0; --i)
        dq.push_back(z.aus(alle));
    const int schalter = z.bis(16);
    o << "runden " << runden << " schalter " << schalter << " dq " << liste(dq) << "\n";
    const Gesamtergebnis g = setzeGesamtergebnis(l, dq, schalter & 1, schalter & 2, schalter & 4, schalter & 8);
    zeige(o, g);
    const Stichrundenbedarf b = pruefeStichrunde(g, z.bis(6));
    o << "  stichrunde " << b.noetig << b.gleichstandInEndrunde << " " << liste(b.startnummern) << " " << text(b.umstritten) << " " << b.freiePlaetze << "\n";
}

// --- Skating -----------------------------------------------------------------------

std::vector<TanzWertungen> zufallsplaetze(Zufall &z, int paare, int richter, int taenze)
{
    std::vector<TanzWertungen> l;
    const int streuung = z.bis(4);
    for (int d = 0; d < taenze; ++d) {
        TanzWertungen tanz(static_cast<std::size_t>(paare), std::vector<int>(static_cast<std::size_t>(richter)));
        for (int w = 0; w < richter; ++w) {
            std::vector<int> p = z.folge(paare);
            if (streuung)
                std::sort(p.begin(), p.end());
            for (int i = 0; i < streuung && paare > 1; ++i) {
                const auto k = static_cast<std::size_t>(z.bis(paare - 1));
                std::swap(p[k], p[k + 1]);
            }
            for (std::size_t s = 0; s < p.size(); ++s)
                tanz[s][static_cast<std::size_t>(w)] = p[s];
        }
        l.push_back(std::move(tanz));
    }
    return l;
}

// Einzelne Fehler: falscher, doppelter oder fehlender Platz, Zeile oder Spalte zu wenig.
void stoere(Zufall &z, std::vector<TanzWertungen> &l)
{
    for (int i = z.bis(3); i > 0 && !l.empty(); --i) {
        TanzWertungen &tanz = z.aus(l);
        if (tanz.empty())
            continue;
        std::vector<int> &zeile = z.aus(tanz);
        if (!zeile.empty())
            z.aus(zeile) = z.bis(9) - 1;
        if (z.prozent(10) && !zeile.empty())
            zeile.pop_back();
        if (z.prozent(10))
            tanz.pop_back();
    }
}

void zeige(Aus &o, const std::vector<Endplatz> &l)
{
    for (const Endplatz &p : l)
        o << "  " << zahl(p.summe) << " " << zahl(p.platz) << " regel " << p.regel << (p.geteilt ? " geteilt" : "") << "\n";
}

void skating(Aus &o, Zufall &z)
{
    const int paare = z.bis(9), richter = 1 + z.bis(9), taenze = z.bis(6);
    std::vector<TanzWertungen> w = zufallsplaetze(z, paare, richter, taenze);
    o << paare << " Paare, " << richter << " Wertungsrichter, " << taenze << " Tänze\n";
    std::vector<std::vector<double>> tanzplaetze;
    for (const TanzWertungen &tanz : w) {
        tanzplaetze.push_back(werteTanz(tanz));
        o << "  tanz " << liste(tanzplaetze.back()) << "\n";
    }
    if (z.prozent(5) && !tanzplaetze.empty())
        tanzplaetze.back().push_back(1);
    std::vector<Skatingschritt> schritte;
    zeige(o, werteSumme(tanzplaetze, w, z.prozent(80) ? &schritte : nullptr));
    for (const Skatingschritt &x : schritte) {
        o << "  regel " << x.regel << " platz " << x.platz << " " << liste(x.starter) << " -> " << liste(x.sieger);
        for (const auto &s : x.spalten)
            o << " | " << s.platz << ": " << liste(s.anzahl) << " / " << liste(s.summe);
        o << "\n";
    }
    stoere(z, w);
    saetze(o, "prüfung", pruefeEndrunde(w));
}

void endrundenausfaelle(Aus &o, Zufall &z)
{
    const int paare = 1 + z.bis(8), richter = 1 + z.bis(5), taenze = 1 + z.bis(4);
    std::vector<TanzWertungen> w = zufallsplaetze(z, paare, richter, taenze);
    std::vector<Endrundenausfall> aus;
    for (int i = z.bis(4); i > 0; --i) {
        Endrundenausfall a;
        a.starter = z.bis(paare + 1);
        a.starter -= z.prozent(3) ? 1 : 0;
        a.abTanz = z.bis(taenze + 1);
        aus.push_back(a);
        if (a.starter >= 0 && a.starter < paare && z.prozent(70))
            for (int d = a.abTanz; d < taenze; ++d)
                w[static_cast<std::size_t>(d)][static_cast<std::size_t>(a.starter)].assign(static_cast<std::size_t>(richter), 0);
    }
    std::vector<Endrundenlift> lifts;
    for (int i = z.bis(4); i > 0; --i) {
        Endrundenlift x;
        x.tanz = z.bis(taenze);
        x.starter = z.bis(paare);
        x.wertungsrichter = z.bis(richter);
        lifts.push_back(x);
        if (z.prozent(70))
            w[static_cast<std::size_t>(x.tanz)][static_cast<std::size_t>(x.starter)][static_cast<std::size_t>(x.wertungsrichter)] = 0;
    }
    stoere(z, w);
    o << paare << " Paare, " << richter << " Wertungsrichter, " << taenze << " Tänze, " << aus.size() << " Ausfälle, " << lifts.size() << " Lifts\n";
    saetze(o, "fehler", pruefeEndrundeMitAusfaellen(w, aus, lifts, z.prozent(50) ? std::vector<std::string>{"Tango", "Rumba"} : std::vector<std::string>{}));
}

// --- Schnitte ----------------------------------------------------------------------

const Regelwerk &zufallsregelwerk(Zufall &z)
{
    std::vector<const Regelwerk *> l;
    for (const Regelwerk *r : angemeldeteRegelwerke())
        if (r->herkunft == Regelherkunft::Mitgeliefert)
            l.push_back(r);
    std::sort(l.begin(), l.end(), [](const auto *a, const auto *b) { return a->verband + a->fassung < b->verband + b->fassung; });
    return *z.aus(l);
}

void schnitte(Aus &o, Zufall &z)
{
    const Regelwerk &rw = zufallsregelwerk(z);
    const int n = 2 + (z.prozent(70) ? z.bis(13) : z.bis(60));
    std::vector<int> summen;
    const int stufen = 2 + z.bis(n + 3);
    for (int i = 0; i < n; ++i)
        summen.push_back(z.bis(stufen));
    const int teiler = 1 + (z.prozent(50) ? 5 : z.bis(n));
    Schnittrahmen r;
    r.paareDerVorrunde = z.prozent(30) ? n : n + z.bis(30);
    r.getanzteZwischenrunden = z.bis(4);
    r.gleichstandAmTeilerVorher = z.prozent(20);
    r.auswahlDurchTurnierleiter = z.prozent(20);
    r.paareImTurnier = z.prozent(50) ? 0 : r.paareDerVorrunde + z.bis(4);
    r.gesetzteFuerNaechsteRunde = z.prozent(85) ? 0 : 1 + z.bis(3);
    r.turnierart = z.prozent(80) ? "Standard" : "Kombination";
    r.regeln = &rw;
    Vorrundenergebnis e = ergebnisAusKreuzsummen(summen, teiler);
    e.abwesend = z.prozent(90) ? 0 : 1;
    const Schnittanalyse a = analysiereSchnitte(e, teiler, r, rw);
    o << rw.verband << " " << rw.fassung << ": " << n << " Paare, Teiler " << teiler << ", " << r.getanzteZwischenrunden << " Zwischenrunden, Vorrunde "
      << r.paareDerVorrunde << ", Summen " << liste(summen) << "\n  vorschlag " << a.vorschlag << " höchstens " << a.maxZwischenrunden << "\n";
    for (const Schnittoption &x : a.optionen)
        o << "  " << x.paare << (x.ziel == Rundenziel::Endrunde ? " E " : " Z ") << static_cast<int>(x.zulaessigkeit) << " " << x.begruendung << "\n";
    for (int k = 0; k < 3; ++k) {
        const int paare = a.optionen.empty() || z.prozent(25) ? z.bis(n + 2) : z.aus(a.optionen).paare;
        bool nurHinweis = true;
        const auto l = pruefeSchnittwahl(a, paare, z.prozent(50) ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde, &nurHinweis);
        o << "  wahl " << paare << " " << nurHinweis << "\n";
        saetze(o, "grund", l);
    }
}

// --- Absolute Wertung --------------------------------------------------------------

void zeige(Aus &o, const AjsAuswertung &e)
{
    o << "  art " << static_cast<int>(e.art) << e.niedrigerBesser << " vollständig " << e.vollstaendig << " auswertbar " << e.auswertbar << " folge "
      << liste(e.rangfolge) << "\n";
    saetze(o, "fehler", e.fehler);
    saetze(o, "hinweis", e.hinweise);
    for (const AjsPaarergebnis &p : e.paare) {
        o << "  " << p.startnummer << " " << p.gesamt << " " << text(p.platz) << " k" << p.klasse << " b" << p.buchstaben << "/" << p.punktsumme << "/" << p.redance
          << " bis" << p.gewertetBis << " " << p.letzter << p.disqualifiziert << p.nichtAngetreten << " sk" << zahl(p.skating.platz) << "/" << p.skating.regel;
        for (const AjsTanzergebnis &d : p.taenze) {
            o << " [" << static_cast<int>(d.art) << " " << d.summe << "-" << d.abzug << " " << zahl(d.tanzplatz);
            for (const AjsKomponentenergebnis &k : d.komponenten) {
                o << " " << k.kuerzel << k.ergebnis << "m" << k.median2 << (k.rueckfall ? "r" : "") << ":" << liste(k.stimmen);
                for (const bool g : k.gestrichen)
                    o << (g ? "x" : ".");
            }
            o << "]";
        }
        o << "\n";
    }
}

void werteAjsZufaellig(Zufall &z, const Turnier &t, Runde &r)
{
    const AjsRegeln &g = r.ajs.regeln;
    if (r.ajs.toleranz == 0 && !g.toleranzen.empty())
        r.ajs.toleranz = z.aus(g.toleranzen);
    const int luecken = z.prozent(75) ? 0 : 3, krumm = z.prozent(85) ? 0 : 3;
    const int stufen = std::max(1, (g.wertMax - g.wertMin) / std::max(1, g.schritt));
    for (int d = 0; d < static_cast<int>(effektiveTaenze(t, r).size()); ++d)
        for (std::size_t w = 0; w < effektiveWertungsrichter(t, r).size(); ++w) {
            const int id = effektiveWertungsrichter(t, r)[w];
            const std::vector<int> rang = z.folge(static_cast<int>(r.startnummern.size()), 0);
            const std::size_t spalten = std::max<std::size_t>(1, ajsSpalten(r.ajs, d, std::max(0, ajsGruppeVon(r.ajs, id))).size());
            for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
                std::vector<int> werte;
                for (std::size_t s = 0; s < spalten; ++s) {
                    const int abstand = ajsMitSkating(g) ? rang[i] : z.bis(8);
                    werte.push_back(g.wertMax - g.schritt * (abstand % (stufen + 1)) + (z.prozent(krumm) ? 7 : 0));
                }
                if (!z.prozent(luecken))
                    setzeAjsWerte(r.ajs, d, r.startnummern[i], id, werte);
            }
        }
    r.erfassteZettel = effektiveWertungsrichter(t, r);
    r.zettelstandBekannt = true;
}

AjsRunde zufallsajs(Zufall &z, int taenze, std::vector<int> &richter)
{
    std::vector<AjsRegeln> l;
    while (l.empty()) {
        const Regelwerk &rw = zufallsregelwerk(z);
        if (rw.regeln.ajs.vorhanden)
            l.push_back(rw.regeln.ajs);
        l.insert(l.end(), rw.regeln.ajsWeitere.begin(), rw.regeln.ajsWeitere.end());
    }
    AjsRunde a;
    a.regeln = z.aus(l);
    richter = z.folge(a.regeln.wertungsrichter.empty() ? 3 + z.bis(7) : z.aus(a.regeln.wertungsrichter));
    a.gruppen = schlageAjsGruppenVor(richter, std::max<int>(1, static_cast<int>(a.regeln.gruppen.size())));
    for (int d = 0; d < taenze; ++d)
        a.tanzarten.push_back(z.prozent(30) ? AjsTanzart::Solo : AjsTanzart::Gruppe);
    if (const std::vector<int> wahl = ajsKriterienwahl(a.regeln); !wahl.empty())
        a.kriterien = z.aus(wahl);
    return a;
}

void absoluteWertung(Aus &o, Zufall &z)
{
    Turnier t;
    const int taenze = 1 + z.bis(5);
    for (int d = 0; d < taenze; ++d)
        t.taenze.push_back("Tanz " + std::to_string(d + 1));
    Runde r;
    r.verfahren = Wertungsverfahren::Ajs;
    r.art = z.prozent(50) ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
    r.ajs = zufallsajs(z, taenze, t.wertungsrichterIds);
    r.startnummern = z.folge(1 + z.bis(9));
    if (r.art != Rundenart::Endrunde)
        r.zuQualifizieren = 1 + z.bis(static_cast<int>(r.startnummern.size()));
    werteAjsZufaellig(z, t, r);
    for (int i = z.bis(3); i > 0; --i) {
        Rundenausfall x;
        x.startnummer = z.prozent(5) ? 99 : z.aus(r.startnummern);
        x.abTanz = z.bis(taenze + 1);
        x.art = static_cast<Ausfallart>(z.bis(4));
        r.ausfaelle.push_back(x);
    }
    if (z.prozent(15))
        setzeAjsAusgefallen(r.ajs, z.aus(t.wertungsrichterIds), true);
    if (z.prozent(15))
        setzeAjsAbzug(r.ajs, z.bis(taenze), r.startnummern.front(), 1000, "Kleidung");
    if (z.prozent(4))
        r.ajs.regeln.verfahren = "ajs-9";
    if (z.prozent(4))
        r.ajs.gruppen.back().pop_back();
    o << r.ajs.regeln.fassung << " " << r.ajs.regeln.verfahren << ": " << r.startnummern.size() << " Starter, " << t.wertungsrichterIds.size()
      << " Wertungsrichter, " << taenze << " Tänze\n";
    const int verlangt = z.prozent(30) ? -1 : r.zuQualifizieren;
    const AjsAuswertung e = werteAjs(r.ajs, r.startnummern, taenze, r.ausfaelle, verlangt);
    zeige(o, e);
    const int anzahl = 1 + z.bis(6);
    const bool zumFinale = z.prozent(50);
    const AjsAuswahl a = ajsWeiterkommende(e, anzahl, zumFinale);
    o << "  auswahl " << liste(a.sicher) << " | " << liste(a.grenzGleich) << " " << a.gleichstandAnGrenze << a.wahl << " " << a.mitAllen << "/" << a.ohne << "/"
      << a.vorschlag << " " << a.hinweis << "\n";
}

// --- Ganze Turniere ----------------------------------------------------------------

const char *const kVereine[] = {"TSC Erfunden", "TSC Erfunden e.V.", "TC Probe", "Tanzclub Probe", "TSA Muster", "Club Beispiel", ""};
const char *const kLaender[] = {"Hessen", "Bayern", "Berlin", ""};

Verein zufallsverein(Zufall &z)
{
    Verein x;
    x.name = z.aus(kVereine);
    x.ltv = z.aus(kLaender);
    x.nation = z.prozent(85) ? "Deutschland" : z.prozent(50) ? "Frankreich" : "";
    return x;
}

Veranstaltung zufallsstamm(Zufall &z)
{
    Veranstaltung v;
    v.titel = "Abdruckball";
    v.datumVon = "2027-03-06";
    v.datumBis = "2027-03-07";
    v.flaechen = {{1, "A", "", 0, 0, "", z.prozent(70) ? 0 : 10}, {2, "B", "", 0, 0, "", 0}};
    v.ausrichter = zufallsverein(z);
    for (int i = 1; i <= 3; ++i)
        v.funktionaere.push_back({i, "Turnierleitung", "Funktionär " + std::to_string(i), zufallsverein(z), {}});
    for (int i = 0; i < 12; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = z.prozent(95) ? "WR " + w.kennung : "Funktionär 1";
        w.verein = zufallsverein(z);
        v.wertungsrichter.push_back(w);
    }
    for (int i = 1; i <= 120; ++i) {
        Starter s;
        s.id = i;
        s.partner.vorname = "Paul" + std::to_string(i);
        s.partnerin.vorname = "Paula" + std::to_string(i);
        s.verein = zufallsverein(z);
        v.starter.push_back(s);
    }
    return v;
}

template<class T> std::string eins(Zufall &z, const std::vector<T> &l) { return l.empty() ? std::string() : std::string(z.aus(l)); }

// Turnier einer beliebigen Art aus den Regeldateien, mit 2 bis 30 Startern aus dem Stamm.
Turnier zufallsmeldung(Zufall &z, const Veranstaltung &v, int id)
{
    Turnier t;
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    const int verband = z.bis(5);
    t.zulassung = verband == 3 ? "WDSF" : "";
    t.verband = verband == 4 ? "TAF" : "";
    const Regelwerk &rw = regelnDerVeranstaltung(v, verbandDesTurniers(t));
    const Wettbewerbsart *a = z.prozent(50) ? rw.wettbewerbsart("Einzel") : nullptr;
    if (!a)
        a = &z.aus(rw.wettbewerbsarten);
    t.wettbewerbsart = a->name;
    if (!a->turnierformen.empty())
        t.turnierform = z.aus(a->turnierformen).kuerzel;
    t.startgruppe = eins(z, a->startgruppen);
    t.startklasse = eins(z, a->startklassen);
    if (!a->turnierarten.empty())
        t.turnierart = z.aus(a->turnierarten).name;
    t.taenze = a->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
    if (t.taenze.empty())
        t.taenze = {"Vortrag"};
    if (t.taenze.size() > 5 && z.prozent(70))
        t.taenze.resize(5);
    t.datum = z.prozent(80) ? "2027-03-06" : "2027-03-07";
    t.uhrzeit = z.prozent(80) ? "1" + std::to_string(z.bis(9)) + ":00" : "";
    t.flaecheId = 1 + z.bis(2);
    t.rollen.turnierleiterId = z.bis(4);
    t.rollen.chairmanId = z.bis(4);
    if (z.prozent(80))
        t.rollen.beisitzerIds = {1 + z.bis(3)};
    t.wertungsrichterIds = z.folge(12);
    t.wertungsrichterIds.resize(static_cast<std::size_t>(z.prozent(80) ? 3 + 2 * z.bis(4) : 2 + z.bis(9)));
    std::vector<int> ids = z.folge(40);
    ids.resize(static_cast<std::size_t>(2 + (z.prozent(60) ? z.bis(12) : z.bis(29))));
    for (std::size_t i = 0; i < ids.size(); ++i) {
        Meldung m;
        m.starterId = ids[i];
        m.startnummer = static_cast<int>(i) + 1;
        m.anwesenheit = z.prozent(92) ? Anwesenheit::Anwesend : static_cast<Anwesenheit>(z.bis(4));
        if (z.prozent(4))
            m.status = static_cast<Meldestatus>(z.bis(3));
        if (z.prozent(4))
            m.gesetztFuerRunde = 2;
        t.meldungen.push_back(m);
    }
    return t;
}

void werteKreuze(Zufall &z, Runde &r)
{
    const int q = std::max(1, r.zuQualifizieren), unruhe = z.bis(4) * 12;
    for (auto &tanz : r.wertungen)
        for (std::size_t w = 0; !tanz.empty() && w < tanz.front().size(); ++w)
            for (std::size_t s = 0; s < tanz.size(); ++s)
                tanz[s][w] = (static_cast<int>(s) < q) != z.prozent(unruhe) ? 1 : 0;
}

void wertePlaetze(Zufall &z, Runde &r)
{
    if (r.wertungen.empty() || r.wertungen.front().empty())
        return;
    const auto paare = static_cast<int>(r.wertungen.front().size()), richter = static_cast<int>(r.wertungen.front().front().size());
    r.wertungen = zufallsplaetze(z, paare, richter, static_cast<int>(r.wertungen.size()));
    if (z.prozent(15))
        for (int &x : z.aus(z.aus(r.wertungen)))
            x = z.bis(paare + 2);
}

void werteRundeZufaellig(Zufall &z, const Turnier &t, Runde &r)
{
    if (istAjsRunde(r)) {
        werteAjsZufaellig(z, t, r);
    } else if (erfassungsart(r) == Erfassungsart::Kreuze) {
        werteKreuze(z, r);
    } else {
        wertePlaetze(z, r);
    }
    r.erfassteZettel = effektiveWertungsrichter(t, r);
    if (z.prozent(10) && !r.erfassteZettel.empty())
        r.erfassteZettel.pop_back();
    r.zettelstandBekannt = !z.prozent(8);
    if (z.prozent(85))
        r.beendet = "2027-03-06T13:27:00";
}

void stoereRunde(Zufall &z, const Turnier &t, Runde &r)
{
    if (r.startnummern.empty())
        return;
    const int nr = z.aus(r.startnummern);
    if (z.prozent(20)) {
        Rundenausfall x;
        x.startnummer = nr;
        x.abTanz = z.bis(static_cast<int>(effektiveTaenze(t, r).size()) + 1);
        x.art = static_cast<Ausfallart>(z.bis(4));
        x.begruendung = z.prozent(60) ? "weil" : "";
        r.ausfaelle.push_back(x);
    }
    if (z.prozent(12) && !effektiveTaenze(t, r).empty())
        for (std::size_t w = 0; w < effektiveWertungsrichter(t, r).size(); ++w)
            if (z.prozent(60))
                r.lifts.push_back({nr, effektiveTaenze(t, r).front(), effektiveWertungsrichter(t, r)[w]});
    if (z.prozent(6))
        setzeSchrittvermerk(r, nr, z.prozent(50));
    if (z.prozent(6))
        r.trickvermerke.push_back({nr, z.prozent(50)});
    if (z.prozent(6))
        r.verwarnungen.push_back({nr, "Kleidung"});
}

bool folgerunde(Zufall &z, Turnier &t, int ri, const Regelwerk &rw)
{
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const Schnittanalyse a = schnittanalyse(t, ri, rw);
    const int n = static_cast<int>(r.startnummern.size());
    const int paare = a.vorschlag >= 0 && z.prozent(75) ? a.optionen[static_cast<std::size_t>(a.vorschlag)].paare
                      : a.optionen.empty()              ? std::max(2, n / 2)
                                                        : z.aus(a.optionen).paare;
    r.schnitt = paare;
    if (z.prozent(8))
        return legeHoffnungsrundeAn(t, ri, paare / 2, paare - paare / 2, rw);
    if (z.prozent(8))
        return legeFinaleAn(t, ri, 3 + z.bis(4), rw);
    if (const Ablaufentscheidung e = offeneEntscheidung(t, ri, paare, rw); e.noetig)
        return legeNaechsteRundeNachEntscheidungAn(t, ri, paare, z.aus(e.optionen).first, "weil", "2027-03-06T13:28:00", rw, nullptr);
    return legeNaechsteRundeAn(t, ri, paare, zielFuerSchnitt(t, ri, paare, rw), rw);
}

void spiele(Zufall &z, Turnier &t, const Regelwerk &rw)
{
    if (const Ablaufentscheidung e = entscheidungErsteRunde(t, false, rw); e.noetig)
        legeErsteRundeAn(t, false, rw, nullptr, 0, z.aus(e.optionen).first);
    else
        legeErsteRundeAn(t, false, rw);
    for (int ri = 0; ri < 7 && ri < static_cast<int>(t.runden.size()); ++ri) {
        Runde &r = t.runden[static_cast<std::size_t>(ri)];
        stoereRunde(z, t, r);
        if (z.prozent(95))
            werteRundeZufaellig(z, t, r);
        if (ri + 1 == static_cast<int>(t.runden.size()) && (istPlatzierungsrunde(r) || z.prozent(8) || !folgerunde(z, t, ri, rw)))
            break;
    }
    t.ablauf.zustand = t.runden.empty() ? Ablaufzustand::NichtBegonnen : Ablaufzustand::Laeuft;
    t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
    t.ablauf.schritt = t.runden.empty() ? Ablaufschritt::Checkin : Ablaufschritt::Wertung;
    if (z.prozent(20))
        t.meisterschaftsplaetze = 1 + z.bis(8);
}

void zeige(Aus &o, const Stichrundenanlass &a, const char *was)
{
    o << "  " << was << " " << a.moeglich << " zweck " << static_cast<int>(a.zweck) << " nach " << a.nachRunde << " " << liste(a.startnummern) << " " << text(a.platz)
      << " frei " << a.freiePlaetze << " w" << a.wiederholung << a.siegerDisqualifiziert << " " << a.grund << "\n";
}

void zeige(Aus &o, const Endrundenauswertung &e)
{
    o << "  endrunde " << e.vollstaendig << e.auswertbar << " lift " << liste(e.liftMehrheit) << "\n";
    saetze(o, "fehler", e.fehler);
    saetze(o, "hinweis", e.hinweise);
    for (const TanzWertungen &tanz : e.wertungen) {
        o << "  wertungen";
        for (const auto &zeile : tanz)
            o << " " << liste(zeile);
        o << "\n";
    }
    for (const auto &p : e.ergebnis.tanzplaetze)
        o << "  tanzplätze " << liste(p) << "\n";
    zeige(o, e.ergebnis.plaetze);
}

void zeigeRunde(Aus &o, Zufall &z, const Veranstaltung &v, const Turnier &t, int ri, const Regelwerk &rw)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    o << " runde " << ri << " " << r.phase << " art " << static_cast<int>(r.art) << " erfasst " << static_cast<int>(erfassungsart(r)) << " feld " << liste(r.startnummern)
      << " schnitt " << r.schnitt << "/" << r.zuQualifizieren << "\n";
    if (erfassungsart(r) != Erfassungsart::Kreuze)
        zeige(o, werteEndrundeImTurnier(t, r));
    o << "  mängel " << zettelmaengelText(v, t, r) << "\n";
    for (const AusgeschiedenesPaar &p : ausgeschiedenePaare(t, ri))
        o << "  raus " << p.startnummer << " " << p.kreuze << " " << p.platzVon << "-" << p.platzBis << "\n";
    const Schnittanalyse a = schnittanalyse(t, ri, rw);
    o << "  schnitte " << a.vorschlag;
    for (const Schnittoption &x : a.optionen)
        o << " " << x.paare << (x.ziel == Rundenziel::Endrunde ? "E" : "Z") << static_cast<int>(x.zulaessigkeit);
    o << "\n";
    zeige(o, redanceAmSchnitt(t, ri, 1 + z.bis(8), rw), "redance");
    if (!istAjsRunde(r))
        return;
    saetze(o, "festlegung", pruefeAjsFestlegung(t, r));
    saetze(o, "ajs", ajsVermerke(t, r, v.wertungsrichter));
    for (const Rundenart art : {Rundenart::Zwischenrunde, Rundenart::Endrunde}) {
        Veranstaltung neu = v;
        Turnier &u = neu.turniere.front();
        std::string fehler;
        const bool ok = legeFolgerundeNachAjsAn(u, ri, 2 + z.bis(8), art, rw, &fehler);
        o << "  folgerunde " << ok << " " << fehler << " " << (ok ? liste(u.runden.back().startnummern) + " " + u.runden.back().phase : "") << " " << abdruck(neu) << "\n";
    }
}

void spieleStichrunden(Aus &o, Zufall &z, const Veranstaltung &v, Turnier &t, const Regelwerk &rw)
{
    for (int i = 0; i < 2; ++i) {
        const Stichrundenanlass eins = stichrundeUmPlatzEins(t, rw), meister = stichrundeZurMeisterschaft(t, rw);
        zeige(o, eins, "platz eins");
        zeige(o, meister, "meisterschaft");
        const Stichrundenanlass &a = eins.moeglich ? eins : meister;
        std::string fehler;
        if (!a.moeglich || !legeStichrundeAn(t, a, "2027-03-06T16:00:00", "Turnierleiter", rw, &fehler)) {
            o << "  keine Stichrunde: " << fehler << "\n";
            return;
        }
        Stichrunde &s = t.stichrunden.back();
        s.wertungen = zufallsplaetze(z, static_cast<int>(s.startnummern.size()), static_cast<int>(richterDerStichrunde(t, s).size()),
                                     static_cast<int>(taenzeDerStichrunde(t, s).size()));
        s.erfassteZettel = richterDerStichrunde(t, s);
        o << "  " << stichrundenName(s) << ": " << stichrundenText(t, s, rw) << " | " << stichrundeUnvollstaendig(t, s, rw) << "\n";
    }
    zeige(o, gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)));
}

void zeigeGericht(Aus &o, const Veranstaltung &v, const Turnier &t, int soll)
{
    const Wertungsgerichtslage l = wertungsgerichtslage(v, t, soll);
    o << "  gericht " << l.sollAnzahl << l.genehmigungMoeglich << l.geradeVorgesehen << l.taf << l.wdsf << l.breitensport << l.andereVerbaende << l.auslandMindestens
      << " " << liste(l.zulaessig) << " " << l.neutralFundstelle << " starter " << liste(l.vereineDerStarter) << " aktiv " << l.personenAktivAmTag.size() << "\n";
    for (const WrEintrag &w : l.wertungsrichter)
        o << "   " << w.kennung << "/" << w.person << "/" << w.verein << "/" << w.ltv << "/" << w.nation << "\n";
    for (const Pruefhinweis &p : pruefeWertungsgericht(l))
        o << "  gerichtsprüfung " << static_cast<int>(p.schwere) << p.zahl << p.abweichung << p.vermerk << " " << p.text << "\n";
}

void turniere(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    v.turniere = {zufallsmeldung(z, v, 1)};
    Turnier &t = v.turniere.front();
    const Regelwerk &rw = regelnDesTurniers(v, t);
    spiele(z, t, rw);
    o << rw.verband << " " << t.wettbewerbsart << "/" << t.turnierform << "/" << t.startgruppe << "/" << t.startklasse << "/" << t.turnierart << ", " << t.meldungen.size()
      << " Meldungen, " << t.wertungsrichterIds.size() << " Wertungsrichter\n";
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri)
        zeigeRunde(o, z, v, t, ri, rw);
    zeige(o, gesamtergebnisOhneStichrunden(t, z.prozent(80) ? &rw : nullptr));
    spieleStichrunden(o, z, v, t, rw);
    const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart);
    Abschlussangaben k;
    k.sollAnzahlWertungsrichter = w ? w->sollWertungsrichter(t.turnierform) : 0;
    k.aufstiegBerechnen = z.prozent(30);
    zeigeGericht(o, v, t, k.sollAnzahlWertungsrichter);
    for (const Abschlusspunkt &p : offeneAbschlusspunkte(abschlusslageImTurnier(v, t, k)))
        o << "  offen " << static_cast<int>(p.aktion) << p.fehler << p.korrigierbar << p.turnierId << " " << p.text << "\n";
    o << "  abdruck " << QCryptographicHash::hash(QByteArray::fromStdString(ergebnisAbdruck(t)), QCryptographicHash::Md5).toHex().left(12).toStdString() << "\n";
    for (std::size_t i = 0; i < t.meldungen.size(); ++i)
        if (const int ri = verwarnungDisqualifikationImTurnier(t, t.meldungen[i].startnummer); ri >= 0)
            o << "  verwarnt " << t.meldungen[i].startnummer << " " << ri << "\n";
}

// --- Stichrunden -------------------------------------------------------------------

// Die ersten Paare tauschen die Plätze im Kreis: je nach Zahl der Wertungsrichter und Tänze bleiben sie gleich.
void werteGleich(Zufall &z, Runde &r)
{
    const int k = 2 + z.bis(3), ab = z.bis(3);
    for (std::size_t d = 0; d < r.wertungen.size(); ++d)
        for (std::size_t s = 0; s < r.wertungen[d].size(); ++s)
            for (std::size_t w = 0; w < r.wertungen[d][s].size(); ++w) {
                const int platz = static_cast<int>(s), paare = static_cast<int>(r.wertungen[d].size());
                const bool tauscht = platz >= ab && platz < ab + k && ab + k <= paare;
                r.wertungen[d][s][w] = 1 + (tauscht ? ab + (platz - ab + static_cast<int>(w + d)) % k : platz);
            }
}

void stichrunden(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    const auto mitStichrunde = [&v](const Turnier &t) {
        const Ablaufbezug b = ablaufDesTurniers(t, regelnDesTurniers(v, t), false);
        return b.ablauf && !b.ablauf->stichrunde.empty();
    };
    const int versuche = z.prozent(75) ? 60 : 1; // die meisten Arten kennen keine
    for (int i = 0; i < versuche && (i == 0 || !mitStichrunde(v.turniere.front())); ++i) {
        v.turniere = {zufallsmeldung(z, v, 1)};
        if (v.turniere.front().wettbewerbsart.find("JMC") != std::string::npos)
            v.turniere.front().turnierform = z.prozent(50) ? "DM" : z.prozent(50) ? "RM" : "QT";
        if (z.prozent(50))
            v.turniere.front().startgruppe = "Hauptgruppe";
    }
    Turnier &t = v.turniere.front();
    t.taenze = z.prozent(50) ? std::vector<std::string>{"Vortrag"} : std::vector<std::string>{"Vortrag", "Zugabe"};
    t.wertungsrichterIds.resize(std::min<std::size_t>(t.wertungsrichterIds.size(), z.prozent(50) ? 3 : 9));
    const Regelwerk &rw = regelnDesTurniers(v, t);
    spiele(z, t, rw);
    if (z.prozent(65))
        t.meisterschaftsplaetze = 1 + z.bis(7);
    if (z.prozent(40))
        for (std::size_t i = 0; i < t.meldungen.size() && i < 4; ++i)
            t.relegation.push_back(t.meldungen[i].startnummer);
    o << t.wettbewerbsart << "/" << t.turnierform << "/" << t.startgruppe << ", " << t.meldungen.size() << " Meldungen, " << t.meisterschaftsplaetze << " Plätze\n";
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (!istAjsRunde(r) && erfassungsart(r) != Erfassungsart::Kreuze) {
            r.zettelstandBekannt = true;
            r.erfassteZettel = effektiveWertungsrichter(t, r);
            werteGleich(z, r);
        }
        const Stichrundenanlass a = redanceAmSchnitt(t, ri, 1 + z.bis(8), rw);
        zeige(o, a, "redance");
        if (a.moeglich && legeStichrundeAn(t, a, "2027-03-06T15:00:00", "Turnierleiter", rw, nullptr) && z.prozent(70)) {
            Stichrunde &s = t.stichrunden.back();
            s.wertungen = zufallsplaetze(z, static_cast<int>(s.startnummern.size()), static_cast<int>(richterDerStichrunde(t, s).size()),
                                         static_cast<int>(taenzeDerStichrunde(t, s).size()));
            s.erfassteZettel = richterDerStichrunde(t, s);
            o << "  " << stichrundenText(t, s, rw) << "\n";
        }
        zeige(o, redanceAmSchnitt(t, ri, 1 + z.bis(8), rw), "redance");
    }
    spieleStichrunden(o, z, v, t, rw);
    if (!t.stichrunden.empty() && z.prozent(50)) { // danach ein Sieger disqualifiziert
        Rundenausfall x;
        x.startnummer = z.aus(t.stichrunden.back().startnummern);
        x.art = Ausfallart::Disqualifikation;
        t.runden.back().ausfaelle.push_back(x);
        zeige(o, stichrundeUmPlatzEins(t, rw), "platz eins");
        zeige(o, stichrundeZurMeisterschaft(t, rw), "meisterschaft");
        zeige(o, gesamtergebnisImTurnier(t, rw));
    }
    for (const Abschlusspunkt &p : offeneAbschlusspunkte(abschlusslageImTurnier(v, t, {})))
        o << "  offen " << p.text << "\n";
}

// --- Kombinierte Turniere ----------------------------------------------------------

// Ein Partner, der dem ersten Turnier bis auf einzelne Angaben gleicht.
Turnier zufallspartner(Zufall &z, const Veranstaltung &v, int id)
{
    Turnier t = zufallsmeldung(z, v, id);
    const Turnier &a = v.turniere.front();
    if (z.prozent(10))
        return t;
    t.verband = a.verband;
    t.zulassung = a.zulassung;
    t.wettbewerbsart = a.wettbewerbsart;
    const Wettbewerbsart *w = regelnDesTurniers(v, a).wettbewerbsart(a.wettbewerbsart);
    t.turnierform = z.prozent(85) || !w || w->turnierformen.empty() ? a.turnierform : z.aus(w->turnierformen).kuerzel;
    t.turnierart = z.prozent(85) || !w || w->turnierarten.empty() ? a.turnierart : z.aus(w->turnierarten).name;
    t.startgruppe = z.prozent(50) || !w ? a.startgruppe : eins(z, w->startgruppen);
    t.startklasse = z.prozent(50) || !w ? a.startklasse : eins(z, w->startklassen);
    t.taenze = z.prozent(70) ? a.taenze : t.taenze;
    t.datum = z.prozent(90) ? a.datum : t.datum;
    if (z.prozent(90)) // eigene Starter und Nummern
        for (Meldung &m : t.meldungen) {
            m.starterId += 40 * (id - 1);
            m.startnummer += 40 * (id - 1);
        }
    return t;
}

void kombination(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    v.turniere = {zufallsmeldung(z, v, 1)};
    if (z.prozent(70)) { // sonst sind fast alle Zufallsarten unvereinbar
        Turnier &t = v.turniere.front();
        t.verband = t.zulassung = "";
        t.wettbewerbsart = "Einzel";
        t.turnierform = "OT";
        const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart("Einzel");
        t.startgruppe = eins(z, w->startgruppen);
        t.startklasse = eins(z, w->startklassen);
        t.turnierart = z.prozent(50) ? "Standard" : "Latein";
        t.taenze = w->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
    }
    v.turniere.push_back(zufallspartner(z, v, 2));
    if (z.prozent(40))
        v.turniere.push_back(zufallspartner(z, v, 3));
    for (std::size_t i = 1; i < v.turniere.size(); ++i) {
        const Turnier &a = v.turniere.front(), &b = v.turniere[i];
        const Kombinationspruefung p = pruefeKombination(v, a, b);
        o << a.startgruppe << " " << a.startklasse << " " << a.turnierart << " mit " << b.startgruppe << " " << b.startklasse << " " << b.turnierart << ": "
          << static_cast<int>(p.urteil) << " " << p.art << " | " << p.zeile << "\n";
        saetze(o, "grund", p.gruende);
        saetze(o, "zusatz", p.zusatz);
        const bool genehmigt = z.prozent(50);
        o << "  kombiniere " << kombiniere(v, 1, static_cast<int>(i) + 1, genehmigt ? "Kim" : "", genehmigt ? "2027-03-01" : "") << "\n";
    }
    Turnier &t = v.turniere.front();
    saetze(o, "hinweis", kombinationshinweise(v, t));
    o << "  hindernis " << kombinationshindernis(v, t) << " | " << abdruck(v) << "\n";
    spiele(z, t, regelnDesTurniers(v, t));
    for (const Teilergebnis &e : teilergebnisse(v, t)) {
        o << "  teil " << e.turnierId << " " << e.titel << " " << e.startgruppe << " " << e.startklasse << " " << e.lautGesamt << " " << e.fundstelle << "\n";
        for (const Teilzeile &x : e.zeilen)
            o << "   " << x.startnummer << " " << text(x.gesamt) << " " << text(x.turnier) << "\n";
    }
    const std::string loesung = loeseKombination(v, 1);
    o << "  gelöst " << loesung << " " << abdruck(v) << "\n";
}

// --- Zeitplan ----------------------------------------------------------------------

std::string uhrzeit(Zufall &z)
{
    const int stunde = 8 + z.bis(15), minute = 5 * z.bis(12);
    return QStringLiteral("%1:%2").arg(stunde, 2, 10, QLatin1Char('0')).arg(minute, 2, 10, QLatin1Char('0')).toStdString();
}

void zeigePlan(Aus &o, const Veranstaltung &v)
{
    for (const Zeitplantag &tag : v.zeitplan.tage) {
        o << " " << tag.tag << " Fläche " << tag.flaecheId << " ab " << tag.beginn << "\n";
        for (const Zeitplanposition &p : tag.positionen)
            o << "  #" << p.id << " " << static_cast<int>(p.art) << " T" << p.turnierId << " " << p.runde << " d" << p.tanz << " " << p.titel << " " << liste(p.taenze) << " g"
              << p.gruppen << "/" << p.paareJeGruppe << " " << p.dauer << "/" << p.mindestdauer << " " << p.nichtVor << " ist " << p.ist.start << "-" << p.ist.ende << "\n";
    }
}

void aenderePlan(Zufall &z, Veranstaltung &v)
{
    std::vector<int> ids;
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen)
            ids.push_back(p.id);
    if (ids.empty())
        return;
    const int id = z.aus(ids), vor = z.prozent(70) ? z.aus(ids) : 0, flaeche = 1 + z.bis(2);
    const std::string tag = z.prozent(85) ? "2027-03-06" : "2027-03-07";
    Zeitplanposition *p = findePosition(v.zeitplan, id);
    switch (z.bis(9)) {
    case 0: verschiebePositionen(v, {id}, tag, flaeche, vor); break;
    case 1: verschiebePositionen(v, positionenMitPausen(v.zeitplan, p->turnierId), tag, flaeche, vor); break;
    case 2: teileJeTanz(v, id); break;
    case 3: {
        teileJeTanz(v, id);
        for (const Zeitplantag &x : v.zeitplan.tage)
            for (const Zeitplanposition &q : x.positionen)
                if (q.art == Positionsart::Tanz && z.prozent(30)) {
                    fasseTaenzeZusammen(v, q.id);
                    return;
                }
        break;
    }
    case 4: entfernePositionen(v, {id}); break;
    case 5: p->nichtVor = uhrzeit(z); break;
    case 6: p->gruppen = z.bis(6); break;
    case 7: p->dauer = 60 * z.bis(40); break;
    default: {
        Zeitplanposition frei;
        frei.art = Positionsart::FreierBlock;
        frei.titel = "Pause";
        frei.dauer = 60 * (5 + z.bis(30));
        fuegePositionEin(v, frei, tag, flaeche, vor);
    }
    }
}

void zeigeRechnung(Aus &o, const Veranstaltung &v)
{
    const Zeitplanrechnung r = berechneZeitplan(v);
    for (const Planzeit &p : r.zeiten)
        o << "  zeit #" << p.positionId << " " << p.paare << "/" << p.gruppen << " " << liste(p.taenze) << " " << p.dauer << " " << p.start << " " << p.ende << " " << p.generalLook
          << p.erwartet << p.vorlaeufig << p.ohneRunde << p.aufteilungVorgeschlagen << "\n";
    for (const Pausenwarnung &w : r.warnungen)
        o << "  pause #" << w.positionId << " nach #" << w.vorherigeId << " " << w.istMinuten << "/" << w.sollMinuten << w.pflicht << "\n";
    for (const Planabweichung &a : pruefeZeitplan(v))
        o << "  abweichung " << static_cast<int>(a.art) << " T" << a.turnierId << " " << a.runde << " d" << a.tanz << " #" << a.positionId << " nach #" << a.nachPositionId << "\n";
    for (const Planverstoss &x : planverstoesse(v))
        o << "  verstoß " << static_cast<int>(x.art) << " T" << x.turnierId << " " << x.runde << " #" << x.positionId << " nach #" << x.vorherigeId << " " << x.istMinuten << "/"
          << x.sollMinuten << "\n";
    for (const Planueberschneidung &x : pruefeUeberschneidungen(v))
        o << "  überschneidung #" << x.positionA << " #" << x.positionB << " " << liste(x.wertungsrichterIds) << " | " << liste(x.starterIds) << "\n";
    for (const Regelergebnis &x : pruefePlanregeln(v)) {
        o << "  regel " << static_cast<int>(x.regel) << " " << x.name << " (" << x.fundstelle << ") geprüft " << x.geprueft << "\n";
        for (const Planbefund &b : x.befunde)
            o << "   #" << b.positionId << " T" << b.turnierId << (b.verstoss ? " Verstoß: " : " Hinweis: ") << b.text << "\n";
    }
}

void fuehrePlanAus(Aus &o, Zufall &z, Veranstaltung &v)
{
    for (int i = 0; i < 8; ++i) {
        std::vector<int> ids;
        for (const Zeitplantag &tag : v.zeitplan.tage)
            for (const Zeitplanposition &p : tag.positionen)
                ids.push_back(p.id);
        if (ids.empty())
            return;
        const int id = z.prozent(60) ? ids[static_cast<std::size_t>(std::min<int>(i, static_cast<int>(ids.size()) - 1))] : z.aus(ids);
        const std::string jetzt = "2027-03-06T" + uhrzeit(z) + ":00";
        const int was = z.bis(5);
        o << "  start #" << id << " " << jetzt << " hindernis: " << startHindernis(v, id, jetzt) << "\n";
        const bool ok = was < 2   ? startePosition(v, id, jetzt)
                        : was < 4 ? beendePosition(v, id, jetzt)
                                  : nimmStartZurueck(v, id);
        o << "  aktion " << was << " " << ok << "\n";
        const Zeitplanprognose p = berechnePrognose(v, "2027-03-06", jetzt);
        for (const Prognosezeit &x : p.zeiten)
            o << "   #" << x.positionId << " " << static_cast<int>(x.stand) << x.geschaetzt << " " << x.start << " " << x.ende << "\n";
        for (const Flaechenverspaetung &x : p.flaechen)
            o << "   Fläche " << x.flaecheId << " " << x.bekannt << " " << x.minuten << "/" << x.ueberzogen << " #" << x.positionId << "\n";
    }
}

void zeitplan(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    const int n = 1 + z.bis(3);
    for (int i = 1; i <= n; ++i) {
        v.turniere.push_back(zufallsmeldung(z, v, i));
        if (z.prozent(25))
            v.turniere.back().erwartetePaare = 5 + z.bis(40);
        if (z.prozent(70)) {
            const std::string tag = z.prozent(85) ? "2027-03-06" : "2027-03-07";
            planeTurnierEin(v, i, tag, 1 + z.bis(2));
        }
    }
    for (Zeitplantag &tag : v.zeitplan.tage)
        tag.beginn = uhrzeit(z);
    for (int i = z.bis(8); i > 0; --i)
        aenderePlan(z, v);
    for (Turnier &t : v.turniere)
        if (z.prozent(40))
            spiele(z, t, regelnDesTurniers(v, t));
    for (const Turnier &t : v.turniere) {
        o << " T" << t.id << " " << t.wettbewerbsart << "/" << t.turnierform << "/" << t.startgruppe << "/" << t.startklasse << "/" << t.turnierart << "\n";
        for (const Planrunde &r : planrunden(v, t))
            o << "  plan " << r.kennung << " " << static_cast<int>(r.art) << r.generalLook << r.vorFinale << r.ajs << r.einzelvortrag << r.erwartet << r.vorlaeufig << " " << r.paare << "/"
              << r.gruppen << "/" << r.gruppengroesse << " " << liste(r.gruppenJeTanz) << " " << liste(r.taenze) << " " << r.tanzdauer << " r" << r.rundenIndex << " "
              << r.durchgaenge.size() << "\n";
        for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
            const int gruppen = z.bis(6);
            o << "  heats " << ri << " #" << positionDerRunde(v, t.id, ri, z.bis(3) - 1) << " " << gruppenvorschlag(v, t, ri) << " " << heathinweis(v, t, ri, gruppen) << "\n";
        }
    }
    zeigePlan(o, v);
    zeigeRechnung(o, v);
    fuehrePlanAus(o, z, v);
}

// --- Abschluss ---------------------------------------------------------------------

void abschluss(Aus &o, Zufall &z)
{
    const auto ja = [&z] { return z.prozent(50); };
    Abschlusslage l;
    l.regeln = z.prozent(85) ? &zufallsregelwerk(z) : nullptr;
    for (int i = z.bis(4); i > 0; --i) {
        Rundenstand r;
        r.bezeichnung = ja() ? "Runde" : "";
        r.endrunde = ja();
        r.wertungenVollstaendig = ja();
        if (ja())
            r.pruefhinweise = {"Platz doppelt", "Platz fehlt"};
        r.naechsteRundeFestgelegt = ja();
        r.qualifizierteBekanntgegeben = ja();
        r.ausgeschiedeneAusgehaengt = ja();
        l.runden.push_back(r);
    }
    for (bool *b : {&l.turnierleiterBenannt, &l.beisitzerBenannt, &l.beisitzerIstTurnierleiter, &l.chairpersonBenannt, &l.wertungsgerichtFest, &l.turnierberichtErstellt,
                    &l.entscheidungenBegruendet, &l.ergebnislisteErstellt, &l.aufstiegBerechnet, &l.ersterOrdnung, &l.papierhaft, &l.unterschriftenTurnierleitung, &l.esvNoetig,
                    &l.esvErstellt, &l.esvAngenommen, &l.wdsfUploadVeraltet, &l.wertungszettelZurEinsendung, &l.breitensport, &l.datensicherung})
        *b = ja();
    for (int *n : {&l.stichrundenOffen, &l.stichrundenWeiterGeteilt, &l.ausfaelleUnvollstaendig, &l.disqualifikationenOhneBegruendung, &l.berichtspflichtigeVorfaelleOhneVermerk})
        *n = z.bis(3);
    if (ja())
        l.wertungsgerichtFehler = {"zu wenige"};
    if (ja())
        l.wertungsgerichtHinweise = {"Ausfall vermerkt"};
    if (ja())
        l.partnermeldungen = "Meldungen im Partnerturnier";
    if (ja())
        l.liftOhneDisqualifikation = {3, 7};
    if (ja())
        l.feldAbweichend = {"Zwischenrunde", "Endrunde"};
    if (ja())
        l.feldEntscheidet = {"Vorrunde"};
    if (ja())
        l.esvPartnerOffen = {{2, "Partner"}, {3, "Zweiter"}};
    for (const Abschlusspunkt &p : offeneAbschlusspunkte(l))
        o << "  offen " << static_cast<int>(p.aktion) << p.fehler << p.korrigierbar << p.turnierId << " " << p.text << "\n";
    saetze(o, "erledigt", erledigteAbschlusspunkte(l));
}

// --- Ganze Veranstaltung -----------------------------------------------------------

// Zwei Tage mit mehreren Turnieren, Zeitplan, Zahlungen, Lizenzen und Verfügbarkeiten.
Veranstaltung zufallsveranstaltung(Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    const std::vector<std::string> lizenzen{"WR-C", "WR-A-Std", "WR-A-Lat", "WR-S-Std", "WR-S-Lat", "WR-F", "WR-JMC-A", "TL", "B"};
    const auto verfuegbar = [&z] {
        std::vector<Verfuegbarkeit> l;
        if (z.prozent(35))
            l.push_back({"2027-03-06", z.prozent(25), z.prozent(70) ? uhrzeit(z) : "", z.prozent(70) ? uhrzeit(z) : ""});
        return l;
    };
    const auto lizenziere = [&](auto &p) {
        p.verfuegbar = verfuegbar();
        if (z.prozent(20))
            return;
        p.verbandsId = "DE10000000" + std::to_string(p.id);
        p.esvLizenzen.abgerufen = "2027-03-01";
        p.esvLizenzen.jahr = z.prozent(85) ? 2027 : 2026;
        p.esvLizenzen.unbekannt = z.prozent(6);
        for (int i = z.bis(4); i > 0; --i)
            p.esvLizenzen.lizenzen.push_back(z.aus(lizenzen));
    };
    for (Wertungsrichter &w : v.wertungsrichter)
        lizenziere(w);
    for (Funktionaer &f : v.funktionaere)
        lizenziere(f);
    for (Starter &s : v.starter) {
        if (z.prozent(6))
            s.art = z.prozent(50) ? StarterArt::Einzel : StarterArt::Team;
        if (z.prozent(3))
            s.partner.vorname = "Paul1";
        if (z.prozent(4))
            s.gesperrt = true;
        for (const char *art : {"Standard", "Latein"})
            if (z.prozent(60)) {
                Startbuchstand b;
                b.turnierart = art;
                b.startgruppe = z.prozent(70) ? "Hauptgruppe" : z.prozent(50) ? "Jugend" : "Senioren I";
                b.startklasse = z.prozent(90) ? std::string(1, "DCBAS"[z.bis(5)]) : "";
                b.punkte = z.bis(200);
                b.platzierungen = z.bis(8);
                s.startbuch.push_back(b);
            }
    }
    const int n = 2 + z.bis(3);
    for (int i = 1; i <= n; ++i) {
        v.turniere.push_back(z.prozent(75) || i == 1 ? zufallsmeldung(z, v, i) : zufallspartner(z, v, i));
        Turnier &t = v.turniere.back();
        t.startgeld = z.prozent(70) ? 1000 * (1 + z.bis(4)) : 0;
        t.nachmeldezuschlag = z.prozent(40) ? 500 : 0;
        if (z.prozent(10))
            t.datum = z.prozent(50) ? "" : "2027-03-09";
        for (Meldung &m : t.meldungen)
            if (z.prozent(10))
                m.anwesenheit = Anwesenheit::Offen;
        if (startbuchregel(v, t)) {
            t.startklasse = eins(z, regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart)->startklassen);
            for (const Meldung &m : t.meldungen)
                if (Starter &s = v.starter[static_cast<std::size_t>(m.starterId - 1)]; z.prozent(75)) {
                    Startbuchstand b;
                    b.turnierart = z.prozent(90) ? t.wettbewerbsart : t.turnierart;
                    b.startgruppe = t.startgruppe;
                    b.startklasse = t.startklasse;
                    b.punkte = z.bis(1000);
                    b.platzierungen = z.bis(8);
                    s.startbuch.push_back(b);
                }
        }
        if (z.prozent(70)) {
            const std::string tag = z.prozent(85) ? "2027-03-06" : "2027-03-07";
            const int flaeche = 1 + z.bis(2);
            planeTurnierEin(v, i, tag, flaeche);
        }
    }
    for (Zeitplantag &tag : v.zeitplan.tage)
        tag.beginn = z.prozent(90) ? uhrzeit(z) : "";
    for (int i = z.bis(5); i > 0; --i)
        aenderePlan(z, v);
    for (int i = 0; i < 25; ++i) {
        Zahlung x;
        x.kennung = "z" + std::to_string(i);
        x.starterId = 1 + z.bis(40);
        x.betrag = 500 * (1 + z.bis(10));
        x.art = static_cast<Zahlart>(z.bis(3));
        x.zeitpunkt = z.prozent(70) ? "2027-03-06T" : "2027-03-07T"; // einzeln ziehen: Die Reihenfolge um ein + ist je Übersetzer anders
        x.zeitpunkt += uhrzeit(z) + ":00";
        x.rechner = z.prozent(50) ? "Kasse 1" : "Kasse 2";
        if (i > 3 && z.prozent(15)) {
            x = ruecknahmeVon(v.zahlungen.front(), x.kennung, x.zeitpunkt, x.rechner, "");
        }
        bucheZahlung(v, x);
    }
    return v;
}

void zeigeUebersicht(Aus &o, const Veranstaltung &v, const Uebersichtsfilter &f, const std::string &jetzt)
{
    const Uebersicht u = berechneUebersicht(v, f, jetzt);
    o << " übersicht " << f.tag << "/" << f.flaecheId << " " << jetzt << ": " << liste(u.turniere) << " | " << liste(u.laufende) << " | " << liste(u.naechste) << " | "
      << liste(u.ohneTurnierende) << " " << u.erledigt << " " << u.laufen << " " << u.offen << " " << u.ausgefallen << " " << u.unfertig << " starts " << u.starts << "/" << u.starter
      << "/" << u.vereine << "/" << u.nachmeldungen << "/" << u.wertungsrichter << " da " << u.eingecheckt.fertig << "/" << u.eingecheckt.gesamt << "/" << u.eingecheckt.fehlen
      << " geld " << u.startgeldSoll << "/" << u.startgeldOffen << " plan " << u.zeitplanBekannt << " " << u.verspaetung << "/" << u.verspaetungFlaeche << "/"
      << u.verspaetungAusZeitplan << "/" << u.faelligesTurnier << "\n";
    for (const Angabe *a : {&u.mitUhrzeit, &u.mitFlaeche, &u.mitMeldungen, &u.mitWertungsgericht, &u.mitTurnierleiter})
        o << "  angabe " << a->fertig << "/" << a->gesamt << " " << liste(a->fehlt) << "\n";
    for (const auto &[verein, n] : u.startsJeVerein)
        o << "  verein " << verein << " " << n << "\n";
    for (const auto *l : {&u.jeFlaeche, &u.jeTag})
        for (const Standgruppe &g : *l)
            o << "  gruppe " << g.flaecheId << " " << g.tag << " " << g.erledigt << g.laufen << g.offen << g.ausgefallen << g.ohneTurnierende << "\n";
}

void zeigePersonal(Aus &o, Zufall &z, const Veranstaltung &v, const std::string &jetzt)
{
    for (const Einsatzzeit &e : einsatzzeiten(v, jetzt)) {
        o << "  einsatz T" << e.turnierId << " " << e.geschaetzt << e.ohneZeit;
        for (const auto *l : {&e.runden, &e.mitEhrung})
            for (const auto &b : *l)
                o << " " << b.tag << " " << b.von << "-" << b.bis << "@" << b.flaecheId;
        o << "\n";
    }
    const Personalplan p(v, {}, jetzt);
    for (const Turnier &t : v.turniere) {
        const Lizenzbedarf b = lizenzbedarf(v, t);
        o << "  bedarf T" << t.id << " " << static_cast<int>(b.bereich) << " " << b.stufe << b.standard << b.latein << b.nominierung << b.meisterschaft << " " << b.text << " soll "
          << besetzungssoll(v, t) << " " << leitungslizenz(t) << "\n";
        const Personalplan::Besetzung s = p.besetzung(t);
        o << "  besetzung " << s.soll << "/" << s.ist << s.ohneLeitung << " " << s.nein << "/" << s.klaeren << "\n";
        const Planrolle rolle = z.prozent(60) ? Planrolle::Wertungsrichter : z.aus(kLeitungsrollen);
        for (const Eignung &e : p.kandidaten(t, rolle, z.prozent(30) ? 1 + z.bis(12) : 0)) {
            o << "   kandidat " << static_cast<int>(rolle) << " " << e.personId << " " << e.anwesend << e.einsaetze;
            for (const Eignungsbefund &x : e.befunde)
                o << " | " << static_cast<int>(x.art) << static_cast<int>(x.stufe) << static_cast<int>(x.grund) << x.andererTurnierId << " " << x.text;
            o << "\n";
        }
    }
    const int weg = 1 + z.bis(12);
    const int ersatz = 1 + z.bis(12);
    for (const Ersatzzeile &e : planeSammelersatz(v, "2027-03-06", weg, ersatz, {}, {}, jetzt)) {
        o << "  ersatz T" << e.turnierId << " " << static_cast<int>(e.stand) << "\n";
        saetze(o, "bedenken", e.bedenken);
    }
}

void zeigeOptimierung(Aus &o, const Veranstaltung &v)
{
    const Planoptimierung p = optimiereZeitplan(v, "2027-03-06");
    o << " optimiert " << p.besser << " " << p.grund << "\n";
    for (const Flaechenvergleich &f : p.flaechen)
        o << "  Fläche " << f.flaecheId << " " << f.endeVorher << " " << f.endeNachher << " " << f.leerlaufVorher << "/" << f.leerlaufNachher << "\n";
    for (const Zeitverschiebung &x : p.feste)
        o << "  fest #" << x.positionId << " " << x.soll << " " << x.spaeterVorher << "/" << x.spaeterNachher << "\n";
    for (const Wartezeit &x : p.warten)
        o << "  warten #" << x.positionId << " " << x.uhrzeit << " " << x.minuten << "\n";
    for (const Zeitplantag &tag : p.plan.tage) {
        o << "  neu " << tag.tag << "@" << tag.flaecheId;
        for (const Zeitplanposition &x : tag.positionen)
            o << " " << x.id;
        o << "\n";
    }
}

void zeigeAbweichungen(Aus &o, const Veranstaltung &v, const Turnier &t)
{
    const Platzabweichungen p = platzabweichungen(v, t, {50, 100, 150});
    o << "  platzabweichungen " << liste(p.runden) << " " << liste(p.offen) << p.nachLtv << p.herkunftFehlt << "\n";
    for (const Platzabweichungsrichter &r : p.richter) {
        o << "   WR " << r.wertungsrichterId << " " << r.herkunft << " " << r.auffaellig << "/" << r.groesste << "/" << r.eigenePaare << "/" << r.eigeneDifferenz << ":";
        for (const Platzabweichungspaar &x : r.paare) {
            o << " " << x.startnummer << x.herkunft << x.eigeneHerkunft << text(x.platz) << "," << x.vergleichbar << x.eigene << "/" << x.andere << "/" << x.differenz << "/" << x.stufe;
            for (const Platzabweichungswert &w : x.werte)
                o << ";" << w.runde << w.tanz << w.platz << w.lift << w.vergleich2 << w.vergleichbar;
        }
        o << "\n";
    }
    const AjsAbweichungen a = ajsAbweichungen(v, t);
    o << "  ajsabweichungen " << liste(a.runden) << " " << liste(a.offen) << a.nationFehlt << "\n";
    for (const AjsAbweichungsrichter &r : a.richter) {
        o << "   WR " << r.wertungsrichterId << " " << r.nation << " " << liste(r.gruppen) << " " << r.niveau << "/" << r.auffaellig << "/" << r.groesste << "/" << r.eigenePaare << "/"
          << r.eigeneDifferenz << "/" << r.wertungen << "/" << r.gestrichen << ":";
        for (const AjsAbweichungspaar &x : r.paare) {
            o << " " << x.startnummer << x.nation << x.eigeneNation << text(x.platz) << "," << x.vergleichbar << x.eigene << "/" << x.andere << "/" << x.differenz << "/" << x.bereinigt << "/"
              << x.stufe;
            for (const AjsAbweichungstanz &d : x.taenze)
                for (const AjsAbweichungswert &w : d.werte)
                    o << ";" << w.wert << w.vergleich2 << w.gewicht << w.vergleichbar << w.gestrichen;
        }
        o << "\n";
    }
}

void zeigeTurnierstand(Aus &o, const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &rw = regelnDesTurniers(v, t);
    const Wertungsstand s = wertungsStand(t);
    o << " T" << t.id << " " << t.wettbewerbsart << "/" << t.turnierform << "/" << t.startgruppe << "/" << t.startklasse << "/" << t.turnierart << " wertung " << static_cast<int>(s.art) << " "
      << s.fertig << "/" << s.gesamt << " " << offeneBegegnung(t, t.runden.empty() ? Runde{} : t.runden.back()) << "\n";
    zeigeAbweichungen(o, v, t);
    for (const Platzziffer &p : platzziffern(t, rw))
        o << "  platzziffer " << p.startnummer << " " << p.zehntel << " " << p.grund << " " << static_cast<int>(p.art) << "\n";
    for (const Runde &r : t.runden) {
        o << "  musik " << musikangabe(t, r, rw) << "\n";
        for (int d = 0; d < static_cast<int>(effektiveTaenze(t, r).size()); ++d)
            if (erfassungsart(r) == Erfassungsart::Plaetze) {
                const Tanzrechnung x = rechneTanz(t, r, d);
                o << "  rechnung";
                for (const auto &zeile : x.spalten)
                    for (const Majoritaetszelle &c : zeile)
                        o << " " << c.anzahl << "/" << c.summe << c.mitSumme << c.entschieden;
                for (const double p : x.plaetze)
                    o << " " << zahl(p);
                o << "\n";
            }
    }
    const Startbuchergebnis e = startbuchergebnis(v, t);
    o << "  startbuch " << e.grund << " " << e.teilnehmer << "/" << e.jeGeschlagenes << "/" << e.hoechstens << " " << e.naechsteKlasse << "\n";
    for (const Startbuchzeile &x : e.zeilen)
        o << "   " << x.startnummer << " " << text(x.platz) << " " << x.geschlagen << "/" << x.mindestpunkte << "/" << x.punkte << x.platzierung << " " << x.punkteVorher << "/"
          << x.platzierungenVorher << " " << static_cast<int>(x.aufstieg) << x.direktaufstieg << " " << x.hinweis << "\n";
    saetze(o, "doppelstart", doppelstarthinweiseImTurnier(v, t));
}

void veranstaltung(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsveranstaltung(z);
    zeigePlan(o, v);
    const Veranstaltungspruefung p = pruefeVeranstaltung(v);
    o << " geprüft " << p.turniere << "/" << p.begonnen << "/" << p.ausgefallen << "\n";
    for (const Veranstaltungsbefund &b : p.befunde)
        o << "  befund T" << b.turnierId << " " << static_cast<int>(b.bereich) << static_cast<int>(b.schwere) << static_cast<int>(b.stelle) << " " << b.id << " " << b.wer << ": " << b.text
          << "\n";
    for (const Bereichsumfang &b : p.umfang)
        o << "  umfang " << b.geprueft << " " << b.nichtGeprueft << " " << b.fehler << "/" << b.hinweise << "\n";
    const std::string jetzt = "2027-03-06T" + uhrzeit(z) + ":00";
    zeigePersonal(o, z, v, z.prozent(50) ? jetzt : "");
    zeigeOptimierung(o, v);
    for (Turnier &t : v.turniere) {
        if (z.prozent(65))
            spiele(z, t, regelnDesTurniers(v, t));
        if (t.runden.size() > 0 && z.prozent(30)) {
            t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
            t.ablauf.ende = jetzt;
        }
        if (z.prozent(6))
            t.ablauf.zustand = Ablaufzustand::Ausgefallen;
    }
    if (z.prozent(80))
        veroeffentlicheZeitplan(v, "2027-03-01T10:00:00");
    fuehrePlanAus(o, z, v);
    zeigeUebersicht(o, v, {}, jetzt);
    zeigeUebersicht(o, v, {"2027-03-06", z.bis(3)}, "");
    for (const Turnier &t : v.turniere)
        zeigeTurnierstand(o, v, t);
    for (const bool englisch : {false, true}) {
        const Programm x = berechneProgramm(v, "2027-03-06", jetzt, englisch, z.bis(2));
        o << " programm " << x.tag << x.prognose << "\n";
        for (const Programmflaeche &f : x.flaechen)
            for (const Programmpunkt &q : f.punkte)
                o << "  " << f.name << f.verspaetungBekannt << f.verspaetung << " #" << q.positionId << " " << q.text << " " << static_cast<int>(q.stand) << q.geschaetzt << " " << q.geplant << " "
                  << q.start << " " << q.ende << "\n";
    }
    const Startgeldabrechnung a = berechneStartgeld(v);
    const auto summe = [&o](const std::string &was, const StartgeldSumme &s) {
        o << "  geld " << was << " " << s.soll << "/" << s.bezahlt << "/" << s.offen << "/" << s.ueberzahlt << " " << s.bar << "/" << s.ueberweisung << "/" << s.sonstige << " "
          << s.starterMitOffen << "\n";
    };
    summe("gesamt", a.gesamt);
    for (const auto &[tag, s] : a.jeTag)
        summe(tag, s);
    for (const auto &[kasse, s] : a.jeKasse)
        summe(kasse, s);
    for (const StartgeldStarter &s : a.starter)
        o << "  starter " << s.starterId << " " << s.soll << "/" << s.bezahlt << "/" << s.offen << "/" << s.ueberzahlt << "/" << s.buchungen << " " << s.meldungen.size() << "\n";
    for (const StartgeldVerein &s : a.vereine)
        o << "  verein " << s.verein << " " << s.starter << " " << s.soll << "/" << s.bezahlt << "/" << s.offen << "\n";
    for (const StartgeldTurnier &s : a.turniere)
        o << "  turnier " << s.turnier << " " << s.soll << "/" << s.bezahlt << "/" << s.offen << " " << s.meldungen << "/" << s.offeneMeldungen << "\n";
    for (const char *suche : {"Paul1", "paula 12", "7", "tsc", "WR A"})
        for (const Checkintreffer &x : sucheZumCheckin(v, {z.prozent(50) ? "2027-03-06" : "", -1}, suche))
            o << "  treffer " << suche << " " << x.starterId << " " << liste(x.startnummern) << x.perCode << x.wertungsrichterId << x.aehnlich << " " << x.hinweis << "\n";
}

// --- Startnummern ------------------------------------------------------------------

void startnummern(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    v.startnummernModus = static_cast<StartnummernModus>(z.bis(3));
    v.startnummernWdsfZuerst = z.prozent(50);
    v.startnummernDreistellig = z.prozent(30);
    v.startnummernUebrigeAb = z.prozent(50) ? 200 : 1;
    for (Starter &s : v.starter)
        if (z.prozent(15))
            s.art = z.prozent(50) ? StarterArt::Einzel : StarterArt::Team;
    const int n = 1 + z.bis(4);
    for (int i = 1; i <= n; ++i) {
        v.turniere.push_back(zufallsmeldung(z, v, i));
        Turnier &t = v.turniere.back();
        if (z.prozent(20))
            spiele(z, t, regelnDesTurniers(v, t));
        for (Meldung &m : t.meldungen)
            if (z.prozent(85))
                m.anwesenheit = Anwesenheit::Offen;
    }
    const auto zeigeNummern = [&] {
        for (const Turnier &t : v.turniere) {
            o << "  T" << t.id;
            for (const Meldung &m : t.meldungen)
                o << " " << m.starterId << ":" << m.startnummer;
            o << " konflikt " << nummernkonfliktHinweis(v, t) << " wdsf " << wdsfNummernHinweis(v, t) << "\n";
        }
    };
    zeigeNummern();
    for (Turnier &t : v.turniere) {
        const int id = 1 + z.bis(120);
        o << "  nächste " << id << " " << naechsteStartnummer(v, t, id) << " " << freieWdsfNummer(v, t, id) << "\n";
        o << "  gemeldet " << melde(v, t, id).startnummer << "\n";
        const int alt = z.aus(t.meldungen).starterId, neu = 1 + z.bis(60);
        o << "  setze " << alt << " auf " << neu << ": " << setzeStartnummer(v, t, alt, neu) << "\n";
        std::map<int, int> ziele;
        for (int i = 0; i < 3; ++i)
            ziele[z.aus(t.meldungen).starterId] = z.aus(t.meldungen).startnummer;
        const std::set<int> gesetzt = setzeStartnummern(v, t, ziele);
        o << "  tausch " << liste(std::vector<int>(gesetzt.begin(), gesetzt.end())) << "\n";
    }
    zeigeNummern();
    const Nummernvergabe e = vergebeStartnummern(v);
    o << "  vergabe " << e.fehler << "\n";
    for (const Nummernkreisergebnis &k : e.kreise)
        o << "   kreis " << k.tag << " " << k.turnier << " " << static_cast<int>(k.art) << " " << k.wdsf.anzahl << "/" << k.wdsf.von << "-" << k.wdsf.bis << " " << k.uebrige.anzahl << "/"
          << k.uebrige.von << "-" << k.uebrige.bis << " " << k.behalten << "\n";
    zeigeNummern();
    o << "  abdruck " << abdruck(v) << "\n";
}

// --- Ligatabelle und Serienwertung ---------------------------------------------------

void liga(Aus &o, Zufall &z)
{
    Ligazusammenstellung l;
    l.titel = "Liga";
    l.regeln = ligaregelnJmc("2027-03-06").value_or(Ligaregeln{});
    const int formationen = 2 + z.bis(6), turniere = 1 + z.bis(5), richter = 3 + 2 * z.bis(3);
    for (int k = 0; k < turniere; ++k) {
        Ligaturnier t;
        t.titel = "Ligaturnier " + std::to_string(k + 1);
        t.datum = "2027-0" + std::to_string(1 + z.bis(6)) + "-10";
        t.turnierNummer = std::to_string(100 + k);
        t.regelwerk = "TSO 2027";
        t.datei = z.prozent(85) ? "datei" + std::to_string(k) : "";
        t.gestartet = formationen;
        const std::vector<int> plaetze = z.folge(formationen);
        for (int i = 0; i < formationen; ++i) {
            if (z.prozent(5))
                continue;
            Ligateilnehmer x;
            x.startnummer = i + 1;
            x.name = "Formation " + std::to_string(i + 1);
            x.verein = "Verein " + std::to_string(i % 3);
            x.teamId = z.prozent(70) ? "T" + std::to_string(i + 1) : "";
            x.status = z.prozent(88) ? Ligastatus::Ertanzt : static_cast<Ligastatus>(z.bis(5));
            x.zehntel = 10 * (z.prozent(70) ? plaetze[static_cast<std::size_t>(i)] : 1 + i / 2);
            x.zehntel += z.prozent(10) ? 5 : 0;
            x.wertung = z.prozent(85) ? static_cast<Ligawertung>(1 + z.bis(3)) : Ligawertung::Keine;
            x.platzierungsrunde = z.prozent(5);
            if (x.wertung != Ligawertung::Keine)
                for (int w = 0; w < richter; ++w)
                    x.wertungen.push_back(z.prozent(60) ? 1 + i / 2 : 1 + z.bis(formationen));
            t.teilnehmer.push_back(x);
        }
        o << "  hinzu " << fuegeLigaturnierHinzu(l, t) << "\n";
    }
    if (z.prozent(20))
        o << "  zuordnung " << setzeLigazuordnung(l, 0, 0, z.bis(4) - 1) << "\n";
    if (z.prozent(15) && !l.formationen.empty())
        l.formationen.front().ausserWertung = true;
    const Ligatabelle e = werteLiga(l);
    o << "  tabelle " << e.vollstaendig << "\n";
    for (const Ligazeile &x : e.zeilen) {
        o << "   " << x.formationId << " " << x.summe << " " << text(x.platz) << " regel " << x.regel << x.offen << " " << x.begruendung << " |";
        for (const Ligazelle &c : x.zellen)
            o << " " << ligazellenText(c) << static_cast<int>(c.status) << c.nichtGemeldet;
        o << "\n";
    }
    for (const Ligagleichstand &g : e.gleichstaende) {
        o << "   " << g.titel << "\n";
        saetze(o, "schritt", g.schritte);
    }
    saetze(o, "hinweis", e.hinweise);

    Serienzusammenstellung s;
    s.regeln = serienregelnAm("2027-03-06").value_or(Serienregeln{});
    s.startgruppe = s.regeln.startgruppen.empty() ? "" : s.regeln.startgruppen.front();
    s.qualifikationen = 2 + z.bis(5);
    for (int k = 0; k < turniere + 1; ++k) {
        Serienturnier t;
        t.titel = "Cup " + std::to_string(k + 1);
        t.datum = "2027-0" + std::to_string(1 + z.bis(6)) + "-1" + std::to_string(k);
        t.startgruppe = s.startgruppe;
        t.turnierNummer = std::to_string(200 + k);
        t.regelwerk = "TSO 2027";
        t.datei = "cup" + std::to_string(k);
        t.abschluss = k == turniere && z.prozent(60);
        const std::vector<int> plaetze = z.folge(8);
        for (int i = 0; i < 8; ++i) {
            if (z.prozent(25))
                continue;
            Serienteilnehmer x;
            x.startnummer = i + 1;
            x.name = "Paar " + std::to_string(i + 1);
            x.verein = "Verein";
            x.starterId = z.prozent(70) ? "S" + std::to_string(i + 1) : "";
            x.status = z.prozent(92) ? Serienstatus::Platziert : Serienstatus::Disqualifiziert;
            x.platz = x.status == Serienstatus::Platziert ? plaetze[static_cast<std::size_t>(i)] * (z.prozent(10) ? 4 : 1) : 0;
            t.teilnehmer.push_back(x);
        }
        o << "  cup " << fuegeSerienturnierHinzu(s, t) << "\n";
    }
    const Serienwertung w = werteSerie(s);
    o << "  serie " << w.gewertet << w.endgueltig << "\n";
    for (const Serienzeile &x : w.zeilen) {
        o << "   " << x.paarId << " " << x.summe << " " << text(x.platz) << " |";
        for (const Serienzelle &c : x.zellen)
            o << " " << serienzellenText(c) << c.punkte << c.gestrichen;
        o << "\n";
    }
    saetze(o, "hinweis", w.hinweise);
}

// --- Testwertungen, Check-in und Auslesen für die Ligatabelle ------------------------

// fuelleRundeZufaellig zieht aus std::normal_distribution, deren Folge je Plattform anders ist: Die Werte selbst stehen
// deshalb nicht in der Referenz. Für einen Vergleich zweier Stände auf demselben Rechner einschalten.
bool genaueZufallswerte = false;

void testmodus(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    v.turniere = {zufallsmeldung(z, v, 1), zufallsmeldung(z, v, 2)};
    for (int i = z.prozent(60) ? 40 : 0; i > 0 && !ligaregelnImTurnier(v, v.turniere.front()); --i)
        v.turniere.front() = zufallsmeldung(z, v, 1);
    o << v.turniere.front().wettbewerbsart << "\n";
    for (int i = 0; i < 12; ++i) {
        Checkinbuchung b;
        b.kennung = "b" + std::to_string(i);
        b.zeitpunkt = "2027-03-06T" + uhrzeit(z) + ":00";
        if (z.prozent(20)) {
            b.wertungsrichterId = 1 + z.bis(13);
            b.tag = "2027-03-06";
            b.wrVorher = static_cast<WrAnwesenheit>(z.bis(2));
            b.wrNeu = static_cast<WrAnwesenheit>(z.bis(3));
        } else {
            const Turnier &x = z.aus(v.turniere);
            const Meldung &m = z.aus(x.meldungen);
            b.starterId = z.prozent(80) ? m.starterId : 1 + z.bis(125);
            b.eintraege = {{x.id, z.prozent(80) ? m.anwesenheit : Anwesenheit::Offen, static_cast<Anwesenheit>(z.bis(4)), z.prozent(20), Sonderstart::Keine, z.prozent(8)}};
        }
        o << "  checkin " << b.starterId << "/" << b.wertungsrichterId << ": " << bucheCheckin(v, b) << "\n";
    }
    for (const int id : {3, 17, 120})
        for (const Checkintreffer &x : sucheZumCheckin(v, {"2027-03-06", z.bis(3) - 1}, checkincodeStarter(v, id)))
            o << "  code " << x.starterId << " " << liste(x.startnummern) << x.perCode << x.wertungsrichterId << " " << x.hinweis << "\n";
    Turnier &t = v.turniere.front(); // erst jetzt: bucheCheckin ersetzt die Veranstaltung
    const Regelwerk &rw = regelnDesTurniers(v, t);
    spiele(z, t, rw);
    o << "  liga " << ligaregelnImTurnier(v, t).has_value() << " " << ligaturnierHindernis(v, t) << "\n";
    if (ligaregelnImTurnier(v, t) && ligaturnierHindernis(v, t).empty())
        for (const Ligateilnehmer &x : leseLigaturnier(v, t, "datei").teilnehmer)
            o << "   " << x.startnummer << " " << x.name << " " << static_cast<int>(x.status) << " " << x.zehntel << " " << static_cast<int>(x.wertung) << x.platzierungsrunde << " "
              << liste(x.wertungen) << "\n";
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        if (z.prozent(70))
            for (auto &tanz : t.runden[static_cast<std::size_t>(ri)].wertungen)
                for (auto &zeile : tanz)
                    std::fill(zeile.begin(), zeile.end(), 0);
        const int gefuellt = fuelleRundeZufaellig(t, ri, static_cast<unsigned>(1 + z.bis(1000)));
        o << "  gefüllt " << ri << " " << gefuellt << " ziel " << ajsTestziel(t, ri, rw) << " "
          << schnappschussText(schnappschussAusRegelwerk(t, ri, rw)) << "\n";
    }
}

// --- Abgleich der digitalen Wertung --------------------------------------------------

DigiAbgabe zufallsabgabe(Zufall &z, const Turnier &t, const Runde &r, int ri, int wr, int tanz)
{
    DigiAbgabe b;
    b.runde = ri;
    b.wertungsrichterId = wr;
    b.tanz = tanz;
    b.uebernommen = z.prozent(92);
    b.startnummern = r.startnummern;
    if (z.prozent(8) && !b.startnummern.empty())
        b.startnummern.pop_back();
    if (z.prozent(5))
        b.startnummern.push_back(99);
    b.taenze = effektiveTaenze(t, r);
    if (z.prozent(4))
        b.taenze.push_back("Zugabe");
    const auto &gericht = effektiveWertungsrichter(t, r);
    const auto wi = static_cast<std::size_t>(std::find(gericht.begin(), gericht.end(), wr) - gericht.begin());
    const int treu = z.prozent(70) ? 100 : 80;
    const auto wert = [&](int gueltig) { return z.prozent(treu) ? gueltig : z.bis(3); };
    if (tanz >= 0) { // absolute Wertung: ein Bogen je Tanz
        b.werte.emplace_back();
        b.werte2.resize(4);
        for (const int nr : b.startnummern) {
            const AjsEintrag *x = ajsWertung(r.ajs, tanz, nr, wr);
            const AjsEintrag e = x ? *x : AjsEintrag{};
            b.werte[0].push_back(wert(e.wert1));
            b.werte2[0].push_back(wert(e.wert2));
            b.werte2[1].push_back(e.wert3);
            b.werte2[2].push_back(e.wert4);
            b.werte2[3].push_back(e.wert5);
        }
        return b;
    }
    for (std::size_t d = 0; d < b.taenze.size(); ++d) {
        b.werte.emplace_back();
        b.lifts.emplace_back();
        for (std::size_t s = 0; s < b.startnummern.size(); ++s) {
            const bool da = d < r.wertungen.size() && s < r.wertungen[d].size() && wi < r.wertungen[d][s].size();
            b.werte.back().push_back(wert(da ? static_cast<int>(r.wertungen[d][s][wi]) : 0));
            if (z.prozent(2))
                b.lifts.back().push_back(b.startnummern[s]);
        }
    }
    return b;
}

void digi(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    v.turniere = {zufallsmeldung(z, v, 1)};
    Turnier &t = v.turniere.front();
    spiele(z, t, regelnDesTurniers(v, t));
    DigiVergleichsdaten d;
    d.protokollOk = z.prozent(85);
    long long ms = 1000, nr = 1;
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (z.prozent(90))
            r.eingabe = Eingabeweg::Digital;
        std::vector<int> richter = effektiveWertungsrichter(t, r);
        if (z.prozent(10))
            richter.push_back(12);
        for (const int wr : richter) {
            if (z.prozent(10))
                continue;
            const int tanz = istAjsRunde(r) ? z.bis(2) : -1;
            for (int i = z.prozent(75) ? 1 : 2; i > 0; --i) {
                DigiAbgabe b = zufallsabgabe(z, t, r, ri, wr, tanz);
                b.ms = ms += z.bis(1000);
                b.nr = z.prozent(90) ? nr++ : 0;
                d.abgaben.push_back(b);
                if (i == 1 && !z.prozent(25))
                    break;
                DigiEreignis e;
                e.art = z.prozent(60) ? DigiEreignis::Art::Entsperrt : DigiEreignis::Art::Handaenderung;
                e.runde = ri;
                e.wertungsrichterId = wr;
                e.tanz = tanz;
                e.ms = ms += z.bis(1000);
                e.nr = z.prozent(90) ? nr++ : 0;
                e.wer = "Turnierleitung";
                e.grund = "vertippt";
                e.beimLaden = z.prozent(20);
                if (e.art == DigiEreignis::Art::Handaenderung && !r.startnummern.empty())
                    e.zellen = {{0, z.aus(r.startnummern), {z.bis(2)}, {z.bis(2)}}, {0, r.startnummern.front(), {1}, {0}}};
                d.ereignisse.push_back(e);
            }
        }
    }
    const auto zelle = [&o](const DigiZelle &c) { o << " [" << c.tanz << " " << c.startnummer << " " << c.alt.wert << c.alt.lift << ">" << c.neu.wert << c.neu.lift << "]"; };
    for (const DigiRundenvergleich &r : vergleicheDigital(t, d)) {
        o << " runde " << r.runde << " " << r.verglichen() << "/" << r.abweichungen() << "\n";
        for (const DigiBogenstand &b : r.boegen) {
            o << "  bogen " << b.wertungsrichterId << "/" << b.tanz << " " << static_cast<int>(b.stand) << " " << liste(b.nurAufBogen) << " " << liste(b.nurInRunde);
            for (const DigiAbweichung &a : b.abweichungen) {
                zelle(a.zelle);
                o << a.ms << a.wer << a.grund << a.beimLaden << a.nachEntsperren;
            }
            o << "\n";
        }
        for (const DigiKorrektur &k : r.korrekturen) {
            o << "  korrektur " << k.wertungsrichterId << "/" << k.tanz << " " << k.entsperrt << "/" << k.erneut << " " << k.wer << " " << k.grund << k.punkteGeaendert;
            for (const DigiZelle &c : k.zellen)
                zelle(c);
            o << "\n";
        }
        for (const DigiEreignis &e : r.zurueckgenommen)
            o << "  zurück " << e.wertungsrichterId << " " << e.ms << "\n";
    }
}

// --- Abläufe der Regeldateien --------------------------------------------------------

void stoerePhase(Zufall &z, Phase &p, const std::string &fremd)
{
    switch (z.bis(14)) {
    case 0: p.wertung = z.prozent(50) ? "" : "unbekannt"; break;
    case 1: p.wiederholbar = !p.wiederholbar; break;
    case 2: p.hoechstens = z.bis(4); break;
    case 3: p.auswahl.reset(); break;
    case 4: p.weiter.clear(); break;
    case 5:
        if (!p.weiter.empty())
            p.weiter.pop_back();
        break;
    case 6:
        if (!p.weiter.empty() && !p.weiter.front().ziele.empty())
            p.weiter.front().ziele.front().ziel = z.prozent(50) ? fremd : "nirgends";
        break;
    case 7:
        if (!p.weiter.empty())
            p.weiter.front().wenn.starter.ab = z.bis(20);
        break;
    case 8: p.typ = static_cast<Phasentyp>(z.bis(3)); break;
    case 9: p.plaetzeAb = z.bis(5); break;
    case 10: p.anschliessendAn = z.prozent(50) ? fremd : "nirgends"; break;
    case 11: p.hoffnungsrunde = fremd; break;
    case 12: p.startfolge = Bausteinbezug{z.prozent(50) ? kFolgeJeRunde : "gibtsnicht@1", {}, {}, false, "", "", "", {}}; break;
    default: p.mindestStarter = z.bis(9);
    }
}

void stoereAblauf(Zufall &z, Regelwerk &rw)
{
    Ablaufdefinition &a = z.aus(rw.ablaeufe.ablaeufe);
    if (a.phasen.empty())
        return;
    const std::string fremd = z.aus(a.phasen).id;
    switch (z.bis(8)) {
    case 0: a.phasen.pop_back(); break;
    case 1: a.phasen.push_back(a.phasen.front()); break;
    case 2: a.start.clear(); break;
    case 3: a.planung.reset(); break;
    case 4:
        if (!rw.ablaeufe.beispiele.empty()) {
            Beispielrechnung &b = z.aus(rw.ablaeufe.beispiele);
            switch (z.bis(6)) {
            case 0: b.ablauf = "unbekannt"; break;
            case 1: b.starter.push_back(b.starter.empty() ? 1 : b.starter.front()); break;
            case 2: b.wertungsrichter += 1; break;
            case 3: b.erwarteteFolge.push_back("nirgends"); break;
            case 4:
                if (!b.runden.empty() && !b.runden.front().wertungen.empty())
                    b.runden.front().wertungen.pop_back();
                break;
            default:
                if (!b.erwartetePlaetze.empty())
                    b.erwartetePlaetze.front().platz += 1;
            }
        }
        break;
    default: stoerePhase(z, z.aus(a.phasen), fremd);
    }
}

void zeigeAblaufplan(Aus &o, const Ablaufplan &p)
{
    o << " plan " << p.art << " " << p.ablauf << " " << liste(p.turnierformen) << " " << liste(p.startgruppen) << p.implizit << " " << p.kopf << " " << p.fehler << " " << p.ebenen << " "
      << zahl(p.breite) << "x" << zahl(p.hoehe) << "\n";
    for (const Planknoten &k : p.knoten)
        o << "  knoten " << k.id << " " << static_cast<int>(k.art) << static_cast<int>(k.typ) << " " << k.titel << " " << liste(k.zeilen) << " " << k.wertung << " " << liste(k.bausteine) << " "
          << k.wiederholung << " " << k.durch << " " << liste(k.optionen) << k.begruendungPflicht << k.offen << " " << k.ebene << "/" << k.spalte << " " << zahl(k.x) << "," << zahl(k.y) << " "
          << zahl(k.breite) << "x" << zahl(k.hoehe) << "\n";
    for (const Plankante &k : p.kanten) {
        o << "  kante " << k.von << ">" << k.nach << " " << liste(k.beschriftung) << " " << k.feld << k.entscheidung << k.planung << k.ruecklauf << " " << liste(k.spur) << " "
          << zahl(k.beschriftungsmitte.x) << "," << zahl(k.beschriftungsmitte.y) << " " << zahl(k.beschriftungsbreite);
        for (const Planpunkt &x : k.weg)
            o << " " << zahl(x.x) << "," << zahl(x.y);
        o << "\n";
    }
    saetze(o, "gesperrt", p.sperrgruende);
    saetze(o, "zusatz", p.zusatz);
    for (const Legendeneintrag &l : p.legende)
        o << "  legende " << l.art << " " << l.text << "\n";
}

void ablaeufe(Aus &o, Zufall &z)
{
    Regelwerk rw = zufallsregelwerk(z);
    const std::vector<Ablaufvariante> varianten = ablaufvarianten(rw);
    for (const Ablaufvariante &x : varianten)
        o << " variante " << x.art << " " << x.ablauf << " " << liste(x.turnierformen) << " " << liste(x.startgruppen) << x.cup << "\n";
    for (const Ablaufuebersicht &u : ablaufuebersicht(rw)) {
        o << " übersicht " << u.variante.art << " " << u.variante.ablauf << u.gesperrt << " " << u.ajsAb << " " << liste(u.ajsStartgruppen) << " " << u.ajsSolotaenze << "\n";
        for (const Uebersichtsrunde &r : u.runden) {
            o << "  " << r.id << " " << r.name << static_cast<int>(r.typ) << r.wiederholbar;
            for (const Wertungsangebot &w : r.wertungen)
                o << " " << w.name << "/" << w.erfassung << "/" << w.auswertung;
            for (const Uebersichtsfolge &f : r.danach)
                o << " > " << liste(f.wertungen) << " " << liste(f.ziele) << " " << f.durch;
            o << "\n";
        }
    }
    for (int i = z.bis(3); i > 0; --i)
        stoereAblauf(z, rw);
    for (const Ablaufmeldung &m : pruefeAblaufdaten(rw))
        o << " meldung " << m.pfad << ": " << m.text << "\n";
    for (const Ablaufdefinition &a : rw.ablaeufe.ablaeufe) {
        saetze(o, "nicht startbar", a.sperrgruende);
        saetze(o, "nicht ausführbar", nichtAusfuehrbar(rw.ablaeufe, a, rw));
    }
    for (const Ablaufmeldung &m : fuehreBeispieleAus(rw))
        o << " beispiel " << m.pfad << ": " << m.text << "\n";
    Planoptionen p;
    p.englisch = z.prozent(30);
    for (int i = 0; i < 3 && !varianten.empty(); ++i) {
        const Ablaufvariante &x = z.aus(varianten);
        zeigeAblaufplan(o, ablaufplanDerArt(rw, x.art, x.ablauf, p));
    }
}

// --- Meldung, Startbuch und kleine Eingaben ----------------------------------------

// Das erste von höchstens `versuche` zufälligen Turnieren, das `passt`
template<class F> Turnier gesuchteMeldung(Zufall &z, const Veranstaltung &v, int id, int versuche, const F &passt)
{
    Turnier t = zufallsmeldung(z, v, id);
    while (versuche-- > 0 && !passt(t))
        t = zufallsmeldung(z, v, id);
    return t;
}

Aufstiegstabelle zufallstabelle(Zufall &z)
{
    Aufstiegstabelle tab;
    tab.klassenfolge = {"D", "C", "B", "A", "S"};
    tab.klassenOhnePunkte = {"S"};
    tab.punkteHoechstens = 5 + z.bis(20);
    for (const char *gruppe : {"Hauptgruppe", "Senioren I", "Jugend"})
        for (const char *art : {"Standard", "Latein"})
            for (const char *klasse : {"C", "B", "A", "S"})
                if (z.prozent(80)) {
                    Aufstiegsregel r;
                    r.startgruppe = gruppe;
                    r.turnierart = art;
                    r.inKlasse = klasse;
                    r.platzierungen = 1 + z.bis(7);
                    r.bisPlatz = 1 + z.bis(6);
                    r.punkte = 10 * z.bis(20);
                    tab.regeln.push_back(r);
                }
    return tab;
}

void zeigeAufstieg(Aus &o, Zufall &z, const Aufstiegstabelle &tab)
{
    Aufstiegsturnier t;
    t.startgruppe = eins(z, std::vector<std::string>{"Hauptgruppe", "Senioren I", "Jugend", "Kinder"});
    t.turnierart = z.prozent(50) ? "Standard" : "Latein";
    t.startklasse = std::string(1, "DCBAS"[z.bis(5)]);
    t.ersterOrdnung = z.prozent(85);
    std::vector<Aufstiegseingabe> l;
    for (int i = 0, platz = 1; i < 1 + z.bis(12); ++i) {
        Aufstiegseingabe e;
        e.startnummer = i + 1;
        const int geteilt = z.prozent(20) ? 1 : 0;
        if (!z.prozent(10))
            e.platz = {platz, platz + geteilt};
        platz += z.prozent(85) ? 1 : 0;
        e.disqualifiziert = z.prozent(10);
        if (z.prozent(80))
            e.bisherigePunkte = z.bis(200);
        if (z.prozent(80))
            e.bisherigePlatzierungen = z.bis(8);
        l.push_back(e);
    }
    o << " aufstieg " << t.startgruppe << "/" << t.turnierart << "/" << t.startklasse << t.ersterOrdnung << "\n";
    for (const Aufstiegszeile &x : berechneAufstieg(t, l, tab))
        o << "  " << x.startnummer << " " << text(x.platz) << " " << x.punkte << x.platzierung << static_cast<int>(x.aufstieg) << " " << x.hinweis << "\n";
}

void zeigeEingaben(Aus &o, Zufall &z)
{
    const auto zufallstext = [&z](const std::vector<std::string> &teile, int hoechstens) {
        std::string s;
        for (int i = z.bis(hoechstens + 1); i > 0; --i)
            s += z.aus(teile);
        return s;
    };
    for (int i = 0; i < 12; ++i) {
        const std::string s = zufallstext({"1", "2", "50", "000", "123", ".", ",", " ", "€", "EUR", "x", "-"}, 6);
        const std::optional<Cent> c = leseBetrag(s);
        o << "  betrag „" << s << "“ " << (c ? std::to_string(*c) : "-") << "\n";
    }
    for (int i = 0; i < 6; ++i) {
        const std::string vorn = eins(z, std::vector<std::string>{"Hgr", "Hauptgruppe ", "Sen ", "S", "Jun. ", "Jug", "Kin ", "Kinder", "Masters", "Senioren "});
        const std::string s = vorn + eins(z, std::vector<std::string>{"", "I", "II", "III", "IV", "V", "1", "2", "5", "I/II", "x"});
        o << "  startgruppe " << s << ": " << aufstiegsStartgruppe(s) << "\n";
    }
    std::vector<std::string> zeilen, fehler;
    for (int i = z.bis(5); i > 0; --i)
        zeilen.push_back(zufallstext({"1", "2", "17", " ", ",", ";", "\t", "a", "0", "1234567", " 5"}, 8));
    for (const std::vector<int> &g : leseGruppenZeilen(zeilen, &fehler))
        o << "  gruppe " << liste(g) << "\n";
    saetze(o, "gruppenfehler", fehler);

    Auslosung a;
    for (int d = z.bis(4); d > 0; --d) {
        a.push_back({});
        for (int g = z.bis(4); g > 0; --g) {
            std::vector<int> gruppe = z.folge(10);
            gruppe.resize(static_cast<std::size_t>(z.bis(6)));
            a.back().push_back(gruppe);
        }
    }
    std::vector<int> feld = z.folge(12);
    feld.resize(static_cast<std::size_t>(z.bis(13)));
    for (const auto &tanz : passeAuslosungAn(a, feld, z.bis(5))) {
        o << "  auslosung";
        for (const std::vector<int> &g : tanz)
            o << " " << liste(g);
        o << "\n";
    }
}

void zeigePunktzettel(Aus &o, Zufall &z)
{
    const int starter = 1 + z.bis(7), gebiete = 1 + z.bis(4);
    const bool plaetze = z.prozent(50);
    const std::vector<int> nummern = z.folge(starter), rang = z.folge(starter);
    std::set<int> aus;
    std::vector<int> werte;
    Punktmatrix punkte(static_cast<std::size_t>(starter));
    for (int s = 0; s < starter; ++s) {
        if (z.prozent(10))
            aus.insert(nummern[static_cast<std::size_t>(s)]);
        werte.push_back(plaetze ? (z.prozent(90) ? rang[static_cast<std::size_t>(s)] : 0) : z.bis(2));
        for (int g = 0; g < gebiete; ++g)
            punkte[static_cast<std::size_t>(s)].push_back(z.prozent(4) ? -1 : z.bis(5));
    }
    saetze(o, "punktzettel", pruefePunktzettel(nummern, aus, punkte, werte, plaetze));
}

void zeigeMeldung(Aus &o, const Veranstaltung &v, const Turnier &t, const Starter &s)
{
    const Doppelstartbefund b = pruefeDoppelstart(v, t, s);
    o << "  doppelstart " << s.id << " " << static_cast<int>(b.art) << " " << b.eigeneGruppe << " " << b.satz << "\n";
    saetze(o, "zusatz", b.zusatz);
    saetze(o, "klasse", b.klasse);
}

void meldung(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    const std::vector<std::string> gruppen{"Hauptgruppe", "Hauptgruppe II", "Jugend", "Junioren I", "Junioren II", "Kinder", "Kinder I", "Senioren I", "Senioren II", "Masters III", "Unbekannt"};
    for (Starter &s : v.starter) {
        if (z.prozent(6))
            s.zulassung = Startzulassung::DvetEquality;
        if (z.prozent(5))
            s.art = StarterArt::Team;
        for (const char *art : {"Standard", "Latein"})
            if (z.prozent(75)) {
                Startbuchstand b;
                b.turnierart = art;
                b.startgruppe = z.aus(gruppen);
                b.startklasse = z.prozent(90) ? std::string(1, "DCBAS"[z.bis(5)]) : "";
                b.punkte = z.bis(200) - 1;
                b.platzierungen = z.bis(8) - 1;
                if (z.prozent(40)) {
                    b.zielPunkte = z.bis(200);
                    b.zielPlatzierungen = z.bis(8);
                    b.platzierungBis = 3;
                    b.quelle = z.prozent(50) ? "Startliste" : "";
                }
                s.startbuch.push_back(b);
            }
    }
    for (int i = 1; i <= 4; ++i) {
        v.turniere.push_back(gesuchteMeldung(z, v, i, z.prozent(85) ? 20 : 0, [&v](const Turnier &t) { return hatStartbuchbezug(v, t); }));
        Turnier &t = v.turniere.back();
        if (z.prozent(8))
            t.startgruppe = z.aus(gruppen);
        if (z.prozent(6))
            t.turnierform = "";
        for (Meldung &m : t.meldungen) {
            if (z.prozent(6))
                m.sonderstart = static_cast<Sonderstart>(z.bis(3));
            if (z.prozent(20))
                m.status = Meldestatus::Nachgemeldet;
        }
    }
    const Aufstiegstabelle tab = zufallstabelle(z);
    const Aufstiegstabellenwahl wahl = [&](const std::string &) { return &tab; };
    for (const Turnier &t : v.turniere) {
        o << " " << static_cast<int>(verbandDesTurniers(t)) << " " << t.wettbewerbsart << "/" << t.turnierform << "/" << t.startgruppe << "/" << t.startklasse << "/" << t.turnierart << "\n";
        for (std::size_t i = 0; i < t.meldungen.size() && i < 8; ++i)
            zeigeMeldung(o, v, t, *findeStarter(v, t.meldungen[i].starterId));
        const Equalitystatus e = equalityImTurnier(v, t);
        o << "  equality " << static_cast<int>(e.zulassung) << " " << e.zeile() << "\n";
        saetze(o, "grund", e.gruende);
        const Beschlussrahmen r = beschlussrahmen(t, regelnDesTurniers(v, t));
        o << "  beschluss " << r.erlaubt << r.pflicht << r.bisPlatz << " " << r.fundstelle << "/" << r.ersatzbestaetigung << " " << r.text << "\n";
    }
    for (int id = 1; id <= 12; ++id) {
        const Startbuchpruefung p = pruefeStartbuch(v, {"", 0}, id, z.prozent(70) ? wahl : Aufstiegstabellenwahl{});
        o << " startbuch " << id << " " << static_cast<int>(p.dringendster) << "\n";
        for (const Startbuchsektion &x : p.sektionen)
            o << "  " << x.turnierart << " " << liste(x.turniere) << " " << x.gemeldeteKlasse << " " << x.daten << x.stand.startklasse << " " << x.grenzePunkte << "/" << x.grenzePlatzierungen << "/"
              << x.grenzeBisPlatz << " " << x.grenzeQuelle << " " << static_cast<int>(x.hinweis) << "\n";
    }
    zeigeAufstieg(o, z, tab);
    zeigeEingaben(o, z);
    zeigePunktzettel(o, z);
}

// --- Aufstellung der Teams ---------------------------------------------------------

void stelleTeamAuf(Zufall &z, Starter &s)
{
    s.art = StarterArt::Team;
    s.teamname = "Team " + std::to_string(s.id);
    s.ausEsv = z.prozent(5);
    for (int nr : z.folge(z.prozent(95) ? 4 + z.bis(18) : 0)) {
        Aktiver a;
        a.person.vorname = "Vor" + std::to_string(nr);
        a.person.nachname = "Nach" + std::to_string(nr + (z.prozent(70) ? 100 * s.id : 0)); // einzelne tanzen in mehreren Teams
        if (z.prozent(30))
            a.person.dtvId = "DE" + std::to_string(nr + 100 * s.id);
        a.geschlecht = z.prozent(3) ? "" : z.prozent(50) ? "m" : "w";
        a.nationalitaet = z.prozent(6) ? "" : z.prozent(75) ? "GER" : "AUT";
        a.startet = z.prozent(75);
        a.vonHand = z.prozent(50);
        s.aufstellung.push_back(a);
    }
    if (z.prozent(40)) {
        s.aufstellungMin = z.bis(8);
        s.aufstellungMax = s.aufstellungMin + z.bis(8);
    }
    if (z.prozent(30))
        s.aufstellungAusland = z.bis(4);
}

std::vector<std::string> zufallsauswahl(Zufall &z, const Starter &s, int prozent)
{
    std::vector<std::string> l;
    for (const Aktiver &a : s.aufstellung)
        if (z.prozent(prozent))
            l.push_back(aktivenschluessel(a));
    return l;
}

Aktivenaenderung zufallsaenderung(Zufall &z, const Starter &s)
{
    Aktivenaenderung a;
    a.starterId = z.prozent(96) ? s.id : 99;
    if (!s.aufstellung.empty() && z.prozent(75))
        a.alt = z.prozent(95) ? aktivenschluessel(z.aus(s.aufstellung)) : "gibt es nicht";
    if (z.prozent(70)) {
        Aktiver n;
        n.person.vorname = z.prozent(95) ? "Neu" + std::to_string(z.bis(5)) : "";
        n.person.nachname = "Nach" + std::to_string(z.bis(5));
        n.geschlecht = z.prozent(50) ? "m" : "w";
        n.nationalitaet = "GER";
        a.neu = n;
    }
    return a;
}

void aendereTeams(Aus &o, Zufall &z, Veranstaltung &v, int starterId)
{
    Veranstaltung dort = v;
    Teamaenderung alle;
    for (int i = z.bis(6); i > 0; --i) {
        const Aktivenaenderung a = zufallsaenderung(z, *findeStarter(dort, starterId));
        const Aktivenfehler f = aendereAktive(dort, a);
        o << "  ändere " << a.alt << " -> " << (a.neu ? aktiverText(*a.neu) : "") << ": " << static_cast<int>(f) << " " << abdruck(dort) << "\n";
        if (f == Aktivenfehler::Keiner && z.prozent(90))
            merkeAenderung(alle, a);
    }
    Starter &d = *findeStarter(dort, starterId);
    if (z.prozent(60)) {
        alle.startende = true;
        alle.vorher.push_back(aufgestellte(d));
        for (Aktiver &a : d.aufstellung)
            if (z.prozent(20))
                a.startet = !a.startet;
    }
    for (int i = z.prozent(40) ? 2 : 0; i > 0; --i)
        aendereAktive(v, zufallsaenderung(z, *findeStarter(v, starterId)));
    for (int i = 0; i < 2; ++i) {
        const std::vector<std::string> offen = uebernimmTeamaenderung(v, d, alle);
        o << "  übernommen " << abdruck(v) << "\n";
        saetze(o, "offen", offen);
    }
}

void aufstellung(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    v.turniere = {gesuchteMeldung(z, v, 1, z.prozent(95) ? 80 : 0, hatAufstellung)};
    Turnier &t = v.turniere.front();
    const Regelwerk &rw = regelnDesTurniers(v, t);
    t.meldungen.resize(std::min<std::size_t>(t.meldungen.size(), 7));
    for (const Meldung &m : t.meldungen)
        stelleTeamAuf(z, *findeStarter(v, m.starterId));
    if (z.prozent(75))
        spiele(z, t, rw);
    o << rw.verband << " " << t.wettbewerbsart << "/" << t.turnierform << "/" << t.startklasse << "\n";
    for (const Meldung &m : t.meldungen) {
        const Starter &s = *findeStarter(v, m.starterId);
        if (z.prozent(50))
            meldeErsatz(t, s, zufallsauswahl(z, s, 15));
        for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri)
            if (z.prozent(40))
                setzeStartende(v, t, ri, s.id, zufallsauswahl(z, s, 80));
    }
    for (const Meldung &m : t.meldungen) {
        const Starter &s = *findeStarter(v, m.starterId);
        saetze(o, "prüfung", pruefeAufstellung(t, rw, s, z.prozent(95) ? zufallsauswahl(z, s, 85) : std::vector<std::string>{}));
        for (int ri = 0; ri <= static_cast<int>(t.runden.size()); ++ri)
            saetze(o, "befund", aufstellungsbefund(v, t, rw, s, m.startnummer, std::max(0, ri - 1)));
    }
    for (int i = 0; i < 3; ++i)
        aendereTeams(o, z, v, z.aus(v.turniere.front().meldungen).starterId);
}

// --- Nach den Runden: Zwischenstände, Startbuch, Losungen ---------------------------

void zeigeStartbuch(Aus &o, const Veranstaltung &v)
{
    std::vector<int> alle;
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        alle.push_back(static_cast<int>(i));
    for (const Turnier &t : v.turniere) {
        const Startbuchergebnis e = startbuchergebnis(v, t);
        o << "  startbuch " << e.grund << " " << e.teilnehmer << "/" << e.jeGeschlagenes << "/" << e.hoechstens << " " << e.naechsteKlasse << "\n";
        for (const Startbuchzeile &x : e.zeilen)
            o << "   " << x.startnummer << "/" << x.starterId << " " << text(x.platz) << " " << x.geschlagen << "/" << x.mindestpunkte << "/" << x.punkte << x.platzierung << " " << x.punkteVorher << "/"
              << x.platzierungenVorher << " " << static_cast<int>(x.aufstieg) << x.direktaufstieg << " " << x.hinweis << "\n";
    }
    for (int id = 1; id <= 40; ++id)
        for (const Startbuchangabe &a : startbuchangaben(v, alle, id)) {
            const Startbuchsumme s = startbuchsumme(v, v.turniere.back(), id);
            o << "  angabe " << id << " " << a.art << "/" << a.startgruppe << " " << liste(a.turniere) << " " << a.gemeldeteKlasse << "/" << a.startklasse << " " << a.punkte << "/" << a.platzierungen << " "
              << a.hinweis << " summe " << s.punkte << "/" << s.platzierungen << " " << s.aufgestiegenMit << "\n";
        }
}

void zeigeKombination(Aus &o, const Veranstaltung &v)
{
    ErrechneteKombination k;
    k.standardId = 1;
    k.lateinId = 2;
    const Kombinationsergebnis e = errechneteKombination(v, k);
    o << "  kombination " << e.hindernis << " " << e.fundstelle << " " << e.mitMittelwert << "\n";
    saetze(o, "hinweis", e.hinweise);
    for (const Kombinationszeile &x : e.zeilen)
        o << "   " << x.starterId << " " << x.nummerStandard << "/" << x.nummerLatein << " " << text(x.p.platz) << " " << x.p.doppelteSumme << "\n";
    for (const KombinationOhnePlatz &x : e.ohnePlatz)
        saetze(o, std::to_string(x.starterId).c_str(), x.gruende);
}

void zeigeBeschluss(Aus &o, const Veranstaltung &v, const Turnier &t)
{
    const Beschlussangaben a = beschlussangaben(v, t);
    o << "  beschluss " << beschlussrahmen(v, t).text << " ohne " << liste(a.ohneAufstieg);
    for (const auto &[nr, ltv] : a.ltv)
        o << " " << nr << "=" << ltv;
    for (const auto &[nr, x] : a.eigenes)
        o << " " << nr << ":" << x.turnierId << x.lautGesamt << text(x.platz) << x.rahmen.erlaubt;
    o << "\n";
}

// Jack & Jill: zwei Turniere, deren Paare einander zugelost werden
void losePaare(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    for (const char *art : {"Discofox Jack & Jill Leader", "Discofox Jack & Jill Follower"}) {
        Turnier t = zufallsmeldung(z, v, static_cast<int>(v.turniere.size()) + 1);
        t.verband = "TAF";
        t.zulassung.clear();
        t.wettbewerbsart = art;
        t.turnierform.clear();
        t.startgruppe.clear();
        t.startklasse.clear();
        t.turnierart.clear();
        t.taenze = {"Discofox 1", "Discofox 2"};
        for (Meldung &m : t.meldungen)
            m.starterId += 40 * (t.id - 1);
        v.turniere.push_back(t);
    }
    const Regelwerk &rw = regelnDesTurniers(v, v.turniere.front());
    for (Turnier &t : v.turniere)
        spiele(z, t, rw);
    for (int ti = 0; ti < 2; ++ti)
        for (int ri = 0; ri < static_cast<int>(v.turniere[static_cast<std::size_t>(ti)].runden.size()); ++ri) {
            const int jeGruppe = 2 + z.bis(8);
            const std::uint64_t startwert = static_cast<std::uint64_t>(1 + z.bis(1000));
            const std::string h = losePartner(v, ti, ri, jeGruppe, startwert, "2027-03-06T10:00:00", rw);
            o << "  partner " << ti << "/" << ri << ": " << h << " " << abdruck(v) << "\n";
        }
}

void fuelleAjsRunde(Aus &o, Zufall &z)
{
    Turnier t;
    const int taenze = 1 + z.bis(4);
    for (int d = 0; d < taenze; ++d)
        t.taenze.push_back("Tanz " + std::to_string(d + 1));
    Runde r;
    r.verfahren = Wertungsverfahren::Ajs;
    r.art = z.prozent(50) ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
    r.startnummern = z.folge(2 + z.bis(10));
    r.zuQualifizieren = r.art == Rundenart::Endrunde ? 0 : 1 + z.bis(static_cast<int>(r.startnummern.size()));
    do
        r.ajs = zufallsajs(z, taenze, t.wertungsrichterIds);
    while (!ajsMitSkating(r.ajs.regeln));
    if (z.prozent(50))
        werteAjsZufaellig(z, t, r);
    std::erase_if(r.ajs.wertungen, [&z](const auto &) { return z.prozent(60); });
    if (z.prozent(20))
        setzeAjsAusgefallen(r.ajs, z.aus(t.wertungsrichterIds), true);
    if (z.prozent(20))
        r.ausfaelle.push_back({.startnummer = z.aus(r.startnummern)});
    t.runden = {r};
    const int neu = fuelleRundeZufaellig(t, 0, static_cast<unsigned>(1 + z.bis(1000)));
    o << " ajs " << r.ajs.regeln.fassung << " gefüllt " << neu << "\n";
    for (int d = 0; genaueZufallswerte && d < taenze; ++d)
        for (int id : t.wertungsrichterIds) {
            o << "  ";
            for (int nr : r.startnummern)
                for (std::size_t k = 0; k < ajsSpalten(r.ajs, d).size(); ++k)
                    o << " " << ajsWert(ajsWertung(t.runden.front().ajs, d, nr, id), static_cast<int>(k));
            o << "\n";
        }
}

void nachbereitung(Aus &o, Zufall &z)
{
    Veranstaltung v = zufallsstamm(z);
    const int art = z.bis(3); // Kombination aus Standard und Latein, Startbuch, beliebig
    v.turniere = {gesuchteMeldung(z, v, 1, art == 2 ? 0 : 120, [&](const Turnier &t) {
        const Startbuchregel *r = startbuchregel(v, t);
        return art == 0 ? t.turnierart == "Standard" && verbandDesTurniers(t) == Verband::DTV : r && mitStartbuch(*r, t);
    })};
    for (int i = 2; i <= 3; ++i) {
        Turnier t = zufallsmeldung(z, v, i);
        const Turnier &a = v.turniere.front();
        t.verband = a.verband;
        t.zulassung = a.zulassung;
        t.wettbewerbsart = a.wettbewerbsart;
        t.turnierform = a.turnierform;
        t.turnierart = art == 0 && i == 2 ? "Latein" : a.turnierart;
        t.startgruppe = a.startgruppe;
        t.startklasse = z.prozent(85) || art == 0 ? a.startklasse : eins(z, regelnDesTurniers(v, a).wettbewerbsart(a.wettbewerbsart)->startklassen);
        t.taenze = a.taenze;
        v.turniere.push_back(t);
    }
    if (art == 2 && z.prozent(50)) {
        v.turniere[0].kombination.mitTurnierIds = {2};
        v.turniere[1].kombination.mitTurnierIds = {1};
    }
    for (Turnier &t : v.turniere) {
        spiele(z, t, regelnDesTurniers(v, t));
        if (z.prozent(80)) {
            t.ablauf.ende = "2027-03-06T1" + std::to_string(t.id) + ":00:00";
            t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        }
        const Startbuchregel *r = startbuchregel(v, t);
        for (const Meldung &m : t.meldungen)
            if (r && z.prozent(60)) {
                Startbuchstand b;
                b.turnierart = t.wettbewerbsart;
                b.startgruppe = t.startgruppe;
                b.startklasse = z.prozent(80) ? t.startklasse : eins(z, r->klassenfolge);
                b.punkte = z.bis(1000) - 1;
                b.platzierungen = z.bis(8) - 1;
                trageStartbuchEin(*findeStarter(v, m.starterId), b);
            }
    }
    for (Turnier &t : v.turniere) {
        const Regelwerk &rw = regelnDesTurniers(v, t);
        o << " " << rw.verband << " " << t.wettbewerbsart << "/" << t.turnierform << "/" << t.startgruppe << "/" << t.startklasse << "/" << t.turnierart << "\n";
        for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
            o << "  zwischenstand " << ri << "\n";
            zeige(o, zwischenergebnis(t, ri, rw));
            std::vector<std::string> wahl;
            for (const std::string &tanz : effektiveTaenze(t, t.runden[static_cast<std::size_t>(ri)]))
                if (z.prozent(40))
                    wahl.push_back(tanz);
            if (z.prozent(5))
                wahl.push_back("Polka");
            Turnier u = t;
            if (z.prozent(50))
                u.runden[static_cast<std::size_t>(ri)].ajs.wertungen.clear();
            std::string fehler;
            const bool ok = setzeSolotaenze(u, ri, wahl, rw, &fehler);
            const Runde &r = u.runden[static_cast<std::size_t>(ri)];
            o << "  solo " << ok << fehler << " " << liste(r.solotaenze) << "/" << liste(r.taenze) << "/" << r.auslosung.gruppen.size() << "/";
            for (const AjsTanzart a : r.ajs.tanzarten)
                o << static_cast<int>(a);
            o << "\n";
        }
        zeigeBeschluss(o, v, t);
    }
    zeigeKombination(o, v);
    zeigeStartbuch(o, v);
    for (int id = 1; id <= 12; ++id)
        o << "  wr " << id << " " << wertungsrichterEntfernenGesperrt(v, id) << "\n";
    for (int i = 0; i < 2; ++i) {
        const Wertungsrichter alt = z.aus(v.wertungsrichter);
        Wertungsrichter neu = alt;
        if (z.prozent(40))
            neu.kennung = z.prozent(80) ? "ZZ" : "";
        if (z.prozent(40))
            neu.name = z.prozent(80) ? "Andere Person" : "";
        if (z.prozent(40))
            neu.verein = zufallsverein(z);
        vermerkeWertungsrichterangaben(v, alt, neu, "2027-03-06T15:00:00");
    }
    o << "  nach Angaben " << abdruck(v) << "\n";
    for (Starter &s : v.starter)
        s.gesperrt = z.prozent(12);
    for (int i = 0; i < 2; ++i) {
        for (Turnier &t : v.turniere) {
            if (i == 0 && !t.runden.empty() && z.prozent(60)) { // letzte Runde noch unberührt
                Runde &r = t.runden.back();
                r.wertungen.clear();
                r.ajs.wertungen.clear();
                r.erfassteZettel.clear();
                r.kreuzsummen.clear();
                t.ablauf.zustand = Ablaufzustand::Laeuft;
            }
            const Sperrabgleich a = gleicheSperrenAb(v, t, "2027-03-06T15:30:00");
            o << "  sperren " << liste(a.herausgenommen) << " | " << liste(a.wiederDabei) << "\n";
        }
        o << "  nach Sperren " << abdruck(v) << "\n";
        for (Starter &s : v.starter)
            s.gesperrt = s.gesperrt && z.prozent(50);
    }
    losePaare(o, z);
    fuelleAjsRunde(o, z);
}

// --- Referenz ----------------------------------------------------------------------

struct Bereich {
    const char *name;
    void (*zeige)(Aus &, Zufall &);
    int anzahl; // Fälle in der Referenz
};

const Bereich kBereiche[] = {
    {"gesamtergebnis", gesamtergebnis, 250}, {"skating", skating, 200},         {"endrundenausfaelle", endrundenausfaelle, 250},
    {"schnitte", schnitte, 250},             {"absolute-wertung", absoluteWertung, 120}, {"turniere", turniere, 90},
    {"stichrunden", stichrunden, 200}, {"kombination", kombination, 120},       {"zeitplan", zeitplan, 50},
    {"abschluss", abschluss, 80},            {"veranstaltung", veranstaltung, 8},        {"startnummern", startnummern, 80},
    {"liga", liga, 80},                  {"digi", digi, 40},                          {"ablaeufe", ablaeufe, 6},
    {"testmodus", testmodus, 60},        {"meldung", meldung, 40},                    {"aufstellung", aufstellung, 25},
    {"nachbereitung", nachbereitung, 25},
};

std::string fall(const Bereich &b, int nr)
{
    Zufall z(static_cast<std::uint64_t>(nr) * 1000003u + 17u);
    Aus o;
    o << "== " << b.name << " " << nr << "\n";
    b.zeige(o, z);
    return o.str();
}

} // namespace

class TstKernabdruck : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    void bereich_data()
    {
        QTest::addColumn<int>("nr");
        for (int i = 0; i < static_cast<int>(std::size(kBereiche)); ++i)
            QTest::newRow(kBereiche[i].name) << i;
    }

    void bereich()
    {
        QFETCH(int, nr);
        const Bereich &b = kBereiche[nr];
        QByteArray ist;
        for (int i = 0; i < b.anzahl; ++i)
            ist += QByteArray::fromStdString(fall(b, i));
        const QString name = QLatin1String(b.name) + QStringLiteral(".txt");
        QFile f(QStringLiteral(TZ_TESTDATEN "/kernabdruck/") + name);
        if (qEnvironmentVariableIsSet("TANZTURNIER_KERNABDRUCK_NEU")) {
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(ist);
            return;
        }
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(f.fileName()));
        const QByteArray soll = f.readAll().replace("\r", ""); // Checkout mit CRLF
        if (soll == ist)
            return;
        QDir().mkpath(QStringLiteral("kernabdruck-ist"));
        QFile aus(QStringLiteral("kernabdruck-ist/") + name);
        if (aus.open(QIODevice::WriteOnly))
            aus.write(ist);
        const QList<QByteArray> a = soll.split('\n'), c = ist.split('\n');
        qsizetype i = 0;
        while (i < a.size() && i < c.size() && a[i] == c[i])
            ++i;
        QFAIL(qPrintable(QStringLiteral("%1 weicht ab Zeile %2 ab:\n  soll: %3\n  ist:  %4\n(ganze Ausgabe: %5)")
                             .arg(name)
                             .arg(i + 1)
                             .arg(QString::fromUtf8(a.value(i)), QString::fromUtf8(c.value(i)), QFileInfo(aus).absoluteFilePath())));
    }
};

QTEST_GUILESS_MAIN(TstKernabdruck)
#include "tst_kernabdruck.moc"
