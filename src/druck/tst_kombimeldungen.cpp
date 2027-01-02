// Meldungen in kombinierten Turnieren (src/kern/kombiniert.h, TSO F I 6.1/6.2): Auf jedem Weg steht eine Meldung zum Partner
// sofort im führenden Turnier, jeder Starter höchstens einmal. Anlass: Im Partner geparkte Meldungen tanzten nicht mit,
// standen doppelt oder fehlten in der ESV-Datei. Personen und Turniere ERFUNDEN, die ESV wird nicht angesprochen.
#include "testregelwerk.h"
#include "druck/druck.h"
#include "esv/esv.h"
#include "esv/esvimport.h"
#include "kern/abschluss.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/checkin.h"
#include "kern/kombiniert.h"
#include "kern/nachtrag.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>
#include <map>
#include <random>
#include <set>

using namespace tz;

namespace {

const std::string kJetzt = "2027-03-13T12:00:00";
constexpr int kF = 0, kP = 1; // Index des führenden Turniers und des Partners

// Zwei Turniere der ESV ohne Meldungen: Jun. II D (12,50 €, Zuschlag 3,00 €) und Jun. I D (10,00 €, Zuschlag 2,00 €).
Veranstaltung abend(StartnummernModus modus, int starter)
{
    Veranstaltung v;
    v.titel = "Erfundener Kombinationsabend";
    v.datumVon = v.datumBis = "2027-03-13";
    v.regelwerk.tso = "2027";
    v.startnummernModus = modus;
    v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
    v.esv.veranstaltung = 77;
    v.esv.status = 1;
    for (int i = 1; i <= 3; ++i)
        v.wertungsrichter.push_back({i, std::string(1, static_cast<char>('A' + i - 1)), "Erika Wertmann" + std::to_string(i), {}, "DE10000" + std::to_string(i)});
    v.funktionaere.push_back({1, "Turnierleiter", "Tim Leitner", {}, "DE1100001"});
    v.funktionaere.push_back({2, "Beisitzer", "Bea Sitzer", {}, "DE1100002"});
    for (int i = 0; i < 2; ++i) {
        Turnier t;
        t.id = i + 1;
        t.startgruppe = i == kF ? "Jun. II" : "Jun. I";
        t.startklasse = "D";
        t.titel = t.startgruppe + " D Standard";
        t.wettbewerbsart = "Einzel";
        t.turnierform = "OT";
        t.turnierart = "Standard";
        t.taenze = {"Langsamer Walzer", "Tango", "Quickstep"};
        t.turnierNummer = std::to_string(5101 + i);
        t.ausEsv = t.esvNachmeldung = true;
        t.startgeld = i == kF ? 1250 : 1000;
        t.nachmeldezuschlag = i == kF ? 300 : 200;
        t.wertungsrichterIds = {1, 2, 3};
        t.rollen.turnierleiterId = 1;
        t.rollen.beisitzerIds = {2};
        v.turniere.push_back(t);
    }
    for (int i = 1; i <= starter; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul" + std::to_string(i), "Probe", "DE20" + std::to_string(1000 + i), ""};
        s.partnerin = {"Paula" + std::to_string(i), "Probe", "DE21" + std::to_string(1000 + i), ""};
        s.verein.name = "TSC Beispielstadt";
        s.paarId = std::to_string(9000 + i);
        v.starter.push_back(s);
    }
    return v;
}

EsvStarter ausEsv(int nr, int turnier, bool gemeldet = true)
{
    EsvStarter s;
    s.id = 9000 + nr;
    s.personen = {EsvPerson{QStringLiteral("DE20%1").arg(1000 + nr), {}, QStringLiteral("Paul%1").arg(nr), QStringLiteral("Probe"), QStringLiteral("m"), {}, {}, false},
                  EsvPerson{QStringLiteral("DE21%1").arg(1000 + nr), {}, QStringLiteral("Paula%1").arg(nr), QStringLiteral("Probe"), QStringLiteral("w"), {}, {}, false}};
    s.club.name = QStringLiteral("TSC Beispielstadt");
    EsvMeldung m;
    m.turnierId = 5101 + turnier;
    m.meldung = gemeldet;
    s.meldungen = {m};
    return s;
}

EsvVeranstaltungsdaten liste(const QList<EsvStarter> &starter)
{
    EsvVeranstaltungsdaten d;
    d.veranstaltung.id = 77;
    for (int i = 0; i < 2; ++i) {
        EsvTurnier t;
        t.id = 5101 + i;
        d.veranstaltung.turniere << t;
        d.startliste.nachmeldungen << t.id;
    }
    d.startliste.status = 1;
    d.startliste.starter = starter;
    return d;
}

// Wie eine Datei des früheren Programmstands: kombiniert, danach im Partner gemeldet.
void parke(Veranstaltung &v, int starter, int nummer, Meldestatus status = Meldestatus::Regulaer)
{
    Meldung m;
    m.starterId = starter;
    m.startnummer = nummer;
    m.status = status;
    m.anwesenheit = Anwesenheit::Anwesend;
    v.turniere[kP].meldungen.push_back(m);
}

bool enthaelt(const std::vector<std::string> &l, const char *text)
{
    return std::any_of(l.begin(), l.end(), [text](const std::string &x) { return x.find(text) != std::string::npos; });
}

QString angabe(const Dokument &d, const QString &name)
{
    for (const Zeile &z : d.abschnitte.value(0).zeilen)
        if (z.zellen.value(0) == name)
            return z.zellen.value(1);
    return {};
}

std::set<int> nummern(const Dokument &d)
{
    std::set<int> n;
    for (const Zeile &z : d.abschnitte.value(0).zeilen)
        n.insert(z.zellen.value(0).toInt());
    return n;
}

// Vier Paare je Turnier (1–4, 5–8) mit Meldung, gemeinsam getanzt; 9 und 10 noch nicht gemeldet.
Veranstaltung kombiniert(StartnummernModus modus = StartnummernModus::JeTurnier)
{
    Veranstaltung v = abend(modus, 10);
    for (int i = 1; i <= 8; ++i) {
        Meldung &m = melde(v, v.turniere[i <= 4 ? kF : kP], i);
        m.anwesenheit = Anwesenheit::Anwesend;
        m.startnummer = i;
    }
    if (const std::string f = kombiniere(v, 1, 2, "Lena Sportwart", "2027-03-13"); !f.empty())
        qFatal("%s", f.c_str());
    return v;
}

} // namespace

