// Endstand kombinierter Turniere (TSO F I 6 und 7.1.10): Für dasselbe Turnier werden alle Ausgaben, die Plätze oder
// Sieger nennen, gegen das Teilergebnis des Kerns verglichen: Druck, Webseiten, TV-Export, Ergebnisdaten, ESV und
// Videoausgabe samt Automatik. Alle Personen und Turniere sind ERFUNDEN.
#include "../../tests/testregelwerk.h"
#include "druck/druck.h"
#include "esv/esv.h"
#include "feed/feed.h"
#include "html/htmlexport.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"
#include "tvexport/tvexport.h"
#include "videoautomatik.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

using namespace tz;

namespace {

using Plaetze = QMap<int, QString>; // Startnummer → „3.“, „5.–6.“

QString name(int nr) { return QStringLiteral("Probe%1").arg(nr); }
QString q(const std::string &s) { return QString::fromStdString(s); }

// Neun Paare tanzen gemeinsam: Vorrunde (9), Zwischenrunde (7), Endrunde (1 bis 6, dort 5 und 6 gleich).
// Gesamt: 1, 2, 3, 4, 5.–6., 5.–6., 7, 8.–9., 8.–9. `gruppen`: je Turnier Startgruppe und seine Nummern.
Veranstaltung abend(const std::vector<std::pair<std::string, std::vector<int>>> &gruppen)
{
    Veranstaltung v;
    v.titel = "Erfundener Abend";
    v.datumVon = v.datumBis = "2027-03-13";
    v.regelwerk.tso = "2027";
    v.startnummernModus = StartnummernModus::JeTurnier;
    for (int i = 1; i <= 3; ++i)
        v.wertungsrichter.push_back({i, std::string(1, char('A' + i - 1)), "Richter " + std::to_string(i), {"TSC Muster", "TBW", "GER"}, "DE10000" + std::to_string(i)});
    v.funktionaere.push_back({1, "Turnierleiter", "Tim Leitner", {"TSC Muster", "TBW", "GER"}, "DE1100001"});
    v.funktionaere.push_back({2, "Beisitzer", "Bea Sitzer", {"TSC Muster", "TBW", "GER"}, "DE1100002"});
    for (int i = 1; i <= 9; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Paul", name(i).toStdString(), "DE20" + std::to_string(1000 + i), ""};
        s.partnerin = {"Paula", name(i).toStdString(), "DE21" + std::to_string(1000 + i), ""};
        s.verein = {"Verein " + std::to_string(i), "TBW", "GER"};
        s.paarId = std::to_string(9000 + i);
        v.starter.push_back(s);
    }
    for (std::size_t g = 0; g < gruppen.size(); ++g) {
        Turnier t;
        t.id = static_cast<int>(g) + 1;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "OT";
        t.startgruppe = gruppen[g].first;
        t.startklasse = "B";
        t.turnierart = "Standard";
        t.datum = "2027-03-13";
        t.taenze = {"Langsamer Walzer", "Tango"};
        t.turnierNummer = std::to_string(5100 + t.id);
        t.wertungsrichterIds = {1, 2, 3};
        t.rollen.turnierleiterId = 1;
        t.rollen.beisitzerIds = {2};
        v.turniere.push_back(t);
    }
    Turnier &f = v.turniere[0];
    for (std::size_t g = 0; g < gruppen.size(); ++g)
        for (int nr : gruppen[g].second) {
            Meldung m;
            m.starterId = m.startnummer = nr;
            m.anwesenheit = Anwesenheit::Anwesend;
            m.ursprungTurnierId = g ? static_cast<int>(g) + 1 : 0;
            f.meldungen.push_back(m);
        }
    for (std::size_t g = 1; g < gruppen.size(); ++g)
        f.kombination.mitTurnierIds.push_back(static_cast<int>(g) + 1);
    f.kombination.genehmigtVon = "LTV";
    const auto kreuzrunde = [](Rundenart art, int n, int weiter) {
        Runde r;
        r.art = art;
        for (int i = 1; i <= n; ++i)
            r.startnummern.push_back(i);
        r.zuQualifizieren = weiter;
        r.wertungen.assign(2, std::vector<std::vector<int>>(static_cast<std::size_t>(n), std::vector<int>(3, 0)));
        for (auto &tanz : r.wertungen)
            for (int i = 0; i < weiter; ++i)
                tanz[static_cast<std::size_t>(i)].assign(3, 1);
        r.erfassteZettel = {1, 2, 3};
        r.beendet = "2027-03-13T15:00:00";
        return r;
    };
    f.runden = {kreuzrunde(Rundenart::Vorrunde, 9, 7), kreuzrunde(Rundenart::Zwischenrunde, 7, 6)};
    Runde er;
    er.art = Rundenart::Endrunde;
    er.startnummern = {1, 2, 3, 4, 5, 6};
    er.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {5, 6, 5}, {6, 5, 6}}, {{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {6, 5, 6}, {5, 6, 5}}};
    f.runden.push_back(er);
    f.ablauf.runde = 2;
    f.ablauf.beginn = "2027-03-13T14:00:00";
    schliesseTurnierAb(f, "2027-03-13T17:30:00");
    vermerke(f, "2027-03-13T17:30:00", "Abschluss", "Turnier abgeschlossen");
    return v;
}

