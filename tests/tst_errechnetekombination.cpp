// Errechnete Kombination (TSO 2027 F I 4.2.2, 6.8.3.2; SK-Beschluss 95),
// src/kern/errechnetekombination.*: Rechenbeispiel des Beschlusses, geteilte
// Plätze, Disqualifizierte, Nichtangetretene, verschiedene Startnummern,
// Korrektur der Ausgangsturniere, Vorschläge, Speichern/Laden, Druck.
// Personen und Turniere ERFUNDEN; alle Erwartungswerte von Hand gerechnet.
#include "testregelwerk.h"
#include "daten/speicher.h"
#include "druck/druck.h"
#include "kern/errechnetekombination.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

#include <algorithm>

using namespace tz;

namespace {

// „D:2.+1.=3→1.“ je Zeile: Schlüssel, bereinigte Plätze, Summe, Platz
QString text(const std::vector<Kombinationsplatz> &l)
{
    QStringList r;
    for (const Kombinationsplatz &p : l)
        r << QStringLiteral("%1:%2+%3=%4→%5")
                 .arg(QChar(p.schluessel))
                 .arg(QString::fromStdString(platzText(p.bereinigtStandard)), QString::fromStdString(platzText(p.bereinigtLatein)))
                 .arg(p.summe())
                 .arg(QString::fromStdString(platzText(p.platz)));
    return r.join(u' ');
}

std::vector<Kombinationsrang> liste(const char *namen)
{
    std::vector<Kombinationsrang> l;
    for (const char *c = namen; *c; ++c)
        l.push_back({*c, {static_cast<int>(c - namen) + 1, static_cast<int>(c - namen) + 1}});
    return l;
}

// Turnier mit einer Endrunde in zwei Tänzen. `folge`: Startnummern in der
// Reihenfolge der Plätze; `geteiltAb` (0-basiert): dieses und das nächste Paar teilen den Platz.
Turnier turnier(int id, const std::string &art, const std::vector<int> &folge, int geteiltAb = -1)
{
    Turnier t;
    t.id = id;
    t.titel = "DM Hgr. II S " + art;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "DM";
    t.startgruppe = "Hauptgruppe II";
    t.startklasse = "S";
    t.turnierart = art;
    t.datum = "2027-05-15";
    t.taenze = {"Tanz 1", "Tanz 2"};
    t.wertungsrichterIds = {1, 2, 3};
    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = folge;
    std::sort(er.startnummern.begin(), er.startnummern.end());
    er.wertungen.assign(2, std::vector<std::vector<int>>(folge.size(), std::vector<int>(3)));
    for (std::size_t i = 0; i < folge.size(); ++i) {
        const auto zeile = static_cast<std::size_t>(
            std::find(er.startnummern.begin(), er.startnummern.end(), folge[i]) - er.startnummern.begin());
        const int p = static_cast<int>(i) + 1;
        for (std::size_t tanz = 0; tanz < 2; ++tanz)
            for (std::size_t w = 0; w < 3; ++w) {
                int x = p;
                const bool tausch = (tanz + w) % 2 == 1; // Tanz 1: 1 2 1, Tanz 2: 2 1 2
                if (geteiltAb >= 0 && static_cast<int>(i) == geteiltAb)
                    x = tausch ? p + 1 : p;
                else if (geteiltAb >= 0 && static_cast<int>(i) == geteiltAb + 1)
                    x = tausch ? p - 1 : p;
                er.wertungen[tanz][zeile][w] = x;
            }
    }
    t.runden.push_back(er);
    t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
    return t;
}

void melde(Turnier &t, int nummer, int starterId)
{
    Meldung m;
    m.starterId = starterId;
    m.startnummer = nummer;
    m.anwesenheit = Anwesenheit::Anwesend;
    t.meldungen.push_back(m);
}

// Beschluss 95: Standard A B C D E F, Latein G H D E A I. A = Starter 1 … I = 9,
// Startnummern Standard 1xx, Latein 2xx.
Veranstaltung beschluss95(int geteiltStandard = -1)
{
    Veranstaltung v;
    v.titel = "Erfundene Meisterschaft";
    v.datumVon = v.datumBis = "2027-05-15";
    v.regelwerk.tso = "2027";
    v.startnummernModus = StartnummernModus::JeTurnier;
    for (int i = 0; i < 3; ++i)
        v.wertungsrichter.push_back({i + 1, std::string(1, char('A' + i)), "Erika Wertmann", {"TSC Beispiel", "TBW", "GER"}, ""});
    for (int i = 1; i <= 9; ++i) {
        Starter s;
        s.id = i;
        s.partner = {std::string(1, char('A' + i - 1)), "Herr", "DE20" + std::to_string(i), ""};
        s.partnerin = {std::string(1, char('A' + i - 1)), "Dame", "DE21" + std::to_string(i), ""};
        s.verein = {"TSC Beispiel", "TBW", "GER"};
        s.paarId = std::to_string(9000 + i);
        v.starter.push_back(s);
    }
    Turnier a = turnier(1, "Standard", {101, 102, 103, 104, 105, 106}, geteiltStandard);
    for (int i = 1; i <= 6; ++i)
        melde(a, 100 + i, i);
    Turnier b = turnier(2, "Latein", {207, 208, 204, 205, 201, 209});
    for (int i : {1, 4, 5, 7, 8, 9})
        melde(b, 200 + i, i);
    v.turniere = {a, b};
    if (legeErrechneteKombinationAn(v, 1, 2) != 1)
        qFatal("Kombination nicht angelegt");
    return v;
}

Kombinationsergebnis ergebnis(const Veranstaltung &v) { return errechneteKombination(v, v.errechneteKombinationen.front()); }

QString text(const Kombinationsergebnis &e)
{
    QStringList r;
    for (const Kombinationszeile &z : e.zeilen)
        r << QStringLiteral("%1:%2").arg(z.starterId).arg(QString::fromStdString(platzText(z.p.platz)));
    return r.join(u' ');
}

// Standardturnier 101–106 mit Vorrunde: `nummer` fällt dort aus und erreicht
// die Endrunde nicht, die übrigen behalten ihre Reihenfolge.
void falleAus(Turnier &t, int nummer, Ausfallart art, int geteiltAb = -1, int abTanz = 0)
{
    std::vector<int> folge{101, 102, 103, 104, 105, 106};
    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.startnummern = folge;
    vr.zuQualifizieren = 5;
    vr.erfassteZettel = {1, 2, 3};
    vr.wertungen.assign(2, {});
    for (auto &tanz : vr.wertungen)
        for (int nr : folge)
            tanz.push_back(std::vector<int>(3, nr == nummer ? 0 : 1));
    Rundenausfall a;
    a.startnummer = nummer;
    a.art = art;
    a.abTanz = abTanz;
    a.begruendung = "erfunden";
    vr.ausfaelle.push_back(a);
    std::erase(folge, nummer);
    t.runden = turnier(1, "Standard", folge, geteiltAb).runden;
    t.runden.insert(t.runden.begin(), vr);
}

QString allerText(const Dokument &d)
{
    QStringList r;
    for (const Abschnitt &a : d.abschnitte) {
        r << a.ueberschrift << a.kopfzeilen << a.hinweise;
        for (const Zeile &z : a.zeilen)
            r << z.zellen.join(u'|');
    }
    return r.join(u'\n');
}

} // namespace

