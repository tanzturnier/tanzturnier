// Equality-Paare (DVET) nach TSO 2027 Anhang 8 (Pilot bis 31.12.2027;
// src/kern/equality.*, Paket 1, 2026-12-21): Zulassung als Hinweis je
// Fundstellenfall, Altersgruppe „ab Hgr II auch die nächstjüngere“, fehlende
// Regeldaten (TSO 2026, WDSF, Revision 1), keine Aufstiegswertung (Beschluss,
// ESV, Aufstiegsberechnung), Speichern/Laden des Kennzeichens.
// Turniere und Personen sind ERFUNDEN.
#include "testregelwerk.h"
#include "daten/speicher.h"
#include "esv/esv.h"
#include "kern/beschluss.h"
#include "kern/equality.h"
#include "kern/stammdaten.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#ifndef TZ_TESTDATEN
#error "TZ_TESTDATEN fehlt (tests/CMakeLists.txt)"
#endif

using namespace tz;

namespace {

using Matrix = std::vector<std::vector<std::vector<int>>>;

// 8 Paare, Nr. 2 ist ein Equality-Paar. Mit `gewertet` VR (6 weiter) und ER
// mit eindeutigen Plätzen 1–6 (Nr. 2 auf Platz 2).
Veranstaltung veranstaltung(const std::string &form, const std::string &gruppe, const std::string &datum = "2027-03-06",
                            bool gewertet = false, const std::string &klasse = "A")
{
    Veranstaltung v;
    v.titel = "Erfundener Ball";
    v.datumVon = v.datumBis = datum;
    v.regelwerk.tso = "2027";
    for (int i = 0; i < 3; ++i)
        v.wertungsrichter.push_back({i + 1, std::string(1, char('A' + i)), "WR " + std::to_string(i + 1), {}, ""});
    for (int i = 1; i <= 8; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul" + std::to_string(i), "Probe", "", ""};
        s.partnerin = {"Paula" + std::to_string(i), "Probe", "", ""};
        if (i == 2) {
            s.partnerin = {"Peter", "Probe", "", ""};
            s.zulassung = Startzulassung::DvetEquality;
        }
        v.starter.push_back(s);
    }
    Turnier t;
    t.id = 1;
    t.titel = "Testturnier";
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.startgruppe = gruppe;
    t.startklasse = klasse;
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.datum = datum + "T10:00";
    t.turnierNummer = "4711";
    t.wertungsrichterIds = {1, 2, 3};
    for (int i = 1; i <= 8; ++i) {
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    if (gewertet) {
        Runde vr;
        vr.art = Rundenart::Vorrunde;
        vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
        vr.zuQualifizieren = 6;
        vr.wertungen = Matrix(2, std::vector<std::vector<int>>(8, std::vector<int>(3, 0)));
        for (auto &tanz : vr.wertungen)
            for (int s = 0; s < 6; ++s)
                tanz[static_cast<std::size_t>(s)].assign(3, 1);
        vr.erfassteZettel = {1, 2, 3};
        t.runden.push_back(vr);
        Runde er;
        er.art = Rundenart::Endrunde;
        er.startnummern = {1, 2, 3, 4, 5, 6};
        er.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}},
                        {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}}};
        t.runden.push_back(er);
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    }
    v.turniere.push_back(t);
    return v;
}

Equalitystatus status(const Veranstaltung &v) { return equalityImTurnier(v, v.turniere.at(0)); }

bool enthaelt(const std::vector<std::string> &l, const char *teil)
{
    for (const std::string &s : l)
        if (s.find(teil) != std::string::npos)
            return true;
    return false;
}

QString alle(const std::vector<std::string> &l)
{
    QStringList s;
    for (const std::string &x : l)
        s << QString::fromStdString(x);
    return s.join(u'\n');
}

QJsonObject starterMitNr(const QJsonObject &doc, int nr)
{
    for (const QJsonValue &s : doc.value("starter").toArray())
        if (s.toObject().value("startNr").toInt() == nr)
            return s.toObject();
    return {};
}

} // namespace

