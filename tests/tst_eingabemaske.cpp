// Eingabe nach jedem Tanz und Kreuzsummen je Wertungsrichter (kern/eingabemaske.h).
#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/eingabemaske.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "testregelwerk.h"

#include <QtTest>

using namespace tz;

namespace {

Turnier turnier(int id, Rundenart art, int paare)
{
    Turnier t;
    t.id = id;
    t.turnierform = "OT";
    t.taenze = {"Samba", "Rumba"};
    t.wertungsrichterIds = {11, 12, 13};
    Runde r;
    r.art = art;
    for (int i = 0; i < paare; ++i)
        r.startnummern.push_back(101 + i);
    r.zuQualifizieren = art == Rundenart::Endrunde ? 0 : 2;
    t.runden.push_back(r);
    t.ablauf.runde = 0;
    normalisiere(t);
    return t;
}

} // namespace

class TestEingabemaske : public QObject {
    Q_OBJECT
private slots:
    void tanzzettelErgebenDenZettel()
    {
        Turnier t = turnier(1, Rundenart::Vorrunde, 4);
        Runde &r = t.runden[0];
        r.maske = Eingabemaske::Tanz;
        r.wertungen[0][0][0] = r.wertungen[0][1][0] = 1;
        QCOMPARE(tanzzettelzustand(t, r, 11, 0), Zettelzustand::Offen); // erst übernommen gilt er
        uebernehmeTanzzettel(t, r, 11, 0);
        uebernehmeTanzzettel(t, r, 11, 0); // zweimal schadet nicht
        QCOMPARE(r.erfassteTanzzettel.size(), std::size_t(1));
        QCOMPARE(tanzzettelzustand(t, r, 11, 0), Zettelzustand::Fertig);
        QCOMPARE(tanzzustand(t, r, 0), Zettelzustand::Offen);
        QVERIFY(!zettelErfasst(t, r, 11));
        r.wertungen[1][0][0] = 1; // ein Kreuz zu wenig
        uebernehmeTanzzettel(t, r, 11, 1);
        QVERIFY(zettelErfasst(t, r, 11));
        QVERIFY(r.erfassteTanzzettel.empty());
        QCOMPARE(tanzzettelzustand(t, r, 11, 0), Zettelzustand::Fertig);
        QCOMPARE(tanzzettelzustand(t, r, 11, 1), Zettelzustand::Abweichend);
        uebernehmeTanzzettel(t, r, 99, 0); // nicht im Gericht
        QVERIFY(r.erfassteTanzzettel.empty());
    }

    // Befund UX3-1 vom 1.1.2027: Kreuze bei Startern, die nicht tanzen.
    void kreuzeBeiAusgefallenen()
    {
        Turnier t = turnier(1, Rundenart::Vorrunde, 4);
        Runde &r = t.runden[0];
        for (int d = 0; d < 2; ++d)
            for (int s = 0; s < 3; ++s)
                r.wertungen[d][s][0] = 1;
        const auto text = [&](bool ganzeRunde) {
            QString l;
            for (const Ausfallkreuz &x : ausfallkreuze(t, r, 11, ganzeRunde))
                l += QStringLiteral("%1/%2 ").arg(x.tanz).arg(x.starter);
            return l;
        };
        QCOMPARE(text(false), QString());
        r.ausfaelle = {{101, 0, Ausfallart::NichtAngetreten, false, ""}, {102, 1, Ausfallart::Verletzung, false, ""}, {103, 0, Ausfallart::Disqualifikation, false, ""}};
        QCOMPARE(text(false), QStringLiteral("0/0 1/0 1/1 ")); // Nr. 102 tanzte den ersten Tanz noch
        QCOMPARE(text(true), QStringLiteral("0/0 1/0 "));
        QVERIFY(ausfallkreuze(t, r, 12).empty());
        QVERIFY(ausfallkreuze(t, r, 99).empty());
    }

