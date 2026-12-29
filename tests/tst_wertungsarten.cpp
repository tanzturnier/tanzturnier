// Zulässige Wertungen je Runde und Übergänge nach der gewählten Wertung
// (Regel-Engine-Entwurf 2.4a, 2026-12-27): Einzel steht als Ablauf in der
// Regeldatei und führt genau wie der frühere implizite Ablauf; im eigenen
// Ablauf stellt die Wahl Auswahl, Kreuzvorgabe und Folgerunde um. Die
// mitgelieferten Formationsabläufe lassen je Turnierform nur eine Wertung zu,
// deshalb hier eine abgeänderte Kopie der WDSF-Fassung.
#include "daten/regelwerkdatei.h"
#include "kern/ablauf.h"
#include "kern/ablaufplan.h"
#include "kern/ajs.h"
#include "kern/engine.h"
#include "kern/stammdaten.h"
#include "testregelwerk.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace tz;

namespace {

using L = std::vector<std::string>;

QJsonObject datei(const QString &name)
{
    QFile f(QStringLiteral(TZ_REGELWERK_ORDNER "/") + name);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("nicht lesbar: %s", qPrintable(name));
    return QJsonDocument::fromJson(f.readAll()).object();
}

bool lade(const QJsonObject &o, Regelwerk &r, QString *fehler = nullptr)
{
    return ladeRegelwerk(QJsonDocument(o).toJson(), r, fehler, nullptr);
}

QJsonValue json(const char *text)
{
    return QJsonDocument::fromJson(QByteArray("[") + text + "]").array().first();
}

// Ändert die Phase `nr` des Ablaufs `ablauf`.
template <typename F>
void aenderePhase(QJsonObject &o, const QString &ablauf, int nr, F &&f)
{
    QJsonObject alle = o["ablaeufe"].toObject(), a = alle[ablauf].toObject();
    QJsonArray phasen = a["phasen"].toArray();
    QJsonObject p = phasen[nr].toObject();
    f(p);
    phasen[nr] = p;
    a["phasen"] = phasen;
    alle[ablauf] = a;
    o["ablaeufe"] = alle;
}

// WDSF-Formation mit Wahl der Wertung in jeder Runde: Nach Kreuzen in der 1. Runde
// geht es sofort ins Finale, nach Punkten über die 2. Runde.
QJsonObject formationMitWahl()
{
    QJsonObject o = datei(QStringLiteral("wdsf-2027.json"));
    const QString a = QStringLiteral("formation-ajs");
    aenderePhase(o, a, 0, [](QJsonObject &p) {
        p["weitereWertungen"] = json(R"([{"wertung": "formation-kreuze",
            "auswahl": {"baustein": "kreuzmehrheit@1", "parameter": {"mehrheit": "mehrAlsHaelfte", "mindestAnteil": [1, 2], "zuWenige": "kreuzsumme"}},
            "kreuzvorgabe": {"art": "anteil", "zaehler": 2, "nenner": 3, "rundung": "kaufmaennisch"}}])");
        QJsonArray w = p["weiter"].toArray();
        w.prepend(json(R"({"wenn": {"wertung": ["formation-kreuze"]}, "ziele": [{"ziel": "endrunde", "feld": "gewaehlte"}],
                           "uebrige": {"baustein": "platz-nach-rangschluessel@1"}})"));
        w.prepend(json(R"({"wenn": {"ausgang": "entscheidung"}, "ziele": [{"ziel": "entscheidung", "durch": "chairperson", "begruendungPflicht": true}]})"));
        p["weiter"] = w;
    });
    aenderePhase(o, a, 2, [](QJsonObject &p) { p["weitereWertungen"] = QJsonArray{QStringLiteral("formation-plaetze")}; });
    return o;
}

Turnier turnier(const std::string &art, int starter, int wr, const std::string &form, const Regelwerk &r, const std::string &gruppe = "Adult")
{
    Turnier t;
    t.wettbewerbsart = art;
    t.turnierform = form;
    t.zulassung = r.verband;
    t.startgruppe = gruppe;
    t.turnierart = "Latein";
    if (const Wettbewerbsart *w = r.wettbewerbsart(art))
        t.taenze = w->taenzeFuer(t.turnierart, "", gruppe);
    for (int i = 1; i <= wr; ++i)
        t.wertungsrichterIds.push_back(i);
    for (int i = 1; i <= starter; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    return t;
}

L namen(const std::vector<Wertungsangebot> &l)
{
    L n;
    for (const auto &w : l)
        n.push_back(w.name);
    return n;
}

} // namespace

