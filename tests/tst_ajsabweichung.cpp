// Abweichungen je Wertungsrichter bei absoluter Wertung (kern/ajsabweichung.h)
// und der vertrauliche Bericht dazu. Alle Namen und Wertungen sind erfunden.
#include "testregelwerk.h"

#include "druck/druck.h"
#include "html/htmlexport.h"
#include "kern/ajs.h"
#include "kern/ajsabweichung.h"
#include "kern/platzabweichung.h"
#include "kern/stammdaten.h"

#include <QDir>
#include <QDirIterator>
#include <QGuiApplication>
#include <QPdfWriter>
#include <QTemporaryDir>

#include <algorithm>

using namespace tz;

namespace {

const char *const kNationen[] = {"ITA", "GER", "POL", "FRA", "ESP", "LTU", "ITA", "DEN", "HUN", "GER", "CZE", "SLO"};
const char *const kRichter[] = {"Aida Norden", "Bruno Westfeld", "Clara Ostrow", "Dario Südmann", "Ella Talberg", "Fabio Bergamo",
                                "Greta Seewald", "Hugo Flussmann", "Irma Waldau", "Jonas Feldner"};
const char *const kRichterNation[] = {"ITA", "GER", "POL", "FRA", "ESP", "HUN", "DEN", "LTU", "CZE", "SLO"};

// Halbfinale mit 12 Paaren (101–112), 10 Wertungsrichter (IDs 1–10, ungerade in
// Gruppe 0). Alle werten gleich: Paar k bekommt 9,00 − k · 0,25.
Veranstaltung halbfinale()
{
    meldeTestRegelwerkeAn();
    const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
    if (!wdsf)
        qFatal("WDSF 2027 nicht geladen");
    Veranstaltung v;
    v.titel = "Musterstadt Dance Open (erfunden)";
    v.datumVon = v.datumBis = "2027-03-20";
    v.turnierstaette.ort = "Musterstadt";
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "WDSF World Open";
    t.startgruppe = "Adult";
    t.turnierart = "Standard";
    t.datum = "2027-03-20";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    for (int i = 0; i < 10; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = std::string(1, static_cast<char>('A' + i));
        w.name = kRichter[i];
        w.verein.nation = kRichterNation[i];
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(w.id);
    }
    Runde hf;
    hf.art = Rundenart::Zwischenrunde;
    for (int i = 0; i < 12; ++i) {
        Starter s;
        s.id = i + 1;
        s.partner.nachname = "Muster" + std::to_string(i + 1);
        s.partnerin.nachname = "Beispiel" + std::to_string(i + 1);
        s.verein.nation = kNationen[i];
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 101 + i;
        t.meldungen.push_back(m);
        hf.startnummern.push_back(m.startnummer);
    }
    t.runden.push_back(hf);
    normalisiere(t);
    v.turniere.push_back(t);
    std::string fehler;
    if (!stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf, &fehler))
        qFatal("%s", fehler.c_str());
    AjsRunde &a = v.turniere[0].runden[0].ajs;
    a.toleranz = 150;
    for (int ti = 0; ti < 5; ++ti)
        for (int k = 0; k < 12; ++k)
            for (int id = 1; id <= 10; ++id)
                setzeAjsWertung(a, ti, 101 + k, id, 900 - 25 * k);
    return v;
}

// Finale mit den besten sechs, alle werten gleich; Solotänze an Position 2 und 4.
void finaleDazu(Veranstaltung &v, bool werten = true)
{
    Turnier &t = v.turniere[0];
    std::string fehler;
    if (!legeFolgerundeNachAjsAn(t, 0, 6, Rundenart::Endrunde, *findeRegelwerk(Verband::WDSF, "2027"), &fehler))
        qFatal("%s", fehler.c_str());
    Runde &f = t.runden[1];
    f.ajs.toleranz = 100;
    for (int ti = 0; werten && ti < 5; ++ti)
        for (int nr : f.startnummern)
            for (int id = 1; id <= 10; ++id)
                setzeAjsWertung(f.ajs, ti, nr, id, 925 - 25 * (nr - 101), ajsTanzart(f, ti) == AjsTanzart::Solo ? 925 - 25 * (nr - 101) : -1);
}

