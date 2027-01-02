// Was die Seite „Zeitplan“ zeigt und was beim Ablegen geschieht, ohne Oberfläche: Texte, Tabelle,
// Zeitachse, Vorrat, Hinweise, Stand und Ablage. Die Seite selbst prüft der Selbsttest (Teil „zeitplan“).
#include "testregelwerk.h"
#include "planstand.h"
#include "zeitplanablage.h"
#include "zeitplanachse.h"
#include "zeitplanhinweise.h"
#include "zeitplanstand.h"
#include "zeitplantabelle.h"
#include "zeitplanvorrat.h"

#include <QTest>

using namespace tz;

namespace {

const std::string kTag = "2026-12-19";

Turnier turnier(Veranstaltung &v, int id, const std::string &klasse, int paare)
{
    Turnier t;
    t.id = id;
    t.titel = "Hgr. " + klasse + " Standard";
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hgr.";
    t.startklasse = klasse;
    t.turnierart = "Standard";
    t.taenze = {"LW", "TG", "WW", "SF", "QU"};
    t.datum = kTag;
    t.uhrzeit = "10:00";
    t.flaecheId = id;
    for (int n = 1; n <= paare; ++n) {
        Starter s;
        s.id = static_cast<int>(v.starter.size()) + 1;
        s.partner.nachname = "Probe " + std::to_string(s.id);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = n;
        t.meldungen.push_back(m);
    }
    return t;
}

int idVon(const Veranstaltung &v, int turnierId, const std::string &runde)
{
    for (const Zeitplantag &t : v.zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (p.turnierId == turnierId && p.runde == runde && p.art != Positionsart::FreierBlock)
                return p.id;
    return 0;
}

const Plannamen kNamen{[](const Turnier &t, int) { return QString::fromStdString(t.titel); },
                       [](const Starter &s) { return QString::fromStdString(s.partner.nachname); }};

// Turnier 1 auf Fläche A, Turnier 2 auf B, beide ab 10:00; Turnier 3 steht noch im Vorrat.
struct Plan {
    Veranstaltung v;
    Zeitplanrechnung rechnung;
    std::optional<Zeitplanprognose> prognose;

    Plan()
    {
        v.kennung = "zeitplananzeige";
        v.datumVon = kTag;
        v.datumBis = "2026-12-20";
        v.regelwerk.tso = "2027";
        v.flaechen = {{1, "A", "Parkett", 20, 14, "", 0}, {2, "B", "Parkett", 16, 12, "", 8}};
        v.turniere.push_back(turnier(v, 1, "A", 24));
        v.turniere.push_back(turnier(v, 2, "B", 12));
        v.turniere.push_back(turnier(v, 3, "C", 12));
        v.turniere[2].flaecheId = 1;
        for (int id : {1, 2}) {
            planeTurnierEin(v, id, kTag, id);
            zeitplantag(v.zeitplan, kTag, id).beginn = "10:00";
        }
    }
    Zeitplantexte texte(const QString &tag = QString::fromStdString(kTag))
    {
        rechnung = berechneZeitplan(v);
        return {v, rechnung, prognose ? &*prognose : nullptr, tag, kNamen};
    }
    Zeitplanposition &position(int turnierId, const std::string &runde) { return *findePosition(v.zeitplan, idVon(v, turnierId, runde)); }
};

const Planzeile *zeile(const QList<Planzeile> &l, int id)
{
    const auto it = std::find_if(l.begin(), l.end(), [&](const Planzeile &z) { return z.positionId == id; });
    return it == l.end() ? nullptr : &*it;
}

} // namespace

class TstZeitplanseite : public QObject {
    Q_OBJECT
private slots:
    void uhrzeiten_data()
    {
        QTest::addColumn<QString>("eingabe");
        QTest::addColumn<QString>("soll"); // "-" = keine Uhrzeit
        QTest::newRow("Stunde") << "9" << "09:00";
        QTest::newRow("Doppelpunkt") << "9:30" << "09:30";
        QTest::newRow("Punkt") << " 9.30 " << "09:30";
        QTest::newRow("ohne Trenner") << "0930" << "09:30";
        QTest::newRow("leer") << " " << "";
        QTest::newRow("Stunde zu groß") << "24:00" << "-";
        QTest::newRow("Minute zu groß") << "9:60" << "-";
        QTest::newRow("Text") << "früh" << "-";
    }
    void uhrzeiten()
    {
        QFETCH(QString, eingabe);
        QFETCH(QString, soll);
        QCOMPARE(leseUhrzeit(eingabe).value_or(QStringLiteral("-")), soll);
    }

