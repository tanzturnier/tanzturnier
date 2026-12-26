// Export des ZWE-Portals (*.zwex) in die Liste der Wertungsrichter
// (src/esv/zweimport.*). Aufbau wie eine echte Datei, Personen ERFUNDEN.
#include "esv/zweimport.h"

#include <QtTest>

using namespace tz;

namespace {

const QByteArray kExport = R"([
{"id":"DE100000001","wdsfMin":null,"titel":"Dr.","vorname":"Anna","nachname":"Ahorn","club":{"name":"TSC Gr\u00fcn-Wei\u00df Erfunden","ltv":"TNW"},"staat":"GER","lizenzen":["WR-S-Std","WR-A-Lat"],"turniere":[]},
{"id":"DE100000002","wdsfMin":10090002,"titel":null,"vorname":"Bernd","nachname":"Buche","club":{"name":"TC Muster","ltv":"LTVBerlin"},"staat":"GER","lizenzen":["WR-C"],"turniere":[]},
{"id":null,"wdsfMin":null,"titel":null,"vorname":"Cees","nachname":"van Dam","club":{"name":"Niederlande","ltv":null},"staat":"NED","lizenzen":["WR-S-Std","WR-S-Lat"],"turniere":[]}])";

const QDateTime kJetzt(QDate(2027, 3, 1), QTime(10, 0));
using Lizenzen = std::vector<std::string>;

bool istLand(const QString &s) { return s == QStringLiteral("Niederlande"); }
ZweImportbericht lies(Veranstaltung &v, const QByteArray &datei = kExport, int jahr = 2027) { return uebernimmZwe(v, datei, jahr, kJetzt, istLand); }

Wertungsrichter person(int id, const std::string &kennung, const std::string &name, const std::string &dtvId = {}, const std::string &nation = {})
{
    Wertungsrichter w;
    w.id = id;
    w.kennung = kennung;
    w.name = name;
    w.verbandsId = dtvId;
    w.verein.nation = nation;
    return w;
}

} // namespace

class TstZweimport : public QObject {
    Q_OBJECT
private slots:
    void leereListe()
    {
        Veranstaltung v;
        const ZweImportbericht b = lies(v);
        QVERIFY2(b.fehler.isEmpty(), qPrintable(b.fehler));
        QCOMPARE(b.neu, 3);
        QCOMPARE(b.hinweise, QStringList());
        QCOMPARE(v.wertungsrichter.size(), size_t(3));
        const Wertungsrichter &a = v.wertungsrichter[0], &c = v.wertungsrichter[2];
        QCOMPARE(a.id, 1);
        QCOMPARE(a.kennung, std::string("A"));
        QCOMPARE(a.name, std::string("Dr. Anna Ahorn"));
        QCOMPARE(a.verein.name, std::string("TSC Grün-Weiß Erfunden"));
        QCOMPARE(a.verein.ltv, std::string("TNW"));
        QCOMPARE(a.verein.nation, std::string("GER"));
        QCOMPARE(a.verbandsId, std::string("DE100000001"));
        QCOMPARE(a.esvLizenzen.lizenzen, (Lizenzen{"WR-S-Std", "WR-A-Lat"}));
        QCOMPARE(a.esvLizenzen.jahr, 2027);
        QCOMPARE(a.esvLizenzen.abgerufen, std::string("2027-03-01"));
        QCOMPARE(a.esvLizenzen.quelle, std::string(kLizenzquelleZwe));
        QVERIFY(!a.ausEsv); // bleibt änderbar
        QCOMPARE(v.wertungsrichter[1].wdsfId, std::string("10090002"));
        QCOMPARE(c.kennung, std::string("C"));
        QVERIFY(c.verbandsId.empty());
        QCOMPARE(c.verein.nation, std::string("NED"));
        QVERIFY(c.verein.name.empty()); // das Land ist kein Verein
    }

    void nocheinmal()
    {
        Veranstaltung v;
        lies(v);
        const ZweImportbericht b = lies(v);
        QCOMPARE(b.neu, 0);
        QCOMPARE(b.aktualisiert, 0);
        QCOMPARE(b.unveraendert, 3);
        QCOMPARE(v.wertungsrichter.size(), size_t(3));
    }

    // Von Hand Eingetragene werden ergänzt; Kennung, Zuteilung und Übrige bleiben.
    void ergaenztVorhandene()
    {
        Veranstaltung v;
        v.wertungsrichter = {person(7, "X", "anna  ahorn"), person(8, "A", "B. Buche", "de100000002"), person(9, "B", "Dora Dorn")};
        Turnier t;
        t.wertungsrichterIds = {7, 9};
        v.turniere.push_back(t);
        const ZweImportbericht b = lies(v);
        QCOMPARE(b.neu, 1);
        QCOMPARE(b.aktualisiert, 2);
        QCOMPARE(b.personen, (std::vector<int>{7, 8, 10}));
        QCOMPARE(v.wertungsrichter.size(), size_t(4));
        QCOMPARE(v.wertungsrichter[0].kennung, std::string("X"));
        QCOMPARE(v.wertungsrichter[0].name, std::string("Dr. Anna Ahorn"));
        QCOMPARE(v.wertungsrichter[0].verbandsId, std::string("DE100000001"));
        QCOMPARE(v.wertungsrichter[1].name, std::string("Bernd Buche"));
        QCOMPARE(v.wertungsrichter[2].name, std::string("Dora Dorn"));
        QCOMPARE(v.wertungsrichter[3].kennung, std::string("C")); // erste freie
        QCOMPARE(v.turniere[0].wertungsrichterIds, (std::vector<int>{7, 9}));
    }

