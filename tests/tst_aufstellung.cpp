// Aufstellung von Formationen und Gruppen (docs/anforderungen-dtv.md 1.2.7,
// 1.6.1, 2.10 bis 2.10.2). Alle Namen sind erfunden.
#include "daten/speicher.h"
#include "kern/aufstellung.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startnummern.h"
#include "testregelwerk.h"

#include <QtTest>

using namespace tz;

namespace {
Aktiver aktiver(const char *nach, const char *vor, const char *id, const char *g, const char *nation, bool startet)
{
    return {{vor, nach, id, ""}, g, nation, startet};
}
Veranstaltung veranstaltung(const char *art)
{
    Veranstaltung v;
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = art;
    v.turniere.push_back(t);
    Starter s;
    s.id = 7;
    s.art = StarterArt::Team;
    s.teamname = "Team Erfunden";
    s.aufstellung = {aktiver("Muster", "Max", "DE1", "m", "GER", true),  aktiver("Müller", "Zoe", "DE2", "w", "GER", true),
                     aktiver("Muehle", "Anna", "DE3", "w", "AUT", true), aktiver("Öz", "Can", "DE4", "m", "TUR", true),
                     aktiver("Straße", "Ida", "DE5", "w", "GER", false), aktiver("Müller", "Bea", "DE6", "w", "GER", false)};
    v.starter.push_back(s);
    melde(v, v.turniere[0], 7);
    return v;
}
std::vector<std::string> namen(const std::vector<const Aktiver *> &l)
{
    std::vector<std::string> r;
    for (const Aktiver *a : l)
        r.push_back(a->person.dtvId);
    return r;
}
} // namespace

class TstAufstellung : public QObject {
    Q_OBJECT
private slots:
    // 2.10.2: „<Nachname>, <Vorname> / <Nation> (m/w)“, sortiert nach DIN 5007 Variante 2
    void darstellung()
    {
        const Veranstaltung v = veranstaltung("Formation");
        const Starter &s = v.starter[0];
        QCOMPARE(aktiverText(s.aufstellung[1]), std::string("Müller, Zoe / GER (w)"));
        QCOMPARE(din5007("Öz-Straße"), std::string("oezstrasse"));
        QCOMPARE(din5007("Ärzte"), din5007("Aerzte"));
        QCOMPARE(din5007("Šimić"), std::string("simic"));
        // Muehle, Müller (= Mueller) Bea, Müller Zoe, Muster, Öz (= Oez), Straße; Geschlechter gemischt
        QCOMPARE(namen(sortierteAktive(s)), (std::vector<std::string>{"DE3", "DE6", "DE2", "DE1", "DE4", "DE5"}));
    }

    // 1.2.7, 2.10.1: Vormerkung für die erste Runde, danach je Runde änderbar und vererbt
    void jeRunde()
    {
        Veranstaltung v = veranstaltung("FormationJMC");
        Turnier &t = v.turniere[0];
        const int nr = t.meldungen[0].startnummer;
        QCOMPARE(startende(t, 0, v.starter[0]), (std::vector<std::string>{"DE1", "DE2", "DE3", "DE4"}));
        setzeStartende(v, t, 0, 7, {"DE1", "DE2", "DE3"}); // vor dem Turnier: am Starter
        QVERIFY(!v.starter[0].aufstellung[3].startet);
        t.runden.resize(3);
        for (Runde &r : t.runden)
            r.startnummern = {nr};
        setzeStartende(v, t, 1, 7, {"DE5", "DE2", "unbekannt"});
        QCOMPARE(startende(t, 0, v.starter[0]).size(), std::size_t(3)); // die Runde davor bleibt
        QCOMPARE(startende(t, 1, v.starter[0]), (std::vector<std::string>{"DE2", "DE5"}));
        QCOMPARE(startende(t, 2, v.starter[0]), (std::vector<std::string>{"DE2", "DE5"}));
        // 1.6.1: eingesetzt ist, wer in einer getanzten Runde dabei war; DE4 und DE6 nicht
        QCOMPARE(namen(eingesetzteAktive(t, v.starter[0], nr)), (std::vector<std::string>{"DE3", "DE2", "DE1", "DE5"}));
        t.runden[1].startnummern = t.runden[2].startnummern = {}; // nach der ersten Runde ausgeschieden
        QCOMPARE(namen(eingesetzteAktive(t, v.starter[0], nr)), (std::vector<std::string>{"DE3", "DE2", "DE1"}));
        // Datei
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QCOMPARE(w.turniere[0].runden[1].aufstellungen.size(), std::size_t(1));
        QCOMPARE(w.turniere[0].runden[1].aufstellungen[0].aktive, (std::vector<std::string>{"DE2", "DE5"}));
    }