class TstWertungsarten : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    // Der Ablauf „einzel“ der Datei ist derselbe, den das Programm bisher aus den
    // Regeln abgeleitet hat: Phasen, Wertungen, Übergänge, Stichrunden.
    void einzelWieBisherAbgeleitet_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("DTV") << QStringLiteral("dtv-tso-2027.json");
        QTest::newRow("WDSF") << QStringLiteral("wdsf-2027.json");
    }
    void einzelWieBisherAbgeleitet()
    {
        QFETCH(QString, name);
        Regelwerk r;
        QString f;
        QVERIFY2(lade(datei(name), r, &f), qPrintable(f));
        const Ablaufdefinition *a = r.ablaeufe.ablaufdefinition("einzel");
        QVERIFY(a && a->einzelfuehrung && !a->implizit && a->startbar);
        QVERIFY(nichtAusfuehrbar(r.ablaeufe, *a, r).empty());
        const Ablaufdaten alt = impliziteAblaufdaten(r);
        const Ablaufdefinition &b = *alt.ablaufdefinition("einzel");
        QCOMPARE(a->phasen.size(), b.phasen.size());
        for (std::size_t i = 0; i < b.phasen.size(); ++i) {
            const auto va = phasenvarianten(a->phasen[i]), vb = phasenvarianten(b.phasen[i]);
            QCOMPARE(va.size(), vb.size());
            for (std::size_t k = 0; k < vb.size(); ++k)
                QCOMPARE(va[k]->wertung, vb[k]->wertung);
            QCOMPARE(a->phasen[i].hoechstensAusRegeln, b.phasen[i].hoechstensAusRegeln);
        }
        // Plantexte nennen Bausteine, Bedingungen, Ziele und Stichrunden.
        QCOMPARE(plantexte(baueAblaufplan(r.ablaeufe, *a, &r, {})), [&] {
            L l = plantexte(baueAblaufplan(alt, b, &r, {}));
            for (auto &x : l)
                if (const auto p = x.find(" · aus den Regeln der Fassung abgeleitet"); p != std::string::npos)
                    x.erase(p);
            return l;
        }());
    }

    void auswahlJeRunde()
    {
        const Regelwerk *w = findeRegelwerk(Verband::WDSF, "2027"), *d = findeRegelwerk(Verband::DTV, "2027");
        QVERIFY(w && d);
        auto angebot = [](const std::string &art, const std::string &form, const Regelwerk &r, const std::string &gruppe) {
            Turnier t = turnier(art, 12, 10, form, r, gruppe);
            return legeErsteRundeAn(t, true, r) ? namen(zulaessigeWertungen(t, 0, r)) : L{"keine Runde"};
        };
        QCOMPARE(angebot("Einzel", "WDSF Open", *w, "Adult"), (L{"kreuze", "ajs"}));
        QCOMPARE(angebot("SoloWeiblich", "WDSF Open", *w, "Adult"), L{"kreuze"});
        QCOMPARE(angebot("Formation", "WDSF WM", *w, "Adult"), L{"formation-ajs"});
        QCOMPARE(angebot("Formation", "WDSF Invitational", *w, "Adult"), L{"formation-kreuze"});
        QCOMPARE(angebot("Einzel", "OT", *d, "Hauptgruppe"), L{"kreuze"});
        Turnier t = turnier("Einzel", 12, 10, "OT", *d, "Hauptgruppe");
        std::string f;
        QVERIFY(legeErsteRundeAn(t, true, *d));
        QVERIFY(!stelleRundeAufWertungUm(t, 0, "ajs", *d, &f) && !f.empty());
    }

    // Einzel (WDSF): Wahl je Runde, zurück und weiter; nach Punkten wählt die Chairperson.
    void einzelUmstellen()
    {
        const Regelwerk &w = *findeRegelwerk(Verband::WDSF, "2027");
        Turnier t = turnier("Einzel", 12, 10, "WDSF Open", w);
        std::string f;
        QVERIFY(legeErsteRundeAn(t, true, w));
        QCOMPARE(wertungDerRunde(t, 0, w), std::string("kreuze"));
        QVERIFY2(stelleRundeAufWertungUm(t, 0, "ajs", w, &f), f.c_str());
        QVERIFY(istAjsRunde(t.runden[0]));
        QCOMPARE(wertungDerRunde(t, 0, w), std::string("ajs"));
        QVERIFY2(stelleRundeAufWertungUm(t, 0, "kreuze", w, &f), f.c_str());
        QVERIFY(!istAjsRunde(t.runden[0]));
        const Ablaufdefinition &a = *w.ablaeufe.ablaufdefinition("einzel");
        Graphlage lage;
        lage.wertung = "ajs";
        lage.ausgang = "endrunde";
        const Engineschritt s = naechsterSchritt(a, "vorrunde", lage);
        QCOMPARE(int(s.art), int(Schrittart::Entscheidung));
        QCOMPARE(s.optionen, (L{"zwischenrunde", "endrunde"}));
        lage.wertung = "kreuze";
        QCOMPARE(naechsterSchritt(a, "vorrunde", lage).ziele.front().phase, std::string("endrunde"));
    }

    // Eigener Ablauf: Die gewählte Wertung bestimmt Auswahl, Kreuzzahl und Folgerunde.
    void uebergangNachWertung()
    {
        Regelwerk r;
        QString lf;
        QVERIFY2(lade(formationMitWahl(), r, &lf), qPrintable(lf));
        const Ablaufdefinition &a = *r.ablaeufe.ablaufdefinition("formation-ajs");
        const auto gruende = nichtAusfuehrbar(r.ablaeufe, a, r);
        QVERIFY2(gruende.empty(), gruende.empty() ? "" : gruende.front().c_str());
        Turnier t = turnier("Formation", 9, 10, "WDSF WM", r);
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, r, &f), f.c_str());
        QVERIFY(istAjsRunde(t.runden[0])); // Vorgabe
        QCOMPARE(namen(zulaessigeWertungen(t, 0, r)), (L{"formation-ajs", "formation-kreuze"}));

        // Kreuze: 2/3 von 9 = 6 Kreuze, danach das Finale, dort wieder die Vorgabe
        Turnier k = t;
        QVERIFY2(stelleRundeAufWertungUm(k, 0, "formation-kreuze", r, &f), f.c_str());
        QCOMPARE(k.runden[0].zuQualifizieren, 6);
        QVERIFY(k.runden[0].einzelvortrag);
        for (auto &tanz : k.runden[0].wertungen)
            for (std::size_t s = 0; s < tanz.size(); ++s)
                for (int &x : tanz[s])
                    x = s < 6 ? 1 : 0;
        k.runden[0].erfassteZettel = k.wertungsrichterIds;
        k.runden[0].zettelstandBekannt = true;
        QVERIFY2(legeNaechsteRundeAn(k, 0, 6, zielFuerSchnitt(k, 0, 6, r), r, &f), f.c_str());
        QCOMPARE(k.runden[1].phase, std::string("endrunde"));
        QVERIFY(istAjsRunde(k.runden[1]));
        QVERIFY2(stelleRundeAufWertungUm(k, 1, "formation-plaetze", r, &f), f.c_str());
        QVERIFY(!istAjsRunde(k.runden[1]));

        // Punkte: über die 2. Runde
        Runde &rd = t.runden[0];
        rd.ajs.toleranz = 100;
        for (std::size_t i = 0; i < rd.startnummern.size(); ++i)
            for (int id : t.wertungsrichterIds)
                setzeAjsWertung(rd.ajs, 0, rd.startnummern[i], id, 950 - 25 * int(i), 950 - 25 * int(i));
        QVERIFY2(legeFolgerundeNachAjsAn(t, 0, 6, Rundenart::Zwischenrunde, r, &f), f.c_str());
        QCOMPARE(t.runden[1].phase, std::string("zwischenrunde"));
        QCOMPARE(namen(zulaessigeWertungen(t, 1, r)), L{"formation-ajs"});
    }

    void dateiAbgelehnt_data()
    {
        QTest::addColumn<int>("fall");
        QTest::addColumn<QString>("erwartet");
        QTest::newRow("unbekannte Wertung") << 0 << QStringLiteral("phasen[2].weitereWertungen[0]");
        QTest::newRow("doppelt") << 1 << QStringLiteral("phasen[2].weitereWertungen[0]");
        QTest::newRow("Bedingung nennt nicht zugelassene Wertung") << 2 << QStringLiteral("weiter[1].wenn.wertung[0]");
        QTest::newRow("leere Bedingung") << 3 << QStringLiteral("weiter[1].wenn.wertung");
        QTest::newRow("Kreuzvorgabe ohne Auswahl") << 4 << QStringLiteral("weitereWertungen[0].kreuzvorgabe");
    }
    void dateiAbgelehnt()
    {
        QFETCH(int, fall);
        QFETCH(QString, erwartet);
        QJsonObject o = formationMitWahl();
        aenderePhase(o, QStringLiteral("formation-ajs"), fall == 0 || fall == 1 ? 2 : 0, [&](QJsonObject &p) {
            if (fall == 0)
                p["weitereWertungen"] = json(R"(["gibt-es-nicht"])");
            else if (fall == 1)
                p["weitereWertungen"] = json(R"(["formation-ajs"])");
            else if (fall == 4)
                p["weitereWertungen"] = json(R"([{"wertung": "formation-kreuze", "kreuzvorgabe": {"art": "fest", "fest": 6}}])");
            else {
                QJsonArray w = p["weiter"].toArray();
                QJsonObject u = w[1].toObject();
                u["wenn"] = json(fall == 2 ? R"({"wertung": ["formation-plaetze"]})" : R"({"wertung": []})");
                w[1] = u;
                p["weiter"] = w;
            }
        });
        Regelwerk r;
        QString f;
        QVERIFY(!lade(o, r, &f));
        QVERIFY2(f.contains(erwartet), qPrintable(f));
    }

    // „fuehrung“: „einzel“ rechnet im Kern: Abweichungen davon sperren, statt still zu bleiben.
    void einzelfuehrungNurWieDerKern()
    {
        const Regelwerk &w = *findeRegelwerk(Verband::WDSF, "2027");
        auto gesperrt = [&](auto &&aendere) {
            Ablaufdefinition a = *w.ablaeufe.ablaufdefinition("einzel");
            aendere(a);
            return !nichtAusfuehrbar(w.ablaeufe, a, w).empty();
        };
        QVERIFY(!gesperrt([](Ablaufdefinition &) {}));
        QVERIFY(gesperrt([](Ablaufdefinition &a) { a.phasen[0].auswahl->kennung = "kreuzmehrheit@1"; }));
        QVERIFY(gesperrt([](Ablaufdefinition &a) { a.phasen[0].kreuzvorgabe.art = "fest"; }));
        QVERIFY(gesperrt([](Ablaufdefinition &a) { a.planung.reset(); }));
        QVERIFY(gesperrt([](Ablaufdefinition &a) { a.wertungswahl.reset(); }));
        // Zwei Wertungen gleicher Erfassung wären an der Runde nicht zu unterscheiden.
        QVERIFY(gesperrt([](Ablaufdefinition &a) { lasseWertungZu(a.phasen[2], "formation-plaetze"); }));
    }

    void uebersicht()
    {
        const Regelwerk &w = *findeRegelwerk(Verband::WDSF, "2027");
        const auto l = ablaufuebersicht(w);
        QCOMPARE(l.size(), ablaufvarianten(w).size());
        const auto &e = l.front();
        QCOMPARE(e.variante.art, std::string("Einzel"));
        QVERIFY(!e.gesperrt);
        QCOMPARE(e.runden.size(), std::size_t(3));
        QCOMPARE(namen(e.runden[0].wertungen), (L{"kreuze", "ajs"}));
        QCOMPARE(e.runden[0].danach.size(), std::size_t(3));
        QCOMPARE(e.runden[0].danach[0].wertungen, L{"ajs"});
        QCOMPARE(e.runden[0].danach[0].durch, std::string("chairperson"));
        QCOMPARE(e.runden[0].danach[1].ziele, (L{"Zwischenrunde", "Endrunde"}));
        QVERIFY(e.runden[0].danach[2].ziele.empty());
        QVERIFY(e.runden[2].danach.empty());
        QVERIFY(e.ajsAb.empty()); // je Turnierform verschieden
        // Die World Open hat einen eigenen Ablauf: absolut ab dem Halbfinale, auch als Vorgabe der Endrunde.
        const auto &o = l[1];
        QCOMPARE(o.variante.ablauf, std::string("einzel-world-open"));
        QCOMPARE(o.variante.turnierformen, L{"WDSF World Open"});
        QVERIFY(!o.gesperrt);
        QCOMPARE(o.ajsAb, std::string("Halbfinale"));
        QCOMPARE(o.ajsStartgruppen, (L{"Adult", "PD Adult"}));
        QCOMPARE(o.ajsSolotaenze, 2);
        QCOMPARE(namen(o.runden[1].wertungen), (L{"kreuze", "ajs"}));
        QCOMPARE(namen(o.runden[2].wertungen), (L{"ajs", "plaetze-skating"}));
        // Ohne passende Geltung wäre die absolute Vorgabe eine falsche Behauptung.
        Regelwerk ohne = w;
        std::erase_if(ohne.regeln.ajs.geltung, [](const AjsGeltung &g) { return std::find(g.formen.begin(), g.formen.end(), "WDSF World Open") != g.formen.end(); });
        const Ablaufdefinition *wo = ohne.ablaeufe.ablaufdefinition("einzel-world-open");
        QVERIFY(wo && !nichtAusfuehrbar(ohne.ablaeufe, *wo, ohne).empty());
        // Auch Fassungen in Schema 1 stehen in der Übersicht.
        QVERIFY(!ablaufuebersicht(*findeRegelwerk(Verband::DTV, "2026")).empty());
    }
};

QTEST_GUILESS_MAIN(TstWertungsarten)
#include "tst_wertungsarten.moc"
