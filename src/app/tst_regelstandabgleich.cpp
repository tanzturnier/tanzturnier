// Regelwerksstand beim Öffnen ohne Oberfläche: wann gefragt wird, was Ja und Nein
// bewirken, und was im Turnierbericht steht.
#include "regelstandabgleich.h"
#include "sprache.h"

#include "daten/regelwerkdatei.h"
#include "daten/speicher.h"
#include "testregelwerk.h"

#include <QFile>
#include <QJsonArray>

using namespace tz;

namespace {

QJsonObject liesRegeldatei(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

QJsonObject dtv2027() { return liesRegeldatei(QStringLiteral(TZ_REGELWERK_ORDNER) + QStringLiteral("/dtv-tso-2027.json")); }

// Dieselbe Kennung mit anderem Rechenwert.
QJsonObject andererRechenwert(QJsonObject o)
{
    QJsonObject regeln = o["regeln"].toObject(), pausen = regeln["pausen"].toObject();
    pausen["minuten"] = pausen["minuten"].toInt() + 7;
    regeln["pausen"] = pausen;
    o["regeln"] = regeln;
    o["revision"] = o["revision"].toInt() + 1;
    return o;
}

Turnier turnier(int id, const char *form)
{
    Turnier t;
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    t.turnierform = form;
    return t;
}

// 1 offen, 2 abgeschlossen, 3 schon an die ESV, 4 WDSF.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.datumVon = "2027-03-01";
    v.regelwerk.tso = "2027";
    v.regelwerk.wdsf = "2027";
    v.turniere = {turnier(1, "OT"), turnier(2, "OT"), turnier(3, "OT"), turnier(4, "WDSF Open")};
    v.turniere[1].ablauf.zustand = Ablaufzustand::Abgeschlossen;
    v.turniere[2].ablauf.esvErstellt = true;
    return v;
}

// Wie aus einer Datei gelesen, mit geänderten Angaben zum Regelwerk.
Veranstaltung ausDatei(const Veranstaltung &v, const QJsonObject &regelwerk, const QStringList &ohne = {})
{
    QJsonObject o = nachJson(v), rw = o["regelwerk"].toObject();
    for (const QString &k : ohne)
        rw.remove(k);
    for (auto it = regelwerk.begin(); it != regelwerk.end(); ++it)
        rw[it.key()] = it.value();
    o["regelwerk"] = rw;
    Veranstaltung g;
    if (!ausJson(o, g))
        qFatal("Veranstaltung nicht lesbar");
    return g;
}

const QStringList kSummen{QStringLiteral("tsoPruefsumme"), QStringLiteral("tsoPruefsummeRechengrundlage"), QStringLiteral("tsoInhalt"),
                          QStringLiteral("tsoMitgeliefert")};

Veranstaltung mitGespeichertem(const QJsonObject &inhalt)
{
    Regelwerk rw;
    if (!ladeRegelwerk(QJsonDocument(inhalt).toJson(), rw))
        qFatal("Regelwerk nicht lesbar");
    return ausDatei(veranstaltung(),
                    {{"tsoInhalt", inhalt}, {"tsoMitgeliefert", true}, {"tsoPruefsumme", QString::fromStdString(rw.pruefsumme)}}, kSummen);
}

Veranstaltung mitUnlesbarem()
{
    QJsonObject inhalt = dtv2027();
    inhalt["schema"] = 99;
    return ausDatei(veranstaltung(), {{"tsoInhalt", inhalt}, {"tsoPruefsumme", QString(64, u'a')}}, kSummen);
}

// Antwortet auf jede Frage gleich und schreibt mit.
struct Lauf {
    QStringList fragen, meldungen, warnungen;
    QStringList hinweise;
    bool geaendert = false;

    Lauf(Veranstaltung &v, bool antwort)
    {
        Regelstandabgleich a({.frage = [&](const QString &text) { fragen << text; return antwort; },
                              .melde = [&](const QString &text, bool warnung) { (warnung ? warnungen : meldungen) << text; }});
        geaendert = a.pruefe(v);
        hinweise = a.hinweise();
    }
    bool still() const { return fragen.isEmpty() && meldungen.isEmpty() && warnungen.isEmpty(); }
};

// Vermerke „Regelstand“ je Turnier.
QList<int> vermerke(const Veranstaltung &v)
{
    QList<int> l;
    for (const Turnier &t : v.turniere)
        l << static_cast<int>(std::ranges::count(t.ablauf.vermerke, std::string("Regelstand"), &Vermerk::art));
    return l;
}

QString vermerktext(const Veranstaltung &v) { return QString::fromStdString(v.turniere[0].ablauf.vermerke.back().text); }

} // namespace