    // Prüfrunde 3, R3-NP-1: Änderungen an den Aktiven auf einen anderen Rechner nachtragen, auch zweimal und in dessen Stand.
    void teamaenderungNachtragen()
    {
        Veranstaltung hier = veranstaltung("Formation"), dort = hier;
        const auto wechsle = [](Veranstaltung &v, Teamaenderung &t, const Aktivenaenderung &a) {
            QVERIFY(aendereAktive(v, a) == Aktivenfehler::Keiner);
            merkeAenderung(t, a);
        };
        Teamaenderung t;
        wechsle(hier, t, {7, {}, aktiver("Neu", "Nele", "", "w", "GER", false)});
        wechsle(hier, t, {7, "Neu, Nele", aktiver("Neumann", "Nele", "", "w", "GER", false)}); // gleich noch berichtigt
        wechsle(hier, t, {7, "DE6", std::nullopt});
        QCOMPARE(t.aktive.size(), std::size_t(2));
        setzeStartende(hier, hier.turniere[0], 0, 7, {"DE1", "DE5", "Neumann, Nele"});
        t.startende = true;
        // Dort kam inzwischen selbst jemand dazu; das bleibt.
        QVERIFY(aendereAktive(dort, {7, {}, aktiver("Dort", "Dana", "", "w", "GER", false)}) == Aktivenfehler::Keiner);
        for (int i = 0; i < 2; ++i) {
            QVERIFY(uebernimmTeamaenderung(dort, hier.starter[0], t).empty());
            QCOMPARE(dort.starter[0].aufstellung.size(), std::size_t(7));
            QCOMPARE(startende(dort.turniere[0], 0, dort.starter[0]), startende(hier.turniere[0], 0, hier.starter[0]));
        }
        // Dort schon angetreten: lässt sich nicht entfernen und wird genannt.
        Veranstaltung getanzt = veranstaltung("Formation");
        getanzt.turniere[0].runden.resize(1);
        getanzt.turniere[0].runden[0].startnummern = {getanzt.turniere[0].meldungen[0].startnummer};
        QCOMPARE(uebernimmTeamaenderung(getanzt, hier.starter[0], Teamaenderung{{{{"DE1"}, {}}}, false}), (std::vector<std::string>{"DE1"}));
    }

    // Gegenprüfung zur Prüfrunde 3, N3: Am Hauptrechner und am Arbeitsplatz wird dasselbe Team gleichzeitig geändert.
    void gleichzeitigGeaendert()
    {
        const Veranstaltung start = veranstaltung("Formation");
        const auto neumann = aktiver("Neumann", "Nele", "", "w", "GER", false), nimmt = aktiver("Nimmt", "Nora", "", "w", "GER", false);
        Veranstaltung basis = start;
        QVERIFY(aendereAktive(basis, {7, {}, aktiver("Neu", "Nele", "", "w", "GER", false)}) == Aktivenfehler::Keiner);
        const auto zahl = [](const Veranstaltung &v) { return v.starter[0].aufstellung.size(); };
        // Hier berichtigt; dort anders berichtigt oder entfernt.
        for (const bool entfernt : {false, true}) {
            Veranstaltung hier = basis, dort = basis;
            Teamaenderung t;
            QVERIFY(aendereAktive(hier, {7, "Neu, Nele", neumann}) == Aktivenfehler::Keiner);
            merkeAenderung(t, {7, "Neu, Nele", neumann});
            QVERIFY(aendereAktive(dort, {7, "Neu, Nele", entfernt ? std::nullopt : std::optional(nimmt)}) == Aktivenfehler::Keiner);
            const auto vorher = zahl(dort);
            const auto offen = uebernimmTeamaenderung(dort, hier.starter[0], t);
            QCOMPARE(offen.size(), std::size_t(1));
            QVERIFY2(offen[0].find("Neumann") != std::string::npos, offen[0].c_str());
            QCOMPARE(zahl(dort), vorher);
            QVERIFY(!teamaenderungWirkt(dort, hier.starter[0], t));
        }
        // Neu eingetragen und gleich berichtigt: dort noch unbekannt, also anlegen.
        Veranstaltung hier = basis, dort = start;
        Teamaenderung t;
        merkeAenderung(t, {7, {}, aktiver("Neu", "Nele", "", "w", "GER", false)});
        QVERIFY(aendereAktive(hier, {7, "Neu, Nele", neumann}) == Aktivenfehler::Keiner);
        merkeAenderung(t, {7, "Neu, Nele", neumann});
        QVERIFY(uebernimmTeamaenderung(dort, hier.starter[0], t).empty());
        QCOMPARE(zahl(dort), zahl(basis));
        QVERIFY(teamaenderungWirkt(dort, hier.starter[0], t));

        // Auswahl der Startenden: Die von dort bleibt, wenn sie inzwischen anders ist.
        const auto waehle = [](Veranstaltung &v, const std::vector<std::string> &l) { setzeStartende(v, v.turniere[0], 0, 7, l); };
        hier = dort = start;
        t = {};
        t.startende = true;
        t.vorher = {aufgestellte(hier.starter[0])};
        waehle(hier, {"DE1", "DE5"});
        waehle(dort, {"DE2", "DE5"});
        QCOMPARE(uebernimmTeamaenderung(dort, hier.starter[0], t).size(), std::size_t(1));
        QCOMPARE(aufgestellte(dort.starter[0]), (std::vector<std::string>{"DE2", "DE5"}));
        QVERIFY(!teamaenderungWirkt(dort, hier.starter[0], t));
        // Zwei Änderungen hintereinander, die erste ist dort schon angekommen.
        dort = start;
        QVERIFY(uebernimmTeamaenderung(dort, hier.starter[0], t).empty());
        Teamaenderung zweite{{}, true, {aufgestellte(hier.starter[0])}};
        waehle(hier, {"DE5"});
        merkeAenderung(t, zweite);
        for (int i = 0; i < 2; ++i) {
            QVERIFY(uebernimmTeamaenderung(dort, hier.starter[0], t).empty());
            QCOMPARE(aufgestellte(dort.starter[0]), (std::vector<std::string>{"DE5"}));
            QVERIFY(teamaenderungWirkt(dort, hier.starter[0], t));
        }
    }

