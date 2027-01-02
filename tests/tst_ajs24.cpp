// AJS 24 im Turnier (docs/wdsf-ajs24.md): Regeldatei, Runden, Ausfälle, Speichern
// und der Schutz laufender Turniere mit AJS 3.0. Die reine Rechnung prüft
// tst_ajsskating. Alle Daten erfunden.
#include "testregelwerk.h"

#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

using namespace tz;

namespace {

QByteArray inhalt(const QString &pfad)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("Regeldatei nicht lesbar");
    return f.readAll();
}
QByteArray neu() { return inhalt(QStringLiteral(TZ_REGELWERK_ORDNER "/wdsf-2027.json")); }
QByteArray revision9() { return inhalt(QStringLiteral(TZ_REVISION9)); }
QByteArray revision8() { return inhalt(QStringLiteral(TZ_REVISION8)); }

const Regelwerk &wdsf()
{
    meldeTestRegelwerkeAn();
    const Regelwerk *r = findeRegelwerk(Verband::WDSF, "2027");
    if (!r)
        qFatal("WDSF 2027 nicht geladen");
    return *r;
}

struct Aufbau {
    Veranstaltung v;
    Turnier t;
};

// Turnier mit `paare` Paaren (Startnummern ab 11) und `richter` Wertungsrichtern (IDs ab 1, Kennung A …).
Aufbau aufbau(int paare, int richter, const std::string &form = "WDSF WM", std::vector<std::string> taenze = {"Samba", "Rumba"})
{
    Aufbau a;
    a.v.titel = "AJS-24-Test (erfunden)";
    a.v.datumVon = "2027-02-01";
    a.v.regelwerk.wdsf = "2027";
    a.t.id = 1;
    a.t.turnierform = form;
    a.t.startgruppe = "Adult";
    a.t.taenze = std::move(taenze);
    for (int i = 1; i <= richter; ++i) {
        a.t.wertungsrichterIds.push_back(i);
        a.v.wertungsrichter.push_back({i, std::string(1, static_cast<char>('A' + i - 1)), "WR " + std::to_string(i), {}, {}});
    }
    for (int i = 0; i < paare; ++i) {
        Meldung m;
        m.starterId = m.startnummer = 11 + i;
        a.t.meldungen.push_back(m);
    }
    return a;
}

// Hängt eine Runde mit allen Paaren an und stellt sie auf die Vorgabe des Regelwerks um.
void runde(Aufbau &a, Rundenart art, int kreuze, const std::string &fassung = {})
{
    Runde r;
    r.art = art;
    r.zuQualifizieren = kreuze;
    for (const Meldung &m : a.t.meldungen)
        r.startnummern.push_back(m.startnummer);
    a.t.runden.push_back(r);
    normalisiere(a.t);
    std::string f;
    QVERIFY2(stelleRundeAufAjsUm(a.t, static_cast<int>(a.t.runden.size()) - 1, wdsf(), &f, fassung), f.c_str());
}

// Alle Wertungsrichter geben dem Paar an Stelle i in allen Tänzen und Spalten werte[i].
void werteGleich(Turnier &t, int ri, const std::vector<int> &werte)
{
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    for (int d = 0; d < static_cast<int>(effektiveTaenze(t, r).size()); ++d)
        for (int id : t.wertungsrichterIds)
            for (std::size_t i = 0; i < r.startnummern.size(); ++i)
                setzeAjsWerte(r.ajs, d, r.startnummern[i], id, std::vector<int>(ajsSpalten(r.ajs, d).size(), werte[i]));
}

std::vector<int> nummern(const AjsAuswertung &e)
{
    std::vector<int> l;
    for (std::size_t i : e.rangfolge)
        l.push_back(e.paare[i].startnummer);
    return l;
}

QJsonObject ohne(QJsonObject o, const QStringList &felder)
{
    for (const QString &f : felder)
        o.remove(f);
    return o;
}

// Alles aus `a` steht unverändert in `n`; hinzukommen darf etwas. Listen behalten ihre Reihenfolge. Leer = in Ordnung.
QString geaendert(const QJsonValue &a, const QJsonValue &n, const QString &pfad)
{
    static const QStringList texte{QStringLiteral("kommentar"), QStringLiteral("hinweis"), QStringLiteral("quelle"), QStringLiteral("bezeichnung"), QStringLiteral("revision"), QStringLiteral("stand"), QStringLiteral("offen"),
                                   QStringLiteral("pauseZwischenRunden")}; // Fundstelle, berichtigt mit Revision 15
    if (a.isObject() && n.isObject()) {
        QJsonObject ao = a.toObject();
        const QJsonObject no = n.toObject();
        if (ao.value(QStringLiteral("ermessen")).toBool() && no.value(QStringLiteral("ermessen")).toBool()) { // Revision 14
            QJsonArray formen;
            for (const QJsonValue &f : ao.value(QStringLiteral("formen")).toArray())
                if (f.toString() != QStringLiteral("WDSF PD Super Grand Prix"))
                    formen.append(f);
            ao[QStringLiteral("formen")] = formen;
        }
        for (auto i = ao.begin(); i != ao.end(); ++i)
            if (!texte.contains(i.key()))
                if (const QString f = geaendert(i.value(), no.value(i.key()), pfad + u'.' + i.key()); !f.isEmpty())
                    return f;
        return {};
    }
    if (a.isArray() && n.isArray()) {
        const QJsonArray al = a.toArray(), nl = n.toArray();
        qsizetype j = 0;
        for (qsizetype i = 0; i < al.size(); ++i, ++j) {
            if (pfad.endsWith(QLatin1String(".startgruppen"))) // nur zur Auswahl, ohne Reihenfolge
                j = 0;
            while (j < nl.size() && !geaendert(al[i], nl[j], pfad).isEmpty())
                ++j;
            if (j >= nl.size())
                return QStringLiteral("%1[%2]").arg(pfad).arg(i);
        }
        return {};
    }
    return a == n ? QString() : pfad;
}

} // namespace

