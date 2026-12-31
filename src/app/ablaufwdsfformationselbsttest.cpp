// Ganzer Turnierablauf: WDSF-Formationsturnier (World Championship, Latein), geladen und gemeldet beim Nachbau der WDSF.
//
// 13 Teams gemeldet, eines fehlt, eines meldet nach. Drei Runden mit absoluter Wertung (AJS 3.0) nach dem Ablauf
// `formation-ajs` in regelwerk/wdsf-2027.json: 10 Wertungsrichter in zwei Gruppen, je zwei Komponenten. Je Komponente zählt
// der Mittelwert der Werte, die höchstens um die Toleranz vom Median abweichen (die Grenze zählt mit), auf drei Stellen
// gerundet; die Punkte sind die Summe der vier Komponenten. Die Sollwerte sind so von Hand gerechnet.
#include "ablaufformationselbsttest.h"

#include "ablaufseite.h"
#include "chairfreigabe.h"
#include "hauptfenster.h"

#include <QPushButton>
#include <QScopeGuard>

#include <utility>

namespace tz {

using namespace ablauf;
using enum Feld;

namespace {
const QList<Feld> kErgebnis{Summen, Weiter, AnzahlWeiter, Raus, Disqualifiziert, Plaetze};
using Zeigt = QMap<Quelle, QList<Feld>>;

// Was jede Ausgabe nennen muss. Einzelne Wertungen stehen nie darin, die prüft pruefeWerte().
Zeigt laeuft()
{
    return {{Quelle::Ablauf, {Anzahl}}, {Quelle::Druck, {Heats, Richter}}, {Quelle::Bericht, {Anzahl, Ausgefallen}}, {Quelle::Tablet, {Anzahl, Heats}},
            {Quelle::Digi, {Starter, Heats, Ausgefallen}}, {Quelle::Monitor, {Heats}}, {Quelle::Feed, {Starter, Heats}}};
}
// Ausgelost, noch nicht zur Wertung: Nur hier zeigt der geführte Ablauf die Startfolge, Saalmonitor und Digis noch nichts.
Zeigt ausgelost()
{
    Zeigt z = laeuft();
    z[Quelle::Ablauf] << Heats;
    z.remove(Quelle::Digi);
    z.remove(Quelle::Monitor);
    return z;
}
Zeigt entschieden()
{
    return {{Quelle::Runden, {Starter, Summen, Weiter, Raus, Disqualifiziert, Plaetze}},
            {Quelle::Druck, {Starter, Heats, Richter, Summen, Weiter, Raus, Disqualifiziert, Plaetze}},
            {Quelle::Bericht, {Anzahl, AnzahlWeiter, Ausgefallen, Disqualifiziert}},
            {Quelle::Tablet, {Starter, Anzahl, Heats, Richter, Summen, Weiter, Raus, Plaetze}},
            {Quelle::Webseite, {Starter, Anzahl, AnzahlWeiter, Summen, Weiter, Raus, Ausgefallen, Disqualifiziert, Plaetze}},
            {Quelle::Feed, {Starter, Heats, Summen, Weiter, Raus, Ausgefallen, Disqualifiziert, Plaetze}}};
}
Zeigt mit(Zeigt z, Quelle quelle, const QList<Feld> &felder)
{
    z[quelle] << felder;
    return z;
}
const QList<Feld> kAufDemMonitor{Weiter, AnzahlWeiter, Raus}, kBeiDerWdsf{Starter, Richter, Weiter, Raus, Plaetze};

QString ohne(const QString &text, int nr) // „VO: 13 | 17 | 14“, „17 18“, „17=8 18=9“
{
    const bool folge = text.startsWith("VO: ");
    QStringList l = folge ? text.mid(4).split(" | ") : text.split(' ');
    l.removeIf([&](const QString &x) { return x.section('=', 0, 0).toInt() == nr; });
    return folge ? "VO: " + l.join(" | ") : l.join(' ');
}

// Offene Befunde, je Ausgabe einzeln: Ist einer behoben, schlägt der Schritt fehl und die Ausnahme muss weg.
Ausnahme kreuzeStattPunkte(const QString &weiter)
{
    return {Quelle::Druck, Summen, QString(weiter).replace(' ', "=0 ") + "=0",
            "P2: „Qualifizierte Formationen“ hat nach absoluter Wertung die Spalte „Kreuze“ mit lauter Nullen statt der Punkte"};
}
QList<Ausnahme> beiDerWdsfOhne18(const Bild &soll, const QList<Feld> &felder)
{
    QList<Ausnahme> l;
    for (Feld f : felder)
        l << Ausnahme{Quelle::Meldung, f, ohne(soll[f], 18), "kein Fehler: Disqualifizierte führt die WDSF ohne Platz und Wertungen (docs/schnittstelle-wdsf.md)"};
    return l;
}
} // namespace

void ablaufWdsfFormationTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    const auto kennwort = std::exchange(chairKennwortErsatz(), {}); // im vollen Selbsttest von einem früheren Teil gesetzt
    const auto zurueck = qScopeGuard([&] { chairKennwortErsatz() = kennwort; });
    Formationsbuehne b(f, pruefe, "wdsf-formation");
    WdsfGegenstelle wdsf(b);
    wdsf.wettbewerb(1000, {{"type", "WORLD CHAMPIONSHIP"}, {"discipline", "FORMATION LATIN"}, {"age", "Adult"}, {"name", "WDSF World Championship Formation Latin Adult"}});
    // Zweiter Wettbewerb derselben Veranstaltung: Von dort kommt der Ersatz K. Nach dem Beginn nimmt das Programm von der
    // WDSF keine neuen Wertungsrichter mehr an.
    wdsf.wettbewerb(1001, {{"type", "OPEN"}, {"discipline", "Standard"}, {"age", "Adult"}, {"name", "WDSF Open Standard Adult"}});
    for (const char *x : {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", ""})
        wdsf.offizieller(1000, x);
    for (const char *x : {"F", "G", "H", "I", "K", ""})
        wdsf.offizieller(1001, x);
    for (int nr = 11; nr <= 23; ++nr)
        wdsfTeam(wdsf, 1000, nr);
    for (int nr = 201; nr <= 203; ++nr)
        wdsf.paar(1001, nr);
    const QString pfad = wdsf.lade(f);
    if (pfad.isEmpty())
        return;

    // --- Check-in: 23 fehlt, 24 meldet nach ------------------------------------------------------------------------
    b.oeffne(pfad, 0);
    b.setzeKennwort("nur-hier-1");
    b.stelleAuf();
    b.weiter("Turnier beginnen");
    for (int nr = 11; nr <= 23; ++nr)
        b.anwesend(nr, nr != 23);
    wdsfTeam(wdsf, 1000, 24); // die Nachmeldung steht bei der WDSF, das Programm holt sie von dort
    wdsf.uebernimm(f, 0, false, true);
    b.anwesend(24, true);
    const QString gemeldet("11 12 13 14 15 16 17 18 19 20 21 22 23 24"), feld1("11 12 13 14 15 16 17 18 19 20 21 22 24");
    b.vergleiche({.name = "Check-in", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "23"}},
                  .zeigt = {{Quelle::Ablauf, {Starter, Ausgefallen}}, {Quelle::Druck, {Starter}}, {Quelle::Bericht, {Anzahl}}, {Quelle::Tablet, {Starter, Anzahl, Ausgefallen}},
                            {Quelle::Feed, {Starter, Ausgefallen}}},
                  .geheim = kErgebnis});

