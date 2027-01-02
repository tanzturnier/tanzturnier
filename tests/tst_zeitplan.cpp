// Zeitplan (src/kern/zeitplan.*, docs/zeitplan.md): Prüfwerte der Excel-Vorlage,
// Startzeiten, „nicht vor“, Aufteilung je Tanz, Pausenwarnung, Nachführen bei
// geänderten Meldungen, Prognose und Verspätung, Speichern/Laden.
// Turniere und Personen ERFUNDEN.
#include "testregelwerk.h"
#include "daten/speicher.h"
#include "kern/kombiniert.h"
#include "kern/planoptimierung.h"
#include "kern/planregeln.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/uebersicht.h"
#include "kern/programm.h"
#include "kern/zeitplan.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include <set>

using namespace tz;

namespace {

const std::string kTag = "2027-03-13";
std::string um(const std::string &uhr) { return kTag + "T" + uhr + (uhr.size() == 5 ? ":00" : ""); }

void setzePaare(Turnier &t, int paare)
{
    t.meldungen.clear();
    for (int i = 1; i <= paare; ++i) {
        Meldung m;
        m.starterId = t.id * 1000 + i;
        m.startnummer = i;
        t.meldungen.push_back(m);
    }
}
Turnier turnier(int id, int paare, const std::string &form = "OT")
{
    Turnier t;
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.startgruppe = "Hgr.";
    t.startklasse = "A";
    t.turnierart = "Standard";
    t.taenze = {"LW", "TG", "WW", "SF", "QU"};
    t.datum = kTag;
    t.uhrzeit = "10:00";
    t.flaecheId = 1;
    setzePaare(t, paare);
    return t;
}
// Ohne Zuschlag Vorstellung, damit die Zeiten im Kopf nachrechenbar bleiben.
Veranstaltung veranstaltung(std::vector<Turnier> turniere)
{
    Veranstaltung v;
    v.datumVon = v.datumBis = kTag;
    v.regelwerk.tso = "2027";
    v.flaechen = {{1, "A", "", 0, 0, "", 0}, {2, "B", "", 0, 0, "", 0}};
    v.turniere = std::move(turniere);
    v.zeitplan.vorgaben.zuschlagVorstellung = 0;
    return v;
}
Zeitplanposition frei(int id, int minuten, const std::string &titel = "Pause")
{
    Zeitplanposition p;
    p.id = id;
    p.art = Positionsart::FreierBlock;
    p.titel = titel;
    p.dauer = minuten * 60;
    return p;
}
Zeitplanposition rundenposition(int id, int turnierId, const std::string &kennung)
{
    Zeitplanposition p;
    p.id = id;
    p.turnierId = turnierId;
    p.runde = kennung;
    return p;
}
std::vector<std::string> kennungen(const std::vector<Planrunde> &l)
{
    std::vector<std::string> k;
    for (const auto &r : l)
        k.push_back(r.kennung);
    return k;
}
// Positionen eines Tages als Text, freie Blöcke mit Titel.
std::vector<std::string> folge(const Zeitplantag &t)
{
    std::vector<std::string> l;
    for (const auto &p : t.positionen)
        l.push_back(p.art == Positionsart::FreierBlock ? p.titel
                    : std::to_string(p.turnierId) + ":" + (p.art == Positionsart::Siegerehrung ? "ehrung" : p.runde)
                          + (p.tanz >= 0 ? "/" + std::to_string(p.tanz) : ""));
    return l;
}
int idVon(const Veranstaltung &v, const std::string &was)
{
    for (const auto &t : v.zeitplan.tage) {
        const auto f = folge(t);
        for (size_t i = 0; i < f.size(); ++i)
            if (f[i] == was)
                return t.positionen[i].id;
    }
    return 0;
}
void legeRundeAn(Turnier &t, Rundenart art, int paare, int weiter)
{
    Runde r;
    r.art = art;
    for (int i = 1; i <= paare; ++i)
        r.startnummern.push_back(i);
    r.zuQualifizieren = weiter;
    t.runden.push_back(r);
}

// Eine Fläche, vier freie Blöcke zu je 30 Minuten ab 10:00, veröffentlicht.
Veranstaltung vierBloecke()
{
    Veranstaltung v = veranstaltung({});
    v.zeitplan.tage = {{kTag, 1, "10:00", {frei(1, 30, "a"), frei(2, 30, "b"), frei(3, 30, "c"), frei(4, 30, "d")}}};
    veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
    return v;
}
using Stand = Prognosezeit::Stand;

} // namespace

class TstZeitplan : public QObject
{
    Q_OBJECT

private slots:
    void rundenstationenMitStand()
    {
        using Z = Turnierzustand;
        Turnier t = turnier(1, 14, "WDSF WM");
        t.startgruppe = "Adult";
        t.turnierart = "Latein";
        t.taenze = {"SB"};
        Veranstaltung v = veranstaltung({t});
        v.regelwerk.wdsf = "2027";
        Turnier &x = v.turniere[0];
        QVERIFY(rundenstationen(v, x).empty()); // vor der ersten Runde ändert der Check-in die Folge noch

        Runde vr;
        vr.art = Rundenart::Vorrunde;
        for (int i = 1; i <= 14; ++i)
            vr.startnummern.push_back(i);
        x.runden.push_back(vr);
        x.ablauf.zustand = Ablaufzustand::Laeuft;
        x.ablauf.schritt = Ablaufschritt::Wertung;
        x.ablauf.runde = 0;
        auto stand = [&] {
            std::vector<Z> r;
            for (const auto &s : rundenstationen(v, x))
                r.push_back(s.zustand);
            return r;
        };
        auto s = rundenstationen(v, x);
        QVERIFY(s.size() >= 2);
        QCOMPARE(s.front().rundenIndex, 0);
        QCOMPARE(s.front().paare, 14);
        QCOMPARE(s.back().kennung, std::string("endrunde"));
        QCOMPARE(s.back().rundenIndex, -1);
        QVERIFY(stand().front() == Z::Laeuft && stand().back() == Z::NichtBegonnen);

        // Endrunde angelegt, dann zurück zur Korrektur der Vorrunde: Die beendete bleibt abgeschlossen.
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {1, 2, 3, 4, 5, 6};
        x.runden[0].beendet = "2027-03-13T11:00:00";
        x.runden.push_back(er);
        x.ablauf.runde = 1;
        QVERIFY((stand() == std::vector<Z>{Z::Abgeschlossen, Z::Laeuft}));
        x.ablauf.runde = 0;
        QVERIFY((stand() == std::vector<Z>{Z::Laeuft, Z::NichtBegonnen}));
        x.runden[1].beendet = "2027-03-13T12:00:00";
        QVERIFY((stand() == std::vector<Z>{Z::Laeuft, Z::Abgeschlossen}));
        x.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY((stand() == std::vector<Z>{Z::Abgeschlossen, Z::Abgeschlossen}));
        x.ablauf.zustand = Ablaufzustand::Ausgefallen; // kein Plan mehr, die Runden bleiben sichtbar
        x.runden[1].beendet.clear();
        QVERIFY((stand() == std::vector<Z>{Z::Abgeschlossen, Z::Ausgefallen}));
        // Ohne geführten Ablauf ist die letzte Runde die laufende.
        x.ablauf = {};
        QVERIFY((stand() == std::vector<Z>{Z::Abgeschlossen, Z::Laeuft}));
    }
    // --- Berechnung ----------------------------------------------------------

    void pruefwerteDerExcel()
    {
        QCOMPARE(rundendauer(5, 3, 132, 0), 33 * 60); // 5 × 3 × 2,2
        QCOMPARE(rundendauer(5, 1, 150, 0) + 600, 23 * 60); // Finale 12,5 → 13, Siegerehrung 10
        QCOMPARE(rundendauer(3, 1, 90, 0), 5 * 60); // General Look 4,5 → 5
        QCOMPARE(rundendauer(5, 3, 120, 180), 33 * 60); // Zuschlag nach dem Aufrunden
        QCOMPARE(rundendauer(3, 1, 90, 180), 8 * 60);
        QCOMPARE(rundendauer(0, 3, 120, 0), 0);
    }

    void donnerstagDerExcel()
    {
        QSKIP("Prüfwert „Donnerstag 16:45 bis 23:53“ offen: die Zeilen der Excel-Vorlage liegen nicht vor.");
    }

    void aufgeteilteRundeOhneMehrfacheRundung()
    {
        int summe = 0;
        for (int i = 0; i < 5; ++i)
            summe += tanzdauer(13, 132, 0);
        QCOMPARE(summe, 143 * 60); // nicht 5 × 29 = 145
        QCOMPARE(summe, rundendauer(5, 13, 132, 0));
    }

    void rundenUndDauernAusMeldungen()
    {
        // 20 Paare: Vorrunde 20 (3 Gruppen), Zwischenrunde, Endrunde.
        Veranstaltung v = veranstaltung({turnier(1, 20)});
        const auto r = planrunden(v, v.turniere[0]);
        QCOMPARE(kennungen(r), (std::vector<std::string>{"vorrunde", "zwischenrunde-1", "endrunde"}));
        QCOMPARE(r[0].paare, 20);
        QCOMPARE(r[0].gruppen, 3);
        v.zeitplan.vorgaben.zuschlagVorstellung = 180;
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        const auto e = berechneZeitplan(v);
        QCOMPARE(e.zeit(idVon(v, "1:vorrunde"))->dauer, (5 * 3 * 2 + 3) * 60);
        QCOMPARE(e.zeit(idVon(v, "1:endrunde"))->dauer, 13 * 60);
        QCOMPARE(e.zeit(idVon(v, "1:ehrung"))->dauer, 10 * 60);

        v.turniere[0].zeitvorgaben.faktorErsteRunde = 132;
        v.turniere[0].zeitvorgaben.paareJeGruppe = 10;
        QCOMPARE(berechneZeitplan(v).zeit(idVon(v, "1:vorrunde"))->dauer, (5 * 2 * 132 / 60 + 3) * 60);
        // Von Hand: Gruppen, Tänze, Dauer.
        Zeitplanposition &p = *findePosition(v.zeitplan, idVon(v, "1:vorrunde"));
        p.gruppen = 4;
        p.taenze = {"LW", "TG", "WW", "QU"};
        v.turniere[0].zeitvorgaben = {};
        QCOMPARE(berechneZeitplan(v).zeit(p.id)->dauer, (4 * 4 * 2 + 3) * 60);
        p.dauer = 1234;
        QCOMPARE(berechneZeitplan(v).zeit(p.id)->dauer, 1234);
    }

