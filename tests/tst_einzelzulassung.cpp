// Einzel Paartanz nach TSO 2027 F Teil I: Startgruppe „Kinder“ (1.7), Startklassen
// je Turnierform (4.2–4.9, 4.12–4.14), zusätzliche Startgruppen (1.4), Rundenfolge
// ab 97 Paaren und in der Kombination (6.5.1). Werte aus der TSO von Hand.
// Personen und Turniere ERFUNDEN.
#include "testregelwerk.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/doppelstart.h"
#include "kern/kombiniert.h"
#include "kern/qualifikation.h"
#include "kern/startbuch.h"
#include "kern/stichrunde.h"

#include <QtTest>

using namespace tz;

namespace {

Turnier turnier(const std::string &form, const std::string &gruppe, const std::string &klasse,
 const std::string &turnierart = "Standard")
{
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.startgruppe = gruppe;
    t.startklasse = klasse;
    t.turnierart = turnierart;
    t.datum = "2027-03-06T10:00";
    t.turnierNummer = "4701";
    if (const Wettbewerbsart *w = tso("2027").wettbewerbsart("Einzel"))
        t.taenze = w->vorbelegteTaenze(turnierart, klasse, gruppe);
    return t;
}

Starter starter(int id)
{
    Starter s;
    s.id = id;
    s.art = StarterArt::Paar;
    s.partner = {"Kim" + std::to_string(id), "Probe", "", ""};
    s.partnerin = {"Alex" + std::to_string(id), "Probe", "", ""};
    s.verein = {"TSC Erfunden", "HTV", "GER"};
    return s;
}

Veranstaltung veranstaltung(const Turnier &t, int zahl)
{
    Veranstaltung v;
    v.titel = "Erfundener Paartag";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    for (int i = 0; i < 5; ++i)
        v.wertungsrichter.push_back({i + 1, std::string(1, char('A' + i)), "WR " + std::to_string(i + 1), {}, ""});
    Turnier x = t;
    x.wertungsrichterIds = {1, 2, 3, 4, 5};
    for (int i = 1; i <= zahl; ++i) {
        v.starter.push_back(starter(i));
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        x.meldungen.push_back(m);
    }
    v.turniere.push_back(x);
    return v;
}

Startbuchstand buch(const std::string &gruppe, const std::string &klasse, const std::string &art = "Standard")
{
    Startbuchstand b;
    b.turnierart = art;
    b.startgruppe = gruppe;
    b.startklasse = klasse;
    b.quelle = "Testdaten";
    return b;
}

std::string alles(const std::vector<std::string> &l)
{
    std::string s;
    for (const std::string &x : l)
        s += x + "\n";
    return s;
}

std::string pruefung(const Turnier &t)
{
    Veranstaltung v = veranstaltung(t, 3);
    Turnier &x = v.turniere[0];
    x.ablauf.schritt = Ablaufschritt::Pruefung;
    const Regelwerk &r = regelnDesTurniers(v, x);
    Ablaufkontext k;
    k.wettbewerbsart = r.wettbewerbsart(x.wettbewerbsart);
    k.sollWertungsrichter = k.wettbewerbsart->sollWertungsrichter(x.turnierform);
    return alles(schrittHinweise(v, x, k, {}));
}

bool drin(const Turnier &t, const char *text) { return pruefung(t).find(text) != std::string::npos; }

Doppelstartbefund doppelstart(const Turnier &t, const std::string &gruppe, const std::string &klasse)
{
    Veranstaltung v = veranstaltung(t, 1);
    v.starter[0].startbuch.push_back(buch(gruppe, klasse, t.turnierart));
    return pruefeDoppelstart(v, v.turniere[0], v.starter[0]);
}

// Tanzt das Turnier ohne Gleichstand nach den Vorschlägen des Programms: „97 80 60 … 6“.
QString verlauf(Turnier t, int paare)
{
    Veranstaltung v = veranstaltung(t, paare);
    Turnier &x = v.turniere[0];
    const Regelwerk &r = regelnDesTurniers(v, x);
    std::string fehler;
    if (!legeErsteRundeAn(x, false, r, &fehler))
        return QString::fromStdString("Start: " + fehler);
    QStringList l{QString::number(paare)};
    for (int ri = 0; ri < 9; ++ri) {
        Runde &runde = x.runden[static_cast<std::size_t>(ri)];
        runde.eingabeart = Eingabeart::Kreuzsumme;
        runde.kreuzsummen.clear();
        for (std::size_t i = 0; i < runde.startnummern.size(); ++i)
            runde.kreuzsummen.push_back(1000 - static_cast<int>(i));
        const Schnittanalyse a = schnittanalyse(x, ri, r);
        if (a.vorschlag < 0)
            return l.join(u' ') + QStringLiteral(" kein Vorschlag");
        const Schnittoption o = a.optionen[static_cast<std::size_t>(a.vorschlag)];
        l << QString::number(o.paare);
        if (o.ziel == Rundenziel::Endrunde)
            return l.join(u' ');
        runde.schnitt = o.paare;
        if (!legeNaechsteRundeAn(x, ri, o.paare, Rundenart::Zwischenrunde, r))
            return l.join(u' ') + QStringLiteral(" nicht angelegt");
    }
    return l.join(u' ') + QStringLiteral(" kein Ende");
}

} // namespace

