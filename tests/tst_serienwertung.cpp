// Serienwertung Senioren Gold Cup und Senioren Diamond Cup (TSO 2027 F I 4.12.5 bis 4.12.7,
// 4.13.2, 9.1). Erwartete Werte sind von Hand gerechnet, die Rechnung steht jeweils dabei.
#include "daten/seriendatei.h"
#include "daten/speicher.h"
#include "druck/druck.h"
#include "kern/engine.h"
#include "kern/serienwertung.h"
#include "testregelwerk.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

struct Eintrag {
    const char *name;
    int platz; // 0 = disqualifiziert
    const char *id = "";
};

// Eingelesenes Turnier (nicht von Hand).
Serienturnier turnier(const std::string &ort, const std::string &datum, const std::vector<Eintrag> &l, bool abschluss = false)
{
    Serienturnier t;
    t.ort = ort;
    t.datum = datum;
    t.datei = ort + ".json";
    t.turnierId = 1;
    t.startgruppe = "Senioren Gold";
    t.abschluss = abschluss;
    for (const Eintrag &x : l) {
        Serienteilnehmer y;
        y.startnummer = static_cast<int>(t.teilnehmer.size()) + 1;
        y.name = x.name;
        y.verein = "TSC";
        y.starterId = x.id;
        y.status = x.platz ? Serienstatus::Platziert : Serienstatus::Disqualifiziert;
        y.platz = x.platz;
        t.teilnehmer.push_back(y);
    }
    return t;
}

Serienzusammenstellung serie(const std::vector<Serienturnier> &l, int qualifikationen = 5)
{
    Serienzusammenstellung z;
    z.titel = "Senioren Gold Cup 2027";
    z.regeln = serienregelnAm("2027-03-06", &z.regelwerk).value_or(Serienregeln{});
    z.qualifikationen = qualifikationen;
    for (const Serienturnier &t : l)
        if (const std::string g = fuegeSerienturnierHinzu(z, t); !g.empty())
            qWarning("%s", g.c_str());
    return z;
}

// „A=1./155 B=2./75“
std::string folge(const Serienzusammenstellung &z)
{
    std::string s;
    for (const Serienzeile &x : werteSerie(z).zeilen)
        s += (s.empty() ? "" : " ") + findeSerienpaar(z, x.paarId)->name + "=" + platzText(x.platz) + "/" + std::to_string(x.summe);
    return s;
}

std::string zellen(const Serienzusammenstellung &z, const std::string &name)
{
    std::string s;
    for (const Serienzeile &x : werteSerie(z).zeilen)
        if (findeSerienpaar(z, x.paarId)->name == name)
            for (const Serienzelle &c : x.zellen)
                s += "[" + serienzellenText(c) + "]";
    return s;
}

bool hinweis(const Serienzusammenstellung &z, const char *teil)
{
    const auto l = werteSerie(z).hinweise;
    return std::any_of(l.begin(), l.end(), [&](const std::string &s) { return s.find(teil) != std::string::npos; });
}

// Fünf Paare in der Endrunde, Paar i bei allen fünf Wertungsrichtern auf Platz i.
Veranstaltung veranstaltung(const std::string &gruppe, const std::string &form, bool fertig = true)
{
    Veranstaltung v;
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    v.turnierstaette.ort = "Bremen";
    Turnier t;
    t.id = 7;
    t.titel = gruppe + " Standard";
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.turnierart = "Standard";
    t.startgruppe = gruppe;
    t.startklasse = "A/S";
    t.datum = "2027-03-06";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
        Starter s;
        s.id = i;
        s.partner = {"Max", "Muster" + std::to_string(i), {}, {}};
        s.partnerin = {"Mia", "Muster" + std::to_string(i), {}, {}};
        s.verein.name = "TSC " + std::to_string(i);
        s.paarId = "P" + std::to_string(i);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    std::string fehler;
    if (!legeErsteRundeAn(t, false, regelnDesTurniers(v, t), &fehler, 0, "endrunde"))
        qWarning("%s", fehler.c_str());
    else if (fertig)
        for (auto &tanz : t.runden[0].wertungen)
            for (std::size_t s = 0; s < t.runden[0].startnummern.size(); ++s)
                tanz[s].assign(5, t.runden[0].startnummern[s]);
    v.turniere = {t};
    return v;
}

} // namespace

