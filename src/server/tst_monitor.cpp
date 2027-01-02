// Saalmonitor (Rotation): Bildschirmfolge als reine Funktion und /api/monitor.
// Alle Namen und Vereine sind erfunden.
#include "kern/programm.h"
#include "server/monitorfolge.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "server/webserver.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTest>
#include <QUrlQuery>

#include <string>
#include <vector>

using namespace tz;

namespace {

const std::string kHeute = "2026-12-20";

void meldeStarter(Veranstaltung &v, Turnier &t, int nr, const std::string &verein = "TC Beispiel")
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.partner.vorname = "Pat" + std::to_string(nr);
    s.partner.nachname = "Muster";
    s.partner.dtvId = "DTV-GEHEIM-" + std::to_string(nr);
    s.partnerin.vorname = "Kim" + std::to_string(nr);
    s.partnerin.nachname = "Probe";
    s.verein.name = verein;
    v.starter.push_back(s);
    Meldung m;
    m.starterId = s.id;
    m.startnummer = nr;
    t.meldungen.push_back(m);
}

Turnier turnier(Veranstaltung &v, int id, const std::string &titel, int vonNr, int anzahl)
{
    Turnier t;
    t.id = id;
    t.titel = titel;
    t.datum = kHeute;
    t.taenze = {"Langsamer Walzer", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int i = 0; i < anzahl; ++i)
        meldeStarter(v, t, vonNr + i);
    return t;
}

Runde kreuzrunde(int vonNr, int anzahl)
{
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.zuQualifizieren = 3;
    for (int i = 0; i < anzahl; ++i)
        r.startnummern.push_back(vonNr + i);
    // Kreuze: je Tanz, Starter, WR; die ersten drei Paare bekommen alle Kreuze.
    for (int d = 0; d < 2; ++d) {
        std::vector<std::vector<int>> tanz;
        for (int i = 0; i < anzahl; ++i)
            tanz.push_back(std::vector<int>(3, i < 3 ? 1 : 0));
        r.wertungen.push_back(tanz);
    }
    r.erfassteZettel = {1, 2, 3};
    return r;
}

// Vollständig gewertete Endrunde mit drei Paaren (Plätze 1, 2, 3 eindeutig).
Runde endrunde(const std::vector<int> &nummern, bool vollstaendig = true)
{
    Runde r;
    r.art = Rundenart::Endrunde;
    r.startnummern = nummern;
    r.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}, {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}};
    if (!vollstaendig)
        r.wertungen[1][2] = {0, 0, 0};
    return r;
}

Veranstaltung basis()
{
    Veranstaltung v;
    v.titel = "Winterball (Testdaten)";
    v.datumVon = v.datumBis = kHeute;
    v.turnierstaette.name = "Musterhalle";
    v.turnierstaette.ort = "Beispielstadt";
    return v;
}

int anzahl(const Monitorfolge &f, Bildschirmart a)
{
    int n = 0;
    for (const Bildschirm &b : f.bildschirme)
        n += b.art == a ? 1 : 0;
    return n;
}

const Bildschirm *erster(const Monitorfolge &f, Bildschirmart a)
{
    for (const Bildschirm &b : f.bildschirme)
        if (b.art == a)
            return &b;
    return nullptr;
}

} // namespace

class TstMonitor : public QObject {
    Q_OBJECT

private slots:
    // UX B4: derselbe Anzeigename wie im Turnierfenster (Digi-Kopf, Digi-Verwaltung).
    void turnierTitelWieTurnierfenster()
    {
        Turnier t;
        t.id = 3;
        QCOMPARE(turnierTitel(t), std::string("Turnier 3"));
        t.startgruppe = "Hgr.";
        t.startklasse = "C";
        t.turnierart = "Standard";
        QCOMPARE(turnierTitel(t), std::string("Hgr. C Standard"));
        t.titel = "  Pokal der Stadt ";
        QCOMPARE(turnierTitel(t), std::string("Pokal der Stadt"));
        t.datum = "2026-12-19";
        t.titel = "19.12., Hgr. B Latein";
        QCOMPARE(turnierTitel(t), std::string("Hgr. B Latein"));
        t.titel = "20.12. Hgr. B Latein"; // anderes Datum: bleibt
        QCOMPARE(turnierTitel(t), std::string("20.12. Hgr. B Latein"));
        t.titel = "19.12.";               // nur Datum: bleibt
        QCOMPARE(turnierTitel(t), std::string("19.12."));
    }

    // R2-MT-14: Zwei Turniere, die sonst gleich hießen, unterscheidet die Turnierform.
    void titelMitTurnierform()
    {
        Veranstaltung v = basis();
        Turnier a;
        a.id = 1;
        a.startgruppe = "Hgr.";
        a.startklasse = "S";
        a.turnierart = "Standard";
        a.turnierform = "OT";
        Turnier b = a;
        b.id = 2;
        b.turnierform = "RLT";
        v.turniere = {a, b};
        QCOMPARE(turnierTitel(v, v.turniere[0]), std::string("Hgr. S Standard OT"));
        v.turniere.pop_back();
        QCOMPARE(turnierTitel(v, v.turniere[0]), std::string("Hgr. S Standard"));
    }

