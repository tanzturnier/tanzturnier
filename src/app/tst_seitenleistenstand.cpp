// Angaben je Turnierzeile der Seitenleiste und der Stand, den der native Rahmen bekommt.
#include "seitenleistenstand.h"
#include "sprache.h"

#include <QJsonArray>
#include <QTest>

using namespace tz;

namespace {

Turnier turnier(int id, const char *titel)
{
    Turnier t;
    t.id = id;
    t.titel = titel;
    t.taenze = {"SB"};
    t.wertungsrichterIds = {1, 2, 3};
    return t;
}

Meldung meldung(int starter, Anwesenheit a, Meldestatus s = Meldestatus::Regulaer)
{
    Meldung m;
    m.starterId = starter;
    m.anwesenheit = a;
    m.status = s;
    return m;
}

Runde vorrunde()
{
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.startnummern = {101, 102, 103};
    r.wertungen.assign(1, std::vector<std::vector<int>>(3, std::vector<int>(3, 0)));
    return r;
}

Runde endrunde()
{
    Runde r;
    r.art = Rundenart::Endrunde;
    r.startnummern = {101, 102};
    r.wertungen = {{{1, 1, 2}, {2, 2, 1}}};
    r.erfassteZettel = {1, 2, 3};
    return r;
}

// 0 nicht begonnen, 1 läuft, 2 abgeschlossen, 3 ausgefallen
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.titel = "Pokal";
    v.turniere = {turnier(5, "Hgr D Std"), turnier(6, "Hgr C Std"), turnier(7, "Hgr B Std"), turnier(8, "Hgr A Std")};
    v.turniere[0].meldungen = {meldung(1, Anwesenheit::Anwesend), meldung(2, Anwesenheit::FehltEntschuldigt), meldung(3, Anwesenheit::Offen),
                               meldung(4, Anwesenheit::Anwesend, Meldestatus::Abgemeldet)};
    v.turniere[1].runden = {vorrunde()};
    v.turniere[1].ablauf.zustand = Ablaufzustand::Laeuft;
    v.turniere[1].ablauf.schritt = Ablaufschritt::Wertung;
    v.turniere[2].runden = {endrunde()};
    v.turniere[2].ablauf.zustand = Ablaufzustand::Abgeschlossen;
    v.turniere[3].ablauf.zustand = Ablaufzustand::Ausgefallen;
    return v;
}

Leistenzeile seite(Seitenart a, const QString &titel, bool gewaehlt = false) { return {.art = a, .titel = titel, .gewaehlt = gewaehlt}; }
Leistenzeile zeile(int i, bool gewaehlt = false)
{
    return {.art = Seitenart::Turnier, .turnier = i, .titel = QStringLiteral("T%1").arg(i), .zusatz = QStringLiteral("z"), .hinweis = QStringLiteral("h"), .gewaehlt = gewaehlt};
}

QJsonArray abschnitte(const QJsonObject &o) { return o["abschnitte"].toArray(); }
QJsonObject abschnitt(const QJsonObject &o, const QString &id)
{
    for (const QJsonValue &a : abschnitte(o))
        if (a["id"].toString() == id)
            return a.toObject();
    return {};
}
QStringList feld(const QJsonObject &a, const QString &name)
{
    QStringList l;
    for (const QJsonValue &e : a["eintraege"].toArray())
        l << e[name].toString();
    return l;
}

} // namespace

class TestSeitenleistenstand : public QObject {
    Q_OBJECT
private slots:
    void nichtBegonnen()
    {
        Veranstaltung v = veranstaltung();
        Turnierzeile z = turnierzeile(v, 0, false);
        QCOMPARE(z.zustand, Turnierzustand::NichtBegonnen);
        QCOMPARE(z.rechts, QStringLiteral("1/3")); // Abgemeldete zählen nicht
        QCOMPARE(z.hinweis, QStringLiteral("noch nicht begonnen") + QStringLiteral(" – 1 von 3 anwesend, 1 als fehlend vermerkt"));
        v.turniere[0].uhrzeit = "14:30";
        QCOMPARE(turnierzeile(v, 0, false).rechts, QStringLiteral("14:30 · 1/3"));
    }

