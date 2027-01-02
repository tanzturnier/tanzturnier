// Texte und Vorbereitung der Dialoge ohne Fenster: Sperre, Hoffnungsrunde, Stichrunde, Startnummern, Abläufe. Alle Daten sind erfunden.
#include "testregelwerk.h"

#include "ablaufuebersichttext.h"
#include "anzeigenamen.h"
#include "hoffnungsrundentext.h"
#include "sperrtext.h"
#include "sprache.h"
#include "startnummerntext.h"
#include "stichrundenzettel.h"

#include <QtTest>

using namespace tz;

namespace {

const std::string kZeit = "2027-01-02T10:00:00";

// Zwei Turniere, Startnummern 11 bis 16. Starter 1 und 7 sind dieselbe Person, 7 ist nirgends gemeldet.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    for (int i = 1; i <= 7; ++i) {
        Starter s;
        s.id = i;
        s.art = StarterArt::Einzel;
        s.partner.vorname = "Vor" + std::to_string(i);
        s.partner.nachname = "Nach" + std::to_string(i);
        s.partner.dtvId = "D" + std::to_string(i == 7 ? 1 : i);
        v.starter.push_back(s);
    }
    for (const char *titel : {"Ball A", "Ball B"}) {
        Turnier t;
        t.id = static_cast<int>(v.turniere.size()) + 1;
        t.titel = titel;
        t.taenze = {"Langsamer Walzer"};
        for (int i = 1; i <= 6; ++i) {
            Meldung m;
            m.starterId = i;
            m.startnummer = 10 + i;
            m.anwesenheit = Anwesenheit::Anwesend;
            t.meldungen.push_back(m);
        }
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.startnummern = {11, 12, 13, 14, 15, 16};
        t.runden.push_back(r);
        v.turniere.push_back(t);
    }
    return v;
}

QString unveraendert(const QString &s) { return s; }

} // namespace

