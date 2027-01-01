// Absolute Wertung (WDSF AJS, Verfahren "ajs-3"): Testvektoren und Grenzfälle.
// Testdaten: tests/daten/ajs/testvektoren.json – ERFUNDEN (synthetisch).
// Soll ist `erwartet_regel` (Fenster um den eigenen Median); `erwartet_vorlage`
// dient nur dem Nachweis, dass ab Startplatz 7 NICHT wie die QF/SF-Vorlage
// gerechnet wird (Entscheidung des Nutzers 2026-12-19 zu Frage A1).
#include "testregelwerk.h"

#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/freigabe.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/uebersicht.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>

#ifndef TZ_AJS_DATEN
#error "TZ_AJS_DATEN fehlt (tests/CMakeLists.txt)"
#endif

using namespace tz;

namespace {

const Regelwerk &wdsf()
{
    meldeTestRegelwerkeAn();
    const Regelwerk *r = findeRegelwerk(Verband::WDSF, "2027");
    if (!r)
        qFatal("WDSF 2027 nicht geladen");
    return *r;
}

int hundertstel(double punkte) { return static_cast<int>(std::lround(punkte * 100)); }
int wrId(const QString &kennung) { return kennung.at(0).unicode() - 'A' + 1; }

QJsonArray vektoren()
{
    QFile f(QStringLiteral(TZ_AJS_DATEN));
    if (!f.open(QIODevice::ReadOnly))
        qFatal("Testvektoren nicht lesbar");
    return QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("vektoren")).toArray();
}

// Baut die AJS-Runde eines Testvektors.
AjsRunde rundeAus(const QJsonObject &v, std::vector<int> &nummern)
{
    AjsRunde a;
    a.regeln = wdsf().regeln.ajs;
    a.toleranz = hundertstel(v.value(QStringLiteral("toleranz")).toDouble());
    a.gruppen.resize(2);
    const QJsonObject komp = v.value(QStringLiteral("komponenten")).toObject();
    for (auto it = komp.begin(); it != komp.end(); ++it)
        a.gruppen[it.value().toString() == QLatin1String("TQ+PS") ? 0 : 1].push_back(wrId(it.key()));
    for (const auto &x : v.value(QStringLiteral("tanzarten")).toArray())
        a.tanzarten.push_back(x.toString() == QLatin1String("solo") ? AjsTanzart::Solo : AjsTanzart::Gruppe);
    nummern.clear();
    for (const auto &x : v.value(QStringLiteral("startnummern")).toArray())
        nummern.push_back(x.toInt());
    const QJsonArray taenze = v.value(QStringLiteral("wertungen")).toArray();
    for (int ti = 0; ti < taenze.size(); ++ti) {
        const QJsonObject t = taenze[ti].toObject();
        for (auto p = t.begin(); p != t.end(); ++p) {
            const QJsonObject m = p.value().toObject();
            for (auto w = m.begin(); w != m.end(); ++w) {
                if (w.value().isArray())
                    setzeAjsWertung(a, ti, p.key().toInt(), wrId(w.key()), hundertstel(w.value().toArray()[0].toDouble()),
                                    hundertstel(w.value().toArray()[1].toDouble()));
                else
                    setzeAjsWertung(a, ti, p.key().toInt(), wrId(w.key()), hundertstel(w.value().toDouble()));
            }
        }
    }
    return a;
}

// Ein Paar, ein Gruppentanz: Gruppe A (TQ+PS) und B (MM+CP) mit je n WR.
AjsRunde einTanz(const std::vector<double> &a, const std::vector<double> &b, double toleranz = 1.0)
{
    AjsRunde r;
    r.regeln = wdsf().regeln.ajs;
    r.toleranz = hundertstel(toleranz);
    r.gruppen.resize(2);
    int id = 1;
    for (double x : a) {
        r.gruppen[0].push_back(id);
        setzeAjsWertung(r, 0, 1, id++, hundertstel(x));
    }
    for (double x : b) {
        r.gruppen[1].push_back(id);
        setzeAjsWertung(r, 0, 1, id++, hundertstel(x));
    }
    return r;
}

} // namespace

class TstAjs : public QObject
{
    Q_OBJECT
private slots:
    void regeldatei()
    {
        const AjsRegeln &g = wdsf().regeln.ajs;
        QVERIFY(g.vorhanden);
        QCOMPARE(g.fassung, std::string("3.0"));
        QCOMPARE(g.verfahren, std::string("ajs-3"));
        QCOMPARE(g.komponenten.size(), std::size_t(4));
        QCOMPARE(g.toleranzen, (std::vector<int>{80, 100, 120, 130, 150, 180, 200}));
        QCOMPARE(g.wertungsrichter, (std::vector<int>{8, 10, 12}));
        QCOMPARE(g.finaleTanzfolge.size(), std::size_t(5));
        QCOMPARE(g.finaleTanzfolge[1], std::string("solo"));
        QVERIFY(!wdsf().regeln.schalter.redance); // entfällt (Nutzer 2026-12-20)
        // DTV-Fassungen bekommen kein AJS.
        QVERIFY(!tso().regeln.ajs.vorhanden);
    }

