// Doppelstart nach TSO F I 5.3 / Anhang 6 (src/kern/doppelstart.*, Paket 1,
// 2026-12-21): Startmatrix je Zeile, E-Klasse, Sen I → Hauptgruppe (strittig,
// Hinweis), Klassenabweichung (F I 7.1.12), ohne Startbuch, ohne Regelblock,
// Hinweisliste, Ist-Einstufung im ESV-Export. Personen und Turniere ERFUNDEN.
#include "testregelwerk.h"
#include "esv/esv.h"
#include "kern/ablauf.h"
#include "kern/checkin.h"
#include "kern/doppelstart.h"
#include "kern/equality.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

using namespace tz;

namespace {

Startbuchstand buch(const std::string &gruppe, const std::string &klasse, const std::string &art = "Standard")
{
    Startbuchstand b;
    b.turnierart = art;
    b.startgruppe = gruppe;
    b.startklasse = klasse;
    b.quelle = "Testdaten";
    return b;
}

Turnier turnier(int id, const std::string &gruppe, const std::string &klasse, const std::string &form = "OT")
{
    Turnier t;
    t.id = id;
    t.titel = gruppe + " " + klasse;
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.startgruppe = gruppe;
    t.startklasse = klasse;
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango", "Quickstep"};
    t.datum = "2027-03-06T10:00";
    t.turnierNummer = std::to_string(4700 + id);
    return t;
}

// Ein Paar (Starter 1, Nr. 11) im Turnier `gruppe`/`klasse`, Startbuch wie angegeben.
Veranstaltung fall(const std::string &turniergruppe, const std::string &turnierklasse, const std::string &buchgruppe,
                   const std::string &buchklasse, const std::string &tso = "2027")
{
    Veranstaltung v;
    v.titel = "Erfundener Ball";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = tso;
    Starter s;
    s.id = 1;
    s.partner = {"Paul", "Probe", "", ""};
    s.partnerin = {"Paula", "Probe", "", ""};
    s.verein = {"TSC Erfunden", "HTV", "GER"};
    if (!buchgruppe.empty() || !buchklasse.empty())
        s.startbuch.push_back(buch(buchgruppe, buchklasse));
    v.starter.push_back(s);
    Turnier t = turnier(1, turniergruppe, turnierklasse);
    Meldung m;
    m.starterId = 1;
    m.startnummer = 11;
    t.meldungen.push_back(m);
    v.turniere.push_back(t);
    return v;
}

Doppelstartbefund befund(const Veranstaltung &v) { return pruefeDoppelstart(v, v.turniere[0], v.starter[0]); }

QString alles(const Doppelstartbefund &b)
{
    QStringList l{QString::fromStdString(b.satz)};
    for (const auto &x : b.zusatz)
        l << QString::fromStdString(x);
    for (const auto &x : b.klasse)
        l << QString::fromStdString(x);
    return l.join(u'\n');
}

} // namespace

