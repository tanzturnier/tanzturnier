// Startgeld: Soll je Meldung, Buchen und Zurücknehmen, Abrechnung je Starter,
// je Turnier und gesamt; Speichern/Laden (auch alte Dateien ohne Startgeld).
// Nur erfundene Namen.
#include "daten/speicher.h"
#include "kern/kombiniert.h"
#include "kern/startgeld.h"
#include "kern/stammdaten.h"
#include "kern/uebersicht.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

Starter paar(int id, const char *name)
{
    Starter s;
    s.id = id;
    s.partner = {"Max", name, "", ""};
    s.partnerin = {"Erika", name, "", ""};
    return s;
}

// Drei Turniere zu 12,00 / 15,00 / 0 € (Zuschlag 5,00 € in Turnier 0).
// Paar 1: Turnier 0 und 1; Paar 2: Turnier 0 nachgemeldet; Paar 3: Turnier 1
// befreit; Paar 4: Turnier 0 abgemeldet; Paar 5: Turnier 2 (ohne Startgeld).
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.kennung = "startgeld-test";
    v.titel = "Startgeldpokal";
    for (int i = 1; i <= 5; ++i)
        v.starter.push_back(paar(i, ("Probe" + std::to_string(i)).c_str()));
    for (int i = 0; i < 3; ++i) {
        Turnier t;
        t.id = i + 1;
        t.datum = "2027-03-14";
        v.turniere.push_back(t);
    }
    v.turniere[0].startgeld = 1200;
    v.turniere[0].nachmeldezuschlag = 500;
    v.turniere[1].startgeld = 1500;
    melde(v, v.turniere[0], 1);
    melde(v, v.turniere[1], 1);
    melde(v, v.turniere[0], 2);
    meldungVon(v.turniere[0], 2)->status = Meldestatus::Nachgemeldet;
    melde(v, v.turniere[1], 3);
    meldungVon(v.turniere[1], 3)->gebuehr.art = Gebuehrart::Befreit;
    melde(v, v.turniere[0], 4);
    meldungVon(v.turniere[0], 4)->status = Meldestatus::Abgemeldet;
    melde(v, v.turniere[2], 5);
    return v;
}

Zahlung zahlung(const char *kennung, int starter, Cent betrag, Zahlart art = Zahlart::Bar)
{
    Zahlung z;
    z.kennung = kennung;
    z.starterId = starter;
    z.betrag = betrag;
    z.art = art;
    z.zeitpunkt = "2027-03-14T09:30:00";
    z.rechner = "Check-in 1";
    z.benutzer = "kasse";
    return z;
}

const StartgeldStarter *starterIn(const Startgeldabrechnung &a, int id)
{
    for (const StartgeldStarter &s : a.starter)
        if (s.starterId == id)
            return &s;
    return nullptr;
}

} // namespace

class TstStartgeld : public QObject {
    Q_OBJECT
private slots:
    // Obergrenze für Kinder, Junioren und Jugend (TSO C 14.1, 14.2), nur Hinweis. Befund RW-7 vom 2026-12-31.
    void obergrenzeFuerKinderUndJugend()
    {
        for (const auto &[form, gruppe, grenze] :
             {std::tuple{"OT", "Kinder II", 1500}, std::tuple{"OT", "Unter 8", 1500}, std::tuple{"OT", "Jugend", 1500}, std::tuple{"ET", "Junioren I/II", 1500},
              std::tuple{"RLT", "Junioren II", 2000}, std::tuple{"RLT", "Jugend", 2000}, std::tuple{"WDSF Open", "Junior II", 6000}, std::tuple{"WDSF Open", "Youth", 6000},
              std::tuple{"LM", "Jugend", 0}, std::tuple{"DM", "Jugend", 0}, std::tuple{"OT", "Hauptgruppe", 0}, std::tuple{"OT", "Unter 21", 0},
              std::tuple{"WDSF Open", "Adult", 0}, std::tuple{"BSW", "Kinder I", 0}}) {
            Turnier t;
            t.turnierform = form;
            t.startgruppe = gruppe;
            t.startgeld = grenze ? grenze : 10000;
            QVERIFY2(startgeldHinweis(t).empty(), startgeldHinweis(t).c_str());
            t.startgeld += 100;
            const std::string h = startgeldHinweis(t);
            QVERIFY2(h.empty() == (grenze == 0), (std::string(form) + " " + gruppe).c_str());
            if (grenze)
                QVERIFY2(h.find(tz::betragText(grenze)) != std::string::npos && h.find(grenze == 1500 ? "TSO C 14.1" : "TSO C 14.2") != std::string::npos, h.c_str());
        }
        Turnier t; // Ranglistenturnier zugleich WDSF-Turnier: 60 €
        t.turnierform = "RLT";
        t.startgruppe = "Jugend";
        t.wdsfNummer = "60001";
        t.startgeld = 6000;
        QVERIFY(startgeldHinweis(t).empty());
        t.startgeld = 6100;
        QVERIFY(!startgeldHinweis(t).empty());
    }

    void sollDerMeldungNachRegeln()
    {
        Veranstaltung v = veranstaltung();
        const Turnier &t0 = v.turniere[0];
        QCOMPARE(sollDerMeldung(t0, *meldungVon(t0, 1)), Cent(1200));
        QCOMPARE(sollDerMeldung(t0, *meldungVon(t0, 2)), Cent(1700)); // Nachmeldezuschlag
        QCOMPARE(sollDerMeldung(t0, *meldungVon(t0, 4)), Cent(0));    // abgemeldet
        QCOMPARE(sollDerMeldung(v.turniere[1], *meldungVon(v.turniere[1], 3)), Cent(0)); // befreit
        // Abweichend ersetzt Gebühr und Zuschlag.
        Meldung *m = meldungVon(v.turniere[0], 2);
        m->gebuehr = {Gebuehrart::Abweichend, 800};
        QCOMPARE(sollDerMeldung(v.turniere[0], *m), Cent(800));
        // Anwesenheit ändert das Soll nicht.
        meldungVon(v.turniere[0], 1)->anwesenheit = Anwesenheit::FehltUnentschuldigt;
        QCOMPARE(sollDerMeldung(v.turniere[0], *meldungVon(v.turniere[0], 1)), Cent(1200));
    }

