// Regel-Engine Schritt 5 (Entwurf 2.8, 5.2): Auswertung des Ablaufgraphen.
//
// - Einzel: impliziter Ablauf „einzel“ (Schema 1) als reiner Graph und über
//   das Turnier (legeErsteRundeAn/legeNaechsteRundeAn setzen Runde::phase …).
// - Synthetischer Ablauf mit nur hier angemeldeten Bausteinen:
//   Vorrunde → Mehrheitsauswahl → Großes/Kleines Finale (Ausgänge, Felder
//   gewaehlte/uebrige, Platzbereiche mit anschliessendAn).
// - Entscheidungsknoten (Optionen, Wahl, ungültige Wahl).
// - Sperre: Abläufe, die nicht startbar sind, beginnen nicht.
// - Beispielrechnungen aus Schema-2-Dateien (einzel-dtv.json).
// Die Gleichheit der Einzel-Ergebnisse belegt tst_vergleichslauf (bytegleich).
#include "kern/engine.h"
#include "kern/phasenstand.h"
#include "kern/qualifikation.h"
#include "kern/verfahren.h"
#include "testregelwerk.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

#include <functional>
#include <memory>
#include <QJsonObject>
#include <QtTest>

using namespace tz;

namespace {

const QString kSchema2 = QStringLiteral(TZ_TESTDATEN "/regelwerke/schema2");

QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("nicht lesbar: %s", qPrintable(pfad));
    return f.readAll();
}

Ziel ziel(const std::string &phase, const std::string &feld)
{
    Ziel z;
    z.ziel = phase;
    z.feld = feld;
    return z;
}

// Übergang mit Bedingung „ausgang“ (nie leer: ein leerer Ausgang ist in der
// Datei ein Ladefehler, Review-Fund 7) bzw. „sonst“.
Uebergang wenn(const std::string &ausgang, std::vector<Ziel> ziele)
{
    Uebergang u;
    u.wenn.ausgang = ausgang;
    u.ziele = std::move(ziele);
    return u;
}

Uebergang sonstZu(std::vector<Ziel> ziele)
{
    Uebergang u;
    u.wenn.sonst = true;
    u.ziele = std::move(ziele);
    return u;
}

Phase phase(const std::string &id, Phasentyp typ)
{
    Phase p;
    p.id = id;
    p.name = id;
    p.typ = typ;
    return p;
}

// Auswahlbaustein nur im Test: die erste Hälfte (aufgerundet) gewählt, Rest übrig.
Auswahl mehrheit(const Auswahllage &l)
{
    Auswahl w;
    const Runde &r = l.turnier->runden[static_cast<std::size_t>(l.runde)];
    const std::size_t h = (r.startnummern.size() + 1) / 2;
    w.gewaehlte.assign(r.startnummern.begin(), r.startnummern.begin() + static_cast<long>(h));
    w.uebrige.assign(r.startnummern.begin() + static_cast<long>(h), r.startnummern.end());
    w.ausgang = r.startnummern.size() >= 4 ? "finale" : "klein";
    return w;
}

void meldeTestbausteineAn()
{
    static const bool einmal = [] {
        Bausteinbeschreibung b;
        b.kennung = "test-mehrheit@1";
        b.facette = Facette::Auswahl;
        b.umgesetzt = true;
        b.herkunft = "tst_engine";
        b.ausgaenge = {"finale", "klein"};
        meldeBausteinAn(b, Auswahlbaustein{b.kennung, mehrheit});
        return true;
    }();
    Q_UNUSED(einmal);
}

// Vorrunde → (Ausgang finale) Großes Finale mit den Gewählten + Kleines Finale
// mit den Übrigen, anschließend an das Große.
Ablaufdefinition finalAblauf()
{
    Ablaufdefinition a;
    a.name = "test-finale";
    Phase v = phase("vorrunde", Phasentyp::Auswahl);
    Bausteinbezug aus;
    aus.kennung = "test-mehrheit@1";
    v.auswahl = aus;
    v.weiter.push_back(wenn("finale", {ziel("gross", "gewaehlte"), ziel("klein", "uebrige")}));
    v.weiter.push_back(sonstZu({ziel("klein", "alle")}));
    Phase g = phase("gross", Phasentyp::Platzierung);
    g.plaetzeAb = 1;
    Phase k = phase("klein", Phasentyp::Platzierung);
    k.anschliessendAn = "gross";
    a.phasen = {v, g, k};
    a.start.push_back(sonstZu({ziel("vorrunde", "alle")}));
    // Stichrunden wie der Kern sie nach regeln.verfahren.stichrunde rechnet
    // (sonst sperrt nichtAusfuehrbar, Review-Fund 1).
    Stichrundenregel s1, s2;
    s1.zweck = "platzEins";
    s1.baustein.kennung = "stichrunde-skating@1";
    s1.baustein.durch = "gleichstandPlatzEins";
    s2.zweck = "meisterschaft";
    s2.baustein.kennung = "stichrunde-skating@1";
    a.stichrunde = {s1, s2};
    a.startbar = true;
    return a;
}

Turnier turnierMit(int paare)
{
    Turnier t;
    t.id = 1;
    t.taenze = {"LW"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    for (int i = 1; i <= paare; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        t.meldungen.push_back(m);
    }
    return t;
}

} // namespace