class TstRegelstandabgleich : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QVERIFY(!dtv2027().isEmpty()); }
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void gleicherStand()
    {
        Veranstaltung v = ausDatei(veranstaltung(), {});
        const Lauf l(v, false);
        QVERIFY(l.still() && l.hinweise.isEmpty() && !l.geaendert);
        QCOMPARE(vermerke(v), (QList<int>{0, 0, 0, 0}));
    }

    void beimGespeichertenBleiben()
    {
        Veranstaltung v = mitGespeichertem(andererRechenwert(dtv2027()));
        const std::string summe = v.regelwerk.tsoPruefsumme;
        const Lauf l(v, true);
        QCOMPARE(l.fragen.size(), 1);
        QVERIFY2(l.fragen[0].contains(QStringLiteral("Beim gespeicherten Stand bleiben?")), qPrintable(l.fragen[0]));
        QVERIFY(l.fragen[0].contains(QStringLiteral("gespeichert: Revision")));
        QVERIFY(!l.fragen[0].contains(QStringLiteral("Runden gewertet")));
        QCOMPARE(l.hinweise, l.fragen);
        QCOMPARE(v.regelwerk.tsoPruefsumme, summe);
        QVERIFY(!v.regelwerk.tsoInhalt.empty());
        // Nur das offene Turnier des Verbands bekommt den Vermerk.
        QVERIFY(l.geaendert);
        QCOMPARE(vermerke(v), (QList<int>{1, 0, 0, 0}));
        QVERIFY2(vermerktext(v).startsWith(QStringLiteral("Beim Öffnen: beim gespeicherten Regelstand „TSO 2027“ geblieben")), qPrintable(vermerktext(v)));

        // Wieder geöffnet, dieselbe Antwort: wieder gefragt, nichts doppelt vermerkt, nichts zu speichern.
        const Lauf zweiter(v, true);
        QCOMPARE(zweiter.fragen.size(), 1);
        QVERIFY(!zweiter.geaendert);
        QCOMPARE(vermerke(v), (QList<int>{1, 0, 0, 0}));
    }

    void aufInstallierteWechseln()
    {
        Veranstaltung v = mitGespeichertem(andererRechenwert(dtv2027()));
        const Lauf l(v, false);
        QCOMPARE(l.fragen.size(), 1);
        QVERIFY(l.geaendert);
        QVERIFY(v.regelwerk.tsoPruefsumme.empty() && v.regelwerk.tsoInhalt.empty() && !v.regelwerk.tsoMitgeliefert);
        QCOMPARE(vermerke(v), (QList<int>{1, 0, 0, 0}));
        QVERIFY2(vermerktext(v).contains(QStringLiteral("auf die installierte Fassung gleicher Kennung gewechselt (gespeichert: Revision")),
                 qPrintable(vermerktext(v)));
        QVERIFY(Lauf(v, false).still());
    }

    void gewerteteRundenWarnen()
    {
        Veranstaltung v = mitGespeichertem(andererRechenwert(dtv2027()));
        v.turniere[0].runden.emplace_back();
        v.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
        const Lauf l(v, true);
        QCOMPARE(l.fragen.size(), 1);
        QVERIFY(l.fragen[0].contains(QStringLiteral("Achtung: Es sind schon Runden gewertet.")));
    }

    void nurTexteOhneFrage()
    {
        QJsonObject o = dtv2027();
        o["hinweis"] = o["hinweis"].toString() + QStringLiteral(" (Textpflege)");
        Veranstaltung v = mitGespeichertem(o);
        const Lauf l(v, true);
        QVERIFY(l.still());
        QCOMPARE(l.hinweise.size(), 1);
        QVERIFY(l.hinweise[0].contains(QStringLiteral("nur in Kommentaren")));
        QVERIFY(l.geaendert && v.regelwerk.tsoPruefsumme.empty());
        QCOMPARE(vermerke(v), (QList<int>{0, 0, 0, 0}));
    }

    void altdateiOhneInhalt()
    {
        for (const bool begonnen : {false, true}) {
            Veranstaltung v = ausDatei(veranstaltung(), {{"tsoPruefsumme", QString(64, u'0')}}, kSummen);
            if (begonnen) {
                v.turniere[0].runden.emplace_back();
                v.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
            }
            const Lauf l(v, true);
            QVERIFY(l.fragen.isEmpty());
            QCOMPARE(l.warnungen.size(), begonnen ? 1 : 0);
            QCOMPARE(l.meldungen.size(), begonnen ? 0 : 1);
            QVERIFY(l.hinweise.constFirst().contains(QStringLiteral("die Datei enthält nur seine Prüfsumme")));
            QCOMPARE(l.hinweise.constFirst().contains(QStringLiteral("Runden gewertet")), begonnen);
            QVERIFY(l.geaendert && v.regelwerk.tsoPruefsumme.empty());
        }
    }

    void unlesbarerStand()
    {
        Veranstaltung behalten = mitUnlesbarem();
        const std::string inhalt = behalten.regelwerk.tsoInhalt;
        const Lauf ja(behalten, true);
        QCOMPARE(ja.fragen.size(), 1);
        QVERIFY(ja.fragen[0].contains(QStringLiteral("Den gespeicherten Stand in der Datei behalten?")));
        QVERIFY(ja.meldungen.isEmpty() && ja.warnungen.isEmpty()); // nicht noch einmal als Auffälligkeit
        QVERIFY(!inhalt.empty());
        QCOMPARE(behalten.regelwerk.tsoInhalt, inhalt);
        QVERIFY(vermerktext(behalten).contains(QStringLiteral("gespeicherter Stand nicht lesbar")));

        Veranstaltung wechseln = mitUnlesbarem();
        const Lauf nein(wechseln, false);
        QVERIFY(nein.geaendert && wechseln.regelwerk.tsoInhalt.empty() && wechseln.regelwerk.tsoPruefsumme.empty());
    }

    void unlesbarOhneInstallierteFassung()
    {
        QJsonObject inhalt = dtv2027();
        inhalt["schema"] = 99;
        inhalt["fassung"] = "2027-fremd";
        Veranstaltung v = ausDatei(veranstaltung(), {{"tso", "2027-fremd"}, {"tsoInhalt", inhalt}, {"tsoPruefsumme", QString(64, u'a')}}, kSummen);
        const Lauf l(v, true);
        QVERIFY(l.fragen.isEmpty() && l.meldungen.isEmpty() && !l.geaendert);
        QCOMPARE(l.warnungen.size(), 1);
        QVERIFY(l.warnungen[0].contains(QStringLiteral("Ohne geladenes Regelwerk")));
        QVERIFY(!v.regelwerk.tsoInhalt.empty());
    }

    void berichtigtePruefsumme()
    {
        QJsonObject inhalt = dtv2027();
        inhalt["fassung"] = "2027-eigen";
        inhalt["basiertAuf"] = "2027";
        inhalt.remove("revision");
        Veranstaltung v = ausDatei(veranstaltung(), {{"tso", "2027-eigen"}, {"tsoInhalt", inhalt}, {"tsoPruefsumme", QString(64, u'0')}}, kSummen);
        const Lauf l(v, true);
        QVERIFY(l.fragen.isEmpty() && l.warnungen.isEmpty());
        QCOMPARE(l.meldungen.size(), 1);
        QVERIFY(l.geaendert);
    }

    // „Ja“ und „Nein“ entscheiden auch über die Fassung der absoluten Wertung.
    void neueAjsFassung()
    {
        QJsonObject rw{{"wdsfInhalt", liesRegeldatei(QStringLiteral(TZ_REVISION8))}, {"wdsfMitgeliefert", true}};
        Veranstaltung v = ausDatei(veranstaltung(), rw,
                                   {QStringLiteral("wdsfPruefsumme"), QStringLiteral("wdsfPruefsummeRechengrundlage")});
        const Lauf l(v, true);
        QCOMPARE(l.fragen.size(), 1);
        QVERIFY2(l.fragen[0].contains(QStringLiteral("rechnet weiter nach AJS 3.0")), qPrintable(l.fragen[0]));
        QCOMPARE(vermerke(v), (QList<int>{0, 0, 0, 1}));
    }

    // Abgeschlossen in einem Programmstand, der nicht Angetretene noch mitzählte: einmal sagen.
    void nichtAngetretene()
    {
        Veranstaltung v = ausDatei(veranstaltung(), {});
        Runde r;
        r.startnummern = {11, 12};
        r.ausfaelle.push_back({.startnummer = 12});
        v.turniere[1].runden.push_back(r);
        v.alteZaehlung = true;
        const Lauf l(v, true);
        QCOMPARE(l.meldungen.size(), 1);
        QVERIFY2(l.meldungen[0].contains(QStringLiteral("• Turnier 2: Nr. 12\n")), qPrintable(l.meldungen[0]));
        QVERIFY(l.geaendert && !v.alteZaehlung);
        QVERIFY(Lauf(v, true).still());
    }

    // Ergebnis und Hinweise gelten immer nur dem letzten Aufruf.
    void zweimalDasselbeObjekt()
    {
        Regelstandabgleich a({.frage = [](const QString &) { return false; }, .melde = [](const QString &, bool) {}});
        Veranstaltung v = mitGespeichertem(andererRechenwert(dtv2027()));
        QVERIFY(a.pruefe(v) && a.hinweise().size() == 1);
        QVERIFY(!a.pruefe(v) && a.hinweise().isEmpty());
    }

    // Frage in der Sprache der Oberfläche, Vermerk immer deutsch.
    void englisch()
    {
        if (!englischVerfuegbar())
            QSKIP("ohne Qt Linguist gebaut");
        richteSpracheEin(Oberflaechensprache::Englisch);
        Veranstaltung v = mitGespeichertem(andererRechenwert(dtv2027()));
        const Lauf l(v, true);
        QCOMPARE(l.fragen.size(), 1);
        QVERIFY2(!l.fragen[0].contains(QStringLiteral("gespeichert")) && !l.fragen[0].contains(QStringLiteral("Veranstaltung")), qPrintable(l.fragen[0]));
        QVERIFY(vermerktext(v).startsWith(QStringLiteral("Beim Öffnen: beim gespeicherten Regelstand")));
    }
};

QTEST_GUILESS_MAIN(TstRegelstandabgleich)
#include "tst_regelstandabgleich.moc"
