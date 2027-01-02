#include "kern/ajs.h"
#include "kern/verfahren.h"
#include "server/digidienst.h"

#include <QCryptographicHash>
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

// Drei Paare, ein Tanz, ein Wertungsrichter mehr als bei AJS 3.0; Finale: der Tanz ist ein Solotanz.
Veranstaltung ajs24(Rundenart art, int kreuze)
{
    Veranstaltung v = ajsVeranstaltung();
    v.wertungsrichter.push_back({3, "C", "Cora"});
    v.starter.push_back({13});
    Turnier &t = v.turniere[0];
    t.meldungen.push_back({13, 13});
    t.wertungsrichterIds = {1, 2, 3};
    Runde &r = t.runden[0];
    r.art = art;
    r.zuQualifizieren = kreuze;
    r.startnummern = {11, 12, 13};
    r.wertungsrichterIds = t.wertungsrichterIds;
    AjsRegeln &g = r.ajs.regeln;
    g.fassung = "24";
    g.verfahren = kAjs24;
    g.schritt = 10;
    g.gruppen = {"alle"};
    g.komponenten = {{"TQ", "Technical", 1000, 0, 0, 0}, {"MM", "Music", 1000, 0, 1, 1}, {"PS", "Partnering", 1000, 0, 2, 0}, {"CP", "Choreography", 1000, 0, 3, 1}};
    g.wertungsrichter = {3};
    r.ajs.gruppen = {{1, 2, 3}};
    r.ajs.toleranz = 0;
    r.ajs.kriterien = 2;
    r.ajs.tanzarten = {kreuze == 0 ? AjsTanzart::Solo : AjsTanzart::Gruppe};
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
        // Testqualität Runde 3: Der erste von zwei Tänzen ist ganz da, die Runde damit noch nicht.
        {
            DigiDienst z;
            z.setzeUhr([] { return qint64(1'800'000'000'000); });
            Veranstaltung zwei = ajsVeranstaltung();
            zwei.turniere[0].taenze = {"Samba", "Rumba"};
            Runde &r = zwei.turniere[0].runden[0];
            r.taenze.clear();
            r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe};
            z.setzeVeranstaltung(zwei);
            for (int tanz = 0; tanz < 2; ++tanz) {
                const QString f = z.gibTanzFrei(7, 0, tanz, &fehler);
                QVERIFY2(!f.isEmpty(), qPrintable(fehler));
                for (int wr : {1, 2}) {
                    const QString wer = z.anmelden({{"pin", z.pin(wr)}, {"geraet", QStringLiteral("g%1").arg(wr)}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
                    const auto a = z.sendeAb(wer, f, {{"werte", QJsonArray{QJsonValue(zeile({875, 900}))}}, {"revision", 1}});
                    QVERIFY2(a.status == 200, qPrintable(a.inhalt["fehler"].toString() + ": " + a.inhalt["text"].toString()));
                    z.meldeUebernahme(7, 0, wr, true, tanz);
                }
                QCOMPARE(z.rundenstand(7, 0).da, 2 * (tanz + 1));
                QCOMPARE(z.rundenstand(7, 0).alleDa, tanz == 1);
            }
        }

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

    // Abgleich: je Tanz ein Bogen; eine Änderung am Turnierrechner steht mit altem und neuem Wert im Protokoll.
    void handaenderungImProtokoll()
    {
        DigiDienst d;
        d.setzeBediener("tina");
        Veranstaltung v = ajsVeranstaltung();
        d.setzeVeranstaltung(v);
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        const QString sitzung = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        QCOMPARE(d.sendeAb(sitzung, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({875, 900}))}}, {"revision", 1}}).status, 200);
        QVERIFY(d.wendeAn(v));
        d.meldeUebernahme(7, 0, 1, true, 0);
        setzeAjsWertung(v.turniere[0].runden[0].ajs, 0, 12, 1, 850);
        d.setzeVeranstaltung(v);
        const QJsonObject o = d.protokoll().last();
        QCOMPARE(o["art"].toString(), QStringLiteral("handaenderung"));
        QVERIFY2(o["text"].toString().contains(QStringLiteral("Nr. 12: 9,00 → 8,50")), qPrintable(o["text"].toString()));
        const DigiRundenvergleich r = vergleicheDigital(v.turniere[0], d.vergleichsdaten(7)).at(0);
        QCOMPARE(r.abweichungen(), 1);
        for (const DigiBogenstand &b : r.boegen)
            for (const DigiAbweichung &x : b.abweichungen) {
                QCOMPARE(x.zelle.alt.wert, 900);
                QCOMPARE(x.zelle.neu.wert, 850);
                QCOMPARE(x.wer, std::string("tina"));
            }
    }

    // Handbook 4.1: nur der laufende Heat, bestätigte Werte sind fest, Unterschrift nach dem letzten Tanz.
    void heatsBestaetigungUnterschrift()
    {
        DigiDienst d;
        qint64 zeit = 1'800'000'000'000;
        d.setzeUhr([&] { return zeit; });
        Veranstaltung v = ajsVeranstaltung();
        Runde &r = v.turniere[0].runden[0];
        v.turniere[0].taenze = r.taenze = {"Langsamer Walzer", "Tango"};
        r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe};
        r.auslosung.herkunft = Losherkunft::VonHand;
        r.auslosung.gruppen = {{{12}, {11}}, {{11}, {12}}};
        d.setzeVeranstaltung(v);
        QString fehler;
        const QString erster = d.gibTanzFrei(7, 0, 0, &fehler);
        QVERIFY2(!erster.isEmpty(), qPrintable(fehler));
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        const auto auftrag = [&](int i) { return d.auftrag(s, -1, -1).inhalt["runden"].toArray().at(i).toObject(); };
        QJsonObject o = auftrag(0);
        QCOMPARE(o["taenze"].toArray().at(0).toObject()["gruppen"].toArray(), (QJsonArray{QJsonValue(zeile({12})), QJsonValue(zeile({11}))}));
        QCOMPARE(o["ajs"].toObject()["komponentenNamen"].toArray().at(0).toArray().at(0).toObject()["name"].toString(), QStringLiteral("Technical"));
        QVERIFY(!o["unterschrift"].toBool()); // erst beim letzten Tanz
        // Heat 1 (Nr. 12) bestätigt: danach nur noch Nr. 11 änderbar, auch mit höherer Revision.
        const auto anfrage = [&](int a, int b, QJsonArray fest, int rev) {
            return QJsonObject{{"werte", QJsonArray{QJsonValue(zeile({a, b}))}}, {"werte2", QJsonArray()}, {"fest", fest}, {"revision", rev}};
        };
        QCOMPARE(d.speichereEntwurf(s, erster, anfrage(-1, 875, zeile({0, 1}), 1)).status, 200);
        QCOMPARE(d.speichereEntwurf(s, erster, anfrage(700, 900, zeile({0, 1}), 2)).inhalt["fehler"].toString(), QStringLiteral("tanz_bestaetigt"));
        QCOMPARE(d.speichereEntwurf(s, erster, anfrage(700, 875, {}, 3)).status, 200); // die Bestätigung bleibt
        QCOMPARE(auftrag(0)["bogen"].toObject()["fest"].toArray(), zeile({0, 1}));
        auto h = d.sendeAb(s, erster, anfrage(700, 875, zeile({1, 1}), 4));
        QCOMPARE(h.status, 200);
        QCOMPARE(h.inhalt["wdsf"].toInt(), -1); // Runde noch nicht vollständig
        // Letzter Tanz: mit Unterschrift, danach Prüfsumme der Runde auf beiden Bögen.
        const QString zweiter = d.gibTanzFrei(7, 0, 1, &fehler);
        QVERIFY(auftrag(1)["unterschrift"].toBool());
        QJsonObject letzte = anfrage(800, 850, zeile({1, 1}), 1);
        letzte["unterschrift"] = QJsonArray{QJsonValue(zeile({10, 20, 1001, 5}))};
        QCOMPARE(d.sendeAb(s, zweiter, letzte).status, 422);
        letzte["unterschrift"] = QJsonArray{QJsonValue(zeile({10, 20, 400, 50}))};
        h = d.sendeAb(s, zweiter, letzte);
        QCOMPARE(h.status, 200);
        const int soll = wdsfPruefsumme({{"Waltz", "117128.75"}, {"Tango", "118128.5"}});
        QCOMPARE(h.inhalt["wdsf"].toInt(), soll);
        QCOMPARE(d.bogen(7, 0, 1, 0)->wdsfPruefsumme, soll);
        QCOMPARE(d.bogen(7, 0, 1, 1)->unterschrift, (std::vector<std::vector<int>>{{10, 20, 400, 50}}));
        // Korrektur des ersten Tanzes: offen, neu zu unterschreiben, Prüfsumme gilt nicht mehr.
        QVERIFY(d.entsperreBogen(7, 0, 1, QStringLiteral("Tippfehler"), QStringLiteral("TL"), 0));
        QVERIFY(auftrag(0)["unterschrift"].toBool() && auftrag(0)["bogen"].toObject()["fest"].toArray().isEmpty());
        // R4-WT-2: Die wiederholte alte Abgabe (Quittung verloren) ist keine Korrektur.
        QCOMPARE(d.sendeAb(s, erster, anfrage(700, 875, zeile({1, 1}), 4)).inhalt["fehler"].toString(), QStringLiteral("abgesendet"));
        QVERIFY(!d.bogen(7, 0, 1, 0)->abgesendet);
        QVERIFY(auftrag(0)["bogen"].toObject()["korrektur"].toBool());
        Veranstaltung modell = d.veranstaltung(); // der Vermerk nennt den geöffneten Tanz
        nimmBogenHeraus(modell, 7, 0, 1, 1, "2027-01-02T10:00:00", "Tippfehler", "TL");
        QVERIFY(modell.turniere[0].ablauf.vermerke.back().text.find(modell.turniere[0].taenze[1]) != std::string::npos);
        QCOMPARE(d.bogen(7, 0, 1, 1)->wdsfPruefsumme, -1);
        QCOMPARE(d.sendeAb(s, erster, anfrage(725, 875, zeile({1, 1}), 5)).status, 200);
        QCOMPARE(d.bogen(7, 0, 1, 1)->wdsfPruefsumme, wdsfPruefsumme({{"Waltz", "117.25128.75"}, {"Tango", "118128.5"}}));
        // Countdown: Restzeit im Auftrag, kurz nach dem Ende verschwindet er.
        QVERIFY(!d.starteUhr(7, 0, 1, 2) && !d.starteUhr(7, 0, 5, 60) && d.starteUhr(7, 0, 1, 105));
        zeit += 95000;
        QCOMPARE(auftrag(1)["uhr"].toObject()["restMs"].toInt(), 10000);
        QVERIFY(!auftrag(0).contains("uhr"));
        zeit += 31000;
        QVERIFY(!auftrag(1).contains("uhr"));
        QCOMPARE(ajsMusikdauer(d.veranstaltung().turniere[0].runden[0], 0), 105);
    }

    // Mit der PIN-Freigabe öffnet sich nur der erste Tanz; nach Rücknahme und neuer Freigabe geht es beim ersten offenen weiter.
    void pinFreigabeOeffnetDenErstenTanz()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        Veranstaltung v = ajsVeranstaltung();
        Turnier &t = v.turniere[0];
        t.taenze = t.runden[0].taenze = {"Langsamer Walzer", "Tango", "Quickstep"};
        t.runden[0].ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe, AjsTanzart::Gruppe};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        d.setzeVeranstaltung(v);
        QVERIFY(d.setzePinFreigabe(7, true, QStringLiteral("TL")));
        d.setzeVeranstaltung(v);
        QCOMPARE(d.freigaben().size(), 1); // der nächste Tanz kommt nicht von selbst
        QCOMPARE(d.freigaben()[0].tanz, 0);
        for (int wr : {1, 2}) {
            const QString s = d.anmelden({{"pin", d.pin(wr)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
            QCOMPARE(d.sendeAb(s, d.freigaben()[0].id, {{"werte", QJsonArray{QJsonValue(zeile({875, 900}))}}, {"revision", 1}}).status, 200);
        }
        QVERIFY(d.setzePinFreigabe(7, false, QStringLiteral("TL")));
        QVERIFY(d.freigaben().isEmpty());
        QVERIFY(d.setzePinFreigabe(7, true, QStringLiteral("TL")));
        QCOMPARE(d.freigaben().size(), 2);
        QCOMPARE(d.freigaben()[1].tanz, 1);
        QVERIFY(d.bogen(7, 0, 1, 0)->abgesendet);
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

    // AJS 24: Auswahlrunde mit zwei Werten je Paar. Die Grenze muss eindeutig sein, „fest“ sperrt nichts.
    void skatingAuswahlrunde()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        d.setzeVeranstaltung(ajs24(Rundenart::Zwischenrunde, 2));
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        QVERIFY2(!freigabe.isEmpty(), qPrintable(fehler));
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        const auto auftrag = [&] { return d.auftrag(s, -1, -1).inhalt["runden"].toArray().at(0).toObject(); };
        const QJsonObject a = auftrag()["ajs"].toObject();
        QVERIFY(a["skating"].toBool() && !a["finale"].toBool() && !a["solo"].toBool());
        QCOMPARE(a["verlangt"].toInt(), 2);
        QCOMPARE(a["werte"].toInt(), 2);
        QCOMPARE(a["schritt"].toInt(), 10);
        const auto anfrage = [&](QJsonArray w1, QJsonArray w2, int rev, QJsonArray fest = {}) {
            return QJsonObject{{"werte", QJsonArray{QJsonValue(w1)}}, {"werte2", QJsonArray{QJsonValue(w2)}}, {"fest", fest}, {"revision", rev}};
        };
        // Bestätigt und danach geändert: bei AJS 24 erlaubt, solange nicht abgesendet ist.
        QCOMPARE(d.speichereEntwurf(s, freigabe, anfrage(zeile({900, 880, -1}), zeile({900, 880, -1}), 1, zeile({1, 1, 0}))).status, 200);
        QCOMPARE(d.speichereEntwurf(s, freigabe, anfrage(zeile({910, 880, 880}), zeile({900, 880, 870}), 2, zeile({1, 1, 1}))).status, 200);
        QCOMPARE(auftrag()["bogen"].toObject()["werte"].toArray().at(0).toArray(), zeile({910, 880, 880}));
        // Zweiter und dritter gleich, zwei kommen weiter: der Wertungsrichter muss wählen.
        auto h = d.sendeAb(s, freigabe, anfrage(zeile({910, 880, 880}), zeile({900, 880, 870}), 3));
        QCOMPARE(h.status, 422);
        QCOMPARE(h.inhalt["fehler"].toString(), QStringLiteral("unklar"));
        QCOMPARE(h.inhalt["meldungen"].toArray().size(), 1);
        QVERIFY2(h.inhalt["text"].toString().contains("TQ+PS") && h.inhalt["text"].toString().contains("12"), qPrintable(h.inhalt["text"].toString()));
        QVERIFY(d.veranstaltung().turniere[0].runden[0].ajs.wertungen.empty());
        // 8,85 liegt nicht im Zehntelraster; zu wenige Zeilen.
        QCOMPARE(d.sendeAb(s, freigabe, anfrage(zeile({910, 885, 880}), zeile({900, 880, 870}), 4)).inhalt["fehler"].toString(), QStringLiteral("werte_ungueltig"));
        QCOMPARE(d.sendeAb(s, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({910, 890, 880}))}}, {"revision", 4}}).inhalt["fehler"].toString(), QStringLiteral("werte_ungueltig"));
        QCOMPARE(d.sendeAb(s, freigabe, anfrage(zeile({910, 880, -1}), zeile({900, 880, 870}), 4)).inhalt["fehler"].toString(), QStringLiteral("unvollstaendig"));
        // Gleichstand oberhalb der Grenze stört nicht.
        h = d.sendeAb(s, freigabe, anfrage(zeile({890, 890, 880}), zeile({900, 880, 870}), 5));
        QVERIFY2(h.status == 200, qPrintable(h.inhalt["text"].toString()));
        const AjsRunde &r = d.veranstaltung().turniere[0].runden[0].ajs;
        QCOMPARE(ajsWert(ajsWertung(r, 0, 12, 1), 0), 890);
        QCOMPARE(ajsWert(ajsWertung(r, 0, 12, 1), 1), 880);
    }

    // AJS 24, Solotanz im Finale: vier Werte je Paar, keiner doppelt; Bogen und Abdruck überstehen den Neustart.
    void skatingFinaleSolo()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        const Veranstaltung v = ajs24(Rundenart::Endrunde, 0);
        d.setzeVeranstaltung(v);
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        QVERIFY2(!freigabe.isEmpty(), qPrintable(fehler));
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        const QJsonObject a = d.auftrag(s, -1, -1).inhalt["runden"].toArray().at(0).toObject()["ajs"].toObject();
        QVERIFY(a["finale"].toBool() && a["solo"].toBool());
        QCOMPARE(a["werte"].toInt(), 4);
        QCOMPARE(a["komponentenNamen"].toArray().size(), 4);
        const auto anfrage = [&](QJsonArray letzte, int rev) {
            const QJsonArray w = zeile({900, 890, 880});
            return QJsonObject{{"werte", QJsonArray{QJsonValue(w)}}, {"werte2", QJsonArray{QJsonValue(w), QJsonValue(w), QJsonValue(letzte)}},
                               {"revision", rev}, {"unterschrift", QJsonArray{QJsonValue(zeile({10, 20, 400, 50}))}}};
        };
        auto h = d.sendeAb(s, freigabe, anfrage(zeile({900, 900, 880}), 1));
        QCOMPARE(h.inhalt["fehler"].toString(), QStringLiteral("unklar"));
        h = d.sendeAb(s, freigabe, anfrage(zeile({880, 900, 890}), 2));
        QVERIFY2(h.status == 200, qPrintable(h.inhalt["text"].toString()));
        QCOMPARE(ajsWert(ajsWertung(d.veranstaltung().turniere[0].runden[0].ajs, 0, 11, 1), 3), 880);
        QTemporaryDir dir;
        d.setzeAblage(dir.filePath("ajs.json"), true);
        DigiDienst neu;
        neu.setzeVeranstaltung(v);
        neu.setzeAblage(dir.filePath("ajs.json"));
        const DigiBogen *b = neu.bogen(7, 0, 1, 0);
        QVERIFY(b && b->abgesendet);
        QCOMPARE(b->werte2.size(), std::size_t(3));
        QCOMPARE(b->werte2[2], (std::vector<int>{880, 900, 890}));
        QCOMPARE(b->pruefsumme, d.bogen(7, 0, 1, 0)->pruefsumme);
        // Vierter Wert am Turnierrechner geändert: Protokoll und Abgleich zeigen alle vier.
        Veranstaltung w = v;
        QVERIFY(d.wendeAn(w));
        d.meldeUebernahme(7, 0, 1, true, 0);
        QCOMPARE(vergleicheDigital(w.turniere[0], d.vergleichsdaten(7)).at(0).abweichungen(), 0);
        setzeAjsWerte(w.turniere[0].runden[0].ajs, 0, 11, 1, {900, 900, 900, 870});
        d.setzeVeranstaltung(w);
        const QString text = d.protokoll().last()["text"].toString();
        QVERIFY2(text.contains(QStringLiteral("9,0 / 9,0 / 9,0 / 8,8 → 9,0 / 9,0 / 9,0 / 8,7")), qPrintable(text));
        const DigiRundenvergleich r = vergleicheDigital(w.turniere[0], d.vergleichsdaten(7)).at(0);
        QCOMPARE(r.abweichungen(), 1);
        for (const DigiBogenstand &x : r.boegen)
            for (const DigiAbweichung &y : x.abweichungen)
                QCOMPARE(y.zelle.neu.wert4, 870);
    }

    // Hip Hop Choreography: fünf Werte je Vortrag, eine Gruppe, keine Grenze am Gerät. Jeder Wert kommt im Turnier an.
    void vortragMitFuenfWerten()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        Veranstaltung v = ajsVeranstaltung();
        AjsRunde &r = v.turniere[0].runden[0].ajs;
        r.regeln.immerZweiWerte = true;
        r.regeln.werteJeWrSolo = 5;
        r.regeln.gruppen = {"M+T+C+V+E"};
        r.regeln.komponenten.clear();
        for (const char *k : {"M", "T", "C", "V", "E"})
            r.regeln.komponenten.push_back({k, k, 1000, 0, static_cast<int>(r.regeln.komponenten.size())});
        r.tanzarten = {AjsTanzart::Solo};
        v.turniere[0].runden[0].einzelvortrag = true;
        d.setzeVeranstaltung(v);
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        QVERIFY2(!freigabe.isEmpty(), qPrintable(fehler));
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        const QJsonObject a = d.auftrag(s, -1, -1).inhalt["runden"].toArray().at(0).toObject()["ajs"].toObject();
        QCOMPARE(a["werte"].toInt(), 5);
        QVERIFY(!a["skating"].toBool());
        QJsonArray weitere;
        for (int k = 1; k < 5; ++k)
            weitere.append(zeile({700 + 25 * k, 800}));
        QCOMPARE(d.sendeAb(s, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({700, 800}))}}, {"revision", 1}}).inhalt["fehler"].toString(), QStringLiteral("werte_ungueltig"));
        const auto h = d.sendeAb(s, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({700, 800}))}}, {"werte2", weitere}, {"revision", 1}});
        QVERIFY2(h.status == 200, qPrintable(h.inhalt["text"].toString()));
        QVERIFY(d.wendeAn(v));
        const AjsEintrag *e = ajsWertung(v.turniere[0].runden[0].ajs, 0, 11, 1);
        QVERIFY(e);
        QCOMPARE((std::vector<int>{e->wert1, e->wert2, e->wert3, e->wert4, e->wert5}), (std::vector<int>{700, 725, 750, 775, 800}));
        d.meldeUebernahme(7, 0, 1, true, 0);
        QCOMPARE(vergleicheDigital(v.turniere[0], d.vergleichsdaten(7)).at(0).abweichungen(), 0);
        setzeAjsWerte(v.turniere[0].runden[0].ajs, 0, 11, 1, {700, 725, 750, 775, 825});
        d.setzeVeranstaltung(v);
        QCOMPARE(vergleicheDigital(v.turniere[0], d.vergleichsdaten(7)).at(0).abweichungen(), 1);
    }

    // Team Match: eine Note je Mannschaft, 1 bis 3 in halben Schritten, gleiche Noten erlaubt.
    void notensumme()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        Veranstaltung v = ajsVeranstaltung();
        Runde &r = v.turniere[0].runden[0];
        r.art = Rundenart::Endrunde;
        AjsRegeln &g = r.ajs.regeln;
        g.verfahren = kNotensumme;
        g.immerZweiWerte = true;
        g.werteJeWrSolo = 1;
        g.wertMax = 300;
        g.schritt = 50;
        g.gruppen = {"Note"};
        g.komponenten = {{"Note", "Note", 1000, 0, 0}};
        r.ajs.tanzarten = {AjsTanzart::Solo};
        r.ajs.toleranz = 0;
        d.setzeVeranstaltung(v);
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        QVERIFY2(!freigabe.isEmpty(), qPrintable(fehler));
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        QCOMPARE(d.sendeAb(s, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({125, 100}))}}, {"revision", 1}}).inhalt["fehler"].toString(), QStringLiteral("werte_ungueltig"));
        // Entwurf mit einer Note; die Maske schickt beim nächsten Tippen zurück, was sie vom Server hat.
        const auto entwurf = d.speichereEntwurf(s, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({100, -1}))}}, {"revision", 1}});
        QVERIFY2(entwurf.status == 200, qPrintable(entwurf.inhalt["text"].toString()));
        const QJsonObject bogen = d.auftrag(s, -1, -1).inhalt["runden"].toArray().at(0).toObject()["bogen"].toObject();
        QCOMPARE(bogen["werte"].toArray(), (QJsonArray{QJsonValue(zeile({100, -1}))}));
        QJsonObject weiter{{"werte", QJsonArray{QJsonValue(zeile({150, 150}))}}, {"revision", 2}};
        if (bogen.contains("werte2"))
            weiter["werte2"] = bogen["werte2"];
        const auto zweiter = d.speichereEntwurf(s, freigabe, weiter);
        QVERIFY2(zweiter.status == 200, qPrintable(zweiter.inhalt["text"].toString()));
        weiter["revision"] = 3;
        const auto h = d.sendeAb(s, freigabe, weiter);
        QVERIFY2(h.status == 200, qPrintable(h.inhalt["text"].toString()));
        QVERIFY(d.wendeAn(v));
        QCOMPARE(ajsWertung(v.turniere[0].runden[0].ajs, 0, 12, 1)->wert1, 150);
    }

    // Der Abdruck eines Bogens nach AJS 3.0 bleibt, wie ihn frühere Fassungen des Programms gebildet haben.
    void abdruckAjs3Unveraendert()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        d.setzeVeranstaltung(ajsVeranstaltung());
        QString fehler;
        const QString freigabe = d.gibTanzFrei(7, 0, 0, &fehler);
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        QCOMPARE(d.sendeAb(s, freigabe, {{"werte", QJsonArray{QJsonValue(zeile({875, 900}))}}, {"revision", 1}}).status, 200);
        const QJsonObject o = d.auftrag(s, -1, -1).inhalt["runden"].toArray().at(0).toObject()["ajs"].toObject();
        QVERIFY(!o.contains("skating") && !o.contains("verlangt"));
        const QByteArray damals = QByteArrayLiteral("{\"freigabe\":\"") + freigabe.toUtf8()
            + "\",\"revision\":1,\"runde\":0,\"startnummern\":[11,12],\"taenze\":[\"Langsamer Walzer\"],\"tanz\":0,\"turnierId\":7,"
              "\"werte\":[[875,900]],\"werte2\":[[-1,-1]],\"wertungsrichterId\":1}";
        QCOMPARE(d.bogen(7, 0, 1, 0)->pruefsumme,
                 QStringLiteral("sha256:") + QString::fromLatin1(QCryptographicHash::hash(damals, QCryptographicHash::Sha256).toHex()));
    }
};

QTEST_GUILESS_MAIN(TstDigiAjs)
#include "tst_digiajs.moc"