    void gleicherNameAnderePerson()
    {
        Veranstaltung v;
        v.wertungsrichter = {person(1, "A", "Anna Ahorn", "DE100000099"), person(2, "B", "Cees van Dam", {}, "BEL")};
        const ZweImportbericht b = lies(v);
        QCOMPARE(b.neu, 3);
        QCOMPARE(b.hinweise.size(), 2);
        QCOMPARE(v.wertungsrichter[0].verbandsId, std::string("DE100000099"));
        QCOMPARE(v.wertungsrichter[1].verein.nation, std::string("BEL"));
    }

    void esvGehtVor()
    {
        Veranstaltung v;
        Wertungsrichter w = person(1, "A", "Name der ESV", "DE100000001", "GER");
        w.ausEsv = true;
        w.esvLizenzen = {{"WR-C"}, "2027-02-01", 2027, false, {}};
        v.wertungsrichter = {w};
        QCOMPARE(lies(v).unveraendert, 1);
        QCOMPARE(v.wertungsrichter[0].name, std::string("Name der ESV"));
        QCOMPARE(v.wertungsrichter[0].esvLizenzen.lizenzen, (Lizenzen{"WR-C"}));
        v.wertungsrichter[0].esvLizenzen.jahr = 2026; // Vorjahr: der Export ist neuer
        QCOMPARE(lies(v).aktualisiert, 1);
        QVERIFY(v.wertungsrichter[0].ausEsv);
        QCOMPARE(v.wertungsrichter[0].name, std::string("Name der ESV"));
        QCOMPARE(v.wertungsrichter[0].esvLizenzen.lizenzen, (Lizenzen{"WR-S-Std", "WR-A-Lat"}));
    }

    void doppeltUndOhneNamenUndTurniere()
    {
        Veranstaltung v;
        const ZweImportbericht b = lies(v, R"([{"id":"DE1","nachname":"Eins","turniere":[{"id":5}]},{"id":"DE1","nachname":"Eins"},{"id":"DE2"}])");
        QCOMPARE(b.neu, 1);
        QCOMPARE(b.unveraendert, 0);
        QCOMPARE(b.hinweise.size(), 2);
        QVERIFY(v.wertungsrichter[0].esvLizenzen.abgerufen.empty()); // nichts genannt heißt nicht „keine Lizenz“
    }

    void fremdeDatei_data()
    {
        QTest::addColumn<QByteArray>("datei");
        QTest::newRow("leer") << QByteArray();
        QTest::newRow("kein JSON") << QByteArray("PK\x03\x04");
        QTest::newRow("abgeschnitten") << kExport.left(300);
        QTest::newRow("Objekt") << QByteArray("{\"wertungsrichter\":[]}");
        QTest::newRow("andere Liste") << QByteArray("[{\"titel\":\"Herbstpokal\"}]");
        QTest::newRow("Zahlen") << QByteArray("[1,2]");
        QTest::newRow("leere Liste") << QByteArray("[]");
    }
    void fremdeDatei()
    {
        QFETCH(QByteArray, datei);
        Veranstaltung v;
        v.wertungsrichter = {person(1, "A", "Anna Ahorn")};
        QVERIFY(!lies(v, datei).fehler.isEmpty());
        QCOMPARE(v.wertungsrichter.size(), size_t(1));
        QCOMPARE(v.wertungsrichter[0].name, std::string("Anna Ahorn"));
    }

    void lizenzjahr()
    {
        QCOMPARE(zweLizenzjahr(QStringLiteral("/tmp/20260702-1262-1936_Export.zwex"), 2027), 2026);
        QCOMPARE(zweLizenzjahr(QStringLiteral("Export.zwex"), 2027), 2027);
        QCOMPARE(zweLizenzjahr(QStringLiteral("99999999.zwex"), 2027), 2027);
    }

    // Lokale Prüfung mit einer echten Datei: TZ_ZWEX=pfad. Echte Exporte enthalten Personendaten und gehören nicht ins Repository.
    void echteDatei()
    {
        QFile f(qEnvironmentVariable("TZ_ZWEX"));
        if (f.fileName().isEmpty() || !f.open(QIODevice::ReadOnly))
            QSKIP("TZ_ZWEX nicht gesetzt");
        Veranstaltung v;
        const ZweImportbericht b = lies(v, f.readAll());
        QVERIFY2(b.fehler.isEmpty(), qPrintable(b.fehler));
        QVERIFY(b.neu > 0);
        qInfo() << b.neu << "neu, Hinweise:" << b.hinweise << "letzte Kennung" << v.wertungsrichter.back().kennung.c_str();
    }
};

QTEST_GUILESS_MAIN(TstZweimport)
#include "tst_zweimport.moc"
