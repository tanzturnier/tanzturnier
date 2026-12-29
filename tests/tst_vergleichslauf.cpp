// Vergleichslauf (Regel-Engine-Entwurf 5.2, Schritt 0): kanonische Textausgabe
// des heutigen Rechenstands, gegen die jeder spätere Umbauschritt prüft.
//
// Je mitgelieferter Fassung eine Referenzdatei unter
// tests/daten/vergleichslauf/<regeldatei>.txt mit
//  - Rundenfolge 1–200 Paare (mit/ohne General Look), Kreuzvorgabe erste Runde,
//    WDSF-Open-Rundenfolge (falls die Fassung sie hat),
//  - Schnitt nach der ersten Runde für 7–200 Paare (Zufallskreuze, fester Startwert),
//  - Zufallsturniere (geführter Ablauf über den Kern; WDSF als „WDSF Open“
//    mit Freilosen und AJS-Runden): Kreuz- und Platzmatrizen, 3–11 WR,
//    2–48 Paare, Ausfälle, Lifts, DQ, Sternchen; Kreuzauswertung, Endrundenauswertung, Gesamtergebnis feldweise
//    und Rundreise Speichern → Laden ohne Ergebnisänderung,
//  - AJS-Zufallsrunden (Fassungen mit regeln.ajs): werteAjs feldweise.
// Dazu bestand.txt: alle Veranstaltungsdateien (*.json mit "format"/"turniere")
// unter tests/daten nachgerechnet (Gesamtergebnis je Turnier).
//
// Eigener Zufallsgenerator (splitmix64), damit die Ausgabe auf allen
// Plattformen gleich ist; Kommazahlen mit fester Stellenzahl; keine Pfade,
// keine Daten aus der Uhr.
//
// Dazu ausgaben/<datei>.txt (Schritt 2, 2026-12-21): Ausgaben bytegleich für
// die Bestandsdateien unter vergleichslauf/veranstaltungen und einige
// WDSF-Zufallsturniere (Open mit Kreuzrunden, Grand Slam mit AJS) – Druck als
// Dokumentinhalt (alle Listen des Katalogs, Turnierlisten auch englisch),
// HTML- und Textexport (fester Zeitstempel), ESV-Ergebnis 1.6.2 und 2.0.0,
// Saalmonitor und Tablet der Turnierleitung (JSON), öffentliches Ergebnis des
// Webservers; die zustandsabhängigen Teile ein zweites Mal mit allen Turnieren
// abgeschlossen und ESV mit Endergebnis. Nicht enthalten: Druckzeit,
// Bilddaten, Koordinaten frei gesetzter Felder, CSS.
//
// Referenz neu schreiben (nur bewusst, z. B. nach einer neuen Revision einer
// Regeldatei): TANZTURNIER_VERGLEICHSLAUF_NEU=1. Bei Abweichung liegt die
// aktuelle Ausgabe im Arbeitsordner des Tests (vergleichslauf-ist/).

#include "testregelwerk.h"

#include "daten/speicher.h"
#include "druck/druck.h"
#include "esv/esv.h"
#include "html/htmlexport.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/phasenstand.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "server/leitungsdaten.h"
#include "server/monitorfolge.h"
#include "server/webserver.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

using namespace tz;

