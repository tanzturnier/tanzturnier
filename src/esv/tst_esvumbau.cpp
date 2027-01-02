// Hält fest, was die Übernahme aus der ESV meldet und anlegt: ganze Listen in ihrer Reihenfolge, damit sich die
// großen Funktionen in esvimport.cpp umbauen lassen, ohne dass sich etwas verschiebt.
#include "daten/regelwerkdatei.h"
#include "esv/esvimport.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "testregelwerk.h"

#include <QtTest>

using namespace tz;

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QString zahlen(const std::vector<int> &l)
{
    QStringList t;
    for (int x : l)
        t << QString::number(x);
    return t.join(QLatin1Char(','));
}

EsvLizenztraeger person(const QString &id, const QString &nachname)
{
    EsvLizenztraeger l;
    l.id = id;
    l.vorname = QStringLiteral("Vor");
    l.nachname = nachname;
    l.club = {1, QStringLiteral("Club"), {1, QStringLiteral("TBW")}, {}, {}};
    return l;
}

EsvTurnier turnier(int id, const QString &art, const QString &gruppe, const QString &klasse, const QString &turnierart, const QString &zeit)
{
    EsvTurnier t;
    t.id = id;
    t.von = QDateTime(QDate(2027, 3, 6), QTime(0, 0));
    t.startzeit = zeit;
    t.wettbewerbsart = art;
    t.turnierform = QStringLiteral("OT");
    t.startgruppe = gruppe;
    t.startklasseLiga = klasse;
    t.turnierart = turnierart;
    return t;
}

EsvMeldung meldung(int turnier, int nummer, bool gemeldet = true, bool sperre = false)
{
    return {turnier, gemeldet, QDateTime(QDate(2027, 2, 1), QTime(8, 0)), nummer, sperre};
}

EsvStarter paar(int id, const QList<EsvMeldung> &meldungen)
{
    EsvStarter s;
    s.id = id;
    for (const char *g : {"w", "m"}) { // die ESV nennt die Dame zuerst
        EsvPerson p;
        p.id = QStringLiteral("DE%1%2").arg(id).arg(QLatin1String(g));
        p.vorname = QLatin1String(g) == QLatin1String("m") ? QStringLiteral("Herr") : QStringLiteral("Dame");
        p.nachname = QStringLiteral("P%1").arg(id);
        p.geschlecht = QLatin1String(g);
        s.personen << p;
    }
    s.club = {1, QStringLiteral("Club"), {1, QStringLiteral("HTV")}, {}, {}};
    s.meldungen = meldungen;
    return s;
}

EsvStarter team(int id, const QList<EsvMeldung> &meldungen)
{
    EsvStarter s;
    s.id = id;
    s.team = true;
    s.teamName = QStringLiteral("Team %1").arg(id);
    for (int i = 1; i <= 3; ++i) {
        EsvPerson p;
        p.id = QStringLiteral("DE%1%2").arg(id).arg(i);
        p.nachname = QStringLiteral("T%1").arg(i);
        p.startaufstellung = i < 3;
        s.personen << p;
    }
    s.aufstellungVersion = 1;
    s.meldungen = meldungen;
    return s;
}

QStringList turniertext(const Veranstaltung &v)
{
    QStringList l;
    for (const Turnier &t : v.turniere) {
        QStringList taenze;
        for (const std::string &x : t.taenze)
            taenze << qs(x);
        l << QStringLiteral("%1|%2|%3|%4|%5|%6").arg(qs(t.turnierNummer), qs(t.wettbewerbsart), qs(t.turnierform), qs(t.startgruppe), qs(t.startklasse), qs(t.turnierart))
                 + QStringLiteral("|%1 %2|%3|WDSF %4|%5 ct|WR %6|TL %7 BS %8 CH %9").arg(qs(t.datum), qs(t.uhrzeit), qs(t.zulassung), qs(t.wdsfNummer)).arg(t.startgeld)
                       .arg(zahlen(t.wertungsrichterIds)).arg(t.rollen.turnierleiterId).arg(zahlen(t.rollen.beisitzerIds)).arg(t.rollen.chairmanId)
                 + QStringLiteral("|") + taenze.join(QLatin1Char(','));
    }
    return l;
}

