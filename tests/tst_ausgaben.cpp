// Ausgaben nach dem Rundenablauf (Prüfrunde 2 vom 31.12.2026): Druck, Webseite und Tablet der Turnierleitung sagen
// über dieselbe Runde dasselbe. Zweites Finale der Übrigen, Ausfälle vor der Runde, offene Stichrunde und eine
// Folgerunde, die nach einer Korrektur nicht mehr passt. Alle Personen und Turniere sind ERFUNDEN.
#include "druck/druck.h"
#include "html/htmlexport.h"
#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/vorstellung.h"
#include "server/antwortsprache.h"
#include "server/leitungsdaten.h"
#include "testregelwerk.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

const Regelwerk &regeln() { return tso("2027"); }

Turnier turnier(const std::string &art, const std::string &klasse, int starter, int wr)
{
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = art;
    t.turnierart = art == "FormationJMC" ? "JMC" : "Standard";
    t.turnierform = art == "Einzel" ? "OT" : "LT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = klasse;
    t.datum = "2027-03-06";
    t.taenze = {art == "Einzel" ? "Langsamer Walzer" : "Vortrag"};
    for (int i = 1; i <= wr; ++i)
        t.wertungsrichterIds.push_back(i);
    for (int i = 1; i <= starter; ++i) {
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    return t;
}

Veranstaltung mit(const Turnier &t)
{
    Veranstaltung v;
    v.titel = "Erfundener Abend";
    v.datumVon = v.datumBis = t.datum;
    v.regelwerk.tso = "2027";
    for (int id : t.wertungsrichterIds)
        v.wertungsrichter.push_back({id, std::string(1, char('A' + id - 1)), "Richter " + std::to_string(id), {"TSC Muster", "TBW", "GER"}, ""});
    for (const Meldung &m : t.meldungen) {
        Starter s;
        s.id = m.starterId;
        s.art = t.wettbewerbsart == "Einzel" ? StarterArt::Paar : StarterArt::Team;
        s.teamname = s.art == StarterArt::Team ? "Team " + std::to_string(s.id) : "";
        s.partner = {"Paul", "Probe" + std::to_string(s.id), "", ""};
        s.partnerin = {"Paula", "Probe" + std::to_string(s.id), "", ""};
        s.verein = {"Verein " + std::to_string(s.id), "TBW", "GER"};
        v.starter.push_back(s);
    }
    v.turniere = {t};
    return v;
}

// Je Starter so viele Kreuze wie angegeben, die ersten Wertungsrichter zuerst.
void kreuze(Runde &r, const std::vector<int> &summen)
{
    for (auto &tanz : r.wertungen)
        for (std::size_t s = 0; s < summen.size(); ++s)
            for (std::size_t w = 0; w < tanz[s].size(); ++w)
                tanz[s][w] = static_cast<int>(w) < summen[s] ? 1 : 0;
}

void faelltAus(Runde &r, int nr, Ausfallart art, const std::string &grund = {})
{
    Rundenausfall a;
    a.startnummer = nr;
    a.art = art;
    a.abTanz = 0;
    a.begruendung = grund;
    r.ausfaelle.push_back(a);
}

// Startnummern in Spalte `spalte` aller Zeilen eines Dokuments.
std::vector<int> nummern(const Dokument &d, int spalte)
{
    std::vector<int> n;
    for (const Abschnitt &a : d.abschnitte)
        for (const Zeile &z : a.zeilen)
            n.push_back(z.zellen.value(spalte).toInt());
    return n;
}
std::vector<int> nummern(const QJsonArray &a)
{
    std::vector<int> n;
    for (const QJsonValue &x : a)
        n.push_back(x["startnummer"].toInt());
    return n;
}
QString alles(const Dokument &d)
{
    QStringList l{d.fehler};
    for (const Abschnitt &a : d.abschnitte) {
        l << a.ueberschrift << a.kopfzeilen << a.hinweise;
        for (const Zeile &z : a.zeilen)
            l << z.zellen.join(u'|');
    }
    return l.join(u'\n');
}

QString rundenseite(const Veranstaltung &v)
{
    QTemporaryDir dir;
    for (const auto &[datei, inhalt] : planeHtmlExport(v, dir.path(), {}).dateien)
        if (inhalt.contains("id=\"t1-r1-"))
            return QString::fromUtf8(inhalt);
    return {};
}

// Kreuzrunde, nach der auch die Übrigen weitertanzen. `weiter`: so viele Gewählte.
struct ZweiteRunde {
    std::string art;
    std::vector<int> summen;
    int weiter = 0;
    QString ziel, zielImSatz, zweite, zweiteImSatz;
};
void zweiteRunden()
{
    QTest::addColumn<ZweiteRunde>("z");
    QTest::newRow("Formation") << ZweiteRunde{"Formation", {5, 5, 5, 4, 3, 2, 1, 1}, 5, "Großes Finale", "das Große Finale", "Kleines Finale", "das Kleine Finale"};
    QTest::newRow("JMC") << ZweiteRunde{"FormationJMC", {5, 5, 5, 5, 5, 5, 0, 0, 0, 0}, 6, "Endrunde", "die Endrunde", "Platzierungsrunde", "die Platzierungsrunde"};
}
std::vector<int> uebrige(const ZweiteRunde &z)
{
    std::vector<int> l;
    for (int nr = z.weiter + 1; nr <= static_cast<int>(z.summen.size()); ++nr)
        l.push_back(nr);
    return l;
}
// Vorrunde gewertet, beide Folgerunden angelegt, die der Übrigen läuft.
Veranstaltung getanzt(const ZweiteRunde &z)
{
    Turnier t = turnier(z.art, "Regionalliga", static_cast<int>(z.summen.size()), 5);
    std::string f;
    if (!legeErsteRundeAn(t, true, regeln(), &f))
        qFatal("%s", f.c_str());
    kreuze(t.runden[0], z.summen);
    if (!legeNaechsteRundeAn(t, 0, z.weiter, zielFuerSchnitt(t, 0, z.weiter, regeln()), regeln(), &f) || t.runden.size() != 3)
        qFatal("%s", f.c_str());
    t.runden[0].beendet = "2027-03-06T12:00:00";
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.runde = 1;
    t.ablauf.schritt = Ablaufschritt::Wertung;
    return mit(t);
}

} // namespace
Q_DECLARE_METATYPE(ZweiteRunde)