    void unbekanntesVerfahrenWirdAbgelehnt()
    {
        QFile f(QStringLiteral(TZ_REGELWERK_ORDNER "/wdsf-2027.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QByteArray j = f.readAll();
        j.replace("\"ajs-3\"", "\"ajs-4\"");
        Regelwerk r;
        QString fehler;
        QVERIFY(!ladeRegelwerk(j, r, &fehler));
        QVERIFY2(fehler.contains(QStringLiteral("ajs-4")) && fehler.contains(QStringLiteral("nicht umgesetzt")), qPrintable(fehler));
        // Auch in einer Runde: nie stillschweigend anders rechnen.
        AjsRunde a = einTanz({8, 8, 8, 8}, {8, 8, 8, 8});
        a.regeln.verfahren = "ajs-4";
        const AjsAuswertung e = werteAjs(a, {1}, 1);
        QVERIFY(!e.auswertbar);
        QVERIFY(e.fehler.front().find("nicht umgesetzt") != std::string::npos);
    }

    void testvektoren_data()
    {
        QTest::addColumn<int>("index");
        const QJsonArray v = vektoren();
        for (int i = 0; i < v.size(); ++i)
            QTest::newRow(qPrintable(v[i].toObject().value(QStringLiteral("titel")).toString())) << i;
    }
    void testvektoren()
    {
        QFETCH(int, index);
        const QJsonObject v = vektoren()[index].toObject();
        std::vector<int> nummern;
        AjsRunde a = rundeAus(v, nummern);
        AjsAuswertung e = werteAjs(a, nummern, 5);
        if (!e.vollstaendig) {
            // Der HF-Vektor enthält absichtlich eine leere Wertung (Vorlage: zählt
            // als 0). Hier zählt sie NICHT als 0 – die Runde ist gesperrt
            // (Annahme AJS-A5). Mit dem kleinsten zulässigen Wert 1,00 nachgetragen
            // liegt sie wie die 0 außerhalb des Fensters, und das Soll gilt wieder.
            QVERIFY(!e.auswertbar);
            QVERIFY(e.fehler.front().find("1 Wertung(en) fehlen") == 0);
            int nachgetragen = 0;
            for (int ti = 0; ti < 5; ++ti)
                for (int n : nummern)
                    for (const auto &gr : a.gruppen)
                        for (int id : gr)
                            if (!ajsWertung(a, ti, n, id)) {
                                setzeAjsWertung(a, ti, n, id, 100);
                                ++nachgetragen;
                            }
            QCOMPARE(nachgetragen, 1);
            e = werteAjs(a, nummern, 5);
        }
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        const QJsonObject soll = v.value(QStringLiteral("erwartet_regel")).toObject();
        const QJsonArray tanz = soll.value(QStringLiteral("tanz")).toArray();
        for (int ti = 0; ti < 5; ++ti)
            for (std::size_t pi = 0; pi < nummern.size(); ++pi)
                QCOMPARE(e.paare[pi].taenze[static_cast<std::size_t>(ti)].summe, tanz[ti].toArray()[static_cast<int>(pi)].toInt());
        for (std::size_t pi = 0; pi < nummern.size(); ++pi) {
            QCOMPARE(e.paare[pi].gesamt, soll.value(QStringLiteral("summe")).toArray()[static_cast<int>(pi)].toInt());
            QCOMPARE(e.paare[pi].platz.von, soll.value(QStringLiteral("rang")).toArray()[static_cast<int>(pi)].toInt());
        }
    }

    // Ab Startplatz 7 rechnet die QF/SF-Vorlage gegen den Median von Platz 6.
    // Das Programm rechnet die Regel: Paar 7 hat die Regel-Summe, nicht die Vorlage.
    void nichtWieVorlageAbPaar7()
    {
        const QJsonArray v = vektoren();
        int geprueft = 0;
        for (const auto &x : v) {
            const QJsonObject o = x.toObject();
            if (o.value(QStringLiteral("startnummern")).toArray().size() <= 6)
                continue;
            std::vector<int> nummern;
            const AjsAuswertung e = werteAjs(rundeAus(o, nummern), nummern, 5);
            const int regel = o.value(QStringLiteral("erwartet_regel")).toObject().value(QStringLiteral("summe")).toArray()[6].toInt();
            const int vorlage = o.value(QStringLiteral("erwartet_vorlage")).toObject().value(QStringLiteral("summe")).toArray()[6].toInt();
            QVERIFY(regel != vorlage);
            QCOMPARE(e.paare[6].gesamt, regel);
            QVERIFY(e.paare[6].gesamt != vorlage);
            // Paare 1–6 sind in Regel und Vorlage gleich.
            for (int i = 0; i < 6; ++i)
                QCOMPARE(e.paare[static_cast<std::size_t>(i)].gesamt,
                         o.value(QStringLiteral("erwartet_vorlage")).toObject().value(QStringLiteral("summe")).toArray()[i].toInt());
            ++geprueft;
        }
        QCOMPARE(geprueft, 2);
    }

    void wertGenauAufDerGrenze()
    {
        // m = 8, T = 1: 7 (= m − T) zählt mit, 10 wird gestrichen → (7+8+8+8+8,5)/5 = 7,9
        const AjsAuswertung e = werteAjs(einTanz({7, 8, 8, 8, 8.5, 10}, {8.75, 7.75, 9.25, 8.75, 8.25, 7.75}), {1}, 1);
        QVERIFY(e.auswertbar);
        const AjsKomponentenergebnis &tq = e.paare[0].taenze[0].komponenten[0];
        QCOMPARE(tq.ergebnis, 7900);
        QCOMPARE(tq.median2, 1600);
        QVERIFY(!tq.gestrichen[0]);
        QVERIFY(tq.gestrichen[5]);
        QCOMPARE(e.paare[0].taenze[0].summe, 32634);
        // Grenze exakt m + T: 9 bei m = 8 zählt ebenfalls.
        const AjsAuswertung f = werteAjs(einTanz({8, 8, 9, 7}, {8, 8, 8, 8}), {1}, 1);
        QCOMPARE(f.paare[0].taenze[0].komponenten[0].ergebnis, 8000);
    }

    void rundungHalbVonNullWeg()
    {
        // im Fenster 8; 8; 8; 8,25 → 8,0625 → 8,063 (nicht 8,062)
        const AjsAuswertung e = werteAjs(einTanz({8, 8, 8, 8.25, 5, 10}, {9, 9.25, 8, 9.5, 9.75, 9}), {1}, 1);
        QCOMPARE(e.paare[0].taenze[0].komponenten[0].ergebnis, 8063);
        QCOMPARE(e.paare[0].taenze[0].komponenten[1].ergebnis, 9300);
        QCOMPARE(e.paare[0].taenze[0].summe, 34726);
    }

    void rueckfallMittelAller()
    {
        const AjsAuswertung e = werteAjs(einTanz({2, 2, 2, 9, 9, 9}, {8.75, 8.75, 7.5, 7.75, 8.25, 7.5}), {1}, 1);
        const AjsKomponentenergebnis &tq = e.paare[0].taenze[0].komponenten[0];
        QVERIFY(tq.rueckfall);
        QCOMPARE(tq.ergebnis, 5500);
        QCOMPARE(e.paare[0].taenze[0].komponenten[1].ergebnis, 8083);
        QCOMPARE(e.paare[0].taenze[0].summe, 27166);
    }

    void gleichstandGeteiltUndGrenze()
    {
        AjsRunde a = einTanz({8, 8, 8, 8}, {8, 8, 8, 8});
        for (int id = 1; id <= 8; ++id) {
            setzeAjsWertung(a, 0, 2, id, 800);
            setzeAjsWertung(a, 0, 3, id, 700);
        }
        const AjsAuswertung e = werteAjs(a, {1, 2, 3}, 1);
        QVERIFY(e.auswertbar);
        QCOMPARE(e.paare[0].platz, (Platzbereich{1, 2}));
        QCOMPARE(e.paare[1].platz, (Platzbereich{1, 2}));
        QCOMPARE(e.paare[2].platz, (Platzbereich{3, 3}));
        QVERIFY(!e.hinweise.empty());
        const AjsAuswahl w = ajsWeiterkommende(e, 1);
        QVERIFY(w.gleichstandAnGrenze);
        QCOMPARE(w.mitAllen, 2);
        QCOMPARE(w.ohne, 0);
        QCOMPARE(w.grenzGleich.size(), std::size_t(2));
        const AjsAuswahl z = ajsWeiterkommende(e, 2);
        QVERIFY(!z.gleichstandAnGrenze);
        QCOMPARE(z.sicher, (std::vector<int>{1, 2}));
    }

    void abzugDerChairperson()
    {
        AjsRunde a = einTanz({8, 8, 8, 8}, {8, 8, 8, 8});
        setzeAjsAbzug(a, 0, 1, 500, "Kostüm");
        const AjsAuswertung e = werteAjs(a, {1}, 1);
        QCOMPARE(e.paare[0].taenze[0].abzug, 500);
        QCOMPARE(e.paare[0].taenze[0].summe, 32000 - 500);
        QCOMPARE(e.paare[0].gesamt, 31500);
    }

    void fehlendeWertungUndAusgefallenerWr()
    {
        AjsRunde a = einTanz({8, 8, 8, 8, 8, 8}, {7, 7, 7, 7, 7, 7});
        a.wertungen.erase(a.wertungen.begin()); // WR 1 fehlt
        AjsAuswertung e = werteAjs(a, {1}, 1);
        QVERIFY(!e.auswertbar);
        QVERIFY(!e.vollstaendig);
        QVERIFY(e.fehler.front().find("nicht als 0") != std::string::npos);
        setzeAjsAusgefallen(a, 1, true);
        e = werteAjs(a, {1}, 1);
        QVERIFY(e.auswertbar);
        QCOMPARE(e.paare[0].taenze[0].komponenten[0].werte.size(), std::size_t(5));
        QCOMPARE(e.paare[0].taenze[0].summe, 30000);
        QVERIFY(!e.hinweise.empty());
    }

    void wertungsrichterzahlen()
    {
        for (int n : {4, 5, 6}) { // 8, 10, 12 WR
            std::vector<double> a(static_cast<std::size_t>(n), 8.0), b(static_cast<std::size_t>(n), 9.0);
            QVERIFY(werteAjs(einTanz(a, b), {1}, 1).auswertbar);
        }
        // 9 WR (5/4): nicht vorgesehen und ungleich
        const AjsAuswertung e = werteAjs(einTanz({8, 8, 8, 8, 8}, {8, 8, 8, 8}), {1}, 1);
        QVERIFY(!e.auswertbar);
        QVERIFY(e.fehler.size() >= 2);
    }

    void ungueltigeEingaben()
    {
        const AjsRegeln &g = wdsf().regeln.ajs;
        QVERIFY(pruefeAjsWert(875, g).empty());
        QVERIFY(pruefeAjsWert(100, g).empty());
        QVERIFY(pruefeAjsWert(1000, g).empty());
        QVERIFY(!pruefeAjsWert(0, g).empty());
        QVERIFY(!pruefeAjsWert(75, g).empty());
        QVERIFY(!pruefeAjsWert(1025, g).empty());
        QVERIFY(!pruefeAjsWert(830, g).empty());
        QCOMPARE(ajsWertAusEingabe("875"), 875);
        QCOMPARE(ajsWertAusEingabe("8,75"), 875);
        QCOMPARE(ajsWertAusEingabe("8.5"), 850);
        QCOMPARE(ajsWertAusEingabe("9"), 900);
        QCOMPARE(ajsWertAusEingabe("10"), 1000);
        QCOMPARE(ajsWertAusEingabe("85"), 850);
        QCOMPARE(ajsWertAusEingabe("1000"), 1000);
        QCOMPARE(ajsWertAusEingabe("05"), -1); // mehrdeutig
        QCOMPARE(ajsWertAusEingabe("0,5"), 50);
        QCOMPARE(ajsWertAusEingabe("x"), -1);
        QCOMPARE(ajsWertAusEingabe(""), -1);
        QCOMPARE(ajsWertAusEingabe("8,755"), -1);
        QCOMPARE(ajsWertText(875), std::string("8,75"));
        QCOMPARE(ajsPunkteText(34726), std::string("34,726"));
        QCOMPARE(ajsToleranzText(120), std::string("1,2"));
        // Ungültiger Wert in der Runde blockiert die Auswertung.
        AjsRunde a = einTanz({8, 8, 8, 8}, {8, 8, 8, 8});
        setzeAjsWertung(a, 0, 1, 1, 830);
        QVERIFY(!werteAjs(a, {1}, 1).auswertbar);
        // Toleranz nicht gewählt / nicht vorgesehen
        AjsRunde b = einTanz({8, 8, 8, 8}, {8, 8, 8, 8});
        b.toleranz = 0;
        QVERIFY(!werteAjs(b, {1}, 1).auswertbar);
        b.toleranz = 110;
        QVERIFY(!werteAjs(b, {1}, 1).auswertbar);
    }

    // Kiss and Cry: Stand nach n Tänzen, nur mit den schon gewerteten Paaren.
    void zwischenstand()
    {
        Turnier t;
        t.taenze = {"Tango", "Quickstep"};
        Runde r;
        r.verfahren = Wertungsverfahren::Ajs;
        r.startnummern = {1, 2, 3};
        r.ajs = einTanz({8, 8, 8, 8}, {8, 8, 8, 8});
        r.ajs.wertungen.clear();
        auto werte = [&](int tanz, int nr, int wert) {
            for (const auto &gruppe : r.ajs.gruppen)
                for (int id : gruppe)
                    setzeAjsWertung(r.ajs, tanz, nr, id, wert, wert);
        };
        QVERIFY(!ajsZwischenstand(t, r, 1).auswertbar);
        werte(0, 1, 800);
        werte(0, 2, 900);
        AjsAuswertung e = ajsZwischenstand(t, r, 1);
        QVERIFY(e.auswertbar && !e.vollstaendig);
        QCOMPARE(e.paare.size(), std::size_t(2));
        QCOMPARE(e.paare[e.rangfolge[0]].startnummer, 2);
        werte(0, 3, 850);
        QVERIFY(ajsZwischenstand(t, r, 1).vollstaendig);
        // Zweiter Tanz: nur Paar 1 fertig, es ist dort Erster von einem.
        werte(1, 1, 1000);
        e = ajsZwischenstand(t, r, 2);
        QCOMPARE(e.paare.size(), std::size_t(1));
        QCOMPARE(e.paare[0].gesamt, 4 * 8000 + 4 * 10000);
        QCOMPARE(e.paare[0].platz.von, 1);
        QVERIFY(!ajsZwischenstand(t, r, 0).auswertbar);
    }

    void vorbelegungNachKreuzrunde_data()
    {
        QTest::addColumn<QString>("form");
        QTest::addColumn<QString>("startgruppe");
        QTest::addColumn<int>("paare");
        QTest::addColumn<bool>("ajs");
        QTest::newRow("World Open Halbfinale") << QStringLiteral("WDSF World Open") << QStringLiteral("Adult") << 12 << true;
        QTest::newRow("World Open Halbfinale mit Gleichstand")
            << QStringLiteral("WDSF World Open") << QStringLiteral("Adult") << 14 << true;
        QTest::newRow("World Open Finale") << QStringLiteral("WDSF World Open") << QStringLiteral("Adult") << 6 << true;
        QTest::newRow("World Open andere Startgruppe")
            << QStringLiteral("WDSF World Open") << QStringLiteral("Senior I") << 12 << false;
        QTest::newRow("World Cup nach Ermessen")
            << QStringLiteral("WDSF World Cup") << QStringLiteral("Adult") << 12 << false;
    }

    void vorbelegungNachKreuzrunde()
    {
        QFETCH(QString, form);
        QFETCH(QString, startgruppe);
        QFETCH(int, paare);
        QFETCH(bool, ajs);
        Turnier t;
        t.turnierform = form.toStdString();
        t.startgruppe = startgruppe.toStdString();
        t.taenze = {"Langsamer Walzer", "Tango"};
        t.wertungsrichterIds = {1, 2, 3, 4, 5, 6, 7, 8};
        for (int nr = 1; nr <= 36; ++nr) {
            Meldung m;
            m.startnummer = nr;
            t.meldungen.push_back(m);
        }
        std::string fehler;
        const int kreuzvorgabe = paare == 14 ? 12 : paare;
        QVERIFY2(legeErsteRundeAn(t, false, wdsf(), &fehler), fehler.c_str());
        t.runden[0].zuQualifizieren = kreuzvorgabe; // von der Chairperson geändert
        QVERIFY(!istAjsRunde(t.runden[0]));
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        auto &summen = t.runden[0].kreuzsummen;
        summen.assign(t.runden[0].startnummern.size(), 4);
        std::fill_n(summen.begin(), paare, 12);
        const auto art = paare <= 6 ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
        QVERIFY2(legeNaechsteRundeAn(t, 0, paare, art, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(istAjsRunde(t.runden[1]), ajs);
        QVERIFY(!istAjsRunde(t.runden[0]));
        if (ajs) {
            QCOMPARE(t.runden[1].ajs.toleranz, 150);
            QVERIFY(pruefeAjsFestlegung(t, t.runden[1]).empty());
            QVERIFY(stelleRundeAufKreuzeUm(t, 1));
            QVERIFY(!istAjsRunde(t.runden[1]));
        }
    }

    void vorbelegungErsteRunde()
    {
        Turnier t;
        t.turnierform = "WDSF World Open";
        t.startgruppe = "Adult";
        for (int nr = 1; nr <= 11; ++nr) { // ab 12 folgt erst noch das Halbfinale (R2-WR-3)
            Meldung m;
            m.startnummer = nr;
            t.meldungen.push_back(m);
        }
        QVERIFY(!brauchtManuelleKreuzvorgabe(wdsf(), t, 11));
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, wdsf(), &fehler), fehler.c_str());
        QVERIFY(istAjsRunde(t.runden[0]));
        t.meldungen.resize(6);
        QVERIFY2(legeErsteRundeAn(t, false, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(t.runden[0].art, Rundenart::Endrunde);
        QVERIFY(istAjsRunde(t.runden[0]));
    }

    // Einer von acht fiel vor dem Umstellen ohne Ersatz aus: sieben passen zu keiner Gruppenzahl, er bleibt als ausgefallen dabei.
    void ausfallVorDemUmstellen()
    {
        Turnier t;
        t.turnierform = "WDSF World Cup";
        t.startgruppe = "Adult";
        t.taenze = {"Samba", "Cha-Cha-Cha"};
        t.wertungsrichterIds = {1, 2, 3, 4, 5, 6, 7, 8};
        for (int nr = 1; nr <= 12; ++nr) {
            Meldung m;
            m.startnummer = nr;
            t.meldungen.push_back(m);
        }
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, wdsf(), &fehler), fehler.c_str());
        QVERIFY(!istAjsRunde(t.runden[0]));
        QVERIFY(nimmWertungsrichterHeraus(t, 3));
        QCOMPARE(aktiveWertungsrichter(t), 7);
        QVERIFY2(stelleRundeAufAjsUm(t, 0, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]).size(), std::size_t(8));
        QVERIFY(ajsAusgefallen(t.runden[0].ajs, 3));
        QCOMPARE(aktiveWertungsrichter(t), 7);
        QVERIFY(stelleRundeAufKreuzeUm(t, 0)); // für Kreuze zählt er nicht
        const std::vector<int> ohne{1, 2, 4, 5, 6, 7, 8};
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), ohne);
        QCOMPARE(t.wertungsrichterIds, ohne); // auch in den folgenden Runden
        QCOMPARE(aktiveWertungsrichter(t), 7);
        // Hin und her, und der Ausfall bleibt zurücknehmbar.
        QVERIFY2(stelleRundeAufAjsUm(t, 0, wdsf(), &fehler), fehler.c_str());
        QVERIFY(ajsAusgefallen(t.runden[0].ajs, 3));
        QVERIFY(stelleRundeAufKreuzeUm(t, 0));
        QCOMPARE(t.wertungsrichterIds, ohne);
        QVERIFY(nimmGerichtswechselZurueck({}, t, "", "Test"));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8}));
        // Zwei Ausfälle in der absoluten Wertung, danach Kreuze: einzeln zurückzunehmen.
        QVERIFY2(stelleRundeAufAjsUm(t, 0, wdsf(), &fehler), fehler.c_str());
        t.ablauf.runde = 0;
        QVERIFY(nimmWertungsrichterHeraus(t, 2) && nimmWertungsrichterHeraus(t, 5));
        QVERIFY(stelleRundeAufKreuzeUm(t, 0));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 3, 4, 6, 7, 8}));
        QVERIFY(nimmGerichtswechselZurueck({}, t, "", "Test"));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 3, 4, 5, 6, 7, 8}));
        QVERIFY(nimmGerichtswechselZurueck({}, t, "", "Test"));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8}));
        // Für einen Ausgefallenen rückt jemand in seine Gruppe ein; zurückgenommen ist er wieder ausgefallen.
        QVERIFY2(stelleRundeAufAjsUm(t, 0, wdsf(), &fehler), fehler.c_str());
        const auto gruppen = t.runden[0].ajs.gruppen;
        const int g = ajsGruppeVon(t.runden[0].ajs, 3);
        QVERIFY(nimmWertungsrichterHeraus(t, 3));
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 9));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 9, 4, 5, 6, 7, 8}));
        QCOMPARE(aktiveWertungsrichter(t), 8);
        QVERIFY(t.ablauf.ajsAusgefallen.empty() && t.runden[0].ajs.ausgefallen.empty());
        QCOMPARE(ajsGruppeVon(t.runden[0].ajs, 9), g);
        QVERIFY(nimmGerichtswechselZurueck({}, t, "", "Test"));
        QCOMPARE(t.runden[0].ajs.gruppen, gruppen);
        QCOMPARE(aktiveWertungsrichter(t), 7);
        QVERIFY(ajsAusgefallen(t.runden[0].ajs, 3));
        // Eingerückt, dann auf Kreuze umgestellt und zurückgenommen: Dort steht er nicht mehr im Gericht.
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 9));
        QVERIFY(stelleRundeAufKreuzeUm(t, 0));
        QCOMPARE(t.wertungsrichterIds.size(), std::size_t(8));
        QVERIFY(nimmGerichtswechselZurueck({}, t, "", "Test"));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), ohne);
        // In Kreuzen eingerückt: Beim Umstellen auf die absolute Wertung kommt der Ausgefallene nicht zurück.
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 9));
        QVERIFY2(stelleRundeAufAjsUm(t, 0, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(aktiveWertungsrichter(t), 8);
        QVERIFY(t.runden[0].ajs.ausgefallen.empty());
        QVERIFY(nimmGerichtswechselZurueck({}, t, "", "Test"));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8}));
        QVERIFY(ajsAusgefallen(t.runden[0].ajs, 3) && ajsGruppeVon(t.runden[0].ajs, 3) >= 0);
        QCOMPARE(aktiveWertungsrichter(t), 7);
        // Auch sein Ausfall bleibt danach zurücknehmbar.
        QVERIFY(nimmGerichtswechselZurueck({}, t, "", "Test"));
        QCOMPARE(aktiveWertungsrichter(t), 8);
        QVERIFY(t.runden[0].ajs.ausgefallen.empty());
    }

    // WDSF: Zwei fallen in den Kreuzrunden aus. Zehn wären für die absolute Wertung zulässig, die Zahl bleibt trotzdem bei zwölf.
    void zahlBleibtGleichBeiZweiAusfaellen()
    {
        Turnier t;
        t.turnierform = "WDSF World Cup";
        t.startgruppe = "Adult";
        t.taenze = {"Samba"};
        for (int id = 1; id <= 12; ++id)
            t.wertungsrichterIds.push_back(id);
        for (int nr = 1; nr <= 12; ++nr) {
            Meldung m;
            m.startnummer = nr;
            t.meldungen.push_back(m);
        }
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, wdsf(), &fehler), fehler.c_str());
        Runde zweite = t.runden[0];
        for (auto &zeile : t.runden[0].wertungen[0])
            std::fill(zeile.begin(), zeile.end(), 1);
        QVERIFY(nimmWertungsrichterHeraus(t, 3) && nimmWertungsrichterHeraus(t, 8));
        zweite.wertungen.clear();
        t.runden.push_back(zweite);
        normalisiere(t);
        t.ablauf.runde = 1;
        QVERIFY2(stelleRundeAufAjsUm(t, 1, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]).size(), std::size_t(12));
        QCOMPARE(aktiveWertungsrichter(t), 10);
        QVERIFY(ajsAusgefallen(t.runden[1].ajs, 3) && ajsAusgefallen(t.runden[1].ajs, 8));
        // Einer rückt ein: weiter zwölf, die Festlegung passt.
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 20));
        QCOMPARE(t.wertungsrichterIds.size(), std::size_t(12));
        QVERIFY(pruefeAjsFestlegung(t, t.runden[1]).empty());
        QCOMPARE(ausgefalleneOhneErsatz(t), (std::vector<int>{8}));
        for (int i = 0; i < 3; ++i)
            QVERIFY(nimmGerichtswechselZurueck({}, t, "", "Test"));
        QCOMPARE(aktiveWertungsrichter(t), 12);
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), effektiveWertungsrichter(t, t.runden[0]));
    }

    // Direkte Endrunde: Wer die Fläche nie betreten hat, ist nicht angetreten und bekommt keinen Platz (Entscheidung 30.12.2026).
    void direkteEndrundeOhneAngetretene()
    {
        const QJsonObject v = vektoren()[0].toObject(); // 8 Paare, 12 WR
        Turnier t;
        t.id = 1;
        t.turnierform = "WDSF World Open";
        t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        for (int i = 1; i <= 12; ++i)
            t.wertungsrichterIds.push_back(i);
        Runde er;
        er.art = Rundenart::Endrunde;
        std::vector<int> nr;
        const AjsRunde daten = rundeAus(v, nr);
        er.startnummern = nr;
        for (int n : nr) {
            Meldung m;
            m.starterId = m.startnummer = n;
            t.meldungen.push_back(m);
        }
        t.runden.push_back(er);
        normalisiere(t);
        std::string fehler;
        QVERIFY2(stelleRundeAufAjsUm(t, 0, wdsf(), &fehler), fehler.c_str());
        t.runden[0].ajs = daten;
        const auto fehlt = [&](int n, int abTanz) {
            std::erase_if(t.runden[0].ajs.wertungen, [&](const AjsEintrag &e) { return e.startnummer == n && e.tanz >= abTanz; });
            t.runden[0].ausfaelle.push_back({n, abTanz, Ausfallart::NichtAngetreten, true, "Verletzung"});
        };
        fehlt(nr[0], 0);
        AjsAuswertung e = werteAjsRunde(t, t.runden[0]);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare.size(), nr.size()); // Reihenfolge der Startnummern bleibt
        QCOMPARE(e.paare[0].startnummer, nr[0]);
        QCOMPARE(e.paare[0].platz.von, 0);
        QCOMPARE(e.rangfolge.size(), nr.size() - 1);
        QCOMPARE(e.paare[e.rangfolge.front()].platz.von, 1);
        QCOMPARE(e.paare[e.rangfolge.back()].platz.bis, 7); // sieben angetreten, kein achter Platz
        for (const Ergebniszeile &z : gesamtergebnisImTurnier(t).zeilen)
            QVERIFY(z.startnummer != nr[0] || z.platz.von == 0);
        // Nach dem ersten Tanz verletzt: angetreten, letzter Platz (HB 1.22).
        fehlt(nr[1], 1);
        e = werteAjsRunde(t, t.runden[0]);
        QVERIFY(e.auswertbar);
        QCOMPARE(e.paare[1].platz.von, 7);
        QCOMPARE(e.rangfolge.size(), nr.size() - 1);
    }

    // Rundenablauf: AJS-Halbfinale nach Punkten, Finale mit Solotänzen,
    // Ausgeschiedene nach Gesamtpunkten platziert; Speichern und Laden.
    void rundenablaufUndSpeicher()
    {
        const QJsonObject v = vektoren()[0].toObject(); // 8 Paare, 12 WR
        Veranstaltung ve;
        ve.titel = "AJS-Test (erfunden)";
        ve.regelwerk.wdsf = "2027";
        Turnier t;
        t.id = 1;
        t.turnierform = "WDSF World Open";
        t.startgruppe = "Adult";
        t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        for (int i = 1; i <= 12; ++i) {
            t.wertungsrichterIds.push_back(i);
            ve.wertungsrichter.push_back({i, std::string(1, static_cast<char>('A' + i - 1)), "WR " + std::to_string(i), {}, {}});
        }
        Runde hf;
        hf.art = Rundenart::Zwischenrunde;
        for (const auto &x : v.value(QStringLiteral("startnummern")).toArray()) {
            hf.startnummern.push_back(x.toInt());
            { Meldung m; m.starterId = x.toInt(); m.startnummer = x.toInt(); t.meldungen.push_back(m); }
        }
        t.runden.push_back(hf);
        normalisiere(t);
        QVERIFY(ajsVorgesehen(wdsf(), t, 8, false).vorgesehen);
        QVERIFY(!ajsVorgesehen(wdsf(), t, 20, false).vorgesehen); // World Open: VF nicht AJS
        std::string fehler;
        QVERIFY2(stelleRundeAufAjsUm(t, 0, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(t.runden[0].ajs.toleranz, 150);             // World Open: 1,5 vorbelegt (HB 4.2)
        QVERIFY(pruefeAjsFestlegung(t, t.runden[0]).empty());
        QCOMPARE(t.runden[0].ajs.gruppen[0], (std::vector<int>{1, 3, 5, 7, 9, 11})); // abwechselnd
        std::vector<int> nr;
        AjsRunde daten = rundeAus(v, nr);
        daten.regelwerk = t.runden[0].ajs.regelwerk;
        t.runden[0].ajs = daten;
        QVERIFY(pruefeAjsFestlegung(t, t.runden[0]).empty());
        const AjsAuswertung e = werteAjsRunde(t, t.runden[0]);
        QVERIFY(e.auswertbar);
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 6, Rundenart::Endrunde, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        Runde &fin = t.runden[1];
        QVERIFY(istAjsRunde(fin));
        QCOMPARE(fin.startnummern.size(), std::size_t(6));
        QCOMPARE(ajsTanzart(fin, 0), AjsTanzart::Gruppe);
        QCOMPARE(ajsTanzart(fin, 1), AjsTanzart::Solo);
        fin.ajs.toleranz = 100;
        // Finale: Paar k bekommt überall 5 + k/2 Punkte (erfunden).
        for (std::size_t k = 0; k < fin.startnummern.size(); ++k)
            for (int ti = 0; ti < 5; ++ti)
                for (int id = 1; id <= 12; ++id)
                    setzeAjsWertung(fin.ajs, ti, fin.startnummern[k], id, 500 + static_cast<int>(k) * 50,
                                    ajsTanzart(fin, ti) == AjsTanzart::Solo ? 500 + static_cast<int>(k) * 50 : -1);
        QVERIFY(werteAjsRunde(t, fin).auswertbar);
        QVERIFY(werteEndrundeImTurnier(t, fin).auswertbar);
        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        QCOMPARE(g.zeilen.size(), std::size_t(8));
        QCOMPARE(g.zeilen.front().startnummer, fin.startnummern.back()); // höchste Punkte = Platz 1
        QCOMPARE(g.zeilen[6].platz.von, 7);
        QCOMPARE(g.zeilen[7].platz.von, 8);
        // Ausgeschiedene nach Gesamtpunkten des Halbfinales: Ränge 7 und 8 laut Vektor
        QCOMPARE(g.zeilen[6].startnummer, 100);  // Rang 7
        QCOMPARE(g.zeilen[7].startnummer, 142);  // Rang 8
        QCOMPARE(fin.ajs.toleranz, 100); // von Hand geändert (Vorgabe World Open 1,5)
        {
            std::string alle;
            for (const auto &x : ajsVermerke(t, fin, ve.wertungsrichter))
                alle += x + "\n";
            QVERIFY2(alle.find("Toleranz: 1,0 – abweichend von der Vorgabe 1,5") != std::string::npos, alle.c_str());
        }

        // Speichern und Laden
        ve.turniere.push_back(t);
        Veranstaltung zurueck;
        QString f;
        QVERIFY2(ausJson(nachJson(ve), zurueck, &f), qPrintable(f));
        const Turnier &t2 = zurueck.turniere.front();
        QVERIFY(istAjsRunde(t2.runden[0]) && istAjsRunde(t2.runden[1]));
        QCOMPARE(t2.runden[0].ajs.regeln.fassung, std::string("3.0"));
        QCOMPARE(t2.runden[0].ajs.regeln.verfahren, std::string("ajs-3"));
        QCOMPARE(t2.runden[0].ajs.toleranz, t.runden[0].ajs.toleranz);
        QCOMPARE(t2.runden[0].ajs.gruppen, t.runden[0].ajs.gruppen);
        QCOMPARE(t2.runden[1].ajs.tanzarten.size(), std::size_t(5));
        QCOMPARE(t2.runden[0].ajs.wertungen.size(), t.runden[0].ajs.wertungen.size());
        QCOMPARE(werteAjsRunde(t2, t2.runden[0]).paare[3].gesamt, e.paare[3].gesamt);
        QCOMPARE(werteAjsRunde(t2, t2.runden[1]).paare[5].gesamt, werteAjsRunde(t, t.runden[1]).paare[5].gesamt);
        // Runde mit unbekanntem Verfahren (Datei eines neueren Programms): nicht
        // auswertbar mit klarer Meldung, Regelblock bleibt beim Speichern erhalten.
        QJsonObject j = nachJson(ve);
        {
            QJsonArray turniere = j["turniere"].toArray();
            QJsonObject tj = turniere[0].toObject();
            QJsonArray runden = tj["runden"].toArray();
            QJsonObject rj = runden[0].toObject();
            QJsonObject aj = rj["ajs"].toObject();
            QJsonObject rg = aj["regeln"].toObject();
            rg["verfahren"] = QStringLiteral("ajs-4");
            rg["zukunft"] = 42;
            aj["regeln"] = rg; rj["ajs"] = aj; runden[0] = rj; tj["runden"] = runden; turniere[0] = tj; j["turniere"] = turniere;
        }
        Veranstaltung neu;
        QVERIFY2(ausJson(j, neu, &f), qPrintable(f));
        const AjsAuswertung en = werteAjsRunde(neu.turniere[0], neu.turniere[0].runden[0]);
        QVERIFY(!en.auswertbar && en.fehler.front().find("ajs-4") != std::string::npos);
        const QJsonObject wieder = nachJson(neu)["turniere"].toArray()[0].toObject()["runden"].toArray()[0].toObject()["ajs"].toObject()["regeln"].toObject();
        QCOMPARE(wieder["verfahren"].toString(), QStringLiteral("ajs-4"));
        QCOMPARE(wieder["zukunft"].toInt(), 42);
        // Kreuzrunden-Dateien bleiben ohne AJS-Felder.
        QVERIFY(!nachJson(Veranstaltung{}).contains(QStringLiteral("ajs")));
    }

    // --- Chairperson-Unterlagen (2026-12-20), erfundene Daten ---------------

    void toleranzVorgabeJeFormUndRunde()
    {
        const AjsRegeln &g = wdsf().regeln.ajs;
        QCOMPARE(ajsToleranzvorgabe(g, "WDSF WM", "viertelfinale").hundertstel, 120);
        QCOMPARE(ajsToleranzvorgabe(g, "WDSF WM", "halbfinale").hundertstel, 120);
        QCOMPARE(ajsToleranzvorgabe(g, "WDSF WM", "finale").hundertstel, 100);
        QCOMPARE(ajsToleranzvorgabe(g, "WDSF KM", "finale").hundertstel, 100);
        QCOMPARE(ajsToleranzvorgabe(g, "WDSF Grand Slam", "viertelfinale").hundertstel, 120);
        QCOMPARE(ajsToleranzvorgabe(g, "WDSF World Open", "halbfinale").hundertstel, 150);
        QCOMPARE(ajsToleranzvorgabe(g, "WDSF World Open", "finale").hundertstel, 150);
        QVERIFY(!ajsToleranzvorgabe(g, "WDSF World Open", "viertelfinale").geltung);
        const AjsToleranzvorgabe sgp = ajsToleranzvorgabe(g, "WDSF Super Grand Prix", "finale");
        QVERIFY(sgp.geltung && sgp.chairperson);
        QCOMPARE(sgp.hundertstel, 0); // Pflichtauswahl
        const AjsToleranzvorgabe cup = ajsToleranzvorgabe(g, "WDSF World Cup", "finale");
        QVERIFY(cup.geltung && cup.ermessen);
        QCOMPARE(cup.hundertstel, 100);
        QVERIFY(!ajsToleranzvorgabe(g, "WDSF SubKM", "finale").geltung);
        // Cups: wählbar, nicht vorgesehen; Super Grand Prix: vorgesehen, Toleranz offen.
        Turnier t;
        t.startgruppe = "Adult";
        t.turnierform = "WDSF Continental Cup";
        const AjsGeltungspruefung p = ajsVorgesehen(wdsf(), t, 6, true);
        QVERIFY(p.vorhanden && !p.vorgesehen);
        QVERIFY(p.text.find("Ermessen") != std::string::npos);
        t.turnierform = "WDSF Super Grand Prix";
        QVERIFY(ajsVorgesehen(wdsf(), t, 6, true).vorgesehen);
    }

    void superGrandPrixChairpersonLegtFest()
    {
        Turnier t;
        t.turnierform = "WDSF Super Grand Prix";
        t.startgruppe = "Adult";
        t.taenze = {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
        for (int i = 1; i <= 8; ++i)
            t.wertungsrichterIds.push_back(i);
        Runde f;
        f.art = Rundenart::Endrunde;
        f.startnummern = {1, 2, 3, 4, 5, 6};
        t.runden.push_back(f);
        normalisiere(t);
        std::string fehler;
        QVERIFY2(stelleRundeAufAjsUm(t, 0, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(t.runden[0].ajs.toleranz, 0); // ausdrückliche Wahl nötig
        QVERIFY(!pruefeAjsFestlegung(t, t.runden[0]).empty());
        t.runden[0].ajs.toleranz = 130;
        QVERIFY(pruefeAjsFestlegung(t, t.runden[0]).empty());
        std::string alle;
        for (const auto &x : ajsVermerke(t, t.runden[0], {}))
            alle += x + "\n";
        QVERIFY2(alle.find("von der Chairperson festgelegt") != std::string::npos, alle.c_str());
    }

    void neueTurnierformenUndWertungsrichter()
    {
        const Wettbewerbsart *w = wdsf().wettbewerbsart("Einzel");
        QVERIFY(w);
        for (const char *k : {"WDSF WM", "WDSF KM", "WDSF Grand Slam", "WDSF World Open", "WDSF Super Grand Prix",
                              "WDSF World Cup", "WDSF Continental Cup", "WDSF SubKM"})
            QVERIFY2(w->turnierform(k), k);
        QCOMPARE(w->turnierform("WDSF Grand Slam")->wertungsrichterZulaessig, (std::vector<int>{10, 12}));
        QCOMPARE(w->turnierform("WDSF WM")->wertungsrichterZulaessig, (std::vector<int>{8, 10, 12}));
        QCOMPARE(w->turnierform("WDSF WM")->wertungsrichterMin, 7);
        // Prüfung beim Anlegen: Zahl nicht AJS-tauglich → Warnung.
        Turnier t;
        t.turnierform = "WDSF WM";
        t.startgruppe = "Adult";
        for (int i = 1; i <= 7; ++i)
            t.wertungsrichterIds.push_back(i);
        QVERIFY(!ajsWertungsrichterHinweis(wdsf(), t).empty());
        t.wertungsrichterIds.push_back(8);
        t.wertungsrichterIds.push_back(9);
        t.wertungsrichterIds.push_back(10);
        QVERIFY(ajsWertungsrichterHinweis(wdsf(), t).empty());
        t.startgruppe = "Youth"; // Revised Format (Skating): keine AJS-Prüfung
        t.wertungsrichterIds.resize(7);
        QVERIFY(ajsWertungsrichterHinweis(wdsf(), t).empty());
        t.turnierform = "WDSF SubKM";
        t.startgruppe = "Adult";
        QVERIFY(ajsWertungsrichterHinweis(wdsf(), t).empty());
        // Gerade Zahl, die die Turnierform zulässt: kein Fehler „gerade Zahl“.
        Wertungsgerichtslage l;
        l.sollAnzahl = 7;
        l.zulaessig = {8, 10, 12};
        for (int i = 0; i < 10; ++i)
            l.wertungsrichter.push_back({std::string(1, static_cast<char>('A' + i)), {}, {}});
        for (const auto &h : pruefeWertungsgericht(l))
            QVERIFY2(h.text.find("Gerade") == std::string::npos && h.text.find("Mehr") == std::string::npos, h.text.c_str());
        l.zulaessig.clear(); // DTV: unverändert Fehler
        bool gerade = false;
        for (const auto &h : pruefeWertungsgericht(l))
            gerade = gerade || h.text.find("Gerade") != std::string::npos;
        QVERIFY(gerade);
    }

    void rundentypNachGleichstand()
    {
        const AjsRegeln &g = wdsf().regeln.ajs;
        Turnier t;
        t.turnierform = "WDSF WM";
        t.startgruppe = "Adult";
        Runde r0, r1;
        r0.art = r1.art = Rundenart::Zwischenrunde;
        for (int i = 1; i <= 40; ++i)
            r0.startnummern.push_back(i);
        for (int i = 1; i <= 26; ++i)
            r1.startnummern.push_back(i);
        t.runden = {r0, r1};
        QCOMPARE(ajsRundentypImTurnier(g, t, 1), std::string("viertelfinale")); // 4 Heats zu 6–7
        QVERIFY(ajsVorgesehen(wdsf(), t, 1).vorgesehen);
        QCOMPARE(ajsRundentyp(26, false), std::string("vorrunde"));
        t.runden = {r1};
        QCOMPARE(ajsRundentypImTurnier(g, t, 0), std::string("vorrunde")); // erste Runde: kein Gleichstand
        // World Open: 14 Paare nach Gleichstand = Halbfinale (2 Heats zu 7).
        t.turnierform = "WDSF World Open";
        Runde r2;
        r2.art = Rundenart::Zwischenrunde;
        for (int i = 1; i <= 14; ++i)
            r2.startnummern.push_back(i);
        t.runden = {r0, r2};
        QCOMPARE(ajsRundentypImTurnier(g, t, 1), std::string("halbfinale"));
        QVERIFY(ajsVorgesehen(wdsf(), t, 1).vorgesehen);
    }

    void gleichstandAnDerGrenzeAlleWeiter()
    {
        AjsRunde a = einTanz({8, 8, 8, 8}, {8, 8, 8, 8});
        for (int id = 1; id <= 8; ++id) {
            setzeAjsWertung(a, 0, 2, id, 800);
            setzeAjsWertung(a, 0, 3, id, 700);
        }
        const AjsAuswertung e = werteAjs(a, {1, 2, 3}, 1);
        const AjsAuswahl z = ajsWeiterkommende(e, 1, false);
        QVERIFY(z.gleichstandAnGrenze && !z.wahl);
        QCOMPARE(z.vorschlag, 2);
        QVERIFY(z.hinweis.find("alle weiter") != std::string::npos);
        const AjsAuswahl f = ajsWeiterkommende(e, 1, true);
        QVERIFY(f.wahl);
        QCOMPARE(f.vorschlag, 2);
        QCOMPARE(f.ohne, 0);
    }

    void abzugKeinerWirdBeachtet()
    {
        AjsRunde a = einTanz({8, 8, 8, 8}, {8, 8, 8, 8});
        a.regeln.abzug = "keiner";
        setzeAjsAbzug(a, 0, 1, 500, "erfunden");
        QVERIFY(a.abzuege.empty());
        a.abzuege.push_back({0, 1, 500, "aus alter Datei"});
        const AjsAuswertung e = werteAjs(a, {1}, 1);
        QCOMPARE(e.paare[0].taenze[0].abzug, 0);
        QCOMPARE(e.paare[0].gesamt, 32000);
        bool hinweis = false;
        for (const auto &h : e.hinweise)
            hinweis = hinweis || h.find("nicht vorgesehen") != std::string::npos;
        QVERIFY(hinweis);
    }

    // Vier Paare, zwei Gruppentänze, 8 WR; Paar n bekommt überall 5 + n.
    static AjsRunde vierPaare()
    {
        AjsRunde a = einTanz({6, 6, 6, 6}, {6, 6, 6, 6});
        for (int ti = 0; ti < 2; ++ti)
            for (int nr = 1; nr <= 4; ++nr)
                for (int id = 1; id <= 8; ++id)
                    setzeAjsWertung(a, ti, nr, id, 500 + 100 * nr);
        return a;
    }

    void zettelstandJeWertungsrichterUndTanz()
    {
        // 10 Wertungsrichter, 3 Paare, 2 Tänze, der zweite solo.
        Veranstaltung v;
        Turnier t;
        t.taenze = {"Langsamer Walzer", "Tango"};
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.verfahren = Wertungsverfahren::Ajs;
        r.startnummern = {1, 2, 3};
        r.ajs.regeln = wdsf().regeln.ajs;
        r.ajs.toleranz = 150;
        r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Solo};
        r.ajs.gruppen.resize(2);
        for (int id = 1; id <= 10; ++id) {
            Wertungsrichter w;
            w.id = id;
            w.kennung = std::string(1, static_cast<char>('A' + id - 1));
            v.wertungsrichter.push_back(w);
            t.wertungsrichterIds.push_back(id);
            r.ajs.gruppen[static_cast<std::size_t>((id - 1) % 2)].push_back(id);
        }
        Runde vorrunde;
        vorrunde.art = Rundenart::Vorrunde;
        t.runden = {vorrunde, r};
        t.ablauf.runde = 1;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        Runde &x = t.runden[1];
        auto stand = [&](int id, int tanz) {
            const AjsZettelstand z = ajsZettelstand(t, x, id, tanz);
            return std::pair(z.ist, z.soll);
        };
        auto grund = [&] { return weiterHindernis(v, t, {}); };
        QCOMPARE(stand(1, 0), std::pair(0, 3));
        QCOMPARE(stand(1, 1), std::pair(0, 6)); // solo: zwei Werte je Paar
        QCOMPARE(stand(99, 0), std::pair(0, 0));
        QCOMPARE(stand(1, 2), std::pair(0, 0));
        // Die Meldung nennt die Runde, nicht die Endrunde.
        QCOMPARE(grund().text, std::string("1. Zwischenrunde: 0 von 20 Zetteln erfasst. Offen: Langsamer Walzer, Tango."));
        QCOMPARE(grund().art, Hindernisart::Wartet);
        for (int id = 1; id <= 10; ++id)
            for (int nr = 1; nr <= 3; ++nr) {
                setzeAjsWertung(x.ajs, 0, nr, id, 800);
                setzeAjsWertung(x.ajs, 1, nr, id, 800, 800);
            }
        QVERIFY(grund().text.empty());
        QCOMPARE(grund().stand, std::string("20 von 20 Zetteln erfasst"));
        setzeAjsWertung(x.ajs, 1, 2, 3, 800, -1);
        setzeAjsWertung(x.ajs, 1, 2, 6, -1, -1); // geleerte Felder zählen nicht
        QCOMPARE(stand(3, 1), std::pair(5, 6));
        QCOMPARE(stand(6, 1), std::pair(4, 6));
        QCOMPARE(grund().text, std::string("1. Zwischenrunde: 18 von 20 Zetteln erfasst. Offen: Tango (C, F)."));
        // Übersicht zählt wie der Ablauf.
        QCOMPARE(wertungsStand(t).art, Wertungsstand::Art::Ajs);
        QCOMPARE(wertungsStand(t).fertig, 18);
        QCOMPARE(wertungsStand(t).gesamt, 20);
        // Paar 2 zieht ab dem zweiten Tanz zurück: dort nichts mehr verlangt, wie in der Auswertung.
        x.ausfaelle.push_back({2, 1, Ausfallart::Aufgabe, false, {}});
        QCOMPARE(stand(3, 1), std::pair(4, 4));
        QCOMPARE(stand(3, 0), std::pair(3, 3));
        QVERIFY(werteAjsRunde(t, x).auswertbar);
        QVERIFY(grund().text.empty());
        // Ausgefallener Wertungsrichter: keine Zettel.
        x.ausfaelle.clear();
        setzeAjsAusgefallen(x.ajs, 3, true);
        QCOMPARE(stand(3, 1), std::pair(0, 0));
        QCOMPARE(grund().text, std::string("1. Zwischenrunde: 17 von 18 Zetteln erfasst. Offen: Tango (F)."));
        // Ohne Toleranz ist die Festlegung das Hindernis.
        x.ajs.toleranz = 0;
        QVERIFY(grund().text.find("AJS-Festlegung unvollständig: Toleranz") == 0);
        QCOMPARE(wertungsStand(t).gesamt, 0);
        QVERIFY(!wertungsStand(t).vollstaendig());
        QCOMPARE(grund().art, Hindernisart::Wartet);
    }

    void eingetroffeneWertungenBeimBearbeiten()
    {
        AjsRunde beginn;
        setzeAjsWertung(beginn, 0, 1, 1, 700);
        setzeAjsWertung(beginn, 0, 2, 1, 700);
        setzeAjsWertung(beginn, 0, 3, 1, 700);
        AjsRunde dialog = beginn, aktuell = beginn;
        setzeAjsWertung(dialog, 0, 1, 1, 750);  // von Hand geändert
        setzeAjsWertung(dialog, 0, 1, 3, 650);  // von Hand neu
        setzeAjsWertung(aktuell, 0, 1, 1, 800); // Digi auf demselben Feld: Hand bleibt
        setzeAjsWertung(aktuell, 0, 2, 1, 825);
        setzeAjsWertung(aktuell, 0, 1, 2, 900, 925);
        std::erase_if(aktuell.wertungen, [](const AjsEintrag &e) { return e.startnummer == 3; }); // zur Korrektur geöffnet
        uebernehmeAjsWertungen(dialog, beginn, aktuell);
        QCOMPARE(ajsWertung(dialog, 0, 1, 1)->wert1, 750);
        QCOMPARE(ajsWertung(dialog, 0, 2, 1)->wert1, 825);
        QCOMPARE(ajsWertung(dialog, 0, 1, 2)->wert2, 925);
        QCOMPARE(ajsWertung(dialog, 0, 1, 3)->wert1, 650);
        QCOMPARE(ajsWertung(dialog, 0, 3, 1)->wert1, -1);
    }

    void rueckzugUndDisqualifikation()
    {
        AjsRunde a = vierPaare();
        // Paar 3 zieht nach Tanz 1 zurück: Tanz 2 nicht nötig, nicht gezählt.
        a.wertungen.erase(std::remove_if(a.wertungen.begin(), a.wertungen.end(),
                                         [](const AjsEintrag &x) { return x.startnummer == 3 && x.tanz == 1; }),
                          a.wertungen.end());
        std::vector<Rundenausfall> aus{{3, 1, Ausfallart::Verletzung, false, {}},
                                       {4, 0, Ausfallart::Aufgabe, false, {}}};
        AjsAuswertung e = werteAjs(a, {1, 2, 3, 4}, 2, aus);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare[2].gesamt, 32000);          // nur Tanz 1 (8 × 4)
        QCOMPARE(e.paare[1].gesamt, 56000);
        QCOMPARE(e.paare[3].platz, (Platzbereich{4, 4})); // Rückzug vor der Runde: Letzter trotz Wertungen
        QVERIFY(e.paare[3].letzter);
        QCOMPARE(e.paare[1].platz, (Platzbereich{1, 1}));
        QCOMPARE(e.paare[0].platz, (Platzbereich{2, 2}));
        QCOMPARE(e.paare[2].platz, (Platzbereich{3, 3})); // Platz nach den bisherigen Punkten
        bool nachRueckzug = false;
        for (const auto &h : e.hinweise)
            nachRueckzug = nachRueckzug || h.find("nicht gezählt") != std::string::npos;
        QVERIFY(nachRueckzug); // Paar 4 hat Wertungen nach dem Rückzug
        // Disqualifikation: letzter Platz der Runde, mit Paar 4 geteilt.
        aus.push_back({2, 0, Ausfallart::Disqualifikation, false, "erfunden"});
        e = werteAjs(a, {1, 2, 3, 4}, 2, aus);
        QVERIFY(e.auswertbar);
        QCOMPARE(e.paare[1].platz, (Platzbereich{3, 4}));
        QCOMPARE(e.paare[3].platz, (Platzbereich{3, 4}));
        QCOMPARE(e.paare[0].platz, (Platzbereich{1, 1}));
        QVERIFY(e.paare[1].disqualifiziert);
        const AjsAuswahl w = ajsWeiterkommende(e, 2);
        QCOMPARE(w.sicher, (std::vector<int>{1, 3}));
        // Drei verlangt, nur zwei gewertet: Beide kommen weiter, die Ausgeschiedenen sind kein Gleichstand an der Grenze.
        const AjsAuswahl zuViele = ajsWeiterkommende(e, 3);
        QCOMPARE(zuViele.sicher, (std::vector<int>{1, 3}));
        QCOMPARE(zuViele.vorschlag, 2);
        QVERIFY(!zuViele.gleichstandAnGrenze);
    }

    void rueckzugQualifiziertRuecktNiemandNach()
    {
        Turnier t;
        t.turnierform = "WDSF WM";
        t.startgruppe = "Adult";
        t.taenze = {"Samba", "Cha-Cha-Cha"};
        for (int i = 1; i <= 8; ++i)
            t.wertungsrichterIds.push_back(i);
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.startnummern = {1, 2, 3, 4};
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs = vierPaare();
        for (AjsEintrag &x : r.ajs.wertungen)
            if (x.startnummer == 1)
                x.wert1 = 100; // Paar 1: 8 Punkte
        r.ajs.toleranz = 120;
        r.ausfaelle.push_back({4, 1, Ausfallart::Aufgabe, false, {}}); // nach Tanz 1: 9 × 4 = 36 Punkte
        t.runden.push_back(r);
        normalisiere(t);
        std::string fehler;
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 3, Rundenart::Endrunde, wdsf(), &fehler), fehler.c_str());
        const Runde &fin = t.runden[1];
        QCOMPARE(fin.startnummern, (std::vector<int>{2, 3, 4})); // 4 qualifiziert sich, 1 rückt nicht nach
        QCOMPARE(fin.ausfaelle.size(), std::size_t(1));
        QCOMPARE(fin.ausfaelle[0].startnummer, 4);
        QCOMPARE(fin.ausfaelle[0].abTanz, 0);
        QCOMPARE(fin.ajs.toleranz, 100); // WM Finale (HB 4.2)
    }

    // OP-5: Rückzug vor der Runde und Disqualifikation teilen den letzten Platz, in Rundenergebnis, Ausgeschiedenen,
    // Gesamtergebnis und Zwischenstand gleich (HB 1.22, 1.11).
    void letzterPlatzGeteiltInAllenErgebnissen()
    {
        Turnier t;
        t.turnierform = "WDSF WM";
        t.startgruppe = "Adult";
        t.datum = "2027-05-01";
        t.taenze = {"Samba", "Cha-Cha-Cha"};
        for (int i = 1; i <= 8; ++i)
            t.wertungsrichterIds.push_back(i);
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.startnummern = {1, 2, 3, 4};
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs = vierPaare();
        r.ajs.toleranz = 120;
        r.ausfaelle.push_back({3, 0, Ausfallart::Aufgabe, false, {}});
        r.ausfaelle.push_back({4, 1, Ausfallart::Disqualifikation, false, {}});
        t.runden.push_back(r);
        Runde fin;
        fin.art = Rundenart::Endrunde;
        fin.startnummern = {1, 2};
        fin.verfahren = Wertungsverfahren::Ajs;
        t.runden.push_back(fin);
        normalisiere(t);
        const Platzbereich letzter{3, 4};
        const AjsAuswertung e = werteAjsRunde(t, t.runden[0]);
        QVERIFY(e.auswertbar);
        QCOMPARE(e.paare[2].platz, letzter);
        QCOMPARE(e.paare[3].platz, letzter);
        const auto aus = ausgeschiedenePaare(t, 0);
        QCOMPARE(aus.size(), std::size_t(2));
        for (const AusgeschiedenesPaar &p : aus)
            QCOMPARE((Platzbereich{p.platzVon, p.platzBis}), letzter);
        for (const Gesamtergebnis &g : {gesamtergebnisOhneStichrunden(t, &wdsf()), zwischenergebnis(t, 1, wdsf())}) {
            int geprueft = 0;
            for (const Ergebniszeile &z : g.zeilen)
                if (z.startnummer >= 3) {
                    QCOMPARE(z.platz, letzter);
                    ++geprueft;
                }
            QCOMPARE(geprueft, 2);
        }
    }

    // Ein weggelassener Tanz gilt nur für seine Runde (WDSF Rules E.8.1.1), die nächste hat wieder alle.
    void folgerundeNachWeggelassenemTanz()
    {
        Turnier t;
        t.turnierform = "WDSF WM";
        t.startgruppe = "Adult";
        t.taenze = {"Samba", "Cha-Cha-Cha", "Rumba"};
        for (int i = 1; i <= 8; ++i)
            t.wertungsrichterIds.push_back(i);
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.startnummern = {1, 2, 3, 4};
        r.taenze = {"Samba", "Rumba"};
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs = vierPaare();
        r.ajs.toleranz = 120;
        t.runden.push_back(r);
        normalisiere(t);
        QVERIFY(werteAjsRunde(t, t.runden[0]).auswertbar);
        std::string fehler;
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 3, Rundenart::Zwischenrunde, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(effektiveTaenze(t, t.runden[1]), t.taenze);
        QCOMPARE(t.runden[1].ajs.tanzarten.size(), std::size_t(3));
    }

    // Ersatz und Ausfall eines Wertungsrichters gelten ab der Folgerunde, auch in den AJS-Gruppen.
    void ersatzUndAusfallInDerFolgerunde()
    {
        Turnier t;
        t.turnierform = "WDSF WM";
        t.startgruppe = "Adult";
        t.taenze = {"Samba", "Cha-Cha-Cha"};
        for (int i = 1; i <= 8; ++i)
            t.wertungsrichterIds.push_back(i);
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.startnummern = {1, 2, 3, 4};
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs = vierPaare();
        r.ajs.toleranz = 120;
        t.runden.push_back(r);
        normalisiere(t);
        const auto gruppen = t.runden[0].ajs.gruppen;
        Turnier ohne = t;
        QVERIFY(setzeErsatzwertungsrichter(t, 3, 9));
        std::string fehler;
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 3, Rundenart::Endrunde, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8}));
        QCOMPARE(t.runden[0].ajs.gruppen, gruppen);
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 9, 4, 5, 6, 7, 8}));
        QCOMPARE(ajsGruppeVon(t.runden[1].ajs, 9), ajsGruppeVon(t.runden[0].ajs, 3)); // übernimmt den Platz
        QVERIFY(ajsGruppeVon(t.runden[1].ajs, 3) < 0);
        QVERIFY(pruefeAjsFestlegung(t, t.runden[1]).empty());
        // Wechsel in der Pause: Die angelegte Runde ist leer, der Ersatz gilt schon in ihr.
        t.ablauf.runde = 1;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        QCOMPARE(gerichtswechselAbRunde(t), 1);
        const int gruppe = ajsGruppeVon(t.runden[1].ajs, 5);
        QVERIFY(setzeErsatzwertungsrichter(t, 5, 10));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 9, 4, 10, 6, 7, 8}));
        QCOMPARE(ajsGruppeVon(t.runden[1].ajs, 10), gruppe);
        QVERIFY(pruefeAjsFestlegung(t, t.runden[1]).empty());
        // Rücknahme: wieder 5 in seiner Gruppe. Ein Ausfall ohne Ersatz ändert die Gruppen nicht (AJS-A5), auch nicht
        // in den folgenden Runden: 7 Wertungsrichter ergäben keine zulässige Besetzung.
        {
            Veranstaltung leer;
            Turnier x = t;
            const auto davor = x.runden[1].ajs.gruppen;
            QVERIFY(nimmWertungsrichterHeraus(x, davor[0][0]) && nimmWertungsrichterHeraus(x, davor[0][1]));
            QCOMPARE(x.runden[1].ajs.gruppen, davor);
            QVERIFY(ajsAusgefallen(x.runden[1].ajs, davor[0][0]) && ajsAusgefallen(x.runden[1].ajs, davor[0][1]));
            QCOMPARE(aktiveWertungsrichter(x), 6);
            QVERIFY(pruefeAjsFestlegung(x, x.runden[1]).empty());
            QVERIFY(nimmGerichtswechselZurueck(leer, x, "", "Test") && nimmGerichtswechselZurueck(leer, x, "", "Test"));
            QCOMPARE(x.runden[1].ajs.gruppen, davor);
            QVERIFY(x.runden[1].ajs.ausgefallen.empty() && aktiveWertungsrichter(x) == 8);
            QVERIFY(nimmGerichtswechselZurueck(leer, x, "", "Test"));
            QCOMPARE(effektiveWertungsrichter(x, x.runden[1]), (std::vector<int>{1, 2, 9, 4, 5, 6, 7, 8}));
            QCOMPARE(ajsGruppeVon(x.runden[1].ajs, 5), gruppe);
            // Der Ersatz 9 für 3 stand vor dem Anlegen der Runde fest: Einteilung der Vorgängerrunde.
            QVERIFY(nimmGerichtswechselZurueck(leer, x, "", "Test"));
            QCOMPARE(x.runden[1].ajs.gruppen, gruppen);
        }
        // Fällt einer mitten in der Runde aus, gilt das auch für die nächste.
        {
            Turnier x = ohne;
            x.ablauf.runde = 0;
            x.ablauf.schritt = Ablaufschritt::Wertung;
            QVERIFY(nimmWertungsrichterHeraus(x, 3));
            QVERIFY(streicheAusLaufenderRunde(x, 0, 3));
            QCOMPARE(x.runden[0].ajs.gruppen, gruppen);
            QVERIFY(ajsAusgefallen(x.runden[0].ajs, 3));
            QVERIFY2(legeFolgerundeNachAjsAn(x, 0, 3, Rundenart::Endrunde, wdsf(), &fehler), fehler.c_str());
            QVERIFY(ajsAusgefallen(x.runden[1].ajs, 3));
            QCOMPARE(x.runden[1].ajs.gruppen, gruppen);
        }
        // Ab dem ersten AJS-Wert (auch aus einem Digi-Bogen) bleibt das Gericht der Runde samt Gruppen.
        setzeAjsWertung(t.runden[1].ajs, 0, 2, 10, 700);
        const auto fest = t.runden[1].ajs.gruppen;
        QVERIFY(setzeErsatzwertungsrichter(t, 6, 11));
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), (std::vector<int>{1, 2, 9, 4, 10, 6, 7, 8}));
        QCOMPARE(t.runden[1].ajs.gruppen, fest);
        // Zwei fallen aus derselben Gruppe aus: neuer Vorschlag mit gleich großen Gruppen.
        std::vector<int> rest = ohne.wertungsrichterIds;
        std::erase(rest, gruppen[0][0]);
        std::erase(rest, gruppen[0][1]);
        setzeWertungsrichter(ohne, rest);
        QVERIFY2(legeFolgerundeNachAjsAn(ohne, 0, 3, Rundenart::Endrunde, wdsf(), &fehler), fehler.c_str());
        QCOMPARE(effektiveWertungsrichter(ohne, ohne.runden[1]), rest);
        QCOMPARE(ohne.runden[1].ajs.gruppen[0].size(), std::size_t(3));
        QCOMPARE(ohne.runden[1].ajs.gruppen[1].size(), std::size_t(3));
    }

    // Kleinfund 5a (Schritt 8): Ausgeschiedene einer AJS-Auswahlrunde mit DQ nach
    // Tanz 1 stehen hinten wie im Gesamtergebnis (nicht nach ihren Punkten), und
    // ein disqualifiziertes Paar wird nie als Nachrücker vorgeschlagen.
    void ajsVorrundeDisqualifikationHinten()
    {
        Turnier t;
        t.turnierform = "WDSF WM";
        t.startgruppe = "Adult";
        t.taenze = {"Samba", "Cha-Cha-Cha"};
        for (int i = 1; i <= 8; ++i)
            t.wertungsrichterIds.push_back(i);
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.startnummern = {1, 2, 3, 4};
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs = vierPaare(); // Paar 4 hat die meisten Punkte
        r.ajs.toleranz = 120;
        r.ausfaelle.push_back({4, 1, Ausfallart::Disqualifikation, false, "erfunden"}); // nach Tanz 1
        t.runden.push_back(r);
        Runde fin;
        fin.art = Rundenart::Endrunde;
        fin.startnummern = {2, 3};
        t.runden.push_back(fin);
        normalisiere(t);
        const auto aus = ausgeschiedenePaare(t, 0);
        QCOMPARE(aus.size(), std::size_t(2));
        QCOMPARE(aus[0].startnummer, 1);
        QCOMPARE(aus[0].platzVon, 3);
        QCOMPARE(aus[1].startnummer, 4); // trotz der höchsten Punkte hinten
        QCOMPARE(aus[1].platzVon, 4);
        QCOMPARE(nachrueckKandidaten(t, 1), (std::vector<int>{1}));
        // Ohne Paar 1 bleibt nur das disqualifizierte: kein Nachrücker.
        t.runden[1].startnummern = {1, 2, 3};
        normalisiere(t);
        QVERIFY(nachrueckKandidaten(t, 1).empty());
    }

    void disqualifikationWdsfImGesamtergebnis()
    {
        QCOMPARE(wdsf().regeln.schalter.dqPlatzEndrunde, std::string("letzterDerRunde"));
        // Vorrunde 5 Paare, 2 weiter ins Finale; Paar 13 (D) in der Vorrunde.
        Rundenteilnahme vr;
        vr.startnummern = {11, 12, 13, 14, 15};
        vr.kreuze = {5, 5, 4, 3, 1};
        Rundenteilnahme fr;
        fr.endrunde = true;
        fr.startnummern = {11, 12};
        fr.endplaetze = {2, 1};
        Gesamtergebnis g = setzeGesamtergebnis({vr, fr}, {13}, true, true);
        const Ergebniszeile *d = nullptr;
        for (const auto &z : g.zeilen)
            if (z.startnummer == 13)
                d = &z;
        QVERIFY(d);
        QCOMPARE(d->platz, (Platzbereich{5, 5})); // letzter Platz der Runde
        QCOMPARE(d->status, Ergebnisstatus::Disqualifiziert);
        g = setzeGesamtergebnis({vr, fr}, {13}, false, false); // aufrücken (HB 1.4)
        for (const auto &z : g.zeilen)
            if (z.startnummer == 13)
                QCOMPARE(z.platz.von, 0);
            else if (z.startnummer == 15)
                QCOMPARE(z.platz, (Platzbereich{4, 4}));
        // Finale: auch dort Letzter der Runde, selbst mit gewonnener Wertung (Disqualifikation nach dem letzten Tanz).
        g = setzeGesamtergebnis({vr, fr}, {12}, true, true);
        QCOMPARE(g.zeilen[0].startnummer, 11);
        QCOMPARE(g.zeilen[0].platz, (Platzbereich{1, 1}));
        QCOMPARE(g.zeilen[1].startnummer, 12);
        QCOMPARE(g.zeilen[1].platz, (Platzbereich{2, 2}));
        QCOMPARE(g.zeilen[1].status, Ergebnisstatus::Disqualifiziert);
    }

    void ladepruefungGeltung()
    {
        const AjsRegeln &g = wdsf().regeln.ajs;
        QJsonObject o = ajsRegelnJson(g);
        AjsRegeln z;
        QStringList f;
        QVERIFY2(leseAjsRegeln(o, z, &f), qPrintable(f.join(u'\n')));
        QCOMPARE(z.geltung.size(), g.geltung.size());
        QCOMPARE(ajsToleranzvorgabe(z, "WDSF World Open", "finale").hundertstel, 150);
        QVERIFY(ajsToleranzvorgabe(z, "WDSF Super Grand Prix", "finale").chairperson);
        QVERIFY(ajsToleranzvorgabe(z, "WDSF World Cup", "finale").ermessen);
        // Streng: Toleranz außerhalb der Liste, unbekannter Rundentyp, Vorgabe trotz Chairperson.
        auto mitGeltung = [&](const QJsonObject &x) {
            QJsonObject k = o;
            k["geltung"] = QJsonArray{x};
            AjsRegeln y;
            QStringList fe;
            return leseAjsRegeln(k, y, &fe);
        };
        QVERIFY(!mitGeltung(QJsonObject{{"formen", QJsonArray{"X"}}, {"runden", QJsonArray{"finale"}},
                                        {"toleranz", QJsonObject{{"finale", 110}}}}));
        QVERIFY(!mitGeltung(QJsonObject{{"formen", QJsonArray{"X"}}, {"runden", QJsonArray{"finale"}},
                                        {"toleranz", QJsonObject{{"halbfinale", 120}}}}));
        QVERIFY(!mitGeltung(QJsonObject{{"formen", QJsonArray{"X"}}, {"runden", QJsonArray{"finale"}},
                                        {"festlegung", "chairperson"}, {"toleranz", QJsonObject{{"finale", 120}}}}));
        QVERIFY(!mitGeltung(QJsonObject{{"formen", QJsonArray{"X"}}, {"runden", QJsonArray{"finale"}}, {"festlegung", "turnierleiter"}}));
        // Alte Dateien ohne die neuen Felder bleiben lesbar.
        QVERIFY(mitGeltung(QJsonObject{{"formen", QJsonArray{"X"}}, {"runden", QJsonArray{"finale"}}}));
    }
};

QTEST_GUILESS_MAIN(TstAjs)
#include "tst_ajs.moc"