class TstSerienwertung : public QObject
{
    Q_OBJECT

private slots:
    void regelnAusDerDatei()
    {
        std::string name;
        const auto r = serienregelnAm("2027-03-06", &name);
        QVERIFY(r);
        QCOMPARE(name, std::string("TSO 2027"));
        QCOMPARE(r->startgruppen, (std::vector<std::string>{"Senioren Gold", "Senioren Diamond"}));
        QCOMPARE(r->teiler, 2);
        QCOMPARE(r->faktorAbschluss, 2);
        QCOMPARE(r->qualifikationen, 5); // Ausschreibung 2027
        // Tabelle F I 9.1: 80 75 72 70 68 66 64, dann ab Platz 8 (63) je Platz ein Punkt weniger bis 11 auf Platz 60, danach 10.
        const int anfang[] = {80, 75, 72, 70, 68, 66, 64};
        for (int p = 1; p <= 7; ++p)
            QCOMPARE(serienpunkte(*r, p), anfang[p - 1]);
        for (int p = 8; p <= 60; ++p)
            QCOMPARE(serienpunkte(*r, p), 71 - p);
        for (int p : {61, 79, 80, 200})
            QCOMPARE(serienpunkte(*r, p), 10);
        QCOMPARE(serienpunkte(*r, 0), 0);
        QVERIFY(!serienregelnAm("2026-03-06")); // die Serien gibt es erst ab der TSO 2027
    }

    // F I 4.12.6: Hälfte, abgerundet; schlechtere gestrichen. Abschluss doppelt und nie gestrichen (4.12.5).
    void haelfteUndAbschluss()
    {
        std::vector<Serienturnier> l = {turnier("Q1", "2027-02-01", {{"A", 3}, {"B", 1}}), turnier("Q2", "2027-03-01", {{"A", 1}, {"B", 2}}),
                                        turnier("Q3", "2027-04-01", {{"A", 2}}), turnier("Q4", "2027-05-01", {{"A", 4}, {"B", 9}}),
                                        turnier("Q5", "2027-06-01", {{"A", 5}})};
        Serienzusammenstellung z = serie(l);
        // A: 80 + 75, gestrichen 72, 70, 68. B: 80 + 75, gestrichen 62.
        QCOMPARE(folge(z), std::string("A=1.–2./155 B=1.–2./155"));
        QCOMPARE(zellen(z, "A"), std::string("[(3. / 72)][1. / 80][2. / 75][(4. / 70)][(5. / 68)]"));
        QVERIFY(hinweis(z, "Das Abschlussturnier fehlt noch"));
        QVERIFY(!werteSerie(z).endgueltig);
        // Abschluss: A Platz 5 = 2 × 68 = 136, B Platz 4 = 2 × 70 = 140.
        QVERIFY(fuegeSerienturnierHinzu(z, turnier("Finale", "2027-10-30", {{"A", 5}, {"B", 4}}, true)).empty());
        QCOMPARE(folge(z), std::string("B=1./295 A=2./291"));
        QVERIFY(zellen(z, "B").ends_with("[4. / 140]"));
        QVERIFY(werteSerie(z).endgueltig);
        QVERIFY(hinweis(z, "Seriensieger: B mit 295 Punkten"));
        // Vier Turniere: zwei zählen. Drei: eines.
        z = serie({l[0], l[1], l[2], l[3]}, 4);
        QCOMPARE(werteSerie(z).gewertet, 2);
        z = serie({l[0], l[1], l[2]}, 3);
        QCOMPARE(werteSerie(z).gewertet, 1);
        QCOMPARE(folge(z), std::string("A=1.–2./80 B=1.–2./80"));
    }

    // Wie viele zählen, hängt an der Zahl der Serie, nicht an den schon eingelesenen: nach einem Turnier wären es sonst null.
    void zwischenstand()
    {
        const Serienzusammenstellung z = serie({turnier("Q1", "2027-02-01", {{"A", 1}, {"B", 2}})});
        QCOMPARE(folge(z), std::string("A=1./80 B=2./75"));
        QVERIFY(hinweis(z, "Zwischenstand: 1 von 5"));
        const Serienzusammenstellung zuViele = serie({turnier("Q1", "2027-02-01", {{"A", 1}}), turnier("Q2", "2027-03-01", {{"A", 1}})}, 1);
        QVERIFY(hinweis(zuViele, "vorgesehen sind 1"));
        QVERIFY(!werteSerie(zuViele).endgueltig);
    }