Plaetze ausKern(const Veranstaltung &v, int ti)
{
    Plaetze p;
    const auto l = teilergebnisse(v, v.turniere[0]);
    if (const Teilergebnis *te = teilergebnisVon(l, v.turniere[static_cast<std::size_t>(ti)].id))
        for (const Teilzeile &z : te->zeilen)
            if (!z.turnier.ohnePlatz())
                p[z.startnummer] = q(platzText(z.turnier));
    return p;
}

// Zeilen einer gedruckten Liste: Spalte `nr` → Spalte `platz`, nur mit Platz.
Plaetze ausListe(const Dokument &d, int nr, int platz)
{
    Plaetze p;
    for (const Abschnitt &a : d.abschnitte)
        for (const Zeile &z : a.zeilen)
            if (z.zellen.size() > std::max(nr, platz) && z.zellen[platz].contains(QRegularExpression(QStringLiteral("^\\d"))))
                p[z.zellen[nr].toInt()] = z.zellen[platz];
    return p;
}

Plaetze ausUrkunden(const Veranstaltung &v, int ti, Urkundenauftrag::Auswahl auswahl)
{
    Urkundenauftrag a;
    a.turnierIndex = ti;
    a.auswahl = auswahl;
    Plaetze p;
    for (const FreieSeite &s : urkunden(v, a).freieSeiten) {
        int nr = 0;
        QString platz;
        for (const FreiesFeld &f : s.felder) {
            if (const auto m = QRegularExpression(QStringLiteral("Probe(\\d+)")).match(f.text); m.hasMatch())
                nr = m.captured(1).toInt();
            if (f.text.endsWith(QStringLiteral(" Platz")))
                platz = f.text.chopped(6);
        }
        p[nr] = platz;
    }
    return p;
}

Plaetze ausVideo(const Veranstaltung &v, int ti, Videobild bild)
{
    Plaetze p;
    Videowahl w;
    w.turnier = ti;
    w.bild = bild;
    if (bild == Videobild::Siegerehrung) {
        for (w.platz = 0; w.platz < 9; ++w.platz)
            if (const Videoszene s = baueVideoszene(v, w); s.form != Videoform::Leer)
                if (const auto m = QRegularExpression(QStringLiteral("Probe(\\d+)")).match(s.titel); m.hasMatch()) {
                    const int paar = m.captured(1).toInt();
                    p[paar] = s.kennung;
                }
        return p;
    }
    for (int seiten = 1; w.seite < seiten; ++w.seite) {
        const Videoszene s = baueVideoszene(v, w);
        seiten = std::max(1, s.seiten);
        for (const Videozeile &z : s.zeilen)
            if (z.rang != kOhnePlatz)
                p[z.nummer.toInt()] = z.links;
    }
    return p;
}

Plaetze nur(const Plaetze &p, const std::function<bool(int nr, int von)> &gilt)
{
    Plaetze x;
    for (auto it = p.begin(); it != p.end(); ++it)
        if (gilt(it.key(), it.value().split(u'.').first().toInt()))
            x.insert(it.key(), it.value());
    return x;
}

// Nur der erste Platz des Bereichs, wie ihn CSV und Medaillen kennen.
Plaetze nurVon(const Plaetze &p)
{
    Plaetze x;
    for (auto it = p.begin(); it != p.end(); ++it)
        x.insert(it.key(), it.value().split(u'.').first());
    return x;
}

QString text(const Plaetze &p)
{
    QStringList l;
    for (auto it = p.begin(); it != p.end(); ++it)
        l << QStringLiteral("%1:%2").arg(it.key()).arg(it.value());
    return l.join(u' ');
}

QStringList rechtsUnten(const Videoszene &s)
{
    QStringList l;
    for (const Videozeile &z : s.zeilen)
        l << z.rechtsUnten;
    return l;
}

Videoszene bild(const Veranstaltung &v, Videobild b, int turnier, int runde)
{
    Videowahl w;
    w.bild = b;
    w.turnier = turnier;
    w.runde = runde;
    w.tanz = 0;
    return baueVideoszene(v, w);
}