QStringList meldungstext(const Veranstaltung &v)
{
    QStringList l;
    for (const Turnier &t : v.turniere)
        for (const Meldung &m : t.meldungen) {
            const Starter *s = findeStarter(v, m.starterId);
            l << QStringLiteral("%1: %2 Nr. %3 Status %4 Anwesenheit %5 ESV %6/%7").arg(qs(t.turnierNummer), qs(anzeigename(*s))).arg(m.startnummer)
                     .arg(static_cast<int>(m.status)).arg(static_cast<int>(m.anwesenheit)).arg(m.ausEsv).arg(m.abmeldungAusEsv);
        }
    return l;
}

QString abgleichtext(const EsvAbgleichbericht &b)
{
    return QStringLiteral("neu %1 abgemeldet %2 entfernt %3 gesperrt %4 aktualisiert %5 „%6“").arg(b.neu).arg(b.abgemeldet).arg(b.entfernt).arg(b.gesperrt).arg(b.aktualisiert).arg(b.fehler);
}

// Ganze Liste vergleichen; bei einer Abweichung steht sie im Protokoll.
#define GLEICH(ist, soll)                                                                                                                             \
    do {                                                                                                                                              \
        const QStringList i_ = ist, s_ = soll;                                                                                                        \
        QVERIFY2(i_ == s_, qPrintable(QStringLiteral("Ist:\n\"") + i_.join(QStringLiteral("\",\n\"")) + QLatin1Char('"')));                           \
    } while (false)

} // namespace

class TstEsvumbau : public QObject
{
    Q_OBJECT

    // Ein Fall mit allen Sorten von Auffälligkeiten beim Anlegen.
    static EsvVeranstaltungsdaten anlage()
    {
        EsvVeranstaltungsdaten d;
        EsvVeranstaltung &e = d.veranstaltung;
        e.id = 77;
        e.von = QDate(2027, 3, 6);
        e.staetteOrt = QStringLiteral("Ort");
        e.bemerkung = QStringLiteral("Parken im Hof");
        e.wertungsrichter = {person(QStringLiteral("W1"), QStringLiteral("Eins")), person(QStringLiteral("W2"), QStringLiteral("Zwei"))};
        e.funktionaere = {person(QStringLiteral("F1"), QStringLiteral("Leiterin"))};
        EsvTurnier einzel = turnier(10, QStringLiteral("Einzel"), QStringLiteral("Hgr"), QStringLiteral("S"), QStringLiteral("Lat"), QStringLiteral("18.00 Uhr"));
        einzel.wertungsrichter = {QStringLiteral("W2"), QStringLiteral("W9"), QStringLiteral("W2")};
        einzel.turnierleiter = QStringLiteral("F1");
        einzel.beisitzer = QStringLiteral("F9");
        einzel.chairman = QStringLiteral("F1");
        einzel.startgebuehr = QStringLiteral("12,50");
        einzel.bemerkungen = QStringLiteral("Live-Musik");
        EsvTurnier wdsf = turnier(11, QStringLiteral("Einzel"), QStringLiteral("Hgr"), QStringLiteral("S"), QStringLiteral("Std"), QStringLiteral("20:00"));
        wdsf.wdsfTurnierId = 4711;
        wdsf.zulassung = {QStringLiteral("DTV")};
        EsvTurnier text = turnier(12, QStringLiteral("Einzel"), QStringLiteral("SenI"), QStringLiteral("E"), QStringLiteral("Lat"), QStringLiteral("9:30"));
        text.startgebuehr = QStringLiteral("frei");
        e.turniere = {einzel, wdsf, text,
                      turnier(13, QStringLiteral("Einzel"), QStringLiteral("SenII"), QStringLiteral("E"), QStringLiteral("TG"), QStringLiteral("9:00")),
                      turnier(14, QStringLiteral("FormationStdLat"), QStringLiteral("Hgr"), QStringLiteral("2BL"), QStringLiteral("Lat"), QStringLiteral("16:00")),
                      turnier(15, QStringLiteral("FormationJMC"), QStringLiteral("Hgr"), QStringLiteral("1BL"), QStringLiteral("JMC"), QStringLiteral("17:00")),
                      turnier(16, QStringLiteral("Duo"), QStringLiteral("Hgr"), QString(), QStringLiteral("Lat"), QStringLiteral("12:00")),
                      turnier(17, QStringLiteral("Mannschaft"), QStringLiteral("Hgr"), QString(), QStringLiteral("Lat"), QStringLiteral("13:00")),
                      turnier(18, QStringLiteral("Einzel"), QStringLiteral("Hgr"), QStringLiteral("A"), QStringLiteral("Foo"), QString()),
                      turnier(19, QStringLiteral("Einzel"), QStringLiteral("Hgr"), QStringLiteral("XY"), QStringLiteral("Kmb"), QStringLiteral("abends"))};
        EsvStarter leer;
        leer.id = 6;
        leer.meldungen = {meldung(10, 9)};
        d.startliste.status = 1;
        d.startliste.nachmeldungen = {10};
        d.startliste.starter = {paar(1, {meldung(10, 0), meldung(12, 21)}), paar(2, {meldung(10, 21), meldung(11, 21, false)}), paar(3, {meldung(10, 21)}),
                                paar(4, {meldung(10, 24, true, true), meldung(11, 24, true, true)}), paar(5, {meldung(99, 25)}), leer, team(7, {meldung(14, 1)})};
        d.hinweise = {QStringLiteral("Hinweis vom Laden")};
        return d;
    }

