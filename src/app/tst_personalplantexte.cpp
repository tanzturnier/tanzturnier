// Was die Personalplanung zeigt, ohne Oberfläche: Urteile, Tage, Liste der Turniere, Lücken, Einsätze je Person und der
// Ersatz für einen ganzen Tag. Turniere und Personen sind erfunden.
#include "testregelwerk.h"

#include "personalplantexte.h"

#include "kern/auswertung.h"

#include <QTest>

using namespace tz;
using Texte = Personalplantexte;

namespace {

const std::string kTag = "2027-03-13", kSonntag = "2027-03-14";

Turnier turnier(int id, const std::string &uhrzeit, const std::string &tag = kTag)
{
    Turnier t;
    t.id = id;
    t.titel = "Turnier " + std::to_string(id);
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "D";
    t.turnierart = "Standard";
    t.taenze = {"LW", "TG", "QU"};
    t.datum = tag;
    t.uhrzeit = uhrzeit;
    t.flaecheId = 1;
    return t;
}

// Fünf Wertungsrichter (1–5), zwei Funktionäre (1, 2)
Veranstaltung veranstaltung(std::vector<Turnier> turniere)
{
    meldeTestRegelwerkeAn();
    Veranstaltung v;
    v.regelwerk.tso = v.regelwerk.wdsf = "2027";
    v.datumVon = kTag;
    v.datumBis = kSonntag;
    Flaeche f;
    f.id = 1;
    f.kuerzel = "A";
    v.flaechen = {f};
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('A' + i - 1));
        w.name = "Richter " + w.kennung;
        w.verein = {"Verein " + w.kennung, "LTV" + w.kennung, "GER"};
        w.esvLizenzen = {{"WR-S-Std", "WR-S-Lat"}, "2027-03-01", 2027, false};
        v.wertungsrichter.push_back(w);
    }
    for (int i = 1; i <= 2; ++i) {
        Funktionaer x;
        x.id = i;
        x.name = "Leitung " + std::to_string(i);
        x.esvLizenzen = {{"TL"}, "2027-03-01", 2027, false};
        v.funktionaere.push_back(x);
    }
    v.turniere = std::move(turniere);
    return v;
}

Verfuegbarkeit nicht(const std::string &tag)
{
    Verfuegbarkeit x;
    x.tag = tag;
    x.abwesend = true;
    return x;
}

QStringList titel(const Texte::Turnierliste &l)
{
    QStringList t;
    for (const auto &z : l.zeilen)
        t << z.titel;
    return t;
}

} // namespace

class TstPersonalplantexte : public QObject
{
    Q_OBJECT
private slots:
    void urteile()
    {
        Eignung e;
        QCOMPARE(eignungstext(e), QStringLiteral("passt"));
        e.befunde.push_back({Eignungsbefund::Art::Lizenz, Eignungsstufe::Passt, "eins"});
        e.befunde.push_back({Eignungsbefund::Art::Zeit, Eignungsstufe::Klaeren, "zwei"});
        e.befunde.push_back({Eignungsbefund::Art::Regel, Eignungsstufe::Nein, "drei"});
        QCOMPARE(eignungstext(e), QStringLiteral("drei · zwei")); // das Schwerste zuerst, Passendes gar nicht
        QCOMPARE(eignungsliste(e), QStringLiteral("✓ eins\n? zwei\n✕ drei"));
    }

    void tage()
    {
        Veranstaltung v = veranstaltung({turnier(1, "10:00", "2027-03-20")});
        QCOMPARE(veranstaltungstage(v), (std::vector<std::string>{kTag, kSonntag, "2027-03-20"}));
        v.datumBis.clear();
        QCOMPARE(veranstaltungstage(v).size(), std::size_t(2));
        v.datumBis = "2029-01-01"; // Tippfehler: höchstens 31 Tage
        QCOMPARE(veranstaltungstage(v).size(), std::size_t(31));
        v.datumVon.clear();
        Zeitplantag leer, voll;
        leer.tag = "2027-03-18";
        voll.tag = "2027-03-19";
        voll.positionen.emplace_back();
        v.zeitplan.tage = {leer, voll};
        QCOMPARE(veranstaltungstage(v), (std::vector<std::string>{"2027-03-19", "2027-03-20"}));
    }

