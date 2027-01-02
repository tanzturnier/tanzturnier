// Tests für die Hilfsfunktionen auf dem Datenmodell (src/kern/stammdaten.*).
// Alle Fälle sind SELBST KONSTRUIERT.

#include "kern/stammdaten.h"
#include "kern/startnummern.h"
#include "kern/kombiniert.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/uebersicht.h"

#include <QtTest>

using namespace tz;

namespace {

Person pers(const std::string &vorname, const std::string &nachname)
{
    Person p;
    p.vorname = vorname;
    p.nachname = nachname;
    return p;
}

// Zwei Turniere, drei Starter, drei Wertungsrichter im Pool.
Veranstaltung beispiel(StartnummernModus modus)
{
    Veranstaltung v;
    v.startnummernModus = modus;
    for (int i = 1; i <= 3; ++i) {
        Starter s;
        s.id = i;
        s.partner = pers("Herr", "Nr" + std::to_string(i));
        s.partnerin = pers("Dame", "Nr" + std::to_string(i));
        v.starter.push_back(s);
        Wertungsrichter w;
        w.id = 10 + i;
        w.name = "WR " + std::to_string(i);
        v.wertungsrichter.push_back(w);
    }
    Turnier a, b;
    a.id = 1;
    b.id = 2;
    a.taenze = b.taenze = {"Langsamer Walzer", "Tango"};
    v.turniere = {a, b};
    return v;
}

} // namespace

class TstStammdaten : public QObject {
    Q_OBJECT

private slots:
    // Ersatz aus dem Saal: nächste ID, erste freie Kennung, Liste bleibt unberührt.
    void neuerWertungsrichterNimmtFreieKennung()
    {
        Veranstaltung v;
        QCOMPARE(neuerWertungsrichter(v).kennung, std::string("A"));
        v.wertungsrichter = {{4, "A", "Eins"}, {9, "C", "Drei"}};
        const Wertungsrichter w = neuerWertungsrichter(v);
        QCOMPARE(w.kennung, std::string("B"));
        QCOMPARE(w.id, 10);
        QCOMPARE(v.wertungsrichter.size(), size_t(2));
    }

    // Sprache der Wertungsgeräte.
    void spracheDerWertungsgeraete()
    {
        for (const char *n : {"GER", "de", "Deutschland", " Österreich ", "ÖSTERREICH", "AUT", "SUI", "CHE", "Liechtenstein"})
            QCOMPARE(spracheDerNation(n), std::string("de"));
        for (const char *n : {"ITA", "GBR", "Polen", "XXX"})
            QCOMPARE(spracheDerNation(n), std::string("en"));
        QCOMPARE(spracheDerNation("  "), std::string());

        Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
        Wertungsrichter &w = v.wertungsrichter[0];
        QCOMPARE(grundsprache(v), std::string("de"));
        QCOMPARE(spracheDesWertungsrichters(v, w), std::string("de"));
        // R2-MOD-3: Ein einzelnes WDSF-Turnier stellt die Veranstaltung nicht um.
        v.turniere[1].turnierform = "WDSF Open";
        QCOMPARE(grundsprache(v), std::string("de"));
        QCOMPARE(spracheDesWertungsrichters(v, w), std::string("en")); // ohne Nation, ein WDSF-Turnier dabei
        for (Turnier &t : v.turniere)
            t.turnierform = "WDSF Open";
        QCOMPARE(grundsprache(v), std::string("en"));
        QCOMPARE(spracheDesWertungsrichters(v, w), std::string("en")); // ohne Nation: Grundsprache
        w.verein.ltv = "TBW";
        QCOMPARE(spracheDesWertungsrichters(v, w), std::string("de"));
        w.verein.nation = "ITA";
        QCOMPARE(spracheDesWertungsrichters(v, w), std::string("en"));
        w.sprache = "de"; // hinterlegt geht vor
        QCOMPARE(spracheDesWertungsrichters(v, w), std::string("de"));
    }

