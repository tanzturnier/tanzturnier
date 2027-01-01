// Ganzer Turnierablauf DTV-Formation: Regionalliga Latein mit Vorrunde, Kleinem und Großem Finale, danach ein Aufstiegsturnier
// mit Stichrunde (in der Liga gibt es keine), nach TSO 2027 Teil G I. Werkzeug: ablaufwerkzeugselbsttest.h. Doku: docs/bauen.md.
//
// Alle Sollwerte sind nach dem Regeltext von Hand gerechnet, bevor das Programm lief; der Rechenweg steht daneben. Weicht eine
// Ausgabe ab, zuerst den Rechenweg prüfen und dann das Programm, nie den Sollwert anpassen.
#include "ablaufwerkzeugselbsttest.h"

#include "ablaufseite.h"
#include "hauptfenster.h"

#include <QAction>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextDocumentFragment>

namespace tz {

namespace {
using namespace ablauf;

constexpr int kLiga = EsvAttrappe::kTurnierFormation, kAufstieg = EsvAttrappe::kTurnierLatein;

// Eine Formation mit zwölf Aktiven, davon zehn in der Startaufstellung (fünf Paare, G I 2.1).
QJsonObject formation(int nr, int turnier, const QString &liga)
{
    QJsonObject o = EsvGegenstelle::paar(80000 + nr, nr, turnier, QString());
    const QJsonObject vorlage = o["personen"].toArray().first().toObject();
    QJsonArray personen;
    for (int i = 0; i < 12; ++i) {
        QJsonObject p = vorlage;
        p["id"] = QStringLiteral("DE3%1").arg(nr * 100 + i, 8, 10, QLatin1Char('0'));
        p["vorname"] = QStringLiteral("Vor%1").arg(i);
        p["nachname"] = QStringLiteral("Aktiv%1").arg(nr);
        p["geschlecht"] = i % 2 ? "w" : "m";
        p["startaufstellung"] = i < 10;
        personen.append(p);
    }
    QJsonObject club = o["club"].toObject();
    club["id"] = 1000 + nr;
    club["name"] = QStringLiteral("TSC Muster%1").arg(nr);
    QJsonObject buch = o["startbuch"].toArray().first().toObject();
    buch["wettbewerbsart"] = "FormationStdLat";
    buch["turnierart"] = "Lat";
    buch["startklasse"] = QJsonValue();
    buch["startliga"] = liga;
    o["personen"] = personen;
    o["club"] = club;
    o["startbuch"] = QJsonArray{buch};
    o["team"] = QJsonObject{{"name", QStringLiteral("Team %1 A").arg(nr)}, {"kapitaen", QJsonValue()}, {"trainer", QJsonValue()}, {"musikTitel", QStringLiteral("Thema %1").arg(nr)}};
    o["aufstellung"] = QJsonObject{{"min", 5}, {"max", 8}, {"ausland", QJsonValue()}};
    return o;
}

void fuelleEsv(EsvGegenstelle &esv)
{
    QJsonObject v = EsvAttrappe::vorlageVeranstaltung(), s = EsvAttrappe::vorlageStartliste();
    QJsonArray wr, turniere, starter;
    for (int i = 1; i <= 7; ++i)
        wr.append(EsvGegenstelle::lizenztraeger(20 + i, {QStringLiteral("WR-F1")}));
    const auto gericht = [&](const QList<int> &wer) {
        QJsonArray ids;
        for (int i : wer)
            ids.append(wr[i].toObject()["id"]);
        return ids;
    };
    for (const auto &x : v["turniere"].toArray()) {
        QJsonObject t = x.toObject();
        if (t["id"].toInt() == kLiga) {
            t["startklasseLiga"] = "RL";
            t["wertungsrichter"] = gericht({0, 1, 2, 3, 4, 5});
            turniere.prepend(t);
        } else if (t["id"].toInt() == kAufstieg) {
            t["wettbewerbsart"] = "FormationStdLat";
            t["turnierform"] = "AT";
            t["startklasseLiga"] = "LL";
            t["startzeitPlan"] = "20:00";
            t["startzeitPlanKorrigiert"] = QJsonValue();
            t["wertungsrichter"] = gericht({0, 1, 2, 3, 5, 6});
            turniere.append(t);
        }
    }
    v["wertungsrichter"] = wr;
    v["turniere"] = turniere;
    for (int nr = 201; nr <= 209; ++nr)
        starter.append(formation(nr, kLiga, QStringLiteral("RL")));
    for (int nr = 191; nr <= 196; ++nr)
        starter.append(formation(nr, kAufstieg, QStringLiteral("LL")));
    s["starter"] = starter;
    s["digitaleStartaufstellung"] = QJsonArray();
    s["nachmeldungen"] = QJsonArray{kLiga};
    QJsonObject nachmelder = s;
    nachmelder["starter"] = QJsonArray{formation(210, 0, QStringLiteral("RL"))};
    esv.setze(v, s, nachmelder);
}

// „WR-Gruppen ändern …“: Kennungen der unteren Wertungsrichter, alle anderen kommen in die obere Gruppe.
void wrGruppen(Buehne &b, const QString &untere)
{
    b.imDialog([&] { b.a()->findChild<QAction *>(QStringLiteral("wrGruppen"))->trigger(); }, [&](QWidget *d) {
        for (QComboBox *c : d->findChildren<QComboBox *>()) {
            auto *form = qobject_cast<QFormLayout *>(d->layout());
            const auto *wer = form ? qobject_cast<QLabel *>(form->labelForField(c)) : nullptr;
            if (!wer)
                return false;
            c->setCurrentIndex(c->findText(untere.split(u' ').contains(wer->text().section(u' ', 0, 0)) ? QStringLiteral("untere") : QStringLiteral("obere"), Qt::MatchStartsWith));
        }
        auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        b.pruefe(ok->isEnabled(), QStringLiteral("WR-Gruppen von Hand: untere %1").arg(untere));
        ok->click();
        return true;
    });
}

// Wer unten sitzt (TQ/MM), so wie es Fenster, Zettel und Geräte sagen. `soll` leer: die Auslosung bestimmt es, alle müssen dasselbe nennen.
void vergleicheWrGruppen(Buehne &b, int runde, QString soll, const QStringList &digis)
{
    QStringList fehler;
    const auto sagt = [&](const QString &wer, QStringList untere) {
        untere.sort();
        const QString text = untere.join(u' ');
        if (soll.isEmpty())
            soll = text;
        if (text != soll || text.isEmpty())
            fehler << QStringLiteral("%1 „%2“ statt „%3“").arg(wer, text, soll);
    };
    QStringList zettel, gebiete;
    for (const WrZettel &z : b.druck(Liste::Wertungsrichterzettel, runde).zettel) {
        if (z.standort == QStringLiteral("UNTEN"))
            zettel << z.kuerzel;
        for (const auto &g : z.gebiete)
            if (g.first == QStringLiteral("TQ"))
                gebiete << z.kuerzel;
    }
    sagt(QStringLiteral("Zettel"), zettel);
    sagt(QStringLiteral("Zettel, Gebiet TQ"), gebiete);
    if (runde == b.t().ablauf.runde && b.a()->losText()->isVisibleTo(b.a())) {
        const QString text = QTextDocumentFragment::fromHtml(b.a()->losText()->text()).toPlainText();
        const auto m = QRegularExpression(QStringLiteral("WR-Gruppe „untere“ \\(TQ/MM\\): ([^\n]*)")).match(text);
        QStringList l;
        for (const QString &x : m.captured(1).split(QStringLiteral(", "), Qt::SkipEmptyParts))
            l << x.section(u' ', 0, 0);
        sagt(QStringLiteral("Ablauf"), l);
    }
    QStringList geraete, erwartet;
    for (const QString &wr : digis) {
        if (soll.split(u' ').contains(wr))
            erwartet << wr;
        for (const QJsonValue &r : b.digiAuftrag(wr))
            if (r["runde"].toInt(-1) == runde && r["gebiete"][0]["kuerzel"].toString() == QStringLiteral("TQ"))
                geraete << wr;
    }
    if (geraete != erwartet)
        fehler << QStringLiteral("Digis mit TQ „%1“ statt „%2“").arg(geraete.join(u' '), erwartet.join(u' '));
    b.pruefe(fehler.isEmpty(), QStringLiteral("Runde %1: untere Wertungsrichter %2 %3").arg(runde + 1).arg(soll, fehler.join(QStringLiteral("; "))));
}

// „Trickbegrenzung …“ während der Wertung: der Vorschlag des Dialogs muss `vorschlag` nennen und gilt.
void trickverstoss(Buehne &b, int nr, const QString &vorschlag)
{
    b.imDialog([&] { b.a()->trickAktion()->trigger(); }, [&](QWidget *d) {
        const auto wahl = d->findChildren<QComboBox *>();
        if (wahl.size() < 3)
            return false;
        wahl[1]->setCurrentIndex(wahl[1]->findText(QString::number(nr), Qt::MatchStartsWith));
        b.pruefe(wahl[2]->currentText().startsWith(vorschlag), QStringLiteral("Trickbegrenzung Nr. %1: %2").arg(nr).arg(wahl[2]->currentText()));
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        return true;
    });
}

// Was die gesendete Datei über Runden sagt: „1/FK, FB, FA“; Startreihenfolge gegen die ausgeloste.
void pruefeMeldung(Buehne &b, const QString &soll)
{
    const QJsonObject o = QJsonDocument::fromJson(b.meldung).object();
    QStringList runden, fehler;
    const QJsonArray ablauf = o["ablauf"].toArray();
    for (qsizetype i = 0; i < ablauf.size(); ++i) {
        runden << ablauf[i]["runde"].toVariant().toString();
        QList<int> folge, gelost;
        for (const QJsonValue &nr : ablauf[i]["startreihenfolge"].toArray())
            folge << nr.toInt();
        for (const std::vector<int> &g : b.t().runden[static_cast<std::size_t>(i)].auslosung.gruppen.front())
            gelost << g.front();
        if (folge != gelost)
            fehler << QStringLiteral("Startreihenfolge der Runde %1").arg(i + 1);
    }
    for (const QJsonValue &x : o["stichrunden"].toArray())
        runden << x["runde"].toString();
    if (runden.join(u' ') != soll)
        fehler << QStringLiteral("Runden „%1“ statt „%2“").arg(runden.join(u' '), soll);
    b.pruefe(fehler.isEmpty(), QStringLiteral("Meldung: Runden und Startfolgen %1").arg(fehler.join(QStringLiteral("; "))));
}

QMap<Quelle, QList<Feld>> ohne(QMap<Quelle, QList<Feld>> z, const QList<Feld> &felder)
{
    for (QList<Feld> &l : z)
        l.removeIf([&](Feld f) { return felder.contains(f); });
    return z;
}
} // namespace

void ablaufDtvFormationTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    using enum Feld;
    const QList<Feld> ergebnis{Summen, Weiter, Raus, Plaetze}; // vor der Entscheidung nicht öffentlich
    Buehne b(f, pruefe, QStringLiteral("dtv-formation"));
    EsvGegenstelle esv(b);
    fuelleEsv(esv);
    const QString pfad = esv.lade(f);
    if (pfad.isEmpty())
        return;
    b.oeffne(pfad, 0);

