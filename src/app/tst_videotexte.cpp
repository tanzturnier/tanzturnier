// Texte der Einblendungen (videoszene.cpp). Anlass aller Fälle ist die Rückmeldung zur Videoausgabe vom 2026-12-31
// aus dem Turnierbetrieb der WDSF. Die Übersetzungen sind hier nicht geladen, darum stehen Feldnamen deutsch da.
// Alle Personen und Turniere sind ERFUNDEN.
#include "../../tests/testregelwerk.h"
#include "kern/ajs.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"
#include "videoausgabe.h"

#include <QtTest>

using namespace tz;

namespace {

// Endrunde mit absoluter Wertung über zwei Tänze. Punkte je Tanz und Paar: `punkte[tanz][paar]` in Hundertsteln.
Veranstaltung wdsf(const std::vector<std::vector<int>> &punkte)
{
    Veranstaltung v;
    v.titel = "Erfundene Meisterschaft";
    v.datumVon = v.datumBis = "2027-03-13";
    v.turnierstaette.ort = "Musterstadt";
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = t.zulassung = "WDSF Open";
    t.startgruppe = "Adult";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    for (int i = 0; i < 10; ++i) {
        v.wertungsrichter.push_back({i + 1, std::string(1, static_cast<char>('A' + i)), "Richter " + std::to_string(i + 1), {}, {}});
        t.wertungsrichterIds.push_back(i + 1);
    }
    v.funktionaere.push_back({1, "", "Kim Beispiel", {"TSC Muster", "TBW", "GER"}, {}});
    t.rollen.turnierleiterId = 1;
    Runde r;
    r.art = Rundenart::Endrunde;
    for (int nr = 1; nr <= static_cast<int>(punkte.at(0).size()); ++nr) {
        Starter s;
        s.id = nr;
        s.partner = {"Paul", "Probe" + std::to_string(nr), "", ""};
        s.partnerin = {"Paula", "Probe" + std::to_string(nr), "", ""};
        s.verein.nation = "ITA";
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = nr;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
        r.startnummern.push_back(nr);
    }
    t.runden.push_back(r);
    std::string fehler;
    const Regelwerk *regeln = findeRegelwerk(Verband::WDSF, "2027");
    if (!regeln || !stelleRundeAufAjsUm(t, 0, *regeln, &fehler, "3.0"))
        qFatal("AJS: %s", fehler.c_str());
    t.runden[0].ajs.toleranz = 120;
    for (std::size_t d = 0; d < punkte.size(); ++d)
        for (std::size_t i = 0; i < punkte[d].size(); ++i)
            for (int id : t.wertungsrichterIds)
                setzeAjsWertung(t.runden[0].ajs, static_cast<int>(d), static_cast<int>(i) + 1, id, punkte[d][i], punkte[d][i]);
    if (const AjsAuswertung e = werteAjsRunde(t, t.runden[0]); !e.auswertbar)
        qFatal("Wertung: %s", e.fehler.empty() ? "unvollständig" : e.fehler.front().c_str());
    v.turniere.push_back(t);
    return v;
}

// Tanz 1: 1 vor 2 vor 3. Tanz 2: 3 vor 2 vor 1. Über beide liegt 1 weiter vorn.
Veranstaltung gedreht() { return wdsf({{950, 850, 700}, {800, 825, 850}}); }

Videowahl wahl(Videobild b)
{
    Videowahl w;
    w.bild = b;
    w.turnier = 0;
    w.runde = 0;
    return w;
}

Videoszene kiss(const Veranstaltung &v, int nr, int tanz)
{
    Videowahl w = wahl(Videobild::KissAndCry);
    w.startnummer = nr;
    w.tanz = tanz;
    w.seite = baueVideoszene(v, w).seiten - 1; // alles aufgedeckt
    const Videoszene s = baueVideoszene(v, w);
    if (s.zeilen.size() < 6)
        qFatal("Kiss and Cry ist leer: %s", qPrintable(s.hinweis));
    return s;
}

Videoszene richter(Veranstaltung v, const Verein &verein)
{
    v.wertungsrichter[0].verein = verein;
    Videowahl w = wahl(Videobild::Offizieller);
    w.offizieller = -v.wertungsrichter[0].id;
    return baueVideoszene(v, w);
}

QString funktion(Veranstaltung v, const std::string &feld)
{
    v.funktionaere[0].funktion = feld;
    Videowahl w = wahl(Videobild::Offizieller);
    w.offizieller = 1;
    return baueVideoszene(v, w).untertitel.section(QStringLiteral(" · "), 0, 0);
}

} // namespace