void verschiebe(Runde &r, int id, int um, int nr = 0, int tanz = -1)
{
    for (AjsEintrag &e : r.ajs.wertungen)
        if (e.wertungsrichterId == id && (nr == 0 || e.startnummer == nr) && (tanz < 0 || e.tanz == tanz)) {
            e.wert1 = std::clamp(e.wert1 + um, 100, 1000);
            if (e.wert2 >= 0)
                e.wert2 = std::clamp(e.wert2 + um, 100, 1000);
        }
}

const AjsAbweichungsrichter &richter(const AjsAbweichungen &e, int id)
{
    for (const auto &r : e.richter)
        if (r.wertungsrichterId == id)
            return r;
    qFatal("Wertungsrichter fehlt");
}
const AjsAbweichungspaar &paar(const AjsAbweichungen &e, int id, int nr)
{
    for (const auto &p : richter(e, id).paare)
        if (p.startnummer == nr)
            return p;
    qFatal("Paar fehlt");
}
AjsAbweichungen rechne(const Veranstaltung &v) { return ajsAbweichungen(v, v.turniere[0]); }

// Streuung in Viertelschritten, je Lauf gleich.
Veranstaltung beispiel()
{
    Veranstaltung v = halbfinale();
    unsigned x = 7;
    auto streue = [&](Runde &r) {
        for (AjsEintrag &e : r.ajs.wertungen)
            for (int *w : {&e.wert1, &e.wert2}) {
                x = x * 1103515245u + 12345u;
                const int z = static_cast<int>((x >> 16) % 8);
                if (*w >= 0)
                    *w = std::clamp(*w + (z == 0 ? -25 : z == 1 ? 25 : 0), 100, 1000);
            }
    };
    // A (ITA) wertet durchgehend 0,25 höher und die Paare aus Italien noch höher,
    // G (DEN) durchgehend tiefer, B (GER) ein fremdes Paar tiefer.
    auto eigenarten = [](Runde &r) {
        verschiebe(r, 1, 25);
        verschiebe(r, 1, 75, 101);
        verschiebe(r, 1, 125, 107);
        verschiebe(r, 7, -50);
        verschiebe(r, 2, -75, 103);
        verschiebe(r, 5, 175, 106, 2);
    };
    streue(v.turniere[0].runden[0]);
    eigenarten(v.turniere[0].runden[0]);
    finaleDazu(v);
    streue(v.turniere[0].runden[1]);
    eigenarten(v.turniere[0].runden[1]);
    Runde vor; // Kreuzrunde davor: nicht Teil des Berichts, macht aus der ersten AJS-Runde das Halbfinale
    vor.art = Rundenart::Vorrunde;
    for (int nr = 101; nr <= 124; ++nr)
        vor.startnummern.push_back(nr);
    v.turniere[0].runden.insert(v.turniere[0].runden.begin(), vor);
    return v;
}

// Skating-Endrunde mit sechs Paaren (101–106) und den Wertungsrichtern A–G,
// alle einig: Paar 101 Platz 1 usw.
Veranstaltung skating()
{
    Veranstaltung v = halbfinale();
    Turnier &t = v.turniere[0];
    t.wertungsrichterIds.resize(7);
    Runde f;
    f.art = Rundenart::Endrunde;
    f.startnummern = {101, 102, 103, 104, 105, 106};
    f.wertungen.assign(5, {});
    for (auto &tanz : f.wertungen)
        for (int p = 1; p <= 6; ++p)
            tanz.push_back(std::vector<int>(7, p));
    t.runden = {f};
    return v;
}
// Wertungsrichter setzt Paar `s` (Index) in den Tänzen ab `ab` auf Platz 1, die überholten rücken nach hinten.
void setzeNachVorn(Runde &r, std::size_t wr, std::size_t s, std::size_t ab = 0)
{
    for (std::size_t d = ab; d < r.wertungen.size(); ++d) {
        const int alt = r.wertungen[d][s][wr];
        for (auto &zeile : r.wertungen[d])
            zeile[wr] += zeile[wr] < alt;
        r.wertungen[d][s][wr] = 1;
    }
}
const Platzabweichungspaar &platzpaar(const Platzabweichungsrichter &r, int nr)
{
    for (const auto &p : r.paare)
        if (p.startnummer == nr)
            return p;
    qFatal("Paar fehlt");
}

QString allesAus(const Dokument &d)
{
    QStringList l{d.liste, d.titel, d.turnier, d.runde};
    for (const Abschnitt &a : d.abschnitte) {
        l << a.ueberschrift << a.kopfzeilen << a.hinweise;
        for (const Spalte &s : a.spalten)
            l << s.titel;
        for (const Zeile &z : a.zeilen)
            l << z.zellen;
    }
    return l.join(u'\n');
}

} // namespace