    // 2.10: Grenzen, bei Formation Standard/Latein je Geschlecht, sonst gesamt; Ausländer
    void grenzen()
    {
        Veranstaltung v = veranstaltung("Formation");
        Turnier &t = v.turniere[0];
        Starter &s = v.starter[0];
        // Keine Zahlen der ESV: Teamgröße des Regelwerks (TSO G I 2.1, 5 bis 8 Paare)
        QCOMPARE(aufstellungshinweise(v, t, 0), (std::vector<std::string>{"Nr. " + std::to_string(t.meldungen[0].startnummer)
                                                                         + " Team Erfunden: Aktive: 4 aufgestellt, mindestens 10 verlangt"}));
        s.aufstellungMin = 2;
        s.aufstellungMax = 2;
        QVERIFY(aufstellungshinweise(v, t, 0).empty()); // 2 Herren, 2 Damen
        QCOMPARE(pruefeAufstellung(t, tso("2027"), s, {"DE1", "DE2", "DE3", "DE5"}).size(), std::size_t(2)); // 1 Herr, 3 Damen
        s.aufstellungAusland = 1;
        const auto h = aufstellungshinweise(v, t, 0); // AUT und TUR
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY(h[0].find("Team Erfunden") != std::string::npos);
        s.aufstellungAusland = 2;
        QVERIFY(aufstellungshinweise(v, t, 0).empty());
        t.wettbewerbsart = "SmallGroup"; // jetzt zählen alle zusammen
        QCOMPARE(aufstellungshinweise(v, t, 0).size(), std::size_t(1));
        s.aufstellungMax = 4;
        QVERIFY(aufstellungshinweise(v, t, 0).empty());
        s.aufstellungMin = 5;
        QCOMPARE(aufstellungshinweise(v, t, 0).size(), std::size_t(1));
        t.meldungen[0].status = Meldestatus::Abgemeldet; // tritt nicht an
        QVERIFY(aufstellungshinweise(v, t, 0).empty());
        t.meldungen[0].status = Meldestatus::Regulaer;
        t.wettbewerbsart = "Einzel";
        QVERIFY(aufstellungshinweise(v, t, 0).empty());
    }

