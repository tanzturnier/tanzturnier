// WDSF-Turnier in Deutschland: zuerst die ESV, dann die WDSF, niemand doppelt. Verglichen wird nur an
// Kennungen (MIN, DTV-Nummer, WDSF-Kennung), nie am Namen. Daten erfunden.
#include "abgleich/personenabgleich.h"
#include "daten/regelwerkdatei.h"
#include "daten/speicher.h"
#include "esv/esvimport.h"
#include "esv/zuordnung.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "wdsf/wdsfimport.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

constexpr int kTurnier = 9101, kWdsf = 65310;

EsvStarter esvPaar(int id, const QString &herr, int minHerr, const QString &dame, int minDame, bool sperre = false)
{
    const auto person = [&](const QString &name, int min, const char *g, int n) {
        EsvPerson p;
        p.id = QStringLiteral("DE%1%2").arg(id).arg(n);
        p.vorname = QStringLiteral("V") + name;
        p.nachname = name;
        p.geschlecht = QLatin1String(g);
        p.wdsfMin = min ? QString::number(min) : QString();
        return p;
    };
    EsvStarter s;
    s.id = id;
    s.personen = {person(herr, minHerr, "m", 1), person(dame, minDame, "w", 2)};
    s.club.name = QStringLiteral("TSC Beispiel");
    s.staat = QStringLiteral("GER");
    EsvMeldung m;
    m.turnierId = kTurnier;
    m.startsperre = sperre;
    s.meldungen = {m};
    return s;
}

EsvVeranstaltungsdaten esvDaten(const QList<EsvStarter> &starter, int wdsfNummer = kWdsf)
{
    EsvVeranstaltungsdaten d;
    EsvVeranstaltung &e = d.veranstaltung;
    e.id = 77;
    e.von = e.bis = QDate(2027, 3, 13);
    e.titel = QStringLiteral("Musterstadt Open");
    e.staetteName = QStringLiteral("Stadthalle");
    e.staetteOrt = QStringLiteral("Musterstadt");
    e.ausrichter.name = QStringLiteral("TSC Beispiel");
    EsvLizenztraeger r, tl;
    r.id = QStringLiteral("DE900001");
    r.wdsfMin = QStringLiteral("10090001");
    r.vorname = QStringLiteral("Rita");
    r.nachname = QStringLiteral("Richter");
    tl.id = QStringLiteral("DE900002");
    tl.vorname = QStringLiteral("Theo");
    tl.nachname = QStringLiteral("Tanne");
    e.wertungsrichter = {r};
    e.funktionaere = {tl};
    EsvTurnier t;
    t.id = kTurnier;
    t.von = QDateTime(QDate(2027, 3, 13), QTime(0, 0));
    t.startzeit = QStringLiteral("14:00");
    t.wettbewerbsart = QStringLiteral("Einzel");
    t.turnierform = QStringLiteral("OT");
    t.startgruppe = QStringLiteral("Hgr");
    t.startklasseLiga = QStringLiteral("S");
    t.turnierart = QStringLiteral("Lat");
    t.zulassung = {QStringLiteral("DTV"), QStringLiteral("WDSF")};
    t.wdsfTurnierId = wdsfNummer;
    t.startgebuehr = QStringLiteral("30");
    t.wertungsrichter = {r.id};
    t.turnierleiter = tl.id;
    e.turniere = {t};
    d.startliste.status = 1;
    d.startliste.starter = starter;
    return d;
}

WdsfTeilnehmer wdsfPaar(int id, int nummer, const QString &herr, int minHerr, const QString &dame, int minDame)
{
    WdsfTeilnehmer t;
    t.id = id;
    t.startnummer = nummer;
    t.paarId = QStringLiteral("rls-%1").arg(id);
    t.land = QStringLiteral("Germany");
    t.name = herr + QStringLiteral(" - ") + dame;
    t.status = QStringLiteral("Registered");
    t.athleten = {WdsfAthlet{minHerr, QStringLiteral("V") + herr, herr, {}, 0, {}}, WdsfAthlet{minDame, QStringLiteral("V") + dame, dame, {}, 0, {}}};
    return t;
}

