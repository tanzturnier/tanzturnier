// Was der Check-in zeigt und bucht, ohne Oberfläche: Entwurf je Paar (Paarcheckin), Texte und Trefferliste.
// Nur erfundene Namen.
#include "testregelwerk.h"

#include "checkintexte.h"
#include "namenstext.h"
#include "paarcheckin.h"

#include "kern/stammdaten.h"
#include "kern/startnummern.h"

#include <QTest>

using namespace tz;

namespace {

const std::string kUm = "2027-03-06T09:42:00";

Starter paar(int id, const std::string &name)
{
    Starter s;
    s.id = id;
    s.partner.vorname = "Herr";
    s.partner.nachname = name;
    s.partnerin.vorname = "Frau";
    s.partnerin.nachname = name;
    s.verein.name = "TC Muster";
    return s;
}

// Zwei Tage, vier Turniere: 1 und 2 am Samstag, 3 am Sonntag, 4 (WDSF) am Sonntag. Paar 1 ist zu 1 und 3 gemeldet, Paar 2 zu 1.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.kennung = "checkinseiten";
    v.datumVon = "2027-03-06";
    v.datumBis = "2027-03-07";
    v.regelwerk.tso = "2027";
    v.starter = {paar(1, "Eins"), paar(2, "Zwei"), paar(3, "Drei")};
    for (int i = 1; i <= 4; ++i) {
        Turnier t;
        t.id = i * 10;
        t.titel = "Turnier " + std::to_string(i);
        t.wettbewerbsart = "Einzel";
        t.turnierform = i == 4 ? "WDSF Open" : "OT";
        t.startgruppe = "Hgr.";
        t.startklasse = "A";
        t.turnierart = i == 2 ? "Latein" : "Standard";
        t.datum = i <= 2 ? "2027-03-06" : "2027-03-07";
        v.turniere.push_back(t);
    }
    v.turniere[0].uhrzeit = "10:00";
    melde(v, v.turniere[0], 1);
    melde(v, v.turniere[2], 1);
    melde(v, v.turniere[0], 2);
    return v;
}

Meldung &meldung(Veranstaltung &v, int turnier, int starter)
{
    for (Meldung &m : v.turniere[static_cast<size_t>(turnier)].meldungen)
        if (m.starterId == starter)
            return m;
    qFatal("keine Meldung");
}

int zeile(const Paarcheckin &p, int turnier)
{
    for (int z = 0; z < static_cast<int>(p.zeilen().size()); ++z)
        if (p.zeilen()[static_cast<size_t>(z)].turnier == turnier)
            return z;
    return -1;
}

const Checkinzeile &zu(const Paarcheckin &p, int turnier) { return p.zeilen().at(static_cast<size_t>(zeile(p, turnier))); }

Startbuchsektion sektion(const std::string &art, Startbuchhinweis h)
{
    Startbuchsektion s;
    s.turnierart = art;
    s.gemeldeteKlasse = "D";
    s.hinweis = h;
    return s;
}

} // namespace

class TstCheckinseiten : public QObject {
    Q_OBJECT
private slots:
    // --- Texte
    void zustaende()
    {
        QCOMPARE(zustandText(Anwesenheit::Offen), QStringLiteral("offen"));
        QCOMPARE(zustandText(Anwesenheit::FehltUnentschuldigt), QStringLiteral("fehlt unentschuldigt"));
        QCOMPARE(seitText(kUm), QStringLiteral("anwesend 09:42"));
        QCOMPARE(seitText({}), QString());
        QCOMPARE(wrZustandText(WrAnwesenheit::Anwesend, {}), QStringLiteral("anwesend"));
        QCOMPARE(wrZustandText(WrAnwesenheit::Anwesend, kUm), QStringLiteral("anwesend 09:42"));
        QCOMPARE(wrZustandText(WrAnwesenheit::Abgemeldet, kUm), QStringLiteral("abgemeldet"));
        QCOMPARE(isoDatumText("2027-03-06"), QStringLiteral("06.03.2027"));
        QCOMPARE(fehlenText(1), QStringLiteral("1 fehlt"));
        QCOMPARE(fehlenText(3), QStringLiteral("3 fehlen"));
    }