    // Rückmeldung aus der Praxis (WDSF): Zwei Wertungsrichter kreuzten ein Paar an, das nicht am Start war. Die Chairperson ließ sie
    // nach der Abgabe ein anderes Paar nennen, das Kreuz wanderte dorthin. Muss vor dem Ende der Runde gehen und im Bericht stehen.
    void kreuzeUmsetzenAufAnordnung()
    {
        Veranstaltung v;
        v.wertungsrichter.resize(1);
        v.wertungsrichter[0].id = 11;
        v.wertungsrichter[0].kennung = "B";
        Turnier t = turnier(1, Rundenart::Vorrunde, 4);
        t.zulassung = "WDSF Open";
        for (int d = 0; d < 2; ++d)
            t.runden[0].wertungen[d][0][0] = t.runden[0].wertungen[d][1][0] = 1; // B: 101 und 102 in beiden Tänzen
        t.runden[0].eingabe = Eingabeweg::Digital;
        t.runden[0].ausfaelle = {{101, 0, Ausfallart::NichtAngetreten, false, ""}, {104, 1, Ausfallart::Verletzung, false, ""}};
        const auto um = [&](Turnier &x, const std::vector<Kreuztausch> &k, const char *wer = "C. Hair") { return setzeKreuzeUm(v, x, 0, 11, k, wer, "2027-01-01T22:00:00"); };
        QVERIFY(umsetzbareKreuze(t, t.runden[0], 11).empty()); // noch nicht abgegeben
        QVERIFY(!um(t, {{0, 101, 103}}).empty());
        setzeZettelErfasst(t.runden[0], 11, true);
        QCOMPARE(umsetzbareKreuze(t, t.runden[0], 11).size(), std::size_t(2));
        QCOMPARE(kreuzempfaenger(t, t.runden[0], 11, 0), (std::vector<int>{103, 104}));
        QCOMPARE(kreuzempfaenger(t, t.runden[0], 11, 1), (std::vector<int>{103})); // 104 tanzt den zweiten Tanz nicht mehr

        // Hinweis beim Erfassen, solange niemand entschieden hat
        t.ablauf.schritt = Ablaufschritt::Wertung;
        const auto hinweis = [&] {
            const auto l = schrittHinweise(v, t, Ablaufkontext{}, "2027-01-01T22:00:00");
            return std::any_of(l.begin(), l.end(), [](const std::string &x) { return x.find("Kreuze umsetzen") != std::string::npos; });
        };
        QVERIFY(hinweis());

        // Abgelehnt wird ganz: kein Kreuz halb umgesetzt, kein Vermerk.
        const auto wertungen = t.runden[0].wertungen;
        QVERIFY(!um(t, {{0, 101, 103}}, "").empty());               // wer es angeordnet hat, fehlt
        QVERIFY(!um(t, {}).empty());
        QVERIFY(!um(t, {{0, 102, 103}}).empty());                   // 102 hat getanzt: kein Fall dafür
        QVERIFY(!um(t, {{0, 101, 102}}).empty());                   // hat schon ein Kreuz
        QVERIFY(!um(t, {{0, 101, 103}, {1, 101, 104}}).empty());    // zweiter Tausch geht nicht
        QCOMPARE(t.runden[0].wertungen, wertungen);
        QVERIFY(t.ablauf.vermerke.empty());

        // Nur WDSF: Beim DTV darf niemand zum Ändern auffordern (TSO D 4.6, 5.7). Nicht nach dem Abschluss.
        Turnier dtv = t;
        dtv.zulassung.clear();
        QVERIFY(umsetzbareKreuze(dtv, dtv.runden[0], 11).empty());
        QVERIFY(!um(dtv, {{0, 101, 103}}).empty());
        Turnier zu = t;
        zu.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(!um(zu, {{0, 101, 103}}).empty());

        t.ablauf.berichtErstellt = true;
        QVERIFY(t.runden[0].beendet.empty());
        QCOMPARE(um(t, {{0, 101, 104}, {1, 101, 103}}), std::string());
        const auto &w = t.runden[0].wertungen;
        QVERIFY(w[0][0][0] == 0 && w[0][3][0] == 1 && w[1][0][0] == 0 && w[1][2][0] == 1);
        QCOMPARE(zettelzustand(t, t.runden[0], 11), Zettelzustand::Fertig); // Kreuzzahl stimmt weiter
        QVERIFY(ausfallkreuze(t, t.runden[0], 11).empty());
        QVERIFY(!hinweis());
        QVERIFY(!t.ablauf.berichtErstellt);
        QCOMPARE(t.ablauf.vermerke.size(), std::size_t(1));
        const QString text = QString::fromStdString(t.ablauf.vermerke[0].text);
        for (const char *teil : {"Wertungsrichter B", "Samba Nr. 101 → Nr. 104", "Rumba Nr. 101 → Nr. 103", "C. Hair"})
            QVERIFY2(text.contains(QString::fromUtf8(teil)), qPrintable(text));
    }

