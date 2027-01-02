// Tablet der Turnierleitung: Zugriffsschutz (Kopplung, Fehlversuche,
// Widerruf, Ablauf, Veranstaltungswechsel), Leitungsdaten und die
// eingeschränkte offene /api/veranstaltung. Alle Daten sind erfunden; der
// Kopplungscode ist ein Testwert.
#include "kern/ajs.h"
#include "kern/eingabemaske.h"
#include "kern/solofinale.h"
#include "server/antwortsprache.h"
#include "server/leitungsdaten.h"
#include "server/leitungszugang.h"
#include "server/webserver.h"

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTest>
#include <QTime>
#include <QWebSocket>

#include <algorithm>
#include <string>
#include <vector>

using namespace tz;

namespace {

const QString kTestCode = QStringLiteral("TESTCODE");

void melde(Veranstaltung &v, Turnier &t, int nr)
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.partner.vorname = "Pat" + std::to_string(nr);
    s.partner.nachname = "Muster";
    s.partner.dtvId = "VERBAND-" + std::to_string(nr);
    s.partnerin.vorname = "Kim" + std::to_string(nr);
    s.partnerin.nachname = "Probe";
    s.verein.name = "TC Beispiel";
    v.starter.push_back(s);
    Meldung m;
    m.starterId = s.id;
    m.startnummer = nr;
    m.anwesenheit = nr % 2 ? Anwesenheit::Anwesend : Anwesenheit::Offen;
    t.meldungen.push_back(m);
}

Turnier turnier(Veranstaltung &v, int id, const std::string &titel, int von, int anzahl, const std::string &datum)
{
    Turnier t;
    t.id = id;
    t.titel = titel;
    t.datum = datum;
    t.uhrzeit = "10:00";
    t.taenze = {"Langsamer Walzer", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int nr = von; nr < von + anzahl; ++nr)
        melde(v, t, nr);
    return t;
}

Runde kreuzrunde(int von, int anzahl, bool alleErfasst)
{
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.zuQualifizieren = 3;
    for (int i = 0; i < anzahl; ++i)
        r.startnummern.push_back(von + i);
    for (int d = 0; d < 2; ++d) {
        std::vector<std::vector<int>> tanz;
        for (int i = 0; i < anzahl; ++i)
            tanz.push_back(std::vector<int>(3, i < 3 ? 1 : 0));
        r.wertungen.push_back(tanz);
    }
    r.erfassteZettel = alleErfasst ? std::vector<int>{1, 2, 3} : std::vector<int>{1};
    return r;
}

// Endrunde mit drei Paaren; `geteilt`: Platz 2 und 3 nicht zu trennen.
Runde endrunde(const std::vector<int> &n, bool geteilt)
{
    Runde r;
    r.art = Rundenart::Endrunde;
    r.startnummern = n;
    if (geteilt)
        r.wertungen = {{{1, 1, 1}, {2, 3, 2}, {3, 2, 3}}, {{1, 1, 1}, {3, 2, 3}, {2, 3, 2}}};
    else
        r.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}, {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}};
    r.erfassteZettel = {1, 2, 3};
    return r;
}

Veranstaltung veranstaltung(const std::string &heute)
{
    Veranstaltung v;
    v.kennung = "test-veranstaltung-1";
    v.titel = "Frühlingsball (Testdaten)";
    v.datumVon = v.datumBis = heute;
    v.veranstalter.name = "TSC Musterstadt";
    v.flaechen = {Flaeche{1, "A", "", 0, 0, ""}, Flaeche{2, "B", "", 0, 0, ""}};
    for (int i = 0; i < 3; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = std::string(1, char('A' + i));
        w.name = "Wertungsrichter " + std::to_string(i + 1);
        w.verbandsId = "WR-GEHEIM-" + std::to_string(i);
        v.wertungsrichter.push_back(w);
    }
    Funktionaer f;
    f.id = 1;
    f.funktion = "Turnierleiter";
    f.name = "Toni Leitung";
    v.funktionaere.push_back(f);
    f.id = 2;
    f.funktion = "Beisitzer";
    f.name = "Bea Sitz";
    v.funktionaere.push_back(f);

    Turnier neu = turnier(v, 1, "Nicht begonnen", 101, 4, heute);
    neu.flaecheId = 2;
    neu.rollen.turnierleiterId = 1;
    neu.rollen.beisitzerIds = {2};

    Turnier lauf = turnier(v, 2, "Vorrunde läuft", 201, 8, heute);
    Runde vr = kreuzrunde(201, 8, false);
    vr.auslosung.herkunft = Losherkunft::VonHand;
    vr.auslosung.gruppen = {{{201, 202, 203, 204}, {205, 206, 207, 208}}, {{201, 203, 205, 207}, {202, 204, 206, 208}}};
    lauf.runden = {vr};
    lauf.flaecheId = 1;
    lauf.ablauf.zustand = Ablaufzustand::Laeuft;
    lauf.ablauf.schritt = Ablaufschritt::Wertung;
    lauf.ablauf.runde = 0;

    Turnier entschieden = turnier(v, 3, "Vorrunde entschieden", 301, 8, heute);
    entschieden.runden = {kreuzrunde(301, 8, true), endrunde({301, 302, 303}, true)};
    entschieden.flaecheId = 1;
    entschieden.ablauf.zustand = Ablaufzustand::Laeuft;
    entschieden.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    entschieden.ablauf.runde = 1;

    Turnier fertig = turnier(v, 4, "Abgeschlossen", 401, 3, heute);
    fertig.runden = {endrunde({401, 402, 403}, false)};
    fertig.ablauf.zustand = Ablaufzustand::Abgeschlossen;

    Turnier morgen = turnier(v, 5, "Morgen", 501, 3, "2099-01-01");
    v.turniere = {neu, lauf, entschieden, fertig, morgen};
    return v;
}

const Turnier &turnierMit(const Veranstaltung &v, int id)
{
    for (const Turnier &t : v.turniere)
        if (t.id == id)
            return t;
    return v.turniere.front();
}

} // namespace

class TstLeitung : public QObject {
    Q_OBJECT

private:
    struct Antwort {
        int status = 0;
        QByteArray inhalt;
        QByteArray nosniff;
        QByteArray cache;
    };
    QNetworkAccessManager m_netz;

    Antwort anfrage(quint16 port, const QString &pfad, const QString &sitzung = {}, const QByteArray &post = {})
    {
        QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(pfad)));
        if (!sitzung.isEmpty())
            req.setRawHeader("Authorization", "Bearer " + sitzung.toLatin1());
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        QNetworkReply *r = post.isNull() ? m_netz.get(req) : m_netz.post(req, post);
        QSignalSpy fertig(r, &QNetworkReply::finished);
        if (!fertig.wait(5000))
            qFatal("Zeitüberschreitung");
        Antwort a{r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), r->readAll(),
                  r->rawHeader("X-Content-Type-Options"), r->rawHeader("Cache-Control")};
        r->deleteLater();
        return a;
    }

    static quint16 starte(Webserver &s)
    {
        for (int versuch = 0; versuch < 20; ++versuch) {
            QTcpServer probe;
            if (!probe.listen(QHostAddress::LocalHost, 0))
                continue;
            const quint16 p = probe.serverPort();
            probe.close();
            if (s.starte(p))
                return p;
        }
        return 0;
    }