Veranstaltung einTurnier() { return abend({{"Jugend", {1, 2, 3, 4, 5, 6, 7, 8, 9}}}); }

} // namespace

#define GLEICH(ist, soll) QVERIFY2(text(ist) == text(soll), qPrintable(QStringLiteral("Turnier %1, %2: „%3“ statt „%4“").arg(ti + 1).arg(QStringLiteral(#ist), text(ist), text(soll))))

class TstEndstand : public QObject
{
    Q_OBJECT

private slots:
    void alleAusgaben_data()
    {
        using Gruppen = std::vector<std::pair<std::string, std::vector<int>>>;
        QTest::addColumn<Gruppen>("gruppen");
        QTest::addColumn<int>("disqualifiziert");
        // Wie im Demo-Turniertag: Der Gesamtsieger gehört zur älteren Gruppe, die ihre Plätze laut Gesamtergebnis behält.
        QTest::newRow("Junioren II mit Jugend") << Gruppen{{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}} << 0;
        QTest::newRow("Jugend führt") << Gruppen{{"Jugend", {1, 2, 4, 7, 9}}, {"Junioren II", {3, 5, 6, 8}}} << 0;
        QTest::newRow("Sieger in der jüngeren Gruppe") << Gruppen{{"Junioren II", {1, 4, 5}}, {"Jugend", {2, 3, 6, 7, 8, 9}}} << 0;
        QTest::newRow("geteilt über beide Gruppen") << Gruppen{{"Junioren II", {2, 5, 8}}, {"Jugend", {1, 3, 4, 6, 7, 9}}} << 0;
        QTest::newRow("Partner ohne Endrunde") << Gruppen{{"Jugend", {1, 2, 3, 4, 5, 6}}, {"Junioren II", {7, 8, 9}}} << 0;
        QTest::newRow("führendes ohne Endrunde") << Gruppen{{"Junioren II", {7, 8, 9}}, {"Jugend", {1, 2, 3, 4, 5, 6}}} << 0;
        QTest::newRow("Disqualifikation in der Endrunde") << Gruppen{{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}} << 2;
        QTest::newRow("drei Startgruppen") << Gruppen{{"Junioren I", {3, 6, 8}}, {"Junioren II", {2, 5, 7}}, {"Jugend", {1, 4, 9}}} << 0;
    }