class TstAjsAbweichung : public QObject
{
    Q_OBJECT
private slots:
    void einigesGericht()
    {
        const AjsAbweichungen e = rechne(halbfinale());
        QCOMPARE(e.runden, std::vector<int>{0});
        QVERIFY(e.offen.empty() && !e.nationFehlt);
        QCOMPARE(e.richter.size(), std::size_t(10));
        for (const auto &r : e.richter) {
            QCOMPARE(r.niveau, 0);
            QCOMPARE(r.auffaellig, 0);
            QCOMPARE(r.wertungen, 60); // Gruppentanz: ein Wert je Paar und Tanz, nicht je Komponente
            QCOMPARE(r.paare.size(), std::size_t(12));
            QCOMPARE(r.paare.front().startnummer, 101); // bester Platz zuerst
            QCOMPARE(r.paare.front().eigene, 900);
            QCOMPARE(r.paare.front().andere, 900);
        }
    }

    // Durchgehend höher: Differenz überall, bereinigt nichts.
    void niveau()
    {
        Veranstaltung v = halbfinale();
        verschiebe(v.turniere[0].runden[0], 3, 50);
        const AjsAbweichungen e = rechne(v);
        QCOMPARE(richter(e, 3).niveau, 50);
        QCOMPARE(richter(e, 3).auffaellig, 0);
        QCOMPARE(paar(e, 3, 105).differenz, 50);
        QCOMPARE(paar(e, 3, 105).bereinigt, 0);
    }

    // Einzelnes Paar der eigenen Nation höher; die anderen Wertungsrichter
    // derselben Gruppe erscheinen dadurch nicht als abweichend (Median).
    void eigeneNation()
    {
        Veranstaltung v = halbfinale();
        Runde &r = v.turniere[0].runden[0];
        verschiebe(r, 1, -25);
        verschiebe(r, 1, 100, 107);
        const AjsAbweichungen e = rechne(v);
        QCOMPARE(richter(e, 1).niveau, -25);
        QCOMPARE(paar(e, 1, 107).differenz, 75);
        QCOMPARE(paar(e, 1, 107).bereinigt, 100);
        QCOMPARE(paar(e, 1, 107).stufe, 3);
        QVERIFY(paar(e, 1, 107).eigeneNation && paar(e, 1, 101).eigeneNation && !paar(e, 1, 102).eigeneNation);
        QCOMPARE(richter(e, 1).eigenePaare, 2);
        QCOMPARE(richter(e, 1).eigeneDifferenz, 50); // Mittel aus 1,00 und 0,00
        QCOMPARE(richter(e, 1).auffaellig, 1);
        QCOMPARE(richter(e, 1).paare[static_cast<std::size_t>(richter(e, 1).groesste)].startnummer, 107);
        for (int id : {3, 5, 7, 9})
            QCOMPARE(richter(e, id).auffaellig, 0);
        // Schreibweise der Nation egal; ohne Nation kein Vergleich, aber ein Hinweis.
        v.wertungsrichter[0].verein.nation = " ita ";
        QVERIFY(paar(rechne(v), 1, 107).eigeneNation);
        v.wertungsrichter[0].verein.nation.clear();
        QVERIFY(rechne(v).nationFehlt && !paar(rechne(v), 1, 107).eigeneNation);
    }

    void schwellen()
    {
        QCOMPARE(ajsAbweichungsstufe(24), 0);
        QCOMPARE(ajsAbweichungsstufe(-25), 1);
        QCOMPARE(ajsAbweichungsstufe(49), 1);
        QCOMPARE(ajsAbweichungsstufe(50), 2);
        QCOMPARE(ajsAbweichungsstufe(-100), 3);
        QCOMPARE(ajsDifferenzText(25), std::string("+0,25"));
        QCOMPARE(ajsDifferenzText(-125), std::string("−1,25"));
        QCOMPARE(ajsDifferenzText(0), std::string("0,00"));
    }

