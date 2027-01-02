// Seite „Runden“ ohne Oberfläche: Stand einer Kreuzrunde (Abweichungen, Schnitt, Plätze, was danach folgt) und
// Auslosung (Herkunft, Tabelle, Eingabe von Hand). Nur erfundene Angaben.
#include "testregelwerk.h"

#include "auslosungseingabe.h"
#include "kreuzrundenstand.h"

#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QTest>

using namespace tz;

namespace {

// Acht Paare (201–208), drei Wertungsrichter, zwei Tänze. Jedes Paar bekommt in jedem Tanz `je[i]` Kreuze.
Veranstaltung veranstaltung(const std::vector<int> &je, int vorgabe, const char *form = "OT")
{
    meldeTestRegelwerkeAn();
    Veranstaltung v;
    v.regelwerk.tso = v.regelwerk.wdsf = v.regelwerk.taf = "2027";
    Turnier t;
    t.id = 1;
    t.turnierform = form;
    t.startgruppe = "Hgr";
    t.startklasse = "S";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    for (int i = 1; i <= 3; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('A' + i - 1));
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.zuQualifizieren = vorgabe;
    for (int i = 1; i <= static_cast<int>(je.size()); ++i) {
        Starter s;
        s.id = i;
        s.partner.nachname = s.partnerin.nachname = "Muster" + std::to_string(i);
        s.partner.vorname = s.partnerin.vorname = "Erst";
        v.starter.push_back(s);
        Meldung m;
        m.starterId = i;
        m.startnummer = 200 + i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
        r.startnummern.push_back(m.startnummer);
    }
    t.runden.push_back(r);
    normalisiere(t);
    for (auto &tanz : t.runden[0].wertungen)
        for (size_t i = 0; i < je.size(); ++i)
            for (int w = 0; w < je[i]; ++w)
                tanz[i][static_cast<size_t>(w)] = true;
    v.turniere.push_back(t);
    return v;
}

// Finale eines Grand Slams mit Solotänzen, sechs Paare (1–6)
Turnier solofinale()
{
    meldeTestRegelwerkeAn();
    const Regelwerk &wdsf = *findeRegelwerk(Verband::WDSF, "2027");
    Turnier t;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "WDSF Grand Slam";
    t.zulassung = "WDSF";
    t.startgruppe = "Adult";
    t.turnierart = "Latein";
    t.taenze = wdsf.wettbewerbsart("Einzel")->taenzeFuer("Latein", "", "Adult");
    for (int i = 1; i <= 11; ++i)
        t.wertungsrichterIds.push_back(i);
    for (int i = 1; i <= 6; ++i) {
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    std::string f;
    if (!legeErsteRundeAn(t, true, wdsf, &f))
        qFatal("%s", f.c_str());
    return t;
}

QStringList spalte(const Kreuzrundenstand &s, int c)
{
    QStringList l;
    for (const auto &z : s.zeilen())
        l << z.spalten[c];
    return l;
}

int weiter(const Kreuzrundenstand &s)
{
    int n = 0;
    for (const auto &z : s.zeilen())
        n += z.weiter;
    return n;
}

} // namespace

class TstRundenseiten : public QObject
{
    Q_OBJECT
private slots:
    void abweichungNenntTanzRichterUndZahl()
    {
        // A: 6, B: 5, C: 4 Kreuze je Tanz
        Veranstaltung v = veranstaltung({3, 3, 3, 3, 2, 1, 0, 0}, 6);
        const QString text = Kreuzrundenstand(v, v.turniere[0], 0).abweichungen();
        QVERIFY2(text.startsWith(QStringLiteral("Abweichung von der Vorgabe (6 Kreuze): ")), qPrintable(text));
        QVERIFY(text.contains(QStringLiteral("– B: 5")));
        QVERIFY(text.contains(QStringLiteral("– C: 4")));
        QVERIFY(!text.contains(QStringLiteral("– A:")));
        QVERIFY(!text.contains(QStringLiteral("weitere"))); // vier Abweichungen, alle genannt
        v.turniere[0].runden[0].zuQualifizieren = 7;
        QVERIFY(!Kreuzrundenstand(v, v.turniere[0], 0).abweichungen().contains(QStringLiteral("weitere"))); // genau sechs
    }