    static EsvVeranstaltungsdaten zweiTurniere()
    {
        EsvVeranstaltungsdaten d;
        d.veranstaltung.id = 77;
        d.veranstaltung.von = QDate(2027, 3, 6);
        d.veranstaltung.wertungsrichter = {person(QStringLiteral("W1"), QStringLiteral("Eins")), person(QStringLiteral("W2"), QStringLiteral("Zwei"))};
        d.veranstaltung.turniere = {turnier(10, QStringLiteral("Einzel"), QStringLiteral("Hgr"), QStringLiteral("S"), QStringLiteral("Lat"), QStringLiteral("18:00")),
                                    turnier(11, QStringLiteral("Einzel"), QStringLiteral("SenI"), QStringLiteral("S"), QStringLiteral("Std"), QStringLiteral("20:00"))};
        d.veranstaltung.turniere[0].wertungsrichter = {QStringLiteral("W1")};
        d.startliste.status = 1;
        for (int i = 1; i <= 8; ++i)
            d.startliste.starter << paar(i, {meldung(10, 20 + i)});
        return d;
    }

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    void anlegen()
    {
        EsvImportbericht b;
        const Veranstaltung v = veranstaltungAusEsv(anlage(), {}, &b);
        QStringList punkte;
        for (const Importpunkt &p : b.punkte)
            punkte << p.text + QStringLiteral(" => ") + p.einzelheiten.join(QStringLiteral(" ; "));
        GLEICH(punkte, (QStringList{
            "Nicht übernommen: Hauptgruppe A Foo, Mannschaft Hauptgruppe Latein. => Hauptgruppe A Foo (06.03., ESV-Nr. 18): Turnierart „Foo“ führt das Programm in dieser Wettbewerbsart nicht. ; Mannschaft Hauptgruppe Latein (06.03., 13:00, ESV-Nr. 17): Wettbewerbsart „Mannschaft“ übernimmt das Programm aus der ESV noch nicht.",
            "Wegen Startsperre nicht übernommen: Herr P4 / Dame P4 zu Hauptgruppe S Latein, Herr P4 / Dame P4 zu Adult S Standard. => ",
            "Von der ESV ohne Namen geliefert und nicht übernommen: Starter-ID 6. => ",
            "Andere Startnummer als bei der ESV, weil die Nummer schon vergeben ist: 1 Starter. => Herr P3 / Dame P3: Startnummer 21 der ESV ist schon vergeben; es bleibt bei 22.",
            "Hinweis vom Laden => ",
            "WDSF: Hauptgruppe S Standard. „WDSF aktualisieren“ unten in der Statusleiste holt Offizielle und Startlisten dazu. => Hauptgruppe S Standard (06.03., 20:00, ESV-Nr. 11)",
            "Liga oder Staffel in den Turnierdaten wählen, das Regelwerk führt die der ESV so nicht: Formation Hauptgruppe 2. Bundesliga Latein. => Formation Hauptgruppe 2. Bundesliga Latein (06.03., 16:00, ESV-Nr. 14): „2. Bundesliga“",
            "Die ESV nennt den Tanz nicht, bitte in den Turnierdaten wählen: Senioren I E Latein. => Senioren I E Latein (06.03., 09:30, ESV-Nr. 12): Anzahl nach dem Regelwerk: 1",
            "Startgebühr von Hand eintragen, die ESV nennt sie nur als Text: Senioren I E Latein. => Senioren I E Latein (06.03., 09:30, ESV-Nr. 12): „frei“",
            "Namen nachtragen, die ESV nennt nur die Nummer: Wertungsrichter W9, Beisitzer F9. => ",
            "Bemerkung der ESV: Parken im Hof => ",
            "Bemerkungen der ESV zu 1 Turniere, siehe Einzelheiten. => Hauptgruppe S Latein (06.03., 18:00, ESV-Nr. 10): Live-Musik",
            "Der Meldestand ist noch nicht final. Den finalen gibt es frühestens am Tag vor dem Turnier. => ",
            " => Die ESV nummeriert jedes Turnier für sich. Die Startnummern sind so übernommen; dieselbe Nummer kann deshalb in mehreren Turnieren vorkommen."}));
        GLEICH((QStringList{QStringLiteral("%1 Turniere %2 Starter %3 Meldungen %4 WR").arg(b.turniere).arg(b.starter).arg(b.meldungen).arg(b.wertungsrichter)}), (QStringList{"8 Turniere 4 Starter 5 Meldungen 3 WR"}));
        QCOMPARE(b.hinweise.size(), b.punkte.size());
        GLEICH(turniertext(v), (QStringList{
            "19|Einzel|OT|Hauptgruppe|XY|Kombination|2027-03-06 ||WDSF |0 ct|WR |TL 0 BS  CH 0|Langsamer Walzer,Tango,Wiener Walzer,Slowfox,Quickstep,Samba,Cha-Cha-Cha,Rumba,Paso Doble,Jive",
            "13|Einzel|OT|Senioren II|E|Standard|2027-03-06 09:00||WDSF |0 ct|WR |TL 0 BS  CH 0|Tango",
            "12|Einzel|OT|Senioren I|E|Latein|2027-03-06 09:30||WDSF |0 ct|WR |TL 0 BS  CH 0|",
            "16|Synchro Duo|OT|Hauptgruppe||Latein|2027-03-06 12:00||WDSF |0 ct|WR |TL 0 BS  CH 0|Samba,Cha-Cha-Cha,Rumba,Paso Doble,Jive",
            "14|Formation|OT|Hauptgruppe|2. Bundesliga|Latein|2027-03-06 16:00||WDSF |0 ct|WR |TL 0 BS  CH 0|Vortrag",
            "15|FormationJMC|OT|Hauptgruppe|1. Bundesliga|JMC|2027-03-06 17:00||WDSF |0 ct|WR |TL 0 BS  CH 0|Vortrag",
            "10|Einzel|OT|Hauptgruppe|S|Latein|2027-03-06 18:00||WDSF |1250 ct|WR 1,2|TL 1 BS 2 CH 1|Samba,Cha-Cha-Cha,Rumba,Paso Doble,Jive",
            "11|Einzel|OT|Adult|S|Standard|2027-03-06 20:00|WDSF, DTV|WDSF 4711|0 ct|WR |TL 0 BS  CH 0|Langsamer Walzer,Tango,Wiener Walzer,Slowfox,Quickstep"}));
        GLEICH(meldungstext(v), (QStringList{
            "12: Herr P1 / Dame P1 Nr. 21 Status 0 Anwesenheit 0 ESV 1/0",
            "14: Team 7 Nr. 1 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P1 / Dame P1 Nr. 23 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P2 / Dame P2 Nr. 21 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P3 / Dame P3 Nr. 22 Status 0 Anwesenheit 0 ESV 1/0",
            "11: Herr P2 / Dame P2 Nr. 21 Status 2 Anwesenheit 0 ESV 1/1"}));
        QStringList leute;
        for (const Wertungsrichter &w : v.wertungsrichter)
            leute << QStringLiteral("WR %1 %2 %3 %4 %5").arg(w.id).arg(qs(w.kennung), qs(w.name), qs(w.verbandsId)).arg(w.ausEsv);
        for (const Funktionaer &f : v.funktionaere)
            leute << QStringLiteral("F %1 %2 %3 %4 %5").arg(f.id).arg(qs(f.funktion), qs(f.name), qs(f.verbandsId)).arg(f.ausEsv);
        GLEICH(leute, (QStringList{
            "WR 1 A Vor Zwei W2 1",
            "WR 2 B W9 W9 0",
            "WR 3 C Vor Eins W1 1",
            "F 1 Turnierleiter Vor Leiterin F1 1",
            "F 2 Beisitzer F9 F9 0"}));
        QCOMPARE(v.turniere[6].esvGesperrt.size(), std::size_t(0));
    }