    // Gestrichene Werte zählen mit; Rundung von der Null weg.
    void gestrichenUndGerundet()
    {
        Veranstaltung v = halbfinale();
        verschiebe(v.turniere[0].runden[0], 4, -200, 104, 0); // ein Tanz, außerhalb 1,5
        const AjsAbweichungen e = rechne(v);
        QCOMPARE(richter(e, 4).gestrichen, 1);
        QVERIFY(paar(e, 4, 104).taenze[0].werte[0].gestrichen);
        QCOMPARE(paar(e, 4, 104).bereinigt, -40); // −2,00 / 5 Tänze
        v = halbfinale();
        v.turniere[0].runden[0].ajs.ausgefallen = {5}; // drei andere: Median ist ein Wert
        verschiebe(v.turniere[0].runden[0], 3, 25, 102, 0);
        verschiebe(v.turniere[0].runden[0], 3, 25, 102, 1);
        QCOMPARE(paar(rechne(v), 3, 102).differenz, 10);
        QCOMPARE(rechne(v).richter.size(), std::size_t(9)); // der ausgefallene fehlt
    }

    // Finale: zwei Werte im Solotanz, Niveau je Runde, Paare nur im Halbfinale.
    void mehrereRunden()
    {
        Veranstaltung v = halbfinale();
        finaleDazu(v, false);
        QCOMPARE(rechne(v).offen, std::vector<int>{1}); // Finale ohne Wertungen: nicht enthalten
        QCOMPARE(rechne(v).runden, std::vector<int>{0});
        v = halbfinale();
        finaleDazu(v);
        verschiebe(v.turniere[0].runden[1], 1, 50); // nur im Finale höher
        const AjsAbweichungen e = rechne(v);
        QCOMPARE(e.runden, (std::vector<int>{0, 1}));
        QCOMPARE(paar(e, 1, 101).taenze.size(), std::size_t(10));
        QCOMPARE(paar(e, 1, 101).taenze[6].werte.size(), std::size_t(2)); // Tango solo: TQ und PS
        QCOMPARE(paar(e, 1, 101).taenze[5].werte.size(), std::size_t(1));
        QCOMPARE(paar(e, 1, 110).taenze.size(), std::size_t(5));
        QCOMPARE(paar(e, 1, 103).differenz, 25); // zwei Runden mit gleich vielen Tänzen
        QCOMPARE(paar(e, 1, 103).bereinigt, 0);
        QCOMPARE(paar(e, 1, 110).bereinigt, 0);
        QCOMPARE(richter(e, 1).wertungen, 60 + 6 * 7);
    }

    // AJS 24: eine Gruppe, je Gruppentanz zwei Werte, die beide zählen; keine Toleranz.
    void ajs24()
    {
        Veranstaltung v = halbfinale();
        Turnier &t = v.turniere[0];
        Runde &r = t.runden[0];
        r.zuQualifizieren = 6;
        r.ajs = {};
        r.ajs.regeln = ajs24Regeln();
        r.ajs.kriterien = 2;
        r.ajs.gruppen = {t.wertungsrichterIds};
        r.ajs.tanzarten.assign(5, AjsTanzart::Gruppe);
        r.ajs.tanzarten[1] = AjsTanzart::Solo;
        for (int ti = 0; ti < 5; ++ti)
            for (int k = 0; k < 12; ++k)
                for (int id = 1; id <= 10; ++id) {
                    std::vector<int> w(ti == 1 ? 4 : 2, 900 - 10 * k);
                    if (id == 1 && k == 6) // Nr. 107: im zweiten Wert jedes Gruppentanzes 1,0 höher
                        w[1] += ti == 1 ? 0 : 100;
                    setzeAjsWerte(r.ajs, ti, 101 + k, id, w);
                }
        const AjsAbweichungen e = rechne(v);
        QCOMPARE(e.runden, std::vector<int>{0});
        QCOMPARE(richter(e, 1).wertungen, 12 * (4 * 2 + 4));
        QCOMPARE(paar(e, 1, 107).taenze[0].werte.size(), std::size_t(2));
        QCOMPARE(paar(e, 1, 107).taenze[1].werte.size(), std::size_t(4));
        QCOMPARE(paar(e, 1, 107).differenz, 40); // 4 Tänze × 2 Komponenten × 1,00 / 20 Komponentenwerte
        QCOMPARE(paar(e, 1, 107).stufe, 1);
        QCOMPARE(richter(e, 2).auffaellig, 0);
        const Dokument d = erzeuge(v, {Liste::AjsAbweichungen, 0, -1});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        const Abschnitt &blatt = d.abschnitte[1];
        QCOMPARE(blatt.spalten.size(), qsizetype(7 + 4 * 2 + 4));
        for (const Zeile &z : blatt.zeilen)
            QCOMPARE(z.zellen.size(), blatt.spalten.size());
        QVERIFY(!blatt.kopfzeilen.join(u' ').contains(QStringLiteral("Toleranz")));
        for (const auto &s : d.abschnitte[0].spalten)
            QVERIFY(!s.titel.contains(QStringLiteral("Toleranz")));
    }