class TstAusgaben : public QObject
{
    Q_OBJECT

private slots:
    // Die Übrigen tanzten im Kleinen Finale bzw. in der Platzierungsrunde weiter.
    // R2-AG-1: Auf der Webseite standen sie als „ausgeschieden“.
    void zweiteRundeWebseite_data() { zweiteRunden(); }
    void zweiteRundeWebseite()
    {
        QFETCH(ZweiteRunde, z);
        const Veranstaltung v = getanzt(z);
        QCOMPARE(rundenDerUebrigen(v.turniere[0], 0), std::vector<int>{1});
        const QString html = rundenseite(v);
        QVERIFY(!html.isEmpty());
        const qsizetype oben = html.indexOf(QStringLiteral("weiter in ") + z.zielImSatz), unten = html.indexOf(QStringLiteral("weiter in ") + z.zweiteImSatz);
        QVERIFY2(!html.contains(QStringLiteral("ausgeschieden")), "ausgeschieden");
        QVERIFY(!html.contains(QStringLiteral("class=\"aus\"")));
        QVERIFY2(oben > 0 && unten > oben, qPrintable(QStringLiteral("Gruppen: %1, %2").arg(oben).arg(unten)));
        for (int nr : uebrige(z))
            QVERIFY(html.indexOf(QStringLiteral("id=\"t1-r1-%1\"").arg(nr)) > unten);
        QVERIFY(html.contains(QStringLiteral("%1 in %2").arg(uebrige(z).size()).arg(z.zweiteImSatz)));
    }
    // R2-AG-2: Die Qualifikationsübersicht nannte als Ziel der Gewählten die Runde der Übrigen.
    void zweiteRundeQualifikationsuebersicht_data() { zweiteRunden(); }
    void zweiteRundeQualifikationsuebersicht()
    {
        QFETCH(ZweiteRunde, z);
        const Dokument d = erzeuge(getanzt(z), {Liste::Qualifikationsuebersicht, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.abschnitte.size(), 1);
        QCOMPARE(d.abschnitte[0].ueberschrift, QStringLiteral("Vorrunde → ") + z.ziel);
        for (const Zeile &x : d.abschnitte[0].zeilen)
            QCOMPARE(x.zellen[4], x.zellen[0].toInt() <= z.weiter ? QStringLiteral("weiter") : z.zweite);
        QVERIFY2(d.abschnitte[0].kopfzeilen.join(u'|').contains(z.zweite.left(6)), qPrintable(d.abschnitte[0].kopfzeilen.join(u'|')));
    }
    // R2-MT-2: Am Tablet fehlten sie im Reiter „Zwischenstand“.
    void zweiteRundeTablet_data() { zweiteRunden(); }
    void zweiteRundeTablet()
    {
        QFETCH(ZweiteRunde, z);
        const Veranstaltung v = getanzt(z);
        const QJsonObject o = leitungTeil(v, v.turniere[0], QStringLiteral("zwischenstand"), 0);
        QCOMPARE(o["zweiteRunden"].toArray().size(), 1);
        const QJsonObject r = o["zweiteRunden"][0].toObject();
        QCOMPARE(r["rundenname"].toString(), z.zweite);
        QCOMPARE(r["ziel"].toString(), z.zweiteImSatz);
        QCOMPARE(nummern(r["zeilen"].toArray()), uebrige(z));
        QCOMPARE(o["ziel"].toString(), z.zielImSatz);
        QCOMPARE(o["qualifiziert"].toArray().size(), z.weiter);
        QVERIFY(o["ausgeschieden"].toArray().isEmpty());
        QVERIFY(englischeAntwort(o)["zweiteRunden"][0]["rundenname"].toString() != z.zweite);
    }

    // Ohne zweite Runde bleibt es bei „ausgeschieden“.
    void ohneZweiteRunde()
    {
        Turnier t = turnier("Einzel", "B", 9, 5);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        kreuze(t.runden[0], {5, 5, 5, 4, 4, 4, 2, 1, 0});
        QVERIFY2(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde, regeln(), &f), f.c_str());
        QVERIFY(rundenDerUebrigen(t, 0).empty());
        t.runden[0].beendet = "2027-03-06T12:00:00";
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 1;
        const Veranstaltung v = mit(t);
        const QString html = rundenseite(v);
        QVERIFY(html.contains(QStringLiteral("ausgeschieden")) && html.contains(QStringLiteral("class=\"aus\"")));
        const QJsonObject o = leitungTeil(v, t, QStringLiteral("zwischenstand"), 0);
        QCOMPARE(o["ziel"].toString(), QStringLiteral("die Endrunde"));
        QVERIFY(!o.contains("zweiteRunden") && !o.contains("warnung"));
        QCOMPARE(o["ausgeschieden"].toArray().size(), 3);
    }