class TstKombimeldungen : public QObject
{
    Q_OBJECT
private slots:
    // K-1, K-3, K-4: Ein Paar zum Partner steht sofort im führenden, mit der dort freien Nummer, und nur einmal.
    void meldungZumPartnerStehtImFuehrenden_data()
    {
        QTest::addColumn<int>("weg");
        QTest::newRow("Check-in") << 0;
        QTest::newRow("Starter/Startliste") << 1;
        QTest::newRow("Buchung über das Netz") << 2;
    }
    void meldungZumPartnerStehtImFuehrenden()
    {
        QFETCH(int, weg);
        Veranstaltung v = kombiniert();
        const auto zu = [&](int turnier, int starter) {
            std::string grund;
            if (weg == 0)
                meldeNachImCheckin(v, turnier, starter, &grund, kJetzt);
            else if (weg == 1)
                meldeVonHand(v, v.turniere[static_cast<std::size_t>(turnier)], starter, kJetzt, &grund);
            else {
                Checkinbuchung b;
                b.kennung = "b" + std::to_string(starter);
                b.zeitpunkt = kJetzt;
                b.starterId = starter;
                b.eintraege.push_back({v.turniere[static_cast<std::size_t>(turnier)].id, Anwesenheit::Offen, Anwesenheit::Offen, true, Sonderstart::Keine});
                grund = bucheCheckin(v, b);
            }
            return grund;
        };
        QCOMPARE(zu(kP, 9), std::string());
        Turnier &f = v.turniere[kF], &p = v.turniere[kP]; // erst jetzt: die Buchung ersetzt die ganze Veranstaltung
        QVERIFY(p.meldungen.empty());
        const Meldung *m = meldungVon(f, 9);
        QVERIFY(m && m->ursprungTurnierId == p.id);
        QCOMPARE(m->startnummer, 9); // 1–8 sind vergeben; im leeren Partner wäre es die 1
        QVERIFY(meldungZu(v, p, 9) == m && !meldungZu(v, f, 9));
        // Noch einmal, hier oder im führenden: abgelehnt, nichts doppelt.
        Veranstaltung nochmal = v;
        std::swap(v, nochmal);
        const std::string partner = zu(kP, 9), fuehrend = zu(kF, 9);
        QCOMPARE(v.turniere[kF].meldungen.size() + v.turniere[kP].meldungen.size(), std::size_t(9));
        std::swap(v, nochmal);
        QVERIFY(partner.empty() == (weg == 2)); // dieselbe Buchung noch einmal gilt als erledigt
        QVERIFY(!fuehrend.empty());
        QCOMPARE(f.meldungen.size(), std::size_t(9));
        QCOMPARE(startgeldDesStarters(v, 9).soll, Cent(weg == 1 ? 1000 : 1200)); // Check-in: mit Zuschlag des Partners
        const std::vector<int> l = nachmeldbareTurniere(v, {}, 9);
        QVERIFY(l.empty());
        // Nach dem Lösen steht es im Partner und nur dort.
        QCOMPARE(loeseKombination(v, 1), std::string());
        QVERIFY(meldungVon(p, 9) && !meldungVon(f, 9));
    }

