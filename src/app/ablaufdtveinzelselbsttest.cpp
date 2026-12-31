// Ganzer Turnierablauf DTV-Einzel: Hauptgruppe A Standard mit Vorrunde, Zwischenrunde und Endrunde nach TSO 2027, von der
// ESV (Nachbau) und zurück. Bedienung, Lesen und Vergleichen: ablaufwerkzeugselbsttest.h. Doku: docs/bauen.md.
//
// Alle Sollwerte sind nach dem Regeltext von Hand gerechnet, bevor das Programm lief; der Rechenweg steht daneben. Weicht eine
// Ausgabe ab, zuerst den Rechenweg prüfen und dann das Programm, nie den Sollwert anpassen.
#include "ablaufwerkzeugselbsttest.h"

#include "ablaufseite.h"
#include "hauptfenster.h"

#include <QJsonArray>
#include <QPushButton>

namespace tz {

namespace {
// 15 gemeldete Paare (101–115) und sechs Wertungsrichter, davon fünf (A–E) im Turnier; 116 ist ein Starter ohne Meldung.
void fuelleEsv(ablauf::EsvGegenstelle &esv)
{
    using ablauf::EsvGegenstelle;
    QJsonObject v = EsvAttrappe::vorlageVeranstaltung(), s = EsvAttrappe::vorlageStartliste();
    QJsonObject t = v["turniere"].toArray().first().toObject(); // Hauptgruppe Standard, offenes Turnier
    t["startklasseLiga"] = "A";                                 // alle fünf Tänze
    QJsonArray wr, ids, starter;
    for (int i = 1; i <= 6; ++i) {
        wr.append(EsvGegenstelle::lizenztraeger(20 + i, {QStringLiteral("WR-S-Std")}));
        if (i <= 5)
            ids.append(wr.last().toObject()["id"]);
    }
    t["wertungsrichter"] = ids;
    v["wertungsrichter"] = wr;
    v["turniere"] = QJsonArray{t};
    for (int nr = 101; nr <= 115; ++nr)
        starter.append(EsvGegenstelle::paar(70000 + nr, nr, EsvAttrappe::kTurnierStandard, QStringLiteral("A")));
    s["starter"] = starter;
    QJsonObject nachmelder = s;
    nachmelder["starter"] = QJsonArray{EsvGegenstelle::paar(70116, 116, 0, QStringLiteral("A"))};
    esv.setze(v, s, nachmelder);
}
} // namespace

void ablaufDtvEinzelTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    using namespace ablauf;
    using enum Feld;
    const QList<Feld> ergebnis{Summen, Weiter, Raus, Plaetze}; // vor der Entscheidung nicht öffentlich
    Buehne b(f, pruefe, QStringLiteral("dtv-einzel"));
    EsvGegenstelle esv(b);
    fuelleEsv(esv);
    const QString pfad = esv.lade(f);
    if (pfad.isEmpty())
        return;
    b.oeffne(pfad, 0);