    // --- 1. Runde --------------------------------------------------------------------------------------------------
    const QString gericht1("A B C D E F G H I J");
    b.weiter("1. Runde anlegen");
    b.stelleAuf(); // das nachgemeldete Team
    b.a()->losKnopf()->click();
    // In der ersten Gruppe geben alle dieselben Werte, in der zweiten auch, außer: 11 TQ von E und G 9,25, von I 7,00;
    // 12 TQ von I 7,50; 14 TS von H 8,75, von J 6,50.
    Wertungsbogen w1{{"A C E G I", "B D F H J"}, // TQ und MM, TS und CP
                     {{11, {900, 875, 900, 875}}, {12, {900, 875, 875, 875}}, {13, {850, 850, 850, 850}}, {14, {825, 825, 850, 850}}, {15, {825, 825, 825, 825}},
                      {16, {800, 800, 825, 825}}, {17, {800, 800, 800, 800}}, {18, {775, 775, 800, 800}}, {19, {750, 750, 750, 750}}, {20, {750, 750, 725, 775}},
                      {21, {700, 700, 700, 700}}, {22, {675, 675, 675, 675}}, {24, {650, 650, 650, 650}}},
                     {{"E 11 TQ", 925}, {"G 11 TQ", 925}, {"I 11 TQ", 700}, {"I 12 TQ", 750}, {"H 14 TS", 875}, {"J 14 TS", 650}}};
    b.legeFest(150, w1.gruppen);
    const Bild feldR1{{Starter, feld1}, {Richter, gericht1}, {Heats, b.startfolge(0)}, {Ausgefallen, ""}};
    b.vergleiche({.name = "1. Runde ausgelost", .runde = 0, .soll = feldR1, .zeigt = ausgelost(), .geheim = kErgebnis});
    b.weiter("1. Runde: zur Wertung");
    b.klick(b.fenster(), "Digis einrichten");
    b.klick(b.fenster(), "PINs freigeben");
    b.digi("A", w1);
    b.digiSitzung("B");
    b.vergleiche({.name = "1. Runde läuft", .runde = 0, .soll = feldR1, .zeigt = laeuft(), .geheim = kErgebnis});
    for (const char *wr : {"B", "C", "E"})
        b.digi(wr, w1);
    for (const char *wr : {"D", "F", "G", "H", "I", "J"})
        b.papier(wr, w1);
    // 11: TQ Median 9,00, Fenster ab 7,50: 7,00 fällt weg, (9 + 9 + 9,25 + 9,25) / 4 = 9,125; + 8,75 + 9,00 + 8,75 = 35,625
    // 12: TQ Median 9,00, 7,50 liegt auf der Grenze und zählt: (4 × 9 + 7,5) / 5 = 8,7; + 3 × 8,75 = 34,95
    // 14: TS Median 8,50, Fenster ab 7,00: 6,50 fällt weg, (3 × 8,5 + 8,75) / 4 = 8,5625 → 8,563; + 8,25 + 8,25 + 8,5 = 33,563
    // 20: 7,5 + 7,5 + 7,25 + 7,75 = 30, gleich mit 19 (4 × 7,5)
    Bild soll1 = feldR1;
    soll1.insert({{Summen, "11=35,625 12=34,950 13=34,000 14=33,563 15=33,000 16=32,500 17=32,000 18=31,500 19=30,000 20=30,000 21=28,000 22=27,000 24=26,000"},
                  {Weiter, "11 12 13 14 15 16 17 18 19 20"}, {Raus, "21 22 24"}, {Disqualifiziert, ""}, {Plaetze, "21=11 22=12 24=13"}});
    Zeigt gewertet = mit(mit(laeuft(), Quelle::Runden, {Summen}), Quelle::Tablet, {Summen, Richter});
    Bild ohneSchnitt = feldR1;
    ohneSchnitt[Summen] = soll1[Summen];
    gewertet.remove(Quelle::Digi);
    b.vergleiche({.name = "1. Runde gewertet, noch nicht entschieden", .runde = 0, .soll = ohneSchnitt, .zeigt = gewertet, .geheim = kErgebnis});
    b.pruefeOeffentlich(0);

