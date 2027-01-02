// Was die Ablaufseite in Worten zeigt: Statuszeile, Qualifikation, Stichrunden und Vermerke. Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "qualifikationstext.h"
#include "sprache.h"
#include "statuszeile.h"
#include "stichrundentext.h"
#include "vermerktext.h"
#include "kern/ablauf.h"
#include "kern/stichrunde.h"

#include <QtTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung(int paare)
{
    Veranstaltung v;
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.taenze = {"LW", "QU"};
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter w;
        w.id = i;
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    for (int i = 1; i <= paare; ++i) {
        Starter s;
        s.id = i;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    std::string f;
    if (!legeErsteRundeAn(v.turniere[0], false, regelnDesTurniers(v, v.turniere[0]), &f))
        qFatal("%s", f.c_str());
    v.turniere[0].ablauf.runde = 0;
    return v;
}

// Vorrunde mit 16 Paaren: 1 bis 6 je 10 Kreuze, 7 bis 10 je 6, 11 bis 14 je 3, 15 und 16 je eins.
Veranstaltung gewertet()
{
    Veranstaltung v = veranstaltung(16);
    Turnier &t = v.turniere[0];
    t.ablauf.schritt = Ablaufschritt::Qualifikation;
    Runde &r = t.runden[0];
    for (std::size_t s = 0; s < r.startnummern.size(); ++s) {
        const int nr = r.startnummern[s];
        int rest = nr <= 6 ? 10 : nr <= 10 ? 6 : nr <= 14 ? 3 : 1;
        for (auto &tanz : r.wertungen)
            for (int &w : tanz[s])
                w = rest-- > 0 ? 1 : 0;
    }
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
    return v;
}

// Endrunde mit sechs Paaren, 1 und 2 auch nach Regel 11 gleich.
Veranstaltung geteilterSieg()
{
    Veranstaltung v = veranstaltung(6);
    Turnier &t = v.turniere[0];
    Runde &r = t.runden[0];
    for (std::size_t d = 0; d < r.wertungen.size(); ++d)
        for (std::size_t s = 0; s < r.startnummern.size(); ++s)
            for (std::size_t w = 0; w < 5; ++w) {
                const int nr = r.startnummern[s];
                const bool getauscht = (w < 3) == (d == 1);
                r.wertungen[d][s][w] = nr <= 2 && getauscht ? 3 - nr : nr;
            }
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
    t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    return v;
}

Qualifikationszeile zeile(int nr, int kreuze, Qualifikationszeile::Lage lage, bool gleich = false)
{
    Qualifikationszeile q;
    q.startnummer = nr;
    q.kreuze = kreuze;
    q.lage = lage;
    q.gleichstandAmSchnitt = gleich;
    q.gleichstehende = gleich ? 4 : 1;
    return q;
}

Schnittoption option(int paare, Rundenziel ziel, Zulaessigkeit z)
{
    Schnittoption o;
    o.paare = paare;
    o.ziel = ziel;
    o.zulaessigkeit = z;
    return o;
}

Hindernis hindernis(Hindernisart art, const char *text)
{
    Hindernis h;
    h.art = art;
    h.text = text;
    return h;
}

} // namespace

