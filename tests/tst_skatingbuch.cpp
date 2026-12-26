// Skating-Rechnung gegen die Beispiele und Lösungen eines Lehrbuchs für die
// Prüfung zum Scrutineer: Martha Williams, „The Skating System, Study Guide“,
// Version 8, August 2024 (docs/anforderungen-wdsf.md 2.1, 2.2). Die Zahlen
// stehen in tests/daten/skating/study-guide-2024.json. Dazu eine Gegenrechnung
// mit einem unabhängigen Programm (gegenrechnung-fellmann.json).
#include "kern/skating.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include <algorithm>
#include <map>

using namespace tz;

namespace {
QJsonObject buch(const char *datei = "study-guide-2024.json")
{
    QFile f(QStringLiteral(TZ_TESTDATEN "/skating/") + QLatin1String(datei));
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}
std::vector<double> zahlen(const QJsonValue &v)
{
    std::vector<double> r;
    for (const auto &x : v.toArray())
        r.push_back(x.toDouble());
    return r;
}
TanzWertungen wertungen(const QJsonValue &v)
{
    TanzWertungen r;
    for (const auto &paar : v.toArray()) {
        r.emplace_back();
        for (const auto &x : paar.toArray())
            r.back().push_back(x.toInt());
    }
    return r;
}
// Das Buch lässt Paare, über die erst Regel 11 entscheidet, auf dem besten der geteilten Plätze.
std::vector<double> besterPlatz(const std::vector<Endplatz> &l)
{
    std::vector<double> r;
    for (const Endplatz &p : l)
        r.push_back(p.platz - (std::count_if(l.begin(), l.end(), [&](const Endplatz &x) { return x.platz == p.platz; }) - 1) / 2.0);
    return r;
}
void zeilen(const char *liste)
{
    QTest::addColumn<QJsonObject>("fall");
    for (const auto &x : buch().value(QLatin1String(liste)).toArray()) {
        const QJsonObject o = x.toObject();
        QTest::newRow(qPrintable(QStringLiteral("S. %1, %2").arg(o["seite"].toInt()).arg(o["name"].toString()))) << o;
    }
}
} // namespace

class TstSkatingbuch : public QObject {
    Q_OBJECT
private slots:
    // Damit keine Beispiele verloren gehen
    void vollstaendig()
    {
        const QJsonObject b = buch();
        QCOMPARE(b["einzeltaenze"].toArray().size(), 94);
        QCOMPARE(b["summen"].toArray().size(), 59);
        QCOMPARE(b["boegen"].toArray().size(), 20);
    }

    // Regeln 5 bis 8
    void einzeltaenze_data() { zeilen("einzeltaenze"); }
    void einzeltaenze()
    {
        QFETCH(QJsonObject, fall);
        const TanzWertungen w = wertungen(fall["wertungen"]);
        QCOMPARE(werteTanz(w), zahlen(fall["plaetze"]));
        // Beispiele mit Druckfehler: die Eingabeprüfung muss ihn finden, sonst darf sie nichts melden.
        QCOMPARE(pruefeEndrunde({w}).empty(), !fall["ungueltig"].toBool());
    }

    // Regeln 9 und 10 auf fertigen Platztabellen
    void summen_data() { zeilen("summen"); }
    void summen()
    {
        QFETCH(QJsonObject, fall);
        const QJsonArray t = fall["tanzplaetze"].toArray();
        std::vector<std::vector<double>> tanz(static_cast<std::size_t>(t[0].toArray().size()));
        for (const auto &paar : t)
            for (std::size_t k = 0; k < tanz.size(); ++k)
                tanz[k].push_back(paar.toArray()[static_cast<int>(k)].toDouble());
        const auto l = werteSumme(tanz, {});
        const auto soll = zahlen(fall["plaetze"]);
        if (!fall["nurRegel9"].toBool()) {
            QCOMPARE(besterPlatz(l), soll);
            return;
        }
        for (std::size_t i = 0; i < l.size(); ++i) // Stand vor Regel 10: Rang nach der Summe
            QCOMPARE(1.0 + std::count_if(l.begin(), l.end(), [&](const Endplatz &x) { return x.summe < l[i].summe; }), soll[i]);
    }