    // K-3, Gegenrichtung mit alter Datei: geparkt, dann im führenden gemeldet.
    void geparktesPaarNichtNochEinmal()
    {
        Veranstaltung v = kombiniert();
        parke(v, 9, 9);
        std::string grund;
        QVERIFY(!meldeVonHand(v, v.turniere[kF], 9, kJetzt, &grund));
        QVERIFY2(grund.find("Meldungen übernehmen") != std::string::npos, grund.c_str());
        QCOMPARE(meldeNachImCheckin(v, kF, 9, &grund, kJetzt), 0);
        melde(v, v.turniere[kF], 9); // auch ohne zu fragen
        QCOMPARE(v.turniere[kF].meldungen.size(), std::size_t(8));
        QCOMPARE(v.turniere[kP].meldungen.size(), std::size_t(1));
    }

    // K-2: Die Startliste der ESV nachladen legt ein geparktes Paar nicht ein zweites Mal an.
    void esvNachladenOhneDoppelte()
    {
        for (const bool begonnen : {false, true}) {
            Veranstaltung v = kombiniert();
            parke(v, 9, 9);
            if (begonnen)
                beginneTurnier(v.turniere[kF], kJetzt);
            QList<EsvStarter> l;
            for (int i = 1; i <= 9; ++i)
                l << ausEsv(i, i <= 4 ? kF : kP);
            l << ausEsv(10, kP);
            QCOMPARE(aktualisiereAusEsv(v, liste(l)).fehler, QString());
            const int im = static_cast<int>(std::count_if(v.turniere[kF].meldungen.begin(), v.turniere[kF].meldungen.end(), [](const Meldung &m) { return m.starterId == 9; }));
            QCOMPARE(im, begonnen ? 0 : 1);
            QCOMPARE(v.turniere[kP].meldungen.size(), std::size_t(begonnen ? 1 : 0));
            QCOMPARE(meldungVon(v.turniere[kF], 10) != nullptr, !begonnen);
            if (!begonnen)
                QCOMPARE(meldungVon(v.turniere[kF], 10)->ursprungTurnierId, 2);
            QCOMPARE(startgeldDesStarters(v, 9).soll, Cent(1000));
        }
        // Liegen gebliebene ziehen mit ihrem Stand um: die Nachmeldung behält den Zuschlag, die Abmeldung geht der ESV vor.
        for (const Meldestatus stand : {Meldestatus::Nachgemeldet, Meldestatus::Abgemeldet}) {
            Veranstaltung alt = kombiniert();
            parke(alt, 9, 9, stand);
            aktualisiereAusEsv(alt, liste({ausEsv(9, kP)}));
            QVERIFY(meldungVon(alt.turniere[kF], 9) && meldungVon(alt.turniere[kF], 9)->status == stand);
            QCOMPARE(startgeldDesStarters(alt, 9).soll, Cent(stand == Meldestatus::Nachgemeldet ? 1200 : 0));
        }
        // Die ESV nennt es zum führenden, hier liegt es im Partner: nichts doppelt, nichts überschrieben, der Bericht sagt es.
        Veranstaltung anders = kombiniert();
        parke(anders, 9, 9);
        const EsvAbgleichbericht b = aktualisiereAusEsv(anders, liste({ausEsv(9, kF)}));
        QVERIFY(!meldungVon(anders.turniere[kF], 9) && !meldungVon(anders.turniere[kP], 9)->ausEsv);
        QVERIFY(b.hinweise.join(u'\n').contains(QStringLiteral("Meldungen übernehmen")));
        // Bei der ESV vom einen ins andere umgemeldet: bleibt gemeldet, zählt jetzt dort.
        Veranstaltung v = kombiniert();
        aktualisiereAusEsv(v, liste({ausEsv(1, kF), ausEsv(5, kP)}));
        aktualisiereAusEsv(v, liste({ausEsv(1, kP), ausEsv(5, kP)}));
        QCOMPARE(meldungVon(v.turniere[kF], 1) ? meldungVon(v.turniere[kF], 1)->ursprungTurnierId : -1, 2);
    }

