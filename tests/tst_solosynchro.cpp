// Solo und Synchro Duo Standard/Latein nach TSO 2027 F Teil III (Ziffern 70 bis
// 78): Arten im Regelwerk, eigene Regeln der Art, Bezeichnungen und Fundstellen,
// Ablauf mit Kreuzen und Skating, Doppelstart, Kombination, Startbuch, Beschluss,
// Ergebnisdatei. Beträge aus der TSO von Hand. Personen und Turniere ERFUNDEN.
#include "testregelwerk.h"
#include "daten/speicher.h"
#include "esv/esv.h"
#include "esv/esvimport.h"
#include "esv/zuordnung.h"
#include "kern/beschluss.h"
#include "kern/doppelstart.h"
#include "kern/engine.h"
#include "kern/kombiniert.h"
#include "kern/personalplan.h"
#include "kern/stammdaten.h"
#include "kern/startbuch.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

using Matrix = std::vector<std::vector<std::vector<int>>>;
const char *const kSolo = "SoloStdLat";
const char *const kDuo = "Synchro Duo";

Turnier turnier(const std::string &art, const std::string &form, const std::string &gruppe, const std::string &klasse,
                const std::string &turnierart = "Standard", int id = 1)
{
    Turnier t;
    t.id = id;
    t.wettbewerbsart = art;
    t.turnierform = form;
    t.startgruppe = gruppe;
    t.startklasse = klasse;
    t.turnierart = turnierart;
    t.datum = "2027-03-06T10:00";
    t.turnierNummer = std::to_string(4700 + id);
    if (const Wettbewerbsart *w = tso("2027").wettbewerbsart(art))
        t.taenze = w->vorbelegteTaenze(turnierart, klasse, gruppe);
    return t;
}

Starter starter(int id, const std::string &art)
{
    Starter s;
    s.id = id;
    s.art = art == kSolo ? StarterArt::Einzel : StarterArt::Paar;
    s.partner = {"Kim" + std::to_string(id), "Probe", "", ""};
    if (art == kDuo)
        s.partnerin = {"Alex" + std::to_string(id), "Probe", "", ""};
    s.verein = {"TSC Erfunden", "HTV", "GER"};
    return s;
}

Veranstaltung veranstaltung(const Turnier &t, int zahl)
{
    Veranstaltung v;
    v.titel = "Erfundener Solotag";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    for (int i = 0; i < 5; ++i)
        v.wertungsrichter.push_back({i + 1, std::string(1, char('A' + i)), "WR " + std::to_string(i + 1), {}, ""});
    Turnier x = t;
    x.wertungsrichterIds = {1, 2, 3, 4, 5};
    for (int i = 1; i <= zahl; ++i) {
        v.starter.push_back(starter(i, t.wettbewerbsart));
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        x.meldungen.push_back(m);
    }
    v.turniere.push_back(x);
    return v;
}

// Vorrunde mit 8 (Nr. 7 und 8 scheiden aus), Endrunde mit 6, Plätze = Startnummern.
Veranstaltung fertig(const Turnier &t)
{
    Veranstaltung v = veranstaltung(t, 8);
    Turnier &x = v.turniere[0];
    const std::size_t n = x.taenze.size();
    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
    vr.zuQualifizieren = 6;
    vr.wertungen = Matrix(n, std::vector<std::vector<int>>(8, std::vector<int>(5, 0)));
    for (auto &tanz : vr.wertungen)
        for (std::size_t s = 0; s < 6; ++s)
            tanz[s].assign(5, 1);
    vr.erfassteZettel = {1, 2, 3, 4, 5};
    x.runden.push_back(vr);
    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = {1, 2, 3, 4, 5, 6};
    er.wertungen = Matrix(n);
    for (auto &tanz : er.wertungen)
        for (int p = 1; p <= 6; ++p)
            tanz.push_back(std::vector<int>(5, p));
    x.runden.push_back(er);
    x.ablauf.zustand = Ablaufzustand::Laeuft;
    x.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    return v;
}

