// TAF als dritter Verband (docs/wettbewerbsarten/taf-discofox.md, Schritt 2):
// Zuordnung, Fassung je Veranstaltung, Dateiformat, Sendesperre für ESV und
// WDSF, Supervisor statt Turnierleiter und Beisitzer, Texte ohne TSO.
// Regeldatei: tests/daten/regelwerke/taf/taf-test.json. Namen ERFUNDEN.
#include "daten/speicher.h"
#include "druck/druck.h"
#include "esv/esv.h"
#include "html/htmlexport.h"
#include "kern/abschluss.h"
#include "kern/engine.h"
#include "kern/errechnetekombination.h"
#include "kern/personalplan.h"
#include "kern/stammdaten.h"
#include "kern/startbuch.h"
#include "kern/veranstaltungspruefung.h"
#include "server/leitungsdaten.h"
#include "testregelwerk.h"
#include "wdsf/wdsfimport.h"
#include "wdsf/wdsfoffizielle.h"
#include "wdsf/wdsfupload.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

const std::string kJetzt = "2027-03-06T12:00:00";

void meldeAn()
{
    QFile f(QStringLiteral(TZ_TESTDATEN "/regelwerke/taf/taf-test.json"));
    if (!f.open(QIODevice::ReadOnly))
        qFatal("taf-test.json fehlt");
    Regelwerk r;
    QString fehler;
    if (!ladeRegelwerk(f.readAll(), r, &fehler))
        qFatal("%s", qPrintable(fehler));
    r.herkunft = Regelherkunft::Eigen;
    std::string g;
    if (!registriereRegelwerk(std::move(r), &g))
        qFatal("%s", g.c_str());
}

// Ein Turnier mit fünf Paaren in der Endrunde, wie es nach dem Anlegen aussieht.
Veranstaltung veranstaltung(bool taf = true, int wr = 3)
{
    Veranstaltung v;
    v.kennung = "test";
    v.titel = "Probe";
    v.datumVon = v.datumBis = "2027-03-06";
    v.funktionaere.push_back({});
    v.funktionaere.back().id = 1;
    v.funktionaere.back().name = "Sina Leitung";
    v.funktionaere.back().verbandsId = "DE100000001";
    Turnier t = vorlageTurnier(v, &tso());
    t.turnierNummer = "4711";
    t.wdsfNummer = "63999";
    v.turniere.push_back(t);
    if (taf && !wechsleVerband(v, v.turniere[0], true))
        qFatal("Verband nicht gewechselt");
    Turnier &x = v.turniere[0];
    for (int i = 1; i <= wr; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        w.name = "Richter " + w.kennung;
        v.wertungsrichter.push_back(w);
        x.wertungsrichterIds.push_back(i);
    }
    x.rollen.turnierleiterId = 1;
    for (int i = 1; i <= 5; ++i) {
        Starter s;
        s.id = i;
        s.partner.vorname = s.partnerin.vorname = "Probe";
        s.partner.nachname = "Erste" + std::to_string(i);
        s.partnerin.nachname = "Zweite" + std::to_string(i);
        s.partner.dtvId = "DE20000000" + std::to_string(i);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        x.meldungen.push_back(m);
    }
    return v;
}

// … getanzt, gewertet und beendet.
Veranstaltung gewertet(bool taf = true)
{
    Veranstaltung v = veranstaltung(taf);
    Turnier &t = v.turniere[0];
    std::string f;
    beginneTurnier(t, kJetzt);
    if (!legeErsteRundeAn(t, false, regelnDesTurniers(v, t), &f))
        qFatal("%s", f.c_str());
    Runde &r = t.runden[0];
    for (auto &tanz : r.wertungen)
        for (std::size_t s = 0; s < tanz.size(); ++s)
            for (int &w : tanz[s])
                w = static_cast<int>(s) + 1;
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
    r.beendet = kJetzt;
    t.ablauf.schritt = Ablaufschritt::Turnierende;
    t.ablauf.ende = kJetzt;
    return v;
}