    // R2-TL-1: Nach einer Korrektur ergab die Vorrunde ein anderes Feld als die angelegte Endrunde. Die Listen der Weitergekommenen
    // und Ausgeschiedenen kamen trotzdem ohne jeden Hinweis aus dem Drucker.
    void listenNachKorrektur_data()
    {
        QTest::addColumn<bool>("beendet");
        QTest::newRow("Runde beendet") << true;
        QTest::newRow("mit „Zurück“ wieder offen") << false;
    }
    void listenNachKorrektur()
    {
        QFETCH(bool, beendet);
        Turnier t = turnier("Einzel", "B", 9, 5);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        kreuze(t.runden[0], {5, 5, 5, 4, 4, 4, 2, 1, 0});
        t.runden[0].schnitt = 6;
        QVERIFY2(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde, regeln(), &f), f.c_str());
        t.runden[0].schnitt = 6;
        t.runden[0].beendet = beendet ? "2027-03-06T12:00:00" : "";
        const QList<Liste> listen{Liste::QualifiziertePaare, Liste::AusgeschiedenePaare, Liste::Qualifikationsuebersicht};
        const QString wort = QStringLiteral("Nicht aushängen oder ansagen");
        const auto pruefe = [&](bool warnt) {
            const Veranstaltung v = mit(t);
            for (Liste l : listen) {
                const Dokument d = erzeuge(v, {l, 0, 0});
                QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
                QCOMPARE(d.warnung.contains(wort), warnt);                                     // Vorschau
                QCOMPARE(d.abschnitte[0].kopfzeilen.join(u' ').contains(wort), warnt); // und auf dem Blatt
            }
            QCOMPARE(leitungTeil(v, t, QStringLiteral("zwischenstand"), 0)["warnung"].toString().contains(wort), warnt);
        };
        pruefe(false);
        kreuze(t.runden[0], {5, 5, 5, 4, 4, 2, 4, 1, 0}); // Nr. 7 statt Nr. 6
        pruefe(true);
        Druckauftrag en{Liste::QualifiziertePaare, 0, 0};
        en.sprache = DruckSprache::Englisch;
        const Dokument d = erzeuge(mit(t), en);
        QVERIFY2(!d.abschnitte[0].kopfzeilen.join(u' ').contains(wort) && !d.abschnitte[0].kopfzeilen.isEmpty(), qPrintable(d.abschnitte[0].kopfzeilen.join(u' ')));
        t.runden[1].feldBehalten = {1, 2, 3, 4, 5, 7}; // mit Begründung behalten: der erlaubte Weg
        pruefe(false);
    }

    // R2-MT-1: Wer vor der Runde ausgefallen oder disqualifiziert ist, stand weiter in Vorstellung und Startfolge, und die ausgeloste
    // Folge ging verloren, sobald jemand fehlte.
    void startfolgeOhneAusgefallene()
    {
        Turnier t = turnier("Formation", "Regionalliga", 8, 5);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        Runde &r = t.runden[0];
        r.auslosung.gruppen = {{{5}, {2}, {8}, {1}, {7}, {3}, {6}, {4}}};
        r.auslosung.herkunft = Losherkunft::Ausgelost;
        r.auslosung.jeTanz = true;
        faelltAus(r, 8, Ausfallart::NichtAngetreten);
        faelltAus(r, 3, Ausfallart::Disqualifikation, "erfundener Grund");
        const std::vector<int> folge{5, 2, 1, 7, 6, 4};
        const Vorstellung vor = vorstellung(t, 0);
        QCOMPARE(vor.startnummern, folge);
        QVERIFY(vor.aufrufreihenfolge);
        const Veranstaltung v = mit(t);
        QCOMPARE(nummern(erzeuge(v, {Liste::Vorstellungsliste, 0, 0}), 0), folge);

        const Dokument gruppen = erzeuge(v, {Liste::AuslosungGruppen, 0, 0});
        QCOMPARE(nummern(gruppen, 1), folge);
        QCOMPARE(nummern(gruppen, 0), (std::vector<int>{1, 2, 3, 4, 5, 6})); // Positionen ohne Lücke
        const Dokument paare = erzeuge(v, {Liste::AuslosungPaare, 0, 0});
        QCOMPARE(nummern(paare, 0), (std::vector<int>{1, 2, 4, 5, 6, 7}));
        for (const Zeile &z : paare.abschnitte[0].zeilen) // dieselbe Position wie in der Liste nach Gruppen
            QCOMPARE(z.zellen.back().toInt(), static_cast<int>(std::find(folge.begin(), folge.end(), z.zellen[0].toInt()) - folge.begin()) + 1);

        const QJsonObject los = leitungTeil(v, t, QStringLiteral("auslosung"), 0);
        std::vector<int> tablet;
        for (const QJsonValue &g : los["taenze"][0]["gruppen"].toArray()) {
            QCOMPARE(g.toArray().size(), 1);
            tablet.push_back(g[0].toInt());
        }
        QCOMPARE(tablet, folge);
        QCOMPARE(nummern(leitungTeil(v, t, QStringLiteral("vorstellung"), 0)["zeilen"].toArray()), folge);
        for (Liste l : {Liste::Vorstellungsliste, Liste::AuslosungGruppen, Liste::AuslosungPaare}) // Datenschutz: kein Grund
            QVERIFY(!alles(erzeuge(v, {l, 0, 0})).contains(QStringLiteral("erfundener Grund")));
    }
    void gruppenOhneAusgefallene()
    {
        Turnier t = turnier("Einzel", "B", 9, 5);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        Runde &r = t.runden[0];
        r.auslosung.gruppen = {{{1, 4, 7, 9}, {2, 3, 5, 6, 8}}};
        r.auslosung.herkunft = Losherkunft::Ausgelost;
        r.auslosung.jeTanz = true;
        faelltAus(r, 7, Ausfallart::Disqualifikation, "erfundener Grund");
        const Veranstaltung v = mit(t);
        QCOMPARE(leitungTeil(v, t, QStringLiteral("auslosung"), 0)["taenze"][0]["gruppen"].toArray(), (QJsonArray{QJsonArray{1, 4, 9}, QJsonArray{2, 3, 5, 6, 8}}));
        const Dokument d = erzeuge(v, {Liste::AuslosungPaare, 0, 0});
        QCOMPARE(nummern(d, 0), (std::vector<int>{1, 2, 3, 4, 5, 6, 8, 9}));
        for (const Zeile &z : d.abschnitte[0].zeilen)
            QCOMPARE(z.zellen.back().toInt(), QList<int>({1, 4, 9}).contains(z.zellen[0].toInt()) ? 1 : 2);
    }

    // Gegenprüfung zu R2-MT-1: Fiel das einzige Paar einer Gruppe aus, rückten am Tablet die Gruppen dahinter auf, auf dem Papier nicht.
    void gruppennummerBleibtNachAusfall()
    {
        Turnier t = turnier("Einzel", "B", 9, 5);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        Runde &r = t.runden[0];
        r.auslosung.gruppen = {{{7}, {1, 2, 3, 4}, {5, 6, 8, 9}}};
        r.auslosung.herkunft = Losherkunft::Ausgelost;
        r.auslosung.jeTanz = true;
        faelltAus(r, 7, Ausfallart::NichtAngetreten);
        const QJsonArray g = leitungTeil(mit(t), t, QStringLiteral("auslosung"), 0)["taenze"][0]["gruppen"].toArray();
        QCOMPARE(g, (QJsonArray{QJsonArray{}, QJsonArray{1, 2, 3, 4}, QJsonArray{5, 6, 8, 9}}));
    }

    // R2-MT-2: Der Reiter „Vorstellung“ nannte immer die Endrunde oder alle Starter, auch wenn eine andere Runde lief.
    void vorstellungJeRunde()
    {
        Turnier t = turnier("Einzel", "B", 9, 5);
        QCOMPARE(leitungTeil(mit(t), t, QStringLiteral("vorstellung"), -1)["grundlage"].toString(), QStringLiteral("alle Starter"));
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        faelltAus(t.runden[0], 9, Ausfallart::NichtAngetreten);
        kreuze(t.runden[0], {5, 5, 5, 4, 4, 4, 2, 1, 0});
        QVERIFY2(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde, regeln(), &f), f.c_str());
        const Veranstaltung v = mit(t);
        const QJsonObject vorrunde = leitungTeil(v, t, QStringLiteral("vorstellung"), 0), endrunde = leitungTeil(v, t, QStringLiteral("vorstellung"), 1);
        QCOMPARE(vorrunde["grundlage"].toString(), QStringLiteral("Vorrunde"));
        QCOMPARE(vorrunde["runde"].toInt(), 0);
        QCOMPARE(nummern(vorrunde["zeilen"].toArray()), (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8}));
        QCOMPARE(endrunde["grundlage"].toString(), QStringLiteral("Endrunde"));
        QCOMPARE(nummern(endrunde["zeilen"].toArray()), (std::vector<int>{1, 2, 3, 4, 5, 6}));
        QCOMPARE(englischeAntwort(endrunde)["grundlage"].toString(), QStringLiteral("Final"));
        t.ablauf.runde = 0; // ohne Wahl die laufende Runde
        QCOMPARE(leitungTeil(mit(t), t, QStringLiteral("vorstellung"), -1)["runde"].toInt(), 0);
    }

    // R2-MT-3: Solange die angesetzte Stichrunde um Platz 1 offen war, sperrte die Siegerehrungsliste, das Tablet zeigte zwei erste
    // Plätze ohne Hinweis.
    void offeneStichrunde()
    {
        Turnier t = turnier("Einzel", "B", 4, 3);
        t.taenze = {"Langsamer Walzer", "Tango"};
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, regeln(), &f), f.c_str());
        t.runden.back().art = Rundenart::Endrunde;
        t.runden.resize(1);
        t.runden[0].wertungen = {{{1, 1, 2}, {2, 2, 1}, {3, 3, 3}, {4, 4, 4}}, {{2, 2, 1}, {1, 1, 2}, {3, 3, 3}, {4, 4, 4}}};
        const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln());
        QVERIFY2(a.moeglich, a.grund.c_str());
        const auto ergebnis = [&] { return leitungTeil(mit(t), t, QStringLiteral("ergebnis"), -1); };
        QVERIFY(!ergebnis().contains("warnung"));
        QVERIFY2(legeStichrundeAn(t, a, "2027-03-06T15:00:00", "Veranstalter", regeln(), &f), f.c_str());
        const QString sperre = erzeuge(mit(t), {Liste::Siegerehrungsliste, 0}).fehler;
        QVERIFY(!sperre.isEmpty());
        const QJsonObject o = ergebnis();
        QCOMPARE(o["warnung"].toString(), sperre); // derselbe Grund wie auf dem Papier
        QCOMPARE(nummern(o["stichrunden"][0]["zeilen"].toArray()), (std::vector<int>{1, 2}));
        QCOMPARE(o["stichrunden"][0]["taenze"].toArray(), (QJsonArray{"Langsamer Walzer", "Tango"}));
        QVERIFY(englischeAntwort(o)["warnung"].toString() != sperre);
        for (auto &tanz : t.stichrunden[0].wertungen)
            tanz = {{1, 1, 1}, {2, 2, 2}};
        QVERIFY(!ergebnis().contains("warnung") && !ergebnis().contains("stichrunden"));
        QCOMPARE(erzeuge(mit(t), {Liste::Siegerehrungsliste, 0}).fehler, QString());
    }

    // Gemeinsam getanzt: Quittung und Abrechnung nennen Turnier und Betrag des Ursprungsturniers. Befund KW3-2 vom 1.1.2027.
    void startgeldbelegeImKombiniertenTurnier()
    {
        Veranstaltung v = mit(turnier("Einzel", "A", 2, 3));
        v.turniere.push_back(turnier("Einzel", "S", 0, 3));
        v.turniere[0].titel = "Beispiel A";
        v.turniere[0].startgeld = 1500;
        v.turniere[1].id = 2;
        v.turniere[1].titel = "Beispiel S";
        v.turniere[1].startgeld = 2000;
        v.turniere[1].nachmeldezuschlag = 700;
        v.turniere[1].meldungen = {v.turniere[0].meldungen[1]};
        v.turniere[1].meldungen[0].status = Meldestatus::Nachgemeldet;
        v.turniere[0].meldungen.pop_back();
        QCOMPARE(kombiniere(v, 1, 2, "Lena Sportwart", ""), std::string());
        const auto zeile = [](const Dokument &d, const QString &abschnitt, int nr) {
            for (const Abschnitt &a : d.abschnitte)
                if (a.ueberschrift == abschnitt)
                    return a.zeilen.value(nr).zellen.join(u'|');
            return QString();
        };
        const QString beleg = zeile(startgeldquittung(v, 2), QStringLiteral("Meldungen"), 0);
        QVERIFY2(beleg.contains(QStringLiteral("Beispiel S")) && beleg.contains(QStringLiteral("27,00")) && beleg.contains(QStringLiteral("Nachmeldezuschlag")),
                 qPrintable(beleg));
        const Dokument d = startgeldabrechnung(v);
        const QString a = zeile(d, QStringLiteral("Je Turnier"), 0), s = zeile(d, QStringLiteral("Je Turnier"), 1);
        QVERIFY2(a.contains(QStringLiteral("Beispiel A")) && a.contains(QStringLiteral("15,00")), qPrintable(a));
        QVERIFY2(s.contains(QStringLiteral("Beispiel S")) && s.contains(QStringLiteral("27,00")), qPrintable(s));
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    TstAusgaben t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_ausgaben.moc"