    // F I 6.1: Gemeinsam getanzt schuldet jedes Paar weiter Startgeld und Zuschlag seines Turniers, auch nachträglich
    // gemeldete. Kombinieren und Lösen ändern keinen Betrag. Befund KW3-2 vom 1.1.2027.
    void kombiniertGiltDasUrsprungsturnier()
    {
        Veranstaltung v;
        for (int i = 1; i <= 5; ++i)
            v.starter.push_back(paar(i, ("Probe" + std::to_string(i)).c_str()));
        for (int i = 0; i < 2; ++i) {
            Turnier t;
            t.id = i + 1;
            t.datum = "2027-03-14";
            t.turnierform = "OT";
            t.wettbewerbsart = "Einzel";
            t.turnierart = "Standard";
            t.startgruppe = "Hauptgruppe";
            t.startklasse = i == 0 ? "A" : "S";
            v.turniere.push_back(t);
        }
        v.turniere[0].startgeld = 1500;
        v.turniere[0].nachmeldezuschlag = 500;
        v.turniere[1].startgeld = 2000;
        v.turniere[1].nachmeldezuschlag = 700;
        for (const auto &[turnier, starter] : {std::pair(0, 1), std::pair(1, 2), std::pair(1, 3)}) {
            melde(v, v.turniere[static_cast<std::size_t>(turnier)], starter);
            meldungVon(v.turniere[static_cast<std::size_t>(turnier)], starter)->startnummer = starter;
        }
        meldungVon(v.turniere[1], 3)->status = Meldestatus::Nachgemeldet;
        QCOMPARE(bucheZahlung(v, zahlung("k1", 2, 2000)), std::string());
        const auto stand = [&v] {
            const Startgeldabrechnung a = berechneStartgeld(v);
            QString s;
            for (const StartgeldTurnier &t : a.turniere)
                s += QStringLiteral("T%1: %2/%3/%4 in %5; ").arg(t.turnier).arg(t.soll).arg(t.bezahlt).arg(t.offen).arg(t.meldungen);
            for (const StartgeldStarter &x : a.starter)
                s += QStringLiteral("P%1: %2/%3/%4/%5; ").arg(x.starterId).arg(x.soll).arg(x.bezahlt).arg(x.offen).arg(x.ueberzahlt);
            const Uebersicht u = berechneUebersicht(v); // „Startgeld offen“ auf der Übersicht
            return s + QStringLiteral("gesamt %1/%2, Übersicht %3/%4").arg(a.gesamt.soll).arg(a.gesamt.offen).arg(u.startgeldSoll).arg(u.startgeldOffen);
        };
        const QString getrennt = stand();
        QCOMPARE(getrennt, QStringLiteral("T0: 1500/0/1500 in 1; T1: 4700/2000/2700 in 2; P1: 1500/0/1500/0; P2: 2000/2000/0/0; P3: 2700/0/2700/0; "
                                          "gesamt 6200/4200, Übersicht 6200/4200"));
        QCOMPARE(kombiniere(v, 1, 2, "Lena Sportwart", ""), std::string());
        QCOMPARE(stand(), getrennt);
        const StartgeldStarter drei = startgeldDesStarters(v, 3);
        QCOMPARE(drei.meldungen.at(0).turnier, 1);
        QCOMPARE(drei.meldungen.at(0).gemeldetIn, 0); // dort steht die Meldung, dort wird die Gebühr geändert

        // Startgeld des Partners ändern: Die Folgen treffen seine Paare, nicht die des führenden.
        const Startgeldfolgen f = startgeldfolgen(v, {{2, {2000, 700}, {2500, 700}}});
        QCOMPARE(f.starter, 1);
        QCOMPARE(f.mehrOffen, Cent(500));
        QCOMPARE(f.bezahlteMeldungen, (std::map<int, int>{{2, 1}}));
        QCOMPARE(startgeldfolgen(v, {{1, {1500, 500}, {2500, 500}}}).starter, 0);

        // Später dazu, für das Partnerturnier (so legt es der ESV-Abruf an) und für das führende
        melde(v, v.turniere[0], 4).ursprungTurnierId = 2;
        meldungVon(v.turniere[0], 4)->status = Meldestatus::Nachgemeldet;
        melde(v, v.turniere[0], 5).status = Meldestatus::Nachgemeldet;
        QCOMPARE(startgeldDesStarters(v, 4).soll, Cent(2700));
        QCOMPARE(startgeldDesStarters(v, 5).soll, Cent(2000));
        const QString zusammen = stand();
        QCOMPARE(loeseKombination(v, 1), std::string());
        QCOMPARE(stand(), zusammen);

        // Ursprungsturnier fehlt: das führende
        v.turniere[0].meldungen[0].ursprungTurnierId = 99;
        QCOMPARE(startgeldDesStarters(v, 1).soll, Cent(1500));
    }