    // Erneuter Abruf vor Beginn: jede Meldung geht ihren eigenen Weg.
    void abgleichen()
    {
        EsvVeranstaltungsdaten d = zweiTurniere();
        Veranstaltung v = veranstaltungAusEsv(d);
        Turnier &t = v.turniere[0];
        t.meldungen[1].anwesenheit = Anwesenheit::Anwesend; // 2: laut ESV abgemeldet
        t.meldungen[2].status = Meldestatus::Abgemeldet;    // 3: hier abgemeldet
        t.meldungen[3].anwesenheit = Anwesenheit::Anwesend; // 4: von der ESV nicht mehr genannt
        t.meldungen[4].wdsfTeilnehmer = 205;                // 5: ebenso, steht bei der WDSF
        auto &l = d.startliste.starter;
        EsvStarter leer;
        leer.id = 40;
        leer.meldungen = {meldung(10, 9)};
        l = {paar(1, {meldung(10, 21, false), meldung(11, 21)}), paar(2, {meldung(10, 22, false)}), paar(3, {meldung(10, 23)}), leer,
             paar(7, {meldung(10, 27, true, true)}), paar(8, {meldung(10, 28)}), paar(9, {meldung(10, 28)})};
        EsvTurnier &e = d.veranstaltung.turniere[0];
        e.startzeitKorrigiert = QStringLiteral("18:30");
        e.startklasseLiga = QStringLiteral("A");
        e.wertungsrichter = {QStringLiteral("W2")};
        e.turnierleiter = QStringLiteral("W1");
        d.veranstaltung.turniere[1].wdsfTurnierId = 4711;
        d.veranstaltung.turniere << turnier(12, QStringLiteral("Einzel"), QStringLiteral("Hgr"), QStringLiteral("B"), QStringLiteral("Lat"), QString());
        const EsvAbgleichbericht b = aktualisiereAusEsv(v, d);
        GLEICH(b.hinweise, (QStringList{
            "Senior I S Standard: WDSF-Nummer 4711 aus der ESV übernommen.",
            "Hauptgruppe S Latein: Startzeit laut ESV jetzt „18:30“, eingetragen ist „18:00“; bitte prüfen.",
            "Hauptgruppe S Latein: Startklasse laut ESV jetzt „A“, eingetragen ist „S“; bitte prüfen.",
            "Hauptgruppe S Latein: Wertungsrichter laut ESV jetzt „Vor Zwei“, eingetragen ist „Vor Eins“; bitte prüfen.",
            "Hauptgruppe S Latein: Turnierleiter laut ESV jetzt „Vor Eins“, eingetragen ist „“; bitte prüfen.",
            "Herr P2 / Dame P2: laut ESV zu Hauptgruppe S Latein abgemeldet, hier aber eingecheckt; bitte prüfen.",
            "Herr P3 / Dame P3: im Programm zu Hauptgruppe S Latein abgemeldet, laut ESV gemeldet; die Abmeldung bleibt.",
            "Starter 40 der ESV kommt ohne Personen und ohne Team; nicht übernommen.",
            "Herr P7 / Dame P7: Startsperre laut ESV, Meldung zu Hauptgruppe S Latein entfernt.",
            "Herr P9 / Dame P9: Startnummer 28 der ESV ist schon vergeben; es bleibt bei 29.",
            "Herr P4 / Dame P4: laut ESV nicht mehr zu Hauptgruppe S Latein gemeldet, hier aber eingecheckt; bitte prüfen.",
            "Herr P5 / Dame P5: laut ESV nicht mehr zu Hauptgruppe S Latein gemeldet, steht aber in der Startliste der WDSF; die Meldung bleibt.",
            "Herr P6 / Dame P6: laut ESV nicht mehr zu Hauptgruppe S Latein gemeldet, Meldung entfernt.",
            "Hauptgruppe B Latein (ESV-Nr. 12) steht bei der ESV, aber nicht in dieser Veranstaltung."}));
        GLEICH((QStringList{abgleichtext(b)}), (QStringList{"neu 2 abgemeldet 1 entfernt 1 gesperrt 1 aktualisiert 5 „“"}));
        GLEICH(meldungstext(v), (QStringList{
            "10: Herr P1 / Dame P1 Nr. 21 Status 2 Anwesenheit 0 ESV 1/1",
            "10: Herr P2 / Dame P2 Nr. 22 Status 0 Anwesenheit 1 ESV 1/0",
            "10: Herr P3 / Dame P3 Nr. 23 Status 2 Anwesenheit 0 ESV 1/0",
            "10: Herr P4 / Dame P4 Nr. 24 Status 0 Anwesenheit 1 ESV 1/0",
            "10: Herr P5 / Dame P5 Nr. 25 Status 0 Anwesenheit 0 ESV 0/0",
            "10: Herr P8 / Dame P8 Nr. 28 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P9 / Dame P9 Nr. 29 Status 0 Anwesenheit 0 ESV 1/0",
            "11: Herr P1 / Dame P1 Nr. 21 Status 0 Anwesenheit 0 ESV 1/0"}));
        QCOMPARE(v.starter.size(), std::size_t(7)); // 6 und 7 haben keine Meldung mehr, 9 ist neu
    }