    // Jede Ausgabe nennt für jedes der gemeinsam getanzten Turniere dessen Paare mit dessen Plätzen, keine nennt andere.
    void alleAusgaben()
    {
        using Gruppen = std::vector<std::pair<std::string, std::vector<int>>>;
        QFETCH(Gruppen, gruppen);
        QFETCH(int, disqualifiziert);
        Veranstaltung v = abend(gruppen);
        if (disqualifiziert) {
            Rundenausfall a;
            a.startnummer = disqualifiziert;
            a.abTanz = 2; // nach dem letzten Tanz
            a.art = Ausfallart::Disqualifikation;
            a.begruendung = "erfunden";
            v.turniere[0].runden[2].ausfaelle.push_back(a);
        }
        QTemporaryDir ordner;
        const HtmlExportPlan html = planeHtmlExport(v, ordner.path());
        const QString index = QString::fromUtf8(html.dateien.at(QStringLiteral("index.html")));
        const TvExportPlan tv = planeTvExport(v, ordner.path());
        QMap<QString, int> gold, silber, bronze; // Verein → Medaillen, aus allen Turnieren
        for (int ti = 0; ti < static_cast<int>(v.turniere.size()); ++ti) {
            const Plaetze soll = ausKern(v, ti);
            QVERIFY(!soll.isEmpty());
            const Plaetze endrunde = nur(soll, [](int nr, int) { return nr <= 6; });
            const Plaetze ehrung = nur(soll, [](int nr, int von) { return nr <= 6 || von <= 3; });
            const Plaetze erste = nur(soll, [](int, int von) { return von == 1; });
            const Plaetze treppe = nur(soll, [](int, int von) { return von <= 3; });
            for (auto it = treppe.begin(); it != treppe.end(); ++it) {
                const int von = it.value().split(u'.').first().toInt();
                ++(von == 1 ? gold : von == 2 ? silber : bronze)[QStringLiteral("Verein %1").arg(it.key())];
            }

            // Druck
            GLEICH(ausListe(erzeuge(v, {Liste::Siegerehrungsliste, ti}), 1, 0), ehrung);
            GLEICH(ausListe(erzeuge(v, {Liste::StartlisteMitErgebnis, ti}), 0, 4), soll);
            GLEICH(ausListe(erzeuge(v, {Liste::ErgebnisNachLtv, ti}), 0, 4), soll);
            GLEICH(ausUrkunden(v, ti, Urkundenauftrag::Auswahl::Alle), soll);
            GLEICH(ausUrkunden(v, ti, Urkundenauftrag::Auswahl::Endrunde), ehrung);
            for (int nr = 1; nr <= 9; ++nr)
                QCOMPARE(urkundenWerte(v, ti, nr, 0, DruckSprache::Deutsch).value(QStringLiteral("platz")), soll.value(nr));
            Plaetze einzeln;
            for (const Abschnitt &a : erzeuge(v, {Liste::IndividuelleWertungen, ti}).abschnitte)
                for (const QString &k : a.kopfzeilen)
                    if (const auto m = QRegularExpression(QStringLiteral("^Platz: (\\S+) von (\\d+) Paaren")).match(k); m.hasMatch()) {
                        einzeln[a.ueberschrift.split(u')').first().toInt()] = m.captured(1);
                        QCOMPARE(m.captured(2).toInt(), static_cast<int>(gruppen[static_cast<std::size_t>(ti)].second.size()));
                    }
            GLEICH(einzeln, soll);
            QStringList paket;
            for (const Dokument &d : unterlagenpaket(v, ti))
                paket << d.kennung;
            QVERIFY2(paket.join(u' ').contains(erzeuge(v, {Liste::StartlisteMitErgebnis, ti}).kennung), qPrintable(paket.join(u' ')));

            // Webübersicht: „Platz 1“ in der Zeile dieses Turniers
            const QString datei = QStringLiteral("href=\"") + htmlTurnierDatei(v.turniere[static_cast<std::size_t>(ti)]) + u'"';
            const qsizetype a = index.indexOf(datei);
            QVERIFY(a >= 0);
            const QString zeile = index.mid(a, index.indexOf(QStringLiteral("</li>"), a) - a);
            Plaetze web;
            if (const qsizetype p = zeile.indexOf(QStringLiteral("Platz 1")); p >= 0)
                for (auto m = QRegularExpression(QStringLiteral("Probe(\\d+)")).globalMatch(zeile.mid(p)); m.hasNext();)
                    web[m.next().captured(1).toInt()] = QStringLiteral("1.");
            GLEICH(web, erste);

            // TV-Export: Endergebnis und Gesamtstand
            for (const char *csv : {"final/results.csv", "overall/data.csv"}) {
                Plaetze p;
                for (const QByteArray &z : tv.dateien.at(QStringLiteral("turnier-%1/").arg(ti + 1) + QLatin1String(csv)).split('\n').mid(1))
                    if (const QList<QByteArray> f = z.split(','); f.size() > 2 && !f[1].isEmpty())
                        p[f[0].toInt()] = QString::fromUtf8(f[1]);
                GLEICH(p, nurVon(csv[0] == 'f' ? endrunde : soll));
            }

            // Video
            GLEICH(ausVideo(v, ti, Videobild::Ergebnis), soll);
            GLEICH(ausVideo(v, ti, Videobild::Siegerehrung), soll);
            GLEICH(ausVideo(v, ti, Videobild::Podest), treppe);
            GLEICH(ausVideo(v, ti, Videobild::Wertung), endrunde);
            Videowahl w;
            w.turnier = ti;
            w.bild = Videobild::Ergebnis;
            QCOMPARE(baueVideoszene(v, w).untertitel.contains(videoTurnierName(v.turniere[static_cast<std::size_t>(ti)])), true);

            if (v.turniere.size() == 2) { // die ESV kennt genau zwei
                Plaetze esv;
                for (const QJsonValue &s : esv::erzeugeErgebnis(v, ti, {true}).dokument.object().value(QStringLiteral("starter")).toArray()) {
                    const QJsonObject o = s.toObject(), e = o.value(QStringLiteral("ergebnis")).toObject();
                    if (const int von = e.value(QStringLiteral("platzTurnierVon")).toInt(), bis = e.value(QStringLiteral("platzTurnierBis")).toInt(); von)
                        esv[o.value(QStringLiteral("startNr")).toInt()] = q(platzText({von, bis}));
                }
                GLEICH(esv, soll);
            }
        }

        // Ergebnisdaten für die Regie: Platz im Ursprungsturnier
        FeedOptionen offen;
        QMap<QString, Plaetze> feed;
        for (const FeedDokument &d : feedDokumente(v, offen))
            for (const QJsonValue &x : d.inhalt.value(QStringLiteral("results")).toArray())
                if (const int r = x.toObject()[QStringLiteral("originRank")].toInt(); r)
                    feed[x.toObject()[QStringLiteral("origin")].toString()][x.toObject()[QStringLiteral("number")].toInt()] = QString::number(r);
        for (int ti = 0; ti < static_cast<int>(v.turniere.size()); ++ti)
            GLEICH(feed.value(QStringLiteral("t%1").arg(ti + 1)), nurVon(ausKern(v, ti)));

        // Medaillenspiegel: je Verein ein Paar
        const Dokument spiegel = erzeuge(v, {Liste::Medaillenspiegel, -1});
        QVERIFY2(spiegel.fehler.isEmpty(), qPrintable(spiegel.fehler));
        QMap<QString, int> g2, s2, b2;
        for (const Zeile &z : spiegel.abschnitte.first().zeilen) {
            if (z.zellen[2].toInt()) g2[z.zellen[1]] = z.zellen[2].toInt();
            if (z.zellen[3].toInt()) s2[z.zellen[1]] = z.zellen[3].toInt();
            if (z.zellen[4].toInt()) b2[z.zellen[1]] = z.zellen[4].toInt();
        }
        QCOMPARE(g2, gold);
        QCOMPARE(s2, silber);
        QCOMPARE(b2, bronze);
    }

