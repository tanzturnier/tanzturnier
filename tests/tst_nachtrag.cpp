// Paar kommt nach der Auslosung dazu (src/kern/nachtrag.*). Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/checkin.h"
#include "kern/nachtrag.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <QtTest>

#include <algorithm>

using namespace tz;

namespace {

constexpr const char *kJetzt = "2026-12-29T14:00:00";

void neuerStarter(Veranstaltung &v)
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.partner = {"Max", "Muster" + std::to_string(s.id), {}, {}};
    s.partnerin = {"Erika", "Probe" + std::to_string(s.id), {}, {}};
    v.starter.push_back(s);
}

// Die ersten `weiter` Paare bekommen alle Kreuze.
void werteKlar(Runde &r, int weiter)
{
    for (auto &tanz : r.wertungen)
        for (size_t i = 0; i < tanz.size(); ++i)
            std::fill(tanz[i].begin(), tanz[i].end(), static_cast<int>(i) < weiter ? 1 : 0);
}

// Ein Turnier, `paare` anwesend, erste Runde angelegt und in `gruppen` Gruppen gelost (0 = nicht gelost).
Veranstaltung ausgelost(int paare, int gruppen, Losart art = Losart::JeTanz, const char *zulassung = "")
{
    Veranstaltung v;
    v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
    Turnier t;
    t.id = 1;
    t.titel = "Hgr. C Latein";
    t.taenze = {"SB", "CC", "RB", "JV"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    t.zulassung = zulassung;
    t.losart = art;
    v.turniere.push_back(t);
    for (int i = 0; i < paare; ++i) {
        neuerStarter(v);
        melde(v, v.turniere[0], v.starter.back().id).anwesenheit = Anwesenheit::Anwesend;
    }
    Turnier &x = v.turniere[0];
    if (!legeErsteRundeAn(x, true))
        qFatal("erste Runde fehlt");
    x.ablauf.zustand = Ablaufzustand::Laeuft;
    x.ablauf.schritt = Ablaufschritt::Rundenermittlung;
    x.ablauf.runde = 0;
    if (gruppen > 0)
        loseRunde(x, x.runden[0], art, gruppen, 7, kJetzt);
    return v;
}

int meldeNach(Veranstaltung &v)
{
    neuerStarter(v);
    return meldeNachImCheckin(v, 0, v.starter.back().id, nullptr, kJetzt);
}

Auslosung ohne(Auslosung a, int nr)
{
    for (auto &tanz : a)
        for (auto &g : tanz)
            std::erase(g, nr);
    return a;
}

bool hinweis(const Veranstaltung &v, const char *text)
{
    const auto l = startwarnungen(v, v.turniere[0], Ablaufkontext{});
    return std::any_of(l.begin(), l.end(), [&](const Startwarnung &w) {
        return (w.thema == Startwarnung::Thema::Nachtrag || w.thema == Startwarnung::Thema::Sperre) && w.text.find(text) != std::string::npos;
    });
}

} // namespace