class TstVideotexte : public QObject
{
    Q_OBJECT

private slots:
    // R2-TV-1: „Zeitplan“ und „Als Nächstes“ nennen die Runden bei der WDSF englisch.
    void zeitplanBeiDerWdsfEnglisch()
    {
        Veranstaltung v = gedreht();
        QVERIFY(planeTurnierEin(v, 1, "2027-03-13", 0));
        v.zeitplan.tage.at(0).beginn = "14:00";
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        for (Videobild b : {Videobild::Zeitplan, Videobild::AlsNaechstes}) {
            Videowahl w = wahl(b);
            w.jetzt = QDateTime::fromString(QStringLiteral("2027-03-01T12:00:00"), Qt::ISODate);
            const Videoszene s = baueVideoszene(v, w);
            QString alles = s.titel + u'|' + s.untertitel;
            for (const Videozeile &z : s.zeilen)
                alles += u'|' + z.mitte + u'|' + z.rechts;
            QVERIFY2(alles.contains(QStringLiteral("Final")) && !alles.contains(QStringLiteral("Endrunde")), qPrintable(alles + s.hinweis));
        }
    }

    // „Kiss and Cry“ zählte die bisherigen Tänze mit, bei den Punkten und beim Platz.
    void kissAndCryZaehltNurDiesenTanz()
    {
        const Videoszene s = kiss(gedreht(), 3, 1);
        QCOMPARE(s.zeilen.size(), 6); // vier Kategorien, Gesamt, Platz
        QCOMPARE(s.zeilen.at(4).mitte, QStringLiteral("Gesamt"));
        QCOMPARE(s.zeilen.at(4).rechts, QStringLiteral("34.000"));
        QCOMPARE(s.zeilen.at(5).rechts, QStringLiteral("1."));
        QCOMPARE(s.zeilen.at(5).rechtsUnten, QStringLiteral("von 3"));
        QCOMPARE(kiss(gedreht(), 1, 1).zeilen.at(5).rechts, QStringLiteral("3."));
        QCOMPARE(kiss(gedreht(), 1, 0).zeilen.at(5).rechts, QStringLiteral("1."));
        // Silber und Bronze gibt es für einen einzelnen Tanz nicht.
        QCOMPARE(kiss(gedreht(), 2, 1).zeilen.at(5).rang, kNeutralerPlatz);
    }

    void gleicheSummeImTanzTeiltDenPlatz()
    {
        const Veranstaltung v = wdsf({{950, 850, 700}, {800, 850, 850}});
        QCOMPARE(kiss(v, 2, 1).zeilen.at(5).rechts, QStringLiteral("1.–2."));
        QCOMPARE(kiss(v, 1, 1).zeilen.at(5).rechts, QStringLiteral("3."));
    }

    // Ein gesperrtes Paar wird nicht genannt, die übrigen rücken aber nicht auf.
    void gesperrtesPaarBehaeltSeinenPlatz()
    {
        Veranstaltung v = gedreht();
        findeStarter(v, 3)->gesperrt = true;
        QCOMPARE(kiss(v, 2, 1).zeilen.at(5).rechts, QStringLiteral("2."));
        Videowahl w = wahl(Videobild::Tanzpunkte);
        w.tanz = 1;
        QCOMPARE(baueVideoszene(v, w).zeilen.first().links, QStringLiteral("2."));
    }