    void zuWenigVergleich()
    {
        Veranstaltung v = halbfinale();
        AjsRunde &a = v.turniere[0].runden[0].ajs;
        a.ausgefallen = {5, 7, 9}; // Gruppe 0: nur noch 1 und 3
        if (!werteAjsRunde(v.turniere[0], v.turniere[0].runden[0]).auswertbar)
            QSKIP("Auswertung mit zwei Wertungsrichtern je Gruppe nicht zugelassen");
        const AjsAbweichungen e = rechne(v);
        QVERIFY(!paar(e, 1, 101).vergleichbar);
        QCOMPARE(richter(e, 1).auffaellig, 0);
        QCOMPARE(richter(e, 1).groesste, -1);
        QVERIFY(paar(e, 2, 101).vergleichbar);
    }

    // Bericht: Übersicht und ein Blatt je Wertungsrichter, deutsch und englisch.
    void bericht()
    {
        const Veranstaltung v = beispiel();
        const QString ordner = qEnvironmentVariable("TZ_DRUCK_BEISPIEL");
        QTemporaryDir tmp;
        QDir ziel(ordner.isEmpty() ? tmp.path() : ordner);
        ziel.mkpath(QStringLiteral("druck-beispiele"));
        ziel.cd(QStringLiteral("druck-beispiele"));
        for (DruckSprache sp : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
            leereFehlendeDruckuebersetzungen();
            Druckauftrag a{Liste::AjsAbweichungen, 0};
            a.sprache = sp;
            Dokument d = erzeuge(v, a);
            QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
            QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(u'|')));
            QCOMPARE(d.abschnitte.size(), 11);
            for (const Abschnitt &x : d.abschnitte) {
                int n = 0;
                for (const auto &g : x.spaltengruppen)
                    n += g.second;
                QCOMPARE(n, static_cast<int>(x.spalten.size()));
                for (const Zeile &z : x.zeilen)
                    QCOMPARE(z.zellen.size(), x.spalten.size());
            }
            const QString text = allesAus(d);
            QVERIFY(!text.contains(QStringLiteral("anipul"))); // stellt fest, unterstellt nichts
            QVERIFY(d.liste.contains(sp == DruckSprache::Englisch ? QStringLiteral("confidential") : QStringLiteral("vertraulich")));
            QVERIFY(text.contains(sp == DruckSprache::Englisch ? QStringLiteral("no WDSF specification") : QStringLiteral("Vorgabe der WDSF liegt nicht vor")));
            if (sp == DruckSprache::Englisch)
                QVERIFY(!text.contains(QStringLiteral("Wertungsrichter")) && text.contains(QStringLiteral("0.25")));
            // Blatt A: Paar 107 (ITA) stark, Nation hinterlegt; E mit gestrichenen Werten.
            bool gefunden = false, strich = false;
            for (const Zeile &z : d.abschnitte[1].zeilen)
                if (z.zellen[1] == QStringLiteral("107")) {
                    gefunden = z.stile.value(2).fett && z.stile.value(2).ton == 3 && z.stile.value(6).ton == 3;
                }
            QVERIFY(gefunden);
            for (const Zeile &z : d.abschnitte[5].zeilen)
                for (const Zellstil &s : z.stile)
                    strich = strich || s.durchgestrichen;
            QVERIFY(strich);
            d.druckzeit = QStringLiteral("20.03.2027 21:00");
            const QString datei = ziel.filePath(QStringLiteral("ajs-abweichungen%1.pdf").arg(sp == DruckSprache::Englisch ? QStringLiteral("-en") : QString()));
            Druckstatistik ds;
            QPdfWriter pdf(datei);
            pdf.setResolution(300);
            QCOMPARE(drucke(d, pdf, &ds), 11); // jedes Blatt eine Seite
            QCOMPARE(ds.gekuerzteZahlen, 0);
            QCOMPARE(ds.gekuerzteTexte, 0);
        }
    }

    void nichtVerfuegbarOhneWertungen()
    {
        Veranstaltung v = halbfinale();
        v.turniere[0].runden[0].ajs.wertungen.pop_back();
        QVERIFY(nichtVerfuegbar(v, {Liste::AjsAbweichungen, 0}).contains(QStringLiteral("auswertbar")));
        v.turniere[0].runden.clear();
        QVERIFY(nichtVerfuegbar(v, {Liste::AjsAbweichungen, 0}).contains(QStringLiteral("absoluter Wertung")));
    }

    void skatingEndrunde()
    {
        Veranstaltung v = skating();
        for (const auto &r : platzabweichungen(v, v.turniere[0]).richter)
            QCOMPARE(r.auffaellig, 0);
        setzeNachVorn(v.turniere[0].runden[0], 1, 4); // B setzt Nr. 105 auf Platz 1 statt 5
        v.starter[4].verein.nation = "ger";           // Nation von B
        Platzabweichungen e = platzabweichungen(v, v.turniere[0]);
        QVERIFY(!e.nachLtv && !e.herkunftFehlt);
        QCOMPARE(e.richter.size(), std::size_t(7));
        const auto &b = e.richter[1];
        QCOMPARE(platzpaar(b, 105).differenz, 400);
        QCOMPARE(platzpaar(b, 105).stufe, 3);
        QVERIFY(platzpaar(b, 105).eigeneHerkunft);
        QCOMPARE(platzpaar(b, 101).differenz, -100); // überholt
        QCOMPARE(platzpaar(b, 106).differenz, 0);
        QCOMPARE(b.eigenePaare, 2); // 102 und 105
        QCOMPARE(b.eigeneDifferenz, 150);
        QCOMPARE(b.auffaellig, 1); // die überholten Paare nicht
        QCOMPARE(b.paare[static_cast<std::size_t>(b.groesste)].startnummer, 105);
        for (std::size_t k : {0u, 2u, 6u})
            QCOMPARE(e.richter[k].auffaellig, 0);
        // Lift und Ausfall zählen nicht.
        Runde &r = v.turniere[0].runden[0];
        Liftwertung l;
        l.startnummer = 106;
        l.tanz = "Tango";
        l.wertungsrichterId = 1;
        r.lifts.push_back(l);
        Rundenausfall a;
        a.startnummer = 106;
        a.abTanz = 3;
        r.ausfaelle.push_back(a);
        e = platzabweichungen(v, v.turniere[0]);
        QCOMPARE(e.runden, std::vector<int>{0});
        QVERIFY(platzpaar(e.richter[0], 106).werte[1].lift && !platzpaar(e.richter[0], 106).werte[1].vergleichbar);
        QCOMPARE(platzpaar(e.richter[0], 106).werte[3].platz, 0);
        QCOMPARE(platzpaar(e.richter[0], 106).differenz, 0);
        // DTV-Turnier: Landesverband statt Nation.
        Veranstaltung dtv = skating();
        dtv.turniere[0].turnierform = "OT";
        dtv.wertungsrichter[0].verein.ltv = dtv.starter[2].verein.ltv = "TBW";
        e = platzabweichungen(dtv, dtv.turniere[0]);
        QVERIFY(e.nachLtv && e.herkunftFehlt && platzpaar(e.richter[0], 103).eigeneHerkunft);
        QCOMPARE(e.richter[0].eigenePaare, 1);
        // Unvollständig: kein Bericht. AJS-Finale: gehört in den anderen.
        dtv.turniere[0].runden[0].wertungen[0][0][0] = 0;
        QVERIFY(nichtVerfuegbar(dtv, {Liste::Platzabweichungen, 0}).contains(QStringLiteral("auswertbar")));
        QVERIFY(nichtVerfuegbar(beispiel(), {Liste::Platzabweichungen, 0}).contains(QStringLiteral("Endrunde mit Plätzen")));
    }

    // Mit WR-Gruppen (Formation) zählen nur die Plätze der eigenen Gruppe.
    void skatingWrGruppen()
    {
        Veranstaltung v = skating();
        Runde &r = v.turniere[0].runden[0];
        for (auto &tanz : r.wertungen) // D–G vertauschen 101 und 102, A–C nicht
            for (std::size_t wr = 3; wr < 7; ++wr)
                std::swap(tanz[0][wr], tanz[1][wr]);
        QCOMPARE(platzpaar(platzabweichungen(v, v.turniere[0]).richter[0], 101).differenz, 100);
        Wrgruppe abc, defg;
        abc.wertungsrichterIds = {1, 2, 3};
        defg.wertungsrichterIds = {4, 5, 6, 7};
        r.wrGruppen = {abc, defg};
        const Platzabweichungen e = platzabweichungen(v, v.turniere[0]);
        for (const auto &richter : e.richter) {
            QVERIFY(platzpaar(richter, 101).vergleichbar);
            QCOMPARE(platzpaar(richter, 101).differenz, 0);
        }
    }

    void skatingBericht()
    {
        Veranstaltung v = skating();
        Runde &r = v.turniere[0].runden[0];
        setzeNachVorn(r, 1, 4);
        std::swap(r.wertungen[0][2][3], r.wertungen[0][3][3]);
        std::swap(r.wertungen[2][0][5], r.wertungen[2][1][5]);
        setzeNachVorn(r, 4, 3, 2);
        v.starter[4].verein.nation = "GER";
        for (std::size_t i = 0; i < v.starter.size(); ++i)
            v.starter[i].verein.ltv = i % 3 ? "HTV" : "TBW";
        for (std::size_t i = 0; i < v.wertungsrichter.size(); ++i)
            v.wertungsrichter[i].verein.ltv = i == 1 ? "HTV" : i == 4 ? "TBW" : "LTVB";
        const QString ordner = qEnvironmentVariable("TZ_DRUCK_BEISPIEL");
        QTemporaryDir tmp;
        QDir ziel(ordner.isEmpty() ? tmp.path() : ordner);
        ziel.mkpath(QStringLiteral("druck-beispiele"));
        ziel.cd(QStringLiteral("druck-beispiele"));
        for (const char *form : {"WDSF Open", "OT"})
            for (DruckSprache sp : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
                v.turniere[0].turnierform = form;
                leereFehlendeDruckuebersetzungen();
                Druckauftrag a{Liste::Platzabweichungen, 0};
                a.sprache = sp;
                const Dokument d = erzeuge(v, a);
                QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
                QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(u'|')));
                QCOMPARE(d.abschnitte.size(), 8);
                for (const Abschnitt &x : d.abschnitte) {
                    int n = 0;
                    for (const auto &g : x.spaltengruppen)
                        n += g.second;
                    QCOMPARE(n, static_cast<int>(x.spalten.size()));
                    for (const Zeile &z : x.zeilen)
                        QCOMPARE(z.zellen.size(), x.spalten.size());
                }
                QVERIFY(!allesAus(d).contains(QStringLiteral("anipul")));
                Druckstatistik ds;
                QPdfWriter pdf(ziel.filePath(QStringLiteral("platzabweichungen-%1-%2.pdf")
                                                 .arg(form == std::string("OT") ? QStringLiteral("dtv") : QStringLiteral("wdsf"),
                                                      sp == DruckSprache::Englisch ? QStringLiteral("en") : QStringLiteral("de"))));
                pdf.setResolution(300);
                QVERIFY(drucke(d, pdf, &ds) > 1);
                QCOMPARE(ds.gekuerzteZahlen + ds.gekuerzteTexte, 0);
            }
    }

    // Vertraulich: weder im Unterlagenpaket noch im HTML-Export, auch nicht für
    // andere Listen erreichbar.
    void vertraulich()
    {
        const Veranstaltung v = beispiel();
        for (const Dokument &d : unterlagenpaket(v, 0))
            QVERIFY(d.kennung != QStringLiteral("ajs-abweichungen"));
        for (const Dokument &d : unterlagenpaket(skating(), 0))
            QVERIFY(d.kennung != QStringLiteral("platzabweichungen"));
        QTemporaryDir dir;
        const HtmlExportErgebnis e = exportiereHtml(v, dir.path(), {});
        QVERIFY2(e.ok, qPrintable(e.fehler.join(u' ')));
        QDirIterator it(dir.path(), QDir::Files, QDirIterator::Subdirectories);
        int dateien = 0;
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            ++dateien;
            const QByteArray inhalt = f.readAll();
            QVERIFY(!inhalt.contains("abweichung") && !inhalt.contains("Wertungsabweichung") && !inhalt.contains("Bereinigt"));
        }
        QVERIFY(dateien > 0);
    }
};

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
#ifndef Q_OS_WIN
        qputenv("QT_QPA_PLATFORM", "offscreen");
#endif
    QGuiApplication app(argc, argv);
    TstAjsAbweichung test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_ajsabweichung.moc"