    // WDSF-Turnier mit Startern von dort: wer ohne MIN dazukommt, steht im ersten Hinweis.
    void abgleichenMitWdsf()
    {
        EsvVeranstaltungsdaten d = zweiTurniere();
        d.startliste.starter.resize(2);
        d.veranstaltung.turniere[0].wdsfTurnierId = 4711;
        Veranstaltung v = veranstaltungAusEsv(d);
        Starter s;
        s.id = naechsteId(v.starter);
        s.partner = {"Herr", "P3", {}, "10000001"};
        s.partnerin = {"Dame", "P3", {}, "10000002"};
        v.starter.push_back(s);
        melde(v, v.turniere[0], s.id).wdsfTeilnehmer = 203;
        d.startliste.starter << paar(3, {meldung(10, 23)}) << paar(4, {meldung(10, 24, true, true)});
        EsvStarter teils = paar(2, {meldung(10, 22)});
        teils.id = 50;
        teils.personen[0].id = QStringLiteral("DE999");
        d.startliste.starter[1] = teils;
        d.veranstaltung.turniere[0].wdsfTurnierId = 4712;
        const EsvAbgleichbericht b = aktualisiereAusEsv(v, d);
        GLEICH(b.hinweise, (QStringList{
            "Die ESV nennt zu diesen Startern keine MIN (bei Teams: im Programm fehlt die WDSF-Kennung): Herr P2 / Dame P2; Herr P3 / Dame P3. Sie lassen sich nicht mit der Startliste der WDSF abgleichen und werden neu angelegt. Stehen sie dort auch, sind sie danach doppelt: vorher beim Starter der WDSF die DTV-Nummern oder die Paar- bzw. Teamnummer nachtragen.",
            "Adult S Latein: Die ESV nennt die WDSF-Nummer 4712, eingetragen ist 4711; bitte prüfen.",
            "Herr P2 / Dame P2: Startnummer 22 der ESV ist schon vergeben; es bleibt bei 24.",
            "Herr P3 / Dame P3: Startnummer 23 der ESV ist schon vergeben; es bleibt bei 25.",
            "Herr P4 / Dame P4: Startsperre laut ESV, Meldung zu Adult S Latein entfernt.",
            "Herr P2 / Dame P2: laut ESV nicht mehr zu Adult S Latein gemeldet, Meldung entfernt."}));
        GLEICH((QStringList{abgleichtext(b)}), (QStringList{"neu 2 abgemeldet 0 entfernt 1 gesperrt 0 aktualisiert 1 „“"}));
        GLEICH(meldungstext(v), (QStringList{
            "10: Herr P1 / Dame P1 Nr. 21 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P3 / Dame P3 Nr. 23 Status 0 Anwesenheit 0 ESV 0/0",
            "10: Herr P2 / Dame P2 Nr. 24 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P3 / Dame P3 Nr. 25 Status 0 Anwesenheit 0 ESV 1/0"}));
        QCOMPARE(v.turniere[0].esvGesperrt.size(), std::size_t(1));
    }

