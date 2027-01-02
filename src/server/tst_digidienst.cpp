// Entscheidungen und Gerätedaten des Digi-Diensts ohne Netz: Wortlaut der Meldungen, vollständige Aufträge, Protokoll.
// Angelegt vor dem Aufteilen von DigiDienst (2027-01-02): hält fest, was Geräte und Turnierleitung schon immer bekommen.
#include "daten/regelwerkdatei.h"
#include "kern/ajs.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "server/digidienst.h"

#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

using namespace tz;

namespace {

Veranstaltung erfunden(Rundenart art, std::vector<std::string> taenze = {"Tango"}, int kreuze = 2)
{
    Veranstaltung v;
    v.titel = "Testball";
    v.datumVon = "2027-01-02";
    v.wertungsrichter = {{1, "A", "Anna"}, {2, "B", "Bernd"}};
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.startgruppe = "Hgr.";
    t.startklasse = "C";
    t.turnierart = "Standard";
    t.taenze = std::move(taenze);
    t.wertungsrichterIds = {1, 2};
    Runde r;
    r.art = art;
    r.eingabe = Eingabeweg::Digital;
    for (int nr : {11, 12, 13}) {
        t.meldungen.push_back({nr, nr});
        v.starter.push_back({nr});
        r.startnummern.push_back(nr);
    }
    r.zuQualifizieren = art == Rundenart::Endrunde ? 0 : kreuze;
    t.runden = {r};
    normalisiere(t);
    v.turniere = {t};
    return v;
}

// Ein Tanz solo mit zwei Werten (TQ, PS), einer in der Gruppe mit einem; Wertungsrichter 2 gehört zur anderen Gruppe.
Veranstaltung mitAjs()
{
    Veranstaltung v = erfunden(Rundenart::Vorrunde, {"Samba", "Rumba"});
    Runde &r = v.turniere[0].runden[0];
    r.verfahren = Wertungsverfahren::Ajs;
    r.wertungsrichterIds = {1, 2};
    AjsRegeln &g = r.ajs.regeln;
    g.vorhanden = true;
    g.fassung = "3.0";
    g.verfahren = "ajs-3";
    g.wertMin = 100;
    g.wertMax = 1000;
    g.schritt = 25;
    g.gruppen = {"TQ + PS", "MM + CP"};
    g.komponenten = {{"TQ", "Technical Quality", 1000, 0, 0}, {"PS", "Partnering Skills", 1000, 0, 1}, {"MM", "Movement to Music", 1000, 1, 0}, {"CP", "Choreography", 1000, 1, 1}};
    g.wertungsrichter = {2};
    r.ajs.gruppen = {{1}, {2}};
    r.ajs.toleranz = 100;
    r.ajs.tanzarten = {AjsTanzart::Solo, AjsTanzart::Gruppe};
    return v;
}

QJsonArray zeilen(const std::vector<std::vector<int>> &werte)
{
    QJsonArray a;
    for (const auto &z : werte) {
        QJsonArray b;
        for (int x : z)
            b.append(x);
        a.append(QJsonValue(b));
    }
    return a;
}

QStringList texte(const QJsonValue &v)
{
    QStringList l;
    for (const QJsonValue &x : v.toArray())
        l << x.toString();
    return l;
}

QString kompakt(const QJsonValue &v) { return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact)); }

// Lange Texte: die erste abweichende Stelle zeigen, QCOMPARE schneidet sie ab.
QString unterschied(const QString &ist, const QString &soll)
{
    qsizetype i = 0;
    while (i < ist.size() && i < soll.size() && ist[i] == soll[i])
        ++i;
    return ist == soll ? QString() : QStringLiteral("ab %1: »%2« statt »%3«").arg(i).arg(ist.mid(i, 200), soll.mid(i, 200));
}

struct Stand {
    DigiDienst d;
    QString freigabe;
    QString sitzung;
    explicit Stand(const Veranstaltung &v, int tanz = -1)
    {
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        d.setzeVeranstaltung(v);
        QString fehler;
        freigabe = d.gibTanzFrei(7, 0, tanz, &fehler);
        if (freigabe.isEmpty())
            qWarning("%s", qPrintable(fehler));
        sitzung = melde(1);
    }
    QString melde(int wr) { return d.anmelden({{"pin", d.pin(wr)}, {"geraet", QStringLiteral("g%1").arg(wr)}}, QHostAddress::LocalHost).inhalt["sitzung"].toString(); }
    DigiDienst::Antwort sende(const std::vector<std::vector<int>> &werte, QJsonObject mehr = {})
    {
        mehr["werte"] = zeilen(werte);
        if (!mehr.contains("revision"))
            mehr["revision"] = 1;
        return d.sendeAb(sitzung, freigabe, mehr);
    }
    QJsonObject letzter(const char *art) const
    {
        for (auto it = d.protokoll().crbegin(); it != d.protokoll().crend(); ++it)
            if ((*it)["art"].toString() == QLatin1String(art))
                return *it;
        return {};
    }
};

} // namespace

#define LANGTEXT(ist, soll) \
    do { \
        const QString wo = unterschied(ist, soll); \
        QVERIFY2(wo.isEmpty(), qPrintable(wo)); \
    } while (false)

#define ANTWORT(a, code, kennung, wortlaut) \
    do { \
        const DigiDienst::Antwort &x = a; \
        QCOMPARE(x.inhalt["text"].toString(), QStringLiteral(wortlaut)); \
        QCOMPARE(x.inhalt["fehler"].toString(), QStringLiteral(kennung)); \
        QCOMPARE(x.status, code); \
    } while (false)

