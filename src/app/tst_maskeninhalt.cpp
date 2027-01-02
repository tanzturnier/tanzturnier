// Eingabemaske „alle Wertungsrichter nebeneinander“ ohne Oberfläche: Spalten, Zellen, Ausrechnung, Zwischenstand je Zettel,
// der Satz unter der Tabelle und womit die Erfassung beginnt. Nur erfundene Angaben.
#include "testregelwerk.h"

#include "maskeninhalt.h"

#include "kern/stammdaten.h"

#include <QTest>

using namespace tz;

namespace {

// Sechs Paare (201–206), drei Wertungsrichter (A, B, C), zwei Tänze
Veranstaltung veranstaltung(Maskenart art)
{
    meldeTestRegelwerkeAn();
    Veranstaltung v;
    v.regelwerk.tso = v.regelwerk.wdsf = "2027";
    Turnier t;
    t.id = 1;
    t.turnierform = "OT";
    t.startgruppe = "Hgr";
    t.startklasse = "S";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    for (int i = 1; i <= 3; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('A' + i - 1));
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    Runde r;
    r.art = art == Maskenart::Plaetze ? Rundenart::Endrunde : Rundenart::Vorrunde;
    r.eingabeart = art == Maskenart::Summen ? Eingabeart::Kreuzsumme : Eingabeart::Einzelkreuze;
    r.maske = art == Maskenart::Summen ? Eingabemaske::Summenzettel : Eingabemaske::Tanz;
    r.zuQualifizieren = art == Maskenart::Plaetze ? 0 : 3;
    r.zettelstandBekannt = true;
    for (int i = 1; i <= 6; ++i) {
        Starter s;
        s.id = i;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = i;
        m.startnummer = 200 + i;
        t.meldungen.push_back(m);
        r.startnummern.push_back(m.startnummer);
    }
    t.runden.push_back(r);
    normalisiere(t);
    v.turniere.push_back(t);
    return v;
}

void spalte(Runde &r, int tanz, int w, const std::vector<int> &werte)
{
    for (std::size_t s = 0; s < werte.size(); ++s)
        r.wertungen[static_cast<std::size_t>(tanz)][s][static_cast<std::size_t>(w)] = werte[s];
}

} // namespace

class TstMaskeninhalt : public QObject
{
    Q_OBJECT
private slots:
    void kreuzeSpaltenUndZellen()
    {
        Veranstaltung v = veranstaltung(Maskenart::Kreuze);
        Runde &r = v.turniere[0].runden[0];
        spalte(r, 0, 0, {1, 1, 1, 0, 0, 0});
        spalte(r, 0, 1, {1, 1, 1, 1, 0, 0});
        spalte(r, 1, 2, {1, 0, 0, 0, 0, 0});
        const Maskeninhalt m(v, v.turniere[0], r, 0);
        QCOMPARE(m.spalten(), (QStringList{"A", "B", "C", "Kreuze"}));
        QCOMPARE(m.kennungen(), QStringLiteral("ABC"));
        QCOMPARE(m.hoechstwert(), 2);
        QVERIFY(!m.rechnen());
        QCOMPARE(m.zelle(0, 0, false), QStringLiteral("✕"));
        QCOMPARE(m.zelle(5, 1, false), QString()); // B ist noch offen
        QCOMPARE(m.zelle(5, 1, true), QStringLiteral("–"));
        QCOMPARE(m.rechnung(0), QStringList{"2"});
        QCOMPARE(m.rechnung(3), QStringList{"1"});
        QCOMPARE(m.kreuze(1), 4);
        QCOMPARE(m.spaltenstand(0).text, QStringLiteral("A\n3 von 3"));
        QVERIFY(!m.spaltenstand(0).falsch);
        QVERIFY(m.spaltenstand(1).falsch); // ein Kreuz zu viel
        QCOMPARE(m.spaltenstand(2).text, QStringLiteral("C\n0 von 3"));
        QVERIFY(!m.spaltenstand(2).falsch); // noch nicht getippt
        QVERIFY(!m.spalteFertig(-1) && !m.spalteFertig(3));
    }

    void uebernommenerZettelZeigtStriche()
    {
        Veranstaltung v = veranstaltung(Maskenart::Kreuze);
        Runde &r = v.turniere[0].runden[0];
        spalte(r, 0, 0, {1, 1, 0, 0, 0, 0});
        spalte(r, 1, 0, {1, 1, 1, 0, 0, 0});
        r.erfassteZettel = {1};
        const Maskeninhalt m(v, v.turniere[0], r, 0);
        QVERIFY(m.spalteFertig(0));
        QCOMPARE(m.zelle(5, 0, false), QStringLiteral("–"));
        QVERIFY(m.spaltenstand(0).falsch); // übernommen mit zwei statt drei
    }