    // R2-DB-4: Ein laufendes Turnier vom Vortag bleibt nach Mitternacht auf dem Monitor.
    void nachMitternacht()
    {
        Veranstaltung v = basis();
        v.datumBis = "2026-12-21";
        Turnier t = turnier(v, 1, "Hgr. D Standard", 101, 6);
        Runde r = kreuzrunde(101, 6);
        r.auslosung.herkunft = Losherkunft::Ausgelost;
        r.auslosung.gruppen = {{{101, 102, 103}, {104, 105, 106}}, {{101, 102, 103}, {104, 105, 106}}};
        t.runden = {r};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        v.turniere = {t};
        QVERIFY(anzahl(monitorfolge(v, {}, "2026-12-21T00:10:00"), Bildschirmart::Auslosung) > 0);
        // Nach Mitternacht beendet: Das Turnier bleibt ebenfalls stehen.
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        v.turniere[0].ablauf.ende = "2026-12-21T00:05:00";
        v.turniere[0].runden = {endrunde({101, 102, 103})};
        QVERIFY(!monitorfolge(v, {}, "2026-12-21T00:10:00").bildschirme.empty());
        // R2-MOD-3: Bildschirme eines WDSF-Turniers sind als englisch gekennzeichnet, andere nicht.
        QVERIFY(!monitorfolge(v, {}, "2026-12-21T00:10:00").bildschirme.back().englisch);
        v.turniere[0].zulassung = "WDSF";
        QVERIFY(monitorfolge(v, {}, "2026-12-21T00:10:00").bildschirme.back().englisch);
    }

