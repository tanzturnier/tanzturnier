// Test der Listen: Inhalt gegen werteEndrunde, PDF-Ausgabe, Seitenumbruch.
#include "testregelwerk.h"
#include "daten/wdsfpruefsumme.h"
#include "druck/druck.h"
#include "daten/regelwerkdatei.h"
#include "kern/solofinale.h"
#include "kern/aufstellung.h"
#include "kern/ablaufplan.h"
#include "kern/ajs.h"

#include "kern/auslosung.h"
#include "kern/beschluss.h"
#include "kern/ablaufdefinition.h"
#include "kern/engine.h"
#include "kern/equality.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/phasenstand.h"
#include "kern/regelfassung.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/rundenablauf.h"
#include "kern/skating.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "kern/stichrunde.h"
#include "kern/trickbegrenzung.h"
#include "kern/verfahren.h"
#include "kern/vorstellung.h"
#include "kern/zeitplan.h"

#include <tuple>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPdfWriter>
#include <QPrinter>
#include <QSet>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <cmath>

using namespace tz;

namespace {

// Legt einen Starter in der zentralen Liste an und meldet ihn mit `nr`.
void meldePaar(Veranstaltung &v, Turnier &t, int nr, const char *a, const char *b, const char *c, const char *d,
               const std::string &verein, const char *ltv, Anwesenheit anwesenheit)
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.partner.vorname = a;
    s.partner.nachname = b;
    s.partnerin.vorname = c;
    s.partnerin.nachname = d;
    s.verein.name = verein;
    s.verein.ltv = ltv;
    s.verein.nation = "GER";
    v.starter.push_back(s);
    Meldung m;
    m.starterId = s.id;
    m.startnummer = nr;
    m.anwesenheit = anwesenheit;
    t.meldungen.push_back(m);
}

// Erfundene Veranstaltung: Turnier 0 mit Endrunde (6 Paare, 5 WR, 5 Tänze),
// Turnier 1 mit 60 Startern ohne Runden (für den Seitenumbruch).
Veranstaltung beispiel()
{
    Veranstaltung v;
    v.titel = "Wintertanzfest Großbüllingen";
    v.datumVon = "2026-12-19";
    v.datumBis = "2026-12-19";
    v.turnierstaette = {"Bürgerhaus Am Mühlbach", "Mühlweg 3", "12345", "Großbüllingen"};

    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hgr.";
    t.startklasse = "C";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    const char *wrNamen[] = {"Käthe Bräuer", "Jörg Östreicher", "Ülkü Şahin", "Björn Weiß", "Märta Groß"};
    for (int k = 0; k < 5; ++k)
    {
        Wertungsrichter w;
        w.id = k + 1;
        w.kennung = std::string(1, char('A' + k));
        w.name = wrNamen[k];
        w.verein.name = "TSC Ährental";
        w.verein.ltv = "TBW";
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(w.id);
    }

    struct P { const char *a, *b, *c, *d, *verein, *ltv; };
    const P paare[] = {
        {"Jürgen", "Müller", "Käthe", "Böhm", "TSC Grün-Weiß Überlingen", "TBW"},
        {"Sören", "Größler", "Anneliese", "Jäger", "Tanzclub Rot-Gold Fürth", "LTVB"},
        {"Matthäus", "Schön", "Zoë", "Könnecke", "TSG Blau-Silber Lüneburg", "NTV"},
        {"Uwe", "Ölmann", "Hülya", "Dörfler", "Tanzsportkreis Nördlingen", "LTVB"},
        {"Bärbel", "Kühn", "Jörg", "Weißhaupt", "TC Schwarz-Weiß Gößnitz", "LTVT"},
        {"Lukas", "Brünner", "Mia", "Säger", "TSA Düsseldorf-Süd", "TNW"},
    };
    for (int i = 0; i < 6; ++i)
        meldePaar(v, t, 11 + i, paare[i].a, paare[i].b, paare[i].c, paare[i].d, paare[i].verein, paare[i].ltv,
                  Anwesenheit::Anwesend);

    // Grundplätze je Tanz und Paar; alle WR einig bis auf zwei Abweichungen.
    // Paare 1–3 haben die Summe 15 → Regeln 10/11 entscheiden.
    const int grund[5][6] = {
        {1, 2, 4, 3, 5, 6},
        {1, 2, 3, 4, 5, 6},
        {1, 3, 2, 4, 5, 6},
        {1, 4, 3, 2, 5, 6},
        {1, 4, 3, 2, 5, 6},
    };
    Runde r;
    r.art = Rundenart::Endrunde;
    for (const auto &m : t.meldungen)
        r.startnummern.push_back(m.startnummer);
    r.wertungen.assign(5, std::vector<std::vector<int>>(6, std::vector<int>(5)));
    for (int d = 0; d < 5; ++d)
        for (int i = 0; i < 6; ++i)
            for (int k = 0; k < 5; ++k)
                r.wertungen[d][i][k] = grund[d][i];
    std::swap(r.wertungen[0][4][1], r.wertungen[0][5][1]); // WR B im LW: 5/6 vertauscht
    std::swap(r.wertungen[2][1][4], r.wertungen[2][2][4]); // WR E im WW: 2/3 vertauscht
    t.runden.push_back(r);
    v.turniere.push_back(t);

    Turnier gross;
    gross.id = 2;
    gross.titel = "Kinder I/II D Latein – Großer Preis";
    gross.taenze = {"Samba", "Cha-Cha-Cha", "Jive"};
    const char *vornamen[] = {"Jürgen", "Lena", "Özil", "Käthe", "Björn", "Sünje"};
    const char *nachnamen[] = {"Müller", "Groß", "Bäcker", "Löhr", "Kühne", "Spieß"};
    for (int i = 0; i < 60; ++i)
        meldePaar(v, gross, 101 + i, vornamen[i % 6], nachnamen[(i / 6) % 6], vornamen[(i + 3) % 6],
                  nachnamen[(i + 2) % 6], "Tanzsportverein Übungsfeld " + std::to_string(i % 7), "HTV",
                  i == 7 ? Anwesenheit::FehltEntschuldigt : Anwesenheit::Offen);
    v.turniere.push_back(gross);
    return v;
}

// Turnier mit Vorrunde (n Paare, 5 WR, 5 Tänze, Kreuzvorgabe 6, Auslosung in
// `gruppen` Gruppen) und vollständiger Endrunde (6 Paare). Kreuze: WR k kreuzt
// die Paare 0–4 und das Paar 5+k; weiter kommen die Paare 0–5.
Veranstaltung mitRunden(int n = 14, int gruppen = 2)
{
    Veranstaltung v;
    v.titel = "Frühjahrsball Kleinhausen";
    v.datumVon = "2026-12-19";
    v.datumBis = "2026-12-20";
    v.turnierstaette = {"Turnhalle Süd", "", "", "Kleinhausen"};
    for (int k = 0; k < 5; ++k) {
        Wertungsrichter w;
        w.id = k + 1;
        w.kennung = std::string(1, char('A' + k));
        w.name = "Richterin " + std::string(1, char('A' + k)) + ". Erfunden";
        w.verein = {"TSC Beispiel", "HTV", "GER"};
        v.wertungsrichter.push_back(w);
    }
    v.wertungsrichter.push_back({6, "F", "Ersatz Richter", {"TC Nirgendwo", "NTV", "AUT"}, ""});
    v.funktionaere.push_back({1, "Turnierleiter", "Tom Leiter", {"TSC Beispiel", "HTV", "GER"}, ""});
    v.funktionaere.push_back({2, "Beisitzer", "Bea Sitzer", {"TSC Beispiel", "HTV", "GER"}, ""});
    v.panels.push_back({1, "Panel 1", {1, 2, 3, 4, 5}});
    v.flaechen.push_back({1, "A", "Parkett", 16, 12, "Halle"});

    Turnier t;
    t.id = 1;
    t.startgruppe = "Hgr.";
    t.startklasse = "D";
    t.turnierart = "Standard";
    t.turnierform = "OT";
    t.datum = "2026-12-19";
    t.uhrzeit = "11:00";
    t.flaecheId = 1;
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2};
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    const char *nationen[] = {"GER", "GER", "AUT", "SUI"};
    for (int i = 0; i < n; ++i) {
        meldePaar(v, t, 100 + i, "Erik", ("Muster" + std::to_string(i)).c_str(), "Eva", "Beispiel",
                  "Verein " + std::to_string(i % 3), "HTV", Anwesenheit::Anwesend);
        v.starter.back().verein.nation = nationen[i % 4];
    }
    // zwei nicht startende Meldungen
    meldePaar(v, t, 100 + n, "Kai", "Fehlt", "Kim", "Fehlt", "Verein 9", "HTV", Anwesenheit::FehltEntschuldigt);
    meldePaar(v, t, 101 + n, "Ole", "Ab", "Ina", "Ab", "Verein 9", "HTV", Anwesenheit::Anwesend);
    t.meldungen.back().status = Meldestatus::Abgemeldet;

    Runde vr;
    vr.art = Rundenart::Vorrunde;
    vr.zuQualifizieren = 6;
    for (int i = 0; i < n; ++i)
        vr.startnummern.push_back(100 + i);
    vr.wertungen.assign(5, std::vector<std::vector<int>>(n, std::vector<int>(5, 0)));
    for (int d = 0; d < 5; ++d)
        for (int k = 0; k < 5; ++k) {
            for (int i = 0; i < 5; ++i)
                vr.wertungen[d][i][k] = 1;
            vr.wertungen[d][5 + k][k] = 1;
        }
    vr.auslosung.gruppen = loseGruppen(vr.startnummern, 5, gruppen, 7);
    vr.auslosung.herkunft = Losherkunft::Ausgelost;
    vr.auslosung.startwert = 7;
    vr.auslosung.zeitpunkt = "2026-12-19T10:30:00";
    t.runden.push_back(vr);

    Runde er;
    er.art = Rundenart::Endrunde;
    for (int i = 0; i < 6; ++i)
        er.startnummern.push_back(100 + i);
    er.wertungen.assign(5, std::vector<std::vector<int>>(6, std::vector<int>(5)));
    for (int d = 0; d < 5; ++d)
        for (int i = 0; i < 6; ++i)
            for (int k = 0; k < 5; ++k)
                er.wertungen[d][i][k] = i + 1;
    t.runden.push_back(er);
    v.turniere.push_back(t);

    Turnier b;
    b.id = 2;
    b.titel = "Senioren II C Latein";
    b.datum = "2026-12-20";
    b.uhrzeit = "09:30";
    b.taenze = {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
    b.wertungsrichterIds = {2, 6};
    v.turniere.push_back(b);
    return v;
}

// Stichrunde mit zwei Paaren: `gleich` = über zwei Tänze symmetrisch
// vertauscht (bleibt auch nach Skating gleich), sonst gewinnt das erste Paar.
Stichrunde stichrundeMit(const Turnier &t, Stichrundenzweck zweck, int a, int b, int von, int bis, bool gleich)
{
    Stichrunde st;
    st.zweck = zweck;
    st.startnummern = {a, b};
    st.platzVon = von;
    st.platzBis = bis;
    st.freiePlaetze = 1;
    st.taenze = {t.taenze[0], t.taenze[1]};
    const std::size_t wr = t.wertungsrichterIds.size();
    st.wertungen.assign(2, std::vector<std::vector<int>>(2, std::vector<int>(wr, 0)));
    for (std::size_t d = 0; d < 2; ++d) {
        const bool vertauscht = gleich && d == 1;
        std::fill(st.wertungen[d][0].begin(), st.wertungen[d][0].end(), vertauscht ? 2 : 1);
        std::fill(st.wertungen[d][1].begin(), st.wertungen[d][1].end(), vertauscht ? 1 : 2);
    }
    return st;
}

// Endrunde von mitRunden() mit vier Tänzen, die Paare an Index `a` und a+1
// über je zwei Tänze symmetrisch vertauscht: auch Regel 11 trennt sie nicht.
void geteilterPlatz(Veranstaltung &w, int a)
{
    Turnier &t = w.turniere[0];
    Runde &er = t.runden[1];
    er.taenze = {t.taenze[0], t.taenze[1], t.taenze[2], t.taenze[3]};
    er.wertungen.assign(4, std::vector<std::vector<int>>(6, std::vector<int>(5)));
    for (int d = 0; d < 4; ++d)
        for (int i = 0; i < 6; ++i) {
            int platz = i + 1;
            if (i == a || i == a + 1)
                platz = (d < 2) == (i == a) ? a + 1 : a + 2;
            std::fill(er.wertungen[d][i].begin(), er.wertungen[d][i].end(), platz);
        }
}

// Die Paare 102 und 103 teilen sich Platz 3.
void geteilterDritterPlatz(Veranstaltung &w)
{
    geteilterPlatz(w, 2);
}

QString zahl(double x)
{
    if (x == std::floor(x))
        return QString::number(static_cast<long long>(x));
    return QString::number(x, 'f', 1).replace(u'.', u',');
}

// Seiten im PDF zählen ("/Type /Page", nicht "/Pages").
int pdfSeiten(const QString &pfad)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        return -1;
    const QString inhalt = QString::fromLatin1(f.readAll());
    return static_cast<int>(inhalt.count(QRegularExpression(QStringLiteral("/Type\\s*/Page(?!s)"))));
}

void pruefePdf(const QString &pfad, int seiten)
{
    QFile f(pfad);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.size() > 0);
    QCOMPARE(f.read(5), QByteArray("%PDF-"));
    f.close();
    QCOMPARE(pdfSeiten(pfad), seiten);
}

// Alle Texte eines Dokuments, eine Angabe je Zeile (Textabzug, Sprachprüfung).
// `mitKennung`: auch Dateikennung und Fehlermeldung (beide bleiben deutsch).
QStringList texte(const Dokument &d, bool mitKennung = true)
{
    QStringList t = mitKennung ? QStringList{d.liste, d.kennung, d.veranstaltung, d.datum, d.ort, d.turnier, d.runde,
                                             d.regelwerk, d.fehler, d.wasserzeichen, d.angabenZusatz}
                               : QStringList{d.liste, d.veranstaltung, d.datum, d.ort, d.turnier, d.runde,
                                             d.regelwerk, d.wasserzeichen, d.angabenZusatz};
    for (const auto &[a, b] : d.angabenLinks)
        t << a << b;
    for (const auto &[a, b] : d.angabenRechts)
        t << a << b;
    for (const Abschnitt &a : d.abschnitte) {
        t << a.ueberschrift << a.kopfzeilen << a.hinweise << a.unterschriften;
        for (const Spalte &s : a.spalten)
            t << s.titel;
        for (const Zeile &z : a.zeilen)
            t << z.zellen;
    }
    for (const FreieSeite &s : d.freieSeiten)
        for (const FreiesFeld &f : s.felder)
            t << f.text;
    for (const WrZettel &z : d.zettel) {
        t << z.kennzeile << z.datum << z.ort << z.klasse << z.runde << z.nummern << z.taenze << z.kuerzel << z.name
          << z.vorgabe << z.hinweis;
    }
    return t;
}

QString textabzug(const Dokument &d, bool mitKennung = true)
{
    return texte(d, mitKennung).join(u'\n') + QStringLiteral("\n----\n");
}

// Jede Liste für jedes Turnier und jede Runde der Testveranstaltungen.
QString textabzugAller(DruckSprache sprache = DruckSprache::Deutsch)
{
    const bool mitKennung = sprache == DruckSprache::Deutsch;
    QString s;
    // Mit Equality-Paar (TSO 2027 Anhang 8): Kennzeichen und Legende laufen
    // durch Übersetzungs- und Englisch-Filter.
    Veranstaltung mitEquality = mitRunden();
    mitEquality.starter.front().zulassung = Startzulassung::DvetEquality;
    const QList<Veranstaltung> alle{beispiel(), mitRunden(), mitRunden(40, 3), mitEquality};
    for (const Veranstaltung &v : alle) {
        for (const Listeneintrag &e : listenkatalog())
            for (int ti = -1; ti < static_cast<int>(v.turniere.size()); ++ti)
                for (int ri = -1; ri < 3; ++ri) {
                    Druckauftrag a{e.liste, ti, ri};
                    a.sprache = sprache;
                    s += textabzug(erzeuge(v, a), mitKennung);
                }
        for (int ti = 0; ti < static_cast<int>(v.turniere.size()); ++ti) {
            Urkundenauftrag u;
            u.turnierIndex = ti;
            u.sprache = sprache;
            s += textabzug(urkunden(v, u), mitKennung);
            Startnummernauftrag n;
            n.turnierIndex = ti;
            n.sprache = sprache;
            s += textabzug(startnummern(v, n), mitKennung);
            for (const Dokument &d : unterlagenpaket(v, ti, sprache))
                s += textabzug(d, mitKennung);
        }
        s += textabzug(checkinListeMitCodes(v, v.datumVon, sprache), mitKennung);
    }
    return s;
}

} // namespace

// Bausteinkennungen („platz-nach-rangschluessel@1“, Abschnitt „Regelgrundlage“)
// sind Bezeichner wie in der Regeldatei und werden nicht übersetzt.
static QString ohneBausteinkennungen(const QString &z)
{
    static const QRegularExpression kennung(QStringLiteral("[a-z0-9-]+@[0-9]+"));
    return QString(z).remove(kennung);
}