    void ausgefallenesPaar()
    {
        Veranstaltung v = veranstaltung(Maskenart::Kreuze);
        Runde &r = v.turniere[0].runden[0];
        Rundenausfall a;
        a.startnummer = 202;
        a.abTanz = 1;
        r.ausfaelle.push_back(a);
        QVERIFY(!Maskeninhalt(v, v.turniere[0], r, 0).ausgefallen(1));
        QVERIFY(Maskeninhalt(v, v.turniere[0], r, 1).ausgefallen(1));
        QVERIFY(!Maskeninhalt(v, v.turniere[0], r, 1).ausgefallen(0));
    }

    void plaetzeMitAusrechnung()
    {
        Veranstaltung v = veranstaltung(Maskenart::Plaetze);
        Runde &r = v.turniere[0].runden[0];
        for (int w = 0; w < 3; ++w) {
            spalte(r, 0, w, {1, 2, 3, 4, 5, 6});
            spalte(r, 1, w, {2, 1, 3, 4, 5, 6});
        }
        const Maskeninhalt m(v, v.turniere[0], r, 1);
        QCOMPARE(m.spalten(), (QStringList{"A", "B", "C", "1", "1–2", "1–3", "1–4", "1–5", "1–6", "Platz", "Summe"}));
        QCOMPARE(m.hoechstwert(), 6);
        QVERIFY(m.rechnen());
        QCOMPARE(m.zelle(0, 0, false), QStringLiteral("2"));
        QCOMPARE(m.rechnung(1), (QStringList{"3", "–", "–", "–", "–", "–", "1", "3"}));
        QCOMPARE(m.rechnung(0), (QStringList{"", "3", "–", "–", "–", "–", "2", "3"}));
        const auto s = m.stand(0, QString(), false, false);
        QVERIFY(s.stimmt);
        QCOMPARE(s.text, QStringLiteral("✓ Tanz vollständig. Eingabe geht weiter."));
    }

    void mehrheitMitSumme()
    {
        Veranstaltung v = veranstaltung(Maskenart::Plaetze);
        Runde &r = v.turniere[0].runden[0];
        spalte(r, 0, 0, {1, 2, 3, 4, 5, 6});
        spalte(r, 0, 1, {2, 1, 3, 4, 5, 6});
        spalte(r, 0, 2, {3, 3, 1, 4, 5, 6});
        r.wertungen[0][2][2] = 2; // 201: 1 2 3, 202: 2 1 3, 203: 3 3 2
        r.wertungen[0][0][2] = 3;
        r.wertungen[0][1][2] = 1; // 202: 2 1 1
        const QStringList z = Maskeninhalt(v, v.turniere[0], r, 0).rechnung(1);
        QCOMPARE(z[0], QStringLiteral("2"));
        QCOMPARE(z[6], QStringLiteral("1"));
        r.wertungen[0][1][2] = 4;
        r.wertungen[0][3][2] = 1; // 201: 1 2 3, 202: 2 1 4: gleiche Mehrheit auf Platz 1–2, gleiche Summe
        QCOMPARE(Maskeninhalt(v, v.turniere[0], r, 0).rechnung(0)[1], QStringLiteral("2 (3)"));
    }

    void doppelterPlatzUndLift()
    {
        Veranstaltung v = veranstaltung(Maskenart::Plaetze);
        Runde &r = v.turniere[0].runden[0];
        spalte(r, 0, 0, {1, 2, 2, 4, 5, 6});
        spalte(r, 0, 1, {1, 2, 3, 0, 0, 0});
        const Maskeninhalt m(v, v.turniere[0], r, 0);
        QVERIFY(m.doppelt(1, 0) && m.doppelt(2, 0));
        QVERIFY(!m.doppelt(0, 0) && !m.doppelt(1, 1) && !m.doppelt(4, 1));
        QCOMPARE(m.zelle(4, 1, true), QString());
        QCOMPARE(m.spaltenstand(0).text, QStringLiteral("⚠ A"));
        QVERIFY(m.spaltenstand(0).falsch);
        QCOMPARE(m.spaltenstand(1).text, QStringLiteral("B"));
        const auto s = m.stand(1, QString(), false, false);
        QVERIFY(!s.stimmt);
        QVERIFY2(s.text.startsWith(QStringLiteral("⚠ A: ")) && s.text.contains(QStringLiteral("2")), qPrintable(s.text));
        QVERIFY(!Maskeninhalt(v, v.turniere[0], r, 1).stand(1, QString(), false, false).text.contains(QStringLiteral("⚠"))); // anderer Tanz
        spalte(r, 0, 0, {0, 0, 0, 0, 0, 0});
        QVERIFY(m.stand(1, QString(), false, false).text.startsWith(QStringLiteral("Plätze 1 bis 6 · L = Lift")));
    }