namespace {

// splitmix64: plattformunabhängig, keine std::*_distribution.
struct Zufall {
    std::uint64_t s;
    explicit Zufall(std::uint64_t startwert) : s(startwert) {}
    std::uint64_t naechste()
    {
        std::uint64_t z = (s += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    int bis(int n) { return n <= 0 ? 0 : static_cast<int>(naechste() % static_cast<std::uint64_t>(n)); } // 0..n-1
    int zwischen(int a, int b) { return a + bis(b - a + 1); }
    bool prozent(int p) { return bis(100) < p; }
    template <class T> void mische(std::vector<T> &v)
    {
        for (std::size_t i = v.size(); i > 1; --i)
            std::swap(v[i - 1], v[static_cast<std::size_t>(bis(static_cast<int>(i)))]);
    }
};

QString zahl(double d) { return QString::number(d, 'f', 2); }

template<class T> QString liste(const std::vector<T> &v)
{
    QStringList l;
    for (T x : v)
        l << QString::number(x);
    return l.join(u',');
}

QString kurz(const std::vector<GeplanteRunde> &folge)
{
    QStringList l;
    for (const auto &r : folge) {
        const QChar a = r.generalLook ? u'G' : r.art == Rundenart::Vorrunde ? u'V' : r.art == Rundenart::Zwischenrunde ? u'Z' : u'E';
        l << (r.kreuze > 0 ? QStringLiteral("%1%2/%3").arg(a).arg(r.paare).arg(r.kreuze) : QStringLiteral("%1%2").arg(a).arg(r.paare));
    }
    return l.isEmpty() ? QStringLiteral("-") : l.join(u' ');
}

QString entscheidung(Entscheidung e)
{
    switch (e) {
    case Entscheidung::Zwischenrunde: return QStringLiteral("Z");
    case Entscheidung::Endrunde: return QStringLiteral("E");
    case Entscheidung::Turnierleitung: return QStringLiteral("TL");
    }
    return QStringLiteral("?");
}

QString artText(Rundenart a)
{
    return a == Rundenart::Vorrunde ? QStringLiteral("V") : a == Rundenart::Zwischenrunde ? QStringLiteral("Z") : QStringLiteral("E");
}

void naechsteRunde(QStringList &o, const NaechsteRunde &n)
{
    o << QStringLiteral("    naechste %1 starter=%2 gleichAmTeiler=%3 schnitte=%4 stichPflicht=%5 stich=%6")
             .arg(entscheidung(n.entscheidung))
             .arg(liste(n.starter))
             .arg(n.platzgleichheitAmTeiler)
             .arg(liste(n.moeglicheSchnitte))
             .arg(n.stichrundePflicht)
             .arg(liste(n.stichrundeStarter));
}

void gesamt(QStringList &o, const Gesamtergebnis &g)
{
    for (const auto &z : g.zeilen)
        o << QStringLiteral("    platz %1 nr=%2 %3-%4 runde=%5 kreuze=%6 end=%7 status=%8 geschlagen=%9 stich=%10")
                 .arg(QString::fromStdString(platzText(z.platz)))
                 .arg(z.startnummer)
                 .arg(z.platz.von)
                 .arg(z.platz.bis)
                 .arg(z.letzteRunde)
                 .arg(z.kreuze)
                 .arg(zahl(z.endplatz))
                 .arg(z.status == Ergebnisstatus::Disqualifiziert ? QStringLiteral("D") : QStringLiteral("P"))
                 .arg(z.geschlagen)
                 .arg(z.nachStichrunde);
    for (const auto &h : g.hinweise)
        o << QStringLiteral("    hinweis %1").arg(QString::fromStdString(h));
}

void endrunde(QStringList &o, const Endrundenauswertung &e)
{
    o << QStringLiteral("    endrunde vollstaendig=%1 auswertbar=%2").arg(e.vollstaendig).arg(e.auswertbar);
    for (const auto &f : e.fehler)
        o << QStringLiteral("    fehler %1").arg(QString::fromStdString(f));
    for (const auto &h : e.hinweise)
        o << QStringLiteral("    hinweis %1").arg(QString::fromStdString(h));
    if (!e.auswertbar)
        return;
    for (std::size_t tz = 0; tz < e.ergebnis.tanzplaetze.size(); ++tz) {
        QStringList l;
        for (double p : e.ergebnis.tanzplaetze[tz])
            l << zahl(p);
        o << QStringLiteral("    tanz %1: %2").arg(tz).arg(l.join(u' '));
    }
    for (std::size_t s = 0; s < e.ergebnis.plaetze.size(); ++s) {
        const Endplatz &p = e.ergebnis.plaetze[s];
        o << QStringLiteral("    end %1 summe=%2 platz=%3 regel=%4 geteilt=%5").arg(s).arg(zahl(p.summe)).arg(zahl(p.platz)).arg(p.regel).arg(p.geteilt);
    }
}

void ajs(QStringList &o, const AjsAuswertung &a)
{
    o << QStringLiteral("    ajs vollstaendig=%1 auswertbar=%2 rang=%3")
             .arg(a.vollstaendig)
             .arg(a.auswertbar)
             .arg(liste(a.rangfolge));
    for (const auto &f : a.fehler)
        o << QStringLiteral("    fehler %1").arg(QString::fromStdString(f));
    for (const auto &h : a.hinweise)
        o << QStringLiteral("    hinweis %1").arg(QString::fromStdString(h));
    for (const auto &p : a.paare) {
        QStringList t;
        for (const auto &x : p.taenze) {
            QStringList k;
            for (const auto &c : x.komponenten)
                k << QStringLiteral("%1=%2%3").arg(QString::fromStdString(c.kuerzel)).arg(c.ergebnis).arg(c.rueckfall ? QStringLiteral("r") : QString());
            t << QStringLiteral("[%1 summe=%2]").arg(k.join(u' ')).arg(x.summe);
        }
        o << QStringLiteral("    paar %1 gesamt=%2 platz=%3-%4 %5").arg(p.startnummer).arg(p.gesamt).arg(p.platz.von).arg(p.platz.bis).arg(t.join(u' '));
    }
}

// --- Abschnitte je Fassung ------------------------------------------------

void rundenfolge(QStringList &o, const Regelwerk &r)
{
    o << QStringLiteral("## Rundenfolge (Paare: mit General Look | ohne | Kreuzvorgabe erste Runde)");
    for (int p = 1; p <= 200; ++p)
        o << QStringLiteral("%1: %2 | %3 | %4")
                 .arg(p)
                 .arg(kurz(schlageRundenfolgeVor(p, true, r)))
                 .arg(kurz(schlageRundenfolgeVor(p, false, r)))
                 .arg(kreuzvorgabeErsteRunde(p, r));
    if (!r.regeln.runden.wdsfOpen.empty()) {
        o << QStringLiteral("## WDSF-Open-Rundenfolge (Paare: ohne Freilose | 2 Freilose)");
        for (int p = 1; p <= 200; ++p)
            o << QStringLiteral("%1: %2 | %3").arg(p).arg(kurz(wdsfOpenRundenfolge(p, 0, r))).arg(kurz(wdsfOpenRundenfolge(p, 2, r)));
    }
    if (!r.regeln.runden.wdsfTabelle.empty()) {
        Turnier t;
        t.turnierform = "WDSF WM";
        t.turnierart = "Standard";
        t.startgruppe = "Adult";
        Turnier zehn = t, jugend = t;
        zehn.turnierart = jugend.turnierart = "Kombination";
        jugend.startgruppe = "Youth";
        o << QStringLiteral("## WDSF-Rundenfolge allgemein (Paare: Standard/Latein | Ten Dance mit AJS | Ten Dance ohne AJS)");
        for (int p = 1; p <= 281; ++p)
            o << QStringLiteral("%1: %2 | %3 | %4").arg(p).arg(kurz(wdsfRundenfolge(t, p, 0, r)))
                     .arg(kurz(wdsfRundenfolge(zehn, p, 0, r))).arg(kurz(wdsfRundenfolge(jugend, p, 0, r)));
    }
}

// Kreuze: jeder WR kreuzt je Tanz genau `k` Starter, gewichtet nach Stärke
// (sonst entstehen fast nur Gleichstände).
std::vector<std::vector<std::vector<int>>> zufallsKreuze(Zufall &z, int starter, int wr, int taenze, int k)
{
    std::vector<int> staerke(static_cast<std::size_t>(starter));
    for (auto &s : staerke)
        s = z.bis(1000);
    std::vector<std::vector<std::vector<int>>> m(static_cast<std::size_t>(taenze),
                                                 std::vector<std::vector<int>>(static_cast<std::size_t>(starter),
                                                                               std::vector<int>(static_cast<std::size_t>(wr), 0)));
    for (int t = 0; t < taenze; ++t)
        for (int w = 0; w < wr; ++w) {
            std::vector<std::pair<int, int>> wert;
            for (int s = 0; s < starter; ++s)
                wert.push_back({staerke[static_cast<std::size_t>(s)] + z.bis(400), s});
            std::sort(wert.begin(), wert.end(), [](auto a, auto b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
            for (int i = 0; i < std::min(k, starter); ++i)
                m[static_cast<std::size_t>(t)][static_cast<std::size_t>(wert[static_cast<std::size_t>(i)].second)][static_cast<std::size_t>(w)] = 1;
        }
    return m;
}

void schnitt(QStringList &o, const Regelwerk &r)
{
    o << QStringLiteral("## Schnitt nach der ersten Runde (Zufallskreuze, Startwert = Paarzahl)");
    for (int p = 7; p <= 200; ++p) {
        const auto plan = schlageRundenfolgeVor(p, false, r);
        if (plan.size() < 2 || plan[0].kreuze <= 0)
            continue;
        for (int zr = 0; zr <= 1; ++zr) {
            Zufall z(static_cast<std::uint64_t>(p) * 31u + static_cast<std::uint64_t>(zr));
            const auto k = zufallsKreuze(z, p, 5, 3, plan[0].kreuze);
            const Vorrundenergebnis e = werteVorrunde(k, plan[0].kreuze);
            Rundenlage lage;
            lage.paareDerVorrunde = p;
            lage.getanzteZwischenrunden = zr;
            o << QStringLiteral("%1 zr=%2 teiler=%3 kreuze=%4").arg(p).arg(zr).arg(plan[0].kreuze).arg(liste(e.kreuze));
            naechsteRunde(o, bestimmeNaechsteRunde(e, plan[0].kreuze, lage, r));
        }
    }
}

// Endrunde: jeder WR vergibt je Tanz eine Permutation nach verrauschter Stärke.
// Felder mit Lift des WR oder Disqualifikation bleiben 0 (nicht eingegeben);
// die übrigen Paare bekommen die Plätze 1..m.
void zufallsPlaetze(Zufall &z, const Turnier &t, Runde &r)
{
    const int n = static_cast<int>(r.startnummern.size());
    const auto &taenze = effektiveTaenze(t, r);
    const auto &ids = effektiveWertungsrichter(t, r);
    std::vector<int> staerke(static_cast<std::size_t>(n));
    for (auto &s : staerke)
        s = z.bis(1000);
    auto ausgenommen = [&](int tanz, int s, int w) {
        const int nr = r.startnummern[static_cast<std::size_t>(s)];
        for (const auto &a : r.ausfaelle)
            if (a.startnummer == nr && a.art == Ausfallart::Disqualifikation)
                return true;
        for (const auto &l : r.lifts)
            if (l.startnummer == nr && tanz < static_cast<int>(taenze.size()) && l.tanz == taenze[static_cast<std::size_t>(tanz)]
                && w < static_cast<int>(ids.size()) && l.wertungsrichterId == ids[static_cast<std::size_t>(w)])
                return true;
        return false;
    };
    for (std::size_t tanz = 0; tanz < r.wertungen.size(); ++tanz) {
        auto &m = r.wertungen[tanz];
        const int wr = m.empty() ? 0 : static_cast<int>(m[0].size());
        for (int w = 0; w < wr; ++w) {
            std::vector<std::pair<int, int>> wert;
            for (int s = 0; s < n; ++s) {
                m[static_cast<std::size_t>(s)][static_cast<std::size_t>(w)] = 0;
                if (!ausgenommen(static_cast<int>(tanz), s, w))
                    wert.push_back({staerke[static_cast<std::size_t>(s)] + z.bis(500), s});
            }
            std::sort(wert.begin(), wert.end(), [](auto a, auto b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
            for (std::size_t i = 0; i < wert.size(); ++i)
                m[static_cast<std::size_t>(wert[i].second)][static_cast<std::size_t>(w)] = static_cast<int>(i) + 1;
        }
    }
}

bool ajsRundeSpielen(QStringList &o, Zufall &z, Turnier &t, int ri, const Regelwerk &r);

Veranstaltung zufallsVeranstaltung(Zufall &z, const Regelwerk &r, int paare)
{
    Veranstaltung v;
    v.titel = "Vergleichslauf";
    v.regelwerk.tso = r.fassung;
    const bool wdsf = r.verband == "WDSF";
    const auto &ajsWr = r.regeln.ajs.wertungsrichter;
    // DTV: 3, 5, 7, 9, 11; WDSF mit AJS: eine der zulässigen Zahlen (gleich große Gruppen).
    const int wrZahl = wdsf && r.regeln.ajs.vorhanden && !ajsWr.empty()
                           ? ajsWr[static_cast<std::size_t>(z.bis(static_cast<int>(ajsWr.size())))]
                           : 3 + 2 * z.bis(5);
    for (int i = 0; i < wrZahl; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = std::string(1, static_cast<char>('A' + i));
        w.name = "WR " + w.kennung;
        v.wertungsrichter.push_back(w);
    }
    Turnier t;
    t.id = 1;
    t.titel = "Zufall";
    static const char *alleTaenze[] = {"LW", "TG", "WW", "SF", "QS"};
    const int taenze = z.zwischen(1, 5);
    for (int i = 0; i < taenze; ++i)
        t.taenze.push_back(alleTaenze[i]);
    t.turnierart = "Standard";
    t.turnierform = "OT";
    bool freilose = false;
    if (wdsf) {
        // Hälfte „WDSF Open“ (Rundentabelle wdsfOpen, Freilose = gesetztFuerRunde 2),
        // Hälfte „WDSF Grand Slam“ Adult (AJS ab Viertelfinale laut regeln.ajs.geltung).
        if (z.prozent(50)) {
            t.turnierform = "WDSF Open";
            freilose = paare >= 13 && z.prozent(50);
        } else {
            t.turnierform = "WDSF Grand Slam";
            t.startgruppe = "Adult";
        }
    }
    // Sternchen nur, wo die Fassung sie kennt (Turnierform aus regeln.sternchen.formen).
    const auto &st = r.regeln.sternchen;
    const bool sterne = !wdsf && st.vorhanden && !st.formen.empty() && paare >= st.mindestpaare && z.prozent(25);
    if (sterne)
        t.turnierform = st.formen.front();
    for (int i = 0; i < wrZahl; ++i)
        t.wertungsrichterIds.push_back(i + 1);
    for (int i = 0; i < paare; ++i) {
        Starter s;
        s.id = i + 1;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 100 + i;
        if ((sterne || freilose) && i < 2)
            m.gesetztFuerRunde = 2;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    return v;
}

Veranstaltung zufallsturnier(QStringList &o, const Regelwerk &r, std::uint64_t startwert)
{
    Zufall z(startwert);
    const int paare = z.zwischen(2, 48);
    Veranstaltung v = zufallsVeranstaltung(z, r, paare);
    Turnier &t = v.turniere[0];
    o << QStringLiteral("# Zufallsturnier %1: paare=%2 wr=%3 taenze=%4 form=%5")
             .arg(startwert)
             .arg(paare)
             .arg(t.wertungsrichterIds.size())
             .arg(t.taenze.size())
             .arg(QString::fromStdString(t.turnierform));
    std::string fehler;
    if (!legeErsteRundeAn(t, false, r, &fehler)) {
        o << QStringLiteral("    erste Runde abgelehnt: %1").arg(QString::fromStdString(fehler));
        return v;
    }
    for (int ri = 0; ri < 12 && ri < static_cast<int>(t.runden.size()); ++ri) {
        Runde &rd = t.runden[static_cast<std::size_t>(ri)];
        o << QStringLiteral("  runde %1 art=%2 gl=%3 ajs=%4 nr=%5 ziel=%6")
                 .arg(ri)
                 .arg(artText(rd.art))
                 .arg(istGeneralLook(rd))
                 .arg(istAjsRunde(rd))
                 .arg(liste(rd.startnummern))
                 .arg(rd.zuQualifizieren);
        if (istAjsRunde(rd)) {
            if (!ajsRundeSpielen(o, z, t, ri, r))
                break;
            continue;
        }
        if (istGeneralLook(rd)) {
            const int n = static_cast<int>(rd.startnummern.size());
            if (!legeNaechsteRundeAn(t, ri, n, Rundenart::Endrunde, r, &fehler)) {
                o << QStringLiteral("    folgerunde abgelehnt: %1").arg(QString::fromStdString(fehler));
                break;
            }
            continue;
        }
        if (rd.art == Rundenart::Endrunde) {
            const auto &taenze = effektiveTaenze(t, rd);
            if (z.prozent(20) && !rd.startnummern.empty() && !taenze.empty())
                rd.lifts.push_back({rd.startnummern[static_cast<std::size_t>(z.bis(static_cast<int>(rd.startnummern.size())))],
                                    taenze[static_cast<std::size_t>(z.bis(static_cast<int>(taenze.size())))], t.wertungsrichterIds.front()});
            if (z.prozent(15) && rd.startnummern.size() > 2)
                rd.ausfaelle.push_back({rd.startnummern.back(), 0, Ausfallart::Disqualifikation, false, "erfunden"});
            zufallsPlaetze(z, t, rd);
            endrunde(o, werteEndrundeImTurnier(t, rd));
            break;
        }
        // Kreuzrunde
        const int n = static_cast<int>(rd.startnummern.size());
        const int wr = static_cast<int>(t.wertungsrichterIds.size());
        const int k = std::max(1, std::min(rd.zuQualifizieren, n));
        rd.wertungen = zufallsKreuze(z, n, wr, static_cast<int>(effektiveTaenze(t, rd).size()), k);
        if (z.prozent(20) && n > 3)
            rd.ausfaelle.push_back({rd.startnummern[static_cast<std::size_t>(z.bis(n))], 0, Ausfallart::NichtAngetreten, false, ""});
        const Kreuzauswertung a = werteKreuzrunde(t, ri, r);
        o << QStringLiteral("    kreuze=%1 reihenfolge=%2 teiler=%3 lage=%4/%5")
                 .arg(liste(a.ergebnis.kreuze))
                 .arg(liste(a.ergebnis.reihenfolge))
                 .arg(a.teiler)
                 .arg(a.lage.paareDerVorrunde)
                 .arg(a.lage.getanzteZwischenrunden);
        naechsteRunde(o, a.naechste);
        int anzahl = static_cast<int>(a.naechste.starter.size());
        if (a.naechste.entscheidung == Entscheidung::Turnierleitung || anzahl == 0) {
            // Entscheidung der Turnierleitung nachgestellt: möglicher Schnitt am nächsten zum Teiler.
            int best = 0;
            for (int s : a.naechste.moeglicheSchnitte.empty() ? a.ergebnis.moeglicheSchnitte : a.naechste.moeglicheSchnitte)
                if (best == 0 || std::abs(s - a.teiler) < std::abs(best - a.teiler))
                    best = s;
            anzahl = best;
            rd.schnittBegruendung = "Vergleichslauf";
        }
        if (anzahl <= 0) {
            o << QStringLiteral("    kein Schnitt möglich (Ende)");
            break;
        }
        const Rundenart art = zielFuerSchnitt(t, ri, anzahl, r);
        o << QStringLiteral("    schnitt %1 -> %2").arg(anzahl).arg(artText(art));
        if (!legeNaechsteRundeAn(t, ri, anzahl, art, r, &fehler)) {
            o << QStringLiteral("    folgerunde abgelehnt: %1").arg(QString::fromStdString(fehler));
            break;
        }
    }
    const Gesamtergebnis g = gesamtergebnisImTurnier(t, r);
    o << QStringLiteral("  gesamt");
    gesamt(o, g);
    // Rundreise: Speichern → Laden ändert nichts am Ergebnis.
    Veranstaltung w;
    QString f;
    const bool geladen = ausJson(nachJson(v), w, &f);
    QStringList vorher, nachher;
    gesamt(vorher, g);
    if (geladen)
        gesamt(nachher, gesamtergebnisImTurnier(w.turniere.at(0), r));
    o << QStringLiteral("  rundreise %1").arg(geladen && vorher == nachher ? QStringLiteral("gleich") : QStringLiteral("ABWEICHUNG ") + f);
    return v;
}

// AJS-Runde im geführten Ablauf belegen, werten und die Folgerunde anlegen.
// false = Ende (Finale gewertet oder Folgerunde abgelehnt).
bool ajsRundeSpielen(QStringList &o, Zufall &z, Turnier &t, int ri, const Regelwerk &r)
{
    Runde &rd = t.runden[static_cast<std::size_t>(ri)];
    const AjsRegeln &g = rd.ajs.regeln;
    if (rd.ajs.toleranz == 0 && !g.toleranzen.empty())
        rd.ajs.toleranz = g.toleranzen.front();
    const auto &ids = effektiveWertungsrichter(t, rd);
    if (rd.ajs.gruppen.empty())
        rd.ajs.gruppen = schlageAjsGruppenVor(ids, std::max<int>(1, static_cast<int>(g.gruppen.size())));
    const int stufen = std::max(1, (g.wertMax - g.wertMin) / std::max(1, g.schritt));
    const int taenze = static_cast<int>(effektiveTaenze(t, rd).size());
    for (int tanz = 0; tanz < taenze; ++tanz)
        for (int nr : rd.startnummern)
            for (int w : ids) {
                const int w1 = g.wertMin + g.schritt * z.zwischen(stufen / 2, stufen);
                const int w2 = g.wertMin + g.schritt * z.zwischen(stufen / 2, stufen);
                setzeAjsWertung(rd.ajs, tanz, nr, w, w1, ajsTanzart(rd, tanz) == AjsTanzart::Solo ? w2 : -1);
            }
    const AjsAuswertung e = werteAjsRunde(t, rd);
    o << QStringLiteral("    toleranz=%1 gruppen=%2").arg(rd.ajs.toleranz).arg(rd.ajs.gruppen.size());
    ajs(o, e);
    if (rd.art == Rundenart::Endrunde)
        return false;
    const auto plan = rundenplanDesTurniers(t, false, r);
    int ziel = rd.zuQualifizieren;
    if (ziel <= 0 && ri + 1 < static_cast<int>(plan.size()))
        ziel = plan[static_cast<std::size_t>(ri + 1)].paare;
    if (ziel <= 0)
        ziel = r.regeln.runden.endrundePaare;
    const bool zumFinale = ziel <= r.regeln.runden.endrundePaare;
    const AjsAuswahl aw = ajsWeiterkommende(e, ziel, zumFinale);
    o << QStringLiteral("    auswahl ziel=%1 sicher=%2 grenze=%3 mitAllen=%4 ohne=%5 vorschlag=%6 wahl=%7")
             .arg(ziel)
             .arg(liste(aw.sicher))
             .arg(liste(aw.grenzGleich))
             .arg(aw.mitAllen)
             .arg(aw.ohne)
             .arg(aw.vorschlag)
             .arg(aw.wahl);
    std::string fehler;
    if (aw.vorschlag <= 0
        || !legeFolgerundeNachAjsAn(t, ri, aw.vorschlag, zumFinale ? Rundenart::Endrunde : Rundenart::Zwischenrunde, r, &fehler)) {
        o << QStringLiteral("    folgerunde abgelehnt: %1").arg(QString::fromStdString(fehler));
        return false;
    }
    return true;
}

void ajsRunden(QStringList &o, const Regelwerk &r)
{
    const AjsRegeln &g = r.regeln.ajs;
    if (!g.vorhanden)
        return;
    o << QStringLiteral("## AJS-Zufallsrunden (Verfahren %1, Fassung %2)").arg(QString::fromStdString(g.verfahren), QString::fromStdString(g.fassung));
    for (std::uint64_t sw = 1; sw <= 40; ++sw) {
        Zufall z(sw * 7919u);
        AjsRunde a;
        a.regeln = g;
        a.toleranz = g.toleranzen.empty() ? 100 : g.toleranzen[static_cast<std::size_t>(z.bis(static_cast<int>(g.toleranzen.size())))];
        const int wr = g.wertungsrichter.empty() ? 8 : g.wertungsrichter[static_cast<std::size_t>(z.bis(static_cast<int>(g.wertungsrichter.size())))];
        std::vector<int> ids(static_cast<std::size_t>(wr));
        std::iota(ids.begin(), ids.end(), 1);
        a.gruppen = schlageAjsGruppenVor(ids, std::max<int>(1, static_cast<int>(g.gruppen.size())));
        const int paare = z.zwischen(2, 24), taenze = z.zwischen(1, 5);
        std::vector<int> nr;
        for (int i = 0; i < paare; ++i)
            nr.push_back(200 + i);
        const int stufen = std::max(1, (g.wertMax - g.wertMin) / std::max(1, g.schritt));
        for (int t = 0; t < taenze; ++t)
            for (int s : nr)
                for (int w : ids) {
                    const int w1 = g.wertMin + g.schritt * z.zwischen(stufen / 2, stufen);
                    setzeAjsWertung(a, t, s, w, w1);
                }
        if (z.prozent(20))
            setzeAjsAusgefallen(a, ids.back(), true);
        std::vector<Rundenausfall> ausfaelle;
        if (z.prozent(20) && paare > 2)
            ausfaelle.push_back({nr.back(), z.bis(taenze), Ausfallart::Aufgabe, false, ""});
        o << QStringLiteral("# AJS %1: paare=%2 wr=%3 taenze=%4 toleranz=%5").arg(sw).arg(paare).arg(wr).arg(taenze).arg(a.toleranz);
        ajs(o, werteAjs(a, nr, taenze, ausfaelle));
    }
}

QString ausgabeFassung(const Regelwerk &r)
{
    QStringList o;
    o << QStringLiteral("# Vergleichslauf %1 %2 (Revision %3)").arg(QString::fromStdString(r.verband), QString::fromStdString(r.fassung)).arg(r.revision);
    rundenfolge(o, r);
    schnitt(o, r);
    o << QStringLiteral("## Zufallsturniere (Startwert 1–60)");
    for (std::uint64_t sw = 1; sw <= 60; ++sw)
        zufallsturnier(o, r, sw);
    ajsRunden(o, r);
    return o.join(u'\n') + u'\n';
}

QString ausgabeBestand(const QString &wurzel)
{
    QStringList o;
    o << QStringLiteral("# Bestandsdateien unter tests/daten (Veranstaltungen)");
    QStringList dateien;
    QDirIterator it(wurzel, {QStringLiteral("*.json")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
        dateien << QDir(wurzel).relativeFilePath(it.next());
    dateien.sort();
    int n = 0;
    for (const QString &rel : dateien) {
        const QString pfad = QDir(wurzel).filePath(rel);
        Veranstaltung v;
        QString f;
        QFile d(pfad);
        if (!d.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject j = QJsonDocument::fromJson(d.readAll()).object();
        if (!j.contains(QLatin1String("format")) || !j.contains(QLatin1String("turniere")))
            continue; // keine Veranstaltungsdatei (ESV-Beispiele, AJS-Testvektoren …)
        if (!ausJson(j, v, &f)) {
            o << QStringLiteral("%1: abgelehnt: %2").arg(rel, f);
            continue;
        }
        ++n;
        o << QStringLiteral("## %1 (%2 Turniere)").arg(rel).arg(v.turniere.size());
        for (const Turnier &t : v.turniere) {
            o << QStringLiteral("  turnier %1 runden=%2").arg(t.id).arg(t.runden.size());
            gesamt(o, gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)));
        }
    }
    o << QStringLiteral("Dateien: %1").arg(n);
    return o.join(u'\n') + u'\n';
}

// --- Ausgaben (Schritt 2): Druck, HTML, ESV, Monitor, Tablet --------------------

void dokument(QStringList &o, const QString &was, const Dokument &d)
{
    o << QStringLiteral("=== %1 %2").arg(was, d.kennung);
    if (!d.fehler.isEmpty()) {
        o << QStringLiteral("  fehler %1").arg(d.fehler);
        return;
    }
    o << QStringLiteral("  kopf %1 | %2 | %3 | %4 | %5 | %6 | %7 | %8 | %9")
             .arg(d.liste, d.veranstaltung, d.datum, d.ort, d.turnier, d.runde, d.regelwerk, d.wasserzeichen,
                  d.querformat ? QStringLiteral("quer") : QStringLiteral("hoch"));
    for (const auto &p : d.angabenLinks)
        o << QStringLiteral("  angabe< %1: %2").arg(p.first, p.second);
    for (const auto &p : d.angabenRechts)
        o << QStringLiteral("  angabe> %1: %2").arg(p.first, p.second);
    if (!d.angabenZusatz.isEmpty())
        o << QStringLiteral("  zusatz %1").arg(d.angabenZusatz);
    for (const Abschnitt &a : d.abschnitte) {
        // Abschnitt „Regelgrundlage“ des Turnierberichts (Schritt 8) gehört seit
        // 2026-12-21 zur Referenz (Entscheidung des Auftraggebers; beim Neuerzeugen
        // belegt: reine Einfügung, keine gelöschte Zeile).
        o << QStringLiteral("  -- %1%2").arg(a.ueberschrift, a.neueSeite ? QStringLiteral(" [neue Seite]") : QString());
        for (const QString &k : a.kopfzeilen)
            o << QStringLiteral("    k %1").arg(k);
        if (!a.spalten.isEmpty()) {
            QStringList s;
            for (const Spalte &sp : a.spalten)
                s << sp.titel;
            o << QStringLiteral("    s %1").arg(s.join(QStringLiteral(" | ")));
        }
        for (const Zeile &z : a.zeilen)
            o << QStringLiteral("    %1%2 %3").arg(QChar(z.hervorheben ? u'*' : u' ')).arg(QChar(z.trenner ? u'#' : u' ')).arg(z.zellen.join(QStringLiteral(" | ")));
        for (const QString &h : a.hinweise)
            o << QStringLiteral("    h %1").arg(h);
        for (const QString &u : a.unterschriften)
            o << QStringLiteral("    u %1").arg(u);
    }
    for (const WrZettel &z : d.zettel) {
        o << QStringLiteral("  zettel %1 | %2 | %3 | %4 | S.%5 | %6 %7 | pos %8 | %9")
                 .arg(z.kennzeile, z.datum, z.klasse, z.runde)
                 .arg(z.seite)
                 .arg(z.kuerzel, z.name)
                 .arg(z.position)
                 .arg(z.vorgabe);
        o << QStringLiteral("    nr %1 taenze %2 paare %3 hinweis %4").arg(z.nummern.join(u','), z.taenze.join(u',')).arg(z.paare).arg(z.hinweis);
        for (const QStringList &g : z.gruppen)
            o << QStringLiteral("    gruppen %1").arg(g.join(u','));
    }
    for (const FreieSeite &s : d.freieSeiten) {
        o << QStringLiteral("  seite");
        for (const FreiesFeld &f : s.felder)
            if (!f.text.isEmpty())
                o << QStringLiteral("    f %1").arg(f.text);
    }
}

QString jsonText(const QJsonObject &j) { return QString::fromUtf8(QJsonDocument(j).toJson(QJsonDocument::Indented)); }

// Ausgaben, die vom Turnierzustand abhängen: HTML/Text, ESV, Monitor, Tablet,
// öffentliches Ergebnis des Webservers. `endergebnis`: ESV mit Endergebnis.
void zustandsausgaben(QStringList &o, const Veranstaltung &v, bool endergebnis);

// Alle Ausgaben einer Veranstaltung als Text (Reihenfolge fest). Danach
// dieselben Zustandsausgaben mit allen Turnieren abgeschlossen und ESV mit
// Endergebnis (öffentliche Ergebnisse, Monitor, 1.6.2-Prüfsumme).
QString ausgabenDerVeranstaltung(const QString &name, const Veranstaltung &v)
{
    QStringList o;
    o << QStringLiteral("# Ausgaben %1 (%2 Turniere)").arg(name).arg(v.turniere.size());
    // Druck
    for (const Listeneintrag &e : listenkatalog()) {
        if (e.liste == Liste::Zeitplan || e.liste == Liste::DigiAbgleich)
            continue; // jünger als die Referenzen; die Veranstaltungen hier haben weder Zeitplan noch Digi-Daten
        Druckauftrag a;
        a.liste = e.liste;
        if (e.ebene == Ebene::Veranstaltung) {
            dokument(o, QStringLiteral("veranstaltung"), erzeuge(v, a));
            continue;
        }
        for (int ti = 0; ti < static_cast<int>(v.turniere.size()); ++ti) {
            const Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
            a.turnierIndex = ti;
            if (e.ebene == Ebene::Turnier) {
                for (DruckSprache sp : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
                    a.sprache = sp;
                    dokument(o, QStringLiteral("turnier %1 %2").arg(ti).arg(sp == DruckSprache::Deutsch ? "de" : "en"), erzeuge(v, a));
                }
                continue;
            }
            const bool stich = e.liste == Liste::StichrundenZettel || e.liste == Liste::Stichrundenwertung;
            const int n = static_cast<int>(stich ? t.stichrunden.size() : t.runden.size());
            for (int ri = 0; ri < n; ++ri) {
                a.rundenIndex = ri;
                dokument(o, QStringLiteral("runde %1/%2").arg(ti).arg(ri), erzeuge(v, a));
            }
            a.rundenIndex = -1;
        }
    }
    zustandsausgaben(o, v, false);
    Veranstaltung fertig = v;
    for (Turnier &t : fertig.turniere)
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    o << QStringLiteral("# alle Turniere abgeschlossen");
    zustandsausgaben(o, fertig, true);
    return o.join(u'\n') + u'\n';
}

void zustandsausgaben(QStringList &o, const Veranstaltung &v, bool endergebnis)
{
    // HTML- und Textexport in einen leeren Ordner, alle Phasen frei.
    QTemporaryDir ordner;
    HtmlExportOptionen ho;
    ho.zeitstempel = QDateTime(QDate(2026, 12, 1), QTime(12, 0));
    ho.text = true;
    ho.phasen.deckblatt = ho.phasen.startliste = ho.phasen.ergebnis = ho.phasen.runden = ho.phasen.endrundentabelle = {true, true, true};
    const HtmlExportPlan plan = planeHtmlExport(v, ordner.path(), ho);
    for (const QString &f : plan.fehler)
        o << QStringLiteral("html fehler %1").arg(f);
    for (const QString &h : plan.hinweise)
        o << QStringLiteral("html hinweis %1").arg(h);
    for (const auto &[datei, inhalt] : plan.dateien) {
        if (!datei.endsWith(QLatin1String(".html")) && !datei.endsWith(QLatin1String(".txt")))
            continue; // CSS, Bilder
        o << QStringLiteral("=== html %1").arg(datei);
        o << QString::fromUtf8(inhalt);
    }
    // ESV, Monitor, Tablet je Turnier
    for (int ti = 0; ti < static_cast<int>(v.turniere.size()); ++ti) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
        for (esv::Version ver : {esv::Version::V1_6_2, esv::Version::V2_0_0}) {
            esv::Optionen eo;
            eo.version = ver;
            if (endergebnis)
                eo.endergebnis = true;
            const esv::Ergebnisdatei d = esv::erzeugeErgebnis(v, ti, eo);
            o << QStringLiteral("=== esv %1 %2 endergebnis=%3 pruefsumme=%4")
                     .arg(ti)
                     .arg(ver == esv::Version::V1_6_2 ? "1.6.2" : "2.0.0")
                     .arg(d.endergebnis)
                     .arg(d.pruefsumme);
            o << QString::fromUtf8(d.daten);
            for (const esv::Befund &b : d.befunde)
                o << QStringLiteral("  befund %1 %2").arg(b.schwere == esv::Schwere::Fehler ? "F" : "H", b.text);
        }
        o << QStringLiteral("=== leitung turnier %1").arg(ti) << jsonText(leitungTurnier(v, t));
        for (const char *teil : {"starter", "vorstellung", "auslosung", "zwischenstand", "wertung", "ergebnis"})
            for (int ri = -1; ri < static_cast<int>(t.runden.size()); ++ri)
                o << QStringLiteral("=== leitung %1 %2 runde %3").arg(ti).arg(QLatin1String(teil)).arg(ri)
                  << jsonText(leitungTeil(v, t, QLatin1String(teil), ri));
        Monitorauswahl m;
        m.turnierIds = {t.id};
        m.ausgeschiedene = true;
        o << QStringLiteral("=== monitor %1").arg(ti) << jsonText(monitorJson(monitorfolge(v, m, v.datumVon)));
        o << QStringLiteral("=== webserver ergebnis %1").arg(ti) << jsonText(oeffentlichesErgebnis(v, t));
    }
}

QString referenzOrdner() { return QStringLiteral(TZ_TESTDATEN "/vergleichslauf"); }

// Vergleicht mit der Referenz bzw. schreibt sie neu. Leer = gleich.
QString vergleiche(const QString &name, const QString &ist)
{
    const QString pfad = QDir(referenzOrdner()).filePath(name);
    if (qEnvironmentVariableIsSet("TANZTURNIER_VERGLEICHSLAUF_NEU")) {
        QDir().mkpath(QFileInfo(pfad).absolutePath());
        QFile f(pfad);
        if (!f.open(QIODevice::WriteOnly))
            return QStringLiteral("%1 nicht schreibbar").arg(pfad);
        f.write(ist.toUtf8());
        return {};
    }
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        return QStringLiteral("Referenz %1 fehlt (TANZTURNIER_VERGLEICHSLAUF_NEU=1 erzeugt sie)").arg(name);
    const QString soll = QString::fromUtf8(f.readAll()).remove(u'\r'); // Checkout mit CRLF
    if (soll == ist)
        return {};
    QDir().mkpath(QFileInfo(QDir(QStringLiteral("vergleichslauf-ist")).filePath(name)).absolutePath());
    QFile aus(QDir(QStringLiteral("vergleichslauf-ist")).filePath(name));
    if (aus.open(QIODevice::WriteOnly))
        aus.write(ist.toUtf8());
    const QStringList a = soll.split(u'\n'), b = ist.split(u'\n');
    for (int i = 0; i < std::max(a.size(), b.size()); ++i)
        if (i >= a.size() || i >= b.size() || a[i] != b[i])
            return QStringLiteral("%1 weicht ab ab Zeile %2:\n  soll: %3\n  ist:  %4\n(aktuelle Ausgabe: %5)")
                .arg(name)
                .arg(i + 1)
                .arg(i < a.size() ? a[i] : QStringLiteral("<Ende>"))
                .arg(i < b.size() ? b[i] : QStringLiteral("<Ende>"))
                .arg(QDir(QStringLiteral("vergleichslauf-ist")).absoluteFilePath(name));
    return {};
}

// --- Format 3 (Regel-Engine Schritt 6) -----------------------------------------

// Wie ein Programmstand vor Format 3 schreiben würde: Format 2, Runden ohne
// Phase und Schnappschuss.
QJsonObject alsFormat2(QJsonObject o)
{
    o[QStringLiteral("format")] = 2;
    QJsonArray turniere = o[QStringLiteral("turniere")].toArray();
    for (int i = 0; i < turniere.size(); ++i) {
        QJsonObject t = turniere[i].toObject();
        QJsonArray runden = t[QStringLiteral("runden")].toArray();
        for (int j = 0; j < runden.size(); ++j) {
            QJsonObject r = runden[j].toObject();
            for (const char *f : {"phase", "phasentyp", "plaetze", "feldAus", "schnappschuss"})
                r.remove(QLatin1String(f));
            runden[j] = r;
        }
        t[QStringLiteral("runden")] = runden;
        turniere[i] = t;
    }
    o[QStringLiteral("turniere")] = turniere;
    return o;
}

// Runden ohne gespeicherte Phase (so, wie sie im laufenden Programm angelegt
// werden): Ableitung gilt.
Veranstaltung ohnePhasenstand(Veranstaltung v)
{
    for (Turnier &t : v.turniere)
        for (Runde &r : t.runden) {
            r.phase.clear();
            r.phasentyp.reset();
            r.plaetze = {};
            r.feldAus = {};
            r.schnappschuss = {};
        }
    return v;
}

// Ergebnis und Lage jeder Runde, wie Ausgaben und Ablauf sie sehen.
QString stand(const Veranstaltung &v)
{
    QStringList o;
    for (const Turnier &t : v.turniere) {
        const Regelwerk &r = regelnDesTurniers(v, t);
        o << QStringLiteral("turnier %1").arg(t.id);
        for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
            const Runde &rd = t.runden[static_cast<std::size_t>(i)];
            const Rundenergebnis e = werteRunde(t, rd);
            o << QStringLiteral("  runde %1 %2 phase=%3 typ=%4 platzierung=%5 weiter=%6 kennung=%7 auswertbar=%8")
                     .arg(i)
                     .arg(QString::fromStdString(rundenName(t, i)))
                     .arg(QString::fromStdString(phaseDerRunde(t, i)))
                     .arg(QString::fromLatin1(phasentypName(phasentypDerRunde(rd))))
                     .arg(istPlatzierungsrunde(rd))
                     .arg(liste(weitergekommene(t, i)))
                     .arg(QString::fromStdString(e.kennung))
                     .arg(e.auswertbar);
        }
        o << QStringLiteral("  platzierungsrunde=%1 ausgewertet=%2")
                 .arg(indexDerPlatzierungsrunde(t))
                 .arg(platzierungAusgewertet(t));
        gesamt(o, gesamtergebnisImTurnier(t, r));
    }
    return o.join(u'\n');
}

} // namespace

class TstVergleichslauf : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    void fassungen_data()
    {
        QTest::addColumn<QString>("datei");
        for (const Regelwerk *r : angemeldeteRegelwerke()) {
            if (r->herkunft != Regelherkunft::Mitgeliefert)
                continue;
            Verband vb;
            verbandAusKennung(r->verband, vb);
            const QString datei = QString::fromStdString(regelwerkDatei(vb, r->fassung));
            QTest::newRow(qPrintable(datei)) << datei;
        }
    }

    void fassungen()
    {
        QFETCH(QString, datei);
        const Regelwerk *gefunden = nullptr;
        for (const Regelwerk *r : angemeldeteRegelwerke()) {
            Verband vb;
            verbandAusKennung(r->verband, vb);
            if (r->herkunft == Regelherkunft::Mitgeliefert && QString::fromStdString(regelwerkDatei(vb, r->fassung)) == datei)
                gefunden = r;
        }
        QVERIFY(gefunden);
        const QString name = QString(datei).replace(QLatin1String(".json"), QLatin1String(".txt"));
        const QString f = vergleiche(name, ausgabeFassung(*gefunden));
        QVERIFY2(f.isEmpty(), qPrintable(f));
    }

    // Bestandsdateien für spätere Schritte („Altdateien laden → speichern →
    // laden“): einige Zufallsturniere als Veranstaltungsdatei im heutigen
    // Format. Nur anlegen, wenn sie fehlen; vorhandene nie überschreiben.
    void bestandsdateienAnlegen()
    {
        if (!qEnvironmentVariableIsSet("TANZTURNIER_VERGLEICHSLAUF_NEU"))
            QSKIP("nur mit TANZTURNIER_VERGLEICHSLAUF_NEU");
        const QDir d(referenzOrdner() + QStringLiteral("/veranstaltungen"));
        QDir().mkpath(d.path());
        for (const Regelwerk *r : angemeldeteRegelwerke()) {
            if (r->herkunft != Regelherkunft::Mitgeliefert || r->verband != "DTV")
                continue;
            for (std::uint64_t sw : {3u, 17u, 42u}) {
                const QString name = QStringLiteral("zufall-dtv-%1-%2.json").arg(QString::fromStdString(r->fassung)).arg(sw);
                if (QFile::exists(d.filePath(name)))
                    continue;
                QStringList egal;
                Veranstaltung v = zufallsturnier(egal, *r, sw);
                v.datumVon = r->gueltigAb.empty() ? "2026-06-01" : r->gueltigAb;
                QString f;
                QVERIFY2(speichere(v, d.filePath(name), &f), qPrintable(f));
            }
        }
    }

    void bestand()
    {
        const QString f = vergleiche(QStringLiteral("bestand.txt"), ausgabeBestand(QStringLiteral(TZ_TESTDATEN)));
        QVERIFY2(f.isEmpty(), qPrintable(f));
    }

    // Ausgaben bytegleich (Entwurf 5.2 Schritt 2): Bestandsdateien unter
    // vergleichslauf/veranstaltungen und WDSF-Zufallsturniere aus wdsf-2027.
    void ausgaben_data()
    {
        QTest::addColumn<QString>("name");
        const QDir d(referenzOrdner() + QStringLiteral("/veranstaltungen"));
        for (const QString &f : d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name))
            QTest::newRow(qPrintable(f)) << f;
        for (int sw : {1, 3, 4, 21, 22})
            QTest::newRow(qPrintable(QStringLiteral("wdsf-2027-%1").arg(sw))) << QStringLiteral("zufall-wdsf-2027-%1").arg(sw);
    }

    void ausgaben()
    {
        QFETCH(QString, name);
        Veranstaltung v;
        if (name.endsWith(QLatin1String(".json"))) {
            QString f;
            QVERIFY2(lade(QDir(referenzOrdner() + QStringLiteral("/veranstaltungen")).filePath(name), v, &f), qPrintable(f));
        } else {
            const Regelwerk *wdsf = nullptr;
            for (const Regelwerk *r : angemeldeteRegelwerke()) {
                Verband vb;
                verbandAusKennung(r->verband, vb);
                if (r->herkunft == Regelherkunft::Mitgeliefert && regelwerkDatei(vb, r->fassung) == "wdsf-2027.json")
                    wdsf = r;
            }
            QVERIFY(wdsf);
            QStringList egal;
            v = zufallsturnier(egal, *wdsf, name.section(u'-', -1).toULongLong());
            v.datumVon = wdsf->gueltigAb.empty() ? "2027-01-01" : wdsf->gueltigAb;
        }
        const QString datei = QStringLiteral("ausgaben/%1.txt").arg(QString(name).remove(QLatin1String(".json")));
        const QString f = vergleiche(datei, ausgabenDerVeranstaltung(name, v));
        QVERIFY2(f.isEmpty(), qPrintable(f));
    }

    // Format 3 (Regel-Engine-Entwurf 5.2 Schritt 6): Altdatei (Format 2) laden →
    // speichern → laden ergibt gleiche Ergebnisse und gleiche Ausgaben; die
    // zweite Speicherung ist bytegleich zur ersten. Bestandsdateien und
    // Zufallsturniere (DTV 2026/2027, WDSF 2027 mit AJS und Freilosen), je auch
    // mitten im Turnier gespeichert und danach weitergeführt.
    void format3Rundreise_data()
    {
        QTest::addColumn<QString>("name");
        const QDir d(referenzOrdner() + QStringLiteral("/veranstaltungen"));
        for (const QString &f : d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name))
            QTest::newRow(qPrintable(f)) << f;
        for (const char *fassung : {"dtv-tso-2026.json", "dtv-tso-2027.json", "wdsf-2027.json"})
            for (int sw : {1, 3, 4, 5, 8, 21, 22, 42})
                QTest::newRow(qPrintable(QStringLiteral("%1-%2").arg(QLatin1String(fassung)).arg(sw)))
                    << QStringLiteral("%1#%2").arg(QLatin1String(fassung)).arg(sw);
    }

    void format3Rundreise()
    {
        QFETCH(QString, name);
        QJsonObject alt; // Datei eines Programmstands vor Format 3
        Veranstaltung frisch; // im Programm angelegt, nie gespeichert
        QString f;
        if (name.endsWith(QLatin1String(".json"))) {
            QFile d(QDir(referenzOrdner() + QStringLiteral("/veranstaltungen")).filePath(name));
            QVERIFY(d.open(QIODevice::ReadOnly));
            alt = QJsonDocument::fromJson(d.readAll()).object();
            QCOMPARE(alt[QStringLiteral("format")].toInt(), 2);
            Veranstaltung v;
            QVERIFY2(ausJson(alt, v, &f), qPrintable(f));
            frisch = ohnePhasenstand(v);
        } else {
            const Regelwerk *r = nullptr;
            for (const Regelwerk *x : angemeldeteRegelwerke()) {
                Verband vb;
                verbandAusKennung(x->verband, vb);
                if (x->herkunft == Regelherkunft::Mitgeliefert && QString::fromStdString(regelwerkDatei(vb, x->fassung)) == name.section(u'#', 0, 0))
                    r = x;
            }
            QVERIFY(r);
            QStringList egal;
            frisch = zufallsturnier(egal, *r, name.section(u'#', 1).toULongLong());
            frisch.datumVon = r->gueltigAb.empty() ? "2026-06-01" : r->gueltigAb;
            if (r->verband == "WDSF")
                frisch.regelwerk.wdsf = r->fassung;
            alt = alsFormat2(nachJson(frisch));
        }
        const QString soll = stand(frisch);

        // Altdatei laden: Phase und Schnappschuss ergänzt, Ergebnis unverändert.
        Veranstaltung a;
        QVERIFY2(ausJson(alt, a, &f), qPrintable(f));
        for (const Turnier &t : a.turniere)
            for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
                const Runde &rd = t.runden[static_cast<std::size_t>(i)];
                QVERIFY(rd.plaetze.leer());
                QCOMPARE(rd.feldAus.runde, -1);
                // Offene letzte Runde (keine Platzierungsrunde) bleibt abgeleitet.
                if (i + 1 == static_cast<int>(t.runden.size()) && !istPlatzierungsrunde(rd)) {
                    QVERIFY(rd.phase.empty() && !rd.phasentyp && rd.schnappschuss.leer());
                    continue;
                }
                QCOMPARE(rd.phase, phaseDerRunde(frisch.turniere.at(&t - a.turniere.data()), i));
                QVERIFY(rd.phasentyp.has_value());
                QVERIFY(rd.schnappschuss.abgeleitet);
                QVERIFY2(!rd.schnappschuss.bausteine.empty(), qPrintable(QString::fromStdString(rd.phase)));
                QCOMPARE(rd.schnappschuss.bausteine.front().facette, Facette::Auswertung);
                QCOMPARE(rd.schnappschuss.bausteine.front().kennung, auswertungskennung(rd));
                // Mitgelieferte Fassungen sind Schema 1: impliziter Ablauf „einzel“.
                QCOMPARE(rd.schnappschuss.ablauf, std::string("einzel"));
                QVERIFY(!rd.schnappschuss.wertung.empty());
                auto hat = [&rd](Facette f, const char *k) {
                    for (const Bausteinvermerk &b : rd.schnappschuss.bausteine)
                        if (b.facette == f && b.kennung == k)
                            return true;
                    return false;
                };
                if (rd.phase == "vorrunde" || rd.phase == "zwischenrunde") {
                    QVERIFY(hat(Facette::Auswahl, "einzel-tso-schnitt@1"));
                    QVERIFY(hat(Facette::Startfolge, "gruppen-gelost@1"));
                    QVERIFY(hat(Facette::Platzierung, "platz-nach-rangschluessel@1"));
                }
                if (rd.phase == "endrunde" && !istAjsRunde(rd))
                    QCOMPARE(rd.schnappschuss.wertung, std::string("plaetze-skating"));
                if (istAjsRunde(rd))
                    QCOMPARE(rd.schnappschuss.wertung, std::string("ajs"));
            }
        QCOMPARE(stand(a), soll);

        // Speichern → Laden → Speichern: Format 3, bytegleich, gleiche Ergebnisse.
        const QJsonObject s1 = nachJson(a);
        QCOMPARE(s1[QStringLiteral("format")].toInt(), 3);
        Veranstaltung b;
        QVERIFY2(ausJson(s1, b, &f), qPrintable(f));
        QCOMPARE(QJsonDocument(nachJson(b)).toJson(), QJsonDocument(s1).toJson());
        QCOMPARE(stand(b), soll);
        if (name.endsWith(QLatin1String(".json")))
            QCOMPARE(ausgabenDerVeranstaltung(name, b), ausgabenDerVeranstaltung(name, frisch));

        // Mitten im Turnier als Altdatei gespeichert, mit dem neuen Stand
        // geöffnet und weitergeführt (die übrigen Runden wie im Original):
        // festgehaltene Phasen dürfen die Ableitung nicht verändern.
        const Turnier &voll = frisch.turniere.at(0);
        for (int k = 1; k < static_cast<int>(voll.runden.size()); ++k) {
            Veranstaltung teil = frisch;
            teil.turniere[0].runden.resize(static_cast<std::size_t>(k));
            Veranstaltung p;
            QVERIFY2(ausJson(alsFormat2(nachJson(teil)), p, &f), qPrintable(f));
            for (int i = k; i < static_cast<int>(voll.runden.size()); ++i)
                p.turniere[0].runden.push_back(voll.runden[static_cast<std::size_t>(i)]);
            QVERIFY2(stand(p) == soll, qPrintable(QStringLiteral("nach Runde %1:\n%2\n---\n%3").arg(k).arg(stand(p), soll)));
        }
    }
};

// Druck braucht QGuiApplication (Schriften); ohne Bildschirm „offscreen“.
int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    TstVergleichslauf test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_vergleichslauf.moc"