    // „Ergebnis nach Tanz“ zeigte die Einzelwertungen; es nennt Platz und Punkte dieses Tanzes.
    void ergebnisNachTanzOhneEinzelwertungen()
    {
        Videowahl w = wahl(Videobild::Tanzpunkte);
        w.tanz = 1;
        const Videoszene s = baueVideoszene(gedreht(), w);
        QCOMPARE(s.spalten, QStringList{QStringLiteral("Punkte")});
        QStringList zeilen;
        for (const Videozeile &z : s.zeilen)
            zeilen << z.links + QLatin1Char(' ') + z.nummer + QLatin1Char(' ') + z.werte.join(QLatin1Char('|'));
        QCOMPARE(zeilen, (QStringList{QStringLiteral("1. 3 34.000"), QStringLiteral("2. 2 33.000"), QStringLiteral("3. 1 32.000")}));
        QVERIFY(s.legende.isEmpty());
        // Auch nach dem letzten Tanz sind es die Plätze dieses Tanzes, also keine Medaillen.
        QCOMPARE(s.zeilen.at(0).rang, 1);
        QCOMPARE(s.zeilen.at(1).rang, kNeutralerPlatz);
    }

    // Wer im Tanz nicht mehr dabei war, steht ohne Platz am Ende.
    void ausgeschiedenesPaarOhnePlatzImTanz()
    {
        Veranstaltung v = gedreht();
        Rundenausfall a;
        a.startnummer = 1;
        a.abTanz = 1;
        v.turniere[0].runden[0].ausfaelle.push_back(a);
        Videowahl w = wahl(Videobild::Tanzpunkte);
        w.tanz = 1;
        const Videoszene s = baueVideoszene(v, w);
        QCOMPARE(s.zeilen.size(), 3);
        QCOMPARE(s.zeilen.last().nummer, QStringLiteral("1"));
        QCOMPARE(s.zeilen.last().links, QStringLiteral("–"));
        QVERIFY(s.zeilen.last().werte.isEmpty());
    }