class TstDigiDienst : public QObject {
    Q_OBJECT
private slots:
    void kreuzeMeldungen()
    {
        Stand s(erfunden(Rundenart::Vorrunde, {"Tango", "Quickstep"}));
        ANTWORT(s.sende({{1, 1, 0}}), 422, "werte_ungueltig", "Anzahl der Tänze passt nicht.");
        ANTWORT(s.sende({{1, 1, 0}, {1, 1}}), 422, "werte_ungueltig", "Anzahl der Paare passt nicht.");
        ANTWORT(s.sende({{1, 1, 0}, {1, 2, 0}}), 422, "werte_ungueltig", "Ungültiger Wert.");
        ANTWORT(s.sende({{1, 1, 0}, {1, 1, 0}}, {{"fest", QJsonArray{1}}}), 422, "werte_ungueltig", "Bestätigung oder Unterschrift ist ungültig.");
        ANTWORT(s.sende({{1, 1, 0}, {1, 1, 0}}, {{"unterschrift", zeilen({{1, 301}})}}), 422, "werte_ungueltig", "Bestätigung oder Unterschrift ist ungültig.");
        ANTWORT(s.sende({{1, 1, 0}, {1, 1, 0}}, {{"wertungsrichterId", 2}}), 403, "fremde_spalte", "Es kann nur die eigene Wertung abgegeben werden.");
        ANTWORT(s.d.sendeAb(s.sitzung, "weg", {}), 404, "freigabe_unbekannt", "Die Runde ist nicht (mehr) zur Wertung freigegeben.");
        const auto a = s.sende({{1, 1, 1}, {1, 0, 0}});
        ANTWORT(a, 409, "warnung", "Kreuzzahl weicht von der Vorgabe ab.");
        QCOMPARE(texte(a.inhalt["warnungen"]), QStringList({"Tango: 3 statt 2 Kreuze.", "Quickstep: 1 statt 2 Kreuze."}));
        QVERIFY(!s.d.bogen(7, 0, 1)); // abgelehnt: kein Bogen angelegt
    }

    void kreuzFuerNichtAngetretene()
    {
        Veranstaltung v = erfunden(Rundenart::Vorrunde, {"Tango", "Quickstep"});
        v.turniere[0].runden[0].ausfaelle = {{11, 0, Ausfallart::NichtAngetreten}, {12, 1, Ausfallart::Aufgabe}};
        Stand s(v);
        const auto a = s.sende({{1, 1, 0}, {1, 1, 0}});
        ANTWORT(a, 409, "warnung", "Kreuz für ein Paar, das nicht tanzt.");
        QCOMPARE(texte(a.inhalt["warnungen"]), QStringList("Nr. 11 tanzt in dieser Runde nicht. 2 Kreuze dafür zählen im Ergebnis nicht."));
        QCOMPARE(texte(s.sende({{1, 1, 0}, {0, 1, 1}}).inhalt["warnungen"]), QStringList("Nr. 11 tanzt in dieser Runde nicht. Das Kreuz dafür zählt im Ergebnis nicht."));
        QCOMPARE(s.sende({{1, 1, 0}, {1, 1, 0}}, {{"bestaetigt", true}}).status, 200);
    }

    void begegnungNurEinKreuz()
    {
        Veranstaltung v = erfunden(Rundenart::Vorrunde, {"Tango"}, 2);
        Runde &r = v.turniere[0].runden[0];
        r.begegnungen = true;
        r.auslosung.herkunft = Losherkunft::VonHand;
        r.auslosung.gruppen = {{{11, 12}, {13}}};
        Stand s(v);
        const auto a = s.sende({{1, 1, 0}});
        ANTWORT(a, 422, "kreuzzahl", "In jeder Begegnung bekommt genau einer das Kreuz.");
        QCOMPARE(texte(a.inhalt["meldungen"]), QStringList("Nr. 11 gegen Nr. 12: nur einer bekommt das Kreuz."));
        // Als Entwurf geht es, der Tanz gilt dann aber nicht als bestätigt.
        QCOMPARE(s.d.speichereEntwurf(s.sitzung, s.freigabe, {{"werte", zeilen({{1, 1, 0}})}, {"revision", 1}, {"fest", QJsonArray{3}}}).status, 200);
        QCOMPARE(s.d.bogen(7, 0, 1)->fest, std::vector<int>{0});
    }

    void plaetzeMeldungen_data()
    {
        QTest::addColumn<QList<int>>("plaetze");
        QTest::addColumn<QString>("fehler");
        QTest::addColumn<QStringList>("meldungen");
        QTest::newRow("fehlt") << QList<int>{1, 2, 0} << "plaetze" << QStringList("Tango: Platz 3 fehlt.");
        QTest::newRow("doppelt") << QList<int>{1, 1, 3} << "plaetze" << QStringList({"Tango: Platz 1 ist 2-mal vergeben.", "Tango: Platz 2 fehlt."});
        QTest::newRow("leer") << QList<int>{0, 0, 0} << "plaetze" << QStringList({"Tango: Platz 1 fehlt.", "Tango: Platz 2 fehlt.", "Tango: Platz 3 fehlt."});
        QTest::newRow("mehrere letzte") << QList<int>{1, 3, 3} << "warnung" << QStringList("Tango: Platz 3 für 2 Paare, die aufgehört haben zu tanzen.");
        QTest::newRow("alle letzte") << QList<int>{3, 3, 3} << "plaetze" << QStringList({"Tango: Platz 1 fehlt.", "Tango: Platz 2 fehlt.", "Tango: Platz 3 ist 3-mal vergeben."});
        QTest::newRow("gut") << QList<int>{2, 1, 3} << "" << QStringList();
    }
    void plaetzeMeldungen()
    {
        QFETCH(QList<int>, plaetze);
        QFETCH(QString, fehler);
        QFETCH(QStringList, meldungen);
        Stand s(erfunden(Rundenart::Endrunde));
        const auto a = s.sende({std::vector<int>(plaetze.begin(), plaetze.end())});
        QCOMPARE(a.inhalt["fehler"].toString(), fehler);
        QCOMPARE(texte(a.inhalt[fehler == "warnung" ? "warnungen" : "meldungen"]), meldungen);
        if (fehler == "plaetze")
            ANTWORT(a, 422, "plaetze", "Jeder Platz muss je Tanz genau einmal vergeben sein.");
        if (fehler == "warnung")
            ANTWORT(a, 409, "warnung", "Mehrere Paare auf dem letzten Platz.");
    }

