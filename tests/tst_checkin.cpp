// Check-in über die Veranstaltung: Bereich, Schnellsuche, Anwesenheit, Nachmeldung.
// Nur erfundene Namen.
#include "kern/checkin.h"
#include "kern/startbuch.h"
#include "kern/stammdaten.h"

#include <QtTest>

using namespace tz;

namespace {

Starter paar(int id, const char *herr, const char *dame, const char *dtv = "")
{
    Starter s;
    s.id = id;
    s.partner = {"Max", herr, dtv, ""};
    s.partnerin = {"Erika", dame, "", ""};
    s.verein.name = "TSC Beispielstadt";
    return s;
}

// Zwei Tage, drei Turniere; Paar 1 tanzt Samstag zwei Turniere.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.starter = {paar(1, "Mustermann", "Musterfrau", "12345"), paar(2, "Beispiel", "Probe"), paar(3, "Übermut", "Lustig")};
    for (const char *datum : {"2026-12-19", "2026-12-19", "2026-12-20"}) {
        Turnier t;
        t.datum = datum;
        v.turniere.push_back(t);
    }
    melde(v, v.turniere[0], 1);
    melde(v, v.turniere[1], 1);
    melde(v, v.turniere[0], 2);
    melde(v, v.turniere[2], 3);
    return v;
}

} // namespace

class TstCheckin : public QObject {
    Q_OBJECT
private slots:
    void bereichNachTagOderTurnier()
    {
        const Veranstaltung v = veranstaltung();
        QCOMPARE(turniertage(v), (std::vector<std::string>{"2026-12-19", "2026-12-20"}));
        QCOMPARE(turniereImBereich(v, {"2026-12-19", -1}), (std::vector<int>{0, 1}));
        QCOMPARE(turniereImBereich(v, {"", -1}).size(), size_t(3));
        QCOMPARE(turniereImBereich(v, {"", 2}), (std::vector<int>{2}));
    }

    void schnellsucheEinFeld()
    {
        const Veranstaltung v = veranstaltung();
        const Checkinbereich sa{"2026-12-19", -1};
        auto ids = [&](const std::string &e, const Checkinbereich &b) {
            std::vector<int> r;
            for (const auto &t : sucheZumCheckin(v, b, e))
                r.push_back(t.starterId);
            return r;
        };
        QCOMPARE(ids("muster", sa), (std::vector<int>{1}));     // Teil des Nachnamens
        QCOMPARE(ids("*probe*", sa), (std::vector<int>{2}));    // Platzhalter, Partnerin
        QCOMPARE(ids("12345", sa), (std::vector<int>{1}));      // Verbands-ID
        const int nr2 = meldungVon(v.turniere[0], 2)->startnummer;
        QCOMPARE(ids(std::to_string(nr2), sa), (std::vector<int>{2})); // Startnummer
        QVERIFY(ids("übermut", sa).empty());                    // anderer Tag
        QCOMPARE(ids("ÜBERMUT", {"", -1}), (std::vector<int>{3})); // Umlaut, Groß/Klein
        QVERIFY(ids("", sa).empty());
        const auto t = sucheZumCheckin(v, sa, "Mustermann");
        QCOMPARE(t.front().startnummern.size(), size_t(v.startnummernModus == StartnummernModus::JeTurnier ? 2 : 1));
    }

    // Nr. 5 als Solist und als Paar: beide gefunden, Paar zuerst, unabhängig von der Listenfolge.
    void schnellsucheNummerZweimal()
    {
        Veranstaltung v = veranstaltung();
        v.startnummernModus = StartnummernModus::Einheitlich;
        const int nr = meldungVon(v.turniere[0], 1)->startnummer;
        Starter solo;
        solo.id = 90;
        solo.art = StarterArt::Einzel;
        solo.partner.nachname = "Solo";
        v.starter.insert(v.starter.begin(), solo);
        Meldung m;
        m.starterId = 90;
        m.startnummer = nr;
        v.turniere[2].meldungen.push_back(m);
        const auto t = sucheZumCheckin(v, {"", -1}, std::to_string(nr));
        QCOMPARE(t.size(), size_t(2));
        QCOMPARE(t[0].starterId, 1);
        QCOMPARE(t[1].starterId, 90);
    }