class TstDialogtexte : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void rueckfrageSperren()
    {
        Veranstaltung v = veranstaltung();
        v.starter[6].gesperrt = true;
        const QString kurz = sperrRueckfrage(v, 1, true);
        QVERIFY(kurz.startsWith(QStringLiteral("„")) && kurz.contains(QStringLiteral("Nach1")) && kurz.contains(QStringLiteral("vorläufig sperren?")));
        QVERIFY(kurz.endsWith(QStringLiteral("in Ausdrucken steht er weiterhin.")));

        v.turniere[1].turnierNummer = "4711"; // geht an den Verband
        QVERIFY(sperrRueckfrage(v, 1, true).endsWith(QStringLiteral("weiterhin. Auch die Ergebnismeldung an den Verband nennt ihn mit Namen, sie ist Pflicht. "
                                                                   "Soll sein Name dort vorerst fehlen, bitte vor dem Hochladen mit dem Verband sprechen.")));
        v.turniere[1].meldungen.erase(v.turniere[1].meldungen.begin()); // dort nicht mehr gemeldet
        QCOMPARE(sperrRueckfrage(v, 1, true), kurz);

        v.starter[6].gesperrt = false;
        const QString doppelt = sperrRueckfrage(v, 1, true);
        QVERIFY(doppelt.startsWith(kurz + QStringLiteral("\n\nDieselbe Person ist auch gemeldet als: „")));
        QVERIFY(doppelt.contains(QStringLiteral("Nach7")));
    }

    void rueckfrageNenntLaufendeRunden()
    {
        Veranstaltung v = veranstaltung();
        const auto laeuft = [&] { return sperrRueckfrage(v, 1, true).contains(QStringLiteral("In der laufenden Runde von")); };
        for (Turnier &t : v.turniere) {
            t.ablauf.zustand = Ablaufzustand::Laeuft;
            t.ablauf.schritt = Ablaufschritt::Wertung;
            t.ablauf.runde = 0;
        }
        QVERIFY(sperrRueckfrage(v, 1, true).contains(QStringLiteral("\n\nIn der laufenden Runde von „Ball A“, „Ball B“ bleibt er im Feld.")));
        v.turniere[1].runden[0].startnummern.erase(v.turniere[1].runden[0].startnummern.begin());
        QVERIFY(sperrRueckfrage(v, 1, true).contains(QStringLiteral("In der laufenden Runde von „Ball A“ bleibt")));
        v.turniere[0].ablauf.runde = 1; // Runde gibt es nicht
        QVERIFY(!laeuft());
        v.turniere[0].ablauf.runde = -1;
        QVERIFY(!laeuft());
        v.turniere[0].ablauf.runde = 0;
        QVERIFY(laeuft());
        v.turniere[0].ablauf.schritt = Ablaufschritt::Rundenermittlung;
        QVERIFY(!laeuft());
    }

    void rueckfrageAufheben()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[0].turnierNummer = "4711";
        const QString text = sperrRueckfrage(v, 1, false);
        QVERIFY(text.startsWith(QStringLiteral("Sperre von „")) && text.contains(QStringLiteral("Nach1")));
        QVERIFY(text.endsWith(QStringLiteral("die noch nicht begonnen haben, wieder an.")));
    }

    void sperreAnAnderemRechner()
    {
        Veranstaltung v = veranstaltung();
        v.starter[0].gesperrt = true;
        const std::size_t vermerke = v.turniere[0].ablauf.vermerke.size();
        QStringList h = sperreImTurnier(v, 0, 1, true, kZeit, QStringLiteral("Saal 2"));
        QCOMPARE(h.size(), 2);
        QVERIFY(h[0].startsWith(QStringLiteral("„Ball A“ wird an Saal 2 bearbeitet: Im Turnierbericht fehlt")));
        QVERIFY(h[1].startsWith(QStringLiteral("„Ball A“ wird an Saal 2 bearbeitet. Das Feld der nächsten Runde")));
        QCOMPARE(v.turniere[0].ablauf.vermerke.size(), vermerke); // unverändert
        QVERIFY(v.turniere[0].runden[0].ausfaelle.empty());
        v.turniere[0].runden.clear();
        h = sperreImTurnier(v, 0, 1, true, kZeit, QStringLiteral("Saal 2"));
        QCOMPARE(h.size(), 1);
        QCOMPARE(sperreImTurnier(v, 0, 7, true, kZeit, QStringLiteral("Saal 2")), QStringList()); // nicht gemeldet
    }

    void sperreWirdEingetragenUndZurueckgenommen()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        v.starter[0].gesperrt = true;
        sperreImTurnier(v, 0, 1, true, kZeit, {});
        QCOMPARE(t.runden[0].ausfaelle.size(), std::size_t(1));
        QCOMPARE(t.runden[0].ausfaelle[0].startnummer, 11);
        QVERIFY(t.runden[0].ausfaelle[0].sperre);
        QVERIFY(v.turniere[1].runden[0].ausfaelle.empty()); // nur das genannte Turnier

        // Inzwischen hat die Runde begonnen: Der Ausfall bleibt, das muss die Turnierleitung wissen.
        Veranstaltung begonnen = v;
        begonnen.starter[0].gesperrt = false;
        begonnen.turniere[0].wertungsrichterIds = {1};
        begonnen.turniere[0].runden[0].wertungen = {std::vector<std::vector<int>>(6, std::vector<int>(1, 1))};
        const QString fehlt = QStringLiteral("„Ball A“: Nr. 11 fehlt in einer Runde, die inzwischen begonnen hat.");
        const QStringList h = sperreImTurnier(begonnen, 0, 1, false, kZeit, {});
        QVERIFY2(!h.isEmpty() && h.last().startsWith(fehlt), qPrintable(h.join(u'|')));

        v.starter[0].gesperrt = false;
        QVERIFY(sperreImTurnier(v, 0, 1, false, kZeit, {}).filter(fehlt).isEmpty());
        QVERIFY(t.runden[0].ausfaelle.empty());
    }

    void hoffnungsrundeFolge()
    {
        Hoffnungsrundenangebot a;
        a.starter = 12;
        QVERIFY(hoffnungsrundenfolge(a, nullptr, 0, 0, unveraendert).startsWith(QStringLiteral("Keine Hoffnungsrunde möglich")));
        a.direkt = {3, 4};
        QVERIFY(hoffnungsrundenfolge(a, nullptr, 0, 2, unveraendert).startsWith(QStringLiteral("Zur Wahl stehen nur Zahlen")));
        QCOMPARE(hoffnungsrundenfolge(a, nullptr, 3, 0, unveraendert), QStringLiteral("9 Paare tanzen die Hoffnungsrunde."));
        QCOMPARE(hoffnungsrundenfolge(a, nullptr, 3, 1, unveraendert),
                 QStringLiteral("9 Paare tanzen die Hoffnungsrunde. Jeder Wertungsrichter gibt je Tanz ein Kreuz.\n"
                                "Danach: Zwischenrunde mit 4 Paaren. Bei Kreuzgleichheit in der Hoffnungsrunde können es mehr werden."));
        Phase p;
        p.auswahl = Bausteinbezug{};
        p.auswahl->parameter.emplace_back("endrunde", "6");
        QVERIFY(hoffnungsrundenfolge(a, &p, 4, 2, unveraendert).contains(QStringLiteral("je Tanz 2 Kreuze.\nDanach: Endrunde mit 6 Paaren.")));
        QVERIFY(hoffnungsrundenfolge(a, &p, 4, 3, unveraendert).contains(QStringLiteral("Danach: Zwischenrunde mit 7 Paaren.")));
        // Solo, Team: das Wort für die Starter kommt vom Aufrufer, auch vor den Zahlen.
        const auto teams = [](const QString &s) { return QString(s).replace(QStringLiteral("Paare"), QStringLiteral("Teams")); };
        QCOMPARE(hoffnungsrundenfolge(a, nullptr, 3, 0, teams), QStringLiteral("9 Teams tanzen die Hoffnungsrunde."));
    }

    void kreuzeDerAktiven()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.wertungsrichterIds = {1, 2};
        Runde &r = t.runden[0];
        r.wertungen = {{{1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}, {0, 0}}};
        QCOMPARE(kreuzsummenDerAktiven(t, r), (std::vector<int>{2, 2, 1, 1, 0, 0}));
        r.ausfaelle.push_back({12, 0, Ausfallart::NichtAngetreten, false, {}, {}});
        const std::vector<int> summen = kreuzsummenDerAktiven(t, r);
        QCOMPARE(summen, (std::vector<int>{2, 1, 1, 0, 0}));
        QCOMPARE(kreuzeAmSchnitt(summen, 1), 2);
        QCOMPARE(kreuzeAmSchnitt(summen, 3), 1);
        QCOMPARE(kreuzeAmSchnitt(summen, 6), 0); // so viele gibt es nicht
    }

    void stichrundeTitel()
    {
        Stichrunde s;
        QCOMPARE(Stichrundenzettel::titel(s), QStringLiteral("Stichrunde zur Meisterschaftsqualifikation"));
        s.zweck = Stichrundenzweck::PlatzEins;
        s.platzVon = 0;
        QCOMPARE(Stichrundenzettel::titel(s), QStringLiteral("Stichrunde um Platz 1"));
        s.platzVon = 3;
        QCOMPARE(Stichrundenzettel::titel(s), QStringLiteral("Stichrunde um Platz 3"));
        s.zweck = Stichrundenzweck::Qualifikation;
        QCOMPARE(Stichrundenzettel::titel(s), QStringLiteral("Platzierungsrunde zur Qualifikation"));
        s.zweck = Stichrundenzweck::Relegation;
        QCOMPARE(Stichrundenzettel::titel(s), QStringLiteral("Platzierungsrunde zur Relegation"));
        s.zweck = Stichrundenzweck::Schnitt;
        QCOMPARE(Stichrundenzettel::titel(s), QStringLiteral("Redance am Schnitt"));
    }

    void stichrundeRichter()
    {
        Veranstaltung v;
        Wertungsrichter w;
        w.id = 5;
        w.name = "Erfunden";
        v.wertungsrichter.push_back(w);
        Stichrunde s;
        QCOMPARE(Stichrundenzettel::richter(v, s, 5, 1), QStringLiteral("B Erfunden")); // ohne Kennung: der Buchstabe im Gericht
        v.wertungsrichter[0].kennung = "K";
        s.wrGruppen.push_back({"untere", {"TQ", "MM"}, {5}});
        QCOMPARE(Stichrundenzettel::richter(v, s, 5, 1), QStringLiteral("K Erfunden (TQ/MM)"));
        QCOMPARE(Stichrundenzettel::richter(v, s, 6, 2), QStringLiteral("C")); // unbekannt
    }

    void stichrundeWertungsfeld()
    {
        Stichrunde s;
        s.startnummern = {11, 12, 13};
        s.wertungen = {{{1}, {2}, {3}}}; // ein Tanz, ein Wertungsrichter
        s.ausfaelle.push_back({12, 1, Ausfallart::Aufgabe, false, {}, {}});
        passeWertungsfeldAn(s, 2, 2);
        QCOMPARE(s.wertungen.size(), std::size_t(2));
        QCOMPARE(s.wertungen[0], (TanzWertungen{{1, 0}, {2, 0}, {3, 0}})); // Erfasstes bleibt, Neues ist offen
        QCOMPARE(s.wertungen[1], (TanzWertungen{{0, 0}, {3, 3}, {0, 0}})); // ausgefallen: überall letzter Platz
    }

    void startnummernVorschau()
    {
        Veranstaltung v = veranstaltung();
        Nummernvergabe e;
        Nummernkreisergebnis paare;
        paare.turnier = -1;
        paare.art = StarterArt::Paar;
        paare.wdsf = {2, 101, 102};
        paare.uebrige = {1, 103, 103};
        paare.behalten = 1;
        Nummernkreisergebnis turnier;
        turnier.turnier = 1;
        turnier.uebrige = {4, 0, 0}; // noch keine Nummern
        e.kreise = {paare, turnier};
        QCOMPARE(Startnummerntext::vorschau(v, e),
                 QStringLiteral("Paare: 2 mit WDSF-Turnier (Nr. 101–102), 1 übrige (Nr. 103), davon behalten 1 ihre Nummer\nBall B: 4 Starter"));
        paare.wdsf = {};
        paare.behalten = 0;
        paare.tag = "2027-03-06";
        e.kreise = {paare};
        paare.art = StarterArt::Einzel;
        e.kreise.push_back(paare);
        paare.art = StarterArt::Team;
        e.kreise.push_back(paare);
        const QStringList zeilen = Startnummerntext::vorschau(v, e).split(u'\n');
        QCOMPARE(zeilen.size(), 3);
        QVERIFY(zeilen[0].endsWith(QStringLiteral(", Paare: 1 Starter (Nr. 103)")) && zeilen[0].contains(QStringLiteral("06.03.")));
        QVERIFY(zeilen[1].endsWith(QStringLiteral(", Einzelstarter: 1 Starter (Nr. 103)")));
        QVERIFY(zeilen[2].endsWith(QStringLiteral(", Teams: 1 Starter (Nr. 103)")));
    }

    void startnummernWdsf()
    {
        Veranstaltung v = veranstaltung();
        QCOMPARE(Startnummerntext::wdsfWarnung(v), QString());
        v.turniere[1].turnierform = "WDSF Open";
        v.turniere[1].meldungen[0].startnummer = kWdsfStartnummerBis + 1;
        for (std::size_t i = 1; i < v.turniere[1].meldungen.size(); ++i)
            v.turniere[1].meldungen[i].startnummer = kWdsfStartnummerVon + static_cast<int>(i);
        const QString text = Startnummerntext::wdsfWarnung(v);
        QVERIFY(text.startsWith(QStringLiteral("In 1 WDSF-Turnier(en) lägen Nummern außerhalb %1 bis %2; ").arg(kWdsfStartnummerVon).arg(kWdsfStartnummerBis)));
        QVERIFY(text.contains(QStringLiteral(" Abhilfe: Abbrechen")));
        v.startnummernWdsfZuerst = true;
        QVERIFY(Startnummerntext::wdsfWarnung(v).contains(QStringLiteral(" Das betrifft Starter, die ihre Nummer behalten.")));
    }

    void ablaufZeile()
    {
        using Text = Ablaufuebersichttext;
        Ablaufuebersicht a, b;
        a.variante.art = b.variante.art = "einzel";
        a.variante.ablauf = b.variante.ablauf = "kreuz";
        QCOMPARE(Text::turnierformen({a}, a), QStringLiteral("alle"));
        QCOMPARE(Text::turnierformen({a, b}, a), QStringLiteral("alle übrigen"));
        a.variante.turnierformen = {"Offenes Turnier", "Einladungsturnier"};
        QCOMPARE(Text::turnierformen({a, b}, a), QStringLiteral("Offenes Turnier, Einladungsturnier"));

        const QString art = anzeigeWettbewerbsart("einzel");
        QCOMPARE(Text::name(a), art);
        a.variante.startgruppen = {"Jugend"};
        a.gesperrt = true;
        QCOMPARE(Text::name(a), art + QStringLiteral(" · Jugend (gesperrt)"));
        QVERIFY(!Text::gewoehnlicheRunden({a, b}, a));
        a.variante.cup = true;
        QCOMPARE(Text::name(a), art + QStringLiteral(" · Jugend Cup (gesperrt)"));
        QVERIFY(Text::gewoehnlicheRunden({a, b}, a));
        b.variante.ablauf = "anders";
        QVERIFY(!Text::gewoehnlicheRunden({a, b}, a));

        QCOMPARE(Text::absolut(a), QString());
        a.ajsAb = "Halbfinale";
        const QString ab = QStringLiteral("absolut ab ") + anzeigeRundenname(QStringLiteral("Halbfinale"));
        QCOMPARE(Text::absolut(a), ab);
        a.ajsSolotaenze = 2;
        a.ajsStartgruppen = {"Jugend", "Hauptgruppe"};
        const QString mitSolo = Text::absolut(a);
        QVERIFY2(mitSolo.startsWith(QStringLiteral("Jugend, Hauptgruppe: ") + ab + QStringLiteral(", ")) && mitSolo.contains(u'2'), qPrintable(mitSolo));
    }

    void ablaufRunde()
    {
        using Text = Ablaufuebersichttext;
        Uebersichtsrunde u;
        u.name = "Vorrunde";
        QCOMPARE(Text::runde(u), QStringLiteral("Vorrunde"));
        QCOMPARE(Text::wertungen(u), QStringLiteral("ohne Wertung"));
        QCOMPARE(Text::danach(u), QStringLiteral("Ende"));
        u.wiederholbar = true;
        QCOMPARE(Text::runde(u), QStringLiteral("Vorrunde (auch mehrmals)"));
        u.danach = {{{}, {}, {}}, {{}, {"Zwischenrunde", "Endrunde"}, {}}, {{}, {"Endrunde"}, "chairperson"}, {{}, {"Endrunde"}, "unbekannt"}};
        QCOMPARE(Text::danach(u), QStringLiteral("Zwischenrunde oder Endrunde\nEndrunde (Chairperson entscheidet)\nEndrunde (Turnierleitung entscheidet)\n"
                                                 "Schnitt nicht eindeutig: Turnierleitung entscheidet")); // der Sonderfall zuletzt
        u.danach = {{{}, {"Endrunde"}, "turnierleiter"}, {{}, {"Endrunde"}, "veranstalter"}};
        QCOMPARE(Text::danach(u), QStringLiteral("Endrunde (Turnierleiter entscheidet)\nEndrunde (Veranstalter entscheidet)"));
    }
};

QTEST_GUILESS_MAIN(TstDialogtexte)
#include "tst_dialogtexte.moc"