    // Höchstens 12, mindestens die Hälfte (7), Vorschlag zwei Drittel: 9. Platz 9 und 10 gleich: Alle Gleichstehenden kommen
    // weiter (Rules E.8.1.2, Handbook 3.11), zu entscheiden gibt es nichts.
    const QStringList hinweis = b.folgerunde("2. Runde anlegen", "OK");
    b.pruefe(hinweis == QStringList{"OK"}, QStringLiteral("Gleichstand vor der 2. Runde: nur ein Hinweis (%1)").arg(hinweis.join(", ")));
    const auto nichtAngeboten = [&] {
        QStringList l;
        for (const char *x : {"Stichrunde", "Redance", "Hoffnung"})
            l << b.angebot.filter(QLatin1String(x));
        b.pruefe(l.isEmpty() && b.angebot.size() > 3 && !b.a()->stichrundenKnopf()->isVisibleTo(b.a()),
                 QStringLiteral("weder Stichrunde noch Redance noch Hoffnungsrunde angeboten (%1)").arg(b.angebot.join(", ")));
    };
    nichtAngeboten();
    b.vergleiche({.name = "1. Runde entschieden", .runde = 0, .soll = soll1, .zeigt = mit(entschieden(), Quelle::Monitor, kAufDemMonitor), .ausnahmen = {kreuzeStattPunkte(soll1[Weiter])}});
    b.pruefeWerte(0, w1, feld1, gericht1, "I 11 TQ, J 14 TS");
    b.pruefeOeffentlich();

