// Anzeige der digitalen Wertung ohne Oberfläche: Zeilen der Wertungsrichter, Tanzwahl, Bogen, Hinweis.
// Die erwarteten Texte stammen aus dem Stand vor der Herauslösung aus der Seite „Digis“.
#include "digistand.h"

#include <QtTest>

using namespace tz;

namespace {

Wertungsrichter richter(int id, const char *kennung)
{
    Wertungsrichter w;
    w.id = id;
    w.kennung = kennung;
    w.name = std::string("Probe ") + kennung;
    return w;
}

// Turnier 7 mit drei Wertungsrichtern, Vorrunde mit zwei Tänzen bei „Wertungen erfassen“.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.wertungsrichter = {richter(1, "A"), richter(2, "B"), richter(3, "C")};
    Turnier t;
    t.id = 7;
    t.wertungsrichterIds = {1, 2, 3};
    t.taenze = {"Tango", "Quickstep"};
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.startnummern = {11, 12, 13};
    r.taenze = t.taenze;
    r.eingabeart = Eingabeart::Einzelkreuze;
    t.runden = {r};
    t.ablauf.runde = 0;
    t.ablauf.schritt = Ablaufschritt::Wertung;
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    v.turniere = {t};
    return v;
}

Veranstaltung absolute()
{
    Veranstaltung v = veranstaltung();
    Runde &r = v.turniere[0].runden[0];
    r.verfahren = Wertungsverfahren::Ajs;
    r.ajs.gruppen = {{1, 2, 3}, {}};
    return v;
}

QJsonObject geraet(int id, const char *kennung, QJsonObject mehr = {})
{
    mehr["id"] = id;
    mehr["kennung"] = QLatin1String(kennung);
    mehr["name"] = QStringLiteral("Probe ") + QLatin1String(kennung);
    return mehr;
}

QJsonObject freigabe(int tanz, bool passt, const QJsonArray &geraete = {})
{
    return {{"turnierId", 7}, {"runde", 0}, {"tanz", tanz}, {"passt", passt}, {"wertungsrichter", geraete}};
}

const DigiBogen *keiner(int, int) { return nullptr; }
QString ohneHindernis() { return {}; }

QStringList spalten(const Digizeile &z) { return {z.name, z.verbindung, z.kontakt, z.akku, z.taenze, z.bogenstand}; }

} // namespace

class TstDigistand : public QObject {
    Q_OBJECT
private slots:
    void zeilen()
    {
        const Veranstaltung v = veranstaltung();
        const QJsonArray da{geraet(1, "A", {{"verbunden", true}, {"angemeldet", true}, {"akku", 12}, {"sekundenSeitKontakt", 3}, {"fertig", 1}, {"taenze", 2}}),
                            geraet(2, "B", {{"angemeldet", true}, {"akku", 12}, {"laedt", true}, {"fertig", 2}, {"taenze", 2}, {"abgesendet", true}})};
        Digistand s(v, v.turniere[0], {{"freigaben", QJsonArray{freigabe(-1, true, da)}}});
        QVERIFY(s.bereit() && s.frei() && !s.absolut());
        const Digizeile a = s.zeile(1, keiner), b = s.zeile(2, keiner), c = s.zeile(3, keiner);
        QCOMPARE(spalten(a), (QStringList{"A  Probe A", "● Verbunden", "vor 3 s", "⚠ 12 % – bald leer", "1 / 2", "Offen"}));
        QCOMPARE(spalten(b), (QStringList{"B  Probe B", "● Getrennt", "vor 0 s", "12 %, lädt", "2 / 2", "Offen"}));
        QCOMPARE(spalten(c), (QStringList{"C  Probe C", "Nicht angemeldet", "–", "–", "0 / 0", "Offen"}));
        QVERIFY(a.verbindungston == Digiton::Gut && a.akkuton == Digiton::Schlecht);
        QVERIFY(b.verbindungston == Digiton::Schlecht && b.akkuton == Digiton::Neutral && b.abgesendet && !a.abgesendet);
        QVERIFY(c.verbindungston == Digiton::Neutral && c.akkuton == Digiton::Neutral);
    }

    void ohneFreigabeGiltDerAllgemeineStand()
    {
        const Veranstaltung v = veranstaltung();
        const QJsonObject status{{"wertungsrichter", QJsonArray{geraet(9, "X", {{"verbunden", true}}), geraet(2, "B", {{"verbunden", true}, {"angemeldet", true}})}}};
        const Digistand s(v, v.turniere[0], status);
        QCOMPARE(s.vorauswahl(), 1); // der Verbundene, der hier auch wertet
        QCOMPARE(s.zeile(2, keiner).akku, QStringLiteral("unbekannt"));
        QCOMPARE(s.zeile(2, keiner).taenze, QStringLiteral("–"));
        QCOMPARE(Digistand(v, v.turniere[0], {}).vorauswahl(), 0);
    }