    // Nationen fehlten bei allen ausländischen Wertungsrichtern: Ihr Land stand im Feld für den Verein und damit
    // ausgeschrieben neben der Funktion statt als Kürzel im Feld für die Nation.
    void nationDerWertungsrichter_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("ltv");
        QTest::addColumn<QString>("eingetragen");
        QTest::addColumn<QString>("nation");
        QTest::addColumn<QString>("unten");
        const QString nur = QStringLiteral("Wertungsgericht"); // englisch „Adjudicator“: 15-sendesprache.feature
        QTest::newRow("Land als Verein") << "Italy" << "" << "" << "ITA" << nur + " · ITA";
        QTest::newRow("Land als Verein, GER aus der ESV") << "Italy" << "" << "GER" << "ITA" << nur + " · ITA";
        QTest::newRow("Land als Verein, unbekannte Nation") << "Italien" << "" << "???" << "ITA" << nur + " · ITA";
        QTest::newRow("Land als Landesverband") << "" << "Poland" << "" << "POL" << nur + " · POL";
        QTest::newRow("Land als Verein und Landesverband") << "Poland" << "Poland" << "GER" << "POL" << nur + " · POL";
        QTest::newRow("Nation eingetragen") << "" << "" << "SUI" << "SUI" << nur + " · SUI";
        QTest::newRow("deutscher Verein") << "TSC Muster" << "TBW" << "GER" << "GER" << nur + QStringLiteral(" · TSC Muster · GER");
        QTest::newRow("Deutscher mit Landesverband") << "Germany" << "TBW" << "" << "GER" << nur + " · GER";
    }
    void nationDerWertungsrichter()
    {
        QFETCH(QString, name);
        QFETCH(QString, ltv);
        QFETCH(QString, eingetragen);
        QFETCH(QString, unten);
        const Videoszene s = richter(gedreht(), {name.toStdString(), ltv.toStdString(), eingetragen.toStdString()});
        QTEST(s.felder.value(QStringLiteral("nation")), "nation");
        QCOMPARE(s.untertitel, unten);
    }

    // Moderation trug als Funktion „Officials“, weil sie im Turnier als Leitung geführt war.
    void eigeneFunktionGehtVor()
    {
        const Veranstaltung v = gedreht();
        QCOMPARE(funktion(v, "MC"), QStringLiteral("MC"));
        QCOMPARE(funktion(v, "Moderation"), QStringLiteral("MC"));
        QCOMPARE(funktion(v, ""), QStringLiteral("Turnierleitung"));
        QCOMPARE(funktion(v, "Beisitzer"), QStringLiteral("Turnierleitung")); // die Rolle im Turnier gilt
        Veranstaltung beisitz = v;
        beisitz.turniere[0].rollen.turnierleiterId = 0;
        QCOMPARE(funktion(beisitz, "Protokoll"), QStringLiteral("Scrutineer")); // freies Feld, bekannter Begriff
        beisitz.turniere[0].rollen.beisitzerIds = {1};
        QCOMPARE(funktion(beisitz, ""), QStringLiteral("Beisitz"));
    }

    // Auf den großen Tafeln stand das Land hinter der Stadt statt im eigenen Feld daneben.
    void ortUndLandGetrennt_data()
    {
        QTest::addColumn<QString>("eingabe");
        QTest::addColumn<QString>("ausrichter");
        QTest::addColumn<QString>("ort");
        QTest::addColumn<QString>("land");
        QTest::newRow("Komma") << "Musterstadt, Germany" << "" << "Musterstadt" << "GER";
        QTest::newRow("Schrägstrich") << "Wien / Österreich" << "" << "Wien" << "AUT";
        QTest::newRow("Strich") << "Musterstadt - GER" << "" << "Musterstadt" << "GER";
        QTest::newRow("Klammer") << "Musterstadt (GER)" << "" << "Musterstadt" << "GER";
        QTest::newRow("Kürzel") << "Musterstadt GER" << "" << "Musterstadt" << "GER";
        QTest::newRow("Land geht vor") << "Rom, Italy" << "GER" << "Rom" << "ITA";
        QTest::newRow("nur Ort") << "Bad Muster" << "GER" << "Bad Muster" << "GER";
        QTest::newRow("Ortsteil") << "Musterstadt, Nord" << "" << "Musterstadt, Nord" << "";
        QTest::newRow("Bindestrich im Namen") << "Castrop-Rauxel" << "" << "Castrop-Rauxel" << "";
    }
    void ortUndLandGetrennt()
    {
        QFETCH(QString, eingabe);
        QFETCH(QString, ausrichter);
        Veranstaltung v = gedreht();
        v.turnierstaette.ort = eingabe.toStdString();
        v.ausrichter.nation = ausrichter.toStdString();
        const Videoszene s = baueVideoszene(v, wahl(Videobild::Tanz));
        QVERIFY(s.form != Videoform::Leer);
        QTEST(s.felder.value(QStringLiteral("ort")), "ort");
        QTEST(s.felder.value(QStringLiteral("ortNation")), "land");
    }

    // Rückmeldung vom 2027-01-01: „Berlin | GER“ stand ganz im Feld des Orts, das Feld für das Land rechts daneben blieb leer.
    void ortUndLandAuchAusDemNamenDerStaette()
    {
        for (const bool alsName : {false, true}) {
            Veranstaltung v = gedreht();
            v.ausrichter.nation.clear();
            v.turnierstaette.ort = alsName ? "" : "Musterstadt | GER";
            v.turnierstaette.name = alsName ? "Musterstadt | GER" : "Musterhalle";
            const Videoszene s = baueVideoszene(v, wahl(Videobild::Tanz));
            QVERIFY(s.form != Videoform::Leer);
            QCOMPARE(s.felder.value(QStringLiteral("ort")), QStringLiteral("Musterstadt"));
            QCOMPARE(s.felder.value(QStringLiteral("ortNation")), QStringLiteral("GER"));
        }
        // Ein Hallenname ohne Land bleibt ganz.
        for (const char *name : {"Sporthalle Nord, Saal 2", "Tanzhaus - Großer Saal"}) {
            Veranstaltung v = gedreht();
            v.ausrichter.nation.clear();
            v.turnierstaette.ort.clear();
            v.turnierstaette.name = name;
            const Videoszene s = baueVideoszene(v, wahl(Videobild::Tanz));
            QCOMPARE(s.felder.value(QStringLiteral("ort")), QString::fromUtf8(name));
            QVERIFY(!s.felder.contains(QStringLiteral("ortNation")));
        }
    }
};

QTEST_MAIN(TstVideotexte)
#include "tst_videotexte.moc"