    // R4-ESV-2: Die Ummeldung bei der ESV ließ eine Abmeldung im Programm und eine Nachmeldung still verschwinden.
    void ummeldungBehaeltDenStand_data()
    {
        QTest::addColumn<int>("stand");
        QTest::addColumn<bool>("ausEsvAbgemeldet");
        QTest::addColumn<int>("danach");
        QTest::newRow("im Programm abgemeldet") << int(Meldestatus::Abgemeldet) << false << int(Meldestatus::Abgemeldet);
        QTest::newRow("nachgemeldet") << int(Meldestatus::Nachgemeldet) << false << int(Meldestatus::Nachgemeldet);
        QTest::newRow("bei der ESV abgemeldet") << int(Meldestatus::Abgemeldet) << true << int(Meldestatus::Regulaer);
    }
    void ummeldungBehaeltDenStand()
    {
        QFETCH(int, stand);
        QFETCH(bool, ausEsvAbgemeldet);
        QFETCH(int, danach);
        Veranstaltung v = kombiniert();
        aktualisiereAusEsv(v, liste({ausEsv(1, kF), ausEsv(5, kP)}));
        Meldung *m = meldungVon(v.turniere[kF], 5);
        QVERIFY(m && m->ursprungTurnierId == 2);
        m->status = Meldestatus(stand);
        m->abmeldungAusEsv = ausEsvAbgemeldet;
        const EsvAbgleichbericht b = aktualisiereAusEsv(v, liste({ausEsv(1, kF), ausEsv(5, kF)}));
        m = meldungVon(v.turniere[kF], 5);
        QVERIFY(m);
        QCOMPARE(m->ursprungTurnierId, 0);
        QCOMPARE(int(m->status), danach);
        QVERIFY(!m->abmeldungAusEsv);
        const QString text = b.hinweise.join(u'\n');
        QVERIFY2(text.contains(QStringLiteral("umgemeldet")), qPrintable(text));
        QCOMPARE(text.contains(QStringLiteral("die Abmeldung bleibt")), danach == int(Meldestatus::Abgemeldet));
    }

    // R4-TQ-3: Hat das führende Turnier begonnen, ändert auch eine Ummeldung bei der ESV nichts mehr daran.
    void ummeldungNachBeginnAendertNichts()
    {
        Veranstaltung v = kombiniert();
        aktualisiereAusEsv(v, liste({ausEsv(1, kF), ausEsv(5, kP)}));
        beginneTurnier(v.turniere[kF], kJetzt);
        const EsvAbgleichbericht b = aktualisiereAusEsv(v, liste({ausEsv(1, kP), ausEsv(5, kF)}));
        const Meldung *erste = meldungVon(v.turniere[kF], 1), *zweite = meldungVon(v.turniere[kF], 5);
        QVERIFY(erste && zweite);
        QCOMPARE(erste->ursprungTurnierId, 0);
        QCOMPARE(zweite->ursprungTurnierId, 2);
        QVERIFY(!b.hinweise.isEmpty());
    }

    // K-5: Nach dem Beginn des führenden ist es eine Nachmeldung, mit Zuschlag und Vermerk; die Runde nennt das fehlende Paar.
    void nachBeginnIstEsEineNachmeldung()
    {
        Veranstaltung v = kombiniert();
        Turnier &f = v.turniere[kF];
        beginneTurnier(f, kJetzt);
        QVERIFY(meldeVonHand(v, v.turniere[kP], 9, kJetzt, nullptr));
        QVERIFY(meldungVon(f, 9)->status == Meldestatus::Nachgemeldet);
        QCOMPARE(startgeldDesStarters(v, 9).soll, Cent(1200)); // 10,00 + 2,00 des Partners
        QVERIFY(std::any_of(f.ablauf.vermerke.begin(), f.ablauf.vermerke.end(), [](const auto &x) { return x.text.find("Nr. 9 nachgemeldet") != std::string::npos; }));
        std::string grund;
        QVERIFY2(legeErsteRundeAn(f, true, regelnDesTurniers(v, f), &grund), grund.c_str());
        QVERIFY(meldeNachImCheckin(v, kP, 10, &grund, kJetzt) > 0);
        QCOMPARE(fehltInErsterRunde(v, f), std::vector<int>{10});
        f.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(!nachmeldungZuSpaet(v, v.turniere[kP]).empty());
    }

