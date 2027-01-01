// Ganzer Turnierablauf WDSF-Einzel nach WDSF Competition Rules 2027, von der WDSF (Nachbau) und zurück. Bedienung, Lesen und
// Vergleichen: ablaufwerkzeugselbsttest.h, ablaufwdsfwerkzeugselbsttest.h. Doku: docs/bauen.md.
//   1. WDSF Open Adult Standard: Kreuze und Skating, mit allen Störungen.
//   2. WDSF World Open Adult Latin: Kreuze, dann absolute Wertung (AJS 24) in Halbfinale und Finale.
//
// Eine Redance (Hoffnungsrunde) gibt es bei der WDSF seit 2026 nicht mehr (regelwerk/wdsf-2027.json, `redance`), eine
// Stichrunde ebenso wenig: Trennt Regel 11 nicht, bleibt der Platz geteilt.
//
// Alle Sollwerte sind nach dem Regeltext von Hand gerechnet, bevor das Programm lief; der Rechenweg steht daneben. Weicht eine
// Ausgabe ab, zuerst den Rechenweg prüfen und dann das Programm, nie den Sollwert anpassen.
#include "ablaufwdsfwerkzeugselbsttest.h"

#include "ablaufseite.h"
#include "ajsdialog.h"
#include "chairfreigabe.h"
#include "hauptfenster.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QPushButton>

#include <algorithm>
#include <utility>

namespace tz {

namespace {
using namespace ablauf;
using enum Feld;

constexpr int kOpen = 1000, kWorldOpen = 1001; // Wettbewerbe bei der WDSF; das Programm ordnet sie in dieser Folge
const QList<Feld> kErgebnis{Summen, Weiter, Raus, Plaetze}; // vor der Entscheidung nicht öffentlich

// Open: 15 Paare (101–115), A–E. World Open: 14 Paare (201–214), A–H. F ist im Open nicht gemeldet.
void fuelle(WdsfGegenstelle &wdsf)
{
    wdsf.wettbewerb(kOpen, {{"type", "OPEN"}, {"discipline", "Standard"}, {"age", "Adult"}, {"name", "WDSF Open Standard Adult"}});
    wdsf.wettbewerb(kWorldOpen, {{"type", "WORLD OPEN"}, {"discipline", "Latin"}, {"age", "Adult"}, {"name", "WDSF World Open Latin Adult"}});
    for (const char *x : {"", "A", "B", "C", "D", "E"}) // leer: die Chairperson
        wdsf.offizieller(kOpen, x);
    for (const char *x : {"", "A", "B", "C", "D", "E", "F", "G", "H"})
        wdsf.offizieller(kWorldOpen, x);
    for (int nr = 101; nr <= 115; ++nr)
        wdsf.paar(kOpen, nr);
    for (int nr = 201; nr <= 214; ++nr)
        wdsf.paar(kWorldOpen, nr);
}

// „101=1 110=2“ oder „101 110“ ohne die Nummer
QString ohne(const QString &text, int nr)
{
    QStringList l;
    for (const QString &x : text.split(u' ', Qt::SkipEmptyParts))
        if (x.section(u'=', 0, 0).toInt() != nr)
            l << x;
    return l.join(u' ');
}
// Was bei der WDSF von einem disqualifizierten Paar fehlt: Mit dem Status Disqualified verwirft sie Rang und Runden.
QList<Ausnahme> beiDerWdsfOhne(int nr, const Bild &soll, const QList<Feld> &felder)
{
    QList<Ausnahme> l;
    for (Feld f : felder)
        l << Ausnahme{Quelle::Meldung, f, ohne(soll[f], nr), QStringLiteral("Disqualified: die WDSF führt weder Platz noch Wertungen (docs/schnittstelle-wdsf.md)")};
    return l;
}
QMap<Quelle, QList<Feld>> mitMeldung(QMap<Quelle, QList<Feld>> z, const QList<Feld> &felder)
{
    z[Quelle::Meldung] = felder;
    return z;
}

void open(Hauptfenster &f, Buehne &b, WdsfGegenstelle &wdsf, const QString &pfad)
{
    b.oeffne(pfad, 0);

    // --- Check-in: 115 fehlt, 116 meldet nach ---------------------------------------------------------
    const QString gemeldet("101 102 103 104 105 106 107 108 109 110 111 112 113 114 115 116");
    b.vergleiche({.name = "Open aus der WDSF geladen", .runde = kGesamt, .soll = {{Starter, ohne(gemeldet, 116)}},
                  .zeigt = {{Quelle::Druck, {Starter}}, {Quelle::Tablet, {Starter, Anzahl}}, {Quelle::Monitor, {Starter}}, {Quelle::Feed, {Starter}}}});
    // Die Chairperson setzt ihr Kennwort: Ohne sie ändert bei der WDSF niemand eine abgegebene Wertung.
    wdsf.menue(f, 0, "Kennwort der Chairperson", [](QWidget *d) {
        for (QLineEdit *l : d->findChildren<QLineEdit *>())
            l->setText("walzer-2027");
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        return true;
    });
    b.weiter("Turnier beginnen");
    b.pruefe(wdsf.setzeStatus(kOpen, "InProgress") == 0, "WDSF: Wettbewerb läuft");
    for (int nr = 101; nr <= 115; ++nr)
        b.anwesend(nr, nr != 115);
    // Nachmelden heißt bei der WDSF: dort melden, dann die Startliste neu holen. Nur so hat das Paar eine Kennung zum Hochladen.
    wdsf.paar(kOpen, 116);
    wdsf.uebernimm(f, 0, false, true);
    b.anwesend(116, true);
    b.vergleiche({.name = "Check-in", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "115"}}, .zeigt = zeigt(Stand::Meldungen), .geheim = {Plaetze}});