    // --- Korrektur, als die 2. Runde schon ausgelost ist: J hat bei 20 in CP 7,50 gemeint ---------------------------------
    b.a()->losKnopf()->click();
    b.a()->zurueck();
    w1.anders["J 20 CP"] = 750;
    b.papier("J", w1);
    b.pruefe(b.kennwortFragen == 1, QStringLiteral("Änderung einer abgegebenen Wertung: einmal das Kennwort der Chairperson (%1)").arg(b.kennwortFragen));
    b.folgerunde("2. Runde neu anlegen", {}, {"Nächste Runde"});
    // 20: CP (4 × 7,75 + 7,5) / 5 = 7,7; 7,5 + 7,5 + 7,25 + 7,7 = 29,95. Kein Gleichstand mehr: 9 weiter, 20 ist Zehnte.
    soll1[Summen].replace("20=30,000", "20=29,950");
    soll1[Weiter] = "11 12 13 14 15 16 17 18 19";
    soll1[Raus] = "20 21 22 24";
    soll1[Plaetze] = "20=10 21=11 22=12 24=13";
    b.vergleiche({.name = "1. Runde nach der Korrektur", .runde = 0, .soll = soll1, .zeigt = mit(entschieden(), Quelle::Monitor, kAufDemMonitor), .ausnahmen = {kreuzeStattPunkte(soll1[Weiter])}});
    b.pruefeWerte(0, w1, feld1, gericht1, "I 11 TQ, J 14 TS");