    // Prüfrunde 2 vom 31.12.2026, R2-AG-4: Der Turnierbericht des Partnerturniers meldete 0 Paare und keine Runde, seine Startliste
    // war leer und nannte gesperrte Paare ohne Warnung.
    void berichtDesPartners()
    {
        Veranstaltung v = abend({{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}});
        Turnier &f = v.turniere[0];
        const auto faelltAus = [&f](std::size_t ri, int nr, int abTanz, const char *grund) {
            Rundenausfall a;
            a.startnummer = nr;
            a.abTanz = abTanz;
            a.art = Ausfallart::Verletzung;
            a.begruendung = grund;
            f.runden[ri].ausfaelle.push_back(a);
        };
        faelltAus(0, 9, 1, "Grund neun");
        faelltAus(0, 8, 1, "Grund acht");
        f.meldungen[1].sonderstart = Sonderstart::Aufsteiger; // Nr. 5, führendes
        f.meldungen[5].sonderstart = Sonderstart::Aufsteiger; // Nr. 2, Partner
        const auto zeile = [](const Dokument &d, const QString &abschnitt, const QString &erste) {
            for (const Abschnitt &a : d.abschnitte)
                for (const Zeile &z : a.zeilen)
                    if (a.ueberschrift == abschnitt && z.zellen.value(0) == erste)
                        return z.zellen;
            return QStringList();
        };
        const auto alle = [](const Dokument &d) {
            QString s;
            for (const Abschnitt &a : d.abschnitte)
                for (const Zeile &z : a.zeilen)
                    s += z.zellen.join(u'|') + u'\n';
            return s;
        };
        const Dokument partner = erzeuge(v, {Liste::Turnierbericht, 1}), fuehrend = erzeuge(v, {Liste::Turnierbericht, 0});
        const QString allg = QStringLiteral("Allgemeine Angaben"), runden = QStringLiteral("Runden");
        QVERIFY(zeile(partner, allg, QStringLiteral("Paare gemeldet")).value(1).startsWith(QStringLiteral("5 ")));
        QCOMPARE(zeile(partner, allg, QStringLiteral("Paare angetreten")).value(1), QStringLiteral("5"));
        QCOMPARE(zeile(partner, allg, QStringLiteral("Turniernummer")).value(1), QStringLiteral("5102"));
        QVERIFY(zeile(partner, allg, QStringLiteral("Beginn / Ende")).value(1).contains(QStringLiteral("14:00")));
        // Vorrunde: 5 eigene (1, 2, 4, 7, 9), weiter 4; Zwischenrunde: 4, weiter 3; Endrunde: 3.
        QCOMPARE(zeile(partner, runden, QStringLiteral("Vorrunde")).mid(1, 3), (QStringList{"5", "7", "4"}));
        QCOMPARE(zeile(partner, runden, QStringLiteral("1. Zwischenrunde")).mid(1, 3), (QStringList{"4", "6", "3"}));
        QCOMPARE(zeile(partner, runden, QStringLiteral("Endrunde")).value(1), QStringLiteral("3"));
        QVERIFY(alle(partner).contains(QStringLiteral("Grund neun")) && !alle(partner).contains(QStringLiteral("Grund acht")));
        QVERIFY(alle(partner).contains(QStringLiteral("Probe2")) && !alle(partner).contains(QStringLiteral("Probe5")));
        QVERIFY(alle(partner).contains(QStringLiteral("Richter 1")));
        // Der Bericht des führenden Turniers nennt weiter das ganze Feld.
        QVERIFY(zeile(fuehrend, allg, QStringLiteral("Paare gemeldet")).value(1).startsWith(QStringLiteral("9 ")));
        QCOMPARE(zeile(fuehrend, runden, QStringLiteral("Vorrunde")).mid(1, 3), (QStringList{"9", "7", "7"}));
        QVERIFY(alle(fuehrend).contains(QStringLiteral("Grund neun")) && alle(fuehrend).contains(QStringLiteral("Grund acht")));

        for (Liste l : {Liste::Startliste, Liste::KorrigierteStartliste}) {
            const Dokument d = erzeuge(v, {l, 1});
            QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
            QStringList nr;
            for (const Zeile &z : d.abschnitte[0].zeilen)
                nr << z.zellen[0];
            QCOMPARE(nr, (QStringList{"1", "2", "4", "7", "9"}));
            QCOMPARE(erzeuge(v, {l, 0}).abschnitte[0].zeilen.size(), 9);
        }
        findeStarter(v, 4)->gesperrt = true;
        QVERIFY(erzeuge(v, {Liste::Startliste, 1}).warnung.contains(QStringLiteral("Nr. 4")));
        findeStarter(v, 4)->gesperrt = false;
        findeStarter(v, 5)->gesperrt = true;
        QCOMPARE(erzeuge(v, {Liste::Startliste, 1}).warnung, QString()); // Paar des anderen Turniers
    }