QString allerText(const Dokument &d)
{
    QString s = d.titel + u'\n' + d.regelwerk;
    for (const auto &angaben : {d.angabenLinks, d.angabenRechts})
        for (const auto &[name, wert] : angaben)
            s += u'\n' + name + u'|' + wert;
    for (const Abschnitt &x : d.abschnitte) {
        s += u'\n' + x.ueberschrift + u'\n' + x.kopfzeilen.join(u'\n') + u'\n';
        for (const auto &sp : x.spalten)
            s += sp.titel + u'|';
        for (const Zeile &z : x.zeilen)
            s += u'\n' + z.zellen.join(u'|');
        s += u'\n' + x.hinweise.join(u'\n') + u'\n' + x.unterschriften.join(u'\n');
    }
    return s;
}

QString druckText(const Veranstaltung &v, Liste l, DruckSprache sprache = DruckSprache::Deutsch)
{
    Druckauftrag a;
    a.liste = l;
    a.turnierIndex = 0;
    a.rundenIndex = 0;
    a.sprache = sprache;
    return allerText(erzeuge(v, a));
}

const QRegularExpression &fremd()
{
    static const QRegularExpression x(QStringLiteral("TSO|\\bESV\\b|\\bDTV\\b|\\bMIN\\b|Turnierleiter(?!lizenz)|Beisitzer|Tournament Director|Assessor|4711|63999|DE\\d{6}"));
    return x;
}

} // namespace