    // --- 2. Runde: K für E, 17 zieht zurück, 18 wird disqualifiziert --------------------------------------------------
    const QString gericht2("A B C D F G H I J K");
    b.wechsleWertungsrichter("E", "K", "erkrankt", "");
    b.a()->losKnopf()->click();
    const Wertungsbogen w2{{"B D F H J", "A C G I K"}, // Gruppen getauscht, K auf dem Platz von E
                           {{11, {900, 900, 900, 900}}, {12, {900, 875, 875, 900}}, {13, {875, 875, 875, 875}}, {14, {850, 850, 850, 875}}, {15, {825, 825, 825, 825}},
                            {16, {800, 800, 800, 800}}, {17, {775, 775, 775, 775}}, {18, {750, 750, 750, 750}}, {19, {825, 775, 800, 800}}},
                           {{"J 14 TQ", 725}}};
    b.legeFest(120, w2.gruppen);
    b.stelleAuf();
    b.weiter("2. Runde: zur Wertung");
    b.digi("A", w2);
    const QString folge2 = b.startfolge(1);
    Bild soll2{{Starter, soll1[Weiter]}, {Richter, gericht2}, {Heats, folge2}, {Ausgefallen, ""}};
    b.vergleiche({.name = "2. Runde läuft", .runde = 1, .soll = soll2, .zeigt = mit(laeuft(), Quelle::Webseite, {Starter, Anzahl}), .geheim = kErgebnis});
    b.pruefe(b.digiAuftrag("E").isEmpty() && !b.digiAuftrag("B").isEmpty(), "das Digi von E bekommt keine Runde mehr");
    b.rueckzug(17, "Rückzug vor der Runde");
    soll2[Heats] = ohne(folge2, 17);
    soll2[Ausgefallen] = "17";
    const Ausnahme feedFolge{Quelle::Feed, Heats, folge2, "P3: Die Ergebnisdaten streichen Zurückgezogene und Disqualifizierte nicht aus der Startfolge"};
    b.vergleiche({.name = "2. Runde nach dem Rückzug von 17", .runde = 1, .soll = soll2, .zeigt = mit(laeuft(), Quelle::Webseite, {Starter, Anzahl}), .geheim = kErgebnis,
                  .ausnahmen = {feedFolge, {Quelle::Ablauf, Anzahl, "8", "kein Fehler: Der Kopf nennt, wie viele noch tanzen"}}});
    b.oeffneNeu();
    b.digi("B", w2);
    b.digi("C", w2);
    for (const char *wr : {"D", "F", "G", "H", "I", "J", "K"})
        b.papier(wr, w2);
    b.rueckzug(18, "Disqualifikation", "unerlaubtes Requisit");
    b.pruefeOeffentlich(1);
    // 14: TQ Median 8,50, Fenster ab 7,30: 7,25 fällt weg, 8,5; + 8,5 + 8,5 + 8,75 = 34,25
    // 19: 8,25 + 7,75 + 8 + 8 = 32, gleich mit 16 (4 × 8)
    // 17 ist Letzter der Runde, die es nicht mehr tanzt (Handbook 1.22), dahinter 18, disqualifiziert.
    soll2[Heats] = ohne(soll2[Heats], 18);
    soll2.insert({{Summen, "11=36,000 12=35,500 13=35,000 14=34,250 15=33,000 16=32,000 19=32,000"}, {Weiter, "11 12 13 14 15 16 19"}, {Raus, "17 18"},
                  {Disqualifiziert, "18"}, {Plaetze, "17=8 18=9"}});
    // Ins Finale höchstens 6, mindestens die Hälfte: 5. Platz 6 und 7 gleich: Die Chairperson nimmt alle 7 oder nur 5.
    const QStringList wahl = b.folgerunde("Finale anlegen", "Alle 7 weiter");
    b.pruefe(wahl.size() == 3 && wahl.contains("Nur 5 weiter"), QStringLiteral("Gleichstand vor dem Finale: Die Chairperson wählt (%1)").arg(wahl.join(", ")));
    nichtAngeboten();
    // Ausgeschiedene, Ergebnisliste, Webseite, Feed und WDSF: 17 ist 8., 18 ist 9. Wie mehrere Betroffene einer Runde zu
    // platzieren sind, sagt die WDSF nicht (docs/offene-punkte.md); hier widersprechen sich aber die Ausgaben.
    const QString geteilt("P2: Das Rundenergebnis teilt den letzten Platz zwischen Rückzug und Disqualifikation, das Gesamtergebnis nicht");
    const QList<Ausnahme> offen2{feedFolge, kreuzeStattPunkte(soll2[Weiter]), {Quelle::Runden, Plaetze, "17=8-9 18=8-9", geteilt}, {Quelle::Tablet, Plaetze, "17=8-9 18=8-9", geteilt},
                                 {Quelle::Druck, Plaetze, "17=8-9 18=9", geteilt}};
    b.vergleiche({.name = "2. Runde entschieden", .runde = 1, .soll = soll2, .zeigt = mit(entschieden(), Quelle::Monitor, kAufDemMonitor), .ausnahmen = offen2});
    b.pruefeWerte(1, w2, soll2[Weiter], gericht2, "J 14 TQ");
    b.pruefeOeffentlich();