    void zahlenfelder_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("gruppen");
        QTest::addColumn<bool>("freierBlock");
        QTest::addColumn<int>("zahl");
        QTest::addColumn<bool>("gueltig");
        QTest::newRow("Gruppen") << "3" << true << false << 3 << true;
        QTest::newRow("Gruppen leer") << "" << true << false << -1 << true;
        QTest::newRow("Gruppen 0") << "0" << true << false << -1 << false;
        QTest::newRow("Gruppen 99") << "99" << true << false << 99 << true;
        QTest::newRow("Gruppen 100") << "100" << true << false << -1 << false;
        QTest::newRow("Dauer 0") << "0" << false << false << 0 << true;
        QTest::newRow("Dauer 1440") << "1440" << false << false << 1440 << true;
        QTest::newRow("Dauer 1441") << "1441" << false << false << -1 << false;
        QTest::newRow("Dauer Text") << "lang" << false << false << -1 << false;
        QTest::newRow("Dauer leer") << "" << false << false << -1 << true;
        QTest::newRow("freier Block braucht eine Dauer") << "" << false << true << -1 << false;
    }
    void zahlenfelder()
    {
        QFETCH(QString, text);
        QFETCH(bool, gruppen);
        QFETCH(bool, freierBlock);
        const Zelleneingabe e = Zellenpruefung::lies(text, gruppen, freierBlock);
        QTEST(e.zahl, "zahl");
        QTEST(e.fehler.isEmpty(), "gueltig");
    }

    void texteUndFlaechen()
    {
        Plan p;
        const int vr = idVon(p.v, 1, "vorrunde");
        QCOMPARE(p.texte().flaechen(), (QList<int>{1, 2}));
        QCOMPARE(p.texte().flaechenName(2), QStringLiteral("Fläche B"));
        QCOMPARE(p.texte().flaechenName(0), QStringLiteral("Ohne Fläche"));
        QCOMPARE(p.texte().turnierName(9), QStringLiteral("Turnier 9"));
        QCOMPARE(p.texte().nennung(vr), QStringLiteral("Hgr. A Standard, Vorrunde"));
        QCOMPARE(p.texte().nennung(idVon(p.v, 1, "")), QStringLiteral("Hgr. A Standard, Siegerehrung"));
        QCOMPARE(p.texte().nennung(999), QString());
        QCOMPARE(minutenText(61), QStringLiteral("2"));
        QCOMPARE(sekundenAmTag("2026-12-20T00:30:00", QDate(2026, 12, 19)), 88200);
        // Steht etwas ohne Fläche im Plan, bekommt es eine eigene Spalte, aber nur an dem Tag.
        planeTurnierEin(p.v, 3, kTag, 0);
        QCOMPARE(p.texte().flaechen(), (QList<int>{1, 2, 0}));
        QCOMPARE(p.texte(QStringLiteral("2026-12-20")).flaechen(), (QList<int>{1, 2}));
    }

    void verspaetung()
    {
        Plan p;
        QCOMPARE(p.texte().verspaetungText(1), QString());
        p.prognose = Zeitplanprognose{{}, {{1, true, 5, 0, 0}, {2, true, -3, 0, 0}, {3, false, 9, 0, 0}, {4, true, 4, 0, 0}, {5, true, 0, 0, 0}}};
        const Zeitplantexte t = p.texte();
        QCOMPARE(t.verspaetungText(1), QStringLiteral("5 min hinter dem Plan"));
        QCOMPARE(t.verspaetungText(2), QStringLiteral("3 min vor dem Plan"));
        QCOMPARE(t.verspaetungText(3), QString());
        QCOMPARE(t.verspaetungText(5), QStringLiteral("im Plan"));
        QVERIFY(t.istVerspaetet(1));
        QVERIFY(!t.istVerspaetet(4)); // erst ab fünf Minuten
        QVERIFY(!t.istVerspaetet(3));
    }