class TstAjs24 : public QObject
{
    Q_OBJECT
private slots:
    void regeldatei()
    {
        const AjsRegeln &g = wdsf().regeln.ajs;
        QCOMPARE(g.fassung, std::string("24"));
        QVERIFY(ajsMitSkating(g));
        QCOMPARE(g.schritt, 10);
        QCOMPARE(g.abzug, std::string("keiner"));
        QVERIFY(g.toleranzen.empty() && g.wertungsrichter.empty());
        QCOMPARE(ajsKriterienvorgabe(g, "WDSF Grand Slam", "viertelfinale"), 1);
        QCOMPARE(ajsKriterienvorgabe(g, "WDSF Grand Slam", "halbfinale"), 2);
        QCOMPARE(ajsKriterienvorgabe(g, "WDSF World Open", "halbfinale"), 1);
        QCOMPARE(ajsKriterienvorgabe(g, "WDSF World Open", "finale"), 2);
        // Rundreise über die gespeicherte Runde: nichts geht verloren.
        AjsRegeln zurueck;
        QStringList f;
        QVERIFY2(leseAjsRegeln(ajsRegelnJson(g), zurueck, &f), qPrintable(f.join(u'\n')));
        QCOMPARE(ajsRegelnJson(zurueck), ajsRegelnJson(g));
        // Felder von AJS 3.0 haben hier keine Bedeutung und werden abgelehnt oder gemeldet, nie still übergangen.
        QJsonObject falsch = ajsRegelnJson(g);
        falsch["toleranzen"] = QJsonArray{100};
        QStringList w;
        f.clear();
        const bool ok = leseAjsRegeln(falsch, zurueck, &f, QStringLiteral("x"), &w);
        QVERIFY(!ok || !w.isEmpty());
        falsch = ajsRegelnJson(g);
        falsch["komponenten"] = QJsonArray{falsch["komponenten"].toArray().first()};
        QVERIFY(!leseAjsRegeln(falsch, zurueck, &f));
    }

    // Revision 10 ergänzt nur: Abläufe, Wertungen, Arten und Rundenregeln der Revision 9 stehen unverändert darin.
    // Ausgenommen ist die Entscheidung des Nutzers vom 2026-12-30 (Revision 14): PD Super Grand Prix nicht mehr nach Ermessen.
    void revision10ErgaenztNur()
    {
        const QJsonValue a = QJsonDocument::fromJson(revision9()).object(), n = QJsonDocument::fromJson(neu()).object();
        QCOMPARE(a["revision"].toInt(), 9);
        QCOMPARE(geaendert(a, n, QStringLiteral("regelwerk")), QString());
        QVERIFY(!geaendert(n, a, QStringLiteral("regelwerk")).isEmpty()); // die Prüfung findet Unterschiede
    }

    // Revision 9 ändert nur AJS und die Zahl der Wertungsrichter; AJS 3.0 steht unverändert daneben.
    void revisionAendertNurAjs()
    {
        const QJsonObject n = QJsonDocument::fromJson(revision9()).object(), a = QJsonDocument::fromJson(revision8()).object();
        const QJsonObject nr = n["regeln"].toObject(), ar = a["regeln"].toObject();
        QCOMPARE(nr["ajsWeitere"].toArray().size(), 1);
        QCOMPARE(nr["ajsWeitere"].toArray().first().toObject(), ar["ajs"].toObject());
        const QStringList ajs{QStringLiteral("ajs"), QStringLiteral("ajsWeitere"), QStringLiteral("offen")};
        QCOMPARE(ohne(nr, ajs), ohne(ar, ajs));
        // World Open: gleicher Ablauf, nur der Kommentar nennt die Toleranz jetzt als Sache von AJS 3.0.
        const QJsonObject nl = n["ablaeufe"].toObject(), al = a["ablaeufe"].toObject();
        const QString wo = QStringLiteral("einzel-world-open");
        QCOMPARE(ohne(nl, {wo}), ohne(al, {wo}));
        QCOMPARE(ohne(nl[wo].toObject(), {QStringLiteral("kommentar")}), ohne(al[wo].toObject(), {QStringLiteral("kommentar")}));
        const QStringList oben{QStringLiteral("regeln"), QStringLiteral("revision"), QStringLiteral("stand"), QStringLiteral("bausteine"), QStringLiteral("ablaeufe"), QStringLiteral("hinweis"),
                               QStringLiteral("wertungen"), QStringLiteral("wettbewerbsarten")};
        QCOMPARE(ohne(n, oben), ohne(a, oben));
        QCOMPARE(ohne(n["wertungen"].toObject(), {QStringLiteral("ajs")}), ohne(a["wertungen"].toObject(), {QStringLiteral("ajs")}));
        // Formation, Solo, Synchro: ganz unverändert. Einzel: nur Wertungsrichterzahlen.
        const QJsonArray nw = n["wettbewerbsarten"].toArray(), aw = a["wettbewerbsarten"].toArray();
        QCOMPARE(nw.size(), aw.size());
        for (int i = 1; i < nw.size(); ++i)
            QCOMPARE(nw[i].toObject(), aw[i].toObject());
        QCOMPARE(ohne(nw[0].toObject(), {QStringLiteral("turnierformen")}), ohne(aw[0].toObject(), {QStringLiteral("turnierformen")}));
        const QJsonArray nf = nw[0].toObject()["turnierformen"].toArray(), af = aw[0].toObject()["turnierformen"].toArray();
        QCOMPARE(nf.size(), af.size());
        const QStringList wr{QStringLiteral("wertungsrichterZulaessig"), QStringLiteral("wertungsrichterSoll"), QStringLiteral("kommentar")};
        for (int i = 0; i < nf.size(); ++i) {
            QCOMPARE(ohne(nf[i].toObject(), wr), ohne(af[i].toObject(), wr));
            for (const auto &z : af[i].toObject()["wertungsrichterZulaessig"].toArray())
                QVERIFY(nf[i].toObject()["wertungsrichterZulaessig"].toArray().contains(z));
        }
    }