class TstNachtrag : public QObject {
    Q_OBJECT
private slots:
    void ablaufUndCheckinNennenDasPaar()
    {
        Veranstaltung v = ausgelost(20, 3);
        QVERIFY(fehltInErsterRunde(v, v.turniere[0]).empty());
        const int nr = meldeNach(v);
        QCOMPARE(fehltInErsterRunde(v, v.turniere[0]), (std::vector<int>{nr}));
        QVERIFY(hinweis(v, "Max Muster21"));
        QVERIFY(hinweis(v, "In die Runde aufnehmen"));
        const std::string c = checkinRundenhinweis(v, v.turniere[0], 21, "Hgr. C Latein");
        QVERIFY(c.find("Hgr. C Latein") != std::string::npos && c.find("Nr. " + std::to_string(nr)) != std::string::npos);
        QVERIFY(checkinRundenhinweis(v, v.turniere[0], 1, "").empty());
        // R4-GV-1: Auch nach der ersten Wertung und in jedem Schritt bis zum Abschluss bleibt der Hinweis stehen, mit anderem nächsten Schritt.
        Turnier &t = v.turniere[0];
        t.runden[0].wertungen[0][0][0] = 1;
        QVERIFY(fehltInErsterRunde(v, t).empty()); // aufnehmen lässt es sich nicht mehr
        for (const Ablaufschritt s : {Ablaufschritt::Wertung, Ablaufschritt::Qualifikation, Ablaufschritt::Turnierende}) {
            t.ablauf.schritt = s;
            QVERIFY(hinweis(v, "Max Muster21") && hinweis(v, "tanzt aber nicht mit") && !hinweis(v, "aufnehmen"));
        }
        werteKlar(t.runden[0], 12);
        QVERIFY(legeNaechsteRundeAn(t, 0, 12, Rundenart::Zwischenrunde));
        t.ablauf.runde = 1;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QVERIFY(hinweis(v, "Max Muster21"));
        // In eine spätere Runde aufgenommen, als fehlend eingetragen oder abgeschlossen: still.
        Veranstaltung w = v;
        QVERIFY(nimmFehlendesPaarAuf(w.turniere[0], 1, nr));
        QVERIFY(!hinweis(w, "Nr."));
        w = v;
        meldungVon(w.turniere[0], 21)->anwesenheit = Anwesenheit::FehltEntschuldigt;
        QVERIFY(!hinweis(w, "Nr."));
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(!hinweis(v, "Nr."));
    }

    // R4-BC-2: Ein disqualifiziertes Paar ließ sich über „Paar fehlt“ wieder aufnehmen; bei einem ausgeschiedenen fehlte die Runde.
    void fehlendesPaarDisqualifiziertOderAusgeschieden()
    {
        Veranstaltung v = ausgelost(20, 0);
        Turnier &t = v.turniere[0];
        werteKlar(t.runden[0], 12);
        QVERIFY(legeNaechsteRundeAn(t, 0, 12, Rundenart::Zwischenrunde));
        const std::vector<int> &weiter = t.runden[1].startnummern;
        std::vector<int> raus;
        for (int nr : t.runden[0].startnummern)
            if (std::find(weiter.begin(), weiter.end(), nr) == weiter.end())
                raus.push_back(nr);
        QVERIFY(raus.size() >= 2);
        QVERIFY(paarFehltHindernis(t, 1, raus[0]).empty());
        QCOMPARE(paarFehltHinweis(t, 1, raus[0]), std::string("Nr. " + std::to_string(raus[0]) + " ist schon ausgeschieden (Vorrunde)."));
        QVERIFY(paarFehltHinweis(t, 0, raus[0]).empty());
        QVERIFY(paarFehltHinweis(t, 1, 999).empty());
        {
            Turnier h = t; // direkt Qualifizierte tanzen die Hoffnungsrunde nicht mit und sind nicht ausgeschieden
            h.runden.push_back(h.runden[1]);
            h.runden[1].direktWeiter = {raus[0]};
            QVERIFY(paarFehltHinweis(h, 2, raus[0]).empty());
            QVERIFY(!paarFehltHinweis(h, 2, raus[1]).empty());
        }
        t.runden[0].ausfaelle.push_back({raus[1], 0, Ausfallart::Disqualifikation, false, {}, {}});
        QVERIFY(paarFehltHindernis(t, 1, raus[1]).find("disqualifiziert") != std::string::npos);
        QVERIFY(!nimmFehlendesPaarAuf(t, 1, raus[1]));
        QVERIFY(nimmFehlendesPaarAuf(t, 1, raus[0])); // ausgeschieden: nach der Rückfrage weiter möglich
    }

    // Vorläufig gesperrt (kern/paarsperre.h): kein Hinweis, bis die Sperre aufgehoben ist.
    // R2-GV-3: Nach dem ersten Zettel erfährt der Check-in, dass das Paar nicht mittanzt.
    void checkinNachDemErstenZettel()
    {
        Veranstaltung v = ausgelost(20, 2);
        const int nr = meldeNach(v);
        v.turniere[0].runden[0].wertungen[0][0][0] = 1;
        const std::string c = checkinRundenhinweis(v, v.turniere[0], 21, "Hgr. C Latein");
        QVERIFY2(c.find("tanzt nicht mit") != std::string::npos && c.find(std::to_string(nr)) != std::string::npos, c.c_str());
        QVERIFY(c.find("neu anlegen") == std::string::npos);
        QVERIFY(checkinRundenhinweis(v, v.turniere[0], 1, "").empty()); // steht in der Runde
    }

