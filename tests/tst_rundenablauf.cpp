// Tests für Rundenablauf (src/kern/rundenablauf.*), Auslosung
// (src/kern/auslosung.*) und die Absicherung von werteVorrunde bei Tänzen mit
// verschieden vielen Startern. Alle Fälle sind SELBST KONSTRUIERT; die
// Paarzahl-Grenzen stammen aus TSO F I 6.5.1.1 und der Tabelle 6.5.4.6.

#include "testregelwerk.h"
#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/vorrunde.h"

#include <QRegularExpression>
#include <QScopeGuard>
#include <QFile>
#include <QDir>
#include <QtTest>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

using namespace tz;
using Kreuze = std::vector<std::vector<std::vector<int>>>; // [tanz][starter][wr]
using Liste = std::vector<int>;

namespace sterntest {

Turnier sternTurnier(const std::string &form, int paare, int einStern, int zweiSterne = 0)
{
    Turnier t;
    t.turnierform = form;
    t.turnierart = "Standard";
    for (int i = 1; i <= paare; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = 100 + i;
        m.gesetztFuerRunde = i <= einStern ? 2 : i <= einStern + zweiSterne ? 3 : 0;
        t.meldungen.push_back(m);
    }
    return t;
}

// Kreuzsummen absteigend nach Startnummer (kleinste Nummer = meiste Kreuze),
// `letzter` bekommt die wenigsten.
void setzeKreuze(Runde &r, int letzter = 0)
{
    r.eingabeart = Eingabeart::Kreuzsumme;
    r.kreuzsummen.assign(r.startnummern.size(), 0);
    for (std::size_t i = 0; i < r.startnummern.size(); ++i)
        r.kreuzsummen[i] = r.startnummern[i] == letzter ? 1 : 1000 - r.startnummern[i];
}

} // namespace sterntest
using namespace sterntest;

namespace {

// Kurzform einer Rundenfolge, z. B. "V30/24 Z24/12 Z12/6 E6", General Look "G6".
std::string kurz(const std::vector<GeplanteRunde> &folge)
{
    std::string s;
    for (const auto &r : folge) {
        if (!s.empty())
            s += ' ';
        if (r.generalLook)
            s += 'G';
        else if (r.art == Rundenart::Vorrunde)
            s += 'V';
        else if (r.art == Rundenart::Zwischenrunde)
            s += 'Z';
        else
            s += 'E';
        s += std::to_string(r.paare);
        if (r.kreuze > 0)
            s += '/' + std::to_string(r.kreuze);
    }
    return s;
}

int zwischenrunden(const std::vector<GeplanteRunde> &folge)
{
    return static_cast<int>(std::count_if(folge.begin(), folge.end(), [](const GeplanteRunde &r) {
        return r.art == Rundenart::Zwischenrunde;
    }));
}

// Ein Tanz, ein Wertungsrichter je Kreuz: Starter i bekommt summen[i] Kreuze.
Vorrundenergebnis ergebnis(const Liste &summen)
{
    int wr = 1;
    for (int s : summen)
        wr = std::max(wr, s);
    std::vector<std::vector<int>> tanz;
    for (int summe : summen) {
        std::vector<int> zeile(wr, 0);
        for (int i = 0; i < summe; ++i)
            zeile[i] = 1;
        tanz.push_back(zeile);
    }
    return werteVorrunde({tanz}, 0);
}

Rundenlage lage(int vorrunde, int zwischenrunden)
{
    Rundenlage l;
    l.paareDerVorrunde = vorrunde;
    l.getanzteZwischenrunden = zwischenrunden;
    return l;
}

// Absteigende, paarweise verschiedene Kreuzsummen n-1 … 0.
Liste verschieden(int n)
{
    Liste l;
    for (int i = n - 1; i >= 0; --i)
        l.push_back(i);
    return l;
}

} // namespace

class TstRundenablauf : public QObject
{
    Q_OBJECT

private slots:
    // --- Rundenfolge (6.5.1.1, 6.5.4.1, 6.5.4.6) ---

    void ausdruckMittenInDenRundenZaehltNicht()
    {
        Turnier t;
        for (const auto &[schritt, zaehlt] : std::initializer_list<std::pair<Ablaufschritt, bool>>{
                 {Ablaufschritt::Pruefung, true}, {Ablaufschritt::Checkin, false}, {Ablaufschritt::Wertung, false},
                 {Ablaufschritt::Qualifikation, false}, {Ablaufschritt::Endrundenergebnis, true}, {Ablaufschritt::Turnierende, true}}) {
            t.ablauf.schritt = schritt;
            QCOMPARE(ausdruckZaehlt(t), zaehlt);
        }
    }

    void rundenfolge_data()
    {
        QTest::addColumn<int>("paare");
        QTest::addColumn<QString>("erwartet");
        QTest::newRow("1 Paar: kein Turnier") << 1 << "";
        QTest::newRow("2: General Look") << 2 << "G2 E2";
        QTest::newRow("6: General Look") << 6 << "G6 E6";
        QTest::newRow("7") << 7 << "V7/6 E6";
        QTest::newRow("12") << 12 << "V12/6 E6";
        QTest::newRow("13") << 13 << "V13/12 Z12/6 E6";
        QTest::newRow("24") << 24 << "V24/12 Z12/6 E6";
        QTest::newRow("25") << 25 << "V25/18 Z18/12 Z12/6 E6";
        QTest::newRow("29") << 29 << "V29/18 Z18/12 Z12/6 E6";
        QTest::newRow("30") << 30 << "V30/24 Z24/12 Z12/6 E6";
        QTest::newRow("48") << 48 << "V48/24 Z24/12 Z12/6 E6";
        QTest::newRow("49") << 49 << "V49/36 Z36/24 Z24/12 Z12/6 E6";
        QTest::newRow("59") << 59 << "V59/36 Z36/24 Z24/12 Z12/6 E6";
        QTest::newRow("60") << 60 << "V60/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("96") << 96 << "V96/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("97") << 97 << "V97/80 Z80/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("113") << 113 << "V113/80 Z80/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("114") << 114 << "V114/96 Z96/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("192") << 192 << "V192/96 Z96/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("193: jenseits der Tabelle") << 193 << "";
    }

    void rundenfolge()
    {
        QFETCH(int, paare);
        QFETCH(QString, erwartet);
        // Fassung bis 31.12.2026
        QCOMPARE(QString::fromStdString(kurz(schlageRundenfolgeVor(paare, true, "2026"))), erwartet);
    }

    void rundenfolge2027_data()
    {
        QTest::addColumn<int>("paare");
        QTest::addColumn<QString>("erwartet");
        // TSO 2027 F I 6.5.4.6; ab 60 Paaren geändert, Fortsetzung über 48-24-12-6
        QTest::newRow("59") << 59 << "V59/36 Z36/24 Z24/12 Z12/6 E6";
        QTest::newRow("60") << 60 << "V60/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("79") << 79 << "V79/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("80") << 80 << "V80/60 Z60/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("96") << 96 << "V96/60 Z60/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("97") << 97 << "V97/80 Z80/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("114") << 114 << "V114/96 Z96/60 Z60/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("144") << 144 << "V144/120 Z120/80 Z80/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("192") << 192 << "V192/120 Z120/80 Z80/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("193: Annahme") << 193 << "V193/144 Z144/96 Z96/48 Z48/24 Z24/12 Z12/6 E6";
        QTest::newRow("289: jenseits der Tabelle") << 289 << "";
    }

    void rundenfolge2027()
    {
        QFETCH(int, paare);
        QFETCH(QString, erwartet);
        QCOMPARE(QString::fromStdString(kurz(schlageRundenfolgeVor(paare, true, "2027"))), erwartet);
        // ohne Datum gilt die aktuelle Fassung
        QCOMPARE(QString::fromStdString(kurz(schlageRundenfolgeVor(paare))), erwartet);
    }

    void zahlDerZwischenrundenNach6511()
    {
        // Fassung 2026: ab 49 Paaren dritte, ab 97 vierte Zwischenrunde
        const std::string alt = "2026"; // Fassung (ADR 2026-12-19), nicht Datum
        QCOMPARE(zwischenrunden(schlageRundenfolgeVor(48, true, alt)), 2);
        QCOMPARE(zwischenrunden(schlageRundenfolgeVor(49, true, alt)), 3);
        QCOMPARE(zwischenrunden(schlageRundenfolgeVor(96, true, alt)), 3);
        QCOMPARE(zwischenrunden(schlageRundenfolgeVor(97, true, alt)), 4);
        // Fassung 2027 (6.5.1.1): ab 49 dritte, ab 80 vierte (mindestens)
        QCOMPARE(zwischenrunden(schlageRundenfolgeVor(48)), 2);
        QCOMPARE(zwischenrunden(schlageRundenfolgeVor(49)), 3);
        QCOMPARE(zwischenrunden(schlageRundenfolgeVor(79)), 3);
        QCOMPARE(zwischenrunden(schlageRundenfolgeVor(80)), 4);
        for (int n = 80; n <= 192; ++n)
            QVERIFY(zwischenrunden(schlageRundenfolgeVor(n)) >= 4);
    }

    // Digi-Seiten auf Englisch: „Semi-final“ nur für die Runde vor der Endrunde,
    // auch wenn die Endrunde noch nicht angelegt ist.
    void englischeRundennamen()
    {
        const Regelwerk regeln = tso("2027");
        const auto runde = [](Rundenart art, int paare) {
            Runde r;
            r.art = art;
            for (int i = 1; i <= paare; ++i)
                r.startnummern.push_back(i);
            return r;
        };
        Turnier t;
        t.runden = {runde(Rundenart::Vorrunde, 30)};
        QCOMPARE(rundenNameEnglisch(t, 0, regeln), std::string("First round"));
        t.runden.push_back(runde(Rundenart::Zwischenrunde, 24)); // Plan: 30 – 24 – 12 – 6
        QCOMPARE(rundenNameEnglisch(t, 1, regeln), std::string("Intermediate round 1"));
        t.runden.push_back(runde(Rundenart::Zwischenrunde, 12));
        QCOMPARE(rundenNameEnglisch(t, 2, regeln), std::string("Semi-final"));
        t.runden.push_back(runde(Rundenart::Endrunde, 6));
        QCOMPARE(rundenNameEnglisch(t, 1, regeln), std::string("Intermediate round 1"));
        QCOMPARE(rundenNameEnglisch(t, 2, regeln), std::string("Semi-final"));
        QCOMPARE(rundenNameEnglisch(t, 3, regeln), std::string("Final"));
    }

    // WDSF (Rules E.8.1.1): „Halbfinale“ vor der Endrunde, davor „Viertelfinale“; beim DTV gezählte Zwischenrunden.
    void wdsfRundennamen()
    {
        const auto turnier = [](const char *form, std::vector<int> paare, bool mitEndrunde) {
            Turnier t;
            t.turnierform = form;
            for (std::size_t i = 0; i < paare.size(); ++i) {
                Runde r;
                r.art = i == 0 ? Rundenart::Vorrunde : mitEndrunde && i + 1 == paare.size() ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
                for (int n = 1; n <= paare[i]; ++n)
                    r.startnummern.push_back(n);
                t.runden.push_back(r);
            }
            return t;
        };
        const auto namen = [](const Turnier &t) {
            std::string s;
            for (int i = 0; i < static_cast<int>(t.runden.size()); ++i)
                s += (i ? "|" : "") + rundenName(t, i);
            return QString::fromStdString(s);
        };
        const char *w = "WDSF World Open";
        QCOMPARE(namen(turnier(w, {60, 48, 24, 12, 6}, true)), QStringLiteral("Vorrunde|1. Zwischenrunde|Viertelfinale|Halbfinale|Endrunde"));
        QCOMPARE(namen(turnier(w, {17, 12, 6}, true)), QStringLiteral("Vorrunde|Halbfinale|Endrunde"));
        QCOMPARE(namen(turnier(w, {10, 6}, true)), QStringLiteral("Vorrunde|Endrunde"));
        // Nächste Runde noch nicht angelegt: Paarzahl, auch mit Gleichstand (HB 4.2).
        QCOMPARE(namen(turnier(w, {60, 48}, false)), QStringLiteral("Vorrunde|1. Zwischenrunde"));
        QCOMPARE(namen(turnier(w, {60, 48, 25}, false)), QStringLiteral("Vorrunde|1. Zwischenrunde|Viertelfinale"));
        QCOMPARE(namen(turnier(w, {60, 48, 25, 13}, false)), QStringLiteral("Vorrunde|1. Zwischenrunde|Viertelfinale|Halbfinale"));
        QCOMPARE(namen(turnier("OT", {60, 48, 24, 12, 6}, true)),
                 QStringLiteral("Vorrunde|1. Zwischenrunde|2. Zwischenrunde|3. Zwischenrunde|Endrunde"));
        const Turnier t = turnier(w, {60, 48, 24, 12}, false);
        QCOMPARE(rundenNameEnglisch(t, 3, tso("2027")), std::string("Semi-final"));
        QCOMPARE(rundenNameEnglisch(t, 2, tso("2027")), std::string("Quarter-final"));
        QCOMPARE(turnierstand(t).kurz, std::string("HF: 12"));
        QCOMPARE(rundeMitArtikel("Halbfinale"), std::string("das Halbfinale"));
        QCOMPARE(rundeMitArtikel("Halbfinale", true), std::string("dem Halbfinale"));
        QCOMPARE(rundeMitArtikel("Großes Finale"), std::string("das Große Finale"));
        QCOMPARE(rundeMitArtikel("Großes Finale", true), std::string("dem Großen Finale"));
        QCOMPARE(rundeMitArtikel("Endrunde", true), std::string("der Endrunde"));
    }

    void endrundeOhneGeneralLook()
    {
        QCOMPARE(QString::fromStdString(kurz(schlageRundenfolgeVor(5, false))), QString("E5"));
        // ab 7 Paaren ändert der Schalter nichts
        QCOMPARE(kurz(schlageRundenfolgeVor(7, false)), kurz(schlageRundenfolgeVor(7)));
    }