    void eingabe()
    {
        const AjsRegeln &g = wdsf().regeln.ajs;
        QCOMPARE(ajsWertAusEingabe("91", g), 910);
        QCOMPARE(ajsWertAusEingabe("9,1", g), 910);
        QCOMPARE(ajsWertAusEingabe("9", g), 900);
        QCOMPARE(ajsWertAusEingabe("10", g), 1000);
        QCOMPARE(ajsWertAusEingabe("100", g), 1000);
        QCOMPARE(ajsWertAusEingabe("1,00", g), 100);
        QCOMPARE(ajsWertAusEingabe("100"), 100); // AJS 3.0 wie bisher
        QCOMPARE(ajsWertText(910, g), std::string("9,1"));
        QVERIFY(pruefeAjsWert(910, g).empty());
        QVERIFY(!pruefeAjsWert(875, g).empty());
        QVERIFY(!pruefeAjsWert(1010, g).empty());
        QVERIFY(!pruefeAjsWert(90, g).empty());
    }

    void spalten()
    {
        Aufbau a = aufbau(6, 5);
        runde(a, Rundenart::Endrunde, 0);
        const AjsRunde &r = a.t.runden[0].ajs;
        QCOMPARE(r.gruppen, (std::vector<std::vector<int>>{{1, 2, 3, 4, 5}}));
        QCOMPARE(r.kriterien, 2);
        const auto kuerzel = [](const std::vector<AjsSpalte> &l) {
            std::string s;
            for (const AjsSpalte &x : l)
                s += x.kuerzel + " ";
            return s;
        };
        QCOMPARE(kuerzel(ajsSpalten(r, 0)), std::string("TQ+PS MM+CP ")); // Gruppentanz
        QCOMPARE(kuerzel(ajsSpalten(r, 1)), std::string("TQ MM PS CP ")); // Solotanz
        AjsRunde eins = r;
        eins.kriterien = 1;
        QCOMPARE(kuerzel(ajsSpalten(eins, 0)), std::string("TQ+MM+PS+CP "));
        QCOMPARE(kuerzel(ajsSpalten(eins, 1)), std::string("TQ MM PS CP "));
    }

    // World Open: 24er Runde Kreuze, 12er Runde absolut mit einem Kriterium.
    void geltung()
    {
        Turnier t;
        t.startgruppe = "Adult";
        t.turnierform = "WDSF World Open";
        QVERIFY(!ajsVorgesehen(wdsf(), t, 24, false).vorgesehen);
        QVERIFY(ajsVorgesehen(wdsf(), t, 12, false).vorgesehen);
        // Entscheidung des Nutzers vom 2026-12-30: PD Super Grand Prix absolut, PD Open nach Skating.
        t.startgruppe = "PD Adult";
        t.turnierform = "WDSF PD Super Grand Prix";
        QVERIFY(!ajsVorgesehen(wdsf(), t, 24, false).vorgesehen);
        QVERIFY(ajsVorgesehen(wdsf(), t, 12, false).vorgesehen && ajsVorgesehen(wdsf(), t, 6, true).vorgesehen);
        for (const char *form : {"WDSF PD Open", "WDSF PD World Cup"}) {
            t.turnierform = form;
            QVERIFY2(!ajsVorgesehen(wdsf(), t, 6, true).vorgesehen, form);
        }
        t.startgruppe = "Adult";
        t.turnierform = "WDSF WM";
        QVERIFY(ajsVorgesehen(wdsf(), t, 24, false).vorgesehen);
        QVERIFY(!ajsVorgesehen(wdsf(), t, 48, false).vorgesehen);
        Aufbau a = aufbau(12, 5, "WDSF World Open");
        runde(a, Rundenart::Zwischenrunde, 6);
        QCOMPARE(a.t.runden[0].ajs.kriterien, 1);
        // Gerade Zahl: Hinweis, keine Sperre.
        QVERIFY(ajsWertungsrichterHinweis(wdsf(), a.t).empty());
        Aufbau gerade = aufbau(12, 10, "WDSF World Open");
        QVERIFY(!ajsWertungsrichterHinweis(wdsf(), gerade.t).empty());
        runde(gerade, Rundenart::Zwischenrunde, 6);
        QVERIFY(pruefeAjsFestlegung(gerade.t, gerade.t.runden[0]).empty());
    }

    // R2-WR-3: Die erste Runde galt allein nach der Paarzahl als Viertel- oder Halbfinale und wurde absolut gewertet, obwohl
    // beide erst folgen (Rules E.8.1.1, Rundentabelle der WDSF). Bis 11 Paare ist die erste Runde das Halbfinale.
    void ersteRundeNachRundenplan_data()
    {
        QTest::addColumn<QString>("form");
        QTest::addColumn<int>("paare");
        QTest::addColumn<int>("weiter");
        QTest::addColumn<bool>("absolut");
        for (const char *form : {"WDSF WM", "WDSF Grand Slam", "WDSF World Open"}) {
            const auto zeile = [form](int paare, int weiter, bool absolut) {
                QTest::newRow(qPrintable(QStringLiteral("%1, %2 Paare").arg(QLatin1String(form)).arg(paare))) << QString::fromLatin1(form) << paare << weiter << absolut;
            };
            zeile(6, 0, true);
            zeile(7, 6, true);
            zeile(11, 6, true);
            zeile(12, 10, false);
            zeile(13, 10, false);
            zeile(18, 12, false);
            zeile(19, 16, false);
            zeile(24, 18, false);
            zeile(25, 20, false);
        }
    }