class TstEinzelzulassung : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    // F I 1.7, 4.9.5
    void kinder()
    {
        QVERIFY(drin(turnier("OT", "Kinder I", "C"), "Kinder I wird zusammen durchgeführt als „Kinder“"));
        QVERIFY(drin(turnier("OT", "Kinder I", "C"), "(TSO F I 1.7)"));
        QVERIFY(!drin(turnier("OT", "Kinder", "C"), "zusammen durchgeführt"));
        QVERIFY(!drin(turnier("OT", "Kinder", "C"), "nicht vorgesehen"));
        QVERIFY(drin(turnier("OT", "Kinder", "B"), "nicht vorgesehen"));
        QVERIFY(drin(turnier("ET", "Junioren I", "E"), "zusammen durchgeführt als „Junioren I/II“"));
        QVERIFY(!drin(turnier("OT", "Junioren I", "C"), "zusammen durchgeführt")); // 4.9.5 gilt nur für die E-Klasse
        QVERIFY(!drin(turnier("ET", "Junioren I/II", "E"), "nicht vorgesehen"));
        // Doppelstart: Kinder I und II starten in „Kinder“ in der eigenen Gruppe.
        for (const char *g : {"Kin. I", "Kinder II"})
            QCOMPARE(doppelstart(turnier("OT", "Kinder", "C"), g, "C").art, Doppelstartart::KeinDoppelstart);
        QCOMPARE(doppelstart(turnier("OT", "Kinder", "C"), "Jun. I", "C").art, Doppelstartart::Unzulaessig);
        // Kombination mit Junioren I (6.2.4)
        Veranstaltung v = veranstaltung(turnier("OT", "Kinder", "D"), 2);
        v.turniere.push_back(turnier("OT", "Junioren I", "D"));
        v.turniere[1].id = 2;
        QVERIFY(pruefeKombination(v, v.turniere[0], v.turniere[1]).urteil == Kombinationsurteil::Zulaessig);
    }

    // Tabellen F I 2.1, 4.2.1, 4.2.2, 4.3, 4.4, 4.5, 4.7, 4.8, 4.9.1, 4.12, 4.13
    void klassenJeTurnierform_data()
    {
        QTest::addColumn<QString>("form");
        QTest::addColumn<QString>("gruppe");
        QTest::addColumn<QString>("klasse");
        QTest::addColumn<QString>("art");
        QTest::addColumn<bool>("vorgesehen");
        const auto z = [](const char *f, const char *g, const char *k, const char *a, bool ja) {
            QTest::addRow("%s %s %s %s", f, g, k, a) << f << g << k << a << ja;
        };
        const char *const S = "Standard", *const L = "Latein", *const K = "Kombination";
        z("DM", "Hauptgruppe", "D", S, false);
        z("DM", "Hauptgruppe", "S", S, true);
        z("DM", "Hauptgruppe", "S", K, true);
        z("DM", "Kinder", "C", L, true);
        z("DM", "Kinder", "D", L, false);
        z("DM", "Junioren I", "B", S, true);
        z("DM", "Junioren I", "B", K, false); // 4.2.2: erst ab Junioren II
        z("DM", "Unter 21", "A/S", S, true);
        z("DM", "Senioren IV", "S", S, true);
        z("DM", "Senioren IV", "S", L, false);
        z("DC", "Hauptgruppe", "A", L, true);
        z("DC", "Jugend", "A", L, false);
        z("DC", "Hauptgruppe II", "A", L, false); // startet in der Hauptgruppe
        z("RLT", "Senioren IV", "S", S, true);
        z("RLT", "Senioren IV", "S", L, false);
        z("RLT", "Hauptgruppe II", "S", S, false);
        z("RLT", "Senioren I", "A", L, true);
        z("GM", "Hauptgruppe", "S", S, false);
        z("GM", "Hauptgruppe", "S", K, true);
        z("GM", "Senioren II", "S", K, false);
        z("RM", "Senioren II", "C", S, true); // 4.6.4: alle
        z("LM", "Kinder", "C", K, true);
        z("LM", "Senioren IV", "S", K, false);
        z("LM", "Senioren V", "A", S, true);
        z("LM", "Senioren V", "A", L, false);
        z("LM", "Hauptgruppe", "E", S, false);
        z("OT", "Unter 21", "A/S", S, false);
        z("OT", "Hauptgruppe", "S", K, false);
        z("OT", "Hauptgruppe", "S", S, true);
        z("ET", "Senioren IV", "E", S, true);
        z("ET", "Senioren IV", "E", L, false);
        z("ET", "Hauptgruppe", "D", S, false);
        z("SQ", "Senioren Gold", "A/S", S, true);
        z("SA", "Senioren Diamond", "A/S", S, true);
        z("SQ", "Senioren Gold", "A/S", L, false);
        z("SQ", "Senioren II", "S", S, false);
        z("EL", "Hauptgruppe", "S", K, true);
        z("IET", "Hauptgruppe", "S", K, true);
    }
    void klassenJeTurnierform()
    {
        QFETCH(QString, form);
        QFETCH(QString, gruppe);
        QFETCH(QString, klasse);
        QFETCH(QString, art);
        QFETCH(bool, vorgesehen);
        const Turnier t = turnier(form.toStdString(), gruppe.toStdString(), klasse.toStdString(), art.toStdString());
        QCOMPARE(!drin(t, "nicht vorgesehen"), vorgesehen);
        QVERIFY(!drin(t, "Klasse A wird zusammen"));
    }

    // F I 1.4: zusätzliche Startgruppen; A und S tanzen zusammen.
    void zusatzgruppen()
    {
        for (const char *g : {"Unter 21", "Senioren Gold", "Senioren Diamond"}) {
            const Turnier t = turnier(g[0] == 'U' ? "DM" : "SQ", g, "A/S");
            Veranstaltung v = veranstaltung(t, 3);
            v.starter[0].startbuch.push_back(buch("Senioren II", "A"));
            v.starter[1].startbuch.push_back(buch("Senioren II", "S"));
            v.starter[2].startbuch.push_back(buch("Senioren II", "B"));
            QVERIFY(hatStartbuchbezug(v, v.turniere[0]));
            QCOMPARE(abweichendeKlassen(v, v.turniere[0]), std::vector<int>{3});
            QCOMPARE(pruefeDoppelstart(v, v.turniere[0], v.starter[0]).art, Doppelstartart::KeinDoppelstart);
        }
    }

    // F I 4.9.4: D-Klasse nur im Wiener Walzer und Paso Doble
    void einzeltanzDKlasse()
    {
        const auto passt = [](const char *art, const char *tanz) {
            Turnier t = turnier("ET", "Hauptgruppe", "E", art);
            t.taenze = {tanz};
            const Veranstaltung v = veranstaltung(t, 1);
            return klasseGehoertZum(v, v.turniere[0], "D");
        };
        QVERIFY(passt("Latein", "Paso Doble") && passt("Standard", "Wiener Walzer"));
        QVERIFY(!passt("Latein", "Jive") && !passt("Standard", "Tango"));
    }

    // F I 6.5.4.6, 6.5.4.1; 97 bis 113 und ab 193 Paaren nach Rückmeldung vom 30.12.2026
    void verlaufOhneGleichstand()
    {
        const Turnier ot = turnier("OT", "Hauptgruppe", "S");
        QCOMPARE(verlauf(ot, 48), QStringLiteral("48 24 12 6"));
        QCOMPARE(verlauf(ot, 80), QStringLiteral("80 60 48 24 12 6"));
        QCOMPARE(verlauf(ot, 96), QStringLiteral("96 60 48 24 12 6"));
        QCOMPARE(verlauf(ot, 97), QStringLiteral("97 80 48 24 12 6"));
        QCOMPARE(verlauf(ot, 113), QStringLiteral("113 80 48 24 12 6"));
        QCOMPARE(verlauf(ot, 114), QStringLiteral("114 96 60 48 24 12 6")); // gedruckt
        QCOMPARE(verlauf(ot, 192), QStringLiteral("192 120 80 48 24 12 6"));
        QCOMPARE(verlauf(ot, 143), QStringLiteral("143 96 60 48 24 12 6"));
        QCOMPARE(verlauf(ot, 193), QStringLiteral("193 144 96 48 24 12 6"));
        QCOMPARE(verlauf(ot, 241), QStringLiteral("241 144 96 48 24 12 6"));
        QCOMPARE(verlauf(ot, 242), QStringLiteral("242 192 96 48 24 12 6"));
        QCOMPARE(verlauf(ot, 288), QStringLiteral("288 192 96 48 24 12 6"));
        QVERIFY(verlauf(ot, 289).startsWith(QLatin1String("289 145 73 37 19 "))); // über der Tabelle aufgerundet
        for (int n = 7; n <= 300; n += n < 200 ? 1 : 7)
            for (const char *f : {"OT", "DM", "LM"}) {
                const QString s = verlauf(turnier(f, "Hauptgruppe", "S"), n);
                QVERIFY2(s.endsWith(QLatin1String(" 6")), qPrintable(s));
            }
    }

    // F I 6.5.1.2: Kombination höchstens vier Runden
    void kombinationVierRunden()
    {
        const Turnier lm = turnier("LM", "Hauptgruppe", "S", "Kombination");
        QCOMPARE(verlauf(lm, 48), QStringLiteral("48 24 12 6"));
        QCOMPARE(verlauf(lm, 49), QStringLiteral("49 36 24 6"));
        QCOMPARE(verlauf(lm, 80), QStringLiteral("80 60 48 6"));
        for (int n = 7; n <= 192; ++n) {
            const QString s = verlauf(lm, n);
            QVERIFY2(s.endsWith(QLatin1String(" 6")) && s.count(u' ') <= 3, qPrintable(s));
        }
        const auto hinweis = [](Turnier t, int n) {
            const Veranstaltung v = veranstaltung(t, n);
            return alles(rundenfolgeHinweise(v.turniere[0], n, regelnDesTurniers(v, v.turniere[0])));
        };
        QVERIFY(hinweis(lm, 48).empty());
        QVERIFY(hinweis(lm, 49).find("höchstens 4 Runden (TSO F I 6.5.1.2)") != std::string::npos);
        QVERIFY(hinweis(turnier("LM", "Hauptgruppe", "S"), 96).empty());
        QVERIFY(hinweis(turnier("LM", "Hauptgruppe", "S"), 97).find("plant das Programm 97, 80, 48, 24, 12, 6.") != std::string::npos);
        QVERIFY(hinweis(turnier("LM", "Hauptgruppe", "S"), 114).empty());
        QVERIFY(hinweis(turnier("LM", "Hauptgruppe", "S"), 193).find("plant das Programm 193, 144, 96, 48, 24, 12, 6.") != std::string::npos);
        QVERIFY(hinweis(turnier("LM", "Hauptgruppe", "S"), 144).empty());
        QVERIFY(hinweis(turnier("LM", "Hauptgruppe", "S"), 289).find("mehr als 192 Paare") != std::string::npos);
        Schnittrahmen r;
        r.regeln = &tso("2027");
        r.paareDerVorrunde = 60;
        r.getanzteZwischenrunden = 2;
        r.turnierart = "Kombination";
        std::vector<int> kreuze;
        for (int i = 0; i < 24; ++i)
            kreuze.push_back(100 - i);
        const auto a = analysiereSchnitte(ergebnisAusKreuzsummen(kreuze, 12), 12, r, tso("2027"));
        for (const auto &o : a.optionen)
            if (o.ziel == Rundenziel::Zwischenrunde)
                QVERIFY(o.zulaessigkeit == Zulaessigkeit::Unzulaessig && o.begruendung.find("6.5.1.2") != std::string::npos);
    }

    // F I 6.5.4.4: Gleichstand, der keine Endrunde zulässt
    void gleichstandOhneEndrunde()
    {
        Schnittrahmen r;
        r.regeln = &tso("2027");
        r.paareDerVorrunde = 30;
        r.getanzteZwischenrunden = 2;
        std::vector<int> einer(12, 50);
        einer[0] = 60; // Platz 2 bis 12 gleich
        for (const std::vector<int> &k : {std::vector<int>(12, 50), einer}) {
            const auto a = analysiereSchnitte(ergebnisAusKreuzsummen(k, 6), 6, r, tso("2027"));
            QCOMPARE(a.basis.entscheidung, Entscheidung::Turnierleitung);
            int moeglich = 0;
            for (const auto &o : a.optionen) {
                QVERIFY(o.ziel == Rundenziel::Zwischenrunde || o.zulaessigkeit == Zulaessigkeit::Unzulaessig);
                moeglich += o.zulaessigkeit == Zulaessigkeit::Turnierleitung;
            }
            QCOMPARE(moeglich, 1);
        }
    }

    // Kreuzvorgabe unter der Hälfte: Hinweis schon beim Festlegen, und der Schnitt nennt diesen Grund statt eines Gleichstands.
    // Befund UX3-5.
    void kreuzvorgabeUnterDerHaelfte()
    {
        std::vector<int> kreuze;
        for (int i = 0; i < 13; ++i)
            kreuze.push_back(50 - i); // ohne Gleichstand
        Schnittrahmen r;
        r.regeln = &tso("2027");
        r.paareDerVorrunde = 13;
        const auto text = [&](const std::vector<int> &k, int vorgabe) {
            std::string s;
            for (const auto &o : analysiereSchnitte(ergebnisAusKreuzsummen(k, vorgabe), vorgabe, r, tso("2027")).optionen)
                if (o.zulaessigkeit == Zulaessigkeit::Turnierleitung)
                    s += o.begruendung;
            return s;
        };
        QVERIFY(text(kreuze, 6).find("Die Kreuzvorgabe 6 liegt unter der Hälfte der 13 Paare (TSO F I 6.5.4.1)") != std::string::npos);
        QVERIFY(text(kreuze, 6).find("Gleichstand") == std::string::npos);

        Turnier t = turnier("OT", "Hauptgruppe", "S");
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        for (int nr = 1; nr <= 13; ++nr)
            vr.startnummern.push_back(nr);
        vr.zuQualifizieren = 6;
        t.runden = {vr};
        QCOMPARE(kreuzvorgabeHinweis(t, 0, tso("2027")), std::string("Weniger als die Hälfte der 13 Paare der Runde (TSO F I 6.5.4.1)"));
        t.runden[0].zuQualifizieren = 7;
        QCOMPARE(kreuzvorgabeHinweis(t, 0, tso("2027")), std::string());
        t.runden[0].zuQualifizieren = 6;
        t.runden[0].startnummern.pop_back(); // genau die Hälfte
        QCOMPARE(kreuzvorgabeHinweis(t, 0, tso("2027")), std::string());
        t.runden[0].zuQualifizieren = 5;
        t.zulassung = "WDSF";
        QCOMPARE(kreuzvorgabeHinweis(t, 0, tso("2027")), std::string()); // dort gilt die TSO nicht
    }

    // F I 4.12, 4.13, 4.14, 6.5.1.4, 6.5.4.5
    void serienUndEinladung()
    {
        const Regelwerk &r = tso("2027");
        QVERIFY(pausenvorgabe(turnier("SQ", "Senioren Gold", "A/S"), 0, r).pflicht);
        QVERIFY(pausenvorgabe(turnier("SA", "Senioren Gold", "A/S"), 0, r).pflicht);
        QVERIFY(!pausenvorgabe(turnier("IET", "Hauptgruppe", "S"), 0, r).pflicht);
        const auto &l = r.regeln.runden.gleichstand.auswahlFormen;
        QVERIFY(std::find(l.begin(), l.end(), "IET") != l.end());
    }

    // F I 6.5.6.1: Plätze zur Meisterschaft nur bei Meisterschaften
    void meisterschaftsplaetze()
    {
        const Regelwerk &r = tso("2027");
        for (const char *f : {"DM", "GM", "RM", "LM"})
            QVERIFY(meisterschaftsplaetzeMoeglich(turnier(f, "Hauptgruppe", "S"), r));
        for (const char *f : {"OT", "EL", "RLT"})
            QVERIFY(!meisterschaftsplaetzeMoeglich(turnier(f, "Hauptgruppe", "S"), r));
    }
};

QTEST_GUILESS_MAIN(TstEinzelzulassung)
#include "tst_einzelzulassung.moc"