    // --- Finale ----------------------------------------------------------------------------------------------------
    b.a()->losKnopf()->click();
    const Wertungsbogen w3{{"A C G I K", "B D F H J"},
                           {{11, {900, 925, 925, 950}}, {12, {925, 925, 925, 925}}, {13, {900, 900, 900, 900}}, {14, {875, 900, 875, 900}}, {15, {850, 850, 850, 850}},
                            {16, {825, 825, 825, 825}}, {19, {800, 800, 800, 800}}},
                           {{"I 15 TQ", 875}, {"K 15 TQ", 725}}};
    b.legeFest(100, w3.gruppen);
    b.weiter("Finale: zur Wertung");
    b.digi("A", w3);
    const QString feld3 = soll2[Weiter];
    Bild soll3{{Starter, feld3}, {Richter, gericht2}, {Heats, b.startfolge(2)}, {Ausgefallen, ""}};
    b.vergleiche({.name = "Finale läuft", .runde = 2, .soll = soll3, .zeigt = laeuft(), .geheim = kErgebnis});
    for (const char *wr : {"B", "C"})
        b.digi(wr, w3);
    for (const char *wr : {"D", "F", "G", "H", "I", "J", "K"})
        b.papier(wr, w3);
    b.weiter("Finale auswerten");
    // 11: 9 + 9,25 + 9,25 + 9,5 = 37 und 12: 4 × 9,25 = 37 teilen Platz 1 und 2; eine Stichrunde kennt die WDSF nicht.
    // 15: TQ Median 8,50, Fenster ab 7,50: 7,25 fällt weg, (3 × 8,5 + 8,75) / 4 = 8,5625 → 8,563; + 3 × 8,5 = 34,063
    soll3.insert({{Summen, "11=37,000 12=37,000 13=36,000 14=35,500 15=34,063 16=33,000 19=32,000"}, {Disqualifiziert, ""}, {Plaetze, "11=1-2 12=1-2 13=3 14=4 15=5 16=6 19=7"}});
    const Zeigt finale{{Quelle::Runden, {Starter, Summen, Plaetze}}, {Quelle::Ergebnis, {Summen, Plaetze}}, {Quelle::Druck, {Starter, Heats, Richter, Summen, Plaetze}},
                       {Quelle::Bericht, {Anzahl, Ausgefallen, Disqualifiziert}}, {Quelle::Tablet, {Starter, Anzahl, Heats, Richter, Summen, Plaetze}}, {Quelle::Feed, {Starter, Heats}}};
    b.vergleiche({.name = "Finale ausgewertet", .runde = 2, .soll = soll3, .zeigt = mit(finale, Quelle::Ablauf, {Summen, Plaetze}), .geheim = kErgebnis});
    b.pruefeWerte(2, w3, feld3, gericht2, "K 15 TQ");
    b.pruefeOeffentlich(2);
    b.pruefe(!b.a()->stichrundenKnopf()->isVisibleTo(b.a()), "keine Stichrunde um den geteilten ersten Platz");