WdsfWettbewerbsdaten wdsfDaten(const QList<WdsfTeilnehmer> &teilnehmer)
{
    WdsfWettbewerbsdaten d;
    d.wettbewerb.id = kWdsf;
    d.wettbewerb.land = QStringLiteral("Germany");
    d.wettbewerb.name = QStringLiteral("WDSF Open Latin Adult");
    d.wettbewerb.disziplin = QStringLiteral("LATIN");
    d.wettbewerb.altersgruppe = QStringLiteral("ADULT");
    d.wettbewerb.art = QStringLiteral("OPEN");
    d.wettbewerb.datum = QDate(2027, 3, 13);
    WdsfOffizieller o;
    o.id = 1;
    o.min = 10090001;
    o.name = QStringLiteral("RICHTER Rita"); // andere Schreibweise: zählt nicht, die MIN gilt
    o.land = QStringLiteral("Germany");
    o.aufgabe = QStringLiteral("Adjudicator");
    o.kennung = QStringLiteral("A");
    d.offizielle = {o};
    d.teilnehmer = teilnehmer;
    return d;
}

QString ger(const QString &land) { return land == QLatin1String("Germany") ? QStringLiteral("GER") : QString(); }

const Starter *mitMin(const Veranstaltung &v, const char *min)
{
    for (const Starter &s : v.starter)
        if (s.partner.wdsfId == min || s.partnerin.wdsfId == min)
            return &s;
    return nullptr;
}

} // namespace