class TstDruck : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        v = beispiel();
        QVERIFY(dir.isValid());
        QVERIFY(pruefeEndrunde(v.turniere[0].runden[0].wertungen).empty());
    }

    // WDSF: Der Sieger wird nach dem letzten Tanz disqualifiziert. Er ist Letzter der Runde, die anderen
    // rücken auf, in jeder Unterlage gleich. DTV: Der Platz bleibt frei (TSO C 19.1).
    void disqualifikationInDerEndrundeUeberallGleich()
    {
        for (const bool wdsf : {true, false}) {
            Veranstaltung w = v;
            Turnier &t = w.turniere[0];
            if (wdsf)
                t.turnierform = "WDSF World Open";
            Runde &r = t.runden[0];
            for (TanzWertungen &tanz : r.wertungen)
                for (std::size_t s = 0; s < tanz.size(); ++s)
                    for (int &platz : tanz[s])
                        platz = static_cast<int>(s) + 1;
            const int n = static_cast<int>(r.startnummern.size());
            r.ausfaelle.push_back({r.startnummern[0], static_cast<int>(r.wertungen.size()), Ausfallart::Disqualifikation, false, "Test", {}});
            const auto platz = [&](const Abschnitt &a, int nummer) {
                qsizetype nr = -1, pl = -1;
                for (qsizetype i = 0; i < a.spalten.size(); ++i) {
                    if (a.spalten[i].titel == QStringLiteral("Nr."))
                        nr = i;
                    if (a.spalten[i].titel == QStringLiteral("Platz"))
                        pl = i;
                }
                for (const Zeile &z : a.zeilen)
                    if (nr >= 0 && pl >= 0 && z.zellen[nr].toInt() == nummer)
                        return z.zellen[pl];
                return QString();
            };
            const Dokument liste = ergebnisliste(w, 0);
            const Dokument tabelle = erzeuge(w, {Liste::Wertungstabelle, 0, 0});
            QVERIFY2(liste.fehler.isEmpty(), qPrintable(liste.fehler));
            QVERIFY2(tabelle.fehler.isEmpty(), qPrintable(tabelle.fehler));
            const QString dq = wdsf ? QStringLiteral("%1. D").arg(n) : QStringLiteral("D");
            QCOMPARE(platz(liste.abschnitte[0], r.startnummern[0]), dq);
            QCOMPARE(platz(tabelle.abschnitte.back(), r.startnummern[0]), dq);
            for (int i = 1; i < n; ++i) {
                const QString soll = QStringLiteral("%1.").arg(wdsf ? i : i + 1);
                QCOMPARE(platz(liste.abschnitte[0], r.startnummern[static_cast<std::size_t>(i)]), soll);
                QCOMPARE(platz(tabelle.abschnitte.back(), r.startnummern[static_cast<std::size_t>(i)]), soll);
            }
            // Neue Listen: derselbe Platz
            const Dokument matrix = erzeuge(w, {Liste::WertungstabelleGesamt, 0, 0});
            qsizetype sp = 0;
            while (sp < matrix.abschnitte[0].spalten.size() && matrix.abschnitte[0].spalten[sp].titel.toInt() != r.startnummern[0])
                ++sp;
            for (const Zeile &z : matrix.abschnitte[0].zeilen)
                if (z.zellen[0] == QStringLiteral("Platz von"))
                    QCOMPARE(z.zellen[sp], wdsf ? QStringLiteral("%1 D").arg(n) : QStringLiteral("D"));
            const Dokument einzeln = erzeuge(w, {Liste::IndividuelleWertungen, 0, 0});
            for (const Abschnitt &a : einzeln.abschnitte)
                if (a.ueberschrift.startsWith(QStringLiteral("%1)").arg(r.startnummern[0])))
                    QVERIFY(a.kopfzeilen.contains(QStringLiteral("Platz: ") + dq));
            const Dokument nachLtv = erzeuge(w, {Liste::ErgebnisNachLtv, 0, 0}); // muss die Schleife überleben
            for (const Zeile &z : nachLtv.abschnitte[0].zeilen)
                if (z.zellen[0].toInt() == r.startnummern[0])
                    QCOMPARE(z.zellen.last(), dq);
            const QString hinweise = liste.abschnitte[0].hinweise.join(u' ');
            QCOMPARE(hinweise.contains(QStringLiteral("letzter Platz der Runde")), wdsf);
            QCOMPARE(hinweise.contains(QStringLiteral("TSO C 19.1")), !wdsf);
        }
    }

    void ergebnislisteStimmtMitSkating()
    {
        const Dokument d = ergebnisliste(v, 0);
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.liste, QStringLiteral("Ergebnisliste"));
        QCOMPARE(d.datum, QStringLiteral("19.12.2026"));
        QCOMPARE(d.turnier, QStringLiteral("Hgr. C Standard"));
        QCOMPARE(d.abschnitte.size(), 1);

        const Runde &r = v.turniere[0].runden[0];
        const Endergebnis e = werteEndrunde(r.wertungen);
        const Abschnitt &a = d.abschnitte[0];
        QCOMPARE(a.zeilen.size(), 6);
        // Spalten: Platz, Nr., Paar, Verein, 5 Tänze, Summe, Regel, Geschl. (C 16.2.2)
        QCOMPARE(a.spalten.size(), 12);
        QCOMPARE(a.spalten.back().titel, QStringLiteral("Geschl."));

        double vorher = 0;
        bool regel10oder11 = false;
        for (const Zeile &z : a.zeilen) {
            const int nummer = z.zellen[1].toInt();
            const auto i = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), nummer)
                                                    - r.startnummern.begin());
            QVERIFY(i < r.startnummern.size());
            const Endplatz &p = e.plaetze[i];
            QVERIFY(p.platz >= vorher);
            vorher = p.platz;
            if (!p.geteilt)
                QCOMPARE(z.zellen[0], zahl(p.platz) + u'.');
            else
                QVERIFY(z.zellen[0].contains(u'–'));
            for (int t = 0; t < 5; ++t)
                QCOMPARE(z.zellen[4 + t], zahl(e.tanzplaetze[t][i]));
            QCOMPARE(z.zellen[9], zahl(p.summe));
            if (p.regel != 9) {
                regel10oder11 = true;
                QCOMPARE(z.zellen[10], QStringLiteral("R%1").arg(p.regel) + (p.geteilt ? " geteilt" : ""));
            } else {
                QVERIFY(z.zellen[10].isEmpty() || p.geteilt);
            }
            // C 16.2.2: schlechtere, nicht gleiche Plätze unter 6 Finalisten
            int schlechter = 0;
            for (const Endplatz &o : e.plaetze)
                schlechter += o.platz > p.platz;
            QCOMPARE(z.zellen[11], QString::number(schlechter));
        }
        QVERIFY2(regel10oder11, "Testdaten sollen Regel 10/11 auslösen");
        QVERIFY(a.hinweise.join(u' ').contains(QStringLiteral("Regel 1")));
        // Paar mit Startnummer 11 gewinnt alle Tänze
        QCOMPARE(a.zeilen[0].zellen[1], QStringLiteral("11"));
        QCOMPARE(a.zeilen[0].zellen[2], QStringLiteral("Jürgen Müller / Käthe Böhm"));
    }

    // Formation mit Großem und Kleinem Finale: beide in der Ergebnisliste, das
    // Kleine mit den Plätzen dahinter; „weiter“ meint das Große Finale.
    void ergebnislisteFormation()
    {
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        t.wettbewerbsart = "Formation";
        t.turnierform = "LT";
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "Regionalliga";
        t.taenze = {"Vortrag"};
        for (int i = 1; i <= 6; ++i) {
            Wertungsrichter w;
            w.id = i;
            w.kennung = std::string(1, static_cast<char>('A' + i - 1));
            v.wertungsrichter.push_back(w);
            t.wertungsrichterIds.push_back(i);
        }
        for (int nr = 1; nr <= 8; ++nr)
            meldePaar(v, t, nr, "", "", "", "", "Beispielclub " + std::to_string(nr), "Bayern", Anwesenheit::Anwesend);
        const Regelwerk &rw = tso("2027");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        const std::vector<int> summen{6, 6, 5, 4, 4, 3, 1, 1};
        for (std::size_t s = 0; s < 8; ++s)
            for (int w = 0; w < 6; ++w)
                t.runden[0].wertungen[0][s][static_cast<std::size_t>(w)] = w < summen[s] ? 1 : 0;
        QVERIFY2(legeNaechsteRundeAn(t, 0, 5, Rundenart::Endrunde, rw, &f), f.c_str());
        t.runden[1].wertungen = {{{2, 2, 2, 2, 1, 1}, {1, 1, 1, 1, 2, 2}, {3, 3, 3, 3, 3, 3}}};
        t.runden[2].wertungen = {{std::vector<int>(6, 1), std::vector<int>(6, 2), std::vector<int>(6, 3), std::vector<int>(6, 4),
                                  std::vector<int>(6, 5)}};
        v.turniere.push_back(t);

        const Dokument d = ergebnisliste(v, 0);
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.abschnitte.size(), 2);
        QCOMPARE(d.abschnitte[0].ueberschrift, QStringLiteral("Großes Finale"));
        QCOMPARE(d.abschnitte[1].ueberschrift, QStringLiteral("Kleines Finale"));
        QStringList plaetze;
        for (const Abschnitt &a : d.abschnitte)
            for (const Zeile &z : a.zeilen)
                plaetze << z.zellen[0] + u'/' + z.zellen[1]; // Platz/Nr.
        QCOMPARE(plaetze, (QStringList{"1./1", "2./2", "3./3", "4./4", "5./5", "6./7", "7./6", "8./8"}));
        // MT3-7: Auf der Siegerehrungsliste steht auch das Kleine Finale.
        const Dokument se = siegerehrungsliste(v, 0, true);
        QVERIFY2(se.fehler.isEmpty(), qPrintable(se.fehler));
        QCOMPARE(se.abschnitte[0].zeilen.size(), 8);

        // Turnierbericht: wer in welchen Runden getanzt hat (TSO G I 11.11); Nr. 1 tauscht im Finale, Nr. 2 ist nicht erfasst
        {
            Veranstaltung w = v;
            Starter &s = *findeStarter(w, w.turniere[0].meldungen[0].starterId);
            s.art = StarterArt::Team;
            s.teamname = "Beispielclub 1 A";
            s.aufstellung = {{{"Max", "Muster", "DE1", "101"}, "m", "GER", true},
                             {{"Erika", "Muster", "DE2", "102"}, "w", "GER", true},
                             {{"Udo", "Ersatz", "DE3", "103"}, "m", "AUT", false},
                             {{"Ida", "Bank", "DE4", "104"}, "w", "GER", false}};
            const int finale = static_cast<int>(getanzteRunden(w.turniere[0], 1).back());
            setzeStartende(w, w.turniere[0], finale, s.id, {"DE2", "DE3"});
            const auto teil = [](const Dokument &b, const QString &anfang) {
                for (const Abschnitt &a : b.abschnitte)
                    if (a.ueberschrift.startsWith(anfang))
                        return a;
                return Abschnitt{};
            };
            const Abschnitt a = teil(turnierbericht(w, 0), QStringLiteral("Eingesetzte Aktive: Nr. 1 "));
            QCOMPARE(a.zeilen.size(), 3); // ohne Ida Bank
            QCOMPARE(a.zeilen[0].zellen, (QStringList{"Ersatz, Udo / AUT (m)", "DE3", "Großes Finale"}));
            QCOMPARE(a.zeilen[1].zellen, (QStringList{"Muster, Erika / GER (w)", "DE2", "alle"}));
            QCOMPARE(a.zeilen[2].zellen[2], QStringLiteral("Vorrunde"));
            QVERIFY(a.hinweise.isEmpty());
            QVERIFY(teil(turnierbericht(w, 0), QStringLiteral("Eingesetzte Aktive: Nr. 2 ")).hinweise.value(0).startsWith(QStringLiteral("Aktive nicht erfasst: ")));
            QCOMPARE(teil(turnierbericht(w, 0, DruckSprache::Englisch), QStringLiteral("Dancers used: No. 1 ")).zeilen.size(), 3);
        }

        // Trickbegrenzung (G I 8.3.1): Probe, Verwarnung, Disqualifikation in Ergebnisliste und Turnierbericht
        QVERIFY(!::textabzug(turnierbericht(v, 0)).contains(QStringLiteral("Trickbegrenzung")));
        Turnier &x = v.turniere[0];
        setzeTrickvermerk(x, kTrickProbe, 3, false);
        setzeTrickvermerk(x, 0, 6, false);
        setzeTrickvermerk(x, 1, 6, false); // zweiter Verstoß, noch dazu im Kleinen Finale: Hinweis
        setzeTrickvermerk(x, 2, 5, true);
        const QStringList soll{"Nr. 3 (Probe): Verwarnung wegen Trickbegrenzung", "Nr. 6 (Vorrunde): Verwarnung wegen Trickbegrenzung",
                               "Nr. 6 (Kleines Finale): Verwarnung wegen Trickbegrenzung", "Nr. 5 (Großes Finale): Disqualifikation wegen Trickbegrenzung"};
        const auto abschnitt = [](const Dokument &dok, const QString &titel) {
            for (const Abschnitt &a : dok.abschnitte)
                if (a.ueberschrift == titel)
                    return a.kopfzeilen;
            return QStringList();
        };
        QCOMPARE(abschnitt(ergebnisliste(v, 0), QStringLiteral("Vermerke der Turnierleitung (Trickbegrenzung)")), soll);
        const QStringList b = abschnitt(turnierbericht(v, 0), QStringLiteral("Trickbegrenzung (Turnierleitung)"));
        QCOMPARE(b.mid(0, 4), soll);
        QCOMPARE(b.size(), 5);
        QVERIFY(b[4].startsWith(QStringLiteral("Hinweis: Startnummer 6: ")));
        leereFehlendeDruckuebersetzungen();
        const QString en = ::textabzug(turnierbericht(v, 0, DruckSprache::Englisch), false);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        QVERIFY(en.contains(QStringLiteral("(rehearsal): warning for trick restrictions")));
        QVERIFY(en.contains(QStringLiteral("disqualification for trick restrictions")));
        QVERIFY(!en.contains(QStringLiteral("Trickbegrenzung")));

        Druckauftrag q;
        q.liste = Liste::QualifiziertePaare;
        q.turnierIndex = 0;
        q.rundenIndex = 0;
        const Dokument w = erzeuge(v, q);
        QVERIFY2(w.fehler.isEmpty(), qPrintable(w.fehler));
        QVERIFY2(w.abschnitte[0].ueberschrift.contains("Große"), qPrintable(w.abschnitte[0].ueberschrift));
        QCOMPARE(w.abschnitte[0].zeilen.size(), 5);
    }

    void wertungstabelleInhalt()
    {
        const Dokument d = wertungstabelle(v, 0);
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.abschnitte.size(), 6); // 5 Tänze + Gesamtergebnis
        const Abschnitt &lw = d.abschnitte[0];
        QCOMPARE(lw.ueberschrift, QStringLiteral("Langsamer Walzer"));
        // Nr., 5 WR, 6 Mehrheitsspalten („1.“, „1.–2.“ …), Platz, Summe
        QCOMPARE(lw.spalten.size(), 14);
        QCOMPARE(lw.spalten[6].titel, QStringLiteral("1."));
        QCOMPARE(lw.spalten[7].titel, QStringLiteral("1.–2."));
        QCOMPARE(lw.spalten.last().titel, QStringLiteral("Summe"));
        // Startnummer 15 im LW: WR B gab Platz 6
        const Zeile &z15 = lw.zeilen[4];
        QCOMPARE(z15.zellen[0], QStringLiteral("15"));
        QCOMPARE(z15.zellen.mid(1, 5), QStringList({"5", "6", "5", "5", "5"}));
        QCOMPARE(z15.zellen[12], QStringLiteral("5."));
        QCOMPARE(z15.zellen.last(), QStringLiteral("5")); // laufende Summe der Tanzplätze
        // Mehrheitsspalten: 1 bis 1–4 null, 1–5 vier WR
        QCOMPARE(z15.zellen[6 + 4], QStringLiteral("4"));

        const Endergebnis e = werteEndrunde(v.turniere[0].runden[0].wertungen);
        const Abschnitt &g = d.abschnitte.last();
        QCOMPARE(g.zeilen.size(), 6);
        int hervorgehoben = 0;
        for (const auto &z : g.zeilen)
            hervorgehoben += z.hervorheben;
        int entschieden = 0;
        for (const auto &p : e.plaetze)
            entschieden += p.regel != 9 || p.geteilt;
        QCOMPARE(hervorgehoben, entschieden);
    }

    void pdfErgebnisliste()
    {
        const QString pfad = dir.filePath("ergebnisliste.pdf");
        QString fehler;
        const int seiten = speicherePdf(ergebnisliste(v, 0), pfad, &fehler);
        QVERIFY2(seiten > 0, qPrintable(fehler));
        QCOMPARE(seiten, 1);
        pruefePdf(pfad, seiten);
    }

    void pdfWertungstabelle()
    {
        const QString pfad = dir.filePath("wertungstabelle.pdf");
        const int seiten = speicherePdf(wertungstabelle(v, 0), pfad);
        QCOMPARE(seiten, 2); // 5 Tanztabellen + Gesamtergebnis, Blöcke nicht zerrissen
        pruefePdf(pfad, seiten);
    }

    void pdfStartlisteMitUmbruch()
    {
        const Dokument d = startliste(v, 1);
        QVERIFY(d.fehler.isEmpty());
        QCOMPARE(d.abschnitte[0].zeilen.size(), 60);
        QVERIFY(d.abschnitte[0].zeilen[7].zellen[1].endsWith(QStringLiteral("(entschuldigt)")));
        QCOMPARE(d.abschnitte[0].hinweise[0], QStringLiteral("60 Paare gemeldet, davon 1 entschuldigt."));
        const QString pfad = dir.filePath("startliste.pdf");
        const int seiten = speicherePdf(d, pfad);
        QCOMPARE(seiten, 2);
        pruefePdf(pfad, seiten);

        // Dieselbe Funktion auf einem QPrinter (hier mit PDF-Ausgabe).
        QPrinter drucker(QPrinter::HighResolution);
        drucker.setOutputFormat(QPrinter::PdfFormat);
        const QString pfad2 = dir.filePath("startliste-drucker.pdf");
        drucker.setOutputFileName(pfad2);
        QCOMPARE(drucke(d, drucker), seiten);
        pruefePdf(pfad2, seiten);
    }

    void fehlerfaelle()
    {
        const Dokument ohneEndrunde = ergebnisliste(v, 1);
        QVERIFY(!ohneEndrunde.fehler.isEmpty());
        QString fehler;
        QCOMPARE(speicherePdf(ohneEndrunde, dir.filePath("x.pdf"), &fehler), -1);
        QCOMPARE(fehler, ohneEndrunde.fehler);
        QVERIFY(!startliste(v, 5).fehler.isEmpty());
        QVERIFY(!wertungstabelle(v, -1).fehler.isEmpty());

        Veranstaltung kaputt = v;
        kaputt.turniere[0].runden[0].wertungen[1][0][2] = 2; // Platz 2 doppelt
        QVERIFY(wertungstabelle(kaputt, 0).fehler.contains(QStringLiteral("unvollständig")));
    }

    void erzeugeNachAuftrag()
    {
        QCOMPARE(erzeuge(v, {Liste::Startliste, 1}).liste, QStringLiteral("Startliste"));
        QCOMPARE(erzeuge(v, {Liste::Wertungstabelle, 0}).liste, listenName(Liste::Wertungstabelle));
    }

    // --- Katalog und Verfügbarkeit ---------------------------------------

    void katalog()
    {
        QSet<QString> kennungen;
        for (const auto &e : listenkatalog()) {
            QVERIFY(!kennungen.contains(e.kennung));
            kennungen.insert(e.kennung);
            QVERIFY(QRegularExpression(QStringLiteral("^[a-z-]+$")).match(e.kennung).hasMatch());
            QCOMPARE(eintrag(e.liste).name, e.name);
        }
        // 4 Ergebnislisten + Turnierbericht, Startliste mit Ergebnis, Wertungstabelle
        // gesamt, Qualifikationsübersicht, Deckblatt, Urkunden, Startnummern,
        // Stichrunden-Zettel und -Wertung, AJS-Zettel, -Ergebnis, -Einzelwertungen und -Abweichungen
        // + Siegerehrungsliste (Turnier), Vorstellungsliste (Runde), Medaillenspiegel (Veranstaltung)
        // + individuelle Wertungen, vorläufige und Skating-Wertungstabelle, Ergebnis nach LTV,
        // WDSF-Turnierbericht (Turnier), ausgefüllte Wertungsrichterzettel (Runde)
        QCOMPARE(listenDerEbene(Ebene::Turnier).size(), 28); // dazu: Punkte und Aufstieg
        QCOMPARE(listenDerEbene(Ebene::Runde).size(), 10); // dazu: Zugeloste Partner
        QCOMPARE(listenDerEbene(Ebene::Veranstaltung).size(), 13);  // dazu: Check-in-Liste mit Codes, Startgeld-Abrechnung, Zeitplan, errechnete Kombination
    }

    void rundenauswahl()
    {
        const Veranstaltung w = mitRunden();
        const auto r = rundenEintraege(w.turniere[0], tso());
        QCOMPARE(r.size(), std::size_t(2));
        QCOMPARE(r[0].name, QStringLiteral("Vorrunde"));
        QCOMPARE(r[1].name, QStringLiteral("Endrunde"));
        QVERIFY(!r[1].geplant);
        // Ohne Endrunde: geplant laut Rundenvorschlag
        Veranstaltung ohne = w;
        ohne.turniere[0].runden.pop_back();
        const auto g = rundenEintraege(ohne.turniere[0], tso());
        QVERIFY(g.size() >= 2);
        QVERIFY(g.back().geplant);
        QCOMPARE(g.back().name, QStringLiteral("Endrunde"));
        QCOMPARE(g.back().index, static_cast<int>(g.size()) - 1);
        // 50 Paare: Vorrunde, Zwischenrunde(n), Endrunde – Namen nummeriert
        Turnier gross;
        for (int i = 0; i < 50; ++i) {
            Meldung m;
            m.startnummer = i + 1;
            gross.meldungen.push_back(m);
        }
        const auto p = rundenEintraege(gross, tso());
        QVERIFY(p.size() >= 3);
        QCOMPARE(p[1].name, QStringLiteral("1. Zwischenrunde"));
        QVERIFY(p.front().geplant);
    }

    // Team Match: eine Zeile je Auftritt, eine Spalte je Mannschaft; das Ergebnis nennt die Notensumme. Hip Hop: fünf Spalten.
    void teamMatchUndFuenfWerte()
    {
        const Regelwerk *regeln = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(regeln);
        for (const bool team : {true, false}) {
            Veranstaltung v;
            v.datumVon = "2027-02-01";
            v.regelwerk.wdsf = "2027";
            Turnier t;
            t.id = 1;
            t.titel = "Probe";
            t.zulassung = "WDSF";
            t.startgruppe = "Adult";
            t.wettbewerbsart = team ? "Team Match" : "Hip Hop Choreography Duo";
            t.turnierart = team ? "Latein" : "Hip Hop Choreography";
            const Wettbewerbsart *art = regeln->wettbewerbsart(t.wettbewerbsart);
            QVERIFY(art);
            t.turnierform = art->turnierformen.front().kuerzel;
            t.taenze = art->taenzeFuer(t.turnierart, "", t.startgruppe);
            const int wr = team ? 3 : 7;
            for (int i = 1; i <= wr; ++i) {
                v.wertungsrichter.push_back({i, std::string(1, static_cast<char>('A' + i - 1)), "WR " + std::to_string(i), {}, {}});
                t.wertungsrichterIds.push_back(i);
            }
            for (int nr = 11; nr <= 12; ++nr)
                meldePaar(v, t, nr, "Max", "Muster", "Erika", "Beispiel", "TSC Erfunden", "TBW", Anwesenheit::Anwesend);
            std::string f;
            QVERIFY2(legeErsteRundeAn(t, true, *regeln, &f), f.c_str());
            Runde &r = t.runden[0];
            if (!team)
                r.ajs.toleranz = 100;
            for (int tanz = 0; tanz < static_cast<int>(t.taenze.size()); ++tanz)
                for (int nr : {11, 12})
                    for (int id = 1; id <= wr; ++id)
                        setzeAjsWerte(r.ajs, tanz, nr, id, team ? std::vector<int>{nr == 11 ? 200 : 150} : std::vector<int>(5, nr == 11 ? 900 : 800));
            v.turniere = {t};
            const Dokument zettel = erzeuge(v, {Liste::AjsZettel, 0, 0});
            QVERIFY2(zettel.fehler.isEmpty(), qPrintable(zettel.fehler));
            QCOMPARE(zettel.abschnitte[0].zeilen.size(), team ? 20 : 2);
            QVERIFY2(zettel.abschnitte[0].spalten.size() >= (team ? 3 : 6), qPrintable(QString::number(zettel.abschnitte[0].spalten.size())));
            const Dokument e = erzeuge(v, {Liste::AjsErgebnis, 0, 0});
            QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
            QCOMPARE(e.abschnitte[0].zeilen.size(), 2);
            QCOMPARE(e.abschnitte[0].zeilen[0].zellen.value(1), team ? QStringLiteral("12") : QStringLiteral("11"));
            if (team) // 20 Auftritte × 3 Wertungsrichter × 1,5
                QVERIFY2(texte(e).join(u'|').contains(QStringLiteral("90")), qPrintable(texte(e).join(u'|')));
            const Dokument einzeln = erzeuge(v, {Liste::AjsEinzelwertungen, 0, 0});
            QVERIFY2(einzeln.fehler.isEmpty(), qPrintable(einzeln.fehler));
            // OP-4, MT3-5: Nach einer Auswahlrunde stehen Punkte (nicht 0,000) unter „Punkte“; ein Freilos zählt eigens.
            Veranstaltung z = v;
            Turnier &u = z.turniere[0];
            u.runden[0].art = Rundenart::Zwischenrunde;
            u.runden[0].phase.clear();
            u.runden[0].phasentyp.reset();
            u.runden[0].zuQualifizieren = u.runden[0].schnitt = 1;
            u.runden[0].beendet = "2026-12-20T10:00:00";
            const int sieger = team ? 12 : 11;
            Runde folge = u.runden[0];
            folge.art = Rundenart::Endrunde;
            folge.beendet.clear();
            folge.ajs.wertungen.clear();
            folge.startnummern = {sieger, 13};
            meldePaar(z, u, 13, "Max", "Muster", "Erika", "Beispiel", "TSC Erfunden", "TBW", Anwesenheit::Anwesend);
            u.runden.push_back(folge);
            const Dokument q = erzeuge(z, {Liste::QualifiziertePaare, 0, 0});
            QVERIFY2(q.fehler.isEmpty(), qPrintable(q.fehler));
            QCOMPARE(q.abschnitte[0].spalten.last().titel, QStringLiteral("Punkte"));
            QVERIFY2(q.abschnitte[0].zeilen[0].zellen.last() != QStringLiteral("0,000") && q.abschnitte[0].zeilen[0].zellen.last().contains(u','),
                     qPrintable(q.abschnitte[0].zeilen[0].zellen.last()));
            QCOMPARE(q.abschnitte[0].zeilen[1].zellen.last(), QStringLiteral("Freilos"));
            const QString hinweise = q.abschnitte[0].hinweise.join(u'|');
            QVERIFY2(hinweise.startsWith(QStringLiteral("1 von 2 ")) && hinweise.contains(QStringLiteral("Dazu 1 mit Freilos.")), qPrintable(hinweise));
            const Dokument qu = erzeuge(z, {Liste::Qualifikationsuebersicht, 0, -1});
            QVERIFY2(qu.fehler.isEmpty(), qPrintable(qu.fehler));
            QCOMPARE(qu.abschnitte[0].spalten[3].titel, QStringLiteral("Punkte"));
            QVERIFY2(!qu.abschnitte[0].zeilen[0].zellen[3].startsWith(u'0') && qu.abschnitte[0].zeilen[0].zellen[3].contains(u','),
                     qPrintable(qu.abschnitte[0].zeilen[0].zellen[3]));
        }
    }

    // Prüfrunde 2026-12-31, DTV-1/AA-1: Die Tabelle zeigte die Plätze vom Zettel, gerechnet wird aber mit Lift und Ausfall. Majorität
    // und Platz passten so nicht zu den Zahlen daneben.
    void wertungstabelleMitLiftUndAusfall()
    {
        Veranstaltung w = mitRunden();
        Turnier &t = w.turniere[0];
        Runde &r = t.runden[1];
        const auto nachruecken = [&r](std::size_t tanz, std::size_t wr, std::size_t ohne) { // „ohne“ hat keinen Platz auf dem Zettel
            int platz = 0;
            for (std::size_t i = 0; i < r.startnummern.size(); ++i)
                r.wertungen[tanz][i][wr] = i == ohne ? 0 : ++platz;
        };
        for (int id = 1; id <= 3; ++id) {
            r.lifts.push_back({100, "Langsamer Walzer", id});
            nachruecken(0, static_cast<std::size_t>(id - 1), 0);
        }
        r.ausfaelle.push_back({102, 2, Ausfallart::Aufgabe, {}, {}});
        for (std::size_t tanz = 2; tanz < 5; ++tanz)
            for (std::size_t wr = 0; wr < 5; ++wr)
                nachruecken(tanz, wr, 2);
        const auto wirksam = werteEndrundeImTurnier(t, r).wertungen;
        QVERIFY(wirksam != r.wertungen);
        const Dokument d = erzeuge(w, {Liste::Wertungstabelle, 0, 1});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        for (int tanz = 0; tanz < 5; ++tanz)
            for (const Zeile &z : d.abschnitte[tanz].zeilen) {
                const auto i = std::find(r.startnummern.begin(), r.startnummern.end(), z.zellen[0].toInt()) - r.startnummern.begin();
                int einsen = 0;
                for (int k = 0; k < 5; ++k) {
                    QCOMPARE(z.zellen[1 + k].toInt(), wirksam[static_cast<std::size_t>(tanz)][static_cast<std::size_t>(i)][static_cast<std::size_t>(k)]);
                    einsen += z.zellen[1 + k].toInt() <= 1;
                }
                // Spalte „1.“ zählt genau die Einsen, die in der Zeile stehen.
                const QString eins = z.zellen[6].section(u' ', 0, 0);
                QCOMPARE(eins == QStringLiteral("–") ? 0 : eins.toInt(), einsen);
            }
    }

    // Prüfrunde 2026-12-31, AA-2: Der Grund einer Disqualifikation und eines Abzugs hing mit der Ergebnisliste aus.
    void ajsErgebnisOhneBegruendungen()
    {
        Veranstaltung v;
        v.datumVon = "2027-02-01";
        v.regelwerk.wdsf = "2027";
        Turnier t;
        t.id = 1;
        t.zulassung = "WDSF";
        t.turnierform = "WDSF WM";
        t.taenze = {"Samba"};
        for (int i = 1; i <= 3; ++i) {
            v.wertungsrichter.push_back({i, std::string(1, static_cast<char>('A' + i - 1)), "WR " + std::to_string(i), {}, {}});
            t.wertungsrichterIds.push_back(i);
        }
        Runde r;
        r.art = Rundenart::Endrunde;
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs.regeln = ajs24Regeln();
        r.ajs.regeln.abzug = "chairperson";
        r.ajs.kriterien = 1;
        r.ajs.gruppen = {{1, 2, 3}};
        r.ajs.tanzarten = {AjsTanzart::Gruppe};
        for (int nr = 11; nr <= 13; ++nr) {
            meldePaar(v, t, nr, "Max", "Muster", "Erika", "Beispiel", "TSC Erfunden", "TBW", Anwesenheit::Anwesend);
            r.startnummern.push_back(nr);
            for (int id = 1; id <= 3; ++id)
                setzeAjsWerte(r.ajs, 0, nr, id, {900 - 10 * nr});
        }
        r.ausfaelle.push_back({13, 0, Ausfallart::Disqualifikation, {}, "Beschimpfung erfunden"});
        r.ajs.abzuege.push_back({});
        r.ajs.abzuege.back().startnummer = 12;
        r.ajs.abzuege.back().tausendstel = 500;
        r.ajs.abzuege.back().grund = "Kostüm erfunden";
        t.runden = {r};
        v.turniere = {t};
        const QString aushang = texte(erzeuge(v, {Liste::AjsErgebnis, 0, 0})).join(u'|');
        QVERIFY2(aushang.contains(QStringLiteral("disqualifiziert")), qPrintable(aushang));
        QVERIFY2(!aushang.contains(QStringLiteral("Beschimpfung")) && !aushang.contains(QStringLiteral("Kostüm")), qPrintable(aushang));
        // Prüfrunde 2026-12-31, AA-6: Platz wie in der Ergebnisliste, „3. D“ statt „–“.
        for (const auto &[sprache, soll] : {std::pair{DruckSprache::Deutsch, QStringLiteral("3. D")}, {DruckSprache::Englisch, QStringLiteral("3 DQ")}}) {
            Druckauftrag a{Liste::AjsErgebnis, 0, 0};
            a.sprache = sprache;
            const Dokument d = erzeuge(v, a);
            QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
            QCOMPARE(d.abschnitte[0].zeilen.last().zellen[1], QStringLiteral("13"));
            QCOMPARE(d.abschnitte[0].zeilen.last().zellen[0], soll);
        }
        // Intern bleibt er stehen.
        const auto intern = ajsVermerke(v.turniere[0], v.turniere[0].runden[0], v.wertungsrichter);
        QVERIFY(std::any_of(intern.begin(), intern.end(), [](const std::string &s) { return s.find("Beschimpfung") != std::string::npos; }));
        // Der Abzug ist seit 2027-01-01 überall ausgeblendet, auch hier.
        QVERIFY(std::none_of(intern.begin(), intern.end(), [](const std::string &s) { return s.find("Abzug") != std::string::npos; }));
    }

    // Prüfrunde 2026-12-31, AA-3: Urkunden mit „1.–2. Platz“, obwohl die Stichrunde angesetzt, aber noch nicht getanzt war.
    void urkundenErstNachDerStichrunde()
    {
        Veranstaltung w = mitRunden();
        geteilterPlatz(w, 0);
        Turnier &t = w.turniere[0];
        Urkundenauftrag a;
        QVERIFY(urkunden(w, a).fehler.isEmpty()); // geteilt und keine Stichrunde angesetzt
        t.stichrunden = {stichrundeMit(t, Stichrundenzweck::PlatzEins, 100, 101, 1, 2, false)};
        QVERIFY(urkunden(w, a).fehler.isEmpty());
        for (auto &tanz : t.stichrunden[0].wertungen)
            for (auto &z : tanz)
                std::fill(z.begin(), z.end(), 0);
        const Dokument d = urkunden(w, a);
        QVERIFY2(d.fehler.contains(QStringLiteral("Stichrunde um Platz 1")), qPrintable(d.fehler));
        QVERIFY(d.freieSeiten.isEmpty());
    }

    // AJS 24: Zettel ohne Punktsumme, Ergebnis mit Kreuzen bzw. Plätzen, Einzelwertungen mit Wert und Kreuz oder Platz.
    void ajs24Listen()
    {
        Veranstaltung v;
        v.datumVon = "2027-02-01";
        v.regelwerk.wdsf = "2027";
        Turnier t;
        t.id = 1;
        t.titel = "Adult Latein";
        t.zulassung = "WDSF";
        t.turnierform = "WDSF WM";
        t.taenze = {"Samba"};
        for (int i = 1; i <= 3; ++i) {
            v.wertungsrichter.push_back({i, std::string(1, static_cast<char>('A' + i - 1)), "WR " + std::to_string(i), {}, {}});
            t.wertungsrichterIds.push_back(i);
        }
        for (int nr = 11; nr <= 13; ++nr)
            meldePaar(v, t, nr, "Max", "Muster", "Erika", "Beispiel", "TSC Erfunden", "TBW", Anwesenheit::Anwesend);
        Runde r;
        r.startnummern = {11, 12, 13};
        r.verfahren = Wertungsverfahren::Ajs;
        r.ajs.regeln = ajs24Regeln();
        r.ajs.kriterien = 1;
        r.ajs.gruppen = {{1, 2, 3}};
        r.ajs.tanzarten = {AjsTanzart::Gruppe};
        const int werte[3][3] = {{90, 91, 80}, {85, 70, 60}, {70, 75, 88}}; // [Paar][Wertungsrichter]
        for (int p = 0; p < 3; ++p)
            for (int id = 1; id <= 3; ++id)
                setzeAjsWerte(r.ajs, 0, 11 + p, id, {10 * werte[p][id - 1]});
        t.runden = {r};
        v.turniere = {t};
        for (const bool finale : {false, true}) {
            Runde &x = v.turniere[0].runden[0];
            x.art = finale ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
            x.zuQualifizieren = finale ? 0 : 2;
            const Dokument e = erzeuge(v, {Liste::AjsErgebnis, 0, 0});
            QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
            const auto &erg = e.abschnitte[0];
            QStringList kopf;
            for (const auto &s : erg.spalten)
                kopf << s.titel;
            QVERIFY2(kopf.contains(finale ? QStringLiteral("Summe") : QStringLiteral("Kreuze")) && !kopf.contains(QStringLiteral("Gesamt")),
                     qPrintable(kopf.join(u' ')));
            QStringList zeilen;
            for (const auto &z : erg.zeilen)
                zeilen << z.zellen.value(0) + u' ' + z.zellen.value(1) + u' ' + z.zellen.value(3) + u' ' + z.zellen.value(4);
            // Kreuze: 11 bekommt 3, 13 bekommt 2 (B und C), 12 eines. Plätze 11: 1 1 2, 12: 2 3 3, 13: 3 2 1.
            QCOMPARE(zeilen, finale ? (QStringList{"1. 11 1 1", "2. 13 2 2", "3. 12 3 3"}) : (QStringList{"1. 11 3 3", "2. 13 2 2", "3. 12 1 1"}));
            const QStringList einzeln = texte(erzeuge(v, {Liste::AjsEinzelwertungen, 0, 0}));
            QVERIFY2(einzeln.contains(finale ? QStringLiteral("8,8 (1)") : QStringLiteral("8,8 x")), qPrintable(einzeln.join(u'|')));
            const Dokument zettel = erzeuge(v, {Liste::AjsZettel, 0, 0});
            QVERIFY2(zettel.fehler.isEmpty(), qPrintable(zettel.fehler));
            QVERIFY(nichtVerfuegbar(v, {Liste::Wertungen, 0, 0}).contains(QStringLiteral("Einzelwertungen AJS")));
        }
        // Finale mit Solotanz: Startposition aus der gelosten Folge vor den vier Werten.
        {
            Veranstaltung w = v;
            Runde &f = w.turniere[0].runden[0];
            f.ajs.wertungen.clear();
            f.ajs.tanzarten = {AjsTanzart::Solo};
            QVERIFY(setzeSolofolgen(w.turniere[0], f, {{13, 11, 12}}, "2027-01-02T20:00:00"));
            const Dokument zettel = erzeuge(w, {Liste::AjsZettel, 0, 0});
            QVERIFY2(zettel.fehler.isEmpty(), qPrintable(zettel.fehler));
            QCOMPARE(zettel.abschnitte.size(), 3);
            const auto &ab = zettel.abschnitte[0];
            QCOMPARE(ab.spalten.size(), 6); // Nr., Position, TQ, MM, PS, CP
            QVERIFY2(ab.spalten[1].titel.endsWith(QStringLiteral(" Pos.")), qPrintable(ab.spalten[1].titel));
            QStringList positionen;
            for (const auto &z : ab.zeilen)
                positionen << z.zellen[0] + u' ' + z.zellen[1] + z.zellen[2];
            QCOMPARE(positionen, (QStringList{"11 2", "12 3", "13 1"}));
        }
        // Mit Folgerunde: Kreuze auch in den Listen, die es für Kreuzrunden gibt, und im Unterlagenpaket.
        Turnier &x = v.turniere[0];
        x.runden[0].art = Rundenart::Zwischenrunde;
        x.runden[0].zuQualifizieren = 2;
        Runde finale = x.runden[0];
        finale.art = Rundenart::Endrunde;
        finale.zuQualifizieren = 0;
        finale.startnummern = {11, 13};
        std::erase_if(finale.ajs.wertungen, [](const AjsEintrag &e) { return e.startnummer == 12; });
        x.runden.push_back(finale);
        const Dokument weiter = erzeuge(v, {Liste::QualifiziertePaare, 0, 0});
        QVERIFY2(weiter.fehler.isEmpty(), qPrintable(weiter.fehler));
        QCOMPARE(weiter.abschnitte[0].zeilen[0].zellen.last(), QStringLiteral("3"));
        QCOMPARE(weiter.abschnitte[0].zeilen[1].zellen.last(), QStringLiteral("2"));
        const Dokument uebersicht = erzeuge(v, {Liste::Qualifikationsuebersicht, 0, -1});
        QCOMPARE(uebersicht.abschnitte[0].zeilen[0].zellen.value(3), QStringLiteral("3"));
        const QString grund = nichtVerfuegbar(v, {Liste::Wertungstabelle, 0, -1});
        QVERIFY2(grund.contains(QStringLiteral("Einzelwertungen AJS")), qPrintable(grund));
        int ajs = 0;
        for (const Dokument &d : unterlagenpaket(v, 0))
            ajs += texte(d).join(u'|').contains(QStringLiteral("8,8 (1)")) || texte(d).join(u'|').contains(QStringLiteral("8,8 x")) || (!d.abschnitte.isEmpty() && d.abschnitte[0].ueberschrift == QStringLiteral("Ergebnis (absolute Wertung)"));
        QCOMPARE(ajs, 4);
    }

    void verfuegbarkeit()
    {
        const Veranstaltung w = mitRunden();
        auto grund = [&](Liste l, int runde, int turnier = 0) {
            Druckauftrag a;
            a.liste = l;
            a.turnierIndex = turnier;
            a.rundenIndex = runde;
            return nichtVerfuegbar(w, a);
        };
        for (Liste l : listenDerEbene(Ebene::Turnier)) {
            if (l == Liste::StichrundenZettel || l == Liste::Stichrundenwertung) {
                QVERIFY(grund(l, -1).contains(QStringLiteral("keine Stichrunde")));
                continue;
            }
            if (l == Liste::AjsZettel || l == Liste::AjsErgebnis || l == Liste::AjsEinzelwertungen || l == Liste::AjsAbweichungen) {
                QVERIFY(grund(l, -1).contains(QStringLiteral("absoluter Wertung")));
                continue;
            }
            if (l == Liste::WdsfPruefsummen) {
                QVERIFY(grund(l, -1).contains(QStringLiteral("nur bei WDSF-Turnieren")));
                continue;
            }
            if (l == Liste::Startbuchpunkte) { // geprüft in tst_startbuchpunkte
                QVERIFY(grund(l, -1).contains(QStringLiteral("keine Startbuchpunkte")));
                continue;
            }
            if (l == Liste::DigiAbgleich) { // hier alles vom Papier; geprüft in tst_digilisten
                QVERIFY(grund(l, -1).contains(QStringLiteral("digital abgegeben")));
                continue;
            }
            QVERIFY2(grund(l, -1).isEmpty(), qPrintable(listenName(l) + grund(l, -1)));
        }
        {
            // Stichrunde um Platz 1 (kern/stichrunde.h): Zettel je Wertungsrichter, Wertung, Turnierbericht.
            Veranstaltung s = w;
            geteilterPlatz(s, 0);
            Turnier &t = s.turniere[0];
            Stichrunde st;
            st.zweck = Stichrundenzweck::PlatzEins;
            st.startnummern = {t.runden.back().startnummern[0], t.runden.back().startnummern[1]};
            st.platzVon = 1;
            st.platzBis = 2;
            const auto &wr = t.wertungsrichterIds;
            st.wertungen.assign(t.taenze.size(), std::vector<std::vector<int>>(2, std::vector<int>(wr.size(), 0)));
            for (auto &tanz : st.wertungen) {
                std::fill(tanz[0].begin(), tanz[0].end(), 1);
                std::fill(tanz[1].begin(), tanz[1].end(), 2);
            }
            t.stichrunden.push_back(st);
            Druckauftrag a{Liste::StichrundenZettel, 0, 0};
            const Dokument z = erzeuge(s, a);
            QVERIFY2(z.fehler.isEmpty(), qPrintable(z.fehler));
            QCOMPARE(z.zettel.size(), static_cast<int>(wr.size() * t.taenze.size())); // je WR und Tanz ein Zettel
            QCOMPARE(z.zettel.front().nummern.size(), 2);
            a.liste = Liste::Stichrundenwertung;
            const Dokument e = erzeuge(s, a);
            QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
            QVERIFY(e.abschnitte.back().hinweise.join(QString()).contains(QStringLiteral("Stichrunde um Platz 1")));
            // Endrunde korrigiert, kein Gleichstand mehr: Die Stichrunde zählt nicht, beide Drucke sagen es.
            Veranstaltung k = s;
            k.turniere[0].runden[1] = w.turniere[0].runden[1];
            const Dokument alt = erzeuge(k, a);
            QVERIFY(alt.abschnitte.back().hinweise.join(QString()).contains(QStringLiteral("Zählt nicht")));
            QVERIFY(::textabzug(turnierbericht(k, 0)).contains(QStringLiteral("Zählt nicht")));
            const Dokument b = turnierbericht(s, 0);
            QVERIFY(std::any_of(b.abschnitte.begin(), b.abschnitte.end(),
                                [](const Abschnitt &x) { return x.ueberschrift == QStringLiteral("Stichrunden"); }));
            t.stichrunden.front().wertungen[0][0][0] = 0;
            QVERIFY(erzeuge(s, a).fehler.contains(QStringLiteral("nicht vollständig")));
        }
        for (Liste l : listenDerEbene(Ebene::Runde))
            if (l == Liste::Partnerliste) // geprüft in tst_tafarten
                QVERIFY(grund(l, 0).contains(QStringLiteral("keine Partner gelost")));
            else
                QVERIFY2(grund(l, 0).isEmpty(), qPrintable(listenName(l) + grund(l, 0)));
        for (Liste l : listenDerEbene(Ebene::Veranstaltung))
            if (l != Liste::Zeitplan // hier nichts eingeplant; geprüft in veranstaltungsweiteListen
                && l != Liste::ErrechneteKombinationen) // hier keine angelegt; geprüft in tst_errechnetekombination
                QVERIFY2(grund(l, -1, -1).isEmpty(), qPrintable(listenName(l) + grund(l, -1, -1)));
        // Endrunde: keine Auslosung gespeichert, keine Folgerunde
        QVERIFY(grund(Liste::Wertungsrichterzettel, 1).isEmpty());
        QVERIFY(grund(Liste::Wertungen, 1).isEmpty());
        QVERIFY(grund(Liste::AuslosungGruppen, 1).contains(QStringLiteral("keine Auslosung")));
        QVERIFY(grund(Liste::AuslosungPaare, 1).contains(QStringLiteral("keine Auslosung")));
        QVERIFY(grund(Liste::QualifiziertePaare, 1).contains(QStringLiteral("Endrunde")));
        QVERIFY(grund(Liste::AusgeschiedenePaare, 1).contains(QStringLiteral("Endrunde")));
        // geplante Runde, keine Runde gewählt
        QVERIFY(grund(Liste::Wertungsrichterzettel, 2).contains(QStringLiteral("geplant")));
        QVERIFY(grund(Liste::Wertungsrichterzettel, -1).contains(QStringLiteral("Runde")));
        // Vorrunde ohne Folgerunde
        Veranstaltung ohne = w;
        ohne.turniere[0].runden.pop_back();
        Druckauftrag a{Liste::QualifiziertePaare, 0, 0};
        QVERIFY(nichtVerfuegbar(ohne, a).contains(QStringLiteral("noch nicht angelegt")));
        a.liste = Liste::Ergebnisliste;
        a.rundenIndex = -1;
        QVERIFY(!nichtVerfuegbar(ohne, a).isEmpty());
        // Auslosung passt nicht mehr: Paar 113 fällt aus der Vorrunde
        Veranstaltung weg = w;
        weg.turniere[0].runden[0].startnummern.pop_back();
        for (auto &tanz : weg.turniere[0].runden[0].wertungen)
            tanz.pop_back();
        QVERIFY(nichtVerfuegbar(weg, {Liste::AuslosungGruppen, 0, 0}).contains(QStringLiteral("passt nicht")));
        QVERIFY(nichtVerfuegbar(weg, {Liste::Wertungsrichterzettel, 0, 0}).contains(QStringLiteral("passt nicht")));
        QVERIFY(hatAuslosung(weg.turniere[0].runden[0])); // markiert, nicht verworfen
        // Turnier 2: keine Meldungen, keine Runden
        QVERIFY(!grund(Liste::Startliste, -1, 1).isEmpty());
        // Gleichwertigkeit mit erzeuge für alle Kombinationen
        for (const auto &e : listenkatalog())
            for (int ti = -1; ti < 2; ++ti)
                for (int ri = -1; ri < 4; ++ri) {
                    const Druckauftrag x{e.liste, ti, ri};
                    const Dokument d = erzeuge(w, x);
                    QCOMPARE(nichtVerfuegbar(w, x), d.fehler);
                    if (d.fehler.isEmpty())
                        QVERIFY(!d.abschnitte.isEmpty() || !d.freieSeiten.isEmpty() || !d.zettel.isEmpty());
                }
    }

    // --- Inhalt je Liste -------------------------------------------------

    // DTV 4.4: Checksummenzettel werden nicht gedruckt (nur WDSF-Turniere kennen die Vereinbarung der Prüfsummen).
    void keinPruefsummenzettelBeimDtv()
    {
        const Veranstaltung w = mitRunden();
        for (const Listeneintrag &e : listenkatalog())
            if (e.name.contains(QRegularExpression(QStringLiteral("Pr[üu]fsumme|Checksum"), QRegularExpression::CaseInsensitiveOption)))
                QVERIFY2(!nichtVerfuegbar(w, {e.liste, 0, 0}).isEmpty(), qPrintable(e.name));
    }
    void korrigierteStartliste()
    {
        const Veranstaltung w = mitRunden();
        const Dokument d = erzeuge(w, {Liste::KorrigierteStartliste, 0});
        QCOMPARE(d.abschnitte.size(), 2);
        QCOMPARE(d.abschnitte[0].zeilen.size(), 14);
        QCOMPARE(d.abschnitte[1].zeilen.size(), 2);
        QCOMPARE(d.abschnitte[1].zeilen[0].zellen[3], QStringLiteral("entschuldigt"));
        QCOMPARE(d.abschnitte[1].zeilen[1].zellen[3], QStringLiteral("abgemeldet"));
        QCOMPARE(d.abschnitte[0].hinweise[0], QStringLiteral("14 von 16 gemeldeten Paaren starten."));
        // Unentschuldigt fehlende stehen ebenfalls darin (WDSF-Zertifizierung 3.13).
        Veranstaltung u = w;
        const auto erste = std::find_if(u.turniere[0].meldungen.begin(), u.turniere[0].meldungen.end(), [](const Meldung &m) { return startet(m); });
        erste->anwesenheit = Anwesenheit::FehltUnentschuldigt;
        const Dokument e = erzeuge(u, {Liste::KorrigierteStartliste, 0});
        QCOMPARE(e.abschnitte[1].zeilen.size(), 3);
        QVERIFY(std::any_of(e.abschnitte[1].zeilen.begin(), e.abschnitte[1].zeilen.end(), [](const auto &z) { return z.zellen[3].contains(QStringLiteral("unentschuldigt")); }));
    }

    // WDSF-Zertifizierung 3.7 und 3.8: aufsteigend nach Startnummer, wahlweise erst nach Gruppe.
    void wrZettelReihenfolge()
    {
        Veranstaltung w = mitRunden(14, 2);
        Druckauftrag a{.liste = Liste::Wertungsrichterzettel, .rundenIndex = 0};
        const auto zahlen = [](const QStringList &l) {
            std::vector<int> z;
            for (const QString &x : l)
                z.push_back(x.toInt());
            return z;
        };
        Dokument d = erzeuge(w, a);
        for (const WrZettel &z : d.zettel)
            QVERIFY(std::ranges::is_sorted(zahlen(z.nummern)));
        a.nachGruppen = true;
        d = erzeuge(w, a);
        QCOMPARE(d.zettel.size(), 5 * 5); // die Gruppen wechseln je Tanz: je Tanz ein Zettel
        for (const WrZettel &z : d.zettel) {
            // Die Reihenfolge nennt die Gruppen, der Zettel selbst nicht.
            const auto tanz = static_cast<std::size_t>(&z - d.zettel.constData()) % 5;
            std::vector<int> folge;
            for (std::vector<int> gruppe : w.turniere[0].runden[0].auslosung.gruppen[tanz]) {
                std::ranges::sort(gruppe);
                folge.insert(folge.end(), gruppe.begin(), gruppe.end());
            }
            QCOMPARE(zahlen(z.nummern), folge);
            QVERIFY(!std::ranges::is_sorted(folge));
            QVERIFY(z.hinweis.isEmpty());
            QCOMPARE(z.gruppenwechsel, QList<int>{static_cast<int>(w.turniere[0].runden[0].auslosung.gruppen[tanz][0].size())});
        }
        auto &g = w.turniere[0].runden[0].auslosung.gruppen;
        std::fill(g.begin(), g.end(), std::vector(g.front())); // überall dieselben Gruppen: ein Zettel genügt
        QCOMPARE(erzeuge(w, a).zettel.size(), 5);
        QCOMPARE(erzeuge(w, a).zettel[0].gruppenwechsel, QList<int>{static_cast<int>(g.front()[0].size())});
        // Drei Gruppen zu 15: Wechsel am Anfang der Blöcke
        const Veranstaltung gross = mitRunden(45, 3);
        const Dokument b = erzeuge(gross, a);
        QCOMPARE(b.zettel[0].gruppenwechsel, (QList<int>{15, 30}));
        Druckstatistik st;
        QPdfWriter pdf(dir.filePath(QStringLiteral("wr-gruppen.pdf")));
        pdf.setResolution(300);
        QVERIFY(drucke(b, pdf, &st) > 0);
        QCOMPARE(st.gekuerzteZahlen, 0);
        a.nachGruppen = false;
        QVERIFY(erzeuge(gross, a).zettel[0].gruppenwechsel.isEmpty());
    }

    void wrZettelKreuzrunde()
    {
        Veranstaltung w = mitRunden(14, 2);
        w.turniere[0].turnierNummer = "900001";
        w.wertungsrichter[2].verbandsId = "WR-TEST-3";
        const Dokument d = erzeuge(w, {Liste::Wertungsrichterzettel, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.runde, QStringLiteral("Vorrunde"));
        QVERIFY(d.abschnitte.isEmpty());
        QCOMPARE(d.zettel.size(), 5); // je WR ein Zettel mit allen Tänzen
        const WrZettel &z = d.zettel[2];
        QCOMPARE(z.kennzeile, QStringLiteral("900001 # 1 # WR-TEST-3"));
        QCOMPARE(z.kuerzel, QStringLiteral("C"));
        QCOMPARE(z.name, QStringLiteral("Richterin C. Erfunden"));
        QCOMPARE(z.position, 0); // Aufstellung nur in der Endrunde
        QVERIFY(z.summenzeile);
        QCOMPARE(z.paare, 14);
        QCOMPARE(z.seite, 1);
        QCOMPARE(z.runde, QStringLiteral("Vorrunde"));
        QCOMPARE(z.vorgabe, QStringLiteral("6 Kreuze"));
        QCOMPARE(z.taenze.size(), 5);
        QCOMPARE(z.nummern.size(), 14);
        // Gruppen und ihre Auslosung stehen nicht auf dem Zettel
        QVERIFY(z.hinweis.isEmpty() && z.eintraege.isEmpty());
        QVERIFY(!texte(d, true).join(u' ').contains(QStringLiteral("Gruppe")));
        // fehlende Turniernummer / Verbands-ID: Teil bleibt leer, nichts erfunden
        QCOMPARE(d.zettel[0].kennzeile, QStringLiteral("900001 # 1 # "));
        Veranstaltung ohne = w;
        ohne.turniere[0].turnierNummer.clear();
        QCOMPARE(erzeuge(ohne, {Liste::Wertungsrichterzettel, 0, 0}).zettel[2].kennzeile,
                 QStringLiteral(" # 1 # WR-TEST-3"));
        // ohne Auslosung derselbe Zettel
        ohne.turniere[0].runden[0].auslosung = {};
        const Dokument e = erzeuge(ohne, {Liste::Wertungsrichterzettel, 0, 0});
        QCOMPARE(e.zettel[2].nummern, z.nummern);
        QCOMPARE(e.zettel[2].taenze, z.taenze);
        // ohne Kreuzvorgabe: Leerfeld statt „0 Kreuze“
        ohne.turniere[0].runden[0].zuQualifizieren = 0;
        QVERIFY(erzeuge(ohne, {Liste::Wertungsrichterzettel, 0, 0}).zettel[0].vorgabe.contains(u'_'));
    }

    // Wer vor der Runde ausfällt oder gesperrt wird, steht nicht auf dem leeren Zettel und zählt nicht mit.
    void wrZettelOhneAusgefallene()
    {
        Veranstaltung w = mitRunden(14, 2);
        Runde &r = w.turniere[0].runden[0];
        Rundenausfall x;
        x.startnummer = 103;
        x.art = Ausfallart::NichtAngetreten;
        x.sperre = true;
        r.ausfaelle.push_back(x);
        Rundenausfall spaeter; // ab dem zweiten Tanz: tanzt den ersten mit
        spaeter.startnummer = 104;
        spaeter.abTanz = 1;
        r.ausfaelle.push_back(spaeter);
        const Dokument d = erzeuge(w, {Liste::Wertungsrichterzettel, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.zettel[0].paare, 13);
        QCOMPARE(d.zettel[0].nummern.size(), 13);
        QVERIFY(!d.zettel[0].nummern.contains(QStringLiteral("103")) && d.zettel[0].nummern.contains(QStringLiteral("104")));
        const Dokument aus = erzeuge(w, {Liste::AusgefuellteZettel, 0, 0}); // wie abgegeben
        if (aus.fehler.isEmpty())
            QVERIFY(aus.zettel[0].nummern.contains(QStringLiteral("103")) && aus.zettel[0].ohne.isEmpty() && !aus.zettelrunde);
        // Gemischter Stapel: Auf dem Papier steht, wer fehlt, und die Erfassung erfährt es (Gegenprüfung vom 1.1.2027).
        for (const WrZettel &z : d.zettel)
            QCOMPARE(z.ohne, QStringLiteral("ohne Nr. 103"));
        QVERIFY(d.zettelrunde && d.zettelrunde->ohne == std::vector<int>{103} && d.zettelrunde->startnummern == r.startnummern);
        Druckauftrag en{Liste::Wertungsrichterzettel, 0, 0};
        en.sprache = DruckSprache::Englisch;
        QCOMPARE(erzeuge(w, en).zettel[0].ohne, QStringLiteral("without No. 103"));
        QVERIFY(erzeuge(mitRunden(14, 2), {Liste::Wertungsrichterzettel, 0, 0}).zettel[0].ohne.isEmpty());
        const auto gezeichnet = [&](Dokument x) {
            QPdfWriter pdf(dir.filePath(QStringLiteral("ohne.pdf")));
            pdf.setResolution(300);
            Druckstatistik st;
            drucke(x, pdf, &st);
            return std::tuple(st.zettel, st.ohneNummern, st.gekuerzteTexte);
        };
        Dokument leer = d, lang = d;
        for (WrZettel &z : leer.zettel)
            z.ohne.clear();
        for (WrZettel &z : lang.zettel)
            z.ohne += QStringLiteral(", 104").repeated(60); // passt nicht in die Zeile: ganz weglassen, nie kürzen
        const auto [anzahl, keine, gekuerzt] = gezeichnet(leer);
        QVERIFY(anzahl > 0 && keine == 0);
        QCOMPARE(gezeichnet(d), std::tuple(anzahl, anzahl, gekuerzt));
        QCOMPARE(gezeichnet(lang), std::tuple(anzahl, 0, gekuerzt));
    }

    // Öffentliche Listen mit einem gesperrten Paar warnen in der Vorschau, ohne Namen und Grund; auf dem Blatt steht nichts davon.
    void warnungBeiGesperrtemPaar()
    {
        Veranstaltung w = mitRunden(14, 2);
        const auto warnung = [&](Liste l, int ri = -1) { return erzeuge(w, {l, 0, ri}).warnung; };
        QVERIFY(warnung(Liste::Startliste).isEmpty());
        const Meldung *m = findeMeldung(w.turniere[0], 110); // tanzt nur die Vorrunde
        QVERIFY(m);
        findeStarter(w, m->starterId)->gesperrt = true;
        for (const Liste l : {Liste::Startliste, Liste::Ergebnisliste, Liste::KorrigierteStartliste, Liste::GesamteStartliste})
            QVERIFY2(warnung(l).contains(QStringLiteral("110")) && !warnung(l).contains(QStringLiteral("Muster")), qPrintable(listenName(l)));
        QVERIFY(warnung(Liste::QualifiziertePaare, 0).contains(QStringLiteral("110")));
        QVERIFY(warnung(Liste::Vorstellungsliste, 1).isEmpty()); // Endrunde ohne das Paar
        for (const Liste l : {Liste::Turnierbericht, Liste::Programm})
            QVERIFY2(warnung(l).isEmpty(), qPrintable(listenName(l)));
        QVERIFY(warnung(Liste::Wertungsrichterzettel, 0).isEmpty());
        QVERIFY(!texte(erzeuge(w, {Liste::Startliste, 0, -1})).join(u' ').contains(QStringLiteral("gesperrt")));
    }

    // WDSF ohne Verein: In der Moderation steht die Nation, eine LTV-Spalte gibt es nicht.
    void moderationWdsfOhneVerein()
    {
        Veranstaltung w = mitRunden(14, 2);
        w.turniere[0].turnierform = "WDSF Open";
        for (Starter &s : w.starter) {
            s.verein.name.clear();
            s.verein.nation = "Österreich";
            s.verein.ltv = "TBW";
        }
        for (const Druckauftrag &a : {Druckauftrag{Liste::Vorstellungsliste, 0, 0}, Druckauftrag{Liste::Siegerehrungsliste, 0}}) {
            const Dokument d = erzeuge(w, a);
            if (a.liste == Liste::Siegerehrungsliste && !d.fehler.isEmpty())
                continue; // noch nicht abgeschlossen
            QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
            const Abschnitt &l = d.abschnitte.first();
            for (const auto &s : l.spalten)
                QVERIFY(s.titel != QStringLiteral("LTV"));
            QVERIFY(l.zeilen.first().zellen.contains(QStringLiteral("Österreich")));
        }
    }

    // Gesperrt oder nie aufgenommen: Startliste, Wertungstabelle und Nationenliste zählen das Paar nicht mit.
    void nieGestarteteZaehlenNirgends()
    {
        Veranstaltung w = mitRunden(14, 2);
        Turnier &t = w.turniere[0];
        Rundenausfall weg;
        weg.startnummer = 110;
        weg.art = Ausfallart::NichtAngetreten;
        t.runden[0].ausfaelle.push_back(weg);
        const Dokument start = erzeuge(w, {Liste::KorrigierteStartliste, 0});
        QCOMPARE(start.abschnitte[0].hinweise[0], QStringLiteral("13 von 16 gemeldeten Paaren starten."));
        QCOMPARE(start.abschnitte[1].zeilen.size(), 3);
        const Dokument tabelle = erzeuge(w, {Liste::VorlaeufigeWertungstabelle, 0});
        QVERIFY2(tabelle.fehler.isEmpty(), qPrintable(tabelle.fehler));
        QVERIFY(tabelle.angabenLinks.contains(QPair<QString, QString>(QStringLiteral("Paare"), QStringLiteral("13"))));
        // Der eigene Stand geht vor: Abgemeldete bleiben abgemeldet.
        const QString ergebnis = texte(erzeuge(w, {Liste::StartlisteMitErgebnis, 0})).join(u'|');
        QVERIFY(ergebnis.contains(QStringLiteral("abgemeldet")) && ergebnis.contains(QStringLiteral("fehlt (entsch.)")));
        QCOMPARE(ergebnis.count(QStringLiteral("nicht angetreten")), 1);
        // Vor der ersten Runde zählt die Sperre selbst.
        Veranstaltung vorher = mitRunden(14, 2);
        vorher.turniere[0].runden.clear();
        findeStarter(vorher, findeMeldung(vorher.turniere[0], 110)->starterId)->gesperrt = true;
        QCOMPARE(erzeuge(vorher, {Liste::KorrigierteStartliste, 0}).abschnitte[0].hinweise[0], QStringLiteral("13 von 16 gemeldeten Paaren starten."));
    }

    // R2-MT-9: Moderationsunterlagen sind am Mikrofon lesbar gesetzt.
    void moderationInGrosserSchrift()
    {
        const Veranstaltung w = mitRunden();
        QVERIFY(erzeuge(w, {Liste::Vorstellungsliste, 0, 1}).grosseSchrift);
        QVERIFY(erzeuge(w, {Liste::Siegerehrungsliste, 0, -1}).grosseSchrift);
        QVERIFY(!erzeuge(w, {Liste::Startliste, 0, -1}).grosseSchrift);
    }

    // R2-UX-7: keine Programmkennungen („…@1“) im Turnierbericht.
    void turnierberichtOhneKennungen()
    {
        Veranstaltung w = mitRunden();
        w.regelwerk.tso = "2027";
        const QString b = ::textabzug(turnierbericht(w, 0));
        QVERIFY2(b.contains(QStringLiteral("Auswahl: ")) && !b.contains(u'@'), qPrintable(b));
    }

    // R2-DTV-Z-03: Auf dem Papierweg unterschreibt auch beim DTV die eingetragene Chairperson.
    void chairpersonLinieBeimDtv()
    {
        Veranstaltung w = mitRunden();
        const auto linien = [&] { return erzeuge(w, {Liste::Turnierbericht, 0}).abschnitte.last().unterschriften.join(u'|'); };
        w.turniere[0].rollen.chairmanId = 0;
        w.turniere[0].ablauf.papierhaft = true;
        QVERIFY(!linien().contains(QStringLiteral("Chairperson")));
        w.turniere[0].rollen.chairmanId = w.wertungsrichter[0].id;
        QVERIFY2(linien().contains(QStringLiteral("Chairperson: ")), qPrintable(linien()));
        w.turniere[0].ablauf.papierhaft = false; // digital (ESV): kein Hinweis auf eine Chairperson-Signatur
        const QString hinweise = erzeuge(w, {Liste::Turnierbericht, 0}).abschnitte.last().hinweise.join(u'|');
        QVERIFY2(!hinweise.contains(QStringLiteral("Chairperson")), qPrintable(hinweise));
    }

    // Duell-Finale: Die Vorstellungsliste nennt je Tanz, wer gegen wen antritt.
    void vorstellungslisteMitDuellen()
    {
        Veranstaltung w = mitRunden();
        Turnier &t = w.turniere[0];
        QCOMPARE(erzeuge(w, {Liste::Vorstellungsliste, 0, 1}).abschnitte.size(), 1);
        Runde &r = t.runden[1];
        r.verfahren = Wertungsverfahren::Ajs;
        r.wertungen.clear();
        r.ajs.regeln = findeRegelwerk(Verband::WDSF, "2027")->regeln.ajs;
        r.ajs.tanzarten.assign(5, AjsTanzart::Gruppe);
        r.duell = true;
        QCOMPARE(erzeuge(w, {Liste::Vorstellungsliste, 0, 1}).abschnitte.size(), 1); // noch nicht gelost
        loseDuelle(t, r, 7, "2026-12-19T20:00:00");
        QVERIFY(duelleGelost(t, r));
        const Dokument d = erzeuge(w, {Liste::Vorstellungsliste, 0, 1});
        QCOMPARE(d.abschnitte.size(), 6);
        const Abschnitt &tango = d.abschnitte[2];
        QCOMPARE(tango.ueberschrift, QStringLiteral("Duelle: Tango"));
        QCOMPARE(tango.zeilen.size(), 3);
        const auto &duell = r.auslosung.gruppen[1][0];
        QVERIFY(tango.zeilen[0].zellen[1].startsWith(QString::number(duell[0])) && tango.zeilen[0].zellen[2].startsWith(QString::number(duell[1])));
        QVERIFY(tango.zeilen[0].zellen[1].contains(QStringLiteral("Muster")));
        Druckauftrag en{Liste::Vorstellungsliste, 0, 1};
        en.sprache = DruckSprache::Englisch;
        QCOMPARE(erzeuge(w, en).abschnitte[1].ueberschrift, QStringLiteral("Duels: Waltz"));
    }

    // WDSF: Spalte „Nation“ statt der leeren Spalte „LTV“; beim DTV bleibt es beim LTV.
    void wdsfMitNation()
    {
        Veranstaltung w = mitRunden();
        const auto start = [&] { return erzeuge(w, {Liste::Startliste, 0, -1}).abschnitte[0]; };
        QCOMPARE(start().spalten.last().titel, QStringLiteral("LTV"));
        QCOMPARE(start().zeilen[2].zellen.last(), QStringLiteral("HTV"));
        w.turniere[0].zulassung = "WDSF";
        for (Starter &s : w.starter)
            s.verein.ltv.clear();
        QCOMPARE(verbandDesTurniers(w.turniere[0]), Verband::WDSF);
        QCOMPARE(start().spalten.last().titel, QStringLiteral("Nation"));
        QCOMPARE(start().zeilen[2].zellen.last(), QStringLiteral("AUT"));
        QCOMPARE(erzeuge(w, {Liste::KorrigierteStartliste, 0, -1}).abschnitte[0].zeilen[3].zellen.last(), QStringLiteral("SUI"));
        // R4-WC-2 (Prüfrunde 4, 2027-01-01): Diese Listen nannten den Verein und den leeren LTV, aber kein Land.
        {
            Veranstaltung x = w;
            x.turniere.resize(1);
            x.funktionaere[0].verein = {"", "", "DEN"};
            x.wertungsrichter[1].verein = {"", "", "AUT"};
            const auto hat = [](const Dokument &d, const QString &wer, const QString &land) {
                for (const Abschnitt &a : d.abschnitte)
                    for (const Zeile &z : a.zeilen)
                        if (const QString alles = z.zellen.join(u'|'); alles.contains(wer))
                            return alles.contains(land);
                return false;
            };
            for (Starter &s : x.starter)
                if (s.partner.nachname == "Fehlt")
                    s.verein = {"", "", "ROU"};
            QVERIFY(hat(erzeuge(x, {Liste::KorrigierteStartliste, 0, -1}), QStringLiteral("Fehlt"), QStringLiteral("ROU")));
            QVERIFY(hat(erzeuge(x, {Liste::Qualifikationsuebersicht, 0, -1}), QStringLiteral("Muster2"), QStringLiteral("AUT")));
            for (const auto &[l, wer, land] : {std::tuple{Liste::Offizielle, QStringLiteral("Tom Leiter"), QStringLiteral("DEN")},
                                              {Liste::WertungsrichterPanels, QStringLiteral("Richterin B"), QStringLiteral("AUT")},
                                              {Liste::GesamteStartliste, QStringLiteral("Muster2"), QStringLiteral("AUT")}}) {
                const Dokument d = erzeuge(x, {l, -1, -1});
                QVERIFY2(hat(d, wer, land), qPrintable(listenName(l)));
                QStringList titel;
                for (const Spalte &s : d.abschnitte[0].spalten)
                    titel << s.titel;
                QVERIFY2(titel.contains(QStringLiteral("Nation")) && !titel.contains(QStringLiteral("LTV")), qPrintable(titel.join(u'|')));
                // Gemischte Veranstaltung: beides. Nur DTV: wie bisher der LTV.
                titel.clear();
                Veranstaltung gemischt = w;
                gemischt.turniere.push_back(mitRunden().turniere[0]);
                gemischt.turniere.back().id = 99;
                const Dokument dg = erzeuge(gemischt, {l, -1, -1});
                for (const Spalte &s : dg.abschnitte[0].spalten)
                    titel << s.titel;
                QVERIFY2(titel.contains(QStringLiteral("Nation")) && titel.contains(QStringLiteral("LTV")), qPrintable(titel.join(u'|')));
                titel.clear();
                const Dokument dd = erzeuge(mitRunden(), {l, -1, -1});
                for (const Spalte &s : dd.abschnitte[0].spalten)
                    titel << s.titel;
                QVERIFY2(!titel.contains(QStringLiteral("Nation")) && titel.contains(QStringLiteral("LTV")), qPrintable(titel.join(u'|')));
            }
        }
        const QString q = texte(erzeuge(w, {Liste::QualifiziertePaare, 0, 0})).join(u'|');
        QVERIFY2(q.contains(QStringLiteral("Verein 2, AUT")), qPrintable(q));
        // Prüfrunde 2026-12-31, WC-2: Bericht und Deckblatt nannten zu den Wertungsrichtern kein Land, das Deckblatt den LTV.
        w.wertungsrichter[1].verein = {"", "", "AUT"};
        const auto landDerRichterin = [&](Liste l, const QString &spalte) {
            for (const Abschnitt &a : erzeuge(w, {l, 0, -1}).abschnitte)
                for (const Zeile &z : a.zeilen)
                    if (z.zellen.join(u'|').contains(QStringLiteral("Richterin B")))
                        return a.spalten.last().titel == spalte ? z.zellen.last() : QStringLiteral("Spalte ") + a.spalten.last().titel;
            return QStringLiteral("fehlt");
        };
        for (const Liste l : {Liste::Turnierbericht, Liste::Deckblatt})
            QCOMPARE(landDerRichterin(l, QStringLiteral("Nation")), QStringLiteral("AUT"));
        w.turniere[0].zulassung.clear();
        w.wertungsrichter[1].verein = {"TSC Beispiel", "HTV", "GER"};
        QCOMPARE(landDerRichterin(Liste::Deckblatt, QStringLiteral("LTV")), QStringLiteral("HTV"));
        QCOMPARE(landDerRichterin(Liste::Turnierbericht, QStringLiteral("Verein")), QStringLiteral("TSC Beispiel"));
    }

    // Eine absolut gewertete Runde hat ihren eigenen Zettel.
    void wrZettelNichtBeiAjs()
    {
        Veranstaltung w = mitRunden(14, 2);
        w.turniere[0].runden[1].verfahren = Wertungsverfahren::Ajs;
        QVERIFY(nichtVerfuegbar(w, {Liste::Wertungsrichterzettel, 0, 1}).contains(QStringLiteral("Wertungsrichterzettel AJS")));
        QVERIFY(erzeuge(w, {Liste::Wertungsrichterzettel, 0, 1}).zettel.isEmpty());
        QVERIFY(nichtVerfuegbar(w, {Liste::Wertungsrichterzettel, 0, 0}).isEmpty());
    }

    void wrZettelEndrunde()
    {
        Veranstaltung w = mitRunden();
        w.turniere[0].turnierNummer = "900002";
        const Dokument d = erzeuge(w, {Liste::Wertungsrichterzettel, 0, 1});
        QCOMPARE(d.zettel.size(), 25); // je WR und Tanz ein Zettel
        const WrZettel &z = d.zettel[0];
        QCOMPARE(z.nummern.size(), 6);
        QCOMPARE(z.taenze, QStringList{QStringLiteral("Langsamer Walzer")});
        QCOMPARE(d.zettel[1].taenze, QStringList{QStringLiteral("Tango")});
        QCOMPARE(d.zettel[1].kuerzel, z.kuerzel);
        QVERIFY(!z.summenzeile);
        QVERIFY(z.vorgabe.isEmpty());
        QCOMPARE(z.kennzeile, QStringLiteral("900002 # F # "));
        QCOMPARE(d.zettel[24].position, 5);
        Druckstatistik st;
        QPdfWriter pdf(dir.filePath(QStringLiteral("wr-er.pdf")));
        pdf.setResolution(300);
        QCOMPARE(drucke(d, pdf, &st), 25);
        QCOMPARE(st.zettel, 25);
        QCOMPARE(st.gekuerzteZahlen, 0);
        // mehrere Zettel je Blatt: alle fünf Tänze eines WR passen auf ein Blatt
        Druckauftrag a{Liste::Wertungsrichterzettel, 0, 1};
        a.zettelJeBlatt = 5;
        const Dokument fuenf = erzeuge(w, a);
        QCOMPARE(fuenf.zettelJeBlatt, 5);
        QPdfWriter pdf3(dir.filePath(QStringLiteral("wr-er-3.pdf")));
        pdf3.setResolution(300);
        QCOMPARE(drucke(fuenf, pdf3), 5);
        // Auch wenn mehr Zettel auf das Blatt passen: jeder Wertungsrichter beginnt ein neues.
        a.zettelJeBlatt = 4;
        QPdfWriter pdf4(dir.filePath(QStringLiteral("wr-er-4.pdf")));
        pdf4.setResolution(300);
        QCOMPARE(drucke(erzeuge(w, a), pdf4), 10);
        a.zettelJeBlatt = 9;
        QCOMPARE(erzeuge(w, a).zettelJeBlatt, 5);
    }

    // Stichrunde einer Formation: derselbe Zettel mit den Gebieten der neu gelosten Gruppen (G I 18.1);
    // JMC-Platzierungsrunde (I 21.3): eigener Name, Ergebnis bis dahin offen.
    void stichrundenzettelGruppenUndQualifikation()
    {
        const auto hinweise = [](const Dokument &x) {
            QString l;
            for (const Abschnitt &ab : x.abschnitte)
                l += ab.hinweise.join(u' ') + u' ';
            return l;
        };
        Veranstaltung v = beispiel();
        v.turniere.resize(1);
        Turnier &t = v.turniere[0];
        t = {};
        t.id = 1;
        t.wettbewerbsart = "Formation";
        t.turnierform = "AT";
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "Regionalliga";
        t.turnierart = "Latein";
        t.taenze = {"Vortrag"};
        v.wertungsrichter.clear();
        for (int i = 1; i <= 6; ++i) {
            Wertungsrichter w;
            w.id = i;
            w.kennung = std::string(1, static_cast<char>('A' + i - 1));
            w.name = "Richterin " + w.kennung + ". Erfunden";
            v.wertungsrichter.push_back(w);
            t.wertungsrichterIds.push_back(i);
        }
        Stichrunde s;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.startnummern = {4, 2};
        s.platzVon = 2;
        s.platzBis = 3;
        s.wrGruppen = {{"untere", {"TQ", "MM"}, {2, 3, 6}}, {"obere", {"TS", "CP"}, {1, 4, 5}}};
        s.gleichstandGruppe = "untere";
        t.stichrunden = {s};
        Dokument d = erzeuge(v, {Liste::StichrundenZettel, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QStringList wer;
        for (const WrZettel &z : d.zettel) {
            wer << z.kuerzel + u' ' + z.standort + u' ' + z.gebiete.value(0).first + u' ' + z.gebiete.value(1).first;
            QCOMPARE(z.nummern, (QStringList{"2", "4"}));
        }
        QCOMPARE(wer, (QStringList{"B UNTEN TQ MM", "C UNTEN TQ MM", "F UNTEN TQ MM", "A OBEN TS CP", "D OBEN TS CP", "E OBEN TS CP"}));
        Druckstatistik st;
        const QString ordner = qEnvironmentVariableIsSet("TZ_DRUCK_BEISPIEL") ? qEnvironmentVariable("TZ_DRUCK_BEISPIEL") : dir.path();
        QPdfWriter pdf(QDir(ordner).filePath(QStringLiteral("stichrunde-formation.pdf")));
        pdf.setResolution(300);
        QCOMPARE(drucke(d, pdf, &st), 6);
        QCOMPARE(st.gekuerzteZahlen, 0);

        // JMC-Regionalmeisterschaft: sieben Plätze berechtigen, Nr. 7 und 8 sind in der Zwischenrunde ausgeschieden.
        t = {};
        t.id = 1;
        t.wettbewerbsart = "FormationJMC";
        t.turnierform = "RM";
        t.startgruppe = "Jugend";
        t.turnierart = "JMC";
        t.taenze = {"Vortrag"};
        t.meisterschaftsplaetze = 7;
        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        for (int nr = 1; nr <= 12; ++nr)
            meldePaar(v, t, nr, "", "", "", "", "Beispielclub " + std::to_string(nr), "Bayern", Anwesenheit::Anwesend);
        const Regelwerk &rw = tso("2027");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        const auto kreuze = [&t](std::size_t ri, const std::vector<int> &summen) {
            for (std::size_t i = 0; i < summen.size(); ++i)
                for (std::size_t w = 0; w < 5; ++w)
                    t.runden[ri].wertungen[0][i][w] = static_cast<int>(w) < summen[i] ? 1 : 0;
        };
        kreuze(0, {5, 5, 5, 5, 5, 5, 5, 5, 0, 0, 0, 0});
        QVERIFY2(legeNaechsteRundeAn(t, 0, 8, Rundenart::Zwischenrunde, rw, &f), f.c_str());
        kreuze(1, {5, 5, 5, 5, 5, 5, 2, 1});
        QVERIFY2(legeNaechsteRundeAn(t, 1, 6, Rundenart::Endrunde, rw, &f), f.c_str());
        for (std::size_t i = 0; i < 6; ++i)
            t.runden[2].wertungen[0][i].assign(5, static_cast<int>(i) + 1);
        const Stichrundenanlass a = stichrundeZurMeisterschaft(t, rw);
        QVERIFY2(a.moeglich, a.grund.c_str());
        QVERIFY2(legeStichrundeAn(t, a, "2027-03-06T21:00:00", "TL", rw, &f), f.c_str());
        d = erzeuge(v, {Liste::StichrundenZettel, 0, 0});
        QVERIFY(d.runde.contains(QStringLiteral("Platzierungsrunde zur Qualifikation")));
        QCOMPARE(d.zettel.size(), 5);
        d = erzeuge(v, {Liste::Ergebnisliste, 0});
        QVERIFY2(hinweise(d).contains(QStringLiteral("Plätze ab 7 stehen noch nicht fest")), qPrintable(hinweise(d)));
        t.stichrunden[0].wertungen = {{{2, 2, 2, 2, 2}, {1, 1, 1, 1, 1}}};
        d = erzeuge(v, {Liste::Stichrundenwertung, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QVERIFY2(hinweise(d).contains(QStringLiteral("Qualifiziert: Nr. 8")), qPrintable(hinweise(d)));
        QVERIFY(!hinweise(d).contains(QStringLiteral("F I")));
        Druckauftrag en{Liste::Stichrundenwertung, 0, 0};
        en.sprache = DruckSprache::Englisch;
        d = erzeuge(v, en);
        QVERIFY2(hinweise(d).contains(QStringLiteral("Qualified: No. 8")), qPrintable(hinweise(d)));
    }

    // Formation (RJS, TSO G I 17.5): Zettel nach dem DTV-Formular, erst UNTEN (TQ, MM), dann OBEN (TS, CP).
    void wrZettelFormation()
    {
        Veranstaltung v = beispiel();
        v.turniere.resize(1);
        Turnier t;
        t.id = 1;
        t.kuerzel = "F1";
        t.wettbewerbsart = "Formation";
        t.turnierform = "LT";
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "2. Bundesliga Süd";
        t.turnierart = "Latein";
        t.taenze = {"Vortrag"};
        t.turnierNummer = "900003";
        v.wertungsrichter.clear();
        for (int i = 1; i <= 6; ++i) {
            Wertungsrichter w;
            w.id = i;
            w.kennung = std::string(1, static_cast<char>('A' + i - 1));
            w.name = "Richterin " + w.kennung + ". Erfunden";
            v.wertungsrichter.push_back(w);
            t.wertungsrichterIds.push_back(i);
        }
        for (int nr = 1; nr <= 8; ++nr)
            meldePaar(v, t, nr, "", "", "", "", "Beispielclub " + std::to_string(nr), "Bayern", Anwesenheit::Anwesend);
        const Regelwerk &rw = tso("2027");
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, true, rw, &f), f.c_str());
        v.turniere[0] = t;
        Runde &r = v.turniere[0].runden[0];
        // Ungelost steht nicht fest, wer welche Gebiete wertet.
        QVERIFY(nichtVerfuegbar(v, {Liste::Wertungsrichterzettel, 0, 0}).contains(QStringLiteral("nicht gelost")));
        loseStartfolge(v.turniere[0], 0, 7, "2027-01-16T10:00:00");
        r.wrGruppen[0].wertungsrichterIds = {2, 3, 6};
        r.wrGruppen[1].wertungsrichterIds = {1, 4, 5};
        const Dokument d = erzeuge(v, {Liste::Wertungsrichterzettel, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QStringList folge, wer;
        for (int nr : startfolge(v.turniere[0], r))
            folge << QString::number(nr);
        for (const WrZettel &z : d.zettel) {
            wer << z.kuerzel + u' ' + z.standort + u' ' + z.gebiete.value(0).first + u' ' + z.gebiete.value(1).first;
            QCOMPARE(z.nummern, folge);
            QVERIFY(z.eintraege.isEmpty());
        }
        QCOMPARE(wer, (QStringList{"B UNTEN TQ MM", "C UNTEN TQ MM", "F UNTEN TQ MM", "A OBEN TS CP", "D OBEN TS CP", "E OBEN TS CP"}));
        QCOMPARE(d.zettel[0].gebiete[0].second, QStringLiteral("Technical Quality"));
        QCOMPARE(d.zettel[0].liga, QStringLiteral("2. Bundesliga"));
        QCOMPARE(d.zettel[0].bereich, QStringLiteral("Süd"));
        QCOMPARE(d.zettel[0].turnierart, QStringLiteral("Latein"));
        QCOMPARE(d.zettel[0].vorgabe, QStringLiteral("5 Kreuze"));
        Druckstatistik st;
        const QString ordner = qEnvironmentVariableIsSet("TZ_DRUCK_BEISPIEL") ? qEnvironmentVariable("TZ_DRUCK_BEISPIEL") : dir.path();
        QPdfWriter pdf(QDir(ordner).filePath(QStringLiteral("wr-formation.pdf")));
        pdf.setResolution(300);
        QCOMPARE(drucke(d, pdf, &st), 6); // je Wertungsrichter ein Blatt
        QCOMPARE(st.zettel, 6);
        QCOMPARE(st.gekuerzteZahlen, 0);
        QVERIFY(st.gekuerzteTexte <= 6); // höchstens die Fußzeile je Blatt, nichts auf den Zetteln

        { // „ohne Nr. …“ auch über dem Formular der Formationen
            Veranstaltung fehlt = v;
            fehlt.turniere[0].runden[0].ausfaelle.push_back({r.startnummern[0], 0, Ausfallart::NichtAngetreten, false, {}, {}});
            QPdfWriter p(dir.filePath(QStringLiteral("wr-formation-ohne.pdf")));
            p.setResolution(300);
            Druckstatistik s;
            QCOMPARE(drucke(erzeuge(fehlt, {Liste::Wertungsrichterzettel, 0, 0}), p, &s), 6);
            QCOMPARE(s.ohneNummern, 6);
            QCOMPARE(s.gekuerzteTexte, st.gekuerzteTexte);
        }

        // Ausgefüllt: die Wertung des richtigen Wertungsrichters in „Kreuz / Platz“.
        for (std::size_t s = 0; s < 8; ++s)
            for (std::size_t w = 0; w < 6; ++w)
                r.wertungen[0][s][w] = (s + w) % 8 < 5 ? 1 : 0;
        const Dokument a = erzeuge(v, {Liste::AusgefuellteZettel, 0, 0});
        QVERIFY2(a.fehler.isEmpty(), qPrintable(a.fehler));
        for (const WrZettel &z : a.zettel) {
            const int w = z.kuerzel[0].unicode() - 'A';
            for (int i = 0; i < 8; ++i) {
                const auto s = std::find(r.startnummern.begin(), r.startnummern.end(), z.nummern[i].toInt()) - r.startnummern.begin();
                QCOMPARE(z.eintraege[0][i], (s + w) % 8 < 5 ? QStringLiteral("X") : QStringLiteral("-"));
            }
        }

        // Englisch, und mehr Formationen als Spalten: Folgezettel.
        Druckauftrag en{Liste::Wertungsrichterzettel, 0, 0};
        en.sprache = DruckSprache::Englisch;
        const Dokument e = erzeuge(v, en);
        QCOMPARE(e.zettel[0].standort, QStringLiteral("LOWER"));
        QPdfWriter pdfEn(QDir(ordner).filePath(QStringLiteral("wr-formation-en.pdf")));
        pdfEn.setResolution(300);
        QCOMPARE(drucke(e, pdfEn, &st), 6);
        QCOMPARE(st.gekuerzteZahlen, 0);
        QVERIFY(st.gekuerzteTexte <= 6); // höchstens die Fußzeile je Blatt, nichts auf den Zetteln
        Turnier gross = t;
        gross.runden.clear();
        for (int nr = 9; nr <= 16; ++nr)
            meldePaar(v, gross, nr, "", "", "", "", "Beispielclub " + std::to_string(nr), "Bayern", Anwesenheit::Anwesend);
        QVERIFY2(legeErsteRundeAn(gross, true, rw, &f), f.c_str());
        loseWrGruppen(gross, 0, 7);
        v.turniere[0] = gross;
        const Dokument g = erzeuge(v, {Liste::Wertungsrichterzettel, 0, 0});
        QCOMPARE(g.zettel.size(), 12);
        QCOMPARE(g.zettel[0].nummern.size(), 14);
        QCOMPARE(g.zettel[1].nummern.size(), 2);
        QCOMPARE(g.zettel[1].seite, 2);
    }

    // Eingabe und Papier in derselben Folge, beiderseits der Grenze, ab der jeder Tanz seinen Zettel hat.
    void zettelaufteilungWieGedruckt_data()
    {
        QTest::addColumn<int>("paare");
        QTest::addColumn<int>("tanzzahl");
        QTest::addColumn<bool>("alleTaenze");
        const std::tuple<int, int, bool> faelle[] = {{15, 5, true}, {16, 5, true}, {45, 5, true}, {46, 5, false}, {60, 5, false}, {166, 5, false},
                                                     {30, 10, true}, {31, 10, false}, {60, 3, true}, {76, 3, false}, {200, 1, false}};
        for (const auto &[n, tanzzahl, alle] : faelle)
            QTest::addRow("%d Paare, %d Tänze", n, tanzzahl) << n << tanzzahl << alle;
    }
    void zettelaufteilungWieGedruckt()
    {
        QFETCH(int, paare);
        QFETCH(int, tanzzahl);
        QFETCH(bool, alleTaenze);
        Veranstaltung v = mitRunden(paare, 1);
        Turnier &t = v.turniere[0];
        t.taenze.assign({"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep", "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"});
        t.taenze.resize(static_cast<std::size_t>(tanzzahl));
        Runde &r = t.runden[0];
        r.wertungen.clear();
        r.auslosung = {};
        std::reverse(r.startnummern.begin(), r.startnummern.end()); // nachgetragene Paare stehen in der Runde hinten, auf dem Zettel nicht
        const Zettelaufteilung z = zettelaufteilung(t, r);
        QCOMPARE(z.alleTaenze, alleTaenze);
        QStringList eingabe, papier;
        const std::vector<int> folge = zettelfolge(t, r);
        QCOMPARE(static_cast<int>(folge.size()), paare);
        for (int von = 0; von < paare; von += z.block())
            for (int d = 0; d < tanzzahl; ++d)
                for (int i = von; i < std::min(paare, von + z.block()); ++i)
                    eingabe << QStringLiteral("%1 %2").arg(QString::fromStdString(t.taenze[static_cast<std::size_t>(d)])).arg(folge[static_cast<std::size_t>(i)]);
        const Dokument d = erzeuge(v, {Liste::Wertungsrichterzettel, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.zettel.size() % 5, 0);
        for (const WrZettel &x : d.zettel.first(d.zettel.size() / 5)) { // der Stapel eines Wertungsrichters
            QVERIFY(x.nummern.size() <= z.jeZettel);
            for (int von = 0; von < x.nummern.size(); von += zettelFelder)
                for (const QString &tanz : x.taenze)
                    for (const QString &nr : x.nummern.mid(von, zettelFelder))
                        papier << tanz + u' ' + nr;
        }
        QCOMPARE(eingabe, papier);
        // Fehlt ein Paar, bleibt die Aufteilung: Sonst stellte ein Ausfall nach dem Druck die Eingabe um.
        r.ausfaelle.push_back({r.startnummern.front(), 0, Ausfallart::NichtAngetreten, false, {}, {}});
        QCOMPARE(zettelaufteilung(t, r).alleTaenze, alleTaenze);
        QCOMPARE(erzeuge(v, {Liste::Wertungsrichterzettel, 0, 0}).zettel.front().summenzeile, alleTaenze);
    }

    // 15er-Blöcke: bei 16 und mehr Paaren ein weiterer Block auf demselben
    // Zettel. Passt das Feld mit allen Tänzen nicht auf ein Blatt, je Tanz ein
    // Zettel ohne Summenzeile; ein sehr großes Feld läuft auf „Seite 2“ weiter.
    void wrZettelFortsetzung()
    {
        const Veranstaltung w = mitRunden(16, 2);
        const Dokument d = erzeuge(w, {Liste::Wertungsrichterzettel, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.zettel.size(), 5);
        QCOMPARE(d.zettel[0].seite, 1);
        QCOMPARE(d.zettel[0].nummern.size(), 16);
        QCOMPARE(d.zettel[0].paare, 16);
        Druckstatistik st;
        QPdfWriter pdf(dir.filePath(QStringLiteral("wr-16.pdf")));
        pdf.setResolution(300);
        QCOMPARE(drucke(d, pdf, &st), 5);
        QCOMPARE(st.gekuerzteZahlen, 0);

        // Jeder Zettel bleibt auf einem Blatt, jede Nummer steht je WR und Tanz genau einmal.
        for (int n : {15, 45, 60, 61, 80, 150, 200}) {
            const Veranstaltung g = mitRunden(n, 1);
            const Dokument z = erzeuge(g, {Liste::Wertungsrichterzettel, 0, 0});
            QVERIFY2(z.fehler.isEmpty(), qPrintable(z.fehler));
            QMap<QString, QStringList> jeTanz;
            for (const WrZettel &x : z.zettel) {
                QCOMPARE(x.summenzeile, x.taenze.size() == 5);
                for (const QString &tanz : x.taenze)
                    jeTanz[x.kuerzel + tanz] += x.nummern;
            }
            QCOMPARE(jeTanz.size(), 25);
            for (const QStringList &l : jeTanz) {
                QCOMPARE(l.size(), n);
                QCOMPARE(QSet<QString>(l.begin(), l.end()).size(), n);
            }
            Druckstatistik gs;
            QPdfWriter gp(dir.filePath(QStringLiteral("wr-gross.pdf")));
            gp.setResolution(300);
            QCOMPARE(drucke(z, gp, &gs), z.zettel.size());
            QCOMPARE(gs.gekuerzteZahlen, 0);
        }
        QCOMPARE(erzeuge(mitRunden(150, 1), {Liste::Wertungsrichterzettel, 0, 0}).zettel.size(), 25);
        QVERIFY(erzeuge(mitRunden(200, 1), {Liste::Wertungsrichterzettel, 0, 0}).zettel[1].seite == 2);
    }

    // Turnierkürzel als Wasserzeichen nur, wenn gesetzt.
    void wasserzeichenNurAufZetteln()
    {
        Veranstaltung w = mitRunden();
        w.turniere[0].kuerzel.clear();
        Dokument d = erzeuge(w, {Liste::Startliste, 0});
        QVERIFY(d.wasserzeichen.isEmpty());
        Druckstatistik st;
        QPdfWriter pdf(dir.filePath(QStringLiteral("wz-ohne.pdf")));
        QVERIFY(drucke(d, pdf, &st) > 0);
        QCOMPARE(st.wasserzeichen, 0);
        w.turniere[0].kuerzel = "QZ";
        d = erzeuge(w, {Liste::Startliste, 0});
        QCOMPARE(d.wasserzeichen, QStringLiteral("QZ"));
        QPdfWriter pdf2(dir.filePath(QStringLiteral("wz-mit.pdf")));
        QVERIFY(drucke(d, pdf2, &st) > 0);
        QCOMPARE(st.wasserzeichen, 0); // nur auf Wertungsrichterzetteln
        const Dokument z = erzeuge(w, {Liste::Wertungsrichterzettel, 0, 1});
        QCOMPARE(z.wasserzeichen, QStringLiteral("QZ"));
        QPdfWriter pdf3(dir.filePath(QStringLiteral("wz-zettel.pdf")));
        drucke(z, pdf3, &st);
        QCOMPARE(st.wasserzeichen, z.zettel.size());
        // veranstaltungsweite Listen: kein Wasserzeichen
        QVERIFY(erzeuge(w, {Liste::GesamteStartliste, -1}).wasserzeichen.isEmpty());
        // Startliste: Angaben und Kurzzeile
        QCOMPARE(d.angabenLinks.size(), 4);
        QCOMPARE(d.angabenRechts.size(), 4);
        QVERIFY(d.angabenZusatz.startsWith(QStringLiteral("WR:A,B,C,D,E; TL:")));
    }

    void auslosungslisten()
    {
        Veranstaltung w = mitRunden(14, 3);
        const Dokument g = erzeuge(w, {Liste::AuslosungGruppen, 0, 0});
        QVERIFY2(g.fehler.isEmpty(), qPrintable(g.fehler));
        QCOMPARE(g.abschnitte.size(), 5);
        for (const auto &a : g.abschnitte) {
            QCOMPARE(a.zeilen.size(), 3);
            int summe = 0;
            QStringList alle;
            for (const auto &z : a.zeilen) {
                summe += z.zellen[2].toInt();
                alle << z.zellen[1].split(QStringLiteral(", "));
            }
            QCOMPARE(summe, 14);
            QCOMPARE(QSet<QString>(alle.begin(), alle.end()).size(), 14);
        }
        const Dokument p = erzeuge(w, {Liste::AuslosungPaare, 0, 0});
        QCOMPARE(p.abschnitte[0].zeilen.size(), 14);
        QCOMPARE(p.abschnitte[0].spalten.size(), 8);
        const auto &los = w.turniere[0].runden[0].auslosung.gruppen;
        for (const auto &z : p.abschnitte[0].zeilen)
            for (int t = 0; t < 5; ++t) {
                const int gr = z.zellen[3 + t].toInt();
                QVERIFY(gr >= 1 && gr <= 3);
                const auto &gruppe = los[t][gr - 1];
                QVERIFY(std::find(gruppe.begin(), gruppe.end(), z.zellen[0].toInt()) != gruppe.end());
            }
        // Externe Startreihenfolge (Formation): je Position eine Nummer, für alle Tänze gleich
        Runde &r = w.turniere[0].runden[0];
        std::vector<std::vector<int>> reihe;
        for (int i = 13; i >= 0; --i)
            reihe.push_back({100 + i});
        r.auslosung.gruppen = baueAuslosung({reihe}, 5, true);
        r.auslosung.herkunft = Losherkunft::Extern;
        r.auslosung.jeTanz = false;
        const Dokument x = erzeuge(w, {Liste::AuslosungGruppen, 0, 0});
        QCOMPARE(x.abschnitte.size(), 1);
        QCOMPARE(x.abschnitte[0].ueberschrift, QStringLiteral("Alle Tänze"));
        QCOMPARE(x.abschnitte[0].spalten[0].titel, QStringLiteral("Pos."));
        QCOMPARE(x.abschnitte[0].zeilen[0].zellen[1], QStringLiteral("113"));
        QVERIFY(x.abschnitte[0].hinweise.join(u' ').contains(QStringLiteral("extern übernommen")));
        QVERIFY(erzeuge(w, {Liste::AuslosungPaare, 0, 0}).abschnitte[0].hinweise.join(u' ').contains(
            QStringLiteral("Startposition")));
    }

    // Prüfrunde 2026-12-31, UX-12: „WR:A,B; TL:; BS:“, wenn die Nummern des Verbands fehlen.
    void kurzzeileDerOffiziellenOhneLuecken()
    {
        Veranstaltung w = mitRunden();
        const auto text = [&] { return ::textabzug(erzeuge(w, {Liste::AuslosungGruppen, 0, 0}), false); };
        QVERIFY2(text().contains(QStringLiteral("WR:A,B,C,D,E; TL:Tom Leiter; BS:Bea Sitzer")), qPrintable(text()));
        w.funktionaere[0].verbandsId = "4711";
        QVERIFY2(text().contains(QStringLiteral("; TL:4711; BS:Bea Sitzer")), qPrintable(text()));
        w.turniere[0].rollen.beisitzerIds = {w.turniere[0].rollen.turnierleiterId}; // eine Person in beiden Rollen (TSO D 4.4)
        QVERIFY2(text().contains(QStringLiteral("; TL:4711; BS:4711")), qPrintable(text()));
        w.turniere[0].rollen = {};
        QVERIFY2(text().contains(QStringLiteral("WR:A,B,C,D,E")) && !text().contains(QStringLiteral("TL:")) && !text().contains(QStringLiteral("BS:")), qPrintable(text()));
    }

    // Finale mit Solotänzen: Startfolge je Solotanz, auf den Listen und auf dem Zettel.
    void startfolgeDerSolotaenze()
    {
        Veranstaltung w = mitRunden(14, 3);
        Turnier &t = w.turniere[0];
        const int ri = static_cast<int>(t.runden.size()) - 1;
        Runde &r = t.runden[static_cast<std::size_t>(ri)];
        QVERIFY(istPlatzierungsrunde(r));
        const auto taenze = effektiveTaenze(t, r);
        r.solotaenze = {taenze[1], taenze[3]};
        QVERIFY(!erzeuge(w, {Liste::AuslosungGruppen, 0, ri}).fehler.isEmpty());
        std::vector<int> vor = r.startnummern, rueck(vor.rbegin(), vor.rend());
        QVERIFY(setzeSolofolgen(t, r, {vor, rueck}, "2026-12-20T20:00:00"));
        const Dokument g = erzeuge(w, {Liste::AuslosungGruppen, 0, ri});
        QVERIFY2(g.fehler.isEmpty(), qPrintable(g.fehler));
        QVERIFY2(g.titel.startsWith(QStringLiteral("Startfolge der Solotänze")), qPrintable(g.titel));
        QCOMPARE(g.abschnitte.size(), 2);
        for (int i = 0; i < 2; ++i) {
            const auto &folge = i ? rueck : vor;
            QVERIFY(g.abschnitte[i].ueberschrift.contains(QStringLiteral("(Solo)")));
            QCOMPARE(g.abschnitte[i].zeilen.size(), static_cast<qsizetype>(folge.size()));
            for (std::size_t p = 0; p < folge.size(); ++p) {
                const QStringList &z = g.abschnitte[i].zeilen[static_cast<qsizetype>(p)].zellen;
                QCOMPARE(z[0], QString::number(p + 1));
                QCOMPARE(z[1], QString::number(folge[p]));
                QVERIFY(!z[2].isEmpty());
            }
        }
        // Skating: nach dem Solo derselbe Tanz in der Gruppe
        QVERIFY(g.abschnitte[1].hinweise.join(u' ').contains(QStringLiteral("3. ")) && g.abschnitte[1].hinweise.join(u' ').contains(QStringLiteral("7. ")));
        const Dokument p = erzeuge(w, {Liste::AuslosungPaare, 0, ri});
        QVERIFY2(p.fehler.isEmpty(), qPrintable(p.fehler));
        QCOMPARE(p.abschnitte[0].spalten.size(), 5); // Nr., Paar, Verein, zwei Solotänze
        for (const auto &z : p.abschnitte[0].zeilen) {
            const int nr = z.zellen[0].toInt(), stelle = static_cast<int>(std::find(vor.begin(), vor.end(), nr) - vor.begin()) + 1;
            QCOMPARE(z.zellen[3].toInt(), stelle);
            QCOMPARE(z.zellen[4].toInt(), static_cast<int>(vor.size()) + 1 - stelle);
        }
        const Dokument en = erzeuge(w, {Liste::AuslosungGruppen, 0, ri, {}, {}, DruckSprache::Englisch});
        QVERIFY2(!en.titel.contains(QStringLiteral("Solotänze")) && !en.abschnitte[1].hinweise.join(u' ').contains(QStringLiteral("Tanzfolge")),
                 qPrintable(en.titel));
    }

    void qualifizierteUndAusgeschiedene()
    {
        const Veranstaltung w = mitRunden();
        const Dokument q = erzeuge(w, {Liste::QualifiziertePaare, 0, 0});
        {
            // Verwarnung wegen Schrittbegrenzung steht auf der Liste, auch aus einem anderen Turnier der Turnierart
            QVERIFY(!::textabzug(q).contains(QStringLiteral("Schrittbegrenzung")));
            Veranstaltung x = w;
            const int nr = x.turniere[0].runden[1].startnummern[0];
            Turnier anderes = x.turniere[0];
            anderes.id = 990;
            anderes.titel = "Zweites Turnier";
            anderes.runden[0].schrittvermerke = {{nr, false}};
            x.turniere.push_back(anderes);
            const QString text = ::textabzug(erzeuge(x, {Liste::QualifiziertePaare, 0, 0}));
            QVERIFY2(text.contains(QStringLiteral("Nr. %1 (Zweites Turnier): Verwarnung wegen Schrittbegrenzung").arg(nr)), qPrintable(text));
            QCOMPARE(schrittverwarnungVorhanden(x, x.turniere[0], nr), std::string("Zweites Turnier"));
            x.turniere.back().turnierart = "andere"; // gilt nur in derselben Turnierart
            QVERIFY(schrittverwarnungVorhanden(x, x.turniere[0], nr).empty());
            x.turniere[0].runden[0].schrittvermerke = {{nr, false}};
            QVERIFY(!schrittverwarnungVorhanden(x, x.turniere[0], nr).empty());
            QVERIFY(schrittverwarnungVorhanden(x, x.turniere[0], nr, 0).empty()); // die laufende Runde zählt nicht
        }
        QCOMPARE(q.abschnitte[0].zeilen.size(), 6);
        for (int i = 0; i < 6; ++i)
            QCOMPARE(q.abschnitte[0].zeilen[i].zellen[0], QString::number(100 + i));
        QCOMPARE(q.abschnitte[0].zeilen[0].zellen[3], QStringLiteral("25"));
        QCOMPARE(q.abschnitte[0].zeilen[5].zellen[3], QStringLiteral("5"));
        const Dokument a = erzeuge(w, {Liste::AusgeschiedenePaare, 0, 0});
        const auto &z = a.abschnitte[0].zeilen;
        QCOMPARE(z.size(), 8);
        for (int i = 0; i < 4; ++i) {
            QCOMPARE(z[i].zellen[0], QStringLiteral("7.–10."));
            QCOMPARE(z[i].zellen[4], QStringLiteral("5"));
        }
        for (int i = 4; i < 8; ++i)
            QCOMPARE(z[i].zellen[0], QStringLiteral("11.–14."));
        // C 16.2.2: Zahl der geschlagenen Teilnehmenden (7.–10. schlagen 11.–14.)
        for (int i = 0; i < 8; ++i)
            QCOMPARE(z[i].zellen[5], i < 4 ? QStringLiteral("4") : QStringLiteral("0"));
        // Ergebnisliste mit Plätzen der Vorrunde
        const Dokument e = ergebnisliste(w, 0);
        QCOMPARE(e.abschnitte.size(), 2);
        QCOMPARE(e.abschnitte[1].zeilen.size(), 8);
        QCOMPARE(e.abschnitte[1].zeilen[0].zellen[4], QStringLiteral("Vorrunde"));
        QCOMPARE(e.abschnitte[1].zeilen[0].zellen[5], QStringLiteral("4"));

        // Disqualifikation wegen Schrittbegrenzung (F I 10.2.3) eines Paares auf
        // 11.–14.: zählt bei niemandem als geschlagen (C 16.2.2, C 19.1) und
        // steht als Vermerk in Ergebnisliste und Turnierbericht.
        Veranstaltung dq = w;
        const int dqNr = z[7].zellen[1].toInt();
        setzeSchrittvermerk(dq.turniere[0].runden[0], dqNr, true);
        const Dokument a2 = erzeuge(dq, {Liste::AusgeschiedenePaare, 0, 0});
        for (const Zeile &x : a2.abschnitte[0].zeilen) {
            if (x.zellen[1].toInt() == dqNr) {
                QCOMPARE(x.zellen[5], QStringLiteral("–"));
            }
            else if (x.zellen[0] == QStringLiteral("7.–10."))
                QCOMPARE(x.zellen[5], QStringLiteral("3"));
        }
        // R2-AG-5: WDSF, Letzter der Runde mit Platz: „D“ steht dahinter.
        {
            Veranstaltung wd = dq;
            wd.turniere[0].zulassung = "WDSF";
            int mitD = 0;
            const Dokument d9 = erzeuge(wd, {Liste::AusgeschiedenePaare, 0, 0});
            const QList<Zeile> z9 = d9.abschnitte.value(0).zeilen;
            for (const Zeile &x : z9)
                if (x.zellen[1].toInt() == dqNr)
                    mitD += x.zellen[0].endsWith(QStringLiteral(" D"));
            QCOMPARE(mitD, 1);
        }
        const Dokument e2 = ergebnisliste(dq, 0);
        QCOMPARE(e2.abschnitte.size(), 3);
        QCOMPARE(e2.abschnitte[2].kopfzeilen.size(), 1);
        QVERIFY(e2.abschnitte[2].kopfzeilen[0].contains(QStringLiteral("Disqualifikation wegen Schrittbegrenzung")));
        const Dokument b2 = turnierbericht(dq, 0);
        bool imBericht = false;
        for (const Abschnitt &x : b2.abschnitte)
            imBericht |= x.kopfzeilen.join(u' ').contains(QStringLiteral("Disqualifikation wegen Schrittbegrenzung"))
                         && x.hinweise.join(u' ').contains(QStringLiteral("Protokoll der Kontrollkommission"));
        QVERIFY(imBericht);
        // Zurücknehmen entfernt den Vermerk wieder.
        entferneSchrittvermerk(dq.turniere[0].runden[0], dqNr);
        QCOMPARE(ergebnisliste(dq, 0).abschnitte.size(), 2);
    }

    // TSO 2027 D 5.5.6, F I 7.2.4: Aufstieg durch Beschluss als Vermerk in
    // Ergebnisliste und Turnierbericht (eigener Abschnitt mit Fundstelle).
    void aufstiegDurchBeschlussVermerk()
    {
        Veranstaltung w = mitRunden();
        w.regelwerk.tso = "2027";
        Turnier &t = w.turniere[0];
        t.turnierform = "LM";
        t.startklasse = "A"; // Plätze 1–3
        const Regelwerk &r = regelnDesTurniers(w, t);
        const Gesamtergebnis g = gesamtergebnisImTurnier(t, r);
        QCOMPARE(setzeAufstiegDurchBeschluss(t, r, g, 100, "Beschluss LTV", "2027-03-06T20:00"), std::string());
        const Dokument e = ergebnisliste(w, 0);
        int mitVermerk = 0;
        for (const Zeile &z : e.abschnitte[0].zeilen)
            if (z.zellen[2].contains(QStringLiteral("(Aufstieg durch Beschluss)"))) {
                ++mitVermerk;
                QCOMPARE(z.zellen[1], QStringLiteral("100"));
            }
        QCOMPARE(mitVermerk, 1);
        const Dokument b = turnierbericht(w, 0);
        bool abschnitt = false;
        for (const Abschnitt &a : b.abschnitte)
            if (a.ueberschrift == QStringLiteral("Aufstieg durch Beschluss")) {
                abschnitt = true;
                QCOMPARE(a.zeilen.size(), 1);
                QCOMPARE(a.zeilen[0].zellen[0], QStringLiteral("100"));
                QCOMPARE(a.zeilen[0].zellen[3], QStringLiteral("Beschluss LTV"));
                QVERIFY(a.kopfzeilen.join(u' ').contains(QStringLiteral("F I 7.2.4")));
            }
        QVERIFY(abschnitt);
        // Korrektur: Nr. 100 rutscht auf den letzten Platz der Endrunde. Kein Vermerk
        // mehr in der Ergebnisliste (wie ESV aufstieg = 0); der Bericht nennt den Grund.
        {
            Veranstaltung k = w;
            for (auto &tanz : k.turniere[0].runden.back().wertungen)
                std::swap(tanz[0], tanz[5]);
            const Dokument el = ergebnisliste(k, 0); // muss die Schleife überleben
            for (const Zeile &z : el.abschnitte[0].zeilen)
                QVERIFY(!z.zellen[2].contains(QStringLiteral("Aufstieg durch Beschluss")));
            bool grund = false;
            for (const Abschnitt &a : turnierbericht(k, 0).abschnitte)
                if (a.ueberschrift == QStringLiteral("Aufstieg durch Beschluss"))
                    grund = a.zeilen.value(0).zellen.value(3).contains(QStringLiteral("nicht zulässig"));
            QVERIFY(grund);
        }
        // Ohne Beschluss kein Abschnitt.
        nimmAufstiegDurchBeschlussZurueck(t, 100, "2027-03-06T20:05");
        for (const Abschnitt &a : turnierbericht(w, 0).abschnitte)
            QVERIFY(a.ueberschrift != QStringLiteral("Aufstieg durch Beschluss"));
    }

    // F I 6.6, C 16.3.4: Sonderstart als Vermerk in Startliste und Bericht;
    // C 16.3.3: Chairperson im Turnierbericht, wenn eingesetzt.
    void sonderstartUndChairperson()
    {
        Veranstaltung w = mitRunden();
        Turnier &t = w.turniere[0];
        t.meldungen[0].sonderstart = Sonderstart::MittanzenderSieger;
        t.meldungen[1].sonderstart = Sonderstart::Aufsteiger;
        const Dokument s = startliste(w, 0);
        const QString alle = [&] {
            QStringList l;
            for (const Zeile &z : s.abschnitte[0].zeilen)
                l << z.zellen[1];
            return l.join(u'|');
        }();
        QVERIFY(alle.contains(QStringLiteral("(mittanzender Sieger)")));
        QVERIFY(alle.contains(QStringLiteral("(Aufsteiger)")));
        Funktionaer c;
        c.id = 900;
        c.name = "Chair Testperson";
        w.funktionaere.push_back(c);
        t.rollen.chairmanId = 900;
        const Dokument b = turnierbericht(w, 0);
        bool chair = false, sonder = false;
        for (const Abschnitt &a : b.abschnitte)
            for (const Zeile &z : a.zeilen) {
                chair |= z.zellen.value(0) == QStringLiteral("Chairperson") && z.zellen.value(1).contains(QStringLiteral("Chair Testperson"));
                sonder |= z.zellen.value(2) == QStringLiteral("Aufsteiger");
            }
        QVERIFY(chair);
        QVERIFY(sonder);
    }

    // Zahlenspalten (Nr., Platz, Summe, Kreuze) werden nie gekürzt, auch bei
    // vierstelligen Startnummern; gekürzt werden nur Textspalten.
    void zahlenspaltenNieGekuerzt()
    {
        Veranstaltung w = mitRunden();
        Turnier &t = w.turniere[0];
        const std::pair<int, int> neu[] = {{100, 5}, {101, 571}, {102, 1465}, {110, 1999}};
        for (const auto &[alt, nr] : neu) {
            for (Meldung &m : t.meldungen)
                if (m.startnummer == alt)
                    m.startnummer = nr;
            for (Runde &r : t.runden) {
                std::replace(r.startnummern.begin(), r.startnummern.end(), alt, nr);
                for (auto &tanz : r.auslosung.gruppen)
                    for (auto &g : tanz)
                        std::replace(g.begin(), g.end(), alt, nr);
            }
        }
        // Lange Namen: Textspalten dürfen gekürzt werden
        w.starter[0].verein.name = std::string(120, 'X');
        QTemporaryDir ablage;
        for (Liste l : {Liste::Startliste, Liste::Ergebnisliste, Liste::Wertungstabelle, Liste::AusgeschiedenePaare,
                        Liste::QualifiziertePaare, Liste::Wertungen, Liste::KorrigierteStartliste}) {
            const int ri = eintrag(l).ebene == Ebene::Runde ? 0 : -1;
            const Dokument d = erzeuge(w, {l, 0, ri});
            QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
            QPdfWriter pdf(ablage.filePath(QStringLiteral("z.pdf")));
            Druckstatistik st;
            QVERIFY(drucke(d, pdf, &st) > 0);
            QVERIFY2(st.gekuerzteZahlen == 0, qPrintable(listenName(l)));
            if (l == Liste::Startliste) {
                QVERIFY(st.gekuerzteTexte > 0); // der lange Vereinsname
                QStringList nummern;
                for (const Zeile &z : d.abschnitte[0].zeilen)
                    nummern << z.zellen[0];
                for (const char *x : {"5", "571", "1465", "1999"})
                    QVERIFY(nummern.contains(QString::fromLatin1(x)));
            }
        }
    }

    // Strichcode: alle Striche werden gezeichnet, nicht nur der erste.
    void strichcodeVollstaendig()
    {
        FreiesFeld f;
        f.b = 90;
        f.h = 10;
        f.striche = {true, true, false, true, false, false, true, true, true};
        QImage bild(900, 100, QImage::Format_RGB32);
        bild.fill(Qt::white);
        QPainter p(&bild);
        zeichneFreiesFeld(p, f, 10, bild);
        p.end();
        for (std::size_t i = 0; i < f.striche.size(); ++i)
            QCOMPARE(qGray(bild.pixel(static_cast<int>(i) * 100 + 50, 50)) < 128, static_cast<bool>(f.striche[i]));
    }

    // Lange Paar- und Vereinsnamen brechen in der Zelle um, statt gekürzt zu werden.
    // TSO C 16.3.2: Vorkommnisse und Entscheidungen samt Begründung stehen ganz im Bericht, auch über Seiten hinweg.
    void turnierberichtUngekuerzt()
    {
        const auto absatz = [](const QString &name, int saetze) {
            QString s;
            for (int i = 1; i <= saetze; ++i)
                s += QStringLiteral("%1 %2: Der Turnierleiter hat nach Rücksprache mit dem Beisitzer entschieden (erfunden). ").arg(name).arg(i);
            return s + QStringLiteral("Entschieden von Tim Leitner.");
        };
        const auto drucken = [&](const QString &vorkommnisse, const QStringList &vermerke, const QString &datei, bool englisch = false) {
            Veranstaltung w = mitRunden();
            Turnier &t = w.turniere[0];
            t.ablauf.vorkommnisse = vorkommnisse.toStdString();
            for (const QString &x : vermerke)
                t.ablauf.vermerke.push_back({"2026-12-19T15:00:00", "Entscheidung", x.toStdString()});
            Druckauftrag a{Liste::Turnierbericht, 0};
            a.sprache = englisch ? DruckSprache::Englisch : DruckSprache::Deutsch;
            const Dokument d = erzeuge(w, a);
            const QDir ziel(qEnvironmentVariable("TZ_DRUCK_BEISPIEL", dir.path()));
            QPdfWriter pdf(ziel.filePath(datei));
            Druckstatistik st;
            const int seiten = drucke(d, pdf, &st);
            return std::pair{seiten, st.gekuerzteTexte + st.gekuerzteZahlen};
        };
        const auto kurz = drucken(QStringLiteral("Nichts Besonderes."), {}, QStringLiteral("bericht-kurz.pdf"));
        QCOMPARE(kurz.second, 0);
        // Zwei Zeilen Vorkommnisse, ein eigener Absatz, ein Vermerk über vier Zeilen
        const auto mittel = drucken(absatz(QStringLiteral("Vorfall"), 3) + QStringLiteral("\nZweiter Absatz."), {absatz(QStringLiteral("Vermerk"), 6)}, QStringLiteral("bericht-mittel.pdf"));
        QCOMPARE(mittel.second, 0);
        QVERIFY(mittel.first <= kurz.first + 1);
        // Beides länger als eine Seite: läuft auf weiteren Seiten weiter; ein Wort breiter als die Zeile wird geteilt.
        const auto lang = drucken(absatz(QStringLiteral("Vorfall"), 90) + QString(300, u'W'), {absatz(QStringLiteral("Vermerk"), 90), QStringLiteral("kurz")}, QStringLiteral("bericht-lang.pdf"));
        QCOMPARE(lang.second, 0);
        QVERIFY2(lang.first >= kurz.first + 3 && lang.first <= kurz.first + 6, qPrintable(QString::number(lang.first)));
        QCOMPARE(drucken(absatz(QStringLiteral("Vorfall"), 9), {absatz(QStringLiteral("Vermerk"), 9)}, QStringLiteral("bericht-en.pdf"), true).second, 0);
    }

    void langeNamenUngekuerzt()
    {
        Veranstaltung w = mitRunden();
        for (Starter &s : w.starter) {
            s.partner.vorname = "Maximilian";
            s.partner.nachname = "Mustermann-Beispiel";
            s.partnerin.vorname = "Anna-Katharina";
            s.partnerin.nachname = "Musterfrau";
            s.verein.name = "Tanzsportclub Blau-Gold Musterstadt";
        }
        for (Liste l : {Liste::Ergebnisliste, Liste::AusgeschiedenePaare, Liste::QualifiziertePaare,
                        Liste::StartlisteMitErgebnis, Liste::ErgebnisNachLtv}) {
            const Dokument d = erzeuge(w, {l, 0, eintrag(l).ebene == Ebene::Runde ? 0 : -1});
            QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
            QPdfWriter pdf(dir.filePath(QStringLiteral("lang.pdf")));
            Druckstatistik st;
            QVERIFY(drucke(d, pdf, &st) > 0);
            QVERIFY2(st.gekuerzteTexte == 0 && st.gekuerzteZahlen == 0, qPrintable(listenName(l)));
            const QDir ziel(qEnvironmentVariable("TZ_DRUCK_BEISPIEL", dir.path()));
            ziel.mkpath(QStringLiteral("alle-listen"));
            speicherePdf(d, ziel.filePath(QStringLiteral("alle-listen/lang-") + d.kennung + QStringLiteral(".pdf")));
        }
    }

    // R4-MT-1 (Prüfrunde 4, 2027-01-01): Die große Schrift der Moderationslisten kürzte Landesverband und Nation („T…“ für TBW).
    void moderationMitNationUngekuerzt()
    {
        Veranstaltung w = mitRunden();
        const char *ltv[] = {"TBW", "TNW", "HATV", "HTV", "LTVB", "NTV"};
        for (std::size_t i = 0; i < w.starter.size(); ++i) {
            Starter &s = w.starter[i];
            s.partner.vorname = "Thomas";
            s.partner.nachname = "Beispiel";
            s.partnerin.vorname = "Julia";
            s.partnerin.nachname = "Probemann";
            s.verein = {"TC Rot-Weiß Beispielhausen", ltv[i % 6], i % 6 == 2 ? "AUT" : "GER"};
        }
        for (const bool vermerk : {false, true}) {
            if (vermerk)
                w.turniere[0].meldungen[1].sonderstart = Sonderstart::MittanzenderSieger;
            for (const Druckauftrag &a : {Druckauftrag{Liste::Siegerehrungsliste, 0, -1}, Druckauftrag{Liste::Vorstellungsliste, 0, 1}}) {
                const Dokument d = erzeuge(w, a);
                QVERIFY(d.grosseSchrift);
                const QString text = texte(d).join(u'|');
                QVERIFY(text.contains(QStringLiteral("HATV")) && text.contains(QStringLiteral("AUT")));
                QPdfWriter pdf(dir.filePath(QStringLiteral("moderation-gross.pdf")));
                Druckstatistik st;
                QVERIFY(drucke(d, pdf, &st) > 0);
                QVERIFY2(st.gekuerzteTexte == 0 && st.gekuerzteZahlen == 0,
                         qPrintable(QStringLiteral("%1, Vermerk %2: %3 gekürzt").arg(listenName(a.liste)).arg(vermerk).arg(st.gekuerzteTexte + st.gekuerzteZahlen)));
            }
        }
    }

    // Ohne Kreuze (z. B. Import) kein aus Kreuzen abgeleiteter Platz: alle in
    // einer Runde Ausgeschiedenen teilen den Bereich der Runde; Runden werden
    // nach ihrer Lage benannt.
    void ausgeschiedeneOhneKreuze()
    {
        Veranstaltung w = mitRunden();
        Turnier &t = w.turniere[0];
        Runde zw = t.runden[0];
        zw.art = Rundenart::Vorrunde; // wie ein Import, der jede Kreuzrunde „Vorrunde“ nennt
        zw.startnummern.resize(10);
        zw.auslosung = {};
        t.runden.insert(t.runden.begin() + 1, zw);
        for (int i : {0, 1})
            for (auto &tanz : t.runden[static_cast<std::size_t>(i)].wertungen)
                for (auto &zeile : tanz)
                    std::fill(zeile.begin(), zeile.end(), 0);
        normalisiere(t);
        QCOMPARE(rundenBezeichnung(t, 1, tso()), QStringLiteral("1. Zwischenrunde"));
        const Dokument e = ergebnisliste(w, 0);
        QCOMPARE(e.abschnitte.size(), 2);
        const auto &z = e.abschnitte[1].zeilen;
        QCOMPARE(z.size(), 8);
        for (int i = 0; i < 4; ++i) {
            QCOMPARE(z[i].zellen[0], QStringLiteral("7.–10."));
            QCOMPARE(z[i].zellen[4], QStringLiteral("1. Zwischenrunde"));
        }
        for (int i = 4; i < 8; ++i) {
            QCOMPARE(z[i].zellen[0], QStringLiteral("11.–14."));
            QCOMPARE(z[i].zellen[4], QStringLiteral("Vorrunde"));
        }
        QVERIFY(e.abschnitte[1].hinweise.join(u' ').contains(QStringLiteral("Kreuze dieser Runde liegen nicht vor")));
        const Dokument a = erzeuge(w, {Liste::AusgeschiedenePaare, 0, 0});
        QCOMPARE(a.abschnitte[0].zeilen.size(), 4);
        QCOMPARE(a.abschnitte[0].zeilen[0].zellen[4], QStringLiteral("–"));
        QVERIFY(a.abschnitte[0].hinweise.join(u' ').contains(QStringLiteral("Kreuze dieser Runde liegen nicht vor")));
    }

    void wertungenKreuzrunde()
    {
        const Veranstaltung w = mitRunden();
        const Dokument d = erzeuge(w, {Liste::Wertungen, 0, 0});
        QCOMPARE(d.abschnitte.size(), 7); // Paar × WR, Übersicht je Tanz, 5 Tänze
        QCOMPARE(d.titel, QStringLiteral("Wertungen der Vorrunde"));
        QCOMPARE(d.abschnitte[0].zeilen.size(), 14);
        QCOMPARE(d.abschnitte[0].zeilen[0].zellen.mid(2), QStringList({"5", "5", "5", "5", "5", "25"}));
        const Abschnitt &g = d.abschnitte[1];
        QCOMPARE(g.zeilen.size(), 14);
        QCOMPARE(g.zeilen[0].zellen[7], QStringLiteral("25")); // Summe
        QCOMPARE(g.zeilen[0].zellen[8], QStringLiteral("✓"));
        int weiter = 0;
        for (const auto &z : g.zeilen)
            weiter += z.zellen[8] == QStringLiteral("✓");
        QCOMPARE(weiter, 6);
        const Abschnitt &lw = d.abschnitte[2];
        QCOMPARE(lw.zeilen.size(), 15); // 14 Paare + Summenzeile
        QCOMPARE(lw.zeilen.last().zellen, QStringList({"Σ", "6", "6", "6", "6", "6", "30"}));
        QCOMPARE(lw.zeilen[0].zellen.mid(1), QStringList({"x", "x", "x", "x", "x", "5"}));
        // Endrunde: Wertungstabelle
        const Dokument er = erzeuge(w, {Liste::Wertungen, 0, 1});
        QCOMPARE(er.abschnitte.size(), 6);
        QCOMPARE(er.abschnitte.last().ueberschrift, QStringLiteral("Gesamtergebnis"));
    }

    // --- Wertungsunterlagen (wertungslisten.cpp) -------------------------

    void wertungsmatrixen()
    {
        const Veranstaltung w = mitRunden(40, 3);
        const Dokument g = erzeuge(w, {Liste::WertungstabelleGesamt, 0});
        QVERIFY2(g.fehler.isEmpty(), qPrintable(g.fehler));
        QCOMPARE(g.abschnitte.size(), 3); // 40 Startnummern in Blöcken zu 15
        const Runde &r = w.turniere[0].runden[0];
        const auto summen = kreuzsummenDerRunde(r);
        const int wr = static_cast<int>(w.turniere[0].wertungsrichterIds.size());
        int geprueft = 0;
        for (const Abschnitt &a : g.abschnitte) {
            // WR-Zeilen, Ergebnis, Qual., Ergebnis Endrunde, Platz von/bis, geschlagene Paare
            QCOMPARE(a.zeilen.size(), wr + 6);
            QCOMPARE(a.zeilen[wr].zellen[0], QStringLiteral("Ergebnis der Vorrunde"));
            QCOMPARE(a.zeilen[wr + 1].zellen[0], QStringLiteral("Qual. für die Endrunde"));
            for (int c = 1; c < a.zeilen[0].zellen.size(); ++c) {
                const int nr = a.spalten[c].titel.toInt();
                int summe = 0;
                for (int k = 0; k < wr; ++k)
                    summe += a.zeilen[k].zellen[c].toInt();
                const auto i = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), nr)
                                                        - r.startnummern.begin());
                QCOMPARE(summe, summen[i]);
                QCOMPARE(a.zeilen[wr].zellen[c].toInt(), summen[i]);
                const auto &er = w.turniere[0].runden[1].startnummern;
                QCOMPARE(a.zeilen[wr + 1].zellen[c] == QStringLiteral("X"), std::find(er.begin(), er.end(), nr) != er.end());
                ++geprueft;
            }
        }
        QCOMPARE(geprueft, 40);
        // Vorläufig: ohne Endrunde und Plätze, auch schon vor der Endrunde
        Veranstaltung vor = mitRunden();
        vor.turniere[0].runden.pop_back();
        const Dokument l = erzeuge(vor, {Liste::VorlaeufigeWertungstabelle, 0});
        QVERIFY2(l.fehler.isEmpty(), qPrintable(l.fehler));
        QCOMPARE(l.abschnitte[0].zeilen.size(), wr + 1);
        vor.turniere[0].runden.clear();
        QVERIFY(!nichtVerfuegbar(vor, {Liste::VorlaeufigeWertungstabelle, 0}).isEmpty());
    }

    // Nach der Endrunde disqualifiziert: Die Skatingtabelle nennt die Plätze der Ergebnisliste.
    void skatingTabelleNachDisqualifikation()
    {
        Veranstaltung w = v;
        Runde &r = w.turniere[0].runden[0];
        const Endergebnis e = werteEndrunde(r.wertungen);
        std::size_t sieger = 0;
        for (std::size_t i = 0; i < e.plaetze.size(); ++i)
            if (e.plaetze[i].platz == 1)
                sieger = i;
        r.ausfaelle.push_back({r.startnummern[sieger], static_cast<int>(r.wertungen.size()), Ausfallart::Disqualifikation, false, "Test", {}});
        const Dokument d = erzeuge(w, {Liste::WertungstabelleSkating, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        std::map<int, QString> soll, ist;
        for (const Ergebniszeile &z : gesamtergebnisImTurnier(w.turniere[0], regelnDesTurniers(w, w.turniere[0])).zeilen)
            soll[z.startnummer] = z.status == Ergebnisstatus::Disqualifiziert ? QStringLiteral("D") : QString::fromStdString(platzText(z.platz));
        for (const Abschnitt &a : d.abschnitte)
            for (const Zeile &z : a.zeilen)
                if (!z.zellen.last().isEmpty())
                    ist[z.zellen[0].toInt()] = z.zellen.last();
        QCOMPARE(ist, soll);
        QCOMPARE(ist.at(r.startnummern[sieger]), QStringLiteral("D"));
        QVERIFY(d.abschnitte.last().hinweise.join(u' ').contains(QStringLiteral("disqualifiziert")));
    }

    // Jedes Paar hat seinen Platz genau einmal: bei der Summe, unter Regel 10 oder unter Regel 11.
    void skatingTabelle()
    {
        const Dokument d = erzeuge(v, {Liste::WertungstabelleSkating, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        const Runde &r = v.turniere[0].runden[0];
        const Endergebnis e = werteEndrunde(r.wertungen);
        QVERIFY(d.abschnitte.size() >= 2);
        for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
            QStringList plaetze;
            QStringList unter;
            for (const Abschnitt &a : d.abschnitte)
                for (const Zeile &z : a.zeilen)
                    if (z.zellen[0].toInt() == r.startnummern[i] && !z.zellen.last().isEmpty()) {
                        plaetze << z.zellen.last();
                        unter << a.ueberschrift;
                    }
            QCOMPARE(plaetze, QStringList{zahl(e.plaetze[i].platz)});
            if (e.plaetze[i].regel != 9 && !e.plaetze[i].geteilt)
                QVERIFY(unter[0].startsWith(QStringLiteral("Regel %1").arg(e.plaetze[i].regel)));
        }
        QDir ziel(qEnvironmentVariable("TZ_DRUCK_BEISPIEL", dir.path()));
        ziel.mkpath(QStringLiteral("alle-listen"));
        speicherePdf(d, ziel.filePath(QStringLiteral("alle-listen/skating-regel-10-11.pdf")));
        // Ohne Gleichstand nur die Summentabelle
        QCOMPARE(erzeuge(mitRunden(), {Liste::WertungstabelleSkating, 0}).abschnitte.size(), 1);
    }

    // Absolut gewertete Endrunde: keine Skating-Blätter, dafür Punkte (Ergebnisliste, Wertungen, Ergebnisliste AJS).
    void absoluteEndrundeOhneSkating()
    {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf && wdsf->regeln.ajs.vorhanden);
        Veranstaltung w = mitRunden();
        Turnier &t = w.turniere[0];
        const int fi = static_cast<int>(t.runden.size()) - 1;
        Runde &r = t.runden[static_cast<std::size_t>(fi)];
        r.wertungen.clear();
        { // AJS 24 vergibt Plätze: Tanzplätze, Regel und Skating-Tabelle bleiben.
            Veranstaltung s = w;
            Turnier &x = s.turniere[0];
            normalisiere(x);
            std::string f;
            QVERIFY2(stelleRundeAufAjsUm(x, fi, *wdsf, &f, "24"), f.c_str());
            Runde &e = x.runden[static_cast<std::size_t>(fi)];
            for (int d = 0; d < static_cast<int>(x.taenze.size()); ++d)
                for (int id : x.wertungsrichterIds)
                    for (std::size_t i = 0; i < e.startnummern.size(); ++i)
                        setzeAjsWerte(e.ajs, d, e.startnummern[i], id,
                                      std::vector<int>(ajsSpalten(e.ajs, d).size(), 900 - 10 * static_cast<int>(i)));
            const Dokument tabelle = erzeuge(s, {Liste::WertungstabelleSkating, 0});
            QVERIFY2(tabelle.fehler.isEmpty() && !tabelle.abschnitte.isEmpty(), qPrintable(tabelle.fehler));
            const Dokument liste = erzeuge(s, {Liste::Ergebnisliste, 0});
            QVERIFY2(liste.fehler.isEmpty(), qPrintable(liste.fehler));
            QStringList kopf;
            for (const Spalte &sp : liste.abschnitte[0].spalten)
                kopf << sp.titel;
            QVERIFY(kopf.contains(QStringLiteral("Regel")) && kopf.contains(QStringLiteral("Summe")));
            QCOMPARE(liste.abschnitte[0].zeilen[0].zellen[4], QStringLiteral("1"));
        }
        for (int id = 7; t.wertungsrichterIds.size() < 8; ++id) {
            w.wertungsrichter.push_back({id, std::string(1, static_cast<char>('A' + id)), "Richter " + std::to_string(id), {}, ""});
            t.wertungsrichterIds.push_back(id);
        }
        normalisiere(t);
        std::string fehler;
        QVERIFY2(stelleRundeAufAjsUm(t, fi, *wdsf, &fehler, "3.0"), fehler.c_str());
        r.ajs.toleranz = 100;
        // Die letzten beiden Startnummern gleich: geteilter Platz.
        const int n = static_cast<int>(r.startnummern.size());
        for (int d = 0; d < static_cast<int>(t.taenze.size()); ++d)
            for (int i = 0; i < n; ++i)
                for (int id : t.wertungsrichterIds)
                    setzeAjsWertung(r.ajs, d, r.startnummern[static_cast<std::size_t>(i)], id, 900 - 25 * std::min(i, n - 2),
                                    925 - 25 * std::min(i, n - 2));
        const AjsAuswertung e = werteAjsRunde(t, r);
        QVERIFY2(e.auswertbar, e.fehler.empty() ? "" : e.fehler.front().c_str());

        for (Liste l : {Liste::Wertungstabelle, Liste::WertungstabelleSkating}) {
            QVERIFY(nichtVerfuegbar(w, {l, 0}).contains(QStringLiteral("Ergebnisliste AJS")));
            QVERIFY(erzeuge(w, {l, 0}).abschnitte.isEmpty());
        }
        for (Liste l : {Liste::AjsErgebnis, Liste::AjsEinzelwertungen})
            QVERIFY(nichtVerfuegbar(w, {l, 0, fi}).isEmpty());

        const QString sieger = QString::fromStdString(ajsPunkteText(e.paare[e.rangfolge[0]].gesamt));
        const QString tanz = QString::fromStdString(ajsPunkteText(e.paare[e.rangfolge[0]].taenze[0].summe));
        const Dokument el = erzeuge(w, {Liste::Ergebnisliste, 0});
        QVERIFY2(el.fehler.isEmpty(), qPrintable(el.fehler));
        const Abschnitt &a = el.abschnitte[0];
        QStringList kopf;
        for (const Spalte &s : a.spalten)
            kopf << s.titel;
        QVERIFY(kopf.contains(QStringLiteral("Punkte")) && !kopf.contains(QStringLiteral("Regel")) && !kopf.contains(QStringLiteral("Summe")));
        for (const Zeile &z : a.zeilen)
            QCOMPARE(z.zellen.size(), a.spalten.size());
        QCOMPARE(a.zeilen[0].zellen[4], tanz);
        QCOMPARE(a.zeilen[0].zellen[kopf.indexOf(QStringLiteral("Punkte"))], sieger);
        QVERIFY(a.hinweise.join(u' ').contains(QStringLiteral("gleiche Gesamtpunktzahl")));
        QVERIFY(!a.hinweise.join(u' ').contains(QStringLiteral("Regel 11")));

        const Dokument wr = erzeuge(w, {Liste::Wertungen, 0, fi});
        QVERIFY2(wr.fehler.isEmpty(), qPrintable(wr.fehler));
        QVERIFY(::textabzug(wr).contains(sieger));
        QVERIFY(::textabzug(erzeuge(w, {Liste::WertungstabelleGesamt, 0})).contains(sieger));
        QDir ziel(qEnvironmentVariable("TZ_DRUCK_BEISPIEL", dir.path()));
        ziel.mkpath(QStringLiteral("alle-listen"));
        speicherePdf(el, ziel.filePath(QStringLiteral("alle-listen/ajs-endrunde-ergebnisliste.pdf")));
        speicherePdf(erzeuge(w, {Liste::AjsErgebnis, 0, fi}), ziel.filePath(QStringLiteral("alle-listen/ajs-endrunde-punkte.pdf")));
        speicherePdf(erzeuge(w, {Liste::AjsEinzelwertungen, 0, fi}), ziel.filePath(QStringLiteral("alle-listen/ajs-endrunde-einzelwertungen.pdf")));
    }

    // Gleichstand, den auch Regel 11 nicht trennt: 102 und 103 haben die Tanzplätze 3, 3, 4, 4 und alle
    // fünf Wertungen gleich. Der Rechenweg endet bei Regel 10 mit Platz 3, bei Regel 11 mit der Mehrheit von 20 Wertungen.
    void rechenwegBeiGleichstand()
    {
        Veranstaltung w = mitRunden();
        geteilterDritterPlatz(w);
        const Dokument d = erzeuge(w, {Liste::WertungstabelleSkating, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.abschnitte.size(), 3);
        const auto zelle = [](const Abschnitt &a, const QString &nr) {
            for (const Zeile &z : a.zeilen)
                if (z.zellen[0] == nr)
                    return z.zellen;
            return QStringList();
        };
        for (const char *nr : {"102", "103"}) {
            QCOMPARE(zelle(d.abschnitte[1], QLatin1String(nr)), QStringList({nr, "", "", "2 (6)", "", "", "", ""}));
            QCOMPARE(zelle(d.abschnitte[2], QLatin1String(nr)), QStringList({nr, "", "", "10 (30)", "20 (70)", "", "", "3,5"}));
        }
        QCOMPARE(zelle(d.abschnitte[2], QStringLiteral("101")), QStringList({"101", "", "", "", "", "", "", ""}));
        QVERIFY(d.abschnitte[2].hinweise.join(u' ').contains(QStringLiteral("auch Regel 11 trennt die Paare nicht")));
    }

    // Abgemeldete stehen in der gesamten Startliste mit Vermerk an ihrem Turnier.
    void gesamteStartlisteNenntAbmeldung()
    {
        Veranstaltung w = mitRunden();
        const auto text = [&] { return texte(erzeuge(w, {Liste::GesamteStartliste})).join(u'\n'); };
        const auto vorher = text().count(QStringLiteral("1 abgem."));
        QVERIFY(w.turniere[0].meldungen[0].status != Meldestatus::Abgemeldet);
        w.turniere[0].meldungen[0].status = Meldestatus::Abgemeldet;
        QCOMPARE(text().count(QStringLiteral("1 abgem.")), vorher + 1);
    }

    void individuelleWertungen()
    {
        const Veranstaltung w = mitRunden();
        const Dokument d = erzeuge(w, {Liste::IndividuelleWertungen, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QVERIFY(d.ohneKopf);
        QCOMPARE(d.abschnitte.size(), 14); // je Paar ein Streifen
        QCOMPARE(d.abschnitte[0].ueberschrift, QStringLiteral("100) Erik Muster0 / Eva Beispiel"));
        QCOMPARE(d.abschnitte[0].zeilen.size(), 6); // Vorrunde + 5 Tänze der Endrunde
        QCOMPARE(d.abschnitte[0].zeilen[0].zellen.mid(2), QStringList({"xxxxx", "xxxxx", "xxxxx", "xxxxx", "xxxxx", "25"}));
        QVERIFY(d.abschnitte[0].kopfzeilen.join(u' ').contains(QStringLiteral("Platz: 1. von 14 Paaren")));
        QCOMPARE(d.abschnitte[13].zeilen.size(), 1);
        QCOMPARE(d.abschnitte[13].zeilen[0].zellen[2], QStringLiteral("-----"));
        // Vor der Endrunde kein Platz
        Veranstaltung vor = w;
        vor.turniere[0].runden.pop_back();
        const Dokument o = erzeuge(vor, {Liste::IndividuelleWertungen, 0});
        QCOMPARE(o.abschnitte[0].kopfzeilen.size(), 1);
    }

    void ergebnisNachLtv()
    {
        Veranstaltung w = mitRunden();
        for (std::size_t i = 0; i < w.starter.size(); ++i)
            w.starter[i].verein.ltv = i % 2 ? "TNW" : "HTV";
        const Dokument d = erzeuge(w, {Liste::ErgebnisNachLtv, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        const auto &z = d.abschnitte[0].zeilen;
        QCOMPARE(z.size(), 16); // 14 Paare + 2 Verbände
        QVERIFY(z[0].trenner);
        QCOMPARE(z[0].zellen[0], QStringLiteral("HTV"));
        QCOMPARE(z[1].zellen.mid(3), QStringList({"1.", "1."}));
        QCOMPARE(z[2].zellen.mid(3), QStringList({"2.", "3."}));
        QCOMPARE(z[4].zellen.mid(3), QStringList({"4.–5.", "7.–10."}));
    }

    void ausgefuellteZettel()
    {
        const Veranstaltung w = mitRunden();
        const Dokument d = erzeuge(w, {Liste::AusgefuellteZettel, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.zettel.size(), 5);
        const Runde &r = w.turniere[0].runden[0];
        for (int k = 0; k < 5; ++k) {
            const WrZettel &z = d.zettel[k];
            QCOMPARE(z.eintraege.size(), 5);
            for (int i = 0; i < z.nummern.size(); ++i) {
                const auto s = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), z.nummern[i].toInt())
                                                        - r.startnummern.begin());
                int summe = 0;
                for (int ti = 0; ti < 5; ++ti) {
                    const bool x = r.wertungen[static_cast<std::size_t>(ti)][s][static_cast<std::size_t>(k)] != 0;
                    summe += x;
                    QCOMPARE(z.eintraege[ti][i], x ? QStringLiteral("X") : QStringLiteral("-"));
                }
                QCOMPARE(z.summen[i], QString::number(summe));
            }
        }
        const Dokument e = erzeuge(w, {Liste::AusgefuellteZettel, 0, 1});
        QCOMPARE(e.zettel.size(), 25);
        QCOMPARE(e.zettel[0].eintraege[0], QStringList({"1", "2", "3", "4", "5", "6"}));
        QVERIFY(e.zettel[0].summen.isEmpty());
        // Das Formular selbst bleibt leer; ohne Wertungen gibt es keinen ausgefüllten Zettel.
        QVERIFY(erzeuge(w, {Liste::Wertungsrichterzettel, 0, 0}).zettel[0].eintraege.isEmpty());
        Veranstaltung leer = w;
        leer.turniere[0].runden[0].wertungen.clear();
        QVERIFY(!nichtVerfuegbar(leer, {Liste::AusgefuellteZettel, 0, 0}).isEmpty());
    }

    // Prüfrunde 2026-12-31, DTV-2: Bei einem Lift blieb das Feld leer und sah aus wie eine vergessene Wertung (TSO F I 6.7.2).
    void ausgefuellteZettelMitLift()
    {
        Veranstaltung w = mitRunden();
        Turnier &t = w.turniere[0];
        Runde &kreuz = t.runden[0], &ende = t.runden[1];
        const auto feld = [](const Dokument &d, int zettel, int tanz, int nr) {
            const WrZettel &z = d.zettel[zettel];
            return z.eintraege[tanz][z.nummern.indexOf(QString::number(nr))];
        };
        // Endrunde: B gibt Nr. 100 im Tango „L“, ein Platz steht nicht auf dem Zettel.
        const int b = effektiveWertungsrichter(t, ende)[1], nr = ende.startnummern[0];
        ende.lifts.push_back({nr, effektiveTaenze(t, ende)[1], b});
        ende.wertungen[1][0][1] = 0;
        const Dokument e = erzeuge(w, {Liste::AusgefuellteZettel, 0, 1}); // je Wertungsrichter fünf Zettel, einer je Tanz
        QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
        QCOMPARE(feld(e, 5 + 1, 0, nr), QStringLiteral("L"));
        for (int zettel = 0; zettel < e.zettel.size(); ++zettel)
            QCOMPARE(e.zettel[zettel].eintraege[0].count(QStringLiteral("L")), zettel == 6 ? 1 : 0);
        // Kreuzrunde (nur vom Digi): Das Kreuz bleibt, wie gegeben, und zählt weiter.
        const Dokument vorher = erzeuge(w, {Liste::AusgefuellteZettel, 0, 0});
        const int mit = kreuz.startnummern[0], ohne = kreuz.startnummern[1];
        kreuz.wertungen[0][0][0] = 1;
        kreuz.wertungen[0][1][0] = 0;
        for (int n : {mit, ohne})
            kreuz.lifts.push_back({n, effektiveTaenze(t, kreuz)[0], effektiveWertungsrichter(t, kreuz)[0]});
        const Dokument k = erzeuge(w, {Liste::AusgefuellteZettel, 0, 0});
        QCOMPARE(feld(k, 0, 0, mit), QStringLiteral("X L"));
        QCOMPARE(feld(k, 0, 0, ohne), QStringLiteral("- L"));
        QCOMPARE(k.zettel[1].eintraege, vorher.zettel[1].eintraege);
    }

    // Prüfrunde 2026-12-31, DTV-3/BC-07: Jeder Bericht nannte ausgefallene und disqualifizierte Paare der Endrunde „Letzte“, auch ohne
    // Vorfall. Wer aufgibt, wird normal platziert (F I 6.7.5), wer disqualifiziert ist, hat keinen Platz (C 19.1).
    void berichtNenntDisqualifikationNurMitAnlass()
    {
        const auto hinweise = [](const Veranstaltung &v, DruckSprache s = DruckSprache::Deutsch) {
            Druckauftrag a{Liste::Turnierbericht, 0};
            a.sprache = s;
            const Dokument d = erzeuge(v, a);
            return d.fehler + d.abschnitte.last().hinweise.join(u'|');
        };
        Veranstaltung w = mitRunden();
        QVERIFY2(!hinweise(w).contains(QStringLiteral("isqualifiziert")) && !hinweise(w).contains(QStringLiteral("Letzte")), qPrintable(hinweise(w)));
        Veranstaltung aufgabe = w;
        aufgabe.turniere[0].runden[1].ausfaelle.push_back({102, 2, Ausfallart::Aufgabe, {}, {}});
        QVERIFY2(!hinweise(aufgabe).contains(QStringLiteral("isqualifiziert")) && !hinweise(aufgabe).contains(QStringLiteral("Letzte")),
                 qPrintable(hinweise(aufgabe)));
        Veranstaltung dq = w;
        dq.turniere[0].runden[1].ausfaelle.push_back({102, 2, Ausfallart::Disqualifikation, {}, "Grund"});
        QVERIFY2(hinweise(dq).contains(QStringLiteral("D = disqualifiziert, ohne Platz")) && hinweise(dq).contains(QStringLiteral("TSO C 19.1"))
                     && !hinweise(dq).contains(QStringLiteral("Veranstalter")),
                 qPrintable(hinweise(dq)));
        QVERIFY2(hinweise(dq, DruckSprache::Englisch).contains(QStringLiteral("DQ = disqualified, without place")), qPrintable(hinweise(dq, DruckSprache::Englisch)));
    }

    // Immer englisch, auch bei deutscher Druckoption.
    void wdsfTurnierbericht()
    {
        const Dokument d = erzeuge(mitRunden(), {Liste::WdsfTurnierbericht, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.sprache, DruckSprache::Englisch);
        QCOMPARE(d.titel, QStringLiteral("Competition Report"));
        QCOMPARE(d.abschnitte.size(), 3);
        QCOMPARE(d.abschnitte[1].zeilen.size(), 6);
        QCOMPARE(d.abschnitte[2].zeilen[0].zellen, QStringList({"No. of couples danced", "14", "6"}));
        // Prüfrunde 2026-12-31, WC-4: Der Bericht nannte bei Disqualifikation eine Entscheidung des Veranstalters.
        Veranstaltung w = mitRunden();
        w.turniere[0].zulassung = "WDSF";
        w.turniere[0].runden[1].ausfaelle.push_back({102, 2, Ausfallart::Disqualifikation, {}, "Grund"});
        Druckauftrag a{Liste::Turnierbericht, 0};
        a.sprache = DruckSprache::Englisch;
        const QString text = ::textabzug(erzeuge(w, a), false);
        QVERIFY2(text.contains(QStringLiteral("DQ = disqualified")) && !text.contains(QStringLiteral("rganiser's")), qPrintable(text));
    }

    // WDSF-Zertifizierung 3.10: alle Offiziellen eines Turniers mit Funktion, Buchstabe, Name und Land.
    void offizielleDesTurniers()
    {
        const Dokument d = erzeuge(mitRunden(), {.liste = Liste::OffizielleDesTurniers, .sprache = DruckSprache::Englisch});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.abschnitte[0].zeilen.size(), 2 + 5);
        QCOMPARE(d.abschnitte[0].zeilen[0].zellen.mid(1, 2), QStringList({"Tom Leiter", "GER"}));
        QCOMPARE(d.abschnitte[0].zeilen[2].zellen.mid(0, 3), QStringList({"Adjudicator A", "Richterin A. Erfunden", "GER"}));
    }

    // Protokoll und Musik/DJ können mehrere Personen haben; die Spalte Musik/DJ steht nur da, wenn jemand eingetragen ist.
    void protokollUndMusik()
    {
        Veranstaltung v = mitRunden();
        const auto spalten = erzeuge(v, {Liste::EinsatzplanTurnierleitung, -1}).abschnitte[0].spalten.size();
        v.turniere[0].rollen.protokollIds = {2, 1};
        v.turniere[0].rollen.musikIds = {1, 2};
        const Dokument plan = erzeuge(v, {Liste::EinsatzplanTurnierleitung, -1});
        const QString eins = QString::fromStdString(findeFunktionaer(v, 1)->name), zwei = QString::fromStdString(findeFunktionaer(v, 2)->name);
        QCOMPARE(plan.abschnitte[0].spalten.size(), spalten + 1);
        QCOMPARE(plan.abschnitte[0].zeilen[0].zellen.value(4), zwei + QStringLiteral(", ") + eins);
        QCOMPARE(plan.abschnitte[0].zeilen[0].zellen.value(6), eins + QStringLiteral(", ") + zwei);
        const Dokument d = erzeuge(v, {.liste = Liste::OffizielleDesTurniers, .sprache = DruckSprache::Englisch});
        QCOMPARE(d.abschnitte[0].zeilen.size(), 6 + 5);
        QCOMPARE(d.abschnitte[0].zeilen[4].zellen.mid(0, 2), QStringList({"Music/DJ", eins}));
    }

    // WDSF-Zertifizierung 3.14: je Wertungsrichter die Prüfsummen aller Runden, dreifach mit den drei Unterschriften.
    void wdsfPruefsummen()
    {
        Veranstaltung v = mitRunden();
        QVERIFY(!erzeuge(v, {Liste::WdsfPruefsummen, 0}).fehler.isEmpty()); // DTV-Turnier (DTV 4.4)
        Turnier &t = v.turniere[0];
        t.zulassung = "WDSF";
        const Dokument d = erzeuge(v, {Liste::WdsfPruefsummen, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.sprache, DruckSprache::Englisch);
        QCOMPARE(d.abschnitte.size(), 5 * 3);
        for (const char *fuer : {"adjudicator", "scrutineer", "chairperson"})
            QCOMPARE(std::count_if(d.abschnitte.begin(), d.abschnitte.end(), [&](const Abschnitt &a) { return a.ueberschrift.contains(QLatin1String(fuer)); }), 5);
        for (const Abschnitt &a : d.abschnitte) {
            QCOMPARE(a.unterschriften.size(), 3);
            QCOMPARE(a.zeilen.size(), static_cast<qsizetype>(t.runden.size()));
            QCOMPARE(a.zeilen.first().zellen[1], QStringLiteral("1"));
            QCOMPARE(a.zeilen.last().zellen[1], QStringLiteral("F"));
        }
        for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
            const int s = wdsfPruefsummeDerRunde(t, ri, 3);
            QVERIFY(s >= 0);
            QCOMPARE(d.abschnitte[6].zeilen[ri].zellen[2], QString::number(s)); // C, erstes Exemplar
            auto &w = t.runden[static_cast<std::size_t>(ri)].wertungen[0];
            std::swap(w[0][2], w[1][2]); // andere Wertung, andere Prüfsumme
            if (w[0][2] != w[1][2])
                QVERIFY(wdsfPruefsummeDerRunde(t, ri, 3) != s);
        }
        QTemporaryDir dir;
        QString fehler;
        QVERIFY(speicherePdf(d, dir.filePath("pruefsummen.pdf"), &fehler) >= 5);
    }

    void nationenVereine()
    {
        const Veranstaltung w = mitRunden();
        const Dokument d = erzeuge(w, {Liste::NationenVereine, 0, 0});
        QCOMPARE(d.abschnitte.size(), 2);
        int summe = 0;
        for (const auto &z : d.abschnitte[0].zeilen)
            summe += z.zellen[1].toInt();
        QCOMPARE(summe, 14);
        QCOMPARE(d.abschnitte[0].zeilen[0].zellen, QStringList({"GER", "8"}));
        QCOMPARE(d.abschnitte[1].zeilen.size(), 3);
        QCOMPARE(erzeuge(w, {Liste::NationenVereine, 0, 1}).abschnitte[0].zeilen.size(), 3); // Endrunde: 6 Paare
    }

    void veranstaltungslisten()
    {
        const Veranstaltung w = mitRunden();
        const Dokument wr = erzeuge(w, {Liste::Wertungsrichterliste, -1});
        QCOMPARE(wr.abschnitte[0].zeilen.size(), 6);
        QCOMPARE(wr.abschnitte[0].zeilen[1].zellen[5], QStringLiteral("2")); // B: beide Turniere
        QVERIFY(wr.turnier.isEmpty());
        const Dokument plan = erzeuge(w, {Liste::WertungsrichterEinsatzplan, -1});
        QVERIFY(plan.querformat);
        QCOMPARE(plan.abschnitte[0].spalten.size(), 2 + 2 + 1);
        QCOMPARE(plan.abschnitte[0].zeilen[1].zellen.mid(2), QStringList({"x", "x", "2"}));
        QCOMPARE(plan.abschnitte[0].zeilen[5].zellen.mid(2), QStringList({"", "x", "1"}));
        const Dokument tl = erzeuge(w, {Liste::EinsatzplanTurnierleitung, -1});
        QCOMPARE(tl.abschnitte[0].zeilen[0].zellen[2], QStringLiteral("Tom Leiter"));
        QCOMPARE(tl.abschnitte[0].zeilen[0].zellen[3], QStringLiteral("Bea Sitzer"));
        const Dokument prog = erzeuge(w, {Liste::Programm, -1});
        QCOMPARE(prog.abschnitte.size(), 2); // zwei Tage
        QCOMPARE(prog.abschnitte[0].zeilen[0].zellen[3], QStringLiteral("15")); // 16 gemeldet, 1 abgemeldet
        QVERIFY(prog.abschnitte[0].ueberschrift.contains(QStringLiteral("19. Dezember 2026")));
        // Zeitplan: ohne Plan mit Grund, sonst je Tag und Fläche ein Abschnitt mit Stand.
        QVERIFY(!erzeuge(w, {Liste::Zeitplan, -1}).fehler.isEmpty());
        Veranstaltung zp = w;
        zp.turniere[0].datum = "2026-12-19";
        zp.turniere[0].uhrzeit = "14:00";
        QVERIFY(planeTurnierEin(zp, zp.turniere[0].id, "2026-12-19", 0));
        Dokument plan2 = erzeuge(zp, {Liste::Zeitplan, -1});
        QVERIFY2(plan2.fehler.isEmpty(), qPrintable(plan2.fehler));
        QCOMPARE(plan2.abschnitte.size(), 1);
        QCOMPARE(plan2.abschnitte[0].zeilen[0].zellen[0], QStringLiteral("14:00"));
        QVERIFY(plan2.abschnitte[0].zeilen.last().zellen[2].endsWith(QStringLiteral("Siegerehrung")));
        QCOMPARE(plan2.abschnitte[0].kopfzeilen, QStringList(QStringLiteral("Stand: Entwurf")));
        veroeffentlicheZeitplan(zp, "2026-12-01T10:00:00");
        QCOMPARE(erzeuge(zp, {Liste::Zeitplan, -1}).abschnitte[0].kopfzeilen,
                 QStringList(QStringLiteral("Stand: veröffentlicht am 01.12.2026 10:00")));
        Druckauftrag en{Liste::Zeitplan, -1};
        en.sprache = DruckSprache::Englisch;
        leereFehlendeDruckuebersetzungen();
        zp.zeitplan.tage[0].beginn = "15:00";
        {
            // Noch ohne Meldungen: Das Turnier steht im Plan, die Paarzahl bleibt offen.
            Veranstaltung ohne = zp;
            ohne.turniere[0].meldungen.clear();
            ohne.turniere[0].runden.clear();
            ohne.turniere[0].ablauf = {};
            const Dokument d = erzeuge(ohne, {Liste::Zeitplan, -1});
            QVERIFY(!d.abschnitte.isEmpty() && !d.abschnitte[0].zeilen.isEmpty());
            QCOMPARE(d.abschnitte[0].zeilen[0].zellen[3], QStringLiteral("–"));
        }
        plan2 = erzeuge(zp, en);
        QCOMPARE(plan2.abschnitte[0].kopfzeilen,
                 QStringList(QStringLiteral("Status: draft, changed since publication on 1 Dec 2026, 10:00")));
        QCOMPARE(fehlendeDruckuebersetzungen(), QStringList());
        const Dokument ges = erzeuge(w, {Liste::GesamteStartliste, -1});
        QCOMPARE(ges.abschnitte[0].zeilen.size(), 16);
        QCOMPARE(erzeuge(w, {Liste::WertungsrichterPanels, -1}).abschnitte[0].zeilen.size(), 5);
        QCOMPARE(erzeuge(w, {Liste::Offizielle, -1}).abschnitte[0].zeilen.size(), 2);
        const Dokument b = erzeuge(w, {Liste::BlankoEndrundentabelle, -1});
        QCOMPARE(b.abschnitte.size(), 6);
        QVERIFY(b.querformat && b.abschnitte[0].gitter);
        QVERIFY(!erzeuge(Veranstaltung{}, {Liste::Programm, -1}).fehler.isEmpty());
        QVERIFY(!erzeuge(Veranstaltung{}, {Liste::WertungsrichterPanels, -1}).fehler.isEmpty());
    }

    // --- Zeichnen ---------------------------------------------------------

    void umbruch80Paare()
    {
        const Veranstaltung w = mitRunden(80, 10);
        Druckstatistik st;
        QPdfWriter pdf(dir.filePath(QStringLiteral("80.pdf")));
        pdf.setResolution(300);
        Dokument d = erzeuge(w, {Liste::Startliste, 0});
        QCOMPARE(d.abschnitte[0].zeilen.size(), 82);
        const int seiten = drucke(d, pdf, &st);
        QVERIFY(seiten >= 2);
        QCOMPARE(st.tabellenkoepfe, seiten); // Kopf auf jeder Seite wiederholt
        pruefePdf(dir.filePath(QStringLiteral("80.pdf")), seiten);
        // WR-Zettel mit 10 Gruppen: großes Feld, je WR und Tanz ein Blatt
        Druckstatistik zs;
        QPdfWriter pdf2(dir.filePath(QStringLiteral("80-wr.pdf")));
        pdf2.setResolution(300);
        const Dokument z = erzeuge(w, {Liste::Wertungsrichterzettel, 0, 0});
        const int wr = static_cast<int>(w.turniere[0].wertungsrichterIds.size());
        QCOMPARE(z.zettel.size(), wr * 5);
        const int zseiten = drucke(z, pdf2, &zs);
        QCOMPARE(zseiten, wr * 5);
        QCOMPARE(zs.tabellenkoepfe, zseiten);
        QCOMPARE(zs.gekuerzteZahlen, 0);
    }

    void mehrereListenEinAuftrag()
    {
        const Veranstaltung w = mitRunden();
        QList<Dokument> docs = {erzeuge(w, {Liste::Startliste, 0}), erzeuge(w, {Liste::WertungsrichterEinsatzplan, -1}),
                                erzeuge(w, {Liste::Wertungsrichterzettel, 0, 0})};
        Druckstatistik st;
        QPdfWriter pdf(dir.filePath(QStringLiteral("mehrere.pdf")));
        pdf.setResolution(300);
        const int seiten = drucke(docs, pdf, &st);
        QCOMPARE(st.seitenJeDokument, QList<int>({1, 1, 5}));
        QCOMPARE(seiten, 7);
        pruefePdf(dir.filePath(QStringLiteral("mehrere.pdf")), 7);
        // Ausrichtung im Auftrag überschreibt die Vorgabe
        Druckauftrag a{Liste::WertungsrichterEinsatzplan, -1};
        a.ausrichtung = Ausrichtung::Hoch;
        QVERIFY(!erzeuge(w, a).querformat);
        a.liste = Liste::Startliste;
        a.turnierIndex = 0;
        a.ausrichtung = Ausrichtung::Quer;
        QVERIFY(erzeuge(w, a).querformat);
        // Fehlerhaftes Dokument im Auftrag: nichts gedruckt
        docs << erzeuge(w, {Liste::QualifiziertePaare, 0, 1});
        QCOMPARE(speicherePdf(docs, dir.filePath(QStringLiteral("nein.pdf"))), -1);
    }

    // Neue Turnierunterlagen, Urkunden und Startnummern: erzeugbar, ohne
    // gekürzte Zahlen, freie Blätter in der erwarteten Zahl.
    void turnierunterlagen()
    {
        Veranstaltung w = mitRunden();
        QTemporaryDir ablage;
        const QString beispiel = qEnvironmentVariable("TZ_DRUCK_BEISPIEL");
        QDir ziel(beispiel.isEmpty() ? ablage.path() : beispiel);
        ziel.mkpath(QStringLiteral("druck-beispiele"));
        ziel.cd(QStringLiteral("druck-beispiele"));
        for (Liste l : {Liste::Turnierbericht, Liste::StartlisteMitErgebnis, Liste::WertungstabelleGesamt,
                        Liste::Qualifikationsuebersicht, Liste::Deckblatt, Liste::Urkunden, Liste::Startnummern}) {
            const Dokument d = erzeuge(w, {l, 0, -1});
            QVERIFY2(d.fehler.isEmpty(), qPrintable(listenName(l) + QStringLiteral(": ") + d.fehler));
            QPdfWriter pdf(ziel.filePath(eintrag(l).kennung + QStringLiteral(".pdf")));
            pdf.setResolution(150);
            Druckstatistik st;
            QVERIFY(drucke(d, pdf, &st) > 0);
            QCOMPARE(st.gekuerzteZahlen, 0);
        }
        // Deckblatt: eine eingesetzte Chairperson steht dabei, sonst fehlt die Zeile.
        const auto chair = [](const Veranstaltung &x) {
            for (const Abschnitt &a : erzeuge(x, {Liste::Deckblatt, 0, -1}).abschnitte)
                for (const Zeile &z : a.zeilen)
                    if (z.zellen.value(0) == QLatin1String("Chairperson:"))
                        return z.zellen.value(2);
            return QString();
        };
        Veranstaltung mitChair = w;
        Funktionaer cp;
        cp.id = 901;
        cp.name = "Carla Vorsitz";
        mitChair.funktionaere.push_back(cp);
        mitChair.turniere[0].rollen.chairmanId = 901;
        QCOMPARE(chair(mitChair), QStringLiteral("Carla Vorsitz"));
        mitChair.turniere[0].rollen.chairmanId = 0;
        QVERIFY(chair(mitChair).isEmpty());
        // Startnummern: je Nummer ein Blatt bzw. eine A5-Hälfte
        Startnummernauftrag sa;
        sa.turnierIndex = 0;
        const int n = static_cast<int>(startnummernFuer(w, sa).size());
        QVERIFY(n > 2);
        QCOMPARE(startnummern(w, sa).freieSeiten.size(), (n + 1) / 2);
        sa.a5 = false;
        sa.layout = kFesteAusgabe; // A4 quer
        sa.kopf = QStringLiteral("Frühjahrsball");
        sa.fuss = QStringLiteral("Mit freundlicher Unterstützung: Bäckerei Erfunden");
        QCOMPARE(startnummern(w, sa).freieSeiten.size(), n);
        QVERIFY(startnummern(w, sa).querformat);
        speicherePdf(startnummern(w, sa), ziel.filePath(QStringLiteral("startnummern-a4.pdf")));
        sa.auswahl = Startnummernauftrag::Auswahl::Einzeln;
        Startnummernauftrag turnier0;
        turnier0.turnierIndex = 0;
        sa.nummer = startnummernFuer(w, turnier0).back();
        QCOMPARE(startnummern(w, sa).freieSeiten.size(), 1);
        sa.auswahl = Startnummernauftrag::Auswahl::NurAnwesende;
        for (auto &m : w.turniere[0].meldungen)
            m.anwesenheit = Anwesenheit::Offen;
        QVERIFY(!startnummern(w, sa).fehler.isEmpty()); // niemand als anwesend vermerkt
        w.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        QCOMPARE(startnummern(w, sa).freieSeiten.size(), 1);
        // Je Turnier vergebene Nummern: ein Blatt je Meldung, nach Turnieren geordnet
        Startnummernauftrag alle;
        w.startnummernModus = StartnummernModus::JeTurnier;
        std::vector<int> einzeln;
        for (int i = 0; i < static_cast<int>(w.turniere.size()); ++i) {
            Startnummernauftrag eins;
            eins.turnierIndex = i;
            const std::vector<int> n1 = startnummernFuer(w, eins);
            einzeln.insert(einzeln.end(), n1.begin(), n1.end());
        }
        QCOMPARE(startnummernFuer(w, alle), einzeln);
        w.startnummernModus = StartnummernModus::Einheitlich;
        QVERIFY(startnummern(w, alle).fehler.isEmpty());
        // Getrennte Nummernkreise: Ein Solist mit der Nummer eines Paares bekommt sein eigenes Blatt.
        {
            Veranstaltung x = w;
            const std::vector<int> vorher = startnummernFuer(x, alle);
            Starter solo;
            solo.id = naechsteId(x.starter);
            solo.art = StarterArt::Einzel;
            solo.partner.nachname = "Solist";
            solo.globaleNummer = vorher.front();
            x.starter.push_back(solo);
            Turnier t;
            t.id = naechsteId(x.turniere);
            Meldung m;
            m.starterId = solo.id;
            m.startnummer = vorher.front();
            t.meldungen.push_back(m);
            x.turniere.push_back(t);
            const std::vector<int> nachher = startnummernFuer(x, alle);
            QCOMPARE(nachher.size(), vorher.size() + 1);
            QCOMPARE(nachher.back(), vorher.front());
            QCOMPARE(startnummernWerte(x, -1, vorher.front(), {}, {}, DruckSprache::Deutsch, solo.id).value(QStringLiteral("paar")),
                     QStringLiteral("Solist"));
            // Doppelte Nummer: Die Art steht auf beiden Blättern, auf den übrigen nichts.
            const auto blaetterMit = [](const Dokument &d, const QString &wort) {
                int n = 0;
                for (const FreieSeite &s : d.freieSeiten)
                    for (const FreiesFeld &f : s.felder)
                        n += f.text.contains(wort);
                return n;
            };
            Startnummernauftrag fest = alle;
            fest.layout = kFesteAusgabe;
            fest.kopf.clear();
            QCOMPARE(blaetterMit(startnummern(x, fest), QStringLiteral("Einzel")), 1);
            QCOMPARE(blaetterMit(startnummern(x, fest), QStringLiteral("Paar")), 1);
            // Gesamtstartliste: Paare und Solisten getrennt.
            const Dokument liste = erzeuge(x, {Liste::GesamteStartliste, -1});
            QCOMPARE(liste.abschnitte.size(), 2);
            QCOMPARE(liste.abschnitte.last().zeilen.size(), 1);
            // Je Turniertag: Tag auf jedem Blatt, Auswahl nach Tag.
            x.startnummernModus = StartnummernModus::JeTag;
            for (Turnier &y : x.turniere)
                y.datum = "2027-05-01";
            x.turniere.back().datum = "2027-05-02";
            QCOMPARE(blaetterMit(startnummern(x, fest), QStringLiteral("02.05.2027")), 1);
            Startnummernauftrag sonntag = alle;
            sonntag.tag = "2027-05-02";
            QCOMPARE(startnummernFuer(x, sonntag), (std::vector<int>{vorher.front()}));
        }
        // Urkunden: Auswahl und Vordruck
        Urkundenauftrag ua;
        const int alleUrkunden = static_cast<int>(urkunden(w, ua).freieSeiten.size());
        ua.auswahl = Urkundenauftrag::Auswahl::Endrunde;
        const int endrunde = static_cast<int>(urkunden(w, ua).freieSeiten.size());
        QVERIFY(endrunde > 0 && endrunde < alleUrkunden);
        ua.auswahl = Urkundenauftrag::Auswahl::Plaetze;
        ua.von = 1;
        ua.bis = 3;
        QCOMPARE(urkunden(w, ua).freieSeiten.size(), 3);
        ua.eigeneDarstellung = true;
        ua.darstellung.aufVordruck = true;
        ua.darstellung.obenMm = 120;
        const Dokument vordruck = urkunden(w, ua);
        QVERIFY(std::none_of(vordruck.freieSeiten[0].felder.begin(), vordruck.freieSeiten[0].felder.end(),
                             [](const FreiesFeld &f) { return f.rahmen || f.text == QStringLiteral("Urkunde"); }));
        QVERIFY(std::all_of(vordruck.freieSeiten[0].felder.begin(), vordruck.freieSeiten[0].felder.end(),
                            [](const FreiesFeld &f) { return f.y >= 119; }));
        speicherePdf(vordruck, ziel.filePath(QStringLiteral("urkunden-vordruck.pdf")));
        QCOMPARE(unterlagenpaket(w, 0).size(), 6);
        speicherePdf(unterlagenpaket(w, 0), ziel.filePath(QStringLiteral("unterlagenpaket.pdf")));
    }

    // englische Ausdrucke. Jeder feste Text steht in der Begriffstabelle,
    // Überschriften, Datum und Zahlen sind englisch, die deutsche Ausgabe bleibt.
    // --- Moderation und Siegerehrung --------------------------------

    void siegerehrungReihenfolge()
    {
        Druckauftrag a{Liste::Siegerehrungsliste, 0};
        const Dokument d = erzeuge(v, a);
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.runde, QStringLiteral("Endrunde"));
        const Dokument erg = ergebnisliste(v, 0);
        // Vom letzten Endrundenplatz zu Platz 1: umgekehrte Ergebnisliste.
        QStringList folge, ergebnisfolge;
        for (const Zeile &z : d.abschnitte[0].zeilen)
            folge << z.zellen[1];
        for (const Zeile &z : erg.abschnitte[0].zeilen)
            ergebnisfolge.prepend(z.zellen[1]);
        QCOMPARE(folge, ergebnisfolge);
        QCOMPARE(d.abschnitte[0].zeilen.first().zellen[0], QStringLiteral("6."));
        QCOMPARE(d.abschnitte[0].zeilen.last().zellen[0], QStringLiteral("1."));
        QVERIFY(d.abschnitte[0].zeilen.last().hervorheben);
        // Wählbar: von Platz 1 abwärts.
        a.siegerehrungAbPlatzEins = true;
        const Dokument auf = erzeuge(v, a);
        QCOMPARE(auf.abschnitte[0].zeilen.first().zellen[0], QStringLiteral("1."));
        QCOMPARE(auf.abschnitte[0].zeilen.first().zellen[1], erg.abschnitte[0].zeilen.first().zellen[1]);
        QVERIFY(auf.abschnitte[0].hinweise.contains(QStringLiteral("Siegerehrung von Platz 1 abwärts.")));
        // ohne erfasste Angaben kein Vermerk (keine Spalte); mit Sonderstart nur bei diesem Paar.
        for (const Spalte &sp : d.abschnitte[0].spalten)
            QVERIFY(sp.titel != QStringLiteral("Vermerk"));
        Veranstaltung mit = v;
        mit.turniere[0].meldungen[1].sonderstart = Sonderstart::Aufsteiger; // Nr. 12
        const Dokument m = erzeuge(mit, {Liste::Siegerehrungsliste, 0});
        QCOMPARE(m.abschnitte[0].spalten.last().titel, QStringLiteral("Vermerk"));
        for (const Zeile &z : m.abschnitte[0].zeilen)
            QCOMPARE(z.zellen.last(), z.zellen[1] == QStringLiteral("12") ? QStringLiteral("Aufsteiger") : QString());
        // Geteilter Platz: beide Paare mit „3.–4.“, nach Startnummer.
        Veranstaltung w = mitRunden();
        geteilterDritterPlatz(w);
        const Dokument g = erzeuge(w, {Liste::Siegerehrungsliste, 0});
        QVERIFY2(g.fehler.isEmpty(), qPrintable(g.fehler));
        QStringList plaetze;
        for (const Zeile &z : g.abschnitte[0].zeilen)
            plaetze << z.zellen[0] + u' ' + z.zellen[1];
        QCOMPARE(plaetze, QStringList({QStringLiteral("6. 105"), QStringLiteral("5. 104"),
                                       QStringLiteral("3.–4. 102"), QStringLiteral("3.–4. 103"),
                                       QStringLiteral("2. 101"), QStringLiteral("1. 100")}));
    }

    // R4-MT-3: Eine Korrektur löste den Gleichstand auf; die nie getanzte Stichrunde sperrte Siegerehrungsliste und Urkunden weiter.
    void ueberholteStichrundeSperrtNicht()
    {
        Veranstaltung w = mitRunden();
        const Veranstaltung ohneGleichstand = w;
        geteilterPlatz(w, 0);
        Turnier &t = w.turniere[0];
        Stichrunde s = stichrundeMit(t, Stichrundenzweck::PlatzEins, 100, 101, 1, 2, false);
        for (auto &tanz : s.wertungen)
            for (auto &x : tanz)
                std::fill(x.begin(), x.end(), 0);
        t.stichrunden.push_back(s);
        Urkundenauftrag a;
        a.turnierIndex = 0;
        QVERIFY(erzeuge(w, {Liste::Siegerehrungsliste, 0}).fehler.contains(QStringLiteral("Stichrunde um Platz 1")));
        QVERIFY(urkunden(w, a).fehler.contains(QStringLiteral("Stichrunde um Platz 1")));
        t.runden = ohneGleichstand.turniere[0].runden; // berichtigt: Platz 1 ist eindeutig
        QVERIFY(stichrundeUeberholt(t, s));
        QCOMPARE(erzeuge(w, {Liste::Siegerehrungsliste, 0}).fehler, QString());
        QCOMPARE(urkunden(w, a).fehler, QString());
    }

    void siegerehrungNachStichrunde()
    {
        // Platz 1 geteilt (100/101), Stichrunde um Platz 1 entscheidet für 100.
        Veranstaltung w = mitRunden();
        geteilterPlatz(w, 0);
        Turnier &t = w.turniere[0];
        for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, tso()).zeilen)
            if (z.startnummer == 100 || z.startnummer == 101)
                QCOMPARE(z.platz.bis, 2); // Vorbedingung: wirklich geteilt
        const Dokument vorher = erzeuge(w, {Liste::Siegerehrungsliste, 0});
        QCOMPARE(vorher.abschnitte[0].zeilen.last().zellen[0], QStringLiteral("1.–2."));
        t.stichrunden.push_back(stichrundeMit(t, Stichrundenzweck::PlatzEins, 100, 101, 1, 2, false));
        const Dokument d = erzeuge(w, {Liste::Siegerehrungsliste, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        const auto &z = d.abschnitte[0].zeilen;
        QCOMPARE(z[z.size() - 2].zellen[0] + u' ' + z[z.size() - 2].zellen[1], QStringLiteral("2. 101"));
        QCOMPARE(z.last().zellen[0] + u' ' + z.last().zellen[1], QStringLiteral("1. 100"));
    }

    // MT3-1: Gleichstand um Platz 1 im laufenden Turnier, noch nichts entschieden.
    void siegerehrungVorDerStichrundenentscheidung()
    {
        Veranstaltung w = mitRunden();
        geteilterPlatz(w, 0);
        Turnier &t = w.turniere[0];
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        for (Liste liste : {Liste::Siegerehrungsliste, Liste::Urkunden}) {
            const Dokument d = erzeuge(w, {liste, 0});
            QVERIFY2(d.fehler.contains(QStringLiteral("Stichrunde noch nicht entschieden")), qPrintable(d.fehler));
        }
        // „Geteilt“ entschieden: wieder druckbar.
        t.ablauf.platzGeteilt = {100, 101};
        const Dokument d = erzeuge(w, {Liste::Siegerehrungsliste, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
    }

    // R2-MT-6: Die Vorstellungsliste nennt die Tanzfolge.
    void vorstellungslisteMitTanzfolge()
    {
        const Veranstaltung w = mitRunden();
        const Dokument d = tz::vorstellungsliste(w, 0, 0);
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QVERIFY(d.abschnitte[0].hinweise.join(u'\n').contains(QStringLiteral("Tänze: ")));
    }

    // MT3-3: „Offizielle des Turniers“ kennzeichnet ausgefallene Wertungsrichter.
    void offizielleMitAusgefallenen()
    {
        Veranstaltung w = mitRunden();
        w.turniere[0].ablauf.ajsAusgefallen = {w.turniere[0].wertungsrichterIds.front()};
        const Dokument d = erzeuge(w, {Liste::OffizielleDesTurniers, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QVERIFY(::textabzug(d).contains(QStringLiteral("(ausgefallen)")));
    }

    // R2-MT-10: Auch der Nachdruck der Auslosung kennzeichnet spätere Ausfälle.
    void auslosungMitAusfallMittenInDerRunde()
    {
        Veranstaltung w = mitRunden();
        Runde &r = w.turniere[0].runden[0];
        r.ausfaelle.push_back({r.startnummern.front(), 1});
        const Dokument d = erzeuge(w, {Liste::AuslosungGruppen, 0, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QVERIFY(::textabzug(d).contains(QStringLiteral("(ausgefallen)")));
        // In der Liste nach Paaren bleibt die Gruppe stehen, mit Vermerk.
        const Dokument p = erzeuge(w, {Liste::AuslosungPaare, 0, 0});
        static const QRegularExpression gruppe(QStringLiteral("^\\d+ \\(ausgefallen\\)$"));
        QVERIFY(!p.abschnitte.isEmpty() && std::any_of(p.abschnitte[0].zeilen.cbegin(), p.abschnitte[0].zeilen.cend(), [](const Zeile &z) {
            return std::any_of(z.zellen.cbegin(), z.zellen.cend(), [](const QString &c) { return gruppe.match(c).hasMatch(); });
        }));
    }

    void ergebnislisteNachStichrunde()
    {
        // Platz 1 geteilt (100/101); die Ergebnisliste folgt dem Gesamtergebnis
        // wie die Siegerehrungsliste: nach der Stichrunde 1. 100, 2. 101.
        Veranstaltung w = mitRunden();
        geteilterPlatz(w, 0);
        Turnier &t = w.turniere[0];
        auto platzUndNummer = [](const Dokument &d, int zeile) {
            const Zeile &z = d.abschnitte[0].zeilen[zeile];
            return z.zellen[0] + u' ' + z.zellen[1];
        };
        const Dokument vorher = erzeuge(w, {Liste::Ergebnisliste, 0});
        QVERIFY2(vorher.fehler.isEmpty(), qPrintable(vorher.fehler));
        QCOMPARE(platzUndNummer(vorher, 0), QStringLiteral("1.–2. 100"));
        QCOMPARE(platzUndNummer(vorher, 1), QStringLiteral("1.–2. 101"));
        const QString hinweiseVorher = vorher.abschnitte[0].hinweise.join(u'\n');
        QVERIFY(hinweiseVorher.contains(QStringLiteral("Geteilter Platz")));
        // Angesetzt, nicht ausgewertet: Platz bleibt geteilt, Hinweis
        Stichrunde offen = stichrundeMit(t, Stichrundenzweck::PlatzEins, 100, 101, 1, 2, false);
        offen.wertungen[0][0][0] = 0;
        t.stichrunden.push_back(offen);
        const Dokument laeuft = erzeuge(w, {Liste::Ergebnisliste, 0});
        QCOMPARE(platzUndNummer(laeuft, 0), QStringLiteral("1.–2. 100"));
        QVERIFY(laeuft.abschnitte[0].hinweise.join(u'\n').contains(QStringLiteral("noch nicht ausgewertet")));
        {
            Druckauftrag la{Liste::Ergebnisliste, 0};
            la.sprache = DruckSprache::Englisch;
            leereFehlendeDruckuebersetzungen();
            QVERIFY(erzeuge(w, la).abschnitte[0].hinweise.join(u'\n').contains(QStringLiteral("not yet evaluated")));
            QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(u'|')));
        }
        // Entschieden für 100 (Stichrunde mit 101 an erster Stelle: Reihenfolge wechselt)
        t.stichrunden = {stichrundeMit(t, Stichrundenzweck::PlatzEins, 101, 100, 1, 2, false)};
        const Dokument d = erzeuge(w, {Liste::Ergebnisliste, 0});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(platzUndNummer(d, 0), QStringLiteral("1. 101"));
        QCOMPARE(platzUndNummer(d, 1), QStringLiteral("2. 100"));
        const int regel = static_cast<int>(d.abschnitte[0].spalten.size()) - 2;
        QCOMPARE(d.abschnitte[0].zeilen[0].zellen[regel], QStringLiteral("SR"));
        // dieselben Plätze wie Siegerehrungsliste und Gesamtergebnis
        Druckauftrag sa{Liste::Siegerehrungsliste, 0};
        sa.siegerehrungAbPlatzEins = true;
        const Dokument se = erzeuge(w, sa);
        QCOMPARE(se.abschnitte[0].zeilen[0].zellen[0] + u' ' + se.abschnitte[0].zeilen[0].zellen[1],
                 QStringLiteral("1. 101"));
        const QString h = d.abschnitte[0].hinweise.join(u'\n');
        QVERIFY(!h.contains(QStringLiteral("Geteilter Platz")));
        QVERIFY(h.contains(QStringLiteral("Stichrunde um Platz 1 (Skating)")));
        // übrige Zeilen unverändert
        for (int i = 2; i < vorher.abschnitte[0].zeilen.size(); ++i)
            QCOMPARE(d.abschnitte[0].zeilen[i].zellen, vorher.abschnitte[0].zeilen[i].zellen);
        // Englisch: Plätze ohne Punkt, Kürzel übersetzt
        Druckauftrag en{Liste::Ergebnisliste, 0};
        en.sprache = DruckSprache::Englisch;
        leereFehlendeDruckuebersetzungen();
        const Dokument e = erzeuge(w, en);
        QCOMPARE(platzUndNummer(e, 0), QStringLiteral("1 101"));
        QCOMPARE(e.abschnitte[0].zeilen[0].zellen[regel], QStringLiteral("DO"));
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(u'|')));
        // Auch in der Stichrunde gleich: bleibt geteilt
        t.stichrunden = {stichrundeMit(t, Stichrundenzweck::PlatzEins, 100, 101, 1, 2, true)};
        const Dokument g = erzeuge(w, {Liste::Ergebnisliste, 0});
        QCOMPARE(platzUndNummer(g, 0), QStringLiteral("1.–2. 100"));
        QCOMPARE(platzUndNummer(g, 1), QStringLiteral("1.–2. 101"));
        QVERIFY(g.abschnitte[0].zeilen[0].zellen[regel] != QStringLiteral("SR"));
        const QString hg = g.abschnitte[0].hinweise.join(u'\n');
        QVERIFY(hg.contains(QStringLiteral("Geteilter Platz")));
        QVERIFY(!hg.contains(QStringLiteral("SR =")));
        QVERIFY(hg.contains(QStringLiteral("Platz bleibt geteilt")));
        // Wertungstabelle: Rechenweg bleibt, Ergebnis der Stichrunde als Hinweis
        t.stichrunden = {stichrundeMit(t, Stichrundenzweck::PlatzEins, 101, 100, 1, 2, false)};
        const Dokument wt = erzeuge(w, {Liste::Wertungstabelle, 0});
        QVERIFY(wt.abschnitte.last().hinweise.join(u'\n').contains(QStringLiteral("Stichrunde um Platz 1 (Skating)")));
    }

    // Startgeld: Turnier 1 kostet 12,00 €, Starter 1 (Nr. 100) zahlt 10,00 € bar
    // und 5,00 € per Überweisung, die Überweisung wird zurückgenommen;
    // Starter 2 (Nr. 101) zahlt 20,00 € (8,00 € überzahlt).
    static Veranstaltung mitStartgeld()
    {
        Veranstaltung w = mitRunden();
        w.turniere[0].startgeld = 1200;
        auto zahlung = [](const char *kennung, int starter, Cent betrag, Zahlart art, const char *zeit) {
            Zahlung z;
            z.kennung = kennung;
            z.starterId = starter;
            z.betrag = betrag;
            z.art = art;
            z.zeitpunkt = zeit;
            z.rechner = "PC-1";
            z.benutzer = "anna";
            return z;
        };
        const char *k1 = "11111111-aaaa-4bbb-8ccc-000000000001";
        const char *k2 = "22222222-aaaa-4bbb-8ccc-000000000002";
        const char *k3 = "33333333-aaaa-4bbb-8ccc-000000000003";
        const char *k4 = "44444444-aaaa-4bbb-8ccc-000000000004";
        [&] { QVERIFY(bucheZahlung(w, zahlung(k1, 1, 1000, Zahlart::Bar, "2026-12-19T09:40:00")).empty()); }();
        [&] { QVERIFY(bucheZahlung(w, zahlung(k2, 1, 500, Zahlart::Ueberweisung, "2026-12-19T09:41:00")).empty()); }();
        // Starter 2 bucht zeitlich zwischen den beiden (Journal chronologisch)
        [&] { QVERIFY(bucheZahlung(w, zahlung(k4, 2, 2000, Zahlart::Bar, "2026-12-19T09:30:00")).empty()); }();
        [&] {
            QVERIFY(bucheZahlung(w, ruecknahmeVon(*findeZahlung(w, k2), k3, "2026-12-19T09:45:00", "PC-2", "ben"))
                        .empty());
        }();
        return w;
    }

    static const Abschnitt *abschnittMit(const Dokument &d, const QString &ueberschrift)
    {
        for (const Abschnitt &a : d.abschnitte)
            if (a.ueberschrift == ueberschrift)
                return &a;
        return nullptr;
    }

    void startgeldquittung_()
    {
        const Veranstaltung w = mitStartgeld();
        const Dokument d = startgeldquittung(w, 1);
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.liste, QStringLiteral("Startgeldquittung"));
        QCOMPARE(d.kennung, QStringLiteral("startgeld-quittung"));
        QCOMPARE(d.veranstaltung, QStringLiteral("Frühjahrsball Kleinhausen"));
        QCOMPARE(d.datum, QStringLiteral("19.12.2026 – 20.12.2026"));
        QCOMPARE(d.abschnitte.front().kopfzeilen.last(), QStringLiteral("Startnummer: 100"));
        QVERIFY(d.abschnitte.front().kopfzeilen.first().startsWith(QStringLiteral("Starter: Erik Muster0")));
        // Meldungen mit Soll
        const Abschnitt *m = abschnittMit(d, QStringLiteral("Meldungen"));
        QVERIFY(m);
        QCOMPARE(m->zeilen.size(), 1);
        QCOMPARE(m->zeilen[0].zellen[3], QStringLiteral("12,00 €"));
        QCOMPARE(m->zeilen[0].zellen[4], QStringLiteral("10,00 €"));
        QCOMPARE(m->zeilen[0].zellen[5], QStringLiteral("2,00 €"));
        // Buchungen: Teilzahlung, Überweisung, Rücknahme – alle sichtbar
        const Abschnitt *b = abschnittMit(d, QStringLiteral("Buchungen"));
        QVERIFY(b);
        QCOMPARE(b->zeilen.size(), 3);
        QCOMPARE(b->zeilen[0].zellen, QStringList({"1", "19.12.2026 09:40", "bar", "10,00 €", ""}));
        QCOMPARE(b->zeilen[1].zellen[2], QStringLiteral("Überweisung"));
        QCOMPARE(b->zeilen[1].zellen[4], QStringLiteral("zurückgenommen"));
        QCOMPARE(b->zeilen[2].zellen[3], QStringLiteral("−5,00 €"));
        QCOMPARE(b->zeilen[2].zellen[4], QStringLiteral("Rücknahme von #2"));
        { // R2-KW-5: Teilerstattung mit Grund
            Veranstaltung teil = w;
            Zahlung r = ruecknahmeVon(teil.zahlungen.front(), "55555555-aaaa-4bbb-8ccc-000000000005", "2026-12-19T09:50:00", "PC-1", "anna");
            r.betrag = -300;
            r.vermerk = "abgesagt";
            QVERIFY(bucheZahlung(teil, r).empty());
            const Dokument q = startgeldquittung(teil, r.starterId, DruckSprache::Deutsch);
            const Abschnitt *x = abschnittMit(q, QStringLiteral("Buchungen"));
            QVERIFY(x);
            QStringList vermerke;
            for (const Zeile &z : x->zeilen)
                vermerke << z.zellen[4];
            QVERIFY2(vermerke.contains(QStringLiteral("teilweise erstattet")) && vermerke.contains(QStringLiteral("Rücknahme von #1; abgesagt")),
                     qPrintable(vermerke.join(QLatin1Char('|'))));
        }
        // Kennungen vollständig
        const Abschnitt *k = abschnittMit(d, QStringLiteral("Kennung der Buchungen"));
        QVERIFY(k);
        QCOMPARE(k->zeilen.size(), 3);
        QCOMPARE(k->zeilen[2].zellen[1], QStringLiteral("33333333-aaaa-4bbb-8ccc-000000000003"));
        QCOMPARE(k->zeilen[0].zellen[2], QStringLiteral("PC-1 (anna)"));
        QCOMPARE(k->zeilen[2].zellen[2], QStringLiteral("PC-2 (ben)"));
        // Stand: bezahlt 10,00 €, offen 2,00 €
        const Abschnitt *st = abschnittMit(d, QStringLiteral("Stand"));
        QVERIFY(st);
        QCOMPARE(st->zeilen[0].zellen[1], QStringLiteral("12,00 €"));
        QCOMPARE(st->zeilen[1].zellen[1], QStringLiteral("10,00 €"));
        QCOMPARE(st->zeilen[2].zellen[1], QStringLiteral("2,00 €"));
        QVERIFY(st->zeilen[2].hervorheben);
        QCOMPARE(st->zeilen.size(), 3); // nicht überzahlt
        // keine Unterschriftslinie
        for (const Abschnitt &a : d.abschnitte)
            QVERIFY(a.unterschriften.isEmpty());
        // gezeichnet ohne gekürzte Zellen
        Druckstatistik ds;
        QPdfWriter pdf(dir.filePath(QStringLiteral("startgeld-quittung.pdf")));
        pdf.setResolution(300);
        QCOMPARE(drucke(d, pdf, &ds), 1);
        QCOMPARE(ds.gekuerzteZahlen, 0);
        QCOMPARE(ds.gekuerzteTexte, 0);
        // Überzahlung erscheint; ohne Soll und Buchung / unbekannter Starter: Fehler
        const Dokument ueber = startgeldquittung(w, 2);
        QCOMPARE(abschnittMit(ueber, QStringLiteral("Stand"))->zeilen.last().zellen,
                 QStringList({"überzahlt", "8,00 €"}));
        Veranstaltung ohne = mitRunden();
        QVERIFY(startgeldquittung(ohne, 1).fehler.contains(QStringLiteral("weder")));
        QVERIFY(!startgeldquittung(w, 999).fehler.isEmpty());
    }

    void startgeldabrechnung_()
    {
        const Veranstaltung w = mitStartgeld();
        const Dokument d = erzeuge(w, {Liste::StartgeldAbrechnung, -1});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        QCOMPARE(d.liste, QStringLiteral("Startgeld-Abrechnung"));
        QVERIFY(d.turnier.isEmpty());
        // Je Turnier: 14 Starter à 12,00 €; bezahlt zugeteilt 10,00 + 12,00
        const Abschnitt *t = abschnittMit(d, QStringLiteral("Je Turnier"));
        QVERIFY(t);
        const Startgeldabrechnung a = berechneStartgeld(w);
        const QString soll = QString::fromStdString(betragText(a.gesamt.soll));
        QCOMPARE(t->zeilen[0].zellen[3], soll);
        QCOMPARE(t->zeilen[0].zellen[4], QStringLiteral("22,00 €"));
        QCOMPARE(t->zeilen.last().zellen[0], QStringLiteral("Summe"));
        QVERIFY(t->zeilen.last().hervorheben);
        QCOMPARE(t->zeilen.last().zellen[3], soll);
        // Gesamt: Kasse = zugeordnet + Überzahlungen = 30,00 €
        const Abschnitt *g = abschnittMit(d, QStringLiteral("Gesamt"));
        QVERIFY(g);
        QCOMPARE(g->zeilen[1].zellen[1], QStringLiteral("22,00 €"));
        QCOMPARE(g->zeilen[2].zellen[1], QStringLiteral("8,00 €"));
        QCOMPARE(g->zeilen[3].zellen[1], QStringLiteral("30,00 €"));
        QCOMPARE(g->zeilen[4].zellen[1], QString::fromStdString(betragText(a.gesamt.offen)));
        // Kasse je Zahlart: bar 30,00, Überweisung 5,00 − 5,00 = 0,00
        const Abschnitt *k = abschnittMit(d, QStringLiteral("Kasse nach Zahlart"));
        QVERIFY(k);
        QCOMPARE(k->zeilen[0].zellen[1], QStringLiteral("30,00 €"));
        QCOMPARE(k->zeilen[1].zellen[1], QStringLiteral("0,00 €"));
        QCOMPARE(k->zeilen[3].zellen[1], QStringLiteral("30,00 €"));
        // R2-KW-4: je Tag, je Kasse und je Verein
        const Abschnitt *tag = abschnittMit(d, QStringLiteral("Einnahmen je Tag"));
        QVERIFY(tag && tag->zeilen.size() == 1);
        QCOMPARE(tag->zeilen[0].zellen[4], QStringLiteral("30,00 €"));
        QVERIFY(abschnittMit(d, QStringLiteral("Einnahmen je Kasse")));
        // Prüfrunde 4, R4-TQ-4 und R4-KW-2: je Zahlart eine Spalte, die Überweisung bar erstattet
        Veranstaltung bar = mitStartgeld();
        bar.zahlungen.back().art = Zahlart::Bar;
        bar.zahlungen.back().zeitpunkt = "2026-12-20T09:45:00";
        const Dokument db = startgeldabrechnung(bar);
        QCOMPARE(abschnittMit(db, QStringLiteral("Einnahmen je Tag"))->zeilen[0].zellen,
                 QStringList({"19.12.2026", "30,00 €", "5,00 €", "0,00 €", "35,00 €"}));
        QCOMPARE(abschnittMit(db, QStringLiteral("Einnahmen je Tag"))->zeilen[1].zellen,
                 QStringList({"20.12.2026", "−5,00 €", "0,00 €", "0,00 €", "−5,00 €"}));
        QCOMPARE(abschnittMit(db, QStringLiteral("Einnahmen je Kasse"))->zeilen[0].zellen,
                 QStringList({"PC-1 (anna)", "30,00 €", "5,00 €", "0,00 €", "35,00 €"}));
        QCOMPARE(abschnittMit(db, QStringLiteral("Einnahmen je Kasse"))->zeilen[1].zellen,
                 QStringList({"PC-2 (ben)", "−5,00 €", "0,00 €", "0,00 €", "−5,00 €"}));
        QCOMPARE(abschnittMit(db, QStringLiteral("Kasse nach Zahlart"))->zeilen[0].zellen[1], QStringLiteral("25,00 €"));
        QVERIFY(abschnittMit(db, QStringLiteral("Kasse nach Zahlart"))->hinweise.isEmpty()); // „bei der Zahlart der Zahlung abgezogen“ gilt nicht mehr
        const Abschnitt *verein = abschnittMit(d, QStringLiteral("Je Verein"));
        QVERIFY(verein && !verein->zeilen.isEmpty());
        // Offene: alle außer Nr. 101; Überzahlungen: Nr. 101
        const Abschnitt *o = abschnittMit(d, QStringLiteral("Offene Beträge"));
        QVERIFY(o);
        QCOMPARE(o->zeilen.size(), a.gesamt.starterMitOffen);
        QCOMPARE(o->zeilen[0].zellen[0], QStringLiteral("100"));
        QCOMPARE(o->zeilen[0].zellen[5], QStringLiteral("2,00 €"));
        const Abschnitt *u = abschnittMit(d, QStringLiteral("Überzahlungen"));
        QVERIFY(u);
        QCOMPARE(u->zeilen.size(), 1);
        QCOMPARE(u->zeilen[0].zellen[0], QStringLiteral("101"));
        QCOMPARE(u->zeilen[0].zellen[5], QStringLiteral("8,00 €"));
        // Journal chronologisch (Starter 2 um 09:30 zuerst), Rücknahme sichtbar
        const Abschnitt *j = abschnittMit(d, QStringLiteral("Buchungsjournal"));
        QVERIFY(j);
        QCOMPARE(j->zeilen.size(), 4);
        QCOMPARE(j->zeilen[0].zellen[1], QStringLiteral("101"));
        QCOMPARE(j->zeilen[3].zellen[4], QStringLiteral("−5,00 €"));
        QCOMPARE(j->zeilen[3].zellen[6], QStringLiteral("Rücknahme der Buchung vom 19.12. 09:41"));
        QCOMPARE(j->zeilen[2].zellen[6], QStringLiteral("zurückgenommen"));
        // ohne Journal
        QVERIFY(!abschnittMit(startgeldabrechnung(w, false), QStringLiteral("Buchungsjournal")));
        for (const Abschnitt &x : d.abschnitte)
            QVERIFY(x.unterschriften.isEmpty());
        Druckstatistik ds;
        QPdfWriter pdf(dir.filePath(QStringLiteral("startgeld-abrechnung.pdf")));
        pdf.setResolution(300);
        QVERIFY(drucke(d, pdf, &ds) >= 2);
        QCOMPARE(ds.gekuerzteZahlen, 0);
        QCOMPARE(ds.gekuerzteTexte, 0);
        // ohne Startgeld: druckbar, Nullsummen mit Hinweis
        const Dokument leer = erzeuge(mitRunden(), {Liste::StartgeldAbrechnung, -1});
        QVERIFY(leer.fehler.isEmpty());
        QVERIFY(abschnittMit(leer, QStringLiteral("Je Turnier"))->hinweise.join(u' ').contains(QStringLiteral("kein Startgeld")));
    }

    // Realistische Längen (Hostname, Doppelnamen, Vermerk): nichts gekürzt,
    // deutsch und englisch; mit TZ_DRUCK_BEISPIEL als PDF zum Ansehen.
    void startgeldLangeTexte()
    {
        Veranstaltung w = mitStartgeld();
        Starter &s = w.starter[0];
        s.partner = {"Maximilian-Alexander", "von Hohenberg-Schwarzenfeld"};
        s.partnerin = {"Anna-Katharina", "Müller-Lüdenscheidt"};
        s.verein.name = "Tanzsportclub Blau-Gold Rot-Weiß Großstadt e. V.";
        for (Zahlung &z : w.zahlungen) {
            z.rechner = "Johannas-MacBook-Pro.local";
            z.benutzer = "turnierleitung";
            z.vermerk = "Restbetrag am Sonntag";
        }
        const QString beispiel = qEnvironmentVariable("TZ_DRUCK_BEISPIEL");
        QDir ziel(beispiel.isEmpty() ? dir.path() : beispiel);
        ziel.mkpath(QStringLiteral("druck-beispiele"));
        ziel.cd(QStringLiteral("druck-beispiele"));
        for (DruckSprache sp : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
            const QString endung = sp == DruckSprache::Englisch ? QStringLiteral("-en.pdf") : QStringLiteral(".pdf");
            const QList<QPair<QString, Dokument>> docs{
                {QStringLiteral("startgeld-quittung"), startgeldquittung(w, 1, sp)},
                {QStringLiteral("startgeld-abrechnung"), startgeldabrechnung(w, true, sp)}};
            for (const auto &[name, d] : docs) {
                QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
                Druckstatistik ds;
                QPdfWriter pdf(ziel.filePath(name + endung));
                pdf.setResolution(300);
                QVERIFY(drucke(d, pdf, &ds) >= 1);
                QCOMPARE(ds.gekuerzteZahlen, 0);
                // Quittung: nichts gekürzt. Abrechnung: nur sehr lange Paar-/Vereinsnamen in
                // den Tabellen (wie in den übrigen Listen), je Zeile höchstens einmal.
                const int erlaubt = name == QStringLiteral("startgeld-quittung") ? 0 : 6;
                QVERIFY2(ds.gekuerzteTexte <= erlaubt,
                         qPrintable(name + endung + QStringLiteral(": %1 gekürzt").arg(ds.gekuerzteTexte)));
            }
        }
    }

    void startgeldEnglisch()
    {
        Veranstaltung w = mitStartgeld();
        // abweichender Betrag über 1.000 €: Tausendertrennung
        w.turniere[0].meldungen[2].gebuehr = {Gebuehrart::Abweichend, 123450};
        leereFehlendeDruckuebersetzungen();
        const Dokument q = startgeldquittung(w, 1, DruckSprache::Englisch);
        Druckauftrag a{Liste::StartgeldAbrechnung, -1};
        a.sprache = DruckSprache::Englisch;
        const Dokument d = erzeuge(w, a);
        const Dokument dq = startgeldquittung(w, 3, DruckSprache::Englisch);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(),
                 qPrintable(QStringLiteral("ohne Übersetzung: ") + fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        QCOMPARE(q.liste, QStringLiteral("Entry fee receipt"));
        QCOMPARE(d.liste, QStringLiteral("Entry fee statement"));
        QCOMPARE(q.sprache, DruckSprache::Englisch);
        const Abschnitt *b = abschnittMit(q, QStringLiteral("Payments"));
        QVERIFY(b);
        QCOMPARE(b->zeilen[0].zellen[1], QStringLiteral("19 Dec 2026, 09:40"));
        QCOMPARE(b->zeilen[0].zellen[2], QStringLiteral("cash"));
        QCOMPARE(b->zeilen[0].zellen[3], QStringLiteral("€10.00"));
        QCOMPARE(b->zeilen[1].zellen[2], QStringLiteral("bank transfer"));
        QCOMPARE(b->zeilen[1].zellen[4], QStringLiteral("reversed"));
        QCOMPARE(b->zeilen[2].zellen[3], QStringLiteral("−€5.00"));
        QCOMPARE(b->zeilen[2].zellen[4], QStringLiteral("Reversal of #2"));
        QCOMPARE(abschnittMit(dq, QStringLiteral("Entries"))->zeilen[0].zellen[3], QStringLiteral("€1,234.50"));
        QCOMPARE(abschnittMit(dq, QStringLiteral("Entries"))->zeilen[0].zellen[2], QStringLiteral("individual amount"));
        QVERIFY(abschnittMit(d, QStringLiteral("By competition")));
        QVERIFY(abschnittMit(d, QStringLiteral("Payment journal")));
        // keine deutschen Wörter der festen Texte
        static const QRegularExpression deutsch(QStringLiteral(
            "\\b(Startgeld|Soll|bezahlt|offen|Buchung|Buchungen|Zahlart|bar|Überweisung|sonstige|Rücknahme|"
            "zurückgenommen|Kasse|Summe|Turnier|Paar|Verein|Betrag|Kennung|Meldungen|überzahlt|Unterschrift)\\b"));
        for (const Dokument &x : {q, d, dq})
            for (const Abschnitt &ab : x.abschnitte) {
                QStringList texte = ab.kopfzeilen + ab.hinweise;
                texte << ab.ueberschrift;
                for (const Spalte &s : ab.spalten)
                    texte << s.titel;
                for (const Zeile &z : ab.zeilen)
                    texte << z.zellen;
                static const QRegularExpression vereinsdaten(QStringLiteral("Verein \\d"));
                for (const QString &t : texte) // Vereinsnamen („Verein 1“) sind Daten
                    QVERIFY2(!t.contains(deutsch) || t.contains(vereinsdaten), qPrintable(t));
            }
    }

    // Equality-Paare (TSO 2027 Anhang 8, Paket 1): Kennzeichen am Starter und
    // Legende nur mit gekennzeichnetem Starter; englisch ohne deutsche Wörter.
    void equalityKennzeichenUndLegende()
    {
        Veranstaltung w = mitRunden();
        const int starterId = w.turniere[0].meldungen.front().starterId;
        const QList<Liste> listen{Liste::Startliste, Liste::Ergebnisliste, Liste::StartlisteMitErgebnis,
                                  Liste::Siegerehrungsliste, Liste::KorrigierteStartliste};
        auto texte = [](const Dokument &d) {
            QStringList l;
            for (const Abschnitt &ab : d.abschnitte) {
                l << ab.ueberschrift << ab.kopfzeilen << ab.hinweise;
                for (const Zeile &z : ab.zeilen)
                    l << z.zellen;
            }
            return l;
        };
        // Ohne Kennzeichen: kein „Equality“ in irgendeiner Liste.
        for (Liste l : listen)
            for (DruckSprache sp : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
                Druckauftrag a{l, 0};
                a.sprache = sp;
                QVERIFY(!texte(erzeuge(w, a)).join(u'\n').contains(QStringLiteral("Equality")));
            }
        findeStarter(w, starterId)->zulassung = Startzulassung::DvetEquality;
        static const QRegularExpression deutsch(QStringLiteral("\\b(Paar|Aufstiegswertung|ohne|Anhang)\\b"));
        for (Liste l : listen)
            for (DruckSprache sp : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
                Druckauftrag a{l, 0};
                a.sprache = sp;
                const Dokument d = erzeuge(w, a);
                QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
                const QString alles = texte(d).join(u'\n');
                QVERIFY2(alles.contains(QStringLiteral(" (Equality)")), qPrintable(listenName(l) + u'\n' + alles));
                if (sp == DruckSprache::Deutsch) {
                    QVERIFY2(alles.contains(QStringLiteral("Equality: Equality-Paar, ohne Aufstiegswertung (Pilot DVET, TSO Anhang 8)")),
                             qPrintable(listenName(l)));
                } else {
                    QVERIFY2(alles.contains(QStringLiteral(
                                 "Equality: equality couple, no promotion points or placings (DVET pilot, TSO Annex 8)")),
                             qPrintable(listenName(l)));
                    for (const Abschnitt &ab : d.abschnitte)
                        for (const QString &h : ab.hinweise)
                            if (h.contains(QStringLiteral("Equality")))
                                QVERIFY2(!h.contains(deutsch), qPrintable(h));
                }
                // Legende genau einmal
                QCOMPARE(alles.count(QStringLiteral("Equality: ")), 1);
            }
    }

    // Jedes Dokument mit Kennzeichen „(Equality)“ trägt die Legende genau
    // einmal – über alle Erzeuger (Katalog, Urkunden, Startnummern,
    // Unterlagenpaket, Check-in-Liste, Startgeld).
    void equalityLegendeInAllenDokumenten()
    {
        Veranstaltung v = mitRunden();
        v.starter.front().zulassung = Startzulassung::DvetEquality;
        auto texte = [](const Dokument &d) {
            QStringList l;
            for (const Abschnitt &ab : d.abschnitte) {
                l << ab.ueberschrift << ab.kopfzeilen << ab.hinweise;
                for (const Zeile &z : ab.zeilen)
                    l << z.zellen;
            }
            for (const FreieSeite &s : d.freieSeiten)
                for (const FreiesFeld &f : s.felder)
                    l << f.text;
            return l.join(u'\n');
        };
        for (DruckSprache sp : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
            QList<QPair<QString, Dokument>> docs;
            for (const Listeneintrag &e : listenkatalog())
                for (int ti = -1; ti < static_cast<int>(v.turniere.size()); ++ti)
                    for (int ri = -1; ri < 3; ++ri) {
                        Druckauftrag a{e.liste, ti, ri};
                        a.sprache = sp;
                        docs << qMakePair(listenName(e.liste) + QStringLiteral(" %1/%2").arg(ti).arg(ri), erzeuge(v, a));
                    }
            for (int ti = 0; ti < static_cast<int>(v.turniere.size()); ++ti) {
                Urkundenauftrag u;
                u.turnierIndex = ti;
                u.sprache = sp;
                docs << qMakePair(QStringLiteral("Urkunden"), urkunden(v, u));
                Startnummernauftrag n;
                n.turnierIndex = ti;
                n.sprache = sp;
                docs << qMakePair(QStringLiteral("Startnummern"), startnummern(v, n));
                for (const Dokument &d : unterlagenpaket(v, ti, sp))
                    docs << qMakePair(QStringLiteral("Unterlagen ") + d.liste, d);
            }
            docs << qMakePair(QStringLiteral("Check-in-Liste"), checkinListeMitCodes(v, v.datumVon, sp));
            docs << qMakePair(QStringLiteral("Startgeldquittung"), startgeldquittung(v, v.starter.front().id, sp));
            docs << qMakePair(QStringLiteral("Startgeldabrechnung"), startgeldabrechnung(v, true, sp));
            const QString legende = sp == DruckSprache::Deutsch ? QStringLiteral("Equality: Equality-Paar, ohne Aufstiegswertung")
                                                                : QStringLiteral("Equality: equality couple, no promotion");
            int mitKennzeichen = 0;
            for (const auto &[name, d] : docs) {
                const QString s = texte(d);
                if (!s.contains(QStringLiteral(" (Equality)")))
                    continue;
                ++mitKennzeichen;
                QVERIFY2(s.count(legende) == 1, qPrintable(name + QStringLiteral(": Legende %1×").arg(s.count(legende))));
            }
            QVERIFY(mitKennzeichen > 10);
        }
    }

    void keineSiegerehrungBeiOffenemErgebnis()
    {
        // Endrunde unvollständig: derselbe Grund wie bei der Ergebnisliste.
        Veranstaltung w = mitRunden();
        w.turniere[0].runden[1].wertungen[0][0][0] = 0;
        const QString grund = nichtVerfuegbar(w, {Liste::Siegerehrungsliste, 0});
        QVERIFY(!grund.isEmpty());
        QCOMPARE(grund, nichtVerfuegbar(w, {Liste::Ergebnisliste, 0}));
        // Noch keine Endrunde
        Veranstaltung ohne = mitRunden();
        ohne.turniere[0].runden.pop_back();
        QVERIFY(!nichtVerfuegbar(ohne, {Liste::Siegerehrungsliste, 0}).isEmpty());
        // Angesetzte, nicht ausgewertete Stichrunde um Platz 1
        Veranstaltung s = mitRunden();
        geteilterPlatz(s, 0); // ohne Gleichstand hielte sie nichts auf (R4-MT-3)
        Stichrunde st = stichrundeMit(s.turniere[0], Stichrundenzweck::PlatzEins, 100, 101, 1, 2, false);
        st.wertungen[0][0][0] = 0;
        s.turniere[0].stichrunden.push_back(st);
        QVERIFY(nichtVerfuegbar(s, {Liste::Siegerehrungsliste, 0}).contains(QStringLiteral("Stichrunde")));
        // Medaillenspiegel: offenes Turnier zählt nicht; ohne abgeschlossenes keins.
        QVERIFY(!nichtVerfuegbar(w, {Liste::Medaillenspiegel, -1}).isEmpty());
        Veranstaltung laeuft = mitRunden();
        laeuft.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft; // Endrunde fertig, Turnierende nicht gesetzt
        QVERIFY(!nichtVerfuegbar(laeuft, {Liste::Medaillenspiegel, -1}).isEmpty());
        QVERIFY(nichtVerfuegbar(mitRunden(), {Liste::Medaillenspiegel, -1}).isEmpty());
        // Mitgeführtes Turnier einer Kombination ohne eigene Paare: kein offenes Turnierende, gewertet wird im führenden.
        Veranstaltung komb = mitRunden();
        Turnier mit = komb.turniere[0];
        mit.id = 4711;
        mit.runden.clear();
        mit.ablauf = {};
        komb.turniere.push_back(mit);
        komb.turniere[0].kombination.mitTurnierIds = {4711};
        const Dokument spiegel = erzeuge(komb, {Liste::Medaillenspiegel, -1});
        QVERIFY2(spiegel.fehler.isEmpty(), qPrintable(spiegel.fehler));
        QVERIFY(!::textabzug(spiegel).contains(QStringLiteral("Turnierende noch offen")));
    }

    void medaillenspiegelGeteiltePlaetze()
    {
        Veranstaltung w = mitRunden();
        geteilterDritterPlatz(w);
        // Vorbedingung: der Kern meldet wirklich den geteilten 3. Platz.
        int geteilt = 0;
        for (const Ergebniszeile &z : gesamtergebnisImTurnier(w.turniere[0], tso()).zeilen)
            if (z.startnummer == 102 || z.startnummer == 103) {
                QCOMPARE(z.platz.von, 3);
                QCOMPARE(z.platz.bis, 4);
                ++geteilt;
            }
        QCOMPARE(geteilt, 2);
        // Beide Bronze-Paare im selben Verein, Gold und Silber in anderen.
        for (Starter &st : w.starter)
            if (st.partner.nachname == "Muster3")
                st.verein.name = "Verein 2";
        const Dokument d = erzeuge(w, {Liste::Medaillenspiegel, -1});
        QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
        const Abschnitt &vereine = d.abschnitte[0];
        int gold = 0, silber = 0, bronze = 0;
        QMap<QString, QStringList> zeilen;
        for (const Zeile &z : vereine.zeilen) {
            gold += z.zellen[2].toInt();
            silber += z.zellen[3].toInt();
            bronze += z.zellen[4].toInt();
            zeilen[z.zellen[1]] = z.zellen;
        }
        QCOMPARE(gold, 1);
        QCOMPARE(silber, 1);
        QCOMPARE(bronze, 2); // zwei Paare auf Platz 3 → zwei Bronze
        QCOMPARE(zeilen[QStringLiteral("Verein 2")][4], QStringLiteral("2"));
        // Sortierung Gold vor Silber vor Bronze
        QCOMPARE(vereine.zeilen[0].zellen[1], QStringLiteral("Verein 0"));
        QCOMPARE(vereine.zeilen[1].zellen[1], QStringLiteral("Verein 1"));
        QCOMPARE(vereine.zeilen[2].zellen[1], QStringLiteral("Verein 2"));
        // Nationen (GER, AUT, SUI) als eigener Abschnitt; Fußnote mit den Turnieren.
        QCOMPARE(d.abschnitte.last().ueberschrift, QStringLiteral("Nach Nationen"));
        QVERIFY(d.abschnitte.last().hinweise.join(u' ').contains(QStringLiteral("Eingeflossene Turniere: 1 = ")));
        // Gleich viele Medaillen: gleicher Rang
        Veranstaltung z = w;
        for (Starter &st : z.starter)
            if (st.partner.nachname == "Muster3")
                st.verein.name = "Verein 3";
        const Dokument r = erzeuge(z, {Liste::Medaillenspiegel, -1});
        QCOMPARE(r.abschnitte[0].zeilen.size(), 4);
        QCOMPARE(r.abschnitte[0].zeilen[2].zellen[0], QStringLiteral("3."));
        QCOMPARE(r.abschnitte[0].zeilen[3].zellen[0], QStringLiteral("3.")); // je 1 Bronze
    }

    void vorstellungsliste()
    {
        const Veranstaltung w = mitRunden();
        // Endrunde: die sechs Paare nach Startnummer, ohne Wertungen und Plätze.
        const Dokument e = erzeuge(w, {Liste::Vorstellungsliste, 0, 1});
        QVERIFY2(e.fehler.isEmpty(), qPrintable(e.fehler));
        QCOMPARE(e.runde, QStringLiteral("Endrunde"));
        QCOMPARE(e.abschnitte[0].zeilen.size(), 6);
        QCOMPARE(e.abschnitte[0].zeilen[0].zellen[0], QStringLiteral("100"));
        for (const Spalte &sp : e.abschnitte[0].spalten)
            QVERIFY(sp.titel != QStringLiteral("Platz") && sp.titel != QStringLiteral("Summe"));
        QCOMPARE(e.abschnitte[0].spalten.last().titel, QStringLiteral("Nation")); // GER/AUT/SUI
        // Dieselbe Auswahl wie die Tablet-Seite (kern/vorstellung.h)
        const Vorstellung vor = vorstellung(w.turniere[0]);
        QVERIFY(vor.endrunde);
        QCOMPARE(static_cast<int>(vor.startnummern.size()), e.abschnitte[0].zeilen.size());
        // Vorrunde mit Gruppen: nach Startnummer
        const Dokument vr = erzeuge(w, {Liste::Vorstellungsliste, 0, 0});
        QCOMPARE(vr.abschnitte[0].zeilen.size(), 14);
        QCOMPARE(vr.abschnitte[0].zeilen[1].zellen[0], QStringLiteral("101"));
        QVERIFY(vr.abschnitte[0].hinweise[0].startsWith(QStringLiteral("Reihenfolge nach Startnummer.")));
        // Ausgeloste Startreihenfolge: Aufruf in dieser Reihenfolge
        Veranstaltung r = w;
        Runde &er = r.turniere[0].runden[1];
        er.auslosung.herkunft = Losherkunft::VonHand;
        const std::vector<std::vector<int>> reihe{{104}, {100}, {105}, {101}, {103}, {102}};
        er.auslosung.gruppen.assign(r.turniere[0].taenze.size(), reihe); // je Tanz eine Einteilung
        const Dokument rf = erzeuge(r, {Liste::Vorstellungsliste, 0, 1});
        QStringList folge;
        for (const Zeile &z : rf.abschnitte[0].zeilen)
            folge << z.zellen[0];
        QCOMPARE(folge.join(u','), QStringLiteral("104,100,105,101,103,102"));
        QVERIFY(rf.abschnitte[0].hinweise[0].startsWith(QStringLiteral("Aufruf in der ausgelosten Startreihenfolge.")));
        // Keine Runde, geplante Runde
        QVERIFY(!nichtVerfuegbar(w, {Liste::Vorstellungsliste, 0, -1}).isEmpty());
        QVERIFY(nichtVerfuegbar(w, {Liste::Vorstellungsliste, 0, 2}).contains(QStringLiteral("geplant")));
    }

    // Kern-Sätze zu Schrittbegrenzung und Stichrunde: deutsch gleich
    // den Texten des Kerns, englisch vollständig übersetzt.
    void kernsaetzeZweisprachig()
    {
        Veranstaltung w = mitRunden();
        geteilterPlatz(w, 0);
        Turnier &t = w.turniere[0];
        // Schrittbegrenzung: zwei Vermerke je Runde, zweite Verwarnung
        t.runden[0].schrittvermerke = {{100, false}, {100, false}, {101, false}};
        t.runden[1].schrittvermerke = {{101, false}};
        // Stichrunden: Platz 1 entschieden, Platz 1 bleibt geteilt, Meisterschaft (entschieden / weiter geteilt)
        t.stichrunden.push_back(stichrundeMit(t, Stichrundenzweck::PlatzEins, 100, 101, 1, 2, false));
        t.stichrunden.push_back(stichrundeMit(t, Stichrundenzweck::PlatzEins, 100, 101, 1, 2, true));
        t.stichrunden.push_back(stichrundeMit(t, Stichrundenzweck::Meisterschaft, 106, 107, 7, 8, false));
        t.stichrunden.push_back(stichrundeMit(t, Stichrundenzweck::Meisterschaft, 106, 107, 7, 8, true));
        // Vermerke: Art und Text des Programms übersetzt, Freitext und Begründung wie erfasst
        t.ablauf.vermerke.push_back({"2026-12-19T12:00:00", "Schnitt", "Freitext bleibt"});
        t.ablauf.vermerke.push_back({"2026-12-19T12:01:00", "Schnitt", "1. Zwischenrunde: 12 Paare weiter in die Endrunde – Wunsch des Ausrichters"});
        Veranstaltung b = beispiel(); // Schrittvermerk ohne vorausgehende Vorrunde
        b.turniere[0].runden[0].schrittvermerke = {{11, false}};

        const Dokument de = turnierbericht(w, 0);
        const QString deText = ::textabzug(de);
        for (const Pruefhinweis &p : pruefeSchrittbegrenzung(t, regelnDesTurniers(w, t)))
            QVERIFY2(deText.contains(QStringLiteral("Hinweis: ") + QString::fromStdString(p.text)), p.text.c_str());
        // doppelter Vermerk (100), zweite Verwarnung (100 im selben Turnier, 101 über zwei Runden)
        QCOMPARE(pruefeSchrittbegrenzung(t, regelnDesTurniers(w, t)).size(), std::size_t(3));
        for (const Stichrunde &st : t.stichrunden) {
            const std::string x = stichrundenText(t, st, regelnDesTurniers(w, t));
            QVERIFY(!x.empty());
            QVERIFY2(deText.contains(QString::fromStdString(x)), x.c_str());
        }
        QVERIFY(deText.contains(QStringLiteral("weiterhin geteilt")));
        QVERIFY(deText.contains(QStringLiteral("Platz bleibt geteilt")));
        const auto ohneVorrunde = pruefeSchrittbegrenzung(b.turniere[0], regelnDesTurniers(b, b.turniere[0]));
        QCOMPARE(ohneVorrunde.size(), std::size_t(1));
        QVERIFY(::textabzug(turnierbericht(b, 0)).contains(QString::fromStdString(ohneVorrunde[0].text)));

        leereFehlendeDruckuebersetzungen();
        QString en = ::textabzug(turnierbericht(w, 0, DruckSprache::Englisch), false)
                     + ::textabzug(turnierbericht(b, 0, DruckSprache::Englisch), false);
        for (int i = 0; i < 4; ++i) {
            Druckauftrag a{Liste::Stichrundenwertung, 0, i};
            a.sprache = DruckSprache::Englisch;
            en += ::textabzug(erzeuge(w, a), false);
        }
        Druckauftrag sieg{Liste::Siegerehrungsliste, 0};
        sieg.sprache = DruckSprache::Englisch;
        sieg.siegerehrungAbPlatzEins = true;
        en += ::textabzug(erzeuge(w, sieg), false);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(),
                 qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        QVERIFY(en.contains(QStringLiteral("second warning for figure restrictions")));
        QVERIFY(en.contains(QStringLiteral("Dance-off for 1st place (skating): 1 No. 100, 2 No. 101.")));
        QVERIFY(en.contains(QStringLiteral("still shared")));
        QVERIFY(en.contains(QStringLiteral("without a preceding first round")));
        QVERIFY(en.contains(QStringLiteral("Award ceremony from 1st place downwards.")));
        QVERIFY(en.contains(QStringLiteral("\nCut\nFreitext bleibt\n")));
        QVERIFY(deText.contains(QStringLiteral("1. Zwischenrunde: 12 Paare weiter in die Endrunde – Wunsch des Ausrichters")));
        QVERIFY(en.contains(QStringLiteral("Intermediate round 1: 12 couples go through to the Final – Wunsch des Ausrichters")));
        static const QRegularExpression deutsch(QStringLiteral(
            "\\b(Stichrunde|Startnummer|Schrittvermerk|Verwarnung|Berechtigt|geteilt|Platz|Rang|nach|und|Siegerehrung)\\b"));
        QStringList treffer;
        for (const QString &z : en.split(u'\n'))
            if (ohneBausteinkennungen(z).contains(deutsch))
                treffer << z;
        QVERIFY2(treffer.isEmpty(), qPrintable(treffer.join(u'\n')));
    }

    // Kombiniertes Turnier (TSO F I 6.1/6.2, 7.1.10): Teillisten je
    // Ursprungsturnier in der Ergebnisliste beider Turniere, Vermerk der
    // Genehmigung im Turnierbericht; deutsch und englisch ohne deutsche Wörter.
    void kombiniertTeillisten()
    {
        Veranstaltung w = mitRunden();
        w.regelwerk.tso = "2027";
        Turnier &f = w.turniere[0];
        f.titel = "Hgr D Standard";
        Turnier p = f;
        p.id = 99;
        p.titel = "Hgr II D Standard";
        p.startgruppe = "Hgr. II";
        p.runden.clear();
        p.meldungen.clear();
        for (Meldung &m : f.meldungen)
            if (m.startnummer % 2)
                m.ursprungTurnierId = 99;
        f.kombination.mitTurnierIds = {99};
        f.kombination.genehmigtVon = "LTV-Sportwart";
        f.kombination.genehmigtAm = "19.12.2026";
        w.turniere.push_back(p);
        const Veranstaltung &v = w;

        const Dokument deF = erzeuge(v, {Liste::Ergebnisliste, 0});
        const int pi = static_cast<int>(w.turniere.size()) - 1;
        const Dokument deP = erzeuge(v, {Liste::Ergebnisliste, pi});
        QVERIFY2(deF.fehler.isEmpty() && deP.fehler.isEmpty(), qPrintable(deF.fehler + deP.fehler));
        // R2-DTV-Z-02: Teilergebnis mit geschlagenen Paaren, Aushang mit dem Platz in der eigenen Startgruppe.
        for (const Abschnitt &a : deP.abschnitte)
            if (a.ueberschrift.startsWith(QStringLiteral("Teilergebnis"))) {
                QCOMPARE(a.spalten.last().titel, QStringLiteral("Geschl."));
                QCOMPARE(a.zeilen.last().zellen.last(), QStringLiteral("0"));
            }
        const Dokument aus = erzeuge(v, {Liste::AusgeschiedenePaare, 0, 0});
        QCOMPARE(aus.abschnitte[0].spalten.last().titel, QStringLiteral("Platz eigene Gruppe"));
        QCOMPARE(aus.abschnitte[0].zeilen[1].zellen[1], QStringLiteral("107"));
        QCOMPARE(aus.abschnitte[0].zeilen[1].zellen.last(), QStringLiteral("4.–5."));
        // R4-DTV-Z-01 (Prüfrunde 4, 2027-01-01): Der Aushang nennt dieselbe Zahl geschlagener Paare wie das Teilergebnis.
        const auto spalte = [](const Abschnitt &a, const QString &titel) {
            for (qsizetype i = 0; i < a.spalten.size(); ++i)
                if (a.spalten[i].titel == titel)
                    return i;
            return qsizetype(-1);
        };
        QMap<QString, QString> geschlagen;
        for (const Abschnitt &a : deF.abschnitte)
            if (a.ueberschrift.startsWith(QStringLiteral("Teilergebnis")) && spalte(a, QStringLiteral("Nr.")) >= 0)
                for (const Zeile &z : a.zeilen)
                    geschlagen[z.zellen[spalte(a, QStringLiteral("Nr."))]] = z.zellen.last();
        const qsizetype nrSpalte = spalte(aus.abschnitte[0], QStringLiteral("Nr.")), geschl = spalte(aus.abschnitte[0], QStringLiteral("Geschl."));
        QVERIFY(nrSpalte >= 0 && geschl >= 0 && !aus.abschnitte[0].zeilen.isEmpty());
        for (const Zeile &z : aus.abschnitte[0].zeilen)
            QVERIFY2(geschlagen.contains(z.zellen[nrSpalte]) && z.zellen[geschl] == geschlagen[z.zellen[nrSpalte]],
                     qPrintable(QStringLiteral("Nr. %1: Aushang %2, Teilergebnis %3").arg(z.zellen[nrSpalte], z.zellen[geschl], geschlagen.value(z.zellen[nrSpalte]))));
        const QString textF = ::textabzug(deF), textP = ::textabzug(deP);
        QVERIFY(textF.contains(QStringLiteral("Teilergebnis Hgr D Standard")));
        QVERIFY(textF.contains(QStringLiteral("Teilergebnis Hgr II D Standard")));
        QVERIFY(textF.contains(QStringLiteral("Plätze laut Gesamtergebnis (TSO F I 7.1.10.2")));
        QVERIFY(textF.contains(QStringLiteral("neu durchnummeriert")));
        QCOMPARE(deP.abschnitte.size(), qsizetype(1));
        QVERIFY(textP.contains(QStringLiteral("Teilergebnis Hgr II D Standard")));
        QVERIFY(!textP.contains(QStringLiteral("Teilergebnis Hgr D Standard")));
        // Partnerliste: Plätze 1, 2, 3 … lückenlos (neu durchnummeriert)
        // Prüfrunde 2026-12-31, MP-2: Die gemeinsame Liste sagt, wessen Paare darin stehen; die des Partners und Teillisten nicht.
        const QString gemeinsam = QStringLiteral("Gesamtergebnis (gemeinsam mit „Hgr II D Standard“)");
        QVERIFY2(deF.abschnitte.front().kopfzeilen.join(u'|').contains(gemeinsam), qPrintable(textF.left(600)));
        QCOMPARE(textF.count(gemeinsam), 1);
        QVERIFY(!textP.contains(QStringLiteral("Gesamtergebnis (gemeinsam")));
        // Prüfrunde 2026-12-31, AA-7: Die Spalte „Platz gesamt“ zeigte den Platz im eigenen Turnier.
        for (int ti : {0, pi}) {
            const Dokument ltv = erzeuge(v, {Liste::ErgebnisNachLtv, ti});
            QVERIFY2(ltv.fehler.isEmpty(), qPrintable(ltv.fehler));
            QCOMPARE(ltv.abschnitte[0].spalten.last().titel, QStringLiteral("Platz"));
        }
        QCOMPARE(erzeuge(mitRunden(), {Liste::ErgebnisNachLtv, 0}).abschnitte[0].spalten.last().titel, QStringLiteral("Platz gesamt"));
        const Abschnitt &a = deP.abschnitte.front();
        QVERIFY(!a.zeilen.isEmpty());
        QCOMPARE(a.zeilen.front().zellen.front(), QStringLiteral("1."));
        QVERIFY(::textabzug(turnierbericht(v, 0)).contains(QStringLiteral("Genehmigt von LTV-Sportwart")));
        // Ohne Kombination: keine Teilliste, kein Vermerk.
        Veranstaltung ohne = mitRunden();
        QVERIFY(!::textabzug(erzeuge(ohne, {Liste::Ergebnisliste, 0})).contains(QStringLiteral("Teilergebnis")));
        QVERIFY(!::textabzug(turnierbericht(ohne, 0)).contains(QStringLiteral("Kombiniertes Turnier")));

        leereFehlendeDruckuebersetzungen();
        QString en;
        for (int ti : {0, pi}) {
            Druckauftrag e{Liste::Ergebnisliste, ti};
            e.sprache = DruckSprache::Englisch;
            en += ::textabzug(erzeuge(v, e), false);
        }
        en += ::textabzug(turnierbericht(v, 0, DruckSprache::Englisch), false);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(),
                 qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        QVERIFY(en.contains(QStringLiteral("Partial result")));
        QVERIFY(en.contains(QStringLiteral("Overall result (together with “Hgr II D Standard”)")));
        QVERIFY(en.contains(QStringLiteral("Approved by LTV-Sportwart")));
        static const QRegularExpression deutsch(QStringLiteral(
            "\\b(Teilergebnis|Gesamt|Gesamtergebnis|Plätze|Platz|kombiniert|Kombiniertes|Turnier|gemeinsam|getanzt|"
            "getrennt|Genehmigt|genehmigt|Ursprungsturnier|Startgruppe|Startklasse|nach|und|neu)\\b"));
        QStringList treffer;
        for (const QString &z : en.split(u'\n'))
            if (ohneBausteinkennungen(z).remove(QStringLiteral("Hgr II D Standard")).remove(QStringLiteral("Hgr D Standard"))
                    .contains(deutsch))
                treffer << z;
        QVERIFY2(treffer.isEmpty(), qPrintable(treffer.join(u'\n')));

        // Ohne Titel (Normalfall): Namen aus Gruppe/Klasse/Art, englisch übersetzt.
        Veranstaltung ohneTitel = w;
        for (Turnier &x : ohneTitel.turniere)
            x.titel.clear();
        const QString deOhne = ::textabzug(erzeuge(ohneTitel, {Liste::Ergebnisliste, pi}));
        QVERIFY2(deOhne.contains(QStringLiteral("Teilergebnis Hgr. II D Standard")), qPrintable(deOhne.left(800)));
        QVERIFY2(deOhne.contains(QStringLiteral("gemeinsam getanzt in „Hgr. D Standard")), qPrintable(deOhne.left(600)));
        leereFehlendeDruckuebersetzungen();
        QString enOhne;
        for (int ti : {0, pi}) {
            Druckauftrag e{Liste::Ergebnisliste, ti};
            e.sprache = DruckSprache::Englisch;
            enOhne += ::textabzug(erzeuge(ohneTitel, e), false);
        }
        enOhne += ::textabzug(turnierbericht(ohneTitel, 0, DruckSprache::Englisch), false);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(),
                 qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        static const QRegularExpression deutschOhne(QStringLiteral("\\b(Hgr|Hauptgruppe|Teilergebnis|kombiniert|Turnier)\\b"));
        QStringList trefferOhne;
        for (const QString &z : enOhne.split(u'\n'))
            if (ohneBausteinkennungen(z).contains(deutschOhne) || ohneBausteinkennungen(z).contains(deutsch))
                trefferOhne << z;
        QVERIFY2(trefferOhne.isEmpty(), qPrintable(trefferOhne.join(u'\n')));
        QVERIFY(enOhne.contains(QStringLiteral("Partial result")));
    }

    // Regel-Engine Schritt 8: Abschnitt „Regelgrundlage“ im Turnierbericht mit
    // Fassung, Revision, Ablauf und Bausteinen je Runde; gleich, ob der
    // Schnappschuss leer, abgeleitet oder festgehalten ist.
    void regelgrundlageImTurnierbericht()
    {
        Veranstaltung v = beispiel();
        Turnier &t = v.turniere[0];
        QVERIFY(!t.runden.empty());
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        auto abschnitt = [](const Dokument &d) -> const Abschnitt * {
            for (const Abschnitt &a : d.abschnitte)
                if (a.ueberschrift == QLatin1String(kAbschnittRegelgrundlage) || a.ueberschrift == QLatin1String("Rules basis"))
                    return &a;
            return nullptr;
        };
        auto text = [&](const Dokument &d) {
            const Abschnitt *a = abschnitt(d);
            if (!a)
                return QString();
            QStringList z = a->kopfzeilen;
            for (const auto &zeile : a->zeilen)
                for (const auto &zelle : zeile.zellen)
                    z << zelle;
            return z.join(u'\n');
        };
        for (Runde &r : t.runden)
            r.schnappschuss = {};
        const QString leer = text(turnierbericht(v, 0));
        QVERIFY2(leer.contains(QStringLiteral("Revision %1").arg(regeln.revision)), qPrintable(leer));
        QVERIFY2(leer.contains(QStringLiteral("Ablauf: einzel")), qPrintable(leer));
        QVERIFY2(leer.contains(QStringLiteral("Auswertung: ")), qPrintable(leer));
        QCOMPARE(abschnitt(turnierbericht(v, 0))->zeilen.size(), static_cast<qsizetype>(t.runden.size()));
        for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri)
            t.runden[static_cast<std::size_t>(ri)].schnappschuss = schnappschussAusRegelwerk(t, ri, regeln);
        QCOMPARE(text(turnierbericht(v, 0)), leer); // abgeleitet
        for (Runde &r : t.runden)
            r.schnappschuss.abgeleitet = false;
        QCOMPARE(text(turnierbericht(v, 0)), leer); // festgehalten
        leereFehlendeDruckuebersetzungen();
        const QString en = text(turnierbericht(v, 0, DruckSprache::Englisch));
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        QVERIFY2(en.contains(QStringLiteral("Scoring: ")) && en.contains(QStringLiteral("revision")), qPrintable(en));
        // Entscheidung der Turnierleitung und Regelstand-Rückfrage: Vermerkart übersetzt
        t.ablauf.vermerke.push_back({"2026-12-21T12:00:00", "Entscheidung", "Endrunde gewählt"});
        t.ablauf.vermerke.push_back({"2026-12-21T12:01:00", "Regelstand", "beim gespeicherten Regelstand geblieben"});
        leereFehlendeDruckuebersetzungen();
        const QString enV = ::textabzug(turnierbericht(v, 0, DruckSprache::Englisch), false);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(), qPrintable(fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        QVERIFY(enV.contains(QStringLiteral("Decision")));
        QVERIFY(enV.contains(QStringLiteral("Rules version")));
    }

    // Ablaufplan (2026-12-21): eigenes Druckstück, nicht im Katalog.
    static Regelwerk ladeDatei(const QString &pfad)
    {
        QFile f(pfad);
        if (!f.open(QIODevice::ReadOnly))
            qFatal("nicht lesbar: %s", qPrintable(pfad));
        Regelwerk r;
        QString fehler;
        if (!ladeRegelwerk(f.readAll(), r, &fehler))
            qFatal("%s: %s", qPrintable(pfad), qPrintable(fehler));
        return r;
    }

    void ablaufplan()
    {
        // Turnier der Testveranstaltung (Einzel, impliziter Ablauf)
        const Dokument de = ablaufplanDokument(v, 0);
        QVERIFY2(de.fehler.isEmpty(), qPrintable(de.fehler));
        QCOMPARE(de.kennung, QStringLiteral("ablaufplan"));
        QCOMPARE(de.liste, QStringLiteral("Ablaufplan"));
        const auto bild = std::find_if(de.abschnitte.begin(), de.abschnitte.end(),
                                       [](const Abschnitt &a) { return a.ablaufplan != nullptr; });
        QVERIFY(bild != de.abschnitte.end());
        QVERIFY(!bild->ablaufplan->knoten.empty());
        QPdfWriter pdf(dir.filePath(QStringLiteral("ablaufplan.pdf")));
        Druckstatistik st;
        QVERIFY(drucke(de, pdf, &st) >= 1);
        QCOMPARE(st.gekuerzteZahlen, 0);
        QVERIFY(::textabzug(de).contains(QStringLiteral("Übergänge")));

        // Englisch: implizit DTV und WDSF, Datei-Ablauf Formation; keine deutschen Wörter
        leereFehlendeDruckuebersetzungen();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, neuesteFassung(Verband::WDSF));
        QVERIFY(wdsf);
        QList<Dokument> en{ablaufplanDokument(v, 0, DruckSprache::Englisch),
                           ablaufplanDokument(tso(), "Einzel", {}, DruckSprache::Englisch),
                           ablaufplanDokument(*wdsf, "Einzel", {}, DruckSprache::Englisch)};
        QString text;
        for (const Dokument &d : en) {
            QVERIFY2(d.fehler.isEmpty(), qPrintable(d.fehler));
            text += ::textabzug(d, false);
            for (const Abschnitt &a : d.abschnitte)
                if (a.ablaufplan)
                    for (const auto &z : plantexte(*a.ablaufplan, false))
                        text += QString::fromStdString(z) + u'\n';
        }
        QCOMPARE(en.front().liste, QStringLiteral("Procedure chart"));
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(),
                 qPrintable(QStringLiteral("ohne Übersetzung: ") + fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        static const QRegularExpression deutsch(QStringLiteral(
            "\\b(Paare?|Runde|Endrunde|Vorrunde|Zwischenrunde|Wertungsrichter|Seite|Platz|Plätze|Tanz|Tänze|Ergebnis|"
            "Startliste|Kreuze|Summe|nach|und|oder|nicht|keine|Turnier|Gruppe|Wertung|Auswahl|Entscheidung|"
            "Beginn|Ende|Gesamtergebnis|Feld|alle|gewählte|übrige|sonst|wiederholbar|höchstens|mindestens|ab|bis|"
            "Uhr|gesamt)\\b"));
        QStringList treffer;
        for (const QString &z : text.split(u'\n'))
            if (ohneBausteinkennungen(z).contains(deutsch) && !treffer.contains(z))
                treffer << z;
        QVERIFY2(treffer.isEmpty(), qPrintable(treffer.mid(0, 30).join(QStringLiteral("\n"))));

        // Alle Schema-2-Testdateien englisch: jede Vorlage hat eine Übersetzung
        leereFehlendeDruckuebersetzungen();
        for (const char *name : {"einzel-dtv", "formation-dtv", "mannschaft-dtv", "showdance-wdsf"}) {
            const QString pfad = QStringLiteral(TZ_TESTDATEN "/regelwerke/schema2/%1.json").arg(QLatin1String(name));
            if (!QFile::exists(pfad))
                continue;
            const Regelwerk r = ladeDatei(pfad);
            for (const Ablaufvariante &a : ablaufvarianten(r))
                QVERIFY(!::textabzug(ablaufplanDokument(r, a.art, a.ablauf, DruckSprache::Englisch), false).isEmpty());
        }
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(),
                 qPrintable(QStringLiteral("ohne Übersetzung: ") + fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));

        // Formation (Schema 2): gesperrte Art trägt Sperrgründe im Dokument
        const Regelwerk formation = ladeDatei(QStringLiteral(TZ_TESTDATEN "/regelwerke/schema2/formation-dtv.json"));
        const Dokument fo = ablaufplanDokument(formation, "Formation", "formation-liga");
        QVERIFY2(fo.fehler.isEmpty(), qPrintable(fo.fehler));
        QPdfWriter pdf2(dir.filePath(QStringLiteral("ablaufplan-formation.pdf")));
        QVERIFY(drucke(fo, pdf2) >= 1);

        // Bilder zum Ansehen (TZ_ABLAUFPLAN_PNG=<Ordner>)
        const QString ordner = qEnvironmentVariable("TZ_ABLAUFPLAN_PNG");
        if (!ordner.isEmpty()) {
            const auto png = [&](const Ablaufplan &p, const QString &name) {
                const QSizeF g = ablaufplanGroesse(p);
                const double px = 8; // Pixel je mm (≈ 200 dpi)
                QImage seite(QSize(int(g.width() * px), int(g.height() * px)), QImage::Format_ARGB32);
                seite.setDotsPerMeterX(int(px * 1000));
                seite.setDotsPerMeterY(int(px * 1000));
                seite.fill(Qt::white);
                QPainter maler(&seite);
                zeichneAblaufplan(maler, p, QRectF(QPointF(0, 0), QSizeF(seite.size())));
                maler.end();
                QVERIFY(seite.save(QDir(ordner).filePath(name)));
            };
            QDir().mkpath(ordner);
            QPdfWriter p1(QDir(ordner).filePath(QStringLiteral("ablaufplan-einzel.pdf")));
            QVERIFY(drucke(de, p1) >= 1);
            QPdfWriter p2(QDir(ordner).filePath(QStringLiteral("ablaufplan-formation.pdf")));
            QVERIFY(drucke(fo, p2) >= 1);
            png(ablaufplanDerArt(tso(), "Einzel", {}, planoptionen(DruckSprache::Deutsch)), QStringLiteral("einzel-dtv.png"));
            png(ablaufplanDerArt(formation, "Formation", "formation-liga", planoptionen(DruckSprache::Deutsch)),
                QStringLiteral("formation-dtv.png"));
            png(ablaufplanDerArt(tso(), "Einzel", {}, planoptionen(DruckSprache::Englisch)),
                QStringLiteral("einzel-dtv-englisch.png"));
            // Equality (TSO 2027 Anhang 8) ist keine eigene Wettbewerbsart: Equality-Paare
            // tanzen den Einzel-Ablauf ihres Turniers (Paket 1).
            png(ablaufplanDerArt(tso(), "Einzel", {}, planoptionen(DruckSprache::Deutsch)), QStringLiteral("equality-einzel.png"));
            // Doppelstart (TSO F I 5.3) ändert den Ablauf nicht: Einzel-Plan (Paket 1).
            png(ablaufplanDerArt(tso(), "Einzel", {}, planoptionen(DruckSprache::Deutsch)), QStringLiteral("doppelstart-einzel.png"));
            // Kombiniertes Turnier (TSO F I 6.1): gemeinsam im Einzel-Ablauf des führenden Turniers (Paket 1).
            png(ablaufplanDerArt(tso(), "Einzel", {}, planoptionen(DruckSprache::Deutsch)), QStringLiteral("kombiniert.png"));
        }
    }

    void englischeAusdrucke()
    {
        leereFehlendeDruckuebersetzungen();
        const QString en = textabzugAller(DruckSprache::Englisch);
        QVERIFY2(fehlendeDruckuebersetzungen().isEmpty(),
                 qPrintable(QStringLiteral("ohne Übersetzung: ") + fehlendeDruckuebersetzungen().join(QStringLiteral(" | "))));
        // Keine deutschen Wörter der festen Texte (Daten der Testveranstaltungen enthalten sie nicht).
        static const QRegularExpression deutsch(QStringLiteral(
            "\\b(Paare?|Runde|Endrunde|Vorrunde|Zwischenrunde|Wertungsrichter|Seite|Platz|Tanz|Tänze|Ergebnis|"
            "Startliste|Kreuze|Summe|nach|und|oder|nicht|keine|Turnier|Gruppe|Wertung|Langsamer|Walzer|"
            "Latein|Hgr\\.|Uhr|gesamt|abgemeldet|entschuldigt)\\b"));
        const QStringList zeilen = en.split(u'\n');
        QStringList treffer;
        for (const QString &z : zeilen)
            if (ohneBausteinkennungen(z).contains(deutsch) && !treffer.contains(z))
                treffer << z;
        QVERIFY2(treffer.isEmpty(), qPrintable(treffer.mid(0, 30).join(QStringLiteral("\n"))));

        // Stichproben: Ergebnisliste englisch und deutsch
        Druckauftrag a{Liste::Ergebnisliste, 0};
        const Dokument de = erzeuge(v, a);
        a.sprache = DruckSprache::Englisch;
        const Dokument e = erzeuge(v, a);
        QCOMPARE(de.sprache, DruckSprache::Deutsch);
        QCOMPARE(e.sprache, DruckSprache::Englisch);
        QCOMPARE(de.liste, QStringLiteral("Ergebnisliste"));
        QCOMPARE(e.liste, QStringLiteral("Result list"));
        QCOMPARE(de.datum, QStringLiteral("19.12.2026"));
        QCOMPARE(e.datum, QStringLiteral("19 Dec 2026"));
        QCOMPARE(e.turnier, QStringLiteral("Adult C Standard"));
        QCOMPARE(e.abschnitte.size(), de.abschnitte.size());
        QStringList titelDe, titelEn;
        for (const Spalte &s : de.abschnitte.front().spalten)
            titelDe << s.titel;
        for (const Spalte &s : e.abschnitte.front().spalten)
            titelEn << s.titel;
        QVERIFY(titelDe.contains(QStringLiteral("Paar")));
        QVERIFY(titelEn.contains(QStringLiteral("Couple")));
        QVERIFY(!titelEn.contains(QStringLiteral("Paar")));
        // Wertungstabelle: Tanzkürzel nach WDSF, Plätze ohne Ordnungspunkt
        a.liste = Liste::Wertungstabelle;
        const Dokument wt = erzeuge(v, a);
        QStringList kuerzel;
        for (const Spalte &s : wt.abschnitte.back().spalten)
            kuerzel << s.titel;
        QVERIFY2(kuerzel.contains(QStringLiteral("W")) && kuerzel.contains(QStringLiteral("V")),
                 qPrintable(kuerzel.join(u' ')));
        // Rundennamen: Vorrunde → First round, Endrunde → Final
        const Veranstaltung r = mitRunden();
        Druckauftrag ra{Liste::Wertungen, 0, 0};
        ra.sprache = DruckSprache::Englisch;
        QCOMPARE(erzeuge(r, ra).runde, QStringLiteral("First round"));
        ra.rundenIndex = 1;
        QCOMPARE(erzeuge(r, ra).runde, QStringLiteral("Final"));
        ra.sprache = DruckSprache::Deutsch;
        QCOMPARE(erzeuge(r, ra).runde, QStringLiteral("Endrunde"));
        // Zwischenrunden: letzte vor der Endrunde heißt Semi-final (WDSF), sonst durchnummeriert
        QCOMPARE(englischerRundenname("1. Zwischenrunde", true), std::string("Semi-final"));
        QCOMPARE(englischerRundenname("2. Zwischenrunde"), std::string("Intermediate round 2"));
        QCOMPARE(englischerRundenname("Hoffnungsrunde"), std::string("Re-dance"));
        QCOMPARE(englischeBezeichnung("Sen. II C Latein"), std::string("Senior II C Latin"));
        // Englisches PDF lässt sich zeichnen
        a.liste = Liste::Ergebnisliste;
        QVERIFY(speicherePdf(erzeuge(v, a), dir.filePath(QStringLiteral("ergebnisliste-en.pdf"))) > 0);
    }

    // Textabzug aller Dokumente der Testveranstaltungen (nur mit TZ_DRUCK_ABZUG):
    // zum Vergleich vor und nach Änderungen am Druck (deutsche Ausgabe unverändert).
    void textabzug()
    {
        const QString pfad = qEnvironmentVariable("TZ_DRUCK_ABZUG");
        if (pfad.isEmpty())
            QSKIP("TZ_DRUCK_ABZUG nicht gesetzt");
        QFile f(pfad);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream o(&f);
        // TZ_DRUCK_SPRACHE=en: englische Ausgabe zum Durchsehen
        o << textabzugAller(qEnvironmentVariable("TZ_DRUCK_SPRACHE") == QStringLiteral("en") ? DruckSprache::Englisch
                                                                                            : DruckSprache::Deutsch);
    }

    // Regel-Engine Schritt 8: Starterbezeichnung der Wettbewerbsart in festen
    // Drucktexten („Formation“ statt „Paar“), Einzel unverändert.
    void starterbezeichnungImDruck()
    {
        Regelwerk r = regelnDesTurniers(v, v.turniere[0]);
        QVERIFY(!r.fehlt);
        r.fassung = "test-bezeichnung-formation";
        r.anzeigename = "Test Formation";
        r.herkunft = Regelherkunft::Eigen;
        r.pruefsumme.clear();
        r.ablaeufe = impliziteAblaufdaten(r);
        r.ablaeufe.implizit = false;
        QVERIFY(!r.ablaeufe.arten.empty());
        Artablauf *art = &r.ablaeufe.arten.front();
        for (Artablauf &a : r.ablaeufe.arten)
            if (a.art == v.turniere[0].wettbewerbsart)
                art = &a;
        art->bezeichnungStarter = "Formation";
        art->bezeichnungStarterMehrzahl = "Formationen";
        art->bezeichnungStarterEnglisch = "formation";
        art->bezeichnungStarterMehrzahlEnglisch = "formations";
        std::string fehler;
        QVERIFY2(registriereRegelwerk(r, &fehler), fehler.c_str());

        Veranstaltung w = v;
        w.regelwerk.tso = r.fassung;
        w.regelwerk.tsoPruefsumme.clear();
        for (Turnier &t : w.turniere)
            t.wettbewerbsart = art->art;
        QCOMPARE(starterbezeichnung(w.turniere[1], regelnDesTurniers(w, w.turniere[1])).einzahl, std::string("Formation"));

        auto spalten = [](const Abschnitt &a) {
            QStringList s;
            for (const auto &sp : a.spalten)
                s << sp.titel;
            return s;
        };
        // Startliste deutsch: Spaltentitel und „%1 Formationen gemeldet“.
        const Dokument sl = startliste(w, 1);
        QVERIFY2(sl.fehler.isEmpty(), qPrintable(sl.fehler));
        QVERIFY(spalten(sl.abschnitte[0]).contains(QStringLiteral("Formation")));
        QVERIFY(!spalten(sl.abschnitte[0]).contains(QStringLiteral("Paar")));
        QVERIFY2(sl.abschnitte[0].hinweise.join(u' ').contains(QStringLiteral("Formationen gemeldet")),
                 qPrintable(sl.abschnitte[0].hinweise.join(u' ')));
        // Namen der Starter (Daten) bleiben unverändert.
        const Dokument slEinzel = startliste(v, 1);
        QCOMPARE(sl.abschnitte[0].zeilen.size(), slEinzel.abschnitte[0].zeilen.size());
        for (int i = 0; i < sl.abschnitte[0].zeilen.size(); ++i)
            QCOMPARE(sl.abschnitte[0].zeilen[i].zellen, slEinzel.abschnitte[0].zeilen[i].zellen);
        // Englisch: „Formation“ im Spaltentitel, „formations entered“.
        const Dokument slEn = startliste(w, 1, DruckSprache::Englisch);
        QVERIFY(spalten(slEn.abschnitte[0]).contains(QStringLiteral("Formation")));
        QVERIFY(!spalten(slEn.abschnitte[0]).contains(QStringLiteral("Couple")));
        QVERIFY2(slEn.abschnitte[0].hinweise.join(u' ').contains(QStringLiteral("formations entered")),
                 qPrintable(slEn.abschnitte[0].hinweise.join(u' ')));
        // Ergebnisliste über erzeuge (Rahmen zentral im Erzeuger).
        Druckauftrag a;
        a.liste = Liste::Ergebnisliste;
        a.turnierIndex = 0;
        const Dokument el = erzeuge(w, a);
        QVERIFY2(el.fehler.isEmpty(), qPrintable(el.fehler));
        QVERIFY(spalten(el.abschnitte[0]).contains(QStringLiteral("Formation")));
        a.sprache = DruckSprache::Englisch;
        const Dokument elEn = erzeuge(w, a);
        QVERIFY(spalten(elEn.abschnitte[0]).contains(QStringLiteral("Formation")));
        // Veranstaltungsweite Liste: keine Ersetzung (mehrere Turniere).
        a.liste = Liste::GesamteStartliste;
        a.sprache = DruckSprache::Deutsch;
        const Dokument gs = erzeuge(w, a);
        if (gs.fehler.isEmpty() && !gs.abschnitte.isEmpty())
            QVERIFY(!spalten(gs.abschnitte[0]).contains(QStringLiteral("Formation")));
        // Nach dem Erzeugen gilt wieder der Standard: Einzel unverändert.
        const Dokument slDanach = startliste(v, 1);
        QVERIFY(spalten(slDanach.abschnitte[0]).contains(QStringLiteral("Paar")));
        QVERIFY(slDanach.abschnitte[0].hinweise.join(u' ').contains(QStringLiteral("Paare gemeldet")));
    }

    // Schritt 8, Rest A1: direkte Einstiege ohne erzeuge() (App, Unterlagenpaket)
    // setzen die Starterbezeichnung selbst: Turnierbericht, Siegerehrungs- und
    // Vorstellungsliste, Urkunden. Layout-Literale (Nutzertext) bleiben.
    void starterbezeichnungDirekteEinstiege()
    {
        Regelwerk r = regelnDesTurniers(v, v.turniere[0]);
        QVERIFY(!r.fehlt);
        r.fassung = "test-bezeichnung-formation-direkt";
        r.anzeigename = "Test Formation direkt";
        r.herkunft = Regelherkunft::Eigen;
        r.pruefsumme.clear();
        r.ablaeufe = impliziteAblaufdaten(r);
        r.ablaeufe.implizit = false;
        QVERIFY(!r.ablaeufe.arten.empty());
        Artablauf *art = &r.ablaeufe.arten.front();
        for (Artablauf &a : r.ablaeufe.arten)
            if (a.art == v.turniere[0].wettbewerbsart)
                art = &a;
        art->bezeichnungStarter = "Formation";
        art->bezeichnungStarterMehrzahl = "Formationen";
        art->bezeichnungStarterEnglisch = "formation";
        art->bezeichnungStarterMehrzahlEnglisch = "formations";
        std::string fehler;
        QVERIFY2(registriereRegelwerk(r, &fehler), fehler.c_str());
        Veranstaltung w = v;
        w.regelwerk.tso = r.fassung;
        w.regelwerk.tsoPruefsumme.clear();
        for (Turnier &t : w.turniere)
            t.wettbewerbsart = art->art;

        auto spalten = [](const Dokument &d) {
            QStringList s;
            for (const auto &a : d.abschnitte)
                for (const auto &sp : a.spalten)
                    s << sp.titel;
            return s;
        };
        auto zellen = [](const Dokument &d) {
            QStringList s;
            for (const auto &a : d.abschnitte)
                for (const auto &z : a.zeilen)
                    s << z.zellen;
            return s.join(u'|');
        };
        // Turnierbericht: „Formationen gemeldet/angetreten“; Einzel unverändert.
        const Dokument tb = turnierbericht(w, 0);
        QVERIFY2(tb.fehler.isEmpty(), qPrintable(tb.fehler));
        QVERIFY2(zellen(tb).contains(QStringLiteral("Formationen gemeldet")), qPrintable(zellen(tb)));
        QVERIFY(zellen(tb).contains(QStringLiteral("Formationen angetreten")));
        QVERIFY(!zellen(tb).contains(QStringLiteral("Paare gemeldet")));
        const Dokument tbEn = turnierbericht(w, 0, DruckSprache::Englisch);
        QVERIFY(!zellen(tbEn).contains(QStringLiteral("ouples")));
        QVERIFY(zellen(turnierbericht(v, 0)).contains(QStringLiteral("Paare gemeldet")));
        // Siegerehrungsliste: Spalte „Formation“.
        const Dokument se = siegerehrungsliste(w, 0, true);
        QVERIFY2(se.fehler.isEmpty(), qPrintable(se.fehler));
        QVERIFY(spalten(se).contains(QStringLiteral("Formation")));
        QVERIFY(!spalten(se).contains(QStringLiteral("Paar")));
        QVERIFY(spalten(siegerehrungsliste(v, 0, true)).contains(QStringLiteral("Paar")));
        // Vorstellungsliste der ersten Runde: Spalte „Formation“.
        const Dokument vl = ::vorstellungsliste(w, 0, 0);
        QVERIFY2(vl.fehler.isEmpty(), qPrintable(vl.fehler));
        QVERIFY(spalten(vl).contains(QStringLiteral("Formation")));
        QVERIFY(spalten(::vorstellungsliste(v, 0, 0)).contains(QStringLiteral("Paar")));
        // Urkunden: Meldung ohne Treffer mit der Bezeichnung; Einzel unverändert.
        Urkundenauftrag u;
        u.turnierIndex = 0;
        u.auswahl = Urkundenauftrag::Auswahl::Einzeln;
        u.startnummer = 9999;
        QCOMPARE(urkunden(w, u).fehler, QStringLiteral("Keine Formationen für diese Auswahl."));
        QCOMPARE(urkunden(v, u).fehler, QStringLiteral("Keine Paare für diese Auswahl."));
        // Layout-Literal des Nutzers mit „Paar“ bleibt wörtlich.
        Layout l;
        l.kennung = "eigen-bezeichnung";
        l.art = LayoutArt::Urkunde;
        LayoutObjekt o;
        o.text = "Paar: {platz}";
        l.objekte.push_back(o);
        w.layouts.push_back(l);
        u.layout = QStringLiteral("eigen-bezeichnung");
        u.auswahl = Urkundenauftrag::Auswahl::Plaetze;
        u.von = 1;
        u.bis = 1;
        const Dokument ul = urkunden(w, u);
        QVERIFY2(ul.fehler.isEmpty(), qPrintable(ul.fehler));
        QVERIFY(!ul.freieSeiten.isEmpty());
        bool literal = false;
        for (const auto &s : ul.freieSeiten)
            for (const auto &f : s.felder)
                literal = literal || f.text.startsWith(QStringLiteral("Paar: 1"));
        QVERIFY(literal);
        // Nach den Aufrufen gilt wieder der Standard.
        QVERIFY(zellen(turnierbericht(v, 0)).contains(QStringLiteral("Paare gemeldet")));
    }

    // Beispiel-PDFs zum Ansehen, nur wenn TZ_DRUCK_BEISPIEL gesetzt ist.
    void beispielPdfs()
    {
        const QString ziel = qEnvironmentVariable("TZ_DRUCK_BEISPIEL");
        if (ziel.isEmpty())
            QSKIP("TZ_DRUCK_BEISPIEL nicht gesetzt");
        const QDir d(ziel);
        QVERIFY(speicherePdf(ergebnisliste(v, 0), d.filePath("beispiel-ergebnisliste.pdf")) > 0);
        QVERIFY(speicherePdf(wertungstabelle(v, 0), d.filePath("beispiel-wertungstabelle.pdf")) > 0);
        QVERIFY(speicherePdf(startliste(v, 1), d.filePath("beispiel-startliste.pdf")) > 0);
        // Jede Liste des Katalogs einmal (Turnier 0; Rundenlisten je Runde).
        d.mkpath(QStringLiteral("alle-listen"));
        const QDir alle(d.filePath(QStringLiteral("alle-listen")));
        for (const Veranstaltung &w : {mitRunden(), mitRunden(40, 3)}) {
            const QString gr = w.turniere[0].meldungen.size() > 20 ? QStringLiteral("-gross") : QString();
            for (const Listeneintrag &e : listenkatalog())
                for (int ri = e.ebene == Ebene::Runde ? 0 : -1; ri < (e.ebene == Ebene::Runde ? 2 : 0); ++ri)
                    for (DruckSprache s : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
                        Druckauftrag a{e.liste, 0, ri};
                        a.sprache = s;
                        const Dokument dok = erzeuge(w, a);
                        if (!dok.fehler.isEmpty())
                            continue;
                        const QString name = e.kennung + gr + (ri >= 0 ? QStringLiteral("-r%1").arg(ri) : QString())
                                             + (s == DruckSprache::Englisch ? QStringLiteral("-en") : QString());
                        QVERIFY(speicherePdf(dok, alle.filePath(name + QStringLiteral(".pdf"))) > 0);
                    }
        }
    }

private:
    Veranstaltung v;
    QTemporaryDir dir;
};

int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    TstDruck test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_druck.moc"