    // --- Siegerehrung, Meldung, Abschluss ------------------------------------------------------------------------------
    b.weiter("zum Turnierende");
    const Bild ganz{{Starter, gemeldet}, {Ausgefallen, "23"}, {Disqualifiziert, "18"},
                    {Plaetze, "11=1-2 12=1-2 13=3 14=4 15=5 16=6 17=8 18=9 19=7 20=10 21=11 22=12 24=13"}};
    b.vergleiche({.name = "Siegerehrung steht bevor", .runde = kGesamt, .soll = ganz, .zeigt = {{Quelle::Druck, {Starter, Plaetze, Disqualifiziert}}, {Quelle::Tablet, {Plaetze}}},
                  .oeffentlich = {{Plaetze, "17=8 18=9 20=10 21=11 22=12 24=13"}}});
    b.unterlagen();
    wdsf.meldeOffizielle(f, 0); // K fehlt dort noch
    wdsf.melde(f, 0);
    b.weiter("Turnier abschließen", {"Turnier abschließen"});
    b.vergleiche({.name = "abgeschlossen: 1. Runde", .runde = 0, .soll = soll1, .zeigt = mit(entschieden(), Quelle::Meldung, kBeiDerWdsf),
                  .ausnahmen = beiDerWdsfOhne18(soll1, {Starter, Weiter}) + QList{kreuzeStattPunkte(soll1[Weiter])}});
    b.vergleiche({.name = "abgeschlossen: 2. Runde", .runde = 1, .soll = soll2, .zeigt = mit(entschieden(), Quelle::Meldung, kBeiDerWdsf),
                  .ausnahmen = beiDerWdsfOhne18(soll2, {Starter, Raus, Plaetze}) + offen2});
    b.vergleiche({.name = "abgeschlossen: Finale", .runde = 2, .soll = soll3,
                  .zeigt = mit(mit(mit(finale, Quelle::Feed, {Summen, Plaetze}), Quelle::Webseite, {Summen, Plaetze}), Quelle::Meldung, {Starter, Richter, Plaetze}),
                  .ausnahmen = {{Quelle::Webseite, Summen, "11=37 12=37 13=36 14=35,5 15=34,1 16=33 19=32", "P2: Die Webseite rundet die Punkte des Finales auf eine Stelle"}}});
    b.vergleiche({.name = "abgeschlossen", .runde = kGesamt, .soll = ganz,
                  .zeigt = {{Quelle::Druck, {Starter, Ausgefallen, Plaetze, Disqualifiziert}}, {Quelle::Bericht, {Anzahl}}, {Quelle::Tablet, {Starter, Anzahl, Ausgefallen, Plaetze}},
                            {Quelle::Monitor, {Plaetze}}, {Quelle::Webseite, {Starter, Ausgefallen, Plaetze}}, {Quelle::Feed, {Starter, Ausgefallen, Plaetze}},
                            {Quelle::Meldung, {Starter, Ausgefallen, Disqualifiziert, Plaetze}}},
                  .ausnahmen = beiDerWdsfOhne18(ganz, {Plaetze})});
    // jetzt auch gegen die Wertungen bei der WDSF, die 1. Runde mit der Korrektur
    b.pruefeWerte(0, w1, feld1, gericht1, "I 11 TQ, J 14 TS");
    b.pruefeWerte(1, w2, soll2[Weiter], gericht2, "J 14 TQ");
    b.pruefeWerte(2, w3, feld3, gericht2, "K 15 TQ");
    b.pruefeOeffentlich();
    // P3: Die Vermerke des AJS-Dialogs bleiben im englischen Turnierbericht deutsch, sobald „Paare“ durch „Formationen“ ersetzt ist.
    pruefeEnglisch(b, "World Championship", {"auslosung-gruppen|2|Starting order: Round 2", "ergebnisliste|0|Place", "ajs-ergebnis|3|Result (absolute judging system)"},
                   {"AJS: Gleichstand an der Grenze", "AJS: 10 Formationen kommen weiter", "AJS: 9 Formationen kommen weiter", "AJS: 7 Formationen kommen weiter", "AJS: Formation 17 zieht",
                    "AJS: Formation 18 disqualifiziert"});
}

} // namespace tz
