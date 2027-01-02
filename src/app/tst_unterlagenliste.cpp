// Angebot der Unterlagen je Schritt (unterlagenliste.h). Die Folgen sind die der Ablaufseite. Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "sprache.h"
#include "unterlagenliste.h"
#include "kern/stammdaten.h"

#include <QtTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung(int paare)
{
    Veranstaltung v;
    for (int i = 0; i < 5; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = "WR " + w.kennung;
        v.wertungsrichter.push_back(w);
    }
    Turnier t;
    t.id = 1;
    t.datum = "2027-03-06";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    for (int i = 0; i < paare; ++i) {
        Starter s;
        s.id = i + 1;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 101 + i;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    return v;
}

QString zeile(const Unterlage &u)
{
    return QStringLiteral("%1|%2").arg(u.code).arg(u.runde);
}
QString zeile(Liste l, int runde = -1) { return QStringLiteral("%1|%2").arg(static_cast<int>(l)).arg(runde); }
QString zeile(Unterlage::Sonderfall s, int runde = -1) { return QStringLiteral("%1|%2").arg(static_cast<int>(s)).arg(runde); }

QStringList angebot(const Veranstaltung &v, int auswahl = Unterlagenliste::kAktuellerSchritt)
{
    QStringList l;
    for (const Unterlage &u : Unterlagenliste(v, 0).fuer(auswahl))
        l << zeile(u);
    return l;
}

void endrundeDazu(Turnier &t)
{
    Runde r;
    r.art = Rundenart::Endrunde;
    r.phasentyp = Phasentyp::Platzierung;
    r.startnummern = {101, 102, 103, 104, 105, 106};
    t.runden.push_back(r);
}

} // namespace