    // CH3-2: Abmeldung nach angelegter, noch nicht begonnener erster Runde.
    void checkinAbmeldungNachAngelegterRunde()
    {
        for (int gruppen : {0, 2}) {
            Veranstaltung v = ausgelost(20, gruppen);
            QVERIFY(checkinRundenhinweis(v, v.turniere[0], 3, "Hgr. C Latein").empty());
            Meldung *m = meldungVon(v.turniere[0], 3);
            m->anwesenheit = Anwesenheit::FehltEntschuldigt;
            const std::string c = checkinRundenhinweis(v, v.turniere[0], 3, "Hgr. C Latein");
            QVERIFY2(c.find("steht noch darin") != std::string::npos && c.find(std::to_string(m->startnummer)) != std::string::npos, c.c_str());
        }
    }

    void gesperrtesPaar()
    {
        Veranstaltung v = ausgelost(20, 3);
        const int nr = meldeNach(v);
        v.starter.back().gesperrt = true;
        QVERIFY(fehltInErsterRunde(v, v.turniere[0]).empty() && !hinweis(v, "Nr."));
        v.starter.back().gesperrt = false;
        QCOMPARE(fehltInErsterRunde(v, v.turniere[0]), (std::vector<int>{nr}));
    }

    // Auch ein gemeldetes Paar, das erst nach der Auslosung eingecheckt wird.
    void verspaeteterCheckin()
    {
        Veranstaltung v = ausgelost(20, 3);
        neuerStarter(v);
        const int nr = melde(v, v.turniere[0], 21).startnummer;
        QVERIFY(fehltInErsterRunde(v, v.turniere[0]).empty()); // noch offen
        QVERIFY(checkeEin(v, 0, 21, Anwesenheit::Anwesend, kJetzt).empty());
        QCOMPARE(fehltInErsterRunde(v, v.turniere[0]), (std::vector<int>{nr}));
    }

    // Immer die letzte Gruppe, auch wenn eine andere kleiner ist; die anderen behalten ihre.
    void letzteGruppeInJedemTanz()
    {
        for (const Losart art : {Losart::JeTanz, Losart::AlleTaenzeGleich}) {
            Veranstaltung v = ausgelost(21, 3, art);
            Turnier &t = v.turniere[0];
            for (auto &tanz : t.runden[0].auslosung.gruppen) { // von Hand verschoben: die letzte ist die größte
                tanz.back().push_back(tanz.front().back());
                tanz.front().pop_back();
            }
            sortiereGruppen(t.runden[0].auslosung.gruppen);
            const Rundenauslosung vorher = t.runden[0].auslosung;
            const int nr = meldeNach(v);
            QCOMPARE(trageInErsteRundeNach(v, t, {nr}, kJetzt), std::string());
            const Runde &r = t.runden[0];
            QVERIFY(auslosungPasst(t, r));
            QCOMPARE(ohne(r.auslosung.gruppen, nr), ohne(vorher.gruppen, nr));
            for (const auto &tanz : r.auslosung.gruppen)
                QCOMPARE(std::count(tanz.back().begin(), tanz.back().end(), nr), 1);
            QCOMPARE(r.auslosung.zeitpunkt, vorher.zeitpunkt);
            QVERIFY(r.nachgerueckt.empty());
            QCOMPARE(r.wertungen[0].size(), std::size_t(22));
            QVERIFY(fehltInErsterRunde(v, t).empty() && !hinweis(v, "Nr."));
            QCOMPARE(t.ablauf.vermerke.back().art, std::string("Auslosung"));
            QCOMPARE(gruppenDesStarters(t, r, nr), std::string("Gruppe 3 in allen Tänzen"));
        }
    }

