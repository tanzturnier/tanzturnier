// WDSF-API lesend: Leser der Antworten, Schutz des Tokens, Seiten, Abstände,
// Störungen. Gegenstelle ist der Nachbau (wdsfattrappe). Daten erfunden.
#include "wdsf/wdsfattrappe.h"
#include "kern/stammdaten.h"
#include "wdsf/wdsfclient.h"
#include "wdsf/wdsfimport.h"
#include "wdsf/wdsfjson.h"

#include <QElapsedTimer>
#include <QJsonValue>
#include <QSet>
#include <QSignalSpy>
#include <QTest>

using namespace tz;

namespace {

const QByteArray kToken = "geheim-123";

struct Aufbau {
    WdsfAttrappe api{kToken};
    WdsfClient client;
    Aufbau()
    {
        QVERIFY(api.starte());
        QVERIFY(client.setzeBasis(QUrl(api.basis())));
        client.setzeToken(QString::fromLatin1(kToken));
        client.setzeAbstaende(0, 0, 0, 0, 5000); // Tests warten nicht auf die Abstände der WDSF
    }
};

// Ruft auf und wartet auf die Antwort.
template <typename T, typename F>
WdsfErgebnis<T> hole(F aufruf)
{
    WdsfErgebnis<T> e;
    bool da = false;
    aufruf([&](const WdsfErgebnis<T> &r) {
        e = r;
        da = true;
    });
    [&] { QTRY_VERIFY_WITH_TIMEOUT(da, 10000); }();
    return e;
}

} // namespace

class TstWdsf : public QObject {
    Q_OBJECT
private slots:
    void zahlenUndDatum()
    {
        QCOMPARE(wdsfZahl(QJsonValue(12)), 12);
        QCOMPARE(wdsfZahl(QJsonValue(QStringLiteral("12"))), 12);
        QCOMPARE(wdsfZahl(QJsonValue()), 0);
        QCOMPARE(wdsfZahl(QJsonValue(QStringLiteral("x"))), 0);
        QCOMPARE(wdsfZahl(QJsonValue(1e300)), 0);
        QCOMPARE(wdsfDatum(QJsonValue(QStringLiteral("2027-03-13T00:00:00"))), QDate(2027, 3, 13));
        QCOMPARE(wdsfDatum(QJsonValue(QStringLiteral("2027-03-13"))), QDate(2027, 3, 13));
        QVERIFY(!wdsfDatum(QJsonValue()).isValid());
    }

    void formWirdGeprueft()
    {
        bool ok = true;
        QVERIFY(liesWdsfLaender("{\"name\":\"GER\"}", &ok).isEmpty());
        QVERIFY(!ok); // Objekt statt Liste
        liesWdsfWettbewerb("[]", &ok);
        QVERIFY(!ok);
        liesWdsfLaender("<html>Wartung</html>", &ok);
        QVERIFY(!ok);
        QCOMPARE(liesWdsfLaender("[]", &ok).size(), 0);
        QVERIFY(ok);
        // Fremde Namen: keine Zeilenumbrüche oder Steuerzeichen in Listen und Ausdrucken
        const auto l = liesWdsfLaender("[{\"name\":\"G\\nE\\tR \"}]", &ok);
        QCOMPARE(l.at(0).name, QStringLiteral("G E R"));
    }

    void status()
    {
        const WdsfStatus s = liesWdsfStatus("{\"code\":\"409\",\"messageId\":1013,\"message\":\"Already registered.\"}");
        QCOMPARE(s.code, 409);
        QCOMPARE(s.nummer, 1013);
        QCOMPARE(s.text, QStringLiteral("Already registered."));
        QCOMPARE(liesWdsfStatus("").nummer, 0);
    }