class TstDoppelstart : public QObject
{
    Q_OBJECT

private slots:
    // Jede Zeile der Tabellen F I 5.3.1/5.3.2 (Spalten aus den Positionen im TSO-Text).
    void matrixWieTso_data()
    {
        QTest::addColumn<QString>("einstufung");
        QTest::addColumn<QStringList>("erlaubt");
        QTest::addColumn<QString>("fundstelle");
        QTest::newRow("Kin I") << "Kinder I" << QStringList{"Kinder I", "Kinder II", "Junioren I"} << "F I 5.3.1";
        QTest::newRow("Kin II") << "Kinder II" << QStringList{"Kinder II", "Junioren I"} << "F I 5.3.1";
        QTest::newRow("Jun I") << "Junioren I" << QStringList{"Junioren I", "Junioren II"} << "F I 5.3.1";
        QTest::newRow("Jun II") << "Junioren II" << QStringList{"Junioren II", "Jugend"} << "F I 5.3.1";
        QTest::newRow("Jug") << "Jugend" << QStringList{"Jugend", "Hauptgruppe"} << "F I 5.3.1";
        QTest::newRow("Hgr") << "Hauptgruppe" << QStringList{"Hauptgruppe"} << "F I 5.3.1, 5.3.2";
        QTest::newRow("Hgr II") << "Hauptgruppe II" << QStringList{"Hauptgruppe", "Hauptgruppe II"} << "F I 5.3.2";
        QTest::newRow("Sen I") << "Senioren I" << QStringList{"Hauptgruppe", "Hauptgruppe II", "Senioren I"} << "F I 5.3.2";
        QTest::newRow("Sen II") << "Senioren II" << QStringList{"Senioren I", "Senioren II"} << "F I 5.3.2";
        QTest::newRow("Sen III") << "Senioren III" << QStringList{"Senioren II", "Senioren III"} << "F I 5.3.2";
        QTest::newRow("Sen IV") << "Senioren IV" << QStringList{"Senioren III", "Senioren IV"} << "F I 5.3.2";
        QTest::newRow("Sen V") << "Senioren V" << QStringList{"Senioren IV", "Senioren V"} << "F I 5.3.2";
    }
    void matrixWieTso()
    {
        QFETCH(QString, einstufung);
        QFETCH(QStringList, erlaubt);
        QFETCH(QString, fundstelle);
        const Doppelstartregeln &d = tso("2027").regeln.doppelstart;
        QVERIFY(d.vorhanden);
        QCOMPARE(d.matrix.size(), std::size_t(12));
        const Doppelstartzeile *z = d.zeile(einstufung.toStdString());
        QVERIFY(z);
        QStringList ist;
        for (const auto &g : z->startberechtigt)
            ist << QString::fromStdString(g);
        QCOMPARE(ist, erlaubt);
        QCOMPARE(QString::fromStdString(z->fundstelle), fundstelle);
        QCOMPARE(d.ausgeschlosseneKlassen, std::vector<std::string>{"E"});
    }

    void startgruppenSchreibweisen()
    {
        const std::vector<std::string> b = {"Kinder I", "Kinder II", "Junioren I", "Junioren II", "Jugend",
                                            "Hauptgruppe", "Hauptgruppe II", "Senioren I", "Senioren V"};
        QCOMPARE(startgruppeImRegelwerk("Kin. I", b), std::string("Kinder I"));
        QCOMPARE(startgruppeImRegelwerk("Kin. II", b), std::string("Kinder II"));
        QCOMPARE(startgruppeImRegelwerk("Jun. II", b), std::string("Junioren II"));
        QCOMPARE(startgruppeImRegelwerk("Jug.", b), std::string("Jugend"));
        QCOMPARE(startgruppeImRegelwerk("Hgr.", b), std::string("Hauptgruppe"));
        QCOMPARE(startgruppeImRegelwerk("Hgr. II", b), std::string("Hauptgruppe II"));
        QCOMPARE(startgruppeImRegelwerk("Sen. V", b), std::string("Senioren V"));
        QCOMPARE(startgruppeImRegelwerk("Senioren 1", b), std::string("Senioren I"));
        QCOMPARE(startgruppeImRegelwerk("Kinder", b), std::string()); // Kinder I/II zusammen: nicht eindeutig
        QCOMPARE(startgruppeImRegelwerk("Sen. Gold", b), std::string());
        QCOMPARE(startgruppeKurz("Junioren II"), std::string("Jun II"));
        QCOMPARE(startgruppeKurz("Jugend"), std::string("Jug"));
        QCOMPARE(startgruppeKurz("Hauptgruppe II"), std::string("Hgr II"));
    }