    void verfuegbarkeiten()
    {
        Verfuegbarkeit x;
        x.tag = kTag;
        QCOMPARE(verfuegbarkeitstext(x), QStringLiteral("Sa. 13.03. ganztägig"));
        x.von = "09:00";
        QCOMPARE(verfuegbarkeitstext(x), QStringLiteral("Sa. 13.03. ab 09:00"));
        x.bis = "18:00";
        QCOMPARE(verfuegbarkeitstext(x), QStringLiteral("Sa. 13.03. 09:00–18:00"));
        const Verfuegbarkeit spanne = x;
        x.von.clear();
        QCOMPARE(verfuegbarkeitstext(x), QStringLiteral("Sa. 13.03. bis 18:00"));
        QCOMPARE(angabenText({spanne, nicht(kSonntag)}), QStringLiteral("Sa. 13.03. 09:00–18:00, So. 14.03. nicht"));

        QVERIFY(gemeinsameAngaben({}).empty());
        QCOMPARE(gemeinsameAngaben({{spanne, nicht(kSonntag)}}).size(), std::size_t(2));
        const auto g = gemeinsameAngaben({{spanne, nicht(kSonntag)}, {nicht(kSonntag)}, {x, nicht(kSonntag)}});
        QCOMPARE(g.size(), std::size_t(1));
        QVERIFY(g.front() == nicht(kSonntag));
        QVERIFY(gemeinsameAngaben({{spanne}, {}}).empty());
    }

    void suche()
    {
        QVERIFY(passtZurSuche({}, "Name", "Verein", "WR-A"));
        QVERIFY(passtZurSuche("nam", "Name", "Verein", "WR-A"));
        QVERIFY(passtZurSuche("verein", "Name", "Verein", "WR-A"));
        QVERIFY(passtZurSuche("wr-a", "Name", "Verein", "WR-A"));
        QVERIFY(!passtZurSuche("meV", "Name", "Verein", "WR-A")); // nicht über die Felder hinweg
    }