    // Über der Höchstzahl der Fläche: warnen, trotzdem aufnehmen.
    void hoechstzahlDerFlaeche()
    {
        Veranstaltung v = ausgelost(21, 3); // je sieben
        Turnier &t = v.turniere[0];
        const int nr = meldeNach(v);
        QVERIFY(hoechstzahlWarnung(v, t, {nr}).empty()); // nichts festgelegt
        Flaeche f;
        f.id = 1;
        f.maxPaare = 8;
        v.flaechen.push_back(f);
        t.flaecheId = 1;
        QVERIFY(hoechstzahlWarnung(v, t, {nr}).empty());
        v.flaechen[0].maxPaare = 7;
        QVERIFY(hoechstzahlWarnung(v, t, {nr}).find("8 Paare") != std::string::npos);
        QVERIFY(nachtragHindernis(v, t, {nr}).empty());
        QCOMPARE(trageInErsteRundeNach(v, t, {nr}, kJetzt), std::string());
        QCOMPARE(t.runden[0].auslosung.gruppen[0].back().size(), std::size_t(8));
        // Der Bericht nennt die Überschreitung und wer die Aufnahme zugelassen hat.
        const int noch = meldeNach(v);
        QCOMPARE(trageInErsteRundeNach(v, t, {noch}, kJetzt, "Kim Leitung"), std::string());
        const auto vermerkt = [&](const char *text) {
            return std::any_of(t.ablauf.vermerke.begin(), t.ablauf.vermerke.end(), [&](const Vermerk &x) { return x.text.find(text) != std::string::npos; });
        };
        QVERIFY(vermerkt("bis zu 9 Paare, vorgesehen sind höchstens 7"));
        QVERIFY(vermerkt("zugelassen von Kim Leitung"));
    }

    // Vor dem Anlegen gesperrt: zählt für Rundenart und Kreuze nicht mit (F I 6.5.4.6). Danach gesperrt: Hinweis.
    void gesperrtVorDerErstenRunde()
    {
        const auto mitSperre = [](int paare) {
            Veranstaltung v = ausgelost(paare, 0);
            v.starter[2].gesperrt = true;
            return v;
        };
        const auto neu = [](Veranstaltung &v) {
            Turnier &t = v.turniere[0];
            t.runden.clear();
            return legeErsteRundeOhneGesperrteAn(v, t, true, regelnDesTurniers(v, t));
        };
        for (const auto &[anwesend, kreuze] : {std::pair{13, 6}, {25, 12}}) {
            Veranstaltung v = mitSperre(anwesend);
            Turnier &t = v.turniere[0];
            const int nr = t.meldungen[2].startnummer;
            const Rundenart vorher = t.runden[0].art;
            QVERIFY(t.runden[0].zuQualifizieren > kreuze);
            QVERIFY(hinweis(v, "Ohne die gesperrten Paare"));
            QVERIFY(neu(v));
            QCOMPARE(t.runden[0].art, vorher);
            QCOMPARE(t.runden[0].startnummern.size(), std::size_t(anwesend - 1));
            QCOMPARE(t.runden[0].zuQualifizieren, kreuze);
            QCOMPARE(t.meldungen[2].anwesenheit, Anwesenheit::Anwesend);
            QVERIFY(!hinweis(v, "Ohne die gesperrten Paare") && fehltInErsterRunde(v, t).empty());
            // Ein weiteres Paar kommt dazu: Die Vorgabe zählt die Gesperrten auch dann nicht mit.
            const int spaet = meldeNach(v);
            QCOMPARE(kreuzvorgabeMitNachtrag(v, t, {spaet}) > kreuze, true);
            QCOMPARE(nachtragHindernis(v, t, {spaet}), std::string());
            v.starter[2].gesperrt = false;
            QCOMPARE(fehltInErsterRunde(v, t), (std::vector<int>{nr, spaet}));
        }
        Veranstaltung v = mitSperre(7); // sechs tanzen: gleich Endrunde
        QCOMPARE(v.turniere[0].runden[0].art, Rundenart::Vorrunde);
        QVERIFY(hinweis(v, "mit einer anderen Runde"));
        QVERIFY(neu(v));
        QVERIFY(istPlatzierungsrunde(v.turniere[0].runden[0]));
    }

