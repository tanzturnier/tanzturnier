// Check-in über die Veranstaltung: Bereich, Schnellsuche, Anwesenheit, Nachmeldung.
// Nur erfundene Namen.
#include "kern/checkin.h"
#include "kern/sha256.h"
#include "kern/startgeld.h"
#include "kern/startbuch.h"
#include "kern/stammdaten.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QtTest>

using namespace tz;

namespace {

Starter paar(int id, const char *herr, const char *dame, const char *dtv = "")
{
    Starter s;
    s.id = id;
    s.partner = {"Max", herr, dtv, ""};
    s.partnerin = {"Erika", dame, "", ""};
    s.verein.name = "TSC Beispielstadt";
    return s;
}

// Zwei Tage, drei Turniere; Paar 1 tanzt Samstag zwei Turniere.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.starter = {paar(1, "Mustermann", "Musterfrau", "12345"), paar(2, "Beispiel", "Probe"), paar(3, "Übermut", "Lustig")};
    for (const char *datum : {"2026-12-19", "2026-12-19", "2026-12-20"}) {
        Turnier t;
        t.datum = datum;
        v.turniere.push_back(t);
    }
    melde(v, v.turniere[0], 1);
    melde(v, v.turniere[1], 1);
    melde(v, v.turniere[0], 2);
    melde(v, v.turniere[2], 3);
    return v;
}

} // namespace

class TstCheckin : public QObject {
    Q_OBJECT
private slots:
    // Befund CH3-1 vom 1.1.2027: Am ersten Morgen ist noch niemand eingecheckt, trotzdem gilt der Tag.
    void checkinAmErstenMorgen()
    {
        Veranstaltung v = veranstaltung();
        QCOMPARE(checkinStarttag(v, "2026-12-19"), std::string("2026-12-19"));
        QCOMPARE(checkinStarttag(v, "2026-12-20"), std::string("2026-12-20"));
        QCOMPARE(checkinStarttag(v, "2026-12-18"), std::string()); // vorher: alle Tage
        v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(checkinStarttag(v, "2026-12-18"), std::string("2026-12-19"));
        v.turniere.pop_back();
        QCOMPARE(checkinStarttag(v, "2026-12-19"), std::string()); // eintägig: nichts zu wählen
    }

    void anwesendNurFuerHeuteOderGewaehlt()
    {
        Veranstaltung v = veranstaltung();
        const Turnier sa = v.turniere[0], so = v.turniere[2];
        const Checkinbereich alle, samstag{"2026-12-19", -1}, sonntag{"2026-12-20", -1}, turnierSo{"", 2};
        QVERIFY(anwesendVorschlagen(v, alle, sa, "2026-12-19"));
        QVERIFY(!anwesendVorschlagen(v, alle, so, "2026-12-19"));
        QVERIFY(!anwesendVorschlagen(v, alle, sa, "2026-12-20"));
        QVERIFY(!anwesendVorschlagen(v, alle, sa, "2026-12-18"));
        // Vorabend: Tag oder Turnier ausdrücklich gewählt
        QVERIFY(anwesendVorschlagen(v, samstag, sa, "2026-12-18"));
        QVERIFY(anwesendVorschlagen(v, sonntag, so, "2026-12-19"));
        QVERIFY(anwesendVorschlagen(v, turnierSo, so, "2026-12-19"));
        QVERIFY(!anwesendVorschlagen(v, samstag, sa, "2026-12-20")); // steht noch von gestern da
        v.turniere.pop_back();
        QVERIFY(anwesendVorschlagen(v, alle, sa, "2026-12-18")); // eintägig: kein anderer Tag
    }