    // K-1, K-7: Alte Datei mit liegen gebliebener Meldung: in jedem Schritt und beim Abschluss genannt, im Bericht nicht
    // angetreten, auch nach dem Anlegen der Runde übernehmbar. Abgemeldete halten nichts auf.
    void alteDatei()
    {
        Veranstaltung v = kombiniert();
        Turnier &f = v.turniere[kF];
        parke(v, 9, 9, Meldestatus::Abgemeldet);
        QCOMPARE(offeneMeldungenImPartner(v, f), 0);
        QCOMPARE(kombinationshindernis(v, f), std::string());
        QCOMPARE(partnermeldungenHinweis(v, f), std::string());
        v.turniere[kP].meldungen.clear();
        parke(v, 9, 9);
        QVERIFY(kombinationshindernis(v, f).find("1 Meldung steht") != std::string::npos);
        std::string grund;
        beginneTurnier(f, kJetzt);
        QVERIFY2(legeErsteRundeAn(f, true, regelnDesTurniers(v, f), &grund), grund.c_str());
        for (const Ablaufschritt s : {Ablaufschritt::Checkin, Ablaufschritt::Rundenermittlung, Ablaufschritt::Wertung, Ablaufschritt::Turnierende}) {
            f.ablauf.schritt = s;
            f.ablauf.runde = s == Ablaufschritt::Checkin ? -1 : 0;
            QVERIFY(enthaelt(schrittHinweise(v, f, {}, kJetzt), "1 Meldung steht noch im Partnerturnier"));
        }
        const auto punkte = offeneAbschlusspunkte(abschlusslageImTurnier(v, f, Abschlussangaben{}));
        QVERIFY(std::any_of(punkte.begin(), punkte.end(), [](const Abschlusspunkt &x) { return x.text.find("noch im Partnerturnier") != std::string::npos; }));
        Druckauftrag korrigiert;
        korrigiert.liste = Liste::KorrigierteStartliste;
        korrigiert.turnierIndex = kP;
        const Dokument d = turnierbericht(v, kP);
        QCOMPARE(angabe(d, QStringLiteral("Paare angetreten")), QStringLiteral("4")); // 5–8
        QVERIFY(angabe(d, QStringLiteral("Nicht übernommen")).contains(u'9'));
        QVERIFY(angabe(turnierbericht(v, kF), QStringLiteral("Nicht übernommen")).contains(u'9'));
        QVERIFY(!nummern(erzeuge(v, korrigiert)).count(9));
        // Je Turnier nummeriert, kann dieselbe Nummer im führenden ein anderes Paar tragen: dessen Ausfall gehört nicht hierher.
        Veranstaltung gleiche = v;
        gleiche.turniere[kP].meldungen[0].startnummer = 1;
        Rundenausfall aus;
        aus.startnummer = 1;
        gleiche.turniere[kF].runden[0].ausfaelle = {aus};
        for (const Abschnitt &x : turnierbericht(gleiche, kP).abschnitte)
            QVERIFY(x.ueberschrift != QStringLiteral("Ausfälle und Disqualifikationen"));
        // Übernehmen geht noch, danach wie jede andere späte Meldung.
        Veranstaltung spaeter = v;
        QCOMPARE(kombiniere(spaeter, 1, 2, "Lena Sportwart", ""), std::string());
        QCOMPARE(fehltInErsterRunde(spaeter, spaeter.turniere[kF]), std::vector<int>{9});
        QCOMPARE(partnermeldungenHinweis(spaeter, spaeter.turniere[kF]), std::string());
        f.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QVERIFY(!kombiniere(v, 1, 2, "Lena Sportwart", "").empty());
        QVERIFY(partnermeldungenHinweis(v, f).find("nicht mitgetanzt") != std::string::npos);
    }

    // K-9: Das führende Turnier löschen nimmt die Paare des Partners nicht mit; eine Kopie führt keine zweite Kombination.
    void loeschenUndKopieren()
    {
        for (const bool mitRunde : {false, true}) {
            Veranstaltung v = kombiniert();
            if (mitRunde)
                v.turniere[kF].runden.resize(1);
            const int kopie = dupliziereTurnier(v, kF, true);
            QVERIFY(!v.turniere[static_cast<std::size_t>(kopie)].kombination.gesetzt());
            QCOMPARE(v.turniere[static_cast<std::size_t>(kopie)].meldungen.size(), std::size_t(4));
            entferneTurnier(v, kopie);
            entferneTurnier(v, kF);
            QCOMPARE(v.turniere.size(), std::size_t(1));
            QCOMPARE(v.turniere[0].meldungen.size(), std::size_t(4));
            for (const Meldung &m : v.turniere[0].meldungen)
                QCOMPARE(m.ursprungTurnierId, 0);
        }
    }

