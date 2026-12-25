#include "server/digidienst.h"

#include <QTemporaryDir>
#include <QTest>

using namespace tz;

namespace {

Veranstaltung ajsVeranstaltung()
{
    Veranstaltung v;
    v.titel = "AJS-Test";
    v.wertungsrichter = {{1, "A", "Anna"}, {2, "B", "Bernd"}};
    Turnier t;
    t.id = 7;
    t.titel = "AJS-Turnier";
    t.taenze = {"Langsamer Walzer"};
    t.wertungsrichterIds = {1, 2};
    for (int nr : {11, 12}) {
        t.meldungen.push_back({nr, nr});
        v.starter.push_back({nr});
    }
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.startnummern = {11, 12};
    r.taenze = t.taenze;
    r.wertungsrichterIds = t.wertungsrichterIds;
    r.eingabe = Eingabeweg::Digital;
    r.verfahren = Wertungsverfahren::Ajs;
    r.ajs.regeln.vorhanden = true;
    r.ajs.regeln.fassung = "test";
    r.ajs.regeln.verfahren = "ajs-3";
    r.ajs.regeln.wertMin = 100;
    r.ajs.regeln.wertMax = 1000;
    r.ajs.regeln.schritt = 25;
    r.ajs.regeln.gruppen = {"TQ"};
    r.ajs.regeln.komponenten = {{"TQ", "Technical", 1000, 0, 0}};
    r.ajs.regeln.wertungsrichter = {2};
    r.ajs.gruppen = {{1, 2}};
    r.ajs.tanzarten = {AjsTanzart::Gruppe};
    r.ajs.toleranz = 100;
    t.runden = {r};
    v.turniere = {t};
    return v;
}

QJsonArray zeile(std::initializer_list<int> werte)
{
    QJsonArray a;
    for (int x : werte)
        a.append(x);
    return a;
}

} // namespace