    void nachschlagen()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
        QCOMPARE(naechsteId(v.starter), 4);
        QCOMPARE(naechsteId(std::vector<Starter>{}), 1);
        QVERIFY(findeStarter(v, 2) == &v.starter[1]);
        QVERIFY(findeStarter(v, 9) == nullptr);
        QCOMPARE(findeWertungsrichter(v, 12)->name, std::string("WR 2"));
        Meldung &m = melde(v, v.turniere[0], 3);
        QCOMPARE(starterMitNummer(v, v.turniere[0], m.startnummer)->id, 3);
        QVERIFY(starterMitNummer(v, v.turniere[1], m.startnummer) == nullptr);
    }

    void anzeigenamen()
    {
        Starter s;
        s.partner = pers("Anna", "Muster");
        s.partnerin = pers("Berta", "Beispiel");
        QCOMPARE(anzeigename(s), std::string("Anna Muster / Berta Beispiel"));
        s.art = StarterArt::Einzel;
        QCOMPARE(anzeigename(s), std::string("Anna Muster"));
        s.art = StarterArt::Team;
        s.teamname = "Formation Nord";
        QCOMPARE(anzeigename(s), std::string("Formation Nord"));
        Starter leer;
        QCOMPARE(anzeigename(leer), std::string());
    }

    void effektiveListen()
    {
        Turnier t;
        t.taenze = {"Samba", "Jive"};
        t.wertungsrichterIds = {1, 2, 3};
        Runde r;
        QCOMPARE(effektiveTaenze(t, r), t.taenze);
        QCOMPARE(effektiveWertungsrichter(t, r), t.wertungsrichterIds);
        r.taenze = {"Rumba"};
        r.wertungsrichterIds = {4, 5};
        QCOMPARE(effektiveTaenze(t, r), std::vector<std::string>{"Rumba"});
        QCOMPARE(effektiveWertungsrichter(t, r), (std::vector<int>{4, 5}));
    }

    void startnummernEinheitlich()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        Turnier &a = v.turniere[0];
        Turnier &b = v.turniere[1];
        QCOMPARE(melde(v, a, 1).startnummer, 1);
        QCOMPARE(melde(v, a, 2).startnummer, 2);
        // Starter 2 bekommt im zweiten Turnier dieselbe Nummer.
        QCOMPARE(melde(v, b, 2).startnummer, 2);
        // Neuer Starter: nächste freie Nummer der ganzen Veranstaltung.
        QCOMPARE(melde(v, b, 3).startnummer, 3);
        QCOMPARE(v.starter[2].globaleNummer, 3);
        // Erneutes Melden ändert nichts.
        QCOMPARE(melde(v, a, 1).startnummer, 1);
        QCOMPARE(a.meldungen.size(), size_t(2));

        // Eindeutigkeit veranstaltungsweit.
        QVERIFY(!startnummerFrei(v, a, 3, 1)); // 3 gehört Starter 3 (in Turnier b)
        QVERIFY(startnummerFrei(v, a, 7, 1));
        QVERIFY(!startnummerFrei(v, a, 0, 1));

        // Nummer ändern wirkt in allen Meldungen und Runden.
        Runde r;
        r.startnummern = {1, 2};
        b.runden.push_back(r);
        QVERIFY(!setzeStartnummer(v, a, 2, 3));
        QVERIFY(setzeStartnummer(v, a, 2, 20));
        QCOMPARE(meldungVon(a, 2)->startnummer, 20);
        QCOMPARE(meldungVon(b, 2)->startnummer, 20);
        QCOMPARE(b.runden[0].startnummern, (std::vector<int>{1, 20}));
        QCOMPARE(v.starter[1].globaleNummer, 20);
    }

    void startnummernJeTurnier()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
        Turnier &a = v.turniere[0];
        Turnier &b = v.turniere[1];
        QCOMPARE(melde(v, a, 1).startnummer, 1);
        QCOMPARE(melde(v, a, 2).startnummer, 2);
        // Im zweiten Turnier beginnt die Zählung neu.
        QCOMPARE(melde(v, b, 2).startnummer, 1);
        QCOMPARE(melde(v, b, 3).startnummer, 2);
        QCOMPARE(v.starter[2].globaleNummer, 0);
        // Gleiche Nummer in verschiedenen Turnieren erlaubt, im Turnier nicht.
        QVERIFY(startnummerFrei(v, b, 5, 3));
        QVERIFY(!startnummerFrei(v, b, 1, 3));
        QVERIFY(setzeStartnummer(v, b, 3, 7));
        QCOMPARE(meldungVon(b, 3)->startnummer, 7);
        QCOMPARE(meldungVon(a, 1)->startnummer, 1);
    }

    // Getrennte Nummernkreise: Paar und Solist dürfen dieselbe Nummer tragen.
    void startnummernJeStarterart()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        Turnier &a = v.turniere[0];
        Turnier &b = v.turniere[1];
        v.starter[2].art = StarterArt::Einzel;
        QCOMPARE(melde(v, a, 1).startnummer, 1);
        QCOMPARE(melde(v, a, 2).startnummer, 2);
        QCOMPARE(melde(v, b, 3).startnummer, 1); // Solist: eigener Kreis
        QVERIFY(einheitlichMoeglich(v));
        QVERIFY(startnummerFrei(v, b, 2, 3));
        QVERIFY(!startnummerFrei(v, a, 1, 2)); // unter Paaren nie doppelt
        QVERIFY(!startnummerFrei(v, a, 1, 3)); // im selben Turnier auch nicht über die Art hinweg
        QVERIFY(!startnummerFrei(v, b, 2, 99)); // unbekannte Art: im Zweifel belegt
        QVERIFY(startnummerFrei(v, b, 2, 99, StarterArt::Einzel));
        // Der Solist würde als Paar mit Nr. 1 zusammenstoßen.
        QVERIFY(!starterartMoeglich(v, 3, StarterArt::Paar));
        QVERIFY(setzeStartnummer(v, b, 3, 7));
        QVERIFY(starterartMoeglich(v, 3, StarterArt::Paar));
    }

    void startnummernJeTag()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTag);
        v.datumVon = "2027-05-01";
        Turnier c;
        c.id = 3;
        v.turniere.push_back(c);
        v.turniere[0].datum = "2027-05-01";
        v.turniere[1].datum = "2027-05-02";
        v.turniere[2].datum = ""; // ohne Datum: erster Tag
        QCOMPARE(melde(v, v.turniere[0], 1).startnummer, 1);
        QCOMPARE(melde(v, v.turniere[0], 2).startnummer, 2);
        QCOMPARE(melde(v, v.turniere[2], 2).startnummer, 2); // selber Tag, selbe Nummer
        QVERIFY(brauchtNeueNummer(v, v.turniere[1], 2));
        QCOMPARE(melde(v, v.turniere[1], 3).startnummer, 1); // neuer Tag zählt neu
        QCOMPARE(melde(v, v.turniere[1], 2).startnummer, 2);
        QCOMPARE(v.starter[1].globaleNummer, 0);
        QVERIFY(setzeStartnummer(v, v.turniere[0], 2, 9)); // wirkt am ganzen Tag, nur dort
        QCOMPARE(meldungVon(v.turniere[2], 2)->startnummer, 9);
        QCOMPARE(meldungVon(v.turniere[1], 2)->startnummer, 2);
        QVERIFY(nummernPassenZu(v, StartnummernModus::JeTag));
        QVERIFY(!nummernPassenZu(v, StartnummernModus::Einheitlich));
        v.turniere[1].datum = "2027-05-01"; // verlegt: jetzt zwei Nummern an einem Tag
        QVERIFY(!nummernPassenZu(v, StartnummernModus::JeTag));
    }

    // Aus einem Turnier genommen und am selben Tag im anderen gemeldet: Die Nummer bleibt.
    // Wer aus dem Turnier genommen wird, verschwindet aus den Gruppen; die übrigen bleiben.
    void herausnehmenStreichtAusDenGruppen()
    {
        Turnier t;
        for (int nr = 1; nr <= 3; ++nr) {
            Meldung m;
            m.starterId = nr;
            m.startnummer = nr;
            t.meldungen.push_back(m);
        }
        Runde r;
        r.startnummern = {1, 2, 3};
        r.auslosung.gruppen = {{{1, 2}, {3}}, {{3}, {1, 2}}};
        t.runden = {r};
        entferneMeldung(t, 3);
        QCOMPARE(t.runden[0].auslosung.gruppen, (std::vector<std::vector<std::vector<int>>>{{{1, 2}}, {{1, 2}}}));
    }

    void startnummerBeimUmmelden()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTag);
        v.datumVon = "2027-05-01";
        for (int id : {1, 2, 3})
            melde(v, v.turniere[0], id);
        meldeAb(v, v.turniere[0], 1);
        QCOMPARE(melde(v, v.turniere[1], 1).startnummer, 1);
        // Inzwischen vergeben: dann doch eine neue.
        meldeAb(v, v.turniere[1], 1);
        v.starter[0].art = v.starter[1].art;
        QVERIFY(setzeStartnummer(v, v.turniere[0], 2, 1));
        QVERIFY(melde(v, v.turniere[1], 1).startnummer != 1);
        // Eine vierstellige Nummer nimmt er nicht in ein WDSF-Turnier mit.
        QVERIFY(setzeStartnummer(v, v.turniere[1], 1, 1200));
        meldeAb(v, v.turniere[1], 1);
        v.turniere[1].turnierform = "WDSF Open";
        QVERIFY(melde(v, v.turniere[1], 1).startnummer <= 999);
    }

    void startnummernTauschen()
    {
        for (StartnummernModus modus : {StartnummernModus::Einheitlich, StartnummernModus::JeTurnier}) {
            Veranstaltung v = beispiel(modus);
            Turnier &t = v.turniere[0];
            for (int id : {1, 2, 3})
                melde(v, t, id);
            melde(v, v.turniere[1], 1);
            Stichrunde st; // Prüfrunde 2, SK-2: Der Ausfall in der Stichrunde bleibt beim selben Paar.
            st.startnummern = {1, 2};
            st.ausfaelle.push_back({1, 0, Ausfallart::NichtAngetreten, false, {}, {}});
            t.stichrunden.push_back(st);
            const auto nummern = [&] {
                return std::vector<int>{meldungVon(t, 1)->startnummer, meldungVon(t, 2)->startnummer, meldungVon(t, 3)->startnummer};
            };
            QCOMPARE(nummern(), (std::vector<int>{1, 2, 3}));
            // Ringtausch
            QCOMPARE(setzeStartnummern(v, t, {{1, 2}, {2, 3}, {3, 1}}), (std::set<int>{1, 2, 3}));
            QCOMPARE(nummern(), (std::vector<int>{2, 3, 1}));
            QCOMPARE(t.stichrunden[0].startnummern, (std::vector<int>{2, 3}));
            QCOMPARE(t.stichrunden[0].ausfaelle[0].startnummer, 2);
            QCOMPARE(meldungVon(v.turniere[1], 1)->startnummer, modus == StartnummernModus::Einheitlich ? 2 : 1);
            // Kette, an deren Ende ein Unbeteiligter steht (Nr. 1 bleibt): niemand rückt nach.
            QCOMPARE(setzeStartnummern(v, t, {{1, 3}, {2, 1}}), std::set<int>());
            QCOMPARE(nummern(), (std::vector<int>{2, 3, 1}));
            // Zwei mit demselben Ziel: einer bekommt es.
            QCOMPARE(setzeStartnummern(v, t, {{1, 9}, {2, 9}}), std::set<int>{1});
            QCOMPARE(nummern(), (std::vector<int>{9, 3, 1}));
        }
    }

    void starternummernUebernehmen()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
        v.starter[0].art = v.starter[1].art = v.starter[2].art = StarterArt::Paar;
        melde(v, v.turniere[0], 1);
        v.turniere[0].meldungen[0].startnummer = 5;
        v.starter[0].globaleNummer = 1; // veraltet
        v.starter[1].globaleNummer = 5; // nicht gemeldet, Nummer inzwischen vergeben
        v.starter[2].globaleNummer = 7; // nicht gemeldet, noch frei
        QVERIFY(!nummernPassenZu(v, StartnummernModus::Einheitlich));
        uebernimmStarternummern(v);
        QCOMPARE(v.starter[0].globaleNummer, 5);
        QCOMPARE(v.starter[1].globaleNummer, 0);
        QCOMPARE(v.starter[2].globaleNummer, 7);
        QVERIFY(nummernPassenZu(v, StartnummernModus::Einheitlich));
    }

    // 1200 Paare, 300 davon in einem WDSF-Turnier; dazu Solisten.
    void startnummernWdsfZuerst()
    {
        Veranstaltung v;
        Turnier dtv, wdsf, solo;
        dtv.id = 1;
        wdsf.id = 2;
        wdsf.turnierform = "WDSF Open";
        solo.id = 3;
        v.turniere = {dtv, wdsf, solo};
        for (int i = 1; i <= 1240; ++i) {
            Starter s;
            s.id = i;
            s.art = i > 1200 ? StarterArt::Einzel : StarterArt::Paar;
            s.partner.wdsfId = "1000" + std::to_string(i); // alle haben eine Kennung: ohne Belang
            v.starter.push_back(s);
            const bool w = i > 900 && i <= 1200;
            melde(v, v.turniere[i > 1200 ? 2 : 0], i);
            if (w)
                melde(v, v.turniere[1], i);
        }
        meldungVon(v.turniere[1], 1200)->status = Meldestatus::Abgemeldet; // tanzt nicht
        QVERIFY(!wdsfNummernHinweis(v, v.turniere[1]).empty());
        v.startnummernWdsfZuerst = true;
        const Nummernvergabe e = vergebeStartnummern(v);
        QVERIFY(e.fehler.empty());
        QCOMPARE(e.kreise.size(), size_t(2));
        QCOMPARE(e.kreise[0].wdsf.anzahl, 299);
        QCOMPARE(e.kreise[0].wdsf.von, 10);
        QCOMPARE(e.kreise[0].wdsf.bis, 308);
        QCOMPARE(e.kreise[0].uebrige.anzahl, 901);
        QCOMPARE(e.kreise[0].uebrige.von, 1000);
        QCOMPARE(e.kreise[0].uebrige.bis, 1900);
        QCOMPARE(e.kreise[1].uebrige.von, 1); // Solisten ohne WDSF-Turnier zählen ab 1
        QCOMPARE(e.kreise[1].uebrige.bis, 40);
        QVERIFY(einheitlichMoeglich(v));
        QCOMPARE(wdsfNummernHinweis(v, v.turniere[1]), std::string());
        QCOMPARE(meldungVon(v.turniere[0], 901)->startnummer, meldungVon(v.turniere[1], 901)->startnummer);
        QCOMPARE(v.starter[900].globaleNummer, 10);
        // Nachmeldungen folgen derselben Teilung.
        for (int id : {2001, 2002}) {
            Starter s;
            s.id = id;
            v.starter.push_back(s);
        }
        QCOMPARE(melde(v, v.turniere[1], 2001).startnummer, 309);
        QCOMPARE(melde(v, v.turniere[0], 2002).startnummer, 1901);
        // Vierstellig und dann noch zum WDSF-Turnier: Nummer bleibt, der Hinweis nennt sie.
        QCOMPARE(melde(v, v.turniere[1], 1).startnummer, 1000);
        QVERIFY(wdsfNummernHinweis(v, v.turniere[1]).find("1000") != std::string::npos);
        // Eingecheckt oder Turnier begonnen: Nummer bleibt, niemand sonst bekommt sie.
        meldungVon(v.turniere[0], 5)->startnummer = 0;
        QVERIFY(setzeStartnummer(v, v.turniere[0], 5, 10 + 700));
        meldungVon(v.turniere[0], 5)->anwesenheit = Anwesenheit::Anwesend;
        const Nummernvergabe f = vergebeStartnummern(v);
        QCOMPARE(f.kreise[0].behalten, 1);
        QCOMPARE(meldungVon(v.turniere[0], 5)->startnummer, 710);
        QVERIFY(einheitlichMoeglich(v));
    }

    // Möglichst dreistellig: ab 100, solange 100 bis 999 für alle reicht.
    void startnummernDreistellig()
    {
        for (StartnummernModus modus : {StartnummernModus::Einheitlich, StartnummernModus::JeTurnier, StartnummernModus::JeTag}) {
            Veranstaltung v = beispiel(modus);
            v.turniere[1].turnierform = "WDSF Open";
            QCOMPARE(melde(v, v.turniere[0], 1).startnummer, 1);
            v.startnummernDreistellig = true; // vorhandene Nummer bleibt, die nächste ist dreistellig
            QCOMPARE(melde(v, v.turniere[0], 2).startnummer, 100);
            const int wdsf = modus == StartnummernModus::JeTurnier ? 100 : 101;
            QCOMPARE(melde(v, v.turniere[1], 3).startnummer, wdsf);
            QVERIFY(vergebeStartnummern(v).fehler.empty());
            QCOMPARE(meldungVon(v.turniere[0], 1)->startnummer, 100);
            QCOMPARE(meldungVon(v.turniere[0], 2)->startnummer, 101);
            QCOMPARE(meldungVon(v.turniere[1], 3)->startnummer, modus == StartnummernModus::JeTurnier ? 100 : 102);
        }
        const auto feld = [](int n, bool wdsf) {
            Veranstaltung v;
            v.startnummernDreistellig = true;
            v.turniere.resize(1);
            v.turniere[0].id = 1;
            if (wdsf)
                v.turniere[0].turnierform = "WDSF Open";
            for (int i = 1; i <= n; ++i) {
                Starter s;
                s.id = i;
                v.starter.push_back(s);
                Meldung m;
                m.starterId = i;
                v.turniere[0].meldungen.push_back(m);
            }
            return v;
        };
        const auto bereich = [](Veranstaltung &v) {
            const Nummernvergabe e = vergebeStartnummern(v);
            const Nummernbereich &b = e.kreise.at(0).wdsf.anzahl > 0 ? e.kreise[0].wdsf : e.kreise[0].uebrige;
            return std::pair(b.von, b.bis);
        };
        Veranstaltung v = feld(900, false);
        QCOMPARE(bereich(v), std::pair(100, 999));
        v = feld(901, false); // passt nicht mehr: wie bisher ab 1
        QCOMPARE(bereich(v), std::pair(1, 901));
        for (bool zuerst : {false, true}) {
            v = feld(900, true);
            v.startnummernWdsfZuerst = zuerst;
            QCOMPARE(bereich(v), std::pair(100, 999));
            // Alles darüber vergeben: Die Nachmeldung zum WDSF-Turnier wird zweistellig.
            Starter s;
            s.id = 2000;
            v.starter.push_back(s);
            QCOMPARE(melde(v, v.turniere[0], 2000).startnummer, 10);
            v = feld(901, true);
            v.startnummernWdsfZuerst = zuerst;
            QCOMPARE(bereich(v), std::pair(10, 910));
        }
        // Eine feste Nummer im Bereich zählt mit: 899 freie für 900 Starter reichen nicht.
        v = feld(901, false);
        v.turniere[0].meldungen[0].startnummer = 500;
        v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(bereich(v), std::pair(1, 901));
        v.turniere[0].meldungen[0].startnummer = 5;
        QCOMPARE(bereich(v), std::pair(100, 999));
        // Übrige neben WDSF-Startern zählen weiter ab ihrer eigenen Vorgabe.
        v = beispiel(StartnummernModus::Einheitlich);
        v.turniere[1].turnierform = "WDSF Open";
        v.startnummernDreistellig = v.startnummernWdsfZuerst = true;
        melde(v, v.turniere[1], 2);
        melde(v, v.turniere[0], 1);
        QVERIFY(vergebeStartnummern(v).fehler.empty());
        QCOMPARE(v.turniere[1].meldungen[0].startnummer, 100);
        QCOMPARE(v.turniere[0].meldungen[0].startnummer, 1000);
    }

    void startnummernZuVieleWdsf()
    {
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        t.turnierform = "WDSF Open";
        v.turniere = {t};
        for (int i = 1; i <= 991; ++i) {
            Starter s;
            s.id = i;
            v.starter.push_back(s);
            Meldung m;
            m.starterId = i;
            m.startnummer = i;
            v.turniere[0].meldungen.push_back(m);
        }
        v.startnummernWdsfZuerst = true;
        QVERIFY(!vergebeStartnummern(v).fehler.empty()); // 990 Nummern für 991 Paare
        QCOMPARE(v.turniere[0].meldungen[990].startnummer, 991); // nichts geändert
        v.turniere[0].meldungen.pop_back();
        v.starter.pop_back();
        QVERIFY(vergebeStartnummern(v).fehler.empty());
        QCOMPARE(v.turniere[0].meldungen[989].startnummer, 999);
    }

    void startnummernVergabeJeTurnier()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
        v.turniere[1].turnierform = "WDSF Open";
        melde(v, v.turniere[0], 2);
        melde(v, v.turniere[0], 1);
        QCOMPARE(melde(v, v.turniere[1], 3).startnummer, 10);
        const Nummernvergabe e = vergebeStartnummern(v);
        QCOMPARE(e.kreise.size(), size_t(2));
        QCOMPARE(meldungVon(v.turniere[0], 1)->startnummer, 1); // Reihenfolge der Starterliste
        QCOMPARE(meldungVon(v.turniere[0], 2)->startnummer, 2);
        QCOMPARE(meldungVon(v.turniere[1], 3)->startnummer, 10);
    }

    // Feste Nummern (eingecheckt, Runde angelegt), die sich im neuen Kreis widersprechen:
    // ablehnen und nichts ändern. S1 ist der Störenfried aus Turnier A.
    void startnummernFesteWidersprueche()
    {
        const auto fall = [](int s2InA, int s3InA, int s2InB, int s3InB, bool rundeInB, StarterArt art3 = StarterArt::Paar) {
            Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
            v.starter[2].art = art3;
            const auto dazu = [&](int turnier, int starter, int nummer) {
                Meldung m;
                m.starterId = starter;
                m.startnummer = nummer;
                m.anwesenheit = Anwesenheit::Anwesend;
                if (nummer > 0)
                    v.turniere[static_cast<size_t>(turnier)].meldungen.push_back(m);
            };
            dazu(0, 2, s2InA);
            dazu(0, 3, s3InA);
            dazu(1, 2, s2InB);
            dazu(1, 3, s3InB);
            if (rundeInB) {
                Runde r;
                r.startnummern = {s2InB, s3InB};
                v.turniere[1].runden.push_back(r);
            }
            return v;
        };
        // a) zwei Nummern, eine stieße im begonnenen Turnier zusammen; b) Lücke; c) vertauscht;
        // d) zwei eingecheckte Paare mit derselben Nummer; e) Paar und Solist im selben Turnier.
        for (Veranstaltung v : {fall(2, 0, 1, 2, true), fall(2, 0, 1, 3, true), fall(2, 1, 1, 2, true), fall(1, 0, 0, 1, false),
                                fall(2, 0, 1, 2, true, StarterArt::Einzel)}) {
            v.startnummernModus = StartnummernModus::Einheitlich;
            Veranstaltung nachher = v;
            const Nummernvergabe e = vergebeStartnummern(nachher);
            QVERIFY(!e.fehler.empty());
            QVERIFY(e.kreise.empty());
            for (size_t t = 0; t < 2; ++t)
                for (size_t i = 0; i < v.turniere[t].meldungen.size(); ++i)
                    QCOMPARE(nachher.turniere[t].meldungen[i].startnummer, v.turniere[t].meldungen[i].startnummer);
        }
        // Paar und Solist in verschiedenen Turnieren: dieselbe feste Nummer ist erlaubt.
        Veranstaltung v = fall(1, 0, 0, 1, false, StarterArt::Einzel);
        v.startnummernModus = StartnummernModus::Einheitlich;
        QCOMPARE(vergebeStartnummern(v).fehler, std::string());
        QCOMPARE(v.turniere[0].meldungen[0].startnummer, 1);
        QCOMPARE(v.turniere[1].meldungen[0].startnummer, 1);
        // Je Turnier bleibt jede feste Nummer, wo sie ist.
        Veranstaltung j = fall(2, 1, 1, 2, true);
        QCOMPARE(vergebeStartnummern(j).fehler, std::string());
        QCOMPARE(j.turniere[1].meldungen[0].startnummer, 1);
        QCOMPARE(j.turniere[1].runden[0].startnummern, (std::vector<int>{1, 2}));
    }

    void startnummernHinweise()
    {
        // Vierstellig und zum WDSF-Turnier nachgemeldet: freie Nummer nennen und umstellen.
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        v.turniere[1].turnierform = "WDSF Open";
        v.startnummernWdsfZuerst = true;
        melde(v, v.turniere[0], 1);
        QVERIFY(setzeStartnummer(v, v.turniere[0], 1, 1500));
        melde(v, v.turniere[1], 2);
        melde(v, v.turniere[1], 1);
        QVERIFY(wdsfNummerUnzulaessig(v, v.turniere[1], 1));
        QVERIFY(!wdsfNummerUnzulaessig(v, v.turniere[1], 2));
        QVERIFY(!wdsfNummerUnzulaessig(v, v.turniere[0], 1)); // im DTV-Turnier in Ordnung
        const int frei = freieWdsfNummer(v, v.turniere[1], 1);
        QCOMPARE(frei, 11);
        QVERIFY(wdsfNummernHinweis(v, v.turniere[1]).find("Nächste freie Nummer: 11.") != std::string::npos);
        QVERIFY(setzeStartnummer(v, v.turniere[1], 1, frei));
        QCOMPARE(meldungVon(v.turniere[0], 1)->startnummer, 11);
        QCOMPARE(wdsfNummernHinweis(v, v.turniere[1]), std::string());

        // Einstellige Nummern: in einem von der WDSF übernommenen Turnier gelten sie.
        QVERIFY(setzeStartnummer(v, v.turniere[1], 1, 5));
        QVERIFY(wdsfNummerUnzulaessig(v, v.turniere[1], 1));
        v.turniere[1].wdsfNummer = "61234";
        QVERIFY(!wdsfNummerUnzulaessig(v, v.turniere[1], 1));

        // Auf einen anderen Tag verlegt: beide Turniere nennen die Nummern.
        Veranstaltung t = beispiel(StartnummernModus::JeTag);
        t.turniere[0].datum = "2027-05-01";
        t.turniere[1].datum = "2027-05-02";
        melde(t, t.turniere[0], 1);
        melde(t, t.turniere[1], 2);
        QCOMPARE(nummernkonfliktHinweis(t, t.turniere[1]), std::string());
        t.turniere[1].datum = "2027-05-01";
        QVERIFY(nummernkonfliktHinweis(t, t.turniere[0]).find("Nr. 1 tragen ") != std::string::npos);
        QVERIFY(!nummernkonfliktHinweis(t, t.turniere[1]).empty());
        // Beide Turniere nennen denselben Fall mit demselben Wortlaut.
        QCOMPARE(nummernkonfliktHinweis(t, t.turniere[0]), nummernkonfliktHinweis(t, t.turniere[1]));
        t.starter[1].art = StarterArt::Einzel; // anderer Nummernkreis
        QCOMPARE(nummernkonfliktHinweis(t, t.turniere[1]), std::string());
    }

    // Eine neue Nummer nimmt alles mit, was in der Runde an der alten hängt.
    void startnummerZiehtWertungenNach()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
        Turnier &t = v.turniere[0];
        melde(v, t, 1);
        Runde r;
        r.startnummern = {1};
        r.ajs.wertungen.push_back({0, 1, 11, 850, -1});
        r.ajs.abzuege.push_back({0, 1, 500, "Requisite"});
        r.schrittvermerke.push_back({1, true});
        r.ausfaelle.push_back({1});
        t.runden.push_back(r);
        QVERIFY(nummerStehtFest(v, t, 1));
        QVERIFY(setzeStartnummer(v, t, 1, 55));
        const Runde &n = t.runden[0];
        QCOMPARE(n.startnummern[0], 55);
        QCOMPARE(n.ajs.wertungen[0].startnummer, 55);
        QCOMPARE(n.ajs.abzuege[0].startnummer, 55);
        QCOMPARE(n.schrittvermerke[0].startnummer, 55);
        QCOMPARE(n.ausfaelle[0].startnummer, 55);
        // Abgemeldet: Wer die Nummer danach bekommt, erbt nichts.
        entferneMeldung(t, 1);
        QVERIFY(n.ajs.wertungen.empty() && n.ajs.abzuege.empty() && n.schrittvermerke.empty() && n.ausfaelle.empty());
    }

    void meldungEntfernen()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
        Turnier &t = v.turniere[0];
        melde(v, t, 1);
        melde(v, t, 2);
        Runde r;
        r.startnummern = {1, 2};
        t.wertungsrichterIds = {11};
        t.runden.push_back(r);
        normalisiere(t);
        t.runden[0].wertungen[0][1][0] = 1;
        entferneMeldung(t, 1);
        QCOMPARE(t.meldungen.size(), size_t(1));
        QCOMPARE(t.runden[0].startnummern, std::vector<int>{2});
        QCOMPARE(t.runden[0].wertungen[0].size(), size_t(1));
        QCOMPARE(t.runden[0].wertungen[0][0][0], 1);
    }

    void einheitlichPruefen()
    {
        Veranstaltung v = beispiel(StartnummernModus::JeTurnier);
        melde(v, v.turniere[0], 1); // Nr. 1
        melde(v, v.turniere[1], 1); // Nr. 1
        QVERIFY(einheitlichMoeglich(v));
        melde(v, v.turniere[1], 2); // Nr. 2
        melde(v, v.turniere[0], 2); // Nr. 2
        QVERIFY(einheitlichMoeglich(v));
        melde(v, v.turniere[1], 3); // Nr. 3 in Turnier 2
        setzeStartnummer(v, v.turniere[1], 1, 5); // Starter 1: 1 und 5
        QVERIFY(!einheitlichMoeglich(v));
        setzeStartnummer(v, v.turniere[1], 1, 1);
        QVERIFY(einheitlichMoeglich(v));
        Turnier &a = v.turniere[0];
        meldungVon(a, 2)->startnummer = 3; // Nr. 3 bei Starter 2 und 3
        QVERIFY(!einheitlichMoeglich(v));
    }

    void ausListenLoeschen()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        melde(v, v.turniere[0], 1);
        melde(v, v.turniere[1], 1);
        melde(v, v.turniere[1], 2);
        entferneStarter(v, 1);
        QCOMPARE(v.starter.size(), size_t(2));
        QVERIFY(v.turniere[0].meldungen.empty());
        QCOMPARE(v.turniere[1].meldungen.size(), size_t(1));

        Funktionaer f;
        f.id = 4;
        v.funktionaere.push_back(f);
        v.turniere[0].rollen.turnierleiterId = 4;
        v.turniere[1].rollen.beisitzerIds = {4};
        v.turniere[1].rollen.protokollIds = {3, 4};
        v.turniere[1].rollen.musikIds = {4};
        entferneFunktionaer(v, 4);
        QCOMPARE(v.turniere[0].rollen.turnierleiterId, 0);
        QVERIFY(v.turniere[1].rollen.beisitzerIds.empty());
        QCOMPARE(v.turniere[1].rollen.protokollIds, std::vector<int>{3});
        QVERIFY(v.turniere[1].rollen.musikIds.empty());
        QVERIFY(v.funktionaere.empty());

        Flaeche fl;
        fl.id = 2;
        v.flaechen.push_back(fl);
        v.turniere[1].flaecheId = 2;
        QVERIFY(findeFlaeche(v, 2));
        entferneFlaeche(v, 2);
        QCOMPARE(v.turniere[1].flaecheId, 0);
        QVERIFY(v.flaechen.empty());
    }

    void startetNur()
    {
        Meldung m;
        QVERIFY(startet(m));
        m.anwesenheit = Anwesenheit::Anwesend;
        QVERIFY(startet(m));
        m.anwesenheit = Anwesenheit::FehltEntschuldigt;
        QVERIFY(!startet(m));
        m.anwesenheit = Anwesenheit::Offen;
        m.status = Meldestatus::Abgemeldet;
        QVERIFY(!startet(m));
    }

    void kennungen()
    {
        QCOMPARE(wrKennung(0), std::string("A"));
        QCOMPARE(wrKennung(25), std::string("Z"));
        QCOMPARE(wrKennung(26), std::string("AA"));
        QCOMPARE(wrKennung(27), std::string("AB"));
        QCOMPARE(wrKennung(52), std::string("BA"));
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        vergebeKennungen(v);
        QCOMPARE(v.wertungsrichter[0].kennung, std::string("A"));
        QCOMPARE(v.wertungsrichter[2].kennung, std::string("C"));
    }

    void wertungsrichterUmstellen()
    {
        Turnier t;
        t.taenze = {"LW", "TG"};
        t.wertungsrichterIds = {11, 12, 13};
        Runde r;
        r.startnummern = {1, 2};
        t.runden.push_back(r);
        normalisiere(t);
        // Wertungen: Spalte = WR-ID / 10 zur Wiedererkennung
        for (auto &tanz : t.runden[0].wertungen)
            for (auto &zeile : tanz)
                zeile = {11, 12, 13};
        // Die gewertete Runde behält Gericht und Spalten, eine leere folgt dem Turnier.
        t.runden.push_back(r);
        normalisiere(t);
        setzeWertungsrichter(t, {13, 14});
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{11, 12, 13}));
        QCOMPARE(t.runden[0].wertungen[1][0], (std::vector<int>{11, 12, 13}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{13, 14}));
        QCOMPARE(t.runden[1].wertungen[1][0], (std::vector<int>{0, 0}));
        // Ein gewerteter Tanz fällt nicht weg (Prüfrunde 2026-12-31, BC-01); anders gereiht wandern die Wertungen mit.
        QVERIFY(!setzeTaenze(t, {"TG"}));
        QCOMPARE(t.taenze, (std::vector<std::string>{"LW", "TG"}));
        t.runden[0].wertungen[1][1] = {21, 22, 23};
        QVERIFY(setzeTaenze(t, {"TG", "LW"}));
        QCOMPARE(t.runden[0].wertungen.size(), size_t(2));
        QCOMPARE(t.runden[0].wertungen[0][1], (std::vector<int>{21, 22, 23}));
        QCOMPARE(t.runden[0].wertungen[1][1], (std::vector<int>{11, 12, 13}));
    }

    // Prüfrunde 2026-12-31, BC-01: Ein Klick auf der Turnierseite löschte die Wertungen eines Tanzes ohne Rückfrage.
    void taenzeNachDerWertungFest()
    {
        const auto neu = [](Turnier &t) {
            t = {};
            t.taenze = {"LW", "TG", "QU"};
            t.wertungsrichterIds = {11, 12, 13};
            Runde r;
            r.startnummern = {1, 2};
            t.runden.push_back(r);
            normalisiere(t);
        };
        const auto fest = [](const Turnier &t, const std::vector<std::string> &taenze) {
            Turnier k = t;
            const bool gesperrt = !taenzeGesperrt(t, taenze).empty();
            return !setzeTaenze(k, taenze) == gesperrt && gesperrt && k.taenze == t.taenze
                   && k.runden[0].wertungen == t.runden[0].wertungen;
        };
        const std::vector<std::string> weniger = {"LW", "TG"}, umgestellt = {"QU", "TG", "LW"}, mehr = {"LW", "TG", "QU", "SF"};
        Turnier t;
        neu(t);
        QVERIFY(!turnierGewertet(t));
        QVERIFY(taenzeGesperrt(t, weniger).empty() && taenzeGesperrt(t, umgestellt).empty()); // angelegt, nichts gewertet
        t.runden[0].wertungen[2][0][1] = 1;
        QVERIFY(turnierGewertet(t));
        QVERIFY(fest(t, weniger));
        QVERIFY(taenzeGesperrt(t, umgestellt).empty() && taenzeGesperrt(t, mehr).empty()); // dabei geht nichts verloren
        QVERIFY(taenzeGesperrt(t, {"LW", "QU"}).empty());                                    // Tango ist noch leer
        t.runden[0].taenze = t.taenze; // eigene Tänze der Runde bleiben, wie sie sind
        QVERIFY(taenzeGesperrt(t, weniger).empty());

        neu(t); // Zettel abgeschlossen: Ein Tanz mehr ließe sie als unvollständig gelten
        t.runden[0].wertungen[0][0][0] = 1;
        t.runden[0].erfassteZettel = {11};
        QVERIFY(fest(t, weniger) && fest(t, mehr) && fest(t, umgestellt));

        neu(t); // Absolute Wertung steht unter der Nummer des Tanzes
        setzeAjsWertung(t.runden[0].ajs, 0, 1, 11, 800);
        QVERIFY(fest(t, umgestellt) && fest(t, {"TG", "QU"}));

        neu(t);
        t.runden[0].kreuzsummen = {3, 2};
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        QVERIFY(fest(t, weniger));
    }

    // Prüfrunde 2026-12-31, BC-02 und BC-03: Ein abgeschlossenes Turnier ließ sich von außerhalb des Turnierfensters ändern.
    void abgeschlossenesTurnierGesperrt()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        Turnier &t = v.turniere[0];
        t.taenze = {"LW"};
        const int starter = 1;
        for (Turnier &x : v.turniere) {
            Meldung m;
            m.starterId = starter;
            m.startnummer = 101;
            x.meldungen.push_back(m);
        }
        const std::size_t paare = t.meldungen.size();
        QVERIFY(aenderungGesperrt(v, t).empty());
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(!aenderungGesperrt(v, t).empty());
        const Veranstaltung vorher = v;
        QVERIFY(!meldeAb(v, t, starter));
        QVERIFY(!entferneStarter(v, starter));
        QCOMPARE(t.meldungen.size(), vorher.turniere[0].meldungen.size());
        QCOMPARE(v.turniere[1].meldungen.size(), vorher.turniere[1].meldungen.size());
        QCOMPARE(v.starter.size(), vorher.starter.size());
        // Kombiniert zählt der Abschluss des führenden Turniers.
        QVERIFY(v.turniere.size() > 1);
        Turnier &partner = v.turniere[1];
        QVERIFY(aenderungGesperrt(v, partner).empty());
        t.kombination.mitTurnierIds = {partner.id};
        QVERIFY(!aenderungGesperrt(v, partner).empty());
        // Wieder geöffnet geht es wie bisher.
        t.kombination.mitTurnierIds.clear();
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(meldeAb(v, t, starter));
        QCOMPARE(t.meldungen.size(), paare - 1);
        QVERIFY(entferneStarter(v, starter));
    }

    // Prüfrunde 2026-12-31, R2-BC-1: Aus einer begonnenen Runde nimmt nur noch „Ausfall / Disqualifikation“ ein Paar.
    void paarAusBegonnenerRundeNichtHerausnehmen()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        Turnier &t = v.turniere[0];
        t.taenze = {"LW"};
        t.wertungsrichterIds = {11};
        for (int id : {1, 2, 3})
            melde(v, t, id);
        const auto nr = [&t](int id) { return meldungVon(t, id)->startnummer; };
        Runde vor, end;
        vor.art = Rundenart::Vorrunde;
        vor.zuQualifizieren = 2;
        vor.startnummern = {nr(1), nr(2), nr(3)};
        end.art = Rundenart::Endrunde;
        end.startnummern = {nr(1), nr(2)};
        t.runden = {vor};
        normalisiere(t);
        const Veranstaltung angelegt = v;
        // Nur angelegt: Der Irrtum lässt sich berichtigen.
        QCOMPARE(teilnahmeGesperrt(v, t, 3), std::string());
        QVERIFY(meldeAb(v, t, 3));
        QCOMPARE(t.runden[0].startnummern.size(), size_t(2));

        // Gestartet, noch ohne Wertung.
        v = angelegt;
        t.runden[0].istzeiten = {{"2026-12-19T10:00:00", {}, false}};
        QVERIFY(!meldeAb(v, t, 3));
        // Gewertet: Paar, Kreuze und die der anderen bleiben, auch beim Löschen des Starters.
        v = angelegt;
        t.runden[0].wertungen[0][2][0] = 1;
        const auto wertungen = t.runden[0].wertungen;
        QVERIFY(teilnahmeGesperrt(v, t, 3).find("Ausfall / Disqualifikation") != std::string::npos);
        QVERIFY(teilnahmeGesperrt(v, t, 3).find("im Schritt „Wertungen erfassen“") != std::string::npos); // das Menü gibt es nur dort
        QVERIFY(!meldeAb(v, t, 3));
        QVERIFY(!entferneStarter(v, 3));
        QCOMPARE(t.meldungen.size(), size_t(3));
        QVERIFY(t.runden[0].wertungen == wertungen);
        QCOMPARE(v.starter.size(), size_t(3));
        // Ausgeschieden und nicht in der Folgerunde: getanzt hat es trotzdem. Das andere Turnier bleibt frei.
        t.runden.push_back(end);
        normalisiere(t);
        QCOMPARE(begonneneRundeMit(t, 3), 0);
        QCOMPARE(begonneneRundeMit(t, 1), 0);
        t.runden[1].wertungen[0][0][0] = 1;
        QCOMPARE(begonneneRundeMit(t, 1), 1);
        QCOMPARE(teilnahmeGesperrt(v, v.turniere[1], 3), std::string());
    }

    // Verein oder Name eines eingesetzten Wertungsrichters geändert: Vermerk in jedem begonnenen Turnier.
    void angabenDerWertungsrichterVermerkt()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        Turnier &t = v.turniere[0];
        t.taenze = {"LW"};
        t.wertungsrichterIds = {11, 12};
        t.runden.clear();
        t.ablauf = {};
        Wertungsrichter alt = *findeWertungsrichter(v, 11);
        alt.kennung = "A";
        alt.name = "Anna Ahorn";
        alt.verein = {};
        alt.verein.name = "TSC Alt";
        Wertungsrichter neu = alt;
        neu.verein.name = "TSC Neu";
        vermerkeWertungsrichterangaben(v, alt, neu, "2027-03-01T20:00:00");
        QVERIFY(t.ablauf.vermerke.empty()); // noch nicht begonnen
        Runde r;
        r.startnummern = {1, 2};
        t.runden = {r};
        t.ablauf.schritt = Ablaufschritt::Wertung;
        normalisiere(t);
        vermerkeWertungsrichterangaben(v, alt, alt, "2027-03-01T20:00:00");
        QVERIFY(t.ablauf.vermerke.empty()); // unverändert
        vermerkeWertungsrichterangaben(v, alt, neu, "2027-03-01T20:00:00");
        QCOMPARE(t.ablauf.vermerke.size(), size_t(1));
        QCOMPARE(t.ablauf.vermerke[0].text, std::string("Verein des Wertungsrichters A Anna Ahorn geändert: TSC Alt → TSC Neu"));
        neu.name = "Anna Birke";
        neu.id = 13; // nicht eingesetzt
        vermerkeWertungsrichterangaben(v, alt, neu, "2027-03-01T20:00:00");
        QCOMPARE(t.ablauf.vermerke.size(), size_t(1));
        t.runden[0].wertungsrichterIds = {13, 12}; // nur noch in einer früheren Runde
        vermerkeWertungsrichterangaben(v, alt, neu, "2027-03-01T20:00:00");
        QCOMPARE(t.ablauf.vermerke.size(), size_t(3));
        QCOMPARE(t.ablauf.vermerke[1].text, std::string("Name des Wertungsrichters A geändert: Anna Ahorn → Anna Birke"));
        Wertungsrichter kennung = neu;
        kennung.kennung = "K";
        vermerkeWertungsrichterangaben(v, neu, kennung, "2027-03-01T20:00:00");
        QCOMPARE(t.ablauf.vermerke.size(), size_t(4));
        QCOMPARE(t.ablauf.vermerke[3].text, std::string("Kennung des Wertungsrichters Anna Birke geändert: A → K"));
    }

    // Ankreuzen in den Turnierdaten: frei, bis in einer Runde etwas erfasst ist, danach abgelehnt.
    void zuteilungNachErsterWertungGesperrt()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        Turnier &t = v.turniere[0];
        t.taenze = {"LW"};
        t.wertungsrichterIds = {11, 12};
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.startnummern = {1, 2};
        t.runden = {r, r};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        normalisiere(t);
        QVERIFY(turnierHatBegonnen(t));
        // Falsch zugeteilt, noch nichts erfasst: berichtigen geht.
        QVERIFY(!wertungsgerichtGesperrt(t));
        QVERIFY(aendereZuteilung(t, {11, 13}));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{11, 13}));
        QVERIFY(!wertungsrichterHatGewertet(v, 13));
        // Jede Art der Erfassung sperrt.
        const Turnier leer = t;
        auto gesperrt = [&](auto erfasse) {
            t = leer;
            erfasse(t.runden[0]);
            const auto wertungen = t.runden[0].wertungen;
            const bool abgelehnt = wertungsgerichtGesperrt(t) && !aendereZuteilung(t, {11}) && !aendereZuteilung(t, {11, 12, 13})
                                   && aendereZuteilung(t, {11, 13}); // unverändert ist erlaubt
            const bool bleibt = !entferneWertungsrichter(v, 13) && v.wertungsrichter.size() == 3;
            t.ablauf.schritt = Ablaufschritt::Checkin; // auch nach „Zurück“
            const bool begonnen = turnierHatBegonnen(t) && gerichtswechselAbRunde(t) == 1;
            setzeWertungsrichter(t, {12});
            return abgelehnt && bleibt && begonnen && t.runden[0].wertungen == wertungen
                   && effektiveWertungsrichter(t, t.runden[0]) == std::vector<int>{11, 13}
                   && effektiveWertungsrichter(t, t.runden[1]) == std::vector<int>{12};
        };
        QVERIFY(gesperrt([](Runde &x) { x.wertungen[0][1][1] = 1; }));
        QVERIFY(gesperrt([](Runde &x) { x.erfassteZettel = {11}; }));
        QVERIFY(gesperrt([](Runde &x) { x.kreuzsummen = {-1, 0}; }));
        QVERIFY(gesperrt([](Runde &x) { x.lifts.push_back({1, "LW", 11}); }));
        QVERIFY(gesperrt([](Runde &x) { x.beendet = "2027-03-01T20:00:00"; }));
        // Kreuzsummenrunde ohne Eintrag ist noch leer.
        t = leer;
        t.runden[0].kreuzsummen = {-1, -1};
        QVERIFY(!wertungsgerichtGesperrt(t));
        QVERIFY(!entferneWertungsrichter(v, 13)); // gehört zum Gericht des laufenden Turniers
        QVERIFY(aendereZuteilung(t, {11}));
        QVERIFY(entferneWertungsrichter(v, 13));
        QCOMPARE(t.wertungsrichterIds, std::vector<int>{11});
    }

    void zuteilungKopieren()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        v.turniere[0].wertungsrichterIds = {11, 13};
        kopiereWertungsrichter(v, 0, {1});
        QCOMPARE(v.turniere[1].wertungsrichterIds, (std::vector<int>{11, 13}));
        entferneWertungsrichter(v, 11);
        QCOMPARE(v.turniere[0].wertungsrichterIds, std::vector<int>{13});
        QCOMPARE(v.turniere[1].wertungsrichterIds, std::vector<int>{13});
        QCOMPARE(v.wertungsrichter.size(), size_t(2));
    }

    void normalisierenUndLeer()
    {
        Turnier t;
        t.taenze = {"LW"};
        t.wertungsrichterIds = {1, 2, 3};
        Runde r;
        r.startnummern = {5, 6};
        r.wertungsrichterIds = {1, 2};
        t.runden.push_back(r);
        QVERIFY(ohneWertungen(t.runden[0]));
        normalisiere(t);
        QCOMPARE(t.runden[0].wertungen[0][1].size(), size_t(2)); // eigene WR der Runde
        QVERIFY(ohneWertungen(t.runden[0]));
        t.runden[0].wertungen[0][0][0] = 1;
        QVERIFY(!ohneWertungen(t.runden[0]));
    }

    void turnierDuplizieren()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        v.turniere[0].titel = "Hgr D";
        melde(v, v.turniere[0], 1).anwesenheit = Anwesenheit::Anwesend;
        melde(v, v.turniere[0], 2);
        v.turniere[0].wertungsrichterIds = {11, 12};
        Runde r;
        r.startnummern = {1, 2};
        v.turniere[0].runden.push_back(r);

        QCOMPARE(dupliziereTurnier(v, 0, true), 1);
        QCOMPARE(v.turniere.size(), size_t(3));
        const Turnier &k = v.turniere[1];
        QCOMPARE(k.id, 3);
        QCOMPARE(k.titel, std::string("Hgr D (Kopie)"));
        QVERIFY(k.runden.empty());
        QCOMPARE(k.meldungen.size(), size_t(2));
        QCOMPARE(k.meldungen[0].startnummer, v.turniere[0].meldungen[0].startnummer);
        QCOMPARE(k.meldungen[0].anwesenheit, Anwesenheit::Offen);
        QCOMPARE(k.wertungsrichterIds, (std::vector<int>{11, 12}));
        QCOMPARE(v.turniere[2].id, 2); // altes zweites Turnier rückt nach hinten

        QCOMPARE(dupliziereTurnier(v, 0, false), 1);
        QVERIFY(v.turniere[1].meldungen.empty());
        QCOMPARE(dupliziereTurnier(v, 9, false), -1);

        // Turnier aus der ESV: Die Kopie darf nicht unter derselben Turniernummer hochgeladen werden.
        v.turniere[0].ausEsv = v.turniere[0].esvNachmeldung = v.turniere[0].meldungen[0].ausEsv = true;
        v.turniere[0].turnierNummer = "9001";
        v.turniere[0].esvWettbewerbsart = "SoloMaennlich"; // Kennung der ESV gehört zu deren Turnier
        QCOMPARE(dupliziereTurnier(v, 0, true), 1);
        QVERIFY(v.turniere[1].esvWettbewerbsart.empty());
        QVERIFY(v.turniere[0].ausEsv && !v.turniere[1].ausEsv && !v.turniere[1].esvNachmeldung && !v.turniere[1].meldungen[0].ausEsv);
        QVERIFY(v.turniere[1].turnierNummer.empty());
    }

    void turniereOrdnen()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        Turnier c;
        c.id = 3;
        v.turniere.push_back(c);
        QCOMPARE(verschiebeTurnier(v, 0, 1), 1);
        QCOMPARE(v.turniere[0].id, 2);
        QCOMPARE(v.turniere[1].id, 1);
        QCOMPARE(verschiebeTurnier(v, 0, -1), 0); // geht nicht
        QCOMPARE(verschiebeTurnier(v, 2, 5), 2);

        v.turniere[0].datum = "2026-12-20"; // id 2
        v.turniere[1].datum = "2026-12-19"; // id 1
        v.turniere[1].uhrzeit = "14:00";
        v.turniere[2].datum = "";           // id 3, ohne Datum
        Turnier d;
        d.id = 4;
        d.datum = "2026-12-19";
        d.uhrzeit = "10:00";
        v.turniere.push_back(d);
        sortiereTurniereNachBeginn(v);
        QCOMPARE(v.turniere[0].id, 4);
        QCOMPARE(v.turniere[1].id, 1);
        QCOMPARE(v.turniere[2].id, 2);
        QCOMPARE(v.turniere[3].id, 3);

        entferneTurnier(v, 0);
        QCOMPARE(v.turniere.size(), size_t(3));
        QCOMPARE(v.turniere[0].id, 1);
    }

    void zustandUndKurzstand()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        Turnier &t = v.turniere[0];
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::NichtBegonnen);
        QCOMPARE(turnierstand(t).kurz, std::string());
        melde(v, t, 1).anwesenheit = Anwesenheit::Anwesend;
        melde(v, t, 2);
        melde(v, t, 3).status = Meldestatus::Abgemeldet;
        QCOMPARE(turnierstand(t).kurz, std::string("1 von 2 anw."));

        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.startnummern = {1, 2, 3};
        t.runden.push_back(vr);
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Laeuft);
        QCOMPARE(turnierstand(t).kurz, std::string("VR: 3"));
        Runde zr = vr;
        zr.art = Rundenart::Zwischenrunde;
        t.runden.push_back(zr);
        t.runden.push_back(zr);
        QCOMPARE(turnierstand(t).kurz, std::string("2. ZwR: 3"));
        t.runden[1].startnummern = {2, 3}; // Hoffnungsrunde: 1 geht an ihr vorbei
        t.runden[2].startnummern = {1, 2};
        QCOMPARE(turnierstand(t).kurz, std::string("1. ZwR: 2"));
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {1, 2};
        t.runden.push_back(er);
        normalisiere(t);
        QCOMPARE(turnierstand(t).kurz, std::string("ER: 2"));
        for (auto &tanz : t.runden.back().wertungen)
            for (size_t s = 0; s < tanz.size(); ++s)
                for (int &w : tanz[s])
                    w = static_cast<int>(s) + 1;
        QVERIFY(t.wertungsrichterIds.empty()); // ohne WR keine Wertung: läuft weiter
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Laeuft);
        t.wertungsrichterIds = {11, 12, 13};
        normalisiere(t);
        for (auto &tanz : t.runden.back().wertungen)
            for (size_t s = 0; s < tanz.size(); ++s)
                for (int &w : tanz[s])
                    w = static_cast<int>(s) + 1;
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Abgeschlossen);

        // Geführter Ablauf: Mit dem Endergebnis zeigen die Listen „abgeschlossen“,
        // die Folgen (Digis, Saalmonitor, ESV) warten auf das Turnierende.
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        QCOMPARE(turnierstand(t).zustand, Turnierzustand::Laeuft);
        QVERIFY(endergebnisSteht(t));
        t.ablauf.schritt = Ablaufschritt::Wertung; // noch in der Erfassung: nicht „fertig“
        QCOMPARE(anzeigestand(t).zustand, Turnierzustand::Laeuft);
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        QCOMPARE(anzeigestand(t).zustand, Turnierzustand::Abgeschlossen);
        QCOMPARE(anzeigestand(t).kurz, std::string("Turnierende offen"));
        QCOMPARE(standText(anzeigestand(t)), "fertig");
        QCOMPARE(standText(turnierstand(t)), "läuft");
        QCOMPARE(zustandImAblauf(v, t), Turnierzustand::Abgeschlossen);
        // Unterlagen: ab dem Schritt Turnierende ist es das Endergebnis, vorher ein Zwischenstand.
        t.ablauf.schritt = Ablaufschritt::Wertung;
        QVERIFY(!endergebnisFuerUnterlagen(t));
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        QVERIFY(endergebnisFuerUnterlagen(t));
        // R2-UX-4: Die Übersicht zählt es nicht als erledigt, sondern nennt das offene Turnierende.
        {
            Veranstaltung allein;
            allein.turniere = {t};
            QCOMPARE(berechneUebersicht(allein).erledigt, 0);
            QCOMPARE(berechneUebersicht(allein).gesamt(), 1);
        }
        const int index = static_cast<int>(&t - v.turniere.data());
        QCOMPARE(berechneUebersicht(v).ohneTurnierende, (std::vector<int>{index}));
        // Mitgeführt in einer Kombination: Stand des führenden.
        Veranstaltung komb;
        komb.turniere = {t, Turnier{}};
        komb.turniere[0].id = 1;
        komb.turniere[1].id = 2;
        komb.turniere[0].kombination.mitTurnierIds = {2};
        QCOMPARE(standText(anzeigestand(komb, komb.turniere[1])), "fertig");
        QCOMPARE(anzeigestand(komb, komb.turniere[1]).kurz, std::string("kombiniert"));
        QCOMPARE(berechneUebersicht(komb).ohneTurnierende, (std::vector<int>{0}));
        komb.turniere[1].ablauf.zustand = Ablaufzustand::Ausgefallen; // für sich ausgefallen: bleibt so
        QCOMPARE(anzeigestand(komb, komb.turniere[1]).zustand, Turnierzustand::Ausgefallen);
        QCOMPARE(zustandImAblauf(komb, komb.turniere[1]), Turnierzustand::Ausgefallen);
        // Gleichstand um Platz 1 ohne Stichrunde: fertig, der Gleichstand wird genannt.
        Turnier gleich = t;
        const size_t tanzzahl = gleich.runden.back().wertungen.size();
        if (tanzzahl % 2 == 0) {
            for (size_t k = 0; k < tanzzahl; k += 2)
                for (auto &zeile : gleich.runden.back().wertungen[k])
                    for (int &platz : zeile)
                        platz = 3 - platz;
            QCOMPARE(standText(anzeigestand(gleich)), "fertig");
            QCOMPARE(anzeigestand(gleich).kurz, std::string("Platz 1 geteilt"));
        }
        // Eine Wertung fehlt oder ein Platz ist doppelt vergeben: kein Ergebnis, das Turnier läuft.
        int &w = t.runden.back().wertungen[0][0][0];
        for (int falsch : {0, 2}) {
            w = falsch;
            QCOMPARE(anzeigestand(t).zustand, Turnierzustand::Laeuft);
            QCOMPARE(anzeigestand(t).kurz, std::string("ER: 2"));
        }
        w = 1;
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(anzeigestand(t).zustand, Turnierzustand::Abgeschlossen);
        QCOMPARE(anzeigestand(t).kurz, std::string());
        QCOMPARE(standText(anzeigestand(t)), "abgeschlossen");
        QVERIFY(berechneUebersicht(v).ohneTurnierende.empty());
        t.ablauf.zustand = Ablaufzustand::Ausgefallen;
        QCOMPARE(anzeigestand(t).zustand, Turnierzustand::Ausgefallen);
    }

    void nachTagen()
    {
        Veranstaltung v;
        auto neu = [&](const char *datum, const char *zeit) {
            Turnier t;
            t.id = static_cast<int>(v.turniere.size()) + 1;
            t.datum = datum;
            t.uhrzeit = zeit;
            v.turniere.push_back(t);
        };
        neu("2026-12-20", "10:00"); // 0
        neu("2026-12-19", "14:00"); // 1
        neu("", "");                // 2
        neu("2026-12-19", "09:00"); // 3
        neu("2026-12-20", "09:30"); // 4
        const auto tage = turniereNachTagen(v);
        QCOMPARE(tage.size(), size_t(3));
        QCOMPARE(tage[0].first, std::string("2026-12-19"));
        QCOMPARE(tage[0].second, (std::vector<int>{3, 1}));
        QCOMPARE(tage[1].second, (std::vector<int>{4, 0}));
        QCOMPARE(tage[2].first, std::string());
        QCOMPARE(tage[2].second, (std::vector<int>{2}));
    }

    // Ohne Uhrzeit war der Vergleich widersprüchlich, Mac und Linux ordneten dieselben Turniere verschieden.
    void turnierOhneUhrzeitHaeltDieFolge()
    {
        Veranstaltung v;
        for (const char *zeit : {"10:00", "", "09:00", "08:00"}) {
            Turnier t;
            t.id = static_cast<int>(v.turniere.size()) + 1;
            t.datum = "2026-12-20";
            t.uhrzeit = zeit;
            v.turniere.push_back(t);
        }
        const auto tage = turniereNachTagen(v);
        QCOMPARE(tage.size(), size_t(1));
        QCOMPARE(tage[0].second, (std::vector<int>{0, 1, 3, 2}));
    }

    void uebersichtZahlen()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        v.flaechen.push_back({1, "A", "", 0, 0, ""});
        v.flaechen.push_back({2, "B", "", 0, 0, ""});
        v.turniere.resize(2);
        for (Turnier &t : v.turniere) {
            t.runden.clear();
            t.ablauf = {};
            t.datum = "2026-12-19";
            t.uhrzeit = "10:00";
            t.flaecheId = 1;
        }
        v.turniere[1].uhrzeit = "11:00";
        v.turniere[1].flaecheId = 77; // gibt es nicht
        v.turniere[0].wertungsrichterIds = {11, 12, 13};
        v.turniere[1].wertungsrichterIds.clear();
        for (int id : {1, 2, 3})
            melde(v, v.turniere[0], id);
        melde(v, v.turniere[1], 1);
        const int m0 = static_cast<int>(v.turniere[0].meldungen.size()), m1 = static_cast<int>(v.turniere[1].meldungen.size());
        QVERIFY(m0 > 1);
        Uebersicht u = berechneUebersicht(v);
        QCOMPARE(u.starts, m0 + m1);
        QCOMPARE(u.mitFlaeche.fertig, 1);
        QCOMPARE(u.mitFlaeche.fehlt, (std::vector<int>{1}));
        QCOMPARE(u.mitUhrzeit.fertig, 2);
        QCOMPARE(u.mitUhrzeit.gesamt, 2);
        QCOMPARE(u.mitWertungsgericht.fertig, 1);
        QVERIFY(!u.zeitplanBekannt);
        QCOMPARE(u.jeFlaeche.size(), size_t(2)); // A und „ohne Fläche“
        QCOMPARE(berechneUebersicht(v, {"", 1}).turniere, (std::vector<int>{0}));
        QCOMPARE(berechneUebersicht(v, {"", 0}).turniere, (std::vector<int>{1}));
        QVERIFY(berechneUebersicht(v, {"2026-12-20", -1}).turniere.empty());

        // Abgemeldete zählen nicht, Anwesende als eingecheckt; Beginn 12 min später.
        v.turniere[0].meldungen[0].status = Meldestatus::Abgemeldet;
        v.turniere[0].meldungen[1].anwesenheit = Anwesenheit::Anwesend;
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[0].ablauf.beginn = "2026-12-19T10:12:30";
        u = berechneUebersicht(v);
        QCOMPARE(u.eingecheckt.fertig, 1);
        QCOMPARE(u.eingecheckt.gesamt, m0 + m1 - 1);
        QVERIFY(!u.zeitplanBekannt); // „Turnier beginnen“ steht vor dem Check-in
        QCOMPARE(berechneUebersicht(v, {}, "2026-12-19T10:20").faelligesTurnier, 0);
        v.turniere[0].runden.push_back({});
        u = berechneUebersicht(v);
        QCOMPARE(u.laufende, (std::vector<int>{0}));
        QCOMPARE(u.naechste, (std::vector<int>{1}));
        QVERIFY(u.zeitplanBekannt);
        QCOMPARE(u.verspaetung, 12);
        QCOMPARE(u.verspaetungFlaeche, 1);
        // Das nächste auf der anderen Fläche ist länger fällig als der letzte Beginn zu spät war.
        u = berechneUebersicht(v, {}, "2026-12-19T11:40");
        QCOMPARE(u.verspaetung, 40);
        QCOMPARE(u.faelligesTurnier, 1);
        QCOMPARE(berechneUebersicht(v, {}, "2026-12-19T11:05").verspaetung, 12);
        v.turniere[0].ablauf.beginn = "2026-12-19T09:30"; // früh begonnen: kein Vorsprung
        QCOMPARE(berechneUebersicht(v).verspaetung, 0);
        v.turniere[0].ablauf.beginn = "2026-12-24T10:12:30"; // anderer Tag: keine Aussage
        QVERIFY(!berechneUebersicht(v).zeitplanBekannt);
        v.turniere[1].ablauf.zustand = Ablaufzustand::Ausgefallen;
        u = berechneUebersicht(v);
        QCOMPARE(u.ausgefallen, 1);
        QCOMPARE(u.turniere, (std::vector<int>{0}));
        int minuten = 0;
        QVERIFY(minutenZwischen("2026-12-31T23:50", "2027-01-01T00:05:00", &minuten));
        QCOMPARE(minuten, 15);
        QVERIFY(!minutenZwischen("", "2027-01-01T00:05", &minuten));
    }

    void wertungsstandDerRunde()
    {
        using Art = Wertungsstand::Art;
        Turnier t;
        QCOMPARE(wertungsStand(t).art, Art::Keine);
        t.wertungsrichterIds = {1, 2, 3};
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.startnummern = {10, 11};
        r.zettelstandBekannt = true;
        r.erfassteZettel = {1, 3};
        t.runden.push_back(r);
        QCOMPARE(wertungsStand(t).art, Art::Zettel);
        QCOMPARE(wertungsStand(t).fertig, 2);
        QCOMPARE(wertungsStand(t).gesamt, 3);
        // Werte ohne geführten Zettelstand: nicht „0 von 3“.
        t.runden[0].zettelstandBekannt = false;
        t.runden[0].erfassteZettel.clear();
        t.runden[0].wertungen = {{{1, 0, 1}, {0, 1, 1}}};
        QCOMPARE(wertungsStand(t).art, Art::Unbekannt);
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        t.runden[0].kreuzsummen = {4, -1};
        QCOMPARE(wertungsStand(t).art, Art::Kreuzsummen);
        QCOMPARE(wertungsStand(t).fertig, 1);
        QCOMPARE(wertungsStand(t).gesamt, 2);
        Stichrunde s;
        s.nachRunde = 0;
        s.erfassteZettel = {2};
        t.stichrunden.push_back(s);
        QCOMPARE(wertungsStand(t).art, Art::Stichrunde);
        QCOMPARE(wertungsStand(t).fertig, 1);
        t.stichrunden[0].erfassteZettel = {1, 2, 3}; // fertig: wieder die Runde
        QCOMPARE(wertungsStand(t).art, Art::Kreuzsummen);
    }

    void uebersichtKombination()
    {
        Veranstaltung v;
        for (int i = 0; i < 2; ++i) {
            Turnier t;
            t.id = i + 1;
            t.datum = "2026-12-19";
            t.uhrzeit = "10:00";
            v.turniere.push_back(t);
        }
        v.turniere[0].kombination.mitTurnierIds = {2};
        Uebersicht u = berechneUebersicht(v);
        QCOMPARE(u.gesamt(), 2);
        QCOMPARE(u.naechste, (std::vector<int>{0}));
        QCOMPARE(u.mitMeldungen.fehlt, (std::vector<int>{0})); // Meldungen stehen im führenden
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(berechneUebersicht(v).erledigt, 2);
        QCOMPARE(turniergruppen(v, "2026-12-19"), (std::vector<Turniergruppe>{{"erledigt", {0, 1}}}));
    }

    void gruppenDerSeitenleiste()
    {
        Veranstaltung v;
        for (int i = 0; i < 6; ++i) {
            Turnier t;
            t.id = i + 1;
            t.datum = i < 4 ? "2026-12-19" : "2026-12-20";
            t.uhrzeit = "1" + std::to_string(i) + ":00";
            v.turniere.push_back(t);
        }
        using G = std::vector<Turniergruppe>;
        // Vorbereitung: nach Tagen, auch am Tag selbst, bis das erste Paar da ist.
        QVERIFY(!istTurniertag(v));
        QCOMPARE(turniergruppen(v, "2026-12-19"), (G{{"2026-12-19", {0, 1, 2, 3}}, {"2026-12-20", {4, 5}}}));
        v.turniere[2].meldungen.push_back({});
        QVERIFY(!istTurniertag(v));
        v.turniere[2].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        QVERIFY(istTurniertag(v));
        v.turniere[2].meldungen.clear();
        // Nur ausgefallen: noch kein Turniertag.
        v.turniere[3].ablauf.zustand = Ablaufzustand::Ausgefallen;
        QVERIFY(!istTurniertag(v));
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        v.turniere[1].ablauf.zustand = Ablaufzustand::Laeuft;
        const G samstag{{"laeuft", {1}}, {"naechste", {2}}, {"erledigt", {0, 3}}, {"2026-12-20", {4, 5}}};
        QCOMPARE(turniergruppen(v, "2026-12-19"), samstag);
        QCOMPARE(turniergruppen(v, "2027-01-01"), samstag); // fremdes Datum: Tag des laufenden Turniers
        // Sonntag: das noch laufende vom Samstag steht unter seinem Tag.
        QCOMPARE(turniergruppen(v, "2026-12-20"), (G{{"naechste", {4, 5}}, {"2026-12-19", {0, 1, 2, 3}}}));
        // Samstag fertig, fremdes Datum: Sonntag ist dran.
        v.turniere[1].ablauf.zustand = v.turniere[2].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(turniergruppen(v, ""), (G{{"naechste", {4, 5}}, {"2026-12-19", {0, 1, 2, 3}}}));
        v.turniere[4].ablauf.zustand = v.turniere[5].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(turniergruppen(v, ""), (G{{"erledigt", {4, 5}}, {"2026-12-19", {0, 1, 2, 3}}}));
        QVERIFY(turniergruppen(Veranstaltung{}, "").empty());
    }

    void flaechenUndPanels()
    {
        Veranstaltung v = beispiel(StartnummernModus::Einheitlich);
        v.flaechen.push_back({1, "A", "Parkett", 20, 14, "Halle 1"});
        v.turniere[0].flaecheId = 1;
        v.turniere[1].flaecheId = 1;
        QCOMPARE(turniereAufFlaeche(v, 1), 2);
        entferneFlaeche(v, 1);
        QCOMPARE(turniereAufFlaeche(v, 1), 0);
        QCOMPARE(v.turniere[0].flaecheId, 0);

        v.panels.push_back({5, "Panel 1", {13, 11, 99}});
        QVERIFY(findePanel(v, 5));
        QVERIFY(wendePanelAn(v, v.turniere[0], 5));
        QCOMPARE(v.turniere[0].wertungsrichterIds, (std::vector<int>{11, 13})); // Reihenfolge der Liste
        QVERIFY(!wendePanelAn(v, v.turniere[0], 6));
        // Nach Turnierbeginn bleibt das Wertungsgericht: kein Panel, keine kopierte Zuteilung.
        v.panels.push_back({7, "Panel 2", {11}});
        v.turniere[0].runden.emplace_back();
        v.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
        QVERIFY(turnierHatBegonnen(v.turniere[0]));
        QVERIFY(!wendePanelAn(v, v.turniere[0], 7));
        QVERIFY(wendePanelAn(v, v.turniere[0], 5)); // dieselbe Zuteilung ändert nichts
        v.turniere[1].wertungsrichterIds = {11};
        kopiereWertungsrichter(v, 1, {0});
        QCOMPARE(v.turniere[0].wertungsrichterIds, (std::vector<int>{11, 13}));
        v.turniere[0].runden.clear();
        v.turniere[0].ablauf = {};
        entferneWertungsrichter(v, 13);
        QCOMPARE(findePanel(v, 5)->wertungsrichterIds, (std::vector<int>{11, 99}));
        entfernePanel(v, 5);
        QVERIFY(!findePanel(v, 5));
    }

    // Andere Regelwerksfassung nach Turnierbeginn: Vermerk in jedem begonnenen Turnier des Verbands (C 16.3.2), Unterlagen
    // neu; ein abgeschlossenes Turnier bleibt, wie es ist. Befund BC-04 vom 2026-12-31.
    void fassungNachBeginn()
    {
        Veranstaltung v;
        v.datumVon = v.datumBis = "2027-03-13";
        v.regelwerk.tso = "2027";
        v.regelwerk.tsoPruefsumme = "alt";
        for (int id = 1; id <= 3; ++id) {
            Turnier t;
            t.id = id;
            t.titel = "Turnier " + std::to_string(id);
            t.ablauf.berichtErstellt = t.ablauf.esvErstellt = true;
            if (id != 2) {
                t.runden.emplace_back();
                t.ablauf.zustand = Ablaufzustand::Laeuft;
                t.ablauf.schritt = Ablaufschritt::Wertung;
            }
            v.turniere.push_back(t);
        }
        v.turniere[2].zulassung = "WDSF";
        QCOMPARE(verbandDesTurniers(v.turniere[2]), Verband::WDSF);
        QVERIFY(wechsleFassung(v, Verband::DTV, "2026", "2027-03-13T15:00:00"));
        QCOMPARE(v.regelwerk.tso, std::string("2026"));
        QVERIFY(v.regelwerk.tsoPruefsumme.empty());
        QCOMPARE(v.turniere[0].ablauf.vermerke.size(), std::size_t(1));
        QCOMPARE(v.turniere[0].ablauf.vermerke[0].art, std::string("Regelstand"));
        QCOMPARE(v.turniere[0].ablauf.vermerke[0].text, "Regelwerksfassung nach Turnierbeginn umgestellt: „" + fassungsName(Verband::DTV, "2026") + "“ statt „"
                                                               + fassungsName(Verband::DTV, "2027") + "“.");
        QVERIFY(!v.turniere[0].ablauf.berichtErstellt && !v.turniere[0].ablauf.esvErstellt);
        for (int i : {1, 2}) // nicht begonnen; anderer Verband
            QVERIFY(v.turniere[static_cast<size_t>(i)].ablauf.vermerke.empty() && v.turniere[static_cast<size_t>(i)].ablauf.berichtErstellt);

        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(fassungswechselGesperrt(v, Verband::DTV).find("„Turnier 1“ ist abgeschlossen") == 0);
        QVERIFY(!wechsleFassung(v, Verband::DTV, "2027", "2027-03-13T16:00:00"));
        QCOMPARE(v.regelwerk.tso, std::string("2026"));
        QCOMPARE(v.turniere[0].ablauf.vermerke.size(), std::size_t(1));
        QVERIFY(fassungswechselGesperrt(v, Verband::WDSF).empty());
    }
};

QTEST_APPLESS_MAIN(TstStammdaten)
#include "tst_stammdaten.moc"
