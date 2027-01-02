// Was das Steuerfenster der Videoausgabe zur Wahl stellt (videoauswahl.h) und welche Vorlage gilt
// (videovorlagenwahl.h).
#include "videoauswahl.h"
#include "videovorlagenwahl.h"

#include "daten/regelwerkdatei.h"
#include "demodaten.h"
#include "videolagen.h"

#include <QtTest>

#include <algorithm>

using namespace tz;
using Nummern = std::vector<int>;

namespace {

Veranstaltung lage(const QStringList &namen)
{
    Veranstaltung v = druckDemo();
    for (const QString &n : namen) {
        QString grund;
        if (!stelleVideolage(v, n, QDateTime(QDate(2027, 3, 13), QTime(12, 0)), &grund))
            qFatal("%s", qPrintable(n + u' ' + grund));
    }
    return v;
}

void laeuft(Turnier &t, int runde = -1)
{
    t.ablauf = {};
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.runde = runde;
}

Videovorlage vorlage(const char *kennung, const char *name = "")
{
    Videovorlage v;
    v.kennung = QString::fromLatin1(kennung);
    v.name = QString::fromLatin1(name);
    return v;
}

} // namespace

class TestVideoauswahl : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { QVERIFY(meldeMitgelieferteRegelwerkeAn(nullptr, QStringLiteral(TZ_REGELWERK_ORDNER)) > 0); }

    void paareDerRunde()
    {
        Veranstaltung v = druckDemo();
        Turnier &t = v.turniere[0];
        std::reverse(t.runden[1].startnummern.begin(), t.runden[1].startnummern.end());
        QCOMPARE(videoPaare(v, t, &t.runden[1], 0), (Nummern{11, 12, 13, 14, 15, 16}));
        // Ohne Runde die startenden Meldungen.
        t.meldungen[0].status = Meldestatus::Abgemeldet;
        QCOMPARE(videoPaare(v, t, nullptr, 0), (Nummern{12, 13, 14, 15, 16, 17, 18, 19}));
        v.starter[2].gesperrt = true;
        QCOMPARE(videoPaare(v, t, &t.runden[1], 0), (Nummern{11, 12, 14, 15, 16}));
    }

    void paareInAuftrittsfolge()
    {
        Veranstaltung v = druckDemo();
        Turnier &t = v.turniere[0];
        Runde &r = t.runden[1];
        r.solotaenze = {"Tango"};
        r.auslosung = t.runden[0].auslosung;
        r.auslosung.gruppen.assign(5, {r.startnummern});
        r.auslosung.gruppen[1] = {{14}, {11}, {16}, {12}, {15}, {13}};
        QCOMPARE(videoPaare(v, t, &r, 0), (Nummern{11, 12, 13, 14, 15, 16}));
        QCOMPARE(videoPaare(v, t, &r, 1), (Nummern{14, 11, 16, 12, 15, 13}));
        Rundenausfall a;
        a.startnummer = 16;
        a.abTanz = 1;
        r.ausfaelle = {a}; // ausgefallen: hinten wählbar
        QCOMPARE(videoPaare(v, t, &r, 1), (Nummern{14, 11, 12, 15, 13, 16}));
    }

    void offizielle()
    {
        Veranstaltung v = druckDemo();
        Turnier &t = v.turniere[0];
        QCOMPARE(videoOffizielle(v, t, nullptr), (Nummern{1, 2, 3, -1, -2, -3, -4, -5}));
        t.rollen.beisitzerIds = {2, 1, 99}; // schon als Turnierleiter genannt, unbekannt
        t.rollen.chairmanId = 3;
        t.runden[1].wertungsrichterIds = {7, 2, 98};
        QCOMPARE(videoOffizielle(v, t, &t.runden[1]), (Nummern{1, 2, 3, -7, -2}));
    }

    void plaetze()
    {
        Veranstaltung v = druckDemo();
        const Videoplaetze p = videoPlaetze(v, v.turniere[0]);
        QCOMPARE(p.liste.size(), 9);
        QCOMPARE(p.liste.last().zeile, 0); // der Sieger zuletzt
        QCOMPARE(p.liste.last().platz, QStringLiteral("1."));
        QVERIFY(p.liste.last().name.contains(QStringLiteral("Berger")));
        QCOMPARE(p.liste.at(p.vorgabe).platz, QStringLiteral("6.")); // die Endrunde beginnt mit Platz 6
        // Solange das Ergebnis nicht steht, verrät die Liste nichts.
        const Veranstaltung offen = lage({QStringLiteral("letzter Tanz offen")});
        QVERIFY(videoPlaetze(offen, offen.turniere[0]).liste.isEmpty());
        const Veranstaltung ohne = lage({QStringLiteral("Disqualifikation in der Endrunde")});
        QVERIFY(videoPlaetze(ohne, ohne.turniere[0]).liste.size() < 9);
    }

    void runden()
    {
        Turnier t = druckDemo().turniere[0];
        QCOMPARE(vorgabeRunde(t), 1);
        QCOMPARE(laufendeRunde(t), 1);
        laeuft(t, 0);
        QCOMPARE(vorgabeRunde(t), 0);
        QCOMPARE(laufendeRunde(t), 0);
        t.ablauf.runde = 5; // angekündigt, noch nicht angelegt
        QCOMPARE(vorgabeRunde(t), 1);
        QCOMPARE(laufendeRunde(t), -1);
        t.runden.clear();
        QCOMPARE(vorgabeRunde(t), -1);
        QCOMPARE(laufendeRunde(t), -1);
    }

    void laufendesTurnier()
    {
        Veranstaltung v = druckDemo();
        v.turniere.push_back(v.turniere[1]);
        v.turniere[2].id = 3;
        v.turniere[2].flaecheId = 2;
        for (Turnier &t : v.turniere) {
            t.ablauf = {};
            t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        }
        const auto alle = [](const Turnier &) { return true; };
        const auto flaeche2 = [](const Turnier &t) { return t.flaecheId == 2; };
        QCOMPARE(anderesLaufendesTurnier(v, v.turniere[0], alle), -1);
        laeuft(v.turniere[1]);
        laeuft(v.turniere[2]);
        QCOMPARE(anderesLaufendesTurnier(v, v.turniere[0], alle), 1);
        QCOMPARE(anderesLaufendesTurnier(v, v.turniere[0], flaeche2), 2);
        QCOMPARE(anderesLaufendesTurnier(v, v.turniere[0], [](const Turnier &) { return false; }), 1);
        QCOMPARE(anderesLaufendesTurnier(v, v.turniere[1], flaeche2), -1); // das gewählte läuft selbst
    }

    void tafelObenLinks()
    {
        using Art = Tafelstand::Art;
        Veranstaltung v = druckDemo();
        laeuft(v.turniere[0], 1);
        QCOMPARE(tafelstand(v, 1, 1).art, Art::Aktuell);
        const Tafelstand runde = tafelstand(v, 1, 0);
        QCOMPARE(runde.art, Art::AndereRunde);
        QCOMPARE(runde.laeuft, videoRundenName(v, v.turniere[0], 1));
        QCOMPARE(tafelstand(v, 77, 0).art, Art::TurnierWeg);
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(tafelstand(v, 1, 1).art, Art::Beendet);
        laeuft(v.turniere[1]);
        const Tafelstand anderes = tafelstand(v, 1, 1);
        QCOMPARE(anderes.art, Art::AnderesTurnier);
        QCOMPARE(anderes.laeuft, videoTurnierName(v.turniere[1]));
        v.turniere[1].flaecheId = 2; // läuft auf einer anderen Fläche
        QCOMPARE(tafelstand(v, 1, 1).art, Art::Beendet);
    }

    void geltendeVorlage()
    {
        const auto kennt = [](const QString &k) { return k == QLatin1String("a") || k == QLatin1String("b"); };
        const QString a = QStringLiteral("a"), b = QStringLiteral("b"), weg = QStringLiteral("weg");
        Turnier t;
        QCOMPARE(geltendeVideovorlage(nullptr, a, kennt), a);
        QCOMPARE(geltendeVideovorlage(&t, a, kennt), a);
        QCOMPARE(geltendeVideovorlage(&t, weg, kennt), QString());
        t.videovorlage = "b";
        QCOMPARE(geltendeVideovorlage(&t, a, kennt), b);
        t.videovorlage = "gelöscht";
        QCOMPARE(geltendeVideovorlage(&t, a, kennt), a);
        t.videovorlage = "-"; // ausdrücklich ohne
        QCOMPARE(geltendeVideovorlage(&t, a, kennt), QString());
    }

    void aenderungenAusDemEditor()
    {
        const QList<Videovorlage> anfang = {vorlage("a", "alt"), vorlage("b"), vorlage("c", "alt")};
        // Inzwischen kam von einem anderen Arbeitsplatz „d“ dazu, und „c“ heißt anders.
        const QList<Videovorlage> jetzt = {vorlage("a", "alt"), vorlage("b"), vorlage("c", "von dort"), vorlage("d")};
        const QList<Videovorlage> ergebnis = {vorlage("a", "neu"), vorlage("c", "alt"), vorlage("e")};
        const QList<Videovorlage> soll = {vorlage("a", "neu"), vorlage("c", "von dort"), vorlage("d"), vorlage("e")};
        QCOMPARE(mitAenderungen(jetzt, anfang, ergebnis), soll);
        QCOMPARE(mitAenderungen(jetzt, anfang, anfang), jetzt);
    }
};

QTEST_GUILESS_MAIN(TestVideoauswahl)
#include "tst_videoauswahl.moc"