    // Prüfrunde 3: Beim Löschen des Partners blieb seine ID im führenden Turnier stehen. Seine Paare fehlten in der
    // ESV-Datei, und das nächste neue Turnier bekam die ID und war ungefragt Partner.
    void partnerLoeschen()
    {
        Veranstaltung v = kombiniert();
        v.turniere[kF].ablauf.esvErstellt = true;
        const int weg = v.turniere[kP].id;
        entferneTurnier(v, kP);
        const Turnier &f = v.turniere[kF];
        QCOMPARE(f.meldungen.size(), std::size_t(8));
        for (const Meldung &m : f.meldungen)
            QCOMPARE(m.ursprungTurnierId, 0);
        QVERIFY(!f.kombination.gesetzt() && f.kombination.genehmigtVon.empty());
        QVERIFY(!f.ablauf.esvErstellt);
        QCOMPARE(esv::erzeugeErgebnis(v, kF, {}).dokument.object().value(QStringLiteral("starter")).toArray().size(), 8);
        Turnier neu = v.turniere[kF];
        neu.id = weg; // so vergibt das Programm die frei gewordene ID wieder
        neu.meldungen.clear();
        v.turniere.push_back(neu);
        QVERIFY(partnerturniere(v, v.turniere[kF]).empty());
        QVERIFY(!fuehrendesTurnier(v, v.turniere.back()));
    }