    void tabelle()
    {
        using namespace planspalte;
        Plan p;
        const int vr = idVon(p.v, 1, "vorrunde");
        p.position(1, "vorrunde").paareJeGruppe = 6;
        p.position(2, "vorrunde").gruppen = 3;
        p.position(2, "vorrunde").paareJeGruppe = 5; // Gruppen von Hand gehen vor
        p.position(2, "vorrunde").dauer = 1500;
        const auto l = Zeitplantabelle(p.texte(), {{QString(), vr, {}, {}, Planhinweis::Weich}, {QString(), vr, {}, {}, Planhinweis::Hart}}).zeilen();
        QCOMPARE(l.first().positionId, 0);
        QCOMPARE(l.first().zellen[Punkt].text, QStringLiteral("Fläche A"));
        QCOMPARE(l.first().zellen[Beginn].text, QStringLiteral("10:00"));
        QVERIFY(l.first().zellen[Beginn].bearbeitbar && !l.first().zellen[Ende].bearbeitbar);
        const Planzeile *a = zeile(l, vr), *b = zeile(l, idVon(p.v, 2, "vorrunde"));
        QVERIFY(a && b);
        QCOMPARE(a->zellen[Punkt].text, QStringLiteral("Hgr. A Standard – Vorrunde"));
        QCOMPARE(a->zellen[Paare].text, QStringLiteral("24"));
        QCOMPARE(a->zellen[Taenze].text, QStringLiteral("5"));
        QVERIFY(a->zellen[Gruppen].bearbeitbar && a->zellen[Dauer].bearbeitbar && a->zellen[NichtVor].bearbeitbar && !a->zellen[Beginn].bearbeitbar);
        QCOMPARE(a->ernst, int(Planhinweis::Hart)); // der schwerste zählt
        QCOMPARE(a->zellen[Bemerkung].text, QStringLiteral("⚠ Verstoß, siehe Hinweise · höchstens 6 Paare je Gruppe"));
        QCOMPARE(b->zellen[Bemerkung].text, QStringLiteral("Gruppen von Hand · Dauer von Hand"));
        QCOMPARE(b->zellen[Dauer].text, QStringLiteral("25"));
        const auto kopfB = std::find_if(l.begin(), l.end(), [](const Planzeile &z) { return z.positionId == 0 && z.flaecheId == 2; });
        QCOMPARE(kopfB->zellen[Punkt].text, QStringLiteral("Fläche B (höchstens 8 Paare zugleich)"));
        QVERIFY(Zeitplantabelle(p.texte(QString()), {}).zeilen().isEmpty());
    }

    void tabelleOhneBeginnUndEntfallen()
    {
        using namespace planspalte;
        Plan p;
        zeitplantag(p.v.zeitplan, kTag, 1).beginn.clear();
        p.v.turniere[0].meldungen.resize(6); // keine Zwischenrunde mehr
        const auto l = Zeitplantabelle(p.texte(), {}).zeilen();
        QCOMPARE(l.first().zellen[Bemerkung].text, QStringLiteral("Beginn fehlt, noch keine Uhrzeiten"));
        QCOMPARE(l.first().ernst, int(Planhinweis::Weich));
        const Planzeile *z = zeile(l, idVon(p.v, 1, "zwischenrunde-1"));
        QVERIFY(z);
        QCOMPARE(z->zellen[Bemerkung].text, QStringLiteral("entfällt nach heutigem Stand"));
        QVERIFY(z->gedaempft && z->bemerkungGedaempft && !z->zellen[Gruppen].bearbeitbar && !z->zellen[Dauer].bearbeitbar);
        QCOMPARE(z->zellen[Gruppen].text, QString());
    }