    void plaetzeFolgenAusDenFeldern()
    {
        Turnier t = turnier(1, Rundenart::Endrunde, 3);
        Runde &r = t.runden[0];
        for (int s = 0; s < 3; ++s)
            for (int w = 0; w < 3; ++w)
                r.wertungen[0][s][w] = s + 1;
        QCOMPARE(tanzzustand(t, r, 0), Zettelzustand::Fertig);
        QCOMPARE(tanzzustand(t, r, 1), Zettelzustand::Offen);
        r.wertungen[0][2][1] = 1;
        QCOMPARE(tanzzustand(t, r, 0), Zettelzustand::Fehlerhaft);
        QVERIFY(rechneTanz(t, r, 0).plaetze.empty());
        r.wertungen[0][2][1] = 0;
        QCOMPARE(tanzzustand(t, r, 0), Zettelzustand::Offen);
    }

    void ausrechnungWieImSkating()
    {
        Turnier t = turnier(1, Rundenart::Endrunde, 3);
        Runde &r = t.runden[0];
        // 101: 1 1 3, 102: 2 3 1, 103: 3 2 2 – Mehrheit 2
        const int w[3][3] = {{1, 1, 3}, {2, 3, 1}, {3, 2, 2}};
        for (int s = 0; s < 3; ++s)
            for (int k = 0; k < 3; ++k)
                r.wertungen[0][s][k] = w[s][k];
        const Tanzrechnung x = rechneTanz(t, r, 0);
        QCOMPARE(x.spalten[0][0].anzahl, 2);
        QVERIFY(x.spalten[0][1].entschieden);
        QCOMPARE(x.spalten[1][1].anzahl, 2); // Plätze 2 und 1, Summe 3
        QCOMPARE(x.spalten[1][1].summe, 3);
        QVERIFY(x.spalten[1][1].mitSumme && x.spalten[2][1].mitSumme);
        QCOMPARE(x.spalten[2][1].summe, 4);
        QCOMPARE(x.plaetze, (std::vector<double>{1, 2, 3}));
        QVERIFY(rechneTanz(t, r, 1).plaetze.empty()); // noch nichts eingegeben
        QCOMPARE(rechneTanz(t, r, 1).spalten[0][0].anzahl, 0);
    }

    // Wer nie auf der Fläche stand, hat keinen Tanzplatz; die Plätze der übrigen bleiben.
    void nieGestartetOhneTanzplatz()
    {
        Turnier t = turnier(1, Rundenart::Endrunde, 3);
        Runde &r = t.runden[0];
        Rundenausfall weg;
        weg.startnummer = 103;
        weg.art = Ausfallart::NichtAngetreten;
        r.ausfaelle.push_back(weg);
        for (int k = 0; k < 3; ++k) {
            r.wertungen[0][0][k] = 1;
            r.wertungen[0][1][k] = 2;
        }
        const Tanzrechnung x = rechneTanz(t, r, 0);
        QCOMPARE(x.plaetze, (std::vector<double>{1, 2, 0}));
        QVERIFY(std::none_of(x.spalten[2].begin(), x.spalten[2].end(), [](const Majoritaetszelle &m) { return m.anzahl > 0 || m.entschieden; }));
    }