    // --- Check-in: 209 fehlt, 210 meldet nach ---------------------------------------------------------------
    const QString gemeldet("201 202 203 204 205 206 207 208 209 210");
    b.vergleiche({.name = "aus der ESV geladen", .runde = kGesamt, .soll = {{Starter, "201 202 203 204 205 206 207 208 209"}},
                  .zeigt = {{Quelle::Druck, {Starter}}, {Quelle::Tablet, {Starter, Anzahl}}, {Quelle::Monitor, {Starter}}, {Quelle::Feed, {Starter}}}});
    b.weiter("Turnier beginnen");
    for (int nr = 201; nr <= 209; ++nr)
        b.anwesend(nr, nr != 209);
    b.nachmeldung("", "", "", "80210");
    b.vergleiche({.name = "Check-in", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "209"}}, .zeigt = zeigt(Stand::Meldungen), .geheim = {Plaetze}});

    // --- Vorrunde: 9 Formationen, jede tanzt allein ------------------------------------------------------------
    // Kreuze: zwei Drittel von 9 = 6 (G I 16). Auf den Zetteln hier: die drei ohne Kreuz.
    const QString feld1("201-208 210"), starter1("201 202 203 204 205 206 207 208 210");
    b.weiter("Vorrunde anlegen");
    b.a()->losKnopf()->click();
    vergleicheWrGruppen(b, 0, {}, {});
    b.vergleiche({.name = "Vorrunde ausgelost", .runde = 0, .soll = {{Starter, starter1}, {Richter, "A B C D E F"}, {Ausgefallen, ""}}, .zeigt = zeigt(Stand::Ausgelost), .geheim = ergebnis});
    b.weiter("Vorrunde: zur Wertung");
    b.klick(b.fenster(), "Digis einrichten");
    b.klick(b.fenster(), "PINs freigeben");
    b.digi("A", kreuzeOhne(feld1, {"207 208 210"}));
    b.digi("B", kreuzeOhne(feld1, {"207 208 210"}));
    b.digi("C", kreuzeOhne(feld1, {"205 207 208"}));
    b.papier("D", kreuzeOhne(feld1, {"205 206 210"}));
    b.digi("E", kreuzeOhne(feld1, {"206 207 210"}));
    b.digi("F", kreuzeOhne(feld1, {"205 206 208"}));
    vergleicheWrGruppen(b, 0, {}, {"A", "B", "C", "E", "F"});
    // 6 minus fehlende: 205 3× (C D F), 206 3× (D E F), 207 4× (A B C E), 208 4× (A B C F), 210 4× (A B D E). Probe: 6 × 6 = 36.
    const QString summen1("201=6 202=6 203=6 204=6 205=3 206=3 207=2 208=2 210=2");
    b.vergleiche({.name = "Vorrunde gewertet", .runde = 0, .soll = {{Starter, starter1}, {Summen, summen1}, {Ausgefallen, ""}, {Richter, "A B C D E F"}},
                  .zeigt = zeigt(Stand::Gewertet), .geheim = ergebnis});
    b.weiter("Vorrunde auswerten");
    // Mehrheit (4 von 6) haben nur 201 bis 204, das ist weniger als die Hälfte von 9. Aufgefüllt nach Kreuzen: 205 und 206 gleichauf, beide.
    // Bis 7 im Großen Finale, die übrigen ins Kleine; niemand scheidet aus (`Raus` = im Kleinen Finale). Platz hier: der in der Vorrunde.
    Bild soll1{{Starter, starter1}, {Summen, summen1}, {Richter, "A B C D E F"}, {Weiter, "201 202 203 204 205 206"}, {Raus, "207 208 210"},
               {Ausgefallen, ""}, {Disqualifiziert, ""}, {Plaetze, "207=7-9 208=7-9 210=7-9"}};
    b.vergleiche({.name = "Vorrunde ausgewertet", .runde = 0, .soll = soll1, .zeigt = zeigt(Stand::Ausgewertet), .geheim = ergebnis});
    b.weiter("Finals anlegen");
    // Aushang und Saalmonitor nennen nur das Große Finale.
    auto entschieden = ohne(zeigt(Stand::Entschieden), {Plaetze});
    entschieden[Quelle::Monitor] = {Weiter, AnzahlWeiter};
    const QString aushang("Der Aushang nennt nur das Große Finale, nicht wer im Kleinen tanzt (als Befund gemeldet)");
    b.vergleiche({.name = "Vorrunde entschieden", .runde = 0, .soll = soll1, .zeigt = entschieden,
                  .ausnahmen = {{Quelle::Druck, Summen, "201=6 202=6 203=6 204=6 205=3 206=3", aushang}, {Quelle::Druck, Raus, "", aushang}}});
    b.vergleiche({.name = "nach der Vorrunde im Ganzen", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "209"}}, .geheim = {Plaetze}});

    // --- Korrektur nach angelegten Finals: Zettel D hatte kein Kreuz für 207 und 206, dafür eines für 205 ---------------
    b.a()->zurueck();
    b.a()->zurueck();
    b.papier("D", kreuzeOhne(feld1, {"206 207 210"}));
    b.weiter("Vorrunde neu auswerten");
    b.weiter("Finals neu anlegen", {"Nächste Runde"});
    // 205 hat 4 und damit die Mehrheit, 207 nur noch 1: fünf mit Mehrheit sind mindestens die Hälfte, also genau diese fünf.
    soll1[Summen] = "201=6 202=6 203=6 204=6 205=4 206=3 207=1 208=2 210=2";
    soll1[Weiter] = "201 202 203 204 205";
    soll1[Raus] = "206 207 208 210";
    soll1[Plaetze] = "206=6 207=9 208=7-8 210=7-8";
    const QList<Ausnahme> aushang1{{Quelle::Druck, Summen, "201=6 202=6 203=6 204=6 205=4", aushang}, {Quelle::Druck, Raus, "", aushang}};
    b.vergleiche({.name = "Vorrunde korrigiert", .runde = 0, .soll = soll1, .zeigt = entschieden, .ausnahmen = aushang1});

    // --- Kleines Finale: zuerst getanzt, Plätze hinter den fünf des Großen -------------------------------------------
    const QString klein("206-208 210"), starter2("206 207 208 210"), gross("201-205"), starter3("201 202 203 204 205");
    b.vergleiche({.name = "Kleines Finale angelegt", .runde = 1, .soll = {{Starter, starter2}, {Richter, "A B C D E F"}}, .geheim = ergebnis});
    b.vergleiche({.name = "Großes Finale angelegt", .runde = 2, .soll = {{Starter, starter3}, {Richter, "A B C D E F"}}, .geheim = ergebnis});
    b.a()->losKnopf()->click();
    b.a()->spaeterLosKnopf()->click(); // das Große gleich mit
    // E erkrankt nach der Auslosung, G übernimmt für beide Finals auch den Platz in der Gruppe.
    b.wechsleWertungsrichter("E", "G", "erkrankt", "Turnierleitung und Beisitz");
    vergleicheWrGruppen(b, 1, {}, {});
    vergleicheWrGruppen(b, 2, {}, {});
    b.vergleiche({.name = "Kleines Finale ausgelost", .runde = 1, .soll = {{Starter, starter2}, {Richter, "A B C D F G"}, {Ausgefallen, ""}},
                  .zeigt = {{Quelle::Ablauf, {Anzahl, Heats}}, {Quelle::Druck, {Starter, Heats, Richter}}, {Quelle::Tablet, {Starter, Heats, Richter}}, {Quelle::Feed, {Starter, Heats}}},
                  .geheim = ergebnis});
    b.weiter("Kleines Finale: zur Wertung");
    b.digi("A", plaetze(klein, {"1234"}));
    b.digi("B", plaetze(klein, {"1234"}));
    b.papier("C", plaetze(klein, {"2143"}));
    b.papier("D", plaetze(klein, {"1324"}));
    b.digi("F", plaetze(klein, {"2134"}));
    b.digi("G", plaetze(klein, {"1234"}));
    vergleicheWrGruppen(b, 1, {}, {"A", "B", "F", "G"});
    b.pruefe(b.digiAuftrag("E").isEmpty(), "Digi E hat nach dem Wechsel nichts mehr zu werten");
    // Mehrheit 4 von 6: 206 vier Einsen; 207 (2 2 1 3 1 2) fünfmal „2 und besser“; 208 (3 3 4 2 3 3) fünfmal „3 und besser“; 210 der Letzte.
    Bild soll2{{Starter, starter2}, {Richter, "A B C D F G"}, {Summen, "206=1 207=2 208=3 210=4"}, {Ausgefallen, ""}, {Disqualifiziert, ""}, {Plaetze, "206=6 207=7 208=8 210=9"}};
    const QMap<Quelle, QList<Feld>> laeuft{{Quelle::Ablauf, {Starter, Anzahl}}, {Quelle::Runden, {Summen, Plaetze}}, {Quelle::Druck, {Starter, Heats, Richter, Summen}},
                                           {Quelle::Bericht, {Anzahl, Disqualifiziert}}, {Quelle::Tablet, {Starter, Heats, Richter, Summen}},
                                           {Quelle::Digi, {Starter, Heats}}, {Quelle::Monitor, {Heats}}, {Quelle::Feed, {Starter, Heats}}};
    b.vergleiche({.name = "Kleines Finale gewertet", .runde = 1, .soll = soll2, .zeigt = laeuft, .geheim = ergebnis});
    // Verstoß gegen die Trickbegrenzung in einer Platzierungsrunde: sofort disqualifiziert (G I 8.3.1). Ohne Platz, der 8. bleibt frei (C 19.1).
    trickverstoss(b, 208, "Disqualifikation");
    soll2[Disqualifiziert] = "208";
    soll2[Plaetze] = "206=6 207=7 210=9";
    b.vergleiche({.name = "208 disqualifiziert", .runde = 1, .soll = soll2, .zeigt = laeuft, .geheim = ergebnis + QList{Disqualifiziert}});
    b.weiter("Kleines Finale auswerten");
    b.vergleiche({.name = "Kleines Finale ausgewertet", .runde = 1, .soll = soll2, .geheim = ergebnis + QList{Disqualifiziert}});
    b.weiter("weiter zum Großen Finale");

    // --- Großes Finale -----------------------------------------------------------------------------------------------
    b.vergleiche({.name = "Kleines Finale vor dem Großen", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "209"}}, .geheim = {Plaetze, Disqualifiziert}});
    wrGruppen(b, "A B C");
    vergleicheWrGruppen(b, 2, "A B C", {});
    b.vergleiche({.name = "Großes Finale ausgelost", .runde = 2, .soll = {{Starter, starter3}, {Richter, "A B C D F G"}, {Ausgefallen, ""}},
                  .zeigt = {{Quelle::Ablauf, {Anzahl, Heats}}, {Quelle::Druck, {Starter, Heats, Richter}}, {Quelle::Tablet, {Starter, Heats, Richter}}, {Quelle::Feed, {Starter, Heats}}},
                  .geheim = ergebnis});
    b.weiter("Großes Finale: zur Wertung");
    b.digi("A", plaetze(gross, {"12345"}));
    b.ausfall(205, 0, "Verletzung", "umgeknickt"); // bricht den Vortrag ab: letzter Platz der Runde
    b.pruefe(b.warteBis([&] { return b.digiAuftrag("B").last()["taenze"][0]["ausgefallen"].toArray().contains(205); }), "Digi B erfährt den Abbruch");
    b.digi("B", plaetze(gross, {"3142-"}));
    b.oeffneNeu(); // mitten in der Wertung
    b.papier("C", plaetze(gross, {"1423-"}));
    b.papier("D", plaetze(gross, {"2134-"}));
    b.digi("F", plaetze(gross, {"1342-"}));
    b.digi("G", plaetze(gross, {"4123-"}));
    vergleicheWrGruppen(b, 2, "A B C", {"A", "B", "F", "G"});
    // 201 (1 3 1 2 1 4) und 202 (2 1 4 1 3 1): je drei Einsen, je viermal „2 und besser“ mit Summe 5, je fünfmal „3 und besser“ mit Summe 8, Summe 12: gleich.
    //   Untere Gruppe A B C (G I 19.3): 201 hat 1 3 1, also zwei Einsen von drei, 202 hat 2 1 4: 201 vor 202.
    // 203 (3 4 2 3 4 2) und 204 (4 2 3 4 2 3): je zweimal „2 und besser“, je viermal „3 und besser“ mit Summe 10, Summe 18: gleich.
    //   Untere Gruppe: 203 hat 3 4 2, 204 hat 4 2 3, beides 2 3 4: geteilt 3–4, in der Liga ohne Stichrunde (G I 15.4).
    // Summe = Platz im Vortrag; geteilt das Mittel.
    const Bild soll3{{Starter, starter3}, {Richter, "A B C D F G"}, {Summen, "201=1 202=2 203=3,5 204=3,5 205=5"}, {Ausgefallen, "205"}, {Disqualifiziert, ""},
                     {Plaetze, "201=1 202=2 203=3-4 204=3-4 205=5"}};
    const QList<Ausnahme> ohne205{{Quelle::Druck, Starter, "201 202 203 204", "Zettel, Startfolge und Vorstellung nennen nur, wer noch tanzt"},
                                  {Quelle::Tablet, Starter, "201 202 203 204", "Die Vorstellung nennt nur, wer noch tanzt"}};
    QString startfolge; // wie gelost
    for (const std::vector<int> &g : b.t().runden[2].auslosung.gruppen.front())
        startfolge += QStringLiteral("%1 %2").arg(startfolge.isEmpty() ? ":" : " |").arg(g.front());
    const Ausnahme feedFolge{Quelle::Feed, Heats, startfolge, "Die Ergebnisdaten behalten die geloste Folge, der Ausfall steht als „irm“ beim Starter"};
    const QList<Ausnahme> abbruch = ohne205 + QList{feedFolge, Ausnahme{Quelle::Ablauf, Anzahl, "4", "Der Kopf zählt, wer noch tanzt"}};
    b.vergleiche({.name = "Großes Finale gewertet", .runde = 2, .soll = soll3, .zeigt = laeuft, .geheim = ergebnis, .ausnahmen = abbruch});
    b.weiter("Großes Finale auswerten");
    b.vergleiche({.name = "Großes Finale ausgewertet", .runde = 2, .soll = soll3, .zeigt = zeigt(Stand::Endrunde), .geheim = ergebnis, .ausnahmen = abbruch});
    // Platzziffern der Liga (G I 20): geteilt das Mittel, 205 nach Abbruch der letzte Platz der Runde (5), 208 disqualifiziert der letzte des Turniers (9),
    // 209 nicht am Start: letzter Platz plus 3. Eine Ligatabelle rechnet das Programm für Formationen nicht (docs/offene-punkte.md).
    const QString ziffern = b.a()->stichrundenStand()->text();
    b.pruefe(ziffern.contains("Nr. 201: 1, Nr. 202: 2, Nr. 203: 3,5, Nr. 204: 3,5, Nr. 205: 5, Nr. 206: 6, Nr. 207: 7, Nr. 210: 9, Nr. 208: 9, Nr. 209: 12"),
             QStringLiteral("Platzziffern: %1").arg(ziffern));

    // --- Siegerehrung, Abschluss, Meldung -------------------------------------------------------------------------------
    b.weiter("zum Turnierende");
    const Bild ganz{{Starter, gemeldet}, {Ausgefallen, "209"}, {Disqualifiziert, "208"}, {Plaetze, "201=1 202=2 203=3-4 204=3-4 205=5 206=6 207=7 210=9"}};
    b.vergleiche({.name = "Siegerehrung steht bevor", .runde = kGesamt, .soll = ganz, .zeigt = {{Quelle::Druck, {Plaetze, Disqualifiziert}}, {Quelle::Tablet, {Plaetze}}},
                  .geheim = {Plaetze, Disqualifiziert}});
    b.unterlagen();
    esv.melde(f, 0, {"Startnummer 208"});
    pruefeMeldung(b, "1 FB FA");
    b.weiter("Turnier abschließen", {"Turnier abschließen"});
    const QString platzDq("Die ESV verlangt auch für Disqualifizierte einen Platz, welchen, ist offen (docs/offene-punkte.md, „Platz bei Disqualifikation“)");
    b.vergleiche({.name = "abgeschlossen: Vorrunde", .runde = 0, .soll = soll1, .zeigt = ohneMonitor(entschieden), .ausnahmen = aushang1});
    b.vergleiche({.name = "abgeschlossen: Kleines Finale", .runde = 1, .soll = soll2, .zeigt = zeigt(Stand::EndrundeFertig),
                  .ausnahmen = {{Quelle::Meldung, Plaetze, "206=6 207=7 208=9 210=9", platzDq}}});
    b.vergleiche({.name = "abgeschlossen: Großes Finale", .runde = 2, .soll = soll3, .zeigt = zeigt(Stand::EndrundeFertig), .ausnahmen = abbruch});
    auto alle = zeigt(Stand::Endstand);
    alle[Quelle::Meldung] = {Starter, Ausgefallen, Disqualifiziert, Plaetze};
    b.vergleiche({.name = "abgeschlossen", .runde = kGesamt, .soll = ganz, .zeigt = alle,
                  .ausnahmen = {{Quelle::Meldung, Plaetze, "201=1 202=2 203=3-4 204=3-4 205=5 206=6 207=7 208=9 210=9", platzDq}}});

    // --- Aufstiegsturnier Landesliga: 6 Mannschaften, alles auf Papier ----------------------------------------------------
    b.meldung.clear();
    b.oeffne(pfad, 1);
    const QString feld4("191 192 193 194 195 196"), er("191-195"), starter5("191 192 193 194 195");
    b.weiter("Aufstieg beginnen");
    for (int nr = 191; nr <= 196; ++nr)
        b.anwesend(nr, true);
    b.weiter("Vorrunde anlegen");
    b.a()->losKnopf()->click();
    b.weiter("Vorrunde: zur Wertung");
    // Zwei Drittel von 6 = 4 Kreuze; hier: die mit Kreuz.
    b.papier("A", kreuze({"191-194"}));
    b.papier("B", kreuze({"191-194"}));
    b.papier("C", kreuze({"191 192 193 195"}));
    b.papier("D", kreuze({"191 192 193 195"}));
    b.papier("F", kreuze({"191 192 194 195"}));
    b.papier("G", kreuze({"191 194 195 196"}));
    b.weiter("auswerten");
    b.weiter("Endrunde anlegen");
    // 191 6, 192 5 (nicht G), 193 4 (A B C D), 194 4 (A B F G), 195 4 (C D F G), 196 1 (G). Probe: 24. Fünf mit Mehrheit in die Endrunde.
    const Bild soll4{{Starter, feld4}, {Richter, "A B C D F G"}, {Summen, "191=6 192=5 193=4 194=4 195=4 196=1"}, {Weiter, starter5}, {Raus, "196"},
                     {Ausgefallen, ""}, {Disqualifiziert, ""}, {Plaetze, "196=6"}};
    b.vergleiche({.name = "Aufstieg: Vorrunde entschieden", .runde = 0, .soll = soll4, .zeigt = zeigt(Stand::Entschieden)});
    b.a()->losKnopf()->click();
    wrGruppen(b, "A B C");
    b.weiter("Endrunde: zur Wertung");
    b.papier("A", plaetze(er, {"12345"}));
    b.papier("B", plaetze(er, {"13425"}));
    b.papier("C", plaetze(er, {"14235"}));
    b.papier("D", plaetze(er, {"12345"}));
    b.papier("F", plaetze(er, {"13425"}));
    b.papier("G", plaetze(er, {"14235"}));
    b.weiter("Endrunde auswerten");
    // 192, 193, 194 haben je 2 2 3 3 4 4, auch in der unteren Gruppe je 2 3 4: geteilt 2–4, Mittel 3. Im Aufstiegsturnier entscheidet
    // auf Platz 1 bis 4 eine Stichrunde (G I 15.4).
    Bild soll5{{Starter, starter5}, {Richter, "A B C D F G"}, {Summen, "191=1 192=3 193=3 194=3 195=5"}, {Ausgefallen, ""}, {Disqualifiziert, ""},
               {Plaetze, "191=1 192=2-4 193=2-4 194=2-4 195=5"}};
    b.vergleiche({.name = "Aufstieg: Endrunde ausgewertet", .runde = 1, .soll = soll5, .zeigt = zeigt(Stand::Endrunde), .geheim = ergebnis});
    { // Den Weg, den die Sperre bei ungerader Zahl von Wertungsrichtern nennt (kern/stichrunde, legeStichrundeAn), gibt es wirklich.
        const auto ausfall = [&b] { return b.a()->findChild<QAction *>(QStringLiteral("wrAusfall"))->isVisible(); };
        const bool vorher = ausfall();
        b.a()->zurueck();
        b.pruefe(!vorher && ausfall(), "„Wertungsrichter: Ausfall / Tausch …“ gibt es nach „‹ Zurück“ in der Wertung, im Ergebnis nicht");
        b.weiter("Endrunde auswerten");
    }
    // Stichrunde 192, 193, 194: 193 (1 1 1 1 2 3) hat vier Einsen, 194 (2 2 3 2 1 1) fünfmal „2 und besser“, 192 ist der Letzte.
    b.stichrunde({plaetze("192-194", {"312"}), plaetze("192-194", {"312"}), plaetze("192-194", {"213"}), plaetze("192-194", {"312"}), plaetze("192-194", {"321"}),
                  plaetze("192-194", {"231"})});
    soll5[Plaetze] = "191=1 192=4 193=2 194=3 195=5";
    b.vergleiche({.name = "Aufstieg: Stichrunde", .runde = 1, .soll = soll5, .zeigt = zeigt(Stand::Endrunde), .geheim = ergebnis});
    b.weiter("zum Turnierende");
    b.unterlagen();
    esv.melde(f, 1);
    pruefeMeldung(b, "1 F PSR");
    b.weiter("Turnier abschließen", {"Turnier abschließen"});
    b.vergleiche({.name = "Aufstieg abgeschlossen: Vorrunde", .runde = 0, .soll = soll4, .zeigt = ohneMonitor(zeigt(Stand::Entschieden))});
    b.vergleiche({.name = "Aufstieg abgeschlossen: Endrunde", .runde = 1, .soll = soll5, .zeigt = zeigt(Stand::EndrundeFertig)});
    b.vergleiche({.name = "Aufstieg abgeschlossen", .runde = kGesamt,
                  .soll = {{Starter, feld4}, {Ausgefallen, ""}, {Disqualifiziert, ""}, {Plaetze, "191=1 192=4 193=2 194=3 195=5 196=6"}},
                  .zeigt = {{Quelle::Druck, {Starter, Plaetze}}, {Quelle::Tablet, {Starter, Plaetze}}, {Quelle::Monitor, {Plaetze}}, {Quelle::Webseite, {Starter, Plaetze}},
                            {Quelle::Feed, {Starter, Plaetze}}, {Quelle::Meldung, {Starter, Plaetze}}}});
}

} // namespace tz
