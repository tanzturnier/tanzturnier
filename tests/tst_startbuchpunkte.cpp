// Punkte, Platzierung und Aufstieg fürs Startbuch (kern/startbuchpunkte.h) mit den Regeln aus regelwerk/taf-2027.json,
// TAF-Reglement F.2.8.8, F.2.8.14, F.2.8.15. Erwartete Werte sind von Hand gerechnet. Namen ERFUNDEN.
#include "kern/ablauf.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/startbuchpunkte.h"
#include "testregelwerk.h"

#include <QtTest>

#include <algorithm>

using namespace tz;

namespace {

Turnier leer(Veranstaltung &v, int id, const std::string &form, const std::string &klasse)
{
    Turnier x = vorlageTurnier(v, &tso());
    v.turniere.push_back(x);
    Turnier &t = v.turniere.back();
    if (!wechsleVerband(v, t, true))
        qFatal("kein TAF-Regelwerk");
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    t.turnierform = form;
    t.startgruppe = "Erwachsene";
    t.startklasse = klasse;
    t.wertungsrichterIds = {1, 2, 3};
    const Turnier r = t;
    v.turniere.pop_back();
    return r;
}

// Turnier mit fertigem Finale, Platz = Startnummer (alle Wertungsrichter einig).
void finale(Veranstaltung &v, int id, int paare, const std::string &form, const std::string &klasse, const std::string &ende)
{
    v.datumVon = v.datumBis = "2027-03-06";
    Turnier t = leer(v, id, form, klasse);
    for (int i = 1; i <= paare; ++i) {
        if (!findeStarter(v, i)) {
            Starter s;
            s.id = i;
            s.partner.nachname = "Erste" + std::to_string(i);
            s.partnerin.nachname = "Zweite" + std::to_string(i);
            v.starter.push_back(s);
        }
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    Turnier &x = v.turniere.back();
    std::string f;
    beginneTurnier(x, "2027-03-06T10:00:00");
    if (!legeErsteRundeAn(x, false, regelnDesTurniers(v, x), &f))
        qFatal("%s", f.c_str());
    Runde &r = x.runden.back();
    for (auto &tanz : r.wertungen)
        for (std::size_t s = 0; s < tanz.size(); ++s)
            for (int &w : tanz[s])
                w = r.startnummern[s];
    r.erfassteZettel = x.wertungsrichterIds;
    r.zettelstandBekannt = true;
    x.ablauf.ende = ende;
}

Startbuchzeile zeile(const Startbuchergebnis &e, int nr)
{
    for (const Startbuchzeile &z : e.zeilen)
        if (z.startnummer == nr)
            return z;
    qFatal("Startnummer fehlt: %s", e.grund.c_str());
}

void buch(Veranstaltung &v, int starter, const std::string &klasse, int punkte, int platzierungen)
{
    Startbuchstand b;
    b.turnierart = "Discofox";
    b.startgruppe = "Erwachsene";
    b.startklasse = klasse;
    b.punkte = punkte;
    b.platzierungen = platzierungen;
    findeStarter(v, starter)->startbuch = {b};
}

} // namespace

class TstStartbuchpunkte : public QObject {
    Q_OBJECT
private slots:
    // Acht im Finale, GM: Mindestpunkte 20, 18 … schlagen 2 je geschlagenem Paar. Platz 4 hat 4 von 8 geschlagen.
    void achtImFinale()
    {
        Veranstaltung v;
        finale(v, 1, 8, "GM", "A", "2027-03-06T12:00:00");
        const Startbuchergebnis e = startbuchergebnis(v, v.turniere[0]);
        QVERIFY2(e.grund.empty(), e.grund.c_str());
        QCOMPARE(e.teilnehmer, 8);
        QCOMPARE(e.naechsteKlasse, std::string("S"));
        const int punkte[] = {20, 18, 16, 14, 12, 10, 8, 6};
        for (int nr = 1; nr <= 8; ++nr) {
            QCOMPARE(zeile(e, nr).punkte, punkte[nr - 1]);
            QCOMPARE(zeile(e, nr).geschlagen, 8 - nr);
            QCOMPARE(zeile(e, nr).platzierung, nr <= 4);
            QCOMPARE(zeile(e, nr).aufstieg, Dreiwert::Unbekannt); // kein Buchstand
        }
    }