    // --- Check-in: 115 fehlt, 116 meldet nach ---------------------------------------------------------
    const QString gemeldet("101 102 103 104 105 106 107 108 109 110 111 112 113 114 115 116");
    b.vergleiche({.name = "aus der ESV geladen", .runde = kGesamt, .soll = {{Starter, "101 102 103 104 105 106 107 108 109 110 111 112 113 114 115"}},
                  .zeigt = {{Quelle::Druck, {Starter}}, {Quelle::Tablet, {Starter, Anzahl}}, {Quelle::Monitor, {Starter}}, {Quelle::Feed, {Starter}}}});
    b.weiter("Turnier beginnen");
    for (int nr = 101; nr <= 115; ++nr)
        b.anwesend(nr, nr != 115);
    b.nachmeldung("", "", "", "70116");
    b.vergleiche({.name = "Check-in", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "115"}}, .zeigt = zeigt(Stand::Meldungen), .geheim = {Plaetze}});

    // --- Vorrunde ------------------------------------------------------------------------------------------
    // 15 Paare: 12 Kreuze je Wertungsrichter und Tanz (F I 6.5.1: 13 bis 24 Paare).
    const QString feld1("101-114 116"), starter1("101 102 103 104 105 106 107 108 109 110 111 112 113 114 116");
    b.weiter("Vorrunde anlegen");
    b.a()->losKnopf()->click();
    b.vergleiche({.name = "Vorrunde ausgelost", .runde = 0, .soll = {{Starter, starter1}, {Richter, "A B C D E"}, {Ausgefallen, ""}}, .zeigt = zeigt(Stand::Ausgelost), .geheim = ergebnis});
    b.weiter("Vorrunde: zur Wertung");
    b.klick(b.fenster(), "Digis einrichten");
    b.klick(b.fenster(), "PINs freigeben");
    // Auf den Zetteln hier: die drei Paare ohne Kreuz in LW, TG, WW, SF, QS. A, B, C werten auf dem Digi, D und E auf Papier.
    b.digi("A", kreuzeOhne(feld1, {"109 111 116", "109 112 116", "109 111 116", "109 112 116", "109 112 116"}));
    // 109 verletzt sich und tanzt ab dem Wiener Walzer nicht mehr: ab da kein Kreuz, die Kreuze davor zählen.
    b.ausfall(109, 2, "Verletzung", "umgeknickt");
    b.digi("B", kreuzeOhne(feld1, {"109 112 116", "109 111 116", "109 112 116", "109 111 116", "109 111 116"}));
    b.digi("C", kreuzeOhne(feld1, {"110 111 116", "112 113 116", "109 111 116", "109 112 116", "106 109 116"}));
    b.papier("D", kreuzeOhne(feld1, {"110 112 116", "111 114 116", "109 112 114", "109 111 113", "105 109 116"}));
    b.papier("E", kreuzeOhne(feld1, {"107 111 116", "112 113 116", "108 109 110", "104 107 109", "108 109 110"}));
    // Summe = 25 Zettelfelder minus fehlende Kreuze: 104 1× (E), 105 1× (D), 106 1× (C), 107 2× (E), 108 2× (E), 109 19×,
    // 110 4× (C D E E), 111 10× (A2 B3 C2 D2 E1), 112 10× (A3 B2 C2 D2 E1), 113 3× (C D E), 114 2× (D), 116 20×.
    // Probe: 25 Zettelfelder × 12 Kreuze = 300 = 3·25 + 3·24 + 3·23 + 22 + 21 + 15 + 15 + 6 + 5.
    const QString summen1("101=25 102=25 103=25 104=24 105=24 106=24 107=23 108=23 109=6 110=21 111=15 112=15 113=22 114=23 116=5");
    b.vergleiche({.name = "Vorrunde gewertet", .runde = 0, .soll = {{Starter, starter1}, {Summen, summen1}, {Ausgefallen, "109"}, {Richter, "A B C D E"}},
                  .zeigt = zeigt(Stand::Gewertet), .geheim = ergebnis});
    b.weiter("Vorrunde auswerten");
    // 12 sollen weiter, 111 und 112 teilen Platz 12–13: beide weiter, also 13 (F I 6.5.4.3). 109 ist 14., 116 ist 15.
    const Bild soll1{{Starter, starter1}, {Summen, summen1}, {Richter, "A B C D E"}, {Weiter, "101 102 103 104 105 106 107 108 110 111 112 113 114"},
                     {Raus, "109 116"}, {Ausgefallen, "109"}, {Disqualifiziert, ""}, {Plaetze, "109=14 116=15"}};
    b.vergleiche({.name = "Vorrunde ausgewertet", .runde = 0, .soll = soll1, .zeigt = zeigt(Stand::Ausgewertet), .geheim = ergebnis});
    b.weiter("Zwischenrunde anlegen");
    b.vergleiche({.name = "Vorrunde entschieden", .runde = 0, .soll = soll1, .zeigt = zeigt(Stand::Entschieden)});
    b.vergleiche({.name = "nach der Vorrunde im Ganzen", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "115"}, {Plaetze, "109=14 116=15"}, {Disqualifiziert, ""}},
                  .zeigt = {{Quelle::Webseite, {Plaetze}}, {Quelle::Feed, {Plaetze}}}});
    b.a()->losKnopf()->click();
    b.vergleiche({.name = "Zwischenrunde mit 13 Paaren", .runde = 1, .soll = {{Starter, soll1[Weiter]}, {Richter, "A B C D E"}}, .zeigt = zeigt(Stand::Ausgelost), .geheim = ergebnis});

    // --- Korrektur nach angelegter Zwischenrunde: Zettel D im Wiener Walzer, das Kreuz gehört 112 statt 111 -----------
    b.a()->zurueck();
    b.a()->zurueck();
    b.papier("D", kreuzeOhne(feld1, {"110 112 116", "111 114 116", "109 111 114", "109 111 113", "105 109 116"}));
    b.weiter("Vorrunde neu auswerten");
    b.weiter("Zwischenrunde neu anlegen", {"Nächste Runde"});
    // 111 hat 14, 112 hat 16 Kreuze: kein Gleichstand mehr, 12 weiter, 111 ist 13.
    b.vergleiche({.name = "Vorrunde korrigiert", .runde = 0,
                  .soll = {{Starter, starter1}, {Richter, "A B C D E"}, {Weiter, "101 102 103 104 105 106 107 108 110 112 113 114"}, {Raus, "109 111 116"},
                           {Summen, "101=25 102=25 103=25 104=24 105=24 106=24 107=23 108=23 109=6 110=21 111=14 112=16 113=22 114=23 116=5"},
                           {Ausgefallen, "109"}, {Disqualifiziert, ""}, {Plaetze, "109=14 111=13 116=15"}},
                  .zeigt = zeigt(Stand::Entschieden)});

    // --- Zwischenrunde: 12 Paare, 6 Kreuze -----------------------------------------------------------------
    const QString starter2("101 102 103 104 105 106 107 108 110 112 113 114");
    b.a()->losKnopf()->click();
    // E erkrankt, F übernimmt ab dieser Runde (D 8.2). Ohne Chairperson gehört dazu, wer entschieden hat (D 6.2).
    b.wechsleWertungsrichter("E", "F", "erkrankt", "Turnierleitung und Beisitz");
    b.weiter("Zwischenrunde: zur Wertung");
    // Ab hier stehen auf den Zetteln die Paare mit Kreuz.
    b.digi("A", kreuze({"101 103 106 107 108 110", "101 102 105 107 108 110", "101 102 103 104 105 106", "101 102 103 104 105 110", "102 103 104 106 108 113"}));
    b.vergleiche({.name = "Zwischenrunde mit 12 Paaren und neuem Gericht", .runde = 1, .soll = {{Starter, starter2}, {Richter, "A B C D F"}, {Ausgefallen, ""}},
                  .zeigt = zeigt(Stand::Gewertet), .geheim = ergebnis});
    b.oeffneNeu(); // mitten in der Wertung
    b.digi("B", kreuze({"101 102 103 104 106 108", "101 102 103 104 106 107", "101 104 105 107 110 112", "101 102 105 107 112 114", "101 102 103 108 112 113"}));
    b.papier("C", kreuze({"101 102 103 104 105 107", "101 102 103 105 107 113", "101 102 103 104 105 108", "101 102 103 104 106 107", "101 102 103 104 105 106"}));
    b.papier("D", kreuze({"101 102 103 105 108 112", "101 102 105 108 110 112", "101 102 103 104 106 107", "101 102 103 104 105 106", "101 102 103 104 105 107"}));
    b.digi("F", kreuze({"101 102 103 104 105 106", "101 102 103 104 105 108", "101 102 104 110 113 114", "103 104 106 107 113 114", "101 102 103 104 105 110"}));
    b.ausfall(110, -1, "Disqualifikation", "Kleidung"); // nach der Runde: Die Kreuze bleiben stehen
    b.weiter("Zwischenrunde auswerten");
    // Je Tanz (LW TG WW SF QS) gezählt: 101 5 5 5 4 4, 102 4 5 4 4 5, 103 5 3 3 4 5, 104 3 2 5 4 4, 105 3 4 3 3 3, 106 3 1 2 3 2,
    // 107 2 3 2 3 1, 108 3 3 1 0 2, 110 1 2 2 1 1, 112 1 1 1 1 1, 113 0 1 1 1 2, 114 0 0 1 2 0. Probe: 25 × 6 = 150.
    // 6 sollen weiter, 106 und 107 teilen Platz 6–7: beide, 7 Paare sind als Endrunde zulässig (F I 6.5.4.4).
    // 108 ist 8. Die 7 Kreuze von 110 ergäben Platz 9; disqualifiziert heißt ohne Platz, und der 9. bleibt frei (C 19.1).
    // 112 und 113 teilen deshalb 10–11, 114 ist 12.
    const Bild soll2{{Starter, starter2}, {Richter, "A B C D F"}, {Weiter, "101 102 103 104 105 106 107"}, {Raus, "108 110 112 113 114"},
                     {Summen, "101=23 102=22 103=20 104=18 105=16 106=11 107=11 108=9 110=7 112=5 113=5 114=3"},
                     {Ausgefallen, ""}, {Disqualifiziert, "110"}, {Plaetze, "108=8 112=10-11 113=10-11 114=12"}};
    b.vergleiche({.name = "Zwischenrunde ausgewertet", .runde = 1, .soll = soll2, .zeigt = zeigt(Stand::Ausgewertet), .geheim = ergebnis + QList{Disqualifiziert}});
    b.weiter("Endrunde anlegen");
    b.vergleiche({.name = "Zwischenrunde entschieden", .runde = 1, .soll = soll2, .zeigt = zeigt(Stand::Entschieden)});

    // --- Endrunde --------------------------------------------------------------------------------------------
    const QString feld3("101-107"), starter3("101 102 103 104 105 106 107");
    b.vergleiche({.name = "Endrunde angelegt", .runde = 2, .soll = {{Starter, starter3}, {Richter, "A B C D F"}, {Ausgefallen, ""}},
                  .zeigt = {{Quelle::Ablauf, {Anzahl}}, {Quelle::Druck, {Starter, Richter}}, {Quelle::Bericht, {Anzahl}}, {Quelle::Tablet, {Starter, Anzahl}}, {Quelle::Feed, {Starter}}},
                  .geheim = ergebnis});
    b.weiter("Endrunde: zur Wertung");
    // Plätze der Paare 101 bis 107 in LW, TG, WW, SF, QS. 107 gibt vor dem Quickstep auf und bekommt dort von allen den letzten Platz (F I 6.7.5).
    b.digi("A", plaetze(feld3, {"1234567", "2143657", "1234567", "1234567", "2134657"}));
    b.ausfall(107, 4, "Aufgabe", "");
    b.digi("B", plaetze(feld3, {"1234567", "2143657", "1324576", "1234567", "2134657"}));
    b.digi("C", plaetze(feld3, {"1234567", "2143657", "2134657", "1234567", "2134657"}));
    b.papier("D", plaetze(feld3, {"2143657", "1234567", "2134657", "2143657", "124356-"}));
    b.digi("F", plaetze(feld3, {"2143657", "1234567", "3214765", "2143657", "1243567"}));
    b.weiter("Endrunde auswerten");
    // Skating, Mehrheit 3 von 5 (Anhang 2). LW, SF: 1 2 3 4 5 6 7. TG: 2 1 4 3 6 5 7. QS: 2 1 3 4 6 5 7.
    // WW: 101 hat 1 1 2 2 3, 102 hat 2 3 1 1 2: je zwei Einsen, je vier „2 und besser“ mit Summe 6, je Summe 9: beide 1,5.
    //     103 (3 2 3 3 1) hat fünf „3 und besser“: 3. 104 hat fünfmal die 4: 4. 105 (5 5 6 6 7) und 106 (6 7 5 5 6): je zwei Fünfen, je vier
    //     „6 und besser“ mit Summe 22, je Summe 29: beide 5,5. 107: 7.
    // Summen: 101 1+2+1,5+1+2, 102 2+1+1,5+2+1, 103 3+4+3+3+3, 104 4+3+4+4+4, 105 5+6+5,5+5+6, 106 6+5+5,5+6+5, 107 5·7. Probe: 5 × 28 = 140.
    // Regel 10: 101 und 102 haben je zwei erste Plätze (Summe 2), 105 und 106 je zwei fünfte (Summe 10). Regel 11, alle 25 Wertungen als ein Tanz:
    // 101 und 102 je 12 Einsen, 24-mal „2 und besser“ mit Summe 36, Summe 39; 105 und 106 je 12 Fünfen, 24-mal „6 und besser“ mit Summe 132, Summe 139.
    // Beide Paare bleiben geteilt; nur um Platz 1 gibt es eine Stichrunde.
    const QString summen3("101=7,5 102=7,5 103=16 104=19 105=27,5 106=27,5 107=35");
    Bild soll3{{Starter, starter3}, {Richter, "A B C D F"}, {Summen, summen3}, {Ausgefallen, "107"}, {Disqualifiziert, ""},
               {Plaetze, "101=1-2 102=1-2 103=3 104=4 105=5-6 106=5-6 107=7"}};
    b.vergleiche({.name = "Endrunde ausgewertet", .runde = 2, .soll = soll3, .zeigt = zeigt(Stand::Endrunde), .geheim = ergebnis});
    // Stichrunde in allen Tänzen: 102 gewinnt LW, WW und QS mit 3:2, 101 den TG und SF. Summen 7 und 8, 102 ist Erster.
    const Zettel abc = plaetze("101-102", {"12", "12", "21", "12", "21"}), df = plaetze("101-102", {"21", "21", "12", "21", "12"});
    b.stichrunde({abc, abc, plaetze("101-102", {"21", "12", "21", "12", "21"}), df, df});
    soll3[Plaetze] = "101=2 102=1 103=3 104=4 105=5-6 106=5-6 107=7";
    b.vergleiche({.name = "Stichrunde", .runde = 2, .soll = soll3, .zeigt = zeigt(Stand::Endrunde), .geheim = ergebnis});

    // --- Siegerehrung, Abschluss, Meldung ----------------------------------------------------------------------
    b.weiter("zum Turnierende");
    const Bild ganz{{Starter, gemeldet}, {Ausgefallen, "115"}, {Disqualifiziert, "110"},
                    {Plaetze, "101=2 102=1 103=3 104=4 105=5-6 106=5-6 107=7 108=8 109=14 111=13 112=10-11 113=10-11 114=12 116=15"}};
    b.vergleiche({.name = "Siegerehrung steht bevor", .runde = kGesamt, .soll = ganz, .zeigt = {{Quelle::Druck, {Plaetze, Disqualifiziert}}, {Quelle::Tablet, {Plaetze}}},
                  .oeffentlich = {{Plaetze, "108=8 109=14 111=13 112=10-11 113=10-11 114=12 116=15"}}});
    b.unterlagen();
    esv.melde(f, 0, {"Startnummer 110"});
    b.weiter("Turnier abschließen", {"Turnier abschließen"});
    b.vergleiche({.name = "abgeschlossen: Vorrunde", .runde = 0,
                  .soll = {{Weiter, starter2}, {Raus, "109 111 116"}, {Ausgefallen, "109"}, {Plaetze, "109=14 111=13 116=15"}},
                  .zeigt = ohneMonitor(zeigt(Stand::Entschieden))});
    b.vergleiche({.name = "abgeschlossen: Zwischenrunde", .runde = 1, .soll = soll2, .zeigt = ohneMonitor(zeigt(Stand::Entschieden))});
    b.vergleiche({.name = "abgeschlossen: Endrunde", .runde = 2, .soll = soll3, .zeigt = zeigt(Stand::EndrundeFertig)});
    auto alle = zeigt(Stand::Endstand);
    alle[Quelle::Meldung] = {Starter, Ausgefallen, Disqualifiziert, Plaetze};
    b.vergleiche({.name = "abgeschlossen", .runde = kGesamt, .soll = ganz, .zeigt = alle,
                  .ausnahmen = {{Quelle::Meldung, Plaetze, "101=2 102=1 103=3 104=4 105=5-6 106=5-6 107=7 108=8 109=14 110=12 111=13 112=10-11 113=10-11 114=12 116=15",
                                 "Die ESV verlangt auch für Disqualifizierte einen Platz, welchen, ist offen (docs/offene-punkte.md, „Platz bei Disqualifikation“)"}}});
}

} // namespace tz