class TestErrechneteKombination : public QObject {
    Q_OBJECT
private slots:
    // Tabellen aus Beschluss 95: D 2+1=3, A 1+3=4, E 3+2=5.
    void beispielBeschluss95()
    {
        QCOMPARE(text(rechneKombination(liste("ABCDEF"), liste("GHDEAI"))),
                 QStringLiteral("D:2.+1.=3→1. A:1.+3.=4→2. E:3.+2.=5→3."));
    }

    void gleicheSummeTeiltDenPlatz()
    {
        // A 1+2, B 2+1: beide 3, Platz 1.–2.; C 3+3 = 6, Platz 3 (nicht 2).
        QCOMPARE(text(rechneKombination(liste("ABC"), liste("BAC"))),
                 QStringLiteral("A:1.+2.=3→1.–2. B:2.+1.=3→1.–2. C:3.+3.=6→3."));
    }

    void geteilterAusgangsplatz()
    {
        // Standard: A 1., B und C 2.–3., D 4.; Latein C B A X D.
        // B: 2,5+2 = 4,5; C: 2,5+1 = 3,5; A: 1+3 = 4; D: 4+4 = 8.
        const std::vector<Kombinationsrang> s{{'A', {1, 1}}, {'B', {2, 3}}, {'C', {2, 3}}, {'D', {4, 4}}};
        QCOMPARE(text(rechneKombination(s, liste("CBAXD"))),
                 QStringLiteral("C:2.–3.+1.=3.5→1. A:1.+3.=4→2. B:2.–3.+2.=4.5→3. D:4.+4.=8→4."));
        // Teilt ein Kombinierer nur mit einem Nicht-Kombinierer, bleibt nichts geteilt:
        // C fehlt in Latein; B: 2+1 = 3, A: 1+2 = 3.
        QCOMPARE(text(rechneKombination(s, liste("BAD"))),
                 QStringLiteral("A:1.+2.=3→1.–2. B:2.+1.=3→1.–2. D:3.+3.=6→3."));
    }