    // 400 Zufalls-Endrunden, gerechnet mit dem unabhängigen Programm von Hanno Fellmann (Quelle in der Datei)
    void gegenrechnungFellmann()
    {
        const QJsonArray faelle = buch("gegenrechnung-fellmann.json")["faelle"].toArray();
        QCOMPARE(faelle.size(), 400);
        std::map<int, int> regeln;
        for (const auto &x : faelle) {
            const QJsonObject fall = x.toObject();
            std::vector<TanzWertungen> w;
            for (const auto &tanz : fall["wertungen"].toArray()) {
                w.emplace_back();
                for (const auto &paar : tanz.toArray()) {
                    w.back().emplace_back();
                    for (const QChar z : paar.toString())
                        w.back().back().push_back(z.digitValue());
                }
            }
            const Endergebnis e = werteEndrunde(w);
            const QJsonArray t = fall["tanzplaetze"].toArray();
            QCOMPARE(t.size(), static_cast<int>(w.size()));
            for (int k = 0; k < t.size(); ++k)
                QCOMPARE(e.tanzplaetze[static_cast<std::size_t>(k)], zahlen(t[k]));
            std::vector<double> ist;
            int regel = 9;
            for (const Endplatz &p : e.plaetze) {
                ist.push_back(p.platz);
                regel = std::max(regel, p.regel);
            }
            QCOMPARE(ist, zahlen(fall["plaetze"]));
            ++regeln[regel];
        }
        QCOMPARE(regeln, (std::map<int, int>{{9, 80}, {10, 120}, {11, 200}}));
    }

    // Drei Paare gehen in Regel 11, ein viertes mit derselben Summe war nach Regel 10 schlechter: Es kommt danach
    // nicht wieder dazu (Lehrbuch S. 105, Schritt 9; TSO Anhang 2, Beispiel N). Gefunden im Vergleich mit dem
    // Programm von Hanno Fellmann, das dieses Paar (Index 5) auf Platz 3 setzt.
    void regel11NimmtSchlechteresPaarNichtWiederDazu()
    {
        const std::vector<TanzWertungen> w{
            {{3, 5, 5}, {1, 7, 6}, {2, 1, 1}, {7, 4, 4}, {5, 6, 2}, {6, 2, 7}, {4, 3, 3}},
            {{5, 6, 1}, {1, 3, 2}, {7, 2, 6}, {4, 7, 4}, {6, 5, 3}, {2, 1, 7}, {3, 4, 5}},
            {{6, 5, 1}, {4, 4, 7}, {5, 3, 4}, {7, 7, 6}, {1, 6, 2}, {3, 1, 3}, {2, 2, 5}},
        };
        QVERIFY(pruefeEndrunde(w).empty());
        std::vector<double> ist;
        for (const Endplatz &p : werteEndrunde(w).plaetze)
            ist.push_back(p.platz);
        QCOMPARE(ist, (std::vector<double>{7, 3, 2, 6, 4, 5, 1}));
    }

    // Regeln 5 bis 11 auf vollständigen Bögen
    void boegen_data() { zeilen("boegen"); }
    void boegen()
    {
        QFETCH(QJsonObject, fall);
        std::vector<TanzWertungen> w;
        for (const auto &tanz : fall["wertungen"].toArray())
            w.push_back(wertungen(tanz));
        QVERIFY(pruefeEndrunde(w).empty());
        const Endergebnis e = werteEndrunde(w);
        const QJsonArray t = fall["tanzplaetze"].toArray();
        for (int i = 0; i < t.size(); ++i)
            for (std::size_t k = 0; k < w.size(); ++k)
                QCOMPARE(e.tanzplaetze[k][static_cast<std::size_t>(i)], t[i].toArray()[static_cast<int>(k)].toDouble());
        std::vector<double> ist;
        for (const Endplatz &p : e.plaetze)
            ist.push_back(p.platz);
        QCOMPARE(ist, zahlen(fall["plaetze"]));
    }
};

QTEST_GUILESS_MAIN(TstSkatingbuch)
#include "tst_skatingbuch.moc"