    void bogenstand()
    {
        Veranstaltung v = veranstaltung();
        Runde &r = v.turniere[0].runden[0];
        DigiBogen b;
        b.startnummern = r.startnummern;
        b.taenze = r.taenze;
        const auto suche = [&b](int wr, int tanz) { return wr == 1 && tanz == -1 ? &b : nullptr; };
        const auto stand = [&] { return Digistand(v, v.turniere[0], {}).zeile(1, suche); };
        QCOMPARE(stand().bogenstand, QStringLiteral("Entwurf"));
        QCOMPARE(stand().bogen, &b);
        b.abgesendet = true;
        QCOMPARE(stand().bogenstand, QStringLiteral("Offen")); // erst die Übernahme in die Runde zählt
        r.erfassteZettel = {1};
        QCOMPARE(stand().bogenstand, QStringLiteral("Erfasst"));
        QVERIFY(stand().erfasst);
        b.startnummern = {11, 12}; // Startliste inzwischen geändert: nicht mehr zeigen
        QVERIFY(!stand().bogen);
        b.startnummern = r.startnummern;
        b.taenze = {"Tango"};
        QVERIFY(!stand().bogen);
    }

    void tanzwahl()
    {
        const Veranstaltung v = absolute();
        Digistand s(v, v.turniere[0], {{"freigaben", QJsonArray{freigabe(0, false), QJsonObject{{"turnierId", 8}, {"runde", 0}, {"tanz", 1}, {"passt", true}}}}});
        QVERIFY(s.absolut());
        QCOMPARE(s.tanzeintrag(0), QStringLiteral("1. Tango – Runde geändert"));
        QCOMPARE(s.tanzeintrag(1), QStringLiteral("2. Quickstep – noch nicht freigegeben")); // Turnier 8 zählt nicht
        QCOMPARE(s.freigabeknopf(), QStringLiteral("Tanz freigeben: Tango"));
        QCOMPARE(s.tanzVorschlag(), 0);
        s.waehle(0);
        QCOMPARE(s.hinweis(true, true, 0, ohneHindernis).text, QStringLiteral("0 von 2 Tänzen freigegeben · Runde geändert – Tanz erneut freigeben"));
        Digistand alle(v, v.turniere[0], {{"freigaben", QJsonArray{freigabe(0, true), freigabe(1, true)}}});
        QCOMPARE(alle.tanzVorschlag(), 1);
        QCOMPARE(alle.freigabeknopf(), QStringLiteral("Alle Tänze freigegeben"));
        alle.waehle(1);
        const Digihinweis h = alle.hinweis(true, true, 2, ohneHindernis);
        QCOMPARE(h.text, QStringLiteral("2 von 2 Tänzen freigegeben · Quickstep: 2 von 3 Bögen erfasst"));
        QVERIFY(!h.tanzFreizugeben);
    }

    void ausgefallenerBeiAbsoluterWertung()
    {
        Veranstaltung v = absolute();
        v.turniere[0].runden[0].ajs.ausgefallen = {2};
        Digistand s(v, v.turniere[0], {{"freigaben", QJsonArray{freigabe(0, true, {geraet(1, "A", {{"angemeldet", true}, {"fehlend", 2}}), geraet(2, "B", {{"abgesendet", true}}), geraet(3, "C", {{"fertig", true}})})}}});
        s.waehle(0);
        QVERIFY(s.zeile(2, keiner).ausgefallen && !s.zeile(2, keiner).abgesendet);
        QCOMPARE(s.zeile(2, keiner).name, QStringLiteral("B  Probe B (ausgefallen)"));
        QCOMPARE(s.zeile(1, keiner).taenze, QStringLiteral("2 offen"));
        QCOMPARE(s.zeile(3, keiner).taenze, QStringLiteral("vollständig"));
        const Digihinweis h = s.hinweis(true, true, 1, ohneHindernis);
        QCOMPARE(h.text, QStringLiteral("1 von 2 Tänzen freigegeben · Tango: 1 von 2 Bögen erfasst")); // der Ausgefallene fehlt nicht
        QVERIFY(h.tanzFreizugeben);
        DigiBogen b;
        b.startnummern = {11, 12, 13};
        b.taenze = {"Tango", "Quickstep"};
        b.abgesendet = true;
        const auto suche = [&b](int, int tanz) { return tanz == 0 ? &b : nullptr; };
        QCOMPARE(s.zeile(1, suche).bogenstand, QStringLiteral("Abgesendet"));
        b.uebernommen = true;
        QCOMPARE(s.zeile(1, suche).bogenstand, QStringLiteral("Erfasst"));
    }

