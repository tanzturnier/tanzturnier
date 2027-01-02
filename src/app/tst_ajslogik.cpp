// Absolute Wertung ohne Oberfläche: Texte der Festlegung und des Ergebnisses, Prüfung der abgetippten Werte,
// Entscheidung über die Weiterkommenden. Nur erfundene Angaben.
#include "testregelwerk.h"

#include "ajsausfall.h"
#include "ajsfolgerunde.h"
#include "ajstexte.h"
#include "ajszettel.h"

#include "kern/ajs.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <QTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung(Rundenart art = Rundenart::Zwischenrunde)
{
    Veranstaltung v;
    v.regelwerk.wdsf = v.regelwerk.taf = "2027";
    Turnier t;
    t.id = 1;
    t.turnierform = "WDSF World Open";
    t.startgruppe = "Adult";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    for (int i = 1; i <= 7; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('A' + i - 1));
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    Runde r;
    r.art = art;
    r.zuQualifizieren = art == Rundenart::Zwischenrunde ? 6 : 0;
    for (int i = 1; i <= 8; ++i) {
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

const Regelwerk &wdsf()
{
    meldeTestRegelwerkeAn();
    const Regelwerk *r = findeRegelwerk(Verband::WDSF, "2027");
    if (!r)
        qFatal("WDSF-Regelwerk fehlt");
    return *r;
}

// Breaking mit Buchstaben, 8 Starter, 3 Wertungsrichter; die ersten beiden stehen gleich.
Veranstaltung breaking(const Regelwerk *&taf)
{
    meldeTestRegelwerkeAn();
    taf = findeRegelwerk(Verband::TAF, "2027");
    const Wettbewerbsart *art = taf ? taf->wettbewerbsart("Breaking Solo Girl") : nullptr;
    if (!art)
        qFatal("TAF-Regelwerk fehlt");
    Veranstaltung v = veranstaltung();
    Turnier &t = v.turniere[0];
    t.wettbewerbsart = art->name;
    t.turnierart = art->turnierarten.front().name;
    t.turnierform = art->turnierformen.front().kuerzel;
    t.startgruppe = art->startgruppen.empty() ? "" : art->startgruppen.back();
    t.startklasse = art->startklassen.empty() ? "" : art->startklassen.back();
    t.taenze = art->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
    t.wertungsrichterIds.resize(3);
    t.runden.clear();
    for (Meldung &m : t.meldungen)
        m.anwesenheit = Anwesenheit::Anwesend;
    std::string f;
    if (!legeErsteRundeAn(t, false, *taf, &f))
        qFatal("%s", f.c_str());
    for (int i = 1; i <= 8; ++i)
        for (int id = 1; id <= 3; ++id)
            setzeAjsWerte(t.runden[0].ajs, 0, 200 + i, id, {i <= 2 ? 1000 : 1000 - 100 * i, i <= 2 ? 400 : i == 3 ? 300 : i == 4 ? 200 : 50});
    return v;
}

// AJS 3.0 braucht acht Wertungsrichter, gleich große Gruppen und eine Toleranz.
void mitToleranz(Veranstaltung &v)
{
    Turnier &t = v.turniere[0];
    Wertungsrichter w;
    w.id = 8;
    w.kennung = "H";
    v.wertungsrichter.push_back(w);
    t.wertungsrichterIds.push_back(8);
    if (!stelleRundeAufAjsUm(t, 0, wdsf(), nullptr, "3.0"))
        qFatal("AJS 3.0 fehlt");
    AjsRunde &a = t.runden[0].ajs;
    a.toleranz = 100;
    a.gruppen = schlageAjsGruppenVor(t.wertungsrichterIds, static_cast<int>(a.regeln.gruppen.size()));
}

// Alle Werte je Paar gleich: `wert(i)` in Hundertsteln für das i-te Paar
template <typename F>
void fuelle(Turnier &t, F wert)
{
    Runde &r = t.runden[0];
    for (int tanz = 0; tanz < static_cast<int>(t.taenze.size()); ++tanz)
        for (int i = 0; i < static_cast<int>(r.startnummern.size()); ++i)
            for (int id : t.wertungsrichterIds)
                setzeAjsWerte(r.ajs, tanz, r.startnummern[static_cast<std::size_t>(i)], id, std::vector<int>(ajsSpalten(r.ajs, tanz).size(), wert(i)));
}

} // namespace

class TstAjslogik : public QObject {
    Q_OBJECT
private slots:
    // --- Festlegung
    void festlegungOhneAjs()
    {
        const Veranstaltung v = veranstaltung();
        const AjsFestlegung f(v.turniere[0], 0, wdsf());
        QCOMPARE(f.stand(), QStringLiteral("Die Runde wird mit Kreuzen bzw. Skating gewertet."));
        QCOMPARE(f.weiter().value_or(0), 6);
    }

    void festlegungSkating()
    {
        for (const bool finale : {false, true}) {
            Veranstaltung v = veranstaltung(finale ? Rundenart::Endrunde : Rundenart::Zwischenrunde);
            QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, wdsf()));
            const AjsFestlegung f(v.turniere[0], 0, wdsf());
            QVERIFY(f.skating() && f.eineGruppe() && !f.vorschlagSinnvoll());
            QCOMPARE(f.auswahl(), !finale);
            QCOMPARE(f.geltung().contains(QStringLiteral("zu Kreuzen")), !finale);
            QCOMPARE(f.geltung().contains(QStringLiteral("zu Plätzen")), finale);
            QVERIFY(f.geltung().endsWith(QStringLiteral("mit der Chairperson abstimmen.")));
            const int vorgabe = ajsKriterienvorgabe(f.regeln(), v.turniere[0].turnierform, ajsRundentypImTurnier(f.regeln(), v.turniere[0], 0));
            for (const int n : {1, 2, 4})
                QCOMPARE(f.kriterien(n).endsWith(QStringLiteral(" – Vorgabe")), n == vorgabe);
            v.turniere[0].wertungsrichterIds.clear(); // unvollständig, aber Gruppen gibt es hier nicht
            QVERIFY(!f.stand().startsWith(QStringLiteral("Festlegung vollständig")) && !f.vorschlagSinnvoll());
            QVERIFY(f.kriterien(2).startsWith(QStringLiteral("2 (TQ+PS · ")));
            QCOMPARE(f.weiter().value_or(0), finale ? 4 : 6); // ohne verlangte Kreuze die Hälfte
        }
    }

    void festlegungMitToleranz()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf(), nullptr, "3.0"));
        const AjsFestlegung f(t, 0, wdsf());
        QVERIFY(!f.skating() && !f.eineGruppe() && f.vorschlagSinnvoll());
        const AjsToleranzvorgabe vorgabe = ajsToleranzvorgabe(f.regeln(), t.turnierform, ajsRundentypImTurnier(f.regeln(), t, 0));
        QVERIFY(vorgabe.geltung && vorgabe.hundertstel > 0);
        QVERIFY(f.toleranz(vorgabe.hundertstel).endsWith(QStringLiteral(" (Vorgabe)")));
        QVERIFY(!f.toleranz(vorgabe.hundertstel + 1).contains(QStringLiteral("Vorgabe")));
        QVERIFY(f.geltung().contains(QStringLiteral(" Vorgabe der Toleranz: ")));
        QCOMPARE(f.ohneToleranz(), QStringLiteral("– bitte wählen –"));
        QVERIFY(!f.stand().startsWith(QStringLiteral("Festlegung vollständig")));
        t.runden[0].ajs.regeln.fassung = "alt"; // nicht mehr im Regelwerk: bleibt zur Auswahl
        QCOMPARE(AjsFestlegung(t, 0, wdsf()).fassungen().front(), std::string("alt"));
        t.runden[0].startnummern.resize(1);
        t.runden[0].zuQualifizieren = 0;
        QVERIFY(!AjsFestlegung(t, 0, wdsf()).weiter());
    }

    void festlegungBuchstaben()
    {
        const Regelwerk *taf = nullptr;
        const Veranstaltung v = breaking(taf);
        const AjsFestlegung f(v.turniere[0], 0, *taf);
        QVERIFY(f.geltung().startsWith(QStringLiteral("Jeder Wertungsrichter gibt Punkte und den Besten einen Buchstaben")));
        QCOMPARE(f.stand(), QStringLiteral("Festlegung vollständig."));
    }

    // --- Ergebnis
    void ergebnisOffen()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, wdsf()));
        const AjsErgebnistext e(v, v.turniere[0], v.turniere[0].runden[0]);
        QVERIFY(!e.auswertbar());
        QVERIFY(e.hinweise().startsWith(QStringLiteral("Noch nicht auswertbar:\n")));
        QCOMPARE(e.aufschluesselung(0), QString());
    }

    void ergebnisKreuzeUndPlaetze()
    {
        for (const bool finale : {false, true}) {
            Veranstaltung v = veranstaltung(finale ? Rundenart::Endrunde : Rundenart::Zwischenrunde);
            Turnier &t = v.turniere[0];
            QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf()));
            fuelle(t, [](int i) { return 900 - 10 * i; });
            const AjsErgebnistext e(v, t, t.runden[0]);
            QVERIFY2(e.auswertbar(), qPrintable(e.hinweise()));
            QCOMPARE(e.kopf().last(), finale ? QStringLiteral("Summe der Plätze") : QStringLiteral("Kreuze"));
            QCOMPARE(e.kopf().size(), 8);
            QCOMPARE(e.zeile(0).size(), 8);
            QCOMPARE(e.zeile(0).mid(0, 2), (QStringList{finale ? QStringLiteral("1.") : QStringLiteral("1.–6."), QStringLiteral("201")}));
            const QString text = e.aufschluesselung(0);
            QVERIFY2(text.startsWith(finale ? QStringLiteral("Paar 201: Platz 1., Summe der Plätze 5\n\n") : QStringLiteral("Paar 201: Platz 1.–6., ")), qPrintable(text));
            QVERIFY2(text.contains(finale ? QStringLiteral("A 9,0 → 1") : QStringLiteral("A 9,0 ✕")), qPrintable(text));
            QCOMPARE(text.contains(QStringLiteral(" (Solo): ")), finale);
            QVERIFY(!finale || e.aufschluesselung(7).contains(QStringLiteral("A 8,3 → 8")));
            QVERIFY(finale || e.aufschluesselung(7).contains(QStringLiteral("A 8,3  B 8,3"))); // ohne Kreuz
            QCOMPARE(e.aufschluesselung(8), QString());
            QCOMPARE(e.aufschluesselung(-1), QString());
        }
    }

    void ergebnisMitToleranz()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        mitToleranz(v);
        AjsRunde &a = t.runden[0].ajs;
        fuelle(t, [](int i) { return 900 - 25 * i; });
        setzeAjsWerte(a, 0, 201, a.gruppen[0][0], {500, 500});
        t.runden[0].ausfaelle = {{208, 0, Ausfallart::Aufgabe, false, {}}};
        const AjsErgebnistext e(v, t, t.runden[0]);
        QVERIFY2(e.auswertbar(), qPrintable(e.hinweise()));
        QCOMPARE(e.kopf().last(), QStringLiteral("Gesamt"));
        const QString text = e.aufschluesselung(0);
        QVERIFY2(text.contains(QStringLiteral("[5,00]")), qPrintable(text));
        QVERIFY(text.startsWith(QStringLiteral("Paar 201: Platz 1., ")) && text.contains(QStringLiteral("(Toleranz 1")));
        QVERIFY(text.endsWith(QStringLiteral("[ ] = außerhalb des Toleranzfensters gestrichen")));
        QVERIFY2(e.zeile(7)[0].endsWith(QStringLiteral(" (Rückzug)")), qPrintable(e.zeile(7)[0]));
        t.runden[0].ausfaelle[0].art = Ausfallart::Disqualifikation;
        QVERIFY(AjsErgebnistext(v, t, t.runden[0]).zeile(7)[0].endsWith(QStringLiteral(" (D)")));
    }

    void ergebnisBuchstaben()
    {
        const Regelwerk *taf = nullptr;
        const Veranstaltung v = breaking(taf);
        const AjsErgebnistext e(v, v.turniere[0], v.turniere[0].runden[0]);
        const QString text = e.aufschluesselung(0);
        QVERIFY2(text.contains(QStringLiteral(" (3 Stück), Summe der Punkte 30")), qPrintable(text));
        QVERIFY2(text.contains(QStringLiteral(": A A  B A  C A")), qPrintable(text));
    }

    // --- Zettel
    void wertePruefen()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf()));
        t.runden[0].ajs.kriterien = 2;
        const AjsRunde &a = t.runden[0].ajs;
        const std::vector<int> &nr = t.runden[0].startnummern;
        AjsZettel z(t, 0, 0, 1, 2);
        QCOMPARE(z.setzeWert(201, 1, QStringLiteral("85"), nr), QString());
        QCOMPARE(z.setzeWert(201, 0, QStringLiteral("9"), nr), QString());
        QCOMPARE(ajsWert(ajsWertung(a, 0, 201, 1), 0), 900); // die andere Spalte bleibt
        QCOMPARE(ajsWert(ajsWertung(a, 0, 201, 1), 1), 850);
        QCOMPARE(z.anzeige(QStringLiteral("85"), 1), QStringLiteral("8,5"));
        QCOMPARE(z.setzeWert(201, 0, QStringLiteral("abc"), nr), QStringLiteral("„abc“ ist keine Wertung."));
        QVERIFY(!z.setzeWert(201, 0, QStringLiteral("875"), nr).isEmpty());
        QCOMPARE(ajsWert(ajsWertung(a, 0, 201, 1), 0), 900);
        QCOMPARE(z.setzeWert(202, 0, QStringLiteral("9"), nr), QString()); // Auswahlrunde: doppelt ist erlaubt
        QCOMPARE(z.stand(v).left(41), QStringLiteral("13 Feld(er) dieses Zettels offen. Erlaubt"));
        t.runden[0].ausfaelle = {{208, 0, Ausfallart::Aufgabe, false, {}}};
        QVERIFY(z.stand(v).startsWith(QStringLiteral("11 Feld(er)")));
        QCOMPARE(z.setzeWert(201, 0, QString(), nr), QString());
        QCOMPARE(ajsWert(ajsWertung(a, 0, 201, 1), 0), -1);
        fuelle(t, [](int i) { return 900 - 10 * i; });
        QCOMPARE(z.stand(v), QStringLiteral("Zettel vollständig."));
    }

    void imFinaleJederWertEinmal()
    {
        Veranstaltung v = veranstaltung(Rundenart::Endrunde);
        Turnier &t = v.turniere[0];
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf()));
        const std::vector<int> &nr = t.runden[0].startnummern;
        AjsZettel z(t, 0, 0, 1, 2);
        QCOMPARE(z.setzeWert(201, 0, QStringLiteral("90"), nr), QString());
        QCOMPARE(z.setzeWert(201, 0, QStringLiteral("90"), nr), QString()); // noch einmal dasselbe Paar
        QCOMPARE(z.setzeWert(202, 0, QStringLiteral("90"), nr), QStringLiteral("9,0 hat schon Nr. 201. Im Finale bekommt jedes Paar einen eigenen Wert."));
        QCOMPARE(z.setzeWert(202, 1, QStringLiteral("90"), nr), QString());
        t.runden[0].ausfaelle = {{201, 0, Ausfallart::Aufgabe, false, {}}};
        QCOMPARE(z.setzeWert(202, 0, QStringLiteral("90"), nr), QString()); // tanzt nicht mehr
        QCOMPARE(z.setzeWert(203, 0, QStringLiteral("89"), nr), QString());
        QCOMPARE(z.setzeWert(204, 0, QStringLiteral("2"), nr), QString());
        QVERIFY(z.ausreisser(204, 0) && !z.ausreisser(203, 0));
    }

    void abzuege()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf(), nullptr, "3.0"));
        AjsZettel z(t, 0, 1, -1, 2);
        QCOMPARE(z.setzeAbzug(203, QStringLiteral("x"), {}), QStringLiteral("Abzug „x“ nicht lesbar."));
        QCOMPARE(z.setzeAbzug(203, QStringLiteral("150"), "Lift"), QString());
        QCOMPARE(ajsAbzug(t.runden[0].ajs, 1, 203), 1500);
        QCOMPARE(z.setzeAbzug(203, QString(), {}), QString());
        QCOMPARE(ajsAbzug(t.runden[0].ajs, 1, 203), 0);
        QVERIFY(z.stand(v).startsWith(QStringLiteral("Abzug der Chairperson je Paar und Tanz")));
    }

    void buchstabenstand()
    {
        const Regelwerk *taf = nullptr;
        Veranstaltung v = breaking(taf);
        Turnier &t = v.turniere[0];
        AjsZettel z(t, 0, 0, 1, 2);
        QVERIFY2(z.stand(v).startsWith(QStringLiteral("Zettel vollständig. Erlaubt: A, B, C, D")), qPrintable(z.stand(v)));
        QVERIFY2(z.stand(v).contains(QStringLiteral("Vergeben: 2 × A, 1 × B, 1 × C, 0 × D")), qPrintable(z.stand(v)));
        const QString f = z.setzeWert(203, 1, QStringLiteral("Q"), t.runden[0].startnummern);
        QVERIFY2(!f.isEmpty() && f != QStringLiteral("„Q“ ist keine Wertung."), qPrintable(f));
    }

    // --- Folgerunde
    void zahlGehtAuf()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf()));
        fuelle(t, [](int i) { return 900 - 10 * i; });
        const AjsFolgerunde f(t, 0, wdsf(), werteAjsRunde(t, t.runden[0]), 6);
        QCOMPARE(f.lage(), AjsFolgerunde::Lage::Klar);
        QCOMPARE(f.rundenart(6), Rundenart::Endrunde);
        QCOMPARE(f.rundenart(7), Rundenart::Zwischenrunde); // mehr nur, wenn ein Gleichstand dazu führt
    }

    // Nach AJS 3.0 kommen vor einer Zwischenrunde alle Gleichstehenden weiter, vor dem Finale entscheidet die Chairperson.
    void gleichstand()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        mitToleranz(v);
        fuelle(t, [](int i) { return i < 5 ? 900 - 25 * i : i < 7 ? 700 : 600; });
        const AjsAuswertung e = werteAjsRunde(t, t.runden[0]);
        QVERIFY(e.auswertbar);
        const AjsFolgerunde f(t, 0, wdsf(), e, 6);
        QCOMPARE(f.lage(), AjsFolgerunde::Lage::Gleichstand);
        QCOMPARE(f.wahl().alle, 7);
        QCOMPARE(f.wahl().ohne, 5);
        QCOMPARE(f.antwort(-1), -1);
        QCOMPARE(f.antwort(1), 1);
        QCOMPARE(f.antwort(0), 0);
        QCOMPARE(f.rundenart(7), Rundenart::Endrunde);
    }

    // Kämen alle weiter, schiede niemand aus: Das nimmt das Anlegen nicht an (Prüfrunde 3, WC3-1).
    void alleGehtNicht()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.runden[0].zuQualifizieren = 5;
        t.wertungsrichterIds.resize(3);
        normalisiere(t);
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf()));
        fuelle(t, [](int i) { return i < 5 ? 900 - 10 * i : 700; });
        const AjsFolgerunde f(t, 0, wdsf(), werteAjsRunde(t, t.runden[0]), 6);
        QCOMPARE(f.lage(), AjsFolgerunde::Lage::Gleichstand);
        QCOMPARE(f.wahl().alle, 0);
        QCOMPARE(f.wahl().ohne, 5);
        QCOMPARE(f.antwort(1), 0);
        QCOMPARE(f.antwort(-1), -1);
    }

    void alleWeiterVorDerZwischenrunde()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        mitToleranz(v);
        for (int i = 9; i <= 20; ++i) {
            Meldung m;
            m.starterId = i;
            m.startnummer = 200 + i;
            t.meldungen.push_back(m);
            t.runden[0].startnummern.push_back(m.startnummer);
        }
        fuelle(t, [](int i) { return i < 11 ? 900 - 25 * i : i < 13 ? 600 : 500; });
        const AjsFolgerunde f(t, 0, wdsf(), werteAjsRunde(t, t.runden[0]), 12);
        QCOMPARE(f.lage(), AjsFolgerunde::Lage::AlleWeiter);
        QCOMPARE(f.auswahl().mitAllen, 13);
        QCOMPARE(f.rundenart(13), Rundenart::Zwischenrunde);
    }

    void vermerke()
    {
        QCOMPARE(AjsFolgerunde::vermerkAlleWeiter(13), std::string("AJS: Gleichstand an der Grenze, alle Gleichstehenden kommen weiter (13 Paare, HB 3.11)"));
        QCOMPARE(AjsFolgerunde::vermerkGleichstand(5, false), std::string("AJS: Gleichstand an der Grenze, keines der gleichstehenden Paare kommt weiter (5 Paare)"));
        QCOMPARE(AjsFolgerunde::vermerkGleichstand(7, true), std::string("AJS: Gleichstand an der Grenze, alle Gleichstehenden kommen weiter (7 Paare)"));
    }

    void eigenerAblauf()
    {
        const Regelwerk *taf = nullptr;
        const Veranstaltung v = breaking(taf);
        const Turnier &t = v.turniere[0];
        const AjsFolgerunde f(t, 0, *taf, werteAjsRunde(t, t.runden[0]), 4);
        QCOMPARE(f.lage(), AjsFolgerunde::Lage::Klar);
        QCOMPARE(redanceGrenze(t, 0, *taf, 4), 4);
        QCOMPARE(redanceGrenze(veranstaltung().turniere[0], 0, wdsf(), 6), 6);
    }

    // Rückzug und Disqualifikation: was eingetragen wird und was der Turnierbericht dazu sagt.
    void ausfallEintragen()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QVERIFY(!trageAjsAusfallEin(t, t.runden[0], 202, 0, Ausfallart::Aufgabe, {})); // noch keine absolute Wertung
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf()));
        Runde &r = t.runden[0];
        QVERIFY(!trageAjsAusfallEin(t, r, 999, 0, Ausfallart::Aufgabe, {})); // nicht in der Runde
        QVERIFY(!trageAjsAusfallEin(t, r, 202, -1, Ausfallart::Aufgabe, {}));
        QVERIFY(!trageAjsAusfallEin(t, r, 202, 5, Ausfallart::Aufgabe, {})); // fünf Tänze: 0 bis 4
        QVERIFY(!trageAjsAusfallEin(t, r, 202, 0, Ausfallart::Disqualifikation, {}));
        QVERIFY(r.ausfaelle.empty());

        QCOMPARE(trageAjsAusfallEin(t, r, 202, 0, Ausfallart::Aufgabe, {}).value_or(""), std::string("AJS: Paar 202 zieht vor der Runde zurück"));
        QCOMPARE(trageAjsAusfallEin(t, r, 203, 4, Ausfallart::Aufgabe, {}).value_or(""), std::string("AJS: Paar 203 zieht ab Quickstep zurück"));
        QCOMPARE(trageAjsAusfallEin(t, r, 204, 0, Ausfallart::Disqualifikation, "Lift").value_or(""), std::string("AJS: Paar 204 disqualifiziert (Lift)"));
        QCOMPARE(r.ausfaelle.size(), std::size_t(3));
        QCOMPARE(r.ausfaelle[1].abTanz, 4);
    }

    void ausfallErsetzenUndZuruecknehmen()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QVERIFY(stelleRundeAufAjsUm(t, 0, wdsf()));
        Runde &r = t.runden[0];
        QVERIFY(trageAjsAusfallEin(t, r, 204, 0, Ausfallart::Disqualifikation, "Lift"));
        QVERIFY(!trageAjsAusfallEin(t, r, 204, 1, Ausfallart::Aufgabe, {})); // eine Entscheidung verschwindet nicht ohne Begründung
        QCOMPARE(r.ausfaelle[0].art, Ausfallart::Disqualifikation);
        QCOMPARE(trageAjsAusfallEin(t, r, 204, 1, Ausfallart::Aufgabe, "Verwechslung").value_or(""),
                 std::string("AJS, Nr. 204: Vermerk „Disqualifikation (Lift)“ ersetzt durch „Rückzug ab Tango (Verwechslung)“"));
        QCOMPARE(r.ausfaelle.size(), std::size_t(1));
        QVERIFY(!nimmAjsAusfallZurueck(r, 205, "Irrtum")); // nichts vermerkt
        QCOMPARE(nimmAjsAusfallZurueck(r, 204, {}).value_or(""), std::string("AJS: Rückzug von Paar 204 zurückgenommen"));
        QVERIFY(r.ausfaelle.empty());

        QVERIFY(trageAjsAusfallEin(t, r, 204, 0, Ausfallart::Disqualifikation, "Lift"));
        QVERIFY(!nimmAjsAusfallZurueck(r, 204, {}));
        QCOMPARE(nimmAjsAusfallZurueck(r, 204, "Irrtum").value_or(""),
                 std::string("AJS: Disqualifikation von Paar 204 (Lift) zurückgenommen. Begründung: Irrtum"));
        QVERIFY(r.ausfaelle.empty());
    }
};

QTEST_GUILESS_MAIN(TstAjslogik)
#include "tst_ajslogik.moc"