    // Hat das Turnier begonnen, bleibt sein Feld; die Aufstellung der Teams bleibt, wie sie hier gewählt ist.
    void abgleichenNachBeginn()
    {
        EsvVeranstaltungsdaten d = zweiTurniere();
        d.startliste.starter.resize(3);
        d.veranstaltung.turniere << turnier(14, QStringLiteral("FormationStdLat"), QStringLiteral("Hgr"), QStringLiteral("RL"), QStringLiteral("Lat"), QStringLiteral("10:00"));
        d.startliste.digitaleStartaufstellung = {14};
        d.startliste.starter << team(7, {meldung(14, 1)});
        Veranstaltung v = veranstaltungAusEsv(d);
        auto &formation = v.starter.back();
        formation.aufstellung[0].startet = false; // hier getauscht
        formation.aufstellung[2].startet = true;
        for (Turnier &t : v.turniere)
            if (t.turnierNummer == "10")
                t.ablauf.zustand = Ablaufzustand::Laeuft;
        d.startliste.starter.removeAt(0);
        d.startliste.starter[0].meldungen[0].meldung = false;
        d.startliste.starter.last().aufstellungVersion = 3;
        d.startliste.starter << paar(9, {meldung(10, 29)});
        const EsvAbgleichbericht b = aktualisiereAusEsv(v, d);
        GLEICH(b.hinweise, (QStringList{
            "Herr P2 / Dame P2: Hauptgruppe S Latein hat begonnen, die Meldung bleibt dort unverändert.",
            "Team 7: Die hier gewählte Aufstellung bleibt, sie weicht von der ESV ab; bitte unter „Aufstellungen …“ prüfen.",
            "Team 7: Die ESV führt Startkarte Version 3, geprüft ist Version 1. Sie gilt weiter, bis unter „Aufstellungen …“ die neue als geprüft bestätigt ist.",
            "Herr P9 / Dame P9: Hauptgruppe S Latein hat begonnen, die Meldung bleibt dort unverändert."}));
        GLEICH((QStringList{abgleichtext(b)}), (QStringList{"neu 0 abgemeldet 0 entfernt 0 gesperrt 0 aktualisiert 3 „“"}));
        GLEICH(meldungstext(v), (QStringList{
            "14: Team 7 Nr. 1 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P1 / Dame P1 Nr. 21 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P2 / Dame P2 Nr. 22 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P3 / Dame P3 Nr. 23 Status 0 Anwesenheit 0 ESV 1/0"}));
        QStringList tanzen;
        for (const Aktiver &a : v.starter.back().aufstellung)
            tanzen << QStringLiteral("%1 %2").arg(qs(a.person.dtvId)).arg(a.startet);
        GLEICH(tanzen, (QStringList{
            "DE71 0",
            "DE72 1",
            "DE73 1"}));
    }