    // Alle Meldewege in beliebiger Folge. Der erwartete Stand steht daneben und folgt nur aus den Regeln: kombiniert zählt
    // jeder Starter einmal, sonst je Turnier einmal.
    void zufall_data()
    {
        QTest::addColumn<int>("modus");
        QTest::newRow("je Turnier") << static_cast<int>(StartnummernModus::JeTurnier);
        QTest::newRow("je Tag") << static_cast<int>(StartnummernModus::JeTag);
        QTest::newRow("einheitlich") << static_cast<int>(StartnummernModus::Einheitlich);
    }
    void zufall()
    {
        QFETCH(int, modus);
        constexpr int kStarter = 12;
        int kombinationen = 0, runden = 0, umgemeldet = 0, ausgetragen = 0, geloest = 0;
        for (unsigned saat = 1; saat <= 400; ++saat) {
            std::mt19937 z(saat);
            const auto wuerfle = [&](int n) { return static_cast<int>(z() % static_cast<unsigned>(n)); };
            Veranstaltung v = abend(static_cast<StartnummernModus>(modus), kStarter);
            std::map<std::pair<int, int>, bool> soll; // Turnier, Nummer der Person → nachgemeldet
            const auto starterId = [&](int nr) {
                for (const Starter &s : v.starter)
                    if (s.paarId == std::to_string(9000 + nr))
                        return s.id;
                Starter s = abend(static_cast<StartnummernModus>(modus), nr).starter.back(); // die ESV-Liste hatte ihn entfernt
                s.id = naechsteId(v.starter);
                v.starter.push_back(s);
                return s.id;
            };
            QStringList folge;
            for (int schritt = 0; schritt < 40; ++schritt) {
                Turnier &f = v.turniere[kF];
                const bool zusammen = f.kombination.gesetzt(), begonnen = !f.runden.empty();
                const int nr = 1 + wuerfle(kStarter), ti = wuerfle(2), andere = 1 - ti;
                const int art = wuerfle(12);
                folge << QStringLiteral("%1:%2/%3").arg(art).arg(nr).arg(ti);
                const auto ort = [&](int i) -> Turnier & { return v.turniere[static_cast<std::size_t>(zusammen ? kF : i)]; };
                const bool frei = !soll.count({ti, nr}) && !(zusammen && soll.count({andere, nr}));
                // Läuft nur das eine Turnier für sich, ist das andere davon nicht berührt.
                if (art <= 4) { // melden: Check-in, von Hand oder über das Netz
                    const int id = starterId(nr);
                    std::string grund;
                    bool ging = false;
                    if (art <= 1) {
                        ging = meldeNachImCheckin(v, ti, id, &grund, kJetzt) > 0;
                    } else if (art == 2) {
                        Checkinbuchung b;
                        b.kennung = "b" + std::to_string(schritt);
                        b.zeitpunkt = kJetzt;
                        b.starterId = id;
                        b.eintraege.push_back({v.turniere[static_cast<std::size_t>(ti)].id, Anwesenheit::Offen, Anwesenheit::Offen, true, Sonderstart::Keine});
                        if (frei || (!soll.count({ti, nr}))) // schon da: gilt als doppelt gesendet
                            ging = (grund = bucheCheckin(v, b)).empty();
                    } else {
                        // Wer hier schon abgemeldet steht, wird in der Startliste wieder gemeldet, nicht neu.
                        if (const Meldung *m = meldungZu(v, v.turniere[static_cast<std::size_t>(ti)], id); m && !soll.count({ti, nr}))
                            continue;
                        const bool nach = meldungIstNachmeldung(ort(ti));
                        if (Meldung *m = meldungZu(v, v.turniere[static_cast<std::size_t>(ti)], id) ? nullptr : meldeVonHand(v, v.turniere[static_cast<std::size_t>(ti)], id, kJetzt, &grund)) {
                            ging = true;
                            m->anwesenheit = Anwesenheit::Anwesend;
                            soll[{ti, nr}] = nach;
                        }
                    }
                    // Abgemeldet im anderen Turnier der Kombination: nur mit dem Hinweis, dort zuerst zu streichen.
                    const Meldung *m = zusammen ? meldungVon(v.turniere[kF], id) : nullptr;
                    const bool dortAbgemeldet = m && !ging && m->status == Meldestatus::Abgemeldet;
                    QVERIFY2(ging == frei || dortAbgemeldet, qPrintable(QStringLiteral("Saat %1, %2: %3").arg(saat).arg(folge.join(u' '), QString::fromStdString(grund))));
                    if (ging && art <= 2)
                        soll[{ti, nr}] = true;
                } else if (art == 5 || art == 6) { // abmelden: Status oder austragen
                    if (!soll.count({ti, nr}))
                        continue;
                    const int id = starterId(nr);
                    if (art == 5)
                        meldungVon(ort(ti), id)->status = Meldestatus::Abgemeldet;
                    else
                        QVERIFY(meldeAb(v, ort(ti), id));
                    soll.erase({ti, nr});
                    ++ausgetragen;
                } else if (art == 7 || art == 8) { // Startliste der ESV nachladen
                    QList<EsvStarter> l;
                    std::map<int, std::pair<int, bool>> esv;
                    for (int i = 1; i <= kStarter; ++i)
                        if (wuerfle(3)) {
                            esv[i] = {wuerfle(2), wuerfle(5) > 0};
                            l << ausEsv(i, esv[i].first, esv[i].second);
                        }
                    if (l.isEmpty())
                        continue;
                    const auto vorher = soll;
                    std::map<std::pair<int, int>, bool> gab; // auch abgemeldete
                    for (int i = 1; i <= kStarter; ++i)
                        for (int t = 0; t < 2; ++t)
                            if (meldungZu(v, v.turniere[static_cast<std::size_t>(t)], starterId(i)))
                                gab[{t, i}] = true;
                    QCOMPARE(aktualisiereAusEsv(v, liste(l)).fehler, QString());
                    // Was die ESV ändern darf, steht danach im Programm; der Rest muss gleich geblieben sein.
                    soll.clear();
                    for (int i = 1; i <= kStarter; ++i) {
                        const int id = starterId(i);
                        for (int t = 0; t < 2; ++t) {
                            const Meldung *m = meldungZu(v, v.turniere[static_cast<std::size_t>(t)], id);
                            if (m && m->status != Meldestatus::Abgemeldet)
                                soll[{t, i}] = m->status == Meldestatus::Nachgemeldet;
                        }
                        const bool laeuft = ort(esv.count(i) ? esv[i].first : 0).ablauf.zustand == Ablaufzustand::Laeuft;
                        if (!esv.count(i) || !esv[i].second || laeuft)
                            continue;
                        const int t = esv[i].first;
                        const QString wo = QStringLiteral("Saat %1, %2: %3").arg(saat).arg(folge.join(u' ')).arg(i);
                        if (!gab.count({t, i}) && !(zusammen && gab.count({1 - t, i})))
                            QVERIFY2(soll.count({t, i}), qPrintable(wo)); // neu gemeldet, zum richtigen Turnier
                        else if (vorher.count({t, i}) || (zusammen && vorher.count({1 - t, i})))
                            QVERIFY2(soll.count({t, i}) || (zusammen && soll.count({1 - t, i})), qPrintable(wo)); // verschwindet nicht
                        umgemeldet += zusammen && vorher.count({1 - t, i}) && soll.count({t, i});
                    }
                } else if (art == 9) { // kombinieren
                    if (zusammen || begonnen)
                        continue;
                    bool doppelt = false;
                    for (const Meldung &a : f.meldungen)
                        for (const Meldung &b : v.turniere[kP].meldungen)
                            doppelt = doppelt || a.starterId == b.starterId || a.startnummer == b.startnummer;
                    QCOMPARE(kombiniere(v, 1, 2, "Lena Sportwart", "2027-03-13").empty(), !doppelt);
                    kombinationen += !doppelt;
                } else if (art == 10) { // lösen
                    if (zusammen && wuerfle(3) == 0) {
                        QCOMPARE(loeseKombination(v, 1).empty(), !begonnen);
                        geloest += !begonnen;
                    }
                } else if (schritt > 15 && !begonnen && zusammen) { // erste Runde anlegen
                    beginneTurnier(f, kJetzt);
                    runden += legeErsteRundeAn(f, true, regelnDesTurniers(v, f));
                }

                // --- was danach immer gilt -----------------------------------------------------------------
                const QByteArray wo = QStringLiteral("Saat %1, %2").arg(saat).arg(folge.join(u' ')).toUtf8();
                const bool jetztZusammen = v.turniere[kF].kombination.gesetzt();
                QVERIFY2(!jetztZusammen || v.turniere[kP].meldungen.empty(), wo.constData());
                for (const Turnier &t : v.turniere) {
                    std::set<int> wer, mitNr;
                    for (const Meldung &m : t.meldungen) {
                        QVERIFY2(wer.insert(m.starterId).second && mitNr.insert(m.startnummer).second && m.startnummer > 0, wo.constData());
                        QVERIFY2(m.ursprungTurnierId == 0 || (jetztZusammen && m.ursprungTurnierId == 2), wo.constData());
                    }
                }
                for (int i = 1; i <= kStarter; ++i) {
                    Cent geld = 0;
                    for (int t = 0; t < 2; ++t)
                        if (const auto x = soll.find({t, i}); x != soll.end())
                            geld += (t == kF ? 1250 : 1000) + (x->second ? (t == kF ? 300 : 200) : 0);
                    QVERIFY2(startgeldDesStarters(v, starterId(i)).soll == geld, (wo + ", Startgeld " + QByteArray::number(i)).constData());
                }
                const Turnier &t = v.turniere[kF];
                if (!t.runden.empty()) { // anwesend: in der Runde oder ausdrücklich genannt
                    const std::vector<int> genannt = fehltInErsterRunde(v, t);
                    for (const Meldung &m : t.meldungen)
                        if (startet(m) && m.anwesenheit == Anwesenheit::Anwesend)
                            QVERIFY2(std::count(t.runden[0].startnummern.begin(), t.runden[0].startnummern.end(), m.startnummer)
                                         + std::count(genannt.begin(), genannt.end(), m.startnummer) == 1, wo.constData());
                }
                // Startliste, Bericht und ESV-Datei des Partners nennen dieselben Paare.
                if (jetztZusammen && schritt % 5 == 0) {
                    std::set<int> eigene, esvNr;
                    int aktiv = 0;
                    for (const Meldung &m : t.meldungen)
                        if (ursprungDerMeldung(t, m) == 2) {
                            eigene.insert(m.startnummer);
                            aktiv += m.status != Meldestatus::Abgemeldet;
                        }
                    for (const QJsonValue &x : esv::erzeugeErgebnis(v, kP, {}).dokument.object().value(QStringLiteral("starter")).toArray())
                        esvNr.insert(x.toObject().value(QStringLiteral("startNr")).toInt());
                    QVERIFY2(nummern(startliste(v, kP)) == eigene && esvNr == eigene, wo.constData());
                    QVERIFY2(angabe(turnierbericht(v, kP), QStringLiteral("Paare gemeldet")).startsWith(QString::number(aktiv) + u' '), wo.constData());
                }
            }
        }
        qInfo("kombiniert %d, Runden %d, umgemeldet %d, ausgetragen %d, gelöst %d", kombinationen, runden, umgemeldet, ausgetragen, geloest);
        QVERIFY(kombinationen > 50 && runden > 30 && umgemeldet > 20 && ausgetragen > 500 && geloest > 20); // sonst prüft der Lauf nichts
    }
};

QTEST_MAIN(TstKombimeldungen)
#include "tst_kombimeldungen.moc"