    void turniertag()
    {
        using namespace planspalte;
        Plan p;
        // Ein freier Block, weil sich eine Runde erst melden lässt, wenn sie angelegt ist.
        Zeitplanposition neu;
        neu.art = Positionsart::FreierBlock;
        neu.titel = "Begrüßung";
        neu.dauer = 1200;
        neu.veroeffentlicht = kTag + "T09:45:00";
        const int vr = fuegePositionEin(p.v, neu, kTag, 1, idVon(p.v, 1, "vorrunde"));
        QVERIFY(startePosition(p.v, vr, kTag + "T10:05:00"));
        p.prognose = berechnePrognose(p.v, kTag, kTag + "T10:10:00");
        const auto l = Zeitplantabelle(p.texte(), {}).zeilen();
        const Planzeile *z = zeile(l, vr);
        QVERIFY(z && z->laeuft && !z->gedaempft);
        QCOMPARE(z->zellen[Beginn].text, QStringLiteral("10:05"));
        QVERIFY(z->zellen[Beginn].hilfe.startsWith(QStringLiteral("geplant 10:00 bis ")) && z->zellen[Beginn].hilfe.endsWith(QStringLiteral("veröffentlicht 09:45")));
        QCOMPARE(z->zellen[Bemerkung].text, QStringLiteral("▶ läuft"));
        QVERIFY(!z->zellen[Dauer].bearbeitbar && !z->zellen[NichtVor].bearbeitbar);

        const Zeitplanachse achse(p.texte(), {});
        const auto bloecke = achse.bloecke();
        const auto b = std::find_if(bloecke.begin(), bloecke.end(), [&](const Achsenblock &x) { return x.id == vr; });
        QVERIFY(b != bloecke.end() && b->lauf == Achsenblock::Lauf::Laeuft && b->fest);
        QCOMPARE(b->start, 10 * 3600 + 300);
        QCOMPARE(b->schatten, std::optional<int>(9 * 3600 + 2700));
        QCOMPARE(achse.jetzt(kTag + "T10:10:00"), std::optional<int>(36600));

        // Begonnenes bleibt, wo es ist.
        QString grund;
        QVERIFY(!Zeitplanablage(p.texte()).probe(nutzlastAus({vr}), {2, 0}, false, &grund));
        QCOMPARE(grund, QStringLiteral("Begonnene Blöcke lassen sich nicht verschieben."));
    }

    void achse()
    {
        Plan p;
        const int vr = idVon(p.v, 1, "vorrunde");
        const Zeitplanachse achse(p.texte(), {{QString(), vr, {}, {}, Planhinweis::Weich}});
        const auto spalten = achse.spalten();
        QCOMPARE(spalten.size(), 2);
        QCOMPARE(spalten[1].titel, QStringLiteral("Fläche B"));
        const auto bloecke = achse.bloecke();
        QCOMPARE(bloecke.first().id, vr);
        QCOMPARE(bloecke.first().start, 36000);
        QVERIFY(bloecke.first().warnung == Achsenblock::Warnung::Weich);
        QCOMPARE(bloecke.first().titel, QStringLiteral("Hgr. A Standard"));
        QCOMPARE(bloecke.first().zeile, QStringLiteral("Vorrunde"));
        const auto b = std::find_if(bloecke.begin(), bloecke.end(), [&](const Achsenblock &x) { return x.id == idVon(p.v, 2, "vorrunde"); });
        QVERIFY(b != bloecke.end() && b->spalte == 1 && b->farbe != bloecke.first().farbe && b->warnung == Achsenblock::Warnung::Keine);
    }

    void vorrat()
    {
        Plan p;
        {
            const Zeitplanvorrat l(p.texte());
            QCOMPARE(l.offen(), 1);
            QCOMPARE(l.ganze(), 1);
            QCOMPARE(l.eintraege().first().nutzlast, QByteArray("t:3"));
            QVERIFY(l.eintraege().first().text.startsWith(QStringLiteral("Hgr. C Standard (")) && !l.eintraege().first().offen);
            const auto &frei = l.eintraege().last();
            QVERIFY(frei.nutzlast.isEmpty() && !frei.kinder.isEmpty() && frei.kinder.first().nutzlast.startsWith("b:"));
        }
        // Nur eine Runde fehlt: das Turnier selbst lässt sich nicht ziehen, die Runde schon.
        std::erase_if(zeitplantag(p.v.zeitplan, kTag, 2).positionen, [&](const Zeitplanposition &x) { return x.id == idVon(p.v, 2, "endrunde"); });
        {
            const Zeitplanvorrat l(p.texte());
            QCOMPARE(l.offen(), 2);
            QCOMPARE(l.ganze(), 1);
            const Vorratseintrag &e = l.eintraege().first();
            QVERIFY(e.text.endsWith(QStringLiteral(" – teilweise")) && e.nutzlast.isEmpty() && e.offen);
            QCOMPARE(e.kinder.size(), 1);
            QCOMPARE(e.kinder.first().nutzlast, QByteArray("r:2:endrunde"));
        }
        p.v.turniere[2].ablauf.zustand = Ablaufzustand::Ausgefallen;
        const Zeitplanvorrat ohne(p.texte());
        QCOMPARE(ohne.offen(), 1);
        for (const Vorratseintrag &e : ohne.eintraege())
            QVERIFY(!e.text.startsWith(QStringLiteral("Hgr. C"))); // ausgefallen: nichts einzuplanen
    }