class TstAblauftexte : public QObject {
    Q_OBJECT
    using Lage = Qualifikationszeile::Lage;

private slots:
    void initTestCase() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void statusMitGrund()
    {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Wertung;
        const Ablaufkontext k;
        // Die Überschrift nennt die Runde schon.
        Hindernis h = hindernis(Hindernisart::Wartet, "Vorrunde: 3 von 5 Zetteln erfasst");
        Statuszeile s = Statustext(v, t).zeile(k, h, {});
        QCOMPARE(s.zustand, QStringLiteral("wartet"));
        QCOMPARE(s.text, QStringLiteral("3 von 5 Zetteln erfasst"));
        QCOMPARE(s.ansage, QStringLiteral("Wartet: 3 von 5 Zetteln erfasst"));
        QVERIFY(!s.mitZahl);
        // Die Zahl steht groß im Kopf, die Ansage behält den ganzen Satz.
        h.ist = 3;
        h.soll = 5;
        h.rest = "Zetteln erfasst";
        s = Statustext(v, t).zeile(k, h, {});
        QVERIFY(s.mitZahl);
        QCOMPARE(s.text, QStringLiteral("Zetteln erfasst"));
        QCOMPARE(s.ansage, QStringLiteral("Wartet: 3 von 5 Zetteln erfasst"));
        // Die Abweichung des gewählten Zettels geht vor und bleibt ganz stehen.
        s = Statustext(v, t).zeile(k, h, {false, false, QStringLiteral("Zettel A: LW 5 statt 6")});
        QCOMPARE(s.text, QStringLiteral("Zettel A: LW 5 statt 6"));
        s = Statustext(v, t).zeile(k, hindernis(Hindernisart::Blockiert, "Es fehlt etwas"), {});
        QCOMPARE(s.zustand, QStringLiteral("blockiert"));
        QCOMPARE(s.wort, QStringLiteral("Blockiert"));
        t.ablauf.zustand = Ablaufzustand::Ausgefallen;
        s = Statustext(v, t).zeile(k, h, {});
        QCOMPARE(s.zustand, QStringLiteral("hinweis"));
        QVERIFY(!s.mitZahl);
    }

    void statusOhneGrund()
    {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere[0];
        const Ablaufkontext k;
        Hindernis frei;
        frei.stand = "5 von 5 Zetteln erfasst";
        // In der Qualifikation steht der Stand schon in der Tabelle.
        Statuszeile s = Statustext(v, t).zeile(k, frei, {});
        QCOMPARE(s.zustand, QStringLiteral("bereit"));
        QCOMPARE(s.text, QString());
        QCOMPARE(s.ansage, QStringLiteral("Bereit"));
        t.ablauf.schritt = Ablaufschritt::Wertung;
        QCOMPARE(Statustext(v, t).zeile(k, frei, {}).text, QStringLiteral("5 von 5 Zetteln erfasst"));
        // Kreuzsummen gehen nicht auf: geht weiter, ist aber noch nicht fertig.
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen.assign(r.startnummern.size(), 1);
        s = Statustext(v, t).zeile(k, frei, {false, true, {}});
        QCOMPARE(s.zustand, QStringLiteral("wartet"));
        QCOMPARE(s.text, QStringLiteral("Kreuze: 16 von %1").arg(r.zuQualifizieren * 10));
        // Anwesenheit noch offen: derselbe Text, aber nicht „bereit“.
        t.ablauf.schritt = Ablaufschritt::Checkin;
        s = Statustext(v, t).zeile(k, frei, {true, false, {}});
        QCOMPARE(s.zustand, QStringLiteral("wartet"));
        QCOMPARE(s.text, QStringLiteral("5 von 5 Zetteln erfasst"));
        // Runde ohne Check-in angelegt: „Weiter“ fragt nach der Auslosung.
        Veranstaltung ohne = veranstaltung(16);
        for (Meldung &m : ohne.turniere[0].meldungen)
            m.anwesenheit = Anwesenheit::Offen;
        ohne.turniere[0].ablauf.schritt = Ablaufschritt::Rundenermittlung;
        s = Statustext(ohne, ohne.turniere[0]).zeile(k, frei, {});
        QCOMPARE(s.text, QStringLiteral("Noch nicht ausgelost"));
        QCOMPARE(s.zustand, QStringLiteral("wartet"));
    }

    void statusNachDemAbschluss()
    {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere[0];
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        const Statuszeile s = Statustext(v, t).zeile({}, {}, {});
        const bool esv = abschlusslageImTurnier(v, t, {}).esvNoetig;
        QCOMPARE(s.zustand, esv ? QStringLiteral("wartet") : QStringLiteral("erledigt"));
        QCOMPARE(s.text, esv ? QStringLiteral("Abgeschlossen · ESV-Ergebnisdatei noch nicht gespeichert") : QStringLiteral("Das Turnier ist abgeschlossen."));
    }