    // TSO 2027 G I 11.12, G II 61.12 (Beschluss B18): in der 1. Bundesliga mindestens 50 % Deutsche
    void staatsangehoerigkeit()
    {
        const Regelwerk &rw = tso("2027");
        for (const auto &[art, fundstelle] : {std::pair("Formation", "TSO G I 11.12"), std::pair("Solo-Formation", "TSO G II 61.12")}) {
            Veranstaltung v = veranstaltung(art);
            Turnier &t = v.turniere[0];
            Starter &s = v.starter[0];
            t.datum = "2027-02-06";
            t.turnierform = "LT";
            t.startklasse = "2. Bundesliga Nord";
            s.aufstellungMin = 0; // die Teamgröße prüft `grenzen`
            const std::vector<std::string> einDeutscher = {"DE1", "DE3", "DE4"}; // GER, AUT, TUR
            QVERIFY(!staatsangehoerigkeitsregel(t, rw));
            QVERIFY(pruefeAufstellung(t, rw, s, einDeutscher).empty());
            t.startklasse = "1. Bundesliga";
            // 2 von 4 sind genau 50 %
            QVERIFY(pruefeAufstellung(t, rw, s, {"DE1", "DE2", "DE3", "DE4"}).empty());
            // 1 von 3: nötig sind 1,5, also 2
            QCOMPARE(pruefeAufstellung(t, rw, s, einDeutscher),
                     (std::vector<std::string>{std::string("1 von 3 Startenden mit Nationalität GER, mindestens 2 verlangt (50 %, ") + fundstelle + ")"}));
            // Ohne Nationalität: nicht als deutsch gezählt (1 von 3) und eigens gemeldet, auch wenn der Anteil sonst reicht
            s.aufstellung[1].nationalitaet.clear();
            const std::string fehlt = std::string("bei 1 Startenden fehlt die Nationalität, sie zählen nicht als GER (") + fundstelle + ")";
            const auto h = pruefeAufstellung(t, rw, s, {"DE1", "DE2", "DE3"});
            QCOMPARE(h.size(), std::size_t(2));
            QVERIFY(h[0].starts_with("1 von 3 Startenden"));
            QCOMPARE(h[1], fehlt);
            QCOMPARE(pruefeAufstellung(t, rw, s, {"DE1", "DE2", "DE5", "DE6"}), std::vector<std::string>{fehlt}); // 3 von 4
            s.aufstellung[1].nationalitaet = "GER";
            QCOMPARE(pruefeAufstellung(t, rw, s, {}), std::vector<std::string>{"niemand aufgestellt"}); // kein Anteil
            // je Runde nach den dort Startenden
            t.runden.resize(2);
            for (Runde &r : t.runden)
                r.startnummern = {t.meldungen[0].startnummer};
            setzeStartende(v, t, 1, 7, einDeutscher);
            QVERIFY(aufstellungshinweise(v, t, 0).empty());
            const auto z = aufstellungshinweise(v, t, 1);
            QCOMPARE(z.size(), std::size_t(1));
            QVERIFY(z[0].find("1 von 3 Startenden") != std::string::npos);
            // Deutsche Meisterschaft: startberechtigt nur die 1. Bundesliga (G I 10.2, G II 60.2)
            t.startklasse.clear();
            t.turnierform = "DM";
            QVERIFY(staatsangehoerigkeitsregel(t, rw));
            // Regel erst ab 2027
            QVERIFY(!staatsangehoerigkeitsregel(t, tso("2026")));
        }
        Turnier jmc;
        jmc.wettbewerbsart = "FormationJMC";
        jmc.startklasse = "1. Bundesliga";
        QVERIFY(!staatsangehoerigkeitsregel(jmc, rw));
    }

    // TSO G I 11.5, 11.11: Ohne Namen der Tanzenden wird gewarnt
    void angabePflicht()
    {
        Veranstaltung v = veranstaltung("Formation");
        Turnier &t = v.turniere[0];
        for (Aktiver &a : v.starter[0].aufstellung)
            a.startet = false;
        QVERIFY(aufstellungshinweise(v, t, 0).at(0).ends_with("niemand aufgestellt"));
        v.starter[0].aufstellung.clear();
        QVERIFY(aufstellungshinweise(v, t, 0).at(0).ends_with("keine Aktiven erfasst"));
    }

