// Passt der abgetippte Zettel zum gedruckten (zettelpruefung.h)? Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "papierstand.h"
#include "sprache.h"
#include "zettelpruefung.h"
#include "kern/eingabemaske.h"
#include "kern/stammdaten.h"

#include <QtTest>

using namespace tz;

namespace {

Turnier turnier()
{
    Veranstaltung v;
    Turnier t;
    t.id = 7;
    t.datum = "2027-03-06";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int i = 0; i < 8; ++i) {
        Meldung m;
        m.starterId = i + 1;
        m.startnummer = 101 + i;
        t.meldungen.push_back(m);
    }
    legeErsteRundeAn(t, false);
    t.ablauf.runde = 0;
    t.ablauf.schritt = Ablaufschritt::Wertung;
    t.runden[0].zuQualifizieren = 4;
    return t;
}

void kreuze(Runde &r, int wr, int tanz, std::initializer_list<int> zeilen)
{
    for (int z : zeilen)
        r.wertungen[static_cast<std::size_t>(tanz)][static_cast<std::size_t>(z)][static_cast<std::size_t>(wr)] = 1;
}

} // namespace

class TstZettelpruefung : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void frageNachDemPapier()
    {
        Turnier t = turnier();
        Runde &r = t.runden[0];
        Papierstand p;
        const Zettelpruefung z(t, r, 2, p);
        QCOMPARE(z.papierfrage(), 0);
        r.ausfaelle.push_back({103, 0, Ausfallart::NichtAngetreten, false, ""});
        QCOMPARE(z.papierfrage(), 103);
        r.eingabeart = Eingabeart::Kreuzsumme; // Summe je Paar: keine Folge von Zeilen
        QCOMPARE(z.papierfrage(), 0);
        r.maske = Eingabemaske::Summenzettel;
        QCOMPARE(z.papierfrage(), 103);
        r.eingabeart = Eingabeart::Einzelkreuze;
        r.maske = Eingabemaske::Zettel;
        t.ablauf.schritt = Ablaufschritt::Qualifikation;
        QCOMPARE(z.papierfrage(), 0);
        t.ablauf.schritt = Ablaufschritt::Wertung;
        p.setze(t, 103, true);
        QCOMPARE(z.papierfrage(), 0);
    }

    void leererZettel()
    {
        Turnier t = turnier();
        const Papierstand p;
        QVERIFY(Zettelpruefung(t, t.runden[0], 2, p).leer());
        kreuze(t.runden[0], 1, 1, {7});
        QVERIFY(!Zettelpruefung(t, t.runden[0], 2, p).leer());
        QVERIFY(Zettelpruefung(t, t.runden[0], 3, p).leer());
        QVERIFY(Zettelpruefung(t, t.runden[0], 99, p).leer()); // nicht im Gericht
        t.runden[0].phasentyp = Phasentyp::Platzierung;
        QVERIFY(!Zettelpruefung(t, t.runden[0], 3, p).leer());
    }

    // Mit anderen Zeilen getippt, als jetzt über den gedruckten Zettel bekannt ist.
    void veraltet()
    {
        Turnier t = turnier();
        Runde &r = t.runden[0];
        r.ausfaelle.push_back({103, 0, Ausfallart::NichtAngetreten, false, ""});
        Papierstand p;
        const Zettelpruefung z(t, r, 2, p);
        p.setze(t, 103, true);
        QVERIFY(!z.veraltet());
        kreuze(r, 1, 0, {0, 1, 3, 4});
        p.zeileGetippt(t, r, 2, 0);
        QVERIFY(!z.veraltet());
        p.setze(t, 103, false);
        QVERIFY(z.veraltet() && z.veraltet(0) && !z.veraltet(1));
        QVERIFY(!Zettelpruefung(t, r, 1, p).veraltet()); // ein anderer Zettel
        r.erfassteZettel = {2};
        QVERIFY(!z.veraltet());
    }

    void endeDesZettels()
    {
        Turnier t = turnier();
        Runde &r = t.runden[0];
        r.ausfaelle.push_back({103, 0, Ausfallart::NichtAngetreten, false, ""});
        Papierstand p;
        const Zettelpruefung z(t, r, 2, p);
        Zettelpruefung::Tippstand s;
        s.letzteZeile = 7;
        QCOMPARE(z.endeOffen(s), QString()); // alle Zettel gleich
        s.verschiedene = {103};
        const QString offen = QStringLiteral("nicht bis zum letzten Feld getippt, es gibt Zettel mit und ohne Nr. 103 (F8 fragt neu)");
        const QString nachsehen = QStringLiteral("steht Nr. 108 auf dem Papier in der zuletzt getippten Zeile? Es gibt Zettel mit und ohne Nr. 103 (F8 fragt neu)");
        QCOMPARE(z.endeOffen(s), offen);
        s.bisEnde = true;
        QCOMPARE(z.endeOffen(s), QString());
        p.setze(t, 103, false); // auf diesem Zettel fehlt die Zeile
        QCOMPARE(z.endeOffen(s), QString());
        s.blattVoll = true;
        QCOMPARE(z.endeOffen(s), nachsehen);
        s.bisEnde = s.blattVoll = false;
        QCOMPARE(z.endeOffen(s), offen);
        kreuze(r, 1, 1, {7}); // Kreuz im letzten Feld
        QCOMPARE(z.endeOffen(s), nachsehen);
        p.setze(t, 103, true);
        QCOMPARE(z.endeOffen(s), QString());
        r.erfassteZettel = {2};
        p.setze(t, 103, false);
        QCOMPARE(z.endeOffen(s), QString());
    }

    void alleAbweichungen()
    {
        Turnier t = turnier();
        Runde &r = t.runden[0];
        r.ausfaelle.push_back({103, 0, Ausfallart::NichtAngetreten, false, ""});
        Papierstand p;
        p.setze(t, 103, false);
        const Zettelpruefung z(t, r, 2, p);
        kreuze(r, 1, 0, {0, 1, 3, 4});
        kreuze(r, 1, 1, {0, 1, 2});
        p.zeileGetippt(t, r, 2, 0);
        p.zeileGetippt(t, r, 2, 1);
        Zettelpruefung::Tippstand s;
        const QStringList zahl = z.abweichungen(s, false);
        QVERIFY2(zahl.contains(QStringLiteral("Tango 3 statt 4")), qPrintable(zahl.join(u'\n')));
        QVERIFY(zahl.contains(QStringLiteral("Kreuz bei Nr. 103, tanzt dort nicht (Tango)")));
        QCOMPARE(zahl.size(), 2);
        s.tasteZuviel = true;
        QCOMPARE(z.abweichungen(s, false).last(), QStringLiteral("eine Taste zu viel: Steht Nr. 103 auf diesem Zettel? F8 fragt neu"));
        s.verschiedene = {103};
        s.letzteZeile = 7;
        QCOMPARE(z.abweichungen(s, false).last(), z.endeOffen(s));
        // Veraltet geht dem offenen Ende vor, wartet aber auf die Antwort zum Papier.
        p.setze(t, 103, true);
        QCOMPARE(z.abweichungen(s, false).last(), QStringLiteral("mit anderen Zeilen getippt als auf dem gedruckten Zettel: bitte von vorn abtippen"));
        QCOMPARE(z.abweichungen(s, true).last(), z.endeOffen(s));
        r.phasentyp = Phasentyp::Platzierung;
        QVERIFY(z.abweichungen(s, false).isEmpty());
    }

    void summen()
    {
        Turnier t = turnier();
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen = {6, 6, 6, 6, -1, -1, -1, -1}; // Soll 3 · 2 · 4
        QCOMPARE(summenstand(t, r), QStringLiteral("Kreuze: 24 von 24"));
        r.ausfaelle.push_back({102, 1, Ausfallart::Aufgabe, false, ""});
        r.ausfaelle.push_back({103, 0, Ausfallart::NichtAngetreten, false, ""});
        const QStringList l = summenstand(t, r).split(u'\n');
        QVERIFY(l.contains(QStringLiteral("Nr. 102: Kreuze ab Tango nicht mitzählen.")));
        QVERIFY(l.contains(QStringLiteral("⚠ Nr. 103 tanzt in dieser Runde nicht, die Kreuze zählen nicht.")));
    }

    // Die Texte gehören zur Ablaufseite und bleiben auf englischer Oberfläche übersetzt.
    void englisch()
    {
        if (!englischVerfuegbar())
            QSKIP("ohne englische Übersetzung gebaut");
        Turnier t = turnier();
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        t.runden[0].kreuzsummen = {6, 6, 6, 6, 0, 0, 0, 0};
        const QString deutsch = summenstand(t, t.runden[0]);
        richteSpracheEin(Oberflaechensprache::Englisch);
        QVERIFY2(summenstand(t, t.runden[0]) != deutsch, qPrintable(deutsch));
    }
};

QTEST_GUILESS_MAIN(TstZettelpruefung)
#include "tst_zettelpruefung.moc"