    void ersteRundeNachRundenplan()
    {
        QFETCH(QString, form);
        QFETCH(int, paare);
        QFETCH(int, weiter);
        QFETCH(bool, absolut);
        Aufbau a = aufbau(paare, 9, form.toStdString());
        std::string f;
        QVERIFY2(legeErsteRundeAn(a.t, false, wdsf(), &f), f.c_str());
        if (weiter)
            QCOMPARE(a.t.runden[0].zuQualifizieren, weiter);
        QCOMPARE(istAjsRunde(a.t.runden[0]), absolut);
        QCOMPARE(ajsVorgesehen(wdsf(), a.t, 0).vorgesehen, absolut);
    }

    // Fehlermeldung vom 2026-12-31: Im Halbfinale der World Open verlangte die Eingabe Kreuze statt Werte. Bei Gleichstand am
    // Schnitt kommen alle weiter; ab 15 Paaren galt die Runde als Viertelfinale, obwohl danach das Finale kommt.
    void worldOpenHalbfinaleNachGleichstand_data()
    {
        QTest::addColumn<QString>("form");
        QTest::addColumn<int>("gemeldet");
        QTest::addColumn<int>("weiter");
        QTest::addColumn<int>("vorgabe");
        QTest::addColumn<bool>("absolut");
        QTest::addColumn<QString>("name");
        const QString wo = QStringLiteral("WDSF World Open"), hf = QStringLiteral("Halbfinale"), vf = QStringLiteral("Viertelfinale");
        QTest::newRow("12 Paare") << wo << 18 << 12 << 6 << true << hf;
        QTest::newRow("14 Paare") << wo << 18 << 14 << 6 << true << hf;
        QTest::newRow("15 Paare") << wo << 18 << 15 << 6 << true << hf;
        QTest::newRow("17 Paare") << wo << 18 << 17 << 6 << true << hf;
        QTest::newRow("Super Grand Prix") << QStringLiteral("WDSF Super Grand Prix") << 18 << 15 << 6 << true << hf;
        // Danach folgt erst das Halbfinale: weiter Kreuze.
        QTest::newRow("Viertelfinale") << wo << 24 << 18 << 12 << false << vf;
        QTest::newRow("ohne absolute Wertung") << QStringLiteral("WDSF World Cup") << 18 << 15 << 6 << false << hf;
    }

    void worldOpenHalbfinaleNachGleichstand()
    {
        QFETCH(QString, form);
        QFETCH(int, gemeldet);
        QFETCH(int, weiter);
        QFETCH(int, vorgabe);
        QFETCH(bool, absolut);
        QFETCH(QString, name);
        Aufbau a = aufbau(gemeldet, 9, form.toStdString());
        std::string f;
        QVERIFY2(legeErsteRundeAn(a.t, false, wdsf(), &f), f.c_str());
        Runde &r = a.t.runden[0];
        QVERIFY(!istAjsRunde(r));
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen.assign(r.startnummern.size(), 1);
        std::fill_n(r.kreuzsummen.begin(), weiter, 9);
        QVERIFY2(legeNaechsteRundeAn(a.t, 0, weiter, Rundenart::Zwischenrunde, wdsf(), &f), f.c_str());
        const Runde &z = a.t.runden[1];
        QCOMPARE(z.zuQualifizieren, vorgabe);
        QCOMPARE(istAjsRunde(z), absolut);
        QCOMPARE(QString::fromStdString(rundenName(a.t, 1)), name);
        QCOMPARE(ajsVorgesehen(wdsf(), a.t, 1).vorgesehen, absolut);
        if (absolut)
            QCOMPARE(z.ajs.kriterien, 1); // Halbfinale: ein Kriterium je Gruppentanz
    }

    // Prüfrunde 3, WC3-1: Reicht der Gleichstand an der Grenze bis zum letzten Paar, kommen alle weiter, sonst nie.
    void gleichstandBisZumLetzten()
    {
        for (const auto &[paare, grenze, art] : {std::tuple{12, 10, Rundenart::Zwischenrunde}, std::tuple{8, 6, Rundenart::Endrunde}}) {
            Aufbau a = aufbau(paare, 3);
            runde(a, Rundenart::Zwischenrunde, grenze);
            // Das letzte Kreuz gibt jeder Wertungsrichter einem anderen der letzten drei Paare.
            Runde &r = a.t.runden[0];
            for (int d = 0; d < static_cast<int>(a.t.taenze.size()); ++d)
                for (int id : a.t.wertungsrichterIds)
                    for (int i = 0; i < paare; ++i)
                        setzeAjsWerte(r.ajs, d, r.startnummern[static_cast<std::size_t>(i)], id,
                                      std::vector<int>(ajsSpalten(r.ajs, d).size(), i < grenze - 1 ? 950 - 10 * i : i == grenze - 2 + id ? 750 : 700));
            std::string f;
            QVERIFY2(legeFolgerundeNachAjsAn(a.t, 0, paare, art, wdsf(), &f), f.c_str());
            QCOMPARE(a.t.runden.size(), std::size_t(2));
            QCOMPARE(a.t.runden[1].startnummern.size(), static_cast<std::size_t>(paare));
            // Gegenprüfung, N4: Löst eine Korrektur den Gleichstand auf, passt die angelegte Runde nicht mehr.
            Runde &vorige = a.t.runden[0];
            vorige.schnitt = paare;
            vorige.beendet = "2027-03-06T10:00:00";
            QVERIFY(!feldNachKorrekturOffen(a.t, 0, wdsf()));
            for (int d = 0; d < static_cast<int>(a.t.taenze.size()); ++d)
                setzeAjsWerte(vorige.ajs, d, vorige.startnummern.back(), 3, std::vector<int>(ajsSpalten(vorige.ajs, d).size(), 650));
            for (int d = 0; d < static_cast<int>(a.t.taenze.size()); ++d)
                setzeAjsWerte(vorige.ajs, d, vorige.startnummern[static_cast<std::size_t>(grenze) - 1], 3, std::vector<int>(ajsSpalten(vorige.ajs, d).size(), 800));
            QVERIFY(feldNachKorrekturOffen(a.t, 0, wdsf()));
            QVERIFY(!folgefeldWarnung(a.t, 0, wdsf()).empty());
            a.t.runden[1].feldBehalten = a.t.runden[1].startnummern; // mit Begründung behalten
            QVERIFY(!feldNachKorrekturOffen(a.t, 0, wdsf()));
        }
        Aufbau b = aufbau(12, 3);
        runde(b, Rundenart::Zwischenrunde, 10);
        werteGleich(b.t, 0, {900, 890, 880, 870, 860, 850, 840, 830, 820, 810, 700, 700}); // gleich erst hinter der Grenze
        std::string f;
        QVERIFY(!legeFolgerundeNachAjsAn(b.t, 0, 12, Rundenart::Zwischenrunde, wdsf(), &f));
        QVERIFY2(f.find("Gleichstand an der Grenze von 10 Paaren") != std::string::npos, f.c_str());
        QCOMPARE(b.t.runden.size(), std::size_t(1));
        // Ohne Zielzahl (G-V11) gibt es keine Grenze, an der alle gleich stehen könnten: Alle weiter geht auch bei Gleichstand nicht.
        b.t.runden[0].zuQualifizieren = 0;
        QVERIFY(!legeFolgerundeNachAjsAn(b.t, 0, 12, Rundenart::Zwischenrunde, wdsf(), &f));
        QCOMPARE(b.t.runden.size(), std::size_t(1));
    }