    // Vor dem Endergebnis nennt keine Ausgabe Plätze, weder beim führenden noch beim anderen Turnier.
    void nichtAbgeschlossen()
    {
        Veranstaltung v = abend({{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}});
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
        v.turniere[0].runden[2].wertungen[1][0][0] = 0;
        for (int ti : {0, 1}) {
            for (Liste l : {Liste::Siegerehrungsliste, Liste::Urkunden, Liste::ErgebnisNachLtv})
                QVERIFY(!erzeuge(v, {l, ti}).fehler.isEmpty());
            for (Videobild b : {Videobild::Ergebnis, Videobild::Siegerehrung, Videobild::Podest, Videobild::Wertung})
                QVERIFY(ausVideo(v, ti, b).isEmpty());
            QVERIFY(!planeTvExport(v, QStringLiteral("x")).dateien.contains(QStringLiteral("turnier-%1/final/results.csv").arg(ti + 1)));
        }
        QTemporaryDir ordner;
        QVERIFY(!planeHtmlExport(v, ordner.path()).dateien.at(QStringLiteral("index.html")).contains("Platz 1"));
        QVERIFY(!erzeuge(v, {Liste::Medaillenspiegel, -1}).fehler.isEmpty());
    }

    // Vorläufig gesperrtes Paar: fehlt in den öffentlichen Ausgaben, die anderen behalten ihre Plätze.
    void gesperrtesPaar()
    {
        Veranstaltung v = abend({{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}});
        Plaetze soll = ausKern(v, 0);
        findeStarter(v, 3)->gesperrt = true;
        const OeffentlicheFassung fassung(v);
        const Turnierendstand e = endstandDesTurniers(fassung.v(), fassung.v().turniere[0]);
        Plaetze ist;
        for (const Ergebniszeile &z : e.ergebnis.zeilen)
            ist[z.startnummer] = q(platzText(z.platz));
        soll.remove(3);
        QCOMPARE(text(ist), text(soll));
        QCOMPARE(text(ausVideo(v, 0, Videobild::Ergebnis)), text(soll));
        QCOMPARE(e.ergebnis.verborgen.size(), std::size_t(1));
        // Ohne die Fassung bleibt die Zahl der geschlagenen Paare dieselbe.
        const Turnierendstand alle = endstandDesTurniers(v, v.turniere[0]);
        for (const Ergebniszeile &z : e.ergebnis.zeilen)
            QCOMPARE(z.geschlagen, std::find_if(alle.ergebnis.zeilen.begin(), alle.ergebnis.zeilen.end(), [&](const Ergebniszeile &x) { return x.startnummer == z.startnummer; })->geschlagen);
    }

    // Geschlagene Paare (F I 7.1.10.1.3/4): laut Gesamtergebnis nur die der eigenen Gruppe, sonst die beider.
    void geschlagene()
    {
        const Veranstaltung v = abend({{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}});
        const auto zahl = [&](int ti, int nr) {
            for (const Ergebniszeile &z : endstandDesTurniers(v, v.turniere[static_cast<std::size_t>(ti)]).ergebnis.zeilen)
                if (z.startnummer == nr)
                    return z.geschlagen;
            return -99;
        };
        QCOMPARE(zahl(1, 1), 4); // Jugend: 2, 4, 7, 9
        QCOMPARE(zahl(1, 4), 2);
        QCOMPARE(zahl(0, 3), 6); // Junioren II: 4, 5, 6, 7, 8, 9
        QCOMPARE(zahl(0, 8), 0);
        QCOMPARE(zahl(0, 1), -99);
    }