    // ADR 2026-12-19: Regelwerksfassung je Veranstaltung, Datum bestimmt nur die Vorgabe.
    void regelfassung()
    {
        // Dieselbe Paarzahl ≥ 60: Fassung entscheidet, nicht das heutige Datum.
        for (int paare : {80, 144}) {
            QVERIFY(kreuzvorgabeErsteRunde(paare, "2026") != kreuzvorgabeErsteRunde(paare, "2027"));
        }
        QCOMPARE(kreuzvorgabeErsteRunde(80, "2026"), 48);
        QCOMPARE(kreuzvorgabeErsteRunde(80, "2027"), 60);
        // Vorgabe aus dem Datum
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2026-12-19"), std::string("2026"));
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2026-12-31"), std::string("2026"));
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2027-01-01"), std::string("2027"));
        QCOMPARE(fassungFuerDatum(Verband::DTV, ""), neuesteFassung(Verband::DTV));
        // WDSF: seit 2026-12-20 liegen wdsf-2025/2026.json bei (Herkunft offen, siehe
        // docs/offene-punkte.md, „WDSF-Fassungen 2025/2026“); entfallen sie, gilt für 2026 wieder 2027.
        QCOMPARE(fassungFuerDatum(Verband::WDSF, "2026-05-01"), std::string("2026"));
        QCOMPARE(fassungFuerDatum(Verband::WDSF, "2027-05-01"), std::string("2027"));
        QCOMPARE(fassungFuerDatum(Verband::WDSF, "2031-05-01"), std::string("2027")); // letzte vorhandene
        QVERIFY(fassungsgrenze("2026-12-31", "2027-01-02"));
        QVERIFY(!fassungsgrenze("2027-01-01", "2027-06-30"));
        // „Solange es kein aktuelles Regelwerk gibt, gilt das letzte vorhandene“ (Nutzer 2026-12-19).
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2030-06-01"), std::string("2027"));
        QVERIFY(!waehleFassungFuerDatum(Verband::DTV, "2030-06-01").ersatz); // 2027 trägt kein Ende
        // TSO 2026 trägt kein gueltigAb (nach hinten unbegrenzt): 2025 → 2026 ohne Ersatz.
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2025-03-01"), std::string("2026"));
        QVERIFY(!waehleFassungFuerDatum(Verband::DTV, "2025-03-01").ersatz);
        {   // Vor der ältesten WDSF-Fassung (heute 2025, ab 2025-01-01) gilt die älteste, mit Hinweis
            const Fassungswahl w = waehleFassungFuerDatum(Verband::WDSF, "2024-03-01");
            QCOMPARE(w.kennung, std::string("2025"));
            QVERIFY(w.ersatz);
            QVERIFY(QString::fromStdString(w.hinweis).contains(QStringLiteral("älteste vorhandene")));
        }
        QVERIFY(pruefeFassungsfolge().empty()); // mitgelieferte Dateien überlappen nicht
        Veranstaltung v;
        v.datumVon = "2026-12-19";
        belegeRegelwerkVor(v);
        QCOMPARE(v.regelwerk.tso, std::string("2026"));
        Veranstaltung w;
        w.datumVon = "2027-03-01";
        belegeRegelwerkVor(w);
        QCOMPARE(w.regelwerk.tso, std::string("2027"));
        // Gespeicherte Fassung gilt, auch wenn das Datum anderes sagt.
        w.regelwerk.tso = "2026";
        Turnier t;
        t.turnierform = "OT";
        QCOMPARE(regelnDesTurniers(w, t).fassung, std::string("2026"));
        QCOMPARE(regelwerkVermerk(w, t), std::string("nach TSO 2026"));
        // Verband entscheidet das Turnier.
        t.zulassung = "WDSF Open";
        QCOMPARE(regelwerkDesTurniers(w, t).verband, Verband::WDSF);
        QCOMPARE(regelwerkDesTurniers(w, t).fassung, std::string("2027"));
        QCOMPARE(regelwerkDatei(Verband::DTV, "2026"), std::string("dtv-tso-2026.json"));
    }

    void kreuzvorgabe()
    {
        QCOMPARE(kreuzvorgabeErsteRunde(6), 0);
        QCOMPARE(kreuzvorgabeErsteRunde(7), 6);
        QCOMPARE(kreuzvorgabeErsteRunde(24), 12);
        QCOMPARE(kreuzvorgabeErsteRunde(25), 18);
        QCOMPARE(kreuzvorgabeErsteRunde(113), 80);
        QCOMPARE(kreuzvorgabeErsteRunde(114), 96);
        QCOMPARE(kreuzvorgabeErsteRunde(193), 144); // Annahme
        QCOMPARE(kreuzvorgabeErsteRunde(289), 0);
        // geänderte Zeilen der Fassung 2027 gegenüber 2026
        QCOMPARE(kreuzvorgabeErsteRunde(144), 120);
        QCOMPARE(kreuzvorgabeErsteRunde(144, "2026"), 96);
        QCOMPARE(kreuzvorgabeErsteRunde(80), 60);
        QCOMPARE(kreuzvorgabeErsteRunde(80, "2026"), 48);
        QCOMPARE(kreuzvorgabeErsteRunde(79), 48);
    }

