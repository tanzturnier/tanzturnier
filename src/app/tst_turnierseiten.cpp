// Was die Seiten „Veranstaltung“, „Turnier“, „Startliste“ und „Endrunde“ zeigen und entscheiden, ohne Oberfläche:
// Ergebniszeilen, Platzprüfung, Startliste, Kopieren der Zuteilung, Leitungswechsel, Angaben zum Wettbewerb, Fassungen.
#include "testregelwerk.h"

#include "endrundentext.h"
#include "ergebniszeilen.h"
#include "fassungstext.h"
#include "leitungswechsel.h"
#include "namenstext.h"
#include "startlistentext.h"
#include "turnierangaben.h"
#include "turnierkopie.h"
#include "zuteilungstext.h"

#include "kern/ablauf.h"
#include "kern/stammdaten.h"

#include <QTest>

using namespace tz;

namespace {

Turnier turnier(Veranstaltung &v, int id, int paare, const std::string &klasse = "A")
{
    Turnier t;
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hgr.";
    t.startklasse = klasse;
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.datum = v.datumVon;
    t.wertungsrichterIds = {1, 2, 3};
    for (int n = 1; n <= paare; ++n) {
        Starter s;
        s.id = static_cast<int>(v.starter.size()) + 1;
        s.partner.vorname = "Herr";
        s.partner.nachname = "Probe" + std::to_string(s.id);
        s.partnerin.vorname = "Frau";
        s.partnerin.nachname = "Probe" + std::to_string(s.id);
        s.verein.name = "TC Muster";
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 10 + n;
        t.meldungen.push_back(m);
    }
    return t;
}

Veranstaltung veranstaltung(int turniere = 1, int paare = 3)
{
    Veranstaltung v;
    v.kennung = "turnierseiten";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    for (int i = 1; i <= 3; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('A' + i - 1));
        w.name = "Richter " + w.kennung;
        v.wertungsrichter.push_back(w);
        Funktionaer f;
        f.id = i;
        f.name = "Leitung " + std::to_string(i);
        v.funktionaere.push_back(f);
    }
    for (int i = 1; i <= turniere; ++i)
        v.turniere.push_back(turnier(v, i, paare));
    return v;
}

// plaetze[tanz][paar], jeder Wertungsrichter gleich
Runde endrundeMit(const Turnier &t, const std::vector<std::vector<int>> &plaetze)
{
    Runde r;
    r.art = Rundenart::Endrunde;
    for (const Meldung &m : t.meldungen)
        r.startnummern.push_back(m.startnummer);
    for (const auto &tanz : plaetze) {
        std::vector<std::vector<int>> w;
        for (int p : tanz)
            w.emplace_back(t.wertungsrichterIds.size(), p);
        r.wertungen.push_back(w);
    }
    return r;
}

std::vector<Endrundenzeile> zeilen(const Veranstaltung &v)
{
    const Turnier &t = v.turniere.front();
    const Endrundenauswertung a = werteEndrundeImTurnier(t, t.runden.front());
    if (!a.auswertbar) {
        for (const auto &f : a.fehler)
            qWarning("%s", f.c_str());
        return std::vector<Endrundenzeile>(t.runden.front().startnummern.size());
    }
    return Endrundenzeilen(v, t, t.runden.front(), a).zeilen();
}

} // namespace