    void zulaessigUndUnzulaessig()
    {
        {
            const Doppelstartbefund b = befund(fall("Jug.", "B", "Jun. II", "B"));
            QCOMPARE(b.art, Doppelstartart::Zulaessig);
            QCOMPARE(b.satz, std::string("Doppelstart Jun II → Jugend zulässig (TSO F I 5.3.1)"));
            QVERIFY(b.zusatz.empty() && b.klasse.empty() && !b.auffaellig());
        }
        {
            const Doppelstartbefund b = befund(fall("Jug.", "C", "Kin. I", "C"));
            QCOMPARE(b.art, Doppelstartart::Unzulaessig);
            QCOMPARE(b.satz, std::string("Doppelstart Kin I → Jugend nicht zulässig – zulässig: Kin II, Jun I (TSO F I 5.3.1)"));
        }
        QCOMPARE(befund(fall("Jun. I", "D", "Kin. I", "D")).art, Doppelstartart::Zulaessig);
        QCOMPARE(befund(fall("Sen. I", "A", "Sen. II", "A")).art, Doppelstartart::Zulaessig);
        QCOMPARE(befund(fall("Sen. III", "A", "Sen. II", "A")).art, Doppelstartart::Unzulaessig); // nur jünger
        QCOMPARE(befund(fall("Sen. IV", "S", "Sen. V", "S")).art, Doppelstartart::Zulaessig);
        QCOMPARE(befund(fall("Hgr.", "A", "Hgr. II", "A")).art, Doppelstartart::Zulaessig);
        QCOMPARE(befund(fall("Hgr. II", "A", "Hgr.", "A")).art, Doppelstartart::Unzulaessig);
        // gleiche Gruppe, andere Schreibweise: kein Doppelstart
        QCOMPARE(befund(fall("Hgr.", "A", "Hauptgruppe", "A")).art, Doppelstartart::KeinDoppelstart);
    }

    void eKlasse()
    {
        const Doppelstartbefund b = befund(fall("Jug.", "E", "Jun. II", "E"));
        QCOMPARE(b.art, Doppelstartart::Unzulaessig);
        QVERIFY2(b.satz.find("E-Klasse nicht gestattet (TSO F I 5.3)") != std::string::npos, b.satz.c_str());
    }

    void seniorenIInHauptgruppeStrittig()
    {
        const Doppelstartbefund b = befund(fall("Hgr.", "S", "Sen. I", "S"));
        QCOMPARE(b.art, Doppelstartart::Zulaessig); // Wortlaut F I 5.3.2
        QCOMPARE(b.zusatz.size(), std::size_t(1));
        QVERIFY2(b.zusatz[0].find("Anhang 6") != std::string::npos && b.zusatz[0].find("strittig") != std::string::npos,
                 b.zusatz[0].c_str());
        QVERIFY(b.auffaellig());
        // Sen I in Hgr II: unstrittig
        QVERIFY(befund(fall("Hgr. II", "S", "Sen. I", "S")).zusatz.empty());
    }

    void klassenabweichung()
    {
        {
            // F I 7.1.12.3: Jun II B im Doppelstart in der Jugend A nur nach Aufstieg.
            const Doppelstartbefund b = befund(fall("Jug.", "A", "Jun. II", "B"));
            QCOMPARE(b.art, Doppelstartart::Zulaessig);
            QCOMPARE(b.zusatz.size(), std::size_t(1));
            QVERIFY2(b.zusatz[0].find("F I 7.1.12.3") != std::string::npos, b.zusatz[0].c_str());
            QVERIFY(b.klasse.empty());
        }
        {
            const Doppelstartbefund b = befund(fall("Jun. II", "B", "Jun. I", "C"));
            QCOMPARE(b.klasse.size(), std::size_t(1));
            QVERIFY2(b.klasse[0] == "Startklasse B statt C: Doppelstart nur in der eigenen Startklasse (TSO F I 5.3.1)",
                     b.klasse[0].c_str());
        }
        // Check-in: Klassenhinweis weg (zeigt die Startbuch-Kontrolle), 7.1.12 bleibt.
        const Veranstaltung v = fall("Jun. II", "B", "Jun. I", "C");
        const auto ohneKlasse = doppelstarthinweise(v, v.turniere[0], v.starter[0], 11, true, false);
        QCOMPARE(ohneKlasse.size(), std::size_t(1));
    }