    void hinweise()
    {
        Plan p;
        // Gemeinsame Paare auf zwei Flächen zur selben Zeit: ein Eintrag, Kennzeichen an beiden Blöcken.
        for (size_t i = 0; i < 12; ++i)
            p.v.turniere[1].meldungen[i].starterId = p.v.turniere[0].meldungen[i].starterId;
        const Zeitplanhinweise h(p.texte(), pruefePlanregeln(p.v));
        const int a = idVon(p.v, 1, "vorrunde"), b = idVon(p.v, 2, "vorrunde");
        int mitText = 0;
        QSet<int> gekennzeichnet;
        for (qsizetype i = 0; i < h.liste().size(); ++i) {
            const Planhinweis &x = h.liste()[i];
            QCOMPARE(!x.text.isEmpty(), i < h.zeilen()); // erst die Zeilen der Liste, dahinter nur Kennzeichen
            if (x.text.contains(QStringLiteral("laufen gleichzeitig, beide brauchen: Probe 1, ")) && x.text.contains(QStringLiteral("Vorrunde und Hgr. B Standard, Vorrunde")))
                ++mitText;
            if (x.art > Planhinweis::Vorschlag)
                gekennzeichnet << x.positionId;
        }
        QCOMPARE(mitText, 1);
        QVERIFY(gekennzeichnet.contains(a) && gekennzeichnet.contains(b));
        QVERIFY(h.ernst() >= Planhinweis::Weich);
    }

    void vorschlagSetztRundeWiederEin()
    {
        Plan p;
        const int weg = idVon(p.v, 2, "endrunde");
        std::erase_if(zeitplantag(p.v.zeitplan, kTag, 2).positionen, [&](const Zeitplanposition &x) { return x.id == weg; });
        const Zeitplanhinweise h(p.texte(), pruefePlanregeln(p.v));
        const auto it = std::find_if(h.liste().begin(), h.liste().end(), [](const Planhinweis &x) { return x.text.contains(QStringLiteral("im Plan fehlt sie")); });
        QVERIFY(it != h.liste().end() && it->vorschlag);
        QCOMPARE(it->knopf, QStringLiteral("In den Plan einfügen"));
        const auto vorschlag = it->vorschlag;
        QVERIFY(vorschlag(p.v)); // wirkt auf die übergebene Veranstaltung, nicht auf eine gemerkte
        QVERIFY(idVon(p.v, 2, "endrunde") != 0);
    }

    void andererSaalAlsInDenTurnierdaten()
    {
        Plan p;
        p.v.turniere[1].flaecheId = 1;
        const Zeitplanhinweise h(p.texte(), pruefePlanregeln(p.v));
        const auto it = std::find_if(h.liste().begin(), h.liste().end(),
                                     [](const Planhinweis &x) { return x.text.startsWith(QStringLiteral("Hgr. B Standard: In den Turnierdaten steht noch Fläche A.")); });
        QVERIFY(it != h.liste().end());
        QCOMPARE(Zeitplanhinweise::zeile(*it).left(9), QStringLiteral("Hinweis: "));
    }

    void stand()
    {
        Plan p;
        QCOMPARE(Zeitplanstand(p.texte()).stand(false, {}).text, QStringLiteral("Entwurf"));
        QVERIFY(!Zeitplanstand(p.texte()).leer());
        veroeffentlicheZeitplan(p.v, "2026-12-18T20:00:00");
        QVERIFY(Zeitplanstand(p.texte()).stand(false, {}).ton == Planton::Erfolg);
        zeitplantag(p.v.zeitplan, kTag, 1).beginn = "11:00";
        const Standtext s = Zeitplanstand(p.texte()).stand(false, {});
        QVERIFY2(s.text.startsWith(QStringLiteral("Geändert seit der Veröffentlichung am 18.12.2026, 20:00")) && s.ton == Planton::Wartet, qPrintable(s.text));
        p.v.zeitplan = {};
        QVERIFY(Zeitplanstand(p.texte()).leer());
    }

