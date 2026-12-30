// Tänze je Startklasse, vor allem Klasse E: ein Tanz je Turnier (TSO F I 3.2 „E: ein Tanz aus LW, TG, WW, SF,
// QS, SB, CC, RB, PD, JV“, ebenso 4.9.2). Regeldaten, Vorbelegung, Hinweis im
// Ablauf, ESV-Import, ältere eingebettete Regelstände.

#include "daten/speicher.h"
#include "esv/esvimport.h"
#include "kern/stammdaten.h"
#include "testregelwerk.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include <algorithm>
#include <tuple>

using namespace tz;

namespace {

using L = std::vector<std::string>;
const L kStandard{"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
const L kLatein{"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};

QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

const Wettbewerbsart &einzel(const char *fassung) { return *tso(fassung).wettbewerbsart("Einzel"); }

Turnier turnier(const std::string &klasse, const std::string &art, const L &taenze)
{
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = klasse;
    t.turnierart = art;
    t.taenze = taenze;
    return t;
}

// Hinweis „Tänze weichen …“ im Schritt Prüfung; leer = keiner.
std::string tanzhinweis(const Wettbewerbsart &w, const Turnier &t)
{
    Veranstaltung v;
    v.datumVon = "2027-03-01";
    Ablaufkontext k;
    k.wettbewerbsart = &w;
    for (const std::string &h : schrittHinweise(v, t, k, "2027-03-01T08:00:00"))
        if (h.starts_with("Tänze weichen"))
            return h;
    return {};
}

} // namespace

class TstEKlasse : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    void regeldaten_data()
    {
        QTest::addColumn<QByteArray>("fassung");
        QTest::newRow("2026") << QByteArray("2026");
        QTest::newRow("2027") << QByteArray("2027");
    }
    void regeldaten()
    {
        QFETCH(QByteArray, fassung);
        const Wettbewerbsart &w = einzel(fassung.constData());
        for (const auto &[art, alle] : {std::pair{"Standard", kStandard}, std::pair{"Latein", kLatein}}) {
            QCOMPARE(w.tanzanzahl(art, "E", "Hauptgruppe"), 1);
            QCOMPARE(w.taenzeFuer(art, "E"), alle); // wählbar
            QVERIFY(w.vorbelegteTaenze(art, "E").empty());
            for (const std::string &tanz : alle)
                QVERIFY2(w.taenzeRegelgerecht({tanz}, art, "E"), tanz.c_str());
            QVERIFY(!w.taenzeRegelgerecht({}, art, "E"));
            QVERIFY(!w.taenzeRegelgerecht({alle[0], alle[1]}, art, "E"));
            QVERIFY(!w.taenzeRegelgerecht(alle, art, "E"));
            // Alle anderen Klassen wie bisher: Vorbelegung = Tänze der Klasse, nur diese passen.
            for (const char *klasse : {"D", "C", "B", "A", "S", ""}) {
                L soll = alle;
                if (std::string(klasse) == "D")
                    std::erase(soll, std::string(art) == "Standard" ? "Wiener Walzer" : "Paso Doble");
                QCOMPARE(w.tanzanzahl(art, klasse), 0);
                QCOMPARE(w.taenzeFuer(art, klasse), soll);
                QCOMPARE(w.vorbelegteTaenze(art, klasse), soll);
                QVERIFY(w.taenzeRegelgerecht(soll, art, klasse));
                QVERIFY(!w.taenzeRegelgerecht({soll[0]}, art, klasse));
            }
        }
        QVERIFY(!w.taenzeRegelgerecht({"Samba"}, "Standard", "E")); // andere Turnierart
    }

    // Auswahl unter mehreren: verschiedene Tänze, Reihenfolge der TSO (F I 3.3).
    void mehrereZurAuswahl()
    {
        Wettbewerbsart w = einzel("2027");
        for (auto &k : w.taenzeJeKlasse)
            if (k.klasse == "E")
                k.anzahl = 2;
        QVERIFY(w.taenzeRegelgerecht({"Tango", "Quickstep"}, "Standard", "E"));
        QVERIFY(!w.taenzeRegelgerecht({"Quickstep", "Tango"}, "Standard", "E"));
        QVERIFY(!w.taenzeRegelgerecht({"Tango", "Tango"}, "Standard", "E"));
    }

    void laderPrueftAnzahl_data()
    {
        QTest::addColumn<QJsonValue>("wert");
        QTest::newRow("0") << QJsonValue(0);
        QTest::newRow("6 von 5") << QJsonValue(6);
        QTest::newRow("Text") << QJsonValue(QStringLiteral("1"));
        QTest::newRow("Bruch") << QJsonValue(1.5);
    }
    void laderPrueftAnzahl()
    {
        QFETCH(QJsonValue, wert);
        for (const char *datei : {"/dtv-tso-2026.json", "/dtv-tso-2027.json"}) {
            QJsonObject o = QJsonDocument::fromJson(lies(QStringLiteral(TZ_REGELWERK_ORDNER) + QLatin1String(datei))).object();
            QJsonArray arten = o["wettbewerbsarten"].toArray();
            QJsonObject art = arten[0].toObject();
            QJsonArray tk = art["taenzeJeKlasse"].toArray();
            QJsonObject e = tk[2].toObject();
            QCOMPARE(e["klasse"].toString(), QStringLiteral("E"));
            e["anzahl"] = wert;
            tk[2] = e;
            art["taenzeJeKlasse"] = tk;
            arten[0] = art;
            o["wettbewerbsarten"] = arten;
            Regelwerk r;
            QString fehler;
            QVERIFY(!ladeRegelwerk(QJsonDocument(o).toJson(), r, &fehler));
            QVERIFY2(fehler.contains(QStringLiteral("wettbewerbsarten[0].taenzeJeKlasse[2].anzahl")), qPrintable(fehler));
        }
    }

    void hinweisImAblauf()
    {
        for (const char *fassung : {"2026", "2027"}) {
            const Wettbewerbsart &w = einzel(fassung);
            QCOMPARE(tanzhinweis(w, turnier("E", "Standard", {"Quickstep"})), std::string());
            QCOMPARE(tanzhinweis(w, turnier("E", "Latein", {"Paso Doble"})), std::string());
            const std::string soll = "Tänze weichen vom Regelwerk ab (E Standard: Anzahl 1, wählbar Langsamer Walzer, Tango, "
                                     "Wiener Walzer, Slowfox, Quickstep).";
            QCOMPARE(tanzhinweis(w, turnier("E", "Standard", kStandard)), soll);
            QCOMPARE(tanzhinweis(w, turnier("E", "Standard", {})), soll);
            // andere Klassen: Wortlaut und Anlass wie bisher
            QCOMPARE(tanzhinweis(w, turnier("D", "Standard", kStandard)),
                     std::string("Tänze weichen vom Regelwerk ab (D Standard: Langsamer Walzer, Tango, Slowfox, Quickstep)."));
            QCOMPARE(tanzhinweis(w, turnier("C", "Latein", kLatein)), std::string());
            QVERIFY(!tanzhinweis(w, turnier("C", "Latein", {"Samba"})).empty());
        }
    }

    // Turnierseite: Wahl der Turnierart und der Startklasse.
    void vorbelegung()
    {
        const Wettbewerbsart &w = einzel("2027");
        Turnier t = turnier("E", "Latein", {"Tango"});
        belegeTaenzeVor(t, w);
        QVERIFY(t.taenze.empty()); // zu wählen
        t.taenze = {"Jive"};
        belegeTaenzeVor(t, w); // dieselbe Turnierart noch einmal gewählt
        QCOMPARE(t.taenze, L{"Jive"});
        t.turnierart = "Standard";
        t.runden.emplace_back();
        belegeTaenzeVor(t, w); // mit Runden verschwindet kein Tanz samt Wertungen
        QCOMPARE(t.taenze, L{"Jive"});
        Turnier c = turnier("C", "Latein", {"Tango"});
        belegeTaenzeVor(c, w);
        QCOMPARE(c.taenze, kLatein);
    }

    // „Neues Turnier“: Hauptgruppe D Standard, ohne Tanzhinweis im Schritt Prüfung.
    void vorlage()
    {
        for (const char *fassung : {"2026", "2027"}) {
            const Regelwerk &r = tso(fassung);
            Veranstaltung v;
            v.datumVon = "2027-03-01";
            v.turniere.push_back(turnier("C", "Latein", kLatein));
            const Turnier t = vorlageTurnier(v, &r);
            QCOMPARE(t.id, 2);
            QCOMPARE(t.datum, v.datumVon);
            QCOMPARE(t.startgruppe, std::string("Hauptgruppe"));
            QCOMPARE(t.startklasse, std::string("D"));
            QCOMPARE(t.turnierart, std::string("Standard"));
            QCOMPARE(t.taenze, (L{"Langsamer Walzer", "Tango", "Slowfox", "Quickstep"}));
            const Wettbewerbsart *w = r.wettbewerbsart(t.wettbewerbsart);
            QVERIFY(w);
            QCOMPARE(tanzhinweis(*w, t), std::string());
        }
        QVERIFY(vorlageTurnier({}, nullptr).taenze.empty());
    }

    void klassenwechsel()
    {
        const Wettbewerbsart &w = einzel("2027");
        auto nach = [&w](Turnier t, const char *klasse) {
            wechsleStartklasse(t, &w, klasse);
            return t.startklasse == klasse ? t.taenze : L{"Klasse nicht gesetzt"};
        };
        const L d{"Langsamer Walzer", "Tango", "Slowfox", "Quickstep"};
        QCOMPARE(nach(turnier("D", "Standard", kStandard), "E"), L{}); // D mit allen fünf (Vorlage bis 2026-12-27)
        QCOMPARE(nach(turnier("D", "Standard", d), "E"), L{});
        QCOMPARE(nach(turnier("C", "Standard", {"Tango", "Slowfox"}), "E"), (L{"Tango", "Slowfox"})); // eigene Wahl bleibt
        QCOMPARE(nach(turnier("E", "Standard", {}), "D"), d);
        QCOMPARE(nach(turnier("E", "Standard", {"Tango"}), "C"), kStandard);
        // Zwischen D und den höheren Klassen
        const L dLatein{"Samba", "Cha-Cha-Cha", "Rumba", "Jive"};
        for (const char *klasse : {"C", "B", "A", "S"}) {
            QCOMPARE(nach(turnier(klasse, "Standard", kStandard), "D"), d);
            QCOMPARE(nach(turnier("D", "Standard", d), klasse), kStandard);
            QCOMPARE(nach(turnier(klasse, "Latein", kLatein), "D"), dLatein);
            QCOMPARE(nach(turnier("D", "Latein", dLatein), klasse), kLatein);
        }
        QCOMPARE(nach(turnier("D", "Standard", kStandard), "C"), kStandard);
        // Eigene Auswahl bleibt, auch eine leere und die vier Tänze der D in einer C.
        for (const L &wahl : {L{"Tango", "Slowfox"}, L{}, d})
            QCOMPARE(nach(turnier("C", "Standard", wahl), "D"), wahl);
        for (const L &wahl : {L{"Tango", "Slowfox"}, L{}})
            QCOMPARE(nach(turnier("D", "Standard", wahl), "C"), wahl);
        // Gleiche Vorgabe oder dieselbe Klasse noch einmal gewählt: nichts ändert sich.
        QCOMPARE(nach(turnier("C", "Standard", d), "B"), d);
        QCOMPARE(nach(turnier("D", "Standard", kStandard), "D"), kStandard);
        QCOMPARE(nach(turnier("E", "Standard", {"Tango"}), "E"), L{"Tango"});
        // Mit angelegten Runden bleibt alles stehen.
        for (const auto &[von, zu, taenze] : {std::tuple{"D", "E", d}, std::tuple{"D", "C", d}, std::tuple{"C", "D", kStandard}}) {
            Turnier r = turnier(von, "Standard", taenze);
            r.runden.emplace_back();
            QCOMPARE(nach(r, zu), taenze);
        }
        Turnier ohne = turnier("D", "Standard", d);
        wechsleStartklasse(ohne, nullptr, "E");
        QCOMPARE(ohne.startklasse, std::string("E"));
        QCOMPARE(ohne.taenze, d);
    }

    void esvImport()
    {
        EsvVeranstaltungsdaten daten;
        daten.veranstaltung.id = 1;
        for (const auto &[von, id] : {std::pair{QDate(2026, 6, 1), 10}, std::pair{QDate(2027, 6, 1), 20}}) {
            daten.veranstaltung.von = daten.veranstaltung.bis = von;
            daten.veranstaltung.turniere.clear();
            for (const char *klasse : {"E", "D", "C"}) {
                EsvTurnier e;
                e.id = id + static_cast<int>(daten.veranstaltung.turniere.size());
                e.von = von.startOfDay();
                e.wettbewerbsart = QStringLiteral("Einzel");
                e.turnierform = QStringLiteral("OT");
                e.startgruppe = QStringLiteral("Hgr");
                e.startklasseLiga = QLatin1String(klasse);
                e.turnierart = QStringLiteral("Lat");
                daten.veranstaltung.turniere << e;
            }
            EsvImportbericht b;
            const Veranstaltung v = veranstaltungAusEsv(daten, {}, &b);
            QCOMPARE(v.turniere.size(), std::size_t(3));
            QCOMPARE(v.turniere[0].startklasse, std::string("E"));
            QVERIFY(v.turniere[0].taenze.empty());
            QCOMPARE(v.turniere[1].taenze, (L{"Samba", "Cha-Cha-Cha", "Rumba", "Jive"}));
            QCOMPARE(v.turniere[2].taenze, kLatein);
            const QStringList tanz = b.hinweise.filter(QStringLiteral("Tanz")) + b.hinweise.filter(QStringLiteral("Tänze"));
            QCOMPARE(tanz.size(), 1);
            QVERIFY2(tanz[0].contains(QStringLiteral("Die ESV nennt den Tanz nicht")), qPrintable(tanz[0]));
        }
    }

    // So kommt die Klasse E wirklich: ein Turnier je Tanz, der Tanz als Turnierart.
    void esvImportEinzeltanz()
    {
        EsvVeranstaltungsdaten daten;
        daten.veranstaltung.id = 1;
        daten.veranstaltung.von = daten.veranstaltung.bis = QDate(2027, 1, 24);
        for (const auto &[art, tanz] : {std::pair{"Einzel", "LW"}, std::pair{"Einzel", "TG"}, std::pair{"Einzel", "QU"}, std::pair{"Solo", "CC"}}) {
            EsvTurnier e;
            e.id = 145359 + static_cast<int>(daten.veranstaltung.turniere.size());
            e.von = daten.veranstaltung.von.startOfDay();
            e.wettbewerbsart = QLatin1String(art);
            e.turnierform = QStringLiteral("OT");
            e.startgruppe = QStringLiteral("Hgr");
            e.startklasseLiga = QStringLiteral("E");
            e.turnierart = QLatin1String(tanz);
            daten.veranstaltung.turniere << e;
        }
        EsvImportbericht b;
        const Veranstaltung v = veranstaltungAusEsv(daten, {}, &b);
        QCOMPARE(v.turniere.size(), std::size_t(4));
        const std::pair<const char *, const char *> soll[] = {
            {"Standard", "Langsamer Walzer"}, {"Standard", "Tango"}, {"Standard", "Quickstep"}, {"Latein", "Cha-Cha-Cha"}};
        for (std::size_t i = 0; i < 4; ++i) {
            const Turnier &t = v.turniere[i];
            QCOMPARE(t.startklasse, std::string("E"));
            QCOMPARE(t.turnierart, std::string(soll[i].first));
            QCOMPARE(t.taenze, (L{soll[i].second}));
            QCOMPARE(artImNamen(t), std::string(soll[i].second)); // sonst hießen alle gleich
            const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart);
            QVERIFY(w && w->taenzeRegelgerecht(t.taenze, t.turnierart, t.startklasse, t.startgruppe));
        }
        QCOMPARE(v.turniere[3].wettbewerbsart, std::string("SoloStdLat"));
        QVERIFY2(b.hinweise.filter(QStringLiteral("Tanz")).isEmpty() && b.hinweise.filter(QStringLiteral("Tänze")).isEmpty(),
                 qPrintable(b.hinweise.join(QLatin1Char('\n'))));
    }