class TstEsvWdsf : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        for (const char *name : {"/wdsf-2027.json", "/dtv-tso-2027.json"}) {
            QFile f(QStringLiteral(TZ_REGELWERK_ORDNER) + QLatin1String(name));
            QVERIFY(f.open(QIODevice::ReadOnly));
            Regelwerk r;
            QString fehler;
            QVERIFY2(ladeRegelwerk(f.readAll(), r, &fehler), qPrintable(fehler));
            registriereRegelwerk(r);
        }
    }

    // Große Veranstaltung mit vielen WDSF-Turnieren: je Sorte eine Zeile, die Turniere nur unter den Einzelheiten.
    void berichtBleibtKurz()
    {
        EsvVeranstaltungsdaten d = esvDaten({esvPaar(501, "Muster", 100, "Beispiel", 101)});
        const EsvTurnier vorlage = d.veranstaltung.turniere.front();
        for (int i = 0; i < 9; ++i) {
            EsvTurnier t = vorlage;
            t.id = 9200 + i;
            t.wdsfTurnierId = 65400 + i;
            t.wettbewerbsart = QStringLiteral("Solo");
            d.veranstaltung.turniere << t;
        }
        d.veranstaltung.bemerkung = QStringLiteral("Früher Meldeschluss!\n\nMeldegebühren:\nSolo 15 €\nNachmeldungen werden nicht akzeptiert.");
        d.hinweise = {QStringLiteral("Lizenzträger fehlen")};
        EsvImportbericht b;
        const Veranstaltung v = veranstaltungAusEsv(d, {}, &b);
        QCOMPARE(v.turniere.size(), std::size_t(10));
        const auto suche = [&](const QString &teil) {
            QList<Importpunkt> l;
            for (const Importpunkt &p : b.punkte)
                if (p.text.contains(teil))
                    l << p;
            return l;
        };
        QStringList oben;
        for (const Importpunkt &p : b.punkte) {
            oben << p.text;
            QVERIFY2(p.text.size() < 200 && !p.text.contains('\n'), qPrintable(p.text));
        }
        QVERIFY2(b.punkte.size() == 5, qPrintable(oben.join('\n')));
        QCOMPARE(oben.first(), QStringLiteral("Lizenzträger fehlen")); // was fehlt, zuerst
        const auto wdsf = suche(QStringLiteral("WDSF aktualisieren"));
        QVERIFY(wdsf.size() == 1 && wdsf[0].text.contains(QStringLiteral("10 Turniere")) && wdsf[0].einzelheiten.size() == 10);
        QVERIFY2(wdsf[0].einzelheiten.first().endsWith(QStringLiteral("(13.03., 14:00, ESV-Nr. %1)").arg(kTurnier)), qPrintable(wdsf[0].einzelheiten.first()));
        // Sie rechnen nach dem Regelwerk der WDSF: kein Rat zur TSO, und die Tänze nicht noch einmal extra.
        const auto solo = suche(QStringLiteral("Solo und Synchro Duo der WDSF"));
        QVERIFY(solo.size() == 1 && solo[0].einzelheiten.size() == 9);
        QVERIFY2(!b.hinweise.join('\n').contains(QStringLiteral("TSO")), qPrintable(b.hinweise.join('\n')));
        QCOMPARE(b.hinweise.filter(QStringLiteral("Tänze")).size(), 1);
        // Der volle Wortlaut geht nicht verloren.
        QVERIFY(suche(QStringLiteral("längere Bemerkung")).value(0).einzelheiten.value(0).contains(QStringLiteral("Nachmeldungen werden nicht akzeptiert")));

        // Bis drei stehen beim Namen oben.
        d.veranstaltung.turniere = d.veranstaltung.turniere.mid(0, 2);
        veranstaltungAusEsv(d, {}, &b);
        QVERIFY(suche(QStringLiteral("WDSF aktualisieren")).value(0).text.contains(QStringLiteral("Hauptgruppe S Latein")));
    }

    // Der übliche Weg: ESV mit WDSF-Nummer und MIN, danach „WDSF aktualisieren“.
    void erstEsv()
    {
        EsvImportbericht eb;
        Veranstaltung v = veranstaltungAusEsv(esvDaten({esvPaar(501, "Muster", 100, "Beispiel", 101), esvPaar(502, "Probe", 200, "Test", 201)}), {}, &eb);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.wdsfNummer, std::string("65310"));
        QCOMPARE(t.turnierNummer, std::string("9101"));
        QCOMPARE(wdsfWettbewerbsnummer(t), kWdsf);
        QCOMPARE(verbandDesTurniers(t), Verband::WDSF);
        QCOMPARE(t.startgruppe, std::string("Adult"));
        QCOMPARE(t.taenze.size(), std::size_t(5));
        QVERIFY(eb.hinweise.join('\n').contains(QStringLiteral("WDSF aktualisieren")));

        // Paar 1 steht bei der WDSF andersherum und unter anderem Namen, Paar 3 kommt aus dem Ausland.
        const WdsfWettbewerbsdaten w = wdsfDaten({wdsfPaar(1, 21, "Beispiel-Neu", 101, "Muster", 100), wdsfPaar(2, 22, "Probe", 200, "Test", 201),
                                                  wdsfPaar(3, 23, "Fremd", 300, "Gast", 301)});
        for (const bool nochmal : {false, true}) {
            WdsfImportbericht b;
            uebernimmWdsf(v, t, w, {}, b, ger, "2027-03-01T10:00:00");
            QCOMPARE(b.paare, nochmal ? 0 : 1);
            QCOMPARE(v.starter.size(), std::size_t(3));
            QCOMPARE(t.meldungen.size(), std::size_t(3));
            QCOMPARE(v.wertungsrichter.size(), std::size_t(1));
            QVERIFY2(!b.hinweise.join(' ').contains(QStringLiteral("doppelt")), qPrintable(b.hinweise.join('\n')));
        }
        QCOMPARE(t.turnierform, std::string("WDSF Open"));
        const Starter *s = mitMin(v, "100");
        QCOMPARE(s->partner.wdsfId, std::string("100")); // jede MIN bleibt bei ihrer Person
        QCOMPARE(s->partner.nachname, std::string("Muster"));
        QCOMPARE(s->partnerin.nachname, std::string("Beispiel")); // Stammdaten der ESV gelten
        QCOMPARE(s->paarId, std::string("501")); // Schlüssel für das Hochladen zur ESV
        QCOMPARE(s->wdsfKennung, std::string("rls-1"));
        QCOMPARE(meldungVon(t, s->id)->startnummer, 21);
        QCOMPARE(v.wertungsrichter[0].verbandsId, std::string("DE900001"));

        // Startliste der ESV danach noch einmal: Paar 2 nennt sie nicht mehr, bei der WDSF steht es noch.
        EsvAbgleichbericht a = aktualisiereAusEsv(v, esvDaten({esvPaar(501, "Muster", 100, "Beispiel", 101)}));
        QVERIFY2(a.fehler.isEmpty(), qPrintable(a.fehler));
        QCOMPARE(a.entfernt, 0);
        QCOMPARE(v.starter.size(), std::size_t(3));
        QCOMPARE(t.meldungen.size(), std::size_t(3));
        QCOMPARE(mitMin(v, "101")->wdsfKennung, std::string("rls-1"));
        QCOMPARE(tz::esv::startgruppe(t.startgruppe), QStringLiteral("Hgr")); // so kennt es der Upload
    }

    // Ohne MIN kein Raten am Namen: das Paar wird angelegt und genannt. Mit nachgetragener MIN passt es.
    void ohneMin()
    {
        const EsvVeranstaltungsdaten e = esvDaten({esvPaar(501, "Muster", 0, "Beispiel", 0)});
        const WdsfWettbewerbsdaten w = wdsfDaten({wdsfPaar(1, 21, "Muster", 100, "Beispiel", 101)});
        Veranstaltung v = veranstaltungAusEsv(e);
        Veranstaltung nachgetragen = v;
        WdsfImportbericht b;
        uebernimmWdsf(v, v.turniere[0], w, {}, b, ger, "2027-03-01T10:00:00");
        QCOMPARE(v.starter.size(), std::size_t(2));
        QVERIFY2(b.hinweise.first().contains(QStringLiteral("keine MIN")) && b.hinweise.first().contains(QStringLiteral("Muster")), qPrintable(b.hinweise.join('\n')));

        // Eine MIN genügt im selben Turnier; die zweite kommt dann von der WDSF.
        nachgetragen.starter[0].partner.wdsfId = "100";
        WdsfImportbericht b2;
        uebernimmWdsf(nachgetragen, nachgetragen.turniere[0], w, {}, b2, ger, "2027-03-01T10:00:00");
        QCOMPARE(nachgetragen.starter.size(), std::size_t(1));
        QCOMPARE(nachgetragen.starter[0].partnerin.wdsfId, std::string("101"));

        // Steht das Paar schon von der WDSF da und kommt erst später aus der ESV: ebenso
        Veranstaltung u = veranstaltungAusEsv(esvDaten({}));
        WdsfImportbericht b3;
        uebernimmWdsf(u, u.turniere[0], w, {}, b3, ger, "2027-03-01T10:00:00");
        const EsvAbgleichbericht a = aktualisiereAusEsv(u, e);
        QCOMPARE(u.starter.size(), std::size_t(2));
        QVERIFY2(a.hinweise.join(' ').contains(QStringLiteral("keine MIN")), qPrintable(a.hinweise.join('\n')));

        // Trägt jemand die MIN erst danach ein, fällt das doppelte Paar beim nächsten Abruf auf.
        v.starter[0].partner.wdsfId = "100";
        QCOMPARE(doppeltGemeldet(v, v.turniere[0]).size(), 1);
        // Gleicher Name mit anderer MIN ist ein anderes Paar.
        v.starter[0].partner.wdsfId = "999";
        QVERIFY(doppeltGemeldet(v, v.turniere[0]).isEmpty());
    }

    // Anforderung 1.1: In Deutschland kommt die ESV zuerst, vorher übernimmt das Programm nichts von der WDSF.
    void reihenfolge()
    {
        const WdsfWettbewerbsdaten w = wdsfDaten({wdsfPaar(1, 21, "Muster", 100, "Beispiel", 101)});
        QString grund;
        QVERIFY(!wdsfWettbewerbUebernehmbar(w.wettbewerb, &grund));
        QVERIFY(grund.contains(QStringLiteral("Aus der ESV")));
        QVERIFY(wdsfWettbewerbUebernehmbar(w.wettbewerb, nullptr, true));

        Veranstaltung v = veranstaltungAusEsv(esvDaten({}));
        Veranstaltung vonHand = v;
        vonHand.turniere[0].ausEsv = false;
        WdsfImportbericht b;
        uebernimmWdsf(vonHand, vonHand.turniere[0], w, {}, b, ger, "2027-03-01T10:00:00");
        QVERIFY(vonHand.starter.empty() && vonHand.turniere[0].meldungen.empty());
        QCOMPARE(b.hinweise.size(), 1);
        uebernimmWdsf(v, v.turniere[0], w, {}, b, ger, "2027-03-01T10:00:00");
        QCOMPARE(v.starter.size(), std::size_t(1));

        // Im Ausland geht es ohne ESV; auch das Kürzel zählt als Deutschland.
        WdsfWettbewerbsdaten fremd = w;
        fremd.wettbewerb.land = QStringLiteral("Austria");
        QVERIFY(wdsfWettbewerbUebernehmbar(fremd.wettbewerb));
        uebernimmWdsf(vonHand, vonHand.turniere[0], fremd, {}, b, ger, "2027-03-01T10:00:00");
        QCOMPARE(vonHand.starter.size(), std::size_t(1));
        fremd.wettbewerb.land = QStringLiteral("GER");
        QVERIFY(!wdsfWettbewerbUebernehmbar(fremd.wettbewerb));
    }

    // Prüfrunde 2: Ein angelegtes DTV-Turnier wechselt beim erneuten Laden nicht wortlos zur WDSF, auch nicht als Teil einer Kombination.
    void verbandBleibtBeimNeuLaden()
    {
        const WdsfWettbewerbsdaten w = wdsfDaten({});
        for (const bool kombiniert : {false, true}) {
            Veranstaltung v = veranstaltungAusEsv(esvDaten({esvPaar(501, "Muster", 100, "Beispiel", 101)}, 0));
            Turnier &t = v.turniere[0];
            if (kombiniert) {
                Turnier u = t;
                u.id = 2;
                u.turnierNummer = "9999";
                v.turniere.push_back(u);
                v.turniere[0].kombination.mitTurnierIds = {2};
            } else {
                t.runden.emplace_back(); // angelegt, noch nichts gewertet
            }
            Turnier &x = v.turniere[0];
            QCOMPARE(verbandDesTurniers(x), Verband::DTV);
            const std::string gruppe = x.startgruppe;
            const EsvAbgleichbericht a = aktualisiereAusEsv(v, esvDaten({esvPaar(501, "Muster", 100, "Beispiel", 101)}));
            QVERIFY2(a.fehler.isEmpty(), qPrintable(a.fehler));
            QCOMPARE(verbandDesTurniers(x), Verband::DTV);
            QCOMPARE(x.wdsfNummer, std::string("65310"));
            QCOMPARE(x.startgruppe, gruppe);
            QVERIFY2(a.hinweise.join(' ').contains(QStringLiteral("nach den Regeln des DTV")), qPrintable(a.hinweise.join('\n')));
            WdsfImportbericht b;
            uebernimmWdsf(v, x, w, {}, b, ger, "2027-03-01T10:00:00");
            QCOMPARE(verbandDesTurniers(x), Verband::DTV);
            QCOMPARE(x.turnierform, std::string("OT"));
            QVERIFY2(b.hinweise.join(' ').contains(QStringLiteral("nach den Regeln des DTV")), qPrintable(b.hinweise.join('\n')));
        }
    }

    // Ein Paar steht zuerst nur bei der WDSF und kommt mit der nächsten Startliste der ESV: ergänzt, nicht doppelt.
    void spaeterAuchBeiDerEsv()
    {
        const WdsfWettbewerbsdaten w = wdsfDaten({wdsfPaar(1, 21, "Muster", 100, "Beispiel", 101), wdsfPaar(3, 23, "Fremd", 300, "Gast", 301)});
        Veranstaltung v = veranstaltungAusEsv(esvDaten({}, 0));
        Turnier &t = v.turniere[0];
        QVERIFY(t.wdsfNummer.empty());
        WdsfImportbericht b;
        uebernimmWdsf(v, t, w, {}, b, ger, "2027-03-01T10:00:00");
        QCOMPARE(v.starter.size(), std::size_t(2));
        const EsvVeranstaltungsdaten e = esvDaten({esvPaar(501, "Muster", 100, "Beispiel", 101), esvPaar(502, "Probe", 200, "Test", 201)});
        for (const bool nochmal : {false, true}) {
            const EsvAbgleichbericht a = aktualisiereAusEsv(v, e);
            QVERIFY2(a.fehler.isEmpty(), qPrintable(a.fehler));
            QCOMPARE(a.neu, nochmal ? 0 : 1);
            QCOMPARE(v.starter.size(), std::size_t(3));
            QCOMPARE(t.meldungen.size(), std::size_t(3));
            QCOMPARE(v.wertungsrichter.size(), std::size_t(1));
        }
        QCOMPARE(t.wdsfNummer, std::string("65310"));
        const Starter *s = mitMin(v, "100");
        QCOMPARE(s->partner.dtvId, std::string("DE5011"));
        QCOMPARE(s->paarId, std::string("501"));
        QCOMPARE(s->wdsfKennung, std::string("rls-1"));
        QCOMPARE(s->verein.name, std::string("TSC Beispiel"));
        QCOMPARE(meldungVon(t, s->id)->startnummer, 21);
        QVERIFY(meldungVon(t, mitMin(v, "300")->id)); // nur bei der WDSF: bleibt
        WdsfImportbericht b2;
        uebernimmWdsf(v, t, w, {}, b2, ger, "2027-03-01T10:00:00");
        QCOMPARE(b2.paare + b2.meldungen + b2.wertungsrichterNeu, 0);

        QTemporaryDir ordner;
        const QString pfad = ordner.filePath(QStringLiteral("v.json"));
        QString fehler;
        QVERIFY2(speichere(v, pfad, &fehler), qPrintable(fehler));
        Veranstaltung gelesen;
        QVERIFY(lade(pfad, gelesen, &fehler));
        QCOMPARE(mitMin(gelesen, "100")->wdsfKennung, std::string("rls-1"));
        QCOMPARE(mitMin(gelesen, "100")->paarId, std::string("501"));
    }

    // Startsperre der ESV: Die Startliste der WDSF bringt das Paar nicht wieder herein.
    void startsperre()
    {
        const WdsfWettbewerbsdaten w = wdsfDaten({wdsfPaar(1, 21, "Muster", 100, "Beispiel", 101), wdsfPaar(2, 22, "Probe", 200, "Test", 201)});
        const EsvVeranstaltungsdaten e = esvDaten({esvPaar(501, "Muster", 100, "Beispiel", 101, true), esvPaar(502, "Probe", 200, "Test", 201)});
        Veranstaltung v = veranstaltungAusEsv(e), u = veranstaltungAusEsv(esvDaten({})); // u: Sperre erst nach dem Abruf der WDSF
        WdsfImportbericht vorher;
        uebernimmWdsf(u, u.turniere[0], w, {}, vorher, ger, "2027-03-01T10:00:00");
        QCOMPARE(v.turniere[0].esvGesperrt.size(), std::size_t(1));
        const EsvAbgleichbericht a = aktualisiereAusEsv(u, e);
        QCOMPARE(a.gesperrt, 1);
        for (Veranstaltung *x : {&v, &u}) {
            QTemporaryDir ordner;
            const QString pfad = ordner.filePath(QStringLiteral("v.json"));
            QVERIFY(speichere(*x, pfad, nullptr));
            Veranstaltung g; // die Sperre steht in der Datei
            QVERIFY(lade(pfad, g, nullptr));
            WdsfImportbericht b;
            uebernimmWdsf(g, g.turniere[0], w, {}, b, ger, "2027-03-01T10:00:00");
            QCOMPARE(g.turniere[0].meldungen.size(), std::size_t(1));
            QVERIFY2(b.hinweise.join(' ').contains(QStringLiteral("Startsperre")), qPrintable(b.hinweise.join('\n')));
        }
        // Sperre aufgehoben
        QVERIFY(aktualisiereAusEsv(v, esvDaten({esvPaar(501, "Muster", 100, "Beispiel", 101), esvPaar(502, "Probe", 200, "Test", 201)})).fehler.isEmpty());
        QVERIFY(v.turniere[0].esvGesperrt.empty());
        QCOMPARE(v.turniere[0].meldungen.size(), std::size_t(2));
    }

    // Teams haben keine gemeinsame Kennung; sie werden an den MIN ihrer Mitglieder erkannt.
    void teams()
    {
        const auto team = [](int id, bool esv, const QList<int> &min) {
            Starter s;
            s.id = id;
            s.art = StarterArt::Team;
            s.ausEsv = esv;
            for (int m : min)
                s.aufstellung.push_back({Person{{}, {}, {}, std::to_string(m)}, {}, {}, false, false});
            return s;
        };
        Veranstaltung v;
        v.turniere.emplace_back();
        v.starter = {team(1, true, {1, 2, 3, 4}), team(2, true, {4, 5, 6, 7})};
        for (int id : {1, 2}) {
            Meldung m;
            m.starterId = id;
            v.turniere[0].meldungen.push_back(m);
        }
        QCOMPARE(findeGleichenStarter(v, team(0, false, {5, 6, 7, 8}), &v.turniere[0]).starterId, 2);
        QCOMPARE(findeGleichenStarter(v, team(0, false, {1, 2, 3, 4}), &v.turniere[0]).starterId, 1);
        QCOMPARE(findeGleichenStarter(v, team(0, false, {4, 8, 9, 10}), &v.turniere[0]).starterId, 0); // nur ein gemeinsamer Tänzer
        QCOMPARE(findeGleichenStarter(v, team(0, false, {}), &v.turniere[0]).starterId, 0);
    }
};

QTEST_GUILESS_MAIN(TstEsvWdsf)
#include "tst_esvwdsf.moc"