class TstTaf : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { meldeAn(); }

    void zuordnung()
    {
        for (const Verband v : kVerbaende) {
            Verband x = Verband::DTV;
            QVERIFY(verbandAusKennung(verbandKennung(v), x));
            QCOMPARE(x, v);
        }
        Turnier t;
        QCOMPARE(verbandDesTurniers(t), Verband::DTV);
        t.zulassung = "WDSF";
        QCOMPARE(verbandDesTurniers(t), Verband::WDSF);
        t.verband = "TAF"; // geht der Zulassung vor
        QCOMPARE(verbandDesTurniers(t), Verband::TAF);
        QVERIFY(!meldetAnEsv(t) && !beisitzerVorgesehen(t));
        QCOMPARE(leiterbezeichnung(t), std::string("Supervisor"));
        QCOMPARE(regelwerkDatei(Verband::TAF, "2027"), std::string("taf-2027.json"));
        QCOMPARE(regelwerkDatei(Verband::DTV, "2027"), std::string("dtv-tso-2027.json"));
        QCOMPARE(regelwerkDatei(Verband::WDSF, "2027"), std::string("wdsf-2027.json"));
    }

    void wechseln()
    {
        Veranstaltung v;
        v.datumVon = "2027-03-06";
        v.turniere.push_back(vorlageTurnier(v, &tso()));
        Turnier &t = v.turniere[0];
        t.rollen.beisitzerIds = {1};
        QVERIFY(wechsleVerband(v, t, true));
        QCOMPARE(v.regelwerk.taf, std::string("2027-test"));
        QCOMPARE(t.wettbewerbsart, std::string("Discofox"));
        QCOMPARE(t.startgruppe, std::string("Junioren"));
        QCOMPARE(t.startklasse, std::string("C"));
        QCOMPARE(t.turnierform, std::string("DM"));
        QCOMPARE(t.taenze, (std::vector<std::string>{"Slow", "Quick"}));
        QVERIFY(t.rollen.beisitzerIds.empty());
        QCOMPARE(regelnDesTurniers(v, t).verband, std::string("TAF"));
        QVERIFY(wechsleVerband(v, t, false));
        QCOMPARE(verbandDesTurniers(t), Verband::DTV);
        QCOMPARE(t.wettbewerbsart, std::string("Einzel"));
        QCOMPARE(regelnDesTurniers(v, t).verband, std::string("DTV"));
        // Gesperrt mit Runden und bei Turnieren aus der ESV.
        t.ausEsv = true;
        QVERIFY(!wechsleVerband(v, t, true) && t.verband.empty());
        t.ausEsv = false;
        t.runden.emplace_back();
        QVERIFY(!wechsleVerband(v, t, true) && t.verband.empty());
        t.runden.clear();
        // Auch als Partner einer Kombination, die am anderen Turnier steht.
        Turnier f = t;
        f.id = 99;
        f.kombination.mitTurnierIds = {t.id};
        v.turniere.push_back(f);
        for (Turnier &x : v.turniere)
            QVERIFY(!wechsleVerband(v, x, true) && x.verband.empty());
    }

    // Ein neues Turnier folgt nur einer reinen TAF-Veranstaltung.
    void neuesTurnier()
    {
        for (const bool taf : {true, false}) {
            Veranstaltung v = veranstaltung(taf);
            v.turniere.push_back(vorlageTurnier(v, &tso()));
            uebernimmVerband(v, v.turniere.back());
            QCOMPARE(verbandDesTurniers(v.turniere.back()), taf ? Verband::TAF : Verband::DTV);
        }
        Veranstaltung v;
        v.turniere.push_back(vorlageTurnier(v, &tso()));
        uebernimmVerband(v, v.turniere.back());
        QCOMPARE(verbandDesTurniers(v.turniere.back()), Verband::DTV);
    }

    // Mehrplatz: Ein Turnierteil trägt den Verband auch ohne den Kopf der Datei (app/netzbetrieb.cpp, turnierAus).
    void turnierteilImNetz()
    {
        const Veranstaltung v = gewertet();
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(QJsonObject{{"format", kFormatVersion}, {"turniere", QJsonArray{turnierNachJson(v.turniere[0])}}}, w, &fehler), qPrintable(fehler));
        QCOMPARE(verbandDesTurniers(w.turniere[0]), Verband::TAF);
        // Kennt der Hauptrechner noch keine Fassung, gilt die geladene.
        w.regelwerk = {};
        QVERIFY(!regelnDesTurniers(w, w.turniere[0]).fehlt);
    }

    // Dateien ohne TAF-Turnier bleiben, wie sie waren; mit einem gilt Format 5.
    void dateiformat()
    {
        const QJsonObject ohne = nachJson(gewertet(false));
        QCOMPARE(ohne["format"].toInt(), kFormatVersion);
        QVERIFY(!QJsonDocument(ohne).toJson().contains("\"taf"));
        QVERIFY(!ohne["turniere"].toArray()[0].toObject().contains(QStringLiteral("verband")));

        const Veranstaltung v = gewertet();
        const QJsonObject j = nachJson(v);
        QCOMPARE(j["format"].toInt(), kFormatTaf);
        QCOMPARE(j["regelwerk"].toObject()["taf"].toString(), QStringLiteral("2027-test"));
        Veranstaltung w;
        QString fehler;
        QVERIFY2(ausJson(j, w, &fehler), qPrintable(fehler));
        QCOMPARE(verbandDesTurniers(w.turniere[0]), Verband::TAF);
        QCOMPARE(regelnDesTurniers(w, w.turniere[0]).anzeigename, std::string("Test TAF 2027"));
        QVERIFY(!w.regelwerk.tafInhalt.empty() && !w.regelwerk.tafPruefsumme.empty());
        QCOMPARE(nachJson(w), j);
        // Ein unbekannter Verband würde sonst als DTV-Turnier laufen und gemeldet.
        QJsonObject k = j;
        QJsonArray l = k["turniere"].toArray();
        QJsonObject t = l[0].toObject();
        t["verband"] = QStringLiteral("XYZ");
        l[0] = t;
        k["turniere"] = l;
        Veranstaltung x;
        QVERIFY(!ausJson(k, x, &fehler));
        QVERIFY2(fehler.contains(QStringLiteral("turniere[0].verband")) && fehler.contains(QStringLiteral("XYZ")), qPrintable(fehler));
    }

    // Fehlt die Regeldatei, wird gesperrt statt nach der TSO gerechnet.
    void ohneRegelwerk()
    {
        Veranstaltung v = veranstaltung();
        v.regelwerk.taf = "2099-fehlt";
        const Regelwerk &r = regelnDesTurniers(v, v.turniere[0]);
        QVERIFY(r.fehlt);
        QCOMPARE(r.verband, std::string("TAF"));
        QVERIFY(!regelwerkFehlt(v, v.turniere[0]).empty());
        QVERIFY(QString::fromStdString(regelwerkVermerk(v, v.turniere[0])).contains(QStringLiteral("nicht geladen")));
    }

    // --- Sendesperre --------------------------------------------------------
    void esvBekommtNichts()
    {
        const auto gesperrt = [](const esv::Ergebnisdatei &d) {
            return d.daten.isEmpty() && !d.turnierId && d.mediaType.isEmpty() && d.dokument.isNull() && !d.fehlerfrei();
        };
        const Veranstaltung v = gewertet();
        QVERIFY(gesperrt(esv::erzeugeErgebnis(v, 0)));
        QVERIFY(gesperrt(esv::erzeugeErgebnis(v, 0, {})));
        QVERIFY(!esv::pruefeErgebnis(v, 0).isEmpty());
        QVERIFY(!esv::uploadSperre(v.turniere[0], false).isEmpty());
        QVERIFY(!esv::uploadSperre(v.turniere[0], true).isEmpty());
        // Gegenprobe: dasselbe Turnier beim DTV gibt Daten.
        const esv::Ergebnisdatei dtv = esv::erzeugeErgebnis(gewertet(false), 0);
        QVERIFY(!dtv.daten.isEmpty());
        QCOMPARE(dtv.turnierId, std::optional<int>(4711));

        Veranstaltung aus = veranstaltung();
        aus.turniere[0].ablauf.zustand = Ablaufzustand::Ausgefallen;
        aus.turniere[0].ausEsv = true; // auch dann nicht
        QVERIFY(gesperrt(esv::erzeugeAusfallmeldung(aus, 0)));
        QVERIFY(ungemeldeteAusfaelle(aus).empty());
        aus.turniere[0].verband.clear();
        QVERIFY(!esv::erzeugeAusfallmeldung(aus, 0).daten.isEmpty());
        QCOMPARE(ungemeldeteAusfaelle(aus), std::vector<int>{0});
        aus.turniere[0].turnierform = "WDSF Open"; // aus der ESV, wie bisher in der Sammelmeldung
        QCOMPARE(ungemeldeteAusfaelle(aus), std::vector<int>{0});
    }

    // Kombiniert mit einem DTV-Turnier: Beide bleiben hier, sonst ginge das Feld des anderen mit hinaus.
    void esvBekommtNichtsAusKombination()
    {
        for (const bool fuehrend : {true, false}) {
            Veranstaltung v = gewertet(fuehrend);
            Turnier zweites = v.turniere[0];
            zweites.id = 2;
            zweites.runden.clear();
            zweites.verband = fuehrend ? "" : "TAF";
            v.turniere.push_back(zweites);
            v.turniere[0].kombination.mitTurnierIds = {2}; // das erste führt: Es trägt die Runden
            v.turniere[1].kombination.mitTurnierIds = {v.turniere[0].id};
            for (int i = 0; i < 2; ++i) {
                QVERIFY2(esv::erzeugeErgebnis(v, i).daten.isEmpty(), qPrintable(QStringLiteral("führend TAF: %1, Turnier %2").arg(fuehrend).arg(i)));
                QVERIFY(esv::erzeugeAusfallmeldung(v, i).daten.isEmpty());
            }
        }
    }

    void wdsfBekommtNichts()
    {
        Veranstaltung v = gewertet();
        Turnier &t = v.turniere[0];
        t.wdsfZuordnung.wettbewerb = 63999;
        t.zulassung = "WDSF Open";
        QCOMPARE(wdsfWettbewerbsnummer(t), 0);
        const WdsfUploadplan p = planeWdsfUpload(v, t);
        QVERIFY(!p.moeglich() && p.teilnehmer.isEmpty() && p.hindernisse.join(u' ').contains(QStringLiteral("TAF")));
        const WdsfOffiziellenplan o = planeWdsfOffizielle(v, t, {}, {}, QDate(2027, 3, 6));
        QVERIFY(o.schritte.isEmpty() && o.wettbewerb == 0 && o.hindernisse.join(u' ').contains(QStringLiteral("TAF")));
        t.verband.clear();
        QCOMPARE(wdsfWettbewerbsnummer(t), 63999);
    }

    // --- Ablauf -------------------------------------------------------------
    void starthindernisse()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.turnierform = "RT";
        Ablaufkontext k;
        k.wettbewerbsart = regelnDesTurniers(v, t).wettbewerbsart("Discofox");
        k.sollWertungsrichter = k.wettbewerbsart->sollWertungsrichter(t.turnierform);
        QCOMPARE(k.sollWertungsrichter, 3);
        QString h = QString::fromStdString(weiterHindernis(v, t, k).stand);
        QVERIFY2(h.contains(QStringLiteral("Supervisor")), qPrintable(h));
        t.rollen.turnierleiterId = 0;
        h = QString::fromStdString(weiterHindernis(v, t, k).text);
        QVERIFY2(h.contains(QStringLiteral("Kein Supervisor benannt.")), qPrintable(h));
        t.rollen.turnierleiterId = 1;

        // Zahl der Wertungsrichter: Hinweis, keine Sperre und keine Genehmigung nach der TSO.
        t.turnierform = "DM";
        k.sollWertungsrichter = 7;
        QVERIFY(weiterHindernis(v, t, k).text.empty());
        const auto text = [&] {
            QStringList l;
            for (const Starthinweis &p : starthinweise(v, t, k)) {
                l << QString::fromStdString(p.text);
                if (p.schwere == Pruefhinweis::Schwere::Fehler)
                    l << QStringLiteral("FEHLER");
            }
            return l.join(u'\n');
        };
        QVERIFY2(text().contains(QStringLiteral("vorgesehen sind 7")) && !text().contains(QStringLiteral("FEHLER")) && !text().contains(QStringLiteral("TSO"))
                     && !text().contains(QStringLiteral("Beisitzer")), qPrintable(text()));
        Wertungsrichter w;
        w.id = 4;
        w.kennung = "D";
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(4);
        QVERIFY(weiterHindernis(v, t, k).text.empty());
        QVERIFY2(text().contains(QStringLiteral("Gerade Zahl")) && !text().contains(QStringLiteral("FEHLER")), qPrintable(text()));
        t.wertungsrichterIds = {1, 2};
        QVERIFY(!weiterHindernis(v, t, k).text.empty()); // unter drei geht Skating nicht
    }

    void abschlussliste()
    {
        const Veranstaltung v = gewertet();
        Turnier t = v.turniere[0];
        QStringList l;
        for (const Abschlusspunkt &p : offeneAbschlusspunkte(abschlusslageImTurnier(v, t, {})))
            l << QString::fromStdString(p.text);
        for (const std::string &s : erledigteAbschlusspunkte(abschlusslageImTurnier(v, t, {})))
            l << QString::fromStdString(s);
        const QString s = l.join(u'\n');
        QVERIFY2(!fremd().match(s).hasMatch(), qPrintable(s));
        QVERIFY2(s.contains(QStringLiteral("Supervisor benannt")) && !s.contains(QStringLiteral("Einsendung")), qPrintable(s));
        t.rollen.turnierleiterId = 0;
        QVERIFY(QString::fromStdString(offeneAbschlusspunkte(abschlusslageImTurnier(v, t, {})).front().text).contains(QStringLiteral("Supervisor nicht benannt")));
    }

    void personalplanUndPruefung()
    {
        const Veranstaltung v = veranstaltung();
        QVERIFY(!Personalplan(v).besetzung(v.turniere[0]).ohneLeitung); // Supervisor genügt
        const auto pruefung = pruefeVeranstaltung(v);
        QStringList l;
        for (const auto &b : pruefung.befunde)
            l << QString::fromStdString(b.text);
        QVERIFY2(!l.join(u'\n').contains(QStringLiteral("Beisitzer")) && !l.join(u'\n').contains(QStringLiteral("TSO")), qPrintable(l.join(u'\n')));
        QVERIFY(!hatStartbuchbezug(v, v.turniere[0]));
    }

    // --- Texte --------------------------------------------------------------
    void saetzeOhneTso()
    {
        const std::vector<std::pair<std::string, std::string>> soll{
            {"Endrunde mit sechs Paaren (TSO F I 6.7.3, 6.5.4.4)", "Endrunde mit sechs Paaren"},
            {"ist Entscheidung des Turnierleiters (D 4.5.1) mit Begründung", "ist Entscheidung des Supervisors mit Begründung"},
            {"wie abgegeben gewertet, TSO F I 6.7.3).", "wie abgegeben gewertet, TSO F I 6.7.3)."},
            {"(wird wie abgegeben gewertet, TSO F I 6.7.3).", "(wird wie abgegeben gewertet)."},
            {"Platz %1 (TSO %2)", "Platz %1 (TSO %2)"}, // Platzhalter bleiben
            {"Nach TSO: weiter mit der Endrunde.", "Weiter mit der Endrunde."},
            {"Die TSO regelt diesen Fall nicht ausdrücklich: der Turnierleiter entscheidet mit Begründung.",
             "Das Regelwerk regelt diesen Fall nicht ausdrücklich: der Supervisor entscheidet mit Begründung."},
            {"Unterlagen von Turnierleiter und Beisitzer unterschrieben", "Unterlagen vom Supervisor unterschrieben"},
            {"Turnierleiterlizenz", "Turnierleiterlizenz"},
            {"setzt der Turnierleiter ein ().", "setzt der Supervisor ein."},
            {"Platz (3 Paare)", "Platz (3 Paare)"}};
        for (const auto &[aus, ein] : soll)
            QCOMPARE(ohneTso(aus), ein);
        // Nur beim TAF; „Paar“ bleibt „Paar“, auch englisch.
        const Veranstaltung v = veranstaltung(), dtv = veranstaltung(false);
        const auto b = [](const Veranstaltung &x) { return starterbezeichnung(x.turniere[0], regelnDesTurniers(x, x.turniere[0])); };
        QVERIFY(b(v).taf && !b(v).eigeneWoerter() && !b(v).standard());
        QCOMPARE(mitStarterbezeichnung("Das Paar (TSO D 1)", b(v), false), std::string("Das Paar"));
        QCOMPARE(mitStarterbezeichnung("8 couples", b(v), true), std::string("8 couples"));
        QCOMPARE(mitStarterbezeichnung("Das Paar (TSO D 1)", b(dtv), false), std::string("Das Paar (TSO D 1)"));
    }

    // Kein Ausdruck und keine Webseite eines TAF-Turniers spricht von TSO, ESV, Turnierleiter oder Beisitzer.
    void ausgabenOhneFremdeVerbaende()
    {
        Veranstaltung v = gewertet();
        v.turniere[0].ablauf.papierhaft = true;
        QStringList funde;
        for (const DruckSprache s : {DruckSprache::Deutsch, DruckSprache::Englisch})
            for (int l = 0; l <= static_cast<int>(Liste::Vorstellungsliste); ++l) {
                const Liste liste = static_cast<Liste>(l);
                if (!listenDerEbene(Ebene::Turnier).contains(liste) && !listenDerEbene(Ebene::Runde).contains(liste))
                    continue; // Listen der Veranstaltung gelten für alle Verbände
                const QString x = druckText(v, liste, s);
                if (const auto m = fremd().match(x); m.hasMatch())
                    funde << QStringLiteral("Liste %1 (%2): …%3…").arg(l).arg(static_cast<int>(s)).arg(x.mid(std::max<qsizetype>(0, m.capturedStart() - 40), 100));
            }
        QVERIFY2(funde.isEmpty(), qPrintable(funde.join(u'\n')));
        const QString bericht = druckText(v, Liste::Turnierbericht);
        QVERIFY2(bericht.contains(QStringLiteral("Supervisor|Sina Leitung")) && bericht.contains(QStringLiteral("Regeldatei Test TAF 2027")), qPrintable(bericht));
        QVERIFY(!bericht.contains(QStringLiteral("nach TAF"), Qt::CaseInsensitive)); // I.1: nur genehmigte Turniere nennen sich so
        QVERIFY(druckText(v, Liste::Turnierbericht, DruckSprache::Englisch).contains(QStringLiteral("evaluated with rules file Test TAF 2027")));

        for (const HtmlSprache s : {HtmlSprache::Deutsch, HtmlSprache::Englisch}) {
            QTemporaryDir o;
            HtmlExportOptionen e;
            e.sprache = s;
            QVERIFY(exportiereHtml(v, o.path(), e).ok);
            QString alles;
            for (const QFileInfo &i : QDir(o.path()).entryInfoList({QStringLiteral("*.html")}, QDir::Files)) {
                QFile d(i.filePath());
                QVERIFY(d.open(QIODevice::ReadOnly));
                alles += QString::fromUtf8(d.readAll());
            }
            QVERIFY(alles.contains(QStringLiteral("Supervisor")));
            const auto m = fremd().match(alles);
            QVERIFY2(!m.hasMatch(), qPrintable(alles.mid(std::max<qsizetype>(0, m.capturedStart() - 60), 140)));
        }
    }

    // „nicht WDSF“ hieß bisher „DTV“. Seit dem dritten Verband muss jede Stelle sagen, wen
    // sie meint; Wächter reiner WDSF-Funktionen tragen den Vermerk „// nur WDSF“.
    void keineFrageNachNichtWdsf()
    {
        const QRegularExpression verboten(QStringLiteral("!=\\s*(tz::)?Verband::WDSF|!=\\s*\"WDSF\"|verband\\s*==\\s*Verband::DTV\\s*\\?[^:]*:\\s*[^;]*wdsf"));
        QStringList funde;
        QDirIterator it(QStringLiteral(TZ_QUELLEN), {QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files, QDirIterator::Subdirectories);
        int dateien = 0;
        while (it.hasNext()) {
            QFile f(it.next());
            if (it.fileName().startsWith(QLatin1String("tst_")))
                continue;
            QVERIFY(f.open(QIODevice::ReadOnly));
            ++dateien;
            int nr = 0;
            for (const QByteArray &zeile : f.readAll().split('\n')) {
                ++nr;
                const QString z = QString::fromUtf8(zeile);
                if (verboten.match(z).hasMatch() && !z.contains(QLatin1String("// nur WDSF")))
                    funde << QStringLiteral("%1:%2: %3").arg(it.fileName()).arg(nr).arg(z.trimmed());
            }
        }
        QVERIFY(dateien > 300);
        QVERIFY2(funde.isEmpty(), qPrintable(funde.join(u'\n')));
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen"); // Schriftmaße der Ausdrucke
    QGuiApplication app(argc, argv);
    TstTaf t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_taf.moc"