    // Bis zum Check-in rechnet der Plan mit der erwarteten Zahl, solange weniger gemeldet sind.
    void erwartetePaare()
    {
        Veranstaltung v = veranstaltung({turnier(1, 0), turnier(2, 20)});
        Turnier &t = v.turniere[0];
        t.erwartetePaare = 20;
        const auto soll = planrunden(v, v.turniere[1]), ist = planrunden(v, t);
        QCOMPARE(ist.size(), soll.size());
        for (std::size_t i = 0; i < ist.size(); ++i) {
            QCOMPARE(ist[i].kennung, soll[i].kennung);
            QCOMPARE(ist[i].paare, soll[i].paare);
            QVERIFY(ist[i].erwartet && !soll[i].erwartet);
            QVERIFY(!ist[i].vorlaeufig && !soll[i].vorlaeufig);
        }
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(berechneZeitplan(v).zeiten.front().erwartet);
        QVERIFY(t.meldungen.empty());
        Veranstaltung w;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(w.turniere[0].erwartetePaare, 20);
        QVERIFY(!turnierNachJson(v.turniere[1]).contains(QLatin1String("erwartetePaare")));
        setzePaare(t, 5);
        QVERIFY(rechnetMitErwarteten(t)); // erst fünf von zwanzig
        QCOMPARE(planrunden(v, t).front().paare, 20);
        setzePaare(t, 20);
        QVERIFY(!rechnetMitErwarteten(t));
        setzePaare(t, 5);
        t.ablauf.schritt = Ablaufschritt::Checkin;
        QVERIFY(!rechnetMitErwarteten(t));
        QCOMPARE(planrunden(v, t).front().paare, 5);
        setzePaare(t, 0);
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QVERIFY(planrunden(v, t).empty());
    }

    // Anlass: Veranstaltung frisch aus der ESV, Anfangszeiten stehen fest, gemeldet ist erst bei
    // den ersten Turnieren. Der erste Plan muss trotzdem alle Turniere enthalten.
    void ersterPlanMitTurnierenOhneMeldungen()
    {
        const std::vector<std::string> zeiten{"10:00", "10:40", "11:50", "12:30", "13:45", "14:05", "14:50",
                                              "15:10", "15:55", "16:20", "17:10", "17:35", "18:30", "18:50"};
        std::vector<Turnier> l;
        for (std::size_t i = 0; i < zeiten.size(); ++i) {
            l.push_back(turnier(static_cast<int>(i) + 1, i < 2 ? 3 : i == 2 ? 6 : i == 3 ? 1 : 0));
            l.back().uhrzeit = zeiten[i];
        }
        Veranstaltung v = veranstaltung(l);
        for (const Turnier &t : l)
            QVERIFY2(planeTurnierEin(v, t.id, kTag, 1), t.titel.c_str());
        const auto e = berechneZeitplan(v);
        for (std::size_t i = 0; i < zeiten.size(); ++i) {
            const int id = idVon(v, std::to_string(i + 1) + ":vorrunde");
            QVERIFY(id > 0);
            const Planzeit &z = *e.zeit(id);
            QVERIFY(!z.ohneRunde && z.dauer > 0);
            QCOMPARE(z.vorlaeufig, i >= 3);
            QVERIFY(!z.erwartet);
            QVERIFY(z.start >= um(zeiten[i])); // nie vor der angekündigten Zeit
            if (i > 0)
                QCOMPARE(findePosition(v.zeitplan, id)->nichtVor, zeiten[i]);
        }
        // Nach einer Lücke beginnt das Turnier genau zur Anfangszeit.
        QCOMPARE(e.zeit(idVon(v, "4:vorrunde"))->start, um("12:30"));
        QCOMPARE(e.zeit(idVon(v, "5:vorrunde"))->start, um("13:45"));
        QVERIFY(pruefeZeitplan(v).empty());
        // Die Rechengröße wird nirgends eingetragen.
        QCOMPARE(v.turniere.back().erwartetePaare, 0);
        QVERIFY(v.turniere.back().meldungen.empty());
    }

    void vorlaeufigerPlanWaechstMitDenMeldungen()
    {
        using Art = Planabweichung::Art;
        Veranstaltung v = veranstaltung({turnier(2, 6), turnier(1, 0)});
        v.turniere[1].uhrzeit = "14:00";
        QVERIFY(planeTurnierEin(v, 2, kTag, 1));
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        Turnier &t = v.turniere[1];
        const Zeitplan vorher = v.zeitplan;
        const int erste = idVon(v, "1:vorrunde");
        const auto zeit = [&] { return *berechneZeitplan(v).zeit(erste); };
        QVERIFY(zeit().vorlaeufig);

        setzePaare(t, 1); // eine einzelne Meldung wirft das Turnier nicht aus dem Plan
        QVERIFY(zeit().vorlaeufig && !zeit().ohneRunde);
        setzePaare(t, 3);
        QVERIFY(!zeit().vorlaeufig);
        QCOMPARE(zeit().paare, 3);
        QVERIFY(pruefeZeitplan(v).empty());
        setzePaare(t, 20); // drei Gruppen und eine Zwischenrunde mehr
        QCOMPARE(zeit().paare, 20);
        QCOMPARE(zeit().dauer, 30 * 60);
        QCOMPARE(zeit().start, um("14:00"));
        QCOMPARE(v.zeitplan, vorher); // nichts still umgebaut
        const auto a = pruefeZeitplan(v);
        QCOMPARE(a.size(), size_t(1));
        QVERIFY(a[0].art == Art::Fehlt && a[0].runde == "zwischenrunde-1");
        QVERIFY(uebernimmAbweichung(v, a[0]));
        QVERIFY(pruefeZeitplan(v).empty());
        QCOMPARE(findePosition(v.zeitplan, erste)->nichtVor, std::string("14:00"));
    }

    void vorlaeufigNurSolangeMeldungenKommen()
    {
        Veranstaltung v = veranstaltung({turnier(1, 3)});
        Turnier &t = v.turniere[0];
        const auto vorlaeufig = [&] {
            const auto l = planrunden(v, t);
            return !l.empty() && l.front().vorlaeufig;
        };
        t.meldungen[0].status = t.meldungen[1].status = Meldestatus::Abgemeldet;
        QVERIFY(vorlaeufig()); // Abmeldung lange vorher
        t.ablauf.schritt = Ablaufschritt::Checkin;
        QVERIFY(planrunden(v, t).empty()); // am Turniertag ist das Feld zu klein
        setzePaare(t, 0);
        QVERIFY(vorlaeufig()); // Nachmeldungen am Check-in
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QVERIFY(planrunden(v, t).empty());
        t.ablauf.schritt = Ablaufschritt::Pruefung;
        t.ablauf.zustand = Ablaufzustand::Ausgefallen;
        QVERIFY(planrunden(v, t).empty());
        // Wo die Rundentabelle endet, ist das Feld zu groß, nicht unbekannt.
        t.ablauf.zustand = {};
        setzePaare(t, 250);
        for (const Planrunde &r : planrunden(v, t))
            QVERIFY(!r.vorlaeufig);
    }

    // Jede Art, die mit Meldungen Runden hat, hat auch ohne welche vorläufige.
    void vorlaeufigInAllenWettbewerbsarten()
    {
        int geprueft = 0;
        Veranstaltung v = veranstaltung({turnier(1, 0)});
        for (const std::string &verband : {"DTV", "WDSF", "TAF"}) {
            Turnier kopf = turnier(1, 0, verband == "WDSF" ? "WDSF Open" : "OT");
            kopf.verband = verband == "TAF" ? "TAF" : "";
            for (const Wettbewerbsart &art : regelnDesTurniers(v, kopf).wettbewerbsarten)
                for (const Turnierform &form : art.turnierformen)
                    for (const std::string &gruppe : art.startgruppen.empty() ? std::vector<std::string>{""} : art.startgruppen) {
                        Turnier &t = v.turniere[0];
                        t = kopf;
                        t.wettbewerbsart = art.name;
                        t.turnierform = form.name;
                        t.startgruppe = gruppe;
                        if (verband == "WDSF")
                            t.zulassung = "WDSF";
                        bool moeglich = false;
                        for (int n = 2; n <= 40 && !moeglich; ++n) {
                            setzePaare(t, n);
                            const auto l = planrunden(v, t);
                            moeglich = !l.empty() && !l.front().vorlaeufig;
                        }
                        setzePaare(t, 0);
                        const auto l = planrunden(v, t);
                        const std::string wer = verband + " " + art.name + " " + form.name + " " + gruppe;
                        QVERIFY2(!moeglich || (!l.empty() && l.front().vorlaeufig), wer.c_str());
                        geprueft += moeglich;
                    }
        }
        QVERIFY2(geprueft > 50, std::to_string(geprueft).c_str());
    }

    void paareJeGruppeFlaecheTurnierRunde()
    {
        Veranstaltung v = veranstaltung({turnier(1, 24)}); // Vorrunde 24, Zwischenrunde 12
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        const int vr = idVon(v, "1:vorrunde"), zr = idVon(v, "1:zwischenrunde-1");
        auto gruppen = [&](int id) { return berechneZeitplan(v).zeit(id)->gruppen; };
        QCOMPARE(gruppen(vr), 3); // Veranstaltung: 8
        v.flaechen[0].maxPaare = 12;
        QCOMPARE(gruppen(vr), 2);
        QCOMPARE(gruppen(zr), 1);
        QCOMPARE(planrunden(v, v.turniere[0])[0].gruppen, 2);
        v.turniere[0].zeitvorgaben.paareJeGruppe = 6; // Turnier vor Fläche
        QCOMPARE(gruppen(vr), 4);
        QCOMPARE(gruppen(zr), 2);
        findePosition(v.zeitplan, vr)->paareJeGruppe = 5; // Runde vor Turnier, nur diese
        QCOMPARE(gruppen(vr), 5);
        QCOMPARE(gruppen(zr), 2);
        QCOMPARE(berechneZeitplan(v).zeit(vr)->dauer, 5 * 5 * 2 * 60);
        QVERIFY(teileJeTanz(v, vr));
        QCOMPARE(gruppen(idVon(v, "1:vorrunde/3")), 5);
        QVERIFY(fasseTaenzeZusammen(v, vr));
        findePosition(v.zeitplan, vr)->gruppen = 7; // Gruppenzahl von Hand gewinnt
        QCOMPARE(gruppen(vr), 7);

        // Es zählt die Fläche im Plan, nicht die am Turnier.
        findePosition(v.zeitplan, vr)->gruppen = findePosition(v.zeitplan, vr)->paareJeGruppe = 0;
        v.turniere[0].zeitvorgaben = {};
        v.flaechen[1].maxPaare = 4;
        v.zeitplan.tage[0].flaecheId = 2;
        QCOMPARE(gruppen(vr), 6);
    }