    void platzgleichheitDisqualifikationUndFehlen()
    {
        // B und C teilen Platz 2.–3.: beide die Punkte des besseren Platzes (9.1.1). D disqualifiziert: 0.
        const Serienzusammenstellung z = serie({turnier("Q1", "2027-02-01", {{"A", 1}, {"B", 2}, {"C", 2}, {"D", 0}})});
        QCOMPARE(folge(z), std::string("A=1./80 B=2.–3./75 C=2.–3./75 D=/0"));
        QCOMPARE(zellen(z, "D"), std::string("[D / 0]"));
        // Platz 1 am Ende geteilt: kein Sieger genannt.
        const Serienzusammenstellung g = serie({turnier("Q1", "2027-02-01", {{"A", 1}}), turnier("Q2", "2027-03-01", {{"B", 1}}),
                                                turnier("F", "2027-10-01", {{"A", 1}, {"B", 1}}, true)}, 2);
        QCOMPARE(folge(g), std::string("A=1.–2./240 B=1.–2./240"));
        QVERIFY(hinweis(g, "Platz 1 ist geteilt (240 Punkte)"));
        QVERIFY(!hinweis(g, "Seriensieger"));
    }

    void zuordnungDerPaare()
    {
        // Gleiche ID trotz anderem Namen, gleicher Name ohne ID, verschiedene IDs trotz gleichem Namen.
        Serienzusammenstellung z = serie({turnier("Q1", "2027-02-01", {{"Alt", 1, "1"}, {"B", 2, "2"}, {"C", 3, "3"}}),
                                          turnier("Q2", "2027-03-01", {{"Neu", 1, "1"}, {" b ", 2}, {"C", 3, "9"}})});
        QCOMPARE(z.paare.size(), std::size_t(4));
        QCOMPARE(folge(z), std::string("Alt=1./160 B=2./150 C=3.–4./72 C=3.–4./72"));
        QVERIFY(hinweis(z, "C steht zweimal in der Wertung"));
        QVERIFY(!setzeSerienzuordnung(z, 1, 2, z.paare[0].id).empty()); // dort schon belegt
        QVERIFY(setzeSerienzuordnung(z, 1, 2, z.paare[2].id).empty());
        QCOMPARE(z.paare.size(), std::size_t(3));
        QCOMPARE(folge(z), std::string("Alt=1./160 B=2./150 C=3./144"));
        aktualisiereSerienturnier(z, 1, turnier("Q2", "2027-03-01", {{"Neu", 2, "1"}, {"b", 1}, {"C", 3, "9"}}));
        QCOMPARE(folge(z), std::string("Alt=1.–2./155 B=1.–2./155 C=3./144")); // Handzuordnung bleibt
        z.paare[0].ausserWertung = true;
        QCOMPARE(folge(z), std::string("B=1./155 C=2./144"));
    }

    void abgelehnteTurniere()
    {
        Serienzusammenstellung z = serie({turnier("Q1", "2027-02-01", {{"A", 1}}), turnier("F", "2027-10-01", {{"A", 1}}, true)});
        const QJsonObject vorher = serieNachJson(z);
        QVERIFY(!fuegeSerienturnierHinzu(z, turnier("Q1", "2027-02-01", {{"A", 1}})).empty());
        QVERIFY(!fuegeSerienturnierHinzu(z, turnier("F2", "2027-10-02", {{"A", 1}}, true)).empty());
        Serienturnier andere = turnier("Q2", "2027-03-01", {{"A", 1}});
        andere.startgruppe = "Senioren Diamond";
        QVERIFY(!fuegeSerienturnierHinzu(z, andere).empty());
        QCOMPARE(serieNachJson(z), vorher);
        // Nur eines ist der Abschluss.
        setzeAbschlussturnier(z, 0, true);
        QVERIFY(z.turniere[0].abschluss && !z.turniere[1].abschluss);
        QVERIFY(hinweis(z, "liegt vor einer Qualifikation"));
    }