    void ohneStartbuch()
    {
        Veranstaltung v = fall("Jug.", "B", "", "");
        QCOMPARE(befund(v).art, Doppelstartart::KeinDoppelstart);
        // Zweites Turnier gleicher Turnierart, andere Startgruppe: Einstufung unbekannt.
        Turnier t2 = turnier(2, "Jun. II", "B");
        Meldung m;
        m.starterId = 1;
        m.startnummer = 11;
        t2.meldungen.push_back(m);
        v.turniere.push_back(t2);
        const Doppelstartbefund b = befund(v);
        QCOMPARE(b.art, Doppelstartart::EinstufungUnbekannt);
        QVERIFY2(b.satz.find("Einstufung unbekannt") != std::string::npos, b.satz.c_str());
        QVERIFY(!b.doppelstart());
        // Latein-Startbuch hilft im Standard-Turnier nicht, wohl aber passendes.
        v.starter[0].startbuch.push_back(buch("Jun. II", "B", "Latein"));
        QCOMPARE(befund(v).art, Doppelstartart::EinstufungUnbekannt);
        v.starter[0].startbuch.push_back(buch("Jun. II", "B", "Standard"));
        QCOMPARE(befund(v).art, Doppelstartart::Zulaessig);
        QCOMPARE(pruefeDoppelstart(v, v.turniere[1], v.starter[0]).art, Doppelstartart::KeinDoppelstart);
    }

    void ohneRegelblockUndNichtZuzuordnen()
    {
        const Doppelstartbefund a = befund(fall("Jug.", "B", "Jun. II", "B", "2026"));
        QCOMPARE(a.art, Doppelstartart::NichtPruefbar);
        QVERIFY2(a.satz.find("keine Doppelstart-Regeln") != std::string::npos, a.satz.c_str());
        // Senioren-Turnierserien (Gold/Diamond) haben keinen Startbuch-Bezug: keine Prüfung.
        QCOMPARE(befund(fall("Sen. Gold", "S", "Sen. I", "S")).art, Doppelstartart::KeinDoppelstart);
        QCOMPARE(befund(fall("Unter 21", "A", "Jugend", "A")).art, Doppelstartart::KeinDoppelstart); // kein Startbuch-Bezug
        // Startbuch „Kinder“ (I/II zusammen) ist keiner Zeile zuzuordnen.
        const Doppelstartbefund u = befund(fall("Jun. I", "C", "Kinder", "C"));
        QCOMPARE(u.art, Doppelstartart::NichtPruefbar);
        QVERIFY2(u.satz.find("laut Startbuch „Kinder“ nicht zuzuordnen") != std::string::npos, u.satz.c_str());
    }

    void equalityUndSonderstartAusgenommen()
    {
        Veranstaltung v = fall("Hgr.", "S", "Sen. I", "S");
        v.starter[0].zulassung = Startzulassung::DvetEquality; // Altersgruppe nach Anhang 8 (AP1.17)
        QCOMPARE(befund(v).art, Doppelstartart::KeinDoppelstart);
        Veranstaltung w = fall("Jug.", "C", "Kin. I", "C");
        w.turniere[0].meldungen[0].sonderstart = Sonderstart::MittanzenderSieger;
        QCOMPARE(befund(w).art, Doppelstartart::KeinDoppelstart);
    }

    void nachmeldungMeisterschaft()
    {
        Veranstaltung v = fall("Jug.", "B", "Jun. II", "B");
        v.turniere[0].turnierform = "LM";
        v.turniere[0].meldungen[0].status = Meldestatus::Nachgemeldet;
        const Doppelstartbefund b = befund(v);
        QCOMPARE(b.art, Doppelstartart::Zulaessig);
        QVERIFY2(alles(b).contains(QStringLiteral("(TSO C 12.4.1)")), qPrintable(alles(b)));
        // erscheint auch in der Hinweisliste vor dem Start (AP1.19)
        const auto h = doppelstarthinweiseImTurnier(v, v.turniere[0]);
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY2(h[0].find("C 12.4.1") != std::string::npos, h[0].c_str());
    }

    void hinweislisteVorDemStart()
    {
        Veranstaltung v = fall("Jug.", "C", "Kin. I", "C");
        Starter s2 = v.starter[0];
        s2.id = 2;
        s2.startbuch = {buch("Jun. II", "C")}; // zulässig: nicht in der Hinweisliste
        v.starter.push_back(s2);
        Meldung m;
        m.starterId = 2;
        m.startnummer = 12;
        v.turniere[0].meldungen.push_back(m);
        const auto h = doppelstarthinweiseImTurnier(v, v.turniere[0]);
        QCOMPARE(h.size(), std::size_t(1));
        QVERIFY2(h[0].rfind("Nr. 11: Doppelstart Kin I → Jugend nicht zulässig", 0) == 0, h[0].c_str());
        QVERIFY(istDoppelstarter(v, v.starter[0]) && istDoppelstarter(v, v.starter[1]));
    }