    // DM ohne Mindestpunkte (TAF-A10): 2 je geschlagenem Paar. Regional: 1 je Paar, mindestens 10, 9 …
    void turnierformen()
    {
        Veranstaltung v;
        finale(v, 1, 8, "DM", "A", "2027-03-06T12:00:00");
        finale(v, 2, 8, "RT", "B", "2027-03-06T13:00:00");
        const Startbuchergebnis dm = startbuchergebnis(v, v.turniere[0]), rt = startbuchergebnis(v, v.turniere[1]);
        QCOMPARE(zeile(dm, 1).punkte, 14);
        QCOMPARE(zeile(dm, 8).punkte, 0);
        QCOMPARE(zeile(rt, 1).punkte, 10);
        QCOMPARE(zeile(rt, 8).punkte, 3);
    }

    // Disqualifizierte und Zurückgezogene zählen nicht als Geschlagene (TAF-A9).
    void disqualifizierte()
    {
        Veranstaltung v;
        finale(v, 1, 7, "GM", "A", "2027-03-06T12:00:00");
        Runde &r = v.turniere[0].runden.back();
        r.ausfaelle.push_back({7, static_cast<int>(r.wertungen.size()), Ausfallart::Disqualifikation, {}, "Test"});
        const Startbuchergebnis e = startbuchergebnis(v, v.turniere[0]);
        QCOMPARE(e.teilnehmer, 6);
        QCOMPARE(zeile(e, 3).geschlagen, 3);
        QVERIFY(zeile(e, 3).platzierung);
        QVERIFY(!zeile(e, 4).platzierung);
        QCOMPARE(zeile(e, 7).punkte, 0);
        QVERIFY(!zeile(e, 7).hinweis.empty());
    }

    // Direkte Endrunde: Wer nicht angetreten ist, zählt nicht als Teilnehmer und bekommt keine Punkte (TAF-A9).
    void nichtAngetretenInDirekterEndrunde()
    {
        Veranstaltung v;
        finale(v, 1, 6, "GM", "A", "2027-03-06T12:00:00");
        v.turniere[0].runden.back().ausfaelle.push_back({6, 0, Ausfallart::NichtAngetreten, {}, ""});
        const Startbuchergebnis e = startbuchergebnis(v, v.turniere[0]);
        QCOMPARE(e.teilnehmer, 5);
        QCOMPARE(zeile(e, 1).geschlagen, 4);
        QVERIFY(zeile(e, 2).platzierung);
        QVERIFY(!zeile(e, 3).platzierung);
        QVERIFY(std::none_of(e.zeilen.begin(), e.zeilen.end(), [](const Startbuchzeile &z) { return z.startnummer == 6 && z.punkte > 0; }));
    }

    // 5 Platzierungen und 150 Punkte, oder 400 Punkte (auch mit 1 bis 4 Platzierungen, TAF-A11).
    void aufstieg()
    {
        Veranstaltung v;
        finale(v, 1, 8, "GM", "A", "2027-03-06T12:00:00");
        buch(v, 1, "A", 130, 4);  // 150 und 5
        buch(v, 2, "A", 131, 4);  // 149 und 5
        buch(v, 3, "A", 384, 0);  // 400 und 1
        buch(v, 5, "A", 200, 4);  // keine Platzierung heute
        const Startbuchergebnis e = startbuchergebnis(v, v.turniere[0]);
        QCOMPARE(zeile(e, 1).aufstieg, Dreiwert::Ja);
        QCOMPARE(zeile(e, 1).punkteNachher(), 150);
        QCOMPARE(zeile(e, 2).aufstieg, Dreiwert::Nein);
        QCOMPARE(zeile(e, 3).aufstieg, Dreiwert::Ja);
        QCOMPARE(zeile(e, 5).aufstieg, Dreiwert::Nein);
    }