    // WDSF Competition Management 2025 V2a, Blatt „WDSF Open only“ (regeln.runden.wdsfOpen
    // der Fassung 2027). Paarzahlen und Startnummern erfunden.
    void wdsfOpenTabelle()
    {
        const Regelwerk *w = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(w);
        // Kreuze je Runde, Endrunde als negative Paarzahl.
        const auto plan = [&](int paare, int gesetzte) {
            std::vector<int> z;
            for (const GeplanteRunde &r : wdsfOpenRundenfolge(paare, gesetzte, *w))
                z.push_back(r.art == Rundenart::Endrunde ? -r.paare : r.kreuze);
            return z;
        };
        QCOMPARE(plan(6, 0), (std::vector<int>{-6}));
        QVERIFY(plan(6, 1).empty()); // Freilos ohne Kreuzrunde passt nicht
        QCOMPARE(plan(11, 0), (std::vector<int>{6, -6}));
        QCOMPARE(plan(12, 0), (std::vector<int>{6, -6}));         // Management 1.2
        QCOMPARE(plan(20, 0), (std::vector<int>{12, 6, -6}));     // Management 1.4
        QCOMPARE(plan(24, 0), (std::vector<int>{12, 6, -6}));
        QCOMPARE(plan(25, 0), (std::vector<int>{24, 12, 6, -6}));
        QCOMPARE(plan(86, 0), (std::vector<int>{48, 24, 12, 6, -6}));
        QCOMPARE(plan(86, 12), (std::vector<int>{36, 24, 12, 6, -6})); // Freilose vom ersten Ziel ab
        QCOMPARE(wdsfOpenRundenfolge(86, 12, *w).front().paare, 74);
        QCOMPARE(plan(192, 0).front(), 96);
        QCOMPARE(plan(193, 0), (std::vector<int>{156, 96, 48, 24, 12, 6, -6})); // Management 1.11: Vorschlag (tst_wdsfarten)
        QVERIFY(plan(385, 0).empty());
        QVERIFY(plan(12, 5).empty());  // weniger als 2 Kreuze: abgelehnt

        Turnier t;
        t.turnierform = "WDSF Open";
        t.turnierart = "Latein";
        QVERIFY(istWdsfOpenPaarturnier(t));
        for (int i = 1; i <= 30; ++i) {
            Meldung m;
            m.startnummer = 100 + i;
            m.anwesenheit = i <= 28 ? Anwesenheit::Anwesend : Anwesenheit::Offen;
            m.gesetztFuerRunde = i <= 3 || i == 30 ? 2 : 0; // 101–103 anwesend, 130 nicht
            t.meldungen.push_back(m);
        }
        QCOMPARE(wdsfGesetztePaare(t, true), (std::vector<int>{101, 102, 103}));
        QCOMPARE(wdsfGesetztePaare(t, false), (std::vector<int>{101, 102, 103, 130}));
        const auto feld = starterfeldErsteRunde(t, true, *w);
        QCOMPARE(feld.size(), std::size_t(25));
        QVERIFY(std::find(feld.begin(), feld.end(), 101) == feld.end());
        {   // Check-in zeigt die Freilose (gemeldet, auch nicht anwesende)
            Veranstaltung v;
            v.datumVon = "2027-03-01";
            t.ablauf.schritt = Ablaufschritt::Checkin;
            const auto h = schrittHinweise(v, t, {}, "2027-03-01T08:00:00");
            QVERIFY(std::any_of(h.begin(), h.end(), [](const std::string &s) {
                return s.find("4 Paare haben ein Freilos") != std::string::npos
                       && s.find("101, 102, 103, 130") != std::string::npos;
            }));
        }
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, true, *w, &fehler), fehler.c_str());
        QCOMPARE(t.runden.front().startnummern.size(), std::size_t(25));
        QCOMPARE(t.runden.front().zuQualifizieren, 24 - 4); // 29 Paare: erstes Ziel 24, 4 Freilose, auch ohne Check-in von 130
        // Die Gesetzten steigen in der zweiten Runde ein (nur die anwesenden).
        QCOMPARE(wdsfGesetzteInFolgerunde(t, 0, *w), (std::vector<int>{101, 102, 103}));
        QVERIFY(wdsfGesetzteInFolgerunde(t, 1, *w).empty());
        const auto rest = rundenplanDesTurniers(t, true, *w);
        QVERIFY(!rest.empty());
        QCOMPARE(rest.front().kreuze, 20);

        // Solo und DTV: gesetzte Paare ändern das Starterfeld nicht.
        Turnier o = t;
        o.runden.clear();
        o.turnierform = "WDSF World Open";
        QVERIFY(!istWdsfOpenPaarturnier(o));
        QVERIFY(nachWdsfPlan(o, *w)); // allgemeine Tabelle, Freilose ebenso
        QCOMPARE(starterfeldErsteRunde(o, true, *w).size(), std::size_t(25));
        o.wettbewerbsart = "Solo";
        QVERIFY(!nachWdsfPlan(o, *w));
        QCOMPARE(starterfeldErsteRunde(o, true, *w).size(), std::size_t(28));
        o.wettbewerbsart.clear();
        Turnier d = o;
        d.turnierform = "OT";
        QCOMPARE(starterfeldErsteRunde(d, true, tso("2027")).size(), std::size_t(28));
        QVERIFY(wdsfGesetzteInFolgerunde(d, 0, tso("2027")).empty());
    }

    // Prüfrunde 3, WC3-2: Freilose ohne Check-in ändern die Kreuzvorgabe nicht und werden vor der zweiten Runde genannt.
    void wdsfFreiloseOhneCheckin()
    {
        const Regelwerk *w = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(w);
        Veranstaltung v;
        v.datumVon = "2027-03-01";
        v.regelwerk.wdsf = "2027";
        for (const char *form : {"WDSF Open", "WDSF World Open", "WDSF WM"}) {
            const auto feld = [&](Anwesenheit frei) { // 48 in der ersten Runde, 6 Freilose: 201 bis 206
                Turnier t;
                t.turnierform = form;
                t.zulassung = form;
                t.turnierart = "Latein";
                t.startgruppe = "Adult";
                for (int i = 1; i <= 54; ++i) {
                    Meldung m;
                    m.starterId = i;
                    m.startnummer = i <= 48 ? 100 + i : 152 + i;
                    m.anwesenheit = i <= 48 ? Anwesenheit::Anwesend : frei;
                    m.gesetztFuerRunde = i <= 48 ? 0 : 2;
                    t.meldungen.push_back(m);
                }
                return t;
            };
            const auto genannt = [&](Turnier t, Ablaufschritt s) {
                t.ablauf.schritt = s;
                t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
                const auto h = schrittHinweise(v, t, {}, "2027-03-01T08:00:00");
                return std::any_of(h.begin(), h.end(), [](const std::string &x) { return x.find("Noch nicht eingecheckte Paare mit Freilos (201, 202, 203, 204, 205, 206)") != std::string::npos; });
            };
            std::string f;
            Turnier offen = feld(Anwesenheit::Offen), da = feld(Anwesenheit::Anwesend), weg = feld(Anwesenheit::FehltUnentschuldigt);
            QVERIFY(genannt(offen, Ablaufschritt::Checkin));
            QVERIFY(!genannt(da, Ablaufschritt::Checkin));
            QCOMPARE(rundenplanDesTurniers(offen, true, *w).front().kreuze, rundenplanDesTurniers(da, true, *w).front().kreuze);
            for (Turnier *t : {&offen, &da, &weg})
                QVERIFY2(legeErsteRundeAn(*t, true, *w, &f), f.c_str());
            QCOMPARE(offen.runden[0].startnummern.size(), std::size_t(48));
            QCOMPARE(offen.runden[0].zuQualifizieren, da.runden[0].zuQualifizieren);
            QCOMPARE(offen.runden[0].zuQualifizieren, wdsfRundenfolge(offen, 54, 6, *w).front().kreuze);
            QCOMPARE(weg.runden[0].zuQualifizieren, wdsfRundenfolge(weg, 48, 0, *w).front().kreuze); // fehlend: zählt nicht
            QVERIFY(uneingecheckteGesetzte(weg, 0, *w).empty());
            QVERIFY(genannt(offen, Ablaufschritt::Wertung) && genannt(offen, Ablaufschritt::Qualifikation));
            QVERIFY(!genannt(da, Ablaufschritt::Qualifikation));
            QVERIFY(wdsfGesetzteInFolgerunde(offen, 0, *w).empty()); // Absicht (annahmen.h, STERN-1)
        }
    }

    // „Kennt das Regelwerk nicht“ nur, wenn es stimmt: nicht bei Formen, die es unter einer anderen Wettbewerbsart oder
    // als Grundform führt. Befund R2-WC-2.
    void turnierformNurUnbekanntWennUnbekannt()
    {
        const Regelwerk *neu = findeRegelwerk(Verband::WDSF, "2027"), *alt = findeRegelwerk(Verband::WDSF, "2026");
        QVERIFY(neu && alt);
        const Wettbewerbsart &einzel = *neu->wettbewerbsart("Einzel"), &solo = *neu->wettbewerbsart("SoloWeiblich");
        QVERIFY(turnierformHinweis(*neu, einzel, "WDSF PD Open").empty() && turnierformHinweis(*neu, einzel, "").empty());
        for (const std::string &h : {turnierformHinweis(*neu, solo, "WDSF International Open"), turnierformHinweis(*alt, *alt->wettbewerbsart("Einzel"), "WDSF Open WM")}) {
            QVERIFY2(h.find("nicht geprüft") != std::string::npos && h.find("kennt das Regelwerk nicht") == std::string::npos, h.c_str());
        }
        QVERIFY(turnierformHinweis(*neu, einzel, "WDSF Festival Cup").find("kennt das Regelwerk nicht") != std::string::npos);
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-05-01";
        Turnier t;
        t.id = 1;
        t.wettbewerbsart = "SoloWeiblich";
        t.turnierform = "WDSF International Open";
        t.startgruppe = "Adult";
        t.turnierart = "Latein";
        v.turniere.push_back(t);
        Ablaufkontext k;
        k.wettbewerbsart = &solo;
        bool zahl = false;
        for (const Starthinweis &h : starthinweise(v, v.turniere[0], k)) {
            QVERIFY2(h.text.find("kennt das Regelwerk nicht") == std::string::npos, h.text.c_str());
            zahl = zahl || h.text.find("keine Zahl der Wertungsrichter") != std::string::npos;
        }
        QVERIFY(zahl);
    }

    // Blatt „Any WDSF Competition“: Meisterschaften, Cups, Ranglistenturniere.
    void wdsfTabelle()
    {
        const Regelwerk *w = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(w);
        Turnier t;
        t.turnierform = "WDSF WM";
        t.turnierart = "Standard";
        t.startgruppe = "Adult";
        const auto plan = [&](int paare, int gesetzte = 0) {
            std::vector<int> z;
            for (const GeplanteRunde &r : wdsfRundenfolge(t, paare, gesetzte, *w))
                z.push_back(r.art == Rundenart::Endrunde ? -r.paare : r.kreuze);
            return z;
        };
        using L = std::vector<int>;
        QCOMPARE(plan(6), (L{-6}));
        QCOMPARE(plan(11), (L{6, -6}));
        QCOMPARE(plan(12), (L{10, 6, -6}));
        QCOMPARE(plan(20), (L{16, 12, 6, -6}));
        QCOMPARE(plan(48), (L{38, 24, 12, 6, -6}));
        QCOMPARE(plan(60, 6), (L{42, 24, 12, 6, -6}));
        QCOMPARE(plan(96, 12), (L{62, 48, 24, 12, 6, -6}));
        QCOMPARE(plan(280), (L{192, 96, 48, 24, 12, 6, -6}));
        QCOMPARE(plan(281), plan(280)); // Vorschlag bis 384 Paare
        QVERIFY(plan(385).empty());
        QCOMPARE(wdsfHoechstensGesetzt(t, 48, *w), 0);
        QCOMPARE(wdsfHoechstensGesetzt(t, 96, *w), 12);
        for (const char *offen : {"WDSF Open", "WDSF International Open"}) { // dieselbe Tabelle, nur ohne Redance (Management 2). R2-WR-2
            Turnier o = t;
            o.turnierform = offen;
            QCOMPARE(wdsfHoechstensGesetzt(o, 48, *w), 0);
            QCOMPARE(wdsfHoechstensGesetzt(o, 60, *w), 6);
            QCOMPARE(wdsfHoechstensGesetzt(o, 96, *w), 12);
            QCOMPARE(wdsfHoechstensGesetzt(o, 192, *w), 16);
        }
        // Mindestens die Hälfte je Runde, außer beim Schnitt ins Finale (E.8.1.2).
        for (int n = 7; n <= 384; ++n)
            for (const GeplanteRunde &r : wdsfRundenfolge(t, n, 0, *w))
                if (r.kreuze > 6)
                    QVERIFY2(2 * r.kreuze >= r.paare, qPrintable(QString::number(n)));

        // Ten Dance: höchstens vier Runden (E.8.1.1). WM Adult mit AJS ab dem
        // Viertelfinale; Youth ohne AJS behält in der ersten Runde die Hälfte.
        t.turnierart = "Kombination";
        QCOMPARE(plan(12), (L{10, 6, -6}));
        QCOMPARE(plan(32), (L{24, 12, 6, -6}));
        QCOMPARE(plan(33), (L{24, 12, 6, -6}));
        QCOMPARE(plan(70), (L{24, 12, 6, -6}));
        t.startgruppe = "Youth";
        QCOMPARE(plan(48), (L{24, 12, 6, -6}));
        QCOMPARE(plan(61), (L{31, 12, 6, -6}));
        for (int n = 7; n <= 280; ++n)
            QVERIFY(plan(n).size() <= 4);
        // „using AJS“ gilt dem Turnier: Kreuze bis zum Viertelfinale, AJS erst ab dem Halbfinale (World Open).
        t.turnierform = "WDSF World Open";
        QCOMPARE(plan(60), (L{30, 12, 6, -6})); // Youth: ganz ohne AJS
        t.startgruppe = "Adult";
        QVERIFY(!ajsVorgesehen(*w, t, 60, false).vorgesehen && !ajsVorgesehen(*w, t, 24, false).vorgesehen && ajsVorgesehen(*w, t, 12, false).vorgesehen);
        QCOMPARE(plan(60), (L{24, 12, 6, -6}));
        t.startgruppe = "Youth";
        { // nicht vorgesehen, aber für das Finale gewählt
            Turnier gewaehlt = t;
            gewaehlt.runden.resize(1);
            gewaehlt.runden[0].verfahren = Wertungsverfahren::Ajs;
            QCOMPARE(wdsfRundenfolge(gewaehlt, 60, 0, *w).front().kreuze, 24);
        }
        t.turnierform = "WDSF Open"; // auch dort Ten Dance
        QCOMPARE(plan(40), (L{24, 12, 6, -6}));
        const Regelwerk *alt = findeRegelwerk(Verband::WDSF, "2025"); // Fassung ohne Tabelle
        QVERIFY(alt && !nachWdsfPlan(t, *alt));
    }

    // Gleichstand: alle kommen weiter. Bei Meisterschaften steigt danach die
    // Kreuzzahl auf die Hälfte, bei Ranglistenturnieren bleibt sie.
    void wdsfGleichstand()
    {
        const Regelwerk *w = findeRegelwerk(Verband::WDSF, "2027");
        const auto kreuzeDanach = [&](const std::string &form) {
            Turnier t;
            t.turnierform = form;
            t.turnierart = "Standard";
            t.startgruppe = "Youth";
            t.taenze = {"LW"};
            t.wertungsrichterIds = {1, 2, 3};
            for (int i = 1; i <= 32; ++i) {
                Meldung m;
                m.startnummer = i;
                m.anwesenheit = Anwesenheit::Anwesend;
                t.meldungen.push_back(m);
            }
            std::string f;
            if (!legeErsteRundeAn(t, true, *w, &f) || t.runden[0].zuQualifizieren != 24)
                return -1;
            // 22 Paare sicher, sechs punktgleich am Schnitt 24: 28 kommen weiter.
            Runde &r = t.runden[0];
            r.eingabeart = Eingabeart::Kreuzsumme;
            for (int i = 1; i <= 32; ++i)
                r.kreuzsummen.push_back(i <= 22 ? 3 : i <= 28 ? 1 : 0);
            if (!legeNaechsteRundeAn(t, 0, 28, Rundenart::Zwischenrunde, *w, &f)) {
                qWarning("%s", f.c_str());
                return -2;
            }
            return t.runden[1].zuQualifizieren;
        };
        QCOMPARE(kreuzeDanach("WDSF WM"), 14);
        QCOMPARE(kreuzeDanach("WDSF Grand Slam"), 12);
    }

    void sternchen6547()
    {
        QCOMPARE(kreuzvorgabeOhneGesetzte(24, 3), 21);
        QCOMPARE(kreuzvorgabeOhneGesetzte(6, 9), 0);
        QVERIFY(!pruefeSternchen("DM", 17, 2).empty());
        QVERIFY(pruefeSternchen("DM", 18, 2).empty());
        QVERIFY(pruefeSternchen("DM", 17, 0).empty());
        QVERIFY(pruefeSternchen("OT", 10, 2).empty());
        QVERIFY(pruefeSternchen("RLT", 12, 1, "2026").empty());
    }

    // --- Sternchenpaare im Ablauf (TSO 2027 F I 4.2.4, 4.4.4, 6.5.4.7) ---
    // Selbst konstruiert: Zahlen aus Tabelle 4.2.4.5 und 6.5.4.6 (PDF S. 45 f., 57).

    void sternchenTabelleGeladen()
    {
        const auto &tab = tso("2027").regeln.sternchen.tabelle;
        QCOMPARE(tab.size(), std::size_t(26));
        QCOMPARE(tab.front().von, 18);
        QCOMPARE(tab.front().einStern, 4);
        QCOMPARE(tab.back().bis, 207);
        QCOMPARE(tab.back().zweiSterne, 20);
        QVERIFY(tso("2026").regeln.sternchen.tabelle.empty());
    }

    void sternchenDmEinstiegZwischenrunde()
    {
        // DM mit 48 Paaren: Tabelle 4.2.4.5 → 10 Paare mit einem Stern.
        // 6.5.4.6: 48 Paare im Turnier → Kreuzvorgabe 24; 6.5.4.7: minus 10 → 14.
        Turnier t = sternTurnier("DM", 48, 10);
        const Regelwerk &w = tso("2027");
        QVERIFY(sternchenWirksam(t, w, false));
        QCOMPARE(sternchenPaareImTurnier(t, false), 48);
        QVERIFY(sternchenHinweise(t, w).empty()); // Zahl passt zur Tabelle
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, &fehler, "2027"), fehler.c_str());
        const Runde &vr = t.runden.front();
        QCOMPARE(vr.art, Rundenart::Vorrunde);
        QCOMPARE(vr.startnummern.size(), std::size_t(38));
        QVERIFY(std::find(vr.startnummern.begin(), vr.startnummern.end(), 101) == vr.startnummern.end());
        QCOMPARE(vr.zuQualifizieren, 14);
        QCOMPARE(sternchenPaareImTurnier(t, true), 48); // mit Runden: 38 + 10 gesetzte

        setzeKreuze(t.runden[0]);
        // 6.5.4.1: 14 von 38 ist weniger als die Hälfte, mit den 10 Gesetzten
        // tanzen aber 24 die Zwischenrunde → zulässig.
        const Schnittanalyse sa = schnittanalyse(t, 0, "2027");
        bool gefunden = false;
        for (const auto &o : sa.optionen)
            if (o.paare == 14 && o.ziel == Rundenziel::Zwischenrunde) {
                gefunden = true;
                QCOMPARE(o.zulaessigkeit, Zulaessigkeit::Pflicht);
            }
        QVERIFY(gefunden);
        QCOMPARE(sternchenInFolgerunde(t, 0, w).size(), std::size_t(10));
        QCOMPARE(qualifizierte(t, 0, w).size(), std::size_t(24));

        QVERIFY2(legeNaechsteRundeAn(t, 0, 14, Rundenart::Zwischenrunde, &fehler, "2027"), fehler.c_str());
        const Runde &zr = t.runden[1];
        QCOMPARE(zr.startnummern.size(), std::size_t(24));
        for (int nr = 101; nr <= 110; ++nr)
            QVERIFY(std::find(zr.startnummern.begin(), zr.startnummern.end(), nr) != zr.startnummern.end());
        QCOMPARE(zr.zuQualifizieren, 12); // keine zwei Sterne: 12 unverändert
        {   // Eingesetzte Gesetzte sind kein Gleichstand am Teiler (6.5.4.3): die
            // Hälfte-Regel gilt in der Zwischenrunde weiter (11 von 24 zu wenig).
            setzeKreuze(t.runden[1]);
            bool elf = false;
            for (const auto &o : schnittanalyse(t, 1, "2027").optionen)
                if (o.paare == 11 && o.ziel == Rundenziel::Zwischenrunde) {
                    elf = true;
                    QVERIFY2(o.begruendung.find("Hälfte") != std::string::npos, o.begruendung.c_str());
                }
            QVERIFY(elf);
        }
        // Keine Endrunde, solange Gesetzte ausstehen (hier: die Vorrunde neu schneiden).
        {
            Turnier u = t;
            u.runden.resize(1);
            QVERIFY(!legeNaechsteRundeAn(u, 0, 14, Rundenart::Endrunde, &fehler, "2027"));
            QVERIFY2(fehler.find("Sternchenpaare aus") != std::string::npos, fehler.c_str());
        }

        // Ausgeschiedene der Vorrunde: Plätze 25–48 (alle 24 der ZR davor).
        const auto ausVr = ausgeschiedenePaare(t, 0);
        QCOMPARE(ausVr.size(), std::size_t(24));
        QCOMPARE(ausVr.front().platzVon, 25);
        QCOMPARE(ausVr.back().platzBis, 48);

        // Sternchenpaar 101 scheidet in der Zwischenrunde als Schlechtestes aus.
        setzeKreuze(t.runden[1], 101);
        QVERIFY2(legeNaechsteRundeAn(t, 1, 12, Rundenart::Zwischenrunde, &fehler, "2027"), fehler.c_str());
        QCOMPARE(t.runden[2].zuQualifizieren, 6);
        const auto ausZr = ausgeschiedenePaare(t, 1);
        QCOMPARE(ausZr.size(), std::size_t(12));
        QCOMPARE(ausZr.back().startnummer, 101);
        QCOMPARE(ausZr.back().platzVon, 24);
        QCOMPARE(ausZr.back().platzBis, 24);
        // Gesamtergebnis: 101 auf Platz 24, zuletzt in der Zwischenrunde, 24 geschlagen.
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, w);
        const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(),
                                    [](const Ergebniszeile &x) { return x.startnummer == 101; });
        QVERIFY(z != g.zeilen.end());
        QCOMPARE(z->platz.von, 24);
        QCOMPARE(z->platz.bis, 24);
        QCOMPARE(z->letzteRunde, 1);
        QCOMPARE(z->geschlagen, 24);
        QCOMPARE(g.zeilen.size(), std::size_t(48)); // kein Paar fällt heraus
    }

    // F I 6.5.4.4, 6.5.1.5: „Vorrunde mit höchstens zwölf Paaren“ zählt die gestarteten. 13 gemeldet, eines nicht
    // angetreten: wie 12, die Endrunde mit sieben ist der Regelfall. Befund SE-2 vom 1.1.2027.
    void endrundeMitSiebenZaehltGestartete()
    {
        const Regelwerk &rw = tso("2027");
        const auto mit = [](int paare) {
            Turnier t;
            t.turnierform = "OT";
            t.turnierart = "Standard";
            Runde r;
            r.art = Rundenart::Vorrunde;
            r.zuQualifizieren = 6;
            r.eingabeart = Eingabeart::Kreuzsumme;
            for (int i = 1; i <= paare; ++i) {
                Meldung m;
                m.starterId = m.startnummer = i;
                t.meldungen.push_back(m);
                r.startnummern.push_back(i);
                r.kreuzsummen.push_back(i <= 5 ? 25 : i <= 7 ? 10 : i <= 12 ? 2 : 0);
            }
            t.runden = {r};
            return t;
        };
        const auto vorschlag = [&](const Turnier &t) {
            const Schnittanalyse a = schnittanalyse(t, 0, rw);
            return a.vorschlag < 0 ? std::pair(0, Rundenziel::Zwischenrunde)
                                   : std::pair(a.optionen[static_cast<std::size_t>(a.vorschlag)].paare, a.optionen[static_cast<std::size_t>(a.vorschlag)].ziel);
        };
        const auto sieben = std::pair(7, Rundenziel::Endrunde);
        QVERIFY(vorschlag(mit(12)) == sieben);
        Turnier t = mit(13);
        QVERIFY(vorschlag(t) != sieben);
        t.runden[0].ausfaelle = {{13, 0, Ausfallart::NichtAngetreten, true, "Test"}};
        QVERIFY(vorschlag(t) == sieben);
        QCOMPARE(werteKreuzrunde(t, 0, rw).naechste.entscheidung, Entscheidung::Endrunde);
        t.runden[0].ausfaelle[0].art = Ausfallart::Aufgabe; // im ersten Tanz aufgegeben: gestartet
        QVERIFY(vorschlag(t) != sieben);
        // Die Höchstzahl der Zwischenrunden folgt dem Rundenplan, also dem Feld.
        QCOMPARE(schnittrahmen(t, 0).paareImTurnier, 13);
    }

    void sternchenSperren()
    {
        std::string fehler;
        // 23 Paare, 6 Sterne (geteilte Ranglistenplätze, 4.2.4.3): 12 − 6 = 6 →
        // die Zwischenrunde wird trotzdem getanzt (STERN-5, Rückmeldung vom 30.12.2026).
        Turnier a = sternTurnier("DM", 23, 6);
        QVERIFY2(legeErsteRundeAn(a, false, &fehler, "2027"), fehler.c_str());
        QCOMPARE(a.runden[0].startnummern.size(), std::size_t(17));
        QCOMPARE(a.runden[0].zuQualifizieren, 6);
        setzeKreuze(a.runden[0]);
        const auto an = schnittanalyse(a, 0, "2027");
        QVERIFY(an.vorschlag >= 0);
        QCOMPARE(an.optionen[static_cast<std::size_t>(an.vorschlag)].paare, 6);
        QCOMPARE(an.optionen[static_cast<std::size_t>(an.vorschlag)].ziel, Rundenziel::Zwischenrunde);
        for (const auto &o : an.optionen)
            QVERIFY(o.ziel == Rundenziel::Zwischenrunde || o.zulaessigkeit == Zulaessigkeit::Unzulaessig);
        QCOMPARE(werteKreuzrunde(a, 0, tso("2027")).naechste.entscheidung, Entscheidung::Zwischenrunde);
        QCOMPARE(zielFuerSchnitt(a, 0, 6, tso("2027")), Rundenart::Zwischenrunde);
        QVERIFY(!legeNaechsteRundeAn(a, 0, 6, Rundenart::Endrunde, &fehler, "2027"));
        QVERIFY2(legeNaechsteRundeAn(a, 0, 6, Rundenart::Zwischenrunde, &fehler, "2027"), fehler.c_str());
        QCOMPARE(a.runden[1].startnummern.size(), std::size_t(12)); // 6 + 6 Gesetzte
        QCOMPARE(a.runden[1].zuQualifizieren, 6);
        setzeKreuze(a.runden[1]);
        QVERIFY2(legeNaechsteRundeAn(a, 1, 6, Rundenart::Endrunde, &fehler, "2027"), fehler.c_str());
        // 20 Paare, ein Paar mit zwei Sternen: Runde 3 ist hier die Endrunde.
        Turnier b = sternTurnier("DM", 20, 4, 1);
        QVERIFY(!legeErsteRundeAn(b, false, &fehler, "2027"));
        QVERIFY2(fehler.find("(105)") != std::string::npos, fehler.c_str());
        // Wert außerhalb (z. B. Import): gesetzt für Runde 5 bei 48 Paaren.
        Turnier c = sternTurnier("DM", 48, 10);
        c.meldungen[0].gesetztFuerRunde = 5;
        QVERIFY(!legeErsteRundeAn(c, false, &fehler, "2027"));
        // Plan zur Anzeige: Tabelle nach 48 Paaren, Vorrunde ohne Gesetzte, 24 − 10.
        const auto plan = rundenplanDesTurniers(sternTurnier("DM", 48, 10), false, tso("2027"));
        QVERIFY(plan.size() >= 3);
        QCOMPARE(plan[0].paare, 38);
        QCOMPARE(plan[0].kreuze, 14);
        QCOMPARE(plan[1].paare, 24);
        QCOMPARE(plan[1].kreuze, 12);
    }

    void sternchenZweiSterneAb80()
    {
        // 80 Paare: Tabelle 4.2.4.5 → 8 Paare mit einem, 8 mit zwei Sternen.
        // 6.5.4.6: 60, dann 48; 6.5.4.7: 60 − 8 = 52, 48 − 8 = 40.
        Turnier t = sternTurnier("RLT", 80, 8, 8);
        const Regelwerk &w = tso("2027");
        QVERIFY(sternchenHinweise(t, w).empty());
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, &fehler, "2027"), fehler.c_str());
        QCOMPARE(t.runden[0].startnummern.size(), std::size_t(64));
        QCOMPARE(t.runden[0].zuQualifizieren, 52);
        setzeKreuze(t.runden[0]);
        QVERIFY2(legeNaechsteRundeAn(t, 0, 52, Rundenart::Zwischenrunde, &fehler, "2027"), fehler.c_str());
        QCOMPARE(t.runden[1].startnummern.size(), std::size_t(60)); // 52 + 8 (ein Stern)
        QVERIFY(std::find(t.runden[1].startnummern.begin(), t.runden[1].startnummern.end(), 109)
                == t.runden[1].startnummern.end()); // zwei Sterne: noch nicht
        QCOMPARE(t.runden[1].zuQualifizieren, 40);
        setzeKreuze(t.runden[1]);
        QVERIFY2(legeNaechsteRundeAn(t, 1, 40, Rundenart::Zwischenrunde, &fehler, "2027"), fehler.c_str());
        QCOMPARE(t.runden[2].startnummern.size(), std::size_t(48)); // 40 + 8 (zwei Sterne)
        QVERIFY(std::find(t.runden[2].startnummern.begin(), t.runden[2].startnummern.end(), 109)
                != t.runden[2].startnummern.end());
        QCOMPARE(t.runden[2].zuQualifizieren, 24);
    }

    void sternchenMitCheckin()
    {
        // 20 Paare, 4 Sterne; Sternchenpaar 101 noch nicht eingecheckt.
        Turnier t = sternTurnier("DM", 20, 4);
        for (Meldung &m : t.meldungen)
            m.anwesenheit = m.startnummer == 101 ? Anwesenheit::Offen : Anwesenheit::Anwesend;
        const Regelwerk &w = tso("2027");
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, true, &fehler, "2027"), fehler.c_str());
        QCOMPARE(t.runden[0].startnummern.size(), std::size_t(16));
        QCOMPARE(t.runden[0].zuQualifizieren, 12 - 4); // Annahme STERN-1: 101 zählt mit
        QCOMPARE(sternchenInFolgerunde(t, 0, w), (std::vector<int>{102, 103, 104}));
        t.meldungen[0].anwesenheit = Anwesenheit::Anwesend; // checkt rechtzeitig ein
        QCOMPARE(sternchenInFolgerunde(t, 0, w), (std::vector<int>{101, 102, 103, 104}));
        {   // Check-in-Hinweis vor der ersten Runde
            Turnier u = sternTurnier("DM", 20, 4);
            for (Meldung &m : u.meldungen)
                m.anwesenheit = m.startnummer == 101 ? Anwesenheit::Offen : Anwesenheit::Anwesend;
            u.ablauf.schritt = Ablaufschritt::Checkin;
            Veranstaltung v;
            v.datumVon = "2027-03-01";
            const auto h = schrittHinweise(v, u, {}, "2027-03-01T08:00:00");
            QVERIFY(std::any_of(h.begin(), h.end(), [](const std::string &s) {
                return s.find("4 Sternchenpaare tanzen nicht in der Vorrunde") != std::string::npos;
            }));
            QVERIFY(std::any_of(h.begin(), h.end(), [](const std::string &s) {
                return s.find("Noch nicht eingecheckte Sternchenpaare (101)") != std::string::npos;
            }));
        }
    }

    void sternchenNurDmRltUndAbSchwelle()
    {
        const Regelwerk &w = tso("2027");
        std::string fehler;
        // OT: gesetzte Paare ändern nichts (Tabelle nach 48 Paaren: 24).
        Turnier ot = sternTurnier("OT", 48, 10);
        QVERIFY(!sternchenWirksam(ot, w, false));
        QVERIFY(sternchenHinweise(ot, w).empty());
        QVERIFY2(legeErsteRundeAn(ot, false, &fehler, "2027"), fehler.c_str());
        QCOMPARE(ot.runden[0].startnummern.size(), std::size_t(48));
        QCOMPARE(ot.runden[0].zuQualifizieren, 24);
        setzeKreuze(ot.runden[0]);
        QVERIFY(sternchenInFolgerunde(ot, 0, w).empty());
        QVERIFY2(legeNaechsteRundeAn(ot, 0, 24, Rundenart::Zwischenrunde, &fehler, "2027"), fehler.c_str());
        QCOMPARE(ot.runden[1].startnummern.size(), std::size_t(24));
        QCOMPARE(ot.runden[1].zuQualifizieren, 12);

        // DM unter 18 Paaren: Veröffentlichte Sterne gelten trotzdem (STERN-2, Rückmeldung vom 31.12.2026), mit Hinweis.
        Turnier dm = sternTurnier("DM", 17, 4);
        QVERIFY(sternchenWirksam(dm, w, false));
        const auto h = sternchenHinweise(dm, w);
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY(h.front().find("erst ab 18") != std::string::npos && h.front().find("gelten trotzdem") != std::string::npos);
        QVERIFY2(legeErsteRundeAn(dm, false, &fehler, "2027"), fehler.c_str());
        QCOMPARE(dm.runden[0].startnummern.size(), std::size_t(13));
        QCOMPARE(dm.runden[0].zuQualifizieren, 8);
        setzeKreuze(dm.runden[0]);
        QVERIFY2(legeNaechsteRundeAn(dm, 0, 8, Rundenart::Zwischenrunde, &fehler, "2027"), fehler.c_str());
        QCOMPARE(dm.runden[1].startnummern.size(), std::size_t(12));
        QCOMPARE(dm.runden[1].zuQualifizieren, 6);

        // Jede Paarzahl von 13 bis 17 lässt sich mit vier Sternen anlegen.
        for (int n = 13; n < 18; ++n) {
            Turnier x = sternTurnier("DM", n, 4);
            QVERIFY(sternchenWirksam(x, w, false));
            QVERIFY2(legeErsteRundeAn(x, false, &fehler, "2027"), qPrintable(QString::number(n) + QString::fromStdString(fehler)));
            QCOMPARE(x.runden[0].startnummern.size(), std::size_t(n - 4));
        }

        // Bis 12 Paare gibt es keine Zwischenrunde zum Einsteigen: alle tanzen ab der ersten Runde.
        Turnier klein = sternTurnier("DM", 12, 4);
        QVERIFY(!sternchenWirksam(klein, w, false));
        QVERIFY(sternchenHinweise(klein, w).front().find("ab der ersten Runde") != std::string::npos);
        QVERIFY2(legeErsteRundeAn(klein, false, &fehler, "2027"), fehler.c_str());
        QCOMPARE(klein.runden[0].startnummern.size(), std::size_t(12));

        // Nach der früheren Regel begonnen (Gesetzte schon in der ersten Runde): nichts ändert sich mehr.
        Turnier begonnen = sternTurnier("OT", 17, 4);
        QVERIFY2(legeErsteRundeAn(begonnen, false, &fehler, "2027"), fehler.c_str());
        begonnen.turnierform = "DM";
        QVERIFY(!sternchenWirksam(begonnen, w, false));

        // TSO 2026: keine Sternchenregeln → unverändert.
        Turnier alt = sternTurnier("DM", 48, 10);
        QVERIFY(!sternchenWirksam(alt, tso("2026"), false));

        // Tabelle 4.2.4.5: 30 Paare → 6 Sterne; gesetzt sind nur 2 → Hinweis.
        const auto tab = sternchenHinweise(sternTurnier("DM", 30, 2), w);
        QVERIFY(std::any_of(tab.begin(), tab.end(), [](const std::string &s) {
            return s.find("Tabelle 4.2.4.5") != std::string::npos && s.find("6 Paare mit einem Stern") != std::string::npos;
        }));
        // Zwei Sterne unter 80 Paaren: Tabelle sieht keine vor.
        const auto zwei = sternchenHinweise(sternTurnier("RLT", 30, 4, 2), w);
        QVERIFY(std::any_of(zwei.begin(), zwei.end(), [](const std::string &s) {
            return s.find("0 mit zwei Sternen") != std::string::npos;
        }));
    }

    void mindestensHaelfteKommtWeiter()
    {
        // 6.5.4.1: jede Folgerunde mit mindestens der Hälfte der Paare der
        // unmittelbar vorangehenden Runde; ausgenommen die Endrunde nach der
        // zweiten Zwischenrunde.
        // beide Fassungen: k = 0 aktuell (2027), k = 1 bis 31.12.2026
        for (int k = 0; k < 2; ++k)
        for (int n = 7; n <= 192; ++n) {
            const auto f = schlageRundenfolgeVor(n, true, k ? "2026" : "");
            int zr = 0;
            for (std::size_t i = 1; i < f.size(); ++i) {
                if (f[i].art == Rundenart::Zwischenrunde)
                    ++zr;
                if (f[i].art == Rundenart::Endrunde && zr >= 2)
                    continue;
                QVERIFY2(2 * f[i].paare >= f[i - 1].paare, qPrintable(QString::number(n)));
            }
            // Kreuze einer Runde = Zielgröße der Folgerunde (6.7.3)
            for (std::size_t i = 0; i + 1 < f.size(); ++i)
                QCOMPARE(f[i].kreuze, f[i + 1].paare);
        }
    }

    // --- Nächste Runde (6.5.4.3, 6.5.4.4, 6.5.6) ---

    void schnittOhneGleichheit()
    {
        const auto n = bestimmeNaechsteRunde(ergebnis(verschieden(12)), 6, lage(12, 0));
        QCOMPARE(n.entscheidung, Entscheidung::Endrunde);
        QCOMPARE(n.starter, (Liste{0, 1, 2, 3, 4, 5}));
        QVERIFY(!n.platzgleichheitAmTeiler);
    }

    void gleichheitAmTeilerAlleKommenWeiter()
    {
        // 24 Paare, Teiler 12, Plätze 12 und 13 kreuzgleich → 13 in die Zwischenrunde
        Liste s = verschieden(24);
        s[12] = s[11];
        const auto n = bestimmeNaechsteRunde(ergebnis(s), 12, lage(24, 0));
        QCOMPARE(n.entscheidung, Entscheidung::Zwischenrunde);
        QCOMPARE(static_cast<int>(n.starter.size()), 13);
        QVERIFY(n.platzgleichheitAmTeiler);
    }

    // Seit 2026-12-19 stehen Endrundengröße und 6.5.4.4-Regeln in der Regeldatei
    // (runden.gleichstand); eine geänderte Fassung rechnet ohne Codeänderung anders.
    void endrundenregelnAusDenDaten()
    {
        Liste s = verschieden(14);
        s[6] = s[5]; // Gleichstand auf Platz 6/7
        const Regelwerk &dtv = tso("2027");
        QCOMPARE(int(bestimmeNaechsteRunde(ergebnis(s), 6, lage(14, 1), dtv).starter.size()), 7); // 7er-Endrunde Pflicht
        Regelwerk anders = dtv;
        anders.regeln.runden.gleichstand.erweiterungNachZwischenrunde = false;
        anders.regeln.runden.gleichstand.erweiterungBeiVorrundeHoechstens = 0;
        anders.regeln.runden.gleichstand.groesstmoeglicheNachZwischenrunden = 0;
        const auto n = bestimmeNaechsteRunde(ergebnis(s), 6, lage(14, 1), anders);
        QCOMPARE(n.entscheidung, Entscheidung::Turnierleitung); // z. B. WDSF: die Chairperson entscheidet
        anders.regeln.runden.zwischenrundenHoechstens = {{0, 1}};
        QCOMPARE(hoechstzahlZwischenrunden(100, anders), 1);
        QCOMPARE(hoechstzahlZwischenrunden(100, dtv), 4);
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        QCOMPARE(bestimmeNaechsteRunde(ergebnis(s), 6, lage(14, 1), *wdsf).entscheidung, Entscheidung::Turnierleitung);
        QVERIFY(wdsf->regeln.runden.gleichstand.auswahlFormen.empty());
    }

    void gleichheitUnterhalbDesTeilersOhneFolgen()
    {
        // Gleichheit auf Platz 3/4 ändert am Schnitt bei 6 nichts
        Liste s = verschieden(10);
        s[3] = s[2];
        const auto n = bestimmeNaechsteRunde(ergebnis(s), 6, lage(10, 0));
        QCOMPARE(n.entscheidung, Entscheidung::Endrunde);
        QCOMPARE(static_cast<int>(n.starter.size()), 6);
        QVERIFY(!n.platzgleichheitAmTeiler);
    }

    void endrundeMitSiebenNachZwischenrunde()
    {
        Liste s = verschieden(12);
        s[6] = s[5];
        const auto n = bestimmeNaechsteRunde(ergebnis(s), 6, lage(30, 2));
        QCOMPARE(n.entscheidung, Entscheidung::Endrunde);
        QCOMPARE(static_cast<int>(n.starter.size()), 7);
        QVERIFY(n.platzgleichheitAmTeiler);
    }

    void endrundeMitSiebenNachKleinerVorrunde()
    {
        Liste s = verschieden(9);
        s[6] = s[5];
        const auto n = bestimmeNaechsteRunde(ergebnis(s), 6, lage(9, 0));
        QCOMPARE(n.entscheidung, Entscheidung::Endrunde);
        QCOMPARE(static_cast<int>(n.starter.size()), 7);
    }

    void vorrunde12GleichheitBisAcht()
    {
        // Vorrunde mit 11 oder 12 Paaren, gleich bis Platz 8 → Zwischenrunde
        for (int paare : {11, 12}) {
            Liste s = verschieden(paare);
            s[6] = s[5];
            s[7] = s[5];
            const auto n = bestimmeNaechsteRunde(ergebnis(s), 6, lage(paare, 0));
            QCOMPARE(n.entscheidung, Entscheidung::Zwischenrunde);
            QCOMPARE(static_cast<int>(n.starter.size()), 8);
        }
    }

    void vorrunde10GleichheitBisAchtUngeregelt()
    {
        Liste s = verschieden(10);
        s[6] = s[5];
        s[7] = s[5];
        const auto n = bestimmeNaechsteRunde(ergebnis(s), 6, lage(10, 0));
        QCOMPARE(n.entscheidung, Entscheidung::Turnierleitung);
        QCOMPARE(static_cast<int>(n.starter.size()), 8);
        QCOMPARE(n.moeglicheSchnitte, (Liste{1, 2, 3, 4, 5, 8, 9, 10}));
    }

    void nachZweiterZwischenrundeHoechstensSechs()
    {
        // Plätze 5 bis 8 gleich → Endrunde mit 4 (größter möglicher Schnitt ≤ 6)
        Liste s = verschieden(12);
        s[5] = s[4];
        s[6] = s[4];
        s[7] = s[4];
        const auto n = bestimmeNaechsteRunde(ergebnis(s), 6, lage(60, 3));
        QCOMPARE(n.entscheidung, Entscheidung::Endrunde);
        QCOMPARE(n.starter, (Liste{0, 1, 2, 3}));
        QVERIFY(n.platzgleichheitAmTeiler);
    }

    void nachErsterZwischenrundeGleichheitBisAchtUngeregelt()
    {
        Liste s = verschieden(12);
        s[6] = s[5];
        s[7] = s[5];
        const auto n = bestimmeNaechsteRunde(ergebnis(s), 6, lage(20, 1));
        QCOMPARE(n.entscheidung, Entscheidung::Turnierleitung);
        QCOMPARE(static_cast<int>(n.starter.size()), 8);
    }

    // Stichrunde zur Meisterschaft (F I 6.5.6.1): tst_auswertung::stichrundeZurMeisterschaftZaehltGleich, seit 2026-12-31
    // zählt allein das Gesamtergebnis (kern/stichrunde.h).

    void teilerGroesserAlsFeld()
    {
        const auto n = bestimmeNaechsteRunde(ergebnis(verschieden(5)), 6, lage(5, 0));
        QCOMPARE(n.entscheidung, Entscheidung::Endrunde);
        QCOMPARE(static_cast<int>(n.starter.size()), 5);
    }

    // --- werteVorrunde mit ungleich langen Tänzen ---

    void vorrundeErsterTanzKuerzer()
    {
        const Kreuze k = {{{1}, {1}}, {{1}, {1}, {1}}};
        QCOMPARE(werteVorrunde(k, 1).kreuze, (Liste{2, 2, 1}));
    }

    void vorrundeSpaetererTanzKuerzer()
    {
        const Kreuze k = {{{1}, {1}, {1}}, {{1}, {1}}};
        const auto e = werteVorrunde(k, 1);
        QCOMPARE(e.kreuze, (Liste{2, 2, 1}));
        QCOMPARE(e.reihenfolge.size(), std::size_t(3));
    }

    void vorrundeErsterTanzLeer()
    {
        const Kreuze k = {{}, {{1}, {0}}};
        QCOMPARE(werteVorrunde(k, 1).kreuze, (Liste{1, 0}));
    }

    // --- Auslosung ---

    void zufallSplitMix64Referenz()
    {
        // Bekannter erster Wert von SplitMix64 mit Startwert 0.
        Zufall z(0);
        QCOMPARE(z.naechste(), std::uint64_t(0xE220A8397B1DCDAFull));
    }

    void festesErgebnisFuerStartwert()
    {
        // Wert mit dieser Umsetzung erzeugt und eingefroren: ändert sich die
        // Auslosung (anderer Compiler, andere Plattform, Codeänderung), fällt es auf.
        const Auslosung erwartet = {
            {{1, 4, 7}, {3, 5}, {2, 6}},
            {{4, 5, 6}, {3, 7}, {1, 2}},
        };
        QCOMPARE(loseGruppen({1, 2, 3, 4, 5, 6, 7}, 2, 3, 2026), erwartet);
    }

    void jedesPaarGenauEinmalJeTanz()
    {
        Liste nummern;
        for (int i = 101; i <= 123; ++i)
            nummern.push_back(i);
        const auto a = loseGruppen(nummern, 5, 3, 42);
        QCOMPARE(a.size(), std::size_t(5));
        for (const auto &tanz : a) {
            QCOMPARE(tanz.size(), std::size_t(3));
            std::multiset<int> alle;
            std::size_t kleinste = nummern.size(), groesste = 0;
            for (const auto &g : tanz) {
                alle.insert(g.begin(), g.end());
                kleinste = std::min(kleinste, g.size());
                groesste = std::max(groesste, g.size());
                QVERIFY(std::is_sorted(g.begin(), g.end()));
            }
            QCOMPARE(alle, (std::multiset<int>(nummern.begin(), nummern.end())));
            QVERIFY(groesste - kleinste <= 1);
        }
    }

    void gleicherStartwertGleichesErgebnis()
    {
        Liste nummern = verschieden(30);
        QCOMPARE(loseGruppen(nummern, 5, 4, 7), loseGruppen(nummern, 5, 4, 7));
        QVERIFY(loseGruppen(nummern, 5, 4, 7) != loseGruppen(nummern, 5, 4, 8));
    }

    void jeTanzNeuGemischt()
    {
        Liste nummern = verschieden(30);
        const auto a = loseGruppen(nummern, 5, 3, 1);
        bool verschiedene = false;
        for (std::size_t t = 1; t < a.size(); ++t)
            verschiedene = verschiedene || a[t] != a[0];
        QVERIFY(verschiedene);

        const auto fest = loseGruppen(nummern, 5, 3, 1, false);
        for (const auto &tanz : fest)
            QCOMPARE(tanz, fest[0]);
    }

    void mehrGruppenAlsPaare()
    {
        const auto a = loseGruppen({7, 8, 9}, 2, 5, 3);
        for (const auto &tanz : a) {
            QCOMPARE(tanz.size(), std::size_t(3));
            for (const auto &g : tanz)
                QCOMPARE(g.size(), std::size_t(1));
        }
    }

    void keinePaare()
    {
        const auto a = loseGruppen({}, 3, 2, 3);
        QCOMPARE(a.size(), std::size_t(3));
        for (const auto &tanz : a)
            QVERIFY(tanz.empty());
    }

    // --- Gespeicherte Auslosung --------------------------------------------

    void auslosungPruefen()
    {
        const Liste nr = {11, 12, 13, 14};
        const Auslosung gut = {{{11, 12}, {13, 14}}, {{14}, {13}, {12}, {11}}};
        QVERIFY(pruefeAuslosung(gut, nr, 2).empty());
        // Tanzzahl
        QCOMPARE(pruefeAuslosung(gut, nr, 3).size(), std::size_t(1));
        // fehlend, doppelt, fremd, leere Gruppe – je mit verständlicher Meldung
        const Auslosung schlecht = {{{11, 12}, {12, 99}, {}}, {{11, 12, 13, 14}}};
        const auto h = pruefeAuslosung(schlecht, nr, 2, {"Tango", "Rumba"});
        auto enthaelt = [&](const std::string &s) {
            return std::any_of(h.begin(), h.end(), [&](const std::string &x) { return x == s; });
        };
        QVERIFY(enthaelt("Tango: Nr. 12 ist mehrfach eingeteilt."));
        QVERIFY(enthaelt("Tango: Nr. 99 tanzt in dieser Runde nicht."));
        QVERIFY(enthaelt("Tango: Gruppe 3 ist leer."));
        QVERIFY(enthaelt("Tango: Nr. 13 fehlt."));
        QVERIFY(enthaelt("Tango: Nr. 14 fehlt."));
        QCOMPARE(h.size(), std::size_t(5));
    }

    // WDSF-Zertifizierung 5.1 bis 5.3: je Tanz neu, gleich für alle Tänze, feste Gruppen nach Startnummer; 7.8: sortiert.
    void auslosungsartenDerWdsf()
    {
        Turnier t;
        t.taenze = {"Samba", "Cha-Cha-Cha", "Rumba"};
        Runde r;
        for (int nr = 40; nr > 20; --nr)
            r.startnummern.push_back(nr);
        const auto sortiert = [](const Auslosung &a) {
            return std::all_of(a.begin(), a.end(), [](const auto &tanz) {
                return std::all_of(tanz.begin(), tanz.end(), [](const auto &g) { return std::is_sorted(g.begin(), g.end()); });
            });
        };
        loseRunde(t, r, Losart::JeTanz, 3, 7, "2026-12-26T10:00:00");
        QVERIFY(r.auslosung.jeTanz && auslosungPasst(t, r) && sortiert(r.auslosung.gruppen));
        QVERIFY(r.auslosung.gruppen[0] != r.auslosung.gruppen[1]);
        loseRunde(t, r, Losart::AlleTaenzeGleich, 3, 7, "2026-12-26T10:00:00");
        QVERIFY(!r.auslosung.jeTanz && auslosungPasst(t, r) && sortiert(r.auslosung.gruppen));
        QCOMPARE(r.auslosung.gruppen[1], r.auslosung.gruppen[0]);
        QCOMPARE(r.auslosung.gruppen[2], r.auslosung.gruppen[0]);
        QVERIFY(r.auslosung.gruppen[0] != festeGruppen(r.startnummern, 1, 3)[0]); // wirklich gelost
        loseRunde(t, r, Losart::FesteGruppen, 3, 7, "2026-12-26T10:00:00");
        QVERIFY(auslosungPasst(t, r));
        QCOMPARE(r.auslosung.gruppen[2], (std::vector<std::vector<int>>{{21, 22, 23, 24, 25, 26, 27}, {28, 29, 30, 31, 32, 33, 34}, {35, 36, 37, 38, 39, 40}}));
        // DTV: alle drei Arten (Anforderungen 2014, 1.2); feste Gruppen nicht bei der TAF.
        QCOMPARE(losartDesTurniers(t), Losart::JeTanz);
        t.losart = Losart::AlleTaenzeGleich;
        QCOMPARE(losartDesTurniers(t), Losart::AlleTaenzeGleich);
        t.losart = Losart::FesteGruppen;
        QCOMPARE(losartDesTurniers(t), Losart::FesteGruppen);
        t.verband = "TAF";
        QCOMPARE(losartDesTurniers(t), Losart::JeTanz);
        t.verband.clear();
        t.zulassung = "WDSF Open";
        QCOMPARE(losartDesTurniers(t), Losart::FesteGruppen);
        // Von Hand eingegeben oder angepasst: ebenfalls aufsteigend, die Einteilung bleibt.
        r.startnummern = {5, 1, 9, 3, 2};
        const Auslosung neu = passeAuslosungAn({{{9, 1}, {5, 3}}}, r.startnummern, 1);
        QCOMPARE(neu[0], (std::vector<std::vector<int>>{{1, 9}, {2, 3, 5}}));
    }

    // WDSF-Zertifizierung 1.1: gesperrt nach dem Rundenende, digital sofort nach der Abgabe.
    void wertungsSperreDerWdsf()
    {
        Turnier t;
        Runde r;
        QVERIFY(!wertungGesperrt(t, r, 1));
        r.beendet = "2026-12-26T12:00:00";
        QVERIFY(!wertungGesperrt(t, r, 1)); // DTV, Papier: Korrektur mit Vermerk
        // DTV-Zertifizierung 2014, 4.8: Was am Gerät abgegeben ist, bleibt zu, bis der Zettel wieder offen ist.
        setzeZettelErfasst(r, 1, true);
        setzeZettelErfasst(r, 2, true);
        r.digitalAbgegeben = {2};
        QVERIFY(!wertungGesperrt(t, r, 1) && wertungGesperrt(t, r, 2) && wertungGesperrt(t, r, 0)); // 0 = irgendeiner
        setzeZettelErfasst(r, 2, false);
        setzeZettelErfasst(r, 2, true); // jetzt von Hand
        QVERIFY(!wertungGesperrt(t, r, 2));
        r.erfassteZettel.clear();
        t.zulassung = "WDSF Open";
        QVERIFY(wertungGesperrt(t, r, 1));
        r.beendet.clear();
        r.erfassteZettel = {1};
        QVERIFY(!wertungGesperrt(t, r, 1)); // Papier: Tippfehler bis zum Rundenende frei
        r.eingabe = Eingabeweg::Digital;
        QVERIFY(wertungGesperrt(t, r, 1));
        QVERIFY(!wertungGesperrt(t, r, 2));
    }

    // WDSF-Zertifizierung 5.4 und 5.12: andere Reihenfolge der Tänze, nur vor der ersten Wertung.
    void tanzfolgeDerRunde()
    {
        Turnier t;
        t.taenze = {"Samba", "Rumba", "Jive"};
        t.wertungsrichterIds = {1};
        Runde r;
        r.startnummern = {1, 2, 3, 4};
        t.runden = {r};
        Runde &x = t.runden[0];
        loseRunde(t, x, Losart::JeTanz, 2, 3, "");
        const Auslosung alt = x.auslosung.gruppen;
        QVERIFY(!setzeTanzfolge(t, 0, {"Samba", "Rumba"}).empty());
        QVERIFY(!setzeTanzfolge(t, 0, {"Samba", "Rumba", "Rumba"}).empty());
        QCOMPARE(setzeTanzfolge(t, 0, {"Jive", "Samba", "Rumba"}), std::string());
        QCOMPARE(effektiveTaenze(t, x), (std::vector<std::string>{"Jive", "Samba", "Rumba"}));
        QCOMPARE(t.taenze.front(), std::string("Samba")); // das Turnier bleibt
        QCOMPARE(x.auslosung.gruppen[0], alt[2]);
        QCOMPARE(x.auslosung.gruppen[1], alt[0]);
        x.wertungen = {{{1}, {0}, {0}, {0}}, {{0}, {0}, {0}, {0}}, {{0}, {0}, {0}, {0}}};
        QVERIFY(!setzeTanzfolge(t, 0, {"Samba", "Rumba", "Jive"}).empty());
        QCOMPARE(effektiveTaenze(t, x).front(), std::string("Jive"));
    }

    // WDSF Rules E.8.1.1: vier statt fünf Tänze in einer Vor- oder Zwischenrunde.
    void tanzWeglassen()
    {
        using L = std::vector<std::string>;
        Turnier t;
        t.taenze = {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
        t.wertungsrichterIds = {1, 2};
        Runde r;
        r.art = Rundenart::Vorrunde;
        for (int nr = 1; nr <= 70; ++nr)
            r.startnummern.push_back(nr);
        r.zuQualifizieren = 48;
        t.runden = {r};
        QVERIFY(!tanzWeglassenMoeglich(t, 0)); // DTV: keine solche Regel
        QVERIFY(!lasseTanzWeg(t, 0, "Jive", "Kim").empty());
        t.zulassung = "WDSF Open";
        QVERIFY(tanzWeglassenMoeglich(t, 0) && !tanzWeglassenMoeglich(t, 1));
        Runde &x = t.runden[0];
        x.ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten, true, {}, {}}); // vor der Runde ausgefallen: stört nicht
        loseRunde(t, x, Losart::JeTanz, 7, 3, "");
        const Auslosung alt = x.auslosung.gruppen;
        QVERIFY(!lasseTanzWeg(t, 0, "Tango", "Kim").empty());
        QVERIFY(!lasseTanzWeg(t, 0, "Rumba", "").empty()); // wer entschieden hat, ist Pflicht
        QCOMPARE(effektiveTaenze(t, x), t.taenze);
        QCOMPARE(lasseTanzWeg(t, 0, "Rumba", "Kim"), std::string());
        QCOMPARE(effektiveTaenze(t, x), (L{"Samba", "Cha-Cha-Cha", "Paso Doble", "Jive"}));
        QCOMPARE(weggelasseneTaenze(t, x), (L{"Rumba"}));
        QCOMPARE(x.tanzwahlVon, std::string("Kim"));
        QCOMPARE(x.wertungen.size(), std::size_t(4));
        QCOMPARE(x.auslosung.gruppen, (Auslosung{alt[0], alt[1], alt[3], alt[4]})); // die übrigen Tänze behalten ihre Gruppen
        QVERIFY(auslosungPasst(t, x));
        QCOMPARE(t.taenze.size(), std::size_t(5)); // das Turnier bleibt
        Veranstaltung v, w;
        v.turniere.push_back(t);
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(w.turniere[0].runden[0].tanzwahlVon, std::string("Kim"));
        QCOMPARE(w.turniere[0].runden[0].taenze, x.taenze);
        x.ausfaelle.clear(); // die Reihenfolge lässt sich nur ohne Ausfälle ändern
        // Geänderte Reihenfolge bleibt; ein Tanz kommt dazu und ist je Tanz gelost: nur er bekommt neue Gruppen.
        QCOMPARE(setzeTanzfolge(t, 0, {"Jive", "Samba", "Cha-Cha-Cha", "Paso Doble"}), std::string());
        const Auslosung vier = x.auslosung.gruppen;
        QCOMPARE(lasseTanzWeg(t, 0, "Samba", "Kim"), std::string());
        QCOMPARE(effektiveTaenze(t, x), (L{"Jive", "Cha-Cha-Cha", "Rumba", "Paso Doble"}));
        x.ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten, true, {}, {}}); // Nr. 3 steht in keiner Gruppe
        QVERIFY(hatAuslosung(x) && auslosungPasst(t, x));
        x.ausfaelle.clear();
        QCOMPARE(x.auslosung.gruppen[0], vier[0]);
        QCOMPARE(x.auslosung.gruppen[1], vier[2]);
        QCOMPARE(x.auslosung.gruppen[3], vier[3]);
        QCOMPARE(lasseTanzWeg(t, 0, "", ""), std::string());
        QCOMPARE(effektiveTaenze(t, x), (L{"Jive", "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble"}));
        QVERIFY(x.tanzwahlVon.empty() && x.wertungen.size() == 5);
        QCOMPARE(setzeTanzfolge(t, 0, t.taenze), std::string());
        // Für alle Tänze gleich gelost: Die Gruppen gelten auch für den Tanz, der wieder dazukommt.
        loseRunde(t, x, Losart::AlleTaenzeGleich, 7, 3, "");
        QCOMPARE(lasseTanzWeg(t, 0, "Jive", "Kim"), std::string());
        QCOMPARE(lasseTanzWeg(t, 0, "", ""), std::string());
        QVERIFY(x.taenze.empty() && auslosungPasst(t, x));
        // Hinweise der Regel, sie sperren nicht.
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        QCOMPARE(faelligerTanz(t, 0, *wdsf), std::string("Jive"));
        QVERIFY(tanzWeglassenHinweise(t, 0, "Jive", *wdsf).empty());
        QCOMPARE(lasseTanzWeg(t, 0, "Jive", "Kim"), std::string());
        Runde z = r;
        z.art = Rundenart::Zwischenrunde;
        z.startnummern.resize(50); // Gleichstand am Teiler der 48er-Runde
        t.runden.push_back(z);
        QCOMPARE(tanzWeglassenHinweise(t, 1, "Samba", *wdsf).size(), std::size_t(1));
        QCOMPARE(tanzWeglassenHinweise(t, 1, "Jive", *wdsf).size(), std::size_t(2)); // derselbe Tanz wie davor
        QVERIFY(faelligerTanz(t, 1, *wdsf).empty()); // 48er-Runde: alle fünf
        t.runden[0].zuQualifizieren = 50;
        QCOMPARE(faelligerTanz(t, 1, *wdsf), std::string("Paso Doble"));
        QVERIFY(tanzWeglassenHinweise(t, 1, "Samba", *wdsf).empty());
        // Freilose zählen zur planmäßigen Größe: 42 Aufsteiger und 12 Paare, die erst hier einsteigen.
        t.runden[0].zuQualifizieren = 42;
        QCOMPARE(tanzWeglassenHinweise(t, 1, "Samba", *wdsf).size(), std::size_t(1));
        for (int i = 0; i < 12; ++i)
            t.runden[1].startnummern[static_cast<std::size_t>(38 + i)] = 201 + i;
        t.runden[1].startnummern.insert(t.runden[1].startnummern.begin(), {61, 62, 63, 64});
        QCOMPARE(planmaessigePaare(t, t.runden[1]), 54);
        QVERIFY(tanzWeglassenHinweise(t, 1, "Samba", *wdsf).empty());
        t.runden[0].startnummern.resize(60);
        QCOMPARE(tanzWeglassenHinweise(t, 0, "Samba", *wdsf).size(), std::size_t(1));
        vermerkeTanzwahl(t, 0, "Samba", "Kim", "2027-05-01T10:00:00", *wdsf); // die Abweichung steht im Bericht
        QVERIFY(t.ablauf.vermerke.back().text.find("entschieden von Kim. Abweichung: Vier Tänze") != std::string::npos);
        // Nach der ersten Wertung und in der Endrunde nicht mehr.
        normalisiere(t);
        t.runden[1].wertungen[0][0][0] = 1;
        QVERIFY(!lasseTanzWeg(t, 1, "Samba", "Kim").empty());
        QCOMPARE(t.runden[1].wertungen.size(), std::size_t(5));
        t.runden[1].art = Rundenart::Endrunde;
        QVERIFY(!tanzWeglassenMoeglich(t, 1));
    }

    void auslosungDerRunde()
    {
        Turnier t;
        t.taenze = {"Samba", "Jive"};
        Runde r;
        r.startnummern = {1, 2, 3, 4, 5};
        QVERIFY(!hatAuslosung(r));
        QVERIFY(!auslosungPasst(t, r));
        r.auslosung.gruppen = loseGruppen(r.startnummern, 2, 2, 5);
        r.auslosung.herkunft = Losherkunft::Ausgelost;
        QVERIFY(hatAuslosung(r) && auslosungPasst(t, r));
        // Starterfeld ändert sich: Auslosung bleibt, passt aber nicht mehr
        r.startnummern = {1, 2, 3, 5, 6};
        QVERIFY(hatAuslosung(r));
        QVERIFY(!auslosungPasst(t, r));
        // Anpassen: 4 gestrichen, 6 in die kleinste Gruppe angehängt, Rest unverändert
        const Auslosung alt = r.auslosung.gruppen;
        const Auslosung neu = passeAuslosungAn(alt, r.startnummern, 2);
        QVERIFY(pruefeAuslosung(neu, r.startnummern, 2).empty());
        for (std::size_t d = 0; d < 2; ++d) {
            QCOMPARE(neu[d].size(), alt[d].size());
            for (std::size_t g = 0; g < alt[d].size(); ++g)
                for (int x : alt[d][g])
                    if (x != 4)
                        QVERIFY(std::find(neu[d][g].begin(), neu[d][g].end(), x) != neu[d][g].end());
            QCOMPARE(neu[d][0].size() + neu[d][1].size(), std::size_t(5));
        }
        // Tanz dazu: übernimmt die Einteilung des ersten
        const Auslosung drei = passeAuslosungAn(alt, {1, 2, 3, 4, 5}, 3);
        QCOMPARE(drei.size(), std::size_t(3));
        QCOMPARE(drei[2], drei[0]);
    }

    void externeAuslosung()
    {
        std::vector<std::string> fehler;
        const auto g = leseGruppenZeilen({"12, 14 ; 16", "", "11\t13 15", "  17  "}, &fehler);
        QVERIFY(fehler.empty());
        QCOMPARE(g, (std::vector<std::vector<int>>{{12, 14, 16}, {11, 13, 15}, {17}}));
        leseGruppenZeilen({"12 1a", "x", "-3"}, &fehler);
        QCOMPARE(fehler.size(), std::size_t(3));
        QCOMPARE(fehler[0], std::string("Zeile 1: „1a“ ist keine Startnummer."));
        // Startreihenfolge (Formation): je Zeile eine Nummer, für alle Tänze gleich
        fehler.clear();
        const auto reihe = leseGruppenZeilen({"3", "1", "2"}, &fehler);
        const Auslosung a = baueAuslosung({reihe}, 4, true);
        QCOMPARE(a.size(), std::size_t(4));
        QCOMPARE(a[3], (std::vector<std::vector<int>>{{3}, {1}, {2}}));
        QVERIFY(pruefeAuslosung(a, {1, 2, 3}, 4).empty());
        // je Tanz eigene Einteilung, eine fehlt
        const Auslosung b = baueAuslosung({reihe}, 2, false);
        QCOMPARE(pruefeAuslosung(b, {1, 2, 3}, 2).size(), std::size_t(1));
    }

    // C 19.1: Ein disqualifiziertes Paar kommt nicht weiter und zählt beim Schnitt nicht mit.
    void disqualifizierteNichtImSchnitt()
    {
        Turnier t;
        t.turnierform = "Einzel";
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.zuQualifizieren = 6;
        vr.eingabeart = Eingabeart::Kreuzsumme;
        for (int nr = 101; nr <= 112; ++nr)
            vr.startnummern.push_back(nr);
        vr.kreuzsummen = {10, 10, 10, 10, 10, 8, 2, 0, 0, 0, 0, 0};
        t.runden.push_back(vr);
        const Regelwerk &rw = regelnDesTurniers(Veranstaltung{}, t);
        QCOMPARE(feldDerFolgerunde(t, 0, 6, rw), (Liste{101, 102, 103, 104, 105, 106}));

        t.runden[0].ausfaelle.push_back({101, 1, Ausfallart::Disqualifikation, false, "Grund"});
        QCOMPARE(disqualifizierteBis(t, 0), (Liste{101}));
        QCOMPARE(feldDerFolgerunde(t, 0, 6, rw), (Liste{102, 103, 104, 105, 106, 107}));
        const auto e = vorrundenergebnis(t, 0);
        QCOMPARE(e.reihenfolge.size(), std::size_t(11));
        QCOMPARE(e.ausgeschlossen, (Liste{0}));
        const Schnittanalyse sa = schnittanalyse(t, 0, rw);
        for (const auto &o : sa.optionen)
            QVERIFY(o.paare < 12);
        const auto q = qualifikationszeilen(t, 0, 6, rw);
        QCOMPARE(q.size(), std::size_t(12));
        QCOMPARE(q.back().startnummer, 101);
        QVERIFY(q.back().lage == Qualifikationszeile::Lage::Disqualifiziert);

        // Ein Ausfall ohne Disqualifikation nimmt niemanden aus dem Schnitt.
        t.runden[0].ausfaelle[0].art = Ausfallart::Verletzung;
        QCOMPARE(feldDerFolgerunde(t, 0, 6, rw).front(), 101);
        // Disqualifikation wegen Schrittbegrenzung wirkt wie jede andere.
        t.runden[0].ausfaelle.clear();
        setzeSchrittvermerk(t.runden[0], 101, true);
        QCOMPARE(feldDerFolgerunde(t, 0, 6, rw).front(), 102);

        // Ausgeschiedene: disqualifiziert am Ende und ohne Platz, sein Platz (hier 7, die meisten Kreuze) bleibt frei.
        Runde er;
        er.startnummern = {102, 103, 104, 105, 106, 107};
        t.runden.push_back(er);
        const auto a = ausgeschiedenePaare(t, 0);
        QCOMPARE(a.size(), std::size_t(6));
        QCOMPARE(a.back().startnummer, 101);
        QVERIFY(a.back().disqualifiziert);
        QCOMPARE(a.back().platzVon, 0);
        QCOMPARE(a.front().platzVon, 8);
        QCOMPARE(a.front().platzBis, 12);
        const Gesamtergebnis g = gesamtergebnisOhneStichrunden(t); // Endrunde noch offen, dieselben Plätze
        for (const Ergebniszeile &z : g.zeilen)
            if (z.startnummer >= 108)
                QCOMPARE(z.platz.von, 8);
    }

    // F I 6.5.4.3: Nach einer Korrektur haben der Letzte im Feld und der Erste dahinter gleich viele Kreuze. Die
    // Folgerunde gilt als abweichend, auch wenn die ersten sechs nach Startnummer unverändert sind.
    void korrekturErzeugtGleichstandAmSchnitt()
    {
        Turnier t;
        t.turnierform = "Einzel";
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.zuQualifizieren = 6;
        vr.eingabeart = Eingabeart::Kreuzsumme;
        vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8, 9};
        vr.kreuzsummen = {9, 8, 7, 6, 5, 4, 3, 2, 1};
        vr.schnitt = 6;
        vr.beendet = "2026-12-25T10:00:00";
        t.runden.push_back(vr);
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {1, 2, 3, 4, 5, 6};
        t.runden.push_back(er);
        const Regelwerk &regeln = regelnDesTurniers(Veranstaltung{}, t);
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln));
        t.runden[0].kreuzsummen[6] = 4; // Nr. 7 jetzt so viele wie Nr. 6
        QVERIFY(folgerundeWeichtAb(t, 0, 6, regeln));
        QVERIFY(feldNachKorrekturOffen(t, 0, regeln));
        t.runden[1].feldBehalten = {1, 2, 3, 4, 5, 6}; // mit Begründung behalten
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln));
        t.runden[1].feldBehalten.clear();
        t.runden[0].kreuzsummen[8] = 2; // ein Gleichstand hinter dem Schnitt ändert nichts
        t.runden[0].kreuzsummen[6] = 3;
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln));
    }

    // Befund TL-1 vom 1.1.2027: Wer sich verletzt oder aufgibt, zählt bei der Auswahl mit. Die Warnung nach einer Korrektur
    // rechnete ohne ihn und meldete ein unverändertes Feld als abweichend.
    void ausfallVermerkIstKeineAbweichung_data()
    {
        QTest::addColumn<int>("art");
        QTest::addColumn<int>("abTanz");
        for (const auto &[name, art] : {std::pair{"Verletzung", Ausfallart::Verletzung}, {"Aufgabe", Ausfallart::Aufgabe}})
            for (int ab : {1, 5})
                QTest::newRow(qPrintable(QStringLiteral("%1 ab %2").arg(name).arg(ab))) << static_cast<int>(art) << ab;
    }
    void ausfallVermerkIstKeineAbweichung()
    {
        QFETCH(int, art);
        QFETCH(int, abTanz);
        Turnier t;
        t.turnierform = "Einzel";
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.zuQualifizieren = 7;
        vr.eingabeart = Eingabeart::Kreuzsumme;
        vr.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        for (int i = 1; i <= 13; ++i)
            vr.startnummern.push_back(i);
        vr.kreuzsummen = {16, 16, 12, 12, 8, 8, 8, 4, 4, 0, 0, 0, 0};
        vr.ausfaelle = {{3, abTanz, static_cast<Ausfallart>(art), false, "Test"}};
        vr.beendet = "2026-12-25T10:00:00";
        t.runden.push_back(vr);
        const Regelwerk &regeln = regelnDesTurniers(Veranstaltung{}, t);
        const std::vector<int> grenzen = vorrundenergebnis(t, 0).moeglicheSchnitte;
        QVERIFY(std::find(grenzen.begin(), grenzen.end(), 7) != grenzen.end());
        std::string f;
        QVERIFY2(legeNaechsteRundeAn(t, 0, 7, Rundenart::Endrunde, regeln, &f), f.c_str());
        const int feld = static_cast<int>(t.runden[1].startnummern.size());
        QVERIFY(!folgerundeWeichtAb(t, 0, feld, regeln));
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln));
        // Wirkliche Abweichungen meldet die Warnung weiter.
        Turnier gleich = t;
        gleich.runden[0].kreuzsummen[7] = 8; // Nr. 8 jetzt gleichauf mit dem Letzten im Feld
        QVERIFY(feldNachKorrekturOffen(gleich, 0, regeln));
        Turnier anders = t;
        anders.runden[0].kreuzsummen[7] = 12;
        anders.runden[0].kreuzsummen[6] = 4; // Nr. 8 statt Nr. 7
        QVERIFY(feldNachKorrekturOffen(anders, 0, regeln));
    }

    // Gegenprüfung zur Prüfrunde 3, N4: Alle kamen wegen eines Gleichstands weiter; nach einer Korrektur gibt es ihn nicht mehr.
    void gleichstandEntfaelltNachKorrektur()
    {
        Veranstaltung v;
        Turnier t;
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.zuQualifizieren = 12;
        vr.eingabeart = Eingabeart::Kreuzsumme;
        for (int nr = 1; nr <= 14; ++nr) {
            vr.startnummern.push_back(nr);
            vr.kreuzsummen.push_back(nr < 12 ? 20 - nr : 4); // Nr. 12 bis 14 gleich
        }
        vr.taenze = {"Tango"};
        vr.schnitt = 14;
        vr.beendet = "2026-12-25T10:00:00";
        t.runden.push_back(vr);
        Runde zr;
        zr.art = Rundenart::Zwischenrunde;
        zr.startnummern = vr.startnummern;
        zr.taenze = {"Tango"};
        t.runden.push_back(zr);
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln));
        t.runden[0].kreuzsummen[13] = 3;
        t.runden[0].kreuzsummen[12] = 3; // jetzt zwölf ohne Gleichstand
        QVERIFY(feldNachKorrekturOffen(t, 0, regeln));
        t.runden[1].feldBehalten = zr.startnummern; // mit Begründung behalten
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln));
        t.runden[1].feldBehalten.clear();
        t.runden[0].schnittBegruendung = "alle weiter"; // gleich so entschieden
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln));
    }

    void korrekturNachRundenende()
    {
        Turnier t;
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.startnummern = {1, 2};
        t.runden.push_back(vr);
        t.ablauf.esvErstellt = t.ablauf.unterschrieben = t.ablauf.berichtErstellt = t.ablauf.ergebnislisteErstellt = true;
        unterlagenVeraltet(t);
        QVERIFY(!t.ablauf.esvErstellt && !t.ablauf.unterschrieben && !t.ablauf.berichtErstellt && !t.ablauf.ergebnislisteErstellt);
        vermerkeKorrektur(t, 0, "2026-12-25T10:00:00", "B, Tango, Nr. 1", "leer", "3");
        QVERIFY(t.ablauf.vermerke.empty()); // Runde läuft noch: Eingabe, keine Korrektur
        t.runden[0].beendet = "2026-12-25T09:00:00";
        vermerkeKorrektur(t, 0, "2026-12-25T10:00:00", "B, Tango, Nr. 1", "2", "leer");
        vermerkeKorrektur(t, 0, "2026-12-25T10:00:01", "B, Tango, Nr. 2", "1", "2");
        vermerkeKorrektur(t, 0, "2026-12-25T10:00:02", "B, Tango, Nr. 1", "leer", "1");
        QCOMPARE(t.ablauf.vermerke.size(), std::size_t(2));
        QVERIFY(t.ablauf.vermerke[0].text.find("Nr. 1: 2 → 1") != std::string::npos);
        vermerkeKorrektur(t, 0, "2026-12-25T10:00:03", "B, Tango, Nr. 1", "1", "2"); // zurück auf den alten Wert
        QCOMPARE(t.ablauf.vermerke.size(), std::size_t(1));
    }

    void rueckzugMitNachruecker()
    {
        Turnier t;
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.zuQualifizieren = 4;
        vr.eingabeart = Eingabeart::Kreuzsumme;
        vr.startnummern = {1, 2, 3, 4, 5, 6};
        vr.kreuzsummen = {9, 8, 7, 6, 5, 1};
        vr.taenze = {"Tango"};
        t.runden.push_back(vr);
        Runde zr = vr;
        zr.art = Rundenart::Zwischenrunde;
        zr.kreuzsummen.clear();
        zr.startnummern = {1, 2, 3, 4};
        zr.auslosung.gruppen = {{{4, 1}, {3, 2}}};
        zr.auslosung.herkunft = Losherkunft::Ausgelost;
        t.runden.push_back(zr);
        QVERIFY(auslosungPasst(t, t.runden[1]));
        t.runden[1].ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten, true, {}});
        rueckeFuerNach(t, 1, 3, 5);
        QCOMPARE(t.runden[1].auslosung.gruppen, (Auslosung{{{1, 4}, {2, 5}}}));
        QCOMPARE(t.runden[1].startnummern, (Liste{1, 2, 3, 4, 5}));
        QVERIFY(auslosungPasst(t, t.runden[1]));
    }

    void rueckzugUndZurueck()
    {
        Turnier t;
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.zuQualifizieren = 4;
        vr.eingabeart = Eingabeart::Kreuzsumme;
        vr.startnummern = {1, 2, 3, 4, 5, 6};
        vr.kreuzsummen = {9, 8, 7, 6, 5, 1};
        vr.taenze = {"Tango"};
        t.runden.push_back(vr);
        Runde zr = vr;
        zr.art = Rundenart::Zwischenrunde;
        zr.kreuzsummen.clear();
        zr.startnummern = {1, 2, 3, 4};
        zr.auslosung.gruppen = {{{4, 1}, {3, 2}}};
        zr.auslosung.herkunft = Losherkunft::Ausgelost;
        t.runden.push_back(zr);
        // Ohne Nachrücker: Das Paar steht in keiner Gruppe mehr und kommt in dieselbe zurück.
        zieheVorRundeZurueck(t, 1, 3, false, 0);
        QCOMPARE(t.runden[1].auslosung.gruppen, (Auslosung{{{4, 1}, {2}}}));
        QVERIFY(auslosungPasst(t, t.runden[1]));
        QVERIFY(nimmRueckzugZurueck(t, 1, 3).empty());
        QCOMPARE(t.runden[1].auslosung.gruppen, (Auslosung{{{1, 4}, {2, 3}}}));
        QVERIFY(t.runden[1].ausfaelle.empty());
        // Mit Nachrücker: Er übernimmt den Platz und gibt ihn wieder her.
        zieheVorRundeZurueck(t, 1, 3, true, 5);
        QCOMPARE(t.runden[1].startnummern, (Liste{1, 2, 3, 4, 5}));
        QCOMPARE(t.runden[1].auslosung.gruppen, (Auslosung{{{1, 4}, {2, 5}}}));
        QVERIFY(nimmRueckzugZurueck(t, 1, 3).empty());
        QCOMPARE(t.runden[1].startnummern, (Liste{1, 2, 3, 4}));
        QCOMPARE(t.runden[1].auslosung.gruppen, (Auslosung{{{1, 4}, {2, 3}}}));
        QVERIFY(t.runden[1].nachgerueckt.empty());
        // Hat der Nachrücker schon Wertungen, bleibt es dabei.
        zieheVorRundeZurueck(t, 1, 3, true, 5);
        t.runden[1].kreuzsummen = {-1, -1, -1, -1, 4};
        QVERIFY(!nimmRueckzugZurueck(t, 1, 3).empty());
        QCOMPARE(t.runden[1].startnummern.size(), std::size_t(5));
    }

    void nachgerueckteSindKeineAbweichung()
    {
        Veranstaltung v;
        Turnier t;
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.zuQualifizieren = 4;
        vr.eingabeart = Eingabeart::Kreuzsumme;
        vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8, 9};
        vr.kreuzsummen = {9, 8, 7, 6, 5, 4, 3, 2, 1};
        vr.taenze = {"Tango"};
        vr.schnitt = 6;
        vr.beendet = "2026-12-25T10:00:00";
        t.runden.push_back(vr);
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {1, 2, 3, 4, 5, 6};
        er.taenze = {"Tango"};
        t.runden.push_back(er);
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        QVERIFY(!folgerundeWeichtAb(t, 0, 6, regeln));
        zieheVorRundeZurueck(t, 1, 6, false, 7);
        QVERIFY(!folgerundeWeichtAb(t, 0, 6, regeln)); // Nr. 7 ist nachgerückt
        t.runden[0].kreuzsummen[8] = 10;                // Korrektur: Nr. 9 statt Nr. 6 weiter
        QVERIFY(feldNachKorrekturOffen(t, 0, regeln));
        t.runden[1].feldBehalten = {1, 2, 3, 4, 5, 9};  // mit Begründung behalten
        QVERIFY(!feldNachKorrekturOffen(t, 0, regeln));
    }

    void nachrueckenZuruecknehmen()
    {
        Veranstaltung v;
        Turnier t;
        Runde vr;
        vr.startnummern = {1, 2, 3, 4};
        vr.schnitt = 2;
        vr.beendet = "2026-12-25T10:00:00";
        t.runden.push_back(vr);
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {1, 2, 3};
        er.nachgerueckt = {{3, 0}};
        er.auslosung.gruppen = {{{1, 3}, {2}}};
        er.auslosung.herkunft = Losherkunft::Ausgelost;
        t.runden.push_back(er);
        Turnier u = t;
        u.runden[1].ajs.wertungen.push_back({0, 3, 1, 700, -1});
        QVERIFY(!nimmNachrueckenZurueck(u, 1, 3, false).empty()); // schon gewertet: bleibt
        QCOMPARE(u.runden[1].startnummern.size(), std::size_t(3));
        QVERIFY(!nimmNachrueckenZurueck(t, 1, 2, false).empty()); // nicht nachgerückt
        QVERIFY(nimmNachrueckenZurueck(t, 1, 3, true).empty());
        QCOMPARE(t.runden[1].startnummern.size(), std::size_t(3)); // nur geprüft
        QVERIFY(nimmNachrueckenZurueck(t, 1, 3, false).empty());
        QCOMPARE(t.runden[1].startnummern, (Liste{1, 2}));
        QCOMPARE(t.runden[1].auslosung.gruppen, (Auslosung{{{1}, {2}}}));
        QVERIFY(t.runden[1].nachgerueckt.empty());
    }

    // Zwei fallen nacheinander aus: Beim Zurücknehmen behält jeder seine eigenen Wertungen.
    void zweiWertungsrichterZuruecknehmen()
    {
        Veranstaltung v;
        Turnier t;
        t.wertungsrichterIds = {11, 12, 13, 14, 15};
        for (int id : t.wertungsrichterIds)
            v.wertungsrichter.push_back({.id = id, .name = std::to_string(id)});
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {1, 2, 3, 4, 5};
        er.taenze = {"Tango"};
        er.wertungsrichterIds = t.wertungsrichterIds;
        er.wertungen = {{{1, 2, 3, 4, 5}, {2, 3, 4, 5, 1}, {3, 4, 5, 1, 2}, {4, 5, 1, 2, 3}, {5, 1, 2, 3, 4}}};
        const auto alle = er.wertungen;
        t.runden.push_back(er);
        t.ablauf.runde = 0;
        for (int id : {14, 11}) {
            QVERIFY(nimmWertungsrichterHeraus(t, id));
            QVERIFY(streicheAusLaufenderRunde(t, 0, id));
        }
        QCOMPARE(t.runden[0].wertungen[0][0], (Liste{2, 3, 5}));
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2026-12-25T10:00:00", "Irrtum", {}));
        QCOMPARE(t.runden[0].wertungen[0][0], (Liste{1, 2, 3, 5}));
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2026-12-25T10:01:00", "Irrtum", {}));
        QCOMPARE(t.runden[0].wertungen, alle);
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (Liste{11, 12, 13, 14, 15}));
        // 11 fällt aus, wertet die Runde aber noch zu Ende und wird erst nach 14 gestrichen.
        QVERIFY(nimmWertungsrichterHeraus(t, 11));
        QVERIFY(nimmWertungsrichterHeraus(t, 14));
        QVERIFY(streicheAusLaufenderRunde(t, 0, 14));
        QVERIFY(streicheAusLaufenderRunde(t, 0, 11));
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2026-12-25T10:02:00", "Irrtum", {}));
        QCOMPARE(t.runden[0].wertungen[0][0], (Liste{2, 3, 4, 5})); // 11 bleibt gestrichen
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2026-12-25T10:03:00", "Irrtum", {}));
        QCOMPARE(t.runden[0].wertungen, alle);
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (Liste{11, 12, 13, 14, 15}));
    }

    // Kreuzsummen gelten für das ganze Gericht: zurück kommen sie nur, wenn wieder dieselben werten.
    void kreuzsummenNachZweiGestrichenen()
    {
        Veranstaltung v;
        Turnier t;
        t.wertungsrichterIds = {11, 12, 13, 14, 15};
        for (int id : t.wertungsrichterIds)
            v.wertungsrichter.push_back({.id = id, .name = std::to_string(id)});
        Runde r;
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.zuQualifizieren = 2;
        r.startnummern = {1, 2, 3};
        r.taenze = {"Tango"};
        r.wertungsrichterIds = t.wertungsrichterIds;
        r.kreuzsummen = {5, 4, 1};
        t.runden.push_back(r);
        t.ablauf.runde = 0;
        QVERIFY(nimmWertungsrichterHeraus(t, 11));
        QVERIFY(nimmWertungsrichterHeraus(t, 14));
        QVERIFY(streicheAusLaufenderRunde(t, 0, 14));
        QVERIFY(streicheAusLaufenderRunde(t, 0, 11));
        for (const char *zeit : {"2026-12-25T10:00:00", "2026-12-25T10:01:00"}) {
            QVERIFY(nimmGerichtswechselZurueck(v, t, zeit, "Irrtum", {}));
            QCOMPARE(t.runden[0].kreuzsummen, (Liste{-1, -1, -1}));
        }
        // In der richtigen Reihenfolge ist danach alles wie vorher.
        t.runden[0].kreuzsummen = {5, 4, 1};
        QVERIFY(nimmWertungsrichterHeraus(t, 11));
        QVERIFY(streicheAusLaufenderRunde(t, 0, 11));
        QVERIFY(nimmGerichtswechselZurueck(v, t, "2026-12-25T10:02:00", "Irrtum", {}));
        QCOMPARE(t.runden[0].kreuzsummen, (Liste{5, 4, 1}));
    }

    // Zwei Zettel nacheinander zur Korrektur geöffnet: je Feld bleibt ein Vermerk vom ersten auf den letzten Wert.
    void korrekturUeberMehrereZettel()
    {
        Turnier t;
        Runde r;
        r.beendet = "2026-12-25T09:00:00";
        t.runden.push_back(r);
        const std::string runde = rundenName(t, 0);
        const auto geoeffnet = [&](const std::string &wer) { vermerke(t, "2026-12-25T10:00:00", "Wertungsgericht", runde + ": Digi-Zettel von " + wer + " Name nach dem Rundenende zur Korrektur geöffnet (x). Begründung: y"); };
        geoeffnet("A");
        vermerkeKorrektur(t, 0, "2026-12-25T10:00:00", "A, Tango, Nr. 1", "1", "2");
        geoeffnet("B");
        vermerkeKorrektur(t, 0, "2026-12-25T10:00:01", "A, Tango, Nr. 1", "2", "3");
        QCOMPARE(t.ablauf.vermerke.size(), std::size_t(3));
        QCOMPARE(t.ablauf.vermerke[1].text, "Korrektur " + runde + ", A, Tango, Nr. 1: 1 → 3");
        geoeffnet("A"); // neu geöffnet: neuer Vorgang
        vermerkeKorrektur(t, 0, "2026-12-25T10:00:02", "A, Tango, Nr. 1", "3", "4");
        QCOMPARE(t.ablauf.vermerke.size(), std::size_t(5));
    }

    // Wer gar nicht antrat, steht hinter allen Angetretenen (auch hinter null Kreuzen) und kommt nie weiter.
    void nichtAngetretenHinterNullKreuzen()
    {
        Turnier t;
        t.wertungsrichterIds = {1, 2, 3};
        Runde r;
        r.zuQualifizieren = 2;
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.startnummern = {1, 2, 3, 4};
        r.kreuzsummen = {-1, 0, 3, 3};
        r.taenze = {"Tango"};
        r.ausfaelle.push_back({1, 0, Ausfallart::NichtAngetreten, false, "krank", {}});
        t.runden.push_back(r);
        const Vorrundenergebnis e = vorrundenergebnis(t, 0);
        QCOMPARE(e.abwesend, 1);
        QCOMPARE(e.reihenfolge.back(), 0);
        QVERIFY(std::find(e.moeglicheSchnitte.begin(), e.moeglicheSchnitte.end(), 4) == e.moeglicheSchnitte.end());
        // Die Wertungsrichter vergeben trotzdem alle Kreuze: 3 × 2 = 6 stimmt, 5 fällt auf.
        QVERIFY(!kreuzsummenkontrolle(t, t.runden[0]).weichtAb);
        t.runden[0].kreuzsummen[3] = 2;
        QVERIFY(kreuzsummenkontrolle(t, t.runden[0]).weichtAb);
        // Scheidet es erst in der Runde aus, fehlen zu Recht Kreuze.
        t.runden[0].ausfaelle[0].art = Ausfallart::Aufgabe;
        t.runden[0].taenze = {"Tango", "Quickstep"};
        t.runden[0].ausfaelle[0].abTanz = 1;
        QVERIFY(!kreuzsummenkontrolle(t, t.runden[0]).weichtAb);
    }

    void wertungsrichterMittenInDerRunde()
    {
        Turnier t;
        t.wertungsrichterIds = {11, 12, 13, 14, 15};
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {1, 2};
        er.taenze = {"Tango"};
        er.wertungsrichterIds = t.wertungsrichterIds;
        er.wertungen = {{{1, 2, 1, 1, 0}, {2, 1, 2, 2, 0}}};
        er.erfassteZettel = {12};
        t.runden.push_back(er);
        QVERIFY(streicheAusLaufenderRunde(t, 0, 12));
        QCOMPARE(t.runden[0].wertungsrichterIds, (Liste{11, 13, 14, 15}));
        QCOMPARE(t.runden[0].wertungen[0][0], (Liste{1, 1, 1, 0}));
        QVERIFY(t.runden[0].erfassteZettel.empty());
        QVERIFY(streicheAusLaufenderRunde(t, 0, 15));
        QVERIFY(!streicheAusLaufenderRunde(t, 0, 14)); // mindestens drei
        // Mit gemerktem Wechsel lässt es sich zurücknehmen; was die übrigen inzwischen abgeben, bleibt.
        {
            Veranstaltung v;
            for (int id : {11, 12, 13, 14, 15})
                v.wertungsrichter.push_back({.id = id, .name = std::to_string(id)});
            Turnier u;
            u.wertungsrichterIds = {11, 12, 13, 14, 15};
            u.runden.push_back(er);
            u.ablauf.runde = 0;
            QVERIFY(nimmWertungsrichterHeraus(u, 12));
            QVERIFY(streicheAusLaufenderRunde(u, 0, 12));
            u.runden[0].wertungen[0][0][3] = 2;
            u.runden[0].wertungen[0][1][3] = 1;
            QVERIFY(nimmGerichtswechselZurueck(v, u, "2026-12-25T10:00:00", "Irrtum", {}));
            QCOMPARE(u.runden[0].wertungen[0][0], (Liste{1, 2, 1, 1, 2}));
            QCOMPARE(u.runden[0].wertungen[0][1], (Liste{2, 1, 2, 2, 1}));
            QCOMPARE(effektiveWertungsrichter(u, u.runden[0]), (Liste{11, 12, 13, 14, 15}));
            QCOMPARE(u.runden[0].erfassteZettel, (Liste{12}));
        }
        QCOMPARE(t.runden[0].wertungsrichterIds.size(), std::size_t(3));
    }

    void ausgeschiedeneMitPlatzbereich()
    {
        Turnier t;
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
        // 1 Tanz, 2 WR: Kreuze 2, 2, 1, 1, 1, 1, 1, 0
        const int k[8][2] = {{1, 1}, {1, 1}, {1, 0}, {1, 0}, {0, 1}, {1, 0}, {0, 1}, {0, 0}};
        vr.wertungen.assign(1, std::vector<std::vector<int>>(8, std::vector<int>(2)));
        for (int i = 0; i < 8; ++i)
            for (int w = 0; w < 2; ++w)
                vr.wertungen[0][i][w] = k[i][w];
        t.runden.push_back(vr);
        QVERIFY(ausgeschiedenePaare(t, 0).empty()); // keine Folgerunde
        Runde er;
        er.startnummern = {1, 2, 3}; // Turnierleitung nimmt Nr. 3 aus der Gleichheit
        t.runden.push_back(er);
        const auto a = ausgeschiedenePaare(t, 0);
        QCOMPARE(a.size(), std::size_t(5));
        // Nr. 4–7 mit je 1 Kreuz teilen 4.–7.; Nr. 8 ohne Kreuz: 8.
        for (int i = 0; i < 4; ++i) {
            QCOMPARE(a[i].startnummer, 4 + i);
            QCOMPARE(a[i].platzVon, 4);
            QCOMPARE(a[i].platzBis, 7);
        }
        QCOMPARE(a[4].startnummer, 8);
        QCOMPARE(a[4].platzVon, 8);
        QCOMPARE(a[4].kreuze, 0);
        QVERIFY(ausgeschiedenePaare(t, 1).empty()); // Endrunde
        QCOMPARE(standardGruppenzahl(9), 2);
        QCOMPARE(standardGruppenzahl(0), 1);
    }

    // ADR „Regelwerk als Daten, Verfahren als Code“: Der Kern fragt nie nach
    // einer Fassungskennung. Erlaubt sind Kennungen nur in Kommentaren.
    // Vorrang der Herkunft beim Anmelden; bleibt je Herkunft eine Fassung je Kennung.
    void regelwerkAnmeldenNachHerkunft()
    {
        auto wiederherstellen = qScopeGuard([] {
            for (const Regelherkunft h : {Regelherkunft::Eigen, Regelherkunft::Eingebettet, Regelherkunft::Mitgeliefert})
                entferneRegelwerke(h);
            meldeMitgelieferteRegelwerkeAn(nullptr, QStringLiteral(TZ_REGELWERK_ORDNER));
        });
        entferneRegelwerke(Regelherkunft::Mitgeliefert);
        std::string fehler;
        const auto melde = [&fehler](Regelherkunft h, const char *verband, const char *name, const char *pruefsumme) {
            Regelwerk r;
            r.verband = verband;
            r.fassung = "k1";
            r.anzeigename = name;
            r.gueltigAb = "2040-01-01";
            r.herkunft = h;
            r.pruefsumme = pruefsumme;
            fehler.clear();
            return registriereRegelwerk(r, &fehler);
        };
        QVERIFY(!melde(Regelherkunft::Mitgeliefert, "XYZ", "fremd", "p0"));
        QCOMPARE(fehler, std::string("unbekannter Verband „XYZ“"));

        QVERIFY(melde(Regelherkunft::Eigen, "DTV", "eigen alt", "p1"));
        QVERIFY(melde(Regelherkunft::Eigen, "DTV", "eigen neu", "p2")); // ersetzt
        QCOMPARE(angemeldeteRegelwerke().size(), std::size_t(1));
        QCOMPARE(findeRegelwerk(Verband::DTV, "k1")->anzeigename, std::string("eigen neu"));

        QVERIFY(melde(Regelherkunft::Mitgeliefert, "DTV", "mitgeliefert", "p3")); // geht vor
        QCOMPARE(angemeldeteRegelwerke().size(), std::size_t(1));
        QCOMPARE(findeRegelwerk(Verband::DTV, "k1")->anzeigename, std::string("mitgeliefert"));
        QVERIFY(!melde(Regelherkunft::Eigen, "DTV", "eigen", "p4"));
        QCOMPARE(fehler, std::string("Die Kennung „k1“ gehört zu einer mitgelieferten Fassung (mitgeliefert) und darf nicht überdeckt werden."));
        QVERIFY(melde(Regelherkunft::Eigen, "WDSF", "anderer Verband", "p5"));
        QCOMPARE(angemeldeteRegelwerke().size(), std::size_t(2));

        // Eingebettet: nur über die Prüfsumme, die erste bleibt; verdrängt nichts.
        QVERIFY(melde(Regelherkunft::Eingebettet, "DTV", "eingebettet", "p6"));
        QVERIFY(melde(Regelherkunft::Eingebettet, "DTV", "eingebettet doppelt", "p6"));
        QCOMPARE(findeRegelwerk(Verband::DTV, "k1", "p6")->anzeigename, std::string("eingebettet"));
        QCOMPARE(findeRegelwerk(Verband::DTV, "k1", "p3")->anzeigename, std::string("mitgeliefert"));
        QCOMPARE(angemeldeteRegelwerke().size(), std::size_t(2));
    }

    // Nutzer 2026-12-19: „TSO: es kann auch mehrere Versionen pro Jahr geben“ und
    // „solange es kein aktuelles Regelwerk gibt, gilt immer das letzte vorhandene“.
    // Künstliche Fassungen; danach werden die mitgelieferten neu angemeldet.
    void mehrereFassungenJeJahr()
    {
        // Mitgelieferte Fassungen auch bei einem Fehlschlag mitten im Test
        // wiederherstellen (Review-Fund 9); die Prüfung am Ende bleibt.
        auto wiederherstellen = qScopeGuard([] {
            entferneRegelwerke(Regelherkunft::Mitgeliefert);
            meldeMitgelieferteRegelwerkeAn(nullptr, QStringLiteral(TZ_REGELWERK_ORDNER));
        });
        entferneRegelwerke(Regelherkunft::Mitgeliefert);
        auto fassung = [](const char *verband, const char *k, const char *ab, const char *bis, std::string *fehler = nullptr) {
            Regelwerk r;
            r.verband = verband;
            r.fassung = k;
            r.anzeigename = std::string("Test ") + k;
            r.gueltigAb = ab;
            r.gueltigBis = bis;
            return registriereRegelwerk(r, fehler);
        };
        // Drei Fassungen in einem Jahr; Kennungen bewusst keine Jahreszahl-Form,
        // und alphabetisch anders sortiert als nach gültigAb.
        QVERIFY(fassung("DTV", "z-fruehjahr", "2030-01-01", ""));
        QVERIFY(fassung("DTV", "a-sommer", "2030-07-01", ""));
        QVERIFY(fassung("DTV", "m-herbst", "2030-10-01", "2030-12-31"));
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2030-06-30"), std::string("z-fruehjahr"));
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2030-07-01"), std::string("a-sommer"));
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2030-11-15"), std::string("m-herbst"));
        QCOMPARE(neuesteFassung(Verband::DTV), std::string("m-herbst"));
        // Datumswechsel innerhalb des Jahres über eine Grenze → Rückfrage
        QVERIFY(fassungsgrenze("2030-06-30", "2030-07-01"));
        QVERIFY(!fassungsgrenze("2030-07-01", "2030-09-30"));
        // Jüngste Fassung mit Ende in der Vergangenheit: gilt trotzdem weiter
        Fassungswahl w = waehleFassungFuerDatum(Verband::DTV, "2031-02-01");
        QCOMPARE(w.kennung, std::string("m-herbst"));
        QVERIFY(w.ersatz);
        QCOMPARE(QString::fromStdString(w.hinweis),
                 QStringLiteral("Für den 01.02.2031 liegt keine eigene Fassung vor; es gilt die letzte vorhandene: Test m-herbst."));
        // Vor der ältesten: die älteste, mit Hinweis
        w = waehleFassungFuerDatum(Verband::DTV, "2029-05-05");
        QCOMPARE(w.kennung, std::string("z-fruehjahr"));
        QVERIFY(w.ersatz && QString::fromStdString(w.hinweis).contains(QStringLiteral("älteste")));
        Veranstaltung v;
        v.datumVon = "2031-03-01";
        belegeRegelwerkVor(v);
        QCOMPARE(v.regelwerk.tso, std::string("m-herbst")); // nie ohne Regelwerk
        // Gleiches gültigAb → abgelehnt
        std::string fehler;
        QVERIFY(!fassung("DTV", "doppelt", "2030-07-01", "", &fehler));
        QVERIFY(QString::fromStdString(fehler).contains(QStringLiteral("selben Tag")));
        QVERIFY(pruefeFassungsfolge().empty());
        // Lücke und Überlappung (WDSF): Lücke → die letzte vorher begonnene;
        // Überlappung → das spätere gültigAb gewinnt, Warnung
        QVERIFY(fassung("WDSF", "w1", "2030-01-01", "2030-03-31"));
        QVERIFY(fassung("WDSF", "w2", "2030-06-01", "2030-09-30"));
        QVERIFY(fassung("WDSF", "w3", "2030-09-01", ""));
        w = waehleFassungFuerDatum(Verband::WDSF, "2030-05-01");
        QCOMPARE(w.kennung, std::string("w1"));
        QVERIFY(w.ersatz);
        QCOMPARE(fassungFuerDatum(Verband::WDSF, "2030-09-15"), std::string("w3"));
        const auto warnungen = pruefeFassungsfolge();
        QCOMPARE(warnungen.size(), std::size_t(1));
        QVERIFY(QString::fromStdString(warnungen.front()).contains(QStringLiteral("„w2“")));

        entferneRegelwerke(Regelherkunft::Mitgeliefert);
        QStringList m;
        meldeMitgelieferteRegelwerkeAn(&m, QStringLiteral(TZ_REGELWERK_ORDNER));
        QVERIFY2(m.isEmpty(), qPrintable(m.join(u'\n')));
        QVERIFY(!fassungBekannt(Verband::DTV, "a-sommer"));
        QCOMPARE(fassungFuerDatum(Verband::DTV, "2027-06-01"), std::string("2027"));
    }

    void keineFassungsvergleicheImKern()
    {
        const QDir d(QStringLiteral(TZ_QUELLEN "/kern"));
        const QRegularExpression verboten(QStringLiteral(
            "(==|!=|>=|<=|<|>)\\s*\"20\\d\\d|\"20\\d\\d\"\\s*(==|!=|>=|<=)|tsoAb20\\d\\d|\"unversioniert\""));
        QStringList funde;
        for (const QString &name : d.entryList({QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files)) {
            QFile f(d.filePath(name));
            QVERIFY(f.open(QIODevice::ReadOnly));
            int nr = 0;
            for (const QByteArray &zeile : f.readAll().split('\n')) {
                ++nr;
                QString z = QString::fromUtf8(zeile);
                const int kommentar = static_cast<int>(z.indexOf(QStringLiteral("//")));
                if (kommentar >= 0)
                    z = z.left(kommentar);
                if (verboten.match(z).hasMatch())
                    funde << QStringLiteral("%1:%2: %3").arg(name).arg(nr).arg(z.trimmed());
            }
        }
        QVERIFY2(funde.isEmpty(), qPrintable(funde.join(u'\n')));
    }

    // Kennungen sind freie Zeichenketten (mehrere Fassungen je Jahr): nirgends
    // als Zahl lesen oder auf die ersten vier Zeichen kürzen.
    void fassungskennungNieAlsJahreszahl()
    {
        const QRegularExpression verboten(QStringLiteral(
            "(stoi|stol|atoi|toInt|toUInt)\\s*\\([^;]*(fassung|kennung|\\.tso\\b|\\.wdsf\\b)"
            "|(fassung|kennung|\\.tso\\b|\\.wdsf\\b)[^;]*(\\.toInt\\(|\\.substr\\(\\s*0\\s*,\\s*4\\s*\\)|\\.left\\(\\s*4\\s*\\))"));
        QStringList funde;
        for (const char *ordner : {"kern", "daten", "druck", "html", "esv", "import", "app", "server"}) {
            const QDir d(QStringLiteral(TZ_QUELLEN "/") + QLatin1String(ordner));
            for (const QString &name : d.entryList({QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files)) {
                QFile f(d.filePath(name));
                QVERIFY(f.open(QIODevice::ReadOnly));
                int nr = 0;
                for (const QByteArray &zeile : f.readAll().split('\n')) {
                    ++nr;
                    QString z = QString::fromUtf8(zeile);
                    const int kommentar = static_cast<int>(z.indexOf(QStringLiteral("//")));
                    if (kommentar >= 0)
                        z = z.left(kommentar);
                    if (verboten.match(z).hasMatch())
                        funde << QStringLiteral("%1/%2:%3: %4").arg(QLatin1String(ordner), name).arg(nr).arg(z.trimmed());
                }
            }
        }
        QVERIFY2(funde.isEmpty(), qPrintable(funde.join(u'\n')));
    }

    // TSO F I 6.5.3.2: ab der 96er-Runde dieselben Gruppen für alle Tänze, als Vorschlag. Befund R2-DTV-2.
    void gemeinsameGruppenAbDer96erRunde()
    {
        const Regelwerk regeln = tso("2027");
        for (const auto &[paare, art] : {std::pair{95, Losart::JeTanz}, std::pair{96, Losart::AlleTaenzeGleich}, std::pair{120, Losart::AlleTaenzeGleich}}) {
            Turnier t;
            t.turnierform = "OT";
            Runde r;
            for (int nr = 1; nr <= paare; ++nr)
                r.startnummern.push_back(nr);
            t.runden = {r};
            QCOMPARE(int(losartDerRunde(t, t.runden[0], regeln)), int(art));
            t.losartGewaehlt = true; // von Hand gewählt geht vor
            QCOMPARE(int(losartDerRunde(t, t.runden[0], regeln)), int(Losart::JeTanz));
        }
    }
};

QTEST_APPLESS_MAIN(TstRundenablauf)
#include "tst_rundenablauf.moc"