    void verschieben()
    {
        Veranstaltung v = vierBloecke();
        auto stand = [&](int fl) { return folge(zeitplantag(v.zeitplan, kTag, fl)); };
        QVERIFY(verschiebePositionen(v, {4, 2}, kTag, 1, 1)); // behalten ihre Reihenfolge
        QCOMPARE(stand(1), (std::vector<std::string>{"b", "d", "a", "c"}));
        QVERIFY(verschiebePositionen(v, {2, 4}, kTag, 1, 4)); // Ziel in der Auswahl: bleibt
        QCOMPARE(stand(1), (std::vector<std::string>{"b", "d", "a", "c"}));
        QVERIFY(verschiebePositionen(v, {1}, kTag, 2, 0));
        QCOMPARE(stand(1), (std::vector<std::string>{"b", "d", "c"}));
        QCOMPARE(stand(2), (std::vector<std::string>{"a"}));
        QVERIFY(!verschiebePositionen(v, {99}, kTag, 1, 0));
        QVERIFY(!verschiebePositionen(v, {1}, kTag, 1, 99));

        const int neu = fuegePositionEin(v, frei(0, 10, "e"), kTag, 1, 3);
        QCOMPARE(neu, 5);
        QCOMPARE(stand(1), (std::vector<std::string>{"b", "d", "e", "c"}));
        // Begonnenes steht fest, davor kommt nichts mehr.
        QVERIFY(startePosition(v, 4, um("10:30")));
        QVERIFY(istFest(v, 4) && !istFest(v, 3));
        QVERIFY(!verschiebePositionen(v, {4}, kTag, 1, 0));
        QVERIFY(!verschiebePositionen(v, {3}, kTag, 1, 2));
        QCOMPARE(fuegePositionEin(v, frei(0, 10), kTag, 1, 4), 0);
        QVERIFY(verschiebePositionen(v, {3}, kTag, 1, neu));
        QCOMPARE(stand(1), (std::vector<std::string>{"b", "d", "c", "e"}));
        QCOMPARE(entfernePositionen(v, {4, 3, 99}), 1);
        QCOMPARE(stand(1), (std::vector<std::string>{"b", "d", "e"}));
    }

    void verstoesseBeimPlanen()
    {
        Veranstaltung v = veranstaltung({turnier(1, 12), turnier(2, 12)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1)); // Vorrunde, Pause, Endrunde, Ehrung
        QVERIFY(planverstoesse(v).empty());
        const int vr = idVon(v, "1:vorrunde"), er = idVon(v, "1:endrunde"), eh = idVon(v, "1:ehrung");
        const Veranstaltung gut = v;
        QVERIFY(verschiebePositionen(v, {er}, kTag, 1, vr)); // Endrunde vor die Vorrunde
        auto n = neuerVerstoss(gut, v);
        QVERIFY(n && n->art == Planverstoss::Art::Reihenfolge && n->runde == "endrunde" && n->vorherigeId == vr);
        QVERIFY(!neuerVerstoss(v, v)); // bestehender Verstoß hindert nicht
        QVERIFY(!neuerVerstoss(v, gut));
        v = gut;
        QVERIFY(verschiebePositionen(v, {eh}, kTag, 1, er)); // Ehrung vor der Endrunde
        n = neuerVerstoss(gut, v);
        QVERIFY(n && n->runde.empty());
        v = gut; // gleichzeitig auf der anderen Fläche
        zeitplantag(v.zeitplan, kTag, 2).beginn = "10:00";
        QVERIFY(verschiebePositionen(v, {er}, kTag, 2, 0));
        n = neuerVerstoss(gut, v);
        QVERIFY(n && n->art == Planverstoss::Art::Reihenfolge);
        zeitplantag(v.zeitplan, kTag, 2).beginn = "15:00";
        n = neuerVerstoss(gut, v);
        QVERIFY(n && n->runde.empty()); // jetzt liegt die Ehrung vor der Endrunde
        v = gut; // ohne Uhrzeiten zählt die Reihenfolge
        v.zeitplan.tage[0].beginn.clear();
        const Veranstaltung ohneZeit = v;
        QVERIFY(verschiebePositionen(v, {er}, kTag, 1, vr));
        QVERIFY(neuerVerstoss(ohneZeit, v));

        // Das ganze Turnier samt seiner Pause, ohne fremde freie Blöcke.
        v = gut;
        QVERIFY(planeTurnierEin(v, 2, kTag, 1));
        fuegePositionEin(v, frei(0, 5, "Show"), kTag, 1, idVon(v, "2:vorrunde"));
        const auto alle = positionenMitPausen(v.zeitplan, 1);
        QCOMPARE(alle.size(), size_t(4));
        QVERIFY(verschiebePositionen(v, alle, kTag, 2, 0));
        QCOMPARE(folge(zeitplantag(v.zeitplan, kTag, 2)),
                 (std::vector<std::string>{"1:vorrunde", "Pause", "1:endrunde", "1:ehrung"}));
    }

    void ueberschneidungen()
    {
        Veranstaltung v = veranstaltung({turnier(1, 12), turnier(2, 12)});
        v.turniere[0].wertungsrichterIds = {1, 2, 3};
        v.turniere[1].wertungsrichterIds = {3, 4, 5};
        v.turniere[1].meldungen[0].starterId = v.turniere[0].meldungen[4].starterId;
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(planeTurnierEin(v, 2, kTag, 2));
        auto l = pruefeUeberschneidungen(v);
        QCOMPARE(l.size(), size_t(2)); // Vorrunden und Endrunden
        QCOMPARE(l[0].wertungsrichterIds, (std::vector<int>{3}));
        QCOMPARE(l[0].starterIds, (std::vector<int>{1005}));
        zeitplantag(v.zeitplan, kTag, 2).beginn = "18:00";
        QVERIFY(pruefeUeberschneidungen(v).empty());
        zeitplantag(v.zeitplan, kTag, 2).beginn = "10:00";
        v.turniere[1].wertungsrichterIds = {4, 5};
        v.turniere[1].meldungen[0].status = Meldestatus::Abgemeldet;
        QVERIFY(pruefeUeberschneidungen(v).empty());
    }