    // Die Automatik zeigt nach dem Abschluss beide Ergebnisse, jedes mit seinem Namen.
    void automatikZeigtBeide()
    {
        const Veranstaltung v = abend({{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}});
        const Automatikplan p = videoAutomatik(v, [](const Turnier &) { return true; }, QDateTime::fromString(QStringLiteral("2027-03-13T17:35:00"), Qt::ISODate));
        QStringList einmal, wieder;
        for (const Automatikschritt &x : p.schritte)
            if (x.wahl.bild == Videobild::Ergebnis)
                (x.wiederholt ? wieder : einmal) << QString::number(x.wahl.turnier);
        QCOMPARE(einmal, (QStringList{QStringLiteral("0"), QStringLiteral("1")}));
        QCOMPARE(wieder, einmal);
    }

    // TV3-1: Gemeinsam getanzt nennt die Einblendung beide Klassen, ein Platz der Runde heißt „gemeinsam“.
    void videoNenntBeideKlassen()
    {
        const Veranstaltung v = abend({{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}});
        const QString beide = QStringLiteral("Junioren II / Jugend B Standard");
        for (Videobild b : {Videobild::Tanz, Videobild::Qualifizierte, Videobild::Ausgeschiedene}) {
            const Videoszene s = bild(v, b, 0, 0);
            QVERIFY2(s.untertitel.contains(beide), qPrintable(videobildName(b) + QStringLiteral(": ") + s.untertitel + s.hinweis));
        }
        QCOMPARE(rechtsUnten(bild(v, Videobild::Ausgeschiedene, 0, 0)), (QStringList{QStringLiteral("gemeinsam Platz 8–9"), QStringLiteral("gemeinsam Platz 8–9")}));
        // Ein Paar läuft unter seiner eigenen Klasse, auch wenn das führende Turnier gewählt ist.
        Videowahl w;
        w.bild = Videobild::Paar;
        w.turnier = 0;
        w.runde = 0;
        w.startnummer = 1;
        QVERIFY(baueVideoszene(v, w).oberzeile.startsWith(QStringLiteral("Jugend B Standard")));
        w.startnummer = 3;
        QVERIFY(baueVideoszene(v, w).oberzeile.startsWith(QStringLiteral("Junioren II B Standard")));
        // Das Ergebnis bleibt je Turnier.
        QCOMPARE(bild(v, Videobild::Ergebnis, 1, 2).untertitel.section(QStringLiteral(" · "), 0, 0), QStringLiteral("Jugend B Standard"));
        // Die Wertung der gemeinsamen Endrunde sagt, dass die Plätze gemeinsam vergeben sind.
        const Videoszene wertung = bild(v, Videobild::Wertung, 1, 2);
        QVERIFY2(wertung.untertitel.contains(QStringLiteral("gemeinsam gewertet")), qPrintable(wertung.untertitel + wertung.hinweis));
        Veranstaltung vorher = v;
        vorher.turniere[0].ablauf = {};
        vorher.turniere[0].ablauf.schritt = Ablaufschritt::Checkin;
        vorher.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        vorher.turniere[0].ablauf.beginn = "2027-03-13T14:00:00";
        QStringList titel;
        for (const Automatikschritt &x : videoAutomatik(vorher, [](const Turnier &) { return true; }, QDateTime::fromString(QStringLiteral("2027-03-13T14:05:00"), Qt::ISODate)).schritte)
            titel << x.wahl.text1;
        QVERIFY2(titel.contains(beide), qPrintable(titel.join(u'|')));
    }