    // Gegenprüfung zu KW3-2 (N2): Hat in einer Kombination nur ein Turnier ein Startgeld, schulden die Paare des anderen
    // nichts. Das wird gemeldet, ein Betrag wird nicht geraten.
    void kombiniertOhneStartgeldWirdGemeldet()
    {
        Veranstaltung v;
        for (int i = 1; i <= 2; ++i) {
            v.starter.push_back(paar(i, ("Probe" + std::to_string(i)).c_str()));
            Turnier t;
            t.id = i;
            t.titel = i == 1 ? "Hauptgruppe A" : "Hauptgruppe S";
            t.turnierform = "OT";
            t.wettbewerbsart = "Einzel";
            t.turnierart = "Standard";
            t.startgruppe = "Hauptgruppe";
            t.startklasse = i == 1 ? "A" : "S";
            v.turniere.push_back(t);
            melde(v, v.turniere.back(), i);
            meldungVon(v.turniere.back(), i)->startnummer = i;
        }
        v.turniere[0].startgeld = 1500;
        QCOMPARE(startgeldluecke(gemeinsamGetanzt(v, v.turniere[0])), std::string()); // noch getrennt
        QCOMPARE(kombiniere(v, 1, 2, "Lena Sportwart", ""), std::string());
        QCOMPARE(bucheZahlung(v, zahlung("k1", 2, 1500)), std::string());
        QCOMPARE(startgeldDesStarters(v, 2).soll, Cent(0));
        QCOMPARE(startgeldDesStarters(v, 2).ueberzahlt, Cent(1500));
        const QString x = QString::fromStdString(startgeldluecke(gemeinsamGetanzt(v, v.turniere[0])));
        QVERIFY2(x.contains(QStringLiteral("nur für „Hauptgruppe A“")) && x.contains(QStringLiteral("für „Hauptgruppe S“ nicht")), qPrintable(x));
        QVERIFY(gemeinsamGetanzt(v, v.turniere[1]).empty()); // je Kombination nur einmal
        v.turniere[0].startgeld = 0; // keines hat eines: Absicht
        QCOMPARE(startgeldluecke(gemeinsamGetanzt(v, v.turniere[0])), std::string());
        v.turniere[0].startgeld = v.turniere[1].startgeld = 1500;
        QCOMPARE(startgeldluecke(gemeinsamGetanzt(v, v.turniere[0])), std::string());
    }

    void abrechnungOhneZahlung()
    {
        const Startgeldabrechnung a = berechneStartgeld(veranstaltung());
        // Paar 3 (befreit), 4 (abgemeldet), 5 (ohne Startgeld) haben kein Soll und keine Buchung.
        QCOMPARE(a.starter.size(), size_t(2));
        QCOMPARE(starterIn(a, 1)->soll, Cent(2700)); // Summe über zwei Meldungen
        QCOMPARE(starterIn(a, 1)->offen, Cent(2700));
        QCOMPARE(starterIn(a, 2)->soll, Cent(1700));
        QCOMPARE(a.gesamt.soll, Cent(4400));
        QCOMPARE(a.gesamt.offen, Cent(4400));
        QCOMPARE(a.gesamt.bezahlt, Cent(0));
        QCOMPARE(a.gesamt.starterMitOffen, 2);
        QCOMPARE(a.turniere.size(), size_t(3));
        QCOMPARE(a.turniere[0].soll, Cent(2900));
        QCOMPARE(a.turniere[0].meldungen, 2); // abgemeldete zählt nicht
        QCOMPARE(a.turniere[1].soll, Cent(1500));
        QCOMPARE(a.turniere[1].meldungen, 2); // befreite zählt (Soll 0, nicht offen)
        QCOMPARE(a.turniere[1].offeneMeldungen, 1);
        QCOMPARE(a.turniere[2].soll, Cent(0));
    }