private slots:
    void kopplungRichtigFalschSperre()
    {
        Leitungszugang z;
        qint64 uhr = QDateTime(QDate(2026, 12, 20), QTime(9, 0)).toMSecsSinceEpoch();
        z.setzeUhr([&] { return uhr; });
        z.setzeCode(kTestCode);
        const QHostAddress tablet(QStringLiteral("192.168.1.50"));
        QVERIFY(z.code() != QString());
        Leitungszugang::Kopplung k = z.koppeln(QStringLiteral("testcode"), QStringLiteral("Tablet 1"), tablet);
        QCOMPARE(k.ergebnis, Leitungszugang::Ergebnis::Ok); // Groß-/Kleinschreibung egal
        QVERIFY(k.sitzung.size() >= 32);
        QVERIFY(z.pruefe(k.sitzung));
        QVERIFY(!z.pruefe(QStringLiteral("erfunden")));

        for (int i = 0; i < 4; ++i)
            QCOMPARE(z.koppeln(QStringLiteral("FALSCH"), {}, tablet).ergebnis, Leitungszugang::Ergebnis::CodeFalsch);
        QCOMPARE(z.koppeln(QStringLiteral("FALSCH"), {}, tablet).ergebnis, Leitungszugang::Ergebnis::CodeFalsch);
        // Fünf Fehlversuche: auch der richtige Code wird 30 s abgewiesen.
        k = z.koppeln(kTestCode, {}, tablet);
        QCOMPARE(k.ergebnis, Leitungszugang::Ergebnis::Gesperrt);
        QVERIFY(k.sekunden > 0 && k.sekunden <= 30);
        // Andere Adresse ist nicht betroffen.
        QCOMPARE(z.koppeln(kTestCode, {}, QHostAddress(QStringLiteral("192.168.1.51"))).ergebnis,
                 Leitungszugang::Ergebnis::Ok);
        uhr += 31000;
        QCOMPARE(z.koppeln(kTestCode, {}, tablet).ergebnis, Leitungszugang::Ergebnis::Ok);
        QCOMPARE(z.koppeln(QString(), {}, tablet).ergebnis, Leitungszugang::Ergebnis::Ungueltig);
    }

    void widerrufAblaufWechsel()
    {
        Leitungszugang z;
        qint64 uhr = QDateTime(QDate(2026, 12, 20), QTime(9, 0)).toMSecsSinceEpoch();
        z.setzeUhr([&] { return uhr; });
        Veranstaltung v;
        v.kennung = "a";
        z.setzeVeranstaltung(v);
        z.setzeCode(kTestCode);
        const QHostAddress tablet(QStringLiteral("10.0.0.5"));
        const QString s1 = z.koppeln(kTestCode, QStringLiteral("eins"), tablet).sitzung;
        const QString s2 = z.koppeln(kTestCode, QStringLiteral("zwei"), tablet).sitzung;
        QCOMPARE(z.sitzungen().size(), 2);
        // Die Liste für die App enthält keine Kennungen.
        for (const auto &s : z.sitzungen())
            QVERIFY(s.nummer != s1 && s.nummer != s2);

        QString nummerEins;
        for (const auto &s : z.sitzungen())
            if (s.geraet == QStringLiteral("eins"))
                nummerEins = s.nummer;
        QVERIFY(z.widerrufe(nummerEins));
        QVERIFY(!z.pruefe(s1));
        QVERIFY(z.pruefe(s2));

        // Gleiche Veranstaltung erneut übergeben: Sitzung bleibt.
        z.setzeVeranstaltung(v);
        QVERIFY(z.pruefe(s2));

        // Ablauf am Morgen nach dem Turniertag (05:00).
        uhr = QDateTime(QDate(2026, 12, 21), QTime(4, 59)).toMSecsSinceEpoch();
        QVERIFY(z.pruefe(s2));
        uhr = QDateTime(QDate(2026, 12, 21), QTime(5, 0)).toMSecsSinceEpoch();
        QVERIFY(!z.pruefe(s2));

        // Wechsel der Veranstaltung: alle Sitzungen enden, neuer Code.
        const QString s3 = z.koppeln(kTestCode, {}, tablet).sitzung;
        QVERIFY(z.pruefe(s3));
        v.kennung = "b";
        z.setzeVeranstaltung(v);
        QVERIFY(!z.pruefe(s3));
        QVERIFY(z.code() != kTestCode);
        QCOMPARE(z.koppeln(kTestCode, {}, tablet).ergebnis, Leitungszugang::Ergebnis::CodeFalsch);

        z.setzeCode(kTestCode);
        const QString s4 = z.koppeln(kTestCode, {}, tablet).sitzung;
        z.widerrufeAlle();
        QVERIFY(!z.pruefe(s4));
        QVERIFY(z.sitzungen().isEmpty());
    }

    void uebersichtTagUndFlaeche()
    {
        const std::string heute = "2026-12-20";
        const Veranstaltung v = veranstaltung(heute);
        QJsonObject u = leitungUebersicht(v, heute, 0);
        QCOMPARE(u["tag"].toString(), QString::fromStdString(heute));
        QCOMPARE(u["turniere"].toArray().size(), 4); // ohne „Morgen“
        QJsonObject erstes = u["turniere"].toArray()[0].toObject();
        QCOMPARE(erstes["starter"].toInt(), 4);
        QCOMPARE(erstes["anwesend"].toInt(), 2);
        QCOMPARE(erstes["flaeche"].toString(), QString("B"));
        u = leitungUebersicht(v, heute, 1);
        QCOMPARE(u["turniere"].toArray().size(), 2);
        // Vor der Veranstaltung der erste, danach der letzte Turniertag.
        QCOMPARE(leitungsTag(v, "2026-01-01"), heute);
        QCOMPARE(leitungsTag(v, "2100-01-01"), std::string("2099-01-01"));
        QCOMPARE(leitungUebersicht(v, "2100-01-01", 0)["turniere"].toArray().size(), 1);
    }

    // Partnerturnier: Zustand und Starterzahl kommen aus dem führenden Turnier.
    void uebersichtKombiniert()
    {
        const std::string heute = "2026-12-20";
        Veranstaltung v = veranstaltung(heute);
        Turnier &fuehrend = v.turniere[3]; // „Abgeschlossen“
        Turnier &partner = v.turniere[0];
        partner.meldungen.clear();
        fuehrend.kombination.mitTurnierIds = {partner.id};
        fuehrend.meldungen[1].ursprungTurnierId = partner.id;
        for (const QJsonValue &w : leitungUebersicht(v, heute, 0)["turniere"].toArray()) {
            const QJsonObject o = w.toObject();
            const int id = o["id"].toInt();
            if (id == fuehrend.id) {
                QCOMPARE(o["kombiniertMit"].toArray()[0].toObject()["turnier"].toString(), QString("Nicht begonnen"));
            } else if (id == partner.id) {
                QCOMPARE(o["kombiniertMit"].toArray()[0].toObject()["turnier"].toString(), QString("Abgeschlossen"));
                QCOMPARE(o["fuehrend"].toInt(), fuehrend.id);
                QCOMPARE(o["starter"].toInt(), 1);
            } else {
                QVERIFY(!o.contains("kombiniertMit"));
            }
        }
        const QJsonObject e = leitungTeil(v, fuehrend, QStringLiteral("ergebnis"), -1);
        QCOMPARE(e["teilergebnisse"].toArray().size(), 2);
    }

    void besetzung()
    {
        const QJsonObject b = leitungBesetzung(veranstaltung("2026-12-20"));
        QCOMPARE(b["veranstalter"].toString(), QString("TSC Musterstadt"));
        QVERIFY(!b.contains("ausrichter")); // leer: weggelassen
        QCOMPARE(b["funktionen"].toArray().size(), 2);
        const QJsonObject t = b["turniere"].toArray()[0].toObject();
        QCOMPARE(t["rollen"].toArray()[0].toObject()["name"].toString(), QString("Toni Leitung"));
        QCOMPARE(t["wertungsgericht"].toArray()[2].toObject()["kennung"].toString(), QString("C"));
        QVERIFY(!QJsonDocument(b).toJson().contains("WR-GEHEIM"));
    }

    void nichtBegonnen()
    {
        const Veranstaltung v = veranstaltung("2026-12-20");
        const Turnier &t = turnierMit(v, 1);
        const QJsonObject k = leitungTurnier(v, t);
        QCOMPARE(k["runden"].toArray().size(), 0);
        const QJsonObject reiter = k["reiter"].toObject();
        QVERIFY(reiter["starter"].toObject()["daten"].toBool());
        QVERIFY(!reiter["auslosung"].toObject()["daten"].toBool());
        QCOMPARE(reiter["auslosung"].toObject()["grund"].toString(), QString("Runde noch nicht ausgelost"));
        QVERIFY(!reiter["ergebnis"].toObject()["daten"].toBool());
        const QJsonObject s = leitungTeil(v, t, QStringLiteral("starter"), -1);
        QCOMPARE(s["zeilen"].toArray().size(), 4);
        QCOMPARE(s["zeilen"].toArray()[0].toObject()["anwesenheit"].toString(), QString("anwesend"));
        const QJsonObject vor = leitungTeil(v, t, QStringLiteral("vorstellung"), -1);
        QCOMPARE(vor["grundlage"].toString(), QString("alle Starter"));
        QCOMPARE(vor["zeilen"].toArray()[0].toObject()["partner"].toString(), QString("Pat101 Muster"));
        // Unbekannter Teil fällt auf die Starter zurück.
        QCOMPARE(leitungTeil(v, t, QStringLiteral("quatsch"), 7)["teil"].toString(), QString("starter"));
    }

    void ajsRundeZaehltZettelJeTanz()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[1];
        t.runden.resize(1);
        Runde &r = t.runden[0];
        r.wertungen.clear();
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs.gruppen.assign(1, t.wertungsrichterIds);
        const int zettel = static_cast<int>(t.wertungsrichterIds.size() * t.taenze.size());
        for (int nr : r.startnummern)
            setzeAjsWertung(r.ajs, 0, nr, t.wertungsrichterIds[0], 800);
        const QJsonObject w = leitungTeil(v, t, QStringLiteral("wertung"), 0);
        QCOMPARE(w["stand"].toString(), QString("Wertung läuft, 1 von %1 Zetteln erfasst").arg(zettel));
    }

    void startfolgeDerSolotaenze()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[1];
        t.runden.resize(1);
        Runde &r = t.runden[0];
        r.art = Rundenart::Endrunde;
        r.wertungen.clear();
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Solo};
        std::vector<int> folge(r.startnummern.rbegin(), r.startnummern.rend());
        QVERIFY(setzeSolofolgen(t, r, {folge}, ""));
        const QJsonArray taenze = leitungTeil(v, t, QStringLiteral("auslosung"), 0)["taenze"].toArray();
        QCOMPARE(taenze.size(), 1); // nur der Solotanz
        const QJsonObject o = taenze[0].toObject();
        QVERIFY(o["solo"].toBool());
        QCOMPARE(o["tanz"].toString(), QString("Quickstep (solo)"));
        QCOMPARE(o["gruppen"].toArray().size(), static_cast<int>(folge.size()));
        QCOMPARE(o["gruppen"].toArray()[0].toArray()[0].toInt(), folge.front());
    }

    void laufendeKreuzrundeTeilweiseErfasst()
    {
        const Veranstaltung v = veranstaltung("2026-12-20");
        const Turnier &t = turnierMit(v, 2);
        const QJsonObject a = leitungTeil(v, t, QStringLiteral("auslosung"), -1);
        QCOMPARE(a["taenze"].toArray().size(), 2);
        QCOMPARE(a["taenze"].toArray()[1].toObject()["tanz"].toString(), QString("Quickstep"));
        QCOMPARE(a["taenze"].toArray()[0].toObject()["gruppen"].toArray()[1].toArray()[0].toInt(), 205);
        // Wertung: nur Stand, keine Teilergebnisse.
        const QJsonObject w = leitungTeil(v, t, QStringLiteral("wertung"), 0);
        QCOMPARE(w["grund"].toString(), QString("Wertung läuft, 1 von 3 Wertungsrichtern erfasst"));
        QVERIFY(!w.contains("zeilen"));
        const QJsonObject z = leitungTeil(v, t, QStringLiteral("zwischenstand"), 0);
        QVERIFY(z.contains("grund"));
        QVERIFY(!z.contains("qualifiziert"));
        QCOMPARE(leitungTurnier(v, t)["runden"].toArray()[0].toObject()["laufend"].toBool(), true);
    }

    void entschiedeneKreuzrundeUndGeteilterPlatz()
    {
        const Veranstaltung v = veranstaltung("2026-12-20");
        const Turnier &t = turnierMit(v, 3);
        const QJsonObject z = leitungTeil(v, t, QStringLiteral("zwischenstand"), 0);
        QVERIFY(z["entschieden"].toBool());
        QCOMPARE(z["qualifiziert"].toArray().size(), 3);
        QCOMPARE(z["qualifiziert"].toArray()[0].toObject()["kreuze"].toInt(), 6);
        const QJsonArray aus = z["ausgeschieden"].toArray();
        QCOMPARE(aus.size(), 5);
        QCOMPARE(aus[0].toObject()["platz"].toString(), QString::fromUtf8("4.–8."));
        QCOMPARE(aus[0].toObject()["kreuze"].toInt(), 0);
        // Zwischenstand für die Endrunde gewählt: letzte Kreuzrunde davor.
        QCOMPARE(leitungTeil(v, t, QStringLiteral("zwischenstand"), 1)["runde"].toInt(), 0);

        const QJsonObject kr = leitungTeil(v, t, QStringLiteral("wertung"), 0);
        QCOMPARE(kr["art"].toString(), QString("kreuze"));
        QCOMPARE(kr["zeilen"].toArray()[0].toObject()["summe"].toInt(), 6);
        QCOMPARE(kr["zeilen"].toArray()[0].toObject()["werte"].toArray()[0].toArray().size(), 3);

        const QJsonObject er = leitungTeil(v, t, QStringLiteral("wertung"), 1);
        QCOMPARE(er["art"].toString(), QString("endrunde"));
        const QJsonArray zeilen = er["zeilen"].toArray();
        QCOMPARE(zeilen.size(), 3);
        QCOMPARE(zeilen[0].toObject()["platz"].toString(), QString("1"));
        QVERIFY(zeilen[1].toObject()["geteilt"].toBool());
        QCOMPARE(zeilen[1].toObject()["platz"].toString(), QString("2,5*"));
        QCOMPARE(zeilen[1].toObject()["tanzplaetze"].toArray().size(), 2);
        // Ergebnis für die Leitung schon vor dem Abschluss, als nicht abgeschlossen gekennzeichnet.
        const QJsonObject e = leitungTeil(v, t, QStringLiteral("ergebnis"), -1);
        QVERIFY(!e["abgeschlossen"].toBool());
        QCOMPARE(e["zeilen"].toArray()[1].toObject()["platz"].toString(), QString::fromUtf8("2.–3."));
        QVERIFY(e["zeilen"].toArray()[1].toObject()["geteilt"].toBool());
    }

    // ?sprache=en: Programmtexte englisch, Namen und Veranstaltungstitel unverändert.
    void englisch()
    {
        Veranstaltung v = veranstaltung(QDate::currentDate().toString(Qt::ISODate).toStdString());
        v.turniere[2].titel = "Hauptgruppe C Standard";
        Webserver server;
        const quint16 port = starte(server);
        QVERIFY(port != 0);
        server.setzeVeranstaltung(v);
        server.leitung().setzeCode(kTestCode);
        const QString sitzung = QJsonDocument::fromJson(anfrage(port, QStringLiteral("/api/kopplung/leitung"), {},
                                                                (QStringLiteral("{\"code\":\"") + kTestCode + QStringLiteral("\",\"geraet\":\"Test\"}")).toUtf8())
                                                            .inhalt).object()["sitzung"].toString();
        QVERIFY(!sitzung.isEmpty());
        const auto hole = [&](const char *pfad) {
            return QJsonDocument::fromJson(anfrage(port, QString::fromLatin1(pfad), sitzung).inhalt).object();
        };
        const QJsonObject u = hole("/api/leitung/uebersicht?sprache=en");
        QCOMPARE(u["titel"].toString(), QString("Frühlingsball (Testdaten)"));
        const QJsonObject drei = u["turniere"].toArray()[2].toObject();
        QCOMPARE(drei["titel"].toString(), QString("Adult C Standard"));
        QCOMPARE(drei["zustand"].toString(), QString("in progress"));
        QCOMPARE(drei["zustandDe"].toString(), QString("läuft")); // Farbe der Kachel
        const QJsonObject kopf = hole("/api/leitung/turnier/3?sprache=en");
        QCOMPARE(kopf["titel"].toString(), QString("Adult C Standard"));
        QCOMPARE(kopf["runden"].toArray()[0].toObject()["name"].toString(), QString("First round"));
        QCOMPARE(kopf["runden"].toArray()[0].toObject()["stand"].toString(), QString("evaluated"));
        const QJsonObject w = hole("/api/leitung/turnier/3/wertung?runde=1&sprache=en");
        QVERIFY(w["skating"].toString().startsWith(QString("Decided by skating rules – No. ")));
        const QJsonObject geteilt = w["zeilen"].toArray()[1].toObject();
        QCOMPARE(geteilt["platz"].toString(), QString("2.5*"));
        QCOMPARE(w["taenze"].toArray()[1].toString(), QString("Quickstep"));
        QCOMPARE(hole("/api/leitung/turnier/2/wertung?sprache=en")["grund"].toString(),
                 QString("Judging in progress, 1 of 3 adjudicators entered"));
        const QJsonObject s = hole("/api/leitung/turnier/1/starter?sprache=en")["zeilen"].toArray()[0].toObject();
        QVERIFY(s["name"].toString().contains(QString("Muster")));
        QVERIFY(!s["anwesenheitDe"].toString().isEmpty());
        QCOMPARE(hole("/api/leitung/besetzung?sprache=en")["turniere"].toArray()[0].toObject()["rollen"].toArray()[0]
                     .toObject()["aufgabe"].toString(), QString("Tournament Director"));
        QCOMPARE(hole("/api/info")["sprache"].toString(), QString("de"));
        QCOMPARE(hole("/api/leitung/turnier/3")["runden"].toArray()[0].toObject()["name"].toString(), QString("Vorrunde"));
    }

    void abgeschlossenesTurnier()
    {
        const Veranstaltung v = veranstaltung("2026-12-20");
        const Turnier &t = turnierMit(v, 4);
        const QJsonObject e = leitungTeil(v, t, QStringLiteral("ergebnis"), -1);
        QVERIFY(e["abgeschlossen"].toBool());
        QCOMPARE(e["zeilen"].toArray().size(), 3);
        QCOMPARE(e["zeilen"].toArray()[0].toObject()["platz"].toString(), QString("1."));
        const QJsonObject vor = leitungTeil(v, t, QStringLiteral("vorstellung"), -1);
        QCOMPARE(vor["grundlage"].toString(), QString("Endrunde"));
        QVERIFY(leitungTurnier(v, t)["reiter"].toObject()["ergebnis"].toObject()["daten"].toBool());
    }

    // R2-MT-4: Aufruffolge wie auf der Siegerehrungsliste, und die Warnung nennt, ob das Ergebnis steht.
    void siegerehrungsfolge()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        const QJsonObject fertig = leitungTeil(v, turnierMit(v, 4), QStringLiteral("ergebnis"), -1);
        const QJsonArray zeilen = fertig["zeilen"].toArray(), folge = fertig["siegerehrung"].toArray();
        QCOMPARE(folge.size(), 3);
        QCOMPARE(folge[0].toInt(), zeilen[2].toObject()["startnummer"].toInt());
        QCOMPARE(folge[2].toInt(), zeilen[0].toObject()["startnummer"].toInt());
        v.turniere[2].ablauf.schritt = Ablaufschritt::Wertung;
        const QJsonObject offen = leitungTeil(v, v.turniere[2], QStringLiteral("ergebnis"), -1);
        QVERIFY(!offen["steht"].toBool());
        QVERIFY(!offen.contains("siegerehrung"));
    }

    // R2-MT-6: Die Tanzfolge steht bei Vorstellung und Auslosung.
    void tanzfolgeDerRunde()
    {
        const Veranstaltung v = veranstaltung("2026-12-20");
        const Turnier &t = turnierMit(v, 2);
        for (const char *teil : {"vorstellung", "auslosung"})
            QCOMPARE(leitungTeil(v, t, QString::fromLatin1(teil), 0)["tanzfolge"].toArray(), (QJsonArray{"Langsamer Walzer", "Quickstep"}));
    }

    // R4-MT-5: Auf Englisch stehen auch die Tänze der Runde englisch da.
    void tanzfolgeEnglisch()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        const Turnier &t = turnierMit(v, 2);
        for (const char *teil : {"vorstellung", "auslosung"})
            QCOMPARE(englischeAntwort(leitungTeil(v, t, QString::fromLatin1(teil), 0))["tanzfolge"].toArray(), (QJsonArray{"Waltz", "Quickstep"}));
    }

    // R2-MT-7: LTV der Paare und Wertungsrichter auf dem Tablet.
    void landAufDemTablet()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        for (Starter &s : v.starter)
            s.verein.ltv = "HATV";
        v.wertungsrichter[0].verein.ltv = "TNW";
        const Turnier &t = turnierMit(v, 2);
        QCOMPARE(leitungTeil(v, t, QStringLiteral("vorstellung"), 0)["zeilen"].toArray()[0].toObject()["land"].toString(), QString("HATV"));
        const QJsonObject b = leitungBesetzung(v)["turniere"].toArray()[0].toObject();
        QCOMPARE(b["wertungsgericht"].toArray()[0].toObject()["land"].toString(), QString("TNW"));
    }

    // R4-MT-2: Land auch bei Ergebnis, Siegerehrung, Zwischenstand, Starterliste und Stichrunde, nicht nur bei der Vorstellung.
    void landInAllenListen()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        for (Starter &s : v.starter) {
            s.verein.ltv = "HATV";
            s.verein.nation = "GER";
        }
        Stichrunde st;
        st.zweck = Stichrundenzweck::Meisterschaft;
        st.nachRunde = 0;
        st.startnummern = {204, 205};
        v.turniere[1].stichrunden = {st};
        const auto pruefe = [&](const QString &erwartet) {
            const auto land = [&](int turnier, const char *teil, const char *liste) {
                return leitungTeil(v, turnierMit(v, turnier), QString::fromLatin1(teil), 0)[QLatin1String(liste)].toArray()[0].toObject()["land"].toString();
            };
            QCOMPARE(land(4, "ergebnis", "zeilen"), erwartet);
            QCOMPARE(land(3, "zwischenstand", "qualifiziert"), erwartet);
            QCOMPARE(land(3, "zwischenstand", "ausgeschieden"), erwartet);
            QCOMPARE(land(3, "starter", "zeilen"), erwartet);
            const QJsonArray s = leitungTeil(v, turnierMit(v, 2), QStringLiteral("vorstellung"), 0)["stichrunden"].toArray();
            QCOMPARE(s[0].toObject()["zeilen"].toArray()[0].toObject()["land"].toString(), erwartet);
        };
        pruefe("HATV"); // DTV: nur der Landesverband, solange alle aus einem Land kommen
        for (Turnier &t : v.turniere)
            t.turnierform = "WDSF Open";
        pruefe("GER"); // WDSF: die Nation
    }

    // MT3-3: Gericht des führenden Turniers, Ausgefallene gekennzeichnet.
    void gerichtNachTauschUndAusfall()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Wertungsrichter w;
        w.id = 4;
        w.kennung = "F";
        w.name = "Ersatz";
        v.wertungsrichter.push_back(w);
        Turnier &fuehrend = v.turniere[3], &partner = v.turniere[0];
        fuehrend.kombination.mitTurnierIds = {partner.id};
        fuehrend.wertungsrichterIds = {1, 4, 3};
        fuehrend.ablauf.ajsAusgefallen = {3};
        const QJsonArray g = leitungBesetzung(v)["turniere"].toArray()[0].toObject()["wertungsgericht"].toArray();
        QCOMPARE(g[1].toObject()["kennung"].toString(), QString("F"));
        QVERIFY(g[2].toObject()["ausgefallen"].toBool());
    }

    // R2-MT-10: Wer mitten in der Runde ausfällt, ist in den späteren Tänzen gekennzeichnet.
    void ausfallMittenInDerRunde()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[1];
        t.runden[0].ausfaelle.push_back({202, 1});
        const QJsonArray taenze = leitungTeil(v, t, QStringLiteral("auslosung"), 0)["taenze"].toArray();
        QVERIFY(!taenze[0].toObject().contains("ausgefallen"));
        QCOMPARE(taenze[1].toObject()["ausgefallen"].toArray()[0].toInt(), 202);
    }

    // Gruppen behalten ihre Nummer, auch wenn niemand mehr übrig ist; eine Startfolge rückt auf.
    void auslosungOhneAusgefallene()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[1];
        Runde &r = t.runden[0];
        for (int nr : {201, 202, 203, 204})
            r.ausfaelle.push_back({nr, 0, Ausfallart::NichtAngetreten, false, "", {}});
        const auto gruppen = [&](int tanz) { return leitungTeil(v, t, QStringLiteral("auslosung"), 0)["taenze"].toArray()[tanz].toObject()["gruppen"].toArray(); };
        QCOMPARE(gruppen(0), (QJsonArray{QJsonArray(), QJsonArray{205, 206, 207, 208}}));
        QCOMPARE(gruppen(1), (QJsonArray{QJsonArray{205, 207}, QJsonArray{206, 208}}));
        r.auslosung.gruppen = {{{208}, {201}, {207}, {202}, {206}, {203}, {205}, {204}}};
        r.auslosung.jeTanz = false;
        QCOMPARE(gruppen(0), (QJsonArray{QJsonArray{208}, QJsonArray{207}, QJsonArray{206}, QJsonArray{205}}));
    }

    // Alle Kreuze da, Folgerunde noch nicht angelegt: Kreuzsummen, die meisten zuerst, dann nach Nummer.
    void schnittNochOffen()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[2];
        t.runden.resize(1);
        for (auto &tanz : t.runden[0].wertungen)
            std::reverse(tanz.begin(), tanz.end()); // jetzt liegen 306 bis 308 vorn
        t.ablauf.runde = 0;
        const QJsonObject o = leitungTeil(v, t, QStringLiteral("zwischenstand"), 0);
        QCOMPARE(o["hinweis"].toString(), QString("Schnitt noch nicht entschieden"));
        QVERIFY(!o["entschieden"].toBool() && !o.contains("qualifiziert"));
        QJsonArray folge, kreuze;
        for (const QJsonValue &z : o["kreuzsummen"].toArray()) {
            folge.append(z["startnummer"]);
            kreuze.append(z["kreuze"]);
        }
        QCOMPARE(folge, (QJsonArray{306, 307, 308, 301, 302, 303, 304, 305}));
        QCOMPARE(kreuze, (QJsonArray{6, 6, 6, 0, 0, 0, 0, 0}));
    }

    // Zählen die Kreuze früherer Runden mit, steht bei allen die Zusammensetzung, auch bei den Ausgeschiedenen.
    void kreuzeAusMehrerenRunden()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[2];
        Runde zweite = t.runden[0];
        zweite.art = Rundenart::Zwischenrunde;
        zweite.kreuzeAusRunden = {0};
        t.runden.insert(t.runden.begin() + 1, zweite);
        const QJsonObject o = leitungTeil(v, t, QStringLiteral("zwischenstand"), 1);
        QCOMPARE(o["kreuzeAusRunden"].toInt(), 2);
        QCOMPARE(o["qualifiziert"].toArray()[0].toObject()["kreuze"].toString(), QString("12 (6 + 6)"));
        QCOMPARE(o["ausgeschieden"].toArray()[0].toObject()["kreuze"].toString(), QString("0 (0 + 0)"));
    }

    // Die Übrigen tanzen eine eigene Platzierungsrunde: Sie stehen dort, nicht unter den Ausgeschiedenen.
    void zweiteRundeDerUebrigen()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[2];
        Runde klein = endrunde({306, 304, 305}, false);
        klein.phase = "kleines-finale";
        klein.feldAus = {0, Feldliste::Uebrige};
        t.runden.insert(t.runden.begin() + 1, klein);
        const QJsonObject o = leitungTeil(v, t, QStringLiteral("zwischenstand"), 0);
        const QJsonArray weitere = o["zweiteRunden"].toArray();
        QCOMPARE(weitere.size(), 1);
        QJsonArray feld;
        for (const QJsonValue &z : weitere[0]["zeilen"].toArray()) {
            feld.append(z["startnummer"]);
            QCOMPARE(z["kreuze"].toInt(-1), 0);
        }
        QCOMPARE(feld, (QJsonArray{304, 305, 306}));
        for (const QJsonValue &z : o["ausgeschieden"].toArray())
            QVERIFY(z["startnummer"].toInt() > 306);
    }

    // Nur Kreuzsummen eingegeben: keine Werte je Wertungsrichter.
    void nurKreuzsummen()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[2];
        QVERIFY(!leitungTeil(v, t, QStringLiteral("wertung"), 0)["nurSumme"].toBool());
        QCOMPARE(leitungTeil(v, t, QStringLiteral("wertung"), 0)["zeilen"].toArray()[0].toObject()["werte"].toArray(), (QJsonArray{QJsonArray{1, 1, 1}, QJsonArray{1, 1, 1}}));
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen = {5, 6, 4, 1, 0, 0, 2, 0};
        const QJsonObject o = leitungTeil(v, t, QStringLiteral("wertung"), 0);
        QVERIFY(o["nurSumme"].toBool());
        const QJsonObject erste = o["zeilen"].toArray()[0].toObject();
        QVERIFY(!erste.contains("werte"));
        QCOMPARE(erste["summe"].toInt(), 5);
    }

    // Regel 10 und 11 stehen am Paar und im Hinweis darunter.
    void skatingregelGenannt()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[3];
        Runde &r = t.runden[0];
        t.taenze = {"Langsamer Walzer", "Quickstep", "Tango"};
        // Plätze je Tanz: 401 1-1-3, 402 2-2-1, 403 3-3-2; 401 und 402 haben Summe 5, mehr erste Plätze entscheiden.
        r.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}, {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}, {{3, 3, 3}, {1, 1, 1}, {2, 2, 2}}};
        const QJsonObject o = leitungTeil(v, t, QStringLiteral("wertung"), 0);
        const QJsonObject erste = o["zeilen"].toArray()[0].toObject();
        QCOMPARE(erste["startnummer"].toInt(), 401);
        QCOMPARE(erste["summe"].toString(), QString("5"));
        QCOMPARE(erste["regel"].toInt(), 10);
        QVERIFY(o["skating"].toString().contains("Nr. 401: Regel 10"));
    }

    // Disqualifiziert: statt eines Platzes das „D“, auch in der Tabelle der Endrunde. Die übrigen behalten ihren Platz.
    void disqualifiziertInDerEndrunde()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[3];
        t.runden[0].wertungen[1] = {{3, 3, 3}, {1, 1, 1}, {2, 2, 2}}; // ab dem zweiten Tanz Letzter
        t.runden[0].ausfaelle.push_back({401, 1, Ausfallart::Disqualifikation, false, "erfunden", {}});
        QJsonObject platz;
        for (const QJsonValue &z : leitungTeil(v, t, QStringLiteral("wertung"), 0)["zeilen"].toArray())
            platz[QString::number(z["startnummer"].toInt())] = z["platz"];
        QCOMPARE(platz["402"].toString(), QString("1"));
        QCOMPARE(platz["401"].toString(), QString("D"));
    }

    // Ohne Rollen und Wertungsgericht erscheint das Turnier nicht in der Besetzung.
    void besetzungOhneLeereTurniere()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        const int vorher = static_cast<int>(leitungBesetzung(v)["turniere"].toArray().size());
        v.turniere[1].wertungsrichterIds.clear();
        v.turniere[1].runden.clear();
        QCOMPARE(leitungBesetzung(v)["turniere"].toArray().size(), vorher - 1);
    }

    // R2-MT-11: Nicht nur wie viele Zettel, sondern wessen Zettel fehlen.
    void fehlendeWertungsrichter()
    {
        const Veranstaltung v = veranstaltung("2026-12-20");
        const QJsonObject r = leitungTurnier(v, turnierMit(v, 2))["runden"].toArray()[0].toObject();
        QCOMPARE(r["fehlen"].toString(), QString("B, C"));
    }

    // R4-MT-4: Bei Kreuzsummen je Paar gibt es keinen Zettel je Wertungsrichter, also fehlt auch keiner. Bei Kreuzsummen
    // je Wertungsrichter fehlen nur die, deren Zettel offen ist.
    void fehlendeWertungsrichterBeiKreuzsummen()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[1];
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.erfassteZettel.clear();
        r.kreuzsummen.assign(r.startnummern.size(), -1);
        const auto fehlen = [&] { return leitungTurnier(v, t)["runden"].toArray()[0].toObject()["fehlen"].toString(); };
        QCOMPARE(fehlen(), QString());
        r.maske = Eingabemaske::Summenzettel;
        QCOMPARE(fehlen(), QString("A, B, C"));
        for (std::size_t i = 0; i < r.startnummern.size(); ++i) // 3 Kreuze je Tanz, zwei Tänze
            setzeZettelsumme(t, r, 2, r.startnummern[i], i < 3 ? 2 : 0);
        QCOMPARE(fehlen(), QString("A, C"));
    }

    // R2-MT-12: Zeit der Auslosung.
    void zeitDerAuslosung()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        v.turniere[1].runden[0].auslosung.zeitpunkt = "2026-12-20T14:03:00";
        QCOMPARE(leitungTeil(v, v.turniere[1], QStringLiteral("auslosung"), 0)["zeitpunkt"].toString(), QString("2026-12-20T14:03:00"));
    }

    // Gemeinsam getanzte Turniere: Das führende nennt öffentlich alle Paare, das andere nur seine eigenen; Abgemeldete fehlen.
    void oeffentlicheStarterJeTurnier()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &fuehrend = v.turniere[3], &partner = v.turniere[0];
        fuehrend.kombination.mitTurnierIds = {partner.id};
        fuehrend.meldungen[2].ursprungTurnierId = partner.id;
        fuehrend.meldungen[1].status = Meldestatus::Abgemeldet;
        for (Starter &s : v.starter)
            if (s.id == fuehrend.meldungen[0].starterId)
                s.teamname = "Team Eins";
        const QJsonArray turniere = oeffentlicheVeranstaltung(v)["turniere"].toArray();
        const QJsonArray alle = turniere[3].toObject()["starter"].toArray(), andere = turniere[0].toObject()["starter"].toArray();
        QJsonArray nummern;
        for (const QJsonValue &x : alle)
            nummern.append(x["startnummer"]);
        QCOMPARE(nummern, (QJsonArray{401, 403}));
        QCOMPARE(alle[0].toObject()["teamname"].toString(), QString("Team Eins"));
        QCOMPARE(andere.size(), 1);
        QCOMPARE(andere[0].toObject()["startnummer"].toInt(), 403);
        QVERIFY(!andere[0].toObject().contains("teamname"));
    }

    // R4-DTV-2: Vor dem Start einer Meisterschaft gibt auch die offene Schnittstelle keine Startnummer her, auch nicht über die Reihenfolge.
    void startnummernVorDemStartVerdeckt()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        const char *const namen[] = {"Zander", "Öhler", "Ohm", "Adler"}; // zu 101 bis 104
        for (int i = 0; i < 4; ++i)
            v.starter[static_cast<std::size_t>(i)].partner.nachname = namen[i];
        const auto starter = [&](int turnier) { return oeffentlicheVeranstaltung(v)["turniere"].toArray()[turnier].toObject()["starter"].toArray(); };
        QCOMPARE(starter(0)[0].toObject()["startnummer"].toInt(), 101);
        v.turniere[0].turnierform = "DM";
        QStringList folge;
        for (const QJsonValue &s : starter(0)) {
            QCOMPARE(s.toObject()["startnummer"].toInt(-1), 0);
            folge << s.toObject()["partner"].toObject()["nachname"].toString();
        }
        QCOMPARE(folge, (QStringList{"Adler", "Öhler", "Ohm", "Zander"}));
        // Gemeinsam mit einem anderen Turnier: Auch in dessen Liste stehen die Paare der Meisterschaft.
        v.turniere[4].kombination.mitTurnierIds = {1};
        for (const Meldung &m : v.turniere[0].meldungen) {
            v.turniere[4].meldungen.push_back(m);
            v.turniere[4].meldungen.back().ursprungTurnierId = 1;
        }
        v.turniere[4].runden.clear();
        v.turniere[4].ablauf = {};
        for (int i : {0, 4}) {
            QVERIFY(starter(i).size() >= 4);
            for (const QJsonValue &s : starter(i))
                QCOMPARE(s.toObject()["startnummer"].toInt(-1), 0);
        }
        // Mit der ersten Runde sind sie öffentlich.
        v.turniere[4].kombination = {};
        v.turniere[0].runden = {kreuzrunde(101, 4, false)};
        QCOMPARE(starter(0)[0].toObject()["startnummer"].toInt(), 101);
    }

    // MT3-4: Stichrunde nur um die Meisterschaft: Tablet nennt Paare und Tänze.
    void stichrundeUmDieMeisterschaft()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[1];
        Stichrunde s;
        s.zweck = Stichrundenzweck::Meisterschaft;
        s.nachRunde = 0;
        s.startnummern = {204, 205, 206};
        t.stichrunden = {s};
        for (const char *teil : {"vorstellung", "zwischenstand"}) {
            const QJsonArray a = leitungTeil(v, t, QString::fromLatin1(teil), 0)["stichrunden"].toArray();
            QCOMPARE(a.size(), 1);
            QCOMPARE(a[0].toObject()["zeilen"].toArray().size(), 3);
            QVERIFY(!a[0].toObject()["taenze"].toArray().isEmpty());
        }
    }

    // R4-MT-3: Eine Korrektur löste den Gleichstand auf; die nie getanzte Stichrunde stand auf dem Tablet weiter als offen.
    void ueberholteStichrundeWarntNicht()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        Turnier &t = v.turniere[3];
        Stichrunde s;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.platzVon = 1;
        s.platzBis = 2;
        s.freiePlaetze = 1;
        s.startnummern = {401, 402};
        s.taenze = {"A", "B"};
        s.wertungen.assign(2, std::vector<std::vector<int>>(2, std::vector<int>(3, 0)));
        t.stichrunden = {s};
        const auto richtig = t.runden[0].wertungen;
        t.runden[0].wertungen = {{{1, 2, 1}, {2, 1, 2}, {3, 3, 3}}, {{2, 1, 2}, {1, 2, 1}, {3, 3, 3}}};
        QVERIFY(leitungTeil(v, t, QStringLiteral("ergebnis"), -1)["warnung"].toString().contains(QStringLiteral("Stichrunde um Platz 1")));
        t.runden[0].wertungen = richtig;
        QCOMPARE(leitungTeil(v, t, QStringLiteral("ergebnis"), -1)["warnung"].toString(), QString());
    }

    // MT3-2: Der Rechner gibt über den Ereigniskanal ein Lebenszeichen.
    void lebenszeichen()
    {
        Webserver server;
        const quint16 port = starte(server);
        QVERIFY(port != 0);
        server.setzePulsMs(50);
        QWebSocket ws;
        QSignalSpy spy(&ws, &QWebSocket::textMessageReceived);
        ws.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(port + 1)));
        QTRY_VERIFY_WITH_TIMEOUT(!spy.isEmpty(), 3000);
        QCOMPARE(spy.first().first().toString(), QStringLiteral("{\"ereignis\":\"puls\"}"));
    }

    // Welche Anwesenheit das Tablet setzen darf, ohne HTTP.
    void anwesenheitPruefen()
    {
        Veranstaltung v = veranstaltung("2026-12-20");
        // Jedes Mal frisch: `bucheCheckin` ersetzt die Veranstaltung.
        const auto t = [&]() -> const Turnier & { return turnierMit(v, 1); };
        const int offen = t().meldungen[1].starterId; // Nr. 102, offen
        const auto pruefe = [&](int turnier, int starter, const char *vorher, const char *neu, Checkinbuchung *b = nullptr) {
            Checkinbuchung egal;
            return leitungAnwesenheit(v, turnier, starter, QString::fromLatin1(vorher), QString::fromLatin1(neu), "2026-12-20T09:00:00", b ? *b : egal);
        };
        Checkinbuchung b;
        QVERIFY(pruefe(1, offen, "offen", "anwesend", &b).empty());
        QCOMPARE(b.eintraege.size(), std::size_t(1));
        QVERIFY(bucheCheckin(v, b).empty());
        QCOMPARE(t().meldungen[1].anwesenheit, Anwesenheit::Anwesend);
        QCOMPARE(t().meldungen[1].eingechecktUm, std::string("2026-12-20T09:00:00"));
        // Doppelt getippt: gut, aber nichts zu buchen. Veralteter Stand: abgelehnt.
        Checkinbuchung leer;
        QVERIFY(pruefe(1, offen, "offen", "anwesend", &leer).empty());
        QVERIFY(leer.eintraege.empty());
        QVERIFY(!pruefe(1, offen, "offen", "fehlt").empty());
        // Zurücknehmen löscht auch den Zeitpunkt.
        QVERIFY(pruefe(1, offen, "anwesend", "offen", &b).empty());
        QVERIFY(bucheCheckin(v, b).empty());
        QVERIFY(t().meldungen[1].eingechecktUm.empty());
        // Unsinn, fremde Starter, Abgemeldete, angelegte Runde.
        QVERIFY(!pruefe(1, offen, "offen", "quatsch").empty());
        QVERIFY(!pruefe(99, offen, "offen", "anwesend").empty());
        QVERIFY(!pruefe(1, 9999, "offen", "anwesend").empty());
        QVERIFY(!pruefe(2, turnierMit(v, 2).meldungen[1].starterId, "offen", "anwesend").empty());
        v.turniere[0].meldungen[1].status = Meldestatus::Abgemeldet;
        QVERIFY(!pruefe(1, offen, "offen", "anwesend").empty());

        v.turniere[0].ablauf.zustand = Ablaufzustand::Ausgefallen;
        QCOMPARE(leitungTeil(v, t(), QStringLiteral("starter"), -1, true)["hinweis"].toString(), QString("Das Turnier fällt aus."));
        v.turniere[0].ablauf.zustand = Ablaufzustand::Unbestimmt;

        // Dasselbe Paar in einem zweiten Turnier des Tages: Hinweis, solange es dort offen ist.
        Turnier zweites = t();
        zweites.id = 77;
        v.turniere.push_back(zweites);
        const auto weitere = [&] {
            return leitungTeil(v, turnierMit(v, 1), QStringLiteral("starter"), -1, true)["zeilen"].toArray()[0].toObject()["weitere"].toArray().size();
        };
        QCOMPARE(weitere(), 0); // dort schon anwesend
        v.turniere.back().meldungen[0].anwesenheit = Anwesenheit::Offen;
        QCOMPARE(weitere(), 1);
        v.turniere.back().datum = "2026-12-21";
        QCOMPARE(weitere(), 0);
        v.turniere.pop_back();

        // Zeilen nennen den Vermerk nur, wo er sich setzen lässt.
        const QJsonObject nur = leitungTeil(v, t(), QStringLiteral("starter"), -1);
        QVERIFY(!nur["zeilen"].toArray()[0].toObject().contains("vermerk"));
        const QJsonArray setzbar = leitungTeil(v, t(), QStringLiteral("starter"), -1, true)["zeilen"].toArray();
        QCOMPARE(setzbar[0].toObject()["vermerk"].toString(), QString("anwesend"));
        QVERIFY(!setzbar[1].toObject().contains("vermerk")); // abgemeldet
        const QJsonObject begonnen = leitungTeil(v, turnierMit(v, 2), QStringLiteral("starter"), -1, true);
        QVERIFY(!begonnen["zeilen"].toArray()[0].toObject().contains("vermerk"));
        QVERIFY(!begonnen["hinweis"].toString().isEmpty());
    }

    // Über HTTP: nur gekoppelt, nur eingeschaltet, Ablehnung mit Grund.
    void anwesenheitVomTablet()
    {
        Veranstaltung v = veranstaltung(QDate::currentDate().toString(Qt::ISODate).toStdString());
        const int starter = v.turniere[0].meldungen[1].starterId;
        Webserver server;
        const quint16 port = starte(server);
        QVERIFY(port != 0);
        server.setzeVeranstaltung(v);
        server.leitung().setzeCode(kTestCode);
        int gebucht = 0;
        server.bucheCheckin = [&](const Checkinbuchung &b) {
            ++gebucht;
            const std::string grund = bucheCheckin(v, b);
            server.setzeVeranstaltung(v);
            return QString::fromStdString(grund);
        };
        const QString pfad = QStringLiteral("/api/leitung/anwesenheit");
        const auto auftrag = [&](const char *vorher, const char *neu, int turnier = 1) {
            return QJsonDocument(QJsonObject{{"turnier", turnier}, {"starter", starter}, {"vorher", vorher}, {"neu", neu}}).toJson();
        };
        QCOMPARE(anfrage(port, pfad, {}, auftrag("offen", "anwesend")).status, 401);
        QCOMPARE(anfrage(port, pfad, QStringLiteral("ERFUNDEN"), auftrag("offen", "anwesend")).status, 401);
        const Antwort k = anfrage(port, QStringLiteral("/api/kopplung/leitung"), {},
                                  QJsonDocument(QJsonObject{{"code", kTestCode}, {"geraet", "Testtablet"}}).toJson());
        const QString sitzung = QJsonDocument::fromJson(k.inhalt).object()["sitzung"].toString();

        // Vorgabe: ausgeschaltet, auch die Zeilen bieten nichts an.
        QCOMPARE(anfrage(port, pfad, sitzung, auftrag("offen", "anwesend")).status, 409);
        QVERIFY(!anfrage(port, QStringLiteral("/api/leitung/turnier/1/starter"), sitzung).inhalt.contains("vermerk"));
        QCOMPARE(gebucht, 0);

        server.setzeTabletAnwesenheit(true);
        QVERIFY(anfrage(port, QStringLiteral("/api/leitung/turnier/1/starter"), sitzung).inhalt.contains("vermerk"));
        QCOMPARE(anfrage(port, pfad, sitzung, auftrag("offen", "anwesend")).status, 200);
        QCOMPARE(v.turniere[0].meldungen[1].anwesenheit, Anwesenheit::Anwesend);
        QCOMPARE(anfrage(port, pfad, sitzung, auftrag("offen", "anwesend")).status, 200); // doppelt getippt
        QCOMPARE(gebucht, 1);
        const Antwort veraltet = anfrage(port, pfad, sitzung, auftrag("offen", "fehlt"));
        QCOMPARE(veraltet.status, 409);
        QVERIFY(!QJsonDocument::fromJson(veraltet.inhalt).object()["grund"].toString().isEmpty());
        QCOMPARE(anfrage(port, pfad, sitzung, auftrag("offen", "anwesend", 2)).status, 409);
        QCOMPARE(anfrage(port, pfad, sitzung, QByteArray("kein JSON")).status, 409);
        QCOMPARE(gebucht, 1);
        // Ein Terminal-Code berechtigt nicht.
        server.terminals().setzeCode(QStringLiteral("TERMINAL"));
        const Antwort term = anfrage(port, QStringLiteral("/api/kopplung/terminal"), {},
                                     QJsonDocument(QJsonObject{{"code", "TERMINAL"}, {"geraet", "Terminal"}}).toJson());
        QCOMPARE(term.status, 200);
        QCOMPARE(anfrage(port, pfad, QJsonDocument::fromJson(term.inhalt).object()["sitzung"].toString(), auftrag("anwesend", "offen")).status, 401);
        // Nach dem Widerruf geht nichts mehr.
        server.leitung().widerrufeAlle();
        QCOMPARE(anfrage(port, pfad, sitzung, auftrag("anwesend", "offen")).status, 401);
        QCOMPARE(gebucht, 1);
    }

    void routenGeschuetztUndOeffentlichEingeschraenkt()
    {
        const std::string heute = QDate::currentDate().toString(Qt::ISODate).toStdString();
        Webserver server;
        const quint16 port = starte(server);
        QVERIFY(port != 0);
        server.setzeVeranstaltung(veranstaltung(heute));
        server.leitung().setzeCode(kTestCode);

        // Ohne Sitzung: 401 mit leerem Rumpf auf jeder Leitungsroute.
        const QStringList routen{QStringLiteral("/api/leitung/uebersicht"), QStringLiteral("/api/leitung/besetzung"),
                                 QStringLiteral("/api/leitung/turnier/3"), QStringLiteral("/api/leitung/turnier/99"),
                                 QStringLiteral("/api/leitung/turnier/3/wertung?runde=1"),
                                 QStringLiteral("/api/leitung/turnier/3/ergebnis")};
        for (const QString &r : routen) {
            for (const QString &sitzung : {QString(), QStringLiteral("ERFUNDEN")}) {
                const Antwort a = anfrage(port, r, sitzung);
                QVERIFY2(a.status == 401, qPrintable(r));
                QVERIFY2(a.inhalt.isEmpty(), qPrintable(r));
            }
        }
        // /tablet liefert die Seite (sie zeigt ohne Sitzung nur die Code-Eingabe).
        const Antwort seite = anfrage(port, QStringLiteral("/tablet"));
        QCOMPARE(seite.status, 200);
        QVERIFY(seite.inhalt.contains("seite-tablet"));

        // Offene Veranstaltung: nichts Gesperrtes.
        const Antwort offen = anfrage(port, QStringLiteral("/api/veranstaltung"));
        QCOMPARE(offen.status, 200);
        for (const char *gesperrt : {"wertungen", "kreuzsummen", "dtvId", "VERBAND-", "verbandsId", "WR-GEHEIM",
                                     "anwesenheit", "meldungen", "funktionaere", "Toni Leitung", "ablauf", "schnitt",
                                     "wertungsrichter", "urkunden", "regelwerk"})
            QVERIFY2(!offen.inhalt.contains(gesperrt), gesperrt);
        const QJsonObject o = QJsonDocument::fromJson(offen.inhalt).object();
        QCOMPARE(o["turniere"].toArray().size(), 5);
        const QJsonObject t2 = o["turniere"].toArray()[1].toObject();
        QCOMPARE(t2["starter"].toArray().size(), 8);
        QCOMPARE(t2["starter"].toArray()[0].toObject()["club"].toObject()["name"].toString(), QString("TC Beispiel"));

        // Ergebnis offen nur nach Abschluss: Turnier 3 (Endrunde gewertet, läuft) leer, 4 vollständig.
        QVERIFY(!QJsonDocument::fromJson(anfrage(port, QStringLiteral("/api/turnier/3/ergebnis")).inhalt)
                     .object()["vollstaendig"].toBool());

        // Kopplung über HTTP.
        Antwort k = anfrage(port, QStringLiteral("/api/kopplung/leitung"), {},
                            QJsonDocument(QJsonObject{{"code", "FALSCH"}, {"geraet", "Testtablet"}}).toJson());
        QCOMPARE(k.status, 401);
        QVERIFY(!k.inhalt.contains("TESTCODE"));
        k = anfrage(port, QStringLiteral("/api/kopplung/leitung"), {},
                    QJsonDocument(QJsonObject{{"code", kTestCode}, {"geraet", "Testtablet"}}).toJson());
        QCOMPARE(k.status, 200);
        const QString sitzung = QJsonDocument::fromJson(k.inhalt).object()["sitzung"].toString();
        QVERIFY(!sitzung.isEmpty());

        const Antwort u = anfrage(port, QStringLiteral("/api/leitung/uebersicht?flaeche=abc"), sitzung);
        QCOMPARE(u.status, 200);
        QCOMPARE(u.nosniff, QByteArray("nosniff"));
        QVERIFY(u.cache.contains("no-store"));
        QCOMPARE(QJsonDocument::fromJson(u.inhalt).object()["turniere"].toArray().size(), 4);
        const Antwort w = anfrage(port, QStringLiteral("/api/leitung/turnier/3/wertung?runde=x"), sitzung);
        QCOMPARE(w.status, 200);
        QCOMPARE(QJsonDocument::fromJson(w.inhalt).object()["art"].toString(), QString("endrunde")); // laufende Runde
        QCOMPARE(anfrage(port, QStringLiteral("/api/leitung/turnier/99"), sitzung).status, 404);

        // Widerruf in der App: sofort 401.
        server.leitung().widerrufeAlle();
        QCOMPARE(anfrage(port, QStringLiteral("/api/leitung/besetzung"), sitzung).status, 401);

        // Wechsel der Veranstaltung beendet Sitzungen.
        server.leitung().setzeCode(kTestCode);
        k = anfrage(port, QStringLiteral("/api/kopplung/leitung"), {},
                    QJsonDocument(QJsonObject{{"code", kTestCode}, {"geraet", "Testtablet"}}).toJson());
        const QString zweite = QJsonDocument::fromJson(k.inhalt).object()["sitzung"].toString();
        QCOMPARE(anfrage(port, QStringLiteral("/api/leitung/besetzung"), zweite).status, 200);
        Veranstaltung andere = veranstaltung(heute);
        andere.kennung = "test-veranstaltung-2";
        server.setzeVeranstaltung(andere);
        QCOMPARE(anfrage(port, QStringLiteral("/api/leitung/besetzung"), zweite).status, 401);
        server.stoppe();
    }
};

QTEST_GUILESS_MAIN(TstLeitung)
#include "tst_leitung.moc"