    void zettelsummenErgebenKreuzsummen()
    {
        Turnier t = turnier(1, Rundenart::Vorrunde, 3);
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.maske = Eingabemaske::Summenzettel;
        normalisiere(t);
        for (int id : {11, 12, 13})
            for (int nr : {101, 102, 103}) {
                QVERIFY(!kreuzrundeUnvollstaendig(t, r).empty());
                setzeZettelsumme(t, r, id, nr, nr == 101 ? 2 : 1);
            }
        QCOMPARE(r.kreuzsummen, (std::vector<int>{6, 3, 3}));
        QVERIFY(kreuzrundeUnvollstaendig(t, r).empty());
        QVERIFY(!kreuzsummenkontrolle(t, r).weichtAb); // 3 × 2 × 2 = 12
        setzeZettelsumme(t, r, 12, 102, -1);
        QCOMPARE(r.kreuzsummen, (std::vector<int>{6, -1, 3}));
        QVERIFY(!summenzettelErfasst(t, r, 12) && summenzettelErfasst(t, r, 11));
        // Ein Wertungsrichter fällt weg: Es zählen die übrigen, neu eingeben muss niemand.
        r.wertungsrichterIds = {11, 13};
        normalisiere(t);
        QCOMPARE(r.kreuzsummen, (std::vector<int>{4, 2, 2}));
        r.wertungsrichterIds = {11, 12, 13};
        normalisiere(t);
        QCOMPARE(r.kreuzsummen, (std::vector<int>{6, -1, 3}));
    }

    // Befund G-A14: Alle Felder voll, aber zusammen falsch: Der angehaltene Zettel zählt erst nach der Bestätigung.
    void falscheSummeZaehltErstBestaetigt()
    {
        Turnier t = turnier(1, Rundenart::Vorrunde, 3);
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.maske = Eingabemaske::Summenzettel;
        normalisiere(t);
        for (int id : {11, 12, 13})
            for (int nr : {101, 102, 103})
                setzeZettelsumme(t, r, id, nr, nr == 101 || id == 12 ? 2 : 1); // 12: sechs statt vier Kreuze
        QVERIFY(summenzettelErfasst(t, r, 11) && !summenzettelErfasst(t, r, 12));
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        Veranstaltung v;
        v.turniere.push_back(t);
        QCOMPARE(weiterHindernis(v, t, {}).art, Hindernisart::Wartet);
        QCOMPARE(int(weiterHindernis(v, t, {}).ist), 2);
        uebernehmeTanzzettel(t, r, 12, -1);
        QVERIFY(summenzettelErfasst(t, r, 12));
        QVERIFY(weiterHindernis(v, t, {}).art != Hindernisart::Wartet);
        setzeZettelsumme(t, r, 12, 103, 1); // geändert: neu zu bestätigen
        QVERIFY(!summenzettelErfasst(t, r, 12));
        setzeZettelsumme(t, r, 12, 102, 1);
        QVERIFY(summenzettelErfasst(t, r, 12));
    }

    void zufallFuelltSummenzettel()
    {
        Turnier t = turnier(1, Rundenart::Vorrunde, 5);
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.maske = Eingabemaske::Summenzettel;
        normalisiere(t);
        QVERIFY(fuelleRundeZufaellig(t, 0, 7) > 0);
        normalisiere(t);
        QVERIFY(kreuzrundeUnvollstaendig(t, r).empty());
        QVERIFY(!kreuzsummenkontrolle(t, r).weichtAb);
    }