    void handturnier()
    {
        Serienzusammenstellung z = serie({turnier("Q1", "2027-02-01", {{"A", 1}, {"B", 2}})});
        Serienturnier h;
        h.ort = "Kiel";
        h.datum = "2027-03-01";
        QVERIFY(fuegeSerienturnierHinzu(z, h).empty());
        const int a = z.paare[0].id, b = z.paare[1].id;
        for (const char *falsch : {"0", "3,5", "x", "1000", "-1"})
            QVERIFY2(!setzeSerienplatz(z, 1, a, falsch).empty(), falsch);
        QVERIFY(!setzeSerienplatz(z, 0, a, "1").empty()); // eingelesenes Turnier
        QVERIFY(setzeSerienplatz(z, 1, a, "3").empty());
        QCOMPARE(folge(z), std::string("A=1./152 B=2./75"));
        // Anzeige unverändert bestätigt, auch gestrichen
        QVERIFY(setzeSerienplatz(z, 1, a, "(3. / 72)").empty());
        QCOMPARE(folge(z), std::string("A=1./152 B=2./75"));
        QVERIFY(setzeSerienplatz(z, 1, b, "d").empty());
        QCOMPARE(zellen(z, "B"), std::string("[2. / 75][D / 0]"));
        QVERIFY(setzeSerienplatz(z, 1, b, "D / 0").empty());
        QVERIFY(setzeSerienplatz(z, 1, a, "").empty());
        QCOMPARE(folge(z), std::string("A=1./80 B=2./75"));
        const int neu = neuesSerienpaar(z, "C", "TSC");
        QVERIFY(setzeSerienplatz(z, 1, neu, "1.").empty());
        QCOMPARE(folge(z), std::string("A=1.–2./80 C=1.–2./80 B=3./75"));
        entferneSerienturnier(z, 1);
        QVERIFY(findeSerienpaar(z, neu));
    }

    void ausDerVeranstaltung()
    {
        // Die ESV liefert die Cups als Einladungsturnier (EL): Die Startgruppe entscheidet.
        for (const char *form : {"SQ", "SA", "EL"}) {
            const Veranstaltung v = veranstaltung("Senioren Gold", form);
            const Turnier &t = v.turniere[0];
            QVERIFY(serienregelnImTurnier(v, t));
            QCOMPARE(serienturnierHindernis(v, t), std::string());
            const Serienturnier s = leseSerienturnier(v, t, "a.json");
            QCOMPARE(s.abschluss, std::string(form) == "SA");
            QCOMPARE(s.ort, std::string("Bremen"));
            QCOMPARE(s.teilnehmer.size(), std::size_t(5));
            for (const Serienteilnehmer &x : s.teilnehmer) {
                QCOMPARE(x.platz, x.startnummer);
                QCOMPARE(x.starterId, "P" + std::to_string(x.startnummer));
                QCOMPARE(x.status, Serienstatus::Platziert);
            }
        }
        Veranstaltung v = veranstaltung("Senioren Gold", "SQ", false);
        QVERIFY(!serienturnierHindernis(v, v.turniere[0]).empty());
        v.turniere[0].startgruppe = "Senioren III";
        QVERIFY(!serienregelnImTurnier(v, v.turniere[0]));
        // Disqualifiziert: ohne Platz, aber dabei. Auch vor dem ersten Tanz. Nie angetreten: nicht dabei.
        v = veranstaltung("Senioren Gold", "SQ");
        Rundenausfall dq, fehlt, dqVorher;
        dq.startnummer = 1;
        dq.abTanz = 1;
        dq.art = Ausfallart::Disqualifikation;
        dq.begruendung = "Test";
        fehlt.startnummer = 2;
        dqVorher = dq;
        dqVorher.startnummer = 4;
        dqVorher.abTanz = 0;
        v.turniere[0].runden[0].ausfaelle = {dq, fehlt, dqVorher};
        // Im ersten Tanz stehen 1, 3, 5 auf der Fläche, danach nur noch 3 und 5.
        for (std::size_t tanz = 0; tanz < v.turniere[0].runden[0].wertungen.size(); ++tanz)
            for (std::size_t i = 0; i < v.turniere[0].runden[0].startnummern.size(); ++i) {
                const int nr = v.turniere[0].runden[0].startnummern[i];
                const int platz = nr == 2 || nr == 4 || (nr == 1 && tanz) ? 0 : (nr + 1) / 2 - (tanz ? 1 : 0);
                v.turniere[0].runden[0].wertungen[tanz][i].assign(5, platz);
            }
        QCOMPARE(serienturnierHindernis(v, v.turniere[0]), std::string());
        const Serienturnier s = leseSerienturnier(v, v.turniere[0], "a.json");
        std::string l;
        for (const Serienteilnehmer &x : s.teilnehmer)
            l += std::to_string(x.startnummer) + (x.status == Serienstatus::Disqualifiziert ? "D " : "=" + std::to_string(x.platz) + " ");
        QCOMPARE(l, std::string("3=1 5=2 1D 4D "));
    }