    // R4-TV-1 (Prüfrunde 4, 2027-01-01): Auch Zeitplan, „Als Nächstes“ und Eröffnung nennen beide Klassen.
    void videoNenntBeideKlassenVorDemStart()
    {
        Veranstaltung v = abend({{"Junioren II", {3, 5, 6, 8}}, {"Jugend", {1, 2, 4, 7, 9}}});
        v.turniere[0].runden.clear();
        v.turniere[0].ablauf = {};
        QVERIFY(planeTurnierEin(v, 1, "2027-03-13", 0));
        v.zeitplan.tage.at(0).beginn = "14:00";
        veroeffentlicheZeitplan(v, "2027-03-13T12:00:00");
        for (Videobild b : {Videobild::Zeitplan, Videobild::AlsNaechstes, Videobild::Eroeffnung}) {
            Videowahl w;
            w.bild = b;
            w.turnier = 0;
            w.jetzt = QDateTime::fromString(QStringLiteral("2027-03-13T12:00:00"), Qt::ISODate);
            const Videoszene s = baueVideoszene(v, w);
            QString alles = s.titel + u'|' + s.untertitel + u'|' + s.hervorgehoben;
            for (const Videozeile &z : s.zeilen)
                alles += u'|' + z.mitte + u'|' + z.rechts;
            QVERIFY2(alles.contains(QStringLiteral("Junioren II / Jugend B Standard")), qPrintable(videobildName(b) + u'|' + alles + s.hinweis));
        }
    }

    // TV3-2: Wer vor der Endrunde zurückzieht, zählt weder bei „Tanz“ noch bei „Qualifizierte“ mit.
    void videoZaehltNachRueckzug()
    {
        for (const int nachruecker : {0, 7}) {
            Veranstaltung v = einTurnier();
            v.turniere[0].runden[2].wertungen.clear();
            zieheVorRundeZurueck(v.turniere[0], 2, 3, true, nachruecker);
            const int n = nachruecker ? 6 : 5;
            const Videoszene tanz = bild(v, Videobild::Tanz, 0, 2);
            QVERIFY2(tanz.untertitel.contains(QStringLiteral("%1 Paare").arg(n)), qPrintable(tanz.untertitel + tanz.hinweis));
            const Videoszene q = bild(v, Videobild::Qualifizierte, 0, 1);
            QVERIFY2(q.untertitel.contains(QStringLiteral("%1 von 7 weiter").arg(n)), qPrintable(q.untertitel + q.hinweis));
        }
    }

    // OP-1: Nach einer Korrektur passt das angelegte Feld nicht mehr zu den Kreuzen. Nichts davon geht auf Sendung,
    // der Bediener liest den Grund.
    void videoHaeltVeraltetesFeldZurueck()
    {
        Veranstaltung v = einTurnier();
        Runde &vor = v.turniere[0].runden[0];
        vor.schnitt = 7;
        v.turniere[0].runden[1].schnitt = 6;
        QVERIFY(bild(v, Videobild::Qualifizierte, 0, 0).form != Videoform::Leer);
        for (auto &tanz : vor.wertungen)
            std::swap(tanz[0], tanz[7]); // Nr. 8 statt Nr. 1 weiter
        for (Videobild b : {Videobild::Qualifizierte, Videobild::Ausgeschiedene, Videobild::Ergebnis}) {
            const Videoszene s = bild(v, b, 0, b == Videobild::Qualifizierte || b == Videobild::Ausgeschiedene ? 0 : 2);
            QVERIFY2(s.form == Videoform::Leer, qPrintable(videobildName(b)));
            QVERIFY2(s.hinweis.contains(QStringLiteral("wird geprüft")), qPrintable(videobildName(b) + s.hinweis));
        }
    }

    // R2-AG-5: Bei der WDSF steht das disqualifizierte Paar mit „D“ am Platz.
    void videoZeigtDAmPlatz()
    {
        Veranstaltung v = einTurnier();
        Turnier &t = v.turniere[0];
        t.turnierform = t.zulassung = "WDSF Open";
        t.startgruppe = "Adult";
        t.runden[0].ausfaelle.push_back({9, 0, Ausfallart::Disqualifikation, false, "Regelverstoß", {}});
        t.runden[2].ausfaelle.push_back({6, 0, Ausfallart::Disqualifikation, false, "Regelverstoß", {}});
        for (auto &tanz : t.runden[2].wertungen) { // 1 bis 5 unter den Übrigen, Nr. 6 ohne Wertung
            tanz[4].assign(3, 5);
            tanz[5].assign(3, 0);
        }
        const QString raus = rechtsUnten(bild(v, Videobild::Ausgeschiedene, 0, 0)).join(u'|');
        QVERIFY2(raus.contains(QRegularExpression(QStringLiteral("\\d D(\\||$)"))), qPrintable(raus));
        const Videoszene e = bild(v, Videobild::Ergebnis, 0, 2);
        QStringList links;
        for (const Videozeile &z : e.zeilen)
            links << z.nummer + u':' + z.links;
        QVERIFY2(links.join(u'|').contains(QRegularExpression(QStringLiteral("6:\\d\\. D"))), qPrintable(links.join(u'|') + e.hinweis));
    }
};

QTEST_MAIN(TstEndstand)
#include "tst_endstand.moc"