    void summenzettel()
    {
        Veranstaltung v = veranstaltung(Maskenart::Summen);
        Runde &r = v.turniere[0].runden[0];
        const std::vector<int> a{2, 2, 2, 0, 0, 0}, b{2, 2, 2, 2, 0, 0};
        for (std::size_t s = 0; s < 6; ++s) {
            setzeZettelsumme(v.turniere[0], r, 1, r.startnummern[s], a[s]);
            setzeZettelsumme(v.turniere[0], r, 2, r.startnummern[s], b[s]);
        }
        const Maskeninhalt m(v, v.turniere[0], r, 0);
        QCOMPARE(m.spalten(), (QStringList{"A", "B", "C", "Kreuzsumme"}));
        QCOMPARE(m.hoechstwert(), 2);
        QCOMPARE(m.zelle(3, 0, false), QStringLiteral("0"));
        QCOMPARE(m.zelle(3, 2, true), QString());
        QCOMPARE(m.spaltenstand(0).text, QStringLiteral("A\n6 von 6"));
        QVERIFY(!m.spaltenstand(0).falsch);
        QVERIFY(m.spaltenstand(1).falsch);
        QVERIFY(!m.spaltenstand(2).falsch);
        const auto s = m.stand(0, QString(), false, false);
        QVERIFY(s.stimmt);
        QCOMPARE(s.text, QStringLiteral("✓ Summe stimmt. Eingabe geht weiter."));
        QVERIFY(!m.stand(0, QString(), true, false).stimmt);
        QVERIFY(m.stand(2, QString(), false, false).text.contains(QStringLiteral("(0 bis 2)")));
        QCOMPARE(m.stand(0, QStringLiteral("x"), false, false).text, QStringLiteral("⚠ x"));
        // Zu wenige Kreuze sind nur in Ordnung, wenn ein Paar ausgefallen ist
        setzeZettelsumme(v.turniere[0], r, 1, 202, 1);
        r.erfassteZettel = {1}; // übernommen, obwohl eins fehlt
        QVERIFY(m.spalteFertig(0));
        QVERIFY(!m.stand(0, QString(), false, false).stimmt && m.spaltenstand(0).falsch);
        Rundenausfall a2;
        a2.startnummer = 206;
        r.ausfaelle.push_back(a2);
        QVERIFY(m.stand(0, QString(), false, false).stimmt && !m.spaltenstand(0).falsch);
        r.kreuzsummen = {6, 6, 6, 4, -1, 0};
        QCOMPARE(m.rechnung(0), QStringList{"6"});
        QCOMPARE(m.rechnung(4), QStringList{QString()});
        QCOMPARE(m.rechnung(5), QStringList{"0"});
    }

    void satzUnterDenKreuzen()
    {
        Veranstaltung v = veranstaltung(Maskenart::Kreuze);
        Runde &r = v.turniere[0].runden[0];
        spalte(r, 0, 0, {1, 1, 1, 0, 0, 0});
        spalte(r, 0, 1, {1, 1, 1, 1, 0, 0});
        const Maskeninhalt m(v, v.turniere[0], r, 0);
        QVERIFY(m.stand(0, QString(), false, true).stimmt);
        QCOMPARE(m.stand(0, QString(), false, true).text, QStringLiteral("✓ Kreuzzahl stimmt. Eingabe übernimmt den Zettel."));
        QVERIFY(!m.stand(0, QString(), true, true).stimmt);
        QCOMPARE(m.stand(1, QString(), false, true).text, QStringLiteral("⚠ 4 Kreuze statt 3."));
        QCOMPARE(m.stand(1, QStringLiteral("nicht da"), false, true).text, QStringLiteral("⚠ nicht da"));
        spalte(r, 0, 1, {1, 1, 0, 0, 0, 0});
        QVERIFY(!m.stand(1, QString(), false, true).stimmt); // eins fehlt
        QVERIFY(m.stand(2, QString(), false, false).text.startsWith(QStringLiteral("x, 1, + oder * = Kreuz")));
    }