    // Halbfinale mit Kreuzen, Finale mit Plätzen, Gesamtergebnis, Speichern und Laden.
    void turnier()
    {
        Aufbau a = aufbau(8, 3);
        runde(a, Rundenart::Zwischenrunde, 6);
        Runde *hf = &a.t.runden[0];
        QCOMPARE(hf->ajs.kriterien, 2);
        werteGleich(a.t, 0, {900, 890, 880, 870, 860, 850, 840, 830});
        // Wertungsrichter A setzt in der Samba bei TQ+PS das Paar 18 statt 11 ins Finale.
        setzeAjsWerte(hf->ajs, 0, 11, 1, {800, 900});
        setzeAjsWerte(hf->ajs, 0, 18, 1, {910, 830});
        AjsAuswertung e = werteAjsRunde(a.t, *hf);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QVERIFY(e.art == AjsErgebnisart::Kreuze);
        // 3 Wertungsrichter × 2 Tänze × 2 Werte = 12 Kreuze.
        QCOMPARE(e.paare[0].gesamt, 11);
        QCOMPARE(e.paare[1].gesamt, 12);
        QCOMPARE(e.paare[6].gesamt, 0);
        QCOMPARE(e.paare[7].gesamt, 1);
        QCOMPARE(ajsErgebnisText(e, e.paare[1]), std::string("12"));
        QCOMPARE(e.paare[0].taenze[0].komponenten[0].stimmen, (std::vector<int>{0, 1, 1}));
        QCOMPARE(e.paare[0].taenze[0].summe, 5);
        QCOMPARE(werteRunde(a.t, *hf).kennung, std::string(kAjs24));

        std::string f;
        QVERIFY2(legeFolgerundeNachAjsAn(a.t, 0, 6, Rundenart::Endrunde, wdsf(), &f), f.c_str());
        Runde &fin = a.t.runden[1];
        QCOMPARE(fin.startnummern, (std::vector<int>{11, 12, 13, 14, 15, 16}));
        QCOMPARE(fin.ajs.regeln.fassung, std::string("24"));
        QCOMPARE(fin.ajs.kriterien, 2);
        QVERIFY(ajsTanzart(fin, 1) == AjsTanzart::Solo);
        werteGleich(a.t, 1, {900, 890, 880, 870, 860, 850});
        // Rumba (Solo): zwei der drei Wertungsrichter sehen 12 vor 11.
        for (int id : {1, 2}) {
            setzeAjsWerte(fin.ajs, 1, 11, id, {890, 890, 890, 890});
            setzeAjsWerte(fin.ajs, 1, 12, id, {900, 900, 900, 900});
        }
        const AjsAuswertung z = werteAjsRunde(a.t, fin);
        QVERIFY2(z.auswertbar, z.fehler.empty() ? "" : z.fehler.front().c_str());
        QVERIFY(z.art == AjsErgebnisart::Plaetze);
        QCOMPARE(z.paare[0].taenze[0].tanzplatz, 1.0);
        QCOMPARE(z.paare[0].taenze[1].tanzplatz, 2.0);
        QCOMPARE(z.paare[1].taenze[1].tanzplatz, 1.0);
        // Beide Summe 3, Regel 10 gleich (je einmal 1). Regel 11: Samba zählt doppelt, also je 24 Wertungen;
        // Plätze bis 1: Paar 11 hat 12 + 4 = 16, Paar 12 hat 0 + 8 = 8. Paar 11 gewinnt.
        QCOMPARE(nummern(z).front(), 11);
        QCOMPARE(z.paare[0].skating.regel, 11);
        QCOMPARE(z.paare[1].platz.von, 2);
        QCOMPARE(ajsErgebnisText(z, z.paare[0]), std::string()); // keine Punktsumme

        const Gesamtergebnis g = gesamtergebnisImTurnier(a.t);
        QCOMPARE(g.zeilen.size(), std::size_t(8));
        QCOMPARE(g.zeilen[0].startnummer, 11);
        QCOMPARE(g.zeilen[1].startnummer, 12);
        QCOMPARE(g.zeilen[6].startnummer, 18); // ein Kreuz
        QCOMPARE(g.zeilen[7].startnummer, 17);
        const Endrundenauswertung er = werteEndrundeImTurnier(a.t, fin);
        QCOMPARE(er.ergebnis.tanzplaetze[1][0], 2.0);
        QCOMPARE(er.ergebnis.plaetze[0].platz, 1.0);

        a.v.turniere.push_back(a.t);
        Veranstaltung zurueck;
        QString fq;
        QVERIFY2(ausJson(nachJson(a.v), zurueck, &fq), qPrintable(fq));
        const Turnier &t2 = zurueck.turniere.front();
        QCOMPARE(t2.runden[1].ajs.kriterien, 2);
        QCOMPARE(ajsWert(ajsWertung(t2.runden[1].ajs, 1, 12, 1), 3), 900);
        QCOMPARE(nummern(werteAjsRunde(t2, t2.runden[1])), nummern(z));
        QCOMPARE(nachJson(zurueck), nachJson(a.v));
    }