Startbuchstand buch(const std::string &gruppe, const std::string &klasse, const std::string &art = "Standard")
{
    Startbuchstand b;
    b.turnierart = art;
    b.startgruppe = gruppe;
    b.startklasse = klasse;
    b.quelle = "Testdaten";
    return b;
}

Doppelstartbefund doppelstart(const std::string &art, const std::string &gruppe, const std::string &klasse,
                              const std::string &buchgruppe, const std::string &buchklasse)
{
    Veranstaltung v = veranstaltung(turnier(art, "OT", gruppe, klasse), 1);
    v.starter[0].startbuch.push_back(buch(buchgruppe, buchklasse));
    return pruefeDoppelstart(v, v.turniere[0], v.starter[0]);
}

std::string alles(const std::vector<std::string> &l)
{
    std::string s;
    for (const std::string &x : l)
        s += x + "\n";
    return s;
}

std::string pruefung(const Turnier &t)
{
    Veranstaltung v = veranstaltung(t, 3);
    Turnier &x = v.turniere[0];
    x.ablauf.schritt = Ablaufschritt::Pruefung;
    const Regelwerk &r = regelnDesTurniers(v, x);
    Ablaufkontext k;
    k.wettbewerbsart = r.wettbewerbsart(x.wettbewerbsart);
    k.sollWertungsrichter = k.wettbewerbsart->sollWertungsrichter(x.turnierform);
    return alles(schrittHinweise(v, x, k, {}));
}

} // namespace