class TstEquality : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    // Regeldaten aus dtv-tso-2027.json (seit Revision 2).
    void regeldaten()
    {
        const Equalityregeln &e = tso("2027").regeln.equality;
        QVERIFY(e.vorhanden);
        QCOMPARE(e.gueltigAb, std::string("2026-01-01"));
        QCOMPARE(e.gueltigBis, std::string("2027-12-31"));
        QCOMPARE(e.turnierformen, (std::vector<std::string>{"OT", "RLT"}));
        QCOMPARE(e.mindestalter, 18);
        QVERIFY(!e.aufstiegswertung);
        QCOMPARE(e.fundstelle("pilot"), std::string("Anhang 8"));
        QCOMPARE(tso("2027").revision, 19);
        QVERIFY(!tso("2026").regeln.equality.vorhanden); // 2026 bleibt unverändert
    }

    // Fundstellenfälle: OT ok, LM nicht, Jug nicht, Einladungsturnier nicht,
    // Senioren-Serie ok, RLT ok, Datum nach Pilotende nicht.
    void zulassungJeTurnier()
    {
        Equalitystatus s = status(veranstaltung("OT", "Hgr."));
        QCOMPARE(s.zulassung, Equalityzulassung::Ja);
        QVERIFY2(s.zeile().find("Equality-Paare zugelassen: ja (Offenes Turnier, Hauptgruppe") == 0, s.zeile().c_str());

        s = status(veranstaltung("RLT", "Senioren II"));
        QCOMPARE(s.zulassung, Equalityzulassung::Ja);

        s = status(veranstaltung("LM", "Hgr."));
        QCOMPARE(s.zulassung, Equalityzulassung::Nein);
        QVERIFY2(enthaelt(s.gruende, "in der Turnierform „Landesmeisterschaft“ nicht startberechtigt"), alle(s.gruende).toUtf8());
        QVERIFY(enthaelt(s.gruende, "(TSO F I 5.2.2.1 i. V. m. Anhang 8; SK-Beschluss 03/2026, Pilot DVET)"));
        QCOMPARE(s.gruende.size(), std::size_t(1)); // nicht zusätzlich „nur OT/RLT“

        s = status(veranstaltung("OT", "Jug."));
        QCOMPARE(s.zulassung, Equalityzulassung::Nein);
        QVERIFY2(enthaelt(s.gruende, "in der Startgruppe „Jugend“ nicht startberechtigt"), alle(s.gruende).toUtf8());
        QVERIFY(enthaelt(s.gruende, "(TSO Anhang 8, Pilot DVET)"));

        s = status(veranstaltung("EL", "Hgr."));
        QCOMPARE(s.zulassung, Equalityzulassung::Nein);
        QVERIFY2(enthaelt(s.gruende, "zulässig: Offenes Turnier, Ranglistenturnier und die Senioren-Turnierserien"),
                 alle(s.gruende).toUtf8());

        s = status(veranstaltung("EL", "Senioren Gold Cup")); // Serie: jede Form außer den ausgeschlossenen
        QCOMPARE(s.zulassung, Equalityzulassung::Ja);
        QVERIFY(s.zeile().find("Senioren Gold (Senioren-Turnierserie)") != std::string::npos);

        s = status(veranstaltung("OT", "Hgr.", "2028-01-15"));
        QCOMPARE(s.zulassung, Equalityzulassung::Nein);
        QVERIFY2(enthaelt(s.gruende, "Turnierdatum 15.01.2028 außerhalb des Pilotzeitraums 01.01.2026–31.12.2027"),
                 alle(s.gruende).toUtf8());

        s = status(veranstaltung("IT", "Hgr.")); // internationales Turnier
        QCOMPARE(s.zulassung, Equalityzulassung::Nein);

        // Unbekannte Startgruppe: nicht prüfbar, nie „unzulässig“.
        s = status(veranstaltung("OT", "Breitensport Gruppe X"));
        QCOMPARE(s.zulassung, Equalityzulassung::NichtPruefbar);
        QVERIFY(enthaelt(s.gruende, "nicht zuzuordnen"));
    }

    // Altersgruppe laut Startbuch: ab Hauptgruppe II auch die nächstjüngere.
    void naechstjuengereAltersgruppe()
    {
        auto hinweise = [](const char *gruppeTurnier, const char *gruppePaar) {
            Veranstaltung v = veranstaltung("OT", gruppeTurnier);
            Starter &s = v.starter[1];
            Startbuchstand b;
            b.turnierart = "Standard";
            b.startgruppe = gruppePaar;
            b.startklasse = "A";
            s.startbuch.push_back(b);
            return zulassungshinweise(v, v.turniere[0], s, 2, false);
        };
        QVERIFY2(hinweise("Hgr.", "Hgr. II").empty(), alle(hinweise("Hgr.", "Hgr. II")).toUtf8());   // Hgr II in Hgr ok
        QVERIFY(hinweise("Hgr. II", "Sen. I").empty());                                               // Sen I in Hgr II ok
        QVERIFY(hinweise("Senioren II", "Senioren II").empty());                                     // eigene Gruppe
        const auto zuJung = hinweise("Hgr. II", "Sen. II");                                           // zwei Gruppen jünger
        QCOMPARE(zuJung.size(), std::size_t(1));
        QVERIFY2(enthaelt(zuJung, "Equality-Paar Nr. 2: Altersgruppe laut Startbuch „Senioren II“: in der Startgruppe "
                                  "„Hauptgruppe II“ nicht startberechtigt – ab Hauptgruppe II nur zusätzlich die nächstjüngere"),
                 alle(zuJung).toUtf8());
        QVERIFY(hinweise("Senioren Gold", "Sen. IV").empty()); // Serie: keine Altersgruppen-Prüfung
    }

    // Hinweise zu Meldung, Hinweisliste vor dem Start und Check-in.
    void hinweiseMeldenStartCheckin()
    {
        Veranstaltung v = veranstaltung("LM", "Hgr.");
        const Turnier &t = v.turniere[0];
        QVERIFY(zulassungshinweise(v, t, v.starter[0], 1).empty()); // gewöhnliches Paar
        const auto h = zulassungshinweise(v, t, v.starter[1], 2);
        QVERIFY2(enthaelt(h, "Equality-Paar Nr. 2: in der Turnierform „Landesmeisterschaft“ nicht startberechtigt"),
                 alle(h).toUtf8());
        QVERIFY(enthaelt(h, "Equality-Paar Nr. 2: Mindestalter 18 Jahre beider Personen am 31.12.2027 bestätigen (TSO Anhang 8"));

        // Hinweisliste vor dem Start (Ablaufschritt Prüfung) und Check-in-Schritt.
        Veranstaltung w = v;
        w.turniere[0].ablauf.schritt = Ablaufschritt::Pruefung;
        const auto pruefung = schrittHinweise(w, w.turniere[0], Ablaufkontext{}, "2027-03-06T09:00");
        QVERIFY2(enthaelt(pruefung, "Equality-Paar Nr. 2: in der Turnierform „Landesmeisterschaft“"), alle(pruefung).toUtf8());
        QVERIFY(enthaelt(pruefung, "Equality-Paar Nr. 2: Mindestalter 18"));
        w.turniere[0].ablauf.schritt = Ablaufschritt::Checkin;
        QVERIFY(enthaelt(schrittHinweise(w, w.turniere[0], Ablaufkontext{}, "2027-03-06T09:00"), "Landesmeisterschaft"));

        // Ohne Equality-Paar: keine einzige Equality-Zeile (Einzel unverändert).
        Veranstaltung ohne = w;
        ohne.starter[1].zulassung = Startzulassung::Regulaer;
        QVERIFY(zulassungshinweiseImTurnier(ohne, ohne.turniere[0]).empty());
        ohne.turniere[0].ablauf.schritt = Ablaufschritt::Pruefung;
        QVERIFY(!enthaelt(schrittHinweise(ohne, ohne.turniere[0], Ablaufkontext{}, "2027-03-06T09:00"), "Equality"));

        // Check-in über den Bereich (ein Turnier).
        const auto c = zulassungshinweiseImBereich(v, Checkinbereich{"", 0}, 2);
        QVERIFY2(enthaelt(c, "Landesmeisterschaft") && enthaelt(c, "Mindestalter"), alle(c).toUtf8());
        QVERIFY(zulassungshinweiseImBereich(v, Checkinbereich{"", 0}, 1).empty());

        // Zugelassenes Turnier: nur der Hinweis zum Mindestalter.
        Veranstaltung ok = veranstaltung("OT", "Hgr.");
        const auto hOk = zulassungshinweiseImTurnier(ok, ok.turniere[0]);
        QCOMPARE(hOk.size(), std::size_t(1));
        QVERIFY(enthaelt(hOk, "Equality-Paar Nr. 2: Mindestalter"));
    }

    // Fassung ohne Regeldaten: Hinweis statt Fehler (AP1.1).
    void ohneRegeldaten()
    {
        Veranstaltung v = veranstaltung("OT", "Hgr.", "2026-06-13");
        v.regelwerk.tso = "2026";
        const Equalitystatus s = status(v);
        QCOMPARE(s.zulassung, Equalityzulassung::NichtPruefbar);
        QVERIFY2(enthaelt(s.gruende, "das Regelwerk TSO 2026 enthält keine Equality-Regeln: keine Equality-Prüfung möglich"),
                 alle(s.gruende).toUtf8());
        // Hinweis je Paar, aber kein Mindestalter-Satz (ohne Daten unbekannt).
        const auto h = zulassungshinweiseImTurnier(v, v.turniere[0]);
        QVERIFY(enthaelt(h, "keine Equality-Prüfung möglich"));
        QVERIFY(!enthaelt(h, "Mindestalter"));
        // Aufstiegswertung bleibt trotzdem gesperrt (im Zweifel gesperrt).
        QCOMPARE(startnummernOhneAufstieg(v, v.turniere[0]), std::vector<int>{2});
    }

    // Veranstaltung mit eingebetteter Revision 1 (ohne Block): Rückfrage beim
    // Öffnen; „bleiben“ = keine Prüfung möglich, „wechseln“ = Prüfung nach Revision 2.
    void revisionEinsBeimOeffnen()
    {
        Veranstaltung v;
        QString f;
        QVERIFY2(lade(QStringLiteral(TZ_TESTDATEN "/vergleichslauf/veranstaltungen/zufall-dtv-2027-3.json"), v, &f),
                 qPrintable(f));
        auto abw = pruefeRegelstand(v);
        // Auch die eingebettete WDSF-Datei ist Revision 1 (Rundentabellen seit Revision 2).
        QCOMPARE(abw.size(), std::size_t(2));
        std::erase_if(abw, [](const auto &a) { return a.gespeichert && a.gespeichert->verband != "DTV"; });
        QCOMPARE(abw.size(), std::size_t(1));
        QCOMPARE(abw[0].art, Standabweichung::GespeicherterStand);
        QCOMPARE(abw[0].gespeichert->revision, 1);
        QCOMPARE(abw[0].installiert->revision, 18);
        QVERIFY(!v.turniere.empty() && !v.starter.empty());
        v.starter[0].zulassung = Startzulassung::DvetEquality;
        Turnier &t = v.turniere[0];
        // Bleiben: eingebettete Revision 1 gilt.
        QVERIFY(!regelnDesTurniers(v, t).regeln.equality.vorhanden);
        QCOMPARE(equalityImTurnier(v, t).zulassung, Equalityzulassung::NichtPruefbar);
        // Auch ohne Regelblock keine Aufstiegswertung (AP1.4).
        for (const Meldung &m : t.meldungen)
            if (m.starterId == v.starter[0].id)
                QVERIFY(ohneAufstieg(v, t, m.startnummer));
        // Rechnung unverändert: Gesamtergebnis vor und nach dem Wechsel gleich.
        const Gesamtergebnis vorher = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
        // Wechseln (wie Hauptfenster::pruefeRegelwerksstand): installierte Revision.
        v.regelwerk.tsoPruefsumme.clear();
        v.regelwerk.tsoInhalt.clear();
        v.regelwerk.tsoMitgeliefert = false;
        QVERIFY(regelnDesTurniers(v, t).regeln.equality.vorhanden);
        QCOMPARE(regelnDesTurniers(v, t).revision, 18);
        QVERIFY(equalityImTurnier(v, t).zulassung != Equalityzulassung::NichtPruefbar
                || !enthaelt(equalityImTurnier(v, t).gruende, "keine Equality-Regeln"));
        const Gesamtergebnis nachher = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
        QCOMPARE(nachher.zeilen.size(), vorher.zeilen.size());
        for (std::size_t i = 0; i < vorher.zeilen.size(); ++i) {
            QCOMPARE(nachher.zeilen[i].startnummer, vorher.zeilen[i].startnummer);
            QCOMPARE(nachher.zeilen[i].platz.von, vorher.zeilen[i].platz.von);
            QCOMPARE(nachher.zeilen[i].platz.bis, vorher.zeilen[i].platz.bis);
        }
    }

    // Keine Aufstiegswertung: Beschluss unzulässig, ESV aufstieg = 0,
    // Aufstiegsberechnung ohne Punkte/Platzierung; die anderen unverändert.
    void keineAufstiegswertung()
    {
        Veranstaltung v = veranstaltung("LM", "Hgr.", "2027-03-06", true, "A"); // LM A: Plätze 1–3 per Beschluss
        Turnier &t = v.turniere[0];
        const Regelwerk &r = regelnDesTurniers(v, t);
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, r);
        const std::vector<int> ohne = startnummernOhneAufstieg(v, t);
        QCOMPARE(ohne, std::vector<int>{2});
        QVERIFY(ohneAufstieg(v, t, 2) && !ohneAufstieg(v, t, 1));
        QVERIFY(beschlussUnzulaessig(t, r, g, 2).empty()); // ohne Liste: alte Regel
        const std::string grund = beschlussUnzulaessig(t, r, g, 2, ohne);
        QVERIFY2(grund.find("Nr. 2 ist ein Equality-Paar ohne Aufstiegswertung; kein Aufstieg durch Beschluss "
                            "(TSO Anhang 8 i. V. m. F I 7, Pilot DVET)")
                     != std::string::npos,
                 grund.c_str());
        QCOMPARE(beschlussKandidaten(t, r, g, ohne), (std::vector<int>{1, 3}));
        QVERIFY(!setzeAufstiegDurchBeschluss(t, r, g, 2, "", "2027-03-06T18:00", ohne).empty());
        QVERIFY(setzeAufstiegDurchBeschluss(t, r, g, 1, "", "2027-03-06T18:00", ohne).empty());
        // Ein (z. B. vor dem Kennzeichnen) erfasster Beschluss geht nicht in die ESV.
        for (Meldung &m : t.meldungen)
            if (m.startnummer == 2)
                m.beschluss.erfasst = true;
        std::string befund;
        QCOMPARE(esvAufstieg(t, r, g, 2, &befund, ohne), 0);
        QVERIFY(befund.find("Equality-Paar") != std::string::npos);
        QVERIFY(!beschlussWirksam(t, r, g, 2, ohne));
        esv::Optionen o;
        o.endergebnis = true;
        const auto d = esv::erzeugeErgebnis(v, 0, o);
        const QJsonObject doc = d.dokument.object();
        QCOMPARE(starterMitNr(doc, 2).value("ergebnis").toObject().value("aufstieg").toInt(-1), 0);
        QCOMPARE(starterMitNr(doc, 1).value("ergebnis").toObject().value("aufstieg").toInt(-1), 2);
        // ESV: kein erfundenes Feld für Equality (Schnittstelle kennt keins).
        const QJsonObject s2 = starterMitNr(doc, 2);
        for (const QString &k : s2.keys())
            QVERIFY2(!k.contains(QLatin1String("equal"), Qt::CaseInsensitive) && !k.contains(QLatin1String("dvet"), Qt::CaseInsensitive),
                     qPrintable(k));

        // Aufstiegsberechnung (Fassung-2026-Kern): Equality-Zeile leer, die
        // anderen gleich wie ohne Kennzeichen (Equality zählt als geschlagen).
        QFile af(QStringLiteral(TZ_REGELWERK_ORDNER "/dtv-aufstieg.json"));
        QVERIFY(af.open(QIODevice::ReadOnly));
        Aufstiegstabelle tab;
        QVERIFY(ladeAufstiegstabelle(af.readAll(), tab));
        t.turnierform = "OT";
        const Gesamtergebnis g2 = gesamtergebnisImTurnier(t, r);
        t.startklasse = "D";
        const auto mit = aufstiegImTurnier(t, g2, tab, ohne);
        const auto ohneListe = aufstiegImTurnier(t, g2, tab);
        QCOMPARE(mit.size(), ohneListe.size());
        for (std::size_t i = 0; i < mit.size(); ++i) {
            if (mit[i].startnummer == 2) {
                QCOMPARE(mit[i].punkte, 0);
                QVERIFY(!mit[i].platzierung);
                QCOMPARE(mit[i].aufstieg, Dreiwert::Nein);
                QVERIFY(mit[i].hinweis.find("Equality-Paar") != std::string::npos);
                QVERIFY(ohneListe[i].punkte > 0); // ohne Kennzeichen hätte es Punkte
            } else {
                QCOMPARE(mit[i].punkte, ohneListe[i].punkte);
                QCOMPARE(mit[i].platzierung, ohneListe[i].platzierung);
            }
        }
    }

    // Speichern/Laden: Feld nur geschrieben, wenn gesetzt; übersteht die Rundreise.
    void speichernLaden()
    {
        Veranstaltung v = veranstaltung("OT", "Hgr.");
        const QJsonObject j = nachJson(v);
        const QJsonArray st = j.value("starter").toArray();
        QCOMPARE(st.at(1).toObject().value("zulassung").toString(), QStringLiteral("dvet-equality"));
        QVERIFY(!st.at(0).toObject().contains("zulassung")); // gewöhnliche Starter: Datei unverändert
        Veranstaltung w;
        QVERIFY(ausJson(j, w));
        QVERIFY(w.starter.at(1).zulassung == Startzulassung::DvetEquality);
        QVERIFY(w.starter.at(0).zulassung == Startzulassung::Regulaer);
        QCOMPARE(QJsonDocument(nachJson(w)).toJson(), QJsonDocument(j).toJson());
        QVERIFY(equalityImTurnierGemeldet(w, w.turniere[0]));
        w.starter[1].zulassung = Startzulassung::Regulaer;
        QVERIFY(!equalityImTurnierGemeldet(w, w.turniere[0]));
    }
};

QTEST_GUILESS_MAIN(TstEquality)
#include "tst_equality.moc"