    void platzNachAusfall()
    {
        Veranstaltung v = erfunden(Rundenart::Endrunde);
        v.turniere[0].runden[0].ausfaelle = {{12, 0, Ausfallart::Aufgabe}};
        Stand s(v);
        QCOMPARE(texte(s.sende({{1, 0, 3}}).inhalt["meldungen"]), QStringList({"Tango: Platz 3 gibt es nicht, nur 1 bis 2.", "Tango: Platz 2 fehlt."}));
        QCOMPARE(s.sende({{1, 3, 2}}).status, 200);
        QCOMPARE(s.d.bogen(7, 0, 1)->werte, (std::vector<std::vector<int>>{{1, 0, 2}})); // der Ausgefallene verliert seinen Platz
    }

    void protokollUndSignale()
    {
        Stand s(erfunden(Rundenart::Vorrunde));
        QStringList folge;
        connect(&s.d, &DigiDienst::entwurfGeaendert, this, [&](int, int, int wr, int tanz) { folge << QStringLiteral("entwurf %1 %2").arg(wr).arg(tanz); });
        connect(&s.d, &DigiDienst::statusGeaendert, this, [&] { folge << "status"; });
        connect(&s.d, &DigiDienst::protokollErweitert, this, [&] { folge << "protokoll"; });
        connect(&s.d, &DigiDienst::bogenAbgesendet, this, [&](int, int, int wr, int tanz) { folge << QStringLiteral("abgesendet %1 %2").arg(wr).arg(tanz); });
        auto a = s.d.speichereEntwurf(s.sitzung, s.freigabe, {{"werte", zeilen({{1, 0, 0}})}, {"revision", 1}});
        QCOMPARE(kompakt(a.inhalt), QStringLiteral("{\"fertig\":0,\"revision\":1}"));
        QCOMPARE(s.letzter("entwurf")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde, A Anna: Entwurf Rev. 1, 1 Werte gesetzt – Tango Nr. 11: 0→1"));
        QCOMPARE(folge, QStringList({"protokoll", "entwurf 1 -1", "status"})); // vorher gab es keinen Bogen
        folge.clear();
        a = s.d.speichereEntwurf(s.sitzung, s.freigabe, {{"werte", zeilen({{1, 0, 0}})}, {"revision", 2}});
        QVERIFY(s.letzter("entwurf")["text"].toString().endsWith("Entwurf Rev. 2, 1 Werte gesetzt – keine Zelle geändert"));
        QCOMPARE(folge, QStringList({"protokoll", "entwurf 1 -1"}));
        QCOMPARE(kompakt(s.d.speichereEntwurf(s.sitzung, s.freigabe, {{"werte", zeilen({{1, 1, 0}})}, {"revision", 2}}).inhalt), QStringLiteral("{\"revision\":2,\"veraltet\":true}"));
        folge.clear();
        a = s.sende({{0, 1, 0}}, {{"revision", 3}, {"bestaetigt", true}});
        QCOMPARE(a.status, 200);
        QCOMPARE(folge, QStringList({"protokoll", "abgesendet 1 -1", "status"}));
        const QJsonObject p = s.letzter("absendung");
        QVERIFY2(p["text"].toString().startsWith("Hgr. C Standard · Vorrunde, A Anna: Bogen abgesendet Rev. 3 (Abweichung bestätigt) – Tango Nr. 11: 1→0, Tango Nr. 12: 0→1 – Prüfsumme sha256:"), qPrintable(p["text"].toString()));
        QCOMPARE(p["pruefsumme"].toString(), QStringLiteral("sha256:") + QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(p["bogen"].toObject()).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex()));
        QCOMPARE(kompakt(p["bogen"]), QStringLiteral("{\"freigabe\":\"%1\",\"revision\":3,\"runde\":0,\"startnummern\":[11,12,13],\"taenze\":[\"Tango\"],\"turnierId\":7,\"werte\":[[0,1,0]],\"wertungsrichterId\":1}").arg(s.freigabe));
        ANTWORT(s.sende({{1, 1, 0}}, {{"revision", 4}}), 409, "abgesendet", "Die Wertung ist abgesendet. Änderungen nur nach Freigabe am Turnierrechner.");
        QVERIFY(s.sende({{0, 1, 0}}, {{"revision", 4}}).inhalt["wiederholt"].toBool());
        QVERIFY(s.d.entsperreBogen(7, 0, 1, "verrutscht", "TL"));
        QCOMPARE(s.letzter("entsperrt")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde, A Anna: zur Korrektur geöffnet von TL – Begründung: verrutscht"));
        QCOMPARE(s.d.rundenstand(7, 0).befunde, QStringList({"A Anna: Hgr. C Standard · Vorrunde statt Vorgabe (bestätigt).", "A Anna: Bogen ist zur Korrektur geöffnet."}));
        QCOMPARE(s.sende({{1, 1, 0}}, {{"revision", 5}}).status, 200);
        QVERIFY(s.letzter("korrektur")["text"].toString().contains("Korrektur abgesendet Rev. 5 – Tango Nr. 11: 0→1 – Prüfsumme"));
    }

    void bestaetigterTanzBleibt()
    {
        Stand s(erfunden(Rundenart::Vorrunde, {"Tango", "Quickstep"}));
        const QJsonObject r = s.d.auftrag(s.sitzung, -1, -1).inhalt["runden"].toArray().at(0).toObject();
        const int stand = r["taenze"].toArray().at(0).toObject()["stand"].toInt();
        QCOMPARE(stand, 3); // 1 + Kreuzvorgabe, kein Ausfall
        QCOMPARE(s.d.speichereEntwurf(s.sitzung, s.freigabe, {{"werte", zeilen({{1, 1, 0}, {0, 0, 0}})}, {"revision", 1}, {"fest", QJsonArray{stand, 0}}}).status, 200);
        ANTWORT(s.sende({{0, 1, 1}, {1, 1, 0}}, {{"revision", 2}}), 409, "tanz_bestaetigt", "Bestätigte Wertungen sind fest. Änderungen nur nach Freigabe am Turnierrechner.");
        QVERIFY(s.d.verwirfEntwurf(7, 0, 1, "neu", "TL"));
        ANTWORT(s.sende({{1, 1, 0}, {1, 1, 0}}, {{"revision", 3}, {"verworfen", 0}}), 409, "entwurf_verworfen", "Der Entwurf wurde am Turnierrechner verworfen.");
        QCOMPARE(s.sende({{0, 1, 1}, {1, 1, 0}}, {{"revision", 3}, {"verworfen", 1}}).status, 200);
    }

    void auftragKreuzrundeVollstaendig()
    {
        Veranstaltung v = erfunden(Rundenart::Vorrunde);
        v.turniere[0].runden[0].ausfaelle = {{12, 0, Ausfallart::Aufgabe}};
        v.turniere[0].runden[0].auslosung.herkunft = Losherkunft::VonHand;
        v.turniere[0].runden[0].auslosung.gruppen = {{{11, 13}, {12}}};
        Stand s(v);
        QCOMPARE(s.d.speichereEntwurf(s.sitzung, s.freigabe, {{"werte", zeilen({{1, 0, 1}})}, {"revision", 1}}).status, 200);
        const QJsonObject a = s.d.auftrag(s.sitzung, 55, 1).inhalt;
        LANGTEXT(kompakt(a["runden"].toArray().at(0)), QStringLiteral(
            "{\"art\":\"kreuze\",\"bogen\":{\"abgesendet\":false,\"eigen\":true,\"fertig\":1,\"fest\":[],\"korrektur\":false,\"lifts\":[],\"revision\":1,\"verworfen\":0,\"wdsf\":-1,\"werte\":[[1,0,1]]},"
            "\"freigabe\":\"%1\",\"kreuzvorgabe\":2,\"merkKreuze\":true,\"merkpunkte\":true,\"passt\":true,\"runde\":0,\"rundeFertig\":false,\"rundenName\":\"Vorrunde\",\"rundenNameEn\":\"First round\",\"startnummern\":[11,12,13],"
            "\"taenze\":[{\"ausgefallen\":[12],\"gruppen\":[[11,13],[12]],\"name\":\"Tango\",\"nameEn\":\"Tango\",\"stand\":1003}],\"turnier\":\"Hgr. C Standard\",\"turnierEn\":\"Adult C Standard\",\"turnierId\":7,\"unterschrift\":true}").arg(s.freigabe));
        QCOMPARE(a["vorgabe"].toString(), s.freigabe);
        QCOMPARE(a["veranstaltungskennung"].toString(), QStringLiteral("2027-01-02"));
        const QJsonObject wr = s.d.status()["wertungsrichter"].toArray().at(0).toObject();
        QCOMPARE(wr["akku"].toInt(), 55);
        QVERIFY(wr["laedt"].toBool());
    }

    void auftragEndrundeVollstaendig()
    {
        Stand s(erfunden(Rundenart::Endrunde));
        LANGTEXT(kompakt(s.d.auftrag(s.sitzung, -1, -1).inhalt["runden"].toArray().at(0)), QStringLiteral(
            "{\"art\":\"plaetze\",\"bogen\":null,\"freigabe\":\"%1\",\"kreuzvorgabe\":0,\"mehrereLetzte\":true,\"merkpunkte\":true,\"passt\":true,\"runde\":0,\"rundeFertig\":false,\"rundenName\":\"Endrunde\",\"rundenNameEn\":\"Final\","
            "\"startnummern\":[11,12,13],\"taenze\":[{\"ausgefallen\":[],\"gruppen\":[[11,12,13]],\"name\":\"Tango\",\"nameEn\":\"Tango\",\"stand\":1}],\"turnier\":\"Hgr. C Standard\",\"turnierEn\":\"Adult C Standard\",\"turnierId\":7,\"unterschrift\":true}").arg(s.freigabe));
    }

    void auftragAjsVollstaendig()
    {
        Veranstaltung v = mitAjs();
        v.turniere[0].runden[0].ausfaelle = {{13, 1, Ausfallart::Aufgabe}};
        v.turniere[0].runden[0].auslosung.herkunft = Losherkunft::VonHand;
        v.turniere[0].runden[0].auslosung.gruppen = {{{11, 12}, {13}}, {{13}, {11, 12}}};
        v.turniere[0].runden[0].auslosung.jeTanz = true;
        Stand s(v, 0);
        QVERIFY(s.d.starteUhr(7, 0, 0, 90));
        const QString solo = kompakt(s.d.auftrag(s.sitzung, -1, -1).inhalt["runden"].toArray().at(0));
        LANGTEXT(solo, QStringLiteral(
            "{\"ajs\":{\"fassung\":\"3.0\",\"gruppe\":0,\"komponenten\":[\"TQ\",\"PS\"],\"komponentenNamen\":[[{\"kuerzel\":\"TQ\",\"name\":\"Technical Quality\"}],[{\"kuerzel\":\"PS\",\"name\":\"Partnering Skills\"}]],\"max\":1000,\"min\":100,\"nurPraesentation\":false,\"schritt\":25,\"solo\":true,\"verfahren\":\"ajs-3\",\"werte\":2},"
            "\"art\":\"ajs\",\"bogen\":{\"abgesendet\":false,\"fehlend\":6,\"fertig\":false,\"fest\":[],\"korrektur\":false,\"kurz\":\"\",\"pruefsumme\":\"\",\"revision\":0,\"verworfen\":0,\"wdsf\":-1,\"werte\":[[]],\"werte2\":[[]]},"
            "\"freigabe\":\"%1\",\"passt\":true,\"runde\":0,\"rundeFertig\":false,\"rundenName\":\"Vorrunde\",\"rundenNameEn\":\"First round\",\"startnummern\":[11,12,13],\"taenze\":[{\"ausgefallen\":[],\"gruppen\":[[11,12],[13]],\"name\":\"Samba\",\"nameEn\":\"Samba\"}],\"taenzeGesamt\":2,\"tanz\":0,\"tanzName\":\"Samba\","
            "\"turnier\":\"Hgr. C Standard\",\"turnierEn\":\"Adult C Standard\",\"turnierId\":7,\"uhr\":{\"dauerMs\":90000,\"restMs\":90000},\"unterschrift\":false}").arg(s.freigabe));
        // Zweite Gruppe im Gruppentanz: ein Wert aus beiden Komponenten, „nur Presentation“, Ausfall ab diesem Tanz.
        QVERIFY(!s.d.gibTanzFrei(7, 0, 1).isEmpty());
        const QJsonObject r = s.d.auftrag(s.melde(2), -1, -1).inhalt["runden"].toArray().at(1).toObject();
        QCOMPARE(texte(r["ajs"]["komponenten"]), QStringList("MM + CP"));
        QVERIFY(r["ajs"]["nurPraesentation"].toBool());
        QVERIFY(!s.d.auftrag(s.melde(2), -1, -1).inhalt["runden"].toArray().at(0)["ajs"]["nurPraesentation"].toBool()); // Solotanz
        QVERIFY(!r["bogen"].toObject().contains("werte2"));
        QCOMPARE(r["taenze"].toArray().at(0)["ausgefallen"].toArray(), QJsonArray{13});
        QVERIFY(r["unterschrift"].toBool());
    }

    void ajsMeldungen()
    {
        Stand s(mitAjs(), 0);
        const QJsonArray zweite = zeilen({{500, 500, 500}});
        ANTWORT(s.sende({{500, 510, 500}}, {{"werte2", zweite}}), 422, "werte_ungueltig", "AJS-Bogen: Anzahl oder Werte des ersten Werts sind ungültig.");
        ANTWORT(s.sende({{500, 525, 550}}, {{"werte2", zeilen({{500}})}}), 422, "werte_ungueltig", "AJS-Bogen: Anzahl oder Werte des zweiten Werts sind ungültig.");
        ANTWORT(s.sende({{500, 525, 550}}, {{"komponenten", QJsonArray{"MM"}}}), 422, "werte_ungueltig", "Die angeforderten Komponenten gehören nicht zur eigenen Gruppe.");
        ANTWORT(s.sende({{500, 525, 550}}, {{"werte2", zweite}, {"fest", QJsonArray{1}}}), 422, "werte_ungueltig", "Bestätigung oder Unterschrift ist ungültig.");
        const auto offen = s.sende({{500, -1, 550}}, {{"werte2", zweite}});
        ANTWORT(offen, 422, "unvollstaendig", "Der AJS-Bogen ist noch nicht vollständig.");
        QCOMPARE(texte(offen.inhalt["meldungen"]), QStringList("1 Werte fehlen."));
        const auto e = s.d.speichereEntwurf(s.sitzung, s.freigabe, {{"werte", zeilen({{500, -1, 550}})}, {"werte2", zweite}, {"revision", 1}, {"fest", QJsonArray{1, 0, 0}}});
        QCOMPARE(kompakt(e.inhalt), QStringLiteral("{\"fehlend\":1,\"fertig\":false,\"revision\":1}"));
        QCOMPARE(s.letzter("entwurf")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde, A Anna: AJS-Entwurf Rev. 1"));
        ANTWORT(s.sende({{525, 525, 550}}, {{"werte2", zweite}, {"revision", 2}}), 409, "tanz_bestaetigt", "Bestätigte Wertungen sind fest. Änderungen nur nach Freigabe am Turnierrechner.");
        ANTWORT(s.sende({{500, 525, 550}}, {{"werte2", zeilen({{525, 500, 500}})}, {"revision", 2}}), 409, "tanz_bestaetigt", "Bestätigte Wertungen sind fest. Änderungen nur nach Freigabe am Turnierrechner.");
        QCOMPARE(s.sende({{500, 525, 550}}, {{"werte2", zweite}, {"revision", 2}}).status, 200);
        QVERIFY(s.letzter("ajs_absendung")["text"].toString().startsWith("Hgr. C Standard · Vorrunde, A Anna: AJS-Bogen für Tanz 1 Rev. 2 – Prüfsumme "));
        ANTWORT(s.sende({{525, 525, 550}}, {{"werte2", zweite}, {"revision", 3}}), 409, "abgesendet", "Die Wertung ist abgesendet. Änderungen nur nach Freigabe am Turnierrechner.");
        QVERIFY(s.d.entsperreBogen(7, 0, 1, "verrutscht", "", 0));
        QCOMPARE(s.letzter("entsperrt")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde, A Anna (Samba): zur Korrektur geöffnet von (ohne Namen) – Begründung: verrutscht"));
        QCOMPARE(s.d.rundenstand(7, 0).befunde, QStringList("Samba: Bogen von A Anna ist zur Korrektur geöffnet."));
        // Gruppentanz: ein Wert
        Stand g(mitAjs(), 1);
        ANTWORT(g.sende({{500, 525, 550}}, {{"werte2", zweite}}), 422, "werte_ungueltig", "Ein Gruppentanz hat keinen zweiten AJS-Wert.");
        QCOMPARE(g.sende({{500, 525, 550}}, {{"werte2", QJsonArray{}}}).status, 200);
    }

    void freigabeHindernisse()
    {
        DigiDienst d;
        Veranstaltung v = erfunden(Rundenart::Vorrunde);
        const auto grund = [&](int tanz = -1, int runde = 0) { d.setzeVeranstaltung(v); return d.freigabeHindernis(7, runde, tanz); };
        QCOMPARE(grund(), QString());
        QCOMPARE(grund(-1, 1), QStringLiteral("Turnier oder Runde nicht gefunden."));
        QCOMPARE(grund(0), QStringLiteral("Nur absolut gewertete Runden (AJS) werden je Tanz freigegeben."));
        v.turniere[0].runden[0].eingabeart = Eingabeart::Kreuzsumme;
        QCOMPARE(grund(), QStringLiteral("Digitale Wertung braucht Einzelkreuze, die Runde ist auf Kreuzsummen gestellt."));
        v.turniere[0].wertungsrichterIds.clear();
        QCOMPARE(grund(), QStringLiteral("Der Runde sind keine Wertungsrichter zugeteilt."));
        v.turniere[0].runden[0].startnummern.clear();
        QCOMPARE(grund(), QStringLiteral("Die Runde hat noch keine Paare."));
        v = mitAjs();
        QCOMPARE(grund(1), QString());
        QCOMPARE(grund(2), QStringLiteral("Diesen Tanz gibt es in der Runde nicht."));
        v.turniere[0].runden[0].ajs.regeln.verfahren = "neu";
        QCOMPARE(grund(0), QStringLiteral("Das AJS-Verfahren „neu“ der Runde ist in diesem Programm nicht umgesetzt."));
    }

    void neueFreigabeUndBoegen()
    {
        Veranstaltung v = erfunden(Rundenart::Vorrunde, {"Tango", "Quickstep"});
        Stand s(v);
        QCOMPARE(s.letzter("freigabe")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde freigegeben (3 Paare, 2 Tänze, 2 Wertungsrichter)"));
        QCOMPARE(s.d.gibTanzFrei(7, 0, -1), s.freigabe); // passt noch: dieselbe
        QCOMPARE(s.d.speichereEntwurf(s.sitzung, s.freigabe, {{"werte", zeilen({{1, 1, 0}, {0, 1, 1}})}, {"revision", 1}}).status, 200);
        // Ein Paar kommt vorn dazu: Die Kreuze bleiben bei ihren Paaren.
        v.starter.push_back({10});
        v.turniere[0].meldungen.push_back({10, 10});
        v.turniere[0].runden[0].startnummern = {10, 11, 12, 13};
        v.turniere[0].runden[0].wertungen.clear();
        normalisiere(v.turniere[0]);
        s.d.setzeVeranstaltung(v);
        ANTWORT(s.sende({{1, 1, 0}, {0, 1, 1}}, {{"revision", 2}}), 409, "runde_geaendert", "Die Runde wurde am Turnierrechner geändert.");
        const QString zweite = s.d.gibTanzFrei(7, 0, -1);
        QVERIFY(!zweite.isEmpty() && zweite != s.freigabe);
        QCOMPARE(s.letzter("freigabe_ersetzt")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde: Freigabe %1 ersetzt, die Runde wurde geändert").arg(s.freigabe));
        QCOMPARE(s.letzter("bogen_angepasst")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde, A Anna: Bogen an die geänderte Paarliste angepasst"));
        QCOMPARE(s.d.bogen(7, 0, 1)->werte, (std::vector<std::vector<int>>{{0, 1, 1, 0}, {0, 0, 1, 1}}));
        QCOMPARE(s.d.bogen(7, 0, 1)->revision, 2);
        QCOMPARE(s.d.bogen(7, 0, 1)->freigabeId, zweite);
        // Ein Tanz fällt weg: Die übrigen Kreuze bleiben.
        v.turniere[0].runden[0].taenze = {"Quickstep"};
        v.turniere[0].runden[0].wertungen.clear();
        normalisiere(v.turniere[0]);
        s.d.setzeVeranstaltung(v);
        QVERIFY(!s.d.gibTanzFrei(7, 0, -1).isEmpty());
        QCOMPARE(s.letzter("bogen_angepasst")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde, A Anna: Bogen an die geänderten Tänze angepasst"));
        QCOMPARE(s.d.bogen(7, 0, 1)->werte, (std::vector<std::vector<int>>{{0, 0, 1, 1}}));
        // Ein Paar fällt weg: Der Bogen passt nicht mehr.
        v.turniere[0].runden[0].startnummern = {10, 11, 12};
        v.turniere[0].runden[0].wertungen.clear();
        normalisiere(v.turniere[0]);
        s.d.setzeVeranstaltung(v);
        QVERIFY(!s.d.gibTanzFrei(7, 0, -1).isEmpty());
        QCOMPARE(s.letzter("bogen_verworfen")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde, A Anna: Bogen (Rev. 3) verworfen, Paare, Tänze oder Wertungsverfahren der Runde geändert"));
        QVERIFY(!s.d.bogen(7, 0, 1));
    }

    void anderesWertungsgericht()
    {
        Veranstaltung v = erfunden(Rundenart::Vorrunde);
        v.wertungsrichter.push_back({3, "C", "Cora"});
        Stand s(v);
        v.turniere[0].wertungsrichterIds = {1, 3};
        normalisiere(v.turniere[0]);
        s.d.setzeVeranstaltung(v);
        QCOMPARE(s.letzter("freigabe_angepasst")["text"].toString(), QStringLiteral("Hgr. C Standard · Vorrunde: Freigabe %1 an das geänderte Wertungsgericht angepasst").arg(s.freigabe));
        QCOMPARE(s.d.freigaben().front().wertungsrichterIds, (std::vector<int>{1, 3}));
        QVERIFY(s.d.freigaben().front().passt);
        const QString zweiter = s.melde(2);
        ANTWORT(s.d.sendeAb(zweiter, s.freigabe, {}), 403, "nicht_eingeteilt", "Sie sind für diese Runde nicht eingeteilt.");
    }

    void nullPunkteAlsLift()
    {
        QFile datei(QStringLiteral(TZ_REGELWERK_ORDNER "/dtv-tso-2027.json"));
        QVERIFY(datei.open(QIODevice::ReadOnly));
        Regelwerk regeln;
        QVERIFY(ladeRegelwerk(datei.readAll(), regeln));
        regeln.herkunft = Regelherkunft::Eingebettet;
        regeln.pruefsumme = "test-digidienst";
        QVERIFY(registriereRegelwerk(regeln));
        Veranstaltung v = erfunden(Rundenart::Endrunde, {"Vortrag"});
        v.regelwerk.tso = regeln.fassung;
        v.regelwerk.tsoPruefsumme = regeln.pruefsumme;
        v.turniere[0].wettbewerbsart = "Formation";
        v.turniere[0].turnierform = "LT";
        Runde &r = v.turniere[0].runden[0];
        r.einzelvortrag = true;
        r.wrGruppen = {{"untere", {"TQ", "MM"}, {1}}, {"obere", {"TS", "CP"}, {2}}};
        Stand s(v);
        const QJsonObject a = s.d.auftrag(s.sitzung, -1, -1).inhalt["runden"].toArray().at(0).toObject();
        QCOMPARE(a["gebiete"].toArray().size(), 2);
        QCOMPARE(a["gebiete"].toArray().at(0)["kuerzel"].toString(), QStringLiteral("TQ"));
        QCOMPARE(a["folge"].toArray(), (QJsonArray{11, 12, 13}));
        QVERIFY(!a.contains("merkpunkte"));
        const QJsonObject gut{{"gebiete", QJsonArray{"TQ", "MM"}}, {"punkte", zeilen({{9, 0, 7}, {9, 5, 7}})}, {"bestaetigt", true}};
        const auto falsch = s.sende({{3, 2, 1}}, {{"gebiete", gut["gebiete"]}, {"punkte", gut["punkte"]}});
        ANTWORT(falsch, 409, "warnung", "Die Wertung passt nicht zu den Punkten.");
        QCOMPARE(s.sende({{1, 3, 2}}, gut).status, 200);
        QVERIFY(s.d.rundenstand(7, 0).befunde.contains("Nr. 12: 1 von 1 Wertungsrichtern geben 0 Punkte in TQ (Lift). Disqualifikation prüfen (TSO G 17.6)."));
    }

    void statusVollstaendig()
    {
        Stand s(erfunden(Rundenart::Vorrunde));
        QCOMPARE(s.sende({{1, 1, 0}}).status, 200);
        const QJsonObject o = s.d.status();
        const QString wdsf = QString::number(s.d.bogen(7, 0, 1)->wdsfPruefsumme);
        LANGTEXT(kompakt(o["freigaben"].toArray().at(0)), QStringLiteral(
            "{\"art\":\"kreuze\",\"dauer\":0,\"id\":\"%1\",\"passt\":true,\"runde\":0,\"rundenName\":\"Vorrunde\",\"tanz\":-1,\"tanzName\":\"\",\"turnier\":\"Hgr. C Standard\",\"turnierId\":7,\"uhrRestMs\":null,\"wertungsrichter\":["
            "{\"abgesendet\":true,\"adresse\":\"127.0.0.1\",\"akku\":null,\"angemeldet\":true,\"fertig\":1,\"gebunden\":false,\"geraet\":\"g1\",\"geraetename\":\"\",\"id\":1,\"kennung\":\"A\",\"laedt\":null,\"letzterKontakt\":1800000000000,\"name\":\"Anna\",\"sekundenSeitKontakt\":0,\"sprache\":\"de\",\"taenze\":1,\"uebernommen\":false,\"unterschrieben\":false,\"verbunden\":true,\"verworfen\":0,\"warnungBestaetigt\":false,\"wdsf\":%2},"
            "{\"abgesendet\":false,\"adresse\":\"\",\"akku\":null,\"angemeldet\":false,\"fertig\":0,\"gebunden\":false,\"geraet\":\"\",\"geraetename\":\"\",\"id\":2,\"kennung\":\"B\",\"laedt\":null,\"letzterKontakt\":null,\"name\":\"Bernd\",\"sekundenSeitKontakt\":null,\"sprache\":\"de\",\"taenze\":1,\"uebernommen\":false,\"unterschrieben\":false,\"verbunden\":false,\"verworfen\":0,\"warnungBestaetigt\":false,\"wdsf\":-1}]}").arg(s.freigabe, wdsf));
        QCOMPARE(o["zeit"].toDouble(), 1'800'000'000'000.);
        QCOMPARE(kompakt(s.d.rundenUebersicht().at(0)), QStringLiteral("{\"art\":\"kreuze\",\"digital\":true,\"freigabe\":\"%1\",\"paare\":3,\"passt\":true,\"pins\":true,\"runde\":0,\"rundenName\":\"Vorrunde\",\"turnier\":\"Hgr. C Standard\",\"turnierId\":7}").arg(s.freigabe));
    }

    void anmeldung()
    {
        qint64 uhr = 1'800'000'000'000;
        DigiDienst d;
        d.setzeUhr([&] { return uhr; });
        d.setzeVeranstaltung(erfunden(Rundenart::Vorrunde));
        const QHostAddress von(QStringLiteral("192.168.1.7"));
        const auto letzter = [&](int vonHinten = 0) { return d.protokoll().at(d.protokoll().size() - 1 - vonHinten)["text"].toString(); };
        ANTWORT(d.anmelden({{"pin", d.pin(1)}}, von), 400, "geraet_fehlt", "Gerätekennung fehlt.");
        ANTWORT(d.anmelden({{"schein", "x"}}, von), 401, "schein_ungueltig", "Bitte die PIN noch einmal eingeben.");
        ANTWORT(d.anmelden({{"token", "x"}, {"geraet", "g"}}, von), 401, "token_ungueltig", "Der QR-Code ist nicht mehr gültig. Bitte PIN eingeben.");
        QCOMPARE(letzter(), QStringLiteral("Anmeldung abgelehnt (QR-Code ungültig, 1. Fehlversuch) von 192.168.1.7, Gerät g"));
        const auto erste = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, von);
        QCOMPARE(erste.status, 200);
        QCOMPARE(letzter(), QStringLiteral("A Anna angemeldet (PIN) von 192.168.1.7, Gerät g"));
        const auto belegt = d.anmelden({{"pin", d.pin(1)}, {"geraet", "h"}}, von);
        ANTWORT(belegt, 409, "bereits_angemeldet", "Dieser Wertungsrichter ist schon auf einem anderen Gerät angemeldet.");
        QVERIFY(belegt.inhalt["andererVerbunden"].toBool());
        QCOMPARE(belegt.inhalt["wertungsrichter"]["kennung"].toString(), QStringLiteral("A"));
        const QString token = d.anmeldeToken(1);
        const auto zweite = d.anmelden({{"token", token}, {"geraet", "h"}, {"ersetzen", true}}, von);
        QCOMPARE(zweite.status, 200);
        QVERIFY(d.anmeldeToken(1) != token); // verbraucht
        QCOMPARE(letzter(1), QStringLiteral("A Anna: Gerät g (192.168.1.7) durch Gerät h (192.168.1.7) ersetzt"));
        QCOMPARE(letzter(), QStringLiteral("A Anna angemeldet (QR-Code) von 192.168.1.7, Gerät h"));
        ANTWORT(d.auftrag(erste.inhalt["sitzung"].toString(), -1, -1), 401, "verdraengt", "Auf einem anderen Gerät angemeldet.");
        ANTWORT(d.auftrag("x", -1, -1), 401, "sitzung_unbekannt", "Bitte neu anmelden.");
        QVERIFY(d.bindeGeraet(1, " Tablet 3 ", "TL"));
        QCOMPARE(letzter(), QStringLiteral("A Anna an h (Tablet 3) gebunden von TL"));
        ANTWORT(d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}, {"ersetzen", true}}, von), 409, "geraet_gebunden", "Dieser Wertungsrichter ist an ein anderes Gerät gebunden.");
        QCOMPARE(letzter(), QStringLiteral("A Anna: Anmeldung von gebundenem Gerät g abgewiesen (gebunden an h)"));
        QVERIFY(d.beendeSitzung(1, "TL"));
        ANTWORT(d.auftrag(zweite.inhalt["sitzung"].toString(), -1, -1), 401, "sitzung_beendet", "Diese Sitzung wurde am Turnierrechner beendet.");
        for (int i = 2; i <= 6; ++i)
            ANTWORT(d.anmelden({{"pin", "falsch"}, {"geraet", "g"}}, von), 401, "pin_falsch", "PIN unbekannt.");
        QCOMPARE(letzter(), QStringLiteral("Adresse 192.168.1.7 nach 6 Fehlversuchen für 30 s gesperrt"));
        uhr += 1000;
        const auto gesperrt = d.anmelden({{"pin", d.pin(1)}, {"geraet", "h"}}, von);
        ANTWORT(gesperrt, 429, "zu_viele_versuche", "Zu viele falsche Eingaben. Bitte kurz warten.");
        QCOMPARE(gesperrt.inhalt["sekunden"].toInt(), 29);
        QCOMPARE(letzter(), QStringLiteral("Anmeldeversuch von 192.168.1.7 während der Sperre abgewiesen"));
        for (const QJsonObject &e : d.protokoll()) // PINs und Tokens nie im Protokoll
            QVERIFY(!kompakt(e).contains(d.pin(1)) && !kompakt(e).contains(token));
        QCOMPARE(d.anmelden({{"pin", d.pin(1)}, {"geraet", "h"}}, QHostAddress(QStringLiteral("192.168.1.8"))).status, 200); // andere Adresse
    }

    void bindungenDerApp()
    {
        DigiDienst d;
        d.setzeUhr([] { return qint64(1'800'000'000'000); });
        d.setzeVeranstaltung(erfunden(Rundenart::Vorrunde));
        const auto letzter = [&] { return d.protokoll().last()["text"].toString(); };
        QVERIFY(d.setzePinFreigabe(7, true, " TL "));
        QCOMPARE(letzter(), QStringLiteral("Hgr. C Standard: PINs freigegeben von TL"));
        QVERIFY(d.ordneDigiZu("geraet", "K7M4", 1, "TL"));
        QCOMPARE(letzter(), QStringLiteral("Digi K7M4 fest A Anna zugeordnet von TL"));
        d.benenneDigi("geraet", "K7M4", " Tablet 3 ", "TL");
        QCOMPARE(letzter(), QStringLiteral("Digi K7M4 heißt jetzt „Tablet 3“ (TL)"));
        QCOMPARE(d.geraetename(1), QStringLiteral("Tablet 3"));
        const QJsonObject schein = d.werteOhnePin("geraet");
        QVERIFY(schein["gefunden"].toBool());
        QCOMPARE(kompakt(schein["wr"]), QStringLiteral("{\"kennung\":\"A\",\"name\":\"Anna\"}"));
        QCOMPARE(d.anmelden({{"schein", schein["schein"]}}, QHostAddress::LocalHost).status, 200);
        QCOMPARE(letzter(), QStringLiteral("A Anna angemeldet (Digi-App) von 127.0.0.1, Gerät geraet"));
        QCOMPARE(d.anmelden({{"schein", schein["schein"]}}, QHostAddress::LocalHost).status, 401); // verbraucht
        QCOMPARE(kompakt(d.digiStand("geraet")), QStringLiteral("{\"bereit\":true,\"freigaben\":\"\",\"name\":\"Tablet 3\",\"turniere\":[{\"flaeche\":\"\",\"id\":7,\"name\":\"Hgr. C Standard\"}],\"wr\":{\"kennung\":\"A\",\"name\":\"Anna\"}}"));
        QVERIFY(d.loeseDigi("geraet", "Gerät defekt"));
        QCOMPARE(letzter(), QStringLiteral("Digi Tablet 3 (K7M4) nicht mehr fest an diesen Turnierrechner gebunden: Gerät defekt"));
        QVERIFY(!d.gebunden(1));
        QVERIFY(d.setzePinFreigabe(7, false, "TL"));
        QCOMPARE(letzter(), QStringLiteral("Hgr. C Standard: PIN-Freigabe zurückgenommen von TL"));
        ANTWORT(d.verwaltungsAktion({{"aktion", "x"}}), 400, "aktion_unbekannt", "Unbekannte Verwaltungsaktion.");
        ANTWORT(d.verwaltungsAktion({{"aktion", "loesen"}, {"wertungsrichterId", 1}}), 404, "aktion_nicht_moeglich", "Aktion nicht möglich.");
        ANTWORT(d.verwaltungsAktion({{"aktion", "binden"}, {"wertungsrichterId", 2}}), 404, "aktion_nicht_moeglich", "Der Wertungsrichter ist nicht angemeldet.");
        ANTWORT(d.verwaltungsAktion({{"aktion", "entwurf_verwerfen"}}), 422, "begruendung_fehlt", "Eine Begründung ist erforderlich.");
    }
};

QTEST_GUILESS_MAIN(TstDigiDienst)
#include "tst_digidienst.moc"