    // Ist-Einstufung im ESV-Export (Level 2): eigene Startgruppe/Startklasse laut
    // Startbuch; nicht als ESV-Schlüssel abbildbar (Sen V): die des Turniers + Hinweis.
    void esvIstEinstufung()
    {
        auto starterObjekt = [](const Veranstaltung &v, QString *hinweise = nullptr) {
            esv::Optionen o;
            const auto d = esv::erzeugeErgebnis(v, 0, o);
            if (hinweise)
                for (const auto &b : d.befunde)
                    *hinweise += b.text + u'\n';
            return d.dokument.object().value("starter").toArray().at(0).toObject();
        };
        Veranstaltung v = fall("Jug.", "B", "Jun. II", "B");
        v.starter[0].paarId = "123";
        QJsonObject s = starterObjekt(v);
        QCOMPARE(s.value("startgruppe").toString(), QStringLiteral("JunII"));
        QCOMPARE(s.value("startklasse").toString(), QStringLiteral("B"));
        // ohne Startbuch: wie bisher die des Turniers
        v.starter[0].startbuch.clear();
        s = starterObjekt(v);
        QCOMPARE(s.value("startgruppe").toString(), QStringLiteral("Jug"));
        // Sen V hat keinen ESV-Schlüssel
        Veranstaltung w = fall("Sen. IV", "S", "Sen. V", "S");
        QString h;
        s = starterObjekt(w, &h);
        QCOMPARE(s.value("startgruppe").toString(), QStringLiteral("SenIV"));
        QVERIFY2(h.contains(QStringLiteral("„Sen. V“ ist kein ESV-Schlüssel")), qPrintable(h));
        // reguläres Sen-V-Paar im Sen-V-Turnier: kein Hinweis je Starter
        Veranstaltung x = fall("Sen. V", "S", "Sen. V", "S");
        QString hx;
        starterObjekt(x, &hx);
        QVERIFY2(!hx.contains(QStringLiteral("laut Startbuch")), qPrintable(hx));
    }

    // Check-in: Hinweise je Bereich (Tag/Turnier); allgemeine Klassenabweichung
    // unterdrückt (zeigt die Startbuch-Kontrolle), F I 7.1.12 bleibt.
    void checkinBereich()
    {
        Veranstaltung v = fall("Jug.", "A", "Jun. II", "B"); // 7.1.12.3
        Turnier t2 = turnier(2, "Jun. II", "C");               // eigene Gruppe, kein Doppelstart
        Meldung m;
        m.starterId = 1;
        m.startnummer = 11;
        t2.meldungen.push_back(m);
        v.turniere.push_back(t2);
        Checkinbereich tag;
        tag.tag = "2027-03-06";
        auto h = doppelstarthinweiseImBereich(v, tag, 1);
        QCOMPARE(h.size(), std::size_t(2));
        QVERIFY2(h[0].find("Jug. A – Nr. 11: Doppelstart Jun II → Jugend zulässig") == 0, h[0].c_str());
        QVERIFY2(h[1].find("F I 7.1.12.3") != std::string::npos, h[1].c_str());
        Checkinbereich nurJugend;
        nurJugend.turnier = 0;
        h = doppelstarthinweiseImBereich(v, nurJugend, 1);
        QCOMPARE(h.size(), std::size_t(2));
        QVERIFY2(h[0].rfind("Nr. 11: ", 0) == 0, h[0].c_str()); // ein Turnier: ohne Titel
        // allgemeine Klassenabweichung: im Check-in nicht
        Veranstaltung w = fall("Jun. II", "B", "Jun. I", "C");
        Checkinbereich alle;
        alle.tag = "2027-03-06";
        QCOMPARE(doppelstarthinweiseImBereich(w, alle, 1).size(), std::size_t(1));
        // abgemeldet: nichts
        w.turniere[0].meldungen[0].status = Meldestatus::Abgemeldet;
        QVERIFY(doppelstarthinweiseImBereich(w, alle, 1).empty());
    }
};

QTEST_GUILESS_MAIN(TstDoppelstart)
#include "tst_doppelstart.moc"