    // OP-2: Das Kleine Finale steht mit seinem Namen auf dem Saalmonitor.
    void kleinesFinaleGenannt()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "Formation", 201, 8);
        Runde vr = kreuzrunde(201, 8);
        vr.schnitt = 3;
        Runde klein = endrunde({204, 205, 206});
        klein.phase = "kleines-finale";
        klein.feldAus.runde = 0;
        klein.feldAus.liste = Feldliste::Uebrige;
        vr.schnitt = 0; // ohne Regelwerk der Formation prüft sonst die Kreuzschnittregel das Feld
        t.wettbewerbsart = "Formation";
        t.runden = {vr, klein, endrunde({201, 202, 203})};
        t.runden[2].phase = "endrunde";
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.runde = 1;
        v.turniere = {t};
        const Monitorfolge f = monitorfolge(v, {}, kHeute);
        QVERIFY(std::any_of(f.bildschirme.begin(), f.bildschirme.end(), [](const Bildschirm &b) {
            return b.nummern == std::vector<int>{204, 205, 206};
        }));
    }

    // Finale mit Solotänzen: je Solotanz die Startfolge, die Gruppentänze ohne Einteilung.
    void startfolgeDerSolotaenze()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "World Open Standard", 101, 4);
        Runde r = kreuzrunde(101, 4);
        r.art = Rundenart::Endrunde;
        r.wertungen.clear();
        r.erfassteZettel.clear();
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Solo};
        t.runden = {r};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        QVERIFY(setzeSolofolgen(t, t.runden[0], {{103, 101, 104, 102}}, ""));
        v.turniere = {t};
        Monitorfolge f = monitorfolge(v, {}, kHeute);
        QCOMPARE(anzahl(f, Bildschirmart::Auslosung), 1);
        const Bildschirm *b = erster(f, Bildschirmart::Auslosung);
        QCOMPARE(b->untertitel, effektiveTaenze(t, t.runden[0])[1] + " (solo)");
        QCOMPARE(b->ueberschrift, std::string("Endrunde – Startreihenfolge"));
        QCOMPARE(b->gruppen.size(), std::size_t(1));
        QCOMPARE(b->gruppen[0].nummern, (std::vector<int>{103, 101, 104, 102}));
        v.turniere[0].runden[0].ausfaelle.push_back({101, 0, Ausfallart::NichtAngetreten, false, "", {}});
        f = monitorfolge(v, {}, kHeute);
        QCOMPARE(erster(f, Bildschirmart::Auslosung)->gruppen[0].nummern, (std::vector<int>{103, 104, 102}));
    }

    void laufendeRundeMitAuslosung()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "Hgr. D Standard", 101, 10);
        Runde r = kreuzrunde(101, 10);
        r.wertungen.clear(); // Wertung läuft noch
        r.erfassteZettel.clear();
        r.auslosung.herkunft = Losherkunft::Ausgelost;
        r.auslosung.gruppen = {{{101, 102, 103, 104, 105}, {106, 107, 108, 109, 110}},
                               {{101, 103, 105, 107, 109}, {102, 104, 106, 108, 110}}};
        t.runden = {r};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        v.turniere = {t};

        Monitorfolge f = monitorfolge(v, {}, kHeute);
        QCOMPARE(f.bildschirme.front().art, Bildschirmart::Titel);
        QCOMPARE(f.bildschirme.front().ueberschrift, std::string("Winterball (Testdaten)"));
        QCOMPARE(anzahl(f, Bildschirmart::Auslosung), 2); // je Tanz
        const Bildschirm *b = erster(f, Bildschirmart::Auslosung);
        QCOMPARE(b->untertitel, std::string("Langsamer Walzer"));
        QCOMPARE(b->ueberschrift, std::string("Vorrunde – Gruppeneinteilung"));
        QCOMPARE(b->gruppen.size(), std::size_t(2));
        QCOMPARE(b->gruppen[0].name, std::string("Gruppe 1"));
        QCOMPARE(b->gruppen[1].nummern, (std::vector<int>{106, 107, 108, 109, 110}));
        QVERIFY(b->zeilen.empty()); // nur Startnummern

        // Einteilung für alle Tänze: ein Bildschirm.
        v.turniere[0].runden[0].auslosung.jeTanz = false;
        v.turniere[0].runden[0].auslosung.gruppen[1] = v.turniere[0].runden[0].auslosung.gruppen[0];
        f = monitorfolge(v, {}, kHeute);
        QCOMPARE(anzahl(f, Bildschirmart::Auslosung), 1);
        QCOMPARE(erster(f, Bildschirmart::Auslosung)->untertitel, std::string("für alle Tänze"));

        // Startreihenfolge (einzeln): Wer zurückzog, steht nicht mehr darin.
        {
            Veranstaltung einzeln = v;
            Runde &x = einzeln.turniere[0].runden[0];
            x.auslosung.gruppen.clear();
            for (std::size_t tanz = 0; tanz < 2; ++tanz) {
                x.auslosung.gruppen.emplace_back();
                for (int nr = 110; nr > 100; --nr)
                    x.auslosung.gruppen.back().push_back({nr});
            }
            x.ausfaelle.push_back({108, 0, Ausfallart::NichtAngetreten, false, "", {}});
            const Monitorfolge m = monitorfolge(einzeln, {}, kHeute);
            QCOMPARE(erster(m, Bildschirmart::Auslosung)->gruppen[0].nummern, (std::vector<int>{110, 109, 107, 106, 105, 104, 103, 102, 101}));
        }

        // Gruppen: Wer zurückzog, fehlt in seiner Gruppe. Bei nur einem Tanz steht dessen Name da.
        {
            Veranstaltung ein = v;
            Turnier &e = ein.turniere[0];
            e.taenze = {"Tango"};
            e.runden[0].auslosung.gruppen = {{{101, 102, 103, 104, 105}, {106, 107, 108, 109, 110}}};
            e.runden[0].ausfaelle.push_back({108, 0, Ausfallart::NichtAngetreten, false, "", {}});
            const Monitorfolge m = monitorfolge(ein, {}, kHeute);
            QCOMPARE(erster(m, Bildschirmart::Auslosung)->gruppen[1].nummern, (std::vector<int>{106, 107, 109, 110}));
            QCOMPARE(erster(m, Bildschirmart::Auslosung)->untertitel, std::string("Tango"));
        }

        // Unpassende Auslosung (fremde Nummer) wird nicht gezeigt.
        v.turniere[0].runden[0].auslosung.gruppen[0][0][0] = 999;
        v.turniere[0].runden[0].auslosung.gruppen[1][0][0] = 999;
        QVERIFY(monitorfolge(v, {}, kHeute).bildschirme.empty());

        // Ohne Auslosung: nichts (auch kein einsamer Titel).
        v.turniere[0].runden[0].auslosung = Rundenauslosung{};
        QVERIFY(monitorfolge(v, {}, kHeute).bildschirme.empty());
    }

    void entschiedeneKreuzrunde()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "Hgr. C Latein", 201, 8);
        Runde vr = kreuzrunde(201, 8);
        vr.schnitt = 3;
        t.runden = {vr, endrunde({201, 202, 203})}; // sortiert wie im Programm, sonst gilt das Feld als veraltet
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.runde = 1;
        v.turniere = {t};

        Monitorfolge f = monitorfolge(v, {}, kHeute);
        QCOMPARE(anzahl(f, Bildschirmart::Qualifizierte), 1);
        QCOMPARE(anzahl(f, Bildschirmart::Ausgeschiedene), 0); // Vorgabe aus
        const Bildschirm *q = erster(f, Bildschirmart::Qualifizierte);
        QCOMPARE(q->nummern, (std::vector<int>{201, 202, 203})); // aufsteigend
        QCOMPARE(q->ueberschrift, std::string("Qualifiziert für die Endrunde"));

        Monitorauswahl a;
        a.ausgeschiedene = true;
        f = monitorfolge(v, a, kHeute);
        const Bildschirm *aus = erster(f, Bildschirmart::Ausgeschiedene);
        QVERIFY(aus);
        QCOMPARE(aus->zeilen.size(), std::size_t(5));
        QCOMPARE(aus->zeilen[0].startnummer, 204);
        QCOMPARE(aus->zeilen[0].name, std::string("Pat204 Muster / Kim204 Probe"));
        QCOMPARE(aus->zeilen[0].verein, std::string("TC Beispiel"));
        QVERIFY(aus->zeilen[0].platz.empty());

        // OP-1: Nach einer Wertungskorrektur passt das Feld nicht mehr: öffentlich zurückgehalten.
        {
            Veranstaltung k = v;
            k.turniere[0].runden[1].startnummern = {201, 202, 204};
            const Monitorfolge w = monitorfolge(k, a, kHeute);
            QCOMPARE(erster(w, Bildschirmart::Qualifizierte)->ueberschrift, std::string("Ergebnis wird geprüft"));
            QVERIFY(erster(w, Bildschirmart::Qualifizierte)->nummern.empty());
            QCOMPARE(anzahl(w, Bildschirmart::Ausgeschiedene), 0);
            // Läuft die nächste Runde schon, zeigt der Monitor auch deren Auslosung nicht.
            k.turniere[0].ablauf.runde = 1;
            k.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
            const Monitorfolge x = monitorfolge(k, {}, kHeute);
            QCOMPARE(anzahl(x, Bildschirmart::Auslosung), 0);
            QCOMPARE(erster(x, Bildschirmart::Qualifizierte)->ueberschrift, std::string("Ergebnis wird geprüft"));
        }

        // Sobald die Endrunde in der Wertung ist, verschwinden die Qualifizierten.
        v.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
        v.turniere[0].runden[1].wertungen.clear();
        QCOMPARE(anzahl(monitorfolge(v, a, kHeute), Bildschirmart::Qualifizierte), 0);
    }

    void unentschiedeneKreuzrunde()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "Hgr. C Latein", 201, 8);
        t.runden = {kreuzrunde(201, 8)}; // ausgewertet, aber noch kein Schnitt/keine Folgerunde
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Qualifikation;
        t.ablauf.runde = 0;
        v.turniere = {t};
        Monitorauswahl a;
        a.ausgeschiedene = true;
        QVERIFY(monitorfolge(v, a, kHeute).bildschirme.empty());
        // Schnitt gesetzt, Folgerunde fehlt: im Zweifel nichts.
        v.turniere[0].runden[0].schnitt = 3;
        QVERIFY(monitorfolge(v, a, kHeute).bildschirme.empty());
    }

    void endrundeOhneAbschluss()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "Hgr. B Standard", 301, 3);
        t.runden = {endrunde({301, 302, 303})};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        for (Ablaufschritt s : {Ablaufschritt::Wertung, Ablaufschritt::Endrundenergebnis, Ablaufschritt::Turnierende}) {
            t.ablauf.schritt = s;
            v.turniere = {t};
            QCOMPARE(anzahl(monitorfolge(v, {}, kHeute), Bildschirmart::Ergebnis), 0);
        }
    }

    void abgeschlossenesTurnier()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "Hgr. B Standard", 301, 3);
        t.runden = {endrunde({301, 302, 303})};
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        t.ablauf.ende = kHeute + "T15:00:00";
        v.turniere = {t};
        Monitorfolge f = monitorfolge(v, {}, kHeute);
        const Bildschirm *e = erster(f, Bildschirmart::Ergebnis);
        QVERIFY(e);
        QCOMPARE(e->zeilen.size(), std::size_t(3));
        QCOMPARE(e->zeilen[0].platz, std::string("1."));
        QCOMPARE(e->zeilen[0].startnummer, 301);
        QCOMPARE(e->zeilen[2].platz, std::string("3."));

        // Abgeschlossen, aber Endrunde unvollständig: nichts.
        v.turniere[0].runden[0] = endrunde({301, 302, 303}, false);
        QCOMPARE(anzahl(monitorfolge(v, {}, kHeute), Bildschirmart::Ergebnis), 0);

        // Alte Datei („unbestimmt“) mit fertiger Endrunde: über turnierstand abgeschlossen.
        v.turniere[0].runden[0] = endrunde({301, 302, 303});
        v.turniere[0].ablauf.zustand = Ablaufzustand::Unbestimmt;
        QCOMPARE(anzahl(monitorfolge(v, {}, kHeute), Bildschirmart::Ergebnis), 1);
        // Alte Datei mit laufender Kreuzrunde: nichts.
        v.turniere[0].runden = {kreuzrunde(301, 3)};
        QVERIFY(monitorfolge(v, {}, kHeute).bildschirme.empty());

        // Ausgefallen: nichts.
        v.turniere[0].runden = {endrunde({301, 302, 303})};
        v.turniere[0].ablauf.zustand = Ablaufzustand::Ausgefallen;
        QVERIFY(monitorfolge(v, {}, kHeute).bildschirme.empty());
    }

    // Kombiniertes Turnier: je Turnier ein eigenes Ergebnis unter dem eigenen Titel,
    // gemeinsame Listen unter beiden Titeln. Vor dem Abschluss weiterhin nichts.
    void kombiniertesTurnier()
    {
        Veranstaltung v = basis();
        Turnier a = turnier(v, 1, "Jun. II B Latein", 301, 3);
        const Turnier b = turnier(v, 2, "Jug. B Latein", 401, 0);
        a.kombination.mitTurnierIds = {2};
        a.meldungen[0].ursprungTurnierId = 2;
        a.meldungen[2].ursprungTurnierId = 2;
        a.runden = {endrunde({301, 302, 303})};
        a.ablauf.zustand = Ablaufzustand::Laeuft;
        a.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        v.turniere = {a, b};
        QCOMPARE(anzahl(monitorfolge(v, {}, kHeute), Bildschirmart::Ergebnis), 0);

        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        const Monitorfolge f = monitorfolge(v, {}, kHeute);
        std::vector<Bildschirm> e;
        for (const Bildschirm &s : f.bildschirme)
            if (s.art == Bildschirmart::Ergebnis)
                e.push_back(s);
        QCOMPARE(e.size(), std::size_t(2));
        QCOMPARE(e[0].turnier, std::string("Jun. II B Latein"));
        QCOMPARE(e[0].zeilen.size(), std::size_t(1));
        QCOMPARE(e[0].zeilen[0].startnummer, 302);
        QCOMPARE(e[1].turnier, std::string("Jug. B Latein"));
        QCOMPARE(e[1].zeilen.size(), std::size_t(2));
        QCOMPARE(e[1].zeilen[0].startnummer, 301);
        QCOMPARE(e[1].zeilen[0].platz, std::string("1."));
        QCOMPARE(e[1].zeilen[1].startnummer, 303);

        // Nur das Partnerturnier gewählt: nur dessen Ergebnis. Beide: keine Dopplung.
        Monitorauswahl wahl;
        wahl.turnierIds = {2};
        QCOMPARE(anzahl(monitorfolge(v, wahl, kHeute), Bildschirmart::Ergebnis), 1);
        QCOMPARE(erster(monitorfolge(v, wahl, kHeute), Bildschirmart::Ergebnis)->turnier, std::string("Jug. B Latein"));
        wahl.turnierIds = {2, 1};
        QCOMPARE(anzahl(monitorfolge(v, wahl, kHeute), Bildschirmart::Ergebnis), 2);

        // Einzelansicht (/monitor?turnier=): dieselben Plätze wie in der Rotation.
        const QJsonObject o = oeffentlichesErgebnis(v, v.turniere[0]);
        QCOMPARE(o["starter"].toArray().size(), 1);
        QCOMPARE(o["starter"].toArray()[0].toObject()["startnummer"].toInt(), 302);
        QCOMPARE(o["starter"].toArray()[0].toObject()["platzText"].toString(), QString("1."));
        const QJsonObject p = oeffentlichesErgebnis(v, v.turniere[1]);
        QVERIFY(p["gemeinsam"].toBool());
        QCOMPARE(p["starter"].toArray().size(), 2);
        QCOMPARE(p["starter"].toArray()[1].toObject()["platzText"].toString(), QString("2."));

        // Partnerturnier fehlt in der Datei: gemeinsame Liste statt fehlender Starter.
        Veranstaltung ohne = v;
        ohne.turniere.pop_back();
        QCOMPARE(erster(monitorfolge(ohne, {}, kHeute), Bildschirmart::Ergebnis)->zeilen.size(), std::size_t(3));

        // Solange das führende läuft, bleibt auch das Partnerturnier ohne Ergebnis.
        Veranstaltung laeuft = v;
        laeuft.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(oeffentlichesErgebnis(laeuft, laeuft.turniere[1])["starter"].toArray().isEmpty());
        wahl.turnierIds = {2};
        QCOMPARE(anzahl(monitorfolge(laeuft, wahl, kHeute), Bildschirmart::Ergebnis), 0);

        Runde vr = kreuzrunde(301, 3);
        vr.auslosung.herkunft = Losherkunft::VonHand;
        vr.auslosung.gruppen = {{{301, 302}, {303}}, {{301, 303}, {302}}};
        v.turniere[0].runden = {vr};
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
        v.turniere[0].ablauf.runde = 0;
        const Monitorfolge g = monitorfolge(v, {}, kHeute);
        const Bildschirm *l = erster(g, Bildschirmart::Auslosung);
        QVERIFY(l);
        QCOMPARE(l->turnier, std::string("Jun. II B Latein / Jug. B Latein"));
    }

    void rundennameEnglisch()
    {
        QCOMPARE(programmrundenName("kleines-finale", false, true), std::string("B final"));
    }

    void hoechstensDreiAbgeschlossene()
    {
        Veranstaltung v = basis();
        for (int i = 0; i < 4; ++i) {
            Turnier t = turnier(v, i + 1, "Turnier " + std::to_string(i + 1), 401 + 10 * i, 3);
            t.runden = {endrunde({401 + 10 * i, 402 + 10 * i, 403 + 10 * i})};
            t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
            t.ablauf.ende = kHeute + "T1" + std::to_string(i) + ":00:00";
            v.turniere.push_back(t);
        }
        const Monitorfolge f = monitorfolge(v, {}, kHeute);
        QCOMPARE(anzahl(f, Bildschirmart::Ergebnis), 3);
        QCOMPARE(f.bildschirme[1].turnier, std::string("Turnier 4")); // zuletzt beendet zuerst
        QCOMPARE(f.bildschirme[3].turnier, std::string("Turnier 2"));
        // Ohne bekanntes Ende hinter allen anderen.
        v.turniere[3].ablauf.ende.clear();
        const Monitorfolge ohne = monitorfolge(v, {}, kHeute);
        QCOMPARE(ohne.bildschirme[1].turnier, std::string("Turnier 3"));
        QCOMPARE(ohne.bildschirme[3].turnier, std::string("Turnier 1"));
    }

    // Das JSON nennt nur Listen, die der Bildschirm hat; den Platz nur beim Ergebnis.
    void jsonNurVorhandeneListen()
    {
        Monitorfolge f;
        f.bildschirme.resize(4);
        f.bildschirme[1].art = Bildschirmart::Qualifizierte;
        f.bildschirme[1].nummern = {7};
        f.bildschirme[2].art = Bildschirmart::Startliste;
        f.bildschirme[2].zeilen = {{"1.", 7, "Name", "Verein"}};
        f.bildschirme[3].art = Bildschirmart::Ergebnis;
        f.bildschirme[3].zeilen = {{"1.", 7, "Name", "Verein"}};
        const QJsonArray b = monitorJson(f)["bildschirme"].toArray();
        for (const char *liste : {"gruppen", "nummern", "zeilen", "bloecke"})
            QVERIFY(!b[0].toObject().contains(QLatin1String(liste)));
        QCOMPARE(b[1]["nummern"].toArray(), (QJsonArray{7}));
        QVERIFY(!b[2]["zeilen"].toArray()[0].toObject().contains(QStringLiteral("platz")));
        QCOMPARE(b[3]["zeilen"].toArray()[0].toObject()["platz"].toString(), QString("1."));
    }

    void seitenumbruch()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "Großes Feld", 1, 30);
        v.turniere = {t};
        Monitorauswahl a;
        a.turnierIds = {1};
        Monitorfolge f = monitorfolge(v, a, kHeute); // Startliste, Vorgabe 8 Zeilen
        // Prüfrunde 2026-12-31, MP-5: Zwölf Namen je Bildschirm waren aus dem Saal nicht zu lesen.
        QCOMPARE(anzahl(f, Bildschirmart::Startliste), 4);
        QCOMPARE(f.bildschirme[1].zeilen.size(), std::size_t(8));
        QCOMPARE(f.bildschirme[4].zeilen.size(), std::size_t(6));
        QCOMPARE(f.bildschirme[4].teil, 4);
        QCOMPARE(f.bildschirme[4].teile, 4);
        a.zeilen = 10;
        QCOMPARE(anzahl(monitorfolge(v, a, kHeute), Bildschirmart::Startliste), 3);
        // R2-DTV-1: Deutsche Meisterschaft vor dem Start ohne Startnummern.
        v.turniere[0].turnierform = "DM";
        const Monitorfolge d = monitorfolge(v, a, kHeute);
        for (const Monitorzeile &z : erster(d, Bildschirmart::Startliste)->zeilen)
            QCOMPARE(z.startnummer, 0);

        // Qualifizierte: höchstens zeilen × 8 Nummern je Bildschirm.
        Veranstaltung w = basis();
        Turnier g = turnier(w, 1, "Großes Feld", 1, 80);
        Runde vr = kreuzrunde(1, 80);
        Runde zr;
        zr.art = Rundenart::Zwischenrunde;
        for (int nr = 1; nr <= 40; ++nr)
            zr.startnummern.push_back(nr);
        g.runden = {vr, zr};
        g.ablauf.zustand = Ablaufzustand::Laeuft;
        g.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        g.ablauf.runde = 1;
        w.turniere = {g};
        Monitorauswahl b;
        b.zeilen = 4; // 32 Nummern je Bildschirm
        f = monitorfolge(w, b, kHeute);
        QCOMPARE(anzahl(f, Bildschirmart::Qualifizierte), 2);
        QCOMPARE(f.bildschirme[1].nummern.size(), std::size_t(32));
        QCOMPARE(f.bildschirme[2].nummern.size(), std::size_t(8));
        QCOMPARE(f.bildschirme[1].ueberschrift, std::string("Qualifiziert für die 1. Zwischenrunde"));
    }

    void flaechenfilter()
    {
        Veranstaltung v = basis();
        v.flaechen = {Flaeche{1, "A", "", 0, 0, ""}, Flaeche{2, "B", "", 0, 0, ""}};
        for (int i = 0; i < 2; ++i) {
            Turnier t = turnier(v, i + 1, i == 0 ? "Auf Fläche A" : "Auf Fläche B", 501 + 10 * i, 3);
            t.flaecheId = i + 1;
            t.runden = {endrunde({501 + 10 * i, 502 + 10 * i, 503 + 10 * i})};
            t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
            v.turniere.push_back(t);
        }
        Monitorauswahl a;
        QCOMPARE(anzahl(monitorfolge(v, a, kHeute), Bildschirmart::Ergebnis), 2);
        a.flaecheId = 2;
        const Monitorfolge f = monitorfolge(v, a, kHeute);
        QCOMPARE(anzahl(f, Bildschirmart::Ergebnis), 1);
        QCOMPARE(erster(f, Bildschirmart::Ergebnis)->turnier, std::string("Auf Fläche B"));
    }

    void ausdruecklicheTurnierwahl()
    {
        Veranstaltung v = basis();
        Turnier fertig = turnier(v, 1, "Gestern fertig", 601, 3);
        fertig.datum = "2026-12-19";
        fertig.runden = {endrunde({601, 602, 603})};
        fertig.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        Turnier spaeter = turnier(v, 2, "Heute später", 611, 4);
        Turnier laeuft = turnier(v, 3, "Läuft noch", 621, 3);
        laeuft.runden = {endrunde({621, 622, 623})};
        laeuft.ablauf.zustand = Ablaufzustand::Laeuft;
        laeuft.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        laeuft.ablauf.runde = 0;
        v.turniere = {fertig, spaeter, laeuft};

        // Automatik: gestern nicht, nicht begonnen ohne Startliste, Endrunde ohne Abschluss nicht.
        QVERIFY(monitorfolge(v, {}, kHeute).bildschirme.empty());

        Monitorauswahl a;
        a.turnierIds = {2, 1, 3, 2};
        const Monitorfolge f = monitorfolge(v, a, kHeute);
        QCOMPARE(f.bildschirme.size(), std::size_t(3)); // Titel, Startliste, Ergebnis
        QCOMPARE(f.bildschirme[1].art, Bildschirmart::Startliste);
        QCOMPARE(f.bildschirme[1].turnier, std::string("Heute später"));
        QCOMPARE(f.bildschirme[2].art, Bildschirmart::Ergebnis);
        QCOMPARE(f.bildschirme[2].turnier, std::string("Gestern fertig"));

        a.titel = false;
        QCOMPARE(monitorfolge(v, a, kHeute).bildschirme.size(), std::size_t(2));
    }

    void parameter()
    {
        Monitorauswahl a = monitorauswahlAus(QUrlQuery(QStringLiteral("turniere=3,x,-1,4&flaeche=abc&zeilen=999&listen=foo")));
        QCOMPARE(a.turnierIds, (std::vector<int>{3, 4}));
        QCOMPARE(a.flaecheId, 0);
        QCOMPARE(a.zeilen, 30);
        QVERIFY(a.titel && a.auslosung && a.qualifizierte && a.ergebnis && !a.ausgeschiedene); // Vorgabe
        a = monitorauswahlAus(QUrlQuery(QStringLiteral("listen=ergebnis,ausgeschiedene&flaeche=2&zeilen=2")));
        QVERIFY(a.ergebnis && a.ausgeschiedene && !a.titel && !a.auslosung && !a.qualifizierte);
        QCOMPARE(a.flaecheId, 2);
        QCOMPARE(a.zeilen, 4);
    }

    void version()
    {
        Veranstaltung v = basis();
        Turnier t = turnier(v, 1, "Hgr. B Standard", 301, 3);
        t.runden = {endrunde({301, 302, 303})};
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        v.turniere = {t};
        const QString eins = monitorVersion(monitorfolge(v, {}, kHeute));
        QCOMPARE(monitorVersion(monitorfolge(v, {}, kHeute)), eins);
        QCOMPARE(eins.size(), 16);
        // Änderung außerhalb des Gezeigten (Verbands-ID): gleiche Version.
        v.starter[0].partner.dtvId = "anders";
        QCOMPARE(monitorVersion(monitorfolge(v, {}, kHeute)), eins);
        // Geänderter Inhalt: neue Version.
        v.starter[0].verein.name = "TSC Neu";
        QVERIFY(monitorVersion(monitorfolge(v, {}, kHeute)) != eins);
    }

    void endpunkt()
    {
        // Gezeigt: abgeschlossenes Turnier 1. Nicht gezeigt: Turnier 2 (läuft,
        // Endrunde gewertet, Siegerehrung steht aus) mit eigenen Startern.
        const QString heute = QDate::currentDate().toString(Qt::ISODate);
        Veranstaltung v = basis();
        v.datumVon = v.datumBis = heute.toStdString();
        Turnier t = turnier(v, 1, "Hgr. B Standard", 301, 3);
        t.datum = heute.toStdString();
        t.runden = {endrunde({301, 302, 303})};
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        Turnier geheim = turnier(v, 2, "Geheimes Finale", 701, 0);
        for (int nr = 701; nr <= 703; ++nr)
            meldeStarter(v, geheim, nr, "Verborgener Verein");
        geheim.datum = heute.toStdString();
        geheim.runden = {endrunde({701, 702, 703})};
        geheim.ablauf.zustand = Ablaufzustand::Laeuft;
        geheim.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        geheim.ablauf.runde = 0;
        v.turniere = {t, geheim};

        Webserver server;
        quint16 port = 0;
        for (int versuch = 0; versuch < 20 && !port; ++versuch) {
            QTcpServer probe;
            if (!probe.listen(QHostAddress::LocalHost, 0))
                continue;
            const quint16 p = probe.serverPort();
            probe.close();
            if (server.starte(p))
                port = p;
        }
        QVERIFY(port != 0);
        server.setzeVeranstaltung(v);

        QNetworkAccessManager netz;
        const auto hole = [&](const QString &pfad, QByteArray *inhalt, QNetworkReply **antwort) {
            QNetworkReply *r = netz.get(QNetworkRequest(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(pfad))));
            QSignalSpy fertig(r, &QNetworkReply::finished);
            QVERIFY(fertig.wait(5000));
            *inhalt = r->readAll();
            *antwort = r;
        };
        QByteArray roh;
        QNetworkReply *r = nullptr;
        hole(QStringLiteral("/api/monitor"), &roh, &r);
        QCOMPARE(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
        QVERIFY(r->header(QNetworkRequest::ContentTypeHeader).toString().startsWith("application/json"));
        QCOMPARE(r->rawHeader("X-Content-Type-Options"), QByteArray("nosniff"));
        QVERIFY(r->rawHeader("Cache-Control").contains("no-store"));
        r->deleteLater();

        hole(QStringLiteral("/api/monitor?sprache=en"), &roh, &r);
        r->deleteLater();
        const QJsonObject en = QJsonDocument::fromJson(roh).object();
        QCOMPARE(en["titel"].toString(), QString("Winterball (Testdaten)"));
        const QJsonObject bild = en["bildschirme"].toArray().last().toObject();
        QCOMPARE(bild["turnier"].toString(), QString("Adult B Standard"));
        QCOMPARE(bild["ueberschrift"].toString(), QString("Final result"));
        QCOMPARE(bild["untertitel"].toString(), QString("3 entrants"));
        QCOMPARE(bild["zeilen"].toArray()[0].toObject()["platz"].toString(), QString("1"));
        QCOMPARE(bild["zeilen"].toArray()[0].toObject()["name"].toString(), QString("Pat301 Muster / Kim301 Probe"));
        hole(QStringLiteral("/api/monitor"), &roh, &r);
        r->deleteLater();

        const QJsonObject o = QJsonDocument::fromJson(roh).object();
        QCOMPARE(o["titel"].toString(), QString("Winterball (Testdaten)"));
        QCOMPARE(o["version"].toString().size(), 16);
        const QJsonArray b = o["bildschirme"].toArray();
        QCOMPARE(b.size(), 2);
        QCOMPARE(b[0].toObject()["art"].toString(), QString("titel"));
        QCOMPARE(b[1].toObject()["art"].toString(), QString("ergebnis"));
        QCOMPARE(b[1].toObject()["zeilen"].toArray()[0].toObject()["platz"].toString(), QString("1."));

        // Nur Gezeigtes: keine Wertungen, Kreuze, Summen, Verbands-IDs, kein fremdes Turnier.
        for (const char *verboten : {"wertungen", "kreuz", "summe", "tanzplaetze", "dtvId", "DTV-GEHEIM", "Geheimes Finale",
                                     "Verborgener Verein", "Pat701"})
            QVERIFY2(!roh.contains(verboten), verboten);

        // Ausdrückliche Wahl des nicht abgeschlossenen Turniers: weiterhin kein Ergebnis.
        hole(QStringLiteral("/api/monitor?turniere=2&listen=ergebnis,titel"), &roh, &r);
        r->deleteLater();
        QVERIFY(!roh.contains("Pat701"));
        QCOMPARE(QJsonDocument::fromJson(roh).object()["bildschirme"].toArray().size(), 0);

        // Ungültige Parameter: Vorgabe, keine Fehlermeldung.
        hole(QStringLiteral("/api/monitor?turniere=abc&zeilen=x&listen=%3Cb%3E&flaeche=-3"), &roh, &r);
        QCOMPARE(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
        r->deleteLater();
        QCOMPARE(QJsonDocument::fromJson(roh).object()["bildschirme"].toArray().size(), 2);

        // R2-MOD-3: Ohne gewählte Sprache ist der Bildschirm eines WDSF-Turniers englisch, mit gewählter gilt sie für alle.
        Veranstaltung wdsf = v;
        wdsf.turniere[0].turnierform = "WDSF Open";
        server.setzeVeranstaltung(wdsf);
        const auto letzter = [&](const char *pfad) {
            hole(QLatin1String(pfad), &roh, &r);
            r->deleteLater();
            return QJsonDocument::fromJson(roh).object()["bildschirme"].toArray().last().toObject();
        };
        QCOMPARE(letzter("/api/monitor")["sprache"].toString(), QString("en"));
        QCOMPARE(letzter("/api/monitor")["ueberschrift"].toString(), QString("Final result"));
        QVERIFY(!letzter("/api/monitor?sprache=de").contains("sprache"));
        QVERIFY(letzter("/api/monitor?sprache=de")["ueberschrift"].toString() != QString("Final result"));

        // Unverändertes Modell: gleiche Version.
        const QString version = o["version"].toString();
        server.setzeVeranstaltung(v);
        hole(QStringLiteral("/api/monitor"), &roh, &r);
        r->deleteLater();
        QCOMPARE(QJsonDocument::fromJson(roh).object()["version"].toString(), version);

        server.stoppe();
    }
};

QTEST_GUILESS_MAIN(TstMonitor)
#include "tst_monitor.moc"