    void teilzahlungVerteiltNachTurnierreihenfolge()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(bucheZahlung(v, zahlung("z1", 1, 2000)).empty());
        const Startgeldabrechnung a = berechneStartgeld(v);
        const StartgeldStarter *s = starterIn(a, 1);
        QCOMPARE(s->bezahlt, Cent(2000));
        QCOMPARE(s->offen, Cent(700));
        QCOMPARE(s->meldungen.size(), size_t(2));
        QCOMPARE(s->meldungen[0].bezahlt, Cent(1200)); // Turnier 0 zuerst voll
        QCOMPARE(s->meldungen[1].bezahlt, Cent(800));
        QCOMPARE(s->meldungen[1].offen, Cent(700));
        QCOMPARE(a.turniere[0].bezahlt, Cent(1200));
        QCOMPARE(a.turniere[1].bezahlt, Cent(800));
        QCOMPARE(a.turniere[1].offen, Cent(700));
        QCOMPARE(a.gesamt.bezahlt, Cent(2000));
        QCOMPARE(a.gesamt.offen, Cent(2400));
    }

    void ueberzahlungUndZahlarten()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(bucheZahlung(v, zahlung("z1", 2, 1000, Zahlart::Bar)).empty());
        QVERIFY(bucheZahlung(v, zahlung("z2", 2, 1000, Zahlart::Ueberweisung)).empty());
        QVERIFY(bucheZahlung(v, zahlung("z3", 5, 300, Zahlart::Sonstige)).empty()); // ohne Soll
        const Startgeldabrechnung a = berechneStartgeld(v);
        QCOMPARE(starterIn(a, 2)->offen, Cent(0));
        QCOMPARE(starterIn(a, 2)->ueberzahlt, Cent(300));
        QCOMPARE(starterIn(a, 2)->meldungen[0].bezahlt, Cent(1700)); // Überzahlung keinem Turnier zugeordnet
        QVERIFY(starterIn(a, 5)); // Buchung ohne Soll: erscheint mit Überzahlung
        QCOMPARE(starterIn(a, 5)->ueberzahlt, Cent(300));
        QCOMPARE(a.gesamt.bezahlt, Cent(2300));
        QCOMPARE(a.gesamt.ueberzahlt, Cent(600));
        QCOMPARE(a.gesamt.bar, Cent(1000));
        QCOMPARE(a.gesamt.ueberweisung, Cent(1000));
        QCOMPARE(a.gesamt.sonstige, Cent(300));
        // Summe der Turniere + Überzahlungen = Kasse.
        Cent turniere = 0;
        for (const StartgeldTurnier &t : a.turniere)
            turniere += t.bezahlt;
        QCOMPARE(turniere + a.gesamt.ueberzahlt, a.gesamt.bezahlt);
    }

    // R2-KW-5: Teilerstattung als eigene Gegenbuchung, zusammen nie mehr als die Zahlung.
    void teilerstattung()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(bucheZahlung(v, zahlung("z1", 1, 2700)).empty());
        const auto teil = [&](const char *kennung, Cent betrag) {
            Zahlung r = ruecknahmeVon(*findeZahlung(v, "z1"), kennung, "2027-03-14T09:31:00", "Check-in 1", "kasse");
            r.betrag = -betrag;
            r.vermerk = "Turnier abgesagt";
            return bucheZahlung(v, r);
        };
        QCOMPARE(teil("r1", 1500), std::string());
        QVERIFY(!istZurueckgenommen(v, "z1"));
        QCOMPARE(startgeldDesStarters(v, 1).bezahlt, Cent(1200));
        QVERIFY(!teil("r2", 1201).empty());
        QVERIFY(!teil("r3", 0).empty());
        QCOMPARE(teil("r4", 1200), std::string());
        QVERIFY(istZurueckgenommen(v, "z1"));
        QVERIFY(!teil("r5", 1).empty());
        QCOMPARE(findeZahlung(v, "z1")->betrag, Cent(2700)); // Gebuchtes bleibt
    }

    // R2-KW-4: Summen je Tag, Kasse und Verein gehen mit der Gesamtsumme auf; die Rücknahme zählt an ihrem Tag.
    void summenJeTagKasseVerein()
    {
        Veranstaltung v = veranstaltung();
        v.starter[0].verein.name = "TSC Blau";
        v.starter[1].verein.name = "TSC Blau";
        v.starter[2].verein.nation = "AUT";
        Zahlung z = zahlung("z1", 1, 2700);
        z.zeitpunkt = "2027-03-14T09:00:00";
        z.rechner = "Kasse 1";
        z.benutzer = "anna";
        QVERIFY(bucheZahlung(v, z).empty());
        QVERIFY(bucheZahlung(v, ruecknahmeVon(z, "r1", "2027-03-15T10:00:00", "Kasse 2", "")).empty());
        const Startgeldabrechnung a = berechneStartgeld(v);
        QCOMPARE(a.jeTag.size(), size_t(2));
        QCOMPARE(a.jeTag.at("2027-03-14").bezahlt, Cent(2700));
        QCOMPARE(a.jeTag.at("2027-03-15").bezahlt, Cent(-2700));
        QCOMPARE(a.jeKasse.at("Kasse 1 (anna)").bezahlt, Cent(2700));
        QCOMPARE(a.jeKasse.at("Kasse 2").bezahlt, Cent(-2700));
        Cent soll = 0, bezahlt = 0, offen = 0;
        for (const StartgeldVerein &x : a.vereine) {
            soll += x.soll;
            bezahlt += x.bezahlt;
            offen += x.offen;
        }
        QCOMPARE(soll, a.gesamt.soll);
        QCOMPARE(bezahlt, a.gesamt.bezahlt);
        QCOMPARE(offen, a.gesamt.offen);
        const auto verein = [&](const char *n) {
            return std::find_if(a.vereine.begin(), a.vereine.end(), [&](const StartgeldVerein &x) { return x.verein == n; });
        };
        QVERIFY(verein("TSC Blau") != a.vereine.end() && verein("TSC Blau")->starter == 2);
    }

    // Prüfrunde 4, R4-TQ-4 und R4-KW-2: Jede Zahlart stimmt je Tag und je Kasse für sich, auch wenn eine Überweisung bar erstattet wird.
    void zahlartenJeTagUndKasse()
    {
        Veranstaltung v = veranstaltung();
        const auto buche = [&](Zahlung z, const char *zeit, const char *kasse) {
            z.zeitpunkt = zeit;
            z.rechner = kasse;
            z.benutzer.clear();
            return bucheZahlung(v, z).empty();
        };
        const char *sa = "2027-03-14T09:00:00", *so = "2027-03-15T10:00:00";
        QVERIFY(buche(zahlung("b", 1, 1000), sa, "Kasse 1"));
        QVERIFY(buche(zahlung("u", 1, 2000, Zahlart::Ueberweisung), sa, "Kasse 1"));
        QVERIFY(buche(zahlung("s", 2, 300, Zahlart::Sonstige), sa, "Kasse 2"));
        QVERIFY(buche(zahlung("b2", 2, 700), so, "Kasse 2"));
        Zahlung r = ruecknahmeVon(*findeZahlung(v, "u"), "r", "", "", "");
        QCOMPARE(r.art, Zahlart::Ueberweisung); // Vorgabe
        r.art = Zahlart::Bar;
        r.betrag = -1500;
        QVERIFY(buche(r, so, "Kasse 2"));
        Zahlung andere = *findeZahlung(v, "r");
        andere.art = Zahlart::Ueberweisung;
        QVERIFY(!bucheZahlung(v, andere).empty()); // dieselbe Kennung, andere Zahlart: nicht still als gebucht melden
        Veranstaltung geladen;
        QVERIFY(ausJson(nachJson(v), geladen));
        const Startgeldabrechnung a = berechneStartgeld(geladen);
        const auto arten = [](const StartgeldSumme &x) { return std::vector<Cent>{x.bar, x.ueberweisung, x.sonstige, x.bezahlt}; };
        QCOMPARE(arten(a.gesamt), (std::vector<Cent>{200, 2000, 300, 2500}));
        QCOMPARE(arten(a.jeTag.at("2027-03-14")), (std::vector<Cent>{1000, 2000, 300, 3300}));
        QCOMPARE(arten(a.jeTag.at("2027-03-15")), (std::vector<Cent>{-800, 0, 0, -800}));
        QCOMPARE(arten(a.jeKasse.at("Kasse 1")), (std::vector<Cent>{1000, 2000, 0, 3000}));
        QCOMPARE(arten(a.jeKasse.at("Kasse 2")), (std::vector<Cent>{-800, 0, 300, -500}));
    }

    // Prüfrunde 4, R4-KW-2: Bar erstattete Überweisungen heben sich in der Kasse nicht auf und gehören beide nachgetragen.
    void barErstatteteUeberweisungNachtragen()
    {
        const Zahlung u = zahlung("u", 1, 1500, Zahlart::Ueberweisung);
        Zahlung r = ruecknahmeVon(u, "r", "", "", "");
        using S = std::set<std::string>;
        QCOMPARE(nichtNachzutragen({u, r}, veranstaltung()), (S{"u", "r"})); // gleiche Zahlart wie bisher
        r.art = Zahlart::Bar;
        QCOMPARE(nichtNachzutragen({u, r}, veranstaltung()), S{});
    }

    // Prüfrunde 4, R4-KW-1: Wird ein Partnerturnier gelöscht, schulden seine Paare weiter, was sie bis dahin schuldeten.
    void partnerturnierGeloescht()
    {
        Veranstaltung v = veranstaltung();
        Turnier &f = v.turniere[0]; // 12,00, Zuschlag 5,00
        v.turniere[1].nachmeldezuschlag = 300;
        f.kombination.mitTurnierIds = {2};
        for (Meldung &m : f.meldungen)
            if (m.starterId != 1)
                m.ursprungTurnierId = 2; // 2 nachgemeldet, 4 abgemeldet
        Meldung &befreit = melde(v, f, 3), &eigen = melde(v, f, 5);
        befreit.ursprungTurnierId = 2;
        befreit.gebuehr.art = Gebuehrart::Befreit;
        eigen.ursprungTurnierId = 2;
        v.turniere[1].meldungen.clear();
        const auto soll = [&](int s) { return startgeldDesStarters(v, s).soll; };
        const std::vector<Cent> vorher{soll(1), soll(2), soll(3), soll(4), soll(5)};
        QCOMPARE(vorher, (std::vector<Cent>{1200, 1800, 0, 0, 1500}));
        entferneTurnier(v, 1);
        QCOMPARE((std::vector<Cent>{soll(1), soll(2), soll(3), soll(4), soll(5)}), vorher);
        QCOMPARE(meldungVon(v.turniere[0], 1)->gebuehr.art, Gebuehrart::Vorgabe); // eigene Paare des führenden unberührt
        QCOMPARE(meldungVon(v.turniere[0], 5)->ursprungTurnierId, 0);
        meldungVon(v.turniere[0], 4)->status = Meldestatus::Regulaer; // Abmeldung zurückgenommen: auch dann die bisherige Gebühr
        QCOMPARE(soll(4), Cent(1500));
    }

    // Was in die Prüfliste gehört, wenn der Hauptrechner eine ältere Fassung geöffnet hat (R2-KW-5): Eine Rücknahme,
    // deren Zahlung weder dort steht noch nachzutragen ist, darf nicht allein hinein.
    void ruecknahmeOhneIhreZahlung()
    {
        Veranstaltung stand = veranstaltung();
        const Zahlung a = zahlung("z-a", 1, 1500);
        Zahlung voll = ruecknahmeVon(a, "r-voll", "", "", "");
        Zahlung teil = ruecknahmeVon(a, "r-teil", "", "", "");
        teil.betrag = -500;
        using S = std::set<std::string>;
        QCOMPARE(nichtNachzutragen({voll}, stand), S{"r-voll"}); // allein: weg
        QCOMPARE(nichtNachzutragen({teil}, stand), S{"r-teil"});
        QCOMPARE(nichtNachzutragen({a, voll}, stand), (S{"z-a", "r-voll"}));
        QCOMPARE(nichtNachzutragen({a, teil}, stand), S{});
        QVERIFY(bucheZahlung(stand, a).empty()); // Zahlung steht dort: Rücknahme nachtragen
        QCOMPARE(nichtNachzutragen({voll}, stand), S{});
    }

    void ruecknahmeAlsGegenbuchung()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(bucheZahlung(v, zahlung("z1", 1, 2700)).empty());
        QCOMPARE(startgeldDesStarters(v, 1).offen, Cent(0));
        const Zahlung r = ruecknahmeVon(*findeZahlung(v, "z1"), "r1", "2027-03-14T09:31:00", "Check-in 1", "kasse");
        QCOMPARE(r.betrag, Cent(-2700));
        QVERIFY(bucheZahlung(v, r).empty());
        QVERIFY(istZurueckgenommen(v, "z1"));
        QCOMPARE(v.zahlungen.size(), size_t(2)); // nichts gelöscht
        const StartgeldStarter s = startgeldDesStarters(v, 1);
        QCOMPARE(s.bezahlt, Cent(0));
        QCOMPARE(s.offen, Cent(2700));
        QCOMPARE(s.buchungen, 2);
        // Zweimal zurücknehmen, Rücknahme zurücknehmen, falscher Betrag: abgelehnt.
        QVERIFY(!bucheZahlung(v, ruecknahmeVon(*findeZahlung(v, "z1"), "r2", "", "", "")).empty());
        QVERIFY(!bucheZahlung(v, ruecknahmeVon(*findeZahlung(v, "r1"), "r3", "", "", "")).empty());
        QVERIFY(bucheZahlung(v, zahlung("z2", 1, 500)).empty());
        Zahlung falsch = ruecknahmeVon(*findeZahlung(v, "z2"), "r4", "", "", "");
        falsch.betrag = -600;
        QVERIFY(!bucheZahlung(v, falsch).empty());
        falsch.betrag = -500;
        falsch.starterId = 2;
        QVERIFY(!bucheZahlung(v, falsch).empty());
    }

    void buchenPrueftUndIstIdempotent()
    {
        Veranstaltung v = veranstaltung();
        bool neu = false;
        QVERIFY(bucheZahlung(v, zahlung("z1", 1, 1000), &neu).empty());
        QVERIFY(neu);
        QVERIFY(bucheZahlung(v, zahlung("z1", 1, 1000), &neu).empty()); // erneut übertragen
        QVERIFY(!neu);
        QCOMPARE(v.zahlungen.size(), size_t(1));
        QVERIFY(!bucheZahlung(v, zahlung("z1", 1, 999)).empty()); // gleiche Kennung, anderer Inhalt
        QVERIFY(!bucheZahlung(v, zahlung("", 1, 1000)).empty());
        QVERIFY(!bucheZahlung(v, zahlung("z2", 1, 0)).empty());
        QVERIFY(!bucheZahlung(v, zahlung("z3", 1, -100)).empty());
        QVERIFY(!bucheZahlung(v, zahlung("z4", 99, 100)).empty()); // unbekannter Starter
        QCOMPARE(v.zahlungen.size(), size_t(1));
    }

    void betragEinUndAusgabe_data()
    {
        QTest::addColumn<QString>("eingabe");
        QTest::addColumn<qint64>("cent"); // -1 = ungültig
        QTest::newRow("ganz") << "12" << qint64(1200);
        QTest::newRow("komma1") << "12,5" << qint64(1250);
        QTest::newRow("komma2") << "12,50" << qint64(1250);
        QTest::newRow("punkt") << "12.50" << qint64(1250);
        QTest::newRow("tausender") << "1.234,50" << qint64(123450);
        QTest::newRow("tausender ohne komma") << "1.234" << qint64(123400);
        QTest::newRow("euro") << "12,50 €" << qint64(1250);
        QTest::newRow("EUR") << "7 EUR" << qint64(700);
        QTest::newRow("nur cent") << ",50" << qint64(50);
        QTest::newRow("leer") << "" << qint64(0);
        QTest::newRow("drei stellen") << "12,505" << qint64(-1);
        QTest::newRow("negativ") << "-5" << qint64(-1);
        QTest::newRow("buchstaben") << "zwölf" << qint64(-1);
        QTest::newRow("falsche gruppe") << "12.34.5" << qint64(-1);
        QTest::newRow("nur komma") << "," << qint64(-1);
    }
    void betragEinUndAusgabe()
    {
        QFETCH(QString, eingabe);
        QFETCH(qint64, cent);
        const auto b = leseBetrag(eingabe.toStdString());
        if (cent < 0)
            QVERIFY(!b);
        else
            QCOMPARE(b.value_or(-1), Cent(cent));
    }
    void betragText()
    {
        QCOMPARE(QString::fromStdString(tz::betragText(0)), QStringLiteral("0,00 €"));
        QCOMPARE(QString::fromStdString(tz::betragText(1250)), QStringLiteral("12,50 €"));
        QCOMPARE(QString::fromStdString(tz::betragText(123456789)), QStringLiteral("1.234.567,89 €"));
        QCOMPARE(QString::fromStdString(tz::betragText(-705)), QStringLiteral("−7,05 €"));
    }

    // ------------------------------------------------------------ Speichern

    void rundreiseMitStartgeld()
    {
        Veranstaltung v = veranstaltung();
        meldungVon(v.turniere[0], 1)->gebuehr = {Gebuehrart::Abweichend, 950};
        QVERIFY(bucheZahlung(v, zahlung("z1", 1, 1000, Zahlart::Ueberweisung)).empty());
        QVERIFY(bucheZahlung(v, ruecknahmeVon(v.zahlungen[0], "r1", "2027-03-14T10:00:00", "HR", "tl")).empty());
        Zahlung gross = zahlung("z2", 2, Cent(5'000'000'000)); // über 2^31 Cent
        gross.vermerk = "Vereinsüberweisung";
        QVERIFY(bucheZahlung(v, gross).empty());
        v.turniere[1].startgeld = Cent(3'000'000'000);
        QTemporaryDir dir;
        const QString pfad = dir.filePath(QStringLiteral("startgeld.turnier.json"));
        QVERIFY(speichere(v, pfad));
        Veranstaltung g;
        QString fehler;
        QVERIFY2(lade(pfad, g, &fehler), qPrintable(fehler));
        QCOMPARE(g.turniere[0].startgeld, Cent(1200));
        QCOMPARE(g.turniere[0].nachmeldezuschlag, Cent(500));
        QCOMPARE(g.turniere[1].startgeld, Cent(3'000'000'000));
        QCOMPARE(g.turniere[2].startgeld, Cent(0));
        QCOMPARE(meldungVon(g.turniere[0], 1)->gebuehr.art, Gebuehrart::Abweichend);
        QCOMPARE(meldungVon(g.turniere[0], 1)->gebuehr.betrag, Cent(950));
        QCOMPARE(meldungVon(g.turniere[1], 3)->gebuehr.art, Gebuehrart::Befreit);
        QCOMPARE(meldungVon(g.turniere[0], 2)->gebuehr.art, Gebuehrart::Vorgabe);
        QCOMPARE(g.zahlungen.size(), size_t(3));
        const Zahlung &z = g.zahlungen[0];
        QCOMPARE(z.kennung, std::string("z1"));
        QCOMPARE(z.starterId, 1);
        QCOMPARE(z.betrag, Cent(1000));
        QCOMPARE(z.art, Zahlart::Ueberweisung);
        QCOMPARE(z.zeitpunkt, std::string("2027-03-14T09:30:00"));
        QCOMPARE(z.rechner, std::string("Check-in 1"));
        QCOMPARE(z.benutzer, std::string("kasse"));
        QCOMPARE(g.zahlungen[1].ruecknahmeVon, std::string("z1"));
        QCOMPARE(g.zahlungen[1].betrag, Cent(-1000));
        QCOMPARE(g.zahlungen[2].betrag, Cent(5'000'000'000));
        QCOMPARE(g.zahlungen[2].vermerk, std::string("Vereinsüberweisung"));
        // Abrechnung gleich vor und nach dem Laden.
        const Startgeldabrechnung a = berechneStartgeld(v), b = berechneStartgeld(g);
        QCOMPARE(b.gesamt.soll, a.gesamt.soll);
        QCOMPARE(b.gesamt.bezahlt, a.gesamt.bezahlt);
        QCOMPARE(b.gesamt.offen, a.gesamt.offen);
        // Erneut gespeichert: gleicher Inhalt.
        QCOMPARE(QJsonDocument(nachJson(g)).toJson(), QJsonDocument(nachJson(v)).toJson());
    }

    void ohneStartgeldKeineNeuenFelder()
    {
        Veranstaltung v = veranstaltung();
        for (Turnier &t : v.turniere) {
            t.startgeld = t.nachmeldezuschlag = 0;
            for (Meldung &m : t.meldungen)
                m.gebuehr = {};
        }
        const QJsonObject o = nachJson(v);
        QVERIFY(!o.contains(QStringLiteral("zahlungen")));
        for (const auto &t : o[QStringLiteral("turniere")].toArray()) {
            QVERIFY(!t.toObject().contains(QStringLiteral("startgeld")));
            for (const auto &m : t.toObject()[QStringLiteral("meldungen")].toArray())
                QVERIFY(!m.toObject().contains(QStringLiteral("startgeld")));
        }
    }

    void alteDateiOhneStartgeldLaedt()
    {
        // Stand vor 2026-12-20: Format 2 ohne Startgeldfelder.
        const QByteArray alt = R"({
            "format": 2, "kennung": "alt-1", "titel": "Alter Pokal",
            "datumVon": "2026-05-01", "datumBis": "2026-05-01",
            "starter": [{"id": 1, "art": "paar", "partner": {"vorname": "Max", "nachname": "Alt"},
                         "partnerin": {"vorname": "Erika", "nachname": "Alt"}, "club": {"name": "TSC", "ltv": "X"},
                         "globaleNummer": 0}],
            "turniere": [{"id": 1, "titel": "Hgr. D Standard", "datum": "2026-05-01",
                          "meldungen": [{"starter": 1, "startnummer": 7, "status": "nachgemeldet",
                                         "anwesenheit": "anwesend", "gesetztFuerRunde": 0}]}]
        })";
        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(QJsonDocument::fromJson(alt).object(), v, &fehler), qPrintable(fehler));
        QCOMPARE(v.turniere.size(), size_t(1));
        QCOMPARE(v.turniere[0].startgeld, Cent(0));
        QCOMPARE(v.turniere[0].nachmeldezuschlag, Cent(0));
        QCOMPARE(v.turniere[0].meldungen[0].gebuehr.art, Gebuehrart::Vorgabe);
        QVERIFY(v.zahlungen.empty());
        const Startgeldabrechnung a = berechneStartgeld(v);
        QVERIFY(a.starter.empty());
        QCOMPARE(a.gesamt.soll, Cent(0));
        QCOMPARE(a.gesamt.bezahlt, Cent(0));
    }

    void unbrauchbareBuchungWirdUebersprungen()
    {
        QJsonObject o = nachJson(veranstaltung());
        o[QStringLiteral("zahlungen")] = QJsonArray{
            QJsonObject{{"kennung", "ok"}, {"starter", 1}, {"betrag", 500}, {"art", "bar"}},
            QJsonObject{{"starter", 1}, {"betrag", 500}},                      // ohne Kennung
            QJsonObject{{"kennung", "y"}, {"starter", 1}, {"betrag", 100}, {"art", "gold"}}}; // unbekannte Art → bar
        Veranstaltung v;
        QVERIFY(ausJson(o, v));
        QCOMPARE(v.zahlungen.size(), size_t(2));
        QCOMPARE(v.zahlungen[1].art, Zahlart::Bar);
        // V-5: Ein Betrag, der keine ganze Zahl ist, fiele sonst still aus der Kasse. Die Datei nennt die Stelle.
        o[QStringLiteral("zahlungen")] = QJsonArray{QJsonObject{{"kennung", "x"}, {"starter", 1}, {"betrag", 12.5}}};
        QString fehler;
        QVERIFY(!ausJson(o, v, &fehler));
        QVERIFY2(fehler.contains(QStringLiteral("zahlungen[0].betrag")), qPrintable(fehler));
    }

    void zahlungJsonRundreise()
    {
        Zahlung z = zahlung("k-1", 3, 4321, Zahlart::Sonstige);
        z.ruecknahmeVon = "k-0";
        Zahlung g;
        QVERIFY(zahlungAusJson(zahlungNachJson(z), g));
        QCOMPARE(g.kennung, z.kennung);
        QCOMPARE(g.betrag, z.betrag);
        QCOMPARE(g.art, z.art);
        QCOMPARE(g.ruecknahmeVon, z.ruecknahmeVon);
    }

    // --- Startgeld mehrerer Turniere ---

    void sammelnSetztNurGebuehrUndZuschlag()
    {
        Veranstaltung v = veranstaltung();
        meldungVon(v.turniere[1], 1)->gebuehr = {Gebuehrart::Abweichend, 800};
        QVERIFY(bucheZahlung(v, zahlung("z1", 1, 2000)).empty());
        const Startgeldergebnis e = setzeStartgelder(v, {{1, {1200, 500}, {2000, 700}}, {2, {1500, 0}, {2000, 700}}, {3, {0, 0}, {2000, 700}}});
        QCOMPARE(e.gesetzt.size(), size_t(3));
        QVERIFY(e.gesperrt.empty() && e.veraltet.empty() && e.geloescht.empty());
        for (const Turnier &t : v.turniere)
            QVERIFY(startgeldsatz(t) == (Startgeldsatz{2000, 700}));
        QCOMPARE(meldungVon(v.turniere[1], 1)->gebuehr.art, Gebuehrart::Abweichend);
        QCOMPARE(meldungVon(v.turniere[1], 1)->gebuehr.betrag, Cent(800));
        QCOMPARE(meldungVon(v.turniere[1], 3)->gebuehr.art, Gebuehrart::Befreit);
        QCOMPARE(v.zahlungen.size(), size_t(1));
        QCOMPARE(startgeldDesStarters(v, 1).soll, Cent(2800));
        QCOMPARE(startgeldDesStarters(v, 2).soll, Cent(2700)); // nachgemeldet
    }

    void sammelnLaesstGesperrteVeralteteGeloeschteAus()
    {
        Veranstaltung v = veranstaltung();
        const Startgeldergebnis e = setzeStartgelder(
            v, {{1, {1200, 500}, {900, 0}}, {2, {1400, 0}, {900, 0}}, {3, {0, 0}, {900, 0}}, {99, {0, 0}, {900, 0}}},
            [](int id) { return id == 1; });
        QCOMPARE(e.gesperrt.size(), size_t(1));
        QCOMPARE(e.gesperrt[0].turnierId, 1);
        QCOMPARE(e.veraltet.size(), size_t(1));
        QCOMPARE(e.veraltet[0].turnierId, 2);
        QCOMPARE(e.geloescht.size(), size_t(1));
        QCOMPARE(e.gesetzt.size(), size_t(1));
        QCOMPARE(v.turniere[0].startgeld, Cent(1200));
        QCOMPARE(v.turniere[1].startgeld, Cent(1500));
        QCOMPARE(v.turniere[2].startgeld, Cent(900));
    }

    void sammelnZuruecknehmen()
    {
        Veranstaltung v = veranstaltung();
        const auto e = setzeStartgelder(v, {{1, {1200, 500}, {2000, 0}}, {2, {1500, 0}, {2000, 0}}});
        v.turniere[1].startgeld = 2100; // inzwischen von Hand geändert: bleibt
        const auto zurueck = setzeStartgelder(v, umgekehrt(e.gesetzt));
        QCOMPARE(zurueck.gesetzt.size(), size_t(1));
        QCOMPARE(zurueck.veraltet.size(), size_t(1));
        QVERIFY(startgeldsatz(v.turniere[0]) == (Startgeldsatz{1200, 500}));
        QCOMPARE(v.turniere[1].startgeld, Cent(2100));
    }

    void sammelfolgenFuerBezahlteStarter()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(startgeldfolgen(v, {{1, {1200, 500}, {2000, 500}}}).bezahlteMeldungen.empty()); // niemand hat gezahlt
        QVERIFY(bucheZahlung(v, zahlung("z1", 1, 2700)).empty()); // Paar 1: Soll 27,00 bezahlt
        QVERIFY(bucheZahlung(v, zahlung("z2", 2, 1700)).empty()); // Paar 2: Soll 17,00 bezahlt
        QVERIFY(bucheZahlung(v, zahlung("z3", 3, 500)).empty());  // Paar 3: befreit
        QVERIFY(bucheZahlung(v, zahlung("z5", 5, 500)).empty());  // zurückgenommen: zählt nicht
        QVERIFY(bucheZahlung(v, ruecknahmeVon(v.zahlungen.back(), "z5r", "", "", "")).empty());
        // Turnier 1 um 3,00 teurer, Turnier 2 um 5,00 billiger, Turnier 3 neu mit 9,00.
        const Startgeldfolgen f = startgeldfolgen(v, {{1, {1200, 500}, {1500, 500}}, {2, {1500, 0}, {1000, 0}}, {3, {0, 0}, {900, 0}}});
        QCOMPARE(f.bezahlteMeldungen.at(1), 2);
        QCOMPARE(f.bezahlteMeldungen.at(2), 1);
        QVERIFY(!f.bezahlteMeldungen.contains(3));
        QCOMPARE(f.starter, 2);
        QCOMPARE(f.mehrOffen, Cent(300));      // Paar 2
        QCOMPARE(f.mehrUeberzahlt, Cent(200)); // Paar 1: 27,00 gezahlt, Soll jetzt 25,00
        QCOMPARE(f.eigeneGebuehr, 1);
        // Gleicht sich je Starter aus: Turniere betroffen, Soll des Starters nicht.
        const Startgeldfolgen g = startgeldfolgen(v, {{1, {1200, 500}, {1300, 400}}, {2, {1500, 0}, {1400, 0}}});
        QCOMPARE(g.bezahlteMeldungen.at(1), 1);
        QCOMPARE(g.starter, 0);
    }

    void buchungenOhneStarterGehenInDieSumme()
    {
        // Datei, in der ein Starter samt Buchung fehlt (z. B. von Hand bearbeitet):
        // eigene Zeile, Summe der Zeilen = gesamt.
        Veranstaltung v = veranstaltung();
        v.turniere[0].startgeld = 1000;
        Zahlung z = zahlung("waise", 1, 700, Zahlart::Bar);
        QVERIFY(bucheZahlung(v, z).empty());
        entferneStarter(v, 1); // samt Meldungen
        QVERIFY(!zahlungenDesStarters(v, 1).empty());
        const Startgeldabrechnung a = berechneStartgeld(v);
        Cent bezahlt = 0, ueberzahlt = 0, soll = 0, offen = 0;
        for (const auto &s : a.starter) {
            bezahlt += s.bezahlt;
            ueberzahlt += s.ueberzahlt;
            soll += s.soll;
            offen += s.offen;
        }
        QCOMPARE(a.starter.back().starterId, 1);
        QCOMPARE(a.starter.back().ueberzahlt, Cent{700});
        QCOMPARE(bezahlt, a.gesamt.bezahlt);
        QCOMPARE(ueberzahlt, a.gesamt.ueberzahlt);
        QCOMPARE(soll, a.gesamt.soll);
        QCOMPARE(offen, a.gesamt.offen);
        QCOMPARE(a.gesamt.bar, Cent{700});
    }
};

QTEST_GUILESS_MAIN(TstStartgeld)
#include "tst_startgeld.moc"