    void speichernUndLaden()
    {
        Serienzusammenstellung z = serie({turnier("Q1", "2027-02-01", {{"A", 1, "1"}, {"B", 0}, {"C", 2}}), turnier("F", "2027-10-01", {{"A", 2, "1"}}, true)}, 4);
        z.paare[1].ausserWertung = true;
        setzeSerienzuordnung(z, 0, 2, 0);
        neuesSerienpaar(z, "D", "TSC");
        QTemporaryDir o;
        const QString pfad = o.filePath(QStringLiteral("gold.serie"));
        QString f;
        QVERIFY2(speichereSerie(z, pfad, &f), qPrintable(f));
        Serienzusammenstellung y;
        QVERIFY2(ladeSerie(pfad, y, &f), qPrintable(f));
        QCOMPARE(serieNachJson(y), serieNachJson(z));
        QCOMPARE(folge(y), folge(z));
        QCOMPARE(y.qualifikationen, 4);
        QVERIFY(y.turniere[1].abschluss);
        // Abgelehnt, und das Ziel bleibt, wie es war
        for (auto [k, w] : std::initializer_list<std::pair<const char *, QJsonValue>>{{"art", "x"}, {"format", 99}, {"paare", QJsonArray{}}, {"regeln", QJsonObject{}}, {"qualifikationen", 0}}) {
            QJsonObject j = serieNachJson(z);
            j[QLatin1String(k)] = w;
            QVERIFY2(!serieAusJson(j, y, &f), k);
            QCOMPARE(serieNachJson(y), serieNachJson(z));
        }
        QVERIFY(!ladeSerie(o.filePath(QStringLiteral("fehlt.serie")), y, &f));
        QVERIFY(!f.isEmpty());
    }

    void druck()
    {
        QVERIFY(!serienwertung({}).fehler.isEmpty());
        const Serienzusammenstellung z = serie({turnier("Q1", "2027-02-01", {{"A", 1}, {"B", 2}}), turnier("Q2", "2027-03-01", {{"A", 3}}),
                                                turnier("F", "2027-10-01", {{"A", 2}, {"B", 1}}, true)}, 2);
        const Dokument d = serienwertung(z);
        QVERIFY(d.fehler.isEmpty());
        // A: 80 + 2 × 75 = 230, B: 75 + 2 × 80 = 235
        QCOMPARE(d.abschnitte[0].zeilen[0].zellen, (QStringList{"1.", "B", "TSC", "2. / 75", "", "1. / 160", "235"}));
        QCOMPARE(d.abschnitte[0].zeilen[1].zellen, (QStringList{"2.", "A", "TSC", "1. / 80", "(3. / 72)", "2. / 150", "230"}));
        QVERIFY(d.abschnitte[1].hinweise.join(u'\n').contains(QStringLiteral("Seriensieger: B")));
        QTemporaryDir o;
        QCOMPARE(speicherePdf(d, qEnvironmentVariable("TZ_SERIE_PDF", o.filePath(QStringLiteral("serie.pdf")))), 1);
        const Dokument en = serienwertung(z, DruckSprache::Englisch);
        QCOMPARE(en.liste, QStringLiteral("Series standings"));
        QVERIFY2(en.abschnitte[1].hinweise.join(u'\n').contains(QStringLiteral("Series winner: B")), qPrintable(en.abschnitte[1].hinweise.join(u'\n')));
    }
};

QTEST_MAIN(TstSerienwertung)
#include "tst_serienwertung.moc"
