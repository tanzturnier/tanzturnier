// Was die Seiten „Starter“ und „Wertungsrichter“ prüfen und melden, ohne Oberfläche: Starterauskunft, einheitliche
// Startnummer, Abgleich nach dem Import aus dem ZWE-Portal. Nur erfundene Namen.
#include "testregelwerk.h"

#include "starterauskunft.h"
#include "zweabgleich.h"

#include "kern/stammdaten.h"

#include <QTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung(int turniere = 2)
{
    Veranstaltung v;
    v.kennung = "stammseiten";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    for (int i = 1; i <= 2; ++i) {
        Starter s;
        s.id = i;
        s.partner.nachname = s.partnerin.nachname = "Probe" + std::to_string(i);
        v.starter.push_back(s);
    }
    for (int i = 1; i <= turniere; ++i) {
        Turnier t;
        t.id = i * 10;
        t.titel = "Turnier " + std::to_string(i);
        t.wettbewerbsart = "Einzel";
        t.turnierform = "OT";
        t.startgruppe = "Hgr.";
        t.startklasse = "A";
        t.turnierart = "Standard";
        t.datum = v.datumVon;
        v.turniere.push_back(t);
    }
    melde(v, v.turniere[0], 1);
    return v;
}

Wertungsrichter richter(const std::string &name)
{
    Wertungsrichter w;
    w.id = 1;
    w.name = name;
    w.verein.name = "TC Muster";
    return w;
}

const Zweabgleich::Antwort kGefunden{true, false, false, {}};

} // namespace

class TstStammseiten : public QObject {
    Q_OBJECT
private slots:
    // --- Starter
    void ohneHinweise()
    {
        const Veranstaltung v = veranstaltung();
        QVERIFY(Starterauskunft(v, v.starter[0]).hinweise().isEmpty());
        QVERIFY(!Starterauskunft(v, v.starter[0]).mitStartbuch());
    }

    void equalityNurGemeldeteTurniere()
    {
        Veranstaltung v = veranstaltung();
        v.starter[0].zulassung = v.starter[1].zulassung = Startzulassung::DvetEquality;
        for (Turnier &t : v.turniere)
            t.turnierform = "DM"; // Equality-Paare dort nicht zugelassen
        const QStringList l = Starterauskunft(v, v.starter[0]).hinweise();
        QVERIFY(!l.isEmpty());
        QVERIFY2(l[0].contains(QStringLiteral("Turnier 1: ")), qPrintable(l[0]));
        QVERIFY(!l.join(u'\n').contains(QStringLiteral("Turnier 2")));
        QVERIFY(Starterauskunft(v, v.starter[1]).hinweise().isEmpty()); // nirgends gemeldet
        Veranstaltung eines = veranstaltung(1);
        eines.starter[0].zulassung = Startzulassung::DvetEquality;
        eines.turniere[0].turnierform = "DM";
        QVERIFY(Starterauskunft(eines, eines.starter[0]).hinweise().size() > 1); // Zulassung und Mindestalter
        QVERIFY(!Starterauskunft(eines, eines.starter[0]).hinweise().join(u'\n').contains(QStringLiteral("Turnier 1: ")));
    }

    void doppelstart()
    {
        Veranstaltung v = veranstaltung();
        Startbuchstand b;
        b.turnierart = "Standard";
        b.startgruppe = "Jun. II";
        b.startklasse = "B";
        v.starter[0].startbuch = {b};
        const QStringList l = Starterauskunft(v, v.starter[0]).hinweise();
        QVERIFY(!l.isEmpty());
        QVERIFY2(l[0].contains(QStringLiteral("Turnier 1: ")), qPrintable(l[0]));
        QVERIFY(!Starterauskunft(v, v.starter[0]).mitStartbuch()); // führt nur die TAF hier
        v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::FehltUnentschuldigt; // startet nicht
        QVERIFY(Starterauskunft(v, v.starter[0]).hinweise().isEmpty());
    }

    void startbuchstand()
    {
        Veranstaltung v = veranstaltung(1);
        if (!wechsleVerband(v, v.turniere[0], true))
            qFatal("kein TAF-Regelwerk");
        Startbuchstand b;
        b.turnierart = v.turniere[0].wettbewerbsart;
        b.startgruppe = "Erwachsene";
        b.startklasse = "C";
        b.punkte = 12;
        v.starter[0].startbuch = {b};
        const Starterauskunft a(v, v.starter[0]);
        QVERIFY(a.mitStartbuch());
        const QString text = a.hinweise().join(u'\n');
        QVERIFY2(text.contains(QStringLiteral("C-Klasse, 12 Punkte, – Platzierungen")), qPrintable(text));
        v.starter[0].startbuch[0].turnierart = "gibt es nicht";
        QVERIFY(!Starterauskunft(v, v.starter[0]).mitStartbuch());
        QVERIFY(Starterauskunft(v, v.starter[0]).hinweise().isEmpty());
    }

    void teilnahme()
    {
        Veranstaltung v = veranstaltung();
        const auto abgelehnt = [&v](int turnier, bool melden) { return Starterauskunft(v, v.starter[0]).teilnahmeAbgelehnt(turnier, melden); };
        QCOMPARE(abgelehnt(0, false), QString());
        QCOMPARE(abgelehnt(1, true), QString());
        v.turniere[0].meldungen[0].ausEsv = true;
        QVERIFY(abgelehnt(0, false).contains(QStringLiteral("Startliste der ESV")));
        QCOMPARE(abgelehnt(0, true), QString()); // schon gemeldet: nichts zu tun
        v.turniere[1].ausEsv = true; // ohne Erlaubnis zur Nachmeldung
        QVERIFY(abgelehnt(1, true).contains(QStringLiteral("keine Nachmeldungen")));
        v.turniere[0].ausEsv = true;
        QCOMPARE(abgelehnt(0, true), QString());
        v.turniere[0].ablauf.zustand = v.turniere[1].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        for (const bool melden : {true, false})
            for (const int t : {0, 1})
                QVERIFY(abgelehnt(t, melden).contains(QStringLiteral("abgeschlossen")));
    }