    void ohneGemeinsamePaareUndOhnePlatz()
    {
        QVERIFY(rechneKombination(liste("AB"), liste("CD")).empty());
        QVERIFY(rechneKombination({}, {}).empty());
        const std::vector<Kombinationsrang> s{{'A', {1, 1}}, {'B', {}}};
        QCOMPARE(text(rechneKombination(s, liste("BA"))), QStringLiteral("A:1.+1.=2→1."));
    }

    // Dasselbe Beispiel aus zwei Turnieren mit verschiedenen Startnummern.
    void ausZweiTurnieren()
    {
        const Veranstaltung v = beschluss95();
        const Kombinationsergebnis e = ergebnis(v);
        QCOMPARE(QString::fromStdString(e.hindernis), QString());
        QCOMPARE(text(e), QStringLiteral("4:1. 1:2. 5:3."));
        QCOMPARE(e.zeilen[0].nummerStandard, 104);
        QCOMPARE(e.zeilen[0].nummerLatein, 204);
        QCOMPARE(e.zeilen[0].p.platzStandard.von, 4);
        QCOMPARE(e.zeilen[0].p.platzLatein.von, 3);
        QCOMPARE(e.zeilen[0].p.bereinigtStandard.von, 2);
        QCOMPARE(e.zeilen[0].p.bereinigtLatein.von, 1);
        QCOMPARE(e.fundstelle, std::string("TSO F I 6.8.3.2"));
        QVERIFY(e.ohnePlatz.empty());
        QVERIFY(e.hinweise.empty());
        QVERIFY(!e.mitMittelwert);
        QCOMPARE(kombinationstitel(v, v.errechneteKombinationen.front()), std::string("Hauptgruppe II S Kombination (DM)"));
    }

    void geteilterPlatzImTurnier()
    {
        // Standard: D und E teilen 4.–5. → bereinigt A 1, D und E 2.–3. (2,5).
        // D 2,5+1 = 3,5; A 1+3 = 4; E 2,5+2 = 4,5.
        const Kombinationsergebnis e = ergebnis(beschluss95(3));
        QCOMPARE(text(e), QStringLiteral("4:1. 1:2. 5:3."));
        QCOMPARE(e.zeilen[0].p.platzStandard.von, 4);
        QCOMPARE(e.zeilen[0].p.platzStandard.bis, 5);
        QCOMPARE(e.zeilen[0].p.summe(), 3.5);
        QCOMPARE(e.zeilen[2].p.summe(), 4.5);
        QVERIFY(e.mitMittelwert);
    }