    // Vor dem Turniertag steht „0/3“ nur im Weg.
    void anwesenheitErstAmTurniertag()
    {
        Veranstaltung v = veranstaltung();
        for (Meldung &m : v.turniere[0].meldungen)
            m.anwesenheit = Anwesenheit::Offen;
        QCOMPARE(turnierzeile(v, 0, false).rechts, QString());
        QCOMPARE(turnierzeile(v, 0, true).rechts, QStringLiteral("0/3"));
        v.turniere[0].uhrzeit = "14:30";
        QCOMPARE(turnierzeile(v, 0, false).rechts, QStringLiteral("14:30"));
        v.turniere[0].meldungen.clear();
        QCOMPARE(turnierzeile(v, 0, true).rechts, QStringLiteral("14:30"));
        QCOMPARE(turnierzeile(v, 0, true).hinweis, QStringLiteral("noch nicht begonnen") + QStringLiteral(" – 0 von 0 anwesend"));
    }

    void laufend()
    {
        const Turnierzeile z = turnierzeile(veranstaltung(), 1, true);
        QCOMPARE(z.zustand, Turnierzustand::Laeuft);
        QCOMPARE(z.rechts, QStringLiteral("VR: 3"));
        QVERIFY2(z.hinweis.endsWith(QStringLiteral(" – Vorrunde mit 3")), qPrintable(z.hinweis));
    }