    void einheitlicheNummer()
    {
        Veranstaltung v = veranstaltung();
        v.startnummernModus = StartnummernModus::Einheitlich;
        QVERIFY(setzeEinheitlicheNummer(v, v.starter[0], 77));
        QCOMPARE(v.starter[0].globaleNummer, 77);
        QCOMPARE(v.turniere[0].meldungen[0].startnummer, 77);
        QVERIFY(!setzeEinheitlicheNummer(v, v.starter[0], 0)); // gemeldet: braucht eine
        QCOMPARE(v.starter[0].globaleNummer, 77);
        QVERIFY(!setzeEinheitlicheNummer(v, v.starter[1], 77)); // vergeben
        QCOMPARE(v.starter[1].globaleNummer, 0);
        QVERIFY(setzeEinheitlicheNummer(v, v.starter[1], 78));
        QCOMPARE(v.starter[1].globaleNummer, 78);
        QVERIFY(setzeEinheitlicheNummer(v, v.starter[1], 0));
        QCOMPARE(v.starter[1].globaleNummer, 0);
    }

    // --- Abgleich nach dem Import
    void allesGleich()
    {
        Zweabgleich a;
        a.nimmAuf(QStringLiteral("DE1"), 5);
        a.setzeGesamt(2);
        QCOMPARE(a.person(QStringLiteral("DE1")), 5);
        QCOMPARE(a.person(QStringLiteral("DE2")), 0);
        a.zaehle(kGefunden);
        QCOMPARE(a.fortschritt(), QStringLiteral("Frage die ESV: 1 von 2 …"));
        a.vergleiche(QStringLiteral("DE1"), richter("Probe"), richter("Probe"), kGefunden);
        a.zaehle({false, true, false, {}});
        QCOMPARE(a.ergebnis(), QStringLiteral("ESV: 2 Personen anhand der DTV-ID geprüft."));
        QCOMPARE(a.einzelheiten(), QString());
        QVERIFY(a.vollstaendig());
    }

    void ersterFehlerZaehlt()
    {
        Zweabgleich a;
        a.setzeGesamt(3);
        a.zaehle(kGefunden);
        a.zaehle({false, false, false, QStringLiteral("kein Netz")});
        a.zaehle({false, false, false, QStringLiteral("später")});
        QVERIFY(!a.vollstaendig());
        QCOMPARE(a.ergebnis(), QStringLiteral("Die Prüfung bei der ESV ist nicht vollständig (1 von 3): kein Netz"));
    }

    void abweichungenVomExport()
    {
        Zweabgleich a;
        Wertungsrichter vorher = richter("Alt"), jetzt = richter("Neu");
        jetzt.verein.ltv = "X";
        jetzt.verein.nation = "GER";
        vorher.esvLizenzen.lizenzen = {"WR-A", "WR-B"};
        jetzt.esvLizenzen.lizenzen = {"WR-B"};
        a.vergleiche(QStringLiteral("DE1"), vorher, jetzt, kGefunden); // Lizenzen nie abgerufen: kein Unterschied
        QCOMPARE(a.einzelheiten(), QStringLiteral("Vom Export abweichend, es gilt die ESV: \nNeu (Name bisher Alt, Verein, Nation)."));
        vorher.esvLizenzen.abgerufen = "2027-01-01";
        a.vergleiche(QStringLiteral("DE1"), vorher, jetzt, kGefunden);
        QVERIFY(a.einzelheiten().endsWith(QStringLiteral("Nation, Lizenzen).")));
        Zweabgleich gleich; // andere Reihenfolge ist kein Unterschied
        jetzt = vorher;
        jetzt.esvLizenzen.lizenzen = {"WR-B", "WR-A"};
        gleich.vergleiche(QStringLiteral("DE1"), vorher, jetzt, kGefunden);
        QCOMPARE(gleich.einzelheiten(), QString());
    }

    void unbekanntUndOhneLizenz()
    {
        Zweabgleich a;
        a.vergleiche(QStringLiteral("DE1"), richter("Eins"), richter("Eins"), {false, true, false, {}});
        a.vergleiche(QStringLiteral("DE2"), richter("Zwei"), richter("Zwei"), {true, false, true, {}});
        QCOMPARE(a.einzelheiten(), QStringLiteral("Der ESV unbekannt: \nEins (DE1).\n\nLaut ESV ohne Lizenz: \nZwei."));
        QVERIFY(a.ergebnis().endsWith(QStringLiteral("Der ESV unbekannt: Eins (DE1). Laut ESV ohne Lizenz: Zwei.")));
    }

    void hoechstensAchtNamen()
    {
        Zweabgleich a;
        for (int i = 1; i <= 10; ++i)
            a.vergleiche(QStringLiteral("DE%1").arg(i), richter("N" + std::to_string(i)), richter("N" + std::to_string(i)), {true, false, true, {}});
        QVERIFY2(a.ergebnis().endsWith(QStringLiteral("N7; N8 und 2 weitere.")), qPrintable(a.ergebnis()));
        QVERIFY(a.einzelheiten().contains(QStringLiteral("N10")));
    }
};

QTEST_GUILESS_MAIN(TstStammseiten)
#include "tst_stammseiten.moc"