class TurnierseitenTest : public QObject {
    Q_OBJECT
private slots:
    // --- Ergebnistabelle
    void ergebnis()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[0].runden.push_back(endrundeMit(v.turniere[0], {{2, 1, 3}, {2, 1, 3}}));
        const auto z = zeilen(v);
        QCOMPARE(z.size(), std::size_t(3));
        QCOMPARE(z[0].startnummer, 12); // nach Plätzen, nicht nach Startnummern
        QCOMPARE(z[0].platz, QStringLiteral("1."));
        QCOMPARE(z[1].platz, QStringLiteral("2."));
        QCOMPARE(z[0].taenze, (QStringList{"1", "1"}));
        QCOMPARE(z[0].summe, QStringLiteral("2"));
        QCOMPARE(z[0].regel, QStringLiteral("9"));
        QVERIFY(z[0].regelHinweis.isEmpty());
        QCOMPARE(z[0].geschlagen, QStringLiteral("2"));
        QCOMPARE(z[2].geschlagen, QStringLiteral("0"));
        QVERIFY(z[0].paar.contains(QStringLiteral("Probe2")));
        QVERIFY(z[0].paarHinweis.isEmpty());
    }
    void ergebnisGeteilt()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[0].runden.push_back(endrundeMit(v.turniere[0], {{1, 2, 3}, {2, 1, 3}}));
        const auto z = zeilen(v);
        QCOMPARE(z[0].platz, QStringLiteral("1.–2."));
        QCOMPARE(z[1].platz, QStringLiteral("1.–2."));
        QCOMPARE(z[0].regel, QStringLiteral("11 · geteilt"));
        QCOMPARE(z[0].regelHinweis, QStringLiteral("Gleichstand in der Summe, entschieden nach Regel 11"));
        QVERIFY(!z[0].nachStichrunde);
    }
    void ergebnisNachStichrunde()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.runden.push_back(endrundeMit(t, {{1, 2, 3}, {2, 1, 3}}));
        Stichrunde s;
        s.nachRunde = 0;
        s.startnummern = {11, 12};
        s.zweck = Stichrundenzweck::PlatzEins;
        s.freiePlaetze = 1;
        s.platzVon = 1;
        s.platzBis = 2;
        s.wertungen = {{{2, 2, 2}, {1, 1, 1}}, {{2, 2, 2}, {1, 1, 1}}};
        s.erfassteZettel = {1, 2, 3};
        t.stichrunden.push_back(s);
        const auto z = zeilen(v);
        QCOMPARE(z[0].startnummer, 12); // Sieger der Stichrunde vorn
        QCOMPARE(z[0].platz, QStringLiteral("1."));
        QCOMPARE(z[1].startnummer, 11);
        QCOMPARE(z[1].platz, QStringLiteral("2."));
        QCOMPARE(z[0].regel, QStringLiteral("SR"));
        QVERIFY(z[0].nachStichrunde);
        QVERIFY(!z[2].nachStichrunde);
        QCOMPARE(z[2].regel, QStringLiteral("9"));
    }
    void ergebnisMitAusfall()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.runden.push_back(endrundeMit(t, {{1, 2, 3}, {1, 2, 3}}));
        Rundenausfall a;
        a.startnummer = 13;
        a.abTanz = 1;
        a.art = Ausfallart::Verletzung;
        t.runden[0].ausfaelle.push_back(a);
        const auto z = zeilen(v);
        QCOMPARE(z[2].paar.section(QStringLiteral(" ("), 1), QStringLiteral("Aufgabe ab Tango)")); // Verletzung bleibt neutral
        QVERIFY(z[2].paarHinweis.endsWith(QStringLiteral("Kein Grund eingetragen.")));
    }
    void ergebnisDisqualifiziert()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.runden.push_back(endrundeMit(t, {{1, 2, 3}, {0, 1, 2}}));
        Rundenausfall a;
        a.startnummer = 11;
        a.abTanz = 1;
        a.art = Ausfallart::Disqualifikation;
        a.begruendung = "Probe";
        t.runden[0].ausfaelle.push_back(a);
        const auto z = zeilen(v);
        QCOMPARE(z.size(), std::size_t(3));
        QCOMPARE(z.back().startnummer, 11); // hinter den platzierten Paaren
        QVERIFY(z.back().platz.endsWith(u'D'));
        QCOMPARE(z.back().geschlagen, QStringLiteral("–"));
        QCOMPARE(z.back().paarHinweis, QStringLiteral("disqualifiziert\nGrund: Probe"));
    }
    void ergebnisFehltNoch()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        const Ergebnistext text(v, t);
        QCOMPARE(text.ohneWertung(nullptr), QStringLiteral("Noch keine Endrunde angelegt."));
        Runde r = endrundeMit(t, {{1, 2, 3}, {1, 2, 0}});
        QVERIFY(text.ohneWertung(&r).isEmpty());
        QCOMPARE(Ergebnistext::nichtAuswertbar(werteEndrundeImTurnier(t, r)),
                 QStringLiteral("Ergebnis folgt, sobald alle Wertungen vollständig sind."));
        r = endrundeMit(t, {{1, 2, 3}, {1, 2, 2}});
        QVERIFY(Ergebnistext::nichtAuswertbar(werteEndrundeImTurnier(t, r)).startsWith(QStringLiteral("Ergebnis folgt, sobald alle Wertungen gültig sind")));
        r.startnummern.clear();
        QCOMPARE(text.ohneWertung(&r), QStringLiteral("Endrunde ohne Paare, Tänze oder Wertungsrichter."));
    }
    void ergebnisspalten()
    {
        const Veranstaltung v = veranstaltung();
        const auto s = Ergebnistext(v, v.turniere[0]).spalten(endrundeMit(v.turniere[0], {{1, 2, 3}, {1, 2, 3}}));
        QStringList namen;
        for (const Ergebnisspalte &x : s) {
            namen << x.name;
            QVERIFY2(!x.hinweis.isEmpty(), qPrintable(x.name));
            QVERIFY(!x.versteckt);
        }
        QCOMPARE(namen, (QStringList{"Platz", "Nr.", "Paar", "LW", "TG", "Summe", "Regel", "Geschlagen"}));
        QCOMPARE(s[3].hinweis, QStringLiteral("Langsamer Walzer"));
    }

    // --- Endrunde
    void platzpruefung()
    {
        const std::vector<std::vector<int>> w{{1, 1}, {2, 1}, {3, 0}, {4, 9}};
        const Platzpruefung gut(w, 0), schlecht(w, 1);
        QVERIFY(gut.fertig());
        QVERIFY(!gut.istDoppelt(0));
        QVERIFY(!schlecht.fertig());
        QCOMPARE(schlecht.fehlt(), (std::vector<int>{2, 3, 4}));
        QCOMPARE(schlecht.doppelt(), (std::vector<int>{1}));
        QVERIFY(schlecht.istDoppelt(1));
        QVERIFY(!schlecht.istDoppelt(2)); // offen
        QVERIFY(!schlecht.istDoppelt(3)); // außerhalb der Plätze
        QCOMPARE(Endrundentext::pruefhinweis(QStringLiteral("B"), schlecht), QStringLiteral("B\nfehlt: 2, 3, 4\ndoppelt: 1"));
        QCOMPARE(Endrundentext::pruefhinweis(QStringLiteral("A"), gut), QStringLiteral("A"));
    }
    void endrundenstarterOhneRunde()
    {
        const Veranstaltung v = veranstaltung();
        const Endrundenstarter s = endrundenstarter(v, v.turniere[0]);
        QVERIFY(s.ersteRunde);
        QVERIFY(s.hindernis.isEmpty());
    }
    void endrundenstarterAusStartliste()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.runden.push_back(endrundeMit(t, {{0, 0, 0}, {0, 0, 0}}));
        std::swap(t.meldungen[0], t.meldungen[2]);
        t.meldungen[1].anwesenheit = Anwesenheit::FehltEntschuldigt;
        QCOMPARE(endrundenstarter(v, t).nummern, (std::vector<int>{11, 13})); // aufsteigend, ohne Fehlende
        t.meldungen[0].status = Meldestatus::Abgemeldet;
        t.meldungen[2].status = Meldestatus::Abgemeldet;
        QVERIFY(!endrundenstarter(v, t).hindernis.isEmpty());
    }
    void endrundentexte()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QCOMPARE(Endrundentext(v, t, nullptr).anlegenKnopf(), QStringLiteral("Endrunde aus Startliste anlegen (3 Paare)"));
        QVERIFY(Endrundentext(v, t, nullptr).umfang().isEmpty());
        QVERIFY(Endrundentext(v, t, nullptr).nochKeine().contains(QStringLiteral("Startliste")));
        const Runde r = endrundeMit(t, {{1, 2, 3}, {1, 2, 3}});
        const Endrundentext text(v, t, &r);
        QCOMPARE(text.anlegenKnopf(), QStringLiteral("Neu aus Startliste anlegen …"));
        QCOMPARE(text.umfang(), QStringLiteral("3 Paare · 3 Wertungsrichter · 2 Tänze"));
        QVERIFY(text.bedienung(false).startsWith(QStringLiteral("Ziffer = Platz")));
        QVERIFY(text.bedienung(true).startsWith(QStringLiteral("Die Runde ist beendet.")));
        t.taenze.clear();
        t.wertungsrichterIds.clear();
        QCOMPARE(Endrundentext(v, t, nullptr).umfang(),
                 QStringLiteral("Keine Wertungsrichter zugeteilt (Seite Turnier, Reiter Wertungsrichter). — Keine Tänze gewählt (Seite Turnier)."));
        QVERIFY(Endrundentext::neuAnlegen(1).contains(QStringLiteral("1 erfasster Wertung wird")));
        QVERIFY(Endrundentext::neuAnlegen(2).contains(QStringLiteral("2 erfasster Wertungen wird")));
    }

    // --- Startliste
    void startliste()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(Startlistentext(v, t).zaehler(), QStringLiteral("3 gemeldet · 1 anwesend"));
        QVERIFY(!Startlistentext(v, t).hinweise().contains(QStringLiteral("eindeutig")));
        t.meldungen[1].startnummer = 11;
        v.starter[2].gesperrt = true;
        const Startlistentext text(v, t);
        QVERIFY(text.nummerDoppelt(11));
        QVERIFY(!text.nummerDoppelt(13));
        QVERIFY(text.hinweise().startsWith(QStringLiteral("Nr. 13 ist vorläufig gesperrt")));
        QVERIFY(text.hinweise().contains(QStringLiteral("\nStartnummern sind nicht eindeutig (rot markiert).")));
    }
    void startnummerAbgelehnt()
    {
        Veranstaltung v = veranstaltung();
        const Startlistentext text(v, v.turniere[0]);
        QCOMPARE(text.nummerAbgelehnt(false, 0), QStringLiteral("Bitte eine positive ganze Zahl eingeben."));
        QCOMPARE(text.nummerAbgelehnt(true, -1), QStringLiteral("Bitte eine positive ganze Zahl eingeben."));
        v.startnummernModus = StartnummernModus::Einheitlich;
        QVERIFY(text.nummerAbgelehnt(true, 7).contains(QStringLiteral("7 ist in der Veranstaltung")));
        v.startnummernModus = StartnummernModus::JeTag;
        QVERIFY(text.nummerAbgelehnt(true, 7).contains(QStringLiteral("7 ist an diesem Turniertag")));
        v.startnummernModus = StartnummernModus::JeTurnier;
        QCOMPARE(text.nummerAbgelehnt(true, 7), QStringLiteral("Startnummer 7 ist schon vergeben."));
    }
    void setzungshinweis()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QVERIFY(Startlistentext(v, t).setzungshinweis(t.meldungen[0]).isEmpty());
        t.meldungen[0].weltranglistenplatz = 5;
        t.weltranglisteStand = "2027-03-01";
        QCOMPARE(Startlistentext(v, t).setzungshinweis(t.meldungen[0]), QStringLiteral("Weltrangliste der WDSF: Platz 5 (Stand 01.03.2027)."));
        t.runden.emplace_back();
        QVERIFY(Startlistentext(v, t).setzungshinweis(t.meldungen[0]).endsWith(QStringLiteral("\nNach dem Anlegen der ersten Runde nicht mehr änderbar.")));
    }
    void meldungNachAbschlussGesperrt()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        Meldung neu = t.meldungen[0];
        neu.status = Meldestatus::Abgemeldet;
        QVERIFY(meldungGesperrt(v, t, t.meldungen[0], neu).empty());
        t.runden.push_back(endrundeMit(t, {{1, 2, 3}, {1, 2, 3}}));
        QVERIFY(!meldungGesperrt(v, t, t.meldungen[0], neu).empty()); // hat schon getanzt
        QVERIFY(meldungGesperrt(v, t, t.meldungen[0], t.meldungen[0]).empty());
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(meldungGesperrt(v, t, t.meldungen[0], t.meldungen[0]), aenderungGesperrt(v, t));
    }
    void starterzelle()
    {
        Starter s;
        s.partner.dtvId = "DE1";
        s.partnerin.wdsfId = "77";
        uebernimmStarterzelle(s, 1, QStringLiteral(" Anton  von Probe "));
        uebernimmStarterzelle(s, 2, QStringLiteral("Berta Probe"));
        uebernimmStarterzelle(s, 3, QStringLiteral(" TC Muster "));
        QCOMPARE(s.partner.vorname, std::string("Anton von"));
        QCOMPARE(s.partner.nachname, std::string("Probe"));
        QCOMPARE(s.partner.dtvId, std::string("DE1")); // Lizenznummern bleiben
        QCOMPARE(s.partnerin.wdsfId, std::string("77"));
        QCOMPARE(personText(s.partnerin), QStringLiteral("Berta Probe"));
        QCOMPARE(s.verein.name, std::string("TC Muster"));
        s.art = StarterArt::Team;
        uebernimmStarterzelle(s, 1, QStringLiteral("Team Probe"));
        QCOMPARE(s.teamname, std::string("Team Probe"));
        QCOMPARE(s.partner.nachname, std::string("Probe"));
    }

    // --- Turnierleitung
    void leitungswechselVorBeginn()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.rollen.turnierleiterId = 1;
        Rollen neu = t.rollen;
        neu.turnierleiterId = 2;
        QVERIFY(!Leitungswechsel(v, t, neu).begruendungNoetig());
        t.runden.push_back(endrundeMit(t, {{1, 2, 3}, {1, 2, 3}}));
        QVERIFY(!Leitungswechsel(v, t, t.rollen).begruendungNoetig()); // nichts gewechselt
        QVERIFY(Leitungswechsel(v, t, neu).begruendungNoetig());
    }
    void leitungswechselVermerk()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.rollen.turnierleiterId = 1;
        t.rollen.beisitzerIds = {2};
        t.runden.push_back(endrundeMit(t, {{1, 2, 3}, {1, 2, 3}}));
        Rollen neu = t.rollen;
        neu.turnierleiterId = 3;
        neu.beisitzerIds.clear();
        const Leitungswechsel w(v, t, neu);
        QVERIFY(w.frage().contains(QStringLiteral("Nur in begründeten Ausnahmefällen.")));
        QCOMPARE(QString::fromStdString(w.vermerk(QStringLiteral("erkrankt"))),
                 QStringLiteral("Turnierleiter gewechselt: Leitung 1 → Leitung 3. Beisitzer gewechselt: Leitung 2 → –. Begründung: erkrankt (TSO D 2.2)"));
    }
    void kopieZiele()
    {
        Veranstaltung v = veranstaltung(3);
        v.turniere[0].rollen.turnierleiterId = 1;
        v.turniere[0].rollen.musikIds = {2, 3};
        v.turniere[2].runden.push_back(endrundeMit(v.turniere[2], {{1, 2, 3}, {1, 2, 3}}));
        const Turnierkopie k(v, 0, true);
        QCOMPARE(k.besetzt(), (std::vector<Planrolle>{Planrolle::Turnierleiter, Planrolle::Musik})); // leere Rollen fehlen
        QCOMPARE(k.rollen()[1].personen, (QStringList{"Leitung 2", "Leitung 3"}));
        QCOMPARE(k.mitLeitung(), QStringLiteral("Turnierleitung mitkopieren (Turnierleiter, Musik/DJ)"));
        QCOMPARE(k.ziele().size(), std::size_t(2)); // ohne das Turnier selbst
        QCOMPARE(k.ziele()[0].turnierId, 2);
        QVERIFY(!k.ziele()[0].begonnen && k.ziele()[0].hinweis.isEmpty());
        QVERIFY(k.ziele()[1].begonnen);
        QCOMPARE(k.ziele()[1].text, QStringLiteral("Turnier 3 – hat begonnen"));
        QVERIFY(k.ziele()[1].hinweis.contains(QStringLiteral("D 2.2")));
        QVERIFY(Turnierkopie(v, 0, false).ziele()[1].hinweis.contains(QStringLiteral("Wertungsgericht")));
        QVERIFY(!k.rolleFehlt());
        QVERIFY(k.titel() != Turnierkopie(v, 0, false).titel());
        QCOMPARE(Turnierkopie(v, 0, false).kopf(), QStringLiteral("Die 3 Wertungsrichter von „Turnier 1“ in diese Turniere übernehmen:"));
    }
    void kopieRolleFehlt()
    {
        Veranstaltung v = veranstaltung(2);
        v.turniere[0].rollen.beisitzerIds = {1};
        v.turniere[1].turnierform = "WDSF World Open";
        QCOMPARE(verbandDesTurniers(v.turniere[1]), Verband::WDSF);
        QVERIFY(Turnierkopie(v, 0, true).rolleFehlt());
        v.turniere[0].rollen = {};
        QVERIFY(!Turnierkopie(v, 0, true).rolleFehlt());
    }
    void kopiere()
    {
        Veranstaltung v = veranstaltung(3);
        v.turniere[0].rollen.turnierleiterId = 1;
        v.turniere[0].wertungsrichterIds = {1, 3};
        v.turniere[1].rollen.turnierleiterId = 2;
        std::swap(v.turniere[0], v.turniere[2]); // andere Folge als beim Öffnen des Dialogs: Es zählen die IDs.
        const Kopierergebnis e = kopiereInTurniere(v, 1, {2}, {Planrolle::Turnierleiter}, true);
        QVERIFY(e.kopiert);
        QCOMPARE(v.turniere[1].rollen.turnierleiterId, 1);
        QCOMPARE(v.turniere[1].wertungsrichterIds.size(), std::size_t(3)); // nur die Leitung
        QCOMPARE(v.turniere[0].rollen.turnierleiterId, 0);
        QCOMPARE(e.vorher.size(), std::size_t(1));
        QCOMPARE(e.vorher[0].second.turnierleiterId, 2);
        const auto neu = neuInDerLeitung(v, e.vorher);
        QCOMPARE(neu.size(), std::size_t(1));
        QCOMPARE(neu[0].person->id, 1);
        QCOMPARE(neu[0].turnier, 1);
        QVERIFY(neuInDerLeitung(v, {{1, v.turniere[1].rollen}}).empty());
        QVERIFY(kopiereInTurniere(v, 1, {3}, {}, false).kopiert);
        QCOMPARE(v.turniere[0].wertungsrichterIds, (std::vector<int>{1, 3}));
        QVERIFY(!kopiereInTurniere(v, 99, {2}, {}, true).kopiert); // Quelle gelöscht
        QVERIFY(!kopiereInTurniere(v, 1, {}, {}, true).kopiert);
    }
    void folgeDerPersonen()
    {
        QCOMPARE(mitBisherigerFolge({5, 2, 9}, {1, 2, 5}), (std::vector<int>{5, 2, 1}));
        QCOMPARE(mitBisherigerFolge({}, {3, 1}), (std::vector<int>{3, 1}));
        QVERIFY(mitBisherigerFolge({4}, {}).empty());
    }

    // --- Zuteilung der Wertungsrichter
    void zuteilungFolgtDerZentralenListe()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.wertungsrichterIds = {3, 1};
        QCOMPARE(zuteilungMit(v, t, 2, true), (std::vector<int>{1, 2, 3}));
        QCOMPARE(zuteilungMit(v, t, 1, false), (std::vector<int>{3}));
        QCOMPARE(zuteilungMit(v, t, 3, true), (std::vector<int>{1, 3})); // schon dabei
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{3, 1}));        // nur berechnet
    }
    void berichtigungStehtImBericht()
    {
        const Veranstaltung v = veranstaltung();
        const Turnier &t = v.turniere[0];
        const QString zu = QString::fromStdString(berichtigungsvermerk(v, t, 2, true, QStringLiteral("vertippt")));
        QVERIFY2(zu.contains(QStringLiteral("B Richter B zugeteilt")), qPrintable(zu));
        QVERIFY2(zu.contains(QStringLiteral("kein Austausch")), qPrintable(zu));
        QVERIFY2(zu.endsWith(QStringLiteral("Begründung: vertippt")), qPrintable(zu));
        const QString ab = QString::fromStdString(berichtigungsvermerk(v, t, 2, false, QStringLiteral("vertippt")));
        QVERIFY2(ab.contains(QStringLiteral("B Richter B abgewählt")), qPrintable(ab));
    }
    void warnungZurAnzahl()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        const auto texte = [&](const Wettbewerbsart *art) { return Zuteilungswarnung(v, t, art).texte().join(u'\n'); };
        const QString gerade = QStringLiteral("Gerade Anzahl");
        // Ohne Regelwerk gilt die Mindestzahl 3.
        QVERIFY2(!texte(nullptr).contains(QStringLiteral("zugeteilt – für")), qPrintable(texte(nullptr)));
        QVERIFY(!texte(nullptr).contains(gerade));
        t.wertungsrichterIds = {1, 2};
        QVERIFY2(texte(nullptr).contains(QStringLiteral("2 Wertungsrichter zugeteilt – für OT sind mindestens 3 vorgesehen.")), qPrintable(texte(nullptr)));
        QVERIFY(texte(nullptr).contains(gerade));
        // Nennt schon die Prüfung vor dem Start die Zahl, steht nur ihr Satz dort.
        t.turnierform = "RLT"; // vorgesehen sind 7
        t.wertungsrichterIds = {1, 2, 3};
        const Wettbewerbsart *art = Turnierangaben(v, &tso("2027"), t).wettbewerbsart();
        QVERIFY(art);
        QVERIFY2(texte(art).contains(QStringLiteral("vorgesehen sind 7")), qPrintable(texte(art)));
        QVERIFY2(!texte(art).contains(QStringLiteral("sind mindestens")), qPrintable(texte(art)));
        t.wertungsrichterIds.clear();
        QVERIFY(!texte(nullptr).contains(gerade));
    }

    // --- Angaben zum Wettbewerb
    void wettbewerbNachWertungGesperrt()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        t.runden.push_back(endrundeMit(t, {{1, 2, 3}, {1, 2, 3}}));
        Turnierangaben a(v, &tso("2027"), t);
        QVERIFY(!a.setze(Angabe::Turnierart, "Latein").empty());
        QCOMPARE(t.turnierart, std::string("Standard"));
        QVERIFY(!a.setze(Angabe::Wettbewerbsart, "Formation").empty());
        QCOMPARE(t.wettbewerbsart, std::string("Einzel"));
        QVERIFY(a.setze(Angabe::Turnierart, "Standard").empty()); // unverändert
    }
    void turnierartBelegtTaenze()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        Turnierangaben a(v, &tso("2027"), t);
        QVERIFY(a.setze(Angabe::Turnierart, "Latein").empty());
        QCOMPARE(t.turnierart, std::string("Latein"));
        QVERIFY(std::find(t.taenze.begin(), t.taenze.end(), "Langsamer Walzer") == t.taenze.end());
        QVERIFY(!t.taenze.empty());
        QVERIFY(a.wettbewerbsart());
        QVERIFY(!Turnierangaben(v, nullptr, t).wettbewerbsart());
    }
    void angabenVergleichenUndUebernehmen()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        Turnier erwartet = t;
        Turnierangaben a(v, &tso("2027"), t);
        QVERIFY(a.setze(Angabe::Startklasse, t.startklasse).empty()); // auch mit dem Feld selbst als Wert
        QCOMPARE(t.startklasse, erwartet.startklasse);
        QVERIFY(gleicheAngaben(t, erwartet));
        QVERIFY(a.setze(Angabe::Startgruppe, "Sen. I").empty());
        QCOMPARE(t.startgruppe, std::string("Sen. I"));
        QVERIFY(!gleicheAngaben(t, erwartet));
        uebernimmAngaben(t, erwartet);
        QVERIFY(gleicheAngaben(t, erwartet));
    }
    void verlust()
    {
        Veranstaltung v = veranstaltung();
        const Turnier alt = [&] { Turnier t = v.turniere[0]; t.meisterschaftsplaetze = 2; t.rollen.beisitzerIds = {1}; return t; }();
        QVERIFY(verlustBeimUmstellen(alt, alt).isEmpty());
        Turnier neu = alt;
        neu.startklasse.clear();
        neu.taenze = {"Tango"};
        neu.meisterschaftsplaetze = 0;
        neu.rollen.beisitzerIds.clear();
        QCOMPARE(verlustBeimUmstellen(alt, neu), (QStringList{"Startklasse: A → leer", "Tänze: Langsamer Walzer, Tango → Tango", "Meisterschaftsplätze: 2 → 0", "Beisitzer: entfällt"}));
        QVERIFY(verlustBeimUmstellen(neu, alt).filter(QStringLiteral("Startklasse")).isEmpty()); // Vorher Leeres geht nicht verloren.
    }

    // --- Regelwerksfassung
    void datumswechsel()
    {
        Veranstaltung v = veranstaltung();
        v.regelwerk.tso = "2026";
        v.datumVon = "2026-12-19";
        const Fassungstext text(v);
        QVERIFY(!text.datumswechsel(Verband::DTV, "2026-12-20")); // gleiche Fassung
        const auto w = text.datumswechsel(Verband::DTV, "2027-03-06");
        QVERIFY(w);
        QCOMPARE(w->kennung, std::string("2027"));
        QVERIFY(w->frage.startsWith(QStringLiteral("Das neue Datum fällt unter ")));
        v.turniere.clear();
        QVERIFY(text.datumswechsel(Verband::DTV, "2027-03-06")->frage.isEmpty()); // ohne Turniere still
        v.regelwerk.tso = "2027";
        QVERIFY(!text.datumswechsel(Verband::DTV, "2027-03-06")); // schon umgestellt
    }
    void fassungsinfo()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(Fassungstext(v).info().startsWith(QStringLiteral("Vorgabe aus dem Datum der Veranstaltung.")));
        v.regelwerk.tso = "2026";
        QVERIFY(Fassungstext(v).info().startsWith(QStringLiteral("Abweichend von der Vorgabe aus dem Datum (")));
        v.regelwerk.tso = "fehlt";
        QVERIFY(Fassungstext(v).info().contains(QStringLiteral("Die gespeicherte Fassung „fehlt“ (")));
    }
    void zusammenfassung()
    {
        Veranstaltung v = veranstaltung(2);
        QCOMPARE(Fassungstext(v).zusammenfassung(),
                 QStringLiteral("2 Turnier(e) · 6 Starter in der zentralen Liste · 6 Meldungen · 3 Wertungsrichter · 0 Fläche(n) · 0 Wertungspanel(s)"));
        v.turniere.clear();
        QVERIFY(Fassungstext(v).zusammenfassung().startsWith(QStringLiteral("Noch keine Turniere.")));
    }
};

QTEST_GUILESS_MAIN(TurnierseitenTest)
#include "tst_turnierseiten.moc"
