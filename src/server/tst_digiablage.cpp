// Tests der dauerhaften Digi-Ablage (R4) und des Protokolls (R17):
// Neustart-Rundgang, Veranstaltungswechsel, „Speichern unter“, Entwürfe nach
// dem Neustart (älter/neuer), Protokollkette samt Manipulation, abgerissene
// Zeile, defekte Zustandsdatei. Alle Namen sind erfunden.
#include "server/digidienst.h"

#include "kern/eingabemaske.h"
#include "kern/ablauf.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;

namespace {

Wertungsrichter wr(int id, const char *kennung, const char *name)
{
    Wertungsrichter w;
    w.id = id;
    w.kennung = kennung;
    w.name = name;
    return w;
}

Veranstaltung erfunden(const char *titel = "Testball")
{
    Veranstaltung v;
    v.titel = titel;
    v.wertungsrichter = {wr(1, "A", "Anna Probe"), wr(2, "B", "Bernd Beispiel"), wr(3, "C", "Clara Muster")};
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.taenze = {"Langsamer Walzer", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int nr = 11; nr <= 16; ++nr) {
        Starter s;
        s.id = nr;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = nr;
        m.startnummer = nr;
        t.meldungen.push_back(m);
    }
    Runde vorrunde;
    vorrunde.art = Rundenart::Vorrunde;
    vorrunde.startnummern = {11, 12, 13, 14, 15, 16};
    vorrunde.zuQualifizieren = 3;
    vorrunde.eingabe = Eingabeweg::Digital;
    t.runden = {vorrunde};
    v.turniere = {t};
    return v;
}

QJsonArray werte(std::initializer_list<std::initializer_list<int>> w)
{
    QJsonArray a;
    for (const auto &z : w) {
        QJsonArray zeile;
        for (int x : z)
            zeile.append(x);
        a.append(zeile);
    }
    return a;
}

QString sitzungVon(DigiDienst &d, int wrId, const char *geraet)
{
    return d.anmelden({{"pin", d.pin(wrId)}, {"geraet", geraet}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
}

QStringList arten(const DigiDienst &d)
{
    QStringList a;
    for (const QJsonObject &o : d.protokoll())
        a << o["art"].toString();
    return a;
}

QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void schreib(const QString &pfad, const QByteArray &inhalt)
{
    QFile f(pfad);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(inhalt);
}

} // namespace

class TestDigiAblage : public QObject {
    Q_OBJECT

private slots:
    void begleitdateien()
    {
        // begleitdatei() macht den Pfad absolut; unter Windows wird "/x" dabei
        // zu "<Laufwerk>:/x". Erwartung daher über dieselbe Auflösung bilden.
        const QString x = QFileInfo(QStringLiteral("/x/ball.json")).absolutePath();
        QCOMPARE(DigiDienst::begleitdatei("/x/Herbstball 2026.json", "digi"), x + QStringLiteral("/Herbstball 2026.digi"));
        QCOMPARE(DigiDienst::begleitdatei("/x/ball.json", "digiprotokoll"), x + QStringLiteral("/ball.digiprotokoll"));
        QVERIFY(DigiDienst::begleitdatei({}, "digi").isEmpty());
    }

    void neustartRundgang()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.json");
        qint64 uhr = 1'800'000'000'000;
        QString freigabe, sitzung1, token3;
        QString pins[4];
        {
            DigiDienst d;
            d.setzeUhr([&] { return uhr; });
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(pfad);
            QVERIFY(QFile::exists(dir.filePath("ball.digi")));
            QVERIFY(QFile::exists(dir.filePath("ball.digiprotokoll")));
#ifndef Q_OS_WIN
            QCOMPARE(QFile::permissions(dir.filePath("ball.digi")) & 0x0077, QFileDevice::Permissions());
#endif
            for (int i = 1; i <= 3; ++i)
                pins[i] = d.pin(i);
            freigabe = d.gibFrei(7, 0);
            QVERIFY(!freigabe.isEmpty());
            token3 = d.anmeldeToken(3);
            sitzung1 = sitzungVon(d, 1, "Tablet-1");
            QString bindFehler;
            QVERIFY(d.bindeGeraet(1, "Wertungsgerät 1", "Testleitung", &bindFehler));
            QVERIFY(bindFehler.isEmpty());
            QCOMPARE(d.speichereEntwurf(sitzung1, freigabe, {{"werte", werte({{1, 1, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})},
                                                             {"revision", 2}})
                         .status,
                     200);
            // Entprellt: spätestens nach ~1 s auf Platte.
            QTRY_VERIFY_WITH_TIMEOUT(lies(dir.filePath("ball.digi")).contains("\"Tablet-1\"")
                                         && QJsonDocument::fromJson(lies(dir.filePath("ball.digi")))["boegen"][0]["revision"]
                                                    .toInt()
                                                == 2,
                                     1000);
            const QString sitzung2 = sitzungVon(d, 2, "Tablet-2");
            QCOMPARE(d.sendeAb(sitzung2, freigabe, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {0, 0, 1, 1, 1, 0}})},
                                                   {"revision", 4}})
                         .status,
                     200);
            // Kein ausdrückliches Speichern: Absenden schreibt sofort, der
            // Destruktor schreibt Ausstehendes (Anmeldung/Token) hinterher.
        }
        // „Neustart“: neuer Dienst, Veranstaltung wie aus der Datei, dann Ablage.
        DigiDienst d;
        uhr += 60'000;
        d.setzeUhr([&] { return uhr; });
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(pfad);
        QVERIFY2(d.ablageFehler().isEmpty(), qPrintable(d.ablageFehler()));
        for (int i = 1; i <= 3; ++i)
            QCOMPARE(d.pin(i), pins[i]);
        QCOMPARE(d.freigaben().size(), 1);
        QCOMPARE(d.freigaben().first().id, freigabe); // Browser-Entwurf (localStorage) passt wieder
        QVERIFY(d.freigaben().first().passt);
        QVERIFY(d.gebunden(1));
        QCOMPARE(d.geraetename(1), QString("Wertungsgerät 1"));
        const DigiBogen *b1 = d.bogen(7, 0, 1);
        QVERIFY(b1 && !b1->abgesendet && b1->revision == 2 && b1->geraet == "Tablet-1");
        QCOMPARE(b1->werte, (std::vector<std::vector<int>>{{1, 1, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}}));
        const DigiBogen *b2 = d.bogen(7, 0, 2);
        QVERIFY(b2 && b2->abgesendet && b2->revision == 4);
        QCOMPARE(d.veranstaltung().turniere[0].runden[0].erfassteZettel, std::vector<int>{2});
        // Sitzung übersteht den Neustart: das Gerät arbeitet ohne neue Anmeldung weiter.
        const auto auftrag = d.auftrag(sitzung1, -1, -1);
        QCOMPARE(auftrag.status, 200);
        QCOMPARE(auftrag.inhalt["runden"][0]["bogen"]["revision"].toInt(), 2);
        // Älterer Entwurf des Geräts wird nicht zurückgespielt …
        const auto alt = d.speichereEntwurf(sitzung1, freigabe, {{"werte", werte({{0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})},
                                                                 {"revision", 1}});
        QVERIFY(alt.inhalt["veraltet"].toBool());
        QCOMPARE(d.bogen(7, 0, 1)->werte[0][0], 1);
        // … ein neuerer gewinnt über die Revision.
        const auto neu = d.speichereEntwurf(sitzung1, freigabe, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})},
                                                                 {"revision", 5}});
        QCOMPARE(neu.inhalt["revision"].toInt(), 5);
        QCOMPARE(d.bogen(7, 0, 1)->werte[0][2], 1);
        // Gedruckter QR-Code (Einmal-Token) gilt nach dem Neustart weiter.
        QCOMPARE(d.anmeldeToken(3), token3);
        QCOMPARE(d.anmelden({{"token", token3}, {"geraet", "Tablet-3"}}, QHostAddress::LocalHost).status, 200);
        QVERIFY(d.pruefeProtokoll().ok);
        QVERIFY(arten(d).contains("ablage_geladen"));
    }

    // Nach dem Rundenende geöffnet und neu abgesendet: Grund und jeder geänderte Wert stehen im Turnierbericht.
    void korrekturNachRundenendeImBericht()
    {
        Veranstaltung v = erfunden();
        DigiDienst d;
        d.setzeVeranstaltung(v);
        const QString f = d.gibFrei(7, 0);
        const QString s = sitzungVon(d, 1, "Tablet-1");
        const QJsonArray erst = werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}});
        QCOMPARE(d.sendeAb(s, f, {{"werte", erst}, {"revision", 1}}).status, 200);
        QVERIFY(d.wendeAn(v));
        Turnier &t = v.turniere[0];
        QVERIFY(t.ablauf.vermerke.empty()); // während der Runde ist es Eingabe
        t.runden[0].beendet = "2026-12-25T10:00:00";
        d.setzeVeranstaltung(v);
        QSignalSpy auf(&d, &DigiDienst::bogenEntsperrt);
        QVERIFY(d.entsperreBogen(7, 0, 1, "Nr. 13 verwechselt", "Tina Leitung"));
        QCOMPARE(auf.size(), 1);
        nimmBogenHeraus(v, 7, 0, 1, auf[0][3].toInt(), "2026-12-25T10:05:00", auf[0][4].toString().toStdString(), auf[0][5].toString().toStdString());
        const auto &l = t.ablauf.vermerke;
        QVERIFY(l.front().text.find("Nr. 13 verwechselt") != std::string::npos && l.front().text.find("Tina Leitung") != std::string::npos);
        QCOMPARE(l.size(), std::size_t(7));
        QCOMPARE(t.runden[0].wertungen[0][0][0], 0);
        QCOMPARE(d.sendeAb(s, f, {{"werte", werte({{1, 1, 0, 1, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 2}}).status, 200);
        QVERIFY(d.wendeAn(v));
        QCOMPARE(l.size(), std::size_t(3)); // Unverändertes verschwindet: Öffnung, Nr. 13 weg, Nr. 14 dazu
        d.wendeAn(v);
        QCOMPARE(l.size(), std::size_t(3));
    }

    // Eingabe nach jedem Tanz und Digi in derselben Runde: ein übernommener Tanzzettel überlebt weder Bogen noch Rücknahme.
    void bogenUndTanzzettel()
    {
        Veranstaltung v = erfunden();
        Runde &r = v.turniere[0].runden[0];
        r.maske = Eingabemaske::Tanz;
        DigiDienst d;
        d.setzeVeranstaltung(v);
        const QString f = d.gibFrei(7, 0);
        const QString s = sitzungVon(d, 1, "Tablet-1");
        QCOMPARE(d.sendeAb(s, f, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 1}}).status, 200);
        r.erfassteTanzzettel = {{1, d.bogen(7, 0, 1)->taenze[0]}, {2, d.bogen(7, 0, 1)->taenze[0]}};
        QVERIFY(d.wendeAn(v));
        QCOMPARE(r.erfassteZettel, std::vector<int>{1});
        QCOMPARE(r.erfassteTanzzettel.size(), std::size_t(1)); // nur der des anderen
        QCOMPARE(tanzzettelzustand(v.turniere[0], r, 1, 0), Zettelzustand::Fertig);
        QCOMPARE(tanzzettelzustand(v.turniere[0], r, 1, 1), Zettelzustand::Fertig);
        d.wendeAn(v); // zweimal übernommen zählt einmal
        QCOMPARE(r.erfassteZettel, std::vector<int>{1});
        r.erfassteTanzzettel.push_back({1, d.bogen(7, 0, 1)->taenze[0]});
        nimmBogenHeraus(v, 7, 0, 1, -1, "2026-12-25T10:05:00", "Test", "Tina Leitung");
        QCOMPARE(r.erfassteTanzzettel.size(), std::size_t(1));
        QCOMPARE(tanzzettelzustand(v.turniere[0], r, 1, 0), Zettelzustand::Offen); // leer heißt offen, nicht „keine Kreuze“
    }

    void protokollInhalt()
    {
        QTemporaryDir dir;
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(dir.filePath("ball.json"));
        const QString f = d.gibFrei(7, 0);
        QCOMPARE(d.anmelden({{"pin", "000000x"}, {"geraet", "Fremd"}}, QHostAddress("192.168.1.50")).status, 401);
        const QString s1 = sitzungVon(d, 1, "Tablet-1");
        d.speichereEntwurf(s1, f, {{"werte", werte({{0, 1, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})}, {"revision", 1}});
        d.speichereEntwurf(s1, f, {{"werte", werte({{1, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})}, {"revision", 2}});
        const QString s1b = d.anmelden({{"pin", d.pin(1)}, {"geraet", "Ersatz"}, {"ersetzen", true}},
                                       QHostAddress::LocalHost)
                                .inhalt["sitzung"]
                                .toString();
        const QJsonArray voll = werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}});
        QCOMPARE(d.sendeAb(s1b, f, {{"werte", voll}, {"revision", 3}}).status, 200);
        QVERIFY(!d.entsperreBogen(7, 0, 1, "  ", "Turnierleitung")); // Begründung ist Pflicht
        QVERIFY(d.entsperreBogen(7, 0, 1, "Kreuz bei Nr. 13 versehentlich", "Tina Leitung"));
        QCOMPARE(d.sendeAb(s1b, f, {{"werte", werte({{1, 1, 0, 1, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 4}}).status,
                 200);
        d.meldeUebernahme(7, 0, 1, true);
        d.sperre(7, 0);
        d.sperre(7, 0); // zweites Sperren ohne Freigabe: kein Eintrag

        const QStringList a = arten(d);
        for (const char *art : {"ablage_angelegt", "freigabe", "anmeldung_fehlgeschlagen", "anmeldung", "entwurf",
                                "verdraengt", "absendung", "entsperrt", "korrektur", "uebernahme", "sperre"})
            QVERIFY2(a.contains(art), art);
        QCOMPARE(a.count("sperre"), 1);
        const QByteArray roh = lies(dir.filePath("ball.digiprotokoll"));
        QVERIFY(!roh.contains("000000x")); // keine eingegebenen PINs
        QVERIFY(!roh.contains(d.pin(1).toUtf8()));
        for (const QJsonObject &o : d.protokoll()) {
            if (o["art"] == "entwurf" && o["revision"] == 2) {
                // Änderung je Zelle: Tanz, Startnummer, alt → neu
                const QJsonArray z = o["aenderungen"].toArray();
                QCOMPARE(z.size(), 2);
                QCOMPARE(z[0]["startnummer"].toInt(), 11);
                QCOMPARE(z[0]["neu"].toInt(), 1);
                QCOMPARE(z[1]["startnummer"].toInt(), 12);
                QCOMPARE(z[1]["alt"].toInt(), 1);
                QCOMPARE(o["gesetzt"].toInt(), 1);
            }
            if (o["art"] == "absendung") {
                QVERIFY(o["pruefsumme"].toString().startsWith("sha256:"));
                QCOMPARE(o["bogen"]["werte"].toArray(), voll);
                QCOMPARE(o["geraet"].toString(), QString("Ersatz"));
            }
            if (o["art"] == "entsperrt") {
                QCOMPARE(o["wer"].toString(), QString("Tina Leitung"));
                QCOMPARE(o["begruendung"].toString(), QString("Kreuz bei Nr. 13 versehentlich"));
            }
            QVERIFY(!o["text"].toString().isEmpty());
        }
        QVERIFY(d.pruefeProtokoll().ok);
    }

    void protokollManipulation()
    {
        QTemporaryDir dir;
        const QString prot = dir.filePath("ball.digiprotokoll");
        {
            DigiDienst d;
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(dir.filePath("ball.json"));
            const QString f = d.gibFrei(7, 0);
            const QString s = sitzungVon(d, 2, "Tablet-2");
            d.sendeAb(s, f, {{"werte", werte({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 1}});
            d.sperre(7, 0);
            QVERIFY(d.speichereAblage());
        }
        const QByteArray echt = lies(prot);
        QList<QByteArray> zeilen = echt.split('\n');
        zeilen.removeLast();
        QVERIFY(zeilen.size() >= 5);
        const QJsonObject anker = QJsonDocument::fromJson(lies(dir.filePath("ball.digi")))["protokoll"].toObject();
        QCOMPARE(anker["nr"].toInteger(), qint64(zeilen.size()));
        QVERIFY(pruefeDigiProtokoll(echt, anker["nr"].toInteger(), anker["hash"].toString()).ok);

        const auto ohne = [&](int weg) {
            QByteArray r;
            for (int i = 0; i < zeilen.size(); ++i)
                if (i != weg)
                    r += zeilen[i] + '\n';
            return r;
        };
        // Wert in einer mittleren Zeile geändert (abgesendeter Bogen).
        int absendung = -1;
        for (int i = 0; i < zeilen.size(); ++i)
            if (zeilen[i].contains("\"art\":\"absendung\""))
                absendung = i;
        QVERIFY(absendung > 0 && absendung < zeilen.size() - 1);
        QByteArray geaendert = echt;
        geaendert.replace(zeilen[absendung], QByteArray(zeilen[absendung]).replace("[1,1,1,0,0,0]", "[1,1,0,1,0,0]"));
        auto p = pruefeDigiProtokoll(geaendert);
        QVERIFY(!p.ok);
        QCOMPARE(p.fehlerZeile, absendung + 2); // die Folgezeile bemerkt es
        // Zeile entfernt.
        p = pruefeDigiProtokoll(ohne(1));
        QVERIFY(!p.ok);
        QCOMPARE(p.fehlerZeile, 2);
        // Letzte Zeile entfernt: nur mit Anker erkennbar.
        QVERIFY(pruefeDigiProtokoll(ohne(static_cast<int>(zeilen.size()) - 1)).ok);
        QVERIFY(!pruefeDigiProtokoll(ohne(static_cast<int>(zeilen.size()) - 1), anker["nr"].toInteger(), anker["hash"].toString()).ok);
        // Letzte Zeile geändert: nur mit Anker erkennbar.
        QByteArray letzte = echt;
        letzte.replace(zeilen.last(), QByteArray(zeilen.last()).replace("gesperrt", "gesperrX"));
        QVERIFY(pruefeDigiProtokoll(letzte).ok);
        QVERIFY(!pruefeDigiProtokoll(letzte, anker["nr"].toInteger(), anker["hash"].toString()).ok);

        // Beim Laden einer manipulierten Datei meldet der Dienst den Befund.
        const QByteArray digiEcht = lies(dir.filePath("ball.digi"));
        schreib(prot, geaendert);
        {
            DigiDienst d;
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(dir.filePath("ball.json"));
            QVERIFY(d.ablageFehler().contains("Protokollprüfung"));
            QVERIFY(!d.pruefeProtokoll().ok);
        }
        // Abgeschnittenes Ende: einmal beim Laden erkannt, danach bleibt der
        // Befund stehen, obwohl stimmig weitergeschrieben und der Anker erneuert wird.
        schreib(prot, ohne(static_cast<int>(zeilen.size()) - 1));
        schreib(dir.filePath("ball.digi"), digiEcht);
        for (int lauf = 0; lauf < 2; ++lauf) {
            DigiDienst d;
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(dir.filePath("ball.json"));
            d.gibFrei(7, 0);
            QVERIFY(d.speichereAblage());
            QVERIFY2(!d.pruefeProtokoll().ok, qPrintable(QString::number(lauf)));
            QVERIFY(d.pruefeProtokoll().text.contains("Beim Laden festgestellt"));
        }
        // Abgerissene letzte Zeile (Absturz beim Schreiben): abgetrennt,
        // vermerkt, die Kette bleibt prüfbar und gilt nicht als Befund.
        schreib(prot, echt + "{\"nr\":99,\"art\":\"entw");
        schreib(dir.filePath("ball.digi"), digiEcht);
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(dir.filePath("ball.json"));
        QVERIFY(arten(d).contains("protokoll_abgerissen"));
        QVERIFY2(d.pruefeProtokoll().ok, qPrintable(d.pruefeProtokoll().text));
    }

    void wechselUndSpeichernUnter()
    {
        QTemporaryDir dir;
        const QString a = dir.filePath("a.json"), b = dir.filePath("b.json"), c = dir.filePath("c.json");
        DigiDienst d;
        d.setzeVeranstaltung(erfunden("Ball A"));
        d.setzeAblage(a);
        const QString pinA = d.pin(1);
        const QString freigabeA = d.gibFrei(7, 0);
        // Veranstaltungswechsel wie in der Oberfläche: zurücksetzen, neue Veranstaltung, deren Ablage.
        d.zuruecksetzen();
        d.setzeVeranstaltung(erfunden("Ball B"));
        d.setzeAblage(b);
        QVERIFY(d.freigaben().isEmpty());
        d.zuruecksetzen();
        d.setzeVeranstaltung(erfunden("Ball A"));
        d.setzeAblage(a);
        QCOMPARE(d.pin(1), pinA);
        QCOMPARE(d.freigaben().first().id, freigabeA);
        // „Speichern unter“: ohne Zurücksetzen auf neuen Pfad, Zustand und Kette ziehen mit.
        const qint64 vorher = d.protokoll().size();
        d.setzeAblage(c);
        QVERIFY(QFile::exists(dir.filePath("c.digi")));
        QCOMPARE(d.pin(1), pinA);
        QVERIFY(d.protokoll().size() > vorher);
        QCOMPARE(d.protokoll().last()["art"].toString(), QString("ablage_umgezogen"));
        QVERIFY(pruefeDigiProtokoll(lies(dir.filePath("c.digiprotokoll"))).ok);
        // Ohne Datei: nur im Speicher, nichts auf Platte.
        d.zuruecksetzen();
        d.setzeVeranstaltung(erfunden("Ohne Datei"));
        d.gibFrei(7, 0);
        QVERIFY(d.ablagePfad().isEmpty());
        QVERIFY(!d.protokoll().isEmpty());
        // Erstes Speichern schreibt den bisher gesammelten Stand samt Protokoll –
        // auch wenn am Ziel schon (verwaiste) Begleitdateien liegen: die werden
        // beiseitegelegt, nie geladen.
        const QString pinOhne = d.pin(1);
        schreib(dir.filePath("neu.digi"), lies(dir.filePath("a.digi")));
        d.setzeAblage(dir.filePath("neu.json"), true);
        QCOMPARE(d.pin(1), pinOhne);
        QCOMPARE(d.freigaben().size(), 1);
        QVERIFY(lies(dir.filePath("neu.digiprotokoll")).contains("\"art\":\"freigabe\""));
        QCOMPARE(QDir(dir.path()).entryList({"neu.digi.ersetzt-*"}).size(), 1);
    }

    void pinFreigabeUeberstehtNeustart()
    {
        QTemporaryDir dir;
        const QString pfad = dir.filePath("ball.json");
        const int id = erfunden().turniere.front().id;
        {
            DigiDienst d;
            d.setzeVeranstaltung(erfunden());
            d.setzeAblage(pfad);
            QVERIFY(d.setzePinFreigabe(id, true, "Test"));
        }
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(pfad);
        QVERIFY(d.pinsFrei(id));
        d.zuruecksetzen();
        QVERIFY(!d.pinsFrei(id));
    }

    void defekteZustandsdatei()
    {
        QTemporaryDir dir;
        schreib(dir.filePath("ball.digi"), "{kaputt");
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        d.setzeAblage(dir.filePath("ball.json"));
        QVERIFY(d.ablageFehler().contains("nicht lesbar"));
        QVERIFY(!d.pin(1).isEmpty());
        const QStringList beiseite = QDir(dir.path()).entryList({"ball.digi.defekt-*"});
        QCOMPARE(beiseite.size(), 1);
        QCOMPARE(lies(dir.filePath(beiseite.first())), QByteArray("{kaputt"));
        QVERIFY(QJsonDocument::fromJson(lies(dir.filePath("ball.digi"))).isObject());
    }
};

QTEST_GUILESS_MAIN(TestDigiAblage)
#include "tst_digiablage.moc"