    // TSO G I 2.2, WDSF F.1.3: höchstens vier Ersatzleute, über alle Runden gezählt
    void ersatz()
    {
        Veranstaltung v = veranstaltung("Formation");
        Turnier &t = v.turniere[0];
        Starter &s = v.starter[0];
        const int nr = t.meldungen[0].startnummer;
        s.aufstellung.clear();
        const auto id = [](int i) { return "P" + std::to_string(i); };
        for (int i = 0; i < 15; ++i)
            s.aufstellung.push_back(aktiver(id(i).c_str(), "X", id(i).c_str(), i % 2 ? "w" : "m", "GER", i < 10));
        t.runden.resize(3);
        for (Runde &r : t.runden)
            r.startnummern = {nr};
        const auto ab = [&](int von) {
            std::vector<std::string> l;
            for (int i = von; i < von + 10; ++i)
                l.push_back(id(i));
            return l;
        };
        QVERIFY(aufstellungshinweise(v, t, 0).empty());
        setzeStartende(v, t, 1, 7, ab(4));
        QCOMPARE(ersatzeinsaetze(t, s, nr, 1), 4);
        // Nur gemeldeter Ersatz darf in den Folgerunden tanzen, auch wenn mehr auf der Teamliste stehen
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        QVERIFY(aufstellungshinweise(v, t, 1).at(0).ends_with("nicht als Ersatz gemeldet: X P10, X P11, X P12, X P13"));
        meldeErsatz(t, s, {"P13", "P12", "P11", "P10", "unbekannt"});
        QCOMPARE(ersatzleute(t, 7), (std::vector<std::string>{"P10", "P11", "P12", "P13"}));
        QVERIFY(aufstellungshinweise(v, t, 1).empty());
        QCOMPARE(stammrunde(t, s, nr, 0), 0);
        QCOMPARE(stammrunde(t, s, nr, 2), 0);
        QCOMPARE(einsetzbare(t, regeln, s, nr, 0).size(), std::size_t(15)); // in der ersten Runde alle
        QCOMPARE(einsetzbare(t, regeln, s, nr, 1).size(), std::size_t(14)); // P14 steht nur auf der Liste
        meldeErsatz(t, s, {"P10", "P11", "P12", "P13", "P14"});
        QVERIFY(aufstellungshinweise(v, t, 0).at(0).ends_with("5 Ersatzleute gemeldet, höchstens 4 erlaubt"));
        Veranstaltung gelesen;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), gelesen, &fehler), qPrintable(fehler));
        QCOMPARE(ersatzleute(gelesen.turniere[0], 7).size(), std::size_t(5));
        // Berichtigen und Entfernen ziehen die Meldung mit
        for (Aktiver &a : s.aufstellung)
            a.vonHand = true;
        Aktiver besser = s.aufstellung[14];
        besser.person.dtvId = "Q14";
        QCOMPARE(aendereAktive(v, {7, "P14", besser}), Aktivenfehler::Keiner);
        QCOMPARE(ersatzleute(t, 7).back(), std::string("Q14"));
        besser.person.dtvId = "P14";
        QCOMPARE(aendereAktive(v, {7, "Q14", besser}), Aktivenfehler::Keiner);
        std::vector<std::string> l = ab(0);
        l[0] = id(14); // ein fünfter Ersatz, der Rest wie in der ersten Runde
        setzeStartende(v, t, 2, 7, l);
        QCOMPARE(ersatzeinsaetze(t, s, nr, 2), 5);
        QVERIFY(aufstellungshinweise(v, t, 2).at(0).ends_with("5 Ersatzleute im Turnier eingesetzt, höchstens 4 erlaubt"));
        // Runden je Person; eine Runde, zu der das Team nicht antrat, zählt nicht
        QCOMPARE(einsaetze(t, s, nr).size(), std::size_t(15));
        t.runden[2].ausfaelle.push_back({nr, 0, Ausfallart::NichtAngetreten, false, {}, {}});
        QCOMPARE(getanzteRunden(t, nr), (std::vector<int>{0, 1}));
        const auto e = einsaetze(t, s, nr);
        QCOMPARE(e.size(), std::size_t(14));
        for (const Einsatz &x : e)
            QCOMPARE(x.runden.size(), std::size_t(x.aktiver->person.dtvId.size() == 2 && x.aktiver->person.dtvId >= "P4" ? 2 : 1));
    }

    // Unverändert übernommen: in den Folgerunden kein zweiter Hinweis, erst wieder nach einer Änderung
    // Ersatz auch nach TSO 2026 und mit Regeln, die Formationen nicht führen (alte eingebettete Fassung).
    void ersatzJeFassung()
    {
        Turnier t;
        t.wettbewerbsart = "Formation";
        for (const char *form : {"LT", "BSW"})
            for (const char *fassung : {"2026", "2027"}) {
                t.turnierform = form;
                QVERIFY2(hatErsatz(t, tso(fassung)), fassung);
            }
        Regelwerk alt = tso("2026");
        alt.ablaeufe = {};
        QVERIFY(hatErsatz(t, alt));
        t.wettbewerbsart = "Einzel";
        QVERIFY(!hatErsatz(t, alt) && !hatErsatz(t, tso("2026")));
    }

    void unveraendertUebernommen()
    {
        Veranstaltung v = veranstaltung("Formation"); // vier Aktive, zu wenige
        Turnier &t = v.turniere[0];
        const int nr = t.meldungen[0].startnummer;
        t.runden.resize(3);
        for (Runde &r : t.runden)
            r.startnummern = {nr};
        QCOMPARE(aufstellungshinweise(v, t, 0).size(), std::size_t(1));
        QVERIFY(aufstellungshinweise(v, t, 1).empty());
        QVERIFY(aufstellungshinweise(v, t, 2).empty());
        setzeStartende(v, t, 1, 7, {"DE1", "DE2", "DE3"});
        QCOMPARE(aufstellungshinweise(v, t, 1).size(), std::size_t(1));
        QVERIFY(aufstellungshinweise(v, t, 2).empty());
        setzeStartende(v, t, 1, 7, {"DE4", "DE3", "DE2", "DE1"}); // zurückgenommen
        QVERIFY(aufstellungshinweise(v, t, 1).empty());
        setzeStartende(v, t, 0, 7, {}); // nie erfasst: bleibt gemeldet
        t.runden[1].aufstellungen.clear();
        QCOMPARE(aufstellungshinweise(v, t, 1).size(), std::size_t(1));
    }

    // Frühere Runde berichtigen: spätere behalten ihren Stand, leere übernehmen
    void berichtigen()
    {
        Veranstaltung v = veranstaltung("Formation");
        Turnier &t = v.turniere[0];
        const Starter &s = v.starter[0];
        t.runden.resize(3);
        for (Runde &r : t.runden)
            r.startnummern = {t.meldungen[0].startnummer};
        const std::vector<std::string> alle{"DE1", "DE2", "DE3", "DE4"};
        berichtigeStartende(v, t, 0, 7, {"DE5"});
        QCOMPARE(startende(t, 0, s), std::vector<std::string>{"DE5"});
        QCOMPARE(startende(t, 1, s), alle);
        QCOMPARE(startende(t, 2, s), alle);
        berichtigeStartende(v, t, 1, 7, {});
        QCOMPARE(startende(t, 2, s), alle);
        setzeStartende(v, t, 2, 7, {});
        t.runden[2].aufstellungen.clear(); // Runde 3 übernimmt die leere Runde 2
        berichtigeStartende(v, t, 1, 7, {"DE6"});
        QCOMPARE(startende(t, 2, s), std::vector<std::string>{"DE6"});
    }

    // WDSF F.1.1 (nur ein Team) und F.1.2 (zwölf mit Pass des Landes)
    void wdsfTeamregeln()
    {
        const Regelwerk *rw = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(rw);
        Veranstaltung v = veranstaltung("Formation");
        Turnier &t = v.turniere[0];
        t.turnierform = "WDSF WM";
        const auto team = [](int id, int von, int fremde) {
            Starter s;
            s.id = id;
            s.art = StarterArt::Team;
            s.teamname = "Team " + std::to_string(id);
            s.verein.nation = "GER";
            for (int i = 0; i < 12 + fremde; ++i) {
                Aktiver a = aktiver(("N" + std::to_string(von + i)).c_str(), "X", "", i % 2 ? "w" : "m", i < 12 ? "GER" : "AUT", true);
                a.person.wdsfId = std::to_string(von + i);
                a.vonHand = true;
                s.aufstellung.push_back(a);
            }
            return s;
        };
        v.starter = {team(7, 100, 4), team(8, 200, 4)};
        melde(v, t, 8);
        const int nr = t.meldungen[0].startnummer;
        const auto befund = [&] { return aufstellungsbefund(v, t, *rw, v.starter[0], nr, 0); };
        QCOMPARE(befund(), std::vector<std::string>{});
        v.starter[0].aufstellung[0].nationalitaet = "AUT";
        QCOMPARE(befund(), std::vector<std::string>{"11 von 16 Startenden mit Nationalität GER, mindestens 12 verlangt (WDSF CR F.1.2)"});
        v.starter[0].aufstellung[0].nationalitaet = "GER";
        v.starter[0].verein.nation.clear();
        QVERIFY(befund().at(0).starts_with("Land des Teams fehlt"));
        v.starter[0].verein.nation = "GER";
        v.starter[1].aufstellung[3].person = v.starter[0].aufstellung[5].person;
        QCOMPARE(befund(), std::vector<std::string>{"X N105 tanzt auch in Nr. " + std::to_string(t.meldungen[1].startnummer) + " Team 8, erlaubt ist nur ein Team (WDSF CR F.1.1)"});
        v.starter[1].aufstellung[3].startet = false; // steht nur auf der Liste
        QCOMPARE(befund(), std::vector<std::string>{});
        v.starter[1].aufstellung[3].startet = true;
        v.starter[1].aufstellung[3].person.wdsfId = "999"; // namensgleich, andere MIN
        QCOMPARE(befund(), std::vector<std::string>{});
        // Die TSO kennt die Regel nicht
        v.starter[1].aufstellung[3].person.wdsfId = "105";
        QCOMPARE(aufstellungsbefund(v, t, tso("2027"), v.starter[0], nr, 0), std::vector<std::string>{});
    }

    // Aktive von Hand (ohne ESV, WDSF ohne Namen)
    void vonHand()
    {
        Veranstaltung v = veranstaltung("Formation");
        Turnier &t = v.turniere[0];
        Starter &s = v.starter[0];
        s.ausEsv = true; // aus der Startliste der ESV: gesperrt (G I 11.4)
        const Aktiver neu = aktiver("Neu", "Nele", "", "w", "GER", true);
        QVERIFY(!aktiveBearbeitbar(s));
        QVERIFY(aendereAktive(v, {7, {}, neu}) == Aktivenfehler::NichtBearbeitbar);
        s.aufstellung.clear();
        QVERIFY(aktiveBearbeitbar(s));
        QVERIFY(aendereAktive(v, {7, {}, neu}) == Aktivenfehler::Keiner);
        QVERIFY(!s.aufstellung[0].startet && s.aufstellung[0].vonHand);
        QVERIFY(aendereAktive(v, {7, {}, neu}) == Aktivenfehler::Doppelt);
        QVERIFY(aendereAktive(v, {7, {}, aktiver("Neu", "", "", "", "", false)}) == Aktivenfehler::NameFehlt);
        Aktiver zweite = neu;
        zweite.person.wdsfId = "10000099"; // namensgleich, an der MIN unterschieden
        QVERIFY(aendereAktive(v, {7, {}, zweite}) == Aktivenfehler::Keiner);
        t.runden.resize(1);
        t.runden[0].startnummern = {t.meldungen[0].startnummer};
        setzeStartende(v, t, 0, 7, {"Neu, Nele"});
        QVERIFY(aendereAktive(v, {7, "Neu, Nele", std::nullopt}) == Aktivenfehler::HatGetanzt);
        QVERIFY(aendereAktive(v, {7, "10000099", std::nullopt}) == Aktivenfehler::Keiner);
        // Berichtigter Name: Die Aufstellung der Runde zieht mit
        Aktiver richtig = neu;
        richtig.person.nachname = "Neumann";
        QVERIFY(aendereAktive(v, {7, "Neu, Nele", richtig}) == Aktivenfehler::Keiner);
        QCOMPARE(eingesetzteAktive(t, s, t.meldungen[0].startnummer).size(), std::size_t(1));
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        QVERIFY(w.starter[0].aufstellung[0].vonHand && aktiveBearbeitbar(w.starter[0]));
    }

    // Kürzel der Runde für die ESV: je Turnier eindeutig
    void kuerzel()
    {
        Turnier t;
        QCOMPARE(aufstellungskuerzel(t, 0), std::string()); // noch keine Runde
        for (const char *phase : {"vorrunde", "hoffnungsrunde", "zwischenrunde", "zwischenrunde", "kleines-finale", "grosses-finale"}) {
            Runde r;
            r.phase = phase;
            r.art = std::string(phase).ends_with("finale") ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
            t.runden.push_back(r);
        }
        std::vector<std::string> l;
        for (int i = 0; i < 6; ++i)
            l.push_back(aufstellungskuerzel(t, i));
        QCOMPARE(l, (std::vector<std::string>{"VR", "HR", "ZR1", "ZR2", "KF", "ER"}));
        t.runden.push_back(t.runden.back());
        QCOMPARE(aufstellungskuerzel(t, 6), std::string("ER2"));
        t.runden = {Runde{}}; // eine einzige Runde
        QCOMPARE(aufstellungskuerzel(t, 0), std::string("ER"));
    }

    // Digitale Startaufstellung: Abruf merken, letzter Stand ohne Netz, von Hand geht immer
    void digital()
    {
        Veranstaltung v = veranstaltung("FormationJMC");
        Turnier &t = v.turniere[0];
        Starter &s = v.starter[0];
        for (Aktiver &a : s.aufstellung)
            a.startet = false; // die ESV liefert keine Vormerkung
        t.turnierNummer = "61234";
        s.paarId = "4711";
        s.startkarte = 3;
        QVERIFY(!hatDigitaleAufstellung(v, t) && aufstellungsanfrage(v, t, 7).turnier == 0);
        // Turnier aus der ESV ohne Kennzeichen: nachsehen geht, sonst zählt es nicht als digital
        t.ausEsv = true;
        QVERIFY(!hatDigitaleAufstellung(v, t, true)); // Team nicht aus der ESV
        s.ausEsv = true;
        QVERIFY(hatDigitaleAufstellung(v, t, true) && !hatDigitaleAufstellung(v, t));
        QCOMPARE(aufstellungsanfrage(v, t, 7, true).mannschaft, 4711);
        t.digitaleAufstellung = true;
        const Aufstellungsanfrage q = aufstellungsanfrage(v, t, 7);
        QVERIFY(hatDigitaleAufstellung(v, t) && q.turnier == 61234 && q.mannschaft == 4711 && q.startkarte == 3);
        s.startkarte = -1;
        QCOMPARE(aufstellungsanfrage(v, t, 7).startkarte, 0);

        t.runden.resize(1);
        t.runden[0].startnummern = {t.meldungen[0].startnummer};
        QVERIFY(digitalerBefund(v, t, 7, 0).ends_with("nicht aus der ESV übernommen"));
        QVERIFY(!letzterStandGilt(t, 0, s));

        // Vorschau: nur der letzte Stand, die Runde bleibt offen
        DigitaleAufstellung a;
        a.starterId = 7;
        a.version = 1;
        a.erstelltAm = "2027-03-13T13:41:07+01:00";
        a.einsatz = {"DE1", "DE2"};
        a.ersatz = {"DE5"};
        merkeAbruf(t, 0, a);
        QVERIFY(!rundenabruf(t, 0, 7) && letzteAufstellung(t, 7) && letzteAufstellung(t, 7)->version == 1);
        QVERIFY(letzterStandGilt(t, 0, s)); // niemand aufgestellt

        // Übernommen; danach von Hand geändert: kein Hinweis mehr, die nächste Runde ist wieder offen
        a.stand = Abrufstand::Uebernommen;
        a.kuerzel = "VR";
        a.version = 2;
        merkeAbruf(t, 0, a);
        berichtigeStartende(v, t, 0, 7, aktiveImEinsatz(s, a));
        QVERIFY(entsprichtAbruf(t, 0, s) && digitalerBefund(v, t, 7, 0).empty());
        berichtigeStartende(v, t, 0, 7, {"DE1", "DE2", "DE5"});
        QVERIFY(!entsprichtAbruf(t, 0, s) && digitalerBefund(v, t, 7, 0).empty());
        t.runden.resize(2);
        t.runden[1].startnummern = {t.meldungen[0].startnummer};
        QVERIFY(!digitalerBefund(v, t, 7, 1).empty());
        QVERIFY(!letzterStandGilt(t, 1, s)); // derselbe Stand: die Änderung von Hand bleibt

        // Konflikt: offen, bis jemand von Hand aufstellt
        DigitaleAufstellung k;
        k.starterId = 7;
        k.stand = Abrufstand::Konflikt;
        k.meldung = "Startkartenversion 2 ist veraltet";
        merkeAbruf(t, 1, k);
        QCOMPARE(letzteAufstellung(t, 7)->version, 2); // ein Konflikt löscht den letzten Stand nicht
        QVERIFY(digitalerBefund(v, t, 7, 1).find("mit dem Team") != std::string::npos);
        QCOMPARE(aufstellungshinweise(v, t, 1).empty(), kDigitaleAufstellungErprobung); // in der Erprobung ohne Folgen
        berichtigeStartende(v, t, 1, 7, {"DE1", "DE2", "DE3"});
        QVERIFY(digitalerBefund(v, t, 7, 1).empty());

        // Unbekannte Person: nichts wird halb übernommen
        std::string grund;
        a.einsatz = {"DE1", "DE99"};
        QVERIFY(aktiveImEinsatz(s, a, &grund).empty() && grund.find("DE99") != std::string::npos);
        a.einsatz.clear();
        QVERIFY(aktiveImEinsatz(s, a, &grund).empty() && !grund.empty());

        s.startkarte = 3;
        s.startkarteEsv = 4;
        QCOMPARE(vorliegendeStartkarte(t, s), 3);
        bestaetigeStartkarte(t, s);
        QCOMPARE(vorliegendeStartkarte(t, s), 4);
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(nachJson(v), w, &fehler), qPrintable(fehler));
        const DigitaleAufstellung *x = rundenabruf(w.turniere[0], 0, 7), *y = rundenabruf(w.turniere[0], 1, 7);
        QVERIFY(w.turniere[0].digitaleAufstellung && w.starter[0].startkarte == 3 && w.starter[0].startkarteEsv == 4
                && vorliegendeStartkarte(w.turniere[0], w.starter[0]) == 4);
        QVERIFY(x && x->stand == Abrufstand::Uebernommen && x->kuerzel == "VR" && x->version == 2 && x->einsatz.size() == 2 && x->ersatz.size() == 1
                && x->erstelltAm == "2027-03-13T13:41:07+01:00");
        QVERIFY(y && y->stand == Abrufstand::Konflikt && y->meldung == k.meldung && letzteAufstellung(w.turniere[0], 7)->version == 2);
    }
};

QTEST_GUILESS_MAIN(TstAufstellung)
#include "tst_aufstellung.moc"