    // C 19.1: Disqualifizierte gelten als nicht gestartet, die übrigen rücken auf.
    void disqualifiziertUndNichtAngetreten()
    {
        for (const Ausfallart art : {Ausfallart::Disqualifikation, Ausfallart::NichtAngetreten}) {
            Veranstaltung v = beschluss95();
            falleAus(v.turniere[0], 104, art);
            const Kombinationsergebnis e = ergebnis(v);
            // Übrig A (1+2) und E (2+1): beide Summe 3.
            QCOMPARE(QString::fromStdString(e.hindernis), QString());
            QCOMPARE(text(e), QStringLiteral("1:1.–2. 5:1.–2."));
            QCOMPARE(e.ohnePlatz.size(), std::size_t(1));
            QCOMPARE(e.ohnePlatz[0].starterId, 4);
            QCOMPARE(e.ohnePlatz[0].gruende.size(), std::size_t(1));
            const QString grund = QString::fromStdString(e.ohnePlatz[0].gruende[0]);
            QVERIFY2(grund.contains(art == Ausfallart::Disqualifikation ? QStringLiteral("disqualifiziert")
                                                                       : QStringLiteral("nicht gestartet")), qPrintable(grund));
        }
        // Gemeldet, aber nie in einer Runde: ebenfalls genannt und nicht gewertet.
        Veranstaltung v = beschluss95();
        melde(v.turniere[1], 202, 2);
        v.turniere[1].meldungen.back().anwesenheit = Anwesenheit::FehltEntschuldigt;
        const Kombinationsergebnis e = ergebnis(v);
        QCOMPARE(text(e), QStringLiteral("4:1. 1:2. 5:3."));
        QCOMPARE(e.ohnePlatz.size(), std::size_t(1));
        QCOMPARE(e.ohnePlatz[0].starterId, 2);
    }

    // Aufgabe während des Turniers: gestartet, zählt mit dem erreichten Platz.
    void aufgabeZaehltMit()
    {
        Veranstaltung v = beschluss95();
        falleAus(v.turniere[0], 101, Ausfallart::Aufgabe, -1, 1);
        const Kombinationsergebnis e = ergebnis(v);
        QCOMPARE(e.zeilen.size(), std::size_t(3));
        QVERIFY(e.ohnePlatz.empty());
        // A im Standard letzter: D 1+1 = 2, E 2+2 = 4, A 3+3 = 6.
        QCOMPARE(text(e), QStringLiteral("4:1. 5:2. 1:3."));
        // Vor dem ersten Tanz aufgegeben: nicht angetreten, gleich mit welchem Grund.
        Veranstaltung w = beschluss95();
        falleAus(w.turniere[0], 101, Ausfallart::Aufgabe);
        const Kombinationsergebnis ohne = ergebnis(w);
        QCOMPARE(ohne.zeilen.size(), std::size_t(2));
        QCOMPARE(ohne.ohnePlatz.size(), std::size_t(1));
        QCOMPARE(ohne.ohnePlatz[0].starterId, 1);
    }

    // Derselbe Mensch zweimal in der Starterliste (zwei Einlesevorgänge).
    void doppelterStartereintrag()
    {
        Veranstaltung v = beschluss95();
        Starter s = v.starter[3];
        s.id = 50;
        v.starter.push_back(s);
        for (Meldung &m : v.turniere[1].meldungen)
            if (m.starterId == 4)
                m.starterId = 50;
        QCOMPARE(text(ergebnis(v)), QStringLiteral("4:1. 1:2. 5:3."));
        // Ohne Paar-ID über die DTV-IDs beider Personen.
        v.starter.back().paarId.clear();
        QCOMPARE(text(ergebnis(v)), QStringLiteral("4:1. 1:2. 5:3."));
        // Andere Partnerin: nicht dasselbe Paar.
        v.starter.back().partnerin.dtvId = "DE999";
        QCOMPARE(text(ergebnis(v)), QStringLiteral("1:1.–2. 5:1.–2."));
    }

    // Nichts gespeichert, also nichts Veraltetes: Korrektur wirkt sofort.
    void korrekturUndWiederGeoeffnet()
    {
        Veranstaltung v = beschluss95();
        QCOMPARE(text(ergebnis(v)), QStringLiteral("4:1. 1:2. 5:3."));
        v.turniere[1].ablauf.zustand = Ablaufzustand::Laeuft;
        Kombinationsergebnis e = ergebnis(v);
        QVERIFY(e.zeilen.empty());
        QVERIFY2(QString::fromStdString(e.hindernis).contains(QStringLiteral("DM Hgr. II S Latein")), e.hindernis.c_str());
        // Latein jetzt A D E: A 1+1, D 2+2, E 3+3.
        const std::vector<Meldung> m = v.turniere[1].meldungen;
        v.turniere[1] = turnier(2, "Latein", {207, 208, 201, 204, 205, 209});
        v.turniere[1].meldungen = m;
        QCOMPARE(text(ergebnis(v)), QStringLiteral("1:1. 4:2. 5:3."));
    }