    void nummernOhneDoppel()
    {
        Starter s = paar(1, "Eins");
        s.partner.dtvId = "DE1";
        s.partnerin.dtvId = "DE2";
        s.paarId = "DE1";
        QCOMPARE(verbandsnummern(s), QStringLiteral("DE1, DE2"));
    }

    void tagNurBeiMehrerenTagen()
    {
        Veranstaltung v = veranstaltung();
        const QString mit = titelMitTermin(v, 0);
        QVERIFY2(mit.contains(tagFilterText("2027-03-06")) && mit.endsWith(QStringLiteral(", 10:00")), qPrintable(mit));
        v.turniere.resize(2);
        QVERIFY(!titelMitTermin(v, 0).contains(tagFilterText("2027-03-06")));
    }

    void startbuchzeile()
    {
        Startbuchsektion s = sektion("Standard", Startbuchhinweis::Keiner);
        s.stand.startklasse = "C";
        s.stand.punkte = 12;
        QCOMPARE(Startbuchtext::zeile(s), (QStringList{"Standard", "D", "–", "–", "–", "nicht bekannt"}));
        s.daten = true;
        s.grenzePunkte = 100;
        s.grenzeBisPlatz = 3;
        QCOMPARE(Startbuchtext::zeile(s), (QStringList{"Standard", "D", "C", "12", "–", "100 Punkte, – Platzierungen (Platz 1–3)"}));
    }

    void startbuchhinweiseNachDringlichkeit()
    {
        Startbuchpruefung p;
        QCOMPARE(Startbuchtext(p).hinweise(), QString());
        p.sektionen = {sektion("Standard", Startbuchhinweis::KlasseWeichtAb), sektion("Latein", Startbuchhinweis::KeineDaten)};
        const QStringList l = Startbuchtext(p).hinweise().split(u'\n');
        QCOMPARE(l.size(), 2);
        QVERIFY2(l[0].startsWith(QStringLiteral("Latein: ")) && l[0].endsWith(QStringLiteral("die Turnierleitung fragen.")), qPrintable(l[0]));
        QVERIFY2(l[1].startsWith(QStringLiteral("Standard: ")) && !l[1].contains(QStringLiteral("fragen")), qPrintable(l[1]));
    }

    void startbuchquellen()
    {
        Startbuchpruefung p;
        p.sektionen = {sektion("Standard", Startbuchhinweis::Keiner), sektion("Latein", Startbuchhinweis::Keiner)};
        p.sektionen[0].daten = true;
        p.sektionen[0].stand.stand = "2027-01-02";
        p.sektionen[1].grenzeQuelle = "Tabelle";
        QCOMPARE(Startbuchtext(p).quellen(),
                 QStringLiteral("Standard: Buchdaten aus unbekannter Quelle, Stand 02.01.2027\nLatein: Grenze nach Tabelle"));
    }

    // --- Trefferliste
    void alleImBereich()
    {
        const Veranstaltung v = veranstaltung();
        const Checkinliste alle(v, {}, QStringLiteral("  "), false, false);
        QCOMPARE(alle.zeilen().size(), size_t(2)); // Paar 3 ist nirgends gemeldet
        QVERIFY(alle.artUndTagNoetig());           // zwei Tage
        QVERIFY(!alle.mehrereArten());
        QVERIFY(!alle.mitNummern());
        QVERIFY(!alle.zeilen()[0].startgeld);
        const Checkinliste sonntag(v, {"2027-03-07", -1}, {}, false, true);
        QCOMPARE(sonntag.zeilen().size(), size_t(1));
        QCOMPARE(sonntag.zeilen()[0].id, 1);
        QVERIFY(!sonntag.artUndTagNoetig());
        QCOMPARE(sonntag.zeilen()[0].startgeld.value_or(QString()), QStringLiteral("–"));
    }

    void mehrereArten()
    {
        Veranstaltung v = veranstaltung();
        v.starter[1].art = StarterArt::Einzel;
        const Checkinliste l(v, {"2027-03-06", -1}, {}, false, false);
        QVERIFY(l.mehrereArten() && l.artUndTagNoetig());
    }