    // Ergebnis steht, das Turnierende fehlt noch: rechts „fertig“, was offen ist, im Hinweis.
    void endeOffen()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[2].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[2].ablauf.schritt = Ablaufschritt::Turnierende;
        const Turnierzeile z = turnierzeile(v, 2, true);
        QCOMPARE(z.zustand, Turnierzustand::Abgeschlossen);
        QCOMPARE(z.rechts, QStringLiteral("fertig"));
        QCOMPARE(z.hinweis, QStringLiteral("fertig") + QStringLiteral(" · ") + QStringLiteral("Turnierende offen"));
    }

    void mitgefuehrt()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[1].kombination.mitTurnierIds = {5};
        v.turniere[1].titel = "Führendes";
        const Turnierzeile z = turnierzeile(v, 0, true);
        QVERIFY2(z.hinweis.endsWith(QStringLiteral(" – tanzt gemeinsam mit „Führendes“")), qPrintable(z.hinweis));
        QCOMPARE(z.rechts, QStringLiteral("kombiniert"));

        // Auch vor dem Start: keine eigene Anwesenheit, die zählt beim führenden.
        v.turniere[1] = turnier(6, "Führendes");
        v.turniere[1].kombination.mitTurnierIds = {5};
        QCOMPARE(turnierzeile(v, 0, true).zustand, Turnierzustand::NichtBegonnen);
        QCOMPARE(turnierzeile(v, 0, true).rechts, QStringLiteral("kombiniert"));
    }

    void gruppenAufUndZu_data()
    {
        QTest::addColumn<QString>("schluessel");
        QTest::addColumn<int>("wunsch"); // -1 keiner
        QTest::addColumn<bool>("turniertag");
        QTest::addColumn<int>("gruppen");
        QTest::addColumn<int>("turniere");
        QTest::addColumn<bool>("offen");
        QTest::newRow("läuft") << "laeuft" << -1 << true << 3 << 99 << true;
        QTest::newRow("als Nächstes") << "naechste" << -1 << true << 3 << 99 << true;
        QTest::newRow("läuft, vom Nutzer zu") << "laeuft" << 0 << true << 3 << 99 << false;
        QTest::newRow("erledigt am Turniertag") << "erledigt" << -1 << true << 3 << 9 << false;
        QTest::newRow("erledigt, vom Nutzer auf") << "erledigt" << 1 << true << 3 << 9 << true;
        QTest::newRow("Vorbereitung, überschaubar") << "2027-03-01" << -1 << false << 3 << 40 << true;
        QTest::newRow("Vorbereitung, viele") << "2027-03-01" << -1 << false << 3 << 41 << false;
        QTest::newRow("Vorbereitung, viele an einem Tag") << "2027-03-01" << -1 << false << 1 << 41 << true;
        QTest::newRow("einzige Gruppe am Turniertag") << "2027-03-01" << -1 << true << 1 << 9 << false;
    }
    void gruppenAufUndZu()
    {
        QFETCH(QString, schluessel);
        QFETCH(int, wunsch);
        QFETCH(bool, turniertag);
        QFETCH(int, gruppen);
        QFETCH(int, turniere);
        QHash<QString, bool> w{{QStringLiteral("andere"), !wunsch}};
        if (wunsch >= 0)
            w.insert(schluessel, wunsch == 1);
        QTEST(gruppeOffen(schluessel, w, turniertag, gruppen, turniere), "offen");
    }

    void turniereImRahmen()
    {
        Leisteninhalt l;
        l.gruppen = {{.schluessel = QStringLiteral("laeuft"), .titel = QStringLiteral("LÄUFT"), .offen = false, .zeilen = {zeile(1)}},
                     {.schluessel = QStringLiteral("erledigt"), .titel = QStringLiteral("ERLEDIGT"), .offen = false, .zeilen = {zeile(2), zeile(3, true)}},
                     {.schluessel = QStringLiteral("2027-03-01"), .titel = QStringLiteral("1.3."), .offen = true, .zeilen = {zeile(0), zeile(9), zeile(-1)}},
                     {.schluessel = QStringLiteral("2027-03-02"), .titel = QStringLiteral("2.3."), .offen = true, .zeilen = {}}};
        const QJsonObject o = seitenleistenstand(veranstaltung(), l);
        QCOMPARE(o["titel"].toString(), QStringLiteral("Pokal"));
        QCOMPARE(o["auswahl"].toString(), QStringLiteral("turnier:3"));
        QCOMPARE(abschnitte(o).size(), 5); // ohne die leere Gruppe, mit „schnell“ und „stammdaten“

        const QJsonObject laeuft = abschnitt(o, QStringLiteral("gruppe:laeuft"));
        QVERIFY(laeuft["offen"].toBool() && !laeuft["klappbar"].toBool() && !laeuft["fuss"].toBool());
        QCOMPARE(laeuft["titel"].toString(), QStringLiteral("LÄUFT"));
        QCOMPARE(laeuft["symbol"].toString(), QStringLiteral("calendar"));
        QCOMPARE(laeuft["eintraege"].toArray().at(0).toObject(),
                 (QJsonObject{{"id", "turnier:1"}, {"titel", "T1"}, {"symbol", "circle.inset.filled"}, {"zusatz", "z"}, {"hinweis", "h"}, {"zustand", "laeuft"}}));

        const QJsonObject erledigt = abschnitt(o, QStringLiteral("gruppe:erledigt"));
        QVERIFY(!erledigt["offen"].toBool() && erledigt["klappbar"].toBool());
        QCOMPARE(erledigt["symbol"].toString(), QStringLiteral("checkmark"));
        QCOMPARE(feld(erledigt, "zustand"), QStringList({"erledigt", "ausgefallen"}));
        QCOMPARE(feld(erledigt, "symbol"), QStringList({"checkmark.circle.fill", "xmark.circle"}));

        const QJsonObject tag = abschnitt(o, QStringLiteral("gruppe:2027-03-01"));
        QVERIFY(tag["offen"].toBool() && tag["klappbar"].toBool());
        QCOMPARE(feld(tag, "zustand"), QStringList({"bereit", "bereit", "bereit"})); // auch ein Turnier, das es nicht mehr gibt
        QCOMPARE(feld(tag, "symbol"), QStringList({"circle", "circle", "circle"}));
    }

    void seitenUndFenster()
    {
        Leisteninhalt l;
        l.fenster = {QStringLiteral("A"), QStringLiteral("B")};
        l.schnell = {seite(Seitenart::Uebersicht, "Ü"), seite(Seitenart::Zeitplan, "Z"), seite(Seitenart::Video, "V"), seite(Seitenart::Personalplan, "P"), seite(Seitenart::Starter, "S")};
        l.stammdaten = {seite(Seitenart::Veranstaltung, "V", true), seite(Seitenart::Turniere, "T"),    seite(Seitenart::Flaechen, "F"),
                        seite(Seitenart::Wertungsrichter, "W"),     seite(Seitenart::Offizielle, "O"), seite(Seitenart::Panels, "P")};
        QJsonObject o = seitenleistenstand(veranstaltung(), l);
        QCOMPARE(o["auswahl"].toString(), QStringLiteral("seite:%1").arg(int(Seitenart::Veranstaltung)));
        QStringList ids;
        for (const QJsonValue &a : abschnitte(o))
            ids << a["id"].toString();
        QCOMPARE(ids, QStringList({"fenster", "schnell", "stammdaten"}));

        const QJsonObject fenster = abschnitt(o, QStringLiteral("fenster"));
        QCOMPARE(fenster["titel"].toString(), QStringLiteral("Geöffnete Fenster"));
        QCOMPARE(feld(fenster, "id"), QStringList({"fenster:0", "fenster:1"}));
        QCOMPARE(feld(fenster, "titel"), QStringList({"A", "B"}));
        QCOMPARE(feld(fenster, "symbol"), QStringList({"macwindow", "macwindow"}));
        QVERIFY(!fenster["fuss"].toBool() && !fenster["klappbar"].toBool() && fenster["offen"].toBool());

        const QJsonObject schnell = abschnitt(o, QStringLiteral("schnell"));
        QVERIFY(schnell["fuss"].toBool() && !schnell["klappbar"].toBool() && schnell["offen"].toBool());
        QCOMPARE(feld(schnell, "symbol"), QStringList({"chart.bar", "clock", "video", "person.badge.clock", "person.2"}));
        QCOMPARE(feld(schnell, "zustand"), QStringList({"", "", "", "", ""}));

        QJsonObject stammdaten = abschnitt(o, QStringLiteral("stammdaten"));
        QVERIFY(stammdaten["fuss"].toBool() && stammdaten["klappbar"].toBool() && !stammdaten["offen"].toBool());
        QCOMPARE(stammdaten["titel"].toString(), QStringLiteral("Stammdaten"));
        QCOMPARE(stammdaten["symbol"].toString(), QStringLiteral("folder"));
        QCOMPARE(feld(stammdaten, "symbol"),
                 QStringList({"calendar", "trophy", "square.dashed", "checklist", "person.badge.key", "rectangle.3.group"}));
        l.stammdatenOffen = true;
        QVERIFY(abschnitt(seitenleistenstand(veranstaltung(), l), QStringLiteral("stammdaten"))["offen"].toBool());
    }

    // „Alle Tage“ und ein Tag: nichts zu wählen.
    void filterNurMitAuswahl()
    {
        Leisteninhalt l;
        l.filter = {{.id = QStringLiteral("tag"), .titel = QStringLiteral("Tag"), .wahl = 0, .optionen = {"Alle", "Sa"}},
                    {.id = QStringLiteral("flaeche"), .titel = QStringLiteral("Fläche"), .wahl = 2, .optionen = {"Alle", "A", "B"}}};
        const QJsonArray f = seitenleistenstand(veranstaltung(), l)["filter"].toArray();
        QCOMPARE(f.size(), 1);
        QCOMPARE(f.at(0).toObject(), (QJsonObject{{"id", "flaeche"}, {"titel", "Fläche"}, {"wahl", 2}, {"optionen", QJsonArray{"Alle", "A", "B"}}}));
    }
};

QTEST_GUILESS_MAIN(TestSeitenleistenstand)
#include "tst_seitenleistenstand.moc"