    void vorschlaege()
    {
        Veranstaltung v = beschluss95();
        QVERIFY(kombinationsvorschlaege(v).empty()); // schon angelegt
        v.errechneteKombinationen.clear();
        auto mit = [&](int id, const std::string &art, const std::string &gruppe, const std::string &klasse,
                       const std::string &form, const std::string &datum) {
            Turnier t;
            t.id = id;
            t.wettbewerbsart = "Einzel";
            t.turnierart = art;
            t.startgruppe = gruppe;
            t.startklasse = klasse;
            t.turnierform = form;
            t.datum = datum;
            v.turniere.insert(v.turniere.begin(), t);
        };
        mit(10, "Standard", "Hauptgruppe", "D", "OT", "2027-05-15");
        mit(11, "Latein", "Hauptgruppe", "D", "OT", "2027-05-15");
        mit(12, "Latein", "Hauptgruppe", "C", "OT", "2027-05-15"); // ohne Gegenstück
        const std::vector<Kombinationsvorschlag> l = kombinationsvorschlaege(v);
        QCOMPARE(l.size(), std::size_t(2));
        QCOMPARE(l[0].standardId, 1); // F I 4.2.2 zuerst, obwohl weiter hinten
        QCOMPARE(l[0].lateinId, 2);
        QVERIFY(l[0].meisterschaft);
        QCOMPARE(l[1].standardId, 10);
        QCOMPARE(l[1].lateinId, 11);
        QVERIFY(!l[1].meisterschaft);
    }

    // F I 4.2.2: Unter 21 (ohne Klasse) und Hgr. II S; andere DM werden getanzt.
    void meisterschaftenNachTabelle()
    {
        struct Fall { const char *gruppe, *klasse; bool ja; };
        for (const Fall &f : {Fall{"Unter 21", "", true}, Fall{"Hauptgruppe II", "S", true}, Fall{"Hauptgruppe", "S", false},
                              Fall{"Senioren I", "S", false}}) {
            Veranstaltung v = beschluss95();
            for (Turnier &t : v.turniere) {
                t.startgruppe = f.gruppe;
                t.startklasse = f.klasse;
            }
            QCOMPARE(ergebnis(v).hinweise.empty(), f.ja);
            QCOMPARE(text(ergebnis(v)), QStringLiteral("4:1. 1:2. 5:3.")); // gerechnet wird trotzdem
            v.errechneteKombinationen.clear();
            QCOMPARE(kombinationsvorschlaege(v).at(0).meisterschaft, f.ja);
        }
    }

    void anlegenUndLoeschen()
    {
        Veranstaltung v = beschluss95();
        std::string f;
        QCOMPARE(legeErrechneteKombinationAn(v, 1, 2, &f), 0); // doppelt
        QVERIFY(!f.empty());
        f.clear();
        QCOMPARE(legeErrechneteKombinationAn(v, 2, 1, &f), 0); // vertauscht
        QVERIFY(!f.empty());
        QCOMPARE(legeErrechneteKombinationAn(v, 1, 99, &f), 0);
        QCOMPARE(v.errechneteKombinationen.size(), std::size_t(1));
        // Wer das Turnier löscht, löst die Verknüpfung: die ID kann neu vergeben werden.
        entferneTurnier(v, 1);
        QVERIFY(v.errechneteKombinationen.empty());
        v = beschluss95();
        entferneErrechneteKombination(v, 1);
        QVERIFY(v.errechneteKombinationen.empty());
    }