    void nurOffeneBlendetErledigteAus()
    {
        Veranstaltung v = veranstaltung();
        meldung(v, 0, 2).anwesenheit = Anwesenheit::Anwesend;
        const Checkinliste l(v, {}, {}, true, false);
        QCOMPARE(l.zeilen().size(), size_t(1));
        QCOMPARE(l.ausgeblendet(), size_t(1));
        QVERIFY2(l.leerhinweis().contains(QStringLiteral("(1)")), qPrintable(l.leerhinweis()));
        QVERIFY(Checkinliste(v, {}, QStringLiteral("gibtesnicht"), false, false).leerhinweis().startsWith(QStringLiteral("Nichts gefunden")));
        // teilweise eingecheckt bleibt offen
        meldung(v, 0, 1).anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(Checkinliste(v, {}, {}, true, false).zeilen().size(), size_t(1));
    }

    // Ein gescannter Code öffnet immer, auch wenn das Paar schon da ist.
    void codeTrotzNurOffene()
    {
        Veranstaltung v = veranstaltung();
        meldung(v, 0, 2).anwesenheit = Anwesenheit::Anwesend;
        const QString code = QString::fromStdString(checkincodeStarter(v, 2));
        const Checkinliste l(v, {}, code, true, false);
        QCOMPARE(l.zeilen().size(), size_t(1));
        QCOMPARE(l.zeilen()[0].id, 2);
    }

    void standInDerListe()
    {
        Veranstaltung v = veranstaltung();
        const auto stand = [&v] {
            const Checkinliste l(v, {}, {}, false, false);
            for (const Trefferzeile &z : l.zeilen())
                if (z.id == 1)
                    return z.spalten[4];
            return QString();
        };
        QCOMPARE(stand(), QStringLiteral("offen"));
        meldung(v, 0, 1).anwesenheit = Anwesenheit::Anwesend;
        meldung(v, 0, 1).eingechecktUm = "2027-03-06T10:15:00";
        QCOMPARE(stand(), QStringLiteral("1 von 2 anwesend"));
        meldung(v, 2, 1).anwesenheit = Anwesenheit::Anwesend;
        meldung(v, 2, 1).eingechecktUm = kUm;
        QCOMPARE(stand(), QStringLiteral("anwesend 09:42")); // die früheste
    }

    void aehnlicherName()
    {
        const Veranstaltung v = veranstaltung();
        QVERIFY(!Checkinliste(v, {}, QStringLiteral("Zwei"), false, false).aehnlich());
        Veranstaltung w = v;
        w.starter[1].partner.nachname = "Mustermann";
        const Checkinliste l(w, {}, QStringLiteral("Mustermenn"), false, false);
        QCOMPARE(l.zeilen().size(), size_t(1));
        QVERIFY(l.aehnlich());
        meldung(w, 0, 2).anwesenheit = Anwesenheit::Anwesend;
        QVERIFY(!Checkinliste(w, {}, QStringLiteral("Mustermenn"), true, false).aehnlich()); // ausgeblendet: nichts mehr da
    }