    void vieleAbweichungenWerdenGekuerzt()
    {
        Veranstaltung v = veranstaltung({3, 3, 3, 3, 2, 1, 0, 0}, 7);
        Turnier &t = v.turniere[0];
        t.taenze.push_back("Slowfox");
        t.runden[0].wertungen.push_back(t.runden[0].wertungen[0]);
        const QString text = Kreuzrundenstand(v, t, 0).abweichungen();
        QVERIFY2(text.endsWith(QStringLiteral(" … und 3 weitere")), qPrintable(text));
    }

    void ohneAbweichungKeinText()
    {
        const Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 0, 0}, 6);
        QCOMPARE(Kreuzrundenstand(v, v.turniere[0], 0).abweichungen(), QString());
    }

    void kreuzBeiAbwesendemPaar()
    {
        Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 0, 0}, 6);
        Rundenausfall a;
        a.startnummer = 202;
        v.turniere[0].runden[0].ausfaelle.push_back(a);
        a.startnummer = 207; // ohne Kreuz: kein Hinweis
        v.turniere[0].runden[0].ausfaelle.push_back(a);
        const QString text = Kreuzrundenstand(v, v.turniere[0], 0).abweichungen();
        QVERIFY2(text.contains(QStringLiteral("⚠ Kreuz bei Nr. 202, tanzt in dieser Runde nicht.")), qPrintable(text));
    }

    void folgerundePasstNachKorrekturNicht()
    {
        Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 0, 0}, 6);
        Turnier &t = v.turniere[0];
        Runde f;
        f.art = Rundenart::Endrunde;
        f.startnummern = {201, 202, 203, 204, 205, 206};
        t.runden[0].schnitt = 6;
        t.runden[0].beendet = "2027-01-02T10:00:00";
        t.runden.push_back(f);
        normalisiere(t);
        QVERIFY(!Kreuzrundenstand(v, t, 0).abweichungen().contains(QStringLiteral("kämen andere Paare weiter")));
        for (auto &tanz : t.runden[0].wertungen)
            std::swap(tanz[0], tanz[7]); // 208 statt 201
        QVERIFY(Kreuzrundenstand(v, t, 0).abweichungen().contains(QStringLiteral("kämen andere Paare weiter")));
    }

    void plaetzeBeiGleichstandGeteilt()
    {
        const Veranstaltung v = veranstaltung({3, 2, 3, 3, 3, 3, 1, 1}, 6);
        const Kreuzrundenstand s(v, v.turniere[0], 0);
        QCOMPARE(spalte(s, 1), (QStringList{"201", "203", "204", "205", "206", "202", "207", "208"}));
        QCOMPARE(spalte(s, 0), (QStringList{"1.–5.", "1.–5.", "1.–5.", "1.–5.", "1.–5.", "6.", "7.–8.", "7.–8."}));
        QVERIFY(spalte(s, 2)[5].contains(QStringLiteral("Muster2")));
        QCOMPARE(spalte(s, 3)[5], QStringLiteral("4"));
        QCOMPARE(s.schnitt(), 6);
        QCOMPARE(weiter(s), 6);
        QVERIFY(s.zeilen()[5].weiter && !s.zeilen()[6].weiter);
        QVERIFY(s.naechsteMoeglich());
        QCOMPARE(s.naechsteArt(), Rundenart::Endrunde);
        const QString e = s.entscheidung(QStringLiteral("#123456"));
        QVERIFY2(e.startsWith(QStringLiteral("Vorgabe: 6 Paare kommen weiter.<br>Nach TSO: weiter mit der <b>Endrunde</b>.")), qPrintable(e));
        QVERIFY(e.contains(QStringLiteral("Mögliche Schnitte: ")));
        QVERIFY(e.endsWith(QStringLiteral("Stichrunde: nicht erforderlich.")));
    }

    void gewaehlterSchnittGiltNurWennMoeglich()
    {
        const Veranstaltung v = veranstaltung({3, 3, 3, 2, 2, 2, 2, 0, 0, 0}, 5);
        const Turnier &t = v.turniere[0];
        const Kreuzrundenstand vorschlag(v, t, 0);
        QCOMPARE(vorschlag.moeglicheSchnitte(), (std::vector<int>{3, 7, 10}));
        for (int k : {3, 7}) {
            const Kreuzrundenstand s(v, t, 0, k);
            QCOMPARE(s.schnitt(), k);
            QCOMPARE(weiter(s), k);
            QCOMPARE(s.naechsteArt(), Rundenart::Endrunde);
        }
        QCOMPARE(Kreuzrundenstand(v, t, 0, 5).schnitt(), vorschlag.schnitt());
    }

    void entschiedenerSchnittDerRundeGilt()
    {
        Veranstaltung v = veranstaltung({3, 3, 3, 2, 2, 2, 2, 0, 0, 0}, 5);
        Turnier &t = v.turniere[0];
        for (int k : {3, 7}) {
            t.runden[0].schnitt = k;
            QCOMPARE(Kreuzrundenstand(v, t, 0).schnitt(), k);
            QCOMPARE(Kreuzrundenstand(v, t, 0, 10 - k).schnitt(), 10 - k); // die Auswahl geht vor
        }
    }

    void mehrAlsSiebenGibtZwischenrunde()
    {
        const Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 3, 3, 0, 0, 0, 0}, 8);
        const Kreuzrundenstand s(v, v.turniere[0], 0);
        QCOMPARE(s.schnitt(), 8);
        QCOMPARE(s.naechsteArt(), Rundenart::Zwischenrunde);
        QVERIFY(s.entscheidung(QString()).contains(QStringLiteral("weiter mit einer <b>Zwischenrunde</b>")));
    }

    void disqualifizierteStehenOhnePlatzAmEnde()
    {
        Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 2, 1}, 6);
        Rundenausfall a;
        a.startnummer = 207;
        a.art = Ausfallart::Disqualifikation;
        a.begruendung = "Probe";
        v.turniere[0].runden[0].ausfaelle.push_back(a);
        const Kreuzrundenstand s(v, v.turniere[0], 0);
        const auto z = s.zeilen();
        QCOMPARE(static_cast<int>(z.size()), 8);
        QCOMPARE(z.back().spalten[0], QStringLiteral("disq."));
        QCOMPARE(z.back().spalten[1], QStringLiteral("207"));
        QVERIFY(z.back().spalten[2].contains(QStringLiteral("Muster7")));
        QCOMPARE(z.back().spalten[3], QStringLiteral("0")); // seine Kreuze zählen nicht
        QVERIFY(!z.back().weiter);
        QCOMPARE(z[6].spalten[1], QStringLiteral("208"));
        QCOMPARE(z[6].spalten[0], QStringLiteral("7.")); // frei bleibt der letzte Platz
    }

    // Hoffnungsrunde: Sechs sind direkt weiter und tanzen in der nächsten Runde mit. Fünf dazu sind elf, keine Endrunde.
    void nachHoffnungsrundeZaehlenDieDirektQualifizierten()
    {
        Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 0, 0, 0, 0, 0, 0}, 6);
        Turnier &t = v.turniere[0];
        const Wettbewerbsart &art = *findeRegelwerk(Verband::TAF, "2027")->wettbewerbsart("Discofox");
        t.verband = "TAF";
        t.wettbewerbsart = art.name;
        t.turnierart = art.turnierarten.front().name;
        t.turnierform = art.turnierformen.front().kuerzel;
        t.startgruppe = art.startgruppen.empty() ? "" : art.startgruppen.back();
        t.startklasse = art.startklassen.empty() ? "" : art.startklassen.back();
        QCOMPARE(verbandDesTurniers(t), Verband::TAF);
        t.runden[0].beendet = "2027-01-02T10:00:00";
        Runde h;
        h.art = Rundenart::Zwischenrunde;
        h.startnummern = {207, 208, 209, 210, 211, 212};
        h.direktWeiter = {201, 202, 203, 204, 205, 206};
        h.phase = "hoffnungsrunde";        h.zuQualifizieren = 4;
        t.runden.push_back(h);
        normalisiere(t);
        for (auto &tanz : t.runden[1].wertungen)
            for (size_t i = 0; i < 5; ++i)
                for (size_t w = 0; w < (i < 4 ? 3u : 2u); ++w)
                    tanz[i][w] = true;
        QCOMPARE(direktQualifizierte(t, 1).size(), size_t(6));
        QCOMPARE(Kreuzrundenstand(v, t, 1).schnitt(), 4);
        const Kreuzrundenstand s(v, t, 1, 5); // anders als vorgeschlagen
        QCOMPARE(s.schnitt(), 5);
        QCOMPARE(s.naechsteArt(), Rundenart::Zwischenrunde);
    }

    void gleichstandAmSchnittWirdGenannt()
    {
        // 8 Paare vor dem Gleichstand, 10 mit ihm
        const Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 0, 0, 0, 0}, 9);
        const Kreuzrundenstand s(v, v.turniere[0], 0);
        const QString e = s.entscheidung(QString());
        QVERIFY2(e.contains(QStringLiteral("<b>Gleichstand am Schnitt:</b> 10 statt 9 Paare kommen weiter (TSO F I 6.5.4.3).")), qPrintable(e));
        const Veranstaltung glatt = veranstaltung({3, 3, 3, 3, 3, 3, 3, 3, 0, 0, 0, 0}, 8);
        QVERIFY(!Kreuzrundenstand(glatt, glatt.turniere[0], 0).entscheidung(QString()).contains(QStringLiteral("Gleichstand")));
    }

    // Meisterschaft mit sieben berechtigten Plätzen: 207 und 208 stehen gleich.
    void stichrundeWirdGenannt()
    {
        Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 2, 2, 0, 0}, 6);
        v.turniere[0].meisterschaftsplaetze = 7;
        const QString e = Kreuzrundenstand(v, v.turniere[0], 0).entscheidung(QString());
        QVERIFY2(e.contains(QStringLiteral("<b>Stichrunde Pflicht</b> (")) && e.endsWith(QStringLiteral("): Nr. 207, 208")), qPrintable(e));
    }

    // Diamond Cup: Die Zahl der Weiterkommenden ist vorgegeben, die Kreuze der ersten Runde zählen in der zweiten mit.
    void vorgegebeneZahlNenntDieBegruendung()
    {
        Veranstaltung v = veranstaltung(std::vector<int>(24, 0), 24, "SQ");
        Turnier &t = v.turniere[0];
        t.wettbewerbsart = "Einzel";
        t.startgruppe = "Senioren Diamond";
        t.startklasse = "A/S";
        t.runden.clear();
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, regeln, &f), f.c_str());
        const Kreuzrundenstand s(v, t, 0);
        QCOMPARE(s.schnitt(), 24);
        const QString e = s.entscheidung(QString());
        QVERIFY2(e.startsWith(QStringLiteral("24 kommen weiter: ")), qPrintable(e));
        QVERIFY(!e.contains(QStringLiteral("Vorgabe: ")));
    }

    // Die zweite Runde zählt die Kreuze der ersten mit: Eine Korrektur dort ändert das Feld der dritten.
    void korrekturWirktAufSpaetereRunde()
    {
        Veranstaltung v = veranstaltung(std::vector<int>(16, 0), 16, "SQ");
        Turnier &t = v.turniere[0];
        t.wettbewerbsart = "Einzel";
        t.startgruppe = "Senioren Diamond";
        t.startklasse = "A/S";
        t.runden.clear();
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, regeln, &f), f.c_str());
        const auto kreuze = [&](int ri, int paar, int zahl) { // in beiden Tänzen
            for (auto &tanz : t.runden[static_cast<size_t>(ri)].wertungen)
                for (size_t w = 0; w < 3; ++w)
                    tanz[static_cast<size_t>(paar)][w] = static_cast<int>(w) < zahl;
        };
        const auto weiter = [&](int ri) {
            t.runden[static_cast<size_t>(ri)].beendet = "2027-01-02T10:00:00";
            const int n = Kreuzrundenstand(v, t, ri).schnitt();
            return legeNaechsteRundeAn(t, ri, n, zielFuerSchnitt(t, ri, n, regeln), regeln, &f);
        };
        for (int i = 0; i < 16; ++i)
            kreuze(0, i, 1);
        QVERIFY2(weiter(0), f.c_str());
        QCOMPARE(t.runden[1].kreuzeAusRunden, std::vector<int>{0});
        for (int i = 0; i < 16; ++i)
            kreuze(1, i, i < 14 ? 2 : 0);
        QVERIFY2(weiter(1), f.c_str());
        QVERIFY(t.runden[2].startnummern.size() < 16);
        QVERIFY(!Kreuzrundenstand(v, t, 0).abweichungen().contains(QStringLiteral("kämen andere Paare weiter")));
        kreuze(0, 15, 3);
        kreuze(0, 14, 3);
        kreuze(0, 0, 0);
        QVERIFY(Kreuzrundenstand(v, t, 0).abweichungen().contains(QStringLiteral("kämen andere Paare weiter")));
    }

    void unbekannteStartnummer()
    {
        Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 0, 0}, 6);
        v.turniere[0].meldungen.pop_back();
        QCOMPARE(spalte(Kreuzrundenstand(v, v.turniere[0], 0), 2).last(), QStringLiteral("(nicht in der Startliste)"));
    }

    void wdsfNenntKeineTso()
    {
        const Veranstaltung v = veranstaltung({3, 3, 3, 3, 3, 3, 0, 0}, 6, "WDSF World Open");
        const QString e = Kreuzrundenstand(v, v.turniere[0], 0).entscheidung(QString());
        QVERIFY2(e.contains(QStringLiteral("Weiter mit der <b>Endrunde</b>.")), qPrintable(e));
        QVERIFY(!e.contains(QStringLiteral("TSO")));
    }

    // --- Auslosung --------------------------------------------------------
    void ohneAuslosung()
    {
        const Veranstaltung v = veranstaltung({0, 0, 0, 0}, 2);
        const Turnier &t = v.turniere[0];
        const Losungstext l(t, t.runden[0]);
        QVERIFY(!l.da());
        QVERIFY(l.herkunft(QString()).startsWith(QStringLiteral("Noch keine Auslosung.")));
        QCOMPARE(l.eingabetext(0), QString());
        QCOMPARE(l.startnummern(), QStringLiteral("201, 202, 203, 204"));
    }

    void herkunftDerAuslosung()
    {
        Veranstaltung v = veranstaltung({0, 0, 0, 0}, 2);
        Turnier &t = v.turniere[0];
        Rundenauslosung &a = t.runden[0].auslosung;
        a.gruppen = {{{201, 203}, {202, 204}}, {{201, 202}, {203, 204}}};
        a.herkunft = Losherkunft::Ausgelost;
        a.startwert = 42;
        a.zeitpunkt = "2027-01-02T14:03:00";
        const Losungstext l(t, t.runden[0]);
        QCOMPARE(l.herkunft(QString()), QStringLiteral("ausgelost (Startwert 42) am 02.01.2027 14:03"));
        QCOMPARE(l.spalten(), (QStringList{"Gruppe 1", "Gruppe 2"}));
        QCOMPARE(l.taenze(), (QStringList{"Langsamer Walzer", "Tango"}));
        QCOMPARE(l.zeile(1), (QStringList{"201, 202", "203, 204"}));
        QCOMPARE(l.eingabetext(0), QStringLiteral("201 203\n202 204"));
        QCOMPARE(l.eingabetext(2), QString());
        a.jeTanz = false;
        QCOMPARE(l.herkunft(QString()), QStringLiteral("ausgelost (Startwert 42) am 02.01.2027 14:03")); // eine Auslosung für alle Tänze
        a.jeTanz = true;
        a.startwert = 0;
        a.zeitpunkt.clear();
        QCOMPARE(l.herkunft(QString()), QStringLiteral("ausgelost (Startwert 0)"));
        a.jeTanz = false;
        QCOMPARE(l.herkunft(QString()), QStringLiteral("feste Gruppen nach Startnummer"));
        a.herkunft = Losherkunft::Extern;
        QCOMPARE(l.herkunft(QString()), QStringLiteral("extern übernommen"));
        a.gruppen[0][0] = {201};
        QVERIFY(!l.passt());
        QVERIFY(l.herkunft(QStringLiteral("#ff0000")).startsWith(QStringLiteral("<span style='color:#ff0000'><b>Passt nicht mehr")));
        QVERIFY(l.herkunft(QString()).contains(QStringLiteral("– extern übernommen. ")));
    }

    // Solotänze: Startpositionen statt Gruppen, in den gemeinsamen Tänzen „alle“.
    void solotaenzeZeigenStartpositionen()
    {
        Turnier t = solofinale();
        Runde &r = t.runden[0];
        QVERIFY(hatSolotaenze(t, r));
        loseSolofolgen(t, r, 1, "");
        const Losungstext l(t, r);
        QCOMPARE(l.spalten(), (QStringList{"1.", "2.", "3.", "4.", "5.", "6."}));
        int gemeinsam = 0, einzeln = 0;
        for (int d = 0; d < 5; ++d) {
            const QStringList z = l.zeile(d);
            ++(istSoloauftritt(t, r, d) ? einzeln : gemeinsam);
            QCOMPARE(z.contains(QStringLiteral("alle")), !istSoloauftritt(t, r, d));
        }
        QVERIFY(gemeinsam > 0 && einzeln > 0);
        r.einzelvortrag = true;
        QCOMPARE(l.spalten().first(), QStringLiteral("Gruppe 1"));
    }

    void duellfinaleOhneDoppelteBegegnung()
    {
        Turnier t = solofinale();
        const Regelwerk &wdsf = *findeRegelwerk(Verband::WDSF, "2027");
        const auto folgen = solofolgenDerOrte(t, wdsf);
        std::string f;
        QVERIFY2(setzeSolofolge(t, 0, folgen[static_cast<size_t>(solofolgeFuerOrt(folgen, "Schanghai"))], wdsf, &f), f.c_str());
        QVERIFY(istDuellfinale(t.runden[0]));
        Auslosung a;
        const auto doppelt = leseAuslosung(t, t.runden[0], {"1 2\n3 4\n5 6"}, true, a); // in jedem Tanz dieselben Begegnungen
        QCOMPARE(doppelt.size(), size_t(1));
        loseDuelle(t, t.runden[0], 1, "");
        const Losungstext l(t, t.runden[0]);
        QStringList texte;
        for (int d = 0; d < 5; ++d)
            texte << l.eingabetext(d);
        QVERIFY(leseAuslosung(t, t.runden[0], texte, false, a).empty());
        QCOMPARE(a, t.runden[0].auslosung.gruppen);
    }

    void eingabeFuerAlleTaenze()
    {
        const Veranstaltung v = veranstaltung({0, 0, 0, 0}, 2);
        const Turnier &t = v.turniere[0];
        Auslosung a;
        QVERIFY(leseAuslosung(t, t.runden[0], {"203 201\n204, 202"}, true, a).empty());
        QCOMPARE(a.size(), size_t(2));
        QCOMPARE(a[0], a[1]);
        QCOMPARE(a[0].size(), size_t(2));
        // Was unter den anderen Tänzen steht, gilt dann nicht
        QVERIFY(leseAuslosung(t, t.runden[0], {"203 201\n204, 202", "2o1"}, true, a).empty());
        // Fehlt ein Paar, steht die Meldung einmal da, nicht je Tanz
        const auto fehlt = leseAuslosung(t, t.runden[0], {"203 201\n204"}, true, a);
        QCOMPARE(fehlt.size(), size_t(1));
        QVERIFY(QString::fromStdString(fehlt[0]).contains(QStringLiteral("202")));
    }

    void eingabeJeTanz()
    {
        const Veranstaltung v = veranstaltung({0, 0, 0, 0}, 2);
        const Turnier &t = v.turniere[0];
        Auslosung a;
        QVERIFY(leseAuslosung(t, t.runden[0], {"201 202\n203 204", "201 203\n202 204"}, false, a).empty());
        QVERIFY(a[0] != a[1]);
        const auto fehler = leseAuslosung(t, t.runden[0], {"201 202\n203 204", "201 2o3\n202 204"}, false, a);
        QCOMPARE(fehler.size(), size_t(1));
        QVERIFY2(fehler[0].starts_with("Tango, "), fehler[0].c_str());
        const auto alle = leseAuslosung(t, t.runden[0], {"201 2o2"}, true, a);
        QVERIFY(!alle.empty() && !alle[0].starts_with("Langsamer"));
    }

    void einzelvortraegeWerdenVereinzelt()
    {
        Veranstaltung v = veranstaltung({0, 0, 0, 0}, 2);
        Turnier &t = v.turniere[0];
        t.runden[0].einzelvortrag = true;
        Auslosung a;
        QVERIFY(leseAuslosung(t, t.runden[0], {"203 201 204 202"}, true, a).empty());
        QCOMPARE(a[0], (std::vector<std::vector<int>>{{203}, {201}, {204}, {202}})); // Reihenfolge der Eingabe
    }
};

QTEST_GUILESS_MAIN(TstRundenseiten)
#include "tst_rundenseiten.moc"