    // Befund der Gegenprüfung vom 1.1.2027: Ohne Datum fehlte das Turnier am ersten Morgen in der Liste.
    void turnierOhneDatumAnJedemTag()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[1].datum.clear();
        QCOMPARE(turniereImBereich(v, {"2026-12-19", -1}), (std::vector<int>{0, 1}));
        QCOMPARE(turniereImBereich(v, {"2026-12-20", -1}), (std::vector<int>{1, 2}));
        QCOMPARE(turniereImBereich(v, {"", 2}), (std::vector<int>{2}));
        const Turnier &t = v.turniere[1];
        for (const Checkinbereich &b : {Checkinbereich{}, {"2026-12-19", -1}, {"2026-12-20", -1}, {"", 1}})
            for (const char *heute : {"2026-12-18", "2026-12-19", "2026-12-20"})
                QVERIFY(anwesendVorschlagen(v, b, t, heute)); // wie ein heutiges
        v.wertungsrichter.push_back({});
        v.wertungsrichter.front().id = 7;
        v.turniere[1].wertungsrichterIds = {7};
        v.turniere[0].wertungsrichterIds = v.turniere[2].wertungsrichterIds = {};
        QCOMPARE(wertungsrichterZumCheckin(v, "2026-12-19").size(), size_t(1));
        QCOMPARE(wertungsrichterZumCheckin(v, "2026-12-20").size(), size_t(1));
    }

    // Buchung eines Check-in-Platzes über das Netz.
    void buchungGanzOderGarNicht()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[0].id = 11, v.turniere[1].id = 12, v.turniere[2].id = 13;
        Checkinbuchung b;
        b.kennung = "c-1";
        b.zeitpunkt = "2026-12-19T09:00:00";
        b.starterId = 1;
        b.eintraege = {{11, Anwesenheit::Offen, Anwesenheit::Anwesend, false, Sonderstart::Keine},
                       {12, Anwesenheit::Offen, Anwesenheit::FehltEntschuldigt, false, Sonderstart::Keine}};
        QCOMPARE(bucheCheckin(v, b), std::string());
        QCOMPARE(v.turniere[0].meldungen[0].anwesenheit, Anwesenheit::Anwesend);
        QCOMPARE(v.turniere[0].meldungen[0].eingechecktUm, b.zeitpunkt);
        QCOMPARE(v.turniere[1].meldungen[0].anwesenheit, Anwesenheit::FehltEntschuldigt);
        QCOMPARE(bucheCheckin(v, b), std::string()); // doppelt gesendet
        QCOMPARE(v.turniere[0].meldungen[0].anwesenheit, Anwesenheit::Anwesend);
        // Jemand anders hat inzwischen etwas Drittes eingetragen: nichts wird geändert.
        b.eintraege = {{11, Anwesenheit::Anwesend, Anwesenheit::Offen, false, Sonderstart::Keine},
                       {12, Anwesenheit::Offen, Anwesenheit::Anwesend, false, Sonderstart::Keine}};
        QVERIFY(!bucheCheckin(v, b).empty());
        QCOMPARE(v.turniere[0].meldungen[0].anwesenheit, Anwesenheit::Anwesend);
        b.eintraege = {{99, Anwesenheit::Offen, Anwesenheit::Anwesend, false, Sonderstart::Keine}};
        QVERIFY(!bucheCheckin(v, b).empty());
    }

    void buchungNachmeldungUndWertungsrichter()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[0].id = 11, v.turniere[1].id = 12, v.turniere[2].id = 13;
        Checkinbuchung b;
        b.kennung = "c-2";
        b.zeitpunkt = "2026-12-19T09:00:00";
        b.starterId = 2;
        b.eintraege = {{12, {}, {}, true, Sonderstart::Keine}};
        v.checkin.nachmeldung = Nachmeldemodus::NichtErlauben;
        QVERIFY(!bucheCheckin(v, b).empty());
        QCOMPARE(v.turniere[1].meldungen.size(), size_t(1));
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        QCOMPARE(bucheCheckin(v, b), std::string());
        QCOMPARE(bucheCheckin(v, b), std::string());
        QCOMPARE(v.turniere[1].meldungen.size(), size_t(2));
        QCOMPARE(v.turniere[1].meldungen[1].anwesenheit, Anwesenheit::Anwesend);

        Wertungsrichter w;
        w.id = 7;
        v.wertungsrichter.push_back(w);
        v.turniere[0].wertungsrichterIds = {7};
        Checkinbuchung wr;
        wr.kennung = "c-3";
        wr.zeitpunkt = b.zeitpunkt;
        wr.wertungsrichterId = 7;
        wr.tag = "2026-12-19";
        QCOMPARE(bucheCheckin(v, wr), std::string());
        QCOMPARE(wrAnwesenheit(v, 7, wr.tag), WrAnwesenheit::Anwesend);
        wr.wrNeu = WrAnwesenheit::Abgemeldet; // sah noch „offen“
        QVERIFY(!bucheCheckin(v, wr).empty());
    }

    void codeMitZusatz()
    {
        const auto hex = [](const std::string &s) {
            const auto h = sha256(s);
            return QByteArray(reinterpret_cast<const char *>(h.data()), 32).toHex();
        };
        // Prüfwerte aus FIPS 180-4; dazu die Längen um die Blockgrenze gegen Qt.
        QCOMPARE(hex("abc"), QByteArray("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        for (int n = 0; n < 200; ++n)
            QCOMPARE(hex(std::string(static_cast<std::size_t>(n), '\xE4')),
                     QCryptographicHash::hash(QByteArray(n, '\xE4'), QCryptographicHash::Sha256).toHex());

        Veranstaltung v = veranstaltung();
        QCOMPARE(checkincodeStarter(v, 1), std::string("TZ-S-1")); // noch kein Geheimnis
        v.checkin.codeSchluessel = "geheim-a";
        const std::string code = checkincodeStarter(v, 1);
        QVERIFY(QRegularExpression("^TZ-S-1[BCDFGHJKLMNPQRSTVWX]{5}$").match(QString::fromStdString(code)).hasMatch());
        const auto pruefe = [&](const std::string &c) { return pruefeCheckincode(v, leseCheckincode(c)); };
        QCOMPARE(pruefe(code), Codepruefung::Gueltig);
        QCOMPARE(leseCheckincode(code).id, 1);
        // Scanner mit anderer Belegung: klein, Y statt Z, ß statt Bindestrich
        QCOMPARE(pruefe(QString::fromStdString(code).toLower().replace("tz-s-", QString::fromUtf8("tyßsß")).toStdString()), Codepruefung::Gueltig);
        QCOMPARE(pruefe("TZ-S-1"), Codepruefung::OhneZusatz);
        QCOMPARE(pruefe("TZ-S-2" + code.substr(6)), Codepruefung::Falsch); // Zusatz eines anderen Paars
        QCOMPARE(pruefe("TZ-W-1" + code.substr(6)), Codepruefung::Falsch);
        for (const char *kaputt : {"TZ-S-1BCD", "TZ-S-1BCDFGH", "TZ-S-1BCDAE", "TZ-S-1-23", "TZ-S-BCDFG"})
            QCOMPARE(leseCheckincode(kaputt).art, char(0));

        // Am Schalter: richtig und alt findet das Paar, falsch nicht.
        QCOMPARE(sucheZumCheckin(v, {}, code).size(), std::size_t(1));
        QCOMPARE(sucheZumCheckin(v, {}, "TZ-S-1").size(), std::size_t(1));
        QVERIFY(sucheZumCheckin(v, {}, "TZ-S-2" + code.substr(6)).empty());
        // Andere Veranstaltung, anderer Zusatz.
        v.checkin.codeSchluessel = "geheim-b";
        QCOMPARE(pruefe(code), Codepruefung::Falsch);
    }

    void bereichNachTagOderTurnier()
    {
        const Veranstaltung v = veranstaltung();
        QCOMPARE(turniertage(v), (std::vector<std::string>{"2026-12-19", "2026-12-20"}));
        QCOMPARE(turniereImBereich(v, {"2026-12-19", -1}), (std::vector<int>{0, 1}));
        QCOMPARE(turniereImBereich(v, {"", -1}).size(), size_t(3));
        QCOMPARE(turniereImBereich(v, {"", 2}), (std::vector<int>{2}));
    }

    void schnellsucheEinFeld()
    {
        const Veranstaltung v = veranstaltung();
        const Checkinbereich sa{"2026-12-19", -1};
        auto ids = [&](const std::string &e, const Checkinbereich &b) {
            std::vector<int> r;
            for (const auto &t : sucheZumCheckin(v, b, e))
                r.push_back(t.starterId);
            return r;
        };
        QCOMPARE(ids("muster", sa), (std::vector<int>{1}));     // Teil des Nachnamens
        QCOMPARE(ids("*probe*", sa), (std::vector<int>{2}));    // Platzhalter, Partnerin
        QCOMPARE(ids("12345", sa), (std::vector<int>{1}));      // Verbands-ID
        const int nr2 = meldungVon(v.turniere[0], 2)->startnummer;
        QCOMPARE(ids(std::to_string(nr2), sa), (std::vector<int>{2})); // Startnummer
        QVERIFY(ids("übermut", sa).empty());                    // anderer Tag
        QCOMPARE(ids("ÜBERMUT", {"", -1}), (std::vector<int>{3})); // Umlaut, Groß/Klein
        QVERIFY(ids("", sa).empty());
        const auto t = sucheZumCheckin(v, sa, "Mustermann");
        QCOMPARE(t.front().startnummern.size(), size_t(v.startnummernModus == StartnummernModus::JeTurnier ? 2 : 1));
    }

    // Wie am Self-Service-Terminal: Vorname, beide Nachnamen, Umlautvarianten; dazu der Verein.
    void schnellsucheNachWoertern()
    {
        Veranstaltung v = veranstaltung();
        v.starter[1].partner = {"Jonas", "Keller-Müller", "", ""};
        v.starter[1].partnerin = {"Zoé", "Hartmann", "", ""};
        v.starter[0].verein.name = "TC Hartmannsdorf";
        const auto ids = [&](const std::string &e) {
            std::vector<int> r;
            for (const auto &t : sucheZumCheckin(v, {"2026-12-19", -1}, e))
                r.push_back(t.starterId);
            return r;
        };
        for (const char *e : {"Jonas", "Keller Hartmann", "hartmann keller", "Muller", "Mueller", "MÜLLER", "zoe hart", "Keller-Müller"})
            QCOMPARE(ids(e), (std::vector<int>{2}));
        QCOMPARE(ids("hartmannsd"), (std::vector<int>{1}));
        QCOMPARE(ids("Hartmann"), (std::vector<int>{2, 1})); // der Name vor dem Verein
        QVERIFY(ids("onas").empty());                         // Vorname nur am Anfang
        QVERIFY(ids("Keller Nirgends").empty());
        QVERIFY(ids("-").empty());
        v.starter[0].partner.nachname = "O'Brien";
        QCOMPARE(ids("OBrien"), (std::vector<int>{1}));
        QCOMPARE(ids("O’Brien"), (std::vector<int>{1}));
    }

    // Nr. 5 als Solist und als Paar: beide gefunden, Paar zuerst, unabhängig von der Listenfolge.
    // Anlass: Prüfrunde 2026-12-31, CH-2. Ein Tippfehler im Namen findet das Paar trotzdem, aber nur als „ähnlich“.
    void schnellsucheMitTippfehler()
    {
        Veranstaltung v = veranstaltung();
        const auto suche = [&](const char *e) { return sucheZumCheckin(v, {"", -1}, e); };
        for (const char *e : {"Mustrmann", "Mustermnan", "Musstermann", "Mustarmann", "mustrfrau", "Mustrmann Max", "TSC Mustrmann"}) {
            const auto t = suche(e);
            QVERIFY2(t.size() == 1 && t.front().starterId == 1 && t.front().aehnlich, e);
        }
        QCOMPARE(suche("Ubermtu").size(), std::size_t(1)); // Umlaut und Dreher
        // Genaue Treffer bleiben unter sich und sind nicht „ähnlich“.
        v.starter.push_back(paar(4, "Mustermahn", "Anders"));
        melde(v, v.turniere[2], 4);
        auto t = suche("Mustermann");
        QCOMPARE(t.size(), std::size_t(1));
        QVERIFY(t.front().starterId == 1 && !t.front().aehnlich);
        QCOMPARE(suche("Mustermaxn").size(), std::size_t(2)); // beide ähnlich: beide zur Wahl
        // Zwei Fehler, kurze Wörter und alles mit Ziffern: kein Treffer.
        for (const char *e : {"Mstrmann", "Prb", "12346", "1234", "DE12345", "Mustrmann 1", "TZ-S-", "Gibtesnicht"})
            QVERIFY2(suche(e).empty(), e);
    }

    void schnellsucheNummerZweimal()
    {
        Veranstaltung v = veranstaltung();
        v.startnummernModus = StartnummernModus::Einheitlich;
        const int nr = meldungVon(v.turniere[0], 1)->startnummer;
        Starter solo;
        solo.id = 90;
        solo.art = StarterArt::Einzel;
        solo.partner.nachname = "Solo";
        v.starter.insert(v.starter.begin(), solo);
        Meldung m;
        m.starterId = 90;
        m.startnummer = nr;
        v.turniere[2].meldungen.push_back(m);
        const auto t = sucheZumCheckin(v, {"", -1}, std::to_string(nr));
        QCOMPARE(t.size(), size_t(2));
        QCOMPARE(t[0].starterId, 1);
        QCOMPARE(t[1].starterId, 90);
    }

    // Prüfrunde 2026-12-31, CH-1: Der Check-in machte aus einem Teilnehmer des abgeschlossenen Turniers „fehlt“, auch in
    // Turnierbericht und ESV-Meldung.
    void abgeschlossenesTurnierNichtUmbuchen()
    {
        Veranstaltung v = veranstaltung();
        const Checkinbereich sa{"2026-12-19", -1};
        QVERIFY(checkeEin(v, 0, 1, Anwesenheit::Anwesend).empty());
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        const auto z = meldungenZumCheckin(v, sa, 1);
        QVERIFY(z[0].abgeschlossen && !z[1].abgeschlossen);
        QVERIFY(!checkeEin(v, 0, 1, Anwesenheit::FehltUnentschuldigt).empty());
        QVERIFY(!checkeEin(v, 0, 1, Anwesenheit::Offen).empty());
        QCOMPARE(meldungVon(v.turniere[0], 1)->anwesenheit, Anwesenheit::Anwesend);
        // „Speichern“ schreibt alle Zeilen: Unverändert ist kein Fehler, das andere Turnier bleibt buchbar.
        QVERIFY(checkeEin(v, 0, 1, Anwesenheit::Anwesend).empty());
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::Anwesend).empty());
    }

    // Prüfrunde 2026-12-31, R2-CH-1: Wer in einer begonnenen Runde steht, wird weder am Platz noch über das Netz auf „fehlt“ gesetzt.
    void begonneneRundeNichtUmbuchen()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[0].id = 11, v.turniere[1].id = 12, v.turniere[2].id = 13;
        QVERIFY(checkeEin(v, 0, 1, Anwesenheit::Anwesend).empty());
        QVERIFY(checkeEin(v, 0, 2, Anwesenheit::Anwesend).empty());
        Runde r;
        r.art = Rundenart::Endrunde;
        r.startnummern = {meldungVon(v.turniere[0], 1)->startnummer, meldungVon(v.turniere[0], 2)->startnummer};
        r.wertungen = {{{0}, {0}}};
        v.turniere[0].runden.push_back(r);
        const auto anwesenheit = [&v] { return meldungVon(v.turniere[0], 1)->anwesenheit; };
        // Nur angelegt: Ein Irrtum lässt sich noch berichtigen.
        QCOMPARE(checkeEin(v, 0, 1, Anwesenheit::FehltUnentschuldigt), std::string());
        QCOMPARE(checkeEin(v, 0, 1, Anwesenheit::Anwesend), std::string());

        v.turniere[0].runden[0].wertungen = {{{1}, {2}}};
        for (Anwesenheit a : {Anwesenheit::FehltUnentschuldigt, Anwesenheit::FehltEntschuldigt, Anwesenheit::Offen}) {
            QVERIFY(checkeEin(v, 0, 1, a).find("Ausfall / Disqualifikation") != std::string::npos);
            QCOMPARE(anwesenheit(), Anwesenheit::Anwesend);
        }
        Checkinbuchung b;
        b.kennung = "c-9";
        b.zeitpunkt = "2026-12-19T11:00:00";
        b.starterId = 1;
        b.eintraege = {{11, Anwesenheit::Anwesend, Anwesenheit::FehltUnentschuldigt}};
        QVERIFY(!bucheCheckin(v, b).empty());
        QCOMPARE(anwesenheit(), Anwesenheit::Anwesend);
        // Die Buchung war schon unterwegs, als die Runde begann.
        QVERIFY(!trageCheckinEin(v.turniere[0], b));
        QCOMPARE(anwesenheit(), Anwesenheit::Anwesend);
        // Steht aus einer älteren Datei noch „fehlt“ da, geht es zurück auf „anwesend“.
        const_cast<Meldung *>(meldungVon(v.turniere[0], 1))->anwesenheit = Anwesenheit::FehltUnentschuldigt;
        QCOMPARE(checkeEin(v, 0, 1, Anwesenheit::Anwesend), std::string());
        QCOMPARE(anwesenheit(), Anwesenheit::Anwesend);
        // Das andere Turnier des Paares bleibt frei.
        QCOMPARE(checkeEin(v, 1, 1, Anwesenheit::FehltEntschuldigt), std::string());
    }

    void anwesenheitJeTurnier()
    {
        Veranstaltung v = veranstaltung();
        const Checkinbereich sa{"2026-12-19", -1};
        QCOMPARE(meldungenZumCheckin(v, sa, 1).size(), size_t(2));
        QVERIFY(checkeEin(v, 0, 1, Anwesenheit::Anwesend).empty());
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::FehltEntschuldigt).empty());
        const auto z = meldungenZumCheckin(v, sa, 1);
        QCOMPARE(z[0].anwesenheit, Anwesenheit::Anwesend);
        QCOMPARE(z[1].anwesenheit, Anwesenheit::FehltEntschuldigt);
        // Entschuldigte einchecken nur mit Einstellung
        // Prüfrunde 2026-12-31, CH-6: Die Meldung nennt den Weg über „offen“, und der geht.
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::Anwesend).find("„offen“ wählen und speichern") != std::string::npos);
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::Offen).empty());
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::Anwesend).empty());
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::FehltEntschuldigt).empty());
        v.checkin.entschuldigteEinchecken = true;
        QVERIFY(checkeEin(v, 1, 1, Anwesenheit::Anwesend).empty());
        QVERIFY(!checkeEin(v, 2, 1, Anwesenheit::Anwesend).empty()); // nicht gemeldet
    }

    void nachmeldungNachEinstellung()
    {
        Veranstaltung v = veranstaltung();
        const Checkinbereich sa{"2026-12-19", -1};
        QCOMPARE(nachmeldbareTurniere(v, sa, 2), (std::vector<int>{1}));
        std::string f;
        v.checkin.nachmeldung = Nachmeldemodus::NichtErlauben;
        QCOMPARE(meldeNachImCheckin(v, 1, 2, &f), 0);
        QVERIFY(!f.empty());
        v.checkin.nachmeldung = Nachmeldemodus::NurEintragen;
        QVERIFY(meldeNachImCheckin(v, 1, 2) > 0);
        QCOMPARE(meldungVon(v.turniere[1], 2)->anwesenheit, Anwesenheit::Offen);
        QCOMPARE(meldungVon(v.turniere[1], 2)->status, Meldestatus::Nachgemeldet);
        QCOMPARE(meldeNachImCheckin(v, 1, 2), 0); // schon gemeldet
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        QVERIFY(meldeNachImCheckin(v, 0, 3) > 0);
        QCOMPARE(meldungVon(v.turniere[0], 3)->anwesenheit, Anwesenheit::Anwesend);
    }

    // Abgeschlossen, ausgefallen oder schon gewertet: Das Paar stünde ohne Platz im Ergebnis.
    void nachmeldungZuSpaet()
    {
        const Checkinbereich sa{"2026-12-19", -1};
        for (int fall = 0; fall < 5; ++fall) {
            Veranstaltung v = veranstaltung();
            v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
            Turnier &t = v.turniere[1];
            if (fall == 0)
                t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
            else if (fall == 1)
                t.ablauf.zustand = Ablaufzustand::Ausgefallen;
            else {
                t.runden.resize(fall == 2 ? 2 : 1);
                t.runden[0].startnummern = {1};
                t.runden[0].wertungen = {{{fall == 3 ? 1 : 0}}};
            }
            const bool offen = fall == 4; // Runde angelegt, noch nichts gewertet
            std::string f;
            QCOMPARE(nachmeldbareTurniere(v, sa, 2), offen ? std::vector<int>{1} : std::vector<int>{});
            QCOMPARE(meldeNachImCheckin(v, 1, 2, &f) > 0, offen);
            QCOMPARE(f.empty(), offen);
        }
        // Kombiniert: Getanzt wird im führenden Turnier, dessen Stand zählt auch für das andere.
        // Die Nachmeldung steht gleich dort und folgt seinen Regeln: Mit einer angelegten Runde geht es noch.
        for (const int runden : {0, 1, 2}) { // keine, angelegt, gewertet
            Veranstaltung v = veranstaltung();
            v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
            v.turniere[0].id = 11, v.turniere[1].id = 12, v.turniere[2].id = 13;
            Turnier &fuehrend = v.turniere[0];
            fuehrend.kombination.mitTurnierIds = {v.turniere[1].id};
            std::erase_if(fuehrend.meldungen, [](const Meldung &m) { return m.starterId == 2; }); // sonst schon gemeldet, siehe tst_kombiniert
            if (runden > 0) {
                fuehrend.runden.resize(1);
                fuehrend.runden[0].startnummern = {1};
                fuehrend.runden[0].wertungen = {{{runden == 2 ? 1 : 0}}};
            }
            const std::vector<int> l = nachmeldbareTurniere(v, sa, 2);
            QCOMPARE(std::count(l.begin(), l.end(), 1) > 0, runden < 2);
            std::string f;
            QCOMPARE(meldeNachImCheckin(v, 1, 2, &f) > 0, runden < 2);
            QCOMPARE(f.empty(), runden < 2);
            QCOMPARE(meldungVon(v.turniere[0], 2) != nullptr, runden < 2);
        }
    }

    // Startbuch mit anderer Klasse (docs/anforderungen-dtv.md 2.7)
    void abweichendeKlasseLautStartbuch()
    {
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "D";
        t.turnierart = "Standard";
        v.turniere.push_back(t);
        const char *klassen[] = {"D", "C", "C", "C", "", "C"};
        for (int i = 0; i < 6; ++i) {
            Starter s;
            s.id = i + 1;
            s.startbuch.resize(2);
            s.startbuch[0].turnierart = "Latein"; // zählt hier nicht
            s.startbuch[0].startklasse = "A";
            s.startbuch[1].turnierart = "Standard";
            s.startbuch[1].startklasse = klassen[i];
            v.starter.push_back(s);
            melde(v, v.turniere[0], s.id);
        }
        meldungVon(v.turniere[0], 3)->sonderstart = Sonderstart::MittanzenderSieger;
        meldungVon(v.turniere[0], 4)->status = Meldestatus::Abgemeldet;
        const int zwei = meldungVon(v.turniere[0], 2)->startnummer, sechs = meldungVon(v.turniere[0], 6)->startnummer;
        QCOMPARE(abweichendeKlassen(v, v.turniere[0]), (std::vector<int>{std::min(zwei, sechs), std::max(zwei, sechs)}));
    }

    // Turnier aus der ESV: Nachmeldung nur mit deren Erlaubnis; Sieger und Aufsteiger immer
    void nachmeldungLautEsv()
    {
        Veranstaltung v = veranstaltung();
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        v.turniere[1].ausEsv = true;
        std::string f;
        QCOMPARE(meldeNachImCheckin(v, 1, 2, &f), 0);
        QVERIFY(f.find("ESV") != std::string::npos);
        QVERIFY(!meldungVon(v.turniere[1], 2));
        Veranstaltung w = v;
        QVERIFY(meldeNachImCheckin(w, 1, 2, &f, {}, Sonderstart::Aufsteiger) > 0);
        QCOMPARE(meldungVon(w.turniere[1], 2)->sonderstart, Sonderstart::Aufsteiger);
        v.turniere[1].esvNachmeldung = true;
        QVERIFY(meldeNachImCheckin(v, 1, 2, &f) > 0);
    }
    // R2-GV-2: Ein abgemeldeter Wertungsrichter heißt in der Startwarnung auch so.
    void wrAbgemeldetHeisstAuchSo()
    {
        Veranstaltung v = veranstaltung();
        v.wertungsrichter.resize(2);
        v.wertungsrichter[0] = {};
        v.wertungsrichter[0].id = 1;
        v.wertungsrichter[0].kennung = "A";
        v.wertungsrichter[0].name = "Anna Ahorn";
        v.wertungsrichter[1] = {};
        v.wertungsrichter[1].id = 2;
        v.wertungsrichter[1].kennung = "B";
        v.wertungsrichter[1].name = "Bert Birke";
        const Turnier &t = v.turniere[0];
        QCOMPARE(checkeWrEin(v, 1, t.datum, WrAnwesenheit::Abgemeldet), std::string());
        const std::string h = wrAnwesenheitsHinweis(v, t, {1, 2});
        const auto abgemeldet = h.find("Als abgemeldet vermerkt (Wertungsrichter): A Anna Ahorn.");
        QVERIFY2(abgemeldet != std::string::npos, h.c_str());
        QVERIFY2(h.find("Noch nicht als anwesend eingecheckt (Wertungsrichter): B Bert Birke.") != std::string::npos, h.c_str());
    }

    // R2-CH-2: Formationen nicht für Paare; fremde Startgruppe oder Klasse wird benannt, nichts gesperrt.
    void nachmeldungPasstNicht()
    {
        Veranstaltung v = veranstaltung();
        for (Turnier &t : v.turniere) {
            t.turnierart = "Standard";
            t.startgruppe = "Hgr.";
            t.startklasse = "C";
        }
        v.turniere[1].wettbewerbsart = "Formation";
        QCOMPARE(nachmeldbareTurniere(v, {}, 2), (std::vector<int>{2})); // 2 tanzt Turnier 0, die Formation fällt weg
        QVERIFY(nachmeldeBedenken(v, 2, 2).empty());
        v.turniere[2].startgruppe = "Sen. I";
        auto l = nachmeldeBedenken(v, 2, 2);
        QVERIFY(l.size() == 1 && l.front().find("Sen. I") != std::string::npos);
        v.turniere[2].startgruppe = "Hgr.";
        v.turniere[2].startklasse = "A";
        l = nachmeldeBedenken(v, 2, 2);
        QVERIFY(l.size() == 1 && l.front().find("Klasse A") != std::string::npos);
        QVERIFY(nachmeldeBedenken(v, 2, 2, Sonderstart::Aufsteiger).empty());
        v.turniere[2].verband = "TAF"; // andere Verbände: keine Rückfrage
        QVERIFY(nachmeldeBedenken(v, 2, 2).empty());
        v.turniere[2].verband.clear();
        QVERIFY(!nachmeldbareTurniere(v, {}, 2).empty()); // nur Hinweis
    }

    // R2-CH-4: Eine Nachmeldung lässt sich am Check-in zurücknehmen, solange nichts bezahlt und keine Runde angelegt ist.
    void nachmeldungZuruecknehmen()
    {
        Veranstaltung v = veranstaltung();
        for (std::size_t i = 0; i < v.turniere.size(); ++i)
            v.turniere[i].id = static_cast<int>(i) + 1;
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        v.turniere[1].startgeld = 1200;
        QVERIFY(meldeNachImCheckin(v, 1, 2) > 0);
        QVERIFY(!nachmeldungRuecknahmeGesperrt(v, 0, 2).empty()); // regulär gemeldet

        Checkinbuchung b;
        b.kennung = "b-1";
        b.zeitpunkt = "2027-03-14T09:30:00";
        b.starterId = 2;
        b.eintraege = {{v.turniere[1].id, Anwesenheit::Offen, Anwesenheit::Offen, false, Sonderstart::Keine, true}};

        Veranstaltung bezahlt = v;
        Zahlung z;
        z.kennung = "z-1";
        z.starterId = 2;
        z.betrag = 100000;
        z.zeitpunkt = b.zeitpunkt;
        QCOMPARE(bucheZahlung(bezahlt, z), std::string());
        QVERIFY(bucheCheckin(bezahlt, b).find("Erstattung") != std::string::npos);
        QVERIFY(meldungVon(bezahlt.turniere[1], 2));

        Veranstaltung mitRunde = v;
        mitRunde.turniere[1].runden.push_back({});
        QVERIFY(!bucheCheckin(mitRunde, b).empty());

        QCOMPARE(bucheCheckin(v, b), std::string());
        QVERIFY(!meldungVon(v.turniere[1], 2));
        QVERIFY(meldungVon(v.turniere[0], 2));
        QVERIFY(!v.turniere[1].ablauf.vermerke.empty());
        QCOMPARE(bucheCheckin(v, b), std::string()); // doppelt gesendet
    }

    // Prüfrunde 4, R4-CH-2: Steht das Turnier der Nachmeldung weiter vorn, zählt das Startgeld des regulären Starts dort. Die
    // Nachmeldung bleibt trotzdem rücknehmbar, solange das Bezahlte das Soll der übrigen Meldungen nicht übersteigt.
    void nachmeldungVorDemBezahltenStart()
    {
        Veranstaltung v = veranstaltung();
        std::swap(v.turniere[0], v.turniere[1]); // regulär in der zweiten Zeile
        for (std::size_t i = 0; i < v.turniere.size(); ++i)
            v.turniere[i].id = static_cast<int>(i) + 1;
        v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        v.turniere[0].startgeld = v.turniere[1].startgeld = 1500;
        Zahlung z;
        z.kennung = "z-1";
        z.starterId = 2;
        z.betrag = 1500;
        QCOMPARE(bucheZahlung(v, z), std::string());
        QVERIFY(meldeNachImCheckin(v, 0, 2) > 0);
        Veranstaltung mehr = v;
        z.kennung = "z-2";
        z.betrag = 100;
        QCOMPARE(bucheZahlung(mehr, z), std::string());
        QVERIFY(nachmeldungRuecknahmeGesperrt(mehr, 0, 2).find("Erstattung") != std::string::npos);
        QCOMPARE(nimmNachmeldungZurueck(v, 0, 2, "2027-03-14T09:30:00"), std::string());
        QCOMPARE(startgeldDesStarters(v, 2).offen, Cent(0));
        QCOMPARE(startgeldDesStarters(v, 2).ueberzahlt, Cent(0));
    }

};

QTEST_APPLESS_MAIN(TstCheckin)
#include "tst_checkin.moc"