    // Gemeinsam getanzt: Die Meldungen stehen im führenden Turnier mit ihrem Ursprung.
    void abgleichenKombiniert()
    {
        EsvVeranstaltungsdaten d = zweiTurniere();
        d.startliste.starter.resize(4);
        d.startliste.starter[2].meldungen = {meldung(11, 23)};
        d.startliste.starter[3].meldungen = {meldung(11, 24)};
        Veranstaltung v = veranstaltungAusEsv(d);
        Turnier &a = v.turniere[0], &p = v.turniere[1];
        a.kombination.mitTurnierIds = {p.id};
        for (Meldung m : p.meldungen) {
            m.ursprungTurnierId = p.id;
            a.meldungen.push_back(m);
        }
        p.meldungen.clear();
        d.startliste.starter[0].meldungen = {meldung(11, 21)};                  // umgemeldet
        d.startliste.starter[1].meldungen = {meldung(10, 22), meldung(11, 22)}; // zu beiden
        d.startliste.starter.removeAt(3);                                       // nicht mehr genannt
        const EsvAbgleichbericht b = aktualisiereAusEsv(v, d);
        GLEICH(b.hinweise, (QStringList{
            "Herr P1 / Dame P1: bei der ESV zu Senioren I S Standard umgemeldet.",
            "Herr P2 / Dame P2 ist im kombinierten Turnier schon gemeldet; die Meldung zu Senioren I S Standard bleibt weg.",
            "Herr P4 / Dame P4: laut ESV nicht mehr zu Senioren I S Standard gemeldet, Meldung entfernt."}));
        GLEICH((QStringList{abgleichtext(b)}), (QStringList{"neu 0 abgemeldet 0 entfernt 1 gesperrt 0 aktualisiert 3 „“"}));
        GLEICH(meldungstext(v), (QStringList{
            "10: Herr P1 / Dame P1 Nr. 21 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P2 / Dame P2 Nr. 22 Status 0 Anwesenheit 0 ESV 1/0",
            "10: Herr P3 / Dame P3 Nr. 23 Status 0 Anwesenheit 0 ESV 1/0"}));
    }

    void abgleichenAbgelehnt()
    {
        EsvVeranstaltungsdaten d = zweiTurniere();
        Veranstaltung v = veranstaltungAusEsv(d);
        d.startliste.starter.clear();
        GLEICH((QStringList{abgleichtext(aktualisiereAusEsv(v, d))}), (QStringList{"neu 0 abgemeldet 0 entfernt 0 gesperrt 0 aktualisiert 0 „Die ESV liefert eine leere Startliste. Der vorhandene Stand bleibt.“"}));
        QCOMPARE(v.starter.size(), std::size_t(8));
    }
};

QTEST_GUILESS_MAIN(TstEsvumbau)
#include "tst_esvumbau.moc"