    // Bestand: Eine Datei mit dem Regelstand vor dieser Änderung lädt, behält ihre
    // Tänze und ihren eingebetteten Stand und schreibt beides unverändert zurück.
    void bestandsdateiBleibt_data()
    {
        QTest::addColumn<QString>("fassung");
        QTest::addColumn<QStringList>("taenze");
        for (const char *f : {"2026", "2027"}) {
            QTest::addRow("%s, ein Tanz", f) << QString::fromLatin1(f) << QStringList{QStringLiteral("Tango")};
            QTest::addRow("%s, alle", f) << QString::fromLatin1(f)
                                         << QStringList{QStringLiteral("Langsamer Walzer"), QStringLiteral("Tango"), QStringLiteral("Wiener Walzer"),
                                                        QStringLiteral("Slowfox"), QStringLiteral("Quickstep")};
        }
    }
    void bestandsdateiBleibt()
    {
        QFETCH(QString, fassung);
        QFETCH(QStringList, taenze);
        QJsonObject o = QJsonDocument::fromJson(lies(QStringLiteral(TZ_TESTDATEN "/vergleichslauf/veranstaltungen/zufall-dtv-%1-3.json").arg(fassung))).object();
        QJsonArray ts = o["turniere"].toArray();
        QVERIFY(!ts.isEmpty());
        QJsonObject t = ts[0].toObject();
        t["startklasse"] = QStringLiteral("E");
        t["turnierart"] = QStringLiteral("Standard");
        t["taenze"] = QJsonArray::fromStringList(taenze);
        t["runden"] = QJsonArray();
        t.remove("ablauf");
        ts[0] = t;
        o["turniere"] = ts;
        const QJsonObject inhalt = o["regelwerk"].toObject()["tsoInhalt"].toObject();
        QVERIFY(!inhalt.isEmpty());

        Veranstaltung v;
        QString fehler;
        QVERIFY2(ausJson(o, v, &fehler), qPrintable(fehler));
        L soll;
        for (const QString &x : taenze)
            soll.push_back(x.toStdString());
        QCOMPARE(v.turniere[0].taenze, soll);
        // Der eingebettete Stand kennt die Auswahl nicht: Regel wie zuvor.
        const Wettbewerbsart *w = regelnDesTurniers(v, v.turniere[0]).wettbewerbsart("Einzel");
        QVERIFY(w);
        QCOMPARE(w->tanzanzahl("Standard", "E"), 0);
        QCOMPARE(w->vorbelegteTaenze("Standard", "E"), kStandard);
        const QJsonObject z = nachJson(v);
        QCOMPARE(z["regelwerk"].toObject()["tsoInhalt"].toObject(), inhalt);
        QCOMPARE(z["turniere"].toArray()[0].toObject()["taenze"].toArray(), t["taenze"].toArray());
    }
};

QTEST_GUILESS_MAIN(TstEKlasse)
#include "tst_eklasse.moc"