    void regelliste()
    {
        Plan p;
        // Zweimal dieselbe Runde zu früh: Endrunde vor der Zwischenrunde wird zum Verstoß.
        auto &l = zeitplantag(p.v.zeitplan, kTag, 2).positionen;
        const int endrunde = idVon(p.v, 2, "endrunde");
        std::rotate(l.begin(), std::find_if(l.begin(), l.end(), [&](const Zeitplanposition &x) { return x.id == endrunde; }), l.end());
        const auto pruefung = pruefePlanregeln(p.v);
        const auto zeilen = Zeitplanstand(p.texte()).regelzeilen(pruefung);
        QCOMPARE(size_t(zeilen.size()), pruefung.size());
        int verstoesse = 0;
        for (const Regelzeile &z : zeilen)
            for (const auto &b : z.befunde)
                verstoesse += b.verstoss;
        QCOMPARE(verstoesse, zaehleBefunde(pruefung).verstoesse);
        QVERIFY(verstoesse > 0);
        QVERIFY(Zeitplanstand(p.texte()).regelknopf(pruefung).ton == Planton::Fehler);
    }

    void nutzlast()
    {
        QCOMPARE(idsAusNutzlast("p:3,4"), (QList<int>{3, 4}));
        QCOMPARE(idsAusNutzlast("t:3"), QList<int>());
        QCOMPARE(nutzlastAus({3, 4}), QByteArray("p:3,4"));
    }

    void ablegen()
    {
        Plan p;
        const int vr = idVon(p.v, 2, "vorrunde"), vorher = naechstePositionId(p.v.zeitplan);
        const Zeitplanablage a(p.texte());
        QString grund;
        QVERIFY(a.probe("b:15:Pause", {2, vr}, false, &grund));
        const auto mitBlock = a.probe("b:15:Umbau: Bühne", {2, 0}, false, &grund);
        QVERIFY(mitBlock);
        const Zeitplanposition *b = findePosition(mitBlock->zeitplan, vorher);
        QVERIFY(b && b->titel == "Umbau: Bühne" && b->dauer == 900 && !b->startetVonSelbst); // nur die Pause läuft von selbst
        QCOMPARE(naechstePositionId(p.v.zeitplan), vorher);                                   // gerechnet auf einer Kopie
        QVERIFY(a.probe("t:3", {1, 0}, false, &grund));
        QVERIFY(!a.probe("t:1", {1, 0}, false, &grund));
        QCOMPARE(grund, QStringLiteral("Das Turnier ist schon eingeplant oder hat keine Runden."));
        QVERIFY(!a.probe("r:1:endrunde", {1, 0}, false, &grund));
        QCOMPARE(grund, QStringLiteral("Die Runde ist schon eingeplant."));
        QVERIFY(!a.probe("x:1", {1, 0}, false, &grund));
        QCOMPARE(grund, QStringLiteral("Unbekannter Inhalt."));
        QVERIFY(!Zeitplanablage(p.texte(QString())).probe("t:3", {1, 0}, false, &grund));
        QCOMPARE(grund, QStringLiteral("Kein Tag gewählt."));
    }

    void endrundeVorDieVorrunde()
    {
        Plan p;
        const int vr = idVon(p.v, 1, "vorrunde"), er = idVon(p.v, 1, "endrunde");
        const QString grund = Zeitplanablage(p.texte()).hindernis(nutzlastAus({er}), {1, vr});
        QVERIFY2(grund.startsWith(QStringLiteral("Hgr. A Standard: Die ")) && grund.endsWith(QStringLiteral(" zu Ende ist.")), qPrintable(grund));
    }

    void ganzesTurnierOderAuswahl()
    {
        Plan p;
        const Zeitplantexte t = p.texte();
        const Zeitplanablage a(t);
        const int vr = idVon(p.v, 1, "vorrunde");
        QCOMPARE(a.teilweiseGewaehlt({vr}, 1), 0); // bleibt auf der Fläche
        QCOMPARE(a.teilweiseGewaehlt({vr}, 2), 1);
        QCOMPARE(a.teilweiseGewaehlt({vr, idVon(p.v, 2, "vorrunde")}, 2), 0); // mehrere Turniere: es gilt die Auswahl
        QList<int> alle;
        for (const Zeitplanposition &x : t.plan(1)->positionen)
            alle << x.id;
        QCOMPARE(a.teilweiseGewaehlt(alle, 2), 0);
        QString grund;
        const auto neu = a.probe(nutzlastAus({vr}), {2, 0}, true, &grund);
        QVERIFY2(neu, qPrintable(grund));
        for (const Zeitplantag &tag : neu->zeitplan.tage)
            for (const Zeitplanposition &x : tag.positionen)
                QVERIFY(x.turnierId != 1 || tag.flaecheId == 2);
    }