    void folgerundeVerlangtKreuze()
    {
        Aufbau a = aufbau(24, 3);
        runde(a, Rundenart::Vorrunde, 12);
        std::vector<int> w;
        for (int i = 0; i < 24; ++i)
            w.push_back(950 - 10 * i);
        werteGleich(a.t, 0, w);
        std::string f;
        QVERIFY2(legeFolgerundeNachAjsAn(a.t, 0, 12, Rundenart::Zwischenrunde, wdsf(), &f), f.c_str());
        QCOMPARE(a.t.runden[0].ajs.kriterien, 1);
        QCOMPARE(a.t.runden[1].ajs.kriterien, 2);
        QCOMPARE(a.t.runden[1].zuQualifizieren, 6);
        QVERIFY(pruefeAjsFestlegung(a.t, a.t.runden[1]).empty());
    }

    void unklareWerte()
    {
        // Auswahlrunde: 14 und 15 gleich an der Grenze.
        Aufbau a = aufbau(6, 3);
        runde(a, Rundenart::Zwischenrunde, 4);
        werteGleich(a.t, 0, {900, 890, 880, 860, 860, 850});
        AjsAuswertung e = werteAjsRunde(a.t, a.t.runden[0]);
        QVERIFY(e.vollstaendig && !e.auswertbar);
        std::vector<AjsUnklar> u = ajsUnklareWerte(a.t, a.t.runden[0], 2, 1);
        QCOMPARE(u.size(), std::size_t(2)); // zwei Kriterien
        QCOMPARE(u[0].startnummern, (std::vector<int>{14, 15}));
        QCOMPARE(u[0].zuWaehlen, 1);
        QCOMPARE(ajsUnklarText(a.t.runden[0].ajs, u[0]),
                 std::string("TQ+PS: 8,6 steht an der Grenze bei 14 und 15, nur eines davon bekommt ein Kreuz"));
        // Doppelte Werte abseits der Grenze sind erlaubt.
        werteGleich(a.t, 0, {900, 900, 880, 870, 860, 860});
        QVERIFY(werteAjsRunde(a.t, a.t.runden[0]).auswertbar);

        // Finale: derselbe Wert zweimal ist ein Fehler, überall.
        Aufbau b = aufbau(6, 3);
        runde(b, Rundenart::Endrunde, 0);
        werteGleich(b.t, 0, {900, 890, 880, 870, 860, 850});
        setzeAjsWerte(b.t.runden[0].ajs, 1, 16, 3, {850, 850, 890, 850});
        e = werteAjsRunde(b.t, b.t.runden[0]);
        QVERIFY(!e.auswertbar);
        u = ajsUnklareWerte(b.t, b.t.runden[0]);
        QCOMPARE(u.size(), std::size_t(1));
        QVERIFY(u[0].doppelt);
        QCOMPARE(u[0].wertungsrichterId, 3);
        QCOMPARE(u[0].spalte, 2);
        QCOMPARE(u[0].startnummern, (std::vector<int>{12, 16}));
        // Die Meldung an die Turnierleitung nennt Kennung und Tanz.
        const std::string text = zettelmaengelText(b.v, b.t, b.t.runden[0]);
        QVERIFY2(text.find("C, Rumba") != std::string::npos && text.find("PS: 8,9") != std::string::npos, text.c_str());
    }

    // Die Diagnose rechnet auch ein Turnier, dem noch die Tänze fehlen.
    void finaleOhneTaenze()
    {
        Aufbau a = aufbau(6, 3);
        runde(a, Rundenart::Endrunde, 0);
        a.t.taenze.clear();
        a.t.runden[0].taenze.clear();
        const AjsAuswertung e = werteAjsRunde(a.t, a.t.runden[0]);
        QCOMPARE(e.paare.size(), std::size_t(6));
        QVERIFY(e.paare[0].taenze.empty());
        werteEndrundeImTurnier(a.t, a.t.runden[0]);
    }