    // --- Vorrunde ------------------------------------------------------------------------------------------
    // 15 Paare: 12 Kreuze je Wertungsrichter und Tanz (Rundenplan Open, 13 bis 24 Paare: 12, 6).
    const QString feld1("101-114 116"), starter1("101 102 103 104 105 106 107 108 109 110 111 112 113 114 116");
    b.weiter("Vorrunde anlegen");
    b.a()->losKnopf()->click();
    b.vergleiche({.name = "Vorrunde ausgelost", .runde = 0, .soll = {{Starter, starter1}, {Richter, "A B C D E"}, {Ausgefallen, ""}}, .zeigt = zeigt(Stand::Ausgelost), .geheim = kErgebnis});
    b.weiter("Vorrunde: zur Wertung");
    b.klick(b.fenster(), "Digis einrichten");
    b.klick(b.fenster(), "PINs freigeben");
    // Auf den Zetteln hier: die drei Paare ohne Kreuz in LW, TG, WW, SF, QS. A, B, C werten auf dem Digi, D und E auf Papier.
    b.digi("A", kreuzeOhne(feld1, {"109 111 116", "109 112 116", "109 111 116", "109 112 116", "111 112 116"}));
    // 109 verletzt sich und tanzt ab dem Wiener Walzer nicht mehr: Die Kreuze davor zählen (Chairperson's Handbook 1.22).
    b.ausfall(109, 2, "Verletzung", "umgeknickt");
    // Rückmeldung aus der Praxis: A hat im Quickstep 109 angekreuzt, das dort nicht getanzt hat. Die Chairperson lässt A nach dem
    // Absenden ein anderes Paar nennen: 111. Damit fehlt auf Zettel A im QS das Kreuz bei 109, 112 und 116.
    int gefragt = 0;
    QString angeordnet;
    b.imDialog([&] { b.klick(b.a(), "Kreuze umsetzen"); }, [&](QWidget *w) {
        if (auto *k = qobject_cast<QInputDialog *>(w)) {
            ++gefragt;
            k->setTextValue("walzer-2027");
            k->accept();
            return true;
        }
        const auto wahl = w->findChildren<QComboBox *>();
        auto *ok = w->findChild<QDialogButtonBox *>() ? w->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok) : nullptr;
        if (w->objectName() != "kreuzeUmsetzenDialog" || wahl.size() != 1 || !ok)
            return false;
        b.pruefe(!ok->isEnabled() && wahl[0]->findData(112) > 0 && wahl[0]->findData(110) < 0, "Kreuze umsetzen: zur Wahl stehen nur Paare ohne Kreuz");
        auto *von = w->findChild<QLineEdit *>("umsetzenVon");
        if (von->text().isEmpty())
            von->setText("Chair Testperson");
        angeordnet = von->text();
        wahl[0]->setCurrentIndex(wahl[0]->findData(111));
        ok->click();
        return true;
    });
    sperreChairFreigaben(); // die nächste Änderung fragt wieder
    const auto &vermerke = b.t().ablauf.vermerke;
    b.pruefe(gefragt == 1 && std::ranges::any_of(vermerke, [&](const auto &x) {
                 const QString s = QString::fromStdString(x.text);
                 return s.contains("Nr. 109 → Nr. 111") && s.contains(angeordnet);
             }), "Kreuz nach dem Absenden umgesetzt: einmal das Kennwort der Chairperson, im Turnierbericht mit altem und neuem Paar");
    const auto protokoll = f.server().digi().protokoll();
    b.pruefe(std::ranges::any_of(protokoll, [&](const QJsonObject &o) {
                 return o["art"].toString() == "handaenderung" && o["aenderungen"].toArray().size() == 2 && o["begruendung"].toString().contains(angeordnet);
             }), "Kreuz nach dem Absenden umgesetzt: steht mit Anlass im Protokoll der digitalen Wertung");
    b.digi("B", kreuzeOhne(feld1, {"109 112 116", "109 111 116", "109 112 116", "109 111 116", "109 111 116"}));
    b.digi("C", kreuzeOhne(feld1, {"110 111 116", "112 113 116", "109 111 116", "109 112 116", "106 109 116"}));
    b.papier("D", kreuzeOhne(feld1, {"110 112 116", "111 114 116", "109 112 114", "109 111 113", "105 109 116"}));
    const QString digiE = b.digiSitzung("E"); // liegt bereit, gewertet wird auf Papier
    b.papier("E", kreuzeOhne(feld1, {"107 111 116", "112 113 116", "108 109 110", "104 107 109", "108 109 110"}));
    // Summe = 25 Zettelfelder minus fehlende Kreuze: 104 1× (E), 105 1× (D), 106 1× (C), 107 2× (E), 108 2× (E), 109 19×,
    // 110 4× (C D E E), 111 10× (A2 B3 C2 D2 E1), 112 10× (A3 B2 C2 D2 E1), 113 3× (C D E), 114 2× (D), 116 20×.
    // Probe: 25 Zettelfelder × 12 Kreuze = 300 = 3·25 + 3·24 + 3·23 + 22 + 21 + 15 + 15 + 6 + 5.
    const QString summen1("101=25 102=25 103=25 104=24 105=24 106=24 107=23 108=23 109=6 110=21 111=15 112=15 113=22 114=23 116=5");
    b.vergleiche({.name = "Vorrunde gewertet", .runde = 0, .soll = {{Starter, starter1}, {Summen, summen1}, {Ausgefallen, "109"}, {Richter, "A B C D E"}},
                  .zeigt = zeigt(Stand::Gewertet), .geheim = kErgebnis});
    b.weiter("Vorrunde auswerten");
    // 12 sollen weiter, 111 und 112 teilen Platz 12–13: alle Gleichplatzierten kommen weiter, also 13 (Rules E.8.1.2).
    const Bild soll1{{Starter, starter1}, {Summen, summen1}, {Richter, "A B C D E"}, {Weiter, "101 102 103 104 105 106 107 108 110 111 112 113 114"},
                     {Raus, "109 116"}, {Ausgefallen, "109"}, {Disqualifiziert, ""}, {Plaetze, "109=14 116=15"}};
    b.vergleiche({.name = "Vorrunde ausgewertet", .runde = 0, .soll = soll1, .zeigt = zeigt(Stand::Ausgewertet), .geheim = kErgebnis});
    b.weiter("Halbfinale anlegen");
    wdsf.melde(f, 0); // Zwischenstand: Die WDSF zeigt Ergebnisse während des Turniers.
    const QList<Feld> gemeldetJeRunde{Starter, Richter, Summen, Plaetze};
    b.vergleiche({.name = "Vorrunde entschieden", .runde = 0, .soll = soll1, .zeigt = mitMeldung(zeigt(Stand::Entschieden), gemeldetJeRunde)});
    b.vergleiche({.name = "nach der Vorrunde im Ganzen", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "115"}, {Plaetze, "109=14 116=15"}, {Disqualifiziert, ""}},
                  .zeigt = {{Quelle::Webseite, {Plaetze}}, {Quelle::Feed, {Plaetze}}, {Quelle::Meldung, {Starter, Ausgefallen, Disqualifiziert, Plaetze}}}});
    b.a()->losKnopf()->click();
    b.vergleiche({.name = "Halbfinale mit 13 Paaren", .runde = 1, .soll = {{Starter, soll1[Weiter]}, {Richter, "A B C D E"}}, .zeigt = zeigt(Stand::Ausgelost), .geheim = kErgebnis});
    b.pruefe(wdsf.setzeStatus(kOpen, "Processing") == 3012, "WDSF: noch nicht alle platziert, der Wettbewerb lässt sich nicht abrechnen");

    // --- Korrektur nach angelegtem Halbfinale: Digi-Zettel A im Tango, das Kreuz gehört 112 statt 111 -----------------
    b.a()->zurueck();
    b.a()->zurueck();
    int kennwort = 0;
    b.imDialog([&] { b.papier("A", kreuzeOhne(feld1, {"109 111 116", "109 111 116", "109 111 116", "109 112 116", "109 112 116"})); }, [&](QWidget *w) {
        auto *d = qobject_cast<QInputDialog *>(w);
        if (!d)
            return false;
        ++kennwort;
        d->setTextValue("walzer-2027");
        d->accept();
        return true;
    });
    b.pruefe(kennwort == 1, QStringLiteral("abgegebene Wertung öffnet nur die Chairperson (%1-mal gefragt)").arg(kennwort));
    b.weiter("Vorrunde neu auswerten");
    b.weiter("Halbfinale neu anlegen", {"Nächste Runde"});
    wdsf.melde(f, 0);
    // 111 hat 14, 112 hat 16 Kreuze: kein Gleichstand mehr, 12 weiter, 111 ist 13.
    Bild korrigiert{{Starter, starter1}, {Richter, "A B C D E"}, {Weiter, "101 102 103 104 105 106 107 108 110 112 113 114"}, {Raus, "109 111 116"},
                    {Summen, "101=25 102=25 103=25 104=24 105=24 106=24 107=23 108=23 109=6 110=21 111=14 112=16 113=22 114=23 116=5"},
                    {Ausgefallen, "109"}, {Disqualifiziert, ""}, {Plaetze, "109=14 111=13 116=15"}};
    b.vergleiche({.name = "Vorrunde korrigiert", .runde = 0, .soll = korrigiert, .zeigt = mitMeldung(zeigt(Stand::Entschieden), gemeldetJeRunde)});
    b.meldung.clear(); // ab hier überholt, die nächste folgt am Ende

    // --- Halbfinale: 12 Paare, 6 Kreuze -----------------------------------------------------------------------
    const QString starter2("101 102 103 104 105 106 107 108 110 112 113 114");
    b.a()->losKnopf()->click();
    // E erkrankt, F übernimmt ab dieser Runde; das entscheidet die Chairperson (Rules C.2.7).
    b.wechsleWertungsrichter("E", "F", "erkrankt", "");
    b.weiter("Halbfinale: zur Wertung");
    // Ab hier stehen auf den Zetteln die Paare mit Kreuz.
    b.digi("A", kreuze({"101 103 106 107 108 110", "101 102 105 107 108 110", "101 102 103 104 105 106", "101 102 103 104 105 110", "102 103 104 106 108 113"}));
    b.vergleiche({.name = "Halbfinale mit 12 Paaren und neuem Gericht", .runde = 1, .soll = {{Starter, starter2}, {Richter, "A B C D F"}, {Ausgefallen, ""}},
                  .zeigt = zeigt(Stand::Gewertet), .geheim = kErgebnis});
    b.pruefe(b.http("GET", "/api/digi/v1/auftrag", {}, digiE)["runden"].toArray().isEmpty(), "das Digi des ersetzten Wertungsrichters E bekommt die Runde nicht");
    b.oeffneNeu(); // mitten in der Wertung
    b.digi("B", kreuze({"101 102 103 104 106 108", "101 102 103 104 106 107", "101 104 105 107 110 112", "101 102 105 107 112 114", "101 102 103 108 112 113"}));
    b.papier("C", kreuze({"101 102 103 104 105 107", "101 102 103 105 107 113", "101 102 103 104 105 108", "101 102 103 104 106 107", "101 102 103 104 105 106"}));
    b.papier("D", kreuze({"101 102 103 105 108 112", "101 102 105 108 110 112", "101 102 103 104 106 107", "101 102 103 104 105 106", "101 102 103 104 105 107"}));
    b.digi("F", kreuze({"101 102 103 104 105 106", "101 102 103 104 105 108", "101 102 104 110 113 114", "103 104 106 107 113 114", "101 102 103 104 105 110"}));
    b.ausfall(110, -1, "Disqualifikation", "Kleidung"); // nach der Runde: Die Kreuze bleiben stehen
    b.weiter("Halbfinale auswerten");
    // Je Tanz (LW TG WW SF QS) gezählt: 101 5 5 5 4 4, 102 4 5 4 4 5, 103 5 3 3 4 5, 104 3 2 5 4 4, 105 3 4 3 3 3, 106 3 1 2 3 2,
    // 107 2 3 2 3 1, 108 3 3 1 0 2, 110 1 2 2 1 1, 112 1 1 1 1 1, 113 0 1 1 1 2, 114 0 0 1 2 0. Probe: 25 × 6 = 150.
    // 6 sollen ins Finale, 106 und 107 teilen Platz 6–7. Vor dem Finale entscheidet die Chairperson: 5 oder 7 (Rules E.8.1.2).
    QStringList wahl;
    for (int i = 0; i < b.a()->schnittWahl()->count(); ++i)
        wahl << b.a()->schnittWahl()->itemData(i).toString();
    b.pruefe(wahl == QStringList{"5", "7"}, QStringLiteral("Gleichstand am Finalschnitt: zur Wahl stehen %1 Paare").arg(wahl.join(" oder ")));
    b.a()->schnittWahl()->setCurrentIndex(b.a()->schnittWahl()->findData(5));
    emit b.a()->schnittWahl()->activated(b.a()->schnittWahl()->currentIndex());
    b.a()->begruendung()->setText("Enge");
    emit b.a()->begruendung()->textEdited("Enge");
    // 106 und 107 bleiben 6–7, 108 ist 8. Der disqualifizierte 110 bekommt den letzten Platz der Runde, den 12. (Handbook 1.2,
    // 1.11; docs/offene-punkte.md, Frage 1); die Paare dahinter schließen auf: 112 und 113 teilen 9–10, 114 ist 11.
    const Bild soll2{{Starter, starter2}, {Richter, "A B C D F"}, {Weiter, "101 102 103 104 105"}, {Raus, "106 107 108 110 112 113 114"},
                     {Summen, "101=23 102=22 103=20 104=18 105=16 106=11 107=11 108=9 110=7 112=5 113=5 114=3"},
                     {Ausgefallen, ""}, {Disqualifiziert, "110"}, {Plaetze, "106=6-7 107=6-7 108=8 110=12 112=9-10 113=9-10 114=11"}};
    // OP-3: Der Reiter „Runden“ zeigt den Schnitt der Chairperson; den Disqualifizierten nennt er ohne Platz (R2-AG-5).
    const QList<Ausnahme> reiter{{Quelle::Runden, Plaetze, ohne(soll2[Plaetze], 110), "110 steht dort als „disq.“"}};
    const Ausnahme qualifikation{Quelle::Ablauf, Plaetze, ohne(soll2[Plaetze], 110), "R2-AG-5"};
    // Aushang und Tablet nennen den 12. Platz, aber nicht, dass 110 disqualifiziert ist (R2-AG-5).
    const QList<Ausnahme> ohneD{{Quelle::Tablet, Disqualifiziert, "", "R2-AG-5"}};
    b.vergleiche({.name = "Halbfinale ausgewertet", .runde = 1, .soll = soll2, .zeigt = zeigt(Stand::Ausgewertet), .geheim = kErgebnis + QList{Disqualifiziert},
                  .ausnahmen = reiter + QList{qualifikation}});
    b.weiter("Endrunde anlegen");
    b.vergleiche({.name = "Halbfinale entschieden", .runde = 1, .soll = soll2, .zeigt = zeigt(Stand::Entschieden), .ausnahmen = reiter + ohneD});

    // --- Finale ------------------------------------------------------------------------------------------------
    const QString feld3("101-105"), starter3("101 102 103 104 105");
    b.vergleiche({.name = "Finale angelegt", .runde = 2, .soll = {{Starter, starter3}, {Richter, "A B C D F"}, {Ausgefallen, ""}},
                  .zeigt = {{Quelle::Ablauf, {Anzahl}}, {Quelle::Druck, {Starter, Richter}}, {Quelle::Bericht, {Anzahl}}, {Quelle::Tablet, {Starter, Anzahl}}, {Quelle::Feed, {Starter}}},
                  .geheim = kErgebnis});
    b.weiter("Finale: zur Wertung");
    // Plätze der Paare 101 bis 105 in LW, TG, WW, SF, QS. 105 gibt vor dem Quickstep auf und ist dort Letzter (Handbook 1.22).
    b.digi("A", plaetze(feld3, {"12345", "21435", "12345", "12345", "21345"}));
    b.ausfall(105, 4, "Aufgabe", "");
    b.digi("B", plaetze(feld3, {"12345", "21435", "13245", "12345", "21345"}));
    b.digi("C", plaetze(feld3, {"12345", "21435", "21345", "12345", "21345"}));
    b.papier("D", plaetze(feld3, {"21435", "12345", "21345", "21435", "1243-"}));
    b.digi("F", plaetze(feld3, {"21435", "12345", "32145", "21435", "12435"}));
    b.weiter("Endrunde auswerten");
    // Skating, Mehrheit 3 von 5. LW, SF: 1 2 3 4 5. TG: 2 1 4 3 5. QS: 2 1 3 4 5.
    // WW: 101 hat 1 1 2 2 3, 102 hat 2 3 1 1 2: je zwei Einsen, je vier „2 und besser“ mit Summe 6, je Summe 9: beide 1,5 (Regel 7).
    //     103 (3 2 3 3 1) hat fünf „3 und besser“: 3. 104 hat fünfmal die 4, 105 fünfmal die 5.
    // Summen: 101 1+2+1,5+1+2, 102 2+1+1,5+2+1, 103 3+4+3+3+3, 104 4+3+4+4+4, 105 5·5. Probe: 5 × 15 = 75.
    // Regel 10: 101 und 102 haben je zwei erste Plätze (Summe 2). Regel 11: je 12 Einsen, 24-mal „2 und besser“ mit Summe 36,
    // Summe 39. Beide Paare teilen Platz 1–2; eine Stichrunde kennt die WDSF nicht.
    const Bild soll3{{Starter, starter3}, {Richter, "A B C D F"}, {Summen, "101=7,5 102=7,5 103=16 104=19 105=25"}, {Ausgefallen, "105"}, {Disqualifiziert, ""},
                     {Plaetze, "101=1-2 102=1-2 103=3 104=4 105=5"}};
    b.vergleiche({.name = "Finale ausgewertet", .runde = 2, .soll = soll3, .zeigt = zeigt(Stand::Endrunde), .geheim = kErgebnis});
    b.pruefe(!b.a()->stichrundenKnopf()->isVisibleTo(b.a()), "keine Stichrunde um den geteilten ersten Platz");

    // --- Siegerehrung, Meldung, Abschluss ----------------------------------------------------------------------
    b.weiter("zum Turnierende");
    const QString raus("106=6-7 107=6-7 108=8 109=14 110=12 111=13 112=9-10 113=9-10 114=11 116=15");
    const Bild ganz{{Starter, gemeldet}, {Ausgefallen, "115"}, {Disqualifiziert, "110"}, {Plaetze, "101=1-2 102=1-2 103=3 104=4 105=5 " + raus}};
    b.vergleiche({.name = "Siegerehrung steht bevor", .runde = kGesamt, .soll = ganz, .zeigt = {{Quelle::Druck, {Plaetze, Disqualifiziert}}, {Quelle::Tablet, {Plaetze}}},
                  .oeffentlich = {{Plaetze, raus}}});
    b.unterlagen();
    wdsf.meldeOffizielle(f, 0); // F fehlt dort noch
    wdsf.melde(f, 0);
    b.weiter("Turnier abschließen", {"Turnier abschließen"});
    b.pruefe(wdsf.setzeStatus(kOpen, "Processing") == 0 && wdsf.setzeStatus(kOpen, "Closed") == 0, "WDSF: alle platziert, Wettbewerb abgeschlossen");
    b.pruefe(wdsf.setzeStatus(kOpen, "InProgress") == 3003, "WDSF: ein abgeschlossener Wettbewerb bleibt es");

    b.vergleiche({.name = "abgeschlossen: Vorrunde", .runde = 0, .soll = korrigiert, .zeigt = mitMeldung(ohneMonitor(zeigt(Stand::Entschieden)), gemeldetJeRunde + QList{Weiter, Raus}),
                  .ausnahmen = beiDerWdsfOhne(110, korrigiert, {Starter, Summen, Weiter})});
    b.vergleiche({.name = "abgeschlossen: Halbfinale", .runde = 1, .soll = soll2, .zeigt = mitMeldung(ohneMonitor(zeigt(Stand::Entschieden)), gemeldetJeRunde + QList{Weiter, Raus}),
                  .ausnahmen = reiter + ohneD + beiDerWdsfOhne(110, soll2, {Starter, Summen, Raus, Plaetze})});
    b.vergleiche({.name = "abgeschlossen: Finale", .runde = 2, .soll = soll3, .zeigt = mitMeldung(zeigt(Stand::EndrundeFertig), {Starter, Richter, Plaetze})});
    b.vergleiche({.name = "abgeschlossen", .runde = kGesamt, .soll = ganz, .zeigt = mitMeldung(zeigt(Stand::Endstand), {Starter, Ausgefallen, Disqualifiziert, Plaetze}),
                  .ausnahmen = beiDerWdsfOhne(110, ganz, {Plaetze})});
    pruefeEnglisch(b, "Open", {"auslosung-gruppen|1|First round", "ausgeschiedene|2|Semi-final", "wr-zettel|3|Final", "ergebnisliste|0|Place"});
    b.meldung.clear();
}