    void tabelleUndDruckwerte()
    {
        Veranstaltung v = veranstaltung();
        Runde &r = v.turniere[0].runden[0];
        DigiBogen b;
        b.wertungsrichterId = 1;
        b.startnummern = r.startnummern;
        b.werte = {{1, 0, 1}, {0, 1, 0}};
        const Digitabelle t = Digistand(v, v.turniere[0], {}).tabelle(b);
        QCOMPARE(t.breite, 2);
        QCOMPARE(t.spalten, (QStringList{"Tango", "Quickstep"}));
        QCOMPARE(t.paare, (QStringList{"11", "12", "13"}));
        QCOMPARE(t.zellen, (QList<QStringList>{{"×", ""}, {"", "×"}, {"×", ""}}));
        QCOMPARE(digiDruckwerte(b, 1, r), (QStringList{"", "1", ""}));

        v = absolute();
        b.werte = {{875, -1, 600}};
        b.werte2 = {{850, 700}};
        Digistand s(v, v.turniere[0], {});
        s.waehle(0);
        const Digitabelle a = s.tabelle(b);
        QCOMPARE(a.breite, 1);
        QCOMPARE(a.spalten, QStringList{"Wert"});
        QCOMPARE(a.zellen, (QList<QStringList>{{"8,75"}, {""}, {"6,00"}}));
        QCOMPARE(digiDruckwerte(b, 0, v.turniere[0].runden[0]), (QStringList{"8,75 / 8,50", " / 7,00", "6,00"}));
        v.turniere[0].runden[0].ajs.tanzarten = {AjsTanzart::Solo, AjsTanzart::Gruppe}; // Solotanz: zwei Werte je Paar
        const Digitabelle solo = s.tabelle(b);
        QCOMPARE(solo.spalten, (QStringList{"Wert 1", "Wert 2"}));
        QCOMPARE(solo.zellen, (QList<QStringList>{{"8,75", "8,50"}, {"", "7,00"}, {"6,00", ""}})); // der kürzere zweite Satz endet offen
    }

    void hinweise()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        int gefragt = 0;
        QString grund;
        const auto text = [&](bool server, bool pins, const QJsonObject &status = {}) { return Digistand(v, t, status).hinweis(server, pins, 1, [&] { ++gefragt; return grund; }).text; };
        QCOMPARE(text(false, true), QStringLiteral("Webserver nicht gestartet."));
        QCOMPARE(text(true, false), QStringLiteral("PINs nicht freigegeben. Mit der Freigabe öffnet sich die Runde auf den Digis."));
        QCOMPARE(gefragt, 0);
        QCOMPARE(text(true, true), QStringLiteral("Runde wird geöffnet … · 1 von 3 Bögen erfasst"));
        grund = QStringLiteral("Grund");
        QCOMPARE(text(true, true), QStringLiteral("Grund · 1 von 3 Bögen erfasst"));
        QCOMPARE(gefragt, 2);
        QCOMPARE(text(true, true, {{"freigaben", QJsonArray{freigabe(-1, true)}}}), QStringLiteral("Runde offen · 1 von 3 Bögen erfasst"));
        QCOMPARE(gefragt, 2);
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        QCOMPARE(text(true, true), QStringLiteral("Für Digis in der Rundenermittlung Einzelkreuze auswählen."));
        t.ablauf.schritt = Ablaufschritt::Pruefung;
        QCOMPARE(text(true, true), QStringLiteral("PINs freigegeben. Die Runde öffnet sich auf den Digis, sobald sie bei „Wertungen erfassen“ steht."));
        QCOMPARE(text(true, false), QStringLiteral("PINs nicht freigegeben."));
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        QCOMPARE(text(true, true), QStringLiteral("Turnier abgeschlossen. Keine Freigabe möglich."));
        t.ablauf.zustand = Ablaufzustand::Ausgefallen;
        QCOMPARE(text(true, true), QStringLiteral("Turnier ausgefallen. Keine Freigabe möglich."));
    }

    void ohneRunde()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[0].runden.clear();
        v.turniere[0].ablauf.runde = -1;
        const Digistand s(v, v.turniere[0], {});
        QVERIFY(!s.runde() && !s.bereit() && !s.absolut());
        QCOMPARE(s.wertungsrichter().size(), std::size_t(3));
        QCOMPARE(s.zeile(1, keiner).bogenstand, QStringLiteral("Offen"));
    }

    void bogenzeileUndUhr()
    {
        QCOMPARE(digiBogenzeile(nullptr), QStringLiteral("\nNoch keine Digi-Eingabe"));
        DigiBogen b;
        b.zeitpunkt = QDateTime(QDate(2027, 3, 6), QTime(14, 3, 22)).toMSecsSinceEpoch();
        b.wdsfPruefsumme = 42;
        b.unterschrift = {{1, 2}};
        QCOMPARE(digiBogenzeile(&b), QStringLiteral("\nEntwurf am Rechner · 14:03:22"));
        b.abgesendet = true;
        QCOMPARE(digiBogenzeile(&b), QStringLiteral("\nDigi-Abgabe · 14:03:22 · WDSF-Prüfsumme 0042 · unterschrieben"));
        QCOMPARE(digiRestzeit(std::nullopt), QString());
        QCOMPARE(digiRestzeit(64001), QStringLiteral("1:05"));
        QCOMPARE(digiRestzeit(-5), QStringLiteral("0:00"));
    }
};

QTEST_GUILESS_MAIN(TstDigistand)
#include "tst_digistand.moc"