    // Anwesend, aber in keiner Runde: nie gestartet; Freilose steigen erst später ein.
    void nieAufgenommen()
    {
        Veranstaltung v = ausgelost(9, 0);
        Turnier &t = v.turniere[0];
        QVERIFY(anwesendOhneRunde(t).empty());
        const int nr = meldeNach(v);
        QCOMPARE(anwesendOhneRunde(t), std::vector<int>{nr});
        bool entschuldigt = false;
        QVERIFY(fehltTrotzCheckin(t, t.meldungen.back(), &entschuldigt) && entschuldigt);
        t.meldungen.back().gesetztFuerRunde = 2;
        QVERIFY(anwesendOhneRunde(t).empty());
    }

    void mehrereZugleich()
    {
        Veranstaltung v = ausgelost(20, 3);
        const std::vector<int> neu{meldeNach(v), meldeNach(v), meldeNach(v)};
        QCOMPARE(fehltInErsterRunde(v, v.turniere[0]), neu);
        QCOMPARE(trageInErsteRundeNach(v, v.turniere[0], neu, kJetzt), std::string());
        QVERIFY(auslosungPasst(v.turniere[0], v.turniere[0].runden[0]));
        for (const auto &tanz : v.turniere[0].runden[0].auslosung.gruppen)
            QCOMPARE(tanz.back().size(), std::size_t(9)); // sechs und die drei neuen
    }

    void nochNichtGelost()
    {
        Veranstaltung v = ausgelost(20, 0);
        const int nr = meldeNach(v);
        QVERIFY(hinweis(v, "schon angelegten"));
        QCOMPARE(trageInErsteRundeNach(v, v.turniere[0], {nr}, kJetzt), std::string());
        QCOMPARE(v.turniere[0].runden[0].startnummern.size(), std::size_t(21));
        QVERIFY(!hatAuslosung(v.turniere[0].runden[0]));
    }

    // TSO F I 6.5.4.6: 24 Paare → 12, 25 Paare → 18. Eine Vorgabe von Hand bleibt.
    void kreuzvorgabeZiehtMit()
    {
        Veranstaltung v = ausgelost(24, 3);
        Runde &r = v.turniere[0].runden[0];
        const int nr = meldeNach(v);
        const int soll = kreuzvorgabeErsteRunde(25, regelnDesTurniers(v, v.turniere[0]));
        QVERIFY(soll != r.zuQualifizieren);
        Veranstaltung vonHand = v;
        vonHand.turniere[0].runden[0].zuQualifizieren = 14;
        QCOMPARE(trageInErsteRundeNach(v, v.turniere[0], {nr}, kJetzt), std::string());
        QCOMPARE(v.turniere[0].runden[0].zuQualifizieren, soll);
        QCOMPARE(trageInErsteRundeNach(vonHand, vonHand.turniere[0], {nr}, kJetzt), std::string());
        QCOMPARE(vonHand.turniere[0].runden[0].zuQualifizieren, 14);
    }

    // Bis sechs Paare beginnt es anders: neu anlegen, nichts ändern.
    void andereErsteRunde()
    {
        Veranstaltung v = ausgelost(6, 0);
        const int nr = meldeNach(v);
        const auto vorher = v.turniere[0].runden[0].startnummern;
        QVERIFY(!trageInErsteRundeNach(v, v.turniere[0], {nr}, kJetzt).empty());
        QCOMPARE(v.turniere[0].runden[0].startnummern, vorher);
        QVERIFY(hinweis(v, "‹ Zurück"));
    }

    // TSO F I 6.5.1.5: Mit dem ersten Tanz ist der Start erfolgt.
    void laufendeRunde()
    {
        Veranstaltung v = ausgelost(20, 3);
        Turnier &t = v.turniere[0];
        t.datum = "2026-12-29";
        Zeitplanposition p;
        p.id = 1;
        p.turnierId = t.id;
        p.runde = "vorrunde";
        v.zeitplan.tage = {{t.datum, 1, "10:00", {p}}};
        const int nr = meldeNach(v);
        QVERIFY(nachtragHindernis(v, t, {nr}).empty());
        QVERIFY(meldeRundenstart(v, t.id, 0, -1, kJetzt));
        QVERIFY(!nachtragHindernis(v, t, {nr}).empty());
        QVERIFY(hinweis(v, "Start zurücknehmen"));
    }