    void gruppenvorschlagBeimAuslosen()
    {
        Veranstaltung v = veranstaltung({turnier(1, 24)});
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 24, 12);
        const auto vorschlag = [&] { return gruppenvorschlag(v, v.turniere[0], 0); };
        QCOMPARE(vorschlag(), standardGruppenzahl(24)); // ohne Vorgaben wie bisher
        v.flaechen[0].maxPaare = 12;
        QCOMPARE(vorschlag(), 2);
        v.turniere[0].zeitvorgaben.paareJeGruppe = 6;
        QCOMPARE(vorschlag(), 4);
        QVERIFY(planeTurnierEin(v, 1, kTag, 2));
        findePosition(v.zeitplan, idVon(v, "1:vorrunde"))->paareJeGruppe = 5;
        QCOMPARE(vorschlag(), 5);
        findePosition(v.zeitplan, idVon(v, "1:vorrunde"))->gruppen = 3;
        QCOMPARE(vorschlag(), 3);
        v.turniere[0].zeitvorgaben = {};
        v.flaechen[1].maxPaare = 4; // Fläche im Plan, nicht die am Turnier
        findePosition(v.zeitplan, idVon(v, "1:vorrunde"))->gruppen = 0;
        findePosition(v.zeitplan, idVon(v, "1:vorrunde"))->paareJeGruppe = 0;
        QCOMPARE(vorschlag(), 6);
    }

    void abweichungVomVeroeffentlichten()
    {
        Veranstaltung v = vierBloecke();
        QVERIFY(!abweichendVomVeroeffentlichten(v));
        findePosition(v.zeitplan, 1)->dauer = 60;
        QVERIFY(abweichendVomVeroeffentlichten(v));
        QCOMPARE(QString::fromStdString(planrundenName("zwischenrunde-2")), QStringLiteral("2. Zwischenrunde"));
    }

    void generalLookUndSternchen()
    {
        Veranstaltung v = veranstaltung({turnier(1, 6)});
        const auto r = planrunden(v, v.turniere[0]);
        QCOMPARE(kennungen(r), (std::vector<std::string>{"vorrunde", "endrunde"}));
        QVERIFY(r[0].generalLook);
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        const auto e = berechneZeitplan(v);
        QCOMPARE(e.zeiten[0].dauer, 8 * 60); // 5 × 1 × 1,5 = 7,5
        // Nach dem General Look 5 statt 10 Minuten Pause, schon in der Planung.
        QCOMPARE(e.zeiten[1].dauer, pausenvorgabe(v.turniere[0], GeplanteRunde{Rundenart::Vorrunde, 6, 0, true}, tso("2027")).minuten * 60);
        QCOMPARE(e.zeiten[1].dauer, 5 * 60);
        QVERIFY(e.warnungen.empty());

        // Gesetzte tanzen die erste Runde nicht mit.
        Turnier dm = turnier(2, 48, "DM");
        for (int i = 0; i < 8; ++i)
            dm.meldungen[i].gesetztFuerRunde = 2;
        QCOMPARE(planrunden(v, dm).front().paare, 40);
        QCOMPARE(planrunden(v, dm).front().gruppen, 5);
    }

    void fortlaufendUndNichtVor()
    {
        Veranstaltung v = vierBloecke();
        auto &pos = v.zeitplan.tage[0].positionen;
        pos[2].nichtVor = "11:30";
        pos[1].nichtVor = "09:00"; // schon vorbei: ohne Wirkung
        const auto e = berechneZeitplan(v);
        QCOMPARE(e.zeiten[0].start, um("10:00"));
        QCOMPARE(e.zeiten[1].start, um("10:30"));
        QCOMPARE(e.zeiten[1].ende, um("11:00"));
        QCOMPARE(e.zeiten[2].start, um("11:30"));
        QCOMPARE(e.zeiten[3].start, um("12:00"));
        // Über Mitternacht; ohne Beginn keine Uhrzeiten, aber Dauern.
        v.zeitplan.tage[0].beginn = "23:45";
        QCOMPARE(berechneZeitplan(v).zeiten[1].start, std::string("2027-03-14T00:15:00"));
        v.zeitplan.tage[0].beginn.clear();
        QCOMPARE(berechneZeitplan(v).zeiten[1].start, std::string());
        QCOMPARE(berechneZeitplan(v).zeiten[1].dauer, 1800);
    }

    void aufteilungJeTanz()
    {
        Veranstaltung v = veranstaltung({turnier(1, 100)}); // 13 Gruppen
        v.zeitplan.vorgaben.faktorErsteRunde = 132;
        v.zeitplan.vorgaben.zuschlagVorstellung = 180;
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        const int id = idVon(v, "1:vorrunde");
        auto e = berechneZeitplan(v);
        QCOMPARE(e.zeit(id)->gruppen, 13);
        QVERIFY(e.zeit(id)->aufteilungVorgeschlagen);
        QVERIFY(!e.zeit(idVon(v, "1:endrunde"))->aufteilungVorgeschlagen);
        const std::string danach = e.zeiten[1].start;
        findePosition(v.zeitplan, id)->nichtVor = "10:00";

        QVERIFY(teileJeTanz(v, id));
        QVERIFY(!teileJeTanz(v, id));
        const auto &pos = v.zeitplan.tage[0].positionen;
        for (int i = 0; i < 5; ++i) {
            QCOMPARE(pos[i].art, Positionsart::Tanz);
            QCOMPARE(pos[i].tanz, i);
            QCOMPARE(pos[i].nichtVor.empty(), i > 0);
        }
        e = berechneZeitplan(v);
        QCOMPARE(e.zeiten[0].dauer, 13 * 132 + 180); // Zuschlag am ersten Tanz
        QCOMPARE(e.zeiten[1].dauer, 13 * 132);
        QCOMPARE(e.zeiten[1].start, um("10:31:36"));
        QCOMPARE(e.zeiten[5].start, danach);
        QVERIFY(pruefeZeitplan(v).empty());

        QVERIFY(fasseTaenzeZusammen(v, pos[3].id));
        QCOMPARE(berechneZeitplan(v).zeit(id)->dauer, (143 + 3) * 60);
        QCOMPARE(v.zeitplan.tage[0].positionen[0].nichtVor, std::string("10:00"));

        // Übersteuerte Dauer bleibt in der Summe erhalten.
        findePosition(v.zeitplan, id)->dauer = 1001;
        QVERIFY(teileJeTanz(v, id));
        QVERIFY(fasseTaenzeZusammen(v, id));
        QCOMPARE(findePosition(v.zeitplan, id)->dauer, 1001);
    }

    void pausenwarnung()
    {
        Veranstaltung v = veranstaltung({turnier(1, 20)});
        v.zeitplan.tage = {{kTag, 1, "10:00",
                            {rundenposition(1, 1, "vorrunde"), frei(2, 9), rundenposition(3, 1, "zwischenrunde-1"),
                             frei(4, 10), rundenposition(5, 1, "endrunde")}}};
        auto w = berechneZeitplan(v).warnungen;
        QCOMPARE(w.size(), size_t(1));
        QCOMPARE(w[0], (Pausenwarnung{3, 1, 9, 10, false}));
        v.turniere[0].turnierform = "DM";
        QVERIFY(berechneZeitplan(v).warnungen[0].pflicht);
        // Auch über Flächen hinweg: Endrunde gleichzeitig mit der Zwischenrunde.
        auto &a = v.zeitplan.tage[0].positionen;
        a[1].dauer = 600;
        const auto er = a.back();
        a.pop_back();
        v.zeitplan.tage.push_back({kTag, 2, "10:40", {er}});
        w = berechneZeitplan(v).warnungen; // Zwischenrunde 10:40 bis 11:00
        QCOMPARE(w.size(), size_t(1));
        QCOMPARE(w[0].positionId, 5);
        QCOMPARE(w[0].istMinuten, -20);
    }

    // --- Regeln prüfen und optimieren ----------------------------------------

    void regelnWdsf()
    {
        auto befunde = [](const Veranstaltung &v, Planregel r) { return pruefePlanregeln(v)[static_cast<size_t>(r)].befunde; };
        // Junior II, 12 Paare: Vorrunde und Endrunde, Pflichtpause 20 Minuten.
        Turnier t = turnier(1, 12, "WDSF Open");
        t.startgruppe = "Junior II";
        t.uhrzeit = "21:30";
        Veranstaltung v = veranstaltung({t});
        v.regelwerk.wdsf = "2027";
        v.zeitplan.tage = {{kTag, 1, "21:30", {rundenposition(1, 1, "vorrunde"), frei(2, 19), rundenposition(3, 1, "endrunde")}}};
        auto b = befunde(v, Planregel::Rundenpause);
        QCOMPARE(b.size(), size_t(1));
        QVERIFY(b[0].verstoss && b[0].positionId == 3);
        v.zeitplan.tage[0].positionen[1].dauer = 20 * 60;
        QVERIFY(befunde(v, Planregel::Rundenpause).empty());
        // WM: 30 Minuten vor dem Finale.
        v.turniere[0].turnierform = "WDSF WM";
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 12, 6);
        legeRundeAn(v.turniere[0], Rundenart::Endrunde, 6, 0);
        b = befunde(v, Planregel::Rundenpause);
        QCOMPARE(b.size(), size_t(1));
        QVERIFY(b[0].text.find("20 von 30") != std::string::npos);
        v.turniere[0].runden.clear();
        v.turniere[0].turnierform = "WDSF Open";

        // Finale bis 23 Uhr (Junior II), 22 Uhr (Junior I), 21 Uhr (Juvenile).
        const Planzeit er = *berechneZeitplan(v).zeit(3);
        QVERIFY(er.ende < um("23:00") && er.ende > um("22:00"));
        QVERIFY(befunde(v, Planregel::Endzeit).empty());
        v.turniere[0].startgruppe = "Junior I";
        b = befunde(v, Planregel::Endzeit);
        QCOMPARE(b.size(), size_t(1));
        QVERIFY(b[0].verstoss && b[0].text.find("22:00") != std::string::npos);
        QCOMPARE(endzeitDesTurniers(v.turniere[0]), std::string("22:00"));
        v.turniere[0].startgruppe = "Juvenile II";
        QCOMPARE(endzeitDesTurniers(v.turniere[0]), std::string("21:00"));
        v.turniere[0].turnierform = "OT"; // die TSO nennt keine Uhrzeit
        QVERIFY(endzeitDesTurniers(v.turniere[0]).empty());
    }

    void regelnDtv()
    {
        auto regel = [](const Veranstaltung &v, Planregel r) { return pruefePlanregeln(v)[static_cast<size_t>(r)]; };
        Turnier t = turnier(1, 12);
        t.startgruppe = "Jun. II";
        Veranstaltung v = veranstaltung({t});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QCOMPARE(zaehleBefunde(pruefePlanregeln(v)).verstoesse, 0);
        QCOMPARE(zaehleBefunde(pruefePlanregeln(v)).hinweise, 0);
        QCOMPARE(regel(v, Planregel::Endzeit).geprueft, 0);
        QCOMPARE(regel(v, Planregel::Teilung).geprueft, 1);
        // Früher als angekündigt.
        v.zeitplan.tage[0].beginn = "09:45";
        QCOMPARE(regel(v, Planregel::Ankuendigung).befunde.size(), size_t(1));
        // Eingetragene Uhrzeit nicht zu halten.
        Zeitplanposition &er = *findePosition(v.zeitplan, idVon(v, "1:endrunde"));
        er.nichtVor = "09:50";
        auto b = regel(v, Planregel::FesteZeit).befunde;
        QCOMPARE(b.size(), size_t(1));
        QVERIFY(!b[0].verstoss && b[0].positionId == er.id);
        er.nichtVor = "12:00";
        QVERIFY(regel(v, Planregel::FesteZeit).befunde.empty());
        // Endrunde am nächsten Tag.
        QVERIFY(verschiebePositionen(v, {er.id}, "2027-03-14", 1, 0));
        b = regel(v, Planregel::Teilung).befunde;
        QCOMPARE(b.size(), size_t(1));
        QVERIFY(b[0].verstoss);
    }

    void umziehpause()
    {
        Turnier t = turnier(1, 6);
        t.turnierart = "Kombination";
        t.taenze = {"LW", "TG", "WW", "SF", "QU", "SB", "CC", "RB", "PD", "JV"};
        Veranstaltung v = veranstaltung({t});
        v.zeitplan.tage = {{kTag, 1, "10:00", {rundenposition(1, 1, "endrunde")}}};
        const int id = 1;
        const int dauer = berechneZeitplan(v).zeit(id)->dauer;
        QCOMPARE(dauer, 10 * 150 + 1200);
        QVERIFY(teileJeTanz(v, id));
        const auto f = folge(v.zeitplan.tage[0]);
        QCOMPARE(f.size(), size_t(11));
        QCOMPARE(f[5], std::string("Umziehpause"));
        auto regel = [&] { return pruefePlanregeln(v)[static_cast<size_t>(Planregel::Umziehpause)]; };
        QCOMPARE(regel().geprueft, 1);
        QVERIFY(regel().befunde.empty());
        v.zeitplan.tage[0].positionen[5].dauer = 600;
        QCOMPARE(regel().befunde.size(), size_t(1));
        QVERIFY(fasseTaenzeZusammen(v, id));
        QCOMPARE(folge(v.zeitplan.tage[0]), (std::vector<std::string>{"1:endrunde"}));
        QCOMPARE(berechneZeitplan(v).zeit(id)->dauer, dauer);
        v.turniere[0].zeitvorgaben.umziehpause = 0;
        QCOMPARE(berechneZeitplan(v).zeit(id)->dauer, dauer - 1200);
        // Übersteuerte Dauer bleibt samt Umziehpause in der Summe gleich.
        v.turniere[0].zeitvorgaben.umziehpause.reset();
        findePosition(v.zeitplan, id)->dauer = 3001;
        QVERIFY(teileJeTanz(v, id));
        QCOMPARE(berechneZeitplan(v).zeiten.back().ende, um("10:50:01"));
        QVERIFY(fasseTaenzeZusammen(v, id));
        QCOMPARE(findePosition(v.zeitplan, id)->dauer, 3001);
    }

    void wdsfTenDance()
    {
        // WM über zehn Tänze vor dem Turnier einplanbar: vier Runden, Pausen und Umziehpause stimmen.
        Turnier t = turnier(1, 40, "WDSF WM");
        t.startgruppe = "Adult";
        t.turnierart = "Kombination";
        t.taenze = {"LW", "TG", "WW", "SF", "QU", "SB", "CC", "RB", "PD", "JV"};
        Veranstaltung v = veranstaltung({t});
        v.regelwerk.wdsf = "2027";
        QCOMPARE(kennungen(planrunden(v, v.turniere[0])),
                 (std::vector<std::string>{"vorrunde", "zwischenrunde-1", "zwischenrunde-2", "endrunde"}));
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        // Anzeige nach WDSF, die Kennung bleibt.
        QCOMPARE(planrundenName(v, v.turniere[0], "zwischenrunde-1"), std::string("Viertelfinale"));
        QCOMPARE(planrundenName(v, v.turniere[0], "zwischenrunde-2"), std::string("Halbfinale"));
        QCOMPARE(planrundenName(v, v.turniere[0], "endrunde"), std::string("Endrunde"));
        // Prüfrunde 2026-12-31, UX-3: Zeitplan und Saalanzeige sagten auf Deutsch „2. Zwischenrunde“.
        QCOMPARE(programmrundenName(v, v.turniere[0], "zwischenrunde-1", false, false), std::string("Viertelfinale"));
        QCOMPARE(programmrundenName(v, v.turniere[0], "zwischenrunde-2", false, false), std::string("Halbfinale"));
        QCOMPARE(programmrundenName(v, v.turniere[0], "zwischenrunde-2", false, true), std::string("Semi-final"));
        const auto e = berechneZeitplan(v);
        QCOMPARE(e.zeit(idVon(v, "1:endrunde"))->dauer, 10 * 150 + 1200);
        QCOMPARE(zaehleBefunde(pruefePlanregeln(v)).verstoesse, 0);
        QVERIFY(e.warnungen.empty());
        const auto &l = v.zeitplan.tage[0].positionen; // vor dem Finale 30 Minuten (E.9.1)
        QCOMPARE(l[l.size() - 3].dauer, 30 * 60);
    }

    // Prüfrunde 2026-12-31, AA-4: Zeitplan und „Als Nächstes“ nannten die letzte Zwischenrunde beim DTV „Intermediate round“, Druck und Feed „Semi-final“.
    void letzteZwischenrundeEnglisch()
    {
        Veranstaltung v = veranstaltung({turnier(1, 40, "OT")});
        const Turnier &t = v.turniere[0];
        QCOMPARE(kennungen(planrunden(v, t)), (std::vector<std::string>{"vorrunde", "zwischenrunde-1", "zwischenrunde-2", "endrunde"}));
        const auto name = [&](const char *kennung, bool englisch = true) { return programmrundenName(v, t, kennung, false, englisch); };
        QCOMPARE(name("zwischenrunde-1"), std::string("Intermediate round 1"));
        QCOMPARE(name("zwischenrunde-2"), std::string("Semi-final"));
        QCOMPARE(name("zwischenrunde-2", false), std::string("2. Zwischenrunde"));
        QCOMPARE(name("endrunde"), std::string("Final"));
        // Getanzte Runden: wie Druck und Webseite.
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 40, 12);
        legeRundeAn(v.turniere[0], Rundenart::Zwischenrunde, 12, 6);
        legeRundeAn(v.turniere[0], Rundenart::Endrunde, 6, 0);
        QCOMPARE(name("zwischenrunde-1"), rundenNameEnglisch(t, 1, regelnDesTurniers(v, t)));
        QCOMPARE(name("zwischenrunde-1"), std::string("Semi-final"));
    }

    void optimieren()
    {
        // Vier Turniere hintereinander, jedes wartet seine eigenen Pausen ab.
        std::vector<Turnier> l;
        for (int i = 1; i <= 4; ++i) {
            l.push_back(turnier(i, 20, i == 2 ? "WDSF Open" : "OT"));
            if (i > 1)
                l.back().uhrzeit.clear();
        }
        Veranstaltung v = veranstaltung(l);
        v.regelwerk.wdsf = "2027";
        for (int i = 1; i <= 4; ++i)
            QVERIFY(planeTurnierEin(v, i, kTag, 1));
        const auto o = optimiereZeitplan(v, kTag);
        QVERIFY2(o.besser, o.grund.c_str());
        QCOMPARE(o.flaechen.size(), size_t(1));
        QVERIFY(o.flaechen[0].leerlaufVorher >= 80);
        QVERIFY2(o.flaechen[0].leerlaufNachher <= 10, qPrintable(QString::number(o.flaechen[0].leerlaufNachher)));
        QVERIFY(o.flaechen[0].endeNachher < o.flaechen[0].endeVorher);
        Veranstaltung w = v;
        w.zeitplan = o.plan;
        QCOMPARE(zaehleBefunde(pruefePlanregeln(w)).verstoesse, 0);
        QVERIFY(berechneZeitplan(w).warnungen.empty());
        QVERIFY(pruefeZeitplan(w).empty()); // nichts verloren, nichts doppelt
        const auto f = folge(w.zeitplan.tage[0]); // Siegerehrung bleibt am Finale
        for (size_t i = 1; i < f.size(); ++i)
            if (f[i].ends_with(":ehrung"))
                QCOMPARE(f[i - 1], f[i].substr(0, 2) + "endrunde");
        std::set<int> ids;
        for (const auto &p : w.zeitplan.tage[0].positionen)
            QVERIFY(ids.insert(p.id).second);
        QVERIFY(optimiereZeitplan(v, kTag).plan == o.plan); // wiederholbar

        // Feste Uhrzeiten: weder früher noch später, auch die eines freien Blocks.
        findePosition(v.zeitplan, idVon(v, "3:vorrunde"))->nichtVor = "15:00";
        Zeitplanposition mittag = frei(0, 30, "Mittag");
        mittag.nichtVor = "12:30";
        const int m = fuegePositionEin(v, mittag, kTag, 1, idVon(v, "3:vorrunde"));
        const auto o2 = optimiereZeitplan(v, kTag);
        QVERIFY2(o2.besser, o2.grund.c_str());
        w.zeitplan = o2.plan;
        const auto e = berechneZeitplan(w);
        QCOMPARE(e.zeit(idVon(w, "3:vorrunde"))->start, um("15:00"));
        QCOMPARE(e.zeit(m)->start, um("12:30"));
        QCOMPARE(zaehleBefunde(pruefePlanregeln(w)).verstoesse, 0);

        // Nicht zu halten: Der Vorschlag nennt die Verschiebung.
        findePosition(v.zeitplan, idVon(v, "1:endrunde"))->nichtVor = "10:05";
        const auto o3 = optimiereZeitplan(v, kTag);
        QVERIFY(o3.besser);
        QVERIFY(std::any_of(o3.feste.begin(), o3.feste.end(), [](const Zeitverschiebung &z) { return z.soll == "10:05" && z.spaeterNachher > 0; }));

        // Nach dem ersten Start wird nicht mehr umgeordnet.
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 20, 12);
        QVERIFY(startePosition(v, idVon(v, "1:vorrunde"), um("10:00")));
        QVERIFY(!optimiereZeitplan(v, kTag).besser);
    }

    // R4-DTV-1: „Optimieren“ verschachtelte zwei Formationsligen JMC (TSO I 16.2), und die Regelprüfung sagte nichts.
    void formationenJmcNichtSchachteln()
    {
        std::vector<Turnier> l;
        for (int i = 1; i <= 3; ++i) {
            l.push_back(turnier(i, i == 3 ? 20 : 9));
            if (i < 3) {
                l.back().wettbewerbsart = "FormationJMC";
                l.back().turnierart = "JMC";
                l.back().taenze = {"JMC"};
            }
            if (i > 1)
                l.back().uhrzeit.clear();
        }
        Veranstaltung v = veranstaltung(l);
        const auto regel = [](const Veranstaltung &x) { return pruefePlanregeln(x)[static_cast<size_t>(Planregel::Schachtelung)]; };
        for (int i = 1; i <= 2; ++i)
            QVERIFY(planeTurnierEin(v, i, kTag, 1));
        QCOMPARE(regel(v).geprueft, 2);
        QVERIFY(regel(v).befunde.empty());
        QVERIFY(regel(v).fundstelle == "TSO I 16.2");
        // Nur die beiden Ligen: Verschachteln sparte Zeit, bleibt aber aus.
        const auto o = optimiereZeitplan(v, kTag);
        Veranstaltung w = v;
        if (o.besser)
            w.zeitplan = o.plan;
        QVERIFY2(regel(w).befunde.empty(), qPrintable(QString::fromStdString(folge(w.zeitplan.tage[0]).at(2))));
        // Mit zwei gewöhnlichen Turnieren wird der Tag trotzdem dichter.
        v.turniere.push_back(turnier(4, 20));
        v.turniere.back().uhrzeit.clear();
        for (int i = 3; i <= 4; ++i)
            QVERIFY(planeTurnierEin(v, i, kTag, 1));
        const auto gemischt = optimiereZeitplan(v, kTag);
        QVERIFY2(gemischt.besser, gemischt.grund.c_str());
        w = v;
        w.zeitplan = gemischt.plan;
        QVERIFY(regel(w).befunde.empty() && pruefeZeitplan(w).empty());
        QCOMPARE(zaehleBefunde(pruefePlanregeln(w)).verstoesse, 0);
        // Von Hand geschachtelt: je Turnier ein Hinweis, kein Verstoß.
        v.turniere.resize(2);
        v.zeitplan.tage = {{kTag, 1, "10:00", {rundenposition(1, 1, "vorrunde"), rundenposition(2, 2, "vorrunde"), frei(3, 15),
                                               rundenposition(4, 1, "endrunde"), rundenposition(5, 2, "endrunde")}}};
        const auto b = regel(v).befunde;
        QCOMPARE(b.size(), size_t(2));
        QVERIFY(!b[0].verstoss && b[0].positionId == 4 && b[0].turnierId == 1 && b[0].text.find("Turnier 2") != std::string::npos);
        // Andere Wettbewerbsarten dürfen verzahnt sein.
        for (Turnier &t : v.turniere)
            t.wettbewerbsart = "Einzel";
        QCOMPARE(regel(v).geprueft, 0);
    }

    void optimierenDoppelstarter()
    {
        // Dieselben Paare in Standard und Latein: beim Verzahnen bleibt Zeit zum Umziehen.
        Turnier st = turnier(1, 12), la = turnier(2, 12), dritte = turnier(3, 20);
        la.taenze = {"SB", "CC", "RB", "PD", "JV"};
        la.meldungen = st.meldungen;
        la.uhrzeit.clear();
        dritte.uhrzeit.clear();
        Veranstaltung v = veranstaltung({st, la, dritte});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(fuegePositionEin(v, frei(0, 30), kTag, 1, 0) > 0);
        QVERIFY(planeTurnierEin(v, 2, kTag, 1));
        QVERIFY(planeTurnierEin(v, 3, kTag, 1));
        const auto o = optimiereZeitplan(v, kTag);
        QVERIFY2(o.besser, o.grund.c_str());
        Veranstaltung w = v;
        w.zeitplan = o.plan;
        const auto e = berechneZeitplan(w);
        for (const auto &p : w.zeitplan.tage[0].positionen)
            for (const auto &r : w.zeitplan.tage[0].positionen)
                if (p.art == Positionsart::Runde && r.art == Positionsart::Runde && p.turnierId == 1 && r.turnierId == 2) {
                    long long pa = 0, pe = 0, ra = 0, re = 0;
                    QVERIFY(zeitpunktInSekunden(e.zeit(p.id)->start, &pa) && zeitpunktInSekunden(e.zeit(p.id)->ende, &pe)
                            && zeitpunktInSekunden(e.zeit(r.id)->start, &ra) && zeitpunktInSekunden(e.zeit(r.id)->ende, &re));
                    QVERIFY(ra - pe >= 1200 || pa - re >= 1200);
                }
    }

    // --- Einplanen und Nachführen --------------------------------------------

    void einplanen()
    {
        Veranstaltung v = veranstaltung({turnier(1, 20), turnier(2, 6), turnier(3, 0)});
        v.turniere[1].uhrzeit = "14:00";
        QCOMPARE(positionenDesTurniers(v, 1).size(), size_t(4));
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(!planeTurnierEin(v, 1, kTag, 2)); // schon eingeplant
        v.turniere[2].ablauf.zustand = Ablaufzustand::Ausgefallen;
        QVERIFY(!planeTurnierEin(v, 3, kTag, 1)); // findet nicht statt
        QCOMPARE(folge(v.zeitplan.tage[0]), (std::vector<std::string>{"1:vorrunde", "Pause", "1:zwischenrunde-1", "Pause",
                                                                       "1:endrunde", "1:ehrung"}));
        QCOMPARE(v.zeitplan.tage[0].beginn, std::string("10:00"));
        QVERIFY(positionenDesTurniers(v, 1).empty());
        QVERIFY(berechneZeitplan(v).warnungen.empty());
        QVERIFY(planeTurnierEin(v, 2, kTag, 1));
        QCOMPARE(berechneZeitplan(v).zeit(idVon(v, "2:vorrunde"))->start, um("14:00"));
        QVERIFY(pruefeZeitplan(v).empty());

        std::set<int> ids;
        for (const auto &p : v.zeitplan.tage[0].positionen)
            QVERIFY(ids.insert(p.id).second);
    }

    void meldungenAendernReihenfolgeBleibt()
    {
        using Art = Planabweichung::Art;
        Veranstaltung v = veranstaltung({turnier(1, 20), turnier(2, 20)});
        auto &tag = zeitplantag(v.zeitplan, kTag, 1);
        tag.beginn = "10:00";
        tag.positionen = {rundenposition(1, 1, "vorrunde"),        rundenposition(2, 2, "vorrunde"),
                          rundenposition(3, 1, "zwischenrunde-1"), rundenposition(4, 2, "zwischenrunde-1"),
                          rundenposition(5, 1, "endrunde"),        rundenposition(6, 2, "endrunde")};
        tag.positionen[4].dauer = 777;
        const auto vorher = v.zeitplan;
        QVERIFY(pruefeZeitplan(v).empty());

        QCOMPARE(berechneZeitplan(v).zeit(1)->dauer, 30 * 60);
        setzePaare(v.turniere[0], 16); // gleiche Runden, eine Gruppe weniger
        QCOMPARE(berechneZeitplan(v).zeit(1)->dauer, 20 * 60);
        QVERIFY(pruefeZeitplan(v).empty());

        setzePaare(v.turniere[0], 8); // Zwischenrunde entfällt
        auto a = pruefeZeitplan(v);
        QCOMPARE(a.size(), size_t(1));
        QCOMPARE(a[0], (Planabweichung{Art::Entfallen, 1, "zwischenrunde-1", -1, 3, 0}));
        QVERIFY(berechneZeitplan(v).zeit(3)->ohneRunde);
        QCOMPARE(berechneZeitplan(v).zeit(3)->dauer, 0);
        QCOMPARE(v.zeitplan, vorher); // nichts still umgebaut
        QVERIFY(uebernimmAbweichung(v, a[0]));
        QVERIFY(!uebernimmAbweichung(v, a[0]));
        QCOMPARE(folge(tag), (std::vector<std::string>{"1:vorrunde", "2:vorrunde", "2:zwischenrunde-1", "1:endrunde", "2:endrunde"}));
        QCOMPARE(tag.positionen[3].dauer, 777); // Endrunde behält ihre Einstellungen

        setzePaare(v.turniere[0], 20); // und wieder zurück
        a = pruefeZeitplan(v);
        QCOMPARE(a.size(), size_t(1));
        QCOMPARE(a[0].art, Art::Fehlt);
        QCOMPARE(a[0].nachPositionId, 1);
        QVERIFY(uebernimmAbweichung(v, a[0]));
        QCOMPARE(folge(tag)[1], std::string("1:zwischenrunde-1"));
        QVERIFY(pruefeZeitplan(v).empty());

        // Erste Runde fehlt: vor die erste Position des Turniers.
        tag.positionen.erase(tag.positionen.begin());
        a = pruefeZeitplan(v);
        QCOMPARE(a[0].nachPositionId, 0);
        QVERIFY(uebernimmAbweichung(v, a[0]));
        QCOMPARE(folge(tag)[0], std::string("1:vorrunde"));

        v.turniere[1].ablauf.zustand = Ablaufzustand::Ausgefallen;
        QCOMPARE(pruefeZeitplan(v).size(), size_t(3));
    }

    void geaenderteTaenzeBeiAufteilung()
    {
        Veranstaltung v = veranstaltung({turnier(1, 20)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(teileJeTanz(v, idVon(v, "1:vorrunde")));
        v.turniere[0].taenze.pop_back();
        auto a = pruefeZeitplan(v);
        QCOMPARE(a.size(), size_t(1));
        QCOMPARE(a[0].tanz, 4);
        QVERIFY(uebernimmAbweichung(v, a[0]));
        v.turniere[0].taenze.push_back("QU");
        a = pruefeZeitplan(v);
        QCOMPARE(a.size(), size_t(1));
        QVERIFY(uebernimmAbweichung(v, a[0]));
        QCOMPARE(folge(v.zeitplan.tage[0])[4], std::string("1:vorrunde/4"));
        QVERIFY(pruefeZeitplan(v).empty());
    }

    void anwesendeUndAngelegteRunden()
    {
        Veranstaltung v = veranstaltung({turnier(1, 26)});
        Turnier &t = v.turniere[0];
        for (int i = 0; i < 16; ++i)
            t.meldungen[i].anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(planrunden(v, t)[0].paare, 26);
        t.ablauf.schritt = Ablaufschritt::Checkin; // Check-in läuft noch
        QCOMPARE(planrunden(v, t)[0].paare, 26);
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QCOMPARE(planrunden(v, t)[0].paare, 16);

        // Angelegt: Startnummern, Tänze und Gruppen der Auslosung gelten.
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        const int vr = idVon(v, "1:vorrunde");
        findePosition(v.zeitplan, vr)->gruppen = 9;
        legeRundeAn(t, Rundenart::Vorrunde, 15, 8);
        t.runden[0].taenze = {"LW", "TG", "WW", "QU"};
        t.runden[0].auslosung.gruppen.assign(4, {{1, 2, 3, 4, 5}, {6, 7, 8, 9, 10}, {11, 12, 13, 14, 15}});
        const auto r = planrunden(v, t);
        QCOMPARE(r[0].paare, 15);
        QCOMPARE(r[0].rundenIndex, 0);
        QCOMPARE(berechneZeitplan(v).zeit(vr)->gruppen, 3);
        QCOMPARE(berechneZeitplan(v).zeit(vr)->dauer, 4 * 3 * 2 * 60);

        // Schnitt gewählt: gleich in die Endrunde, die Zwischenrunde entfällt.
        t.runden[0].schnitt = 6;
        QCOMPARE(kennungen(planrunden(v, t)), (std::vector<std::string>{"vorrunde", "endrunde"}));
        t.runden[0].schnitt = 10;
        QCOMPARE(kennungen(planrunden(v, t)), (std::vector<std::string>{"vorrunde", "zwischenrunde-1", "endrunde"}));
        QCOMPARE(planrunden(v, t)[1].paare, 10);
        t.runden[0].schnitt = 6;
        legeRundeAn(t, Rundenart::Endrunde, 6, 0);
        QCOMPARE(kennungen(planrunden(v, t)), (std::vector<std::string>{"vorrunde", "endrunde"}));
        QCOMPARE(planrunden(v, t)[1].rundenIndex, 1);
    }

    void kombinationUndLoeschen()
    {
        Veranstaltung v = veranstaltung({turnier(1, 10), turnier(2, 4), turnier(3, 6)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(planeTurnierEin(v, 3, kTag, 2));
        for (Meldung &m : v.turniere[1].meldungen)
            m.startnummer += 100;
        QCOMPARE(kombiniere(v, 1, 2, "TL", kTag), std::string());
        QVERIFY(planrunden(v, v.turniere[1]).empty()); // getanzt wird im führenden
        QCOMPARE(planrunden(v, v.turniere[0])[0].paare, 14);

        const int pause = idVon(v, "Pause");
        entferneTurnier(v, 0);
        QCOMPARE(idVon(v, "1:vorrunde"), 0);
        QVERIFY(findePosition(v.zeitplan, pause));
        entferneFlaeche(v, 1);
        entferneFlaeche(v, 2);
        QCOMPARE(v.zeitplan.tage.size(), size_t(1));
        QCOMPARE(v.zeitplan.tage[0].flaecheId, 0);
        QVERIFY(idVon(v, "3:endrunde") > 0);
        v.turniere[1].siegerehrungIst.start = um("10:00");
        QVERIFY(v.turniere[static_cast<size_t>(dupliziereTurnier(v, 1, true))].siegerehrungIst.start.empty());
    }

    // --- Turniertag ------------------------------------------------------------

    void prognoseLaufenderBlock()
    {
        Veranstaltung v = vierBloecke();
        QVERIFY(startePosition(v, 1, um("10:05")));
        QVERIFY(!startePosition(v, 1, um("10:06")));
        const auto e = berechnePrognose(v, kTag, um("10:20"));
        QCOMPARE(e.zeit(1)->stand, Stand::Laeuft);
        QCOMPARE(e.zeit(1)->ende, um("10:35"));
        QCOMPARE(e.zeit(2)->stand, Stand::Kommt);
        QCOMPARE(e.zeit(2)->start, um("10:35"));
        QCOMPARE(e.zeit(4)->start, um("11:35"));
        QVERIFY(e.flaechen[0].bekannt);
        QCOMPARE(e.flaechen[0].minuten, 5);
        QCOMPARE(e.flaechen[0].ueberzogen, 0);
        QCOMPARE(e.flaechen[0].positionId, 1);
    }

    void prognoseUeberzogenerBlock()
    {
        Veranstaltung v = vierBloecke();
        startePosition(v, 1, um("10:05"));
        const auto e = berechnePrognose(v, kTag, um("10:42"));
        QCOMPARE(e.zeit(1)->stand, Stand::Laeuft);
        QCOMPARE(e.zeit(1)->ende, um("10:42")); // frühestens jetzt
        QCOMPARE(e.zeit(2)->start, um("10:42"));
        QCOMPARE(e.flaechen[0].minuten, 12);
        QCOMPARE(e.flaechen[0].ueberzogen, 7);
    }

    void startBeendetDenLaufenden()
    {
        Veranstaltung v = vierBloecke();
        startePosition(v, 1, um("10:00"));
        startePosition(v, 2, um("10:20"));
        auto e = berechnePrognose(v, kTag, um("10:25"));
        QCOMPARE(e.zeit(1)->stand, Stand::Beendet);
        QCOMPARE(e.zeit(1)->ende, um("10:20"));
        QVERIFY(v.zeitplan.tage[0].positionen[0].ist.ende.empty()); // nur gerechnet
        QCOMPARE(e.flaechen[0].minuten, -10); // vor dem Plan
        QCOMPARE(e.zeit(3)->start, um("10:50"));
        // Rücknahme: der Vorgänger läuft wieder.
        QVERIFY(nimmStartZurueck(v, 2));
        QCOMPARE(berechnePrognose(v, kTag, um("10:25")).zeit(1)->stand, Stand::Laeuft);
        // Übersprungener freier Block, danach beendet: nichts läuft, der nächste ab jetzt.
        startePosition(v, 3, um("10:40"));
        QVERIFY(beendePosition(v, 3, um("11:10")));
        e = berechnePrognose(v, kTag, um("11:45"));
        QCOMPARE(e.zeit(2)->stand, Stand::Beendet);
        QVERIFY(e.zeit(2)->start.empty());
        QCOMPARE(e.zeit(4)->start, um("11:45"));
        QCOMPARE(e.flaechen[0].positionId, 4);
        QCOMPARE(e.flaechen[0].minuten, 15);
        beendePosition(v, 4, um("12:00")); // nie gestartet
        QVERIFY(istzeitDerPosition(v, 4)->ende.empty());
    }

    void nichtBegonnenUndAndereTage()
    {
        Veranstaltung v = vierBloecke();
        auto e = berechnePrognose(v, kTag, um("09:00"));
        QCOMPARE(e.zeit(1)->start, um("10:00"));
        QCOMPARE(e.flaechen[0].minuten, 0);
        e = berechnePrognose(v, kTag, um("10:17"));
        QCOMPARE(e.zeit(1)->start, um("10:17"));
        QCOMPARE(e.flaechen[0].minuten, 17);
        e = berechnePrognose(v, kTag, "2027-03-20T10:17:00");
        QVERIFY(!e.flaechen[0].bekannt);
        QCOMPARE(e.zeit(1)->start, um("10:00"));
        // Unveröffentlicht: Prognose ja, Verspätung nein.
        for (auto &p : v.zeitplan.tage[0].positionen)
            p.veroeffentlicht.clear();
        QVERIFY(!berechnePrognose(v, kTag, um("10:17")).flaechen[0].bekannt);
    }

    void freierBlockSchrumpftUndLaeuftVonSelbst()
    {
        Veranstaltung v = vierBloecke();
        auto &b = v.zeitplan.tage[0].positionen[1];
        b.mindestdauer = 10 * 60;
        startePosition(v, 1, um("10:15"));
        auto e = berechnePrognose(v, kTag, um("10:20"));
        QCOMPARE(e.zeit(2)->start, um("10:45"));
        QCOMPARE(e.zeit(2)->ende, um("11:00")); // 15 Minuten aufgeholt
        QCOMPARE(e.zeit(3)->start, um("11:00"));
        e = berechnePrognose(v, kTag, um("11:00")); // 30 zu spät: nur bis zur Mindestdauer
        QCOMPARE(e.zeit(2)->ende, um("11:10"));

        b.startetVonSelbst = b.endetVonSelbst = true;
        beendePosition(v, 1, um("10:45"));
        e = berechnePrognose(v, kTag, um("10:50"));
        QCOMPARE(e.zeit(2)->stand, Stand::Laeuft);
        QCOMPARE(e.zeit(2)->start, um("10:45"));
        e = berechnePrognose(v, kTag, um("11:05"));
        QCOMPARE(e.zeit(2)->stand, Stand::Beendet);
        QCOMPARE(e.zeit(2)->ende, um("11:00"));
        QCOMPARE(e.zeit(3)->start, um("11:05"));
        QCOMPARE(e.flaechen[0].minuten, 5);
    }

    void turnierbeginnNichtVorVeroeffentlichterZeit()
    {
        Veranstaltung v = veranstaltung({turnier(1, 6)});
        v.zeitplan.tage = {{kTag, 1, "10:00", {frei(1, 60), rundenposition(2, 1, "vorrunde"), rundenposition(3, 1, "endrunde")}}};
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        QCOMPARE(v.zeitplan.tage[0].positionen[1].veroeffentlicht, um("11:00"));
        QVERIFY(!startePosition(v, 2, um("10:30"))); // Runde noch nicht angelegt
        startePosition(v, 1, um("10:00"));
        beendePosition(v, 1, um("10:30"));
        auto e = berechnePrognose(v, kTag, um("10:31"));
        QCOMPARE(e.zeit(2)->start, um("11:00"));
        QCOMPARE(e.zeit(3)->start, um("11:08"));
        // Innerhalb des Turniers darf es früher weitergehen.
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 6, 0);
        QVERIFY(startePosition(v, 2, um("10:50"), true));
        QVERIFY(v.turniere[0].runden[0].istzeiten[0].geschaetzt);
        e = berechnePrognose(v, kTag, um("10:52"));
        QCOMPARE(e.zeit(3)->start, um("10:58"));
        QCOMPARE(e.flaechen[0].minuten, -10);
    }

    void rundeOhneStartsignal()
    {
        // Papier ohne Signal: Der Beginn wird aus dem Rundenende geschätzt und
        // beendet den laufenden Block davor.
        Veranstaltung v = veranstaltung({turnier(1, 6)});
        v.zeitplan.tage = {{kTag, 1, "10:00", {frei(1, 30), rundenposition(2, 1, "vorrunde"), rundenposition(3, 1, "endrunde")}}};
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        startePosition(v, 1, um("10:00"));
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 6, 0);
        v.turniere[0].runden[0].beendet = um("10:45");
        auto e = berechnePrognose(v, kTag, um("10:48"));
        QCOMPARE(e.zeit(1)->stand, Stand::Beendet);
        QCOMPARE(e.zeit(2)->stand, Stand::Beendet);
        QVERIFY(e.zeit(2)->geschaetzt && !e.zeit(1)->geschaetzt && !e.zeit(3)->geschaetzt);
        QCOMPARE(e.zeit(2)->start, um("10:37")); // 8 Minuten vor dem Ende
        QCOMPARE(e.zeit(1)->ende, um("10:37")); // endet nicht von selbst
        QCOMPARE(e.zeit(2)->ende, um("10:45"));
        QCOMPARE(e.zeit(3)->start, um("10:48"));
        QCOMPARE(e.flaechen[0].minuten, 10); // geplant 10:38
        QVERIFY(v.turniere[0].runden[0].istzeiten.empty()); // gerechnet, nicht gespeichert
        // Kürzer als geplant: nicht vor dem geplanten Ende des Blocks davor.
        v.turniere[0].runden[0].beendet = um("10:34");
        e = berechnePrognose(v, kTag, um("10:48"));
        QCOMPARE(e.zeit(2)->start, um("10:30"));
        QCOMPARE(e.zeit(2)->ende, um("10:34"));
        // Mit Startsignal keine Schätzung.
        v.turniere[0].runden[0].beendet.clear();
        QVERIFY(meldeRundenstart(v, 1, 0, -1, um("10:40")));
        v.turniere[0].runden[0].beendet = um("10:45");
        e = berechnePrognose(v, kTag, um("10:48"));
        QVERIFY(!e.zeit(2)->geschaetzt);
        QCOMPARE(e.zeit(2)->start, um("10:40"));
    }

    void vergesseneSiegerehrungHaeltNichtAuf()
    {
        Veranstaltung v = veranstaltung({turnier(1, 6), turnier(2, 6)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(planeTurnierEin(v, 2, kTag, 1));
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        for (Turnier &t : v.turniere)
            legeRundeAn(t, Rundenart::Endrunde, 6, 0);
        v.turniere[0].runden[0].beendet = um("10:15");
        const int ehrung = idVon(v, "1:ehrung"), er2 = idVon(v, "2:endrunde");
        QCOMPARE(berechnePrognose(v, kTag, um("10:16")).zeit(ehrung)->stand, Stand::Kommt);
        const std::string veroeffentlicht = findePosition(v.zeitplan, er2)->veroeffentlicht;
        QVERIFY(startePosition(v, er2, veroeffentlicht));
        const auto e = berechnePrognose(v, kTag, veroeffentlicht);
        QCOMPARE(e.zeit(ehrung)->stand, Stand::Beendet);
        QVERIFY(e.zeit(ehrung)->start.empty());
        QCOMPARE(e.flaechen[0].minuten, 0);
        QCOMPARE(e.flaechen[0].positionId, er2);
        QVERIFY(!istFest(v, ehrung)); // lässt sich nach hinten schieben, dann steht sie wieder aus
    }

    void schaetzungAufgeteilterRunde()
    {
        Veranstaltung v = veranstaltung({turnier(1, 40)}); // 5 Tänze zu je 10 Minuten
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(teileJeTanz(v, idVon(v, "1:vorrunde")));
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 40, 24);
        v.turniere[0].runden[0].beendet = um("11:00");
        const auto e = berechnePrognose(v, kTag, um("11:01"));
        for (int i = 0; i < 5; ++i) {
            const auto *z = e.zeit(idVon(v, "1:vorrunde/" + std::to_string(i)));
            QCOMPARE(z->stand, Stand::Beendet);
            QVERIFY(z->geschaetzt);
            QCOMPARE(z->start, um("10:" + std::to_string(i + 1) + "0"));
        }
    }

    void startsignale()
    {
        Veranstaltung v = veranstaltung({turnier(1, 40)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        const int vr = idVon(v, "1:vorrunde"), ehrung = idVon(v, "1:ehrung");
        QCOMPARE(positionDerRunde(v, 1, 0), 0); // noch nicht angelegt
        QVERIFY(!startHindernis(v, vr, um("10:00")).empty());
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 40, 24);
        QCOMPARE(positionDerRunde(v, 1, 0), vr);
        QCOMPARE(positionDerRunde(v, 1, -1), ehrung);
        // Probe an einem anderen Tag hinterlässt nichts.
        QVERIFY(!meldeRundenstart(v, 1, 0, -1, "2027-03-01T10:00:00"));
        QVERIFY(v.turniere[0].runden[0].istzeiten.empty());
        QVERIFY(meldeRundenstart(v, 1, 0, 0, um("10:03")));
        QVERIFY(!meldeRundenstart(v, 1, 0, 1, um("10:09"))); // AJS, zweiter Tanz derselben Runde
        QCOMPARE(istzeitDerPosition(v, vr)->start, um("10:03"));
        // Aufgeteilt: Signal je Tanz, ohne Tanz der erste.
        QVERIFY(nimmStartZurueck(v, vr));
        QVERIFY(teileJeTanz(v, vr));
        QVERIFY(meldeRundenstart(v, 1, 0, -1, um("10:05")));
        QCOMPARE(istzeitDerPosition(v, idVon(v, "1:vorrunde/0"))->start, um("10:05"));
        QVERIFY(meldeRundenstart(v, 1, 0, 3, um("10:30")));
        QCOMPARE(istzeitDerPosition(v, idVon(v, "1:vorrunde/3"))->start, um("10:30"));
        v.turniere[0].runden[0].beendet = um("10:50");
        QVERIFY(!startHindernis(v, idVon(v, "1:vorrunde/4"), um("10:51")).empty());
    }

    // Eine vergangene Pause am Tablet angetippt schob den ganzen Plan auf jetzt. Befund R2-MT-5.
    void vergangenePauseNichtStartbar()
    {
        Veranstaltung v = vierBloecke(); // b: 10:30 bis 11:00
        QCOMPARE(startHindernis(v, 2, um("10:20")), std::string());
        QCOMPARE(startHindernis(v, 2, um("12:59")), std::string()); // verspätet, aber noch möglich
        QVERIFY(!startHindernis(v, 2, um("13:01")).empty());
        // Lief der Block davor bis eben, ist die Pause trotz der Uhrzeit dran.
        QVERIFY(startePosition(v, 1, um("12:40")) && beendePosition(v, 1, um("13:10")));
        QCOMPARE(startHindernis(v, 2, um("13:12")), std::string());
        // Hat ein späterer Block begonnen, ist sie vorbei.
        QVERIFY(startePosition(v, 3, um("13:15")));
        QCOMPARE(startHindernis(v, 2, um("13:16")), std::string("Ein späterer Block hat schon begonnen."));
        QCOMPARE(startHindernis(v, 4, um("13:16")), std::string());
    }

    void uebersichtNimmtDenZeitplan()
    {
        Veranstaltung v = vierBloecke();
        v.flaechen.resize(2);
        v.flaechen[0].id = 1;
        v.flaechen[1].id = 2;
        QVERIFY(startePosition(v, 1, um("10:12")));
        Uebersicht u = berechneUebersicht(v, {kTag, -1}, um("10:20"));
        QVERIFY(u.zeitplanBekannt && u.verspaetungAusZeitplan);
        QCOMPARE(u.verspaetung, 12);
        QCOMPARE(u.verspaetungFlaeche, 1);
        QVERIFY(!berechneUebersicht(v, {kTag, 2}, um("10:20")).zeitplanBekannt); // andere Fläche
        QVERIFY(nimmStartZurueck(v, 1));
        QVERIFY(startePosition(v, 1, um("09:50")));
        u = berechneUebersicht(v, {kTag, -1}, um("09:55"));
        QCOMPARE(u.verspaetung, -10);
        v.zeitplan.veroeffentlichtUm.clear(); // Entwurf: wie bisher
        QVERIFY(!berechneUebersicht(v, {kTag, -1}, um("09:55")).verspaetungAusZeitplan);
    }

    void tanzbloeckeLaufenWeiter()
    {
        Veranstaltung v = veranstaltung({turnier(1, 40)}); // 5 Gruppen, 10 min je Tanz
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(teileJeTanz(v, idVon(v, "1:vorrunde")));
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 40, 24);
        std::vector<int> t;
        for (int i = 0; i < 5; ++i)
            t.push_back(idVon(v, "1:vorrunde/" + std::to_string(i)));
        QVERIFY(startePosition(v, t[0], um("10:00")));
        auto e = berechnePrognose(v, kTag, um("10:25"));
        QCOMPARE(e.zeit(t[0])->stand, Stand::Beendet);
        QCOMPARE(e.zeit(t[1])->ende, um("10:20"));
        QCOMPARE(e.zeit(t[2])->stand, Stand::Laeuft);
        QCOMPARE(e.zeit(t[3])->start, um("10:30"));
        QCOMPARE(e.flaechen[0].minuten, 0);
        // Knopf „nächster Tanz“ korrigiert.
        QVERIFY(startePosition(v, t[2], um("10:27")));
        e = berechnePrognose(v, kTag, um("10:28"));
        QCOMPARE(e.zeit(t[1])->ende, um("10:20"));
        QCOMPARE(e.zeit(t[2])->start, um("10:27"));
        QCOMPARE(e.zeit(t[3])->stand, Stand::Kommt);
        QCOMPARE(e.zeit(t[3])->start, um("10:37"));
        QCOMPARE(e.flaechen[0].minuten, 7);
        // Der letzte Tanz endet nicht von selbst, er überzieht.
        e = berechnePrognose(v, kTag, um("11:10"));
        QCOMPARE(e.zeit(t[4])->stand, Stand::Laeuft);
        QCOMPARE(e.flaechen[0].ueberzogen, 13); // 10:47 + 10 = 10:57
        // Rundenende beendet alle Tänze, auch nicht erreichte.
        v.turniere[0].runden[0].beendet = um("10:40");
        e = berechnePrognose(v, kTag, um("10:45"));
        for (int id : t)
            QCOMPARE(e.zeit(id)->stand, Stand::Beendet);
        QCOMPARE(e.zeit(t[4])->ende, um("10:40"));
        QVERIFY(!fasseTaenzeZusammen(v, t[0])); // schon gestartet
    }

    void schnellereRundeBeendetRestlicheTaenze()
    {
        Veranstaltung v = veranstaltung({turnier(1, 40)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(teileJeTanz(v, idVon(v, "1:vorrunde")));
        const int pause = idVon(v, "Pause");
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 40, 24);
        startePosition(v, idVon(v, "1:vorrunde/0"), um("10:00"));
        startePosition(v, pause, um("10:25"));
        const auto e = berechnePrognose(v, kTag, um("10:26"));
        QCOMPARE(e.zeit(idVon(v, "1:vorrunde/2"))->ende, um("10:25"));
        QCOMPARE(e.zeit(idVon(v, "1:vorrunde/4"))->stand, Stand::Beendet);
        QCOMPARE(e.zeit(pause)->stand, Stand::Laeuft);
        QCOMPARE(e.zeit(idVon(v, "1:zwischenrunde-1"))->start, um("10:35"));
    }

    void siegerehrungUndTurnierende()
    {
        Veranstaltung v = veranstaltung({turnier(1, 6)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        Turnier &t = v.turniere[0];
        const int ehrung = idVon(v, "1:ehrung");
        legeRundeAn(t, Rundenart::Endrunde, 6, 0);
        startePosition(v, idVon(v, "1:endrunde"), um("10:20"));
        QVERIFY(startePosition(v, ehrung, um("10:40")));
        QCOMPARE(t.siegerehrungIst.start, um("10:40"));
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        t.ablauf.ende = um("10:55");
        const auto e = berechnePrognose(v, kTag, um("12:00"));
        QCOMPARE(e.zeit(ehrung)->stand, Stand::Beendet);
        QCOMPARE(e.zeit(ehrung)->ende, um("10:55"));
        QCOMPARE(e.zeit(idVon(v, "1:endrunde"))->ende, um("10:40"));
        QVERIFY(!e.flaechen[0].bekannt);
    }

    // --- Speichern -------------------------------------------------------------

    void speichernUndLaden()
    {
        Veranstaltung v = veranstaltung({turnier(1, 40), turnier(2, 6)});
        QVERIFY(planeTurnierEin(v, 1, kTag, 1));
        QVERIFY(planeTurnierEin(v, 2, kTag, 2));
        QVERIFY(teileJeTanz(v, idVon(v, "1:vorrunde")));
        auto &p = v.zeitplan.tage[1].positionen[0];
        p.gruppen = 2;
        p.paareJeGruppe = 5;
        v.flaechen[1].maxPaare = 12;
        p.taenze = {"LW"};
        p.nichtVor = "12:00";
        auto &pause = v.zeitplan.tage[1].positionen[1];
        pause.mindestdauer = 0;
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        startePosition(v, pause.id, um("12:30"), true);
        legeRundeAn(v.turniere[0], Rundenart::Vorrunde, 40, 24);
        startePosition(v, idVon(v, "1:vorrunde/1"), um("10:10"));
        beendePosition(v, idVon(v, "1:vorrunde/1"), um("10:20"));
        startePosition(v, idVon(v, "2:ehrung"), um("13:00"));
        v.turniere[0].zeitvorgaben.siegerehrung = 0;
        v.turniere[0].zeitvorgaben.faktorErsteRunde = 132;

        Veranstaltung w;
        QString f;
        QVERIFY2(ausJson(nachJson(v), w, &f), qPrintable(f));
        QCOMPARE(w.zeitplan, v.zeitplan);
        QCOMPARE(w.flaechen[0].maxPaare, 0);
        QCOMPARE(w.flaechen[1].maxPaare, 12);
        QCOMPARE(w.turniere[0].zeitvorgaben, v.turniere[0].zeitvorgaben);
        QCOMPARE(w.turniere[0].runden[0].istzeiten, v.turniere[0].runden[0].istzeiten);
        QCOMPARE(w.turniere[0].runden[0].istzeiten.size(), size_t(2));
        QCOMPARE(w.turniere[1].siegerehrungIst, v.turniere[1].siegerehrungIst);
        QCOMPARE(nachJson(w), nachJson(v));
        // Ist-Zeiten von Runde und Siegerehrung gehen mit dem Turnierteil (Netz).
        QVERIFY(turnierNachJson(v.turniere[1]).contains(QLatin1String("siegerehrungIst")));
    }

    void alteDatei()
    {
        const Veranstaltung v = [] {
            Veranstaltung x = veranstaltung({turnier(1, 10)});
            x.zeitplan = {};
            legeRundeAn(x.turniere[0], Rundenart::Vorrunde, 10, 6);
            return x;
        }();
        // Ohne Zeitplan entsteht dieselbe Datei wie bisher ...
        const QJsonObject o = nachJson(v);
        QVERIFY(!o.contains(QLatin1String("zeitplan")));
        const QJsonObject t = o["turniere"].toArray()[0].toObject();
        QVERIFY(!t.contains(QLatin1String("zeitvorgaben")) && !t.contains(QLatin1String("siegerehrungIst")));
        QVERIFY(!t["runden"].toArray()[0].toObject().contains(QLatin1String("istzeiten")));
        // ... und eine Datei ohne die Felder lädt mit den Vorgaben.
        Veranstaltung w;
        QVERIFY(ausJson(o, w));
        QCOMPARE(w.zeitplan, Zeitplan{});
        QCOMPARE(w.zeitplan.vorgaben.zuschlagVorstellung, 180);
        QCOMPARE(w.zeitplan.vorgaben.aufteilenAbGruppen, 10);
        QCOMPARE(w.turniere[0].zeitvorgaben, ZeitvorgabenTurnier{});
        QVERIFY(berechneZeitplan(w).zeiten.empty());
        QVERIFY(berechnePrognose(w, kTag, um("10:00")).flaechen.empty());
    }
};

QTEST_APPLESS_MAIN(TstZeitplan)
#include "tst_zeitplan.moc"