class TstEngine : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(meldeTestRegelwerkeAn());
        meldeTestbausteineAn();
    }

    // Schritt 8: Ersetzung ganzer Wörter in festen Texten (mitStarterbezeichnung).
    void starterbezeichnungErsetztGanzeWoerter()
    {
        const Starterbezeichnung standard;
        QVERIFY(standard.standard());
        const std::string satz = "Das Paar tanzt; 3 Paare, Tanzpaare, des Paares, mit Paaren, ein paar Couples.";
        QCOMPARE(mitStarterbezeichnung(satz, standard, false), satz);
        QCOMPARE(mitStarterbezeichnung(satz, standard, true), satz);

        Starterbezeichnung f;
        f.einzahl = "Formation";
        f.mehrzahl = "Formationen";
        f.einzahlEnglisch = "formation";
        f.mehrzahlEnglisch = "formations";
        QVERIFY(!f.standard());
        QCOMPARE(mitStarterbezeichnung("Paar", f, false), std::string("Formation"));
        QCOMPARE(mitStarterbezeichnung("%1 Paare gemeldet", f, false), std::string("%1 Formationen gemeldet"));
        QCOMPARE(mitStarterbezeichnung("des Paares", f, false), std::string("des Formation"));
        QCOMPARE(mitStarterbezeichnung("von 8 Paaren", f, false), std::string("von 8 Formationen"));
        // Teile zusammengesetzter Wörter und „paar“ klein bleiben.
        QCOMPARE(mitStarterbezeichnung("Tanzpaar, Sternchenpaare, Paarlauf, ein paar", f, false),
                 std::string("Tanzpaar, Sternchenpaare, Paarlauf, ein paar"));
        QCOMPARE(mitStarterbezeichnung("Paar / Verein", f, false), std::string("Formation / Verein"));
        // Umlaut am Wortrand gehört zum Wort (UTF-8).
        QCOMPARE(mitStarterbezeichnung("Paarä Paar", f, false), std::string("Paarä Formation"));
        // Englisch: Groß-/Kleinschreibung wie im Text; deutsch ohne Englisch unverändert.
        QCOMPARE(mitStarterbezeichnung("Couple / Club, 5 couples, Couples, couple's", f, true),
                 std::string("Formation / Club, 5 formations, Formations, formation's"));
        QCOMPARE(mitStarterbezeichnung("5 couples", f, false), std::string("5 couples"));
        // Ohne englische Angabe gilt das deutsche Wort.
        Starterbezeichnung m;
        m.einzahl = "Mannschaft";
        m.mehrzahl = "Mannschaften";
        QCOMPARE(mitStarterbezeichnung("Couples: 4 couples", m, true), std::string("Mannschaften: 4 Mannschaften"));
    }

    // Impliziter Ablauf „einzel“ als reiner Graph.
    void einzelGraph()
    {
        const Ablaufdaten d = impliziteAblaufdaten(tso("2027"));
        const Ablaufdefinition *a = d.ablaufdefinition("einzel");
        QVERIFY(a);
        Graphlage l;
        l.starter = 20;
        l.ausgang = "vorrunde";
        Engineschritt s = ersterSchritt(*a, l);
        QCOMPARE(s.art, Schrittart::Phase);
        QCOMPARE(s.ziele.size(), std::size_t(1));
        QCOMPARE(s.ziele[0].phase, std::string("vorrunde"));
        QCOMPARE(s.ziele[0].feld, std::string("alle"));
        l.ausgang = "endrunde";
        l.starter = 6;
        s = ersterSchritt(*a, l);
        QCOMPARE(s.ziele[0].phase, std::string("endrunde"));
        QCOMPARE(s.ziele[0].platzVon, 1);
        QCOMPARE(s.ziele[0].platzBis, 6);

        // Vorrunde: Ausgänge des Schnitts.
        Graphlage v;
        v.starter = 20;
        v.ausgang = "zwischenrunde";
        v.gewaehlt = 12;
        v.uebrige = 8;
        s = naechsterSchritt(*a, "vorrunde", v);
        QCOMPARE(s.art, Schrittart::Phase);
        QCOMPARE(s.ziele[0].phase, std::string("zwischenrunde"));
        QCOMPARE(s.ziele[0].feld, std::string("gewaehlte"));
        QVERIFY(!s.abweichung);
        v.ausgang = "endrunde";
        v.gewaehlt = 6;
        s = naechsterSchritt(*a, "vorrunde", v);
        QCOMPARE(s.ziele[0].phase, std::string("endrunde"));
        QCOMPARE(s.ziele[0].platzVon, 1);
        QCOMPARE(s.ziele[0].platzBis, 6);
        // Wahl der Turnierleitung gegen den Vorschlag: Endrunde statt Zwischenrunde.
        v.ausgang = "zwischenrunde";
        v.wunsch = Phasentyp::Platzierung;
        s = naechsterSchritt(*a, "vorrunde", v);
        QCOMPARE(s.ziele[0].phase, std::string("endrunde"));
        QVERIFY(s.abweichung);
        // Ohne Einstufung: Entscheidung der Turnierleitung.
        v.wunsch.reset();
        v.ausgang = "entscheidung";
        s = naechsterSchritt(*a, "vorrunde", v);
        QCOMPARE(s.art, Schrittart::Entscheidung);
        QVERIFY(s.begruendungPflicht);
        // Endrunde: Ende.
        QCOMPARE(naechsterSchritt(*a, "endrunde", v).art, Schrittart::Ende);
        QCOMPARE(naechsterSchritt(*a, "gibtsnicht", v).art, Schrittart::Fehler);
    }

    // Einzel über das Turnier: die Runden tragen die Phase aus dem Ablauf,
    // gleich der Ableitung aus Rundenart und Lage.
    void einzelTurnierSetztPhase()
    {
        const Regelwerk &r = tso("2027");
        Turnier t = turnierMit(14);
        std::string fehler;
        QVERIFY(legeErsteRundeAn(t, false, r, &fehler));
        QCOMPARE(t.runden.size(), std::size_t(1));
        const Runde &v = t.runden[0];
        QCOMPARE(v.phase, std::string("vorrunde"));
        QVERIFY(v.phasentyp && *v.phasentyp == Phasentyp::Auswahl);
        QCOMPARE(v.feldAus.runde, -1);
        Turnier ohne = t;
        ohne.runden[0].phase.clear();
        ohne.runden[0].phasentyp.reset();
        QCOMPARE(phaseDerRunde(ohne, 0), v.phase);
        QCOMPARE(phasentypDerRunde(ohne.runden[0]), *v.phasentyp);

        Turnier klein = turnierMit(5);
        QVERIFY(legeErsteRundeAn(klein, false, r, &fehler));
        QCOMPARE(klein.runden[0].phase, std::string("endrunde"));
        QCOMPARE(klein.runden[0].plaetze.ab, 1);
    }

    // Zufallsturniere (DTV 2026/2027, WDSF) über die Kernfunktionen: nach jeder
    // neuen Runde sind Phase und Phasentyp gleich der Ableitung einer Kopie ohne
    // Phasenfelder, das Feld der Engine ist das Feld der Folgerunde, und
    // weitergekommene/Gesamtergebnis rechnen mit und ohne Phasenfelder gleich.
    void zufallsturniereGleichDerAbleitung()
    {
        std::vector<const Regelwerk *> rw{&tso("2026"), &tso("2027")};
        for (const Regelwerk *x : angemeldeteRegelwerke())
            if (x->verband == "WDSF")
                rw.push_back(x);
        int runden = 0;
        for (const Regelwerk *r : rw)
            for (unsigned seed = 1; seed <= 25; ++seed) {
                unsigned z = seed * 2654435761u;
                auto zufall = [&z](int n) {
                    z = z * 1103515245u + 12345u;
                    return static_cast<int>((z >> 16) % static_cast<unsigned>(n));
                };
                Turnier t = turnierMit(2 + zufall(60));
                std::string fehler;
                if (!legeErsteRundeAn(t, false, *r, &fehler))
                    continue;
                auto pruefe = [&](const char *wo) {
                    Turnier ohne = t;
                    for (Runde &x : ohne.runden) {
                        x.phase.clear();
                        x.phasentyp.reset();
                        x.plaetze = {};
                        x.feldAus = {};
                    }
                    for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
                        const QByteArray m = QByteArray(wo) + " seed " + QByteArray::number(seed) + " Runde " + QByteArray::number(i);
                        QVERIFY2(phaseDerRunde(t, i) == phaseDerRunde(ohne, i), m.constData());
                        QVERIFY2(phasentypDerRunde(t.runden[static_cast<std::size_t>(i)])
                                     == phasentypDerRunde(ohne.runden[static_cast<std::size_t>(i)]),
                                 m.constData());
                        QVERIFY2(weitergekommene(t, i) == weitergekommene(ohne, i), m.constData());
                    }
                    const Gesamtergebnis a = gesamtergebnisImTurnier(t, *r), b = gesamtergebnisImTurnier(ohne, *r);
                    QCOMPARE(a.zeilen.size(), b.zeilen.size());
                    for (std::size_t i = 0; i < a.zeilen.size(); ++i) {
                        QCOMPARE(a.zeilen[i].startnummer, b.zeilen[i].startnummer);
                        QCOMPARE(a.zeilen[i].platz.von, b.zeilen[i].platz.von);
                        QCOMPARE(a.zeilen[i].platz.bis, b.zeilen[i].platz.bis);
                    }
                };
                pruefe("erste Runde");
                for (int ri = 0; ri < 6; ++ri) {
                    Runde &rd = t.runden[static_cast<std::size_t>(ri)];
                    if (erfassungsart(rd) != Erfassungsart::Kreuze || phasentypDerRunde(rd) == Phasentyp::Platzierung)
                        break;
                    // Je WR zufällige Kreuze in der Zahl der Kreuzvorgabe.
                    const int n = static_cast<int>(rd.startnummern.size());
                    const int k = std::max(1, std::min(rd.zuQualifizieren, n));
                    for (auto &tanz : rd.wertungen)
                        for (std::size_t w = 0; w < t.wertungsrichterIds.size(); ++w) {
                            std::vector<int> idx(static_cast<std::size_t>(n));
                            for (int i = 0; i < n; ++i)
                                idx[static_cast<std::size_t>(i)] = i;
                            for (int i = n - 1; i > 0; --i)
                                std::swap(idx[static_cast<std::size_t>(i)], idx[static_cast<std::size_t>(zufall(i + 1))]);
                            for (int i = 0; i < n; ++i)
                                tanz[static_cast<std::size_t>(idx[static_cast<std::size_t>(i)])][w] = i < k ? 1 : 0;
                        }
                    rd.erfassteZettel = t.wertungsrichterIds;
                    rd.zettelstandBekannt = true;
                    int anzahl = n;
                    if (phasentypDerRunde(rd) != Phasentyp::Sichtung) {
                        const Schnittanalyse an = schnittanalyse(t, ri, *r);
                        if (an.vorschlag < 0)
                            break;
                        anzahl = an.optionen[static_cast<std::size_t>(an.vorschlag)].paare;
                    }
                    const Rundenart art = phasentypDerRunde(rd) == Phasentyp::Sichtung ? Rundenart::Endrunde
                                                                                       : zielFuerSchnitt(t, ri, anzahl, *r);
                    Schrittanfrage q;
                    q.runde = ri;
                    q.paare = anzahl;
                    q.wunsch = phasentypDerArt(art);
                    const Engineschritt s = naechsterSchritt(t, *r, q);
                    QCOMPARE(s.art, Schrittart::Phase);
                    if (s.ziele.front().feld == "gewaehlte")
                        QCOMPARE(s.ziele.front().starter, feldDerFolgerunde(t, ri, anzahl, *r));
                    if (!legeNaechsteRundeAn(t, ri, anzahl, art, *r, &fehler))
                        break;
                    ++runden;
                    QCOMPARE(t.runden.back().feldAus.runde, ri);
                    pruefe("Folgerunde");
                }
            }
        QVERIFY2(runden > 50, QByteArray::number(runden).constData());
    }

    // Schnappschuss neuer Runden (abgeleitet = false) und Rücknahme: wieder
    // offene Runde bzw. geändertes Starterfeld → Phase und Schnappschuss leer.
    void schnappschussUndRuecknahme()
    {
        const Regelwerk &r = tso("2027");
        Turnier t = turnierMit(14);
        std::string fehler;
        QVERIFY(legeErsteRundeAn(t, false, r, &fehler));
        QVERIFY(!t.runden[0].schnappschuss.leer());
        QVERIFY(!t.runden[0].schnappschuss.abgeleitet);
        QCOMPARE(t.runden[0].schnappschuss.ablauf, std::string("einzel"));
        Runde &v = t.runden[0];
        const int k = v.zuQualifizieren;
        QVERIFY(k >= 2);
        for (auto &tanz : v.wertungen)
            for (std::size_t s = 0; s < tanz.size(); ++s)
                for (auto &x : tanz[s])
                    x = static_cast<int>(s) < k ? 1 : 0;
        v.erfassteZettel = t.wertungsrichterIds;
        v.zettelstandBekannt = true;
        const Rundenart art = zielFuerSchnitt(t, 0, k, r);
        QVERIFY2(legeNaechsteRundeAn(t, 0, k, art, r, &fehler), fehler.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        QCOMPARE(t.runden[0].phase, std::string("vorrunde")); // nichts gelöscht: bleibt
        QVERIFY(!t.runden[1].phase.empty());
        QVERIFY(!t.runden[1].schnappschuss.leer());
        QVERIFY(!t.runden[1].schnappschuss.abgeleitet);
        QCOMPARE(t.runden[1].feldAus.runde, 0);
        // Erneut aus Runde 1 anlegen: Runde 2 fällt weg, Runde 1 ist wieder offen.
        QVERIFY2(legeNaechsteRundeAn(t, 0, k, art, r, &fehler), fehler.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        QVERIFY(t.runden[0].phase.empty());
        QVERIFY(!t.runden[0].phasentyp);
        QVERIFY(t.runden[0].schnappschuss.leer());
        QCOMPARE(phaseDerRunde(t, 0), std::string("vorrunde"));
        QVERIFY(!t.runden[1].schnappschuss.leer());
        // Starterfeld der offenen Runde geändert: neu ableiten.
        std::vector<int> feld = t.runden[1].startnummern;
        feld.pop_back();
        rueckeNach(t, 1, feld);
        QVERIFY(t.runden[1].phase.empty());
        QVERIFY(t.runden[1].schnappschuss.leer());
        // Rücknahme direkt.
        Runde x;
        x.phase = "endrunde";
        x.phasentyp = Phasentyp::Platzierung;
        x.schnappschuss.ablauf = "einzel";
        x.plaetze.ab = 1;
        gibPhaseFrei(x);
        QVERIFY(x.phase.empty() && !x.phasentyp && x.schnappschuss.leer());
        QCOMPARE(x.plaetze.ab, 1);
    }

    // Synthetischer Ablauf: zwei Platzierungsphasen nebeneinander.
    void grossesUndKleinesFinale()
    {
        const Ablaufdefinition a = finalAblauf();
        Graphlage l;
        l.starter = 7;
        l.ausgang = "finale";
        l.gewaehlt = 4;
        l.uebrige = 3;
        const Engineschritt s = naechsterSchritt(a, "vorrunde", l);
        QCOMPARE(s.art, Schrittart::Phase);
        QCOMPARE(s.ziele.size(), std::size_t(2));
        QCOMPARE(s.ziele[0].phase, std::string("gross"));
        QCOMPARE(s.ziele[0].feld, std::string("gewaehlte"));
        QCOMPARE(s.ziele[0].platzVon, 1);
        QCOMPARE(s.ziele[0].platzBis, 4);
        QCOMPARE(s.ziele[1].phase, std::string("klein"));
        QCOMPARE(s.ziele[1].feld, std::string("uebrige"));
        QCOMPARE(s.ziele[1].platzVon, 5);
        QCOMPARE(s.ziele[1].platzBis, 7);
        QCOMPARE(s.ziele[1].plaetze.anschliessendAn, std::string("gross"));
        // Anderer Ausgang: nur das Kleine Finale mit allen.
        l.ausgang = "klein";
        const Engineschritt k = naechsterSchritt(a, "vorrunde", l);
        QCOMPARE(k.ziele.size(), std::size_t(1));
        QCOMPARE(k.ziele[0].phase, std::string("klein"));
        QCOMPARE(k.ziele[0].feld, std::string("alle"));
    }

    // Über das Turnier: der Auswahlbaustein liefert Ausgang und Felder.
    void auswahlbausteinImTurnier()
    {
        Regelwerk r = tso("2027");
        Ablaufdaten d;
        d.ablaeufe.push_back(finalAblauf());
        // Für den geführten Ablauf eine Zielphase je Übergang.
        d.ablaeufe[0].phasen[0].weiter = {wenn("finale", {ziel("gross", "gewaehlte")}), sonstZu({ziel("klein", "uebrige")})};
        Artablauf art;
        art.art = "Test";
        art.ablauf = "test-finale";
        art.startbar = true;
        d.arten.push_back(art);
        r.ablaeufe = d;
        Turnier t = turnierMit(7);
        Runde v;
        v.phase = "vorrunde";
        v.phasentyp = Phasentyp::Auswahl;
        v.startnummern = {1, 2, 3, 4, 5, 6, 7};
        t.runden.push_back(v);
        QCOMPARE(ablaufsperre(t, r), std::string());
        Schrittanfrage q;
        q.runde = 0;
        const Engineschritt s = naechsterSchritt(t, r, q);
        QCOMPARE(s.art, Schrittart::Phase);
        QCOMPARE(s.ausgang, std::string("finale"));
        QCOMPARE(s.ziele[0].phase, std::string("gross"));
        QCOMPARE(s.ziele[0].starter, (std::vector<int>{1, 2, 3, 4}));
        QCOMPARE(s.ziele[0].platzVon, 1);
        QCOMPARE(s.ziele[0].platzBis, 4);
        Runde neu;
        setzePhase(neu, s.ziele[0], 0);
        QCOMPARE(neu.phase, std::string("gross"));
        QCOMPARE(neu.feldAus.runde, 0);
        QCOMPARE(neu.feldAus.liste, Feldliste::Gewaehlte);
        QCOMPARE(neu.plaetze.ab, 1);
        // Drei Starter: Ausgang „klein“, Feld „uebrige“ aus dem Baustein.
        Turnier t3 = turnierMit(3);
        v.startnummern = {1, 2, 3};
        t3.runden.push_back(v);
        const Engineschritt k = naechsterSchritt(t3, r, q);
        QCOMPARE(k.art, Schrittart::Phase);
        QCOMPARE(k.ausgang, std::string("klein"));
        QCOMPARE(k.ziele[0].phase, std::string("klein"));
        QCOMPARE(k.ziele[0].starter, (std::vector<int>{3}));
        setzePhase(neu, k.ziele[0], 0);
        QCOMPARE(neu.feldAus.liste, Feldliste::Uebrige);
        QCOMPARE(neu.plaetze.anschliessendAn, std::string("gross"));
        // Parallele Zielphasen: beide Finals kommen aus demselben Schritt.
        r.ablaeufe.ablaeufe[0] = finalAblauf();
        const std::string sperre = ablaufsperre(t, r);
        QVERIFY2(sperre.empty(), sperre.c_str());
        const Engineschritt beide = naechsterSchritt(t, r, q);
        QCOMPARE(beide.art, Schrittart::Phase);
        QCOMPARE(beide.ziele.size(), std::size_t(2));
    }

    void entscheidungsknoten()
    {
        Ablaufdefinition a;
        a.name = "test-entscheidung";
        Phase v = phase("vorrunde", Phasentyp::Auswahl);
        Uebergang u;
        u.wenn.sonst = true;
        Ziel e;
        e.ziel = kZielEntscheidung;
        e.durch = "turnierleitung";
        e.optionen = {"zwischenrunde", "endrunde"};
        e.begruendungPflicht = true;
        u.ziele.push_back(e);
        v.weiter.push_back(u);
        Phase z = phase("zwischenrunde", Phasentyp::Auswahl);
        z.weiter.push_back(sonstZu({ziel("endrunde", "gewaehlte")}));
        Phase er = phase("endrunde", Phasentyp::Platzierung);
        er.plaetzeAb = 1;
        a.phasen = {v, z, er};
        Graphlage l;
        l.starter = 10;
        l.gewaehlt = 6;
        Engineschritt s = naechsterSchritt(a, "vorrunde", l);
        QCOMPARE(s.art, Schrittart::Entscheidung);
        QCOMPARE(s.durch, std::string("turnierleitung"));
        QCOMPARE(s.optionen, (std::vector<std::string>{"zwischenrunde", "endrunde"}));
        QVERIFY(s.begruendungPflicht);
        l.option = "endrunde";
        s = naechsterSchritt(a, "vorrunde", l);
        QCOMPARE(s.art, Schrittart::Phase);
        QCOMPARE(s.ziele[0].phase, std::string("endrunde"));
        QCOMPARE(s.ziele[0].feld, std::string("gewaehlte"));
        QCOMPARE(s.ziele[0].platzBis, 6);
        l.option = "sichtung";
        QCOMPARE(naechsterSchritt(a, "vorrunde", l).art, Schrittart::Fehler);
        // Wunsch statt Option: die passende Option wird gewählt.
        l.option.clear();
        l.wunsch = Phasentyp::Auswahl;
        s = naechsterSchritt(a, "vorrunde", l);
        QCOMPARE(s.ziele[0].phase, std::string("zwischenrunde"));
        QVERIFY(s.abweichung);
    }

    void wiederholbarHoechstens()
    {
        Ablaufdefinition a;
        a.name = "test-wdh";
        Phase z = phase("zwischenrunde", Phasentyp::Auswahl);
        z.wiederholbar = true;
        z.hoechstens = 2;
        z.weiter.push_back(sonstZu({ziel("zwischenrunde", "gewaehlte")}));
        a.phasen = {z};
        Graphlage l;
        l.getanzt = {{"zwischenrunde", 1}};
        QCOMPARE(naechsterSchritt(a, "zwischenrunde", l).art, Schrittart::Phase);
        l.getanzt = {{"zwischenrunde", 2}};
        QCOMPARE(naechsterSchritt(a, "zwischenrunde", l).art, Schrittart::Fehler);
    }

    // Formation (Schema 2, nicht startbar): kein Beginn, kein Rückfall auf Einzel.
    void sperreNichtStartbar()
    {
        Regelwerk r;
        QString f;
        QVERIFY2(ladeRegelwerk(lies(kSchema2 + QStringLiteral("/formation-dtv.json")), r, &f), qPrintable(f));
        Turnier t = turnierMit(8);
        t.wettbewerbsart = "Formation";
        const std::string sperre = ablaufsperre(t, r);
        QVERIFY(!sperre.empty());
        std::string fehler;
        QVERIFY(!legeErsteRundeAn(t, false, r, &fehler));
        QCOMPARE(fehler, sperre);
        QVERIFY(t.runden.empty());
        // Unbekannte Art in Schema 2: ebenfalls gesperrt.
        t.wettbewerbsart = "Gibtsnicht";
        QVERIFY(ablaufsperre(t, r).find("Gibtsnicht") != std::string::npos);
    }

    // Entscheidung der Turnierleitung (Schritt 8): Schema-2-Ablauf, dessen
    // Vorrunde immer eine Entscheidung zwischen Zwischen- und Endrunde verlangt
    // (entscheidung@1). Keine stille Wahl, Pflichtbegründung, Vermerk.
    static QByteArray mitEntscheidung()
    {
        QJsonObject o = QJsonDocument::fromJson(lies(kSchema2 + QStringLiteral("/einzel-dtv.json"))).object();
        QJsonObject bs = o["bausteine"].toObject();
        QJsonArray erf = bs["erfordert"].toArray();
        erf.append(QStringLiteral("entscheidung@1"));
        bs["erfordert"] = erf;
        o["bausteine"] = bs;
        QJsonObject ab = o["ablaeufe"].toObject();
        QJsonObject ein = ab["einzel"].toObject();
        QJsonArray ph = ein["phasen"].toArray();
        for (qsizetype i = 0; i < ph.size(); ++i) {
            QJsonObject p = ph[i].toObject();
            if (p["id"].toString() != QStringLiteral("vorrunde"))
                continue;
            p["auswahl"] = QJsonObject{{"baustein", "entscheidung@1"}};
            p["weiter"] = QJsonArray{QJsonObject{
                {"sonst", true},
                {"ziele", QJsonArray{QJsonObject{{"ziel", "entscheidung"},
                                                 {"durch", "turnierleiter"},
                                                 {"optionen", QJsonArray{"zwischenrunde", "endrunde"}},
                                                 {"begruendungPflicht", true}}}}}};
            ph[i] = p;
        }
        ein["phasen"] = ph;
        ab["einzel"] = ein;
        o["ablaeufe"] = ab;
        QJsonArray bsp = o["beispiele"].toArray();
        QJsonObject b0 = bsp[0].toObject();
        QJsonArray rn = b0["runden"].toArray();
        QJsonObject r0 = rn[0].toObject();
        r0["entscheidung"] = QStringLiteral("endrunde");
        rn[0] = r0;
        b0["runden"] = rn;
        bsp[0] = b0;
        o["beispiele"] = bsp;
        return QJsonDocument(o).toJson();
    }

    void entscheidungDerTurnierleitung()
    {
        Regelwerk r;
        QString f;
        QVERIFY2(ladeRegelwerk(mitEntscheidung(), r, &f), qPrintable(f)); // Beispiel mit Entscheidung läuft
        Turnier t = turnierMit(8);
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, r, &fehler), fehler.c_str());
        QCOMPARE(t.runden[0].phase, std::string("vorrunde"));
        Runde &v = t.runden[0];
        for (auto &tanz : v.wertungen)
            for (std::size_t s = 0; s < tanz.size(); ++s)
                for (auto &x : tanz[s])
                    x = s < 6 ? 1 : 0;
        v.erfassteZettel = t.wertungsrichterIds;
        v.zettelstandBekannt = true;
        const Ablaufentscheidung e = offeneEntscheidung(t, 0, 6, r);
        QVERIFY(e.noetig);
        QCOMPARE(e.durch, std::string("turnierleiter"));
        QVERIFY(e.begruendungPflicht);
        QCOMPARE(e.optionen.size(), std::size_t(2));
        QCOMPARE(e.optionen[1].first, std::string("endrunde"));
        QCOMPARE(e.optionen[1].second, std::string("Endrunde"));
        // Keine stille Wahl über den gewöhnlichen Weg.
        QVERIFY(!legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde, r, &fehler));
        QVERIFY2(fehler.find("Entscheidung") != std::string::npos, fehler.c_str());
        QCOMPARE(t.runden.size(), std::size_t(1));
        QVERIFY(!legeNaechsteRundeNachEntscheidungAn(t, 0, 6, "endrunde", "  ", "12:00", r, &fehler));
        QVERIFY(!legeNaechsteRundeNachEntscheidungAn(t, 0, 6, "sichtung", "x", "12:00", r, &fehler));
        QVERIFY2(legeNaechsteRundeNachEntscheidungAn(t, 0, 6, "endrunde", "Sechs Paare deutlich vorn", "12:00", r, &fehler),
                 fehler.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        QCOMPARE(t.runden[1].phase, std::string("endrunde"));
        QVERIFY(istPlatzierungsrunde(t.runden[1]));
        QVERIFY(!t.ablauf.vermerke.empty());
        const Vermerk &m = t.ablauf.vermerke.back();
        QCOMPARE(m.art, std::string("Entscheidung"));
        QVERIFY2(m.text.find("Endrunde gewählt") != std::string::npos, m.text.c_str());
        QVERIFY2(m.text.find("Sechs Paare deutlich vorn") != std::string::npos, m.text.c_str());
        // Erneut in den Schritt Qualifikation: gleiches Feld, keine neue Rückfrage.
        QVERIFY(!folgerundeWeichtAb(t, 0, 6, r));
        const Rundenart z = zielFuerSchnitt(t, 0, 6, r);
        QVERIFY(z == Rundenart::Endrunde || z == Rundenart::Zwischenrunde);
        const std::size_t vermerkeVorher = t.ablauf.vermerke.size();
        QVERIFY(!legeNaechsteRundeAn(t, 0, 6, z, r, &fehler)); // weiterhin keine stille Wahl
        QCOMPARE(t.ablauf.vermerke.size(), vermerkeVorher);
        QCOMPARE(t.runden.size(), std::size_t(2));
        // Einzel (Schema 1): nie eine Entscheidung mit Optionen.
        Turnier e1 = turnierMit(8);
        QVERIFY(legeErsteRundeAn(e1, false, tso("2027"), &fehler));
        QVERIFY(!offeneEntscheidung(e1, 0, 6, tso("2027")).noetig);
    }

    // Kleinfund 5c (Schritt 8): Rücknahme nach Vorgabe in einem Schema-2-Ablauf.
    // Wird erneut aus Runde 0 angelegt, behält sie ihre vom Ablauf gesetzte
    // Phase und ihren Schnappschuss (Schema 1: neu abgeleitet, oben).
    void ruecknahmeSchema2BehaeltPhase()
    {
        Regelwerk r;
        QString f;
        QVERIFY2(ladeRegelwerk(lies(kSchema2 + QStringLiteral("/einzel-dtv.json")), r, &f), qPrintable(f));
        Turnier t = turnierMit(14);
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, r, &fehler), fehler.c_str());
        QCOMPARE(t.runden[0].phase, std::string("vorrunde"));
        QVERIFY(phaseVomAblaufGesetzt(t, 0, r));
        Runde &v = t.runden[0];
        const int k = v.zuQualifizieren;
        for (auto &tanz : v.wertungen)
            for (std::size_t s = 0; s < tanz.size(); ++s)
                for (auto &x : tanz[s])
                    x = static_cast<int>(s) < k ? 1 : 0;
        v.erfassteZettel = t.wertungsrichterIds;
        v.zettelstandBekannt = true;
        const Rundenart art = zielFuerSchnitt(t, 0, k, r);
        QVERIFY2(legeNaechsteRundeAn(t, 0, k, art, r, &fehler), fehler.c_str());
        const Rundenschnappschuss vorher = t.runden[0].schnappschuss;
        QVERIFY2(legeNaechsteRundeAn(t, 0, k, art, r, &fehler), fehler.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        QCOMPARE(t.runden[0].phase, std::string("vorrunde"));
        QVERIFY(t.runden[0].phasentyp);
        QCOMPARE(schnappschussText(t.runden[0].schnappschuss), schnappschussText(vorher));
        // Abgeleiteter Schnappschuss (Altdatei): wird wie bisher frei.
        t.runden[0].schnappschuss.abgeleitet = true;
        QVERIFY(!phaseVomAblaufGesetzt(t, 0, r));
        QVERIFY2(legeNaechsteRundeAn(t, 0, k, art, r, &fehler), fehler.c_str());
        QVERIFY(t.runden[0].phase.empty());
    }

    // Kleinfund 5d (Schritt 8): leerer Artname in Schema 2. Eine Art: diese;
    // mehrere: „Einzel“, falls vorhanden; sonst gesperrt mit Grund.
    void leererArtname()
    {
        const QJsonObject o = QJsonDocument::fromJson(lies(kSchema2 + QStringLiteral("/einzel-dtv.json"))).object();
        auto mitArten = [&](const QStringList &namen) {
            QJsonObject x = o;
            const QJsonObject vorlage = o["wettbewerbsarten"].toArray()[0].toObject();
            QJsonArray arten;
            for (const QString &n : namen) {
                QJsonObject a = vorlage;
                a["name"] = n;
                arten.append(a);
            }
            x["wettbewerbsarten"] = arten;
            QJsonArray bs = x["beispiele"].toArray(); // nennen die Art „Einzel“
            for (qsizetype i = 0; i < bs.size(); ++i) {
                QJsonObject b = bs[i].toObject();
                if (b.contains("wettbewerbsart"))
                    b["wettbewerbsart"] = namen.front();
                bs[i] = b;
            }
            x["beispiele"] = bs;
            auto r = std::make_unique<Regelwerk>();
            QString f;
            if (!ladeRegelwerk(QJsonDocument(x).toJson(), *r, &f))
                qWarning("%s", qPrintable(f));
            return r;
        };
        Turnier t = turnierMit(8);
        QVERIFY(t.wettbewerbsart.empty());
        auto eine = mitArten({QStringLiteral("Andere")});
        Ablaufbezug b = ablaufDesTurniers(t, *eine);
        QVERIFY(b.art);
        QCOMPARE(b.art->art, std::string("Andere"));
        QVERIFY(b.ausfuehrbar());
        auto mitEinzel = mitArten({QStringLiteral("Andere"), QStringLiteral("Einzel")});
        b = ablaufDesTurniers(t, *mitEinzel);
        QVERIFY(b.art);
        QCOMPARE(b.art->art, std::string("Einzel")); // nicht die erste Art
        auto ohneEinzel = mitArten({QStringLiteral("Andere"), QStringLiteral("Zweite")});
        b = ablaufDesTurniers(t, *ohneEinzel);
        QVERIFY(!b.art);
        QVERIFY(!b.ausfuehrbar());
        QVERIFY(!ablaufsperre(t, *ohneEinzel).empty());
        QVERIFY(ablaufsperre(t, *ohneEinzel).find("keine Wettbewerbsart") != std::string::npos);
        std::string fehler;
        QVERIFY(!legeErsteRundeAn(t, false, *ohneEinzel, &fehler));
        QVERIFY(t.runden.empty());
    }

    // Beispielrechnung der Datei läuft über die Engine; Abweichungen lehnen ab.
    // Review-Fund 1: gelesene, aber nicht ausgeführte Angaben sperren, sobald
    // sie vom Kernverhalten abweichen. Die impliziten Abläufe aller
    // mitgelieferten Fassungen und einzel-dtv.json sperren nicht.
    void nichtAusfuehrbarBeiAbweichungVomKern()
    {
        for (const Regelwerk *rw : angemeldeteRegelwerke()) {
            const Ablaufdaten d = impliziteAblaufdaten(*rw);
            for (const Ablaufdefinition &a : d.ablaeufe) {
                const auto g = nichtAusfuehrbar(d, a, *rw);
                QVERIFY2(g.empty(), (rw->fassung + ": " + (g.empty() ? std::string() : g.front())).c_str());
            }
        }
        Regelwerk e;
        QString f;
        QVERIFY2(ladeRegelwerk(lies(kSchema2 + QStringLiteral("/einzel-dtv.json")), e, &f), qPrintable(f));
        const Ablaufdefinition *ein = e.ablaeufe.ablaufdefinition("einzel");
        QVERIFY(ein && ein->startbar);
        {
            const auto g = nichtAusfuehrbar(e.ablaeufe, *ein, e);
            QVERIFY2(g.empty(), g.empty() ? "" : g.front().c_str());
        }
        // Je Feld eine Abweichung → Sperre mit Feldpfad.
        auto sperrt = [&](const char *was, const std::function<void(Ablaufdaten &, Regelwerk &)> &aendere,
                          const std::string &pfad) {
            Regelwerk r = e;
            aendere(r.ablaeufe, r);
            const Ablaufdefinition &a = *r.ablaeufe.ablaufdefinition("einzel");
            const auto g = nichtAusfuehrbar(r.ablaeufe, a, r);
            std::string alle;
            for (const auto &x : g)
                alle += x + "\n";
            QVERIFY2(alle.find(pfad) != std::string::npos, (std::string(was) + ": erwartet " + pfad + ", bekommen:\n" + alle).c_str());
        };
        auto wertung = [](Ablaufdaten &d, const char *n) -> Wertungsschema & {
            for (auto &w : d.wertungen)
                if (w.name == n)
                    return w;
            return d.wertungen.front();
        };
        auto phaseVon = [](Ablaufdaten &d, const char *id) -> Phase & {
            for (auto &p : d.ablaeufe.front().phasen)
                if (p.id == id)
                    return p;
            return d.ablaeufe.front().phasen.front();
        };
        sperrt("rang Kreuze", [&](Ablaufdaten &d, Regelwerk &) { wertung(d, "kreuze").rang = "niedrigerBesser"; },
               "wertungen.kreuze.rang");
        sperrt("rang Plätze", [&](Ablaufdaten &d, Regelwerk &) { wertung(d, "plaetze-skating").rang = "hoeherBesser"; },
               "wertungen.plaetze-skating.rang");
        sperrt("sonderfaelle Kreuze", [&](Ablaufdaten &d, Regelwerk &) { wertung(d, "kreuze").sonderfaelle = {"lift"}; },
               "wertungen.kreuze.sonderfaelle");
        sperrt("sonderfaelle Plätze ohne lift",
               [&](Ablaufdaten &d, Regelwerk &) { wertung(d, "plaetze-skating").sonderfaelle = {"ausfall"}; },
               "wertungen.plaetze-skating.sonderfaelle");
        sperrt("bekanntgabe Wertung", [&](Ablaufdaten &d, Regelwerk &) { wertung(d, "kreuze").bekanntgabe = "offen"; },
               "wertungen.kreuze.bekanntgabe");
        sperrt("bekanntgabe Phase", [&](Ablaufdaten &d, Regelwerk &) { phaseVon(d, "endrunde").bekanntgabe = "offenJeTanz"; },
               "ablaeufe.einzel.phasen[2].bekanntgabe");
        sperrt("jeBegegnung", [&](Ablaufdaten &d, Regelwerk &) { wertung(d, "kreuze").jeBegegnung = true; },
               "wertungen.kreuze.jeBegegnung");
        sperrt("gleichstand Kreuze", [&](Ablaufdaten &d, Regelwerk &) {
            Bausteinbezug b;
            b.kennung = "geteilt-mittelwert@1";
            wertung(d, "kreuze").gleichstand = {b};
        }, "wertungen.kreuze.gleichstand[0]");
        sperrt("ausgeschiedene anderer Baustein", [&](Ablaufdaten &d, Regelwerk &) {
            phaseVon(d, "vorrunde").ausgeschiedene->kennung = "geteilt-mittelwert@1";
        }, "ablaeufe.einzel.phasen[0].ausgeschiedene");
        sperrt("ausgeschiedene in Platzierung", [&](Ablaufdaten &d, Regelwerk &) {
            Bausteinbezug b;
            b.kennung = "platz-nach-rangschluessel@1";
            phaseVon(d, "endrunde").ausgeschiedene = b;
        }, "ablaeufe.einzel.phasen[2].ausgeschiedene");
        sperrt("Startfolge mit Parameter", [&](Ablaufdaten &d, Regelwerk &) {
            phaseVon(d, "vorrunde").startfolge->parameter = {{"gruppen", "3"}};
        }, "ablaeufe.einzel.phasen[0].startfolge.parameter");
        sperrt("Stichrunde ohne Regel", [&](Ablaufdaten &, Regelwerk &r) {
            for (auto &v : r.regeln.verfahren)
                if (v.first == "stichrunde")
                    v.second = "keine";
        },
               "ablaeufe.einzel.stichrunde[0]:");
        sperrt("Stichrunde falsch zuständig", [&](Ablaufdaten &d, Regelwerk &) {
            d.ablaeufe.front().stichrunde.front().baustein.durch = "turnierleiter";
        }, "ablaeufe.einzel.stichrunde[0].durch");
        // Weniger Stichrunden oder eine nur für eine Turnierform führt der Kern aus.
        {
            Regelwerk r = e;
            r.ablaeufe.ablaeufe.front().stichrunde.pop_back();
            r.ablaeufe.ablaeufe.front().stichrunde.front().turnierformen = {"DM"};
            const auto g = nichtAusfuehrbar(r.ablaeufe, *r.ablaeufe.ablaufdefinition("einzel"), r);
            QVERIFY2(g.empty(), g.empty() ? "" : g.front().c_str());
        }
        // Gleichstand der Plätze wie der Kern: keine Sperre.
        {
            Regelwerk r = e;
            Bausteinbezug b;
            b.kennung = "geteilt-mittelwert@1";
            wertung(r.ablaeufe, "plaetze-skating").gleichstand = {b};
            QVERIFY(nichtAusfuehrbar(r.ablaeufe, *r.ablaeufe.ablaufdefinition("einzel"), r).empty());
        }
    }

    // Review-Fund 3: ohne Einstufung (kein möglicher Schnitt) keine feste 6 –
    // Ausgang „entscheidung“, die Rundenart grenzt nach endrundePaare ab.
    void schnittOhneEinstufung()
    {
        const Regelwerk &r = tso("2027");
        Turnier t = turnierMit(14);
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, r, &fehler), fehler.c_str());
        Runde &v = t.runden[0];
        // Nr. 1–12 je 5 Kreuze, Nr. 13 und 14 keins: möglich ist nur der Schnitt 12.
        for (auto &tanz : v.wertungen)
            for (std::size_t s = 0; s < tanz.size(); ++s)
                for (auto &x : tanz[s])
                    x = v.startnummern[s] <= 12 ? 1 : 0;
        v.erfassteZettel = t.wertungsrichterIds;
        v.zettelstandBekannt = true;
        Schrittanfrage q;
        q.runde = 0;
        q.paare = 7;
        QCOMPARE(naechsterSchritt(t, r, q).art, Schrittart::Entscheidung);
        QCOMPARE(naechsterSchritt(t, r, q).ausgang, std::string("entscheidung"));
        q.wunsch = Phasentyp::Platzierung;
        QCOMPARE(naechsterSchritt(t, r, q).art, Schrittart::Phase);
        QCOMPARE(zielFuerSchnitt(t, 0, 7, r), Rundenart::Zwischenrunde);
        QCOMPARE(zielFuerSchnitt(t, 0, 5, r), Rundenart::Endrunde);
        Regelwerk acht = r;
        acht.regeln.runden.endrundePaare = 8;
        QCOMPARE(zielFuerSchnitt(t, 0, 7, acht), Rundenart::Endrunde);
        // Einzel bleibt ohne Optionen-Entscheidung (A10.6): kein Dialog, die
        // Runde legt der Kern über den Wunsch an wie bisher.
        QVERIFY(!offeneEntscheidung(t, 0, 7, r).noetig);
        Turnier mitFolge = t;
        QVERIFY2(legeNaechsteRundeAn(mitFolge, 0, 12, Rundenart::Zwischenrunde, r, &fehler), fehler.c_str());
        QCOMPARE(mitFolge.runden.size(), std::size_t(2));
        QCOMPARE(mitFolge.runden[1].phase, std::string("zwischenrunde"));
        QCOMPARE(mitFolge.runden[1].startnummern.size(), std::size_t(12));
    }

    // Review-Fund 4: General Look aus Altdateien/Importen (der implizite
    // Ablauf hat keine Phase „sichtung“ mehr) führt weiter in die Endrunde mit
    // allen Paaren – mit und ohne gespeicherte Phase.
    void generalLookAusAltdatenInDieEndrunde()
    {
        const Regelwerk &r = tso("2027");
        Turnier t = turnierMit(5);
        Runde gl;
        gl.art = Rundenart::Vorrunde;
        gl.zuQualifizieren = 0;
        for (int i = 0; i < 5; ++i)
            gl.startnummern.push_back(i + 1);
        t.runden = {gl};
        QVERIFY(istGeneralLook(t.runden[0]));
        for (bool gespeichert : {false, true}) {
            Turnier x = t;
            if (gespeichert) {
                x.runden[0].phase = "sichtung";
                x.runden[0].phasentyp = Phasentyp::Sichtung;
            }
            Schrittanfrage q;
            q.runde = 0;
            q.paare = 5;
            const Engineschritt s = naechsterSchritt(x, r, q);
            QVERIFY2(s.art == Schrittart::Phase, s.fehler.c_str());
            QCOMPARE(s.ziele.size(), std::size_t(1));
            QCOMPARE(s.ziele[0].phase, std::string("endrunde"));
            QCOMPARE(s.ziele[0].feld, std::string("alle"));
            QCOMPARE(s.ziele[0].platzBis, 5);
            QCOMPARE(s.ziele[0].starter.size(), std::size_t(5));
        }
    }

    // Review-Fund 4: liefert die Planung keinen Ausgang, folgt die Engine nicht
    // dem „sonst“-Zweig, sondern meldet einen Fehler.
    void planungOhneAusgang()
    {
        static const bool einmal = [] {
            Bausteinbeschreibung b;
            b.kennung = "test-planung-leer@1";
            b.facette = Facette::Planung;
            b.umgesetzt = true;
            b.herkunft = "tst_engine";
            b.ausgaenge = {"vorrunde"};
            meldeBausteinAn(b, Planungsbaustein{b.kennung, [](const Einstiegslage &) { return std::string(); }});
            return true;
        }();
        Q_UNUSED(einmal);
        meldeTestbausteineAn();
        Regelwerk r = tso("2027");
        Ablaufdaten d;
        d.ablaeufe.push_back(finalAblauf());
        Bausteinbezug pl;
        pl.kennung = "test-planung-leer@1";
        d.ablaeufe[0].planung = pl;
        d.ablaeufe[0].phasen[0].weiter = {wenn("finale", {ziel("gross", "gewaehlte")}), sonstZu({ziel("klein", "uebrige")})};
        d.ablaeufe[0].start = {wenn("vorrunde", {ziel("vorrunde", "alle")}), sonstZu({ziel("vorrunde", "alle")})};
        Artablauf art;
        art.art = "Test";
        art.ablauf = "test-finale";
        art.startbar = true;
        d.arten.push_back(art);
        r.ablaeufe = d;
        Turnier t = turnierMit(7);
        QCOMPARE(ablaufsperre(t, r), std::string());
        const Engineschritt s = ersterSchritt(t, r, Einstiegsangaben{7, 0, false});
        QCOMPARE(s.art, Schrittart::Fehler);
        QVERIFY2(s.fehler.find("keinen Einstieg") != std::string::npos, s.fehler.c_str());
    }

    // Review-Fund 2: Höchstzahl auch bei der gewählten Option einer Entscheidung.
    void hoechstensAuchBeiOption()
    {
        Ablaufdefinition a;
        a.name = "test-wdh-option";
        Phase z = phase("zwischenrunde", Phasentyp::Auswahl);
        z.wiederholbar = true;
        z.hoechstens = 2;
        Ziel e;
        e.ziel = kZielEntscheidung;
        e.durch = "turnierleiter";
        e.optionen = {"zwischenrunde", "endrunde"};
        z.weiter.push_back(sonstZu({e}));
        Phase er = phase("endrunde", Phasentyp::Platzierung);
        er.plaetzeAb = 1;
        a.phasen = {z, er};
        Graphlage l;
        l.option = "zwischenrunde";
        l.getanzt = {{"zwischenrunde", 1}};
        QCOMPARE(naechsterSchritt(a, "zwischenrunde", l).art, Schrittart::Phase);
        l.getanzt = {{"zwischenrunde", 2}};
        const Engineschritt s = naechsterSchritt(a, "zwischenrunde", l);
        QCOMPARE(s.art, Schrittart::Fehler);
        QVERIFY2(s.fehler.find("höchstens 2-mal") != std::string::npos, s.fehler.c_str());
        l.option = "endrunde";
        QCOMPARE(naechsterSchritt(a, "zwischenrunde", l).art, Schrittart::Phase);
    }

    // Review-Fund 10: Zeiger in die Kataloge bleiben gültig, wenn Tests Bausteine anmelden.
    void katalogzeigerStabil()
    {
        meldeTestbausteineAn();
        const Bausteinbeschreibung *k = findeBaustein("skating@1");
        const Auswahlbaustein *a = findeAuswahlbaustein("einzel-tso-schnitt@1");
        const Planungsbaustein *p = findePlanungsbaustein("einzel-tso-runden@1");
        QVERIFY(k && a && p);
        for (int i = 0; i < 200; ++i) {
            Bausteinbeschreibung b;
            b.kennung = "test-zeiger-" + std::to_string(i) + "@1";
            b.facette = i % 2 ? Facette::Auswahl : Facette::Planung;
            b.umgesetzt = true;
            if (i % 2)
                meldeBausteinAn(b, Auswahlbaustein{b.kennung, mehrheit});
            else
                meldeBausteinAn(b, Planungsbaustein{b.kennung, nullptr});
        }
        QCOMPARE(findeBaustein("skating@1"), k);
        QCOMPARE(k->kennung, std::string("skating@1"));
        QCOMPARE(findeAuswahlbaustein("einzel-tso-schnitt@1"), a);
        QCOMPARE(a->kennung, std::string("einzel-tso-schnitt@1"));
        QCOMPARE(findePlanungsbaustein("einzel-tso-runden@1"), p);
        QCOMPARE(p->kennung, std::string("einzel-tso-runden@1"));
    }

    void beispielrechnungEinzel()
    {
        const QByteArray roh = lies(kSchema2 + QStringLiteral("/einzel-dtv.json"));
        Regelwerk r;
        QString f;
        QVERIFY2(ladeRegelwerk(roh, r, &f), qPrintable(f));
        QVERIFY(!r.ablaeufe.beispiele.empty());
        const auto m = fuehreBeispieleAus(r);
        QVERIFY2(m.empty(), m.empty() ? "" : m.front().text.c_str());

        // Erwarteter Platz falsch: die Datei wird abgelehnt.
        QJsonObject o = QJsonDocument::fromJson(roh).object();
        QJsonArray bs = o["beispiele"].toArray();
        QJsonObject b = bs[0].toObject();
        QJsonObject erw = b["erwartet"].toObject();
        QJsonArray pl = erw["plaetze"].toArray();
        QJsonObject p0 = pl[0].toObject();
        p0["platz"] = 3;
        pl[0] = p0;
        erw["plaetze"] = pl;
        b["erwartet"] = erw;
        bs[0] = b;
        o["beispiele"] = bs;
        Regelwerk falsch;
        QVERIFY(!ladeRegelwerk(QJsonDocument(o).toJson(), falsch, &f));
        QVERIFY2(f.contains(QStringLiteral("beispiele[0].erwartet.plaetze[0]")), qPrintable(f));

        // Erwartete Folge falsch.
        o = QJsonDocument::fromJson(roh).object();
        bs = o["beispiele"].toArray();
        b = bs[0].toObject();
        erw = b["erwartet"].toObject();
        erw["folge"] = QJsonArray{QStringLiteral("vorrunde"), QStringLiteral("zwischenrunde")};
        b["erwartet"] = erw;
        bs[0] = b;
        o["beispiele"] = bs;
        QVERIFY(!ladeRegelwerk(QJsonDocument(o).toJson(), falsch, &f));
        QVERIFY2(f.contains(QStringLiteral("beispiele[0]")), qPrintable(f));
    }
};

QTEST_GUILESS_MAIN(TstEngine)
#include "tst_engine.moc"