class TstUnterlagenliste : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void jeSchritt()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Pruefung;
        QCOMPARE(angebot(v), (QStringList{zeile(Liste::Startliste), zeile(Liste::Deckblatt)}));
        t.ablauf.schritt = Ablaufschritt::Checkin;
        QCOMPARE(angebot(v), (QStringList{zeile(Liste::Startliste), zeile(Liste::KorrigierteStartliste), zeile(Unterlage::kStartnummern)}));
        QVERIFY(legeErsteRundeAn(t, false));
        t.ablauf.runde = 0;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QCOMPARE(angebot(v), (QStringList{zeile(Unterlage::kRundenpaket, 0), zeile(Liste::AuslosungGruppen, 0), zeile(Liste::AuslosungPaare, 0),
                                          zeile(Liste::Wertungsrichterzettel, 0), zeile(Liste::Vorstellungsliste, 0)}));
        t.ablauf.schritt = Ablaufschritt::Wertung;
        QCOMPARE(angebot(v), (QStringList{zeile(Liste::Wertungen, 0), zeile(Liste::Wertungsrichterzettel, 0)}));
        t.ablauf.schritt = Ablaufschritt::Qualifikation;
        QCOMPARE(angebot(v), (QStringList{zeile(Liste::QualifiziertePaare, 0), zeile(Liste::AusgeschiedenePaare, 0), zeile(Liste::Wertungen, 0),
                                          zeile(Liste::VorlaeufigeWertungstabelle), zeile(Liste::AusgefuellteZettel, 0), zeile(Liste::Qualifikationsuebersicht)}));
    }

    void folgerunde()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        endrundeDazu(t);
        t.ablauf.runde = 1;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QCOMPARE(angebot(v), (QStringList{zeile(Unterlage::kRundenpaket, 1), zeile(Liste::Wertungsrichterzettel, 1), zeile(Liste::Vorstellungsliste, 1),
                                          zeile(Liste::AusgeschiedenePaare, 0)}));
        QCOMPARE(Unterlagenliste(v, 0).fuer(Unterlagenliste::kAktuellerSchritt).last().name, QStringLiteral("Ausgeschiedene Paare (vorige Runde)"));
    }

    void endrundeUndEnde()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        t.ablauf.runde = 0;
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        t.stichrunden.resize(1);
        QCOMPARE(angebot(v), (QStringList{zeile(Liste::Ergebnisliste), zeile(Liste::Wertungstabelle), zeile(Liste::WertungstabelleSkating),
                                          zeile(Liste::Siegerehrungsliste), zeile(Liste::StichrundenZettel, 0), zeile(Liste::Stichrundenwertung, 0),
                                          zeile(Unterlage::kUrkunden)}));
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        const QStringList ende = angebot(v);
        QCOMPARE(ende.first(), zeile(Unterlage::kPaket));
        QCOMPARE(ende.last(), zeile(Unterlage::kUrkunden));
        QVERIFY(ende.contains(zeile(Liste::IndividuelleWertungen)) && ende.contains(zeile(Liste::ErgebnisNachLtv)) && ende.contains(zeile(Liste::Stichrundenwertung, 0)));
        t.verband = "TAF";
        QVERIFY(!angebot(v).contains(zeile(Liste::ErgebnisNachLtv)));
    }

    // Kleines Finale, danach das Große: schon gelost, also auch schon zu drucken.
    void spaetereVortraege()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QCOMPARE(spaetereVortragsrunde(t), -1);
        QVERIFY(legeErsteRundeAn(t, false));
        t.runden[0].einzelvortrag = true;
        t.ablauf.runde = 0;
        QCOMPARE(spaetereVortragsrunde(t), -1);
        t.runden.push_back(t.runden[0]);
        QCOMPARE(spaetereVortragsrunde(t), 1);
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QVERIFY(!angebot(v).contains(zeile(Liste::AuslosungGruppen, 1)));
        t.runden[1].auslosung.herkunft = Losherkunft::Extern;
        t.runden[1].auslosung.gruppen.assign(2, {t.runden[1].startnummern});
        const QStringList l = angebot(v);
        QCOMPARE(l.indexOf(zeile(Liste::AuslosungGruppen, 1)) + 1, l.indexOf(zeile(Liste::Wertungsrichterzettel, 1)));
        QVERIFY(l.contains(zeile(Liste::AuslosungGruppen, 1)) && l.contains(zeile(Liste::AuslosungGruppen, 0)) && !l.contains(zeile(Liste::AuslosungPaare, 0)));
        t.runden[0].einzelvortrag = false;
        QCOMPARE(spaetereVortragsrunde(t), -1);
    }

    void auswahlfeld()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        endrundeDazu(t);
        t.ablauf.runde = 0;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        auto l = Unterlagenliste::auswahl(v, t);
        QCOMPARE(l.size(), 3); // die mit „Zurück“ verlassene Endrunde gilt gerade nicht
        QCOMPARE(l[0], std::pair(QStringLiteral("Aktueller Schritt"), -2));
        QCOMPARE(l[1], std::pair(QStringLiteral("Turnier gesamt"), -1));
        QCOMPARE(l[2], std::pair(QStringLiteral("Vorrunde"), 0));
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(Unterlagenliste::auswahl(v, t).size(), 4);
        // Das ganze Turnier: nur, was es schon gibt.
        const QStringList gesamt = angebot(v, Unterlagenliste::kTurnierGesamt);
        QVERIFY(gesamt.contains(zeile(Liste::Startliste)) && gesamt.contains(zeile(Unterlage::kStartnummern)));
        for (const Unterlage &u : Unterlagenliste(v, 0).fuer(Unterlagenliste::kTurnierGesamt))
            QVERIFY2(u.code >= Unterlage::kStartnummern || nichtVerfuegbar(v, {static_cast<Liste>(u.code), 0, u.runde}).isEmpty(), qPrintable(u.name));
        QVERIFY(!gesamt.contains(zeile(Liste::StichrundenZettel, 0)));
    }
};

QTEST_MAIN(TstUnterlagenliste)
#include "tst_unterlagenliste.moc"