class TstSoloSynchro : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    // F III 70 bis 73, D 8.1.2 ff.
    void artenImRegelwerk()
    {
        const Wettbewerbsart *s = tso("2027").wettbewerbsart(kSolo), *d = tso("2027").wettbewerbsart(kDuo);
        QVERIFY(s && d);
        QVERIFY(!tso("2026").wettbewerbsart(kSolo)); // die Fassung 2026 ist nicht belegt
        QCOMPARE(QString::fromStdString(s->startgruppen.front()), QStringLiteral("Unter 8"));
        // 71.1: Klassen je Startgruppe
        QVERIFY(s->klasseZulaessig("Unter 8", "C") && !s->klasseZulaessig("Unter 8", "B"));
        QVERIFY(s->klasseZulaessig("Junioren II", "B") && !s->klasseZulaessig("Junioren II", "A"));
        QVERIFY(s->klasseZulaessig("Jugend", "A") && !s->klasseZulaessig("Jugend", "S"));
        QVERIFY(s->klasseZulaessig("Senioren V", "S", "Standard") && !s->klasseZulaessig("Senioren V", "B", "Standard"));
        QVERIFY(!s->klasseZulaessig("Senioren V", "S", "Latein"));
        // Zahl der Wertungsrichter
        QCOMPARE(s->sollWertungsrichter("DM"), 7);
        QCOMPARE(s->sollWertungsrichter("LM"), 7);
        QCOMPARE(d->sollWertungsrichter("OT"), 5);
        // 73.2: Deutsche Meisterschaften nur Solo, nur in den genannten Klassen
        // F III 73.2 nennt nur Solisten; Rückmeldung vom 30.12.2026: DM Synchro Duo nach demselben Schema.
        QCOMPARE(d->sollWertungsrichter("DM"), 7);
        QVERIFY(d->klasseInFormZulaessig("DM", "Kinder I", "C") && d->klasseInFormZulaessig("DM", "Junioren II", "B"));
        QVERIFY(d->klasseInFormZulaessig("DM", "Senioren IV", "A/S") && d->klasseInFormZulaessig("DM", "Senioren V", "S"));
        QVERIFY(!d->klasseInFormZulaessig("DM", "Junioren I/II", "B") && !d->klasseInFormZulaessig("DM", "Hauptgruppe II", "S"));
        QVERIFY(s->klasseInFormZulaessig("DM", "Kinder I", "C") && !s->klasseInFormZulaessig("DM", "Kinder I", "D"));
        QVERIFY(!s->klasseInFormZulaessig("DM", "Unter 8", "C") && !s->klasseInFormZulaessig("DM", "Hauptgruppe II", "S"));
        QVERIFY(s->klasseInFormZulaessig("DM", "Senioren IV", "A/S") && s->klasseInFormZulaessig("DM", "Senioren V", "S"));
        // 73.5: Einzeltanzwettbewerb nur in der E-Klasse
        QVERIFY(s->klasseInFormZulaessig("ET", "Hauptgruppe", "E") && !s->klasseInFormZulaessig("ET", "Hauptgruppe", "D"));
        QVERIFY(!s->klasseInFormZulaessig("LM", "Hauptgruppe", "E"));
    }

    // C 12.4.1 gilt für Meisterschaften in Einzelwettbewerben (Paar, Solo, Synchro Duo): Jede Meisterschaft einer Art steht in
    // deren meisterschaftsformen. Befund RW-3 vom 2026-12-31: Beim Synchro Duo fehlte die DM.
    void meisterschaftsformenVollstaendig()
    {
        for (const char *art : {"Einzel", kSolo, kDuo}) {
            const Veranstaltung v = veranstaltung(turnier(art, "DM", "Hauptgruppe", "S"), 6);
            const Regelwerk &rw = regelnDesTurniers(v, v.turniere[0]);
            const auto &l = rw.regeln.doppelstart.meisterschaftsformen;
            for (const Turnierform &f : rw.wettbewerbsart(art)->turnierformen)
                if (f.name.find("eisterschaft") != std::string::npos)
                    QVERIFY2(std::find(l.begin(), l.end(), f.kuerzel) != l.end(), (std::string(art) + " " + f.kuerzel).c_str());
        }
    }

    // F III 72.2
    void taenze()
    {
        const Wettbewerbsart *s = tso("2027").wettbewerbsart(kSolo);
        using L = std::vector<std::string>;
        QCOMPARE(s->vorbelegteTaenze("Standard", "D"), (L{"Langsamer Walzer", "Tango", "Slowfox", "Quickstep"}));
        QCOMPARE(s->vorbelegteTaenze("Latein", "D"), (L{"Samba", "Cha-Cha-Cha", "Rumba", "Jive"}));
        QCOMPARE(s->vorbelegteTaenze("Latein", "C").size(), std::size_t(5));
        QCOMPARE(s->tanzanzahl("Standard", "E"), 1);
        QVERIFY(s->vorbelegteTaenze("Standard", "E").empty()); // zu wählen
        // E-Klasse: irgendein Tanz der Turnierart, aber genau einer
        Turnier t = turnier(kSolo, "ET", "Hauptgruppe", "E");
        t.taenze = {"Quickstep"};
        QVERIFY(pruefung(t).find("Tänze weichen") == std::string::npos);
        t.taenze = {"Quickstep", "Tango"};
        QVERIFY(pruefung(t).find("Tänze weichen vom Regelwerk ab (E Standard: Anzahl 1, wählbar Langsamer Walzer") != std::string::npos);
        t.taenze = {"Jive"};
        QVERIFY(pruefung(t).find("Tänze weichen") != std::string::npos);
    }

    // F III 70.6, 70.7, 71.6, 71.7: getrennt nur mit Genehmigung des LTV
    void zusammenlegungen()
    {
        const Wettbewerbsart *s = tso("2027").wettbewerbsart(kSolo), *d = tso("2027").wettbewerbsart(kDuo);
        using L = std::vector<std::string>;
        QCOMPARE(s->einzelgruppen("Kinder"), (L{"Unter 8", "Kinder I", "Kinder II"}));
        QCOMPARE(s->einzelgruppen("Jugend"), L{"Jugend"});
        QCOMPARE(d->einzelgruppen("Junioren I/II"), (L{"Junioren I", "Junioren II"}));
        QCOMPARE(s->einzelklassen("B/A/S"), (L{"B", "A", "S"}));
        const auto drin = [](const Turnier &t, const char *text) { return pruefung(t).find(text) != std::string::npos; };
        QVERIFY(drin(turnier(kSolo, "OT", "Kinder I", "C"), "Kinder I wird zusammen durchgeführt als „Kinder“"));
        QVERIFY(drin(turnier(kSolo, "OT", "Kinder I", "C"), "(TSO F III 70.6)"));
        QVERIFY(!drin(turnier(kSolo, "DM", "Kinder I", "C"), "zusammen durchgeführt")); // 73.2 nennt sie einzeln
        QVERIFY(!drin(turnier(kSolo, "OT", "Kinder", "C"), "zusammen durchgeführt"));
        QVERIFY(!drin(turnier(kSolo, "OT", "Junioren I", "B"), "zusammen durchgeführt")); // nur Synchro Duo
        QVERIFY(drin(turnier(kDuo, "OT", "Junioren I", "B"), "Junioren I wird zusammen durchgeführt als „Junioren I/II“"));
        QVERIFY(!drin(turnier(kDuo, "DM", "Junioren I", "B"), "zusammen durchgeführt"));
        QVERIFY(!drin(turnier(kDuo, "DM", "Jugend", "A"), "zusammen durchgeführt"));
        QVERIFY(drin(turnier(kDuo, "OT", "Jugend", "A"), "Klasse A wird zusammen durchgeführt als „B/A“"));
        QVERIFY(!drin(turnier(kSolo, "OT", "Jugend", "A"), "zusammen durchgeführt"));
        QVERIFY(drin(turnier(kSolo, "OT", "Hauptgruppe", "A"), "Klasse A wird zusammen durchgeführt als „B/A/S“"));
        QVERIFY(!drin(turnier(kSolo, "OT", "Hauptgruppe", "B/A/S"), "zusammen durchgeführt"));
        QVERIFY(drin(turnier(kSolo, "DM", "Hauptgruppe II", "S"), "nicht vorgesehen"));
    }

    // Regeln der Art: vierte Zwischenrunde ab 80 (75.5.1.1), kein Sternchen, kein Equality.
    void eigeneRegeln()
    {
        const Regelwerk &paare = tso("2027");
        const Regelwerk &solo = paare.fuerWettbewerbsart(kSolo);
        QCOMPARE(QString::fromStdString(solo.fuerArt), QString::fromLatin1(kSolo));
        QCOMPARE(hoechstzahlZwischenrunden(48, solo), 2);
        QCOMPARE(hoechstzahlZwischenrunden(49, solo), 3);
        QCOMPARE(hoechstzahlZwischenrunden(80, solo), 4);
        QCOMPARE(hoechstzahlZwischenrunden(79, paare), 3);
        QCOMPARE(hoechstzahlZwischenrunden(80, paare), 4); // Paare ebenso (F I 6.5.1.1)
        QVERIFY(!solo.regeln.sternchen.vorhanden && paare.regeln.sternchen.vorhanden);
        QVERIFY(!solo.regeln.equality.vorhanden && paare.regeln.equality.vorhanden);
        QVERIFY(&paare.fuerWettbewerbsart("Einzel") == &paare);
        QVERIFY(&paare.fuerWettbewerbsart("Solo") == &paare); // JMC
        QVERIFY(&paare.fuerWettbewerbsart("Duo") == &paare);
        QVERIFY(!paare.fuerWettbewerbsart(kDuo).regeln.doppelstart.matrix.empty());
    }

    void bezeichnungenUndFundstellen()
    {
        const Veranstaltung v = fertig(turnier(kSolo, "LM", "Hauptgruppe", "A"));
        const Turnier &t = v.turniere[0];
        const Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(v, t));
        QCOMPARE(QString::fromStdString(mitStarterbezeichnung("8 Paare, Endrunde mit 6 Paaren (TSO F I 6.5.4.4)", b, false)),
                 QStringLiteral("8 Solisten, Endrunde mit 6 Solisten (TSO F III 75.5.4.3)"));
        QCOMPARE(QString::fromStdString(mitStarterbezeichnung("8 couples (TSO F I 6.7.3)", b, true)),
                 QStringLiteral("8 soloists (TSO F III 75.7.3)"));
        QCOMPARE(QString::fromStdString(mitFundstellen("F I 10.2, F I 5.3.1, F I 7.1.10, F I 6.1/6.2", b.fundstellenErsatz)),
                 QStringLiteral("F III 78.2, F III 74.3.1, F III 76.1.10, F III 75.1/75.2"));
        Turnier d = t;
        d.wettbewerbsart = kDuo;
        QCOMPARE(QString::fromStdString(starterbezeichnung(d, regelnDesTurniers(v, d)).mehrzahl), QStringLiteral("Synchro Duos"));
        d.wettbewerbsart = "Einzel";
        QVERIFY(starterbezeichnung(d, regelnDesTurniers(v, d)).standard());
        // Ohne Titel unterscheidet sich der Name vom Paarturnier (73.7.1 b).
        QCOMPARE(QString::fromStdString(artzusatz(t, " ") + t.startgruppe), QStringLiteral("Solo Hauptgruppe"));
        QVERIFY(artzusatz(d).empty());
    }

    // Kreuze, dann Skating wie bei den Paaren.
    void ablaufUndErgebnis()
    {
        for (const char *art : {kSolo, kDuo}) {
            const Veranstaltung v = fertig(turnier(art, "OT", "Hauptgruppe", "B/A/S"));
            const Turnier &t = v.turniere[0];
            const Regelwerk &r = regelnDesTurniers(v, t);
            QVERIFY(ablaufsperre(t, r).empty());
            const Gesamtergebnis g = gesamtergebnisImTurnier(t, r);
            QCOMPARE(g.zeilen.size(), std::size_t(8));
            for (int i = 0; i < 6; ++i) {
                QCOMPARE(g.zeilen[static_cast<std::size_t>(i)].startnummer, i + 1);
                QCOMPARE(g.zeilen[static_cast<std::size_t>(i)].platz.von, i + 1);
            }
            QCOMPARE(g.zeilen[6].platz.von, 7);
            QCOMPARE(g.zeilen[6].platz.bis, 8);
        }
    }

    // F III 74.3
    void doppelstartNachF3()
    {
        const auto satz = [](const Doppelstartbefund &b) { return QString::fromStdString(b.satz); };
        // Unter 8 darf bis Junioren I
        QVERIFY(doppelstart(kSolo, "Junioren I", "C", "Unter 8", "C").art == Doppelstartart::Zulaessig);
        QVERIFY(satz(doppelstart(kSolo, "Junioren I", "C", "Unter 8", "C")).contains(QStringLiteral("(TSO F III 74.3.1)")));
        QVERIFY(doppelstart(kSolo, "Junioren II", "B", "Unter 8", "C").art == Doppelstartart::Unzulaessig);
        // Zusammen durchgeführte Gruppen: die eigene ist kein Doppelstart
        QVERIFY(doppelstart(kSolo, "Kinder", "C", "Kinder I", "C").art == Doppelstartart::KeinDoppelstart);
        QVERIFY(doppelstart(kSolo, "Kinder", "C", "Junioren I", "C").art == Doppelstartart::Unzulaessig);
        QVERIFY(doppelstart(kDuo, "Junioren I/II", "C", "Kinder II", "C").art == Doppelstartart::Zulaessig); // über Junioren I
        // keine E-Klasse
        QVERIFY(doppelstart(kSolo, "Junioren I", "E", "Kinder II", "E").art == Doppelstartart::Unzulaessig);
        // eigene Klasse in B/A/S: keine Abweichung
        const Doppelstartbefund sen = doppelstart(kSolo, "Hauptgruppe II", "B/A/S", "Senioren I", "A");
        QVERIFY(sen.art == Doppelstartart::Zulaessig && sen.klasse.empty());
        QVERIFY(!doppelstart(kSolo, "Hauptgruppe II", "B/A/S", "Senioren I", "C").klasse.empty());
        // Senioren I nicht in der Hauptgruppe, wie bei den Paaren (Rückmeldung vom 30.12.2026)
        QVERIFY(doppelstart(kSolo, "Hauptgruppe", "S", "Senioren I", "S").art == Doppelstartart::Unzulaessig);
        QVERIFY(doppelstart(kDuo, "Hauptgruppe", "S", "Senioren I", "S").art == Doppelstartart::Unzulaessig);
        // 76.1.12.5: Jugend A → Hauptgruppe S
        const Doppelstartbefund jug = doppelstart(kSolo, "Hauptgruppe", "S", "Jugend", "A");
        QVERIFY(jug.klasse.empty() && jug.zusatz.size() == 1);
        QVERIFY(QString::fromStdString(jug.zusatz[0]).contains(QStringLiteral("F III 76.1.12.5")));
    }

    void startbuch()
    {
        Veranstaltung v = veranstaltung(turnier(kSolo, "OT", "Hauptgruppe", "B/A/S"), 2);
        v.starter[0].startbuch.push_back(buch("Hauptgruppe", "A"));
        v.starter[1].startbuch.push_back(buch("Hauptgruppe", "C"));
        const Turnier &t = v.turniere[0];
        QVERIFY(hatStartbuchbezug(v, t));
        QVERIFY(klasseGehoertZum(v, t, "S") && !klasseGehoertZum(v, t, "C"));
        QCOMPARE(abweichendeKlassen(v, t), std::vector<int>{2});
        QVERIFY(hatStartbuchbezug(v, turnier(kSolo, "OT", "Unter 8", "C")));
        QVERIFY(hatStartbuchbezug(v, turnier(kDuo, "OT", "Junioren I/II", "C")));
        // JMC bleibt ohne
        Turnier jmc = turnier("Solo", "RLT", "Jugend", "", "JMC");
        QVERIFY(!hatStartbuchbezug(v, jmc));
    }

    // F III 75.1, 75.2, 76.1.10
    void kombination()
    {
        const auto p = [](const Turnier &a, Turnier b) {
            b.id = 2;
            Veranstaltung v = veranstaltung(a, 2);
            v.turniere.push_back(b);
            return pruefeKombination(v, v.turniere[0], v.turniere[1]);
        };
        QVERIFY(p(turnier(kSolo, "OT", "Junioren I", "C"), turnier(kSolo, "OT", "Junioren II", "C")).urteil == Kombinationsurteil::Zulaessig);
        QVERIFY(p(turnier(kSolo, "OT", "Unter 8", "C"), turnier(kSolo, "OT", "Kinder I", "C")).urteil == Kombinationsurteil::Zulaessig);
        QVERIFY(p(turnier(kSolo, "OT", "Kinder", "C"), turnier(kSolo, "OT", "Junioren I", "C")).urteil == Kombinationsurteil::Zulaessig);
        QVERIFY(p(turnier(kSolo, "OT", "Hauptgruppe", "C"), turnier(kSolo, "OT", "Hauptgruppe", "B/A/S")).urteil == Kombinationsurteil::Zulaessig);
        QVERIFY(p(turnier(kSolo, "OT", "Hauptgruppe", "D"), turnier(kSolo, "OT", "Hauptgruppe", "B/A/S")).urteil == Kombinationsurteil::Unzulaessig);
        const auto x = p(turnier(kSolo, "OT", "Hauptgruppe", "A"), turnier(kSolo, "OT", "Hauptgruppe", "S"));
        QVERIFY(x.urteil == Kombinationsurteil::Zulaessig);
        QVERIFY2(alles(x.gruende).find("F III 75.2.5") != std::string::npos, alles(x.gruende).c_str());
        // Solo und Synchro Duo nicht zusammen
        QVERIFY(!gemeinsamTanzbar(turnier(kSolo, "OT", "Jugend", "C"), turnier(kDuo, "OT", "Jugend", "C")));
    }

    // F III 76.2.4
    void aufstiegDurchBeschluss()
    {
        const auto r = [](const char *art, const char *form, const char *klasse) {
            const Turnier t = turnier(art, form, "Hauptgruppe", klasse);
            return beschlussrahmen(t, tso("2027").fuerWettbewerbsart(art));
        };
        QVERIFY(r(kSolo, "LM", "C").erlaubt);
        QVERIFY(QString::fromStdString(r(kSolo, "LM", "C").fundstelle).contains(QStringLiteral("F III 76.2.4")));
        QCOMPARE(r(kSolo, "LM", "A").bisPlatz, 3);
        QVERIFY(!r(kSolo, "LM", "S").erlaubt);
        QVERIFY(!r(kSolo, "OT", "C").erlaubt);
        const Beschlussrahmen bas = r(kDuo, "LM", "B/A/S");
        QVERIFY(bas.erlaubt && bas.bisPlatz == 0);
        QVERIFY(QString::fromStdString(bas.text).contains(QStringLiteral("aus der S-Klasse niemand")));
    }

    // 76.1.6: Punkte je Geschlagenen wie bei den Paaren; die Platzierungen im
    // Programm stammen aus der Tabelle der Paare und gelten nicht (dtv-aufstieg.json).
    void keinePaarTabelle()
    {
        const Veranstaltung v = fertig(turnier(kSolo, "OT", "Hauptgruppe", "C"));
        const Turnier &t = v.turniere[0];
        QFile f(QStringLiteral(TZ_REGELWERK_ORDNER "/dtv-aufstieg.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        Aufstiegstabelle tab;
        QVERIFY(ladeAufstiegstabelle(f.readAll(), tab));
        const auto g = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
        for (const Aufstiegszeile &z : aufstiegImTurnier(t, g, tab))
            QVERIFY(!z.platzierung && z.aufstieg == Dreiwert::Unbekannt);
        Turnier paar = t;
        paar.wettbewerbsart = "Einzel";
        int summe = 0;
        for (const Aufstiegszeile &z : aufstiegImTurnier(paar, g, tab))
            summe += z.platzierung;
        QVERIFY(summe > 0);
    }

    // K 1: bis zur S-Klasse mit der A-Lizenz
    void lizenz()
    {
        const Veranstaltung v = veranstaltung(turnier(kSolo, "OT", "Hauptgruppe", "B/A/S"), 1);
        QCOMPARE(lizenzbedarf(v, v.turniere[0]).stufe, 2);
        QCOMPARE(besetzungssoll(v, v.turniere[0]), 5);
    }

    void speichernUndLaden()
    {
        QTemporaryDir ordner;
        const QString pfad = ordner.filePath(QStringLiteral("solo.json"));
        const Veranstaltung v = fertig(turnier(kDuo, "OT", "Junioren I/II", "B", "Latein"));
        QString fehler;
        QVERIFY2(speichere(v, pfad, &fehler), qPrintable(fehler));
        Veranstaltung w;
        QVERIFY2(lade(pfad, w, &fehler), qPrintable(fehler));
        QVERIFY(w.turniere[0].wettbewerbsart == kDuo && w.turniere[0].startgruppe == "Junioren I/II");
        QCOMPARE(gesamtergebnisImTurnier(w.turniere[0], regelnDesTurniers(w, w.turniere[0])).zeilen.size(), std::size_t(8));
    }

    // Annahme: Schlüssel Solo/Duo mit Turnierart Std/Lat, Wertungstyp K/P.
    void ergebnisdatei()
    {
        for (const auto &[art, schluessel, turnierart] : {std::tuple{kSolo, "Solo", "Standard"}, std::tuple{kDuo, "Duo", "Latein"}}) {
            const Veranstaltung v = fertig(turnier(art, "OT", "Hauptgruppe", "C", turnierart));
            const auto e = [&] {
                esv::Optionen x;
                x.endergebnis = true;
                return esv::erzeugeErgebnis(v, 0, x);
            }();
            QStringList befunde;
            for (const auto &b : e.befunde)
                befunde << b.text;
            const QJsonObject o = e.dokument.object();
            QCOMPARE(esv::wettbewerbsart(art), QString::fromLatin1(schluessel));
            // Das Feld je Starter ist nur bei JMC belegt.
            QVERIFY(o["starter"].toArray().at(0).toObject()["wettbewerbsart"].isNull());
            QVERIFY(befunde.join(u'\n').contains(QStringLiteral("nicht dokumentiert")));
            const QString text = QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
            QVERIFY2(!text.contains(QStringLiteral("\"JK\"")) && !text.contains(QStringLiteral("\"JP\"")), "JMC-Wertungstyp");
            QVERIFY(text.contains(QStringLiteral("\"K\"")) && text.contains(QStringLiteral("\"P\"")));
        }
    }

    // Solo und Synchro Duo Standard/Latein: Art, Klasse, Tänze, Personen.
    void esvImport()
    {
        EsvVeranstaltungsdaten d;
        d.veranstaltung.titel = QStringLiteral("Erfundener Solotag");
        d.veranstaltung.von = d.veranstaltung.bis = QDate(2027, 3, 6);
        const auto turnier = [&](int id, const char *art, const char *turnierart, const char *klasse) {
            EsvTurnier t;
            t.id = id;
            t.wettbewerbsart = QLatin1String(art);
            t.turnierart = QLatin1String(turnierart);
            t.startklasseLiga = QLatin1String(klasse);
            t.startgruppe = QStringLiteral("Hgr");
            t.turnierform = QStringLiteral("OT");
            t.von = QDateTime(QDate(2027, 3, 6), QTime(10, 0));
            d.veranstaltung.turniere << t;
        };
        turnier(1, "Solo", "Std", "D");
        turnier(2, "Duo", "Lat", "C");
        turnier(3, "Solo", "Lat", "E");
        const auto starter = [&](int id, int zahl, int turnierId) {
            EsvStarter s;
            s.id = id;
            for (int i = 0; i < zahl; ++i) {
                EsvPerson p;
                p.vorname = QStringLiteral("Kim%1").arg(i);
                p.nachname = QStringLiteral("Probe");
                s.personen << p;
            }
            EsvMeldung m;
            m.turnierId = turnierId;
            s.meldungen << m;
            d.startliste.starter << s;
        };
        starter(11, 1, 1);
        starter(12, 2, 2);
        EsvImportbericht b;
        const Veranstaltung v = veranstaltungAusEsv(d, {}, &b);
        QCOMPARE(v.turniere.size(), std::size_t(3));
        const auto von = [&](const char *nr) { return *std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return t.turnierNummer == nr; }); };
        const Turnier solo = von("1"), duo = von("2"), e = von("3");
        QCOMPARE(QString::fromStdString(solo.wettbewerbsart), QStringLiteral("SoloStdLat"));
        QCOMPARE(solo.taenze.size(), std::size_t(4)); // D ohne Wiener Walzer
        QCOMPARE(QString::fromStdString(duo.wettbewerbsart), QStringLiteral("Synchro Duo"));
        QCOMPARE(duo.taenze.size(), std::size_t(5));
        QVERIFY(e.taenze.empty()); // die ESV nennt den Tanz nicht
        QVERIFY(b.hinweise.join(u'\n').contains(QStringLiteral("nennt den Tanz nicht")));
        QVERIFY(!b.hinweise.join(u'\n').contains(QStringLiteral("JMC")));
        const Starter *s1 = findeStarter(v, solo.meldungen.at(0).starterId), *s2 = findeStarter(v, duo.meldungen.at(0).starterId);
        QVERIFY(s1 && s1->art == StarterArt::Einzel && s1->partnerin.nachname.empty());
        QVERIFY(s2 && s2->art == StarterArt::Paar && s2->partnerin.vorname == "Kim1");
    }
};

QTEST_GUILESS_MAIN(TstSoloSynchro)
#include "tst_solosynchro.moc"