    void ausgangJePaar()
    {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere[0];
        const Qualifikationstext text(v, t);
        QCOMPARE(text.ausgang(zeile(1, 10, Lage::Weiter)), QStringLiteral("weiter"));
        QCOMPARE(text.ausgang(zeile(1, 10, Lage::Ausgeschieden)), QStringLiteral("ausgeschieden"));
        QCOMPARE(text.ausgang(zeile(1, 10, Lage::NichtAngetreten)), QStringLiteral("nicht angetreten"));
        QCOMPARE(text.ausgang(zeile(1, 10, Lage::Disqualifiziert)), QStringLiteral("disqualifiziert"));
        QCOMPARE(text.ausgang(zeile(7, 6, Lage::Weiter, true)), QStringLiteral("weiter (Gleichstand am Schnitt)"));
        QCOMPARE(text.ausgang(zeile(7, 6, Lage::Offen, true)), QStringLiteral("Gleichstand am Schnitt"));
        Rundenausfall x;
        x.startnummer = 1;
        x.abTanz = 1;
        t.runden[0].ausfaelle = {x};
        const QString mit = text.ausgang(zeile(1, 10, Lage::Weiter));
        QVERIFY2(mit.startsWith(QStringLiteral("weiter (")) && mit.contains(QStringLiteral(" ab ")), qPrintable(mit));
        QCOMPARE(text.ausgang(zeile(1, 10, Lage::Ausgeschieden)), QStringLiteral("ausgeschieden"));
        QCOMPARE(text.ausgang(zeile(2, 10, Lage::Weiter)), QStringLiteral("weiter"));
    }

    void gleichstandErklaert()
    {
        const Veranstaltung v = gewertet();
        const Turnier &t = v.turniere[0];
        const Qualifikationstext text(v, t);
        std::vector<Qualifikationszeile> z = {zeile(6, 10, Lage::Weiter), zeile(7, 6, Lage::Weiter, true), zeile(8, 6, Lage::Weiter, true)};
        QCOMPARE(text.gleichstand(z[1], z),
                 QStringLiteral("Vorgesehen waren %1 Paare. Alle 4 Paare mit 6 Kreuzen kommen weiter.").arg(zielDerRunde(t.runden[0])));
        QCOMPARE(text.gleichstand(z[0], z), QString());
        // Getrennt (nach einer Korrektur): „alle“ gilt nicht mehr, und die Meldung nennt die Betroffenen.
        z[2].lage = Lage::Ausgeschieden;
        QCOMPARE(text.gleichstand(z[1], z), QString());
        QVERIFY(text.schnittPasstNicht(z).startsWith(QStringLiteral("Der Schnitt passt nicht mehr: Nr. 7, 8 stehen mit 6 Kreuzen gleichauf, sind aber getrennt. Entweder ")));
        z[2].lage = Lage::Disqualifiziert; // zählt nicht als Trennung
        QVERIFY(!text.gleichstand(z[1], z).isEmpty());
        QVERIFY(text.schnittPasstNicht(z).startsWith(QStringLiteral("Der Schnitt passt nicht mehr zum korrigierten Ergebnis. Entweder ")));
    }

    void schnittUndWeiter()
    {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere[0];
        const auto text = [&] { return Qualifikationstext(v, t); };
        QCOMPARE(text().schnitt(option(6, Rundenziel::Endrunde, Zulaessigkeit::Pflicht)), QStringLiteral("6 Paare → Endrunde (vorgeschrieben)"));
        QCOMPARE(text().schnitt(option(10, Rundenziel::Zwischenrunde, Zulaessigkeit::Turnierleitung)),
                 QStringLiteral("10 Paare → Zwischenrunde (Turnierleiter entscheidet)"));
        QCOMPARE(text().redance(6), QString());
        t.runden[0].schnitt = 0;
        QCOMPARE(text().weiter(), QStringLiteral("Nächste Runde anlegen ›"));
        t.runden[0].schnitt = 6;
        QCOMPARE(text().weiter(), QStringLiteral("Endrunde anlegen ›"));
        t.runden[0].schnitt = 10;
        QCOMPARE(text().weiter(), QStringLiteral("Zwischenrunde anlegen ›"));
    }