    void ausfaelle()
    {
        Aufbau a = aufbau(6, 3);
        runde(a, Rundenart::Endrunde, 0);
        werteGleich(a.t, 0, {900, 890, 880, 870, 860, 850});
        Runde &r = a.t.runden[0];
        // 11 fällt nach der Samba aus: Platz 1, dann letzter Platz des Tanzes.
        r.ausfaelle.push_back({11, 1, Ausfallart::Aufgabe, true, {}, {}});
        // 12 disqualifiziert, 13 vor der Runde zurückgezogen: hinter allen anderen.
        r.ausfaelle.push_back({12, 1, Ausfallart::Disqualifikation, false, {}, {}});
        const AjsAuswertung e = werteAjsRunde(a.t, r);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare[0].taenze[0].tanzplatz, 1.0);
        QVERIFY(e.paare[0].taenze[1].tanzplatz > 4.0);
        // Rumba ohne 11 und 12: 13, 14, 15, 16 auf 1 bis 4. Summen: 13 = 4, 14 = 6, 11 = 1 + 5,5 (geteilt mit 12).
        QCOMPARE(e.paare[2].taenze[1].tanzplatz, 1.0);
        QCOMPARE(nummern(e).front(), 13);
        QCOMPARE(nummern(e).back(), 12);
        QVERIFY(e.paare[1].letzter);
        // Ausgefallener Wertungsrichter zählt nicht und braucht keine Werte.
        Aufbau b = aufbau(6, 3);
        runde(b, Rundenart::Endrunde, 0);
        werteGleich(b.t, 0, {900, 890, 880, 870, 860, 850});
        std::erase_if(b.t.runden[0].ajs.wertungen, [](const AjsEintrag &x) { return x.wertungsrichterId == 2; });
        QVERIFY(!werteAjsRunde(b.t, b.t.runden[0]).vollstaendig);
        setzeAjsAusgefallen(b.t.runden[0].ajs, 2, true);
        QVERIFY(werteAjsRunde(b.t, b.t.runden[0]).auswertbar);
    }

    // Fällt ein Paar nach dem Abgeben des Zettels aus, bekommt niemand nachträglich dessen Kreuz.
    void zettelWieAbgegeben()
    {
        Aufbau a = aufbau(6, 3);
        runde(a, Rundenart::Zwischenrunde, 3);
        werteGleich(a.t, 0, {900, 890, 880, 860, 860, 850});
        a.t.runden[0].ausfaelle.push_back({11, 1, Ausfallart::Aufgabe, true, {}, {}});
        const AjsAuswertung e = werteAjsRunde(a.t, a.t.runden[0]);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare[0].gesamt, 6);  // nur Samba
        QCOMPARE(e.paare[1].gesamt, 12);
        QCOMPARE(e.paare[3].gesamt, 0);
    }

    // War der Zettel beim Ausfall noch nicht fertig, steht nur zur Wahl, wer den Tanz tanzt.
    void ausfallVorDerWahl()
    {
        Aufbau a = aufbau(5, 3);
        runde(a, Rundenart::Zwischenrunde, 2);
        werteGleich(a.t, 0, {940, 950, 940, 920, 910});
        QVERIFY(!werteAjsRunde(a.t, a.t.runden[0]).auswertbar);
        a.t.runden[0].ausfaelle.push_back({11, 0, Ausfallart::Aufgabe, false, {}, {}});
        const AjsAuswertung e = werteAjsRunde(a.t, a.t.runden[0]);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());
        QCOMPARE(e.paare[0].gesamt, 0);
        QVERIFY(e.paare[2].gesamt > 0);
        QCOMPARE(e.paare[2].gesamt, e.paare[1].gesamt);
        QCOMPARE(e.paare[3].gesamt, 0);
    }

    // Freilose tanzen ab der zweiten Runde mit, auch wenn schon die erste absolut gewertet wird.
    void gesetzteNachErsterRunde()
    {
        Aufbau a = aufbau(20, 3);
        for (Meldung &m : a.t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        runde(a, Rundenart::Vorrunde, 14);
        Runde &r = a.t.runden[0];
        a.t.meldungen[0].gesetztFuerRunde = a.t.meldungen[1].gesetztFuerRunde = 2;
        std::erase_if(r.startnummern, [](int nr) { return nr <= 12; });
        std::vector<int> werte;
        for (int i = 0; i < 18; ++i)
            werte.push_back(980 - 10 * i);
        werteGleich(a.t, 0, werte);
        std::string f;
        QVERIFY2(legeFolgerundeNachAjsAn(a.t, 0, 14, Rundenart::Zwischenrunde, wdsf(), &f), f.c_str());
        std::vector<int> erwartet;
        for (int nr = 11; nr <= 26; ++nr)
            erwartet.push_back(nr);
        QCOMPARE(a.t.runden[1].startnummern, erwartet);
        // Prüfrunde 3, G-V9: Die Freilose der zweiten Runde galten als verändertes Feld („Veraltet …“).
        a.t.runden[0].schnitt = 14;
        a.t.runden[0].beendet = "2027-03-06T10:00:00";
        QCOMPARE(folgefeldWarnung(a.t, 0, wdsf()), std::string());
        // Eine Korrektur, die das Feld wirklich ändert, fällt weiter auf.
        std::swap(werte[13], werte[14]);
        werteGleich(a.t, 0, werte);
        QVERIFY(!folgefeldWarnung(a.t, 0, wdsf()).empty());
    }

    // Kiss and Cry: nach jedem Solotanz der Platz unter den schon gewerteten Paaren.
    void zwischenstand()
    {
        Aufbau a = aufbau(6, 3);
        runde(a, Rundenart::Endrunde, 0);
        werteGleich(a.t, 0, {900, 890, 880, 870, 860, 850});
        Runde &r = a.t.runden[0];
        std::erase_if(r.ajs.wertungen, [](const AjsEintrag &x) { return x.tanz == 1 && x.startnummer != 13 && x.startnummer != 15; });
        const AjsAuswertung e = ajsZwischenstand(a.t, r, 2);
        QVERIFY(e.auswertbar && !e.vollstaendig);
        QCOMPARE(e.paare.size(), std::size_t(2));
        QCOMPARE(e.paare[0].taenze[1].tanzplatz, 1.0); // 13
        QCOMPARE(e.paare[1].taenze[1].tanzplatz, 2.0); // 15
        QCOMPARE(e.paare[1].taenze[1].komponenten[3].ergebnis, 8600);
    }

    // „Am Turniertag darf ein laufendes Turnier durch das Update nicht anders rechnen als vorher.“
    void laufendesTurnierBleibtBeiAjs3()
    {
        Regelwerk r8;
        QString fq;
        QVERIFY2(ladeRegelwerk(revision8(), r8, &fq), qPrintable(fq));
        r8.herkunft = Regelherkunft::Eingebettet;
        const std::string summe = r8.pruefsumme;
        QVERIFY(registriereRegelwerk(r8));
        const Regelwerk *alt = findeRegelwerk(Verband::WDSF, "2027", summe);
        QVERIFY(alt && alt->regeln.ajs.fassung == "3.0");

        // Halbfinale nach dem eingebetteten Stand: AJS 3.0 mit Gruppen und Toleranz.
        Aufbau a = aufbau(8, 8, "WDSF World Open");
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        r.zuQualifizieren = 6;
        for (const Meldung &m : a.t.meldungen)
            r.startnummern.push_back(m.startnummer);
        a.t.runden.push_back(r);
        normalisiere(a.t);
        std::string f;
        QVERIFY2(stelleRundeAufAjsUm(a.t, 0, *alt, &f), f.c_str());
        QCOMPARE(a.t.runden[0].ajs.regeln.fassung, std::string("3.0"));
        for (int d = 0; d < 2; ++d)
            for (int id = 1; id <= 8; ++id)
                for (int i = 0; i < 8; ++i)
                    setzeAjsWertung(a.t.runden[0].ajs, d, 11 + i, id, 900 - 25 * i);
        QVERIFY(werteAjsRunde(a.t, a.t.runden[0]).art == AjsErgebnisart::Punkte);
        // Auch wenn jemand beim Öffnen auf den neuen Stand wechselt, geht eine begonnene
        // absolute Wertung mit derselben Fassung weiter.
        for (const Regelwerk *stand : {alt, &wdsf()}) {
            Turnier t = a.t;
            QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 6, Rundenart::Endrunde, *stand, &f), f.c_str());
            QCOMPARE(t.runden[1].ajs.regeln.fassung, std::string("3.0"));
            QCOMPARE(t.runden[1].ajs.toleranz, 150);
            QCOMPARE(t.runden[1].ajs.gruppen.size(), std::size_t(2));
            QCOMPARE(t.runden[1].ajs.kriterien, 0);
        }
    }

    void ajs3BleibtWaehlbar()
    {
        Aufbau a = aufbau(8, 8);
        runde(a, Rundenart::Zwischenrunde, 6);
        QCOMPARE(ajsFassungen(wdsf(), a.t, 0), (std::vector<std::string>{"24", "3.0"}));
        std::string f;
        QVERIFY2(stelleRundeAufAjsUm(a.t, 0, wdsf(), &f, "3.0"), f.c_str());
        QCOMPARE(a.t.runden[0].ajs.regeln.verfahren, std::string(kAjs3));
        QCOMPARE(a.t.runden[0].ajs.toleranz, 120);
        QCOMPARE(a.t.runden[0].ajs.gruppen.size(), std::size_t(2));
        QVERIFY(pruefeAjsFestlegung(a.t, a.t.runden[0]).empty());
        QVERIFY2(stelleRundeAufAjsUm(a.t, 0, wdsf(), &f, "24"), f.c_str());
        QCOMPARE(a.t.runden[0].ajs.kriterien, 2);
        setzeAjsWerte(a.t.runden[0].ajs, 0, 11, 1, {900, 900});
        QVERIFY(!stelleRundeAufAjsUm(a.t, 0, wdsf(), &f, "3.0")); // mit Wertungen kein Wechsel mehr
        QVERIFY(!stelleRundeAufAjsUm(a.t, 0, wdsf(), &f, "9"));
    }

    // R4-TL-3 (Prüfrunde 4, 2027-01-01): Im Finale wechselt nur die Fassung. Solotänze, Tanzfolge und Startfolge bleiben stehen.
    void fassungswechselBehaeltStartfolge()
    {
        for (const auto &[von, nach] : {std::pair{"24", "3.0"}, std::pair{"3.0", "24"}}) {
            Aufbau a = aufbau(6, 12, "WDSF WM", {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"});
            runde(a, Rundenart::Endrunde, 0, von);
            Runde &r = a.t.runden[0];
            QVERIFY(istAjsRunde(r) && r.ajs.regeln.fassung == von);
            QCOMPARE(r.ajs.tanzarten.size(), std::size_t(5));
            // Eigene Wahl: erst der letzte Tanz als Solo, die Tänze in anderer Reihenfolge, Startfolge gelost.
            r.taenze = {"Jive", "Samba", "Cha-Cha-Cha", "Paso Doble", "Rumba"};
            r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe, AjsTanzart::Gruppe, AjsTanzart::Gruppe, AjsTanzart::Solo};
            r.auslosung.herkunft = Losherkunft::VonHand;
            r.auslosung.gruppen.assign(5, {r.startnummern});
            r.auslosung.gruppen[4] = {{13}, {11}, {16}, {12}, {15}, {14}};
            const Runde vorher = r;
            std::string f;
            QVERIFY2(stelleRundeAufAjsUm(a.t, 0, wdsf(), &f, nach), f.c_str());
            QCOMPARE(a.t.runden[0].ajs.regeln.fassung, std::string(nach));
            QCOMPARE(a.t.runden[0].taenze, vorher.taenze);
            QCOMPARE(a.t.runden[0].ajs.tanzarten, vorher.ajs.tanzarten);
            QCOMPARE(a.t.runden[0].auslosung.gruppen, vorher.auslosung.gruppen);
            // Kommt die Runde von Plätzen, gilt weiter die Vorgabe.
            QVERIFY2(stelleRundeAufKreuzeUm(a.t, 0, &f, true), f.c_str());
            a.t.runden[0].auslosung.herkunft = Losherkunft::VonHand;
            a.t.runden[0].auslosung.gruppen.assign(5, {vorher.startnummern});
            QVERIFY2(stelleRundeAufAjsUm(a.t, 0, wdsf(), &f, nach), f.c_str());
            QVERIFY(!hatAuslosung(a.t.runden[0]));
        }
    }
};

QTEST_GUILESS_MAIN(TstAjs24)
#include "tst_ajs24.moc"