    // --- Entwurf je Paar
    void erstMitDemSpeichern()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {}, 1);
        QCOMPARE(p.zeilen().size(), size_t(2));
        p.setzeAnwesenheit(zeile(p, 0), Anwesenheit::Anwesend);
        QCOMPARE(p.stand(zu(p, 0)), QStringLiteral("bisher offen"));
        QCOMPARE(meldung(v, 0, 1).anwesenheit, Anwesenheit::Offen);
        QString f = QStringLiteral("alt");
        QVERIFY(p.speichere(kUm, &f));
        QCOMPARE(f, QString());
        QCOMPARE(meldung(v, 0, 1).anwesenheit, Anwesenheit::Anwesend);
        QCOMPARE(meldung(v, 2, 1).anwesenheit, Anwesenheit::Offen);
        QCOMPARE(p.stand(zu(p, 0)), QStringLiteral("anwesend 09:42"));
    }

    void entschuldigteNurMitEinstellung()
    {
        Veranstaltung v = veranstaltung();
        v.checkin.entschuldigteEinchecken = false;
        meldung(v, 0, 1).anwesenheit = Anwesenheit::FehltEntschuldigt;
        {
            const Paarcheckin p(v, {}, 1);
            QVERIFY(!p.darfSetzen(zeile(p, 0), Anwesenheit::Anwesend));
            QVERIFY(p.darfSetzen(zeile(p, 0), Anwesenheit::Offen));
            QVERIFY(p.darfSetzen(zeile(p, 2), Anwesenheit::Anwesend));
            QVERIFY(!p.darfSetzen(-1, Anwesenheit::Offen));
            QVERIFY(!p.darfSetzen(2, Anwesenheit::Offen));
            QVERIFY(p.entschuldigtGeblieben(zu(p, 0)));
            QVERIFY(!p.entschuldigtGeblieben(zu(p, 2)));
        }
        v.checkin.entschuldigteEinchecken = true;
        Paarcheckin p(v, {}, 1);
        QVERIFY(p.darfSetzen(zeile(p, 0), Anwesenheit::Anwesend));
        p.setzeAnwesenheit(zeile(p, 0), Anwesenheit::Anwesend);
        QVERIFY(!p.entschuldigtGeblieben(zu(p, 0)));
    }

    void abgeschlossenesTurnier()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[0].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        const Paarcheckin p(v, {}, 1);
        QVERIFY(!p.darfSetzen(zeile(p, 0), Anwesenheit::Offen));
        QVERIFY(p.titel(zu(p, 0)).endsWith(QStringLiteral(" – abgeschlossen")));
    }

    void nachmeldungUndRuecknahme()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {}, 1);
        p.setzeAnwesenheit(zeile(p, 0), Anwesenheit::FehltUnentschuldigt);
        QString f;
        QVERIFY2(p.meldeNach(1, Sonderstart::Keine, &f), qPrintable(f));
        p.schliesseNachmeldungAb(1, Sonderstart::Keine);
        QCOMPARE(p.zeilen().size(), size_t(3));
        QCOMPARE(zu(p, 0).anwesenheit, Anwesenheit::FehltUnentschuldigt); // der geplante Zustand bleibt
        QCOMPARE(p.stand(zu(p, 1)), QStringLiteral("nicht gespeichert"));
        QVERIFY(p.titel(zu(p, 1)).contains(QStringLiteral("(nachgemeldet)")));
        QVERIFY(!p.zuruecknehmbar(zu(p, 1), true)); // erst gespeicherte
        QCOMPARE(p.nachgemeldetZu(1), 1);
        QCOMPARE(p.nachgemeldetZu(0), -1);
        QVERIFY(!meldungVon(v.turniere[1], 1));
        p.setzeAnwesenheit(zeile(p, 1), Anwesenheit::Anwesend);
        QVERIFY2(p.speichere(kUm, &f), qPrintable(f));
        QCOMPARE(meldung(v, 1, 1).status, Meldestatus::Nachgemeldet);
        QCOMPARE(meldung(v, 1, 1).anwesenheit, Anwesenheit::Anwesend);
        QVERIFY(!p.meldeNach(1, Sonderstart::Keine, &f)); // schon gemeldet
        QVERIFY(!f.isEmpty());

        QVERIFY(p.zuruecknehmbar(zu(p, 1), false));
        p.nimmZurueck(1);
        QVERIFY(!p.zuruecknehmbar(zu(p, 1), false));
        QVERIFY(p.zuruecknehmbar(zu(p, 1), true));
        QVERIFY(p.speichere(kUm, &f));
        const Meldung *m = meldungVon(v.turniere[1], 1);
        QVERIFY(!m || m->status == Meldestatus::Abgemeldet);
        QVERIFY(!p.wirdZurueckgenommen(1));
    }

    void sonderstartDerNachmeldung()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {}, 1);
        QString f;
        QVERIFY(p.meldeNach(1, Sonderstart::Aufsteiger, &f));
        p.schliesseNachmeldungAb(1, Sonderstart::Aufsteiger);
        QVERIFY(p.titel(zu(p, 1)).contains(sonderstartZusatz(Sonderstart::Aufsteiger)));
        const Checkinbuchung b = p.buchung(kUm);
        QCOMPARE(b.eintraege.size(), size_t(1));
        QCOMPARE(b.eintraege[0].sonderstart, Sonderstart::Aufsteiger);
        QVERIFY(p.speichere(kUm, &f));
        QCOMPARE(meldung(v, 1, 1).sonderstart, Sonderstart::Aufsteiger);
    }

    // Ein anderer Check-in-Platz war schneller: nichts überschreiben.
    void inzwischenAnderswoGeaendert()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {}, 1);
        p.setzeAnwesenheit(zeile(p, 0), Anwesenheit::Anwesend);
        meldung(v, 0, 1).anwesenheit = Anwesenheit::FehltUnentschuldigt;
        QString f;
        QVERIFY(!p.speichere(kUm, &f));
        QVERIFY2(f.contains(QStringLiteral("inzwischen an einem anderen Rechner")), qPrintable(f));
        QCOMPARE(meldung(v, 0, 1).anwesenheit, Anwesenheit::FehltUnentschuldigt);
        meldung(v, 0, 1).anwesenheit = Anwesenheit::Anwesend; // dasselbe Ergebnis stört nicht
        QVERIFY(p.speichere(kUm, &f));
    }

    void turnierlisteGeaendert()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {}, 1);
        v.turniere.erase(v.turniere.begin());
        QString f;
        QVERIFY(!p.speichere(kUm, &f));
        QVERIFY2(f.startsWith(QStringLiteral("Die Turnierliste wurde geändert")), qPrintable(f));
    }

    // Bearbeitet ein anderer Rechner das Turnier: ohne Protokoll abgelehnt, mit Protokoll eingeordnet; Nachmeldungen nie.
    void turnierInBearbeitung()
    {
        Veranstaltung v = veranstaltung();
        const auto sperre = [](int id) { return id == 10 || id == 20 ? QStringLiteral("Rechner B") : QString(); };
        QString f;
        {
            Paarcheckin p(v, {}, 1);
            p.setzeSperrpruefung(sperre);
            p.setzeAnwesenheit(zeile(p, 2), Anwesenheit::Anwesend); // Turnier 3 ist frei
            QVERIFY2(p.speichere(kUm, &f), qPrintable(f));
            p.setzeAnwesenheit(zeile(p, 0), Anwesenheit::Anwesend);
            QVERIFY(!p.speichere(kUm, &f));
            QVERIFY2(f.contains(QStringLiteral("Rechner B")) && f.contains(QStringLiteral("Nichts gespeichert")), qPrintable(f));
            QCOMPARE(meldung(v, 0, 1).anwesenheit, Anwesenheit::Offen);
        }
        Paarcheckin p(v, {}, 1);
        p.setzeSperrpruefung(sperre);
        Checkinbuchung eingeordnet;
        QString antwort = QStringLiteral("keine Verbindung");
        p.setzeEinordnung([&](const Checkinbuchung &b) { eingeordnet = b; return antwort; });
        p.setzeAnwesenheit(zeile(p, 0), Anwesenheit::Anwesend);
        QVERIFY(!p.speichere(kUm, &f));
        QCOMPARE(f, antwort);
        QCOMPARE(meldung(v, 0, 1).anwesenheit, Anwesenheit::Offen);
        antwort.clear();
        QVERIFY(p.speichere(kUm, &f));
        QCOMPARE(eingeordnet.starterId, 1);
        QCOMPARE(eingeordnet.zeitpunkt, kUm);
        QVERIFY(!eingeordnet.kennung.empty());
        QCOMPARE(eingeordnet.eintraege.size(), size_t(1));
        QCOMPARE(eingeordnet.eintraege[0].turnierId, 10);
        QCOMPARE(eingeordnet.eintraege[0].neu, Anwesenheit::Anwesend);
        QVERIFY(p.meldeNach(1, Sonderstart::Keine, &f));
        p.schliesseNachmeldungAb(1, Sonderstart::Keine);
        QVERIFY(!p.speichere(kUm, &f));
        QVERIFY(f.contains(QStringLiteral("Nichts gespeichert")));
    }

    // Die Nachmeldung geht in ein Turnier außerhalb des gewählten Tages: Es steht in keiner Zeile, zählt aber mit.
    void nachmeldungAusserhalbDesBereichs()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {"2027-03-06", -1}, 2);
        p.setzeSperrpruefung([](int id) { return id == 30 ? QStringLiteral("Rechner B") : QString(); });
        QString f;
        QVERIFY(p.meldeNach(2, Sonderstart::Keine, &f));
        p.schliesseNachmeldungAb(2, Sonderstart::Keine);
        QCOMPARE(zeile(p, 2), -1);
        QVERIFY(!p.speichere(kUm, &f));
        QVERIFY2(f.contains(QStringLiteral("Rechner B")), qPrintable(f));
        QVERIFY(!meldungVon(v.turniere[2], 2));
    }

    // Nummern je Turnier: Nur das Turnier der Nachmeldung selbst bekommt die neue.
    void nummernsperreNurImSelbenNummernkreis()
    {
        Veranstaltung v = veranstaltung();
        v.startnummernModus = StartnummernModus::JeTurnier;
        Paarcheckin p(v, {}, 1);
        QString f;
        QVERIFY(p.meldeNach(3, Sonderstart::Keine, &f));
        p.setzeSperrpruefung([](int id) { return id == 10 ? QStringLiteral("Rechner B") : QString(); });
        QCOMPARE(p.nummernsperre(3), QString());
        p.setzeSperrpruefung([](int id) { return id == 40 ? QStringLiteral("Rechner B") : QString(); });
        QVERIFY(p.nummernsperre(3).contains(QStringLiteral("Rechner B")));
    }

    // WDSF-Turnier: Nummern unter 10 sind dort nicht erlaubt.
    void neueNummerImWdsfTurnier()
    {
        Veranstaltung v = veranstaltung();
        for (Turnier &t : v.turniere)
            for (Meldung &m : t.meldungen)
                if (m.starterId == 1)
                    m.startnummer = 5;
        Paarcheckin p(v, {}, 1);
        QVERIFY(p.braeuchteNeueNummer(3, Sonderstart::Keine));
        QVERIFY(!p.braeuchteNeueNummer(1, Sonderstart::Keine));
        QCOMPARE(p.zeilen().size(), size_t(2)); // nur geprüft
        QString f;
        QVERIFY(p.meldeNach(3, Sonderstart::Keine, &f));
        const int neu = p.freieNummer(3);
        QVERIFY(neu >= kWdsfStartnummerVon);
        QCOMPARE(p.nummernsperre(3), QString());
        p.setzeSperrpruefung([](int id) { return id == 40 ? QStringLiteral("Rechner B") : QString(); });
        QVERIFY(p.nummernsperre(3).contains(QStringLiteral("Rechner B")));
        p.setzeSperrpruefung({});
        p.setzeNummer(3, neu);
        p.schliesseNachmeldungAb(3, Sonderstart::Keine);
        QCOMPARE(p.freieNummer(3), 0);
        QVERIFY2(p.speichere(kUm, &f), qPrintable(f));
        QCOMPARE(meldung(v, 3, 1).startnummer, neu);
    }

    // --- Arbeitsplatz
    void buchungNenntNurAenderungen()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {}, 1);
        QVERIFY(p.buchung(kUm).eintraege.empty());
        p.setzeAnwesenheit(zeile(p, 0), Anwesenheit::Anwesend);
        const Checkinbuchung b = p.buchung(kUm);
        QCOMPARE(b.starterId, 1);
        QCOMPARE(b.eintraege.size(), size_t(1));
        QCOMPARE(b.eintraege[0].turnierId, 10);
        QCOMPARE(b.eintraege[0].vorher, Anwesenheit::Offen);
        QCOMPARE(b.eintraege[0].neu, Anwesenheit::Anwesend);
        QVERIFY(!p.sichtbar(b));
        meldung(v, 0, 1).anwesenheit = Anwesenheit::Anwesend;
        QVERIFY(p.sichtbar(b));
    }

    void buchungMitRuecknahme()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(meldeNachImCheckin(v, 1, 1) > 0);
        Paarcheckin p(v, {}, 1);
        p.nimmZurueck(1);
        const Checkinbuchung b = p.buchung(kUm);
        QCOMPARE(b.eintraege.size(), size_t(1));
        QVERIFY(b.eintraege[0].ruecknahme);
        QVERIFY(!p.sichtbar(b));
        QCOMPARE(nimmNachmeldungZurueck(v, 1, 1, kUm), std::string());
        QVERIFY(p.sichtbar(b));
    }

    // Die Turnierliste hat sich verschoben, während die Buchung unterwegs war.
    void nachDerBuchung()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {"", 2}, 1);
        p.setzeAnwesenheit(0, Anwesenheit::Anwesend);
        const Checkinbuchung b = p.buchung(kUm);
        v.turniere.erase(v.turniere.begin() + 1);
        p.nachBuchung(b);
        QCOMPARE(p.bereich().turnier, 1);
        QCOMPARE(p.zeilen().size(), size_t(1));
        QCOMPARE(p.zeilen()[0].anwesenheit, Anwesenheit::Anwesend);
    }

    void turnierNachDerBuchungWeg()
    {
        Veranstaltung v = veranstaltung();
        Paarcheckin p(v, {"", 2}, 1);
        v.turniere.erase(v.turniere.begin() + 2);
        p.nachBuchung(p.buchung(kUm));
        QVERIFY(p.zeilen().empty());
    }

    // --- Startbuch
    void startbuchVorgelegt()
    {
        Veranstaltung v = tafVeranstaltung();
        Paarcheckin p(v, {}, 1);
        QVERIFY(!p.erneuereAngaben()); // vorher keine
        QCOMPARE(p.angaben().size(), size_t(1));
        const std::string klasse = p.angaben()[0].klassen.front();
        p.trageStartbuchEin(0, klasse, 7, 2, kUm);
        QVERIFY(p.erneuereAngaben()); // dieselbe Zeile, neuer Inhalt
        QCOMPARE(p.angaben()[0].punkte, 7);
        const Checkinbuchung b = p.buchung(kUm);
        QCOMPARE(b.startbuch.size(), size_t(1));
        QCOMPARE(b.startbuchVorher.size(), size_t(1));
        QVERIFY(b.startbuchVorher[0].startklasse.empty());
        QCOMPARE(b.eintraege.size(), size_t(1)); // eine Buchung nennt immer ein Turnier
        QCOMPARE(b.eintraege[0].neu, b.eintraege[0].vorher);
        QVERIFY(!p.sichtbar(b));
        QString f;
        QVERIFY2(p.speichere(kUm, &f), qPrintable(f));
        QCOMPARE(v.starter[0].startbuch.size(), size_t(1));
        QCOMPARE(v.starter[0].startbuch[0].platzierungen, 2);
        QVERIFY(p.sichtbar(b));
        QVERIFY(p.buchung(kUm).startbuch.empty());
    }

    void startbuchInzwischenGeaendert()
    {
        Veranstaltung v = tafVeranstaltung();
        Paarcheckin p(v, {}, 1);
        p.erneuereAngaben();
        const std::string klasse = p.angaben()[0].klassen.front();
        p.trageStartbuchEin(0, klasse, 7, 2, kUm);
        Paarcheckin anderer(v, {}, 1);
        anderer.erneuereAngaben();
        anderer.trageStartbuchEin(0, klasse, 9, 0, kUm);
        QString f;
        QVERIFY(anderer.speichere(kUm, &f));
        QVERIFY(!p.speichere(kUm, &f));
        QVERIFY2(f.startsWith(QStringLiteral("Der Stand des Startbuchs")), qPrintable(f));
        QCOMPARE(v.starter[0].startbuch[0].punkte, 9);
    }

    void abgleichMitDerEsv()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[1].ausEsv = v.turniere[1].esvNachmeldung = true;
        Paarcheckin p(v, {}, 1);
        QCOMPARE(p.nachmeldeturnierEsv(), -1);
        QString f;
        QVERIFY(p.meldeNach(1, Sonderstart::Keine, &f));
        p.schliesseNachmeldungAb(1, Sonderstart::Keine);
        QCOMPARE(p.nachmeldeturnierEsv(), 1);
        QVERIFY(!p.gleicheMitEsvAb([](Starter &, const Turnier &) { return false; }));
        int turnier = 0;
        QVERIFY(p.gleicheMitEsvAb([&turnier](Starter &s, const Turnier &t) {
            s.paarId = "P1";
            turnier = t.id;
            return true;
        }));
        QCOMPARE(turnier, 20);
        QCOMPARE(p.starter()->paarId, std::string("P1"));
        QCOMPARE(v.starter[0].paarId, std::string()); // erst mit dem Speichern
        QVERIFY(p.speichere(kUm, &f));
        QCOMPARE(v.starter[0].paarId, std::string("P1"));
    }

private:
    // Turnier, für das die TAF ein Startbuch führt
    static Veranstaltung tafVeranstaltung()
    {
        Veranstaltung v = veranstaltung();
        v.turniere.resize(1);
        Turnier &t = v.turniere[0];
        if (!wechsleVerband(v, t, true))
            qFatal("kein TAF-Regelwerk");
        t.turnierform = "RT";
        t.startgruppe = "Erwachsene";
        t.startklasse = "C";
        return v;
    }
};

QTEST_GUILESS_MAIN(TstCheckinseiten)
#include "tst_checkinseiten.moc"