    void maskeWieZuletztInDerVeranstaltung()
    {
        Veranstaltung v;
        v.turniere = {turnier(1, Rundenart::Endrunde, 3), turnier(2, Rundenart::Endrunde, 3), turnier(3, Rundenart::Endrunde, 3)};
        const Runde &neu = v.turniere[2].runden[0];
        QCOMPARE(maskeWieZuletzt(v, v.turniere[2], neu), Eingabemaske::Zettel);
        v.turniere[0].runden[0].maske = Eingabemaske::TanzOffen;
        QCOMPARE(maskeWieZuletzt(v, v.turniere[2], neu), Eingabemaske::Zettel); // läuft noch
        v.turniere[0].runden[0].beendet = "2026-12-25T10:00:00";
        QCOMPARE(maskeWieZuletzt(v, v.turniere[2], neu), Eingabemaske::TanzOffen);
        v.turniere[2].turnierform = "RLT"; // offene Wertung nicht erlaubt (F I 6.7.5)
        QCOMPARE(maskeWieZuletzt(v, v.turniere[2], neu), Eingabemaske::Tanz);
        v.turniere[1].runden[0].beendet = "2026-12-25T11:00:00";
        QCOMPARE(maskeWieZuletzt(v, v.turniere[2], neu), Eingabemaske::Zettel);
        for (const char *form : {"DM", "DC", "GM", "RLT"}) {
            v.turniere[2].turnierform = form;
            QVERIFY(!offeneWertungErlaubt(v.turniere[2], tso("2027")));
        }
        for (const char *form : {"LM", "OT", "ET", "EL"}) {
            v.turniere[2].turnierform = form;
            QVERIFY(offeneWertungErlaubt(v.turniere[2], tso("2027")));
        }
    }

    void standZaehltTaenze()
    {
        Veranstaltung v;
        v.turniere = {turnier(1, Rundenart::Vorrunde, 4)};
        Turnier &t = v.turniere[0];
        Runde &r = t.runden[0];
        r.maske = Eingabemaske::Tanz;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        for (int w = 0; w < 3; ++w) {
            r.wertungen[0][0][w] = r.wertungen[0][1][w] = r.wertungen[1][0][w] = 1; // Rumba: je ein Kreuz zu wenig
            uebernehmeTanzzettel(t, r, 11 + w, 0);
        }
        QCOMPARE(weiterHindernis(v, t, {}).text, std::string("1 von 2 Tänzen erfasst – 1 fehlt noch."));
        for (int id : {11, 12, 13})
            uebernehmeTanzzettel(t, r, id, 1);
        QCOMPARE(weiterHindernis(v, t, {}).stand, std::string("2 von 2 Tänzen erfasst · 1 davon mit abweichender Kreuzzahl"));
    }

    void rundreise()
    {
        Veranstaltung v;
        v.turniere = {turnier(1, Rundenart::Vorrunde, 3), turnier(2, Rundenart::Endrunde, 3)};
        Runde &r = v.turniere[0].runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.maske = Eingabemaske::Summenzettel;
        r.zettelsummen = {{11, 101, 2}, {12, 102, 0}};
        r.erfassteTanzzettel = {{13, "Samba"}};
        v.turniere[1].runden[0].maske = Eingabemaske::TanzOffen;
        Veranstaltung u;
        QVERIFY(ausJson(nachJson(v), u));
        const Runde &x = u.turniere[0].runden[0];
        QCOMPARE(x.maske, Eingabemaske::Summenzettel);
        QVERIFY(x.zettelsummen == r.zettelsummen);
        QVERIFY(x.erfassteTanzzettel == r.erfassteTanzzettel);
        QCOMPARE(u.turniere[1].runden[0].maske, Eingabemaske::TanzOffen);
    }

    // Eine Summe eines Wertungsrichters ergibt noch keine Kreuzsumme, ist aber schon erfasst.
    void teilsummeSperrtNachrueckenZurueck()
    {
        Turnier t = turnier(1, Rundenart::Vorrunde, 4);
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.maske = Eingabemaske::Summenzettel;
        rueckeNach(t, 0, {105});
        QVERIFY(nimmNachrueckenZurueck(t, 0, 105, true).empty());
        setzeZettelsumme(t, r, 11, 105, 2);
        QCOMPARE(r.kreuzsummen.back(), -1);
        QVERIFY(!nimmNachrueckenZurueck(t, 0, 105, true).empty());
    }
};

QTEST_APPLESS_MAIN(TestEingabemaske)
#include "tst_eingabemaske.moc"