    // WDSF, feste Gruppen nach Startnummer: ebenfalls hinten, die übrigen verschieben sich nicht.
    void festeGruppen()
    {
        Veranstaltung v = ausgelost(20, 3, Losart::FesteGruppen, "WDSF Open");
        Turnier &t = v.turniere[0];
        const int nr = meldeNach(v);
        QCOMPARE(trageInErsteRundeNach(v, t, {nr}, kJetzt), std::string());
        QCOMPARE(t.runden[0].auslosung.gruppen, tz::festeGruppen(t.runden[0].startnummern, 4, 3));
    }

    // ESV-Zertifizierung 2015, 5.1: Zu von Hand angelegten DTV-Turnieren zählt eine Nachmeldung erst nach der Bestätigung.
    void nachmeldungOhneFreigabe()
    {
        Veranstaltung v = ausgelost(20, 3);
        Turnier &t = v.turniere[0];
        QVERIFY(offeneNachmeldungen(t).empty());
        const int nr = meldeNach(v);
        Meldung &m = *std::find_if(t.meldungen.begin(), t.meldungen.end(), [nr](const Meldung &x) { return x.startnummer == nr; });
        kennzeichneNachmeldung(t, m, kJetzt);
        QCOMPARE(offeneNachmeldungen(t), (std::vector<int>{nr}));
        Veranstaltung w;
        QVERIFY(ausJson(nachJson(v), w));
        QCOMPARE(offeneNachmeldungen(w.turniere[0]), (std::vector<int>{nr})); // übersteht Speichern und Laden
        const std::size_t vorher = t.ablauf.vermerke.size();
        bestaetigeNachmeldungen(t, kJetzt);
        QVERIFY(offeneNachmeldungen(t).empty());
        QCOMPARE(t.ablauf.vermerke.size(), vorher + 1);
        QCOMPARE(t.ablauf.vermerke.back().art, std::string("Nachmeldung"));
        const std::string text = t.ablauf.vermerke.back().text;
        QVERIFY(text.find("ohne Freigabe der ESV") != std::string::npos);
        // Abgemeldet: nichts mehr zu bestätigen
        merkeNachmeldung(t, m);
        QVERIFY(!offeneNachmeldungen(t).empty());
        m.status = Meldestatus::Abgemeldet;
        QVERIFY(offeneNachmeldungen(t).empty());
        // Turnier der ESV, mittanzender Sieger, WDSF: keine Bestätigung
        const auto offen = [&m](Turnier x, Sonderstart art) {
            m.sonderstart = art;
            merkeNachmeldung(x, m);
            return m.nachmeldungOffen;
        };
        Turnier esv = t, wdsf = t;
        esv.ausEsv = true;
        wdsf.zulassung = "WDSF Open";
        QVERIFY(offen(t, Sonderstart::Keine) && !offen(t, Sonderstart::MittanzenderSieger) && !offen(esv, Sonderstart::Keine) && !offen(wdsf, Sonderstart::Keine));
    }

    // Vor der Runde Zurückgezogene bleiben draußen.
    void zurueckgezogeneBleibenDraussen()
    {
        Veranstaltung v = ausgelost(20, 3);
        Turnier &t = v.turniere[0];
        const int weg = t.runden[0].startnummern[4];
        zieheVorRundeZurueck(t, 0, weg, true, 0);
        const Auslosung vorher = t.runden[0].auslosung.gruppen;
        const int nr = meldeNach(v);
        QCOMPARE(trageInErsteRundeNach(v, t, {nr}, kJetzt), std::string());
        QCOMPARE(ohne(t.runden[0].auslosung.gruppen, nr), vorher);
        QVERIFY(auslosungPasst(t, t.runden[0]));
    }
};

QTEST_APPLESS_MAIN(TstNachtrag)
#include "tst_nachtrag.moc"