    void schnittMitHoffnungsrunde()
    {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere[0];
        QFile datei(QStringLiteral(TZ_REGELWERK_ORDNER "/../tests/daten/regelwerke/schema2/hoffnungsrunde.json"));
        QVERIFY(datei.open(QIODevice::ReadOnly));
        Regelwerk mitHoffnungsrunde;
        QString fehler;
        QVERIFY2(ladeRegelwerk(datei.readAll(), mitHoffnungsrunde, &fehler), qPrintable(fehler));
        std::string f;
        QVERIFY2(legeHoffnungsrundeAn(t, 0, 6, 6, mitHoffnungsrunde, &f), f.c_str());
        t.ablauf.runde = 0;
        QCOMPARE(Qualifikationstext(v, t).schnitt(option(6, Rundenziel::Zwischenrunde, Zulaessigkeit::Zulaessig)),
                 QStringLiteral("6 direkt weiter, 10 in der Hoffnungsrunde"));
        QCOMPARE(Qualifikationstext(v, t).weiter(), QStringLiteral("Weiter zu: Hoffnungsrunde ›"));
        QCOMPARE(Qualifikationstext(v, t).ausgang(zeile(7, 6, Lage::Weiter, true)), QStringLiteral("weiter")); // der direkte Schnitt trennt keine Gleichstände
        t.ablauf.runde = 1;
        QCOMPARE(Qualifikationstext(v, t).schnitt(option(6, Rundenziel::Zwischenrunde, Zulaessigkeit::Zulaessig)),
                 QStringLiteral("6 Aufsteiger + 6 direkt = 12 → Zwischenrunde (zulässig)"));
    }