// Je Tanz die ausgedruckten Heats: „201 203 | 202 204“
QStringList heatsAusDruck(Buehne &b, int runde)
{
    QStringList l;
    for (const Ausgabe &a : b.lies(runde))
        if (a.quelle == Quelle::Druck && a.bild.contains(Heats) && l.isEmpty())
            for (const QString &x : a.bild[Heats].split("; "))
                l << x.section(": ", 1);
    return l;
}

// Absolute Wertung: Die Ergebnisdaten nennen kein Gericht, das Tablet in der Endrunde keine Summen.
QMap<Quelle, QList<Feld>> zeigtAjs(Stand s)
{
    QMap<Quelle, QList<Feld>> z = zeigt(s);
    z[Quelle::Feed].removeAll(Richter);
    if (s == Stand::Endrunde || s == Stand::EndrundeFertig)
        z[Quelle::Tablet].removeAll(Summen);
    return z;
}

// Zwischen den Runden und Störungen von `open` geht es hier nur um die absolute Wertung.
void worldOpen(Hauptfenster &f, Buehne &b, WdsfGegenstelle &wdsf, const QString &pfad)
{
    b.oeffne(pfad, 1);
    b.weiter("Turnier beginnen");
    b.pruefe(wdsf.setzeStatus(kWorldOpen, "InProgress") == 0, "WDSF: World Open läuft");
    for (int nr = 201; nr <= 214; ++nr)
        b.anwesend(nr, true);

    // --- Vorrunde: 14 Paare, 10 Kreuze (Rundenplan World Open, 13 und 14 Paare: 10, 6) ----------------
    const QString feld1("201-214"), alle("201 202 203 204 205 206 207 208 209 210 211 212 213 214"), wr("A B C D E F G H");
    b.weiter("Vorrunde anlegen");
    b.a()->losKnopf()->click();
    b.weiter("Vorrunde: zur Wertung");
    b.klick(b.fenster(), "Digis einrichten");
    b.klick(b.fenster(), "PINs freigeben");
    // Alle kreuzen 201 bis 210; nur H gibt in Samba 211 und in Cha-Cha-Cha 212 das Kreuz von 210, G in Samba 211 das von 210.
    const QStringList normal(5, "201 202 203 204 205 206 207 208 209 210");
    for (const QString &x : {QString("A"), QString("B"), QString("C"), QString("D")})
        b.digi(x, kreuze(normal));
    for (const QString &x : {QString("E"), QString("F")})
        b.papier(x, kreuze(normal));
    QStringList g = normal, h = normal;
    g[0] = h[0] = "201 202 203 204 205 206 207 208 209 211";
    h[1] = "201 202 203 204 205 206 207 208 209 212";
    b.papier("G", kreuze(g));
    b.papier("H", kreuze(h));
    b.weiter("Vorrunde auswerten");
    // 8 × 5 = 40 Zettelfelder, 210 fehlt auf drei. Probe: 9·40 + 37 + 2 + 1 = 400 = 40 × 10.
    const Bild soll1{{Starter, alle}, {Richter, wr}, {Weiter, "201 202 203 204 205 206 207 208 209 210"}, {Raus, "211 212 213 214"}, {Ausgefallen, ""}, {Disqualifiziert, ""},
                     {Summen, "201=40 202=40 203=40 204=40 205=40 206=40 207=40 208=40 209=40 210=37 211=2 212=1 213=0 214=0"},
                     {Plaetze, "211=11 212=12 213=13-14 214=13-14"}};
    b.weiter("Halbfinale anlegen");
    b.vergleiche({.name = "World Open: Vorrunde entschieden", .runde = 0, .soll = soll1, .zeigt = zeigt(Stand::Entschieden)});

    // --- Halbfinale: absolute Wertung, ein Wert je Paar, 6 Kreuze ---------------------------------------------
    b.a()->losKnopf()->click();
    b.weiter("Halbfinale: zur Wertung");
    // Folge der Paare auf dem Zettel; die ersten sechs bekommen das Kreuz.
    const AjsTanz p1 = ajsTanz({"201 202 203 204 205 206 207 208 209 210"}), p2 = ajsTanz({"201 202 203 204 205 207 206 208 209 210"}),
                  p3 = ajsTanz({"208 201 202 203 204 205 206 207 209 210"}), p4 = ajsTanz({"201 202 203 204 205 210 206 207 208 209"});
    // A bis E: p1. F: p2. G: p3. H: p1, in Paso Doble und Jive p4. A bis D auf dem Digi, E bis H auf Papier.
    const QStringList heats = heatsAusDruck(b, 1);
    for (int tanz = 0; tanz < 5; ++tanz) {
        if (tanz > 0)
            naechsterTanz(b);
        if (tanz == 0) { // 206 und 207 gleichauf an der Grenze: Der Wertungsrichter muss selbst wählen (docs/wdsf-ajs24.md, 3.1)
            AjsTanz gleich = p1;
            gleich[207] = gleich[206];
            digiAjs(b, "A", gleich, "8,5 steht an der Grenze bei 206 und 207");
        }
        for (const QString &x : {QString("A"), QString("B"), QString("C"), QString("D")})
            b.pruefe(digiAjs(b, x, p1) == heats.value(tanz), QStringLiteral("Digi %1: Heats wie gedruckt (%2)").arg(x, heats.value(tanz)));
    }
    papierAjs(b, {{"E", {p1, p1, p1, p1, p1}}, {"F", {p2, p2, p2, p2, p2}}, {"G", {p3, p3, p3, p3, p3}}, {"H", {p1, p1, p1, p4, p4}}});
    b.vergleiche({.name = "World Open: Halbfinale gewertet", .runde = 1, .soll = {{Starter, soll1[Weiter]}, {Richter, wr}}, .zeigt = {{Quelle::Tablet, {Anzahl}}, {Quelle::Feed, {Starter}}},
                  .geheim = kErgebnis});
    b.imDialog([&] { b.a()->weiter(); }, [&](QWidget *w) {
        auto *d = qobject_cast<AjsRundenDialog *>(w);
        if (!d)
            return false;
        b.pruefe(d->legeFolgerundeAn(6), "Finale mit 6 Paaren aus dem Ergebnis angelegt");
        d->accept();
        return true;
    });
    // Je Paar 40 Felder: 201 bis 205 immer. 206: 25 (A–E) + 3 (H) = 28, 207: 5 (F), 208: 5 (G), 210: 2 (H), 209: 0.
    // Probe: 200 + 28 + 5 + 5 + 2 = 240 = 40 × 6.
    const Bild soll2{{Starter, soll1[Weiter]}, {Richter, wr}, {Weiter, "201 202 203 204 205 206"}, {Raus, "207 208 209 210"}, {Ausgefallen, ""}, {Disqualifiziert, ""},
                     {Summen, "201=40 202=40 203=40 204=40 205=40 206=28 207=5 208=5 209=0 210=2"}, {Plaetze, "207=7-8 208=7-8 209=10 210=9"}};
    b.vergleiche({.name = "World Open: Halbfinale entschieden", .runde = 1, .soll = soll2, .zeigt = zeigtAjs(Stand::Entschieden)});

    // --- Finale: Gruppentänze zwei Werte, Solotänze (Samba, Paso Doble) vier -----------------------------------
    b.a()->losKnopf()->click();
    b.weiter("Finale: zur Wertung");
    // v: 201 vor 202; n: 202 vor 201; dahinter 203 204 205 206, in der Rumba 204 vor 203.
    const QString v("201 202 203 204 205 206"), n("202 201 203 204 205 206"), vr("201 202 204 203 205 206"), nr("202 201 204 203 205 206");
    const auto solo = [](const QString &x) { return ajsTanz({x, x, x, x}); };
    const auto gruppe = [](const QString &x) { return ajsTanz({x, x}); };
    // Samba: A bis D v, E in zwei Werten v und in zwei n, F bis H n. Cha-Cha-Cha, Paso Doble, Jive: A bis D v, E bis H n.
    // Rumba: A bis C v, D bis H n.
    // Im Finale wechseln Gruppen- und Solotänze: Cha-Cha-Cha, Samba, Rumba, Paso Doble, Jive.
    const QList<AjsTanz> abc{gruppe(v), solo(v), gruppe(vr), solo(v), gruppe(v)}, d{gruppe(v), solo(v), gruppe(nr), solo(v), gruppe(v)},
        e{gruppe(n), ajsTanz({v, v, n, n}), gruppe(nr), solo(n), gruppe(n)}, fgh{gruppe(n), solo(n), gruppe(nr), solo(n), gruppe(n)};
    for (int tanz = 0; tanz < 5; ++tanz) {
        if (tanz > 0)
            naechsterTanz(b);
        if (tanz == 0) { // im Finale gibt es keinen Wert doppelt
            AjsTanz gleich = abc[0];
            gleich[206] = gleich[205];
            digiAjs(b, "A", gleich, "TQ+PS: 8,7 steht mehrfach, bei 205 und 206");
        }
        if (tanz == 4)
            rueckzugAjs(b, 206, "Jive"); // tanzt den Jive nicht mehr: dort Letzter (docs/wdsf-ajs24.md, Auswerten)
        AjsTanz bogen = abc[tanz];
        if (tanz == 4)
            bogen.remove(206); // das Gerät verlangt für das Paar keinen Wert mehr
        for (const QString &x : {QString("A"), QString("B"), QString("C")})
            digiAjs(b, x, bogen);
        // D hat 206 im Jive noch auf dem Bogen, und zwar vorn: zählt nicht.
        digiAjs(b, "D", tanz == 4 ? gruppe("206 201 202 203 204 205") : d[tanz]);
    }
    papierAjs(b, {{"E", e}, {"F", fgh}, {"G", fgh}, {"H", fgh}});
    b.weiter("Finale auswerten");
    // Jeder Wert ist eine Wertung: Gruppentanz 8 × 2 = 16, Mehrheit 9; Solotanz 8 × 4 = 32, Mehrheit 17.
    // Samba:  201 hat 16 + 2 = 18 Einsen: 1., 202 (14 Einsen) 2.
    // Cha-Cha-Cha: je 8 Einsen, keine Mehrheit; „2 und besser“ je 16 mit Summe 24, weiter gleich: beide 1,5. Jive ebenso.
    // Rumba:  202 hat 10 Einsen: 1., 201 (6) 2.; 204 ist 3., 203 ist 4.
    // Paso Doble: je 16 Einsen von 32, keine Mehrheit: beide 1,5.
    // 206 ist im Jive ausgefallen und damit Letzter.
    // Summen: 201 1+1,5+2+1,5+1,5, 202 2+1,5+1+1,5+1,5, 203 3+3+4+3+3, 204 4+4+3+4+4, 205 5·5, 206 5·6. Probe: 5 × 21 = 105.
    // Regel 10: je ein erster Platz. Regel 11: Gruppentänze zählen doppelt, 5 × 32 = 160 Wertungen, Mehrheit 81. Einsen:
    //   201: 18 + 2·8 + 2·6 + 16 + 2·8 = 78, 202: 14 + 2·8 + 2·10 + 16 + 2·8 = 82. Nur 202 hat die Mehrheit: 202 ist Erster.
    // (Ohne die Verdopplung stünde es 56 zu 56.)
    const Bild soll3{{Starter, soll2[Weiter]}, {Richter, wr}, {Summen, "201=7,5 202=7,5 203=16 204=19 205=25 206=30"}, {Ausgefallen, "206"}, {Disqualifiziert, ""},
                     {Plaetze, "201=2 202=1 203=3 204=4 205=5 206=6"}};
    b.vergleiche({.name = "World Open: Finale ausgewertet", .runde = 2, .soll = soll3, .zeigt = zeigtAjs(Stand::Endrunde), .geheim = kErgebnis});
    b.oeffneNeu();
    b.weiter("zum Turnierende");
    b.unterlagen();
    wdsf.melde(f, 1);
    b.weiter("Turnier abschließen", {"Turnier abschließen"});
    b.pruefe(wdsf.setzeStatus(kWorldOpen, "Processing") == 0 && wdsf.setzeStatus(kWorldOpen, "Closed") == 0, "WDSF: World Open abgeschlossen");
    b.vergleiche({.name = "World Open abgeschlossen: Halbfinale", .runde = 1, .soll = soll2, .zeigt = mitMeldung(ohneMonitor(zeigtAjs(Stand::Entschieden)), {Starter, Richter, Weiter, Raus, Plaetze})});
    b.vergleiche({.name = "World Open abgeschlossen: Finale", .runde = 2, .soll = soll3, .zeigt = mitMeldung(zeigtAjs(Stand::EndrundeFertig), {Starter, Richter, Plaetze})});
    b.vergleiche({.name = "World Open abgeschlossen", .runde = kGesamt,
                  .soll = {{Starter, alle}, {Ausgefallen, ""}, {Disqualifiziert, ""}, // niemand: das sagt nur die WDSF ausdrücklich
                           {Plaetze, "201=2 202=1 203=3 204=4 205=5 206=6 207=7-8 208=7-8 209=10 210=9 211=11 212=12 213=13-14 214=13-14"}},
                  .zeigt = {{Quelle::Druck, {Starter, Plaetze}}, {Quelle::Tablet, {Starter, Plaetze}}, {Quelle::Monitor, {Plaetze}}, {Quelle::Webseite, {Starter, Plaetze}},
                            {Quelle::Feed, {Starter, Plaetze}}, {Quelle::Meldung, {Starter, Ausgefallen, Disqualifiziert, Plaetze}}}});
    // Die einzelnen Werte bei der WDSF, wie sie auf den Zetteln stehen (TQ MM PS CP).
    const auto werte = [&](int nr, const QString &runde, const QString &tanz, int richter) {
        for (const QJsonValue &r : wdsf.api.teilnehmer[WdsfGegenstelle::teilnehmer(kWorldOpen, nr)]["rounds"].toArray())
            for (const QJsonValue &d : r["dances"].toArray())
                for (const QJsonValue &x : d["scores"].toArray())
                    if (r["name"] == QJsonValue(runde) && d["name"] == QJsonValue(tanz) && x["adjudicator"].toInt() == 100100 + richter && x["kind"] == QJsonValue("onScaleSkating"))
                        return QStringLiteral("%1 %2 %3 %4").arg(x["tq"].toDouble()).arg(x["mm"].toDouble()).arg(x["ps"].toDouble()).arg(x["cp"].toDouble());
        return QStringLiteral("-");
    };
    const QStringList ist{werte(201, "F", "SAMBA", 4), werte(202, "F", "SAMBA", 4), werte(203, "F", "RUMBA", 0), werte(210, "2", "PASO DOBLE", 7), werte(206, "F", "JIVE", 3)};
    // 201 und 202 bei E: zweimal vorn, zweimal dahinter; 203 bei A Vierter: 9,5 − 3 × 0,2; 210 bei H Sechster: 9,5 − 5 × 0,2;
    // 206 tanzte den Jive nicht, auch wenn D dort noch einen Wert für das Paar hatte.
    b.pruefe(ist == QStringList{"9.5 9.5 9.3 9.3", "9.3 9.3 9.5 9.5", "8.9 8.9 8.9 8.9", "8.5 8.5 8.5 8.5", "-"}, QStringLiteral("WDSF: einzelne Werte wie auf den Zetteln (%1)").arg(ist.join(", ")));
    pruefeEnglisch(b, "World Open", {"ajs-ergebnis|2|Semi-final", "ajs-ergebnis|3|Final"});
}
} // namespace

void ablaufWdsfEinzelTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    const auto kennwort = std::exchange(chairKennwortErsatz(), {}); // im vollen Selbsttest von einem früheren Teil gesetzt
    Buehne b(f, pruefe, QStringLiteral("wdsf-einzel"));
    WdsfGegenstelle wdsf(b);
    fuelle(wdsf);
    const QString pfad = wdsf.lade(f);
    if (pfad.isEmpty())
        return;
    open(f, b, wdsf, pfad);
    worldOpen(f, b, wdsf, pfad);
    chairKennwortErsatz() = kennwort;
}

} // namespace tz