    // S: Punkte, aber kein Aufstieg. Junioren: kein Startbuch.
    void ohneAufstieg()
    {
        Veranstaltung v;
        finale(v, 1, 6, "GM", "S", "2027-03-06T12:00:00");
        buch(v, 1, "S", 900, 20);
        QCOMPARE(zeile(startbuchergebnis(v, v.turniere[0]), 1).aufstieg, Dreiwert::Nein);
        QCOMPARE(zeile(startbuchergebnis(v, v.turniere[0]), 1).punkteNachher(), 920);
        v.turniere[0].startklasse = "A";
        v.turniere[0].startgruppe = "Junioren";
        QVERIFY(!mitStartbuch(*startbuchregel(v, v.turniere[0]), v.turniere[0]));
        QCOMPARE(zeile(startbuchergebnis(v, v.turniere[0]), 1).aufstieg, Dreiwert::Nein);
    }

    // Direktaufstieg bei der DM: ist der Erste schon im Buch höher, der Zweite (F.2.8.15.4); über Platz 3 hinaus niemand.
    void direktaufstieg()
    {
        Veranstaltung v;
        finale(v, 1, 6, "DM", "B", "2027-03-06T12:00:00");
        QVERIFY(zeile(startbuchergebnis(v, v.turniere[0]), 1).direktaufstieg);
        buch(v, 1, "A", 0, 0);
        Startbuchergebnis e = startbuchergebnis(v, v.turniere[0]);
        QVERIFY(!zeile(e, 1).direktaufstieg);
        QCOMPARE(zeile(e, 1).aufstieg, Dreiwert::Nein);
        QVERIFY(zeile(e, 2).direktaufstieg);
        QCOMPARE(zeile(e, 2).aufstieg, Dreiwert::Ja);
        buch(v, 2, "A", 0, 0);
        buch(v, 3, "A", 0, 0);
        e = startbuchergebnis(v, v.turniere[0]);
        QVERIFY(std::none_of(e.zeilen.begin(), e.zeilen.end(), [](const Startbuchzeile &z) { return z.direktaufstieg; }));
    }

    // Zwei Turniere am selben Tag: Das erste zählt beim zweiten mit; der Aufstieg gilt sofort.
    void frueheresTurnier()
    {
        Veranstaltung v;
        finale(v, 1, 6, "GM", "A", "2027-03-06T12:00:00");
        finale(v, 2, 6, "GM", "A", "2027-03-06T15:00:00");
        buch(v, 1, "A", 130, 4);
        buch(v, 2, "A", 100, 1);
        const Startbuchergebnis e = startbuchergebnis(v, v.turniere[1]);
        QCOMPARE(zeile(e, 1).punkteVorher, 150);
        QVERIFY(QString::fromStdString(zeile(e, 1).hinweis).contains(QStringLiteral("Turnier 1")));
        QCOMPARE(zeile(e, 2).punkteNachher(), 136);
        QCOMPARE(zeile(e, 2).platzierungenNachher(), 3);
        QCOMPARE(startbuchsumme(v, v.turniere[0], 1).punkte, 130); // rückwärts zählt nichts
    }

    void grundUndGrenze()
    {
        Veranstaltung v;
        finale(v, 1, 6, "GM", "A", {});
        const Startbuchregel &r = *startbuchregel(v, v.turniere[0]);
        QCOMPARE(QString::fromStdString(startbuchgrenzenText(r)), QStringLiteral("5 Platzierungen und 150 Punkte oder 400 Punkte"));
        for (auto &tanz : v.turniere[0].runden.back().wertungen)
            for (auto &z : tanz)
                std::fill(z.begin(), z.end(), 0);
        v.turniere[0].runden.back().erfassteZettel.clear();
        QVERIFY(!startbuchergebnis(v, v.turniere[0]).grund.empty());
        Veranstaltung d;
        d.turniere.push_back(vorlageTurnier(d, &tso()));
        QVERIFY(!startbuchregel(d, d.turniere[0])); // DTV: eigene Aufstiegsrechnung
    }
};

QTEST_GUILESS_MAIN(TstStartbuchpunkte)
#include "tst_startbuchpunkte.moc"
