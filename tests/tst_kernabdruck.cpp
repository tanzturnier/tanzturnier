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
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/kombiniert.h"
#include "kern/planregeln.h"
#include "kern/rundenablauf.h"
#include "kern/skating.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QtTest>

#include <cstdint>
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
        r.kreuze.push_back(z.bis(12) - (z.prozent(4) ? 12 : 0));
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
        a.starter = z.bis(paare + 1) - (z.prozent(3) ? 1 : 0);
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
    const AjsAuswahl a = ajsWeiterkommende(e, 1 + z.bis(6), z.prozent(50));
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