    void stammlisten()
    {
        Aufbau a;
        const auto l = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QVERIFY(l.ok());
        QCOMPARE(l.wert.size(), 3);
        QCOMPARE(l.wert.at(1).name, QStringLiteral("GER"));
        QCOMPARE(l.wert.at(1).iso2, QStringLiteral("DE"));
        QVERIFY(l.wert.at(1).mitgliedsverband && !l.wert.at(2).mitgliedsverband);
        // Eine Stunde gemerkt: der zweite Abruf fragt nicht
        QVERIFY(hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); }).ok());
        QCOMPARE(a.api.anfragen, QStringList{"/country"});
        // Neues Token: Gemerktes gilt nicht mehr
        a.client.setzeToken(QString::fromLatin1(kToken));
        hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(a.api.anfragen.size(), 2);

        const auto g = hole<QList<WdsfAltersgruppe>>([&](auto r) { a.client.altersgruppen(r); });
        QVERIFY(g.ok());
        QCOMPARE(g.wert.at(0).name, QStringLiteral("Youth"));
        QCOMPARE(g.wert.at(0).bisAlter, 18);
        QCOMPARE(g.wert.at(0).geborenAb, QDate(2009, 1, 1));
        QCOMPARE(g.wert.at(0).darfStartenIn, (QStringList{"Adult", "Under 21"}));
        QVERIFY(g.wert.at(0).fuerPaar && !g.wert.at(0).fuerTeam);
        QCOMPARE(a.api.ohneAccept, 0);
    }

    void wettbewerb()
    {
        Aufbau a;
        const auto w = hole<WdsfWettbewerb>([&](auto r) { a.client.wettbewerb(1001, r); });
        QVERIFY(w.ok());
        QCOMPARE(w.wert.id, 1001);
        QCOMPARE(w.wert.disziplin, QStringLiteral("Latin"));
        QCOMPARE(w.wert.datum, QDate(2027, 3, 13));
        QCOMPARE(w.wert.koeffizient, 1.25);
        QCOMPARE(w.wert.gruppe, 5);
        QCOMPARE(w.wert.art, QStringLiteral("WORLD OPEN NS")); // heißt im Einzelabruf „type“
        QCOMPARE(w.wert.geaendert.toUTC().toString(Qt::ISODate), QStringLiteral("2027-01-02T03:04:05Z"));
        const auto fehlt = hole<WdsfWettbewerb>([&](auto r) { a.client.wettbewerb(5, r); });
        QCOMPARE(fehlt.fehler.art, WdsfFehler::Art::NichtGefunden);
        QCOMPARE(fehlt.fehler.nummer, 3000);
    }

    // Eine ganze Veranstaltung: Gruppe suchen, ihre Wettbewerbe holen.
    void veranstaltung()
    {
        Aufbau a;
        const auto l = hole<QList<WdsfGruppe>>(
            [&](auto r) { a.client.gruppen(QStringLiteral("Musterstadt"), QDate(2027, 3, 1), QDate(2027, 3, 31), r); });
        QVERIFY(l.ok());
        QCOMPARE(l.wert.size(), 1);
        QCOMPARE(l.wert.at(0).von, QDate(2027, 3, 13));
        QCOMPARE(a.api.anfragen.at(0), QStringLiteral("/group?Location=Musterstadt&FromDate=2027-03-01&ToDate=2027-03-31"));
        const auto g = hole<WdsfGruppe>([&](auto r) { a.client.gruppe(l.wert.at(0).id, r); });
        QCOMPARE(g.wert.ort, QStringLiteral("Musterstadt"));
        QCOMPARE(g.wert.bis, QDate(2027, 3, 14));
        QCOMPARE(g.wert.wettbewerbe, (QList<int>{1000, 1001}));
        WdsfWettbewerbFilter f;
        f.gruppe = g.wert.id;
        const auto w = hole<QList<WdsfWettbewerb>>([&](auto r) { a.client.wettbewerbe(f, r); });
        QCOMPARE(w.wert.size(), 2);
        QVERIFY(a.api.anfragen.at(2).startsWith(QStringLiteral("/competition?GroupId=5&")));
    }

    void seiten_data()
    {
        QTest::addColumn<int>("zaehlung");
        QTest::addColumn<int>("anzahl");
        QTest::addColumn<int>("groessteSeite");
        for (int z = 0; z < 3; ++z)
            for (int n : {0, 1, 37, 100, 250})
                for (int g : {100, 40})
                    QTest::addRow("zaehlung %d, %d Einträge, Seite höchstens %d", z, n, g) << z << n << g;
    }
    // Jeder Eintrag genau einmal, gleich wie die API Seiten zählt und begrenzt.
    void seiten()
    {
        QFETCH(int, zaehlung);
        QFETCH(int, anzahl);
        QFETCH(int, groessteSeite);
        Aufbau a;
        a.api.seiten = static_cast<WdsfAttrappe::Seiten>(zaehlung);
        a.api.wettbewerbe = anzahl;
        a.api.groessteSeite = groessteSeite;
        const auto e = hole<QList<WdsfWettbewerb>>([&](auto r) { a.client.wettbewerbe({}, r); });
        QVERIFY2(e.ok(), qPrintable(e.fehler.text));
        QCOMPARE(e.wert.size(), anzahl);
        QSet<int> ids;
        for (const WdsfWettbewerb &w : e.wert)
            ids.insert(w.id);
        QCOMPARE(ids.size(), anzahl);
        QVERIFY(a.api.anfragen.size() <= anzahl / groessteSeite + 3);
    }

    void wettbewerbsfilter()
    {
        Aufbau a;
        WdsfWettbewerbFilter f;
        f.von = QDate(2027, 3, 1);
        f.bis = QDate(2027, 3, 31);
        f.ort = QStringLiteral("Müster & Stadt+1");
        f.status = {QStringLiteral("Registering"), QStringLiteral("InProgress")};
        f.weltrangliste = true;
        const auto e = hole<QList<WdsfWettbewerb>>([&](auto r) { a.client.wettbewerbe(f, r); });
        QVERIFY(e.ok());
        QCOMPARE(e.wert.size(), 3);
        QCOMPARE(e.wert.at(0).art, QStringLiteral("International Open"));
        // Sonderzeichen kommen ganz an, Status wird wiederholt
        QCOMPARE(a.api.anfragen.at(0),
                 QStringLiteral("/competition?From=2027-03-01&To=2027-03-31&Location=Müster & Stadt+1&WorldRanking=true"
                                "&Status=Registering&Status=InProgress&Page=0&PageSize=100"));
    }

    void startliste()
    {
        Aufbau a;
        const auto l = hole<QList<WdsfTeilnehmer>>([&](auto r) { a.client.teilnehmerliste(4711, r); });
        QVERIFY(l.ok());
        QCOMPARE(l.wert.size(), 2);
        QCOMPARE(l.wert.at(0).art, WdsfTeilnehmerart::Paar);
        QCOMPARE(l.wert.at(0).startnummer, 12);
        QCOMPARE(l.wert.at(0).status, QStringLiteral("Present"));
        QCOMPARE(l.wert.at(1).id, 502); // als Text geliefert
        QCOMPARE(l.wert.at(1).startnummer, 0);
        const auto t = hole<QList<WdsfTeilnehmer>>([&](auto r) { a.client.teilnehmerliste(4712, r); });
        QCOMPARE(t.wert.at(0).art, WdsfTeilnehmerart::Team);
        QCOMPARE(t.wert.at(0).teamart, QStringLiteral("Formation"));
        // Ohne Wettbewerb lehnt die WDSF ab; die Nummer der Meldung kommt durch
        const auto ohne = hole<QList<WdsfTeilnehmer>>([&](auto r) { a.client.teilnehmerliste(0, r); });
        QCOMPARE(ohne.fehler.art, WdsfFehler::Art::Abgewiesen);
        QCOMPARE(ohne.fehler.nummer, 1000);
        QVERIFY(ohne.fehler.text.contains(QStringLiteral("1000")));
    }

    void teilnehmerMitWertungen()
    {
        Aufbau a;
        const auto e = hole<WdsfTeilnehmer>([&](auto r) { a.client.teilnehmer(501, r); });
        QVERIFY(e.ok());
        const WdsfTeilnehmer &t = e.wert;
        QCOMPARE(t.paarId, QStringLiteral("rls-1234"));
        QCOMPARE(t.platz, 3);
        QCOMPARE(t.basispunkte, 312.5);
        QCOMPARE(t.wettbewerb, 4711);
        QCOMPARE(t.athleten.size(), 2);
        QCOMPARE(t.athleten.at(1).min, 10000002);
        QCOMPARE(t.athleten.at(0).geburtsjahr, 1999);
        QCOMPARE(t.trainerliste.size(), 1);
        QVERIFY(t.trainerliste.at(0).gesperrt);
        QCOMPARE(t.runden.size(), 2);
        QCOMPARE(t.runden.at(0).name, QStringLiteral("1"));
        QCOMPARE(t.runden.at(0).weiter, 24);
        QCOMPARE(t.runden.at(0).kreuzeVerlangt, 0);
        const auto &kreuze = t.runden.at(0).taenze.at(0).wertungen;
        QCOMPARE(kreuze.size(), 2);
        QCOMPARE(kreuze.at(1).art, QStringLiteral("mark"));
        QCOMPARE(kreuze.at(1).wertungsrichter, 9002);
        QVERIFY(kreuze.at(1).gesetzt && !kreuze.at(0).gesetzt);
        const WdsfTanz &finale = t.runden.at(1).taenze.at(0);
        QVERIFY(finale.gruppentanz);
        QCOMPARE(t.runden.at(1).maxAbweichung, 1.5);
        QCOMPARE(finale.wertungen.at(0).platz, 3);
        QVERIFY(finale.wertungen.at(0).komponenten.isEmpty());
        const WdsfWertung &p = finale.wertungen.at(2);
        QCOMPARE(p.art, QStringLiteral("onScaleSkating"));
        QCOMPARE(p.komponenten.value("tq"), 8.5);
        QCOMPARE(p.komponenten.value("mm"), 9.25); // als Text geliefert
        QCOMPARE(p.komponenten.size(), 5);         // tq, mm, ps, cp, reduction
    }

    void offizielle()
    {
        Aufbau a;
        const auto kurz = hole<QList<WdsfOffizieller>>([&](auto r) { a.client.offizielle(4711, r); });
        QCOMPARE(kurz.wert.size(), 4);
        QVERIFY(kurz.wert.at(1).aufgabe.isEmpty());
        a.api.anfragen.clear();
        const auto e = hole<QList<WdsfOffizieller>>([&](auto r) { a.client.offizielleGanz(4711, r); });
        QVERIFY(e.ok());
        QCOMPARE(e.wert.size(), 4);
        QCOMPARE(e.wert.at(0).aufgabe, QStringLiteral("Chairman"));
        QVERIFY(e.wert.at(0).kennung.isEmpty());
        QCOMPARE(e.wert.at(2).aufgabe, QStringLiteral("Adjudicator"));
        QCOMPARE(e.wert.at(2).kennung, QStringLiteral("B"));
        QCOMPARE(e.wert.at(2).min, 10090002);
        QCOMPARE(e.wert.at(2).id, 9002);
        QCOMPARE(a.api.anfragen.size(), 5);
    }

    void personenUndPaare()
    {
        Aufbau a;
        const auto p = hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); });
        QVERIFY(p.ok());
        QCOMPARE(p.wert.min, 10000001);
        QCOMPARE(p.wert.name, QStringLiteral("Max Muster"));
        QCOMPARE(p.wert.rufname, QStringLiteral("Maxi"));
        QCOMPARE(p.wert.lizenzen.size(), 2);
        QCOMPARE(p.wert.lizenzen.at(0).status, QStringLiteral("Active"));
        QCOMPARE(p.wert.lizenzen.at(0).gueltigBis, QDate(2027, 12, 31));
        QCOMPARE(p.wert.lizenzen.at(0).meisterschaftGesperrtBis, QDate(2027, 6, 30));
        QVERIFY(!p.wert.lizenzen.at(0).ranglisteGesperrtBis.isValid());
        QCOMPARE(p.wert.lizenzen.at(0).disziplinen, (QStringList{"Latin", "Standard"}));
        QCOMPARE(p.wert.lizenzen.at(1).art, QStringLiteral("Adjudicator"));
        // Unbekannte MIN: Die WDSF antwortet mit 409 und einer Meldung
        const auto fehlt = hole<WdsfPerson>([&](auto r) { a.client.person(5, r); });
        QCOMPARE(fehlt.fehler.art, WdsfFehler::Art::Abgewiesen);
        QCOMPARE(fehlt.fehler.nummer, 9000);

        WdsfPersonenFilter f;
        f.name = QStringLiteral("Muster");
        f.phonetisch = true;
        f.art = QStringLiteral("Adjudicator");
        const auto l = hole<QList<WdsfPerson>>([&](auto r) { a.client.personen(f, r); });
        QVERIFY(l.ok());
        QCOMPARE(l.wert.size(), 1);
        QCOMPARE(l.wert.at(0).name, QStringLiteral("Muster, Max"));
        QVERIFY(l.wert.at(0).vorname.isEmpty());
        QCOMPARE(l.wert.at(0).aktivesPaar, QStringLiteral("rls-1234"));
        QVERIFY(a.api.anfragen.at(2).startsWith(QStringLiteral("/person?name=Muster&type=Adjudicator&phonetic=true&page=0")));

        const auto ex = hole<QList<WdsfPerson>>([&](auto r) { a.client.personenExport({}, r); });
        QCOMPARE(ex.wert.size(), 2);
        QCOMPARE(ex.wert.at(1).nachname, QStringLiteral("Beispiel"));
        QCOMPARE(ex.wert.at(1).lizenzen.size(), 2);

        const auto paar = hole<WdsfPaar>([&](auto r) { a.client.paar(QStringLiteral("rls-1234"), r); });
        QVERIFY(paar.ok());
        QCOMPARE(paar.wert.id, QStringLiteral("rls-1234"));
        QCOMPARE(paar.wert.minHerr, 10000001);
        QCOMPARE(paar.wert.minDame, 10000002);
        QCOMPARE(paar.wert.altersgruppe, QStringLiteral("Adult"));
        QCOMPARE(paar.wert.ranglisteGesperrtBis, QDate(2027, 5, 1));
        WdsfPaarFilter pf;
        pf.min = QStringLiteral("10000001+10000002");
        const auto paare = hole<QList<WdsfPaar>>([&](auto r) { a.client.paare(pf, r); });
        QCOMPARE(paare.wert.at(0).altersgruppe, QStringLiteral("Adult"));
        QVERIFY(a.api.anfragen.last().startsWith(QStringLiteral("/couple?min=10000001+10000002&")));
        const auto pex = hole<QList<WdsfPaar>>([&](auto r) { a.client.paareExport(r); });
        QCOMPARE(pex.wert.at(0).name, QStringLiteral("Max Muster - Erika Beispiel"));
        QCOMPARE(pex.wert.at(0).nachnameDame, QStringLiteral("Beispiel"));
        QCOMPARE(pex.wert.at(0).minDame, 10000002);
        QCOMPARE(pex.wert.at(0).altersgruppe, QStringLiteral("Adult"));

        const auto team = hole<WdsfTeam>([&](auto r) { a.client.team(301, r); });
        QCOMPARE(team.wert.mitglieder.at(0).min, 10000001);
        QCOMPARE(team.wert.mitglieder.at(0).gueltigBis, QDate(2027, 12, 31));
        QCOMPARE(hole<QList<WdsfTeam>>([&](auto r) { a.client.teams(QStringLiteral("TSC"), {}, r); }).wert.size(), 1);
    }

    void ranglisteUndStartpruefung()
    {
        Aufbau a;
        WdsfRanglistenFilter f{QStringLiteral("Adult"), QStringLiteral("Latin"), QStringLiteral("General"), {}, QDate(2027, 1, 1), 50, {}};
        const auto e = hole<QList<WdsfRanglistenplatz>>([&](auto r) { a.client.rangliste(f, r); });
        QVERIFY(e.ok());
        QCOMPARE(e.wert.size(), 2);
        QCOMPARE(e.wert.at(0).punkte, 1840);
        QCOMPARE(e.wert.at(0).paarId, QStringLiteral("rls-1234"));
        QCOMPARE(e.wert.at(1).minDame, 10000004);
        QCOMPARE(a.api.anfragen.at(0), QStringLiteral("/ranking?ageGroup=Adult&discipline=Latin&division=General&date=2027-01-01&limit=50"));
        f.disziplin = QStringLiteral("Breaking");
        const auto einzel = hole<QList<WdsfRanglistenplatz>>([&](auto r) { a.client.rangliste(f, r); });
        QCOMPARE(einzel.wert.at(0).art, WdsfTeilnehmerart::Einzel);
        QCOMPARE(einzel.wert.at(0).min, 10000009);
        const auto ohne = hole<QList<WdsfRanglistenplatz>>([&](auto r) { a.client.rangliste({}, r); });
        QCOMPARE(ohne.fehler.nummer, 9700);

        const auto s = hole<QList<WdsfStartpruefung>>([&](auto r) { a.client.startpruefung({10000001, 10000002}, {4711, 4712}, r); });
        QVERIFY(s.ok());
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("/age/CheckForCompetition/10000001,10000002/4711,4712"));
        QVERIFY(s.wert.at(0).erlaubt && !s.wert.at(1).erlaubt);
        QVERIFY(!s.wert.at(1).grund.isEmpty());
    }

    // --- Schutz des Tokens -------------------------------------------------

    void ohneTokenGehtNichtsHinaus()
    {
        Aufbau a;
        a.client.setzeToken(QStringLiteral("  "));
        QVERIFY(!a.client.hatToken());
        const auto e = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(e.fehler.art, WdsfFehler::Art::KeinToken);
        QVERIFY(a.api.anfragen.isEmpty());
    }

    void falschesToken()
    {
        Aufbau a;
        a.client.setzeToken(QStringLiteral("falsch-456"));
        const auto e = hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); });
        QCOMPARE(e.fehler.art, WdsfFehler::Art::Token);
        QCOMPARE(e.fehler.http, 401);
        QVERIFY(!e.fehler.text.contains(QStringLiteral("falsch-456")));
        bool ok = true;
        QString text;
        a.client.pruefeVerbindung([&](bool o, const QString &t) {
            ok = o;
            text = t;
        });
        QTRY_VERIFY(!text.isEmpty());
        QVERIFY(!ok);
        a.client.setzeToken(QString::fromLatin1(kToken));
        text.clear();
        a.client.pruefeVerbindung([&](bool o, const QString &t) {
            ok = o;
            text = t;
        });
        QTRY_VERIFY(!text.isEmpty());
        QVERIFY(ok);
    }

    void adresse()
    {
        QCOMPARE(wdsfBasis().toString(), QStringLiteral("https://api.wdsf.org/api/2"));
        QCOMPARE(wdsfBasis(QStringLiteral("api.example.org/api/2/")).toString(), QStringLiteral("https://api.example.org/api/2"));
        QString grund;
        QVERIFY(!wdsfBasis(QStringLiteral("http://api.example.org/api/2"), &grund).isValid()); // Token ginge offen durchs Netz
        QVERIFY(!grund.isEmpty());
        QVERIFY(!wdsfBasis(QStringLiteral("https://nutzer:kennwort@api.example.org")).isValid());
        QVERIFY(wdsfBasis(QStringLiteral("http://127.0.0.1:8096/api/2")).isValid());
        WdsfClient c;
        QVERIFY(!c.setzeBasis(QUrl(QStringLiteral("http://api.example.org/api/2"))));
    }

    void weiterleitungWirdNichtBefolgt()
    {
        Aufbau a;
        a.api.leiteWeiter = true;
        const auto e = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(e.fehler.art, WdsfFehler::Art::Antwort);
        QCOMPARE(a.api.fremd, 0); // das Token ist nicht beim Ziel angekommen
    }

    // --- Störungen und Abstände -------------------------------------------

    void zuVieleAnfragen()
    {
        Aufbau a;
        a.api.antworte429 = 2;
        a.api.retryAfter = 0;
        const auto e = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QVERIFY(e.ok()); // nach der genannten Wartezeit wiederholt
        QCOMPARE(a.api.anfragen.size(), 3);
        // Hört es nicht auf, wird nicht endlos wiederholt
        a.client.setzeToken(QString::fromLatin1(kToken));
        a.api.antworte429 = 100;
        const auto f = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(f.fehler.art, WdsfFehler::Art::ZuVieleAnfragen);
        QCOMPARE(f.fehler.nummer, 10100);
        QCOMPARE(a.api.anfragen.size(), 6);
        // Verlangt die WDSF mehr Geduld als erlaubt, sofort melden statt hängen
        a.api.retryAfter = 3600;
        const int vorher = a.api.anfragen.size();
        const auto g = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(g.fehler.art, WdsfFehler::Art::ZuVieleAnfragen);
        QCOMPARE(a.api.anfragen.size(), vorher + 1);
    }

    void serverfehlerUndUnlesbares()
    {
        Aufbau a;
        a.api.antworteMit = 500;
        const auto e = hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); });
        QCOMPARE(e.fehler.art, WdsfFehler::Art::Server);
        QCOMPARE(e.fehler.nummer, 10001);
        a.api.antworteMit = 403;
        QCOMPARE(hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); }).fehler.art, WdsfFehler::Art::Verboten);
        a.api.antworteMit = 0;
        // Antwortet etwas anderes als die API (hier: der Nachbau unter falschem Pfad)
        QVERIFY(a.client.setzeBasis(QUrl(QStringLiteral("http://localhost:%1/gibtesnicht").arg(a.api.port()))));
        a.client.setzeToken(QString::fromLatin1(kToken));
        QCOMPARE(hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); }).fehler.art, WdsfFehler::Art::NichtGefunden);
        // Niemand hört
        a.api.~WdsfAttrappe();
        new (&a.api) WdsfAttrappe(kToken);
        QCOMPARE(hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); }).fehler.art, WdsfFehler::Art::Netz);
    }

    void abstaendeUndReihenfolge()
    {
        Aufbau a;
        a.client.setzeAbstaende(400, 0, 0, 0, 5000);
        QStringList fertig;
        QElapsedTimer uhr;
        uhr.start();
        qint64 zweiterExport = 0;
        a.client.paareExport([&](const auto &) { fertig << "export1"; });
        a.client.paareExport([&](const auto &) {
            fertig << "export2";
            zweiterExport = uhr.elapsed();
        });
        // Ein anderer Export und Einzelabrufe warten nicht auf den gebremsten
        a.client.personenExport({}, [&](const auto &) { fertig << "personen"; });
        a.client.person(10000001, [&](const auto &) { fertig << "person"; });
        QCOMPARE(a.client.wartend(), 4);
        QTRY_COMPARE(fertig.size(), 4);
        QCOMPARE(fertig, (QStringList{"export1", "personen", "person", "export2"}));
        QVERIFY2(zweiterExport >= 380, qPrintable(QString::number(zweiterExport)));
        QCOMPARE(a.client.wartend(), 0);
    }

    void abbrechen()
    {
        Aufbau a;
        int antworten = 0;
        for (int i = 0; i < 5; ++i)
            a.client.person(10000001 + i, [&](const auto &) { ++antworten; });
        a.client.abbrechen();
        QCOMPARE(a.client.wartend(), 0);
        QTest::qWait(200);
        QCOMPARE(antworten, 0);
        // Danach geht es normal weiter
        QVERIFY(hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); }).ok());
        // Ein Rückruf darf den Client löschen
        auto *c = new WdsfClient;
        c->setzeBasis(QUrl(a.api.basis()));
        c->setzeToken(QString::fromLatin1(kToken));
        bool da = false;
        c->person(10000001, [&](const auto &) {
            delete c;
            da = true;
        });
        QTRY_VERIFY(da);
    }
    // --- Veranstaltung übernehmen (wdsfimport.h) ---------------------------------
    void begriffeDerWdsf()
    {
        QCOMPARE(wdsfTurnierart(QStringLiteral("LATIN")), QStringLiteral("Latein"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("Ten Dance")), QStringLiteral("Kombination"));
        QVERIFY(wdsfTurnierart(QStringLiteral("BREAKING")).isEmpty());
        QCOMPARE(wdsfStartgruppe(QStringLiteral("JUNIOR II")), QStringLiteral("Junior II"));
        QCOMPARE(wdsfStartgruppe(QStringLiteral("UNDER 21")), QStringLiteral("Under 21"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("OPEN")), QStringLiteral("WDSF Open"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("WORLD OPEN NS")), QStringLiteral("WDSF World Open"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("International Open")), QStringLiteral("WDSF International Open"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("WORLD CHAMPIONSHIP")), QStringLiteral("WDSF WM"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("EUROPE CHAMPIONSHIP")), QStringLiteral("WDSF KM"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("BALK CHAMPIONSHIP")), QStringLiteral("WDSF SubKM"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("EUROPE CUP")), QStringLiteral("WDSF Continental Cup"));
        // Unbekanntes bleibt als WDSF-Turnier erkennbar.
        QCOMPARE(wdsfTurnierform(QStringLiteral("DSE CHILDREN GP")), QStringLiteral("WDSF Dse Children Gp"));
    }

    void veranstaltungAusDaten()
    {
        WdsfVeranstaltungsdaten d;
        d.gruppe.ort = QStringLiteral("Musterstadt");
        d.gruppe.von = QDate(2027, 3, 13);
        const auto paar = [](int nr, const QString &id, int min) {
            WdsfTeilnehmer t;
            t.startnummer = nr;
            t.paarId = id;
            t.land = QStringLiteral("Germany");
            t.name = QStringLiteral("Paar ") + id;
            t.athleten = {WdsfAthlet{min, QStringLiteral("Max"), QStringLiteral("Muster"), {}, 0, {}},
                          WdsfAthlet{min + 1, QStringLiteral("Erika"), QStringLiteral("Beispiel"), {}, 0, {}}};
            return t;
        };
        const auto richter = [](int id, const QString &aufgabe, const QString &buchstabe) {
            WdsfOffizieller o;
            o.id = id;
            o.min = 10090000 + id;
            o.name = QStringLiteral("Person %1").arg(id);
            o.land = QStringLiteral("Germany");
            o.aufgabe = aufgabe;
            o.kennung = buchstabe;
            return o;
        };
        WdsfWettbewerbsdaten latein, standard, breaking;
        latein.wettbewerb.id = 65310;
        latein.wettbewerb.name = QStringLiteral("Open Latin Adult");
        latein.wettbewerb.disziplin = QStringLiteral("LATIN");
        latein.wettbewerb.altersgruppe = QStringLiteral("ADULT");
        latein.wettbewerb.art = QStringLiteral("OPEN");
        latein.wettbewerb.datum = QDate(2027, 3, 14);
        // Die Buchstaben kommen ungeordnet; die Chairperson ist kein Wertungsrichter.
        latein.offizielle = {richter(2, QStringLiteral("Adjudicator"), QStringLiteral("B")), richter(9, QStringLiteral("Chairman"), {}),
                             richter(1, QStringLiteral("Adjudicator"), QStringLiteral("A"))};
        WdsfTeilnehmer doppelt = paar(7, QStringLiteral("c"), 300); // Startnummer 7 gibt es schon
        WdsfTeilnehmer team;
        team.art = WdsfTeilnehmerart::Team;
        team.name = QStringLiteral("TSC Beispiel A");
        WdsfTeilnehmer entschuldigt = paar(9, QStringLiteral("d"), 400);
        entschuldigt.status = QStringLiteral("Excused");
        latein.teilnehmer = {paar(7, QStringLiteral("a"), 100), paar(8, QStringLiteral("b"), 200), doppelt, team, entschuldigt};
        standard.wettbewerb = latein.wettbewerb;
        standard.wettbewerb.id = 65311;
        standard.wettbewerb.disziplin = QStringLiteral("STANDARD");
        standard.wettbewerb.datum = QDate(2027, 3, 13);
        standard.offizielle = {richter(1, QStringLiteral("Adjudicator"), QStringLiteral("C")), richter(3, QStringLiteral("Adjudicator"), QStringLiteral("A"))};
        standard.teilnehmer = {paar(7, QStringLiteral("b"), 200)}; // dasselbe Paar, andere Nummer
        breaking.wettbewerb.name = QStringLiteral("Breaking B-Boys");
        breaking.wettbewerb.disziplin = QStringLiteral("BREAKING");
        d.wettbewerbe = {latein, standard, breaking};

        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(d, QStringLiteral(" Musterstadt Open "), &b,
                                                     [](const QString &land) { return land == QLatin1String("Germany") ? QStringLiteral("GER") : QString(); });
        QCOMPARE(v.titel, std::string("Musterstadt Open"));
        QCOMPARE(v.datumVon, std::string("2027-03-13"));
        QCOMPARE(v.datumBis, std::string("2027-03-14"));
        QCOMPARE(v.turnierstaette.ort, std::string("Musterstadt"));
        QCOMPARE(v.startnummernModus, StartnummernModus::JeTurnier);
        QCOMPARE(v.turniere.size(), size_t(2));
        const Turnier &st = v.turniere[0], &la = v.turniere[1]; // nach Datum
        QCOMPARE(st.turnierart, std::string("Standard"));
        QCOMPARE(la.turnierart, std::string("Latein"));
        QCOMPARE(la.turnierform, std::string("WDSF Open"));
        QCOMPARE(la.startgruppe, std::string("Adult"));
        QCOMPARE(la.turnierNummer, std::string("65310"));
        QCOMPARE(la.zulassung, std::string("WDSF"));
        QCOMPARE(la.taenze.size(), size_t(5));
        QCOMPARE(la.taenze.front(), std::string("Samba"));
        QCOMPARE(la.datum, std::string("2027-03-14"));

        // Wertungsrichter: einmal je Person, je Turnier in der Reihenfolge der Buchstaben.
        QCOMPARE(v.wertungsrichter.size(), size_t(3));
        QCOMPARE(la.wertungsrichterIds.size(), size_t(2));
        const Wertungsrichter *a = findeWertungsrichter(v, la.wertungsrichterIds[0]);
        QCOMPARE(a->name, std::string("Person 1"));
        QCOMPARE(a->verbandsId, std::string("10090001"));
        QCOMPARE(a->verein.nation, std::string("GER"));
        QCOMPARE(st.wertungsrichterIds.size(), size_t(2));
        QCOMPARE(findeWertungsrichter(v, st.wertungsrichterIds[0])->name, std::string("Person 3"));
        QCOMPARE(v.funktionaere.size(), size_t(1));
        QCOMPARE(v.funktionaere[0].funktion, std::string("Chairperson"));
        QCOMPARE(la.rollen.chairmanId, v.funktionaere[0].id);
        QCOMPARE(st.rollen.chairmanId, 0);

        // Paare: b startet in beiden Turnieren und ist ein Starter.
        QCOMPARE(v.starter.size(), size_t(4));
        QCOMPARE(b.paare, 4);
        QCOMPARE(b.meldungen, 5);
        QCOMPARE(b.turniere, 2);
        QCOMPARE(la.meldungen.size(), size_t(4));
        const Starter *sb = starterMitNummer(v, la, 8);
        QVERIFY(sb);
        QCOMPARE(sb->partner.nachname, std::string("Muster"));
        QCOMPARE(sb->partner.wdsfId, std::string("200"));
        QCOMPARE(sb->partnerin.wdsfId, std::string("201"));
        QCOMPARE(sb->paarId, std::string("b"));
        QCOMPARE(sb->verein.nation, std::string("GER"));
        QCOMPARE(starterMitNummer(v, st, 7), sb);
        QCOMPARE(starterMitNummer(v, la, 7)->paarId, std::string("a"));
        QCOMPARE(findeMeldung(const_cast<Turnier &>(la), 9)->anwesenheit, Anwesenheit::FehltEntschuldigt);
        // Doppelte Startnummer: das Paar ist gemeldet, mit anderer Nummer, und der Bericht sagt es.
        const QString alles = b.hinweise.join(QLatin1Char('|'));
        QVERIFY2(alles.contains(QStringLiteral("Startnummer 7")), qPrintable(alles));
        QVERIFY(alles.contains(QStringLiteral("TSC Beispiel A")));
        QVERIFY(alles.contains(QStringLiteral("Breaking B-Boys")));
        QVERIFY(alles.contains(QStringLiteral("Buchstaben A, im Programm C"))); // Person 1: zuerst Standard (C), dann Latein (A)
    }

    void veranstaltungLaden()
    {
        Aufbau a;
        WdsfVeranstaltungslader lader(a.client);
        const auto gruppen = hole<QList<WdsfGruppe>>([&](auto r) { a.client.gruppen(QStringLiteral("Musterstadt"), QDate(2027, 3, 1), QDate(2027, 3, 31), r); });
        QVERIFY(gruppen.ok());
        QCOMPARE(gruppen.wert.size(), 1);

        QSignalSpy liste(&lader, &WdsfVeranstaltungslader::wettbewerbeGeladen);
        lader.ladeWettbewerbe(gruppen.wert.first());
        QVERIFY(liste.wait(5000));
        const auto wettbewerbe = liste.first().first().value<QList<WdsfWettbewerb>>();
        QCOMPARE(wettbewerbe.size(), 2);
        QVERIFY(a.api.anfragen.last().contains(QStringLiteral("GroupId=5")));

        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        QSignalSpy schritte(&lader, &WdsfVeranstaltungslader::fortschritt);
        QSignalSpy fehler(&lader, &WdsfVeranstaltungslader::fehlgeschlagen);
        lader.ladeDaten(gruppen.wert.first(), wettbewerbe);
        QVERIFY(fertig.wait(10000));
        QCOMPARE(fehler.size(), 0);
        QCOMPARE(fertig.size(), 1);
        QCOMPARE(schritte.last().at(0).toInt(), schritte.last().at(1).toInt());
        QCOMPARE(schritte.last().at(1).toInt(), 8); // je Wettbewerb Offizielle, Liste, zwei Paare
        const auto daten = fertig.first().first().value<WdsfVeranstaltungsdaten>();

        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(daten, QStringLiteral("Musterstadt"), &b);
        QCOMPARE(v.turniere.size(), size_t(2));
        QCOMPARE(v.turniere[0].turnierform, std::string("WDSF International Open"));
        QCOMPARE(v.wertungsrichter.size(), size_t(3));
        QCOMPARE(v.wertungsrichter[0].kennung, std::string("A"));
        QVERIFY(v.turniere[0].rollen.chairmanId != 0);
        QCOMPARE(v.starter.size(), size_t(2)); // dieselben zwei Paare in beiden Wettbewerben
        QCOMPARE(b.meldungen, 4);
        const Starter *s = starterMitNummer(v, v.turniere[1], 12);
        QVERIFY(s);
        QCOMPARE(s->partner.vorname, std::string("Max"));
        QCOMPARE(s->partnerin.wdsfId, std::string("10000002"));
        // Ohne Startnummer bei der WDSF vergibt das Programm eine freie.
        for (const Meldung &m : v.turniere[0].meldungen)
            QVERIFY(m.startnummer > 0);
        // Nur gelesen.
        QVERIFY(a.api.fremd == 0);
    }

    void veranstaltungLadenScheitertEinmal()
    {
        Aufbau a;
        WdsfVeranstaltungslader lader(a.client);
        WdsfGruppe g;
        g.id = 5;
        WdsfWettbewerb w1, w2;
        w1.id = 1000;
        w2.id = 1001;
        a.api.antworteMit = 500;
        QSignalSpy fehler(&lader, &WdsfVeranstaltungslader::fehlgeschlagen);
        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        lader.ladeDaten(g, {w1, w2});
        QVERIFY(fehler.wait(5000));
        QTest::qWait(200);
        QCOMPARE(fehler.size(), 1); // nicht je Abruf eine Meldung
        QCOMPARE(fertig.size(), 0);
        QVERIFY(!fehler.first().first().toString().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstWdsf)
#include "tst_wdsf.moc"