    void knoepfe()
    {
        Veranstaltung v = veranstaltung(Maskenart::Kreuze);
        const Turnier &t = v.turniere[0];
        const Maskeninhalt erster(v, t, t.runden[0], 0), letzter(v, t, t.runden[0], 1);
        QCOMPARE(erster.voriger(0), QStringLiteral("‹ Voriger Tanz"));
        QCOMPARE(erster.voriger(1), QStringLiteral("‹ Voriger WR"));
        QCOMPARE(erster.naechster(1), QStringLiteral("Nächster WR ›"));
        QCOMPARE(erster.naechster(2), QStringLiteral("Nächster Tanz ›"));
        QCOMPARE(letzter.naechster(2), QStringLiteral("Nächster WR ›"));
        QVERIFY(!erster.hatVorigen(0) && erster.hatVorigen(1) && letzter.hatVorigen(0));
        const Veranstaltung p = veranstaltung(Maskenart::Plaetze), s = veranstaltung(Maskenart::Summen);
        const Maskeninhalt plaetze(p, p.turniere[0], p.turniere[0].runden[0], 0), summen(s, s.turniere[0], s.turniere[0].runden[0], 0);
        QVERIFY(!plaetze.hatVorigen(2) && summen.hatVorigen(2) && !summen.hatVorigen(0));
        QCOMPARE(plaetze.naechster(0), QStringLiteral("Nächster Tanz ›"));
        QCOMPARE(summen.voriger(0), QStringLiteral("‹ Voriger WR"));
        QVERIFY(!Maskeninhalt(s, s.turniere[0], s.turniere[0].runden[0], 1).hatVorigen(0)); // ein Zettel für alle Tänze
    }

    // R4-PF-1: Ein angefangener Zettel geht vor, auch wenn davor noch einer fehlt.
    void anfangBeimAngefangenenZettel()
    {
        Veranstaltung v = veranstaltung(Maskenart::Kreuze);
        Turnier &t = v.turniere[0];
        Runde &r = t.runden[0];
        QCOMPARE(maskenanfang(t, r).tanz, 0);
        QCOMPARE(maskenanfang(t, r).spalte, -1);
        spalte(r, 1, 2, {1, 0, 0, 0, 0, 0});
        QCOMPARE(maskenanfang(t, r).tanz, 1);
        QCOMPARE(maskenanfang(t, r).spalte, 2);

        Veranstaltung p = veranstaltung(Maskenart::Plaetze);
        Runde &e = p.turniere[0].runden[0];
        for (int w = 0; w < 3; ++w)
            spalte(e, 0, w, {1, 2, 3, 4, 5, 6});
        QCOMPARE(maskenanfang(p.turniere[0], e).tanz, 1); // der erste Tanz ist fertig
        QCOMPARE(maskenanfang(p.turniere[0], e).spalte, -1);

        Veranstaltung s = veranstaltung(Maskenart::Summen);
        setzeZettelsumme(s.turniere[0], s.turniere[0].runden[0], 2, 201, 1);
        QCOMPARE(maskenanfang(s.turniere[0], s.turniere[0].runden[0]).spalte, 1);
        QCOMPARE(maskenanfang(s.turniere[0], s.turniere[0].runden[0]).tanz, 0);
    }

    void zeilenInStartfolge()
    {
        Veranstaltung v = veranstaltung(Maskenart::Kreuze);
        Turnier &t = v.turniere[0];
        Runde &r = t.runden[0];
        QCOMPARE(maskenfolge(t, r), (std::vector<int>{0, 1, 2, 3, 4, 5}));
        r.einzelvortrag = true;
        r.auslosung.herkunft = Losherkunft::VonHand;
        r.auslosung.gruppen = {{{203}, {201}, {202}, {206}, {205}, {204}}, {{203}, {201}, {202}, {206}, {205}, {204}}};
        QCOMPARE(maskenfolge(t, r), (std::vector<int>{2, 0, 1, 5, 4, 3}));
        r.auslosung.gruppen = {{{203}, {201}}}; // unvollständig: wie gemeldet
        QCOMPARE(maskenfolge(t, r), (std::vector<int>{0, 1, 2, 3, 4, 5}));
    }
};

QTEST_GUILESS_MAIN(TstMaskeninhalt)
#include "tst_maskeninhalt.moc"