class TstDigiAjs : public QObject {
    Q_OBJECT
private slots:
    void rundestandUndVerwaltung()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        d.setzeVeranstaltung(ajsVeranstaltung());
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        QVERIFY2(!freigabe.isEmpty(), qPrintable(fehler));
        const QString sitzung = d.anmelden({{"pin", d.pin(1)}, {"geraet", "ajs-tablet"}}, QHostAddress::LocalHost)
                                     .inhalt["sitzung"].toString();
        QVERIFY(!sitzung.isEmpty());
        auto h = d.sendeAb(sitzung, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({875, 900}))}}, {"revision", 1}});
        QVERIFY2(h.status == 200, qPrintable(h.inhalt["fehler"].toString() + ": " + h.inhalt["text"].toString()));
        auto s = d.rundenstand(7, 0);
        QCOMPARE(s.eingeteilt, 2); // beide WR gehören der AJS-Gruppe an
        // Form für das Tablet: gruppen und werte sind Listen von Listen (digi.js).
        const QJsonObject runde = d.auftrag(sitzung, -1, -1).inhalt["runden"].toArray().at(0).toObject();
        QVERIFY(runde["taenze"].toArray().at(0).toObject()["gruppen"].toArray().at(0).isArray());
        QVERIFY(runde["bogen"].toObject()["werte"].toArray().at(0).isArray());
        QCOMPARE(s.da, 0);         // Abgabe ist noch nicht ins Hauptmodell übernommen
        QVERIFY(!s.alleDa);
        d.meldeUebernahme(7, 0, 1, true, 0);
        s = d.rundenstand(7, 0);
        QCOMPARE(s.da, 1);
        QVERIFY(!s.alleDa);

        const auto aktion = d.verwaltungsAktion({{"aktion", "sitzung_beenden"}, {"wertungsrichterId", 1}, {"wer", "Leitung"}});
        QCOMPARE(aktion.status, 200);
        QCOMPARE(d.auftrag(sitzung, -1, -1).inhalt["fehler"].toString(), QStringLiteral("sitzung_beendet"));
    }

    void absendenUndAblage()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        d.setzeVeranstaltung(ajsVeranstaltung());
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        QVERIFY2(!freigabe.isEmpty(), qPrintable(fehler));
        const QString sitzung = d.anmelden({{"pin", d.pin(1)}, {"geraet", "ajs-tablet"}}, QHostAddress::LocalHost)
                                     .inhalt["sitzung"]
                                     .toString();
        QVERIFY(!sitzung.isEmpty());

        auto h = d.sendeAb(sitzung, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({850, -1}))}}, {"revision", 1}});
        QCOMPARE(h.status, 422);
        QVERIFY2(h.inhalt["fehler"].toString() == QStringLiteral("unvollstaendig"), qPrintable(h.inhalt["fehler"].toString() + ": " + h.inhalt["text"].toString()));

        h = d.sendeAb(sitzung, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({875, 900}))}}, {"revision", 2}});
        QVERIFY2(h.status == 200, qPrintable(h.inhalt["fehler"].toString() + ": " + h.inhalt["text"].toString()));
        QVERIFY(h.inhalt["abgesendet"].toBool());
        QVERIFY(!h.inhalt["pruefsumme"].toString().isEmpty());
        QCOMPARE(h.inhalt["kurz"].toString().count('-'), 3);
        const DigiBogen *b = d.bogen(7, 0, 1, 0);
        QVERIFY(b && b->abgesendet);
        QCOMPARE(b->werte, (std::vector<std::vector<int>>{{875, 900}}));
        QCOMPARE(d.veranstaltung().turniere[0].runden[0].ajs.wertungen.size(), std::size_t(2));
        QVERIFY(d.protokoll().last()["art"].toString() == QLatin1String("ajs_absendung"));

        QTemporaryDir dir;
        const QString veranstaltung = dir.filePath("ajs.json");
        d.setzeAblage(veranstaltung, true);
        QVERIFY(QFile::exists(dir.filePath("ajs.digi")));
        DigiDienst neu;
        neu.setzeVeranstaltung(ajsVeranstaltung());
        neu.setzeAblage(veranstaltung);
        const DigiBogen *geladen = neu.bogen(7, 0, 1, 0);
        QVERIFY(geladen && geladen->abgesendet);
        QCOMPARE(geladen->pruefsumme, b->pruefsumme);
    }

    // Ersatz in der absoluten Wertung: Die übrigen werten mit ihrer Freigabe und ihrem Entwurf weiter.
    void ersatzLaesstEntwuerfeStehen()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        Veranstaltung v = ajsVeranstaltung();
        v.wertungsrichter.push_back({3, "C", "Cora"});
        d.setzeVeranstaltung(v);
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        QVERIFY2(!freigabe.isEmpty(), qPrintable(fehler));
        const QString sitzung = d.anmelden({{"pin", d.pin(1)}, {"geraet", "ajs-tablet"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        QCOMPARE(d.speichereEntwurf(sitzung, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({875, -1}))}}, {"revision", 1}}).status, 200);
        Turnier &t = v.turniere[0];
        t.wertungsrichterIds = t.runden[0].wertungsrichterIds = {1, 3};
        t.runden[0].ajs.gruppen = {{1, 3}};
        d.setzeVeranstaltung(v);
        QCOMPARE(d.gibFrei(7, 0, &fehler), freigabe); // gilt weiter
        const QJsonObject runde = d.auftrag(sitzung, -1, -1).inhalt["runden"].toArray().at(0).toObject();
        QVERIFY(runde["passt"].toBool());
        QCOMPARE(runde["bogen"].toObject()["werte"].toArray().at(0).toArray().at(0).toInt(), 875);
        const auto h = d.sendeAb(sitzung, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({875, 900}))}}, {"revision", 2}});
        QVERIFY2(h.status == 200, qPrintable(h.inhalt["text"].toString()));
        // Der Ersatz wertet auf demselben Blatt mit.
        const QString neu = d.anmelden({{"pin", d.pin(3)}, {"geraet", "ersatz"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        QVERIFY(d.auftrag(neu, -1, -1).inhalt["runden"].toArray().at(0).toObject()["passt"].toBool());
        // Andere Gruppe, also andere Komponenten: Dann gilt die Freigabe nicht mehr.
        t.runden[0].ajs.gruppen = {{3}, {1}};
        d.setzeVeranstaltung(v);
        QVERIFY(!d.auftrag(sitzung, -1, -1).inhalt["runden"].toArray().at(0).toObject()["passt"].toBool());
    }
};

QTEST_GUILESS_MAIN(TstDigiAjs)
#include "tst_digiajs.moc"