    void saalmonitorZiehtMitUm()
    {
        Plan p;
        QString grund;
        const Zeitplanablage a(p.texte());
        const auto neu = a.probe(nutzlastAus({idVon(p.v, 1, "vorrunde")}), {2, 0}, true, &grund);
        QVERIFY(neu);
        const Saalwechsel w = a.saalwechsel(neu->zeitplan, {});
        QCOMPARE(w.umzug, (std::map<int, int>{{1, 2}}));
        QCOMPARE(w.namen, QStringList{QStringLiteral("Hgr. A Standard")});
        QVERIFY(w.gesperrt.isEmpty());
        const Saalwechsel gesperrt = a.saalwechsel(neu->zeitplan, [](int) { return QStringLiteral("Saal 2"); });
        QVERIFY(gesperrt.umzug.empty() && gesperrt.gesperrt.contains(QStringLiteral("Saal 2")));
        QVERIFY(a.saalwechsel(p.v.zeitplan, {}).umzug.empty()); // nichts gewechselt
    }

    void schritte()
    {
        Plan p;
        const Zeitplantexte t = p.texte();
        const Zeitplanablage a(t);
        const auto &l = t.plan(1)->positionen;
        QVERIFY(l.size() >= 3);
        QVERIFY(!a.verschoben({l[0].id}, -1));
        QVERIFY(!a.verschoben({l.back().id}, 1));
        QVERIFY(!a.verschoben({}, 1));
        const auto ab = a.verschoben({l[0].id}, 1);
        QVERIFY(ab);
        QCOMPARE(ab->wo.flaecheId, 1);
        QCOMPARE(ab->wo.vorId, l[2].id);
        QCOMPARE(a.verschoben({l[1].id}, -1)->wo.vorId, l[0].id);
        QCOMPARE(a.verschoben({l[l.size() - 2].id}, 1)->wo.vorId, 0); // ans Ende

        QVERIFY(!a.aufNachbarflaeche({l[0].id}, -1));
        const auto rechts = a.aufNachbarflaeche({l[0].id}, 1);
        QVERIFY(rechts);
        QCOMPARE(rechts->wo.flaecheId, 2);
        QCOMPARE(rechts->wo.vorId, idVon(p.v, 2, "vorrunde")); // gleiche Uhrzeit

        QCOMPARE(a.hinter({}).flaecheId, 1);
        QCOMPARE(a.hinter({}).vorId, 0);
        QCOMPARE(a.hinter({l[0].id}).vorId, l[1].id);
        QCOMPARE(a.hinter({l.back().id}).vorId, 0);
    }

    // Beim Widerrufen darf nichts zurückkommen, dessen Turnier oder Fläche inzwischen gelöscht ist.
    void verwaistes()
    {
        Plan p;
        p.v.turniere.erase(p.v.turniere.begin());
        p.v.flaechen.pop_back();
        entferneVerwaistes(p.v);
        QCOMPARE(idVon(p.v, 1, "vorrunde"), 0);
        QVERIFY(std::none_of(p.v.zeitplan.tage.begin(), p.v.zeitplan.tage.end(), [](const Zeitplantag &t) { return t.flaecheId == 2; }));
    }

    void tageDesPlans()
    {
        Plan p;
        const auto tage = [&] {
            QStringList l;
            for (const QDate &d : plantage(p.v))
                l << d.toString(Qt::ISODate);
            return l.join(u' ');
        };
        QCOMPARE(tage(), QStringLiteral("2026-12-19 2026-12-20"));
        p.v.turniere[2].datum = "2026-12-22"; // außerhalb der Veranstaltung
        QCOMPARE(tage(), QStringLiteral("2026-12-19 2026-12-20 2026-12-22"));
        zeitplantag(p.v.zeitplan, "2026-12-24", 1); // ohne Positionen zählt ein Tag nicht
        QCOMPARE(tage(), QStringLiteral("2026-12-19 2026-12-20 2026-12-22"));
        p.v.datumBis = "2027-12-31"; // Tippfehler im Jahr: höchstens 31 Tage
        QCOMPARE(plantage(p.v).size(), 31);
        p.v.datumBis.clear();
        QCOMPARE(tage(), QStringLiteral("2026-12-19 2026-12-22"));
    }