    void stichrundeVonDerFrageBisZumStand()
    {
        Veranstaltung v = geteilterSieg();
        Turnier &t = v.turniere[0];
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        const Stichrundentext text(v, t);
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln);
        QVERIFY2(a.moeglich, a.grund.c_str());
        Stichrundentext::Knopf k = text.platzEins();
        QVERIFY(k.sichtbar && k.haupt);
        QCOMPARE(k.text, QStringLiteral("Stichrunde um Platz 1 …"));
        QVERIFY(text.gleichstand(a).startsWith(QStringLiteral("Platz 1 ist auch nach Regel 11 geteilt (Nr. 1, 2).")));
        QVERIFY(text.stand().isEmpty());
        std::string f;
        QVERIFY2(legeStichrundeAn(t, a, "2027-01-02T10:00", "Veranstalter", regeln, &f, 1), f.c_str());
        k = text.platzEins();
        QCOMPARE(k.text, QStringLiteral("Stichrunde erfassen …"));
        QVERIFY(k.sichtbar && k.haupt);
        QVERIFY(text.stand().isEmpty()); // angesetzt, aber noch leer
        Stichrunde &s = t.stichrunden[0];
        for (auto &tanz : s.wertungen)
            for (std::size_t i = 0; i < tanz.size(); ++i)
                for (int &w : tanz[i])
                    w = static_cast<int>(i) + 1;
        s.erfassteZettel = t.wertungsrichterIds;
        k = text.platzEins();
        QCOMPARE(k.text, QStringLiteral("Stichrunde ansehen/ändern …"));
        QVERIFY(k.sichtbar && !k.haupt);
        QCOMPARE(text.stand().size(), 1);
    }

    void ohneGleichstandKeinKnopf()
    {
        const Veranstaltung v = gewertet();
        const Stichrundentext text(v, v.turniere[0]);
        QVERIFY(!text.platzEins().sichtbar);
        QVERIFY(!text.platzEins().haupt);
        QVERIFY(!text.meisterschaft().sichtbar);
        QCOMPARE(text.meisterschaft().text, QStringLiteral("Stichrunde Meisterschaftsqualifikation …"));
    }

    void fragenBeimAnsetzen()
    {
        const Veranstaltung v = gewertet();
        const Stichrundentext text(v, v.turniere[0]);
        Stichrundenanlass a;
        a.startnummern = {3, 7};
        a.platz = {1, 2};
        a.freiePlaetze = 1;
        QVERIFY(text.pflicht(a).text.startsWith(QStringLiteral("Platz 1")));
        QVERIFY(text.pflicht(a).text.contains(QStringLiteral("ist geteilt (Nr. 3, 7).")));
        a.siegerDisqualifiziert = true;
        QVERIFY(text.pflicht(a).text.contains(QStringLiteral("um Platz 1 (Nr. 3, 7).")));
        a.zweck = Stichrundenzweck::Meisterschaft;
        QVERIFY(text.zurMeisterschaft(a).text.startsWith(QStringLiteral("Gleichstand über den letzten berechtigten Platz (Nr. 3, 7, Platz 1")));
        QCOMPARE(text.zurMeisterschaft(a).ja, QStringLiteral("Stichrunde ansetzen"));
        a.zweck = Stichrundenzweck::Relegation;
        QVERIFY(text.zurMeisterschaft(a).text.contains(QStringLiteral("frei sind noch 1 Startplätze in der 1. Bundesliga")));
        a.zweck = Stichrundenzweck::Qualifikation;
        QVERIFY(text.zurMeisterschaft(a).text.contains(QStringLiteral("Nr. 3, 7 tanzen eine Platzierungsrunde")));
        QCOMPARE(text.zurMeisterschaft(a).ja, QStringLiteral("Platzierungsrunde ansetzen"));
        QCOMPARE(Stichrundentext::name(Stichrundenzweck::PlatzEins, 0), QStringLiteral("Stichrunde um Platz 1"));
        QCOMPARE(Stichrundentext::name(Stichrundenzweck::PlatzEins, 3), QStringLiteral("Stichrunde um Platz 3"));
        QCOMPARE(Stichrundentext::name(Stichrundenzweck::Schnitt, 3), QStringLiteral("Redance am Schnitt"));
        QCOMPARE(Stichrundentext::name(Stichrundenzweck::Relegation, 3), QStringLiteral("Platzierungsrunde zur Relegation"));
    }

    void vermerkeUnterDerWertung()
    {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere[0];
        Runde &r = t.runden[0];
        QVERIFY(Vermerktext::wertung(t, r).isEmpty());
        Rundenausfall nach, ab;
        nach.startnummer = 4;
        nach.abTanz = 2;
        nach.art = Ausfallart::Disqualifikation;
        nach.begruendung = "Grund";
        ab.startnummer = 5;
        ab.abTanz = 1;
        r.ausfaelle = {nach, ab};
        r.schrittvermerke = {{6, false}, {7, true}};
        r.trickvermerke = {{8, true}};
        r.verwarnungen = {{9, "Kleidung"}};
        // Das Zurücknehmen zählt nach dieser Folge („Vermerk entfernen …“).
        const QStringList l = Vermerktext::wertung(t, r);
        QCOMPARE(l.size(), 6);
        QVERIFY(l[0].startsWith(QStringLiteral("Nr. 4: ")) && l[0].endsWith(QStringLiteral(" nach der Runde – Grund")));
        QVERIFY(l[1].startsWith(QStringLiteral("Nr. 5: ")) && l[1].contains(QStringLiteral(" ab ")));
        QCOMPARE(l[2], QStringLiteral("Nr. 6: Verwarnung wegen Schrittbegrenzung"));
        QCOMPARE(l[3], QStringLiteral("Nr. 7: Disqualifikation wegen Schrittbegrenzung"));
        QCOMPARE(l[4], QStringLiteral("Nr. 8: Disqualifikation wegen Trickbegrenzung"));
        QCOMPARE(l[5], QStringLiteral("Nr. 9: Verwarnung – Kleidung"));
    }

    void antrittVorDerRunde()
    {
        Runde r;
        Rundenausfall gesperrt, ersetzt, zurueck, spaeter, dq;
        gesperrt.startnummer = 1;
        gesperrt.sperre = true;
        ersetzt.startnummer = 2;
        zurueck.startnummer = 3;
        spaeter.startnummer = 4;
        spaeter.abTanz = 1;
        dq.startnummer = 5;
        dq.art = Ausfallart::Disqualifikation;
        r.ausfaelle = {gesperrt, ersetzt, zurueck, spaeter, dq};
        r.nachgerueckt = {{20, 2}, {21, 0}};
        QCOMPARE(Vermerktext::antritt(r), (QStringList{QStringLiteral("✓ Nr. 1 vorläufig gesperrt, tritt nicht an"),
                                                       QStringLiteral("✓ Nr. 2 zurückgezogen, Nr. 20 rückt nach"),
                                                       QStringLiteral("✓ Nr. 3 zurückgezogen"), QStringLiteral("✓ Nr. 21 nachgerückt")}));
    }
};

QTEST_GUILESS_MAIN(TstAblauftexte)
#include "tst_ablauftexte.moc"