    void speichernUndLaden()
    {
        Veranstaltung v = beschluss95();
        v.errechneteKombinationen.front().titel = "DM Kombination";
        const QJsonObject o = nachJson(v);
        Veranstaltung w;
        QString f;
        QVERIFY2(ausJson(o, w, &f), qPrintable(f));
        QCOMPARE(w.errechneteKombinationen.size(), std::size_t(1));
        QCOMPARE(w.errechneteKombinationen[0].titel, std::string("DM Kombination"));
        QCOMPARE(w.errechneteKombinationen[0].standardId, 1);
        QCOMPARE(w.errechneteKombinationen[0].lateinId, 2);
        QCOMPARE(text(ergebnis(w)), QStringLiteral("4:1. 1:2. 5:3."));
        QCOMPARE(nachJson(w), o);
        // Alte Datei: Feld fehlt. Ohne Kombination wird es auch nicht geschrieben.
        QJsonObject alt = o;
        alt.remove(QStringLiteral("errechneteKombinationen"));
        QVERIFY2(ausJson(alt, w, &f), qPrintable(f));
        QVERIFY(w.errechneteKombinationen.empty());
        QVERIFY(!nachJson(w).contains(QStringLiteral("errechneteKombinationen")));
    }

    void druck()
    {
        Veranstaltung v = beschluss95();
        falleAus(v.turniere[0], 101, Ausfallart::Disqualifikation, 2); // D und E teilen 3.–4.
        const Dokument d = errechneteKombinationsliste(v);
        QCOMPARE(d.fehler, QString());
        QCOMPARE(d.turnier, QStringLiteral("Hauptgruppe II S Kombination (DM)"));
        const QString s = allerText(d);
        QVERIFY2(s.contains(QStringLiteral("104 / 204")), qPrintable(s));
        // D 1,5+1 = 2,5; E 1,5+2 = 3,5.
        QVERIFY2(s.contains(QStringLiteral("|3.–4.|1.–2.|3.|1.|2,5")), qPrintable(s));
        QVERIFY2(s.contains(QStringLiteral("|3.–4.|1.–2.|4.|2.|3,5")), qPrintable(s));
        QVERIFY2(s.contains(QStringLiteral("Mittelwert")), qPrintable(s));
        QVERIFY2(s.contains(QStringLiteral("Nicht gewertet: Nr. 101 / 201")), qPrintable(s));
        QVERIFY2(s.contains(QStringLiteral("TSO F I 6.8.3.2")), qPrintable(s));
        for (const Zeile &z : d.abschnitte[0].zeilen)
            QCOMPARE(z.zellen.size(), d.abschnitte[0].spalten.size());

        const Dokument se = errechneteKombinationsliste(v, 1, true);
        QCOMPARE(se.abschnitte[0].zeilen.size(), 2);
        QCOMPARE(se.abschnitte[0].zeilen[0].zellen[0], QStringLiteral("2.")); // letzter zuerst
        QCOMPARE(se.abschnitte[0].zeilen[1].zellen[0], QStringLiteral("1."));

        const QString en = allerText(errechneteKombinationsliste(v, 0, false, DruckSprache::Englisch));
        QVERIFY2(en.contains(QStringLiteral("Not counted: No. 101 / 201")) && !en.contains(QStringLiteral("disqualifiziert")),
                 qPrintable(en));

        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(!errechneteKombinationsliste(v).fehler.isEmpty());
        v.errechneteKombinationen.clear();
        QVERIFY(!errechneteKombinationsliste(v).fehler.isEmpty());
    }

    void urkundenDerKombination()
    {
        const Veranstaltung v = beschluss95();
        Urkundenauftrag a;
        a.kombination = 1;
        Dokument d = urkunden(v, a);
        QCOMPARE(d.fehler, QString());
        QCOMPARE(d.freieSeiten.size(), 3);
        QCOMPARE(d.turnier, QStringLiteral("Hauptgruppe II S Kombination (DM)"));
        a.auswahl = Urkundenauftrag::Auswahl::Plaetze;
        a.von = 1;
        a.bis = 2;
        QCOMPARE(urkunden(v, a).freieSeiten.size(), 2);
        a.auswahl = Urkundenauftrag::Auswahl::Endrunde; // es gibt keine Runden: alle
        QCOMPARE(urkunden(v, a).freieSeiten.size(), 3);
        a.kombination = 7;
        QVERIFY(!urkunden(v, a).fehler.isEmpty());
    }
};

QTEST_MAIN(TestErrechneteKombination)
#include "tst_errechnetekombination.moc"