    void turnierVorEinenBlock()
    {
        Plan p;
        const int vor = idVon(p.v, 1, "vorrunde");
        const auto neu = planeTurnierVor(p.v, 3, kTag, {1, vor});
        QVERIFY(neu && !neu->isEmpty());
        const auto &l = zeitplantag(p.v.zeitplan, kTag, 1).positionen;
        QCOMPARE(l.front().id, neu->front());
        QCOMPARE(l[static_cast<size_t>(neu->size())].id, vor);

        // Geht die Stelle nicht, bleibt der Plan unverändert.
        Plan q;
        const Zeitplan alt = q.v.zeitplan;
        QVERIFY(!planeTurnierVor(q.v, 3, kTag, {1, 99999}));
        QVERIFY(q.v.zeitplan == alt);
    }

    void alleTurniereNachUhrzeit()
    {
        Plan p;
        p.v.zeitplan = {};
        for (Turnier &t : p.v.turniere)
            t.flaecheId = 1;
        p.v.turniere[0].uhrzeit.clear(); // ohne Uhrzeit: zuletzt
        p.v.turniere[1].uhrzeit = "11:00";
        p.v.turniere[2].uhrzeit = "09:00";
        QCOMPARE(planeAlleTurniereEin(p.v), 3);
        std::vector<int> folge;
        for (const Zeitplanposition &x : zeitplantag(p.v.zeitplan, kTag, 1).positionen)
            if (x.turnierId != 0 && (folge.empty() || folge.back() != x.turnierId))
                folge.push_back(x.turnierId);
        QCOMPARE(folge, (std::vector<int>{3, 2, 1}));

        Plan ohne;
        ohne.v.zeitplan = {};
        ohne.v.turniere[0].datum.clear();
        ohne.v.turniere[1].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(planeAlleTurniereEin(ohne.v), 1);
    }

    // Gruppen und Paare je Gruppe gelten für die ganze Runde, die Dauer nur für den einen Tanz.
    void gruppenGeltenFuerAlleTaenze()
    {
        Plan p;
        QVERIFY(teileJeTanz(p.v, idVon(p.v, 1, "vorrunde")));
        Zeitplanposition neu = p.position(1, "vorrunde");
        QVERIFY(neu.art == Positionsart::Tanz);
        neu.gruppen = 4;
        neu.paareJeGruppe = 5;
        neu.dauer = 777;
        QVERIFY(ersetzePosition(p.v.zeitplan, neu));
        int taenze = 0, mitDauer = 0;
        for (const Zeitplantag &t : p.v.zeitplan.tage)
            for (const Zeitplanposition &x : t.positionen) {
                const bool gleicheRunde = x.turnierId == 1 && x.runde == "vorrunde" && x.art == Positionsart::Tanz;
                taenze += gleicheRunde;
                mitDauer += x.dauer == 777;
                QCOMPARE(x.gruppen == 4 && x.paareJeGruppe == 5, gleicheRunde);
            }
        QCOMPARE(taenze, 5);
        QCOMPARE(mitDauer, 1);
        neu.id = 99999;
        QVERIFY(!ersetzePosition(p.v.zeitplan, neu));
    }

    // Was der Verlauf vergleicht: Plan, Zeitvorgaben, Flächen und Ist-Zeiten, sonst nichts.
    void standFuerDenVerlauf()
    {
        Plan p;
        const Planstand vorher = planstandVon(p.v);
        p.v.turniere[0].titel = "anders";
        QVERIFY(planstandVon(p.v) == vorher);
        p.v.turniere[0].flaecheId = 2;
        QVERIFY(planstandVon(p.v) != vorher);
        p.v.turniere[0].flaecheId = 1;
        QVERIFY(planstandVon(p.v) == vorher);
        p.v.turniere[0].siegerehrungIst.start = "2026-12-19T12:00:00";
        QVERIFY(planstandVon(p.v) != vorher);
    }
};

QTEST_GUILESS_MAIN(TstZeitplanseite)
#include "tst_zeitplanseite.moc"