    void anwesenheitJeTurnier()
    {
        Veranstaltung v = veranstaltung();
        const Checkinbereich sa{"2026-12-19", -1};
        QCOMPARE(meldungenZumCheckin(v, sa, 1).size(), size_t(2));
        QVERIFY(checkeEin(v, 0, 1, Anwesenheit::Anwesend).empty());
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::FehltEntschuldigt).empty());
        const auto z = meldungenZumCheckin(v, sa, 1);
        QCOMPARE(z[0].anwesenheit, Anwesenheit::Anwesend);
        QCOMPARE(z[1].anwesenheit, Anwesenheit::FehltEntschuldigt);
        // Entschuldigte einchecken nur mit Einstellung
        QVERIFY(!checkeEin(v, 1, 1, Anwesenheit::Anwesend).empty());
        v.checkin.entschuldigteEinchecken = true;
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::Anwesend).empty());
        QVERIFY(!checkeEin(v, 2, 1, Anwesenheit::Anwesend).empty()); // nicht gemeldet
    }

    void nachmeldungNachEinstellung()
    {
        Veranstaltung v = veranstaltung();
        const Checkinbereich sa{"2026-12-19", -1};
        QCOMPARE(nachmeldbareTurniere(v, sa, 2), (std::vector<int>{1}));
        std::string f;
        v.checkin.nachmeldung = Nachmeldemodus::NichtErlauben;
        QCOMPARE(meldeNachImCheckin(v, 1, 2, &f), 0);
        QVERIFY(!f.empty());
        v.checkin.nachmeldung = Nachmeldemodus::NurEintragen;
        QVERIFY(meldeNachImCheckin(v, 1, 2) > 0);
        QCOMPARE(meldungVon(v.turniere[1], 2)->anwesenheit, Anwesenheit::Offen);
        QCOMPARE(meldungVon(v.turniere[1], 2)->status, Meldestatus::Nachgemeldet);
        QCOMPARE(meldeNachImCheckin(v, 1, 2), 0); // schon gemeldet
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        QVERIFY(meldeNachImCheckin(v, 0, 3) > 0);
        QCOMPARE(meldungVon(v.turniere[0], 3)->anwesenheit, Anwesenheit::Anwesend);
    }

    // Startbuch mit anderer Klasse (docs/anforderungen-dtv.md 2.7)
    void abweichendeKlasseLautStartbuch()
    {
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "D";
        t.turnierart = "Standard";
        v.turniere.push_back(t);
        const char *klassen[] = {"D", "C", "C", "C", "", "C"};
        for (int i = 0; i < 6; ++i) {
            Starter s;
            s.id = i + 1;
            s.startbuch.resize(2);
            s.startbuch[0].turnierart = "Latein"; // zählt hier nicht
            s.startbuch[0].startklasse = "A";
            s.startbuch[1].turnierart = "Standard";
            s.startbuch[1].startklasse = klassen[i];
            v.starter.push_back(s);
            melde(v, v.turniere[0], s.id);
        }
        meldungVon(v.turniere[0], 3)->sonderstart = Sonderstart::MittanzenderSieger;
        meldungVon(v.turniere[0], 4)->status = Meldestatus::Abgemeldet;
        const int zwei = meldungVon(v.turniere[0], 2)->startnummer, sechs = meldungVon(v.turniere[0], 6)->startnummer;
        QCOMPARE(abweichendeKlassen(v, v.turniere[0]), (std::vector<int>{std::min(zwei, sechs), std::max(zwei, sechs)}));
    }

    // Turnier aus der ESV: Nachmeldung nur mit deren Erlaubnis; Sieger und Aufsteiger immer
    void nachmeldungLautEsv()
    {
        Veranstaltung v = veranstaltung();
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        v.turniere[1].ausEsv = true;
        std::string f;
        QCOMPARE(meldeNachImCheckin(v, 1, 2, &f), 0);
        QVERIFY(f.find("ESV") != std::string::npos);
        QVERIFY(!meldungVon(v.turniere[1], 2));
        Veranstaltung w = v;
        QVERIFY(meldeNachImCheckin(w, 1, 2, &f, {}, Sonderstart::Aufsteiger) > 0);
        QCOMPARE(meldungVon(w.turniere[1], 2)->sonderstart, Sonderstart::Aufsteiger);
        v.turniere[1].esvNachmeldung = true;
        QVERIFY(meldeNachImCheckin(v, 1, 2, &f) > 0);
    }
};

QTEST_APPLESS_MAIN(TstCheckin)
#include "tst_checkin.moc"