    void luecken()
    {
        Turnier t = turnier(1, "10:00");
        const Veranstaltung v = veranstaltung({t});
        const int soll = besetzungssoll(v, t);
        QVERIFY(soll >= 3);
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Wertungsrichter), soll);
        t.wertungsrichterIds = {1, 2};
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Wertungsrichter), soll - 2);
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Turnierleiter), 1);
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Beisitzer), 1);
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Chairperson), 0);
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Musik), 0);
        t.rollen = rollenMit(t.rollen, Planrolle::Turnierleiter, 1, 0);
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Turnierleiter), 0);
        t.turnierform = "WDSF OPEN";
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Chairperson), 1);
        QVERIFY(fehlendePersonen(v, t, Planrolle::Turnierleiter) <= 0);
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Beisitzer), 0);
        QCOMPARE(fehlendePersonen(v, t, Planrolle::Wertungsrichter), besetzungssoll(v, t) - 2);
        Turnier taf = turnier(2, "10:00");
        taf.verband = "TAF";
        QCOMPARE(fehlendePersonen(v, taf, Planrolle::Beisitzer), 0); // gibt es dort nicht
        QCOMPARE(fehlendePersonen(v, taf, Planrolle::Turnierleiter), 1);
    }

    void listeDerTurniere()
    {
        Turnier spaet = turnier(1, "15:00"), frueh = turnier(2, "10:00"), ohne = turnier(3, ""), sonntag = turnier(4, "09:00", kSonntag), aus = turnier(5, "08:00");
        aus.ablauf.zustand = Ablaufzustand::Ausgefallen;
        frueh.wertungsrichterIds = {1, 2, 3, 4, 5};
        frueh.rollen = rollenMit(rollenMit(frueh.rollen, Planrolle::Turnierleiter, 1, 0), Planrolle::Beisitzer, 2, 0);
        Veranstaltung v = veranstaltung({spaet, frueh, ohne, sonntag, aus});
        const Personalplan plan(v);
        const auto b = plan.besetzung(v.turniere[1]);
        QVERIFY(b.vollstaendig() && b.nein == 0);

        const auto alle = Texte::turnierliste(v, plan, {}, false);
        QCOMPARE(alle.stand, QStringLiteral("3 von 4 Turnieren noch offen"));
        QCOMPARE(alle.zeilen.size(), std::size_t(4));
        QCOMPARE(alle.zeilen.back().titel, QStringLiteral("Turnier 4"));
        const auto samstag = Texte::turnierliste(v, plan, kTag, false);
        QCOMPARE(samstag.stand, alle.stand); // der Filter ändert die Zahl nicht
        QCOMPARE(titel(samstag), (QStringList{"Turnier 3", "Turnier 2", "Turnier 1"}));
        QCOMPARE(samstag.zeilen[1].beginn, QStringLiteral("10:00"));
        QVERIFY2(samstag.zeilen[1].ende.startsWith(QStringLiteral("~1")), qPrintable(samstag.zeilen[1].ende)); // geschätzt
        QCOMPARE(samstag.zeilen[0].beginn, QString());
        QCOMPARE(samstag.zeilen[0].ende, QString());
        QVERIFY2(alle.zeilen[1].beginn.startsWith(QStringLiteral("Sa. 13.03. ")) && alle.zeilen[1].beginn.endsWith(QStringLiteral("10:00")), qPrintable(alle.zeilen[1].beginn));
        QCOMPARE(samstag.zeilen[1].flaeche, QStringLiteral("A"));
        QCOMPARE(samstag.zeilen[1].richter, QStringLiteral("5/%1").arg(b.soll));
        QCOMPARE(samstag.zeilen[1].leitung, QStringLiteral("✓"));
        QVERIFY(samstag.zeilen[1].stufe != Eignungsstufe::Nein && !samstag.zeilen[1].gedaempft);
        QCOMPARE(samstag.zeilen[2].leitung, QStringLiteral("fehlt"));
        QCOMPARE(samstag.zeilen[2].stand, QStringLiteral("offen"));
        QVERIFY(samstag.zeilen[2].gedaempft);
        QCOMPARE(titel(Texte::turnierliste(v, plan, kTag, true)), (QStringList{"Turnier 3", "Turnier 1"}));

        v.wertungsrichter[0].verfuegbar = {nicht(kTag)};
        const auto fehlt = Texte::turnierliste(v, Personalplan(v), kTag, true);
        QCOMPARE(titel(fehlt), (QStringList{"Turnier 3", "Turnier 2", "Turnier 1"}));
        QCOMPARE(fehlt.zeilen[1].stand, QStringLiteral("✕ 1 passt nicht"));
        QVERIFY(fehlt.zeilen[1].stufe == Eignungsstufe::Nein && !fehlt.zeilen[1].gedaempft);

        // Ohne Datum zuletzt; was in einem anderen Turnier mittanzt, steht dort
        v.turniere[0].datum.clear();
        v.turniere[0].uhrzeit.clear();
        v.turniere[1].kombination.mitTurnierIds = {4};
        QCOMPARE(titel(Texte::turnierliste(v, Personalplan(v), {}, false)), (QStringList{"Turnier 3", "Turnier 2", "Turnier 1"}));
        v.turniere[1].kombination = {};

        v.turniere = {v.turniere[1]};
        v.wertungsrichter[0].verfuegbar.clear();
        QCOMPARE(Texte::turnierliste(v, Personalplan(v), {}, false).stand, QStringLiteral("Alle 1 Turniere besetzt"));
        v.turniere.clear();
        QCOMPARE(Texte::turnierliste(v, Personalplan(v), {}, false).stand, QString());
    }

    void einsaetze()
    {
        Turnier a = turnier(1, "10:00"), b = turnier(2, ""), aus = turnier(3, "12:00");
        a.wertungsrichterIds = {1, 2};
        a.rollen = rollenMit(rollenMit(a.rollen, Planrolle::Turnierleiter, 1, 0), Planrolle::Protokoll, 1, 0); // zwei Aufgaben
        b.wertungsrichterIds = {1};
        aus.wertungsrichterIds = {1};
        aus.ablauf.zustand = Ablaufzustand::Ausgefallen;
        const Veranstaltung v = veranstaltung({a, b, aus});
        const Personalplan plan(v);
        auto wo = einsaetzeJePerson(v, &plan);
        QCOMPARE((wo[{true, 1}].size()), 2);
        QCOMPARE((wo[{true, 2}].size()), 1);
        QCOMPARE((wo[{false, 1}].size()), 1); // Funktionär 1 ist nicht Wertungsrichter 1
        const QString erster = wo[{true, 1}].front();
        QVERIFY2(erster.startsWith(QStringLiteral("Sa. 13.03. 10:00–")) && erster.endsWith(QStringLiteral(" Turnier 1")), qPrintable(erster));
        QCOMPARE((wo[{true, 1}][1]), QStringLiteral("Turnier 2"));
        QCOMPARE((einsaetzeJePerson(v, nullptr)[{true, 1}]), (QStringList{"Turnier 1", "Turnier 2"}));
    }

    void ersatzFuerDenTag()
    {
        const Veranstaltung v = veranstaltung({turnier(1, "10:00"), turnier(2, "11:00"), turnier(3, "12:00"), turnier(4, "13:00")});
        using Z = Ersatzzeile::Stand;
        const auto e = Texte::ersatzvorschau(v, {{1, Z::Uebernehmen, {}, {"Bedenken"}}, {2, Z::Begonnen, {}, {}}, {3, Z::Gesperrt, "Saal 2", {}}, {4, Z::SchonImGericht, {}, {}}}, QStringLiteral("E Richter"));
        QCOMPARE(e.vorgesehen, std::set<int>{1});
        QCOMPARE(e.text(QStringLiteral("E statt A")),
                 QStringLiteral("E statt A\n\nWird ersetzt:\nTurnier 1\n    ! Bedenken\n\nBleibt unverändert:\n"
                                "Turnier 2: hat begonnen, Ersatz im Turnierfenster\nTurnier 3: wird gerade an Rechner „Saal 2“ bearbeitet\n"
                                "Turnier 4: E Richter wertet dort schon"));
        QCOMPARE(Texte::ersatzvorschau(v, {{1, Z::Uebernehmen, {}, {}}}, {}).text(QStringLiteral("x")), QStringLiteral("x\n\nWird ersetzt:\nTurnier 1"));
        QCOMPARE(Texte::ersatzvorschau(v, {}, {}).text(QStringLiteral("x")), QStringLiteral("x"));
    }

    void bedarfNachEinemAusfall()
    {
        std::vector<Turnier> l;
        for (int i = 1; i <= 8; ++i) {
            l.push_back(turnier(i, "1" + std::to_string(i) + ":00"));
            l.back().wertungsrichterIds = {1, 2};
        }
        l[6].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        l[7].ablauf.zustand = Ablaufzustand::Ausgefallen;
        Veranstaltung v = veranstaltung(l);
        v.wertungsrichter[0].verfuegbar = {nicht(kTag)};
        v.funktionaere[1].verfuegbar = {nicht(kTag)};
        const Personalplan plan(v);
        const auto e = Texte::ersatzbedarf(v, plan, {{true, 1}});
        QCOMPARE(e.zahl, 6);
        QVERIFY2(e.meldung.startsWith(QStringLiteral("Ersatz nötig in 6 Turnieren: Turnier 1, Turnier 2, Turnier 3, Turnier 4, Turnier 5, …. ")), qPrintable(e.meldung));
        QCOMPARE(Texte::ersatzbedarf(v, plan, {{true, 2}}).zahl, 0); // kann
        QCOMPARE(Texte::ersatzbedarf(v, plan, {{false, 1}}).zahl, 0); // gleiche Nummer, andere Person
        QCOMPARE(Texte::ersatzbedarf(v, plan, {{false, 2}}).meldung, QString()); // kann nicht, ist aber nirgends eingeteilt
        v.turniere[0].rollen = rollenMit(v.turniere[0].rollen, Planrolle::Turnierleiter, 2, 0);
        QCOMPARE(Texte::ersatzbedarf(v, Personalplan(v), {{false, 2}}).zahl, 1);
        QCOMPARE(Texte::ersatzbedarf(v, Personalplan(v), {{true, 2}}).zahl, 0);
        v.turniere.resize(5);
        QVERIFY(!Texte::ersatzbedarf(v, Personalplan(v), {{true, 1}}).meldung.contains(QStringLiteral("…")));
    }
};

QTEST_GUILESS_MAIN(TstPersonalplantexte)
#include "tst_personalplantexte.moc"
