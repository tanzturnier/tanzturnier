#include "anzeigenamen.h"
#include "pruefliste.h"
#include "netz/sperrverwaltung.h"
#include "demo.h"
#include "ordner.h"
#include "daten/sicherung.h"
#include "expertenmodus.h"
#include "paarsperre.h"
#include "ablaufplanansicht.h"
#include "digiseite.h"
#include "aufstellungsdialog.h"
#include "druckoptionen.h"
#include "startgeldzuweisung.h"
#include "entscheidungsdialog.h"
#include "sprache.h"
#include "stammseiten.h"
#include "stichrundendialog.h"
#include "kombinationsdialog.h"
#include "ajsdialog.h"
#include <QPlainTextEdit>
#include "kern/beschluss.h"
#include "kern/formation.h"
#include "kern/testmodus.h"
#include "kern/ajs.h"
#include "exportdialoge.h"
#include "liveexport.h"
#include "upload/zugangsdaten.h"

#include "daten/speicher.h"
#include "druckdialog.h"
#include "freiesfenster.h"
#include "vorschau.h"
#include "ablaufseite.h"
#include "checkin.h"
#include "displaysdialog.h"
#include "startnummerndialog.h"
#include "zeitplanseite.h"
#include "sicherungsdialog.h"
#include <QJsonObject>
#include <QAction>
#include <QLabel>
#include <QScrollBar>
#include <QTreeWidget>
#include "hauptfenster.h"
#include "systemfarben.h"
#include "daten/chairkennwort.h"
#include "chairfreigabe.h"
#include "esvlizenzen.h"
#include "systemmeldung.h"
#include "uebersicht.h"
#include "zettelleiste.h"
#include "kern/regelfassung.h"
#include "kern/auslosung.h"
#include "kern/skating.h"
#include "kern/stammdaten.h"
#include "kern/equality.h"
#include "kern/doppelstart.h"
#include "kern/errechnetekombination.h"
#include "esv/esv.h"
#include "kern/stichrunde.h"
#include "kern/kombiniert.h"
#include "kern/verfahren.h"
#include "druck/druck.h"
#include "gestaltung.h"

#include <QApplication>
#include <QCheckBox>
#include <QDateEdit>
#include <QComboBox>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QScrollArea>
#include <QRadioButton>
#include <QDate>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QTimer>
#include <QUuid>
#include <QToolButton>
#include <QTreeWidget>
#include <QLineEdit>
#include <QListWidget>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QProxyStyle>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QKeyEvent>
#include <QKeySequence>
#include <QShortcut>
#include <QWheelEvent>
#include <QPixmap>
#include <QPointer>
#include <QWindow>
#include <qpa/qwindowsysteminterface.h>
#include <QTabWidget>
#include <QTableWidget>
#include <QDialog>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QSettings>
#include <QTextBrowser>

#include <algorithm>
#include <numeric>
#include <map>
#include <functional>
#include <memory>
#include <utility>

namespace tz {

// Mehrplatz Stufe 2a, Rumpf in netzselbsttest.cpp.
void netzSelbsttest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe);
void checkinZusatzTest(const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe); // checkinselbsttest.cpp
void diagnoseTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe); // diagnoseselbsttest.cpp
void assistentTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe); // assistentselbsttest.cpp
void erfassungTest(Hauptfenster &f, const QString &bildPfad,
                   const std::function<void(bool, const QString &)> &pruefe); // erfassungsselbsttest.cpp
void schutzTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe); // schutzselbsttest.cpp
void lizenzTest(const std::function<void(bool, const QString &)> &pruefe); // lizenzselbsttest.cpp
void layoutTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe); // layoutselbsttest.cpp
void wdsfTest(const std::function<void(bool, const QString &)> &pruefe);   // wdsfselbsttest.cpp
void esvNetzTest(const Veranstaltung &fertig, const std::function<void(bool, const QString &)> &pruefe); // esvselbsttest.cpp
void zeitplanSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                        const std::function<void(bool, const QString &)> &pruefe); // zeitplanselbsttest.cpp
void pruefungSelbsttest(Hauptfenster &f, const std::vector<std::pair<QString, Veranstaltung>> &demos,
                        const std::function<void(const QString &)> &foto, const std::function<void(bool, const QString &)> &pruefe);
void personalplanSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                            const std::function<void(bool, const QString &)> &pruefe); // personalplanselbsttest.cpp
void tafTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe); // tafselbsttest.cpp
void ablaufuebersichtTest(const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe); // ablaufuebersichtselbsttest.cpp
void beschlussTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe); // beschlussselbsttest.cpp
void stammdatenTest(const std::function<void(bool, const QString &)> &pruefe); // stammdatenselbsttest.cpp
void ablaufDtvEinzelTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe); // ablaufdtveinzelselbsttest.cpp
void ablaufDtvKombiniertTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe); // ablaufdtvkombiniertselbsttest.cpp
void ablaufWdsfEinzelTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe); // ablaufwdsfeinzelselbsttest.cpp
void ablaufDtvFormationTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe); // ablaufdtvformationselbsttest.cpp
void ablaufWdsfFormationTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe); // ablaufwdsfformationselbsttest.cpp
void hoffnungsrundenTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe); // hoffnungsrundenselbsttest.cpp
void serienSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                      const std::function<void(bool, const QString &)> &pruefe); // serienselbsttest.cpp
void ligaSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                    const std::function<void(bool, const QString &)> &pruefe); // ligaselbsttest.cpp
void rundenSelbsttest(Hauptfenster &f, const Veranstaltung &demo, const std::function<void(bool, const QString &)> &pruefe); // rundenselbsttest.cpp
void ablauffensterTest(const Veranstaltung &demo, const std::function<void(bool, const QString &)> &pruefe); // ablauffensterselbsttest.cpp
void demoturniertagTest(Hauptfenster &f, const std::function<QString(const QString &)> &bildpfad,
                        const std::function<void(bool, const QString &)> &pruefe); // demoturnierselbsttest.cpp
void designerSelbsttest(Hauptfenster &f, const Veranstaltung &mitErgebnis, const QString &bildPfad,
                        const std::function<void(bool, const QString &)> &pruefe); // designerselbsttest.cpp

Veranstaltung demoVeranstaltung()
{
    Veranstaltung v;
    v.titel = "Herbstpokal Musterstadt 2026";
    v.datumVon = "2026-12-19";
    v.datumBis = "2026-12-19";
    v.turnierstaette = {"Sporthalle am Lindenpark", "Lindenallee 12", "12345", "Musterstadt"};
    v.veranstalter.name = "TSC Blau-Gold Musterstadt";
    v.veranstalter.ltv = "LTV Beispiel";
    v.ausrichter = v.veranstalter;
    v.startnummernModus = StartnummernModus::Einheitlich;
    Flaeche flaeche;
    flaeche.id = 1;
    flaeche.kuerzel = "A";
    flaeche.belag = "Parkett";
    flaeche.laenge = 18;
    flaeche.breite = 14;
    flaeche.halle = "Große Halle";
    v.flaechen.push_back(flaeche);

    const char *const offizielle[][3] = {{"Turnierleiter", "Gerd Sommerfeld", "TSC Rheinufer"},
                                         {"Beisitzer", "Karin Wendt", "Tanzclub Südstadt"},
                                         {"Protokoll", "Bernd Ahlers", "TSC Blau-Gold Musterstadt"}};
    for (int i = 0; i < 3; ++i) {
        Funktionaer f;
        f.id = i + 1;
        f.funktion = offizielle[i][0];
        f.name = offizielle[i][1];
        f.verein.name = offizielle[i][2];
        f.verein.nation = "GER";
        v.funktionaere.push_back(f);
    }

    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "C";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    t.datum = "2026-12-19";
    t.uhrzeit = "10:00";
    t.zulassung = "offen";
    t.flaecheId = 1;
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2};
    t.rollen.protokollIds = {3};

    // Zentrale Liste: sieben Wertungsrichter, fünf davon in Turnier 1.
    const char *const wr[][2] = {{"Petra Lindner", "Tanzclub Südstadt"},
                                 {"Holger Brandt", "TSC Rheinufer"},
                                 {"Sabine Ostermann", "TC Grün-Weiß Talheim"},
                                 {"Frank Weidemann", "Tanzsportgemeinschaft Waldrand"},
                                 {"Ulrike Haas", "Club Tanzkreis Bergdorf"},
                                 {"Martin Kühl", "TSC Rheinufer"},
                                 {"Doris Albers", "Tanzclub Südstadt"}};
    for (int i = 0; i < 7; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = wr[i][0];
        w.verein.name = wr[i][1];
        v.wertungsrichter.push_back(w);
        if (i < 5)
            t.wertungsrichterIds.push_back(w.id);
    }

    const char *const paare[][5] = {
        {"Lukas", "Berger", "Mia", "Vogt", "TSC Blau-Gold Musterstadt"},
        {"Jonas", "Keller", "Lea", "Hartmann", "TC Rot-Weiß Beispielhausen"},
        {"Felix", "Brandner", "Sophie", "Lorenz", "Tanzsportclub Am See"},
        {"David", "Sommer", "Emma", "Kraus", "TSC Blau-Gold Musterstadt"},
        {"Tim", "Albrecht", "Hannah", "Peters", "Grün-Gold-Club Nordheim"},
        {"Paul", "Winter", "Clara", "Engel", "TC Rot-Weiß Beispielhausen"},
        {"Moritz", "Frank", "Lina", "Schuster", "Tanzsportclub Am See"},
        {"Niklas", "Roth", "Ida", "Baumann", "Grün-Gold-Club Nordheim"},
        {"Erik", "Seidel", "Nora", "Fuchs", "TSC Blau-Gold Musterstadt"}};
    constexpr int kPaare = 9;
    Runde vorrunde;
    vorrunde.art = Rundenart::Vorrunde;
    vorrunde.zuQualifizieren = 6;
    Runde r;
    r.art = Rundenart::Endrunde;
    auto neuerStarter = [&v](const char *const *p) {
        Starter s;
        s.id = naechsteId(v.starter);
        s.partner.vorname = p[0];
        s.partner.nachname = p[1];
        s.partnerin.vorname = p[2];
        s.partnerin.nachname = p[3];
        s.verein.name = p[4];
        s.globaleNummer = 10 + s.id;
        v.starter.push_back(s);
        return s.id;
    };
    for (int i = 0; i < kPaare; ++i) {
        Meldung m;
        m.starterId = neuerStarter(paare[i]);
        m.startnummer = 10 + m.starterId;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
        vorrunde.startnummern.push_back(m.startnummer);
        if (i < 6)
            r.startnummern.push_back(m.startnummer);
    }

    // Vorrunde: jeder Wertungsrichter setzt je Tanz genau 6 Kreuze. Meist für
    // Nr. 11–16; in einigen Fällen tauscht er eines davon gegen Nr. 17–19.
    // So kommen Nr. 11–16 mit deutlichem Abstand weiter.
    vorrunde.wertungen.assign(5, TanzWertungen(kPaare, std::vector<int>(5, 0)));
    for (int d = 0; d < 5; ++d)
        for (int w = 0; w < 5; ++w) {
            auto &tanz = vorrunde.wertungen[static_cast<size_t>(d)];
            for (int i = 0; i < 6; ++i)
                tanz[static_cast<size_t>(i)][static_cast<size_t>(w)] = 1;
            if ((w + d) % 3 == 0) {
                tanz[static_cast<size_t>((w + 2 * d) % 6)][static_cast<size_t>(w)] = 0;
                tanz[static_cast<size_t>(6 + (2 * w + d) % 3)][static_cast<size_t>(w)] = 1;
            }
        }
    t.runden.push_back(vorrunde);

    // Zielreihenfolge je Tanz (Index ins Starterfeld). Nr. 12 und 13 kommen
    // auf dieselbe Summe; Regel 10 gibt Nr. 13 den zweiten Platz.
    const int ziel[5][6] = {{1, 0, 2, 3, 4, 5},
                            {0, 2, 1, 3, 4, 5},
                            {0, 2, 1, 3, 5, 4},
                            {0, 2, 1, 4, 3, 5},
                            {0, 3, 4, 1, 2, 5}};
    // Drei Wertungsrichter je Tanz werten genau so, zwei vertauschen je ein
    // benachbartes Paar – so gibt es echte Mehrheiten statt Einstimmigkeit.
    r.wertungen.assign(5, TanzWertungen(6, std::vector<int>(5, 0)));
    for (int d = 0; d < 5; ++d) {
        for (int w = 0; w < 5; ++w) {
            int folge[6];
            std::copy(std::begin(ziel[d]), std::end(ziel[d]), folge);
            if (w == d % 5)
                std::swap(folge[d % 5], folge[d % 5 + 1]);
            if (w == (d + 2) % 5)
                std::swap(folge[(d + 3) % 5], folge[(d + 3) % 5 + 1]);
            for (int platz = 0; platz < 6; ++platz)
                r.wertungen[static_cast<size_t>(d)][static_cast<size_t>(folge[platz])][static_cast<size_t>(w)] = platz + 1;
        }
    }
    t.runden.push_back(r);
    v.turniere.push_back(t);

    // Turnier 2: Nr. 11 und 12 starten auch hier (dieselbe Nummer), dazu drei
    // weitere Paare. Drei Wertungsrichter aus der zentralen Liste, noch keine Runde.
    Turnier b;
    b.id = 2;
    b.wettbewerbsart = "Einzel";
    b.turnierform = "OT";
    b.startgruppe = "Hauptgruppe";
    b.startklasse = "B";
    b.turnierart = "Standard";
    b.taenze = t.taenze;
    b.datum = "2026-12-19";
    b.uhrzeit = "14:30";
    b.flaecheId = 1;
    b.wertungsrichterIds = {1, 6, 7};
    b.rollen.turnierleiterId = 1;
    const char *const weitere[][5] = {{"Jan", "Wolff", "Marie", "Kaiser", "TC Rot-Weiß Beispielhausen"},
                                      {"Ben", "Arnold", "Lotta", "Graf", "Tanzsportclub Am See"},
                                      {"Max", "Pohl", "Frieda", "Busch", "Grün-Gold-Club Nordheim"}};
    for (int id : {1, 2}) {
        Meldung m;
        m.starterId = id;
        m.startnummer = 10 + id;
        b.meldungen.push_back(m);
    }
    for (const auto &p : weitere) {
        Meldung m;
        m.starterId = neuerStarter(p);
        m.startnummer = 10 + m.starterId;
        b.meldungen.push_back(m);
    }
    v.turniere.push_back(b);
    return v;
}

namespace {

int fehlerzahl = 0;

void pruefe(bool ok, const QString &was)
{
    if (ok) {
        qInfo("  ok      %s", qPrintable(was));
    } else {
        ++fehlerzahl;
        qWarning("  FEHLER  %s", qPrintable(was));
    }
}

void warte()
{
    for (int i = 0; i < 5; ++i)
        QApplication::processEvents();
}

// Vergleicht die angezeigte Ergebnistabelle mit einer eigenen Auswertung.
bool vergleiche(const ErgebnisTabelle *tab, const Turnier &t, const Endergebnis &e)
{
    const Runde *r = endrunde(t);
    const int n = static_cast<int>(r->startnummern.size());
    const int nt = static_cast<int>(effektiveTaenze(t, *r).size());
    if (tab->rowCount() != n || tab->columnCount() != 6 + nt) // … Summe, Regel, Geschl. (C 16.2.2)
        return false;
    double vorher = 0;
    for (int z = 0; z < n; ++z) {
        const int nr = tab->item(z, 1)->text().toInt();
        const auto it = std::find(r->startnummern.begin(), r->startnummern.end(), nr);
        if (it == r->startnummern.end())
            return false;
        const size_t i = static_cast<size_t>(it - r->startnummern.begin());
        const Endplatz &p = e.plaetze[i];
        const int gleich = static_cast<int>(std::count_if(e.plaetze.begin(), e.plaetze.end(),
                                                          [&](const Endplatz &o) { return o.platz == p.platz; }));
        if (p.platz < vorher || tab->item(z, 0)->text() != platzText(p.platz, gleich)
            || tab->item(z, 3 + nt)->text() != zahlText(p.summe)
            || !tab->item(z, 4 + nt)->text().startsWith(QString::number(p.regel)))
            return false;
        for (int d = 0; d < nt; ++d)
            if (tab->item(z, 3 + d)->text() != zahlText(e.tanzplaetze[static_cast<size_t>(d)][i]))
                return false;
        // C 16.2.2: schlechtere, nicht gleiche Plätze der Endrunde (ohne Disqualifikation)
        const int schlechter = static_cast<int>(
            std::count_if(e.plaetze.begin(), e.plaetze.end(), [&](const Endplatz &o) { return o.platz > p.platz; }));
        const int vorrunden = static_cast<int>(gesamtergebnisImTurnier(t).zeilen.size()) - n;
        if (tab->item(z, 5 + nt)->text() != QString::number(schlechter + vorrunden))
            return false;
        vorher = p.platz;
    }
    return true;
}

void taste(QWidget *w, int ziffer)
{
    QKeyEvent druck(QEvent::KeyPress, Qt::Key_0 + ziffer, Qt::NoModifier, QString::number(ziffer));
    QApplication::sendEvent(w, &druck);
}

void foto(Hauptfenster &f, const QString &pfad)
{
    warte();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); // ersetzte Zellen-Widgets
    warte();
    const bool ok = f.grab().save(pfad);
    pruefe(ok, QStringLiteral("Bildschirmfoto %1").arg(pfad));
}

void tasteCode(QWidget *w, int key, const QString &text = QString(), Qt::KeyboardModifiers mod = Qt::NoModifier)
{
    QKeyEvent druck(QEvent::KeyPress, key, mod, text);
    QApplication::sendEvent(w, &druck);
}

// Equality-Paar (TSO 2027 Anhang 8, Paket 1): im Starterformular kennzeichnen,
// Hinweis in einer Landesmeisterschaft (keine Sperre), Kennzeichen und Legende
// in der Startliste (nur Dokument/Vorschau, kein Druck), Speichern/Laden.
void equalityTest(Hauptfenster &f, const QString &verzeichnis)
{
    const Veranstaltung vorher = f.veranstaltung();
    Veranstaltung v = vorher;
    v.regelwerk.tso = "2027";
    v.datumVon = v.datumBis = "2027-03-06";
    for (Turnier &t : v.turniere) {
        t.wettbewerbsart = "Einzel";
        t.turnierform = "OT";
        t.startgruppe = "Hauptgruppe";
        t.datum = "2027-03-06";
    }
    v.turniere.at(1).turnierform = "LM";
    f.setzeVeranstaltung(v);
    StarterSeite *ss = f.starterSeite();
    f.zeigeSeite(Seitenart::Starter);
    warte();
    ss->waehleStarter(1);
    ss->equality()->setChecked(true);
    warte();
    const Starter *s = findeStarter(f.veranstaltung(), 1);
    pruefe(s && istEquality(*s), QStringLiteral("Equality: Kennzeichen im Starterformular gesetzt"));
    const QString hinweis = ss->zulassungHinweis()->text();
    pruefe(!ss->zulassungHinweis()->isHidden() && hinweis.contains(QStringLiteral("nicht startberechtigt"))
               && hinweis.contains(QStringLiteral("TSO")) && hinweis.contains(QStringLiteral("Mindestalter"))
               && meldungVon(f.veranstaltung().turniere[1], 1) != nullptr,
           QStringLiteral("Equality: Hinweis zur Landesmeisterschaft beim Melden, Meldung bleibt (keine Sperre): %1")
               .arg(hinweis));
    const Equalitystatus ot = equalityImTurnier(f.veranstaltung(), f.veranstaltung().turniere[0]);
    const Equalitystatus lm = equalityImTurnier(f.veranstaltung(), f.veranstaltung().turniere[1]);
    pruefe(ot.zulassung == Equalityzulassung::Ja && lm.zulassung == Equalityzulassung::Nein,
           QStringLiteral("Equality: Offenes Turnier zugelassen, Landesmeisterschaft nicht (%1 / %2)")
               .arg(QString::fromStdString(ot.zeile()), QString::fromStdString(lm.zeile())));
    // Startliste als Dokument (Vorschau), deutsch und englisch.
    Druckauftrag a{Liste::Startliste, 0};
    const Dokument de = erzeuge(f.veranstaltung(), a);
    a.sprache = DruckSprache::Englisch;
    const Dokument en = erzeuge(f.veranstaltung(), a);
    auto alles = [](const Dokument &d) {
        QStringList l;
        for (const Abschnitt &ab : d.abschnitte) {
            l << ab.hinweise;
            for (const Zeile &z : ab.zeilen)
                l << z.zellen;
        }
        return l.join(u'\n');
    };
    pruefe(alles(de).contains(QStringLiteral(" (Equality)")) && alles(de).contains(QStringLiteral("ohne Aufstiegswertung"))
               && alles(en).contains(QStringLiteral("no promotion")) && !alles(en).contains(QStringLiteral("Aufstieg")),
           QStringLiteral("Equality: Kennzeichen und Legende in der Startliste (de/en)"));
    const QString pfad = QDir(verzeichnis).filePath(QStringLiteral("equality.json"));
    Veranstaltung geladen;
    QString fehler;
    const bool rund = speichere(f.veranstaltung(), pfad, &fehler) && lade(pfad, geladen, &fehler);
    const Starter *g = rund ? findeStarter(geladen, 1) : nullptr;
    const Starter *r = rund ? findeStarter(geladen, 2) : nullptr;
    pruefe(g && istEquality(*g) && r && !istEquality(*r),
           QStringLiteral("Equality: Kennzeichen übersteht Speichern/Laden %1").arg(fehler));
    f.setzeVeranstaltung(vorher);
}

// Doppelstart (TSO F I 5.3, Paket 1): Jun II im Jugend-Turnier zulässig, Kin I
// unzulässig (Hinweis im Starterformular, keine Sperre), Kennzeichen in der
// Starterliste, Ist-Einstufung laut Startbuch im ESV-Export.
void doppelstartTest(Hauptfenster &f)
{
    const Veranstaltung vorher = f.veranstaltung();
    Veranstaltung v = vorher;
    v.regelwerk.tso = "2027";
    for (Turnier &t : v.turniere) {
        t.wettbewerbsart = "Einzel";
        t.turnierart = "Standard";
        t.startgruppe = "Jug.";
        t.startklasse = "B";
    }
    Startbuchstand jun;
    jun.turnierart = "Standard";
    jun.startgruppe = "Jun. II";
    jun.startklasse = "B";
    Startbuchstand kin = jun;
    kin.startgruppe = "Kin. I";
    findeStarter(v, 1)->startbuch = {jun};
    findeStarter(v, 2)->startbuch = {kin};
    f.setzeVeranstaltung(v);
    StarterSeite *ss = f.starterSeite();
    f.zeigeSeite(Seitenart::Starter);
    warte();
    ss->waehleStarter(1);
    warte();
    const QString h1 = ss->zulassungHinweis()->text();
    ss->waehleStarter(2);
    warte();
    const QString h2 = ss->zulassungHinweis()->text();
    pruefe(h1.contains(QStringLiteral("Doppelstart Jun II → Jugend zulässig (TSO F I 5.3.1)"))
               && h2.contains(QStringLiteral("Doppelstart Kin I → Jugend nicht zulässig"))
               && meldungVon(f.veranstaltung().turniere[0], 2) != nullptr,
           QStringLiteral("Doppelstart: zulässig/unzulässig als Hinweis beim Melden, Meldung bleibt: %1 / %2").arg(h1, h2));
    bool kennzeichen = false;
    for (int z = 0; z < ss->liste()->rowCount(); ++z)
        kennzeichen = kennzeichen || ss->liste()->item(z, 1)->text().contains(QStringLiteral("(Doppelstart)"));
    pruefe(kennzeichen, QStringLiteral("Doppelstart: Kennzeichen in der Starterliste"));
    const int nr = meldungVon(f.veranstaltung().turniere[0], 1)->startnummer;
    esv::Optionen o;
    const auto d = esv::erzeugeErgebnis(f.veranstaltung(), 0, o);
    QString gruppe;
    for (const QJsonValue &s : d.dokument.object().value(QStringLiteral("starter")).toArray())
        if (s.toObject().value(QStringLiteral("startNr")).toInt() == nr)
            gruppe = s.toObject().value(QStringLiteral("startgruppe")).toString();
    pruefe(gruppe == QStringLiteral("JunII"), QStringLiteral("Doppelstart: ESV-Startgruppe = Einstufung laut Startbuch (%1)").arg(gruppe));
    f.setzeVeranstaltung(vorher);
}

// Kombiniertes Turnier (TSO F I 6.1/6.2, 7.1.10): im Schritt „Prüfung“ zwei
// Turniere verknüpfen, Genehmigung als Blocker, Partner gesperrt, Vermerk im
// Turnierbericht, Lösen gibt die Meldungen zurück.
void kombiniertTest(Hauptfenster &f)
{
    const Veranstaltung vorher = f.veranstaltung();
    Veranstaltung v = vorher;
    v.regelwerk.tso = "2027";
    for (Turnier &t : v.turniere) {
        t.wettbewerbsart = "Einzel";
        t.turnierart = "Standard";
        t.startklasse = "B";
        t.runden.clear();
        t.stichrunden.clear();
        t.ablauf = {};
    }
    v.turniere[0].startgruppe = "Jug.";
    v.turniere[1].startgruppe = "Jun. II";
    v.turniere[0].turnierNummer = "5101";
    v.turniere[1].turnierNummer = "5102";
    v.turniere[0].startgeld = 1500;
    v.turniere[1].startgeld = 0;
    // Ein Paar je Turnier (dasselbe Paar in beiden verhindert die Kombination).
    auto &m1 = v.turniere[1].meldungen;
    m1.erase(std::remove_if(m1.begin(), m1.end(),
                            [&](const Meldung &m) {
                                for (const Meldung &x : v.turniere[0].meldungen)
                                    if (x.starterId == m.starterId || x.startnummer == m.startnummer)
                                        return true;
                                return false;
                            }),
             m1.end());
    const std::size_t n0 = v.turniere[0].meldungen.size(), n1 = m1.size();
    f.setzeVeranstaltung(v);
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    AblaufSeite *a = tf->ablauf();
    QString gefragt;
    a->setzeRueckfrage([&gefragt](const QString &, const QString &text) { gefragt += text; return true; });
    QStringList meldungen;
    a->setzeMeldung([&](const QString &, const QString &text) { meldungen << text; });
    tf->waehleReiter(0);
    warte();
    const int idx = a->kombiPartner()->findData(f.veranstaltung().turniere[1].id);
    a->kombiPartner()->setCurrentIndex(idx);
    a->kombiKnopf()->click();
    warte();
    const Turnier &t0 = f.veranstaltung().turniere[0];
    const Turnier &t1 = f.veranstaltung().turniere[1];
    pruefe(idx > 0 && t0.kombination.gesetzt() && t0.meldungen.size() == n0 + n1 && t1.meldungen.empty()
               && t0.meldungen.back().ursprungTurnierId == t1.id,
           QStringLiteral("Kombiniertes Turnier: über „Kombinieren“ verknüpft, Meldungen des Partners übernommen (%1+%2 → %3) %4")
               .arg(n0).arg(n1).arg(t0.meldungen.size()).arg(meldungen.join(QStringLiteral(" | "))));
    pruefe(gefragt.contains(QStringLiteral("Gemeinsam getanzt, aber nur für")) && f.veranstaltung().turniere[1].startgeld == 0,
           QStringLiteral("Kombiniertes Turnier: Die Rückfrage nennt das fehlende Startgeld des Partners (%1)").arg(gefragt));
    a->setzeRueckfrage([](const QString &, const QString &) { return true; });
    const bool gesperrt = !a->weiter() && a->statusZeile()->toolTip().contains(QStringLiteral("6.2.7"));
    pruefe(gesperrt, QStringLiteral("Kombiniertes Turnier: Start gesperrt, bis die Genehmigung eingetragen ist (TSO F I 6.2.7): %1")
                         .arg(a->statusZeile()->toolTip()));
    a->kombiGenehmigtVon()->setText(QStringLiteral("LTV-Sportwart"));
    a->kombiGenehmigtAm()->setText(QStringLiteral("13.03.2027"));
    a->kombiKnopf()->click();
    warte();
    const QString text = a->kombiText()->text();
    pruefe(f.veranstaltung().turniere[0].kombination.genehmigtVon == "LTV-Sportwart"
               && !a->statusZeile()->toolTip().contains(QStringLiteral("6.2.7")) && text.contains(QStringLiteral("zulässig"))
               && text.contains(QStringLiteral("TSO F I 6.2.4")),
           QStringLiteral("Kombiniertes Turnier: Genehmigung gespeichert, Prüfung „zulässig“ mit Fundstelle: %1").arg(text.left(200)));
    Druckauftrag bericht;
    bericht.liste = Liste::Turnierbericht;
    bericht.turnierIndex = 0;
    const Dokument d = erzeuge(f.veranstaltung(), bericht);
    bool vermerk = false;
    for (const Abschnitt &ab : d.abschnitte)
        for (const QString &z : ab.kopfzeilen)
            vermerk = vermerk || (z.contains(QStringLiteral("Kombiniertes Turnier")) && z.contains(QStringLiteral("LTV-Sportwart")));
    pruefe(vermerk || !d.fehler.isEmpty(),
           QStringLiteral("Kombiniertes Turnier: Vermerk der Genehmigung im Turnierbericht %1").arg(d.fehler));
    {
        // Prüfrunde 2026-12-31, R2-ESV-2: Die ESV-Datei des Partners steht im führenden Turnier als offen und gilt nach
        // einer Änderung dort nicht mehr, hier wie vom Arbeitsplatz.
        const Veranstaltung ohneMerker = f.veranstaltung();
        Veranstaltung am = ohneMerker;
        am.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        am.turniere[0].ablauf.schritt = Ablaufschritt::Turnierende;
        am.turniere[0].ablauf.esvErstellt = true;
        Runde er; // ohne Endrunde setzt die Seite den Schritt zurück
        er.art = Rundenart::Endrunde;
        for (const Meldung &m : am.turniere[0].meldungen)
            er.startnummern.push_back(m.startnummer);
        std::vector<int> plaetze(er.startnummern.size());
        std::iota(plaetze.begin(), plaetze.end(), 1);
        er.wertungen.resize(am.turniere[0].taenze.size());
        for (auto &tanz : er.wertungen)
            for (int platz : plaetze)
                tanz.push_back(std::vector<int>(am.turniere[0].wertungsrichterIds.size(), platz));
        am.turniere[0].runden = {er};
        f.setzeVeranstaltung(am);
        const auto partner = [&f] { return f.veranstaltung().turniere[1].ablauf.esvErstellt; };
        TurnierFenster *fenster = f.oeffneTurnierfenster(0);
        AblaufSeite *s = fenster->ablauf();
        s->setzeRueckfrage([](const QString &, const QString &) { return true; });
        s->setzeMeldung([](const QString &, const QString &) {});
        fenster->waehleReiter(0);
        warte();
        QList<QPushButton *> knoepfe;
        for (int i = 0; i < s->offenePunkte()->count(); ++i)
            if (QWidget *w = s->offenePunkte()->itemWidget(s->offenePunkte()->item(i)))
                for (QPushButton *b : w->findChildren<QPushButton *>())
                    if (b->text() == QStringLiteral("ESV-Ergebnisdatei speichern …"))
                        knoepfe << b;
        QStringList punkte;
        for (int i = 0; i < s->offenePunkte()->count(); ++i)
            punkte << s->offenePunkte()->item(i)->text();
        QString datei;
        const auto abfangen = druckoptionenAbfangen();
        druckoptionenAbfangen() = [&datei](QDialog &d) {
            if (auto *e = qobject_cast<EsvDialog *>(&d))
                datei = e->dateiname();
            return true;
        };
        const bool genauEiner = knoepfe.size() == 1;
        if (genauEiner)
            knoepfe.first()->click();
        warte();
        druckoptionenAbfangen() = abfangen;
        const QString soll = EsvDialog(f.veranstaltung(), 1, EsvDialog::Art::Ergebnis).dateiname();
        pruefe(genauEiner && !datei.isEmpty() && datei == soll && datei != EsvDialog(f.veranstaltung(), 0, EsvDialog::Art::Ergebnis).dateiname(),
               QStringLiteral("Kombiniertes Turnier: Abschlussliste nennt die ESV-Datei des Partners, der Knopf öffnet sie (%1; %2)").arg(datei, punkte.join(QStringLiteral(" | "))));
        f.schliesseTurnierfenster();
        am.turniere[1].ablauf.esvErstellt = true;
        f.setzeVeranstaltung(am);
        fenster = f.oeffneTurnierfenster(0);
        s = fenster->ablauf();
        s->setzeMeldung([](const QString &, const QString &) {});
        fenster->waehleReiter(0);
        warte();
        const bool vorDerAenderung = partner();
        s->zuschauer()->setValue(s->zuschauer()->value() + 1);
        warte();
        pruefe(vorDerAenderung && !partner() && !f.veranstaltung().turniere[0].ablauf.esvErstellt,
               QStringLiteral("Kombiniertes Turnier: Änderung im führenden Turnier verwirft auch die ESV-Datei des Partners"));
        f.schliesseTurnierfenster();
        f.setzeVeranstaltung(am);
        Turnier neu = am.turniere[0];
        neu.ablauf.esvErstellt = false; // am Arbeitsplatz korrigiert
        f.uebernehmeTurnier(neu, QStringLiteral("Prüfung"));
        const bool verworfen = !partner();
        f.uebernehmeTurnier(am.turniere[1], QStringLiteral("Prüfung")); // älterer Stand des Partners
        pruefe(verworfen && !partner(), QStringLiteral("Kombiniertes Turnier: Änderung vom Arbeitsplatz verwirft auch die ESV-Datei des Partners"));
        // Gegenprüfung: dasselbe aus „Nicht übertragene Eingaben“, wo der gesicherte Stand noch „abgegeben“ sagt.
        {
            Veranstaltung mitKennung = am;
            mitKennung.kennung = "kombiniert-pruefung";
            f.setzeVeranstaltung(mitKennung);
            const auto uebernimm = [&](const Turnier &t) {
                GesicherteEingabe e;
                e.veranstaltung = QString::fromStdString(f.veranstaltung().kennung);
                e.bereich = netz::turnierSperrbereich(t.id);
                e.stand = turnierNachJson(t);
                QString grund;
                const bool ok = f.uebernehmeGesicherteEingabe(e, &grund);
                pruefe(ok, QStringLiteral("Kombiniertes Turnier: gesicherte Eingabe übernommen %1").arg(grund));
            };
            const auto fuehrend = [&f] { return f.veranstaltung().turniere[0].ablauf.esvErstellt; };
            uebernimm(am.turniere[0]);
            const bool gleichBleibt = partner() && fuehrend();
            Turnier gesichert = am.turniere[0];
            for (auto &tanz : gesichert.runden.back().wertungen)
                std::swap(tanz.front(), tanz.back());
            uebernimm(gesichert);
            pruefe(gleichBleibt && !partner() && !fuehrend(),
                   QStringLiteral("Kombiniertes Turnier: geänderter Stand aus der Prüfliste verwirft die ESV-Dateien beider Turniere"));
        }
        // Gegenprüfung: Die Ausfallmeldung des Partners erledigt seinen Merker, nicht den des führenden Turniers.
        {
            Veranstaltung aus = am;
            aus.turniere[1].ablauf.zustand = Ablaufzustand::Ausgefallen;
            aus.turniere[1].ablauf.esvErstellt = aus.turniere[0].ablauf.esvErstellt = false;
            f.setzeVeranstaltung(aus);
            const auto alteWahl = exportErsatz().dateiwahl;
            const QTemporaryDir ziel;
            exportErsatz().dateiwahl = [&](const QString &) { return ziel.filePath(QStringLiteral("ausfall.json")); };
            druckoptionenAbfangen() = [](QDialog &d) {
                if (auto *e = qobject_cast<EsvDialog *>(&d)) {
                    e->setzeTrotzdem(true);
                    e->speichere();
                }
                return true;
            };
            f.oeffneEsvDatei(1, true);
            druckoptionenAbfangen() = abfangen;
            exportErsatz().dateiwahl = alteWahl;
            pruefe(partner() && !f.veranstaltung().turniere[0].ablauf.esvErstellt,
                   QStringLiteral("Kombiniertes Turnier: Ausfallmeldung des Partners gilt für den Partner"));
        }
        f.setzeVeranstaltung(ohneMerker);
    }
    // Partner: eigene Ablaufseite zeigt die Verknüpfung, „Weiter“ gesperrt.
    TurnierFenster *tp = f.oeffneTurnierfenster(1);
    AblaufSeite *p = tp->ablauf();
    p->setzeMeldung([](const QString &, const QString &) {});
    tp->waehleReiter(0);
    warte();
    pruefe(!p->weiter() && !p->kombiPartner()->isEnabled() && !p->kombiKnopf()->isVisible()
               && p->kombiText()->text().contains(QStringLiteral("kombiniert"), Qt::CaseInsensitive),
           QStringLiteral("Kombiniertes Turnier: Partnerturnier zeigt die Verknüpfung, Ablauf dort gesperrt: %1")
               .arg(p->kombiText()->text().left(160)));
    f.schliesseTurnierfenster();
    tf = f.oeffneTurnierfenster(0);
    a = tf->ablauf();
    a->setzeRueckfrage([](const QString &, const QString &) { return true; });
    a->setzeMeldung([](const QString &, const QString &) {});
    tf->waehleReiter(0);
    warte();
    a->kombiLoesenKnopf()->click();
    warte();
    pruefe(!f.veranstaltung().turniere[0].kombination.gesetzt() && f.veranstaltung().turniere[0].meldungen.size() == n0
               && f.veranstaltung().turniere[1].meldungen.size() == n1,
           QStringLiteral("Kombiniertes Turnier: „Kombination lösen“ gibt die Meldungen zurück"));
    f.schliesseTurnierfenster();
    f.setzeVeranstaltung(vorher);
}

// Errechnete Kombination (TSO F I 6.8.3.2): Dialog mit Vorschlag, Anlegen, Tabelle,
// Druck, Urkunden, Titel, Korrektur eines Turniers, Entfernen. Zahlen: Beschluss 95.
void errechneteKombinationTest(Hauptfenster &f)
{
    const Veranstaltung vorher = f.veranstaltung();
    const auto alterErsatz = druckoptionenAbfangen();
    const auto alteVorschau = vorschauAbfangen();
    Veranstaltung v = vorher;
    v.regelwerk.tso = "2027";
    v.errechneteKombinationen.clear();
    v.turniere.clear();
    v.startnummernModus = StartnummernModus::JeTurnier;
    const auto turnier = [&](int id, const char *art, int basis, const std::vector<std::size_t> &folge) {
        Turnier t;
        t.id = id;
        t.titel = std::string("DM Hgr. II S ") + art;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "DM";
        t.startgruppe = "Hauptgruppe II";
        t.startklasse = "S";
        t.turnierart = art;
        t.datum = "2027-05-15";
        t.taenze = {"Tanz"};
        t.wertungsrichterIds = {v.wertungsrichter[0].id, v.wertungsrichter[1].id, v.wertungsrichter[2].id};
        Runde er;
        er.art = Rundenart::Endrunde;
        er.wertungen.resize(1);
        for (std::size_t i = 0; i < folge.size(); ++i) {
            Meldung m;
            m.starterId = v.starter[folge[i]].id;
            m.startnummer = basis + static_cast<int>(i);
            m.anwesenheit = Anwesenheit::Anwesend;
            t.meldungen.push_back(m);
            er.startnummern.push_back(m.startnummer);
            er.wertungen[0].push_back(std::vector<int>(3, static_cast<int>(i) + 1));
        }
        t.runden.push_back(er);
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        v.turniere.push_back(t);
    };
    if (v.starter.size() < 9 || v.wertungsrichter.size() < 3) {
        pruefe(false, QStringLiteral("Errechnete Kombination: Beispieldaten mit neun Startern und drei Wertungsrichtern"));
        return;
    }
    turnier(901, "Standard", 101, {0, 1, 2, 3, 4, 5}); // A B C D E F
    turnier(902, "Latein", 201, {6, 7, 3, 4, 0, 8});   // G H D E A I
    f.setzeVeranstaltung(v);

    QList<Dokument> gezeigt;
    vorschauAbfangen() = [&](const QList<Dokument> &d) { gezeigt << d; };
    int geoeffnet = 0;
    const auto zelle = [](const KombinationsDialog &d, int z, int s) { return d.tabelle()->item(z, s) ? d.tabelle()->item(z, s)->text() : QString(); };
    const auto oeffne = [&] {
        QAction *aktion = nullptr; // im Menü „Turnier“; „Drucken“ hat die gleichnamige Liste
        for (QMenu *m : f.menuBar()->findChildren<QMenu *>())
            if (m->title().remove(u'&') == QStringLiteral("Turnier"))
                for (QAction *a : m->actions())
                    if (a->text().remove(u'&') == QStringLiteral("Errechnete Kombination …"))
                        aktion = a;
        if (aktion)
            aktion->trigger();
    };
    druckoptionenAbfangen() = [&](QDialog &dlg) {
        if (qobject_cast<UrkundenDialog *>(&dlg))
            return true;
        auto *d = qobject_cast<KombinationsDialog *>(&dlg);
        if (!d)
            return false;
        ++geoeffnet;
        const bool leer = d->liste()->count() == 0 && !d->drucken()->isEnabled();
        const bool vorgewaehlt = d->vorschlag()->count() == 1 && d->standard()->currentData().toInt() == 901
                                 && d->latein()->currentData().toInt() == 902 && d->anlegen()->isEnabled();
        d->anlegen()->click();
        pruefe(leer && vorgewaehlt && d->liste()->count() == 1 && f.veranstaltung().errechneteKombinationen.size() == 1
                   && !d->anlegen()->isEnabled(),
               QStringLiteral("Errechnete Kombination: Paarung vorgeschlagen und angelegt"));
        QString text;
        for (int z = 0; z < d->tabelle()->rowCount(); ++z) {
            for (int s : {0, 1, 3, 4, 5, 6, 7})
                text += zelle(*d, z, s) + u' ';
            text += u'|';
        }
        pruefe(text == QStringLiteral("1. 104 / 203 4. 2. 3. 1. 3 |2. 101 / 205 1. 1. 5. 3. 4 |3. 105 / 204 5. 3. 4. 2. 5 |"),
               QStringLiteral("Errechnete Kombination: Tabelle wie im Beispiel des Beschlusses 95: %1").arg(text));
        d->titel()->setText(QStringLiteral("DM Kombination Hgr. II S"));
        emit d->titel()->editingFinished();
        d->drucken()->click();
        d->siegerehrung()->click();
        d->urkunden()->click();
        pruefe(gezeigt.size() == 3 && gezeigt[0].turnier == QStringLiteral("DM Kombination Hgr. II S") && gezeigt[1].abschnitte.size() == 1
                   && gezeigt[1].abschnitte[0].zeilen.size() == 3 && gezeigt[2].freieSeiten.size() == 3
                   && d->liste()->item(0)->text() == QStringLiteral("DM Kombination Hgr. II S"),
               QStringLiteral("Errechnete Kombination: Liste, Siegerehrungsliste und drei Urkunden in der Vorschau, Titel geändert (%1)").arg(gezeigt.size()));
        return true;
    };
    oeffne();
    // Latein zur Korrektur wieder geöffnet: kein Ergebnis, nichts zu drucken.
    Veranstaltung w = f.veranstaltung();
    w.turniere[1].ablauf.zustand = Ablaufzustand::Laeuft;
    f.setzeVeranstaltung(w);
    druckoptionenAbfangen() = [&](QDialog &dlg) {
        auto *d = qobject_cast<KombinationsDialog *>(&dlg);
        if (!d)
            return false;
        ++geoeffnet;
        pruefe(d->tabelle()->rowCount() == 0 && !d->drucken()->isEnabled() && !d->urkunden()->isEnabled()
                   && d->stand()->text().contains(QStringLiteral("noch nicht abgeschlossen")),
               QStringLiteral("Errechnete Kombination: ohne Ergebnis, solange ein Turnier offen ist: %1").arg(d->stand()->text().left(160)));
        d->entferne();
        pruefe(f.veranstaltung().errechneteKombinationen.empty() && d->liste()->count() == 0 && f.veranstaltung().turniere.size() == 2,
               QStringLiteral("Errechnete Kombination: entfernt, beide Turniere bleiben"));
        return true;
    };
    oeffne();
    pruefe(geoeffnet == 2, QStringLiteral("Errechnete Kombination: Dialog über das Menü „Turnier“ geöffnet"));
    druckoptionenAbfangen() = alterErsatz;
    vorschauAbfangen() = alteVorschau;
    f.setzeVeranstaltung(vorher);
}

// Zentrale Listen: Paar in zwei Turnieren, Startnummern in beiden Modi,
// Wertungsrichter ankreuzen und Zuteilung kopieren, Speichern/Laden v2.
void stammdatenTest(Hauptfenster &f, const Veranstaltung &demo, const QString &verzeichnis, const QString &bildPfad)
{
    f.setzeVeranstaltung(demo);
    const Veranstaltung &v = f.veranstaltung();
    const Turnier &a = v.turniere.at(0);
    const Turnier &b = v.turniere.at(1);

    // Paar in zwei Turnieren: ein Eintrag, zwei Meldungen, dieselbe Nummer.
    const Meldung *ma = meldungVon(a, 1);
    const Meldung *mb = meldungVon(b, 1);
    pruefe(v.starter.size() == 12 && ma && mb && ma->startnummer == 11 && mb->startnummer == 11
               && meldungVon(a, 2) && meldungVon(b, 2),
           QStringLiteral("Demo: Paare Nr. 11 und 12 starten in beiden Turnieren mit derselben Nummer"));
    StarterSeite *ss = f.starterSeite();
    f.zeigeSeite(Seitenart::Starter);
    warte();
    ss->waehleStarter(1);
    int angekreuzt = 0;
    for (int i = 0; i < ss->teilnahme()->count(); ++i)
        angekreuzt += ss->teilnahme()->item(i)->checkState() == Qt::Checked ? 1 : 0;
    pruefe(ss->liste()->rowCount() == 12 && ss->teilnahme()->count() == 2 && angekreuzt == 2,
           QStringLiteral("Starterliste: 12 Starter, Nr. 11 in beiden Turnieren angekreuzt"));
    ss->suche()->setText(QStringLiteral("Wolff"));
    int sichtbar = 0;
    for (int z = 0; z < ss->liste()->rowCount(); ++z)
        sichtbar += ss->liste()->isRowHidden(z) ? 0 : 1;
    pruefe(sichtbar == 1, QStringLiteral("Suche „Wolff“ findet genau einen Starter"));
    ss->suche()->clear();

    // Einheitlich: neuer Starter, in Turnier 2 angekreuzt → nächste freie Nummer der
    // Veranstaltung (23); in Turnier 1 angekreuzt → dieselbe Nummer.
    const int neu = ss->neuerStarter();
    ss->teilnahme()->item(1)->setCheckState(Qt::Checked);
    ss->teilnahme()->item(0)->setCheckState(Qt::Checked);
    const Meldung *n1 = meldungVon(v.turniere[0], neu);
    const Meldung *n2 = meldungVon(v.turniere[1], neu);
    pruefe(n1 && n2 && n2->startnummer == 23 && n1->startnummer == 23 && findeStarter(v, neu)->globaleNummer == 23,
           QStringLiteral("Startnummern einheitlich: neuer Starter bekommt in beiden Turnieren Nr. 23"));
    ss->teilnahme()->item(0)->setCheckState(Qt::Unchecked);
    pruefe(!meldungVon(v.turniere[0], neu) && meldungVon(v.turniere[1], neu),
           QStringLiteral("Teilnahme zurückgenommen: nur noch in Turnier 2 gemeldet"));

    // Vorhandenen Starter über die Startliste melden; neuen Starter dort anlegen.
    f.zeigeSeite(Seitenart::Startliste, 1);
    warte();
    StartlisteSeite *sl = f.startlisteSeite();
    const int vorher = static_cast<int>(v.turniere[1].meldungen.size());
    sl->meldeStarter(3); // Nr. 13 aus Turnier 1
    pruefe(meldungVon(v.turniere[1], 3) && meldungVon(v.turniere[1], 3)->startnummer == 13
               && sl->tabelle()->rowCount() == vorher + 1,
           QStringLiteral("Startliste: vorhandenen Starter gewählt, Nummer 13 übernommen"));
    const int z = sl->neuerStarter();
    pruefe(z == vorher + 1 && v.starter.size() == 14 && v.turniere[1].meldungen.back().startnummer == 24,
           QStringLiteral("Startliste: neuer Starter landet in der zentralen Liste (Nr. 24)"));

    // Je Turnier: Nummern zählen im Turnier weiter.
    Veranstaltung jeTurnier = v;
    jeTurnier.startnummernModus = StartnummernModus::JeTurnier;
    f.setzeVeranstaltung(jeTurnier);
    f.zeigeSeite(Seitenart::Startliste, 0);
    warte();
    f.startlisteSeite()->neuerStarter();
    const Turnier &ja = f.veranstaltung().turniere[0];
    pruefe(ja.meldungen.back().startnummer == 20 && f.veranstaltung().starter.back().globaleNummer == 0,
           QStringLiteral("Startnummern je Turnier: neuer Starter in Turnier 1 bekommt Nr. 20 (19 + 1)"));
    f.zeigeSeite(Seitenart::Startliste, 1);
    warte();
    f.startlisteSeite()->meldeStarter(f.veranstaltung().starter.back().id);
    pruefe(f.veranstaltung().turniere[1].meldungen.back().startnummer == 25,
           QStringLiteral("Startnummern je Turnier: derselbe Starter in Turnier 2 bekommt dort Nr. 25"));

    // Modus umschalten über die Veranstaltungsseite: je Turnier und zurück.
    f.setzeVeranstaltung(demo);
    f.zeigeSeite(Seitenart::Veranstaltung);
    warte();
    f.veranstaltungSeite()->modusGewaehlt(static_cast<int>(StartnummernModus::JeTurnier));
    const bool je = f.veranstaltung().startnummernModus == StartnummernModus::JeTurnier;
    Veranstaltung ohneGlobal = f.veranstaltung();
    for (Starter &s : ohneGlobal.starter)
        s.globaleNummer = 0;
    f.setzeVeranstaltung(ohneGlobal);
    f.zeigeSeite(Seitenart::Veranstaltung);
    warte();
    f.veranstaltungSeite()->modusGewaehlt(static_cast<int>(StartnummernModus::Einheitlich));
    pruefe(je && f.veranstaltung().startnummernModus == StartnummernModus::Einheitlich
               && findeStarter(f.veranstaltung(), 1)->globaleNummer == 11
               && findeStarter(f.veranstaltung(), 12)->globaleNummer == 22,
           QStringLiteral("Startnummern-Modus: je Turnier und zurück zu einheitlich übernimmt die Nummern"));

    // Startnummern vergeben: möglichst dreistellig, die Zählung beginnt bei 100.
    {
        Veranstaltung w = demo;
        for (Turnier &t : w.turniere) {
            t.runden.clear();
            for (Meldung &m : t.meldungen)
                m.anwesenheit = Anwesenheit::Offen;
        }
        f.setzeVeranstaltung(w);
        f.zeigeSeite(Seitenart::Veranstaltung);
        warte();
        QCheckBox *wahl = f.veranstaltungSeite()->dreistelligWahl();
        const bool aus = !wahl->isHidden() && !wahl->isChecked();
        wahl->setChecked(true);
        StartnummernvergabeDialog d(f.veranstaltung(), QString());
        pruefe(aus && f.veranstaltung().startnummernDreistellig && d.vorschau()->text().contains(QStringLiteral("(Nr. 100–")),
               QStringLiteral("Startnummern vergeben: möglichst dreistellig, Vorschau beginnt bei 100"));
    }

    // Startnummern vergeben: dreistellige zuerst für das WDSF-Turnier, Rest ab 1000.
    {
        Veranstaltung w = demo;
        w.turniere[1].turnierform = "WDSF Open";
        for (Turnier &t : w.turniere) {
            t.runden.clear();
            for (Meldung &m : t.meldungen)
                m.anwesenheit = Anwesenheit::Offen;
        }
        f.setzeVeranstaltung(w);
        f.zeigeSeite(Seitenart::Veranstaltung);
        warte();
        VeranstaltungSeite *vs = f.veranstaltungSeite();
        const bool ohneNot = !vs->wdsfZuerstWahl()->isHidden() && !vs->wdsfZuerstWahl()->isChecked() && !vs->uebrigeAbFeld()->isEnabled();
        vs->wdsfZuerstWahl()->setChecked(true);
        const bool eingestellt = f.veranstaltung().startnummernWdsfZuerst && vs->uebrigeAbFeld()->isEnabled();
        const QDir ordner = QFileInfo(bildPfad).dir();
        if (!bildPfad.isEmpty())
            f.grab().save(ordner.filePath(QStringLiteral("oberflaeche-veranstaltung-startnummern.png")));
        StartnummernvergabeDialog d(f.veranstaltung(), QString());
        const bool vorschau = eingestellt && d.vorschau()->text().contains(QStringLiteral("mit WDSF-Turnier (Nr. 10–"))
                              && d.vorschau()->text().contains(QStringLiteral("(Nr. 1000")) && !d.vergebenKnopf()->isDefault();
        f.zeigeSeite(Seitenart::Starter);
        warte();
        const bool ok = f.starterSeite()->vergebeNummern();
        warte();
        if (!bildPfad.isEmpty()) {
            d.grab().save(ordner.filePath(QStringLiteral("oberflaeche-startnummern-vergeben.png")));
            f.grab().save(ordner.filePath(QStringLiteral("oberflaeche-starter-startnummern.png")));
        }
        const Veranstaltung &n = f.veranstaltung();
        pruefe(ohneNot && vorschau && ok && n.startnummernWdsfZuerst
                   && std::all_of(n.turniere[1].meldungen.begin(), n.turniere[1].meldungen.end(),
                                  [](const Meldung &m) { return m.startnummer >= 10 && m.startnummer <= 999; })
                   && std::any_of(n.turniere[0].meldungen.begin(), n.turniere[0].meldungen.end(),
                                  [](const Meldung &m) { return m.startnummer >= 1000; }),
               QStringLiteral("Startnummern vergeben: WDSF-Turnier dreistellig, übrige ab 1000, Vorschau nennt beides"));
        pruefe(!f.starterSeite()->nummernHinweisText()->isHidden()
                   && f.starterSeite()->nummernHinweisText()->text().contains(QStringLiteral("Startnummern vergeben")),
               QStringLiteral("Startnummern vergeben: Starterseite meldet das Ergebnis"));
        // Vierstellige Nummer in der Startliste: Der Hinweis oben kommt sofort und verschwindet nach der Korrektur.
        {
            StarterSeite *st = f.starterSeite();
            st->startliste()->zeige(1);
            QTableWidget *tab = st->startliste()->tabelle();
            const QString vorher = tab->item(0, 0)->text();
            tab->item(0, 0)->setText(QStringLiteral("1500"));
            const bool kommt = st->nummernHinweisText()->text().contains(QStringLiteral("1500"));
            tab->item(0, 0)->setText(vorher);
            const bool geht = !st->nummernHinweisText()->text().contains(QStringLiteral("1500"));
            pruefe(kommt && geht, QStringLiteral("Startnummern: Hinweis der Starterseite folgt der Änderung in der Startliste"));
        }
        // Mehrere Starter mit vierstelliger Nummer im WDSF-Turnier werden gemeinsam umgestellt.
        {
            Veranstaltung x = f.veranstaltung();
            std::vector<int> neu;
            for (const Meldung &m : x.turniere[0].meldungen)
                if (m.startnummer >= 1000 && neu.size() < 3)
                    neu.push_back(m.starterId);
            for (int id : neu)
                melde(x, x.turniere[1], id);
            QStringList zeilen;
            const int n = stelleWdsfNummernUm(x, x.turniere[1], neu, &zeilen);
            pruefe(n == 3 && zeilen.size() == 3 && zeilen.front().startsWith(QStringLiteral("1000 → "))
                       && nummernHinweise(x).isEmpty(),
                   QStringLiteral("Startnummern: drei Nachgemeldete auf freie WDSF-Nummern umgestellt (%1)").arg(zeilen.join(QStringLiteral("; "))));
        }
        f.zeigeSeite(Seitenart::Veranstaltung);
        f.veranstaltungSeite()->modusGewaehlt(static_cast<int>(StartnummernModus::JeTag));
        pruefe(f.veranstaltung().startnummernModus == StartnummernModus::JeTag, QStringLiteral("Startnummern-Modus je Turniertag gewählt"));
    }

    // Wertungsrichter: ankreuzen und Zuteilung kopieren.
    f.setzeVeranstaltung(demo);
    f.zeigeSeite(Seitenart::Turnier, 1);
    warte();
    TurnierSeite *ts = f.turnierSeite();
    ts->reiter()->setCurrentIndex(1);
    QTableWidget *wrTab = ts->wertungsrichterTabelle();
    pruefe(wrTab->rowCount() == 7, QStringLiteral("Turnier 2: alle 7 Wertungsrichter der Veranstaltung zur Auswahl"));
    wrTab->item(1, 0)->setCheckState(Qt::Checked); // B dazu
    pruefe(f.veranstaltung().turniere[1].wertungsrichterIds == (std::vector<int>{1, 2, 6, 7}),
           QStringLiteral("Wertungsrichter B angekreuzt: Zuteilung A, B, F, G"));
    f.zeigeSeite(Seitenart::Turnier, 0);
    warte();
    ts->kopiereZuteilung({1});
    pruefe(f.veranstaltung().turniere[1].wertungsrichterIds == f.veranstaltung().turniere[0].wertungsrichterIds,
           QStringLiteral("Zuteilung von Turnier 1 in Turnier 2 kopiert"));

    // Klasse E: ein Tanz (TSO F I 3.2). Neues Turnier anlegen, Klasse und Turnierart wählen.
    if (const Regelwerk *r = findeRegelwerk(Verband::DTV, "2027")) {
        Veranstaltung ve;
        ve.datumVon = "2027-03-01";
        ve.turniere.push_back(vorlageTurnier(ve, r));
        Kontext k;
        k.v = &ve;
        k.regelwerk = r;
        k.geaendert = [] {};
        TurnierSeite seite(k);
        seite.zeige(0);
        auto waehle = [&seite](const char *eintrag) { // Auswahlliste, die den Eintrag führt
            for (QComboBox *b : seite.findChildren<QComboBox *>())
                if (const int i = b->findData(QLatin1String(eintrag)); i >= 0) {
                    b->setCurrentIndex(i);
                    emit b->activated(i);
                    return true;
                }
            return false;
        };
        auto tanzliste = [&seite]() -> QListWidget * {
            for (QListWidget *l : seite.findChildren<QListWidget *>())
                if (l->count() && !l->item(0)->data(Qt::UserRole).toString().isEmpty() && l->maximumWidth() == 360)
                    return l;
            return nullptr;
        };
        const Turnier &t = ve.turniere[0];
        bool ok = waehle("E") && t.startklasse == "E" && t.taenze.empty() && tanzliste() && tanzliste()->count() == 5;
        ok = ok && waehle("Latein") && t.taenze.empty();
        if (ok)
            tanzliste()->item(2)->setCheckState(Qt::Checked);
        ok = ok && t.taenze == std::vector<std::string>{"Rumba"} && waehle("Latein") && t.taenze.size() == 1;
        ok = ok && waehle("D") && t.taenze == std::vector<std::string>{"Samba", "Cha-Cha-Cha", "Rumba", "Jive"};
        ok = ok && waehle("C") && t.taenze.size() == 5 && waehle("D") && t.taenze.size() == 4;
        pruefe(ok, QStringLiteral("Klasse E: kein Tanz vorbelegt, einer gewählt und behalten, zurück in Klasse D mit deren Tänzen, Wechsel zwischen D und C zieht mit"));

        // Prüfrunde 2026-12-31, BC-01 und BC-02: Tänze eines gewerteten und Angaben eines abgeschlossenen Turniers sind fest.
        Turnier &g = ve.turniere[0];
        for (int nr = 1; nr <= 2; ++nr) {
            Meldung m;
            m.starterId = m.startnummer = nr;
            g.meldungen.push_back(m);
        }
        g.wertungsrichterIds = {1, 2, 3};
        Runde r1;
        r1.startnummern = {1, 2};
        g.runden = {r1};
        normalisiere(g);
        for (auto &tanz : g.runden[0].wertungen)
            for (auto &z : tanz)
                std::fill(z.begin(), z.end(), 1);
        const auto wertungen = g.runden[0].wertungen;
        const auto taenze = g.taenze;
        seite.zeige(0);
        const auto sperre = [&seite] { // sichtbarer Grund auf der Seite
            for (const QLabel *l : seite.findChildren<QLabel *>(QStringLiteral("warnung")))
                if (!l->isHidden() && (l->text().contains(QStringLiteral("Wertungen erfasst")) || l->text().contains(QStringLiteral("abgeschlossen"))))
                    return l->text();
            return QString();
        };
        bool fest = taenze.size() == 4 && sperre().isEmpty() && tanzliste();
        if (fest)
            tanzliste()->item(0)->setCheckState(Qt::Unchecked);
        fest = fest && g.taenze == taenze && g.runden[0].wertungen == wertungen && tanzliste()->item(0)->checkState() == Qt::Checked
               && sperre().contains(QStringLiteral("Wertungen erfasst"));
        fest = fest && waehle("C") && g.taenze == taenze && g.runden[0].wertungen == wertungen; // die Klasse zieht keine Tänze mit
        pruefe(fest, QStringLiteral("Turnierseite: Tänze eines gewerteten Turniers bleiben stehen, mit Grund (%1)").arg(sperre()));
        const std::string klasse = g.startklasse;
        g.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        seite.zeige(0);
        bool zu = !tanzliste()->isEnabled() && sperre().contains(QStringLiteral("abgeschlossen"));
        waehle("D");
        zu = zu && g.startklasse == klasse && g.taenze == taenze;
        pruefe(zu, QStringLiteral("Turnierseite: abgeschlossenes Turnier lässt sich dort nicht ändern (%1)").arg(sperre()));
    }

    // Speichern/Laden im Format 2 mit allen Listen.
    const QString pfad = QDir(verzeichnis).filePath(QStringLiteral("stammdaten.json"));
    Veranstaltung geladen;
    QString fehler;
    const bool rund = speichere(f.veranstaltung(), pfad, &fehler) && lade(pfad, geladen, &fehler);
    pruefe(rund && nachJson(geladen) == nachJson(f.veranstaltung()) && nachJson(geladen)["format"].toInt() == kFormatVersion
               && geladen.starter.size() == 12 && geladen.wertungsrichter.size() == 7
               && geladen.funktionaere.size() == 3 && geladen.flaechen.size() == 1
               && geladen.turniere[1].meldungen.size() == 5 && geladen.turniere[0].rollen.turnierleiterId == 1,
           QStringLiteral("Speichern/Laden Format 2: Starter, Wertungsrichter, Offizielle, Flächen, Meldungen, "
                          "Rollen %1")
               .arg(fehler));
    f.setzeVeranstaltung(demo);
}


void warteMs(int ms)
{
    QEventLoop schleife;
    QTimer::singleShot(ms, &schleife, &QEventLoop::quit);
    schleife.exec();
}

// Großveranstaltung für Navigation und Übersichten: die zwei Demo-Turniere und
// 85 erzeugte (zusammen 87), drei Flächen, zwei WR-Panels.
Veranstaltung grossVeranstaltung()
{
    Veranstaltung v = demoVeranstaltung();
    v.titel = "Großes Turnierwochenende Musterstadt";
    v.datumBis = "2026-12-20";
    v.flaechen.push_back({2, "B", "Parkett", 16, 12, "Große Halle"});
    v.flaechen.push_back({3, "C", "Kunststoff", 14, 10, "Kleine Halle"});
    v.panels.push_back({1, "Panel Samstag", {1, 2, 3, 4, 5}});
    v.panels.push_back({2, "Panel Sonntag", {3, 4, 5, 6, 7}});
    const char *const gruppen[] = {"Kin.", "Jun. I", "Jun. II", "Jug.", "Hgr.", "Hgr. II", "Sen. I", "Sen. II", "Sen. III"};
    const char *const klassen[] = {"D", "C", "B", "A", "S"};
    const char *const arten[] = {"Standard", "Latein"};
    const Turnier vorlage = v.turniere[1];
    for (int i = 0; static_cast<int>(v.turniere.size()) < 87; ++i) {
        Turnier t = vorlage;
        t.id = static_cast<int>(v.turniere.size()) + 1;
        t.titel.clear();
        t.meldungen.clear();
        t.startgruppe = gruppen[i % 9];
        t.startklasse = klassen[(i / 9) % 5];
        t.turnierart = arten[(i / 45) % 2];
        const int tag = i < 43 ? 0 : 1;
        const int platz = i % 43;
        t.datum = tag == 0 ? "2026-12-19" : "2026-12-20";
        const int minuten = 9 * 60 + (platz / 3) * 40;
        t.uhrzeit = QStringLiteral("%1:%2").arg(minuten / 60, 2, 10, QLatin1Char('0')).arg(minuten % 60, 2, 10, QLatin1Char('0')).toStdString();
        t.flaecheId = 1 + platz % 3;
        t.kuerzel = QStringLiteral("T%1").arg(t.id, 2, 10, QLatin1Char('0')).toStdString();
        t.turnierNummer = std::to_string(52000 + t.id);
        v.turniere.push_back(t);
    }
    return v;
}

// Starterseite: Auswahl nach Art (Paare, Einzel, Formationen) und Disziplin.
void starterauswahlTest()
{
    Veranstaltung v;
    const auto starter = [&](StarterArt art, const char *name) {
        Starter s;
        s.id = static_cast<int>(v.starter.size()) + 1;
        s.art = art;
        (art == StarterArt::Team ? s.teamname : s.partner.nachname) = name;
        v.starter.push_back(s);
        return s.id;
    };
    const auto turnier = [&](const char *wettbewerb, const char *art, const std::vector<int> &gemeldet) {
        Turnier t;
        t.id = static_cast<int>(v.turniere.size()) + 1;
        t.wettbewerbsart = wettbewerb;
        t.turnierart = art;
        for (const int id : gemeldet) {
            Meldung m;
            m.starterId = id;
            m.startnummer = id;
            t.meldungen.push_back(m);
        }
        v.turniere.push_back(t);
    };
    const int p1 = starter(StarterArt::Paar, "Adler"), p2 = starter(StarterArt::Paar, "Berg");
    const int solo = starter(StarterArt::Einzel, "Clausen"), team = starter(StarterArt::Team, "Formation Nord");
    turnier("Formation", "Latein", {team});
    turnier("Einzel", "Latein", {p1, p2});
    turnier("Einzel", "Standard", {p1});
    Kontext k;
    k.v = &v;
    k.geaendert = [] {};
    StarterSeite s(k);
    s.zeige(-1);
    const auto sichtbar = [&] {
        std::vector<int> ids;
        for (int z = 0; z < s.liste()->rowCount(); ++z)
            if (!s.liste()->isRowHidden(z))
                ids.push_back(s.liste()->item(z, 0)->data(Qt::UserRole).toInt());
        return ids;
    };
    const auto disziplin = [&](const QString &anfang) {
        for (int i = 0; i < s.disziplinWahl()->count(); ++i)
            if (s.disziplinWahl()->itemText(i).startsWith(anfang)) {
                s.disziplinWahl()->setCurrentIndex(i);
                emit s.disziplinWahl()->activated(i);
                return true;
            }
        return false;
    };
    using Ids = std::vector<int>;
    QStringList texte;
    for (int i = 0; i < s.disziplinWahl()->count(); ++i)
        texte << s.disziplinWahl()->itemText(i);
    pruefe(sichtbar().size() == 4 && s.gewaehlterStarter() == p1
               && s.artKnopf(0)->text() == QStringLiteral("Paare (2)") && s.artKnopf(2)->text().endsWith(QStringLiteral("(1)"))
               && texte
                      == QStringList({QStringLiteral("Alle Disziplinen"), QStringLiteral("Latein (2)"), QStringLiteral("Standard (1)"),
                                      QStringLiteral("Formation Latein (1)"), QStringLiteral("Ohne Meldung (1)")}),
           QStringLiteral("Starterauswahl: Arten und Disziplinen mit Anzahl (%1)").arg(texte.join(QStringLiteral(", "))));
    s.artKnopf(2)->click();
    const bool formationen = sichtbar() == Ids{team} && s.gewaehlterStarter() == team;
    s.artKnopf(1)->click();
    const bool einzel = sichtbar() == Ids{solo} && s.gewaehlterStarter() == solo;
    s.artKnopf(0)->click();
    pruefe(formationen && einzel && sichtbar() == Ids({p1, p2}),
           QStringLiteral("Starterauswahl: Formationen, Einzel und Paare getrennt, rechts der erste sichtbare Starter"));
    const bool standard = disziplin(QStringLiteral("Standard")) && sichtbar() == Ids{p1}
                          && s.artKnopf(-1)->text() == QStringLiteral("Alle (1)");
    const bool leer = disziplin(QStringLiteral("Formation")) && sichtbar().empty() && s.gewaehlterStarter() == 0;
    s.artKnopf(-1)->click();
    const bool formation = sichtbar() == Ids{team};
    const bool ohne = disziplin(QStringLiteral("Ohne")) && sichtbar() == Ids{solo};
    pruefe(standard && leer && formation && ohne,
           QStringLiteral("Starterauswahl: Disziplin und Art zusammen, ohne Treffer kein Starter gewählt"));
    s.zeige(-1); // Abgleich im Netz: Auswahl bleibt
    const bool bleibt = sichtbar() == Ids{solo};
    s.waehleStarter(p2);
    const bool aufgehoben = sichtbar().size() == 4 && s.gewaehlterStarter() == p2;
    s.artKnopf(2)->click();
    const int neu = s.neuerStarter();
    const Starter *n = findeStarter(v, neu);
    pruefe(bleibt && aufgehoben && n && n->art == StarterArt::Team && sichtbar() == Ids({team, neu}),
           QStringLiteral("Starterauswahl: bleibt beim Abgleich, neuer Starter unter „Formationen“ ist eine Formation"));

    // Rechts nur die Felder der Art: Person, Partnerin, Equality, Teamname, Musikthema, Trainer/in.
    const auto felder = [&] {
        QString da;
        for (const QWidget *w : std::initializer_list<const QWidget *>{s.nachname(), s.nachnamePartnerin(), s.equality(), s.teamname(),
                                                                       s.musikthema(), s.trainer()})
            da += w->isHidden() ? u'-' : u'x';
        return da;
    };
    s.waehleStarter(p1);
    const QString paar = felder();
    s.waehleStarter(solo);
    const QString person = felder();
    s.waehleStarter(team);
    const QString formationsfelder = felder();
    s.kurzname()->setText(QStringLiteral(" Nord  A "));
    emit s.kurzname()->textEdited(s.kurzname()->text());
    s.waehleStarter(p1);
    const bool ohneKurznamen = s.kurzname()->text().isEmpty();
    s.waehleStarter(team);
    pruefe(ohneKurznamen && findeStarter(v, team)->kurzname == "Nord A" && s.kurzname()->text() == QStringLiteral("Nord A"),
           QStringLiteral("Starterangaben: eigener Kurzname gehört zum Starter"));
    s.artWahl()->setCurrentIndex(static_cast<int>(StarterArt::Paar)); // Art umstellen zieht die Felder nach
    emit s.artWahl()->activated(static_cast<int>(StarterArt::Paar));
    const QString umgestellt = felder();
    pruefe(paar == QStringLiteral("xxx---") && person == QStringLiteral("x-----") && formationsfelder == QStringLiteral("---xxx")
               && umgestellt == paar && findeStarter(v, team)->teamname == "Formation Nord",
           QStringLiteral("Starterangaben: nur die Felder der Art (Paar %1, Einzel %2, Team %3)").arg(paar, person, formationsfelder));
}

// Veranstaltungsordner (in einem temporären Ordner): neu anlegen, Liste,
// automatisch speichern über die Seiten, Turniere duplizieren/umsortieren,
// Flächen, Panels, Wechsel und Wiederöffnen, Duplizieren der Veranstaltung,
// Speicherfehler.
void ordnerTest(Hauptfenster &f, const std::function<void(const QString &)> &fotoVon, const QString &dialogbild)
{
    auto anzahlTurniereInNavigation = [](QTreeWidget *nav) {
        int n = 0;
        for (int i = 0; i < nav->topLevelItemCount(); ++i)
            n += nav->topLevelItem(i)->childCount();
        return n;
    };
    auto findeTurnierInNavigation = [](QTreeWidget *nav, const QString &text) -> QTreeWidgetItem * {
        for (int i = 0; i < nav->topLevelItemCount(); ++i)
            for (int j = 0; j < nav->topLevelItem(i)->childCount(); ++j)
                if (nav->topLevelItem(i)->child(j)->text(0) == text)
                    return nav->topLevelItem(i)->child(j);
        return nullptr;
    };
    QTemporaryDir tmp;
    const QString ordner = QDir(tmp.path()).filePath(QStringLiteral("Veranstaltungen")); // noch nicht vorhanden
    f.setzeVeranstaltungsordner(ordner, false);
    f.schliesseDatei(); // Demo-Stand ohne Datei verwerfen, sonst fragt der Wechsel nach
    pruefe(f.zeigeAuswahl() && f.zeigtAuswahl() && f.auswahlSeite()->eintraege().isEmpty(),
           QStringLiteral("Auswahl: leerer Veranstaltungsordner, Auswahl wird gezeigt"));
    AuswahlSeite *a = f.auswahlSeite();
    {
        // Prüfrunde 2026-12-31, VA-5: Ein nicht nutzbarer Ordner sieht nicht aus wie ein leerer.
        const QString leer = a->leertext()->text(), datei = QDir(tmp.path()).filePath(QStringLiteral("belegt"));
        QFile d(datei);
        const bool da = d.open(QIODevice::WriteOnly);
        a->setzeOrdner(datei + QStringLiteral("/Veranstaltungen"), false);
        const QString gesperrt = a->leertext()->text();
        a->setzeOrdner(ordner, false);
        pruefe(da && leer.contains(QStringLiteral("noch keine Veranstaltungen")) && !gesperrt.contains(QStringLiteral("noch keine Veranstaltungen"))
                   && gesperrt.contains(QStringLiteral("„Ordner ändern …“")) && gesperrt.contains(QStringLiteral("ist eine Datei")),
               QStringLiteral("Auswahl: nicht nutzbarer Veranstaltungsordner nennt Grund und Ausweg: %1").arg(gesperrt));
    }
    {
        const QComboBox *k = a->feldSprache();
        pruefe(k->count() == 2 && k->currentText() == QStringLiteral("Deutsch") && k->itemText(1) == QStringLiteral("English")
                   && !k->itemIcon(0).isNull() && !k->itemIcon(1).isNull(),
               QStringLiteral("Auswahl: Sprachfeld mit Flagge, Deutsch und English"));
    }
    QString fehler;
    const QString pfad = a->neueVeranstaltung(QStringLiteral("Frühjahrspokal 2027"), QStringLiteral("2027-03-20"),
                                              QStringLiteral("Musterstadt"), &fehler);
    {
        Veranstaltungseintrag e;
        e.titel = QStringLiteral("Samstag");
        e.datumVon = QStringLiteral("2027-05-08");
        e.datumBis = QStringLiteral("2027-05-09");
        const auto tag = [](int n) { return QDate(2027, 5, n); };
        pruefe(ordner::anNachbartagen({e}, tag(10), {}).size() == 1 && ordner::anNachbartagen({e}, tag(6), tag(7)).size() == 1
                   && ordner::anNachbartagen({e}, tag(11), {}).isEmpty() && ordner::anNachbartagen({e}, tag(9), {}).isEmpty(),
               QStringLiteral("Auswahl: andere Veranstaltung am Vor- oder Folgetag wird erkannt"));
    }
    const QString zweite = a->neueVeranstaltung(QStringLiteral("Herbstball"), QStringLiteral("2026-10-03"),
                                                QStringLiteral("Probedorf"), &fehler);
    const auto &e = a->eintraege();
    pruefe(!pfad.isEmpty() && QFileInfo::exists(pfad) && ordner::imEigenenOrdner(pfad)
               && ordner::ordnerVon(pfad) == QDir(ordner).absolutePath()
               && e.size() == 2 && e[0].pfad == pfad && e[0].titel == QStringLiteral("Frühjahrspokal 2027")
               && e[0].ort == QStringLiteral("Musterstadt") && e[0].turniere == 0 && e[1].pfad == zweite
               && a->tabelle()->rowCount() == 2,
           QStringLiteral("Neue Veranstaltung angelegt (%1), erscheint in der Liste, neueste zuerst %2")
               .arg(QFileInfo(pfad).fileName(), fehler));

    // Beschädigte Datei mit Sicherung: Die Liste bietet das Wiederherstellen an und führt es aus.
    {
        const QString probe = a->neueVeranstaltung(QStringLiteral("Beschädigt"), QStringLiteral("2026-01-10"), {}, &fehler);
        Veranstaltung v;
        const bool gesichert = lade(probe, v) && legeSicherungAn(v, probe, Sicherungsanlass::VonHand, {}, QDateTime::currentDateTime()).ok;
        const bool versteckt = !a->knopfWiederherstellen()->isVisibleTo(a);
        QFile d(probe);
        const bool gekuerzt = d.resize(200);
        a->aktualisiere();
        a->markiere(probe);
        const bool angeboten = a->knopfWiederherstellen()->isVisibleTo(a) && !a->knopfOeffnen()->isEnabled();
        // Über den Knopf: Die Rückfrage nennt den Stand der Sicherung, „Abbrechen“ lässt alles, wie es ist.
        const auto klicke = [a](QMessageBox::StandardButton antwort) {
            QString text;
            QTimer::singleShot(0, a, [&text, antwort] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    text = box->text();
                    box->done(antwort);
                }
            });
            a->knopfWiederherstellen()->click();
            return text;
        };
        const QString frage = klicke(QMessageBox::Cancel);
        const bool gefragt = frage.contains(QStringLiteral("„Beschädigt“ vom")) && frage.contains(QStringLiteral("Was danach eingegeben wurde, fehlt darin."))
                             && QFileInfo(probe).size() == 200;
        const bool ok = klicke(QMessageBox::Yes) == frage && gefragt
                        && QDir(sicherungsordner(probe)).entryList({QStringLiteral("*-beschaedigt.bin")}, QDir::Files).size() == 1;
        Veranstaltung w;
        pruefe(gesichert && versteckt && gekuerzt && angeboten && ok && lade(probe, w) && w.kennung == v.kennung && a->knopfOeffnen()->isEnabled()
                   && !a->knopfWiederherstellen()->isVisibleTo(a),
               QStringLiteral("Auswahl: beschädigte Datei lässt sich aus der letzten Sicherung wiederherstellen (%1/%2/%3/%4) %5")
                   .arg(gesichert).arg(versteckt).arg(angeboten).arg(ok).arg(fehler));
        QDir(QFileInfo(probe).absolutePath()).removeRecursively();
        a->aktualisiere();
    }

    // Regelwerksfassung (ADR 2026-12-19): Datum bestimmt die Vorgabe beim Anlegen.
    {
        Veranstaltung a27, a26;
        pruefe(lade(pfad, a27) && lade(zweite, a26) && a27.regelwerk.tso == "2027" && a26.regelwerk.tso == "2026"
                   && a26.regelwerk.wdsf == "2026" && a27.regelwerk.wdsf == "2027",
               QStringLiteral("Regelwerk: Anlegen mit Datum 2027 → TSO/WDSF 2027, mit Datum 2026 → TSO/WDSF 2026"));
        // Datum über die Fassungsgrenze: Rückfrage; abgelehnt bleibt die Fassung, bestätigt wechselt sie.
        // Gefragt wird nur je Verband mit Turnieren (Schritt 8): der Herbstball
        // bekommt ein DTV-Turnier, kein WDSF-Turnier – WDSF folgt still dem Datum.
        {
            Turnier dtv;
            dtv.id = 1;
            dtv.datum = "2026-10-03";
            a26.turniere.push_back(dtv);
            pruefe(speichere(a26, zweite, &fehler), QStringLiteral("Herbstball mit DTV-Turnier gespeichert %1").arg(fehler));
        }
        pruefe(f.oeffneVeranstaltungsdatei(zweite, &fehler), QStringLiteral("Herbstball geöffnet %1").arg(fehler));
        f.zeigeSeite(Seitenart::Veranstaltung);
        warte();
        auto *vs = f.veranstaltungSeite();
        int fragen = 0;
        bool antwort = false;
        vs->setzeRueckfrage([&](const QString &, const QString &) {
            ++fragen;
            return antwort;
        });
        // TSO und WDSF wechseln beide zum 01.01.2027: Rückfrage nur für die TSO
        // (DTV-Turnier vorhanden); WDSF ohne WDSF-Turnier wechselt still mit.
        vs->vonFeld()->setDate(QDate(2027, 1, 15));
        const bool abgelehnt = fragen == 1 && f.veranstaltung().regelwerk.tso == "2026"
                               && f.veranstaltung().regelwerk.wdsf == "2027"
                               && f.veranstaltung().datumVon == "2027-01-15";
        vs->vonFeld()->setDate(QDate(2026, 10, 3));
        const bool zurueck = fragen == 1 && f.veranstaltung().regelwerk.wdsf == "2026"; // TSO schon 2026: keine Frage
        antwort = true;
        vs->vonFeld()->setDate(QDate(2027, 2, 1));
        const bool bestaetigt = f.veranstaltung().regelwerk.tso == "2027" && f.veranstaltung().regelwerk.wdsf == "2027";
        vs->vonFeld()->setDate(QDate(2027, 2, 2));
        const int nachInnen = fragen;
        pruefe(abgelehnt && zurueck && bestaetigt && nachInnen == 2
                   && vs->tsoWahl()->currentData().toString() == QStringLiteral("2027")
                   && vs->wdsfWahl()->currentData().toString() == QStringLiteral("2027") && f.regelwerk().fassung == "2027",
               QStringLiteral("Regelwerk: Datumswechsel über die Fassungsgrenze fragt nur je Verband mit Turnieren nach "
                              "(%1 Rückfragen, nur TSO), abgelehnt bleibt TSO 2026, WDSF folgt still, bestätigt TSO 2027")
                   .arg(fragen));
        // Von Hand zurückstellen (keine gewerteten Runden: ohne Warnung).
        vs->tsoWahl()->setCurrentIndex(vs->tsoWahl()->findData(QStringLiteral("2026")));
        vs->fassungGewaehlt();
        pruefe(f.veranstaltung().regelwerk.tso == "2026" && f.regelwerk().fassung == "2026" && fragen == nachInnen,
               QStringLiteral("Regelwerk: Fassung von Hand auf TSO 2026 gestellt, Regeldaten 2026 aktiv"));

        // Eigenes Regelwerk (ADR „Regelwerk als Daten“): mitgelieferte Fassung als
        // Kopie exportieren, ändern, einspielen, an der Veranstaltung wählen.
        // Der Benutzerordner ist im Selbsttest ein temporärer (main.cpp).
        QString meldung;
        vs->setzeMeldung([&](const QString &, const QString &text) { meldung = text; });
        vs->tsoWahl()->setCurrentIndex(vs->tsoWahl()->findData(QStringLiteral("2027")));
        const QString kopie = QDir(tmp.path()).filePath(QStringLiteral("tso-2027-kopie.json"));
        // Ein bloßer Dateiname begänne im Arbeitsverzeichnis, unter Windows der Programmordner.
        pruefe(QDir::isAbsolutePath(vs->regelwerkExportstart()) && vs->regelwerkExportstart().endsWith(QStringLiteral("/2027-kopie.json")),
               QStringLiteral("Regelwerk: „Als Kopie exportieren“ beginnt nie im Arbeitsverzeichnis: %1").arg(vs->regelwerkExportstart()));
        const bool exportiert = vs->exportiereRegelwerk(kopie);
        QFile k(kopie);
        QJsonObject o;
        if (exportiert && k.open(QIODevice::ReadOnly))
            o = QJsonDocument::fromJson(k.readAll()).object();
        k.close();
        const bool ueberdecktAbgelehnt = !vs->spieleRegelwerkEin(kopie) && meldung.contains(QStringLiteral("mitgelieferten"));
        o[QStringLiteral("fassung")] = QStringLiteral("2027-selbsttest");
        o[QStringLiteral("anzeigename")] = QStringLiteral("Selbsttestliga");
        o[QStringLiteral("basiertAuf")] = QStringLiteral("2027");
        QFile datei(kopie);
        if (datei.open(QIODevice::WriteOnly))
            datei.write(QJsonDocument(o).toJson());
        datei.close();
        const bool eingespielt = vs->spieleRegelwerkEin(kopie);
        const int index = vs->tsoWahl()->findData(QStringLiteral("2027-selbsttest"));
        vs->tsoWahl()->setCurrentIndex(index);
        vs->fassungGewaehlt();
        const Turnier probe;
        const std::string vermerk = regelwerkVermerk(f.veranstaltung(), probe);
        pruefe(exportiert && ueberdecktAbgelehnt && eingespielt && index >= 0
                   && f.veranstaltung().regelwerk.tso == "2027-selbsttest" && f.regelwerk().fassung == "2027-selbsttest"
                   && vermerk == "nach angepasstem Regelwerk Selbsttestliga (Basis TSO 2027)"
                   && vs->fassungInfo()->text().contains(QStringLiteral("angepasstem Regelwerk")),
               QStringLiteral("Regelwerk: exportiert, Überdecken abgelehnt, eigene Fassung eingespielt und gewählt, "
                              "Kennzeichnung „%1“")
                   .arg(QString::fromStdString(vermerk)));
        vs->tsoWahl()->setCurrentIndex(vs->tsoWahl()->findData(QStringLiteral("2026")));
        vs->fassungGewaehlt();
        {
            // Ein abgeschlossenes Turnier behält seine Regeln: weder die Auswahl noch das Datum stellt um.
            auto &ablauf = const_cast<Veranstaltung &>(f.veranstaltung()).turniere[0].ablauf;
            const Ablaufzustand vorher = std::exchange(ablauf.zustand, Ablaufzustand::Abgeschlossen);
            meldung.clear();
            vs->tsoWahl()->setCurrentIndex(vs->tsoWahl()->findData(QStringLiteral("2027")));
            vs->fassungGewaehlt();
            const bool auswahl = f.veranstaltung().regelwerk.tso == "2026" && vs->tsoWahl()->currentData().toString() == QStringLiteral("2026")
                                 && meldung.contains(QStringLiteral("ist abgeschlossen und bleibt bei seiner Regelwerksfassung"));
            const QDate tag = vs->vonFeld()->date();
            vs->vonFeld()->setDate(QDate(2026, 10, 3));
            vs->vonFeld()->setDate(QDate(2027, 2, 2));
            const bool datum = f.veranstaltung().regelwerk.tso == "2026";
            vs->vonFeld()->setDate(tag);
            ablauf.zustand = vorher;
            pruefe(auswahl && datum, QStringLiteral("Regelwerk: mit abgeschlossenem Turnier nicht umstellbar, über Auswahl %1 und Datum %2")
                                         .arg(auswahl).arg(datum));
        }
        vs->setzeMeldung({});
        vs->setzeRueckfrage({});

        // Rückfrage beim Öffnen (Schritt 0) als Vermerk im Turnierbericht
        // (Schritt 8): gespeicherter Stand der TSO 2026 mit anderer
        // Rechengrundlage, „beim gespeicherten Stand bleiben“.
        f.schliesseDatei(); // die Datei wird hier von außen geändert
        QFile hf(zweite);
        QJsonObject ho;
        if (hf.open(QIODevice::ReadOnly))
            ho = QJsonDocument::fromJson(hf.readAll()).object();
        hf.close();
        QFile rf(QStringLiteral(":/regelwerk/dtv-tso-2026.json"));
        QJsonObject tso26;
        if (rf.open(QIODevice::ReadOnly))
            tso26 = QJsonDocument::fromJson(rf.readAll()).object();
        QJsonObject regeln = tso26[QStringLiteral("regeln")].toObject();
        QJsonObject pausen = regeln[QStringLiteral("pausen")].toObject();
        pausen[QStringLiteral("minuten")] = pausen[QStringLiteral("minuten")].toInt() + 1;
        regeln[QStringLiteral("pausen")] = pausen;
        tso26[QStringLiteral("regeln")] = regeln;
        QJsonObject rw = ho[QStringLiteral("regelwerk")].toObject();
        rw[QStringLiteral("tso")] = QStringLiteral("2026");
        rw[QStringLiteral("tsoInhalt")] = tso26;
        rw[QStringLiteral("tsoMitgeliefert")] = true;
        rw.remove(QStringLiteral("tsoPruefsumme"));
        rw.remove(QStringLiteral("tsoPruefsummeRechengrundlage"));
        ho[QStringLiteral("regelwerk")] = rw;
        // Zweites DTV-Turnier, schon abgeschlossen: bekommt keinen Vermerk
        // (Entscheidung des Auftraggebers 2026-12-21).
        {
            QJsonArray tl = ho[QStringLiteral("turniere")].toArray();
            if (!tl.isEmpty()) {
                QJsonObject fertig = tl.first().toObject();
                fertig[QStringLiteral("id")] = 902;
                QJsonObject abl = fertig[QStringLiteral("ablauf")].toObject();
                abl[QStringLiteral("zustand")] = QStringLiteral("abgeschlossen");
                fertig[QStringLiteral("ablauf")] = abl;
                tl.append(fertig);
                ho[QStringLiteral("turniere")] = tl;
            }
        }
        QFile hw(zweite);
        if (hw.open(QIODevice::WriteOnly))
            hw.write(QJsonDocument(ho).toJson());
        hw.close();
        int standFragen = 0;
        f.setzeRegelwerkRueckfrage([&](const QString &, const QString &) {
            ++standFragen;
            return true; // beim gespeicherten Stand bleiben
        });
        f.setzeRegelwerkMeldung([](const QString &, const QString &) {});
        const bool standOffen = f.oeffneVeranstaltungsdatei(zweite, &fehler);
        auto standVermerke = [&f] {
            int n = 0;
            for (const Turnier &t : f.veranstaltung().turniere)
                for (const Vermerk &m : t.ablauf.vermerke)
                    n += m.art == "Regelstand" && m.text.find("beim gespeicherten Regelstand") != std::string::npos;
            return n;
        };
        const int vermerkeNachErstem = standVermerke();
        int vermerkeImAbgeschlossenen = -1;
        for (const Turnier &t : f.veranstaltung().turniere)
            if (t.id == 902) {
                vermerkeImAbgeschlossenen = 0;
                for (const Vermerk &m : t.ablauf.vermerke)
                    vermerkeImAbgeschlossenen += m.art == "Regelstand";
            }
        // Gespeichert und erneut geöffnet: wieder gefragt, aber kein zweiter gleicher Vermerk.
        const bool gespeichert = standOffen && f.speichereJetzt(&fehler);
        const bool wiederOffen = gespeichert && f.oeffneVeranstaltungsdatei(zweite, &fehler);
        pruefe(standOffen && wiederOffen && standFragen == 2 && vermerkeNachErstem == 1 && standVermerke() == 1
                   && vermerkeImAbgeschlossenen == 0,
               QStringLiteral("Regelwerk: Rückfrage zum gespeicherten Stand beim Öffnen (%1× bei zweimal Öffnen), "
                              "Entscheidung als Vermerk „Regelstand“ im offenen Turnier, nicht doppelt (%2/%3), "
                              "abgeschlossenes Turnier unverändert (%5) %4")
                   .arg(standFragen)
                   .arg(vermerkeNachErstem)
                   .arg(standVermerke())
                   .arg(fehler)
                   .arg(vermerkeImAbgeschlossenen));
        f.setzeRegelwerkRueckfrage({});
        f.setzeRegelwerkMeldung({});
    }

    pruefe(f.oeffneVeranstaltungsdatei(pfad, &fehler) && !f.zeigtAuswahl() && f.pfad() == pfad
               && f.veranstaltung().titel == "Frühjahrspokal 2027",
           QStringLiteral("Veranstaltung geöffnet %1").arg(fehler));

    // Prüfrunde 2026-12-31, UX-10: „Neues Turnier“ beginnt bei „Allgemein“, auch wenn zuletzt ein anderer Reiter offen war.
    {
        const Veranstaltung vorher = f.veranstaltung();
        QAction *neu = nullptr;
        for (QAction *x : f.findChildren<QAction *>())
            if (x->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_T))
                neu = x;
        if (neu)
            neu->trigger();
        f.turnierSeite()->reiter()->setCurrentIndex(2);
        if (neu)
            neu->trigger();
        const QWidget *fokus = f.focusWidget();
        pruefe(neu && f.veranstaltung().turniere.size() == vorher.turniere.size() + 2 && f.turnierSeite()->reiter()->currentIndex() == 0
                   && fokus && f.turnierSeite()->isAncestorOf(fokus) && qobject_cast<const QComboBox *>(fokus),
               QStringLiteral("Neues Turnier zeigt den Reiter „Allgemein“ (Reiter %1), Eingabe bei der Startgruppe").arg(f.turnierSeite()->reiter()->currentIndex()));
        const_cast<Veranstaltung &>(f.veranstaltung()).turniere = vorher.turniere;
    }

    // Automatisch speichern: über die Turniere-Seite anlegen, Entprellung abwarten.
    f.zeigeSeite(Seitenart::Turniere);
    warte();
    TurniereSeite *ts = f.turniereSeite();
    ts->neuesTurnier();
    ts->neuesTurnier();
    const bool vorher = f.geaendert() && f.speicherTaktLaeuft();
    Veranstaltung imFenster;
    lade(pfad, imFenster);
    const bool nochNicht = imFenster.turniere.empty();
    warteMs(1500);
    Veranstaltung geladen;
    pruefe(vorher && nochNicht && !f.geaendert() && lade(pfad, geladen) && geladen.turniere.size() == 2
               && ts->tabelle()->rowCount() == 2 && anzahlTurniereInNavigation(f.turnierNavigation()) == 2,
           QStringLiteral("Zwei Turniere über die Turniere-Seite angelegt und entprellt automatisch gespeichert"));

    // Turniere duplizieren und umsortieren.
    Veranstaltung v = f.veranstaltung();
    v.turniere[0].titel = "Hgr. D Standard";
    v.turniere[0].datum = "2027-03-21";
    v.turniere[0].uhrzeit = "10:00";
    v.turniere[1].titel = "Sen. I C Latein";
    v.turniere[1].datum = "2027-03-20";
    v.turniere[1].uhrzeit = "14:00";
    Starter st;
    st.id = 1;
    st.partner.nachname = "Probe";
    v.starter.push_back(st);
    melde(v, v.turniere[0], 1);
    Runde r;
    r.startnummern = {v.turniere[0].meldungen[0].startnummer};
    v.turniere[0].runden.push_back(r);
    f.setzeVeranstaltung(v);
    f.zeigeSeite(Seitenart::Turniere);
    warte();
    const int k1 = ts->dupliziere(0, true);
    const Veranstaltung &w = f.veranstaltung();
    pruefe(k1 == 1 && w.turniere.size() == 3 && w.turniere[1].titel == "Hgr. D Standard (Kopie)"
               && w.turniere[1].meldungen.size() == 1 && w.turniere[1].runden.empty() && w.turniere[1].id == 3
               && ts->gewaehlt() == 1 && anzahlTurniereInNavigation(f.turnierNavigation()) == 3,
           QStringLiteral("Turnier mit Meldungen dupliziert: Kopie dahinter, ohne Runden, neue ID"));
    const int k2 = ts->dupliziere(0, false);
    pruefe(k2 == 1 && w.turniere.size() == 4 && w.turniere[1].meldungen.empty(),
           QStringLiteral("Turnier ohne Meldungen dupliziert"));
    pruefe(ts->verschiebe(3, -3) == 0 && w.turniere[0].titel == "Sen. I C Latein"
               && ts->tabelle()->item(0, 2)->text() == QStringLiteral("Sen. I C Latein")
               && findeTurnierInNavigation(f.turnierNavigation(), QStringLiteral("Sen. I C Latein")),
           QStringLiteral("Turnier nach oben verschoben: Tabelle und Navigation folgen"));
    ts->verschiebe(0, 2);
    ts->sortiere();
    pruefe(w.turniere[0].titel == "Sen. I C Latein" && w.turniere[1].titel == "Hgr. D Standard"
               && w.turniere[2].titel == "Hgr. D Standard (Kopie)",
           QStringLiteral("Nach Beginn sortiert (stabil): Samstag 14:00 vor Sonntag 10:00"));
    ts->loesche(3);
    pruefe(w.turniere.size() == 3, QStringLiteral("Turnier gelöscht"));
    {
        // P2-Runde: Auch „Turnier löschen …“ auf der Turnierseite lässt die Paare des Partners stehen und nennt ihn in der Rückfrage.
        const Veranstaltung gemerkt = w;
        Veranstaltung k = w;
        k.turniere[0].meldungen.clear();
        melde(k, k.turniere[0], 1);
        k.turniere[0].kombination.mitTurnierIds = {k.turniere[1].id};
        k.turniere[0].meldungen[0].ursprungTurnierId = k.turniere[1].id;
        k.turniere[1].meldungen.clear();
        const int partnerId = k.turniere[1].id;
        f.setzeVeranstaltung(k);
        f.zeigeSeite(Seitenart::Turnier, 0);
        warte();
        QPushButton *weg = nullptr;
        for (QPushButton *b : f.turnierSeite()->findChildren<QPushButton *>())
            if (b->text() == QStringLiteral("Turnier löschen …"))
                weg = b;
        QString frage;
        QTimer::singleShot(0, &f, [&frage] {
            if (auto *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                frage = b->text() + b->informativeText();
                b->button(QMessageBox::Yes)->click();
            }
        });
        if (weg)
            weg->click();
        warte();
        pruefe(w.turniere.size() == 2 && w.turniere[0].id == partnerId && w.turniere[0].meldungen.size() == 1
                   && w.turniere[0].meldungen[0].ursprungTurnierId == 0 && frage.contains(QStringLiteral("gehen dorthin zurück")),
               QStringLiteral("Turnierseite: führendes Turnier gelöscht, die Paare des Partners bleiben gemeldet (%1)").arg(frage));
        f.setzeVeranstaltung(gemerkt);
        f.zeigeSeite(Seitenart::Turniere);
        warte();
    }
    {
        // Prüfrunde 2: Ein neues Turnier mit der Nummer eines gelöschten erbt nicht dessen Angaben von vor dem Verbandswechsel.
        TurnierSeite *seite = f.turnierSeite();
        seite->setzeVerbandsfrage([](const QString &) { return true; });
        const auto zulassung = [&](const QString &x) {
            seite->zulassungFeld()->setText(x);
            emit seite->zulassungFeld()->textEdited(x);
            emit seite->zulassungFeld()->editingFinished();
        };
        auto &alle = const_cast<Veranstaltung &>(w).turniere;
        const int platz = ts->neuesTurnier();
        const std::size_t i = static_cast<std::size_t>(platz);
        const int nummer = alle[i].id;
        alle[i].startgruppe = "Sen. II";
        f.zeigeSeite(Seitenart::Turnier, platz);
        zulassung(QStringLiteral("WDSF"));
        const bool umgestellt = alle[i].turnierform == "WDSF Open";
        ts->loesche(platz);
        ts->neuesTurnier();
        f.zeigeSeite(Seitenart::Turnier, platz);
        zulassung(QStringLiteral("WDSF"));
        zulassung(QString());
        const bool eigene = alle[i].id == nummer && alle[i].turnierform == "OT" && alle[i].startgruppe != "Sen. II";
        // Noch einmal, jetzt ist das neue schon vor dem Löschen ein WDSF-Turnier: „DTV“ stellte sonst das alte wieder her.
        alle[i].startgruppe = "Sen. II";
        zulassung(QStringLiteral("WDSF"));
        const Turnier wdsf = alle[i];
        ts->loesche(platz);
        ts->neuesTurnier();
        alle[i].zulassung = wdsf.zulassung;
        alle[i].turnierform = wdsf.turnierform;
        f.zeigeSeite(Seitenart::Turnier, platz);
        zulassung(QString());
        const bool fremd = alle[i].startgruppe == "Sen. II";
        ts->loesche(platz);
        seite->setzeVerbandsfrage({});
        f.zeigeSeite(Seitenart::Turniere);
        warte();
        pruefe(umgestellt && eigene && !fremd && w.turniere.size() == 3,
               QStringLiteral("Turnier mit wiederverwendeter Nummer bekommt keine Angaben des gelöschten (%1%2%3)").arg(umgestellt).arg(eigene).arg(!fremd));
    }

    // Startgelder für alle Turniere festlegen, von der Turnierseite aus: Die Seite zeigt den neuen Betrag.
    f.zeigeSeite(Seitenart::Turnier, 0);
    warte();
    {
        auto seiteZeigt = [&f](const QString &betrag) {
            for (const QLineEdit *e : f.turnierSeite()->findChildren<QLineEdit *>())
                if (e->accessibleName() == QStringLiteral("Startgeld je Meldung") && e->text() == betrag)
                    return true;
            return false;
        };
        const auto alterErsatz = druckoptionenAbfangen();
        bool gesetzt = false, zurueck = false;
        druckoptionenAbfangen() = [&](QDialog &dlg) {
            auto *d = qobject_cast<StartgeldzuweisungDialog *>(&dlg);
            if (!d)
                return false;
            d->rueckfrage = [](const QString &) { return true; };
            d->alle()->click();
            d->startgeldFeld()->setText(QStringLiteral("12,50"));
            gesetzt = d->weiseZu() && d->uebernimm() && w.turniere[0].startgeld == 1250 && w.turniere[2].startgeld == 1250
                      && f.geaendert() && seiteZeigt(QStringLiteral("12,50"));
            zurueck = d->nimmZurueck() && w.turniere[0].startgeld == 0 && !seiteZeigt(QStringLiteral("12,50"));
            return false;
        };
        for (QPushButton *k : f.turnierSeite()->findChildren<QPushButton *>())
            if (k->text() == QStringLiteral("Für mehrere Turniere festlegen …")) {
                k->click();
                break;
            }
        druckoptionenAbfangen() = alterErsatz;
        pruefe(gesetzt, QStringLiteral("Startgelder für mehrere Turniere: gesetzt, zum Speichern vorgemerkt, Turnierseite zeigt sie"));
        pruefe(zurueck, QStringLiteral("Startgelder für mehrere Turniere: zurückgenommen, auch auf der Turnierseite"));
    }

    // Flächen anlegen, bearbeiten, zuordnen, löschen.
    f.zeigeSeite(Seitenart::Flaechen);
    warte();
    FlaechenSeite *fs = f.flaechenSeite();
    const int fa = fs->fuegeHinzu();
    fs->tabelle()->item(0, 1)->setText(QStringLiteral("Parkett"));
    fs->tabelle()->item(0, 2)->setText(QLocale().toString(20.5));
    const int fb = fs->fuegeHinzu();
    f.zeigeSeite(Seitenart::Turnier, 0);
    warte();
    f.turnierSeite()->setzeFlaeche(fa);
    f.zeigeSeite(Seitenart::Turnier, 1);
    warte();
    f.turnierSeite()->setzeFlaeche(fb);
    f.zeigeSeite(Seitenart::Flaechen);
    warte();
    pruefe(w.flaechen.size() == 2 && w.flaechen[0].kuerzel == "A" && w.flaechen[0].belag == "Parkett"
               && w.flaechen[0].laenge == 20.5 && w.flaechen[1].kuerzel == "B" && w.turniere[0].flaecheId == fa
               && w.turniere[1].flaecheId == fb && fs->tabelle()->item(0, 5)->text() == QStringLiteral("1"),
           QStringLiteral("Flächen A und B angelegt, bearbeitet und Turnieren zugeordnet"));
    fs->entferne(fb);
    pruefe(w.flaechen.size() == 1 && w.turniere[1].flaecheId == 0 && w.turniere[0].flaecheId == fa,
           QStringLiteral("Fläche B entfernt: Zuordnung im Turnier geleert, A bleibt"));

    // Wertungsrichter und Panel.
    f.zeigeSeite(Seitenart::Wertungsrichter);
    warte();
    const int w1 = f.wertungsrichterSeite()->fuegeHinzu();
    f.wertungsrichterSeite()->fuegeHinzu();
    const int w3 = f.wertungsrichterSeite()->fuegeHinzu();
    f.zeigeSeite(Seitenart::Panels);
    warte();
    PanelSeite *ps = f.panelSeite();
    const int pid = ps->neuesPanel(QStringLiteral("Panel Samstag"));
    ps->mitglieder()->item(2, 0)->setCheckState(Qt::Checked);
    ps->mitglieder()->item(0, 0)->setCheckState(Qt::Checked);
    const Panel *panel = findePanel(w, pid);
    pruefe(panel && panel->name == "Panel Samstag" && panel->wertungsrichterIds == (std::vector<int>{w1, w3})
               && ps->mitglieder()->rowCount() == 3 && ps->liste()->count() == 1,
           QStringLiteral("Wertungspanel angelegt, Wertungsrichter A und C angekreuzt"));
    f.zeigeSeite(Seitenart::Turnier, 1);
    warte();
    QMenu *menue = f.turnierSeite()->panelKnopf()->menu();
    emit menue->aboutToShow();
    const bool menueOk = menue->actions().size() == 1 && menue->actions()[0]->text().contains(QStringLiteral("Panel Samstag"));
    pruefe(menueOk && f.turnierSeite()->uebernehmePanel(pid) && w.turniere[1].wertungsrichterIds == (std::vector<int>{w1, w3})
               && f.turnierSeite()->wertungsrichterTabelle()->item(0, 0)->checkState() == Qt::Checked
               && f.turnierSeite()->wertungsrichterTabelle()->item(1, 0)->checkState() == Qt::Unchecked,
           QStringLiteral("„Wertungspanel übernehmen …“ bietet die Gruppe an und setzt die Zuteilung des Turniers"));

    // Starter-Seite: Ansicht nach Turnieren.
    f.zeigeSeite(Seitenart::Starter);
    warte();
    StarterSeite *ss = f.starterSeite();
    ss->zeigeNachTurnieren(1);
    const bool proTurnier = ss->nachTurnieren() && ss->turnierWahl()->count() == 3
                            && ss->startliste()->tabelle()->rowCount() == static_cast<int>(w.turniere[1].meldungen.size())
                            && ss->startliste()->tabelle()->rowCount() == 1;
    ss->zeigeAlle();
    pruefe(proTurnier && !ss->nachTurnieren(), QStringLiteral("Starter: Umschalten „nach Turnieren“ zeigt die Meldungen des Turniers"));
    starterauswahlTest();

    // Speicherfehler: Ordner schreibgeschützt, Speichern muss sichtbar scheitern.
    const QString eigenerOrdner = QFileInfo(f.pfad()).absolutePath();
    const auto rechte = QFile::permissions(eigenerOrdner);
    QFile::setPermissions(eigenerOrdner, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
    f.zeigeSeite(Seitenart::Turniere);
    ts->verschiebe(0, 1);
    QString speicherFehler;
#ifdef Q_OS_WIN
    // Unter Windows verhindert der Schreibschutz eines Ordners das Anlegen von Dateien nicht;
    // der Fehlerfall laesst sich so nicht herbeifuehren und wird hier nicht geprueft.
    const bool gescheitert = true;
#else
    const bool gescheitert = !f.speichereJetzt(&speicherFehler) && f.geaendert() && !speicherFehler.isEmpty();
#endif
    QFile::setPermissions(eigenerOrdner, rechte);
    warte();
    for (QWidget *top : QApplication::topLevelWidgets())
        if (auto *box = qobject_cast<QMessageBox *>(top); box && box->isVisible())
            box->close();
    pruefe(gescheitert && f.speichereJetzt() && !f.geaendert(),
           QStringLiteral("Speichern in schreibgeschützten Ordner scheitert sichtbar (%1), danach wieder möglich")
               .arg(speicherFehler.left(80)));
    ts->verschiebe(1, -1);

    // Wechseln: speichert, Auswahl zeigt 3 Turniere; erneut öffnen.
    pruefe(f.zeigeAuswahl() && f.zeigtAuswahl() && f.pfad().isEmpty(), QStringLiteral("„Veranstaltung wechseln“ zeigt die Auswahl"));
    // Sprachwechsel ohne Programmneustart: das nächste Hauptfenster ist englisch, das übernächste wieder deutsch.
    if (englischVerfuegbar()) {
        const auto dateimenue = [&f] {
            Hauptfenster neu;
            neu.setzeVeranstaltungsordner(f.veranstaltungsordner(), false);
            neu.zeigeAuswahl();
            return neu.menuBar()->actions().value(0)->text() + u'|' + neu.auswahlSeite()->feldSprache()->currentText();
        };
        richteSpracheEin(Oberflaechensprache::Englisch);
        const QString englisch = dateimenue();
        richteSpracheEin(Oberflaechensprache::Deutsch);
        const QString deutsch = dateimenue();
#ifdef Q_OS_MACOS // dort heißt das Menü „Ablage“, ohne Kürzel
        const bool stimmt = englisch == QStringLiteral("File|English") && deutsch == QStringLiteral("Ablage|Deutsch");
#else
        const bool stimmt = englisch == QStringLiteral("&File|English") && deutsch == QStringLiteral("&Datei|Deutsch");
#endif
        pruefe(stimmt,
               QStringLiteral("Sprachwechsel im laufenden Programm: %1, zurück %2").arg(englisch, deutsch));
    }
    // Die Zugänge zu den Verbänden gehören zum Rechner: ein Menüpunkt, auch ohne geöffnete Veranstaltung.
    int zugangspunkte = 0;
    bool zugangFrei = false;
    for (const QAction *x : f.findChildren<QAction *>())
        if (x->text().contains(QStringLiteral("Zugang"))) {
            ++zugangspunkte;
            zugangFrei = x->isEnabled();
        }
    pruefe(zugangspunkte == 1 && zugangFrei && a->knopfZugang()->isVisible() && a->knopfZugang()->isEnabled(),
           QStringLiteral("Auswahl: Zugangsdaten DTV/WDSF über Knopf und einen Menüpunkt erreichbar"));
    Veranstaltung zurueck;
    const bool gelesen = lade(pfad, zurueck);
    int eintragTurniere = -1;
    for (const Veranstaltungseintrag &x : a->eintraege())
        if (x.pfad == pfad)
            eintragTurniere = x.turniere;
    pruefe(gelesen && zurueck.turniere.size() == 3 && zurueck.turniere[0].titel == "Sen. I C Latein"
               && zurueck.flaechen.size() == 1 && zurueck.panels.size() == 1 && zurueck.turniere[1].flaecheId == 0
               && zurueck.turniere[1].wertungsrichterIds == (std::vector<int>{w1, w3}) && eintragTurniere == 3,
           QStringLiteral("Beim Wechseln gespeichert: Turniere, Reihenfolge, Fläche, Panel, Zuteilung in der Datei"));
    pruefe(f.oeffneVeranstaltungsdatei(pfad) && f.veranstaltung().turniere.size() == 3 && !f.geaendert()
               && f.veranstaltung().panels.size() == 1,
           QStringLiteral("Wieder geöffnet: Stand wie gespeichert"));

    // Veranstaltung duplizieren.
    f.zeigeAuswahl();
    const QString kopie = a->dupliziere(pfad, &fehler);
    Veranstaltung kv;
    pruefe(!kopie.isEmpty() && kopie != pfad && lade(kopie, kv) && kv.titel == "Frühjahrspokal 2027 (Kopie)"
               && kv.turniere.size() == 3 && a->eintraege().size() == 3 && a->gewaehlterPfad() == kopie,
           QStringLiteral("Veranstaltung dupliziert: %1 %2").arg(QFileInfo(kopie).fileName(), fehler));

    // Kopie über den Dialog zur Testveranstaltung machen: Häkchen und Titel folgen einander.
    {
        bool dialogOk = false, hinweisGanz = false;
        QTimer::singleShot(0, a, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d)
                return;
            auto *titel = d->findChild<QLineEdit *>();
            auto *test = d->findChild<QCheckBox *>();
            auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
            const bool anfang = !test->isChecked() && !ok->isEnabled();
            test->setChecked(true);
            const bool an = titel->text() == QStringLiteral("Test: Frühjahrspokal 2027 (Kopie)") && ok->isEnabled();
            titel->setText(QStringLiteral("Probe"));
            const bool aus = !test->isChecked();
            titel->setText(QStringLiteral("Test:"));
            const bool leer = test->isChecked() && !ok->isEnabled();
            titel->setText(QStringLiteral("Test: Probe"));
            dialogOk = anfang && an && aus && leer && ok->isEnabled();
            warte(); // das Fenster darf noch mit dem Inhalt wachsen
            const auto *hinweis = d->findChild<QLabel *>(QStringLiteral("hinweis"));
            hinweisGanz = hinweis->height() >= hinweis->heightForWidth(hinweis->width());
            if (!dialogbild.isEmpty())
                d->grab().save(dialogbild);
            d->accept();
        });
        a->knopfUmbenennen()->click();
        pruefe(hinweisGanz, QStringLiteral("Umbenennen: Hinweistext im Dialog nicht abgeschnitten"));
        Veranstaltung tv;
        pruefe(dialogOk && lade(kopie, tv) && tv.titel == "Test: Probe" && tv.kennung == kv.kennung && istTestveranstaltung(tv)
                   && a->gewaehlterPfad() == kopie && a->tabelle()->item(a->tabelle()->currentRow(), 0)->text() == QStringLiteral("Test: Probe"),
               QStringLiteral("Veranstaltung umbenannt und damit Testveranstaltung, Zeile bleibt gewählt"));
    }

    // Weitergeben als einzelne Datei und zurück.
    const QString weitergabe = QDir(tmp.path()).filePath(QStringLiteral("weitergabe.json"));
    const bool hinaus = a->exportiere(pfad, weitergabe, &fehler);
    const QString zurueckgekommen = a->importiere(weitergabe, true, &fehler);
    Veranstaltung iv;
    pruefe(hinaus && !zurueckgekommen.isEmpty() && lade(zurueckgekommen, iv) && iv.titel == "Frühjahrspokal 2027 (importiert)"
               && iv.turniere.size() == 3 && a->eintraege().size() == 4 && a->gewaehlterPfad() == zurueckgekommen
               && a->knopfExport()->isEnabled() && a->knopfImport()->isEnabled(),
           QStringLiteral("Veranstaltung exportiert und wieder importiert: %1 %2").arg(QFileInfo(zurueckgekommen).fileName(), fehler));

    a->markiere(pfad);
    if (fotoVon)
        fotoVon(QStringLiteral("auswahl"));
    f.schliesseDatei();
}

} // namespace

namespace {

void digiTest(Hauptfenster &f, const QString &bildPfad)
{
    auto v = demoVeranstaltung();
    auto &t = v.turniere[0];
    t.runden.resize(1);
    auto &r = t.runden.front();
    for (auto &tanz : r.wertungen)
        for (auto &paar : tanz)
            std::ranges::fill(paar, 0);
    t.ablauf.schritt = Ablaufschritt::Wertung;
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.runde = 0;
    f.setzeVeranstaltung(v);
    auto *tf = f.oeffneTurnierfenster(0);
    auto *seite = tf->findChild<DigiSeite *>();
    auto klick = [](QWidget *w, const QString &text) {
        for (auto *b : w->findChildren<QPushButton *>())
            if (b->text() == text && b->isVisible() && b->isEnabled()) {
                b->click();
                return true;
            }
        return false;
    };
    pruefe(seite && klick(tf, QStringLiteral("Digis einrichten …")) && seite->einrichtung()->isVisible() && !seite->isVisible()
               && !tf->ablauf()->digiAnsichtKnopf()->isVisible(),
           QStringLiteral("„Digis einrichten …“ öffnen; ohne PIN-Freigabe bleibt der Reiter der Runde ohne Digis"));
    if (seite) {
        if (!bildPfad.isEmpty())
            seite->einrichtung()->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-digis-einrichten.png")));
        // Prüfrunde 2026-12-31, UX-11: nicht das eines Wertungsrichters
        pruefe(klick(tf, QStringLiteral("Tablet der Turnierleitung …")),
               QStringLiteral("Tablet-Dialog aus „Digis einrichten“ öffnen"));
        auto *dialog = tf->findChild<QDialog *>(QStringLiteral("leitungsDialog"));
        auto *adresse = dialog ? dialog->findChild<QLabel *>(QStringLiteral("leitungsAdresse")) : nullptr;
        auto *code = dialog ? dialog->findChild<QLabel *>(QStringLiteral("leitungsCode")) : nullptr;
        auto *sitzungen = dialog ? dialog->findChild<QTableWidget *>(QStringLiteral("leitungsSitzungen")) : nullptr;
        const bool adresseOk = adresse
                               && (f.server().port() ? adresse->text().contains(QStringLiteral("/tablet"))
                                                     : adresse->text() == QStringLiteral("Webserver nicht gestartet."));
        pruefe(dialog && dialog->windowTitle() == QStringLiteral("Tablet der Turnierleitung") && adresseOk
                   && code && !code->text().isEmpty()
                   && sitzungen && sitzungen->columnCount() == 5,
               QStringLiteral("Tablet-Dialog zeigt Adresse, Kopplungscode und Sitzungstabelle"));
        auto *anwesenheit = dialog ? dialog->findChild<QCheckBox *>(QStringLiteral("tabletAnwesenheit")) : nullptr;
        const QVariant anwVorher = QSettings().value(QStringLiteral("tablet/anwesenheit"));
        const bool anwAus = anwesenheit && !anwesenheit->isChecked() && !f.server().tabletAnwesenheit();
        if (anwesenheit)
            anwesenheit->click();
        pruefe(anwAus && f.server().tabletAnwesenheit() && ladeTabletAnwesenheit(),
               QStringLiteral("Tablet: Anwesenheit setzen ist aus und lässt sich im Dialog einschalten"));
        f.server().setzeTabletAnwesenheit(false);
        if (anwVorher.isValid())
            QSettings().setValue(QStringLiteral("tablet/anwesenheit"), anwVorher);
        else
            QSettings().remove(QStringLiteral("tablet/anwesenheit"));
        if (dialog)
            dialog->close();
        // Dasselbe Fenster für Self-Service-Terminals: eigener Code, Einstellungen gelten sofort.
        const Terminaleinstellung terminalVorher = f.server().terminal();
        const bool terminalGespeichert = QSettings().contains(QStringLiteral("terminal/nurKennung"));
        const Terminaleinstellung terminalDatei = ladeTerminaleinstellung();
        zeigeTerminalDialog(f.server(), tf);
        auto *terminal = tf->findChild<QDialog *>(QStringLiteral("terminalDialog"));
        auto *kennung = terminal ? terminal->findChild<QCheckBox *>(QStringLiteral("terminalNurKennung")) : nullptr;
        auto *hinweis = terminal ? terminal->findChild<QLineEdit *>(QStringLiteral("terminalHinweis")) : nullptr;
        auto *terminalCode = terminal ? terminal->findChild<QLabel *>(QStringLiteral("leitungsCode")) : nullptr;
        auto *terminalAdresse = terminal ? terminal->findChild<QLabel *>(QStringLiteral("leitungsAdresse")) : nullptr;
        if (kennung && hinweis) {
            kennung->setChecked(true);
            hinweis->setText(QStringLiteral("Startnummern am Schalter"));
        }
        pruefe(kennung && hinweis && terminalCode && !terminalCode->text().isEmpty()
                   && f.server().terminals().code() != f.server().leitung().code()
                   && terminalAdresse && (!f.server().port() || terminalAdresse->text().contains(QStringLiteral("/checkin")))
                   && f.server().terminal().nurKennung && !f.server().terminal().trotzStartgeld
                   && f.server().terminal().hinweis == QStringLiteral("Startnummern am Schalter")
                   && ladeTerminaleinstellung().nurKennung,
               QStringLiteral("Check-in-Terminal: eigener Code, Adresse und Einstellungen"));
        if (terminal)
            terminal->close();
        f.server().setzeTerminal(terminalVorher);
        if (terminalGespeichert)
            speichereTerminaleinstellung(terminalDatei);
        else
            QSettings().remove(QStringLiteral("terminal"));
        // Browserweg: Schalter wirkt sofort am Server; die Adresse für Browser verschwindet.
        auto *browser = seite->findChild<QCheckBox *>(QStringLiteral("digiBrowser"));
        const QVariant gespeichert = QSettings().value(QStringLiteral("digi/browserwertung"));
        QSettings().remove(QStringLiteral("digi/browserwertung"));
        pruefe(!browserwertungErlaubt(), QStringLiteral("Werten im Browser ist ab Werk aus"));
        const bool erst = browser && browser->isChecked() && f.server().browserwertung();
        if (browser)
            browser->click();
        const bool aus = browser && !browser->isChecked() && !f.server().browserwertung();
        if (browser)
            browser->click();
        pruefe(erst && aus && f.server().browserwertung() && browserwertungErlaubt(), QStringLiteral("Werten im Browser aus- und wieder einschalten"));
        if (gespeichert.isValid())
            QSettings().setValue(QStringLiteral("digi/browserwertung"), gespeichert);
        else
            QSettings().remove(QStringLiteral("digi/browserwertung"));
        // Digi-Übersicht: ein gebundenes Digi steht da, auch wenn es sich noch nicht gemeldet hat.
        auto &digi = f.server().digi();
        digi.bindeDigi(QStringLiteral("K7M4-test"), QStringLiteral("K7M4"), QStringLiteral("Selbsttest"));
        pruefe(klick(tf, QStringLiteral("Alle Geräte …")), QStringLiteral("Digi-Übersicht aus „Digis einrichten“ öffnen"));
        auto *uebersicht = tf->findChild<QDialog *>(QStringLiteral("digiUebersicht"));
        auto *digis = uebersicht ? uebersicht->findChild<QTableWidget *>(QStringLiteral("digiListe")) : nullptr;
        pruefe(digis && digis->rowCount() == 1 && digis->item(0, 0)->text() == QStringLiteral("K7M4"),
               QStringLiteral("Digi-Übersicht zeigt das gebundene Digi"));
        auto *binden = uebersicht ? uebersicht->findChild<QPushButton *>(QStringLiteral("digiBinden")) : nullptr;
        if (digis && binden) {
            digis->selectRow(0);
            binden->click();
        }
        pruefe(!digi.digiFest(QStringLiteral("K7M4-test")), QStringLiteral("Bindung in der Digi-Übersicht lösen"));
        if (uebersicht)
            uebersicht->close();
    }
    {
        tf->waehleReiter(0);
        auto *uebernehmen = tf->findChild<QPushButton *>(QStringLiteral("bearbeitenUebernehmen"));
        pruefe(uebernehmen && uebernehmen->text() == QStringLiteral("Bearbeiten übernehmen") && uebernehmen->isHidden(),
               QStringLiteral("Turnierfenster: Knopf „Bearbeiten übernehmen“ (statt „Sperre …“), im Einzelplatz verborgen"));
    }
    auto &d = f.server().digi();
    if (!seite || !klick(seite, QStringLiteral("PINs freigeben")) || d.freigaben().size() != 1) {
        pruefe(false, QStringLiteral("Digi-Freigabe im Turnierfenster"));
        return;
    }
    auto id = d.freigaben().first().id;
    QJsonArray werte;
    for (const auto &tanz : r.wertungen) {
        QJsonArray kreuze;
        for (int i = 0; i < static_cast<int>(tanz.size()); ++i)
            kreuze.append(i < 6 ? 1 : 0);
        werte.append(kreuze);
    }
    const QJsonObject anfrage{{"werte", werte}, {"revision", 1}};
    // Wie bei älteren Dateien: vorhandene Vorrunde ohne expliziten Ablaufzustand.
    auto import = v;
    import.turniere.front().ablauf = {};
    f.setzeVeranstaltung(import);
    tf = f.oeffneTurnierfenster(0);
    seite = tf->findChild<DigiSeite *>();
    if (seite)
        klick(tf, QStringLiteral("Digis einrichten …"));
    if (!seite || !klick(seite, QStringLiteral("PINs freigeben"))
        || d.freigaben().size() != 1) {
        pruefe(false, QStringLiteral("Importierte Vorrunde für Digis freigeben"));
        return;
    }
    seite->einrichtung()->close();
    pruefe(seite->isVisible() && tf->ablauf()->digiAnsichtKnopf()->isVisible() && tf->ablauf()->isAncestorOf(seite),
           QStringLiteral("Nach der PIN-Freigabe stehen die Digis im Reiter der laufenden Runde"));
    id = d.freigaben().first().id;
    QString sitzung;
    for (int wr : t.wertungsrichterIds) {
        sitzung = d.anmelden({{"pin", d.pin(wr)}, {"geraet", "Test"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        if (wr == 1) {
            auto *live = seite->findChild<QTableWidget *>("digiLive");
            auto teil = werte;
            auto erster = teil[0].toArray();
            erster[0] = 0;
            erster[1] = 0;
            teil[0] = erster;
            d.speichereEntwurf(sitzung, id, {{"werte", teil}, {"revision", 1}});
            warte();
            pruefe(live && live->item(2, 0) && live->item(2, 0)->text() == "×",
                   QStringLiteral("Teilbogen live sichtbar"));
            erster[2] = 0;
            teil[0] = erster;
            d.speichereEntwurf(sitzung, id, {{"werte", teil}, {"revision", 2}});
            warte();
            pruefe(live && live->item(2, 0) && live->item(2, 0)->text().isEmpty()
                       && f.veranstaltung().turniere.front().runden.front().erfassteZettel.empty(),
                   QStringLiteral("Entferntes Kreuz live sichtbar, Entwurf zählt noch nicht"));
            const auto alt = sitzung;
            sitzung = d.anmelden({{"pin", d.pin(wr)}, {"geraet", "Ersatz"}, {"ersetzen", true}},
                                 QHostAddress::LocalHost).inhalt["sitzung"].toString();
            const auto b = d.auftrag(sitzung, -1, -1).inhalt["runden"].toArray().at(0).toObject()["bogen"].toObject();
            pruefe(b["werte"].toArray() == teil && b["revision"].toInt() == 2
                       && d.speichereEntwurf(alt, id, anfrage).status == 401,
                   QStringLiteral("Ersatzgerät übernimmt Entwurf und verdrängt das alte Gerät"));
        }
        d.auftrag(sitzung, 75, 0);
        pruefe(!sitzung.isEmpty() && d.sendeAb(sitzung, id, {{"werte", werte}, {"revision", 3}}).status == 200,
               QStringLiteral("Digi-Bogen %1 übernommen").arg(wr));
        if (wr == 1)
            pruefe(f.veranstaltung().turniere.front().runden.front().erfassteZettel.size() == 1
                       && !tf->ablauf()->weiter(),
                   QStringLiteral("Ein einzelnes Digi kann im Import werten, die übrigen Zettel bleiben offen"));
    }
    warte();
    const auto &stand = f.veranstaltung().turniere.front().runden.front();
    pruefe(stand.erfassteZettel.size() == 5 && stand.eingabe == Eingabeweg::Digital
               && stand.wertungen[0][0][4] == 1 && stand.wertungen[0][6][4] == 0 && f.geaendert(),
           QStringLiteral("Digi-Wertungen im speicherbaren Veranstaltungsmodell"));
    warteMs(500); // Abgleich der Fenster ist entprellt
    pruefe(tf->ablauf()->standzahl()->text().contains(QStringLiteral("5&nbsp;von&nbsp;5")),
           QStringLiteral("Zahl im Kopf der Runde folgt den Digi-Bögen (%1)").arg(tf->ablauf()->standzahl()->text()));
    if (!bildPfad.isEmpty())
        pruefe(tf->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-digis.png"))),
               QStringLiteral("Bildschirmfoto Digis"));
    pruefe(d.entsperreBogen(t.id, 0, 5, QStringLiteral("Selbsttest: Korrektur"), QStringLiteral("Selbsttest")) && stand.erfassteZettel.size() == 4 && !stand.wertungen[0][0][4]
               && stand.wertungen[0][0][3] && d.sendeAb(sitzung, id, anfrage).status == 409,
           QStringLiteral("Digi-Korrektur öffnet nur den gewählten Zettel, die Abgabe von vorher gilt nicht mehr"));
    const DigiBogen *offen = d.bogen(t.id, 0, 5);
    pruefe(offen && d.sendeAb(sitzung, id, {{"werte", werte}, {"revision", offen->revision + 1}}).status == 200 && stand.erfassteZettel.size() == 5,
           QStringLiteral("Korrigierter Digi-Bogen übernommen"));
    pruefe(tf->ablauf()->digiAnsichtKnopf()->text() == QStringLiteral("Digis · 5 von 5 Bögen"),
           QStringLiteral("Umschaltung nennt den Stand der Digis (%1)").arg(tf->ablauf()->digiAnsichtKnopf()->text()));
    pruefe(klick(tf, QStringLiteral("Erfassung")) && !seite->isVisible() && tf->ablauf()->zettel()->isVisible(),
           QStringLiteral("Von den Digis zur Erfassung umschalten"));
    tf->ablauf()->zettelLeiste()->waehle(0);
    // DTV: Ein unterschriebener Bogen öffnet sich nur für einen neuen Papierzettel, mit Begründung.
    chairKennwortErsatz() = [](const QString &) { return QString(); };
    const int vorher = stand.wertungen[0][0][0];
    tf->ablauf()->zettel()->trageEin(0, 0, 0);
    pruefe(stand.wertungen[0][0][0] == vorher && !stand.digitalAbgegeben.empty(), QStringLiteral("Unterschriebener Bogen: ohne Begründung keine Änderung"));
    chairKennwortErsatz() = [](const QString &) { return QStringLiteral("Selbsttest"); };
    tf->ablauf()->zettel()->trageEin(0, 0, 0);
    chairKennwortErsatz() = {};
    pruefe(!d.entsperreBogen(t.id, 0, 1, QStringLiteral("Selbsttest"), QStringLiteral("Selbsttest")) && stand.wertungen[0][1][0] == 1,
           QStringLiteral("Digis überschreiben keine manuelle Korrektur"));
    tf->ablauf()->zettel()->trageEin(0, 0, 1);
    tf->ablauf()->zettelFertig()->setChecked(true);
    pruefe(tf->ablauf()->weiter() && d.freigaben().isEmpty() && d.sendeAb(sitzung, id, anfrage).status == 404,
           QStringLiteral("Auswertung schließt Digi-Freigabe"));
    f.setzeVeranstaltung(v);
    pruefe(!d.bogen(t.id, 0, 5) && d.auftrag(sitzung, -1, -1).status != 200,
           QStringLiteral("Veranstaltungswechsel verwirft Digi-Sitzungen und Bögen"));
}

// R4/R17: Digi-Zustand übersteht Schließen und Wiederöffnen (wie ein
// Neustart), WR-PIN-Liste und Protokoll gehen in die Vorschau, die
// Protokollkette ist intakt, ein nach dem Absenden verlorener Modellstand
// wird nachgeholt. Läuft in einem temporären Ordner, ohne modale Dialoge.
void digiAblageTest(Hauptfenster &f)
{
    QTemporaryDir ordner;
    auto v = demoVeranstaltung();
    auto &t = v.turniere[0];
    t.runden.resize(1);
    for (auto &tanz : t.runden.front().wertungen)
        for (auto &paar : tanz)
            std::ranges::fill(paar, 0);
    t.ablauf.schritt = Ablaufschritt::Wertung;
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.runde = 0;
    const QString pfad = ordner.filePath(QStringLiteral("digi-neustart.json"));
    QString fehler;
    f.schliesseDatei();
    if (!speichere(v, pfad, &fehler) || !f.oeffneVeranstaltungsdatei(pfad, &fehler)) {
        pruefe(false, QStringLiteral("Digi-Ablage: Veranstaltungsdatei öffnen %1").arg(fehler));
        return;
    }
    auto &d = f.server().digi();
    pruefe(QFile::exists(DigiDienst::begleitdatei(pfad, QStringLiteral("digi")))
               && QFile::exists(DigiDienst::begleitdatei(pfad, QStringLiteral("digiprotokoll"))),
           QStringLiteral("Digi-Ablage: .digi und .digiprotokoll neben der Veranstaltungsdatei"));
    const QString id = d.gibFrei(t.id, 0);
    const int wr1 = t.wertungsrichterIds[0], wr2 = t.wertungsrichterIds[1];
    const QString pin1 = d.pin(wr1);
    const auto &r = t.runden.front();
    QJsonArray voll, teil;
    for (const auto &tanz : r.wertungen) {
        QJsonArray kreuze, leer;
        for (int i = 0; i < static_cast<int>(tanz.size()); ++i) {
            kreuze.append(i < r.zuQualifizieren ? 1 : 0);
            leer.append(i == 0 ? 1 : 0);
        }
        voll.append(kreuze);
        teil.append(leer);
    }
    const QString s1 = d.anmelden({{"pin", pin1}, {"geraet", "Selbsttest-1"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
    const QString s2 = d.anmelden({{"pin", d.pin(wr2)}, {"geraet", "Selbsttest-2"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
    d.speichereEntwurf(s1, id, {{"werte", teil}, {"revision", 4}});
    pruefe(!id.isEmpty() && d.sendeAb(s2, id, {{"werte", voll}, {"revision", 1}, {"bestaetigt", true}}).status == 200,
           QStringLiteral("Digi-Ablage: Entwurf und Abgabe angenommen"));
    warte();

    // WR-PIN-Liste und Protokoll: nur über die Vorschau.
    QList<QList<Dokument>> vorschauen;
    vorschauAbfangen() = [&](const QList<Dokument> &dok) { vorschauen << dok; };
    auto *tf = f.oeffneTurnierfenster(0);
    auto *seite = tf ? tf->findChild<DigiSeite *>() : nullptr;
    const auto klick = [](QWidget *w, const QString &text) {
        for (auto *b : w->findChildren<QPushButton *>())
            if (b->text() == text && b->isEnabled()) {
                b->click();
                return true;
            }
        return false;
    };
    if (seite)
        seite->zeigeEinrichtung(0);
    bool pinGedruckt = false;
    if (seite && klick(seite, QStringLiteral("WR-PIN-Liste drucken …")) && vorschauen.size() == 1)
        for (const FreieSeite &blatt : vorschauen.first().first().freieSeiten)
            for (const FreiesFeld &feld : blatt.felder)
                pinGedruckt = pinGedruckt || QString(feld.text).remove(QLatin1Char(0x20)) == pin1;
    pruefe(pinGedruckt && vorschauen.first().first().liste == QStringLiteral("WR-PIN-Liste"),
           QStringLiteral("WR-PIN-Liste mit PIN und QR-Code über die Vorschau"));
    auto *dialog = seite && klick(seite, QStringLiteral("Protokoll …")) ? seite->findChild<QDialog *>("digiProtokoll") : nullptr;
    auto *tabelle = dialog ? dialog->findChild<QTableWidget *>("digiProtokollTabelle") : nullptr;
    pruefe(tabelle && tabelle->rowCount() > 0 && klick(dialog, QStringLiteral("Drucken …")) && vorschauen.size() == 2
               && vorschauen.last().first().liste == QStringLiteral("Protokoll der digitalen Wertung"),
           QStringLiteral("Digis einrichten: Protokoll mit Filter, Druck je Runde über die Vorschau"));
    if (dialog)
        dialog->close();
    vorschauAbfangen() = nullptr;
    f.schliesseTurnierfenster();

    // „Neustart“: Veranstaltung schließen und wieder öffnen.
    const QString kopie = ordner.filePath(QStringLiteral("ohne-abgabe.json"));
    speichere(v, kopie); // Modellstand vor der Abgabe (für den Absturzfall unten)
    f.schliesseDatei();
    f.setzeVeranstaltung(Veranstaltung{});
    pruefe(d.freigaben().isEmpty() && d.ablagePfad().isEmpty(), QStringLiteral("Digi-Ablage: Wechsel löst den Zustand"));
    pruefe(f.oeffneVeranstaltungsdatei(pfad, &fehler) && d.pin(wr1) == pin1 && d.freigaben().size() == 1
               && d.freigaben().first().id == id && d.bogen(t.id, 0, wr1) && d.bogen(t.id, 0, wr1)->revision == 4
               && d.auftrag(s1, -1, -1).status == 200,
           QStringLiteral("Digi-Zustand nach Wiederöffnen da (PIN, Freigabe-ID, Entwurf, Sitzung)"));
    pruefe(d.pruefeProtokoll().ok, QStringLiteral("Protokoll der digitalen Wertung: Kette intakt (%1)").arg(d.pruefeProtokoll().text));

    // Absturz zwischen Quittung und Speichern der Veranstaltungsdatei:
    // Modelldatei ohne die Abgabe, Digi-Zustand mit ihr → nachgeholt.
    f.schliesseDatei();
    f.setzeVeranstaltung(Veranstaltung{});
    QFile::remove(pfad);
    QFile::copy(kopie, pfad);
    pruefe(f.oeffneVeranstaltungsdatei(pfad, &fehler)
               && std::ranges::count(f.veranstaltung().turniere.front().runden.front().erfassteZettel, wr2) == 1,
           QStringLiteral("Abgesendeter Digi-Bogen nach Absturz ins Modell nachgeholt"));
    f.schliesseDatei();
    f.setzeVeranstaltung(Veranstaltung{});
}

void checkinTest(Hauptfenster &f, const QString &bildPfad)
{
    Veranstaltung v = demoVeranstaltung();
    for (auto &t : v.turniere) {
        t.runden.clear();
        for (auto &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Offen;
    }
    v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
    {
        PaarCheckinDialog d(v, {}, 3);
        pruefe(d.nachmelden(1) && !meldungVon(v.turniere[1], 3),
               QStringLiteral("Check-in: Nachmeldung bleibt bis Speichern ein Entwurf"));
        d.reject();
    }
    pruefe(!meldungVon(v.turniere[1], 3) && meldungVon(v.turniere[0], 3)->anwesenheit == Anwesenheit::Offen,
           QStringLiteral("Check-in: Abbrechen verwirft Nachmeldung und Anwesenheit"));
    {
        PaarCheckinDialog d(v, {}, 3);
        QString fehler;
        const bool ok = d.nachmelden(1, &fehler, Sonderstart::Aufsteiger) && d.speichere(&fehler);
        pruefe(ok && meldungVon(v.turniere[0], 3)->anwesenheit == Anwesenheit::Anwesend
                   && meldungVon(v.turniere[1], 3) && meldungVon(v.turniere[1], 3)->status == Meldestatus::Nachgemeldet
                   && d.startnummernDokumente().size() == 1,
               QStringLiteral("Check-in: Speichern übernimmt beide Meldungen, einheitliche Nummer nur einmal %1").arg(fehler));
        // Sonderstart (Aufsteiger) wird übernommen und steht in der Startliste.
        const Dokument sl = startliste(v, 1);
        bool inListe = false;
        for (const auto &ab : sl.abschnitte)
            for (const auto &z : ab.zeilen)
                for (const auto &zelle : z.zellen)
                    inListe = inListe || zelle.contains(QStringLiteral("Aufsteiger"));
        pruefe(meldungVon(v.turniere[1], 3)->sonderstart == Sonderstart::Aufsteiger && inListe,
               QStringLiteral("Check-in: Nachmeldung als Aufsteiger, Vermerk in der Startliste"));
    }
    {
        PaarCheckinDialog d(v, {}, 1);
        // Änderung aus einem anderen Fenster nach dem Öffnen des Dialogs.
        meldungVon(v.turniere[1], 1)->anwesenheit = Anwesenheit::FehltEntschuldigt;
        QString fehler;
        pruefe(!d.speichere(&fehler) && !fehler.isEmpty()
                   && meldungVon(v.turniere[0], 1)->anwesenheit == Anwesenheit::Offen,
               QStringLiteral("Check-in: abgelehnte Übernahme ändert auch die erste Meldung nicht"));
    }
    {
        PaarCheckinDialog d(v, {}, 2);
        std::swap(v.turniere[0], v.turniere[1]);
        QString fehler;
        pruefe(!d.speichere(&fehler) && !fehler.isEmpty(),
               QStringLiteral("Check-in: zwischenzeitlich umsortierte Turniere werden nicht verwechselt"));
        std::swap(v.turniere[0], v.turniere[1]);
    }
    int aenderungen = 0, vorschauen = 0;
    CheckinFenster c(v, [&] { ++aenderungen; }, [&](const QList<Dokument> &docs) {
        if (docs.size() == 1 && docs.first().fehler.isEmpty())
            ++vorschauen;
    });
    c.setzeBereich({"", 0});
    c.suchfeld()->setText(QStringLiteral("Berger"));
    pruefe(c.treffer()->rowCount() == 1 && c.treffer()->item(0, 0)->text() == QStringLiteral("11"),
           QStringLiteral("Check-in: Namenssuche im gewählten Turnier"));
    c.setzeDialogErsatz([](PaarCheckinDialog &d) {
        for (auto *b : d.findChildren<QPushButton *>())
            if (b->text().startsWith(QStringLiteral("Speichern und Startnummer"))) {
                b->click();
                return d.result() == QDialog::Accepted;
            }
        return false;
    });
    c.oeffnePaar(1);
    pruefe(aenderungen == 1 && vorschauen == 1
               && meldungVon(v.turniere[0], 1)->anwesenheit == Anwesenheit::Anwesend,
           QStringLiteral("Check-in: Speichern und Drucken öffnet genau eine Vorschau"));
    c.setzeDialogErsatz([](PaarCheckinDialog &) { return false; });
    c.oeffnePaar(2);
    pruefe(aenderungen == 1 && vorschauen == 1,
           QStringLiteral("Check-in: abgebrochener Paar-Dialog löst weder Änderung noch Vorschau aus"));
    std::swap(v.turniere[0], v.turniere[1]);
    c.aktualisiere();
    pruefe(c.bereichWahl()->currentData().toStringList().value(1) == QStringLiteral("1")
               && c.treffer()->rowCount() == 1,
           QStringLiteral("Check-in: Arbeitsbereich und Suchtext bleiben beim Umsortieren erhalten"));
    std::swap(v.turniere[0], v.turniere[1]);

    f.setzeVeranstaltung(v);
    QAction *checkinAktion = nullptr;
    for (auto *menue : f.menuBar()->actions())
        if (menue->menu())
            for (auto *a : menue->menu()->actions())
                if (!checkinAktion && a->text().contains(QStringLiteral("Check-in")) // „Fenster“ nennt auch das offene Fenster
                    && !a->text().contains(QStringLiteral("Liste"))     // nicht die Druckliste mit Codes
                    && !a->text().contains(QStringLiteral("Check-in-Ter")) // nicht das Self-Service-Terminal
                    && !a->text().contains(QStringLiteral("Rechner")))   // nicht der Check-in-Platz (Menü „Netzwerk“)
                    checkinAktion = a;
    if (checkinAktion)
        checkinAktion->trigger();
    QPointer<CheckinFenster> offen = f.findChild<CheckinFenster *>();
    pruefe(checkinAktion && offen && offen->isVisible() && !offen->isModal()
               && f.oeffneCheckin(0) == offen && offen->bereichWahl()->currentText().startsWith(QStringLiteral("Turnier:")),
           QStringLiteral("Check-in: Menü öffnet ein wiederverwendetes, nicht modales Fenster"));
    if (offen && !bildPfad.isEmpty()) {
        warte();
        const QString pfad = QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-checkin.png"));
        pruefe(offen->grab().save(pfad), QStringLiteral("Bildschirmfoto %1").arg(pfad));
    }
    f.setzeVeranstaltung(demoVeranstaltung());
    warte();
    pruefe(!offen || !offen->isVisible(), QStringLiteral("Veranstaltungswechsel schließt den Check-in"));
}

// HTML-Export und ESV-Datei: Dialoge über den Ersatz von fuehreAus() bedienen,
// in temporäre Ordner schreiben, Ergebnis prüfen. Gemerkte Einstellungen des
// Nutzers werden vorher gesichert und danach wiederhergestellt.
void exportTest(Hauptfenster &f, const QString &bildPfad)
{
    QSettings einstellungen;
    QHash<QString, QVariant> gesichert;
    for (const QString &k : einstellungen.allKeys())
        if (k.startsWith(QStringLiteral("htmlExport/")) || k.startsWith(QStringLiteral("esvExport/")))
            gesichert.insert(k, einstellungen.value(k));
    const auto alterErsatz = druckoptionenAbfangen();
    const ExportErsatz alterExportErsatz = exportErsatz();
    QTemporaryDir tmp;
    const auto foto = [&](QDialog &d, const QString &name) {
        if (bildPfad.isEmpty())
            return;
        d.show();
        warte();
        const QString pfad = QFileInfo(bildPfad).dir().filePath(name);
        pruefe(d.grab().save(pfad), QStringLiteral("Bildschirmfoto %1").arg(pfad));
        d.hide();
    };

    Veranstaltung v = demoVeranstaltung();
    f.setzeVeranstaltung(v);
    f.zeigeSeite(Seitenart::Veranstaltung, -1);
    warte();
    // Menüpunkte vorhanden
    QStringList menuepunkte;
    for (QAction *m : f.menuBar()->actions())
        if (m->menu())
            for (QAction *a : m->menu()->actions())
                menuepunkte << a->text().remove(QLatin1Char('&'));
    for (const QString &punkt : {QStringLiteral("Ergebnisse als Webseiten exportieren …"),
                                 QStringLiteral("ESV-Ergebnisdatei speichern …"),
                                 QStringLiteral("ESV-Ausfallmeldung speichern …")})
        pruefe(menuepunkte.contains(punkt), QStringLiteral("Menüpunkt „%1“").arg(punkt));

    // HTML-Export, ganze Veranstaltung
    const QString htmlOrdner = tmp.filePath(QStringLiteral("html"));
    int htmlDialoge = 0;
    druckoptionenAbfangen() = [&](QDialog &d) {
        auto *h = dynamic_cast<HtmlExportDialog *>(&d);
        if (!h)
            return true;
        ++htmlDialoge;
        h->setzeZielordner(htmlOrdner);
        h->umfangWahl()->setCurrentIndex(h->umfangWahl()->findData(static_cast<int>(HtmlUmfang::Veranstaltung)));
        const bool ok = h->exportiere();
        pruefe(ok && h->ergebnis().fehler.isEmpty(),
               QStringLiteral("HTML-Export: %1 Dateien, Fehler: %2")
                   .arg(h->ergebnis().dateien.size())
                   .arg(h->ergebnis().fehler.join(QStringLiteral("; "))));
        pruefe(QFileInfo::exists(QDir(htmlOrdner).filePath(QStringLiteral("index.html"))), QStringLiteral("index.html geschrieben"));
        pruefe(QFileInfo::exists(QDir(htmlOrdner).filePath(htmlTurnierDatei(f.veranstaltung().turniere.front()))),
               QStringLiteral("Turnierseite geschrieben"));
        pruefe(h->bericht()->toPlainText().contains(QStringLiteral("Export abgeschlossen")),
               QStringLiteral("HTML-Export: Ergebnis im Dialog angezeigt"));
        foto(*h, QStringLiteral("oberflaeche-html-export.png"));
        // „Was erscheint wann“: Schalter wirken auf den Export und werden je Veranstaltung gemerkt.
        QCheckBox *startlisteLaufend = h->phasenSchalter(1, 1);
        pruefe(startlisteLaufend && !h->phasenSchalter(2, 0) && !h->phasenSchalter(4, 1)
                   && htmlPhasenText(h->optionen().phasen) == htmlPhasenText({}) && h->optionen().ergebnisErstNachAbschluss,
               QStringLiteral("HTML-Export: Tabelle „was erscheint wann“ mit den Vorgaben"));
        startlisteLaufend->setChecked(false);
        h->endeWahl()->setCurrentIndex(0);
        {
            Veranstaltung kopie = f.veranstaltung();
            kopie.kennung = "selbsttest-phasen-" + std::to_string(QCoreApplication::applicationPid());
            ExportEinstellungen e;
            e.ordner = htmlOrdner;
            e.optionen = h->optionen();
            speichereExportEinstellungen(kopie, e);
            const HtmlExportDialog wieder(kopie, -1);
            const HtmlExportOptionen o = wieder.optionen();
            pruefe(!o.phasen.startliste[1] && o.phasen.startliste[0] && !o.ergebnisErstNachAbschluss, QStringLiteral("HTML-Export: Inhalte je Phase bleiben gemerkt"));
            QSettings().remove(QStringLiteral("htmlExport/veranstaltung/%1").arg(QString::fromStdString(kopie.kennung)));
        }
        startlisteLaufend->setChecked(true);
        h->endeWahl()->setCurrentIndex(1);
        return true;
    };
    f.oeffneHtmlExport(-1);
    pruefe(htmlDialoge == 1, QStringLiteral("HTML-Export-Dialog über das Menü geöffnet"));

    // Fremder, nicht leerer Ordner: Rückfrage; abgelehnt = kein Export
    const QString fremd = tmp.filePath(QStringLiteral("fremd"));
    QDir().mkpath(fremd);
    {
        QFile x(QDir(fremd).filePath(QStringLiteral("eigene-notiz.txt")));
        pruefe(x.open(QIODevice::WriteOnly) && x.write("fremd") == 5, QStringLiteral("Fremde Datei angelegt"));
    }
    int rueckfragen = 0;
    exportErsatz().rueckfrage = [&](const QString &, const QString &) {
        ++rueckfragen;
        return false;
    };
    {
        HtmlExportDialog h(f.veranstaltung(), -1);
        h.setzeZielordner(fremd);
        pruefe(!h.exportiere() && rueckfragen == 1 && !QFileInfo::exists(QDir(fremd).filePath(QStringLiteral("index.html"))),
               QStringLiteral("HTML-Export: Warnung bei fremdem Ordner, abgelehnt"));
        rueckfragen = 0;
        h.setzeZielordner(htmlOrdner);
        pruefe(h.exportiere() && rueckfragen == 0, QStringLiteral("HTML-Export: eigener Ordner ohne Warnung"));
    }

    // Ablauf, Turnierende: Knopf öffnet denselben Dialog mit „dieses Turnier“
    {
        TurnierFenster *tf = f.oeffneTurnierfenster(0);
        AblaufSeite *a = tf->ablauf();
        bool turnierUmfang = false;
        druckoptionenAbfangen() = [&](QDialog &d) {
            if (auto *h = dynamic_cast<HtmlExportDialog *>(&d))
                turnierUmfang = h->optionen().umfang == HtmlUmfang::Turnier
                                && h->optionen().turnierId == f.veranstaltung().turniere.front().id;
            return true;
        };
        if (auto *web = a->findChild<QPushButton *>(QStringLiteral("webseitenTurnier")))
            web->click();
        pruefe(turnierUmfang, QStringLiteral("Ablauf: Knopf „Webseiten …“ öffnet Export mit Umfang dieses Turnier"));
        bool esvOffen = false;
        druckoptionenAbfangen() = [&](QDialog &d) {
            esvOffen = dynamic_cast<EsvDialog *>(&d) != nullptr;
            return true;
        };
        a->esvKnopf()->click();
        pruefe(esvOffen, QStringLiteral("Ablauf: ESV-Knopf öffnet den ESV-Dialog"));

        // Ablaufplan (2026-12-21): Knopf der Ablaufseite öffnet den Plan des Turniers,
        // Drucken nur über die Vorschau.
        if (auto *aktion = a->findChild<QPushButton *>(QStringLiteral("ablaufplanTurnier")))
            aktion->click();
        auto *plan = a->findChild<AblaufplanAnsicht *>();
        bool planGedruckt = false;
        if (plan) {
            const double vorher = plan->zoom();
            plan->vergroessern();
            const bool zoomt = plan->zoom() > vorher;
            QList<Dokument> gezeigt;
            auto alteVorschau = vorschauAbfangen();
            vorschauAbfangen() = [&](const QList<Dokument> &d) { gezeigt << d; };
            plan->drucken();
            vorschauAbfangen() = alteVorschau;
            planGedruckt = zoomt && gezeigt.size() == 1 && gezeigt.front().kennung == QStringLiteral("ablaufplan");
        }
        pruefe(plan && !plan->plan().knoten.empty() && plan->plan().fehler.empty() && planGedruckt,
               QStringLiteral("Ablauf: Ablaufplan des Turniers gezeichnet, Zoom, Druck über die Vorschau"));
        if (plan)
            plan->close();
        // Regelwerksansicht: alle Fassungen und Arten zeichnen ohne Fehler
        {
            AblaufplanAnsicht r("DTV", tsoFassung(f.veranstaltung()), nullptr);
            bool alle = r.artauswahl()->count() > 0;
            for (int i = 0; i < r.fassungsauswahl()->count(); ++i) {
                r.fassungsauswahl()->setCurrentIndex(i);
                r.fassungsauswahl()->activated(i);
                for (int k = 0; k < r.artauswahl()->count(); ++k) {
                    r.artauswahl()->setCurrentIndex(k);
                    r.artauswahl()->activated(k);
                    alle = alle && r.plan().fehler.empty() && !r.plan().knoten.empty();
                }
            }
            // Übersicht: jede Zeile öffnet ihren Plan
            bool zeilen = r.uebersicht()->topLevelItemCount() == r.fassungsauswahl()->count();
            for (int i = 0; i < r.uebersicht()->topLevelItemCount(); ++i)
                for (int k = 0; k < r.uebersicht()->topLevelItem(i)->childCount(); ++k) {
                    QTreeWidgetItem *z = r.uebersicht()->topLevelItem(i)->child(k);
                    r.oeffnePlan(z);
                    zeilen = zeilen && z->childCount() > 0 && r.fassungsauswahl()->currentIndex() == i
                             && r.artauswahl()->currentIndex() == k && r.plan().fehler.empty();
                }
            pruefe(zeilen, QStringLiteral("Ablaufübersicht: alle Fassungen und Abläufe, jede Zeile öffnet ihren Plan"));
            pruefe(alle, QStringLiteral("Ablaufplan: jede Wettbewerbsart jeder angemeldeten Fassung gezeichnet"));
        }
        tf->close();
        warte();
    }

    ablaufuebersichtTest(bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });

    // ESV-Ergebnisdatei
    const QString esvOrdner = tmp.filePath(QStringLiteral("esv"));
    QDir().mkpath(esvOrdner);
    {
        bool gesehen = false;
        druckoptionenAbfangen() = [&](QDialog &d) {
            auto *e = dynamic_cast<EsvDialog *>(&d);
            if (!e)
                return true;
            gesehen = true;
            pruefe(e->befundListe()->count() > 0, QStringLiteral("ESV: Befunde angezeigt (%1)").arg(e->befunde().size()));
            if (e->hatFehler()) {
                pruefe(!e->speichere(QDir(esvOrdner).filePath(QStringLiteral("gesperrt.json"))),
                       QStringLiteral("ESV: bei Fehlern ohne „trotzdem“ gesperrt"));
                e->setzeTrotzdem(true);
            }
            exportErsatz().dateiwahl = [&](const QString &vorschlag) {
                return QDir(esvOrdner).filePath(QFileInfo(vorschlag).fileName());
            };
            const bool ok = e->speichere();
            pruefe(ok && QFileInfo(e->gespeichert()).fileName().startsWith(QStringLiteral("ergebnis-")),
                   QStringLiteral("ESV: gespeichert als %1").arg(QFileInfo(e->gespeichert()).fileName()));
            QFile datei(e->gespeichert());
            pruefe(datei.open(QIODevice::ReadOnly), QStringLiteral("ESV: Datei lesbar"));
            const QByteArray bytes = datei.readAll();
            QJsonParseError fehler;
            QJsonDocument::fromJson(bytes, &fehler);
            pruefe(fehler.error == QJsonParseError::NoError && !bytes.isEmpty(), QStringLiteral("ESV: JSON parst"));
            const esv::Ergebnisdatei soll = esv::erzeugeErgebnis(f.veranstaltung(), 0);
            pruefe(bytes == soll.daten, QStringLiteral("ESV: Bytes unverändert gespeichert"));
            foto(*e, QStringLiteral("oberflaeche-esv.png"));
            return true;
        };
        f.oeffneEsvDatei(0, false);
        pruefe(gesehen, QStringLiteral("ESV: Dialog geöffnet"));
    }
    esvNetzTest(f.veranstaltung(), [](bool ok, const QString &was) { pruefe(ok, was); });

    // Statuszeile: Turnier mit ESV-Nummer, aber keine Programmlizenz zum Senden
    {
        const auto alteLizenz = exportErsatz().lizenz;
        bool frei = false;
        exportErsatz().lizenz = [&](const QDate &) {
            return frei ? Lizenzpruefung{Lizenzbefund::Gueltig, {QStringLiteral("x"), {QStringLiteral("dtv")}, QDate(2026, 1, 1), {}}}
                        : Lizenzpruefung{};
        };
        auto *knopf = f.findChild<QPushButton *>(QStringLiteral("programmlizenzKnopf"));
        Veranstaltung va = demoVeranstaltung();
        f.setzeVeranstaltung(va);
        const bool ohneNummer = knopf && knopf->isHidden();
        va.turniere[1].turnierNummer = "5102";
        f.setzeVeranstaltung(va);
        const bool fehlt = knopf && !knopf->isHidden();
        frei = true;
        f.setzeVeranstaltung(va);
        pruefe(ohneNummer && fehlt && knopf->isHidden(), QStringLiteral("Programmlizenz: Hinweis in der Statuszeile nur bei ESV-Nummer ohne Lizenz"));
        exportErsatz().lizenz = alteLizenz;
    }

    // ESV-Ausfallmeldung
    {
        Veranstaltung va = demoVeranstaltung();
        va.turniere[1].ablauf.zustand = Ablaufzustand::Ausgefallen;
        f.setzeVeranstaltung(va);
        bool ok = false;
        druckoptionenAbfangen() = [&](QDialog &d) {
            auto *e = dynamic_cast<EsvDialog *>(&d);
            if (!e)
                return true;
            e->setzeTrotzdem(true);
            exportErsatz().dateiwahl = [&](const QString &vorschlag) {
                return QDir(esvOrdner).filePath(QFileInfo(vorschlag).fileName());
            };
            if (e->speichere()) {
                QFile datei(e->gespeichert());
                const bool lesbar = datei.open(QIODevice::ReadOnly);
                QJsonParseError fehler;
                QJsonDocument::fromJson(datei.readAll(), &fehler);
                ok = lesbar && fehler.error == QJsonParseError::NoError
                     && QFileInfo(e->gespeichert()).fileName().startsWith(QStringLiteral("ausfall-"));
            }
            return true;
        };
        f.oeffneEsvDatei(1, true);
        pruefe(ok, QStringLiteral("ESV-Ausfallmeldung gespeichert, JSON parst"));
    }

    druckoptionenAbfangen() = alterErsatz;
    exportErsatz() = alterExportErsatz;
    for (const QString &k : einstellungen.allKeys())
        if (k.startsWith(QStringLiteral("htmlExport/")) || k.startsWith(QStringLiteral("esvExport/")))
            einstellungen.remove(k);
    for (auto it = gesichert.cbegin(); it != gesichert.cend(); ++it)
        einstellungen.setValue(it.key(), it.value());
}

// Roter Warnkasten vor dem Start und Druckknöpfe je Unterlage (Schritt „Prüfung“).
// Stellt den Ausgangszustand wieder her.
void startwarnungTest(Hauptfenster &f, AblaufSeite *a, const std::function<void(const QString &)> &bild)
{
    Veranstaltung &v = const_cast<Veranstaltung &>(f.veranstaltung()); // Test greift direkt ins Modell
    const Turnier &t = v.turniere.front();
    const auto alterCheckin = v.wrCheckin;
    const auto alteWr = v.wertungsrichter;
    auto zustand = [a] { return a->startwarnung()->property("zustand").toString(); };
    auto text = [a] { return a->startwarnung()->text(); };
    v.wrCheckin.clear();
    a->auffrischen();
    pruefe(zustand() == QStringLiteral("wartet") && a->wrEincheckenKnopf()->isVisibleTo(a),
           QStringLiteral("Startwarnung: WR-Check-in noch nicht genutzt → ruhiger Hinweis (%1)").arg(text()));
    for (std::size_t i = 1; i < t.wertungsrichterIds.size(); ++i)
        checkeWrEin(v, t.wertungsrichterIds[i], t.datum, WrAnwesenheit::Anwesend, "2026-12-19T09:00:00");
    // Zwei aus demselben Verein wie ein startendes Paar
    std::string verein;
    for (const Meldung &m : t.meldungen)
        if (const Starter *s = findeStarter(v, m.starterId); s && verein.empty())
            verein = s->verein.name;
    for (Wertungsrichter &w : v.wertungsrichter)
        if (w.id == t.wertungsrichterIds[0] || w.id == t.wertungsrichterIds[1])
            w.verein.name = verein;
    a->auffrischen();
    pruefe(!verein.empty() && zustand() == QStringLiteral("alarm") && text().contains(QStringLiteral("D 8.3.3"))
               && text().contains(QStringLiteral("Noch nicht als anwesend eingecheckt"))
               && !a->hinweise()->text().contains(QStringLiteral("D 8.3.3")) && a->weiterKnopf()->isEnabled(),
           QStringLiteral("Startwarnung: fehlender WR und zwei WR eines Vereins rot, einmal, ohne Sperre (%1)").arg(text()));
    {
        const auto gericht = a->findChildren<QPushButton *>();
        const bool abhilfe = std::any_of(gericht.begin(), gericht.end(), [](const QPushButton *b) {
            return b->text() == QStringLiteral("Wertungsgericht ändern …") && b->property("hauptaktion").toBool();
        });
        pruefe(abhilfe && !a->weiterKnopf()->property("hauptaktion").toBool() && a->weiterKnopf()->text() == QStringLiteral("Trotzdem beginnen ›"),
               QStringLiteral("Startwarnung: bei einem Verstoß ist „Wertungsgericht ändern …“ die Hauptaktion, nicht „Trotzdem beginnen“"));
    }
    bild(QStringLiteral("startwarnung"));
    v.wertungsrichter = alteWr;
    checkeWrEin(v, t.wertungsrichterIds[0], t.datum, WrAnwesenheit::Anwesend, "2026-12-19T09:00:00");
    a->auffrischen();
    pruefe(!a->startwarnung()->isVisibleTo(a) && !a->wrEincheckenKnopf()->isVisibleTo(a),
           QStringLiteral("Startwarnung: alles in Ordnung → Kasten weg (%1)").arg(text()));
    // Rückmeldung aus der Praxis (2027-01-01): Wertungsrichter beim Turnierstart einchecken wie die Paare, per
    // Auswahl auf der Seite. Die Warnung ist sofort weg, das Check-in-Fenster zeigt denselben Stand.
    {
        v.wrCheckin.clear();
        a->auffrischen();
        WrAnwesenheitsliste *l = a->wrListe(Ablaufschritt::Pruefung);
        const auto stand = [&](std::size_t i) { return wrAnwesenheit(v, t.wertungsrichterIds[i], t.datum); };
        const auto waehle = [&](std::size_t i, WrAnwesenheit z) {
            QComboBox *c = l->auswahl(t.wertungsrichterIds[i]);
            c->setCurrentIndex(c->findData(static_cast<int>(z)));
            emit c->activated(c->currentIndex());
        };
        const bool liste = l->isVisibleTo(a) && std::all_of(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), [&](int id) {
            return l->auswahl(id) && l->auswahl(id)->isEnabled() && l->auswahl(id)->currentData().toInt() == static_cast<int>(WrAnwesenheit::Offen);
        });
        bild(QStringLiteral("wr-auswahl-offen"));
        QComboBox *feld = l->auswahl(t.wertungsrichterIds[0]);
        waehle(0, WrAnwesenheit::Abgemeldet);
        const bool ab = stand(0) == WrAnwesenheit::Abgemeldet && text().contains(QStringLiteral("Noch nicht als anwesend eingecheckt"));
        l->alleKnopf()->click(); // nur die offenen, der abgemeldete bleibt
        const bool rest = stand(0) == WrAnwesenheit::Abgemeldet && stand(1) == WrAnwesenheit::Anwesend && a->startwarnung()->isVisibleTo(a)
                          && !l->alleKnopf()->isEnabled();
        waehle(0, WrAnwesenheit::Anwesend);
        pruefe(liste && ab && rest && stand(0) == WrAnwesenheit::Anwesend && !a->startwarnung()->isVisibleTo(a)
                   && feld == l->auswahl(t.wertungsrichterIds[0]),
               QStringLiteral("Prüfung: Wertungsrichter per Auswahl eingecheckt, Warnung sofort weg (%1/%2/%3)").arg(liste).arg(ab).arg(rest));
        a->setzeNurAnsicht(true);
        const bool gesperrt = !l->auswahl(t.wertungsrichterIds[0])->isEnabled() && !l->alleKnopf()->isEnabled();
        a->setzeNurAnsicht(false);
        pruefe(gesperrt && l->auswahl(t.wertungsrichterIds[0])->isEnabled(), QStringLiteral("Prüfung: Nur Ansicht sperrt die Auswahl der Wertungsrichter"));
        // Im Check-in der Paare nur, wenn noch jemand fehlt; danach bleibt die Liste stehen, ein Fehlgriff lässt sich berichtigen.
        auto &ablauf = v.turniere.front().ablauf;
        const Ablaufschritt schritt = ablauf.schritt;
        ablauf.schritt = Ablaufschritt::Checkin;
        a->zeige(0);
        WrAnwesenheitsliste *c = a->wrListe(Ablaufschritt::Checkin);
        const bool weg = !c->isVisibleTo(a);
        v.wrCheckin.clear();
        a->zeige(0);
        const bool da = c->isVisibleTo(a);
        bild(QStringLiteral("wr-auswahl-checkin"));
        c->alleKnopf()->click();
        warte();
        pruefe(weg && da && c->isVisibleTo(a) && stand(0) == WrAnwesenheit::Anwesend && !a->startwarnung()->isVisibleTo(a),
               QStringLiteral("Check-in: Auswahl der Wertungsrichter nur, wenn jemand fehlt (%1/%2)").arg(weg).arg(da));
        ablauf.schritt = schritt;
        a->zeige(0);
    }
    v.wrCheckin = alterCheckin;
    a->auffrischen();
    // Je Unterlage ein Knopf, ein Klick öffnet die Vorschau
    QList<Dokument> gezeigt;
    const auto vorher = vorschauAbfangen();
    vorschauAbfangen() = [&gezeigt](const QList<Dokument> &d) { gezeigt = d; };
    const QList<QPushButton *> knoepfe = a->unterlagenKnoepfe();
    const QList<QPushButton *> ansehen = a->unterlagenKnoepfe(Vorschauweg::Ansehen);
    if (!knoepfe.isEmpty())
        knoepfe.first()->click();
    warte();
    // Rückmeldung aus der Praxis (2027-01-01): neben „Drucken“ auch „Vorschau“ je Liste. Beide Wege öffnen die
    // Vorschau, ohne sie geht nichts an den Drucker; nur der Druckknopf wählt dort „Drucken …“ vor.
    vorschauAbfangen() = nullptr;
    const auto oeffnet = [&](QPushButton *k, bool drucken) {
        bool offen = false, vorgewaehlt = false;
        QTimer::singleShot(300, a, [&] {
            if (auto *v = qobject_cast<Vorschau *>(QApplication::activeModalWidget())) {
                offen = v->isVisible() && v->dokumente().size() == 1 && v->dokumente().first().liste == listenName(Liste::Startliste);
                vorgewaehlt = v->druckenVorgewaehlt();
                v->reject();
            }
        });
        k->click();
        QElapsedTimer uhr;
        for (uhr.start(); !offen && uhr.elapsed() < 5000;)
            warte();
        return offen && vorgewaehlt == drucken;
    };
    pruefe(ansehen.size() == knoepfe.size() && !knoepfe.isEmpty() && oeffnet(ansehen.first(), false) && oeffnet(knoepfe.first(), true),
           QStringLiteral("Unterlagen: „Vorschau“ und „Drucken“ öffnen die Vorschau, nur „Drucken“ mit vorgewähltem Druck"));
    bool paare = !ansehen.isEmpty() && ansehen.size() == knoepfe.size();
    for (qsizetype i = 0; paare && i < ansehen.size(); ++i)
        paare = ansehen[i]->y() == knoepfe[i]->y() && ansehen[i]->geometry().right() < knoepfe[i]->x()
                && ansehen[i]->accessibleName() == QStringLiteral("Vorschau: ") + a->unterlagen()[i].name
                && knoepfe[i]->accessibleName() == QStringLiteral("Drucken: ") + a->unterlagen()[i].name;
    pruefe(paare, QStringLiteral("Unterlagen: je Zeile links „Vorschau“, rechts „Drucken“, mit dem Namen der Liste"));
    vorschauAbfangen() = vorher;
    pruefe(knoepfe.size() == a->unterlagen().size() && gezeigt.size() == 1
               && std::all_of(knoepfe.begin(), knoepfe.end(), [&](const QPushButton *b) {
                      return b->text().isEmpty() && !b->accessibleName().isEmpty() && b->width() == b->height() && b->x() == knoepfe.first()->x();
                  })
               && gezeigt.first().liste == listenName(Liste::Startliste),
           QStringLiteral("Ablauf: alle %1 Unterlagen als Knopf, Klick öffnet die Vorschau").arg(knoepfe.size()));
    bool frei = knoepfe.size() > 1;
    for (int i = 1; i < knoepfe.size(); ++i)
        frei = frei && knoepfe[i]->y() >= knoepfe[i - 1]->y() + knoepfe[i - 1]->height() + abstand::kEng;
    pruefe(frei, QStringLiteral("Ablauf: Druckknöpfe der Unterlagen liegen mit Abstand untereinander"));
}

// Auswahl über den Unterlagen und Druckeinstellungen: aus dem laufenden Schritt heraus, der Ablauf bleibt stehen.
void unterlagenWahlTest(Hauptfenster &f, AblaufSeite *a, const std::function<void(const QString &)> &bild)
{
    const auto &t = f.veranstaltung().turniere.front();
    const Druckvorgaben alt = druckvorgaben();
    const auto alteVorschau = vorschauAbfangen();
    const auto alteOptionen = druckoptionenAbfangen();
    const auto zurueck = qScopeGuard([&] {
        setzeDruckvorgaben(alt);
        vorschauAbfangen() = alteVorschau;
        druckoptionenAbfangen() = alteOptionen;
    });
    QList<Dokument> gezeigt;
    vorschauAbfangen() = [&gezeigt](const QList<Dokument> &d) { gezeigt = d; };
    QComboBox *wahl = a->unterlagenWahl();
    auto waehle = [&](int wert) {
        wahl->setCurrentIndex(wahl->findData(wert));
        emit wahl->activated(wahl->currentIndex());
        warte();
    };
    auto drucke = [&](Liste liste) {
        gezeigt.clear();
        const auto &u = a->unterlagen();
        for (qsizetype i = 0; i < u.size(); ++i)
            if (u.at(i).code == static_cast<int>(liste)) {
                a->unterlagenKnoepfe().at(i)->click();
                break;
            }
        warte();
        return gezeigt.size() == 1 ? gezeigt.first() : Dokument{};
    };
    const auto schritt = t.ablauf.schritt;
    const int runde = t.ablauf.runde;
    const auto vorher = a->unterlagen();
    pruefe(wahl->count() == 2 + static_cast<int>(t.runden.size()) && wahl->currentIndex() == 0,
           QStringLiteral("Unterlagen: Auswahl mit „Aktueller Schritt“, „Turnier gesamt“ und %1 Runden").arg(t.runden.size()));

    gezeigt.clear();
    const bool fest = a->berichtKnopf()->isVisibleTo(a);
    a->berichtKnopf()->click();
    warte();
    pruefe(fest && gezeigt.size() == 1 && gezeigt.first().liste == listenName(Liste::Turnierbericht) && gezeigt.first().fehler.isEmpty()
               && !t.ablauf.berichtErstellt && t.ablauf.schritt == schritt && t.ablauf.runde == runde,
           QStringLiteral("Unterlagen: Turnierbericht im laufenden Schritt mit einem Klick, gilt nicht als erstellt, Ablauf unverändert"));

    waehle(0);
    const Dokument los = drucke(Liste::AuslosungGruppen);
    bild(QStringLiteral("unterlagen-vorrunde"));
    pruefe(los.liste == listenName(Liste::AuslosungGruppen) && los.runde == QStringLiteral("Vorrunde") && los.fehler.isEmpty()
               && t.ablauf.schritt == schritt && t.ablauf.runde == runde,
           QStringLiteral("Unterlagen: Auslosung der Vorrunde aus der %1. Runde gedruckt, Ablauf unverändert").arg(runde + 1));
    waehle(-1);
    const auto &gesamt = a->unterlagen();
    const bool alleDa = std::all_of(gesamt.begin(), gesamt.end(), [&](const auto &u) {
        return u.code >= 1000 || nichtVerfuegbar(f.veranstaltung(), druckauftrag(static_cast<Liste>(u.code), 0, u.runde)).isEmpty();
    });
    bild(QStringLiteral("unterlagen-gesamt"));
    pruefe(alleDa && !a->berichtKnopf()->isVisibleTo(a) && drucke(Liste::Startliste).liste == listenName(Liste::Startliste),
           QStringLiteral("Unterlagen: „Turnier gesamt“ zeigt nur verfügbare Listen (%1), Startliste öffnet die Vorschau").arg(gesamt.size()));
    const bool bericht = drucke(Liste::Turnierbericht).liste == listenName(Liste::Turnierbericht);
    f.druckeListe(Liste::Turnierbericht, 0); // derselbe Vermerk über den Druckdialog
    pruefe(bericht && !t.ablauf.berichtErstellt, QStringLiteral("Unterlagen: Turnierbericht als Zwischenstand gilt nicht als erstellt"));
    a->auffrischen();
    a->zeige(0);
    pruefe(wahl->currentData().toInt() == -1, QStringLiteral("Unterlagen: Auffrischen im selben Schritt lässt die Auswahl stehen"));

    // Einstellung im Fenster ändern: gilt für die Spalte und für „Listen drucken“.
    setzeDruckvorgaben({});
    bool offen = false;
    druckoptionenAbfangen() = [&](QDialog &d) {
        if (auto *e = qobject_cast<DruckeinstellungenDialog *>(&d)) {
            offen = e->zettelJeBlatt()->currentData().toInt() == 1 && e->drucker()->currentData().toString().isEmpty();
            for (const auto &[feld, wert] : std::initializer_list<std::pair<QComboBox *, QVariant>>{
                     {e->zettelJeBlatt(), 2}, {e->reihenfolge(), true}, {e->siegerehrung(), true}}) {
                feld->setCurrentIndex(feld->findData(wert));
                emit feld->activated(feld->currentIndex());
            }
        }
        return false;
    };
    a->druckeinstellungenKnopf()->click();
    waehle(0);
    const Dokument zettel = drucke(Liste::Wertungsrichterzettel);
    const Druckauftrag auftrag = druckauftrag(Liste::Siegerehrungsliste, 0);
    DruckDialog dialog(f.veranstaltung(), 0, 0, QString());
    const Druckauftrag imDialog = dialog.auswahl().auftrag(Liste::Wertungsrichterzettel);
    pruefe(offen && zettel.zettelJeBlatt == 2 && auftrag.siegerehrungAbPlatzEins && auftrag.nachGruppen && imDialog.zettelJeBlatt == 2
               && imDialog.nachGruppen && imDialog.siegerehrungAbPlatzEins,
           QStringLiteral("Druckeinstellungen: gelten in der Spalte und in „Listen drucken“"));
    setzeDruckvorgaben({.zettelJeBlatt = 99, .drucker = QStringLiteral("Gibt es nicht")});
    {
        DruckeinstellungenDialog d;
        Vorschau v({zettel}, QStringLiteral("x.pdf"), QString());
        pruefe(druckvorgaben().zettelJeBlatt == 5 && d.drucker()->currentText().startsWith(QStringLiteral("Nicht gefunden: ")) && v.dokumente().size() == 1,
               QStringLiteral("Druckeinstellungen: fehlender Drucker wird genannt, die Vorschau geht trotzdem auf"));
    }

    waehle(-2);
    pruefe(a->unterlagen() == vorher, QStringLiteral("Unterlagen: zurück auf „Aktueller Schritt“"));
    waehle(0);
    const bool benannt = a->unterlagenKnoepfe().first()->accessibleName().startsWith(QStringLiteral("Drucken: Vorrunde: "));
    a->hide(); // wie ein anderer Reiter
    a->show();
    a->zeige(0);
    pruefe(benannt && wahl->currentIndex() == 0 && a->unterlagen() == vorher,
           QStringLiteral("Unterlagen: Knöpfe nennen die gewählte Runde, nach einem Reiterwechsel wieder „Aktueller Schritt“"));
    auto &ablauf = const_cast<Turnier &>(t).ablauf;
    ablauf.schritt = Ablaufschritt::Qualifikation; // wie mit „Zurück“ bis in die Vorrunde
    ablauf.runde = 0;
    a->zeige(0);
    const bool ohneFolgerunde = wahl->findData(0) > 0 && wahl->findData(1) < 0;
    ablauf.schritt = schritt;
    ablauf.runde = runde;
    a->zeige(0);
    pruefe(ohneFolgerunde && wahl->findData(1) > 0, QStringLiteral("Unterlagen: nach „Zurück“ ist die verlassene Folgerunde nicht wählbar"));
    {
        // Auf kleinen Bildschirmen mit großer Schrift ist das Fenster so hoch wie seine Mindesthöhe: Auswahl und Knopf erhöhen sie nicht.
        QWidget *fenster = a->window();
        warte();
        const int mit = fenster->minimumSizeHint().height();
        QWidget *rolle = a->druckeinstellungenKnopf();
        while (rolle && !qobject_cast<QScrollArea *>(rolle))
            rolle = rolle->parentWidget();
        const int hoehe = rolle ? rolle->minimumHeight() : 0;
        if (rolle)
            rolle->setMinimumHeight(0); // wieder die übliche Mindesthöhe einer Rollfläche
        wahl->hide();
        a->druckeinstellungenKnopf()->hide();
        warte();
        const int ohne = fenster->minimumSizeHint().height();
        wahl->show();
        a->druckeinstellungenKnopf()->show();
        if (rolle)
            rolle->setMinimumHeight(hoehe);
        warte();
        pruefe(rolle && mit <= ohne, QStringLiteral("Unterlagen: Auswahl und Druckeinstellungen machen das Fenster nicht höher (%1, ohne %2)").arg(mit).arg(ohne));
    }
    waehle(0); // „Weiter“ stellt zurück, geprüft im nächsten Schritt
}

void ablaufTest(Hauptfenster &f, int paare, const QString &bildPfad)
{
    Veranstaltung v = demoVeranstaltung();
    v.aufstiegBerechnen = false;
    v.turniere.resize(1);
    Turnier &vorlage = v.turniere.front();
    vorlage.runden.clear();
    vorlage.meldungen.clear();
    vorlage.ablauf = {};
    // Der 14er-Lauf läuft nach TSO 2027, der 7er-Lauf nach der Vorgabe der Demo.
    if (paare == 14)
        v.regelwerk.tso = "2027";
    // TSO D 8.1.8 (F1) und D 6.2 (F2): im 7er-Lauf drei Wertungsrichter beim OT
    // (Genehmigung nötig), eine Chairperson und ein freier Ersatzwertungsrichter.
    int ersatzId = 0;
    if (paare == 7 && vorlage.wertungsrichterIds.size() >= 3 && !v.funktionaere.empty()) {
        vorlage.turnierform = "OT";
        vorlage.wertungsrichterIds.resize(3);
        vorlage.rollen.chairmanId = v.funktionaere.back().id;
        Wertungsrichter e = v.wertungsrichter.front();
        e.id = naechsteId(v.wertungsrichter);
        e.kennung = "Z";
        e.name = "Ersatz Selbsttest";
        v.wertungsrichter.push_back(e);
        ersatzId = e.id;
    }
    while (static_cast<int>(v.starter.size()) < paare) {
        Starter s = v.starter.front();
        s.id = naechsteId(v.starter);
        s.globaleNummer = 10 + s.id;
        s.partner.nachname = "Testpaar " + std::to_string(s.id);
        v.starter.push_back(s);
    }
    for (int i = 0; i < paare; ++i) {
        Meldung m;
        m.starterId = v.starter[static_cast<size_t>(i)].id;
        m.startnummer = 10 + m.starterId;
        vorlage.meldungen.push_back(m);
    }
    // Automatischer Webseiten-Export im 14er-Lauf: Einstellungen je Veranstaltung
    // (Kennung), temporärer Ordner; geprüft wird am Ende des Laufs. Die Kennung
    // ist je Lauf eindeutig: QSettings teilen sich alle gleichzeitig laufenden
    // Selbsttests desselben Benutzers.
    QTemporaryDir liveOrdner;
    std::vector<std::size_t> liveRundenBeimStart;
    int liveGestartet = 0, liveFertig = 0, liveFehler = 0;
    bool liveFehlerGemeldet = false;
    QList<QMetaObject::Connection> liveVerbindungen;
    const std::string liveKennung = "selbsttest-liveexport-" + QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    // Wartet signalgesteuert (fertig), bis kein Export mehr läuft oder wartet.
    auto warteLive = [&f] {
        QElapsedTimer uhr;
        uhr.start();
        while (!f.liveExport()->untaetig() && uhr.elapsed() < 60000) {
            f.liveExport()->warte();
            QEventLoop schleife;
            QObject::connect(f.liveExport(), &LiveExport::fertig, &schleife, &QEventLoop::quit);
            QTimer::singleShot(500, &schleife, &QEventLoop::quit); // nur Rückfallebene
            if (!f.liveExport()->untaetig())
                schleife.exec();
        }
        return f.liveExport()->untaetig();
    };
    // Aufräumen auch bei vorzeitigem Ende: Export abwarten (er schreibt in
    // liveOrdner), Verbindungen auf lokale Variablen lösen, Einstellungen entfernen.
    struct LiveAufraeumen {
        std::function<void()> f;
        ~LiveAufraeumen() { f(); }
    } liveAufraeumen{[&] {
        if (paare != 14)
            return;
        warteLive();
        for (const auto &c : liveVerbindungen)
            QObject::disconnect(c);
        QSettings().remove(QStringLiteral("htmlExport/veranstaltung/%1").arg(QString::fromStdString(liveKennung)));
    }};
    if (paare == 14) {
        v.kennung = liveKennung;
        ExportEinstellungen e;
        e.ordner = liveOrdner.path();
        e.optionen.text = true;
        e.live = true;
        speichereExportEinstellungen(v, e);
    }
    f.setzeVeranstaltung(v);
    if (paare == 14) {
        liveVerbindungen << QObject::connect(f.liveExport(), &LiveExport::gestartet, [&f, &liveRundenBeimStart, &liveGestartet](int id) {
            ++liveGestartet;
            if (id) // 0 = Abgleich nach sonstigen Änderungen, darf jederzeit kommen
                liveRundenBeimStart.push_back(f.veranstaltung().turniere.front().runden.size());
        });
        liveVerbindungen << QObject::connect(f.liveExport(), &LiveExport::fertig, [&](const HtmlExportErgebnis &erg) {
            ++liveFertig;
            liveFehler += erg.ok ? 0 : 1;
        });
    }
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    AblaufSeite *a = tf->ablauf();
    a->setzeRueckfrage([](const QString &, const QString &) { return true; });
    a->setzeMeldung([](const QString &, const QString &text) { qInfo("Ablauf: %s", qPrintable(text)); });
    a->setzeUhr([] { return std::string("2026-12-19T10:00:00"); });
    const auto &t = f.veranstaltung().turniere.front();
    auto schritt = [&](const QString &name) {
        const bool ok = a->weiter();
        pruefe(ok, QStringLiteral("Ablauf %1 Paare: %2 (%3)").arg(paare).arg(name, a->statusZeile()->text()));
        return ok;
    };
    auto bild = [&](const QString &name) {
        if (!bildPfad.isEmpty()) {
            warte();
            const QString pfad = QFileInfo(bildPfad).dir().filePath(
                QStringLiteral("oberflaeche-ablauf-%1-%2.png").arg(paare).arg(name));
            pruefe(tf->grab().save(pfad), QStringLiteral("Bildschirmfoto %1").arg(pfad));
        }
    };
    if (ersatzId) {
        // F1: Start gesperrt, bis die Genehmigung mit „wer/wann“ bestätigt ist.
        const bool gesperrt = !a->weiter() && a->statusZeile()->toolTip().contains(QStringLiteral("D 8.1.8"));
        // B3: Blocker einmal oben (BLOCKIERT), Reparaturknopf daneben, keine Wiederholung in den Hinweisen.
        {
            const QString hinweise = a->hinweise()->text();
            const bool einmal = a->statusZeile()->text().contains(QStringLiteral("D 8.1.8"))
                                && a->statusZeile()->isVisibleTo(a)
                                && a->statusZeile()->property("zustand").toString() == QStringLiteral("blockiert")
                                && !hinweise.contains(QStringLiteral("Prüfpunkt Wertungsgericht"))
                                && !hinweise.contains(QStringLiteral("Weniger Wertungsrichter"))
                                && !hinweise.contains(QStringLiteral("Weniger als vorgesehen"));
            const bool knopf = a->wrZuteilenKnopf()->isVisibleTo(tf);
            const QList<QLabel *> labels = a->findChildren<QLabel *>();
            const bool datum = t.datum.empty()
                               || std::none_of(labels.begin(), labels.end(), [&](QLabel *l) {
                                      return l->text().contains(QString::fromStdString(t.datum));
                                  });
            pruefe(einmal && knopf && datum,
                   QStringLiteral("Prüfung: Blocker zu wenige WR einmal oben, „Wertungsrichter zuteilen …“ daneben, Datum deutsch"));
        }
        const bool leerAbgelehnt = !a->bestaetigeGenehmigung(QString());
        const bool bestaetigt = a->bestaetigeGenehmigung(QStringLiteral("LTV-Sportwart (Selbsttest), 19.12.2026"));
        const bool vermerkt = !t.ablauf.vermerke.empty() && t.ablauf.vermerke.back().art == "Wertungsgericht"
                              && t.ablauf.vermerke.back().text.find("D 8.1.8") != std::string::npos;
        pruefe(gesperrt && leerAbgelehnt && bestaetigt && vermerkt && t.ablauf.genehmigungDurch.find("Selbsttest") != std::string::npos,
               QStringLiteral("Ablauf: 3 statt 5 WR beim OT sperren den Start bis zur bestätigten Genehmigung (TSO D 8.1.8)"));
    }
    startwarnungTest(f, a, bild);
    {
        // Paarzahl nur in der Überschrift, nicht noch einmal in Kasten, Prüfinfo und Plakette.
        const QString zahl = QStringLiteral("%1 Paare").arg(paare);
        const QList<QLabel *> labels = tf->findChildren<QLabel *>();
        const auto n = std::count_if(labels.begin(), labels.end(),
                                     [&](QLabel *l) { return l->isVisibleTo(tf) && l->text().contains(zahl); });
        pruefe(n == 1 && a->kopf()->text().contains(zahl), QStringLiteral("Prüfung: „%1“ steht nur in der Überschrift (%2×)").arg(zahl).arg(n));
        // Hauptaktion lesbar in jedem Akzent, auch in hellen Systemfarben.
        bool lesbar = true;
        for (const QColor &c : {akzentfarbe(), QColor(0x30, 0x8c, 0xc6), QColor(0xff, 0xc6, 0x00), QColor(0x6c, 0xb4, 0xee),
                                QColor(0xe8, 0x11, 0x23), QColor(0x8c, 0x8c, 0x8c), QColor(Qt::black)}) {
            const Knopffarben k = hauptaktionsfarben(c);
            lesbar = lesbar && kontrast(k.flaeche, k.schrift) >= 4.5;
        }
        pruefe(lesbar, QStringLiteral("Hauptaktion: Schrift auf der Akzentfarbe mindestens 4,5:1"));
    }
    bild(QStringLiteral("pruefung"));
    {
        // Abweichende Klasse laut Startbuch: Warnung im Wortlaut des DTV (Anforderung 2.7), „Nein“ beginnt nicht.
        Veranstaltung &v = const_cast<Veranstaltung &>(f.veranstaltung());
        Starter *s = nullptr;
        for (Starter &x : v.starter)
            if (x.id == t.meldungen.front().starterId)
                s = &x;
        QString text;
        a->setzeRueckfrage([&](const QString &, const QString &q) {
            text = q;
            return false;
        });
        const auto vorher = s ? s->startbuch : std::vector<Startbuchstand>{};
        if (s) {
            Startbuchstand b;
            b.turnierart = t.turnierart;
            b.startklasse = "Z";
            s->startbuch = {b};
        }
        const bool gehalten = !a->weiter() && t.ablauf.schritt == Ablaufschritt::Pruefung;
        pruefe(gehalten && text.startsWith(QStringLiteral("Folgende Paare haben in Ihrem Startbuch eine abweichende Klassenangabe:"))
                   && text.contains(QStringLiteral("Laufzetteldaten nicht eingetragen wurden oder das \"Sieger\"-Flag vergessen wurde")),
               QStringLiteral("Turnierstart: Warnung bei abweichender Klasse laut Startbuch, „Nein“ beginnt nicht (%1)").arg(text));
        if (s)
            s->startbuch = vorher;
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
    }
    if (!schritt(QStringLiteral("Turnier beginnen")))
        return;
    const bool ohneBeginn = t.ablauf.beginn.empty();
    bild(QStringLiteral("checkin"));
    for (auto *b : a->findChildren<QPushButton *>())
        if (b->text() == QStringLiteral("Paare einchecken …"))
            b->click();
    CheckinFenster *checkin = nullptr;
    for (auto *c : f.findChildren<CheckinFenster *>())
        if (c->isVisible())
            checkin = c;
    if (auto *c = checkin) {
        pruefe(c->isVisible() && c->bereichWahl()->currentText().startsWith(QStringLiteral("Turnier:")),
               QStringLiteral("Ablauf: „Paare einchecken …“ öffnet das Fenster für dieses Turnier"));
        c->close();
        warte();
    } else {
        pruefe(false, QStringLiteral("Ablauf: Check-in-Fenster geöffnet"));
    }
    pruefe(!a->weiter() && a->statusZeile()->property("zustand").toString() == QStringLiteral("wartet")
               && a->standzahl()->isVisibleTo(a) && a->standzahl()->text().contains(QStringLiteral("0&nbsp;von&nbsp;%1<").arg(paare))
               && a->statusZeile()->text().contains(QStringLiteral("Mindestens zwei anwesende Paare nötig.")),
           QStringLiteral("Ablauf: ohne anwesende Paare bleibt Weiter gesperrt (WARTET mit Zahl, nicht BLOCKIERT)"));
    {
        // Mausrad über dem Auswahlfeld: nicht angenommen, also Sache der Liste; die Anwesenheit bleibt.
        // (An die Liste reicht Qt nur Ereignisse des Fenstersystems weiter, das Rollen selbst ist hier nicht prüfbar.)
        auto *feld = qobject_cast<QComboBox *>(a->checkinTabelle()->cellWidget(1, 3));
        bool angenommen = true;
        if (feld) {
            const QPoint mitte = feld->rect().center();
            QWheelEvent rad(mitte, feld->mapToGlobal(mitte), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier,
                            Qt::NoScrollPhase, false);
            QApplication::sendEvent(feld, &rad);
            angenommen = rad.isAccepted();
        }
        pruefe(feld && !angenommen && feld->currentIndex() == 0 && checkinStand(t).offen() == paare,
               QStringLiteral("Check-in: Mausrad über „Anwesenheit“ ändert nichts und geht an die Liste"));
        // „Alle offenen anwesend“ fragt mit der Anzahl; „Nein“ ändert nichts.
        QString gefragt;
        a->setzeRueckfrage([&gefragt](const QString &, const QString &text) {
            gefragt = text;
            return false;
        });
        a->alleAnwesendKnopf()->click();
        const bool abgelehnt = checkinStand(t).offen() == paare;
        // Erst einige da: „Weiter“ geht nur nach Rückfrage und ist noch nicht die Hauptaktion.
        auto &meldungen = const_cast<Turnier &>(t).meldungen;
        const std::vector<Meldung> vorCheckin = meldungen;
        for (std::size_t i = 0; i < 4; ++i)
            meldungen[i].anwesenheit = Anwesenheit::Anwesend;
        a->zeige(0);
        QString offenGefragt;
        a->setzeRueckfrage([&offenGefragt](const QString &, const QString &text) {
            offenGefragt = text;
            return false;
        });
        pruefe(a->weiterKnopf()->isEnabled() && !a->weiterKnopf()->property("hauptaktion").toBool() && !a->weiter() && t.runden.empty()
                   && offenGefragt == QStringLiteral("%1 Paare sind noch offen. Runde mit 4 Paaren anlegen?").arg(paare - 4),
               QStringLiteral("Check-in: mit offenen Paaren erst nach Rückfrage weiter (%1)").arg(offenGefragt));
        pruefe(a->statusZeile()->property("zustand").toString() == QStringLiteral("wartet")
                   && a->standzahl()->text().contains(QStringLiteral("4&nbsp;von&nbsp;%1<").arg(paare))
                   && a->statusZeile()->text().endsWith(QStringLiteral("Noch %1 offen").arg(paare - 4)),
               QStringLiteral("Check-in: offene Paare gelb in der Statuszeile (%1)").arg(a->statusZeile()->text()));
        bild(QStringLiteral("checkin-teilweise"));
        meldungen = vorCheckin;
        a->zeige(0);
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
        a->alleAnwesendKnopf()->click();
        pruefe(a->weiterKnopf()->property("hauptaktion").toBool(), QStringLiteral("Check-in: alle da, „Weiter“ ist die Hauptaktion"));
        pruefe(abgelehnt && gefragt == QStringLiteral("%1 Paare als anwesend vermerken?").arg(paare) && checkinStand(t).fertig == paare,
               QStringLiteral("Check-in: „Alle offenen anwesend“ erst nach Rückfrage (%1)").arg(gefragt));
    }
    if (!schritt(QStringLiteral("erste Runde anlegen")))
        return;
    bool gleichstandGeprueft = false;
    bool tastaturGeprueft = false;
    for (int durchlauf = 0; durchlauf < 5; ++durchlauf) {
        const int ri = t.ablauf.runde;
        const Runde &r = t.runden[static_cast<size_t>(ri)];
        const bool end = istPlatzierungsrunde(r);
        if (!end) {
            pruefe(!a->weiter(), QStringLiteral("Ablauf: Kreuzrunde braucht eine passende Auslosung"));
            const bool erst = a->losKnopf()->isVisibleTo(a) && a->losKnopf()->text() == QStringLiteral("Auslosen");
            pruefe(a->lose(paare == 14 && ri == 0 ? 2 : 1), QStringLiteral("Ablauf: Gruppen auslosen"));
            const auto los = r.auslosung.gruppen;
            a->setzeRueckfrage([](const QString &, const QString &) { return false; });
            pruefe(!a->lose(2) && r.auslosung.gruppen == los,
                   QStringLiteral("Ablauf: abgelehntes Neulosen erhält die vorhandene Auslosung"));
            a->setzeRueckfrage([](const QString &, const QString &) { return true; });
            // Der Schirm trägt den Stand: geloste Gruppenzahl (auch gegen den Vorschlag) und „Neu auslosen …“.
            const int gruppen = static_cast<int>(los.front().size());
            pruefe(erst && a->losKnopf()->text() == QStringLiteral("Neu auslosen …") && a->gruppenFeld()->value() == gruppen
                       && a->losText()->text().contains(QStringLiteral("Gruppe %1<").arg(gruppen))
                       && !a->losText()->text().contains(QStringLiteral("Gruppe %1<").arg(gruppen + 1)),
                   QStringLiteral("Rundenermittlung: nach dem Losen „Neu auslosen …“ und %1 Gruppe(n) im Feld und in der Tabelle").arg(gruppen));
        }
        {
            const bool losbar = a->losKnopf()->isVisibleTo(a) && a->externAktion()->isVisible() && a->gruppenFeld()->isVisibleTo(a);
            const bool weg = !a->losKnopf()->isVisibleTo(a) && !a->externAktion()->isVisible() && !a->gruppenFeld()->isVisibleTo(a);
            const bool gruppenliste = std::any_of(a->unterlagen().begin(), a->unterlagen().end(), [](const auto &u) {
                return u.code == static_cast<int>(Liste::AuslosungGruppen) || u.code == static_cast<int>(Liste::AuslosungPaare);
            });
            pruefe(end ? weg && !gruppenliste && a->losText()->text().contains(anzeigeTanz(effektiveTaenze(t, r).back()))
                       : losbar && gruppenliste,
                   QStringLiteral("Rundenermittlung: Losen und Auslosungslisten nur, wo gelost wird; die Endrunde zeigt ihre Tänze"));
            pruefe(a->nachrueckAktion()->isVisible() == (ri > 0 && verbandDesTurniers(t) != Verband::DTV)
                       && a->rundenHinweise()->isVisibleTo(a) == (ri > 0)
                       && a->rundenHinweise()->text().contains(QStringLiteral("Pause")) == (ri > 0) && a->hinweise()->text().isEmpty(),
                   QStringLiteral("Rundenermittlung: Nachrücken ab der zweiten Runde, nicht beim DTV; Pausenhinweis oben"));
        }
        bild(QStringLiteral("runde-%1-auslosung").arg(ri));
        {
            // Wechsel in der Pause: derselbe Dialog wie im Menü „Sonderfall …“, gilt schon für die angelegte Runde.
            auto &tm = const_cast<Turnier &>(t); // dasselbe Objekt wie in der Ablaufseite
            const Turnier vorher = tm;
            const QString name = kernText(rundenName(t, ri));
            const bool text = a->wrAusfallAktion()->isVisible()
                              && a->gerichtswechselText().contains(QStringLiteral("ab dieser Runde (%1)").arg(name));
            QString imDialog;
            const bool genug = tm.wertungsrichterIds.size() > 3;
            bool leer = false, regelgerecht = false;
            QTimer::singleShot(0, a, [&] {
                if (QWidget *d = QApplication::activeModalWidget()) {
                    for (QLabel *l : d->findChildren<QLabel *>())
                        if (l->objectName() == QStringLiteral("ablaufstatus"))
                            imDialog = l->text();
                    // Niemand vorgewählt, OK gesperrt; Weiterwerten nur, wenn drei bleiben, sonst Ersatz bzw. nur Vermerk.
                    auto *wer = d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"));
                    auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
                    auto *weiterOhne = d->findChild<QRadioButton *>(QStringLiteral("wrAusfallWeiter"));
                    auto *ersetzen = d->findChild<QRadioButton *>(QStringLiteral("wrAusfallErsatz"));
                    const QString regeln = d->findChild<QPushButton *>(QStringLiteral("wrAusfallRegeln"))->toolTip();
                    const QList<QLabel *> texte = d->findChildren<QLabel *>();
                    leer = wer->currentIndex() < 0 && !ok->isEnabled();
                    regelgerecht = weiterOhne->isEnabled() == genug && weiterOhne->isChecked() == genug
                                   && weiterOhne->text().contains(QStringLiteral("gesperrt")) != genug
                                   && ersetzen->text().contains(QStringLiteral("gesperrt")) != ersetzen->isEnabled()
                                   && regeln.contains(QStringLiteral("Weiterwerten mit den übrigen ist möglich")) == genug
                                   && regeln.contains(QStringLiteral("nicht zulässig")) // Wortlaut nur hinter „?“, oben höchstens zwei Zeilen
                                   && imDialog.count(u'\n') <= 1
                                   && std::none_of(texte.begin(), texte.end(), [](QLabel *l) { return l->text().contains(QStringLiteral("zulässig")); });
                    if (ri > 0 && !bildPfad.isEmpty())
                        d->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-ablauf-%1-wr-ausfall.png").arg(paare)));
                    d->close();
                }
            });
            a->wrAusfallAktion()->trigger();
            pruefe(leer && regelgerecht,
                   QStringLiteral("Wertungsrichter fällt aus: niemand vorgewählt, OK gesperrt; Weiterwerten bei %1 Wertungsrichtern %2")
                       .arg(t.wertungsrichterIds.size()).arg(genug ? QStringLiteral("vorgewählt") : QStringLiteral("gesperrt mit Grund")));
            const int weg = t.wertungsrichterIds.front();
            if (genug) {
                // Über den Dialog: ohne Begründung kein OK, danach Rückfrage mit Name, Runde und Wirkung.
                QString gefragt, gemeldet;
                a->setzeRueckfrage([&](const QString &, const QString &x) { gefragt = x; return true; });
                a->setzeMeldung([&](const QString &, const QString &x) { gemeldet = x; });
                QTimer::singleShot(0, a, [&] {
                    if (QWidget *d = QApplication::activeModalWidget()) {
                        d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"))->setCurrentIndex(0);
                        auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
                        ok->click();
                        d->findChild<QLineEdit *>(QStringLiteral("wrAusfallGrund"))->setText(QStringLiteral("Selbsttest"));
                        ok->click();
                    }
                });
                a->wrAusfallAktion()->trigger();
                const Wertungsrichter *w = findeWertungsrichter(f.veranstaltung(), weg);
                pruefe(gemeldet.contains(QStringLiteral("Begründung")) && w && gefragt.contains(QString::fromStdString(w->name)) && gefragt.contains(name)
                           && gefragt.contains(QStringLiteral("Es werten weiter")),
                       QStringLiteral("Wertungsrichter fällt aus: Begründung ist Pflicht, Rückfrage nennt Name, Runde und Wirkung (%1)").arg(gefragt));
                a->setzeRueckfrage([](const QString &, const QString &) { return true; });
                a->setzeMeldung([](const QString &, const QString &x) { qInfo("Ablauf: %s", qPrintable(x)); });
            } else {
                const bool abgelehnt = !a->wertungsrichterFaelltAus(weg, QStringLiteral("Selbsttest"), true);
                pruefe(abgelehnt && t.wertungsrichterIds == vorher.wertungsrichterIds && t.ablauf.vermerke.size() == vorher.ablauf.vermerke.size(),
                       QStringLiteral("Wertungsrichter fällt aus: Weiterwerten mit weniger als drei abgelehnt"));
                if (const Gerichtswechsel *w = letzterGerichtswechsel(t); w && !w->entschiedenVon.empty()) {
                    // Ersatz durch die Chairperson: Die Rücknahme fragt nach Grund und Name, ohne Namen bleibt alles stehen.
                    // Der eingesetzte Ersatz lässt sich in der Liste nicht löschen; die Meldung nennt den Weg.
                    {
                        const int neuId = w->neuId;
                        Veranstaltung kopie = f.veranstaltung();
                        const auto &pool = kopie.wertungsrichter;
                        Kontext k;
                        k.v = &kopie;
                        k.geaendert = [] {};
                        WertungsrichterSeite liste(k);
                        liste.zeige(-1);
                        const auto z = std::find_if(pool.begin(), pool.end(), [&](const Wertungsrichter &x) { return x.id == neuId; });
                        liste.tabelle()->setCurrentCell(static_cast<int>(z - pool.begin()), 1);
                        const size_t anzahl = pool.size();
                        QString meldung;
                        QTimer::singleShot(0, [&meldung] {
                            if (auto *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                                meldung = m->text();
                                m->reject();
                            }
                        });
                        for (QPushButton *b : liste.findChildren<QPushButton *>())
                            if (b->text() == QStringLiteral("Entfernen …"))
                                b->click();
                        pruefe(pool.size() == anzahl && meldung.contains(QStringLiteral("den Wechsel zurücknehmen")),
                               QStringLiteral("Wertungsrichterliste: eingesetzter Ersatz nicht löschbar, mit Weg (%1)").arg(meldung));
                    }
                    const QString chair = QString::fromStdString(w->entschiedenVon);
                    const std::vector<int> davor = w->vorher;
                    QStringList gefragt;
                    bool mitName = false;
                    a->setzeTexteingabe([&](const QString &, const QString &x) {
                        gefragt << x;
                        return !x.contains(QStringLiteral("Wer hat")) ? QStringLiteral("Irrtum (Selbsttest)") : mitName ? QStringLiteral("Kim Muster") : QString();
                    });
                    const bool ohne = !a->nimmWrWechselZurueck() && t.wertungsrichterIds == vorher.wertungsrichterIds;
                    mitName = true;
                    const bool mit = a->nimmWrWechselZurueck() && t.wertungsrichterIds == davor;
                    const QString vermerk = QString::fromStdString(t.ablauf.vermerke.back().text);
                    a->setzeTexteingabe({});
                    pruefe(ohne && mit && gefragt.size() == 4 && gefragt.back().contains(chair)
                               && vermerk.contains(QStringLiteral("Entschieden von: Kim Muster. Begründung: Irrtum (Selbsttest)")),
                           QStringLiteral("Wertungsrichter fällt aus: Rücknahme eines Ersatzes der Chairperson mit Name und Begründung (%1)").arg(vermerk));
                }
            }
            const auto &ids = effektiveWertungsrichter(t, t.runden[static_cast<size_t>(ri)]);
            const bool gilt = !genug
                              || (ids.size() + 1 == vorher.wertungsrichterIds.size() && std::find(ids.begin(), ids.end(), weg) == ids.end()
                              && t.ablauf.vermerke.back().text.find("Ab dieser Runde") != std::string::npos
                              && (ri == 0 || effektiveWertungsrichter(t, t.runden[0]) == effektiveWertungsrichter(vorher, vorher.runden[0])));
            if (genug) {
                // Zurücknehmen im selben Dialog; mit einer Erfassung gesperrt, mit Grund.
                bool frei = false, zu = false;
                auto imDialogZurueck = [&](bool klick) {
                    QTimer::singleShot(0, a, [&, klick] {
                        if (QWidget *d = QApplication::activeModalWidget()) {
                            auto *z = d->findChild<QPushButton *>(QStringLiteral("wrAusfallZurueck"));
                            (klick ? frei : zu) = z && z->isEnabled() == klick;
                            if (klick && !bildPfad.isEmpty())
                                d->grab().save(QFileInfo(bildPfad).dir().filePath(
                                    QStringLiteral("oberflaeche-ablauf-%1-wr-ausfall-zurueck.png").arg(paare)));
                            if (klick && z)
                                z->click();
                            else
                                d->close();
                        }
                    });
                    a->wrAusfallAktion()->trigger();
                };
                tm.runden[static_cast<size_t>(ri)].erfassteZettel = {t.wertungsrichterIds.front()};
                imDialogZurueck(false);
                const bool gesperrt = !a->nimmWrWechselZurueck();
                tm.runden[static_cast<size_t>(ri)].erfassteZettel.clear();
                a->setzeTexteingabe([](const QString &, const QString &) { return QString(); });
                const bool ohneGrund = !a->nimmWrWechselZurueck() && t.wertungsrichterIds != vorher.wertungsrichterIds;
                a->setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Verwechslung (Selbsttest)"); });
                imDialogZurueck(true);
                a->setzeTexteingabe({});
                pruefe(zu && gesperrt && ohneGrund && frei && t.wertungsrichterIds == vorher.wertungsrichterIds
                           && effektiveWertungsrichter(t, t.runden[static_cast<size_t>(ri)]) == vorher.wertungsrichterIds
                           && t.ablauf.vermerke.back().text.find("zurückgenommen") != std::string::npos
                           && t.ablauf.vermerke.back().text.find("Begründung: Verwechslung") != std::string::npos,
                       QStringLiteral("Wertungsrichter fällt aus: im Dialog zurückgenommen, nur mit Begründung, mit Erfassung gesperrt"));
            }
            tm = vorher;
            a->zeige(0);
            pruefe(text && gilt && imDialog == a->gerichtswechselText(),
                   QStringLiteral("Rundenermittlung: „Wertungsrichter: Ausfall / Tausch …“ gilt ab der angelegten, noch leeren Runde (%1)").arg(imDialog));
        }
        const bool nochOhne = t.ablauf.beginn.empty();
        if (!schritt(QStringLiteral("zur Wertung")))
            return;
        if (t.ablauf.runde == 0)
            pruefe(ohneBeginn && nochOhne && !t.ablauf.beginn.empty(),
                   QStringLiteral("Ablauf: Die Beginnzeit steht erst mit der ersten Runde fest (%1), nicht mit dem Check-in").arg(QString::fromStdString(t.ablauf.beginn)));
        {
            // Eintritt: erster Zettel, erstes Feld, Fokus in der Tabelle; Auffrischen lässt die Wahl stehen.
            ZettelTabelle *z = a->zettel();
            const bool anfang = a->zettelLeiste()->index() == 0 && z->currentRow() == 0 && z->currentColumn() == 0
                                && z->window()->focusWidget() == z;
            a->blaettereWertungsrichter(1);
            z->setCurrentCell(1, 0);
            a->zeige(0);
            const bool bleibt = a->zettelLeiste()->index() == 1 && z->currentRow() == 1;
            pruefe(anfang && bleibt, QStringLiteral("Wertungen erfassen: Beginn beim ersten offenen Zettel mit Fokus im ersten Feld, "
                                                    "Auffrischen behält Zettel und Feld"));
        }
        pruefe(!a->weiter(), QStringLiteral("Ablauf: unvollständige Wertungen sperren Weiter"));
        if (!end) {
            // Kreuzzahl im Spaltenkopf: leer neutral, erst über dem Soll oder auf dem vermerkten Zettel rot.
            ZettelTabelle *z = a->zettel();
            auto rot = [z] { return z->horizontalHeaderItem(0)->foreground().style() != Qt::NoBrush; };
            const int zahl = z->rowCount(), soll = r.zuQualifizieren;
            const bool leer = !rot();
            {
                // Bild wie beim Eintritt: erster Zettel, erstes Feld (die Prüfungen davor haben geblättert).
                const int vorher = a->zettelLeiste()->index();
                a->zettelLeiste()->waehle(0);
                z->setCurrentCell(0, 0);
                bild(QStringLiteral("runde-%1-wertung-leer").arg(ri));
                a->zettelLeiste()->waehle(vorher);
                z->setCurrentCell(1, 0);
            }
            for (int i = 0; i < std::min(zahl, soll + 1); ++i)
                z->trageEin(i, 0, 1);
            const bool zuViel = zahl <= soll || rot();
            for (int i = 1; i < std::min(zahl, soll + 1); ++i)
                z->trageEin(i, 0, 0);
            const bool offen = !rot();
            a->zettelFertig()->setChecked(true);
            const bool vermerkt = soll == 1 || rot();
            a->zettelFertig()->setChecked(false);
            z->trageEin(0, 0, 0);
            z->setCurrentCell(1, 0);
            pruefe(leer && zuViel && offen && vermerkt && erfassteWertungen(r) == 0,
                   QStringLiteral("Kreuzrunde: Kreuzzahl im Spaltenkopf erst rot, wenn zu viele Kreuze da sind oder der Zettel vermerkt ist"));
        }
        const bool mitGleichstand = paare == 14 && ri == 1;
        const int n = static_cast<int>(r.startnummern.size());
        {
            // B21: Kürzel in der Hinweiszeile unter dem Zettel und im Tooltip (Kreuz- und Endrunde).
            const QString strg = strgPlus();
            auto mitKuerzel = [&](const QString &x) {
                return x.contains(strg + QStringLiteral("Eingabe = Zettel fertig")) && x.contains(QStringLiteral("Bild ab/auf"))
                       && x.contains(strg + QStringLiteral("→ = Weiter"));
            };
            if (a->zettelLeiste()->anzahl() > 0)
                a->zettelLeiste()->waehle(0);
            auto *hilfe = a->findChild<QPushButton *>(QStringLiteral("tastenhilfe"));
            pruefe(hilfe && mitKuerzel(hilfe->toolTip()) && mitKuerzel(a->zettelFertig()->toolTip()),
                   QStringLiteral("Zettel %1: Kürzel hinter „?“ und im Tooltip").arg(end ? QStringLiteral("Endrunde")
                                                                                          : QStringLiteral("Kreuzrunde")));
        }
        // B5: Tastatur in der Zettelerfassung (einmal, in der ersten Kreuzrunde).
        const bool kuerzelRunde = !end && !tastaturGeprueft && a->zettelLeiste()->anzahl() >= 2;
        if (kuerzelRunde) {
            tastaturGeprueft = true;
            ZettelTabelle *z = a->zettel();
            auto erfasst = [&](int id) {
                return std::find(r.erfassteZettel.begin(), r.erfassteZettel.end(), id) != r.erfassteZettel.end();
            };
            auto amAnfang = [z] {
                return z->currentRow() == 0 && z->currentColumn() == 0 && z->window()->focusWidget() == z;
            };
            a->zettelLeiste()->waehle(0);
            const int id0 = a->zettelLeiste()->id(0);
            const int letzteZeile = z->rowCount() - 1, letzteSpalte = z->columnCount() - 1;
            z->setCurrentCell(letzteZeile, letzteSpalte);
            tasteCode(z, Qt::Key_Return, QStringLiteral("\r"), Qt::ControlModifier);
            const bool leerBleibt = !erfasst(id0) && a->zettelStand()->text().contains(QStringLiteral("Noch kein Kreuz"));
            z->trageEin(0, 0, 1);
            z->setCurrentCell(letzteZeile, letzteSpalte);
            tasteCode(z, Qt::Key_Return, QStringLiteral("\r"));
            const bool bleibt = a->zettelLeiste()->index() == 0 && !erfasst(id0) && z->currentRow() == 0
                                && a->statusZeile()->text().contains(QStringLiteral("übernimmt trotzdem"));
            tasteCode(z, Qt::Key_PageDown);
            const bool bildAb = a->zettelLeiste()->index() == 1 && amAnfang();
            tasteCode(z, Qt::Key_PageUp);
            const bool bildAuf = a->zettelLeiste()->index() == 0 && z->currentRow() == 1 && z->currentColumn() == 0; // angefangen: hinter dem Kreuz
            z->setCurrentCell(2, 0);
            tasteCode(z, Qt::Key_Return, QStringLiteral("\r"), Qt::ControlModifier); // meldet
            const bool gemeldet = !erfasst(id0) && a->statusZeile()->text().contains(QStringLiteral("übernimmt trotzdem"));
            z->setCurrentCell(0, 0);
            tasteCode(z, Qt::Key_Return, QStringLiteral("\r"), Qt::ControlModifier); // übernimmt wie abgegeben
            const bool strgEingabe = leerBleibt && gemeldet && erfasst(id0) && a->zettelLeiste()->index() == 1 && amAnfang();
            a->zettelLeiste()->waehle(0);
            z->setCurrentCell(letzteZeile, letzteSpalte);
            tasteCode(z, Qt::Key_Enter, QStringLiteral("\r"), Qt::KeypadModifier);
            const bool endeWeiter = a->zettelLeiste()->index() == 1 && amAnfang();
            tasteCode(z, Qt::Key_Space, QStringLiteral(" "));
            const bool leertaste = z->currentRow() == 1 && r.wertungen[0][0][1] == 1;
            pruefe(bleibt && bildAb && bildAuf && strgEingabe && endeWeiter && leertaste,
                   QStringLiteral("Zettel per Tastatur: Eingabe am letzten Feld übernimmt einen Zettel mit falscher Kreuzzahl nicht, Bild ab/auf blättert, "
                                  "Strg+Eingabe vermerkt und wechselt, Eingabe am Ende eines vermerkten Zettels wechselt, "
                                  "Leertaste unverändert (%1)")
                       .arg(QStringLiteral("%1%2%3%4%5%6").arg(bleibt).arg(bildAb).arg(bildAuf).arg(strgEingabe).arg(endeWeiter).arg(leertaste)));
            auto *kuerzel = a->findChild<QShortcut *>(QStringLiteral("weiterKuerzel"));
            const Ablaufschritt vorher = t.ablauf.schritt;
            if (kuerzel)
                emit kuerzel->activated(); // Wertung unvollständig: Weiter gesperrt
            pruefe(kuerzel && kuerzel->key() == QKeySequence(Qt::CTRL | Qt::Key_Right) && t.ablauf.schritt == vorher,
                   QStringLiteral("Weiter-Kürzel Strg+Rechts vorhanden, bei gesperrtem Weiter ohne Wirkung"));
        }
        for (int w = 0; w < a->zettelLeiste()->anzahl(); ++w) {
            a->zettelLeiste()->waehle(w);
            for (int d = 0; d < a->zettel()->columnCount(); ++d)
                for (int z = 0; z < n; ++z) {
                    const int kreuz = mitGleichstand ? (z < 5 || ((z == 5 || z == 6) && w < 2))
                                                    : (z < r.zuQualifizieren);
                    a->zettel()->trageEin(z, d, end ? z + 1 : kreuz);
                }
            if (!end)
                a->zettelFertig()->setChecked(true);
            // Leiste und Kopf zählen in Kreuz- und Platzierungsrunde gleich mit.
            const int alle = a->zettelLeiste()->anzahl();
            pruefe(zettelErfasst(t, r, a->zettelLeiste()->id(w)) && a->zettelLeiste()->knopf(w)->isChecked()
                       && a->zettelLeiste()->knopf(w)->property("zustand") != QLatin1String("offen")
                       && a->zettelName()->text() == a->zettelLeiste()->gewaehlterName()
                       && a->standzahl()->text().contains(QStringLiteral("%1&nbsp;von&nbsp;%2<").arg(w + 1).arg(alle)),
                   QStringLiteral("Zettel %1 von %2: Leiste und Zahl im Kopf zeigen ihn als vollständig").arg(w + 1).arg(alle));
        }
        if (end) {
            // Platzierungsrunde: Zettelstand folgt aus den Plätzen, der Haken entfällt.
            ZettelLeiste *leiste = a->zettelLeiste();
            const int letzter = leiste->anzahl() - 1;
            const int wert = r.wertungen[0][0][static_cast<size_t>(letzter)];
            a->zettel()->trageEin(0, 0, 0);
            const bool offen = leiste->knopf(letzter)->property("zustand") == QLatin1String("offen") && !a->weiterKnopf()->isEnabled();
            leiste->knopf(0)->click();
            const bool geklickt = leiste->index() == 0 && a->zettelName()->text() == leiste->gewaehlterName();
            a->zettelFertigUndWeiter(); // zum einzigen offenen Zettel
            const bool gesprungen = leiste->index() == letzter;
            a->zettel()->setCurrentCell(1, 0);
            a->zettelFertigUndWeiter(); // bleibt: ein Feld fehlt noch
            const bool bleibt = leiste->index() == letzter && a->zettel()->currentRow() == 0
                                && a->zettelStand()->isVisibleTo(a) && !a->zettelStand()->text().contains(QStringLiteral("Alle Zettel"));
            a->zettel()->trageEin(0, 0, wert);
            const bool gefuellt = a->zettelStand()->text().contains(QStringLiteral("Zettel stimmt")); // Eingabe übernimmt von hier aus
            pruefe(offen && geklickt && gesprungen && bleibt && gefuellt && a->weiterKnopf()->isEnabled() && !a->zettelFertig()->isVisibleTo(a)
                       && a->statusZeile()->property("zustand").toString() == QStringLiteral("bereit"),
                   QStringLiteral("Endrunde: fehlender Platz öffnet den Zettel, Klick in der Leiste wählt, Strg+Eingabe springt zum "
                                  "offenen Feld, kein Haken nötig"));
            // Doppelter Platz: sofort am Zettel, in der Leiste und in der Statuszeile; Weiter bleibt gesperrt.
            ZettelTabelle *z = a->zettel();
            const QString tanz = anzeigeTanz(effektiveTaenze(t, r)[1]);
            z->trageEin(0, 1, 2);
            const bool amZettel = leiste->knopf(letzter)->property("zustand") == QLatin1String("fehlerhaft")
                                  && leiste->knopf(letzter)->toolTip().contains(QStringLiteral("doppelt"))
                                  && z->horizontalHeaderItem(1)->text() == QStringLiteral("⚠ ") + anzeigeTanzspalte(effektiveTaenze(t, r)[1])
                                  && z->horizontalHeaderItem(1)->toolTip() == tanz
                                  && !z->horizontalHeaderItem(0)->text().contains(QStringLiteral("⚠"))
                                  && !a->zettelStand()->isVisibleTo(a); // steht einmal, in der Statuszeile
            const QString kasten = a->statusZeile()->text();
            const bool gesperrt = !a->weiterKnopf()->isEnabled() && a->statusZeile()->property("zustand").toString() == QStringLiteral("blockiert")
                                  && a->standzahl()->text().contains(QStringLiteral("%1&nbsp;von&nbsp;%2<").arg(letzter).arg(letzter + 1))
                                  && kasten.contains(QStringLiteral("Zettel %1, %2 – Platz 2 doppelt, Platz 1 fehlt")
                                                         .arg(leiste->eintraege()[letzter].kennung, tanz));
            bild(QStringLiteral("runde-%1-wertung-fehlerhaft").arg(ri));
            leiste->knopf(0)->click();
            a->zettelFertigUndWeiter(); // zum einzigen fehlerhaften Zettel
            const bool gesprungen2 = leiste->index() == letzter;
            a->zettelFertigUndWeiter(); // bleibt, Marke im betroffenen Tanz
            pruefe(amZettel && gesperrt && gesprungen2 && leiste->index() == letzter && z->currentColumn() == 1,
                   QStringLiteral("Endrunde: doppelter Platz macht den Zettel fehlerhaft (⚠, Tanz, Zeile, Kennung im Kasten), "
                                  "Weiter gesperrt (%1 | %2)").arg(a->zettelStand()->text(), kasten));
            z->trageEin(0, 1, 1);
            const bool wiederFrei = a->weiterKnopf()->isEnabled() && a->zettelStand()->text().startsWith(QStringLiteral("✓"))
                                    && !z->horizontalHeaderItem(1)->text().contains(QStringLiteral("⚠"));
            // Einen Platz, den es nicht gibt, nimmt die Tabelle nicht an.
            z->setCurrentCell(1, 0);
            taste(z, 9);
            const bool steht = z->currentRow() == 1 && z->item(1, 0)->text() == QStringLiteral("2")
                               && a->zettelStand()->isVisibleTo(a) && a->zettelStand()->text().contains(QStringLiteral("Platz 9"));
            taste(z, 2);
            const bool frei = !a->zettelStand()->isVisibleTo(a) || a->zettelStand()->text().startsWith(QStringLiteral("✓"));
            pruefe(wiederFrei && steht && z->currentRow() == 2 && frei,
                   QStringLiteral("Endrunde: ungültiger Platz 9 bleibt stehen und wird genannt, danach geht die Eingabe weiter"));
        } else {
            if (mitGleichstand)
                pruefe(!a->zettelStand()->isVisibleTo(a) && a->hinweise()->text().contains(QStringLiteral("wird wie abgegeben gewertet"))
                           && a->statusZeile()->text().contains(QStringLiteral("davon mit abweichender Kreuzzahl")),
                       QStringLiteral("Kreuzrunde: abweichende Kreuzzahl in der Statuszeile und in einer Zeile unten (%1)")
                           .arg(a->statusZeile()->text()));
            pruefe(a->zettelFertig()->isVisibleTo(a), QStringLiteral("Kreuzrunde: Haken „Zettel vollständig“ sichtbar"));
            if (paare == 14 && ri == 0) {
                // Großes Wertungsgericht: die Leiste bricht um, kein Knopf wird abgeschnitten.
                ZettelLeiste *leiste = a->zettelLeiste();
                const auto alt = leiste->eintraege();
                const int altId = leiste->gewaehlteId();
                QList<ZettelLeiste::Eintrag> viele;
                for (int i = 0; i < 13; ++i)
                    viele << ZettelLeiste::Eintrag{1000 + i, QString(QChar('A' + i)), QStringLiteral("Selbsttest"),
                                                   i < 6 ? Zettelzustand::Fertig : i == 6 ? Zettelzustand::Abweichend : Zettelzustand::Offen};
                leiste->setze(viele, 1007);
                QApplication::processEvents();
                bool passt = leiste->anzahl() == 13 && leiste->index() == 7;
                for (int i = 0; i < leiste->anzahl(); ++i)
                    passt = passt && leiste->rect().contains(leiste->knopf(i)->geometry());
                bild(QStringLiteral("runde-0-wertung-13-wr"));
                leiste->setze(alt, altId);
                QApplication::processEvents();
                pruefe(passt && leiste->gewaehlteId() == altId,
                       QStringLiteral("Zettelleiste: 13 Wertungsrichter passen vollständig in die Zeile (Umbruch)"));
            }
        }
        if (ersatzId && ri > 0) {
            // Der Ersatz „ab der nächsten Runde“ wertet hier; die Vorrunde behält C.
            ZettelLeiste *leiste = a->zettelLeiste();
            const auto &ids = effektiveWertungsrichter(t, r);
            const int alt = t.runden[0].wertungsrichterIds.empty() ? 0 : t.runden[0].wertungsrichterIds.back();
            const int ti = static_cast<int>(&t - &f.veranstaltung().turniere.front());
            const Dokument zettel = erzeuge(f.veranstaltung(), {Liste::Wertungsrichterzettel, ti, ri});
            const bool gedruckt = std::any_of(zettel.zettel.begin(), zettel.zettel.end(), [](const auto &z) {
                return z.name.contains(QStringLiteral("Ersatz Selbsttest"));
            });
            pruefe(ids == t.wertungsrichterIds && ids.back() == ersatzId && alt != 0 && alt != ersatzId
                       && leiste->eintraege().back().id == ersatzId && leiste->eintraege().back().kennung == QStringLiteral("Z") && gedruckt,
                   QStringLiteral("Ablauf: Ersatz-WR Z steht in der Folgerunde in Zettelleiste und Druck, die Vorrunde behält ihr Gericht"));
        }
        if (ersatzId && ri == 0) {
            // F2: nach Beginn Ersatz nur als bestätigte Entscheidung der Chairperson mit Begründung.
            const auto vorher = t.wertungsrichterIds;
            const int alt = vorher.back();
            const bool ohneBestaetigung = !a->ersetzeWertungsrichter(alt, ersatzId, QStringLiteral("Erkrankung"), false);
            const bool ohneGrund = !a->ersetzeWertungsrichter(alt, ersatzId, QString(), true);
            // Der Ersatz kommt aus dem Verein von A: Rückfrage nennt den Verstoß, „Nein“ ändert nichts.
            QString gefragt;
            const size_t vermerkeVorher = t.ablauf.vermerke.size();
            a->setzeRueckfrage([&gefragt](const QString &, const QString &text) {
                gefragt = text;
                return false;
            });
            const bool abgelehnt = !a->ersetzeWertungsrichter(alt, ersatzId, QStringLiteral("Erkrankung"), true);
            a->setzeRueckfrage([](const QString &, const QString &) { return true; });
            pruefe(abgelehnt && t.wertungsrichterIds == vorher && t.ablauf.vermerke.size() == vermerkeVorher
                       && gefragt.contains(QStringLiteral("D 8.3.3")),
                   QStringLiteral("Ablauf: Ersatz-WR mit Regelverstoß im Wertungsgericht nur nach Rückfrage (%1)").arg(gefragt));
            const bool ersetzt = a->ersetzeWertungsrichter(alt, ersatzId, QStringLiteral("Erkrankung (Selbsttest)"), true);
            const bool spalte = t.wertungsrichterIds.size() == vorher.size() && t.wertungsrichterIds.back() == ersatzId;
            const bool rundeBleibt = effektiveWertungsrichter(t, t.runden[0]) == vorher;
            const bool vermerkt = t.ablauf.vermerke.back().art == "Chairperson"
                                  && t.ablauf.vermerke.back().text.find("D 6.2") != std::string::npos
                                  && t.ablauf.vermerke.back().text.find("Erkrankung") != std::string::npos
                                  && t.ablauf.vermerke.back().text.find("D 8.3.3") != std::string::npos;
            pruefe(ohneBestaetigung && ohneGrund && ersetzt && spalte && rundeBleibt && vermerkt,
                   QStringLiteral("Ablauf: Ersatz-WR nach Beginn nur durch die Chairperson, gewertete Runde unverändert, "
                                  "Vermerk (TSO D 6.2, D 8.2)"));
        }
        if (ersatzId && ri == 0) {
            // Jemand aus dem Saal springt ein: im Dialog neu eintragen. „Nein“ lässt die Liste, wie sie war.
            auto &alles = const_cast<Veranstaltung &>(f.veranstaltung());
            const Veranstaltung sicher = alles;
            const QString verein = QString::fromStdString(alles.wertungsrichter.front().verein.name);
            QStringList gemeldet;
            QString gefragt;
            bool ja = false, felder = false, vorschlag = false;
            a->setzeMeldung([&](const QString &, const QString &x) { gemeldet << x; });
            a->setzeRueckfrage([&](const QString &, const QString &x) { gefragt += x; return ja; });
            const auto einsetzen = [&](const QString &name, const QString &club) {
                QTimer::singleShot(0, a, [&, name, club] {
                    QWidget *d = QApplication::activeModalWidget();
                    if (!d)
                        return;
                    auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
                    auto *kandidat = d->findChild<QComboBox *>(QStringLiteral("wrAusfallKandidat"));
                    auto *n = d->findChild<QLineEdit *>(QStringLiteral("wrNeuName"));
                    d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"))->setCurrentIndex(0);
                    d->findChild<QRadioButton *>(QStringLiteral("wrAusfallErsatz"))->setChecked(true);
                    for (QCheckBox *c : d->findChildren<QCheckBox *>())
                        c->setChecked(c->objectName() != QStringLiteral("wrAusfallStreichen"));
                    d->findChild<QLineEdit *>(QStringLiteral("wrAusfallGrund"))->setText(QStringLiteral("Selbsttest"));
                    const bool vorherWeg = !n->isVisibleTo(d);
                    kandidat->setCurrentIndex(kandidat->findData(0));
                    felder = vorherWeg && n->isVisibleTo(d) && !ok->isEnabled();
                    n->setText(name);
                    d->findChild<QLineEdit *>(QStringLiteral("wrNeuVerein"))->setText(club);
                    vorschlag = d->findChild<QLineEdit *>(QStringLiteral("wrNeuLtv"))->text() == QString::fromStdString(sicher.wertungsrichter.front().verein.ltv);
                    if (!bildPfad.isEmpty())
                        d->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-ablauf-wr-ersatz-neu.png")));
                    ok->click();
                    if (d->isVisible())
                        static_cast<QDialog *>(d)->reject();
                });
                a->wrAusfallAktion()->trigger();
            };
            const int erster = t.wertungsrichterIds.front();
            einsetzen(QStringLiteral("  Kim   Einspringer "), verein);
            const bool nein = felder && vorschlag && f.veranstaltung().wertungsrichter.size() == sicher.wertungsrichter.size()
                              && t.wertungsrichterIds.front() == erster && gefragt.contains(QStringLiteral("Kim Einspringer"));
            einsetzen(QStringLiteral("ersatz selbsttest"), QString()); // sitzt seit eben im Gericht
            const auto &pool = sicher.wertungsrichter;
            const auto frei = std::find_if(pool.begin(), pool.end(), [&](const Wertungsrichter &w) {
                return std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), w.id) == t.wertungsrichterIds.end();
            });
            if (frei != pool.end())
                einsetzen(QString::fromStdString(frei->name).toUpper(), QString());
            const bool doppelt = gemeldet.size() == 2 && gemeldet.front().contains(QStringLiteral("gehört schon zum Wertungsgericht"))
                                 && gemeldet.back().contains(QStringLiteral("steht schon in der Liste"))
                                 && f.veranstaltung().wertungsrichter.size() == sicher.wertungsrichter.size();
            ja = true;
            einsetzen(QStringLiteral("Kim Einspringer"), QStringLiteral("TC Nirgendwo"));
            const Wertungsrichter &neu = f.veranstaltung().wertungsrichter.back();
            const bool drin = f.veranstaltung().wertungsrichter.size() == sicher.wertungsrichter.size() + 1 && neu.name == "Kim Einspringer"
                              && neu.verein.name == "TC Nirgendwo" && !neu.kennung.empty() && t.wertungsrichterIds.front() == neu.id
                              && effektiveWertungsrichter(t, t.runden[0]).front() == erster
                              && t.ablauf.vermerke.back().text.find("Kim Einspringer") != std::string::npos;
            pruefe(nein, QStringLiteral("Ersatz: neue Person im Dialog, Verein ergänzt den LTV; „Nein“ lässt Liste und Gericht unverändert"));
            pruefe(doppelt, QStringLiteral("Ersatz: wer schon in der Liste steht, wird ausgewählt statt doppelt angelegt"));
            pruefe(drin, QStringLiteral("Ersatz: neue Person steht in der Liste, im Gericht ab der nächsten Runde und im Vermerk"));
            alles = sicher;
            a->setzeRueckfrage([](const QString &, const QString &) { return true; });
            a->setzeMeldung([](const QString &, const QString &x) { qInfo("Ablauf: %s", qPrintable(x)); });
            a->zeige(0);
        }
        if (paare == 14 && ri == 0) {
            // Schrittbegrenzung (TSO F I 10): setzen, ersetzen, zurücknehmen; nichts bleibt stehen.
            const int nr = r.startnummern.front();
            const bool frei = a->schrittkontrolleFreigegeben();
            a->trageSchrittvermerkEin(nr, false);
            const bool verwarnt = r.schrittvermerke.size() == 1 && !r.schrittvermerke[0].disqualifikation;
            a->trageSchrittvermerkEin(nr, true);
            auto istDq = [&] {
                const auto d = disqualifizierte(t);
                return std::find(d.begin(), d.end(), nr) != d.end();
            };
            const bool ersetzt = r.schrittvermerke.size() == 1 && r.schrittvermerke[0].disqualifikation && istDq();
            a->entferneSchrittvermerkFuer(nr);
            int berichtszeilen = 0;
            for (const auto &e : t.ablauf.vermerke)
                berichtszeilen += e.art == "Kontrollkommission";
            pruefe(frei && verwarnt && ersetzt && r.schrittvermerke.empty() && !istDq()
                       && berichtszeilen == 3,
                   QStringLiteral("Ablauf: Schrittbegrenzung Verwarnung → Disqualifikation → zurückgenommen, "
                                  "3 Vermerke im Protokoll"));
            {
                // Verwarnung schon laut Startliste der ESV: Die nächste wird zur Disqualifikation, aber nur nach Rückfrage.
                const auto vermerkeVorher = t.ablauf.vermerke;
                Veranstaltung &alles = const_cast<Veranstaltung &>(f.veranstaltung());
                Starter *s = nullptr;
                for (const Meldung &m : t.meldungen)
                    if (m.startnummer == nr)
                        s = findeStarter(alles, m.starterId);
                const auto buch = s->startbuch;
                s->startbuch.assign(1, Startbuchstand{});
                s->startbuch[0].turnierart = t.turnierart;
                s->startbuch[0].verwarnungSchritt = true;
                QString gefragt;
                bool antwort = false;
                a->setzeRueckfrage([&](const QString &, const QString &x) { gefragt = x; return antwort; });
                const bool nein = !a->vermerkeSchrittbegrenzung(nr, false) && r.schrittvermerke.empty() && gefragt.contains(QStringLiteral("ESV"));
                antwort = true;
                const bool ja = a->vermerkeSchrittbegrenzung(nr, false) && istDq();
                a->entferneSchrittvermerkFuer(nr);
                a->setzeRueckfrage([](const QString &, const QString &) { return true; });
                s->startbuch = buch;
                const_cast<Turnier &>(t).ablauf.vermerke = vermerkeVorher;
                pruefe(nein && ja && r.schrittvermerke.empty(),
                       QStringLiteral("Ablauf: zweite Verwarnung wegen Schrittbegrenzung wird nach Rückfrage zur Disqualifikation"));
            }
            // Ersatzwertungsrichter nach Beginn ohne Chairperson: Warnung statt Sperre, mit Pflichtangabe, wer entschieden hat (TSO D 8.2, D 6.2).
            {
                const auto vorher = t.wertungsrichterIds;
                const Turnier sicher = t;
                const size_t vermerkeVorher = t.ablauf.vermerke.size();
                const int ersatz = f.veranstaltung().wertungsrichter.back().id;
                const bool ohneName = !a->ersetzeWertungsrichter(vorher.front(), ersatz, QStringLiteral("Test"), true);
                const bool ohneGrund = !a->ersetzeWertungsrichter(vorher.front(), ersatz, QStringLiteral(" "), false, false, QStringLiteral("Kim Muster"));
                pruefe(ohneName && ohneGrund && t.wertungsrichterIds == vorher && t.ablauf.vermerke.size() == vermerkeVorher,
                       QStringLiteral("Ablauf: Ersatz-WR ohne Chairperson nur mit Angabe, wer entschieden hat, und Begründung"));
                // Über den Dialog, als Tausch ohne Ausfall: Die Warnung steht da, ohne Namen geht es nicht weiter.
                QString gemeldet, warntext;
                bool warnt = false, wartet = false;
                a->setzeMeldung([&](const QString &, const QString &x) { gemeldet = x; });
                QTimer::singleShot(0, a, [&] {
                    QWidget *d = QApplication::activeModalWidget();
                    if (!d)
                        return;
                    auto *w = d->findChild<QLabel *>(QStringLiteral("wrAusfallWarnung"));
                    auto *wer = d->findChild<QLineEdit *>(QStringLiteral("wrAusfallEntschieden"));
                    auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
                    auto *ersetzen = d->findChild<QRadioButton *>(QStringLiteral("wrAusfallErsatz"));
                    auto *kandidat = d->findChild<QComboBox *>(QStringLiteral("wrAusfallKandidat"));
                    const bool vorherWeg = !w->isVisibleTo(d) && !wer->isVisibleTo(d);
                    d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"))->setCurrentIndex(0);
                    ersetzen->setChecked(true);
                    kandidat->setCurrentIndex(kandidat->findData(ersatz));
                    d->findChild<QLineEdit *>(QStringLiteral("wrAusfallGrund"))->setText(QStringLiteral("Tausch mit einem anderen Turnier"));
                    warntext = w->text();
                    warnt = vorherWeg && w->isVisibleTo(d) && wer->isVisibleTo(d) && ok->text() == QStringLiteral("Ersatz einsetzen");
                    ok->click();
                    wartet = d->isVisible() && gemeldet.contains(QStringLiteral("wer entschieden hat"));
                    if (!bildPfad.isEmpty())
                        d->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-ablauf-wr-ersatz-ohne-chairperson.png")));
                    wer->setText(QStringLiteral("Kim Muster, LTV-Sportwart, telefonisch"));
                    ok->click();
                    if (d->isVisible())
                        static_cast<QDialog *>(d)->reject();
                });
                a->wrAusfallAktion()->trigger();
                const QString vermerk = QString::fromStdString(t.ablauf.vermerke.back().text);
                const Gerichtswechsel *wechsel = letzterGerichtswechsel(t);
                pruefe(warnt && wartet && warntext.contains(QStringLiteral("D 8.2")) && warntext.contains(QStringLiteral("D 6.2"))
                           && t.wertungsrichterIds.front() == ersatz && wechsel && wechsel->entschiedenVon == "Kim Muster, LTV-Sportwart, telefonisch"
                           && t.ablauf.vermerke.back().art == "Wertungsgericht" && vermerk.contains(QStringLiteral("Einsatz nach Turnierbeginn (TSO D 8.2), keine Chairperson benannt (D 6.2)"))
                           && vermerk.contains(QStringLiteral("entschieden von Kim Muster")) && vermerk.contains(QStringLiteral("Tausch mit einem anderen Turnier")),
                       QStringLiteral("Ablauf: Tausch ohne Chairperson mit Warnung, Pflichtangabe und Vermerk (%1)").arg(vermerk));
                QStringList gefragt;
                a->setzeTexteingabe([&](const QString &, const QString &x) { gefragt << x; return QStringLiteral("Kim Muster"); });
                pruefe(a->nimmWrWechselZurueck() && t.wertungsrichterIds == vorher && gefragt.size() == 2
                           && gefragt.back().contains(QStringLiteral("hat Kim Muster, LTV-Sportwart, telefonisch entschieden")),
                       QStringLiteral("Ablauf: Rücknahme eines Tauschs ohne Chairperson fragt, wer entschieden hat"));
                a->setzeTexteingabe({});
                a->setzeMeldung([](const QString &, const QString &x) { qInfo("Ablauf: %s", qPrintable(x)); });
                const_cast<Turnier &>(t) = sicher;
                a->zeige(0);
            }
            // WDSF: gleichbleibende Zahl. Ersatz zuerst, Weiterwerten mit Warnung, später rückt jemand ein.
            if (t.wertungsrichterIds.size() > 3) {
                const Turnier sicher = t;
                auto &tm = const_cast<Turnier &>(t);
                tm.wdsfNummer = "4711";
                a->zeige(0);
                const auto voll = t.wertungsrichterIds;
                const int weg = voll.front(), neu = f.veranstaltung().wertungsrichter.back().id;
                bool ersatzZuerst = false, warnt = false, rein = false;
                a->setzeRueckfrage([](const QString &, const QString &) { return true; });
                QTimer::singleShot(0, a, [&] {
                    QWidget *d = QApplication::activeModalWidget();
                    if (!d)
                        return;
                    auto *w = d->findChild<QLabel *>(QStringLiteral("wrAusfallZahlWarnung"));
                    ersatzZuerst = d->findChild<QRadioButton *>(QStringLiteral("wrAusfallErsatz"))->isChecked() && !w->isVisibleTo(d);
                    d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"))->setCurrentIndex(0);
                    d->findChild<QRadioButton *>(QStringLiteral("wrAusfallWeiter"))->setChecked(true);
                    warnt = w->isVisibleTo(d);
                    d->findChild<QLineEdit *>(QStringLiteral("wrAusfallGrund"))->setText(QStringLiteral("Selbsttest"));
                    if (!bildPfad.isEmpty())
                        d->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-ablauf-wr-ausfall-wdsf.png")));
                    d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
                    if (d->isVisible())
                        static_cast<QDialog *>(d)->reject();
                });
                a->wrAusfallAktion()->trigger();
                const bool ohne = t.wertungsrichterIds.size() + 1 == voll.size() && ausgefalleneOhneErsatz(t) == std::vector<int>{weg}
                                  && t.ablauf.vermerke.back().text.find("bleibt er bei der WDSF gemeldet") != std::string::npos;
                QTimer::singleShot(0, a, [&] {
                    QWidget *d = QApplication::activeModalWidget();
                    if (!d)
                        return;
                    auto *wer = d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"));
                    auto *kandidat = d->findChild<QComboBox *>(QStringLiteral("wrAusfallKandidat"));
                    const int zeile = wer->findText(QStringLiteral("noch ohne Ersatz"), Qt::MatchContains);
                    d->findChild<QRadioButton *>(QStringLiteral("wrAusfallWeiter"))->setChecked(true);
                    wer->setCurrentIndex(zeile);
                    rein = zeile >= 0 && d->findChild<QRadioButton *>(QStringLiteral("wrAusfallErsatz"))->isChecked()
                           && !d->findChild<QRadioButton *>(QStringLiteral("wrAusfallWeiter"))->isEnabled() && kandidat->findData(weg) < 0;
                    kandidat->setCurrentIndex(kandidat->findData(neu));
                    if (auto *e = d->findChild<QLineEdit *>(QStringLiteral("wrAusfallEntschieden")); e->isVisibleTo(d))
                        e->setText(QStringLiteral("Kim Muster"));
                    d->findChild<QLineEdit *>(QStringLiteral("wrAusfallGrund"))->setText(QStringLiteral("rückt ein"));
                    if (!bildPfad.isEmpty())
                        d->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-ablauf-wr-einruecken-wdsf.png")));
                    d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
                    if (d->isVisible())
                        static_cast<QDialog *>(d)->reject();
                });
                a->wrAusfallAktion()->trigger();
                pruefe(ersatzZuerst && warnt && ohne && rein && t.wertungsrichterIds.size() == voll.size() && t.wertungsrichterIds.front() == neu
                           && ausgefalleneOhneErsatz(t).empty(),
                       QStringLiteral("Ablauf: WDSF-Zahl bleibt gleich (Ersatz zuerst %1, Warnung %2, Ausfall %3, Einrücken %4)")
                           .arg(ersatzZuerst).arg(warnt).arg(ohne).arg(rein));
                tm = sicher;
                a->zeige(0);
            }
            // Eine benannte Chairperson lässt sich nach Beginn nicht spurlos entfernen, sonst wäre ihre Entscheidung über einen Ersatz umgehbar.
            {
                Turnier probe = t;
                probe.rollen.chairmanId = f.veranstaltung().funktionaere.front().id;
                Rollen ohne = probe.rollen;
                ohne.chairmanId = 0;
                QString gefragt;
                const auto antworte = [&](const QString &grund) {
                    return leitungswechselBestaetigt(a, f.veranstaltung(), probe, ohne, "2027-03-01T20:00:00",
                                                     [&, grund](const QString &, const QString &x) { gefragt = x; return grund; });
                };
                const size_t vorher = probe.ablauf.vermerke.size();
                const bool abgelehnt = !antworte(QString()) && probe.ablauf.vermerke.size() == vorher;
                const bool vermerkt = antworte(QStringLiteral("nicht erreichbar")) && probe.ablauf.vermerke.size() == vorher + 1;
                const QString text = vermerkt ? QString::fromStdString(probe.ablauf.vermerke.back().text) : QString();
                pruefe(abgelehnt && vermerkt && !gefragt.contains(QStringLiteral("D 2.2")) && text.contains(QStringLiteral("Chairperson gewechselt"))
                           && text.endsWith(QStringLiteral("Begründung: nicht erreichbar")),
                       QStringLiteral("Ablauf: Chairperson nach Beginn nur mit Begründung und Vermerk zu entfernen (%1)").arg(text));
            }
            // Leitungswechsel nach Turnierbeginn (TSO D 2.2): leere Begründung bricht ab, mit Begründung Vermerk.
            QComboBox *tl = a->turnierleiterWahl();
            const int altTl = t.rollen.turnierleiterId;
            int anderer = -1;
            for (int i = 0; i < tl->count(); ++i)
                if (tl->itemData(i).toInt() != altTl && tl->itemData(i).toInt() > 0)
                    anderer = i;
            if (anderer >= 0 && turnierHatBegonnen(t)) {
                a->setzeTexteingabe([](const QString &, const QString &) { return QString(); });
                a->waehleTurnierleiter(anderer);
                const bool abgelehnt = t.rollen.turnierleiterId == altTl;
                a->setzeTexteingabe(
                    [](const QString &, const QString &) { return QStringLiteral("Erkrankung (Selbsttest)"); });
                a->waehleTurnierleiter(anderer);
                const bool gewechselt = t.rollen.turnierleiterId == tl->itemData(anderer).toInt();
                const bool vermerkt = !t.ablauf.vermerke.empty() && t.ablauf.vermerke.back().art == "Turnierleitung"
                                      && t.ablauf.vermerke.back().text.find("Erkrankung") != std::string::npos;
                pruefe(abgelehnt && gewechselt && vermerkt,
                       QStringLiteral("Ablauf: Leitungswechsel nach Beginn ohne Begründung abgelehnt, "
                                      "mit Begründung vermerkt (TSO D 2.2)"));
                a->setzeTexteingabe(
                    [](const QString &, const QString &) { return QStringLiteral("Rückwechsel (Selbsttest)"); });
                a->waehleTurnierleiter(std::max(0, tl->findData(altTl)));
                a->setzeTexteingabe({});
            } else {
                pruefe(false, QStringLiteral("Ablauf: Leitungswechsel prüfbar (zweiter Turnierleiter %1, begonnen %2)")
                                  .arg(anderer)
                                  .arg(turnierHatBegonnen(t)));
            }
        }
        if (end && paare == 14) {
            Rundenausfall ausfall;
            ausfall.startnummer = r.startnummern.back();
            ausfall.abTanz = 2;
            ausfall.art = Ausfallart::Aufgabe;
            ausfall.begruendung = "Aufgabe im dritten Tanz (Selbsttest)";
            a->trageAusfallEin(ausfall);
        }
        if (paare == 14 && ri == 0) {
            // Rückfrage im Check-in nennt die Wertungen (wie „Neu beginnen“ im Reiter Runden); „Nein“ ändert nichts.
            const int wertungenVorher = erfassteWertungen(r);
            a->zurueck();
            a->zurueck();
            const bool imCheckin = t.ablauf.schritt == Ablaufschritt::Checkin;
            const int nr = r.startnummern.back();
            // In dieser Runde ist gewertet: Der Check-in nimmt das Paar nicht mehr heraus (Prüfrunde 2026-12-31, CH-1).
            QString verweigert;
            a->setzeMeldung([&verweigert](const QString &, const QString &text) { verweigert = text; });
            a->setzeAnwesenheit(nr, Anwesenheit::FehltEntschuldigt);
            a->setzeMeldung([](const QString &, const QString &x) { qInfo("Ablauf: %s", qPrintable(x)); });
            Meldung *gemeldet = const_cast<Meldung *>(findeMeldung(t, nr));
            pruefe(gemeldet && gemeldet->anwesenheit == Anwesenheit::Anwesend && verweigert.contains(QStringLiteral("Ausfall / Disqualifikation")),
                   QStringLiteral("Ablauf Check-in: Paar mit Wertungen lässt sich nicht auf „fehlt“ setzen (%1)").arg(verweigert));
            // So kann es aber in älteren Dateien stehen; „anwesend“ stellt es dann richtig.
            if (gemeldet)
                gemeldet->anwesenheit = Anwesenheit::FehltEntschuldigt;
            QString gefragt;
            a->setzeRueckfrage([&gefragt](const QString &, const QString &text) {
                gefragt = text;
                return false;
            });
            const bool abgelehnt = !a->weiter();
            a->setzeRueckfrage([](const QString &, const QString &) { return true; });
            const bool unveraendert = t.runden.size() == 1 && erfassteWertungen(t.runden.front()) == wertungenVorher
                                      && t.ablauf.schritt == Ablaufschritt::Checkin;
            a->setzeAnwesenheit(nr, Anwesenheit::Anwesend);
            const bool wieder = a->weiter() && a->weiter() && t.ablauf.schritt == Ablaufschritt::Wertung
                                && erfassteWertungen(t.runden.front()) == wertungenVorher;
            pruefe(imCheckin && abgelehnt && unveraendert && wieder && wertungenVorher > 0
                       && gefragt.contains(QStringLiteral("Anwesenheit hat sich geändert"))
                       && gefragt.contains(QStringLiteral("samt %1 erfasster Wertungen wird gelöscht").arg(wertungenVorher))
                       && gefragt.contains(QStringLiteral("automatische Sicherung ist nicht möglich")),
                   QStringLiteral("Ablauf Check-in: Rückfrage nennt %1 Wertungen und die Sicherung, „Nein“ lässt alles stehen")
                       .arg(wertungenVorher));
            const QString quali = rundenErsetzenText(Kontext{}, t, 0, false, QStringLiteral("Anderes Starterfeld."));
            pruefe(quali.startsWith(QStringLiteral("Anderes Starterfeld.")) && quali.contains(QStringLiteral("Die folgende Runde samt"))
                       && quali.endsWith(QStringLiteral("Fortfahren?")),
                   QStringLiteral("Rückfragetext Runden ersetzen: Anlass vorn, Zahl der Wertungen, „Fortfahren?“"));
        }
        bild(QStringLiteral("runde-%1-wertung").arg(ri));
        if (paare == 14 && ri == 1)
            unterlagenWahlTest(f, a, bild);
        // In der letzten Runde ist von keiner nächsten die Rede (Prüfrunde 31.12.2026).
        const bool letzte = istPlatzierungsrunde(t.runden[static_cast<size_t>(ri)]) && ri + 1 == static_cast<int>(t.runden.size());
        pruefe(a->gerichtswechselText().contains((letzte ? QStringLiteral("Die laufende Runde (%1) ist die letzte; sie wird mit %2")
                                                         : QStringLiteral("ab der nächsten Runde; die laufende Runde (%1) wird mit %2"))
                                                     .arg(kernText(rundenName(t, ri)), a->zettelLeiste()->eintraege().front().kennung)),
               QStringLiteral("Wertungen erfassen: Wechsel im Wertungsgericht gilt nach der ersten Wertung nicht für die laufende Runde (%1)")
                   .arg(a->gerichtswechselText()));
        if (kuerzelRunde) {
            // B5: „Weiter“ per Tastenkürzel, wenn freigegeben.
            auto *kuerzel = a->findChild<QShortcut *>(QStringLiteral("weiterKuerzel"));
            const bool frei = a->weiterKnopf()->isEnabled();
            if (kuerzel)
                emit kuerzel->activated();
            const bool ok = frei && t.ablauf.schritt == Ablaufschritt::Qualifikation;
            pruefe(ok, QStringLiteral("Ablauf %1 Paare: Wertung auswerten per Strg+Rechts").arg(paare));
            if (!ok)
                return;
        } else if (!schritt(QStringLiteral("Wertung auswerten")))
            return;
        if (end) {
            pruefe(a->ergebnis()->rowCount() == n,
                   QStringLiteral("Ablauf: Endrundenergebnis enthält alle %1 Finalpaare").arg(n));
            {
                const Beschlussrahmen rahmen = beschlussrahmen(t, regelnDesTurniers(f.veranstaltung(), t));
                const QAction *b = a->beschlussAktion();
                pruefe(b->isVisible() == rahmen.erlaubt && !a->ergebnis()->legende().contains(QStringLiteral("SR")),
                       QStringLiteral("Endrundenergebnis: „Aufstieg durch Beschluss …“ nur, wo die Regel gilt; „SR“ nur nach Stichrunde"));
            }
            pruefe(!a->stichrundenKnopf()->isVisibleTo(a),
                   QStringLiteral("Ablauf %1 Paare: ohne geteilten Platz 1 kein Knopf „Stichrunde um Platz 1 …“").arg(paare));
            if (paare == 14) {
                // Aufgabe in der Endrunde: Vermerk in der Zeile, Grund im Tooltip; sonst keine Zeile mit Vermerk.
                int mitVermerk = 0;
                bool richtig = false;
                for (int z = 0; z < a->ergebnis()->rowCount(); ++z) {
                    const QTableWidgetItem *it = a->ergebnis()->item(z, 2);
                    if (!it->text().contains(QStringLiteral("Aufgabe")))
                        continue;
                    ++mitVermerk;
                    richtig = a->ergebnis()->item(z, 1)->text() == QString::number(r.startnummern.back())
                              && it->text().endsWith(QStringLiteral("(Aufgabe ab Wiener Walzer)"))
                              && it->toolTip().contains(QStringLiteral("Aufgabe im dritten Tanz (Selbsttest)"));
                }
                pruefe(mitVermerk == 1 && richtig,
                       QStringLiteral("Ablauf: Endrundenergebnis vermerkt die Aufgabe beim Paar, Grund im Tooltip"));
            }
            {
                // F7a: Zuständigkeit bei Gleichstand um Platz 1 je Regelwerksfassung.
                const bool neu = regelnDesTurniers(f.veranstaltung(), t).regeln.zustaendig.gleichstandPlatzEins == "veranstalter";
                const QString tip = a->stichrundenKnopf()->toolTip();
                pruefe(neu ? tip.contains(QStringLiteral("Veranstalter entscheidet")) && tip.contains(QStringLiteral("Anhang 2 Regel 11"))
                           : tip.contains(QStringLiteral("Turnierleiter kann")),
                       QStringLiteral("Ablauf: Gleichstand um Platz 1 – Text nach %1").arg(neu ? QStringLiteral("TSO 2027") : QStringLiteral("TSO 2026")));
            }
            if (regelnDesTurniers(f.veranstaltung(), t).regeln.verfahrenFuer("stichrunde") == "skating") {
                // Stichrunde um Platz 1 (kern/stichrunde.h) auf einem künstlich geteilten
                // Platz 1 durchspielen; danach wird der Endstand unverändert zurückgesetzt.
                auto &tm = const_cast<Turnier &>(t); // dasselbe Objekt wie in der Ablaufseite
                const int ti = static_cast<int>(&t - &f.veranstaltung().turniere.front());
                const Turnier vorher = tm;
                Runde &er = tm.runden.back();
                const std::vector<std::string> zwei{effektiveTaenze(tm, er).at(0), effektiveTaenze(tm, er).at(1)};
                const std::size_t w = effektiveWertungsrichter(tm, er).size(), np = er.startnummern.size();
                er.taenze = zwei;
                er.lifts.clear();
                er.ausfaelle.clear();
                er.schrittvermerke.clear();
                er.wertungen.assign(2, std::vector<std::vector<int>>(np, std::vector<int>(w, 0)));
                for (std::size_t d = 0; d < 2; ++d)
                    for (std::size_t j = 0; j < w; ++j)
                        for (std::size_t k = 0; k < np; ++k)
                            er.wertungen[d][k][j] = k >= 2 ? static_cast<int>(k) + 1 : ((d * w + j) % 2 == 0) == (k == 0) ? 1 : 2;
                tm.stichrunden.clear();
                a->zeige(ti);
                pruefe(!a->weiterKnopf()->isEnabled() && a->stichrundenKnopf()->property("hauptaktion").toBool()
                           && a->statusZeile()->property("zustand").toString() == QStringLiteral("wartet"),
                       QStringLiteral("Ablauf: offener Gleichstand um Platz 1 hält „Weiter“ auf, die Stichrunde ist die Hauptaktion"));
                tf->aktualisiereStand();
                pruefe(tf->standFeld()->text().contains(QStringLiteral("läuft · Platz 1 geteilt")),
                       QStringLiteral("Ablauf: vor der Entscheidung über den Gleichstand nicht „fertig“ (%1)").arg(tf->standFeld()->text()));
                bild(QStringLiteral("gleichstand"));
                {
                    // Echte Rückfrage: Esc und Eingabe brechen ab und vermerken nichts; erst der Knopf
                    // „Platz bleibt geteilt“ hält die Entscheidung im Turnierbericht fest.
                    const Turnier geteilt = tm;
                    auto antworte = [&](int taste, const QString &knopf) {
                        QTimer::singleShot(0, a, [&, taste, knopf] {
                            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                            if (!box)
                                return;
                            if (taste) {
                                QKeyEvent druck(QEvent::KeyPress, taste, Qt::NoModifier);
                                QApplication::sendEvent(taste == Qt::Key_Escape ? static_cast<QWidget *>(box) : box->defaultButton(), &druck);
                            }
                            for (QAbstractButton *b : box->buttons())
                                if (!knopf.isEmpty() && b->text().remove(u'&') == knopf)
                                    b->click();
                            if (box->isVisible())
                                box->reject();
                        });
                        a->stichrundenKnopf()->click();
                    };
                    const std::size_t n = tm.ablauf.vermerke.size();
                    a->setzeRueckfrage({});
                    antworte(Qt::Key_Escape, {});
                    const bool escLeer = tm.ablauf.vermerke.size() == n && tm.stichrunden.empty();
                    antworte(Qt::Key_Return, {});
                    const bool eingabeLeer = tm.ablauf.vermerke.size() == n && tm.stichrunden.empty();
                    antworte(0, QStringLiteral("Platz bleibt geteilt"));
                    const bool vermerkt = tm.ablauf.vermerke.size() == n + 1 && tm.stichrunden.empty();
                    pruefe(a->weiterKnopf()->isEnabled() && !a->stichrundenKnopf()->property("hauptaktion").toBool(),
                           QStringLiteral("Ablauf: nach „Platz bleibt geteilt“ geht es weiter"));
                    pruefe(escLeer && eingabeLeer && vermerkt,
                           QStringLiteral("Ablauf: Rückfrage bei geteiltem Platz 1 – Abbruch vermerkt nichts, „Platz bleibt geteilt“ schon"));
                    a->setzeRueckfrage([](const QString &, const QString &) { return true; });
                    tm = geteilt;
                    a->zeige(ti);
                }
                const auto alterErsatz = druckoptionenAbfangen();
                druckoptionenAbfangen() = [](QDialog &d) {
                    auto *sd = qobject_cast<StichrundenDialog *>(&d);
                    if (!sd)
                        return false;
                    // Zweites Paar gewinnt in allen Tänzen bei allen Wertungsrichtern.
                    for (int j = 0; j < sd->richterZahl(); ++j)
                        for (int d2 = 0; d2 < static_cast<int>(sd->stichrunde().wertungen.size()); ++d2) {
                            sd->setzePlatz(j, d2, 0, 2);
                            sd->setzePlatz(j, d2, 1, 1);
                        }
                    return true;
                };
                const bool angeboten = a->stichrundenKnopf()->isVisibleTo(a);
                a->stichrundenKnopf()->click(); // ansetzen, dann erst (nach dem Tanzen) erfassen
                pruefe(tm.stichrunden.size() == 1 && tm.stichrunden.front().erfassteZettel.empty()
                           && a->stichrundenKnopf()->text() == QStringLiteral("Stichrunde erfassen …"),
                       QStringLiteral("Ablauf: Stichrunde wird erst angesetzt, die Zettel kommen danach"));
                pruefe(!a->weiterKnopf()->isEnabled() && a->stichrundenKnopf()->property("hauptaktion").toBool(),
                       QStringLiteral("Ablauf: eine angesetzte Stichrunde hält „Weiter“ auf, bis sie gewertet ist"));
                bild(QStringLiteral("stichrunde-angesetzt"));
                a->stichrundenKnopf()->click();
                druckoptionenAbfangen() = alterErsatz;
                pruefe(angeboten && a->stichrundenKnopf()->isVisibleTo(a),
                       QStringLiteral("Ablauf: Knopf für die Stichrunde bei geteiltem Platz 1 und solange sie angesetzt ist"));
                const Gesamtergebnis g = gesamtergebnisImTurnier(tm);
                const bool platz = tm.stichrunden.size() == 1 && !g.zeilen.empty() && g.zeilen[0].startnummer == er.startnummern[1]
                                   && g.zeilen[0].platz == (Platzbereich{1, 1}) && g.zeilen[1].platz == (Platzbereich{2, 2});
                pruefe(platz, QStringLiteral("Ablauf: Stichrunde um Platz 1 angesetzt, gewertet, nur Platz 1/2 neu vergeben"));
                pruefe(a->hinweise()->text().contains(QStringLiteral("durch Stichrunde entschieden"))
                           && !a->hinweise()->text().contains(QStringLiteral("ist angesetzt"))
                           && a->stichrundenKnopf()->text() == QStringLiteral("Stichrunde ansehen/ändern …")
                           && a->ergebnis()->legende().contains(QStringLiteral("SR")),
                       QStringLiteral("Ablauf: gewertete Stichrunde als entschieden, Knopf zum Ansehen, „SR“ in der Legende (%1)")
                           .arg(a->hinweise()->text()));
                const Dokument zet = erzeuge(f.veranstaltung(), {Liste::StichrundenZettel, ti, 0});
                const Dokument wer = erzeuge(f.veranstaltung(), {Liste::Stichrundenwertung, ti, 0});
                const Dokument ber = turnierbericht(f.veranstaltung(), ti);
                const bool imBericht = std::any_of(ber.abschnitte.begin(), ber.abschnitte.end(), [](const Abschnitt &x) {
                    return x.ueberschrift == QStringLiteral("Stichrunden") && !x.zeilen.isEmpty()
                           && x.zeilen.front().zellen.last().contains(QStringLiteral("Stichrunde um Platz 1"));
                });
                pruefe(zet.fehler.isEmpty() && zet.zettel.size() == static_cast<int>(w * taenzeDerStichrunde(tm, tm.stichrunden.front()).size()) && wer.fehler.isEmpty() && imBericht
                           && a->stichrundenStand()->text().contains(QStringLiteral("Stichrunde um Platz 1")),
                       QStringLiteral("Ablauf: Stichrunde – Zettel, Wertung und Turnierbericht über die Vorschau verfügbar"));
                bild(QStringLiteral("stichrunde"));
                // Prüfrunde 2, SK-2: Der Ausfall steht im Turnierbericht und auf der Wertungstabelle, das andere Paar gewinnt.
                druckoptionenAbfangen() = [](QDialog &d) {
                    auto *sd = qobject_cast<StichrundenDialog *>(&d);
                    if (sd)
                        sd->setzeAusfall(1, 0);
                    return sd != nullptr;
                };
                a->stichrundenKnopf()->click();
                druckoptionenAbfangen() = alterErsatz;
                {
                    const QString satz = QStringLiteral("Nr. %1 ist zur Stichrunde nicht angetreten").arg(er.startnummern[1]);
                    const auto steht = [&](const Dokument &x) {
                        return std::any_of(x.abschnitte.begin(), x.abschnitte.end(), [&](const Abschnitt &y) {
                            if (y.ueberschrift == QStringLiteral("Entscheidungen und Vermerke")) // dort steht der Satz ohnehin
                                return false;
                            return y.hinweise.join(u' ').contains(satz)
                                   || std::any_of(y.zeilen.begin(), y.zeilen.end(), [&](const Zeile &z) { return z.zellen.join(u' ').contains(satz); });
                        });
                    };
                    const bool vermerk = std::any_of(tm.ablauf.vermerke.begin(), tm.ablauf.vermerke.end(),
                                                     [&](const Vermerk &x) { return QString::fromStdString(x.text).contains(satz); });
                    const bool gedruckt = steht(erzeuge(f.veranstaltung(), {Liste::Stichrundenwertung, ti, 0}));
                    const bool berichtet = steht(turnierbericht(f.veranstaltung(), ti));
                    const Gesamtergebnis e = gesamtergebnisImTurnier(tm);
                    pruefe(vermerk && gedruckt && berichtet && e.zeilen[0].startnummer == er.startnummern[0] && e.zeilen[1].platz == (Platzbereich{2, 2}),
                           QStringLiteral("Ablauf: Ausfall in der Stichrunde steht im Bericht und auf dem Druck, das andere Paar gewinnt (%1%2%3)").arg(vermerk).arg(gedruckt).arg(berichtet));
                    // Dialog neu geöffnet und zurückgenommen: Der Verlauf nennt auch das, einmal. Danach noch einmal ausgefallen.
                    const std::string nr = std::to_string(er.startnummern[1]);
                    const auto zahl = [&](const std::string &teil) {
                        return std::count_if(tm.ablauf.vermerke.begin(), tm.ablauf.vermerke.end(), [&](const Vermerk &x) { return x.text.find(teil) != std::string::npos; });
                    };
                    const std::string ausfall = "Nr. " + nr + " ist zur Stichrunde nicht angetreten", rueck = "Nr. " + nr + ": Ausfall in der Stichrunde zurückgenommen";
                    const auto oeffne = [&](const std::function<void(StichrundenDialog &)> &tu) {
                        druckoptionenAbfangen() = [tu](QDialog &dlg) {
                            auto *sd = qobject_cast<StichrundenDialog *>(&dlg);
                            if (sd)
                                tu(*sd);
                            return sd != nullptr;
                        };
                        a->stichrundenKnopf()->click();
                        druckoptionenAbfangen() = alterErsatz;
                    };
                    QString stand;
                    const auto merke = [&] { stand += QStringLiteral("%1/%2 ").arg(zahl(ausfall)).arg(zahl(rueck)); };
                    merke();
                    oeffne([](StichrundenDialog &sd) { sd.nimmAusfallZurueck(1); });
                    merke();
                    oeffne([](StichrundenDialog &sd) { // falsch angeklickt und gleich zurück: nichts zu vermerken
                        sd.setzeAusfall(1, 0);
                        sd.nimmAusfallZurueck(1);
                    });
                    merke();
                    const auto werte = [](StichrundenDialog &sd) {
                        for (int j = 0; j < sd.richterZahl(); ++j)
                            for (int d2 = 0; d2 < static_cast<int>(sd.stichrunde().wertungen.size()); ++d2) {
                                sd.setzePlatz(j, d2, 0, 1);
                                sd.setzePlatz(j, d2, 1, 2);
                            }
                    };
                    oeffne([&](StichrundenDialog &sd) { werte(sd); sd.setzeAusfall(1, 0); });
                    merke();
                    oeffne([&](StichrundenDialog &sd) { sd.nimmAusfallZurueck(1); werte(sd); sd.setzeAusfall(1, 0); }); // im selben Dialog
                    merke();
                    pruefe(stand == QStringLiteral("1/0 1/1 1/1 2/1 3/2 "), QStringLiteral("Ablauf: Rücknahme des Ausfalls in der Stichrunde steht im Verlauf (%1)").arg(stand));
                }
                tm = vorher;
                a->zeige(ti);
            }
            bild(QStringLiteral("ergebnis"));
            pruefe(a->weiterKnopf()->isEnabled() && !a->statusZeile()->isVisibleTo(a)
                       && !tf->standFeld()->text().contains(QStringLiteral("ER:"))
                       && tf->standFeld()->text().contains(QStringLiteral("fertig · Turnierende offen"))
                       && t.ablauf.zustand == Ablaufzustand::Laeuft,
                   QStringLiteral("Ablauf: mit dem Endergebnis „fertig · Turnierende offen“, der Ablauf läuft weiter (%1)").arg(tf->standFeld()->text()));
            if (!schritt(QStringLiteral("zum Turnierende")))
                return;
            pruefe(!a->weiter(), QStringLiteral("Ablauf: offene Unterlagen verhindern Abschluss"));
            {
                // B19: Restarbeit = wartet (gelb); nur echte Fehler (Wertungsgericht) = blockiert (rot).
                const auto punkte = offeneAbschlusspunkte(abschlusslageImTurnier(f.veranstaltung(), t, Abschlussangaben{}));
                const QString zustand = a->statusZeile()->property("zustand").toString();
                const QString text = a->statusZeile()->text();
                const bool wartet = zustand == QStringLiteral("wartet") && text.contains(QStringLiteral("vor dem Abschluss offen"));
                const bool blockiert = zustand == QStringLiteral("blockiert") && text.contains(QStringLiteral("Fehler"));
                pruefe(wartet || blockiert,
                       QStringLiteral("Turnierende: Stand neben dem Hauptknopf %1")
                           .arg(wartet ? QStringLiteral("gelb „… vor dem Abschluss offen“")
                                       : QStringLiteral("gesperrt wegen Fehler")));
                // Aufgabe 5: im Normalfall keine Unterschrift als offener Punkt, Hinweis auf die ESV.
                bool unterschriftOffen = false;
                for (int i = 0; i < a->offenePunkte()->count(); ++i)
                    unterschriftOffen |= a->offenePunkte()->item(i)->text().contains(QStringLiteral("Unterschrift"));
                pruefe(!unterschriftOffen && a->unterschrieben()->isHidden() && !a->papierhaft()->isChecked(),
                       QStringLiteral("Turnierende: ohne papierhafte Durchführung keine Unterschrift offen"));
                auto linien = [&] {
                    const Dokument b = turnierbericht(f.veranstaltung(), 0);
                    return b.abschnitte.isEmpty() ? -1 : static_cast<int>(b.abschnitte.last().unterschriften.size());
                };
                const int linienNormal = linien();
                a->papierhaft()->setChecked(true);
                const int linienPapier = linien();
                pruefe(linienNormal == 0 && linienPapier == (t.rollen.chairmanId ? 3 : 2), // R2-DTV-Z-03: Chairperson unterschreibt mit
                       QStringLiteral("Turnierbericht: Unterschriftslinien nur bei papierhafter Durchführung"));
                bool unterschriftDa = false;
                for (int i = 0; i < a->offenePunkte()->count(); ++i)
                    unterschriftDa |= a->offenePunkte()->item(i)->text().contains(QStringLiteral("Unterschriften"));
                const bool kaestchen = !a->unterschrieben()->isHidden();
                a->papierhaft()->setChecked(false);
                pruefe(unterschriftDa && kaestchen && !t.ablauf.papierhaft,
                       QStringLiteral("Turnierende: papierhafte Durchführung verlangt die Unterschriften (TSO D 7.2)"));
                // B20: Liste ohne inneres Scrollen, Platz für alle Zeilen.
                QListWidget *ol = a->offenePunkte();
                int zeilen = 0;
                for (int i = 0; i < ol->count(); ++i)
                    zeilen += ol->visualItemRect(ol->item(i)).height();
                pruefe(ol->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff && ol->height() >= zeilen,
                       QStringLiteral("Turnierende: Liste der offenen Punkte ohne Scrollen (%1 Zeilen)").arg(ol->count()));
                // B20: „Trotzdem abschließen …“ als normaler Knopf links neben dem Hauptknopf,
                // aber weder Hauptaktion noch Standardknopf.
                QPushButton *tz = a->trotzdemKnopf();
                pruefe(!tz->isFlat() && !tz->isDefault() && !tz->autoDefault() && !tz->property("hauptaktion").toBool()
                           && a->weiterKnopf()->property("hauptaktion").toBool() && tz->parentWidget() == a->weiterKnopf()->parentWidget()
                           && tz->geometry().right() <= a->weiterKnopf()->geometry().left(),
                       QStringLiteral("Turnierende: „Trotzdem abschließen …“ als normaler Knopf links neben dem Hauptknopf, nicht als Hauptaktion"));
                // B20: Fehler im Wertungsgericht mit Knopf; nach gewerteten Runden zu den Angaben der Wertungsrichter.
                const bool wgFehler = std::any_of(punkte.begin(), punkte.end(), [](const Abschlusspunkt &p) {
                    return p.aktion == Abschlussaktion::Wertungsgericht;
                });
                if (wgFehler) {
                    QPushButton *wg = nullptr;
                    for (int i = 0; i < ol->count(); ++i)
                        if (QWidget *w = ol->itemWidget(ol->item(i)))
                            for (QPushButton *b : w->findChildren<QPushButton *>())
                                if (b->text() == QStringLiteral("Angaben der Wertungsrichter …"))
                                    wg = b;
                    pruefe(wg != nullptr, QStringLiteral("Turnierende: Knopf „Angaben der Wertungsrichter …“ beim nicht mehr korrigierbaren Verstoß"));
                    if (wg) {
                        wg->click();
                        warte();
                        pruefe(f.wertungsrichterSeite()->isVisibleTo(&f),
                               QStringLiteral("Turnierende: der Knopf öffnet die Liste der Wertungsrichter, nicht die Zuteilung"));
                    }
                    bool klartext = false;
                    for (int i = 0; i < ol->count(); ++i)
                        klartext |= ol->item(i)->text().startsWith(QStringLiteral("Wertungsgericht: "))
                                    && ol->item(i)->text().contains(QStringLiteral("D 8.3.3"));
                    pruefe(klartext && text.contains(QStringLiteral("nicht mehr korrigierbar")) && !text.contains(QStringLiteral("erst korrigieren")),
                           QStringLiteral("Turnierende: Verstoß im Wertungsgericht im Klartext, nach gewerteten Runden nicht „erst korrigieren“ (%1)").arg(text));
                }
            }
            {
                // Nach der ersten Wertung zeigt die Zuteilung nur noch an, mit Grund; auch ein Umweg ändert nichts.
                f.zeigeSeite(Seitenart::Turnier, 0);
                TurnierSeite *ts = f.turnierSeite();
                ts->zeigeWertungsrichter();
                warte();
                const auto vorher = t.wertungsrichterIds;
                const int wertungen = erfassteWertungen(t.runden.front());
                bool fest = ts->zuteilungGesperrt()->isVisibleTo(ts)
                            && ts->zuteilungGesperrt()->text().contains(QStringLiteral("Wertungsrichter: Ausfall / Tausch …"));
                for (int z = 0; z < ts->wertungsrichterTabelle()->rowCount(); ++z) {
                    QTableWidgetItem *it = ts->wertungsrichterTabelle()->item(z, 0);
                    fest = fest && !(it->flags() & Qt::ItemIsUserCheckable);
                    const Qt::CheckState stand = it->checkState();
                    it->setCheckState(stand == Qt::Checked ? Qt::Unchecked : Qt::Checked);
                    fest = fest && ts->wertungsrichterTabelle()->item(z, 0)->checkState() == stand;
                }
                pruefe(fest && t.wertungsrichterIds == vorher && erfassteWertungen(t.runden.front()) == wertungen,
                       QStringLiteral("Zuteilung: nach der ersten Wertung gesperrt, Grund und Weg über „Wertungsrichter: Ausfall / Tausch …“ sichtbar"));
                if (!bildPfad.isEmpty())
                    foto(f, QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-ablauf-%1-zuteilung-gesperrt.png").arg(paare)));
            }
            // B14: Nachweis „Abweichende Zahl … genehmigt“ nur, wenn eine Genehmigung nötig war, dann vorbelegt.
            pruefe(ersatzId ? !a->genehmigtNachweis()->isHidden() && a->genehmigtNachweis()->isChecked()
                                  && a->genehmigtNachweis()->text().contains(QStringLiteral("Selbsttest"))
                            : a->genehmigtNachweis()->isHidden(),
                   QStringLiteral("Turnierende %1 Paare: Nachweis WR-Zahl %2").arg(paare)
                       .arg(ersatzId ? QStringLiteral("sichtbar und aus der Prüfung vorbelegt")
                                     : QStringLiteral("ausgeblendet (reguläre Zahl)")));
            {
                // B1: keine Haken; offene Punkte zuerst, Aktionen je Zeile, keine widersprüchlichen Zeilen.
                QListWidget *l = a->offenePunkte();
                bool ankreuzbar = false, ordnung = true, widerspruch = false, erledigtGesehen = false;
                int knoepfe = 0;
                for (int i = 0; i < l->count(); ++i) {
                    QListWidgetItem *it = l->item(i);
                    ankreuzbar |= (it->flags() & Qt::ItemIsUserCheckable) != 0;
                    const bool offen = !it->text().startsWith(QStringLiteral("✓ "));
                    const bool erledigt = it->text().startsWith(QStringLiteral("✓ "));
                    ordnung &= !(offen && erledigtGesehen);
                    erledigtGesehen |= erledigt;
                    widerspruch |= erledigt && it->text().contains(QStringLiteral("nicht"));
                    if (QWidget *w = l->itemWidget(it))
                        knoepfe += static_cast<int>(w->findChildren<QPushButton *>().size());
                }
                pruefe(!ankreuzbar && ordnung && !widerspruch && knoepfe >= 2 && a->trotzdemKnopf()->isVisibleTo(tf),
                       QStringLiteral("Turnierende: offene Punkte ohne Haken, zuerst, mit %1 Aktionsknöpfen; "
                                      "„Trotzdem abschließen …“ sichtbar").arg(knoepfe));
                // Auch am Turnierende: Ein Paar muss sich aus dem veröffentlichten Ergebnis nehmen und disqualifizieren lassen (R4-UX-1).
                setzeExpertenmodus(true);
                QStringList sonder;
                for (const QAction *x : a->sonderfallKnopf()->menu()->actions())
                    if (x->isVisible() && !x->isSeparator())
                        sonder << x->objectName();
                pruefe(sonder == QStringList({QStringLiteral("ausfallPaar"), QStringLiteral("starterSperren")}),
                       QStringLiteral("Turnierende: unter „Sonderfall …“ nur Disqualifikation und vorläufige Sperre (%1)").arg(sonder.join(u' ')));
                setzeExpertenmodus(false);
                bild(QStringLiteral("abschluss-offen"));
                auto alteVorschau = vorschauAbfangen();
                QList<QList<Dokument>> gezeigt;
                vorschauAbfangen() = [&](const QList<Dokument> &d) { gezeigt << d; };
                // Knopf in der Zeile anklicken (Aktion läuft verzögert, die Liste wird neu aufgebaut).
                auto zeilenknopf = [&](const QString &text) -> QPushButton * {
                    for (int i = 0; i < l->count(); ++i)
                        if (QWidget *w = l->itemWidget(l->item(i)))
                            for (QPushButton *b : w->findChildren<QPushButton *>())
                                if (b->text() == text)
                                    return b;
                    return nullptr;
                };
                QPushButton *erg = zeilenknopf(QStringLiteral("Ergebnisliste erstellen …"));
                if (erg)
                    erg->click();
                warte();
                const bool perKnopf = erg && t.ablauf.ergebnislisteErstellt && gezeigt.size() == 1;
                if (QPushButton *ber = zeilenknopf(QStringLiteral("Turnierbericht erstellen …")))
                    ber->click();
                warte();
                if (!t.ablauf.berichtErstellt)
                    a->zeigeListe(Liste::Turnierbericht);
                vorschauAbfangen() = alteVorschau;
                pruefe(perKnopf && gezeigt.size() == 2 && t.ablauf.ergebnislisteErstellt && t.ablauf.berichtErstellt
                           && !zeilenknopf(QStringLiteral("Ergebnisliste erstellen …")),
                       QStringLiteral("Turnierende: Zeilenknöpfe öffnen Ergebnisliste/Turnierbericht in der Vorschau und erledigen den Punkt"));
            }
            a->zettelEingesandt()->setChecked(true);
            bild(QStringLiteral("abschluss"));
            {
                // Die ESV-Datei steht genau einmal da: als Zeilenknopf, solange der Punkt offen ist, sonst unten.
                int esvZeile = 0;
                for (int i = 0; i < a->offenePunkte()->count(); ++i)
                    if (QWidget *w = a->offenePunkte()->itemWidget(a->offenePunkte()->item(i)))
                        for (QPushButton *b : w->findChildren<QPushButton *>())
                            esvZeile += b->text() == QStringLiteral("ESV-Ergebnisdatei speichern …");
                pruefe(a->esvKnopf()->isEnabled()
                           && esvZeile + (a->esvKnopf()->isVisible() ? 1 : 0) == 1,
                       QStringLiteral("Ablauf Turnierende: ESV-Datei genau einmal (%1)")
                           .arg(esvZeile ? QStringLiteral("in der Liste") : QStringLiteral("unten")));
            }
            if (a->weiter()) {
                pruefe(true, QStringLiteral("Ablauf %1 Paare: Turnier abschließen (alle Punkte erledigt)").arg(paare));
            } else {
                // Verbleibende Punkte lassen sich nur mit Begründung übergehen; kann sie niemand mehr
                // beheben, ist das die Hauptaktion und der gesperrte Knopf daneben verschwindet.
                const auto rest = offeneAbschlusspunkte(abschlusslageImTurnier(f.veranstaltung(), t, Abschlussangaben{}));
                const bool nurBegruendung = std::none_of(rest.begin(), rest.end(), [](const Abschlusspunkt &p) { return p.korrigierbar; });
                pruefe(a->trotzdemKnopf()->property("hauptaktion").toBool() == nurBegruendung
                           && a->weiterKnopf()->isVisibleTo(a) != nurBegruendung,
                       QStringLiteral("Turnierende: „Trotzdem abschließen …“ ist die Hauptaktion, wenn nichts mehr zu beheben ist (%1)")
                           .arg(nurBegruendung ? QStringLiteral("ja") : QStringLiteral("nein")));
                bild(QStringLiteral("abschluss-rest"));
                if (std::any_of(rest.begin(), rest.end(), [](const Abschlusspunkt &p) { return !p.korrigierbar; })) {
                    // Alle Unterlagen da, nur der Verstoß im Wertungsgericht bleibt.
                    auto &tm = const_cast<Turnier &>(t);
                    const bool esvVorher = std::exchange(tm.ablauf.esvErstellt, true);
                    a->zeige(0);
                    pruefe(a->trotzdemKnopf()->property("hauptaktion").toBool() && !a->weiterKnopf()->isVisibleTo(a),
                           QStringLiteral("Turnierende: nur noch ein nicht behebbarer Fehler, „Trotzdem abschließen …“ ist die Hauptaktion"));
                    bild(QStringLiteral("abschluss-nur-begruendung"));
                    tm.ablauf.esvErstellt = esvVorher;
                    a->zeige(0);
                }
                const bool ohneGrund = !a->schliesseTrotzdemAb(QStringLiteral("  "));
                // Der Bericht liegt schon gedruckt vor: Ohne Begründung wäre er falsch, also gleich neu anbieten.
                const auto alteVorschau = vorschauAbfangen();
                int neu = 0;
                vorschauAbfangen() = [&neu](const QList<Dokument> &) { ++neu; };
                const bool warDa = t.ablauf.berichtErstellt;
                const bool mitGrund = a->schliesseTrotzdemAb(QStringLiteral("Punkte außerhalb des Programms geklärt (Selbsttest)"));
                vorschauAbfangen() = alteVorschau;
                pruefe(neu == (warDa ? 1 : 0), QStringLiteral("Trotzdem abschließen: ein schon erstellter Turnierbericht wird neu angeboten"));
                const bool vermerkt = !t.ablauf.vermerke.empty() && t.ablauf.vermerke.back().art == "Abschluss"
                                      && t.ablauf.vermerke.back().text.find("Selbsttest") != std::string::npos;
                const Dokument ber = turnierbericht(f.veranstaltung(), 0);
                const bool imBericht = std::any_of(ber.abschnitte.begin(), ber.abschnitte.end(), [](const Abschnitt &x) {
                    return std::any_of(x.zeilen.begin(), x.zeilen.end(), [](const auto &z) {
                        return !z.zellen.isEmpty() && z.zellen.last().contains(QStringLiteral("Begründung: Punkte außerhalb"));
                    });
                });
                pruefe(ohneGrund && mitGrund && vermerkt && imBericht,
                       QStringLiteral("Ablauf %1 Paare: „Trotzdem abschließen“ nur mit Begründung, Vermerk im Turnierbericht")
                           .arg(paare));
            }
            pruefe(t.ablauf.zustand == Ablaufzustand::Abgeschlossen && !t.ablauf.ende.empty(),
                   QStringLiteral("Ablauf: Abschluss und Endzeit gespeichert"));
            pruefe(!a->weiterKnopf()->isVisibleTo(a), QStringLiteral("Ablauf: abgeschlossen, kein „Turnier abschließen“ mehr"));
            bild(QStringLiteral("abgeschlossen"));
            break;
        }
        if (mitGleichstand) {
            a->waehleSchnitt(6);
            pruefe(!a->weiter(), QStringLiteral("Ablauf: Schnitt durch kreuzgleiche Paare wird abgelehnt"));
            gleichstandGeprueft = true;
        }
        a->waehleSchnitt(mitGleichstand ? 7 : r.zuQualifizieren);
        {
            // Begründung nur, wo verlangt; vorgeschriebener Schnitt ohne Hinweis auf „können weiterkommen“.
            const Schnittanalyse an = schnittanalyse(t, ri, regelnDesTurniers(f.veranstaltung(), t));
            const int o = schnittoption(an, r.schnitt);
            const bool pflicht = o >= 0 && an.optionen[static_cast<size_t>(o)].zulaessigkeit == Zulaessigkeit::Pflicht;
            pruefe(a->begruendung()->isVisibleTo(a) == schnittBrauchtBegruendung(an, r.schnitt)
                       && !(pflicht && a->hinweise()->text().contains(QStringLiteral("können weiterkommen"))),
                   QStringLiteral("Qualifikation: Begründung %1, Hinweis zum Teiler passt zur Wahl")
                       .arg(a->begruendung()->isVisibleTo(a) ? QStringLiteral("verlangt") : QStringLiteral("nicht verlangt, Feld ausgeblendet")));
        }
        a->begruendung()->setText(QStringLiteral("Gleichstand gemeinsam weiternehmen (Selbsttest)"));
        {
            // Plätze: gleiche Kreuzzahl = derselbe geteilte Platz; Ausgang je Zeile in Worten.
            const QTableWidget *q = a->qualifikation();
            const int weiter = mitGleichstand ? 7 : r.zuQualifizieren;
            bool plaetze = q->rowCount() == n, ausgang = plaetze;
            int amSchnitt = 0;
            for (int z = 0; z < q->rowCount(); ++z) {
                int von = z, bis = z;
                while (von > 0 && q->item(von - 1, 3)->text() == q->item(z, 3)->text())
                    --von;
                while (bis + 1 < q->rowCount() && q->item(bis + 1, 3)->text() == q->item(z, 3)->text())
                    ++bis;
                plaetze &= q->item(z, 0)->text() == QString::fromStdString(platzText(Platzbereich{von + 1, bis + 1}));
                ausgang &= q->item(z, 4)->text().startsWith(z < weiter ? QStringLiteral("weiter") : QStringLiteral("ausgeschieden"));
                amSchnitt += q->item(z, 4)->text().contains(QStringLiteral("Gleichstand am Schnitt"));
            }
            pruefe(plaetze && ausgang && amSchnitt == (mitGleichstand ? 2 : 0),
                   QStringLiteral("Ablauf %1 Paare, Runde %2: geteilte Plätze, Ausgang je Zeile, %3 am Schnitt gleich")
                       .arg(paare).arg(ri + 1).arg(amSchnitt));
        }
        bild(QStringLiteral("runde-%1-qualifikation").arg(ri));
        if (paare == 14 && ri == 1)
            pruefe(a->unterlagenWahl()->currentIndex() == 0, QStringLiteral("Unterlagen: nach „Weiter“ wieder „Aktueller Schritt“"));
        if (!schritt(QStringLiteral("Folgerunde anlegen")))
            return;
    }
    if (paare == 14)
        pruefe(gleichstandGeprueft, QStringLiteral("Ablauf: Zwischenrunde mit Gleichstand durchlaufen"));
    pruefe(t.ablauf.zustand == Ablaufzustand::Abgeschlossen,
           QStringLiteral("Ablauf %1 Paare endet abgeschlossen").arg(paare));
    if (paare == 14) {
        // Ausgelöst erst nach entschiedener Runde (nächste Runde angelegt), nicht
        // schon nach der Eingabe der Wertungen; geschrieben im Arbeits-Thread.
        const bool ruhig = warteLive();
        const QDir d(liveOrdner.path());
        const QString id = QString::number(t.id);
        pruefe(ruhig && liveRundenBeimStart.size() >= 3 && liveRundenBeimStart.front() >= 2 && liveFertig == liveGestartet
                   && liveFehler == 0,
               QStringLiteral("Automatischer Export: %1 Läufe (erster bei %2 Runden), %3 fertig, %4 Fehler")
                   .arg(liveRundenBeimStart.size())
                   .arg(liveRundenBeimStart.empty() ? 0 : liveRundenBeimStart.front())
                   .arg(liveFertig)
                   .arg(liveFehler));
        pruefe(d.exists(QStringLiteral("index.html")) && d.exists(QStringLiteral("turnier-%1.html").arg(id))
                   && d.exists(QStringLiteral("turnier-%1.txt").arg(id)) && d.exists(QStringLiteral("turnier-%1-endrunde.html").arg(id)),
               QStringLiteral("Automatischer Export: Seiten und Textdateien des Turniers im Zielordner"));
        // Fehler (Zielordner ist eine Datei) als Meldung, ohne den Ablauf anzuhalten.
        const QString datei = d.filePath(QStringLiteral("index.html"));
        const auto gespeichert = ladeExportEinstellungen(f.veranstaltung());
        bool ausgeloest = false;
        if (gespeichert) {
            ExportEinstellungen e = *gespeichert;
            e.ordner = datei + QStringLiteral("/unterordner");
            speichereExportEinstellungen(f.veranstaltung(), e);
            liveVerbindungen << QObject::connect(f.liveExport(), &LiveExport::meldung, [&liveFehlerGemeldet](const QString &, bool fehler) {
                liveFehlerGemeldet |= fehler;
            });
            ausgeloest = f.liveExport()->ausloesen(t.id);
            warteLive();
        }
        pruefe(gespeichert && ausgeloest && liveFehlerGemeldet,
               QStringLiteral("Automatischer Export: Schreibfehler erscheint als Meldung"));
        // Hochladen ohne bestätigten Hostschlüssel: lokal geschrieben, Hochladen als
        // Fehler gemeldet, keine Verbindung (127.0.0.1, Port 1), Ablauf läuft weiter.
        // Kennwörter nur im Arbeitsspeicher, nie im Schlüsselbund des Rechners.
        if (gespeichert) {
            setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
            ExportEinstellungen e = *gespeichert;
            e.hochladen = true;
            e.upload.protokoll = UploadProtokoll::Sftp;
            e.upload.server = QStringLiteral("127.0.0.1");
            e.upload.port = 1;
            e.upload.benutzer = QStringLiteral("selbsttest");
            speichereExportEinstellungen(f.veranstaltung(), e);
            geheimspeicher().schreibe(e.upload.konto(), QStringLiteral("nur-im-speicher"), true, nullptr);
            QString uploadMeldung;
            liveVerbindungen << QObject::connect(f.liveExport(), &LiveExport::meldung,
                                                 [&uploadMeldung](const QString &text, bool fehler) {
                                                     if (fehler)
                                                         uploadMeldung = text;
                                                 });
            QFile::remove(d.filePath(QStringLiteral("index.html")));
            const bool hochAusgeloest = f.liveExport()->ausloesen(t.id);
            warteLive();
            bool kennwortInEinstellungen = false;
            QSettings einst;
            for (const QString &k : einst.allKeys())
                kennwortInEinstellungen |= einst.value(k).toString().contains(QStringLiteral("nur-im-speicher"));
            pruefe(hochAusgeloest && d.exists(QStringLiteral("index.html")) && uploadMeldung.contains(QStringLiteral("Hochladen"))
                       && !uploadMeldung.contains(QStringLiteral("nur-im-speicher")) && !kennwortInEinstellungen,
                   QStringLiteral("Automatischer Export: Hochladen ohne bestätigten Hostschlüssel nur als Meldung (%1)")
                       .arg(uploadMeldung.section(QLatin1Char(':'), -1).trimmed().left(80)));
            setzeGeheimspeicher(nullptr);
        }
    }
    f.schliesseTurnierfenster();
}

} // namespace

// R13: Sicherungskopien – Statuszeile, „Datei → Sicherungen …“, Jetzt sichern,
// Zweitziel, Wiederherstellen mit Rückfrage und Vor-Sicherung. Nur temporäre Ordner.
void sicherungTest(Hauptfenster &f)
{
    QTemporaryDir tmp, usb;
    auto *dienst = f.findChild<Sicherungsdienst *>();
    auto *status = f.findChild<QLabel *>(QStringLiteral("sicherungsstatus"));
    pruefe(dienst && status, QStringLiteral("Sicherung: Dienst und Statusanzeige vorhanden"));
    if (!dienst || !status)
        return;
    const Sicherungseinstellungen vorher = dienst->einstellungen();
    Sicherungseinstellungen e;
    e.zweitesZiel = tmp.filePath(QStringLiteral("kein-stick"));
    dienst->setzeEinstellungen(e);
    if (!f.zeigtAuswahl()) {
        // Vorheriger ungespeicherter Stand wird verworfen: Rückfrage mit „Ja“ beantworten.
        QTimer::singleShot(0, [] {
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *m = qobject_cast<QMessageBox *>(w); m && m->isVisible() && m->button(QMessageBox::Yes))
                    m->button(QMessageBox::Yes)->click();
        });
        f.zeigeAuswahl();
    }
    const QString pfad = tmp.filePath(QStringLiteral("Sicherungsprobe.json"));
    const Veranstaltung v = demoVeranstaltung();
    const int n = static_cast<int>(v.turniere.size());
    QString fehler;
    pruefe(speichere(v, pfad, &fehler) && f.oeffneVeranstaltungsdatei(pfad, &fehler),
           QStringLiteral("Sicherung: Probedatei geöffnet %1").arg(fehler));
    QAction *menue = nullptr;
    for (QAction *a : f.findChildren<QAction *>())
        if (a->text() == QStringLiteral("Si&cherungen …"))
            menue = a;
    pruefe(menue && menue->isEnabled(), QStringLiteral("Sicherung: Menüpunkt „Datei → Sicherungen …“"));
    if (!menue)
        return;
    menue->trigger();
    warte();
    auto *dlg = f.findChild<SicherungsDialog *>();
    pruefe(dlg && dlg->isVisible(), QStringLiteral("Sicherung: Dialog offen"));
    if (!dlg)
        return;
    auto r = dlg->jetztSichern();
    pruefe(r.ok && !r.zweitFehler.isEmpty() && status->property("warnung").toBool()
               && status->text().contains(QStringLiteral("zweites Ziel fehlt")) && !QFileInfo::exists(e.zweitesZiel),
           QStringLiteral("Sicherung: unerreichbares Zweitziel sichtbar gemeldet, nicht angelegt (%1)").arg(status->text()));
    e.zweitesZiel = usb.path();
    dienst->setzeEinstellungen(e);
    r = dlg->jetztSichern();
    pruefe(r.ok && r.zweitFehler.isEmpty() && !status->property("warnung").toBool()
               && status->text().startsWith(QStringLiteral("Gesichert")) && dlg->liste()->topLevelItemCount() == 2
               && QDir(sicherungsordnerIn(usb.path(), pfad)).entryList({QStringLiteral("*.json")}, QDir::Files).size() == 1,
           QStringLiteral("Sicherung: jetzt gesichert, Liste und Zweitziel (%1)").arg(status->text()));

    Veranstaltung weniger = v;
    if (!weniger.turniere.empty())
        weniger.turniere.pop_back();
    const auto s = legeSicherungAn(weniger, pfad, Sicherungsanlass::Zeit, e, QDateTime::currentDateTime().addSecs(-60));
    QString frage;
    const bool abgelehnt = !dlg->wiederherstellen(s.pfad, [&frage](const QString &t) {
        frage = t;
        return false;
    });
    pruefe(s.ok && abgelehnt && static_cast<int>(f.veranstaltung().turniere.size()) == n
               && frage.contains(QStringLiteral("Turniere: jetzt %1, in der Sicherung %2").arg(n).arg(n - 1)),
           QStringLiteral("Sicherung: Rückfrage zeigt Unterschiede, Ablehnen ändert nichts"));
    const int vorZahl = static_cast<int>(sicherungen(pfad).size());
    const bool ok = dlg->wiederherstellen(s.pfad, [](const QString &) { return true; });
    Veranstaltung datei;
    const auto liste = sicherungen(pfad);
    pruefe(ok && static_cast<int>(f.veranstaltung().turniere.size()) == n - 1 && !f.geaendert() && lade(pfad, datei)
               && static_cast<int>(datei.turniere.size()) == n - 1 && liste.size() == vorZahl + 1
               && liste.first().anlass == Sicherungsanlass::VorWiederherstellen && liste.first().turniere == n,
           QStringLiteral("Sicherung: wiederhergestellt, vorheriger Stand als Vor-Sicherung abgelegt"));
    dlg->close();
    warte();
    {
        // B7: vor dem Ersetzen gewerteter Runden wird gesichert, und die Rückfrage sagt das.
        RundenSeite *rs = f.rundenSeite();
        rs->zeige(0);
        const QString text = rs->ersetzenText(0, true);
        const auto anzahlVorher = sicherungen(pfad).size();
        rs->setzeRueckfrage([](const QString &, const QString &) { return true; });
        const bool bestaetigt = rs->bestaetigeErsetzen(QStringLiteral("Neu beginnen"), 0, true);
        rs->setzeRueckfrage({});
        const auto danach = sicherungen(pfad);
        pruefe(text.contains(QStringLiteral("Vorher wird automatisch eine Sicherung")) && bestaetigt
                   && danach.size() == anzahlVorher + 1 && danach.first().anlass == Sicherungsanlass::VorRundenErsetzen
                   && QFileInfo(danach.first().pfad).fileName().contains(QStringLiteral("vor-runden-ersetzen")),
               QStringLiteral("Runden: Rückfrage kündigt Sicherung an, Sicherung „vor Ersetzen der Runden“ angelegt"));
    }
    {
        // Ein Paar aus einer angelegten, noch nicht begonnenen Runde nehmen: Der Stand davor liegt als Sicherung bereit.
        // Mit Wertungen geht es nicht mehr (rundenSelbsttest).
        StartlisteSeite *sl = f.startlisteSeite();
        const auto &turniere = f.veranstaltung().turniere;
        int ti = -1, zeile = -1, nr = 0;
        Turnier *mitRunde = nullptr;
        for (Turnier &t : const_cast<Veranstaltung &>(f.veranstaltung()).turniere)
            if (!mitRunde && t.meldungen.size() > 2 && !t.meldungen.front().ausEsv && !fuehrendesTurnier(f.veranstaltung(), t))
                mitRunde = &t;
        const Turnier vorher = mitRunde ? *mitRunde : Turnier{};
        if (mitRunde) {
            Runde neu;
            neu.art = Rundenart::Endrunde;
            for (const Meldung &m : mitRunde->meldungen)
                neu.startnummern.push_back(m.startnummer);
            mitRunde->runden = {neu};
            mitRunde->ablauf = {};
            normalisiere(*mitRunde);
        }
        for (std::size_t i = 0; i < turniere.size() && ti < 0; ++i)
            for (std::size_t m = 0; m < turniere[i].meldungen.size() && ti < 0; ++m)
                if (&turniere[i] == mitRunde && stehtInRunde(turniere[i], turniere[i].meldungen[m].starterId))
                    ti = static_cast<int>(i), zeile = static_cast<int>(m), nr = turniere[i].meldungen[m].startnummer;
        QPushButton *weg = nullptr;
        for (QPushButton *b : sl->findChildren<QPushButton *>())
            if (b->text() == QStringLiteral("Aus dem Turnier nehmen …"))
                weg = b;
        pruefe(ti >= 0 && weg, QStringLiteral("Startliste: Paar mit Runden und Knopf „Aus dem Turnier nehmen“ gefunden"));
        if (ti >= 0 && weg) {
            sl->zeige(ti);
            sl->tabelle()->setCurrentCell(zeile, 0);
            {
                // Expertenmodus: ohne ihn weder in der Startliste noch unter „Starter“ ein Sperrknopf.
                auto *inListe = sl->findChild<QPushButton *>(QStringLiteral("starterSperren"));
                auto *beiStartern = f.starterSeite()->findChild<QPushButton *>(QStringLiteral("starterSperren"));
                const auto *aus = f.findChild<QAction *>(QStringLiteral("expertenmodusAus"));
                const bool verborgen = inListe->isHidden() && beiStartern->isHidden() && !aus->isVisible();
                // Siebenmal auf die Versionsnummer: Frage, dann an.
                QString frage;
                expertenfrageErsatz() = [&frage](const QString &q) { frage = q; return true; };
                QTimer::singleShot(0, &f, [&f] {
                    auto *d = f.findChild<QDialog *>(QStringLiteral("ueberFenster"));
                    if (!d)
                        return;
                    auto *version = d->findChild<QLabel *>(QStringLiteral("versionsnummer"));
                    for (int i = 0; i < 7; ++i) {
                        QMouseEvent klick(QEvent::MouseButtonPress, QPointF(2, 2), QPointF(2, 2), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(version, &klick);
                    }
                    QTimer::singleShot(0, d, &QDialog::accept);
                });
                f.findChild<QAction *>(QStringLiteral("ueberAktion"))->trigger();
                expertenfrageErsatz() = {};
                pruefe(verborgen && !frage.isEmpty() && expertenmodus() && !inListe->isHidden() && !beiStartern->isHidden() && aus->isVisible(),
                       QStringLiteral("Expertenmodus: Sperrknöpfe erst nach siebenmal Klicken auf die Versionsnummer"));
            }
            QString rueckfrage;
            QTimer::singleShot(0, sl, [&rueckfrage] {
                for (QWidget *w : QApplication::topLevelWidgets())
                    if (auto *m = qobject_cast<QMessageBox *>(w); m && m->isVisible()) {
                        rueckfrage = m->text();
                        for (QAbstractButton *b : m->buttons())
                            if (m->buttonRole(b) == QMessageBox::AcceptRole || m->buttonRole(b) == QMessageBox::YesRole
                                || m->buttonRole(b) == QMessageBox::DestructiveRole)
                                return b->click();
                        m->reject();
                    }
            });
            const std::size_t meldungen = turniere[static_cast<std::size_t>(ti)].meldungen.size();
            weg->click();
            const auto danach = sicherungen(pfad);
            Veranstaltung davor;
            const bool gesichert = !danach.isEmpty() && danach.first().anlass == Sicherungsanlass::VorHerausnehmen && lade(danach.first().pfad, davor);
            pruefe(gesichert && rueckfrage.contains(QStringLiteral("Vorläufig sperren")) && starterMitNummer(davor, davor.turniere[static_cast<std::size_t>(ti)], nr)
                       && f.veranstaltung().turniere[static_cast<std::size_t>(ti)].meldungen.size() + 1 == meldungen,
                   QStringLiteral("Startliste: vor dem Herausnehmen eines Paares aus einer Runde wird gesichert (Nr. %1)").arg(nr));
            f.findChild<QAction *>(QStringLiteral("expertenmodusAus"))->trigger();
            pruefe(!expertenmodus() && sl->findChild<QPushButton *>(QStringLiteral("starterSperren"))->isHidden(),
                   QStringLiteral("Expertenmodus: über das Menü wieder aus, sofort wirksam"));
        }
        if (mitRunde)
            *mitRunde = vorher;
    }

    // Hauptziel nicht beschreibbar: sichtbare Warnung statt stillem Scheitern.
    QDir(sicherungsordner(pfad)).removeRecursively();
    QFile sperre(sicherungsordner(pfad));
    pruefe(sperre.open(QIODevice::WriteOnly), QStringLiteral("Sicherungsordner für die Prüfung gesperrt"));
    sperre.close();
    e.zweitesZiel.clear();
    dienst->setzeEinstellungen(e);
    r = dienst->jetztSichern();
    pruefe(!r.ok && status->property("warnung").toBool() && status->text() == QStringLiteral("Sicherung fehlgeschlagen!"),
           QStringLiteral("Sicherung: Fehlschlag in der Statuszeile gemeldet"));
    QFile::remove(sicherungsordner(pfad));
    dienst->setzeEinstellungen(vorher);
    f.zeigeAuswahl();
}

namespace {

// Zeichnet wie Qts Stil „windows11“ keinen Text in Zellen, in denen ein Widget sitzt.
class WieWindows11 final : public QProxyStyle {
public:
    void drawControl(ControlElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override
    {
        const auto *v = qstyleoption_cast<const QStyleOptionViewItem *>(o);
        const auto *ansicht = qobject_cast<const QAbstractItemView *>(w);
        if (e != CE_ItemViewItem || !v || !ansicht || !ansicht->isPersistentEditorOpen(v->index)) {
            QProxyStyle::drawControl(e, o, p, w);
            return;
        }
        QStyleOptionViewItem ohne(*v);
        ohne.text.clear();
        QProxyStyle::drawControl(e, &ohne, p, w);
    }
};

// WDSF Open (erfundene Paarzahlen): Ohne Zeile der Open-Tabelle (über 192 Paare,
// Management 1.11) fragt der Check-in die Kreuzvorgabe von Hand ab; innerhalb der
// Tabelle legt er die erste Runde ohne Rückfrage an, Paare mit Freilos tanzen erst
// in der zweiten Runde.
Veranstaltung wdsfOpenMitMeldungen(int gemeldet, int anwesend, int freilose)
{
    Veranstaltung v = demoVeranstaltung();
    v.datumVon = "2027-06-01";
    v.regelwerk.wdsf.clear();
    Turnier &t = v.turniere.front();
    t.turnierform = "WDSF Open";
    t.datum = "2027-06-01";
    t.runden.clear();
    t.meldungen.clear();
    for (int i = 1; i <= gemeldet; ++i) {
        Meldung m;
        m.startnummer = i;
        m.anwesenheit = i <= anwesend ? Anwesenheit::Anwesend : Anwesenheit::Offen;
        m.gesetztFuerRunde = i <= freilose ? 2 : 0;
        t.meldungen.push_back(m);
    }
    return v;
}

void wdsfCheckinTest()
{
    {
        Veranstaltung v = wdsfOpenMitMeldungen(91, 86, 12);
        Turnier &t = v.turniere.front();
        beginneTurnier(t, "2027-06-01T10:00:00");
        Kontext kontext;
        kontext.v = &v;
        kontext.geaendert = [] {};
        AblaufSeite ablauf(kontext, nullptr);
        ablauf.zeige(0);
        ablauf.setzeMeldung([](const QString &, const QString &text) { qInfo("WDSF: %s", qPrintable(text)); });
        QString gefragt; // fünf Paare sind noch offen
        ablauf.setzeRueckfrage([&gefragt](const QString &, const QString &text) {
            gefragt += text;
            return true;
        });
        // 86 anwesend, davon 12 mit Freilos: Tabelle 61–96 → erstes Ziel 48, also 74 Paare mit 36 Kreuzen.
        const bool weiter = ablauf.weiter();
        const auto &erste = t.runden.empty() ? std::vector<int>{} : t.runden.front().startnummern;
        pruefe(weiter && t.ablauf.schritt == Ablaufschritt::Rundenermittlung && t.runden.size() == 1
                   && erste.size() == 74 && gefragt == QStringLiteral("5 Paare sind noch offen. Runde mit 74 Paaren anlegen?")
                   && t.runden.front().zuQualifizieren == 36
                   && std::none_of(erste.begin(), erste.end(), [](int nr) { return nr <= 12; }),
               QStringLiteral("WDSF-Check-in: Open-Tabelle, 86 anwesend, 12 Freilose → 74 Paare, 36 Kreuze, nur Rückfrage zu den offenen Paaren"));
    }
    Veranstaltung v = wdsfOpenMitMeldungen(394, 390, 0);
    Turnier &t = v.turniere.front();
    beginneTurnier(t, "2027-06-01T10:00:00");
    Kontext kontext;
    kontext.v = &v;
    kontext.geaendert = [] {};
    AblaufSeite ablauf(kontext, nullptr);
    ablauf.zeige(0);
    ablauf.setzeMeldung([](const QString &, const QString &text) { qInfo("WDSF: %s", qPrintable(text)); });
    ablauf.setzeRueckfrage([](const QString &, const QString &) { return true; }); // vier Paare noch offen
    bool dialogOffen = false;
    QTimer::singleShot(0, &ablauf, [&] {
        if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            dialogOffen = true;
            dialog->reject();
        }
    });
    pruefe(!ablauf.weiter() && dialogOffen && t.runden.empty() && t.ablauf.schritt == Ablaufschritt::Checkin,
           QStringLiteral("WDSF-Check-in: Abbrechen lässt Runden und Schritt unverändert"));
    QTimer::singleShot(0, &ablauf, [] {
        if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            auto *eingabe = dialog->findChild<QSpinBox *>();
            auto *knoepfe = dialog->findChild<QDialogButtonBox *>();
            if (eingabe && knoepfe && !knoepfe->button(QDialogButtonBox::Ok)->isEnabled()) {
                eingabe->setValue(200);
                knoepfe->button(QDialogButtonBox::Ok)->click();
            }
            if (dialog->result() != QDialog::Accepted)
                dialog->reject();
        }
    });
    pruefe(ablauf.weiter() && t.ablauf.schritt == Ablaufschritt::Rundenermittlung && t.runden.size() == 1
               && t.runden.front().startnummern.size() == 390 && t.runden.front().zuQualifizieren == 200
               && !t.ablauf.vermerke.empty() && t.ablauf.vermerke.back().art == "Kreuzvorgabe",
           QStringLiteral("WDSF-Check-in: erste Runde mit 390 anwesenden Paaren (über Tabelle und Vorschlag) und manueller Kreuzvorgabe"));
}

// Startnummern, die nach der Auswahlrunde weiterkommen müssen: die `anzahl` besten, bei
// Gleichstand an der Grenze alle (E.8.1.2); ins Finale höchstens sieben, sonst keine der
// Gleichstehenden (F.7.4). Eigene Rechnung aus den Punkten, unabhängig vom Schnitt im Kern.
std::vector<int> erwartetesFeld(const Turnier &t, const Runde &r, int anzahl, bool zumFinale)
{
    std::vector<std::pair<int, int>> punkte; // höchste zuerst
    for (const AjsPaarergebnis &p : werteAjsRunde(t, r).paare)
        punkte.push_back({-p.gesamt, p.startnummer});
    std::sort(punkte.begin(), punkte.end());
    std::size_t n = std::min(static_cast<std::size_t>(anzahl), punkte.size());
    if (n < punkte.size() && punkte[n].first == punkte[n - 1].first) {
        const int grenze = punkte[n].first;
        while (n < punkte.size() && punkte[n].first == grenze)
            ++n;
        if (zumFinale && n > 7)
            while (n > 0 && punkte[n - 1].first == grenze)
                --n;
    }
    std::vector<int> feld;
    for (std::size_t i = 0; i < n; ++i)
        feld.push_back(punkte[i].second);
    std::sort(feld.begin(), feld.end());
    return feld;
}

// Solo und Synchro Duo Standard/Latein (TSO F III): Turnierdaten, geführter Durchlauf
// mit Kreuzen und Skating, Bezeichnungen in der Oberfläche und in der Ergebnisliste.
void soloTestlauf(const Veranstaltung &vorlage, const QString &bildPfad)
{
    for (const char *art : {"SoloStdLat", "Synchro Duo"}) {
        const bool solo = std::string(art) == "SoloStdLat";
        Veranstaltung w = vorlage;
        w.datumVon = w.datumBis = "2027-03-06";
        w.regelwerk = {};
        w.regelwerk.tso = "2027";
        w.starter.clear();
        Turnier &x = w.turniere[0];
        x.meldungen.clear();
        x.runden.clear();
        x.ablauf = {};
        x.titel.clear();
        x.datum = "2027-03-06";
        x.wettbewerbsart = art;
        x.turnierform = "OT";
        x.startgruppe = "Hauptgruppe";
        x.startklasse = "C";
        x.turnierart = "Latein";
        x.taenze = {"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
        Kontext kw;
        kw.v = &w;
        kw.regelwerk = findeRegelwerk(Verband::DTV, "2027");
        kw.geaendert = [] {};
        {
            TurnierSeite seite(kw);
            seite.zeige(0);
            const auto waehle = [&](const char *klasse) {
                for (QComboBox *b : seite.findChildren<QComboBox *>())
                    if (b->findData(QStringLiteral("B/A/S")) >= 0) {
                        b->setCurrentIndex(b->findData(QString::fromLatin1(klasse)));
                        emit b->activated(b->currentIndex());
                    }
            };
            waehle("E");
            const std::size_t e = x.taenze.size();
            waehle("D");
            const std::size_t d = x.taenze.size();
            pruefe(e == 0 && d == 4 && x.startklasse == "D",
                   QStringLiteral("%1: Klasse E ohne Vorbelegung (ein Tanz zu wählen), D mit vier Tänzen").arg(QLatin1String(art)));
        }
        if (!solo) {
            // Zwei Wertungsrichter eines Vereins: Die Warnung steht schon bei der Zuteilung, nicht erst vor dem Start.
            Veranstaltung z = w;
            z.wertungsrichter.clear();
            for (int i = 1; i <= 3; ++i)
                z.wertungsrichter.push_back({i, std::string(1, static_cast<char>('A' + i - 1)), "Richter " + std::to_string(i), {i < 3 ? "TSC Doppelt" : "TSC Einzeln", "TBW", "GER"}, ""});
            z.turniere[0].wertungsrichterIds = {1, 2, 3};
            Kontext kz = kw;
            kz.v = &z;
            TurnierSeite seite(kz);
            seite.zeige(0);
            const QString doppelt = seite.wertungsrichterWarnung();
            z.wertungsrichter[1].verein.name = "TSC Anders";
            seite.zeige(0);
            pruefe(doppelt.contains(QStringLiteral("2 Wertungsrichter aus TSC Doppelt")) && !seite.wertungsrichterWarnung().contains(QStringLiteral("aus TSC")),
                   QStringLiteral("Zuteilung: warnt vor zwei Wertungsrichtern eines Vereins (%1)").arg(doppelt));
        }
        legeTeststarterAn(w, 0, 13, solo ? StarterArt::Einzel : StarterArt::Paar);
        AblaufSeite s(kw, nullptr);
        QStringList text;
        s.setzeRueckfrage([](const QString &, const QString &) { return true; });
        s.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
        s.setzeMeldung([&text](const QString &, const QString &m) { text << m; });
        s.setzeStartwert(3);
        s.zeige(0);
        const bool lief = s.laufeBisEndrunde();
        QStringList sichtbar;
        for (const QLabel *l : s.findChildren<QLabel *>())
            if (l->isVisibleTo(&s))
                sichtbar << l->text();
        const QString alles = sichtbar.join(u'\n');
        pruefe(lief && x.runden.size() >= 2 && istPlatzierungsrunde(x.runden.back()) && !istAjsRunde(x.runden.back())
                   && !alles.contains(QRegularExpression(QStringLiteral("\\bPaare?n?\\b"))) && !alles.contains(QStringLiteral("F I ")),
               QStringLiteral("%1: geführt bis zur Endrunde, ohne „Paar“ und ohne Fundstelle F I in der Anzeige %2")
                   .arg(QLatin1String(art), text.join(QStringLiteral("; "))));
        if (!bildPfad.isEmpty()) {
            s.resize(1200, 800);
            s.grab().save(QFileInfo(bildPfad).dir().filePath(solo ? QStringLiteral("solo-stdlat.png") : QStringLiteral("synchro-duo.png")));
            QList<Dokument> blaetter;
            const int letzte = static_cast<int>(x.runden.size()) - 1;
            for (const auto &[liste, runde] : {std::pair{Liste::Startliste, -1}, std::pair{Liste::Wertungsrichterzettel, 0},
                                               std::pair{Liste::Wertungsrichterzettel, letzte}, std::pair{Liste::Ergebnisliste, -1}})
                if (Dokument d = erzeuge(w, {liste, 0, runde}); d.fehler.isEmpty())
                    blaetter << d;
            speicherePdf(blaetter, QFileInfo(bildPfad).dir().filePath(solo ? QStringLiteral("solo-stdlat.pdf") : QStringLiteral("synchro-duo.pdf")));
        }
    }
}

// JMC-Regionalmeisterschaft: Zahl der berechtigten Plätze aus der Turnierform, dann die
// Platzierungsrunde nach TSO I 21.3 ansetzen und erfassen.
void qualifikationsrundeTest(const Veranstaltung &vorlage, const QString &bildPfad)
{
    Veranstaltung w = vorlage;
    w.datumVon = w.datumBis = "2027-03-06";
    w.regelwerk = {};
    w.regelwerk.tso = "2027";
    w.starter.clear();
    w.wertungsrichter.clear();
    w.turniere.resize(1);
    Turnier &x = w.turniere[0];
    x.meldungen.clear();
    x.runden.clear();
    x.ablauf = {};
    x.titel.clear();
    x.datum = "2027-03-06";
    x.wettbewerbsart = "FormationJMC";
    x.turnierform = "LT";
    x.startgruppe = "Jugend";
    x.startklasse = "Regionalliga";
    x.turnierart = "JMC";
    x.taenze = {"Vortrag"};
    x.wertungsrichterIds.clear();
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter r;
        r.id = i;
        r.kennung = std::string(1, static_cast<char>('A' + i - 1));
        r.name = "Richterin " + r.kennung;
        w.wertungsrichter.push_back(r);
        x.wertungsrichterIds.push_back(i);
    }
    Kontext kw;
    kw.v = &w;
    kw.regelwerk = findeRegelwerk(Verband::DTV, "2027");
    kw.geaendert = [] {};
    const auto bild = [&](QWidget &fenster, const char *name) {
        if (bildPfad.isEmpty())
            return;
        fenster.resize(1200, 800);
        fenster.grab().save(QFileInfo(bildPfad).dir().filePath(QString::fromLatin1(name)));
    };
    {
        TurnierSeite seite(kw);
        seite.zeige(0);
        const auto form = [&](const char *kuerzel) {
            for (QComboBox *b : seite.findChildren<QComboBox *>())
                if (b->findData(QStringLiteral("RM")) >= 0) {
                    b->setCurrentIndex(b->findData(QString::fromLatin1(kuerzel)));
                    emit b->activated(b->currentIndex());
                }
        };
        const int liga = x.meisterschaftsplaetze;
        form("RM");
        const int rm = x.meisterschaftsplaetze;
        bild(seite, "jmc-turnierdaten.png");
        form("DM");
        const int dm = x.meisterschaftsplaetze;
        form("RM");
        pruefe(liga == 0 && rm == 7 && dm == 0 && x.meisterschaftsplaetze == 7,
               QStringLiteral("JMC: „Plätze zur Meisterschaft“ bei der Regionalmeisterschaft mit 7 vorbelegt, sonst keine"));
    }
    legeTeststarterAn(w, 0, 12, StarterArt::Team);
    for (Meldung &m : x.meldungen)
        m.anwesenheit = Anwesenheit::Anwesend;
    const Regelwerk &rw = *kw.regelwerk;
    const auto kreuze = [&x](const std::vector<int> &summen) {
        for (std::size_t i = 0; i < summen.size(); ++i)
            for (std::size_t k = 0; k < 5; ++k)
                x.runden.back().wertungen[0][i][k] = static_cast<int>(k) < summen[i] ? 1 : 0;
    };
    std::string fehler;
    bool gut = legeErsteRundeAn(x, true, rw, &fehler);
    if (gut)
        kreuze({5, 5, 5, 5, 5, 5, 5, 5, 0, 0, 0, 0});
    gut = gut && legeNaechsteRundeAn(x, 0, 8, Rundenart::Zwischenrunde, rw, &fehler);
    if (gut)
        kreuze({5, 5, 5, 5, 5, 5, 2, 1});
    gut = gut && legeNaechsteRundeAn(x, 1, 6, Rundenart::Endrunde, rw, &fehler);
    if (!gut) {
        pruefe(false, QStringLiteral("JMC: Runden der Regionalmeisterschaft (%1)").arg(QString::fromStdString(fehler)));
        return;
    }
    for (std::size_t i = 0; i < 6; ++i)
        x.runden.back().wertungen[0][i].assign(5, static_cast<int>(i) + 1);
    const std::vector<int> aus = stichrundeZurMeisterschaft(x, rw).startnummern;
    x.ablauf.zustand = Ablaufzustand::Laeuft;
    x.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    x.ablauf.runde = 2;
    AblaufSeite s(kw, nullptr);
    QStringList text;
    s.setzeRueckfrage([](const QString &, const QString &) { return true; });
    s.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
    s.setzeMeldung([&text](const QString &, const QString &m) { text << m; });
    s.setzeStartwert(3);
    s.zeige(0);
    const QPushButton *knopf = s.meisterschaftsStichKnopf();
    const bool angeboten = aus.size() == 2 && knopf->isVisibleTo(&s) && knopf->text() == QStringLiteral("Platzierungsrunde zur Qualifikation …")
                           && !s.weiterKnopf()->isEnabled();
    bild(s, "jmc-platzierungsrunde-noetig.png");
    s.stichrunde(false);
    const bool angesetzt = x.stichrunden.size() == 1 && x.stichrunden[0].zweck == Stichrundenzweck::Qualifikation
                           && knopf->text() == QStringLiteral("Platzierungsrunde erfassen …") && !s.weiterKnopf()->isEnabled();
    const auto alterErsatz = druckoptionenAbfangen();
    druckoptionenAbfangen() = [&bild](QDialog &d) {
        auto *sd = qobject_cast<StichrundenDialog *>(&d);
        if (!sd)
            return false;
        for (int j = 0; j < sd->richterZahl(); ++j) {
            sd->setzePlatz(j, 0, 0, 2);
            sd->setzePlatz(j, 0, 1, 1);
        }
        bild(d, "jmc-platzierungsrunde-dialog.png");
        return true;
    };
    s.stichrunde(false);
    druckoptionenAbfangen() = alterErsatz;
    bild(s, "jmc-platzierungsrunde-fertig.png");
    int sieben = 0;
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(x).zeilen)
        if (z.platz == Platzbereich{7, 7})
            sieben = z.startnummer;
    pruefe(angeboten && angesetzt && aus.size() == 2 && sieben == aus[1] && s.weiterKnopf()->isEnabled(),
           QStringLiteral("JMC: Platzierungsrunde zur Qualifikation hält „Weiter“ auf, angesetzt, erfasst, Platz 7 neu vergeben (%1%2%3, %4) %5")
               .arg(angeboten).arg(angesetzt).arg(s.weiterKnopf()->isEnabled()).arg(sieben).arg(text.join(QStringLiteral("; "))));
}

// Breitensportturnier für Formationen (10 Teams, 5 Wertungsrichter) im Turnierfenster: nie Gruppen,
// Startfolge per Los, von Hand oder umgekehrt zur vorigen Runde, bis zum Abschluss der Finals.
void startfolgeTest(Hauptfenster &f, const QString &bildPfad)
{
    Veranstaltung v = demoVeranstaltung();
    v.titel = "Test: Formationen";
    v.turniere.resize(1);
    v.starter.clear();
    v.wertungsrichter.clear();
    v.regelwerk = {};
    v.regelwerk.tso = "2026";
    Turnier &x = v.turniere.front();
    x.titel = "BSW Hauptgruppe Latein";
    x.wettbewerbsart = "Formation";
    x.turnierform = "BSW";
    x.startgruppe = "Hauptgruppe";
    x.startklasse = "BSW";
    x.turnierart = "Latein";
    x.taenze = {"Vortrag"};
    x.meldungen.clear();
    x.runden.clear();
    x.ablauf = {};
    x.wertungsrichterIds.clear();
    for (int i = 1; i <= 5; ++i) {
        Wertungsrichter r;
        r.id = i;
        r.kennung = std::string(1, static_cast<char>('A' + i - 1));
        r.name = "Wertung " + r.kennung;
        v.wertungsrichter.push_back(r);
        x.wertungsrichterIds.push_back(i);
    }
    legeTeststarterAn(v, 0, 10, StarterArt::Team);
    for (Starter &team : v.starter) // zehn Aktive je Team, für die Aufstellung
        for (int i = 1; i <= 10; ++i) {
            Aktiver p;
            p.vonHand = true;
            p.person.vorname = "Person";
            p.person.nachname = "Nr. " + std::to_string(100 * team.id + i);
            team.aufstellung.push_back(p);
        }
    f.setzeVeranstaltung(v);
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    AblaufSeite *a = tf->ablauf();
    QStringList meldungen;
    bool ja = true;
    int fragen = 0;
    a->setzeRueckfrage([&](const QString &, const QString &) { ++fragen; return ja; });
    a->setzeMeldung([&](const QString &, const QString &m) { meldungen << m; });
    a->setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
    a->setzeStartwert(3);
    const Turnier &t = f.veranstaltung().turniere.front();
    const auto bild = [&](QWidget &w, const QString &name) {
        if (bildPfad.isEmpty())
            return;
        warte();
        pruefe(w.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-startfolge-%1.png").arg(name))),
               QStringLiteral("Bildschirmfoto Startfolge %1").arg(name));
    };
    const auto bis = [&](Ablaufschritt ziel) { // Weiter, bis der Schritt erreicht ist
        for (int i = 0; i < 6 && t.ablauf.schritt != ziel; ++i) {
            if (t.ablauf.schritt == Ablaufschritt::Checkin)
                a->alleAnwesend();
            if (t.ablauf.schritt == Ablaufschritt::Wertung)
                a->fuelleZufaellig();
            if (!a->weiter())
                return false;
        }
        return t.ablauf.schritt == ziel;
    };
    const auto aktuell = [&]() -> const Runde & { return t.runden[static_cast<std::size_t>(t.ablauf.runde)]; };
    {
        AufstellungsDialog d(f.veranstaltung(), t.id, 0); // TSO 2026: Ersatz ankreuzbar, nicht nur „Tanzt“
        pruefe(!d.aktive()->isColumnHidden(AufstellungsDialog::Ersatz), QStringLiteral("Aufstellung: Spalte „Ersatz“ auch nach TSO 2026"));
        bild(d, QStringLiteral("aufstellung"));
    }
    if (!bis(Ablaufschritt::Rundenermittlung)) {
        pruefe(false, QStringLiteral("Startfolge: Turnier bis zur Rundenermittlung geführt: %1 %2")
                          .arg(a->statusZeile()->toolTip(), meldungen.join(u' ')));
        return;
    }
    warte();
    pruefe(aktuell().einzelvortrag && !a->gruppenFeld()->isVisibleTo(tf) && !a->externAktion()->isVisible()
               && a->folgeKnopf()->isVisibleTo(tf) && a->losKnopf()->isVisibleTo(tf),
           QStringLiteral("Startfolge: Formation ohne Gruppen, „Auslosen“ und „Startfolge festlegen …“ direkt im Schritt"));
    QStringList listen;
    for (const auto &u : a->unterlagen())
        listen << u.name;
    pruefe(listen.contains(QStringLiteral("Startfolge")) && !listen.join(u' ').contains(QStringLiteral("Gruppen")),
           QStringLiteral("Startfolge: eine Liste zum Drucken, keine nach Gruppen (%1)").arg(listen.join(QStringLiteral(", "))));
    pruefe(!a->weiter() && t.ablauf.schritt == Ablaufschritt::Rundenermittlung,
           QStringLiteral("Startfolge: ohne Startfolge geht es nicht weiter"));
    bild(*tf, QStringLiteral("offen"));

    const auto alterErsatz = druckoptionenAbfangen();
    int dialoge = 0;
    bool umgekehrtFrei = true;
    std::vector<int> soll;
    std::function<void(QDialog &, QListWidget &)> tun;
    druckoptionenAbfangen() = [&](QDialog &d) {
        auto *liste = d.findChild<QListWidget *>(QStringLiteral("startfolge"));
        auto *um = d.findChild<QPushButton *>(QStringLiteral("umgekehrt"));
        if (!liste || !um)
            return false;
        ++dialoge;
        umgekehrtFrei = um->isEnabled();
        tun(d, *liste);
        soll.clear();
        for (int i = 0; i < liste->count(); ++i)
            soll.push_back(liste->item(i)->data(Qt::UserRole).toInt());
        return true;
    };
    const auto druecke = [](QDialog &d, const QString &text) {
        for (QPushButton *b : d.findChildren<QPushButton *>())
            if (b->text() == text)
                b->click();
    };
    std::vector<int> nummern = aktuell().startnummern;
    std::sort(nummern.begin(), nummern.end());
    tun = [&](QDialog &d, QListWidget &liste) {
        druecke(d, QStringLiteral("Absteigend"));
        liste.setCurrentRow(0);
        druecke(d, QStringLiteral("Später"));
        if (!bildPfad.isEmpty()) {
            d.show();
            bild(d, QStringLiteral("dialog"));
            d.hide();
        }
    };
    a->folgeKnopf()->click();
    std::vector<int> erwartet(nummern.rbegin(), nummern.rend());
    std::swap(erwartet[0], erwartet[1]);
    pruefe(dialoge == 1 && !umgekehrtFrei && soll == erwartet && startfolge(t, aktuell()) == erwartet
               && aktuell().auslosung.herkunft == Losherkunft::VonHand
               && t.ablauf.vermerke.back().text.find("Startfolge von Hand") != std::string::npos,
           QStringLiteral("Startfolge: absteigend, erste nach hinten verschoben, übernommen und vermerkt"));
    warte();
    bild(*tf, QStringLiteral("festgelegt"));
    // Neu festlegen fragt vorher; „Nein“ lässt die alte stehen.
    ja = false;
    fragen = 0;
    tun = [&](QDialog &d, QListWidget &) { druecke(d, QStringLiteral("Aufsteigend")); };
    a->folgeKnopf()->click();
    pruefe(fragen == 1 && startfolge(t, aktuell()) == erwartet, QStringLiteral("Startfolge: Ersetzen nur nach Rückfrage"));
    ja = true;
    pruefe(a->lose(1) && startfolge(t, aktuell()).size() == 10 && aktuell().auslosung.herkunft != Losherkunft::VonHand,
           QStringLiteral("Startfolge: der Rechner lost sie neu"));
    const std::vector<int> vorrunde = startfolge(t, aktuell());

    const bool wertung = a->weiter() && t.ablauf.schritt == Ablaufschritt::Wertung;
    std::vector<int> zeilen;
    for (int nr : vorrunde)
        zeilen.push_back(static_cast<int>(std::find(aktuell().startnummern.begin(), aktuell().startnummern.end(), nr)
                                          - aktuell().startnummern.begin()));
    bool sichtfolge = a->zettel()->rowCount() == 10;
    for (std::size_t i = 0; i < zeilen.size() && sichtfolge; ++i)
        sichtfolge = a->zettel()->visualRow(zeilen[i]) == static_cast<int>(i);
    pruefe(wertung && sichtfolge, QStringLiteral("Startfolge: der Wertungszettel steht in der Reihenfolge der Auftritte"));
    bild(*tf, QStringLiteral("wertung"));

    if (!bis(Ablaufschritt::Qualifikation)) {
        pruefe(false, QStringLiteral("Startfolge: Vorrunde gewertet: %1 %2").arg(a->statusZeile()->toolTip(), meldungen.join(u' ')));
        druckoptionenAbfangen() = alterErsatz;
        return;
    }
    bild(*tf, QStringLiteral("qualifikation"));
    bool finals = true;
    int weitere = 0;
    // Vor dem Kleinen Finale schon die Startfolge des Großen losen; sie gilt dort unverändert weiter.
    if (bis(Ablaufschritt::Rundenermittlung) && t.runden.size() == 3) {
        warte();
        const int gross = a->spaetereVortragsrunde();
        pruefe(t.ablauf.runde == 1 && gross == 2 && a->spaetereLosung()->isVisibleTo(tf)
                   && a->spaetereLosung()->title().contains(QStringLiteral("Großes Finale"))
                   && a->losText()->isHidden() && !hatAuslosung(t.runden[1]) && !hatAuslosung(t.runden[2]),
               QStringLiteral("Startfolge: vor dem Kleinen Finale steht auch das Große zur Auslosung (%1)").arg(a->spaetereLosung()->title()));
        a->spaeterLosKnopf()->click();
        const std::vector<int> gelost = startfolge(t, t.runden[2]);
        pruefe(gelost.size() == t.runden[2].startnummern.size() && !hatAuslosung(t.runden[1]) && t.ablauf.runde == 1,
               QStringLiteral("Startfolge: Großes Finale vor dem Kleinen gelost, das Kleine bleibt offen"));
        tun = [&](QDialog &d, QListWidget &) { druecke(d, QStringLiteral("Umgekehrt zu: Vorrunde")); };
        a->spaeterFolgeKnopf()->click();
        const std::vector<int> fest = startfolge(t, t.runden[2]);
        pruefe(fest == umgekehrteStartfolge(t, 2) && soll == fest, QStringLiteral("Startfolge: Großes Finale vorab umgekehrt zur Vorrunde festgelegt"));
        a->losKnopf()->click();
        QStringList druck;
        for (const auto &u : a->unterlagen())
            druck << u.name;
        pruefe(hatAuslosung(t.runden[1]) && startfolge(t, t.runden[2]) == fest && druck.contains(QStringLiteral("Startfolge: Großes Finale")),
               QStringLiteral("Startfolge: beide Finals gelost und druckbar (%1)").arg(druck.join(QStringLiteral(", "))));
        bild(*tf, QStringLiteral("finals"));
        const bool durch = a->weiter() && t.ablauf.schritt == Ablaufschritt::Wertung && bis(Ablaufschritt::Rundenermittlung);
        pruefe(durch && t.ablauf.runde == 2 && startfolge(t, t.runden[2]) == fest && !a->spaetereLosung()->isVisibleTo(tf),
               QStringLiteral("Startfolge: nach dem Kleinen Finale gilt die vorab festgelegte Folge des Großen"));
    } else {
        pruefe(false, QStringLiteral("Startfolge: Kleines und Großes Finale angelegt (%1 Runden)").arg(t.runden.size()));
    }
    for (int i = 0; i < 4 && finals; ++i) {
        const int vorher = t.ablauf.runde;
        if (t.ablauf.schritt != Ablaufschritt::Rundenermittlung && !bis(Ablaufschritt::Rundenermittlung))
            break;
        if (t.ablauf.runde == vorher && i > 0)
            break;
        ++weitere;
        const std::vector<int> um = umgekehrteStartfolge(t, t.ablauf.runde);
        tun = [&](QDialog &d, QListWidget &) { druecke(d, QStringLiteral("Umgekehrt zu: Vorrunde")); };
        a->folgeKnopf()->click();
        finals = aktuell().einzelvortrag && umgekehrtFrei && um.size() == aktuell().startnummern.size() && soll == um
                 && startfolge(t, aktuell()) == um;
        bild(*tf, QStringLiteral("runde%1").arg(t.ablauf.runde + 1));
        finals = finals && a->weiter() && t.ablauf.schritt == Ablaufschritt::Wertung;
    }
    pruefe(finals && weitere >= 1, QStringLiteral("Startfolge: %1 Folgerunden umgekehrt zur vorigen Runde (%2)")
                                       .arg(weitere).arg(meldungen.join(u' ')));
    pruefe(t.ablauf.runde + 1 == static_cast<int>(t.runden.size()) && istPlatzierungsrunde(t.runden.back())
               && a->statusZeile()->toolTip().indexOf(QStringLiteral("Gruppe")) < 0,
           QStringLiteral("Startfolge: Formationsturnier bis zum letzten Finale geführt"));
    // DM mit sechs Teams (TSO 2026): Vorrunde oder gleich Endrunde wählen, stornieren und neu wählen.
    {
        Veranstaltung w = v;
        Turnier &dm = w.turniere.front();
        dm.titel = "DM Formation Latein";
        dm.turnierform = "DM";
        dm.startklasse = "1. Bundesliga";
        dm.meldungen.resize(6);
        for (int i = 6; i <= 10; ++i) { // DM: zehn (TSO D 8.1)
            Wertungsrichter r;
            r.id = i;
            r.kennung = std::string(1, static_cast<char>('A' + i - 1));
            r.name = "Wertung " + r.kennung;
            w.wertungsrichter.push_back(r);
            dm.wertungsrichterIds.push_back(i);
        }
        f.setzeVeranstaltung(w);
        tf = f.oeffneTurnierfenster(0);
        a = tf->ablauf();
        ja = true;
        a->setzeRueckfrage([&](const QString &, const QString &) { ++fragen; return ja; });
        a->setzeMeldung([&](const QString &, const QString &m) { meldungen << m; });
        a->setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
        const Turnier &d = f.veranstaltung().turniere.front();
        QStringList angebot;
        bool verzicht = true;
        setzeEntscheidungsersatz([&](const Ablaufentscheidung &e) {
            angebot.clear();
            for (const auto &[id, name] : e.optionen)
                angebot << QString::fromStdString(name);
            return std::optional<Entscheidungsantwort>({verzicht ? e.optionen.back().first : e.optionen.front().first, {}});
        });
        const auto anlegen = [&] {
            for (int i = 0; i < 4 && d.ablauf.schritt != Ablaufschritt::Rundenermittlung; ++i) {
                if (d.ablauf.schritt == Ablaufschritt::Checkin)
                    a->alleAnwesend();
                if (!a->weiter())
                    break;
            }
            return d.ablauf.schritt == Ablaufschritt::Rundenermittlung;
        };
        const bool angelegt = anlegen();
        pruefe(angelegt && angebot == QStringList({QStringLiteral("Vorrunde"), QStringLiteral("Endrunde")}) && istPlatzierungsrunde(d.runden.front())
                   && a->stornoKnopf()->isVisibleTo(tf),
               QStringLiteral("Runde stornieren: DM mit sechs Teams, Wahl %1, Knopf sichtbar (%2)").arg(angebot.join(u'/'), a->statusZeile()->toolTip() + meldungen.join(u' ')));
        bild(*tf, QStringLiteral("storno"));
        ja = false;
        a->stornoKnopf()->click();
        const bool geblieben = d.runden.size() == 1;
        ja = true;
        a->stornoKnopf()->click();
        pruefe(geblieben && d.runden.empty() && d.ablauf.schritt == Ablaufschritt::Checkin, QStringLiteral("Runde stornieren: erst nach Rückfrage, dann wieder im Check-in"));
        verzicht = false;
        const bool vorrunde = anlegen() && istAuswahlrunde(d.runden.front()) && d.runden.front().zuQualifizieren == 4;
        a->losKnopf()->click();
        const bool gewertet = a->weiter();
        // Alle Wertungsrichter kreuzen dieselben vier Teams an. Zufällige Kreuze ergaben manchmal
        // einen Gleichstand an der Grenze, dann kommen nicht genau vier weiter.
        if (gewertet) {
            Runde &r = const_cast<Veranstaltung &>(f.veranstaltung()).turniere.front().runden.front();
            r.wertungen.assign(effektiveTaenze(d, r).size(), {});
            for (auto &tanz : r.wertungen)
                for (std::size_t s = 0; s < r.startnummern.size(); ++s)
                    tanz.emplace_back(effektiveWertungsrichter(d, r).size(), s < 4 ? 1 : 0);
        }
        a->fuelleZufaellig(); // vermerkt nur noch die vollen Zettel als vollständig
        const bool weiter = gewertet && a->weiter() && a->weiter() && d.runden.size() == 2 && d.runden.back().startnummern.size() == 4;
        pruefe(vorrunde && weiter, QStringLiteral("Runde stornieren: jetzt Vorrunde mit 4 Kreuzen, danach Endrunde mit 4 (%1)").arg(meldungen.join(u' ')));
        const bool zurueck = a->storniere() && d.runden.size() == 1 && d.ablauf.schritt == Ablaufschritt::Qualifikation && erfassteWertungen(d.runden.front()) > 0;
        pruefe(zurueck && a->weiter() && d.runden.size() == 2, QStringLiteral("Runde stornieren: Endrunde zurückgenommen, Wertungen der Vorrunde bleiben, neu angelegt"));
        setzeEntscheidungsersatz({});

        // Turnier aus der ESV: vor der Runde ein eigener Knopf für die Online-Aufstellungen, sonst nicht
        const bool ohneEsv = a->aufstellungKnopf(false)->isVisibleTo(tf) && !a->onlineKnopf(false)->isVisibleTo(tf);
        Veranstaltung &e = const_cast<Veranstaltung &>(f.veranstaltung());
        e.turniere.front().ausEsv = true;
        e.turniere.front().turnierNummer = "61234";
        for (Starter &team : e.starter) {
            team.ausEsv = true;
            team.paarId = std::to_string(4700 + team.id);
        }
        a->zeige(0);
        warte();
        int fenster = 0;
        druckoptionenAbfangen() = [&](QDialog &q) {
            const auto *x = dynamic_cast<AufstellungsDialog *>(&q);
            fenster += x && !x->esvKasten()->isHidden() && x->esvNachsehen()->isEnabled();
            return false;
        };
        a->onlineKnopf(false)->click();
        pruefe(ohneEsv && a->onlineKnopf(false)->isVisibleTo(tf) && fenster == 1,
               QStringLiteral("Aufstellungen aus der ESV: Knopf vor der Runde, nur bei Turnieren aus der ESV (%1, %2, %3, Schritt %4)")
                   .arg(ohneEsv).arg(a->onlineKnopf(false)->isVisibleTo(tf)).arg(fenster).arg(static_cast<int>(d.ablauf.schritt)));
        bild(*tf, QStringLiteral("online"));
    }
    druckoptionenAbfangen() = alterErsatz;
}

// Prüfung vor dem Start: Die Chairperson ist bei jedem Verband wählbar, beim DTV freiwillig (TSO D 6), bei der WDSF Pflicht und oben.
void chairpersonWahl(const Veranstaltung &vorlage, const QString &bildPfad)
{
    Veranstaltung w = vorlage;
    if (w.funktionaere.empty()) {
        Funktionaer f;
        f.id = 1;
        f.name = "Kim Muster";
        w.funktionaere.push_back(f);
    }
    Turnier &x = w.turniere[0];
    x.runden.clear();
    x.ablauf = {};
    x.rollen.chairmanId = 0;
    const std::string form = x.turnierform, zulassung = x.zulassung;
    Kontext kw;
    kw.v = &w;
    kw.geaendert = [] {};
    AblaufSeite s(kw, nullptr);
    s.setzeMeldung([](const QString &, const QString &) {});
    auto *wahl = s.findChild<QComboBox *>(QStringLiteral("ablaufChairperson"));
    const auto alterErsatz = leitungslizenzErsatz();
    leitungslizenzErsatz() = [](const QString &) {};
    // Hin und zurück: Zeile und Beschriftung folgen dem Verband.
    QStringList fehler;
    for (const bool wdsf : {false, true, false}) {
        x.turnierform = wdsf ? "WDSF WM" : form;
        x.zulassung = wdsf ? "WDSF" : zulassung;
        x.rollen.chairmanId = 0;
        s.zeige(0);
        QFormLayout *f = nullptr;
        int zeile = -1;
        for (QFormLayout *y : s.findChildren<QFormLayout *>())
            if (wahl && zeile < 0) {
                y->getWidgetPosition(wahl, &zeile, nullptr);
                f = zeile < 0 ? nullptr : y;
            }
        const auto *text = f ? qobject_cast<QLabel *>(f->labelForField(wahl)) : nullptr;
        const int person = w.funktionaere.front().id;
        if (wahl) {
            wahl->setCurrentIndex(wahl->findData(person));
            emit wahl->activated(wahl->currentIndex());
        }
        const bool gut = verbandDesTurniers(x) == (wdsf ? Verband::WDSF : Verband::DTV) && x.ablauf.schritt == Ablaufschritt::Pruefung && f
                         && f->rowCount() == 3 && zeile == (wdsf ? 0 : 2) && wahl->isVisibleTo(&s) && text && text->isVisibleTo(&s)
                         && text->text().contains(QStringLiteral("(")) != wdsf && x.rollen.chairmanId == person;
        if (!gut)
            fehler << QStringLiteral("WDSF %1: Zeile %2, Chairperson %3").arg(wdsf).arg(zeile).arg(x.rollen.chairmanId);
    }
    leitungslizenzErsatz() = alterErsatz;
    if (!bildPfad.isEmpty()) {
        s.resize(1200, 700);
        s.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-ablauf-chairperson-dtv.png")));
    }
    pruefe(fehler.isEmpty(), QStringLiteral("Ablauf: Chairperson vor dem Start wählbar, DTV freiwillig, WDSF zuerst %1").arg(fehler.join(QStringLiteral("; "))));
}

// Formations-WM im Testmodus: geführt vom Check-in bis zum Finale, absolute Wertung in jeder
// Runde. Gleichstände an der Grenze ändern die Feldgröße (bei 8 Formationen in 2 %, bei 13 in
// 7 % der Läufe); geprüft wird deshalb jedes Feld gegen die Punkte, nicht gegen feste Zahlen.
void formationTestlauf(const Veranstaltung &vorlage)
{
    const auto formation = [&vorlage](int teams) {
        Veranstaltung w = vorlage;
        w.datumVon = w.datumBis = "2027-12-04";
        w.regelwerk = {};
        w.regelwerk.wdsf = "2027";
        w.starter.clear();
        w.wertungsrichter.clear();
        Turnier &x = w.turniere[0];
        x.meldungen.clear();
        x.runden.clear();
        x.ablauf = {};
        x.rollen.chairmanId = x.rollen.turnierleiterId; // bei der WDSF Pflicht
        x.wettbewerbsart = "Formation";
        x.turnierform = "WDSF WM";
        x.zulassung = "WDSF";
        x.datum = "2027-12-04";
        x.taenze = {"Vortrag"};
        x.wertungsrichterIds.clear();
        for (int i = 1; i <= 10; ++i) {
            Wertungsrichter r;
            r.id = i;
            r.kennung = std::string(1, static_cast<char>('A' + i - 1));
            r.name = "Adjudicator " + r.kennung;
            w.wertungsrichter.push_back(r);
            x.wertungsrichterIds.push_back(i);
        }
        legeTeststarterAn(w, 0, teams, StarterArt::Team);
        return w;
    };
    // Ohne Gleichstand: 8, 8, 6 bzw. 13, 9, 6 bzw. 5, 5 Formationen.
    // Zu den Startwerten 1 bis 20 kommen solche, die mit libstdc++ einen Gleichstand ergeben, auch vom 6. bis 8.
    // Platz. Andere Standardbibliotheken würfeln anders (std::normal_distribution); geprüft wird dort genauso.
    struct Fall {
        int teams;
        std::vector<int> ziele;
        std::vector<unsigned> gleichstaende;
    };
    for (const auto &[teams, ziele, gleichstaende] :
         {Fall{8, {8, 6}, {96, 161, 243, 7800, 9365}}, Fall{13, {9, 6}, {58, 81, 127, 156, 1227, 1458, 1664, 3826, 16429}}, Fall{5, {5}, {}}}) {
        QStringList fehler;
        std::map<QString, int> verlauf;
        std::vector<unsigned> startwerte = gleichstaende;
        for (unsigned i = 1; i <= 20; ++i)
            startwerte.push_back(i);
        for (const unsigned startwert : startwerte) {
            Veranstaltung w = formation(teams);
            const Turnier &x = w.turniere[0];
            Kontext kw;
            kw.v = &w;
            kw.geaendert = [] {};
            AblaufSeite s(kw, nullptr);
            QStringList text;
            s.setzeRueckfrage([](const QString &, const QString &) { return true; });
            s.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
            s.setzeMeldung([&text](const QString &, const QString &m) { text << m; });
            s.setzeStartwert(startwert);
            s.zeige(0);
            bool gut = s.laufeBisEndrunde() && x.runden.size() == ziele.size() + 1
                       && static_cast<int>(x.runden.front().startnummern.size()) == teams && istPlatzierungsrunde(x.runden.back());
            QStringList felder;
            for (std::size_t i = 0; i < x.runden.size(); ++i) {
                const Runde &r = x.runden[i];
                felder << QString::number(r.startnummern.size());
                gut = gut && istAjsRunde(r) && r.einzelvortrag && r.ajs.gruppen.size() == 2
                      && (i == 0 || r.startnummern == erwartetesFeld(x, x.runden[i - 1], ziele[i - 1], i == ziele.size()));
            }
            ++verlauf[felder.join(u'/')];
            if (!gut)
                fehler << QStringLiteral("Startwert %1: %2 %3").arg(startwert).arg(felder.join(u'/'), text.join(QStringLiteral(" | ")));
        }
        QStringList felder;
        for (const auto &[feld, zahl] : verlauf)
            felder << QStringLiteral("%1: %2×").arg(feld).arg(zahl);
        pruefe(fehler.isEmpty(),
               QStringLiteral("WDSF-Formation: %1 Formationen geführt bis zum Finale, jede Runde absolut gewertet (%2) %3")
                   .arg(teams).arg(felder.join(QStringLiteral(", ")), fehler.join(QStringLiteral("; "))));
    }
    // Dieselben Fälle im Durchlauf, mit schon eingetragenen Wertungen.
    {
        Veranstaltung w = formation(8);
        Turnier &x = w.turniere[0];
        Kontext kw;
        kw.v = &w;
        kw.geaendert = [] {};
        AblaufSeite s(kw, nullptr);
        QStringList text;
        s.setzeRueckfrage([](const QString &, const QString &) { return true; });
        s.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
        s.setzeMeldung([&text](const QString &, const QString &m) { text << m; });
        s.setzeStartwert(1);
        s.zeige(0);
        s.laufeBisEndrunde();
        // Gleichstand an der Finalgrenze von Hand: 2 Gleiche = 7 im Finale, 3 Gleiche = nur 5, 6 Gleiche = alle 8,
        // denn ohne sie wäre es weniger als die Hälfte (E.8.1.2). Nie darf dabei ein Dialog aufgehen: Er hielte den Durchlauf an.
        const Turnier fertig = x;
        const auto alterErsatz = druckoptionenAbfangen();
        int dialoge = 0;
        druckoptionenAbfangen() = [&dialoge](QDialog &) {
            ++dialoge;
            return false;
        };
        for (const auto &[besser, gleich, finale] : {std::tuple(5, 2, 7), std::tuple(5, 3, 5), std::tuple(2, 6, 8)}) {
            x = fertig;
            x.runden.resize(2);
            x.ablauf.runde = 1;
            x.ablauf.schritt = Ablaufschritt::Wertung;
            Runde &r = x.runden[1];
            r.beendet.clear();
            r.schnitt = 0;
            r.ajs.wertungen.clear();
            const AjsRegeln &g = r.ajs.regeln;
            for (int d = 0; d < static_cast<int>(effektiveTaenze(x, r).size()); ++d)
                for (int id : effektiveWertungsrichter(x, r))
                    for (int i = 0; i < static_cast<int>(r.startnummern.size()); ++i) {
                        // Stufe 0 ist die beste; die Gleichen teilen sich eine Stufe.
                        const int stufe = i < besser ? i : i < besser + gleich ? besser : i;
                        const int wert = g.wertMax - (stufe + 1) * 2 * g.schritt;
                        setzeAjsWertung(r.ajs, d, r.startnummern[static_cast<std::size_t>(i)], id, wert,
                                        ajsTanzart(r, d) == AjsTanzart::Solo ? wert : -1);
                    }
            text.clear();
            dialoge = 0;
            s.zeige(0);
            const bool lief = s.laufeBisEndrunde();
            const int imFinale = x.runden.size() == 3 ? static_cast<int>(x.runden[2].startnummern.size()) : 0;
            pruefe(dialoge == 0 && lief == (finale > 0) && imFinale == finale && text.isEmpty() == (finale > 0),
                   QStringLiteral("WDSF-Formation: %1 Gleiche an der Finalgrenze, %2 im Finale, %3 Dialoge %4")
                       .arg(gleich).arg(imFinale).arg(dialoge).arg(text.join(QStringLiteral(" | "))));
        }
        druckoptionenAbfangen() = alterErsatz;
    }
    // Gleichstand vom 6. bis 8. Platz, hier mit gesetzten Punkten: Acht sind im Finale zu viele.
    Veranstaltung w = formation(8);
    Turnier &x = w.turniere[0];
    const Regelwerk &regeln = regelnDesTurniers(w, x);
    std::string grund;
    const auto werte = [&x](std::size_t ri, const std::vector<int> &punkte) {
        Runde &r = x.runden[ri];
        r.ajs.toleranz = 100;
        for (std::size_t i = 0; i < r.startnummern.size(); ++i)
            for (int id : x.wertungsrichterIds)
                setzeAjsWertung(r.ajs, 0, r.startnummern[i], id, punkte[i], punkte[i]);
    };
    bool bereit = legeErsteRundeAn(x, false, regeln, &grund);
    if (bereit) {
        werte(0, {900, 875, 850, 825, 800, 775, 750, 725});
        bereit = legeFolgerundeNachAjsAn(x, 0, 8, Rundenart::Zwischenrunde, regeln, &grund);
    }
    if (!bereit) {
        pruefe(false, QStringLiteral("WDSF-Formation: Runden für den Gleichstand angelegt %1").arg(QString::fromStdString(grund)));
        return;
    }
    werte(1, {900, 875, 850, 825, 800, 775, 775, 775});
    AjsRundenDialog automatisch(w, x, 1, regeln);
    pruefe(automatisch.legeFolgerundeAn(6, 1) && automatisch.turnier().runden.back().startnummern.size() == 5,
           QStringLiteral("WDSF-Formation: Gleichstand vom 6. bis 8. Platz, fünf ins Finale statt acht (F.7.4)"));
    AjsRundenDialog gefragt(w, x, 1, regeln);
    QStringList knoepfe;
    QTimer::singleShot(0, &gefragt, [&knoepfe] {
        auto *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!m)
            return;
        QAbstractButton *nur = nullptr;
        for (QAbstractButton *k : m->buttons()) {
            knoepfe << k->text();
            if (m->buttonRole(k) == QMessageBox::RejectRole && k != m->button(QMessageBox::Cancel))
                nur = k;
        }
        if (nur)
            nur->click();
        else
            m->reject();
    });
    const bool angelegt = gefragt.legeFolgerundeAn(6); // füllt knoepfe, deshalb vor dem Text unten
    pruefe(angelegt && gefragt.turnier().runden.back().startnummern.size() == 5
               && knoepfe.contains(QStringLiteral("Nur 5 weiter")) && !knoepfe.contains(QStringLiteral("Alle 8 weiter")),
           QStringLiteral("WDSF-Formation: Rückfrage bietet nur die zulässige Zahl an (%1)").arg(knoepfe.join(QStringLiteral(", "))));
}

// Testmodus („Test: …“): Turnier mit 48 Paaren nur mit dem Zufallsknopf bis zum
// Endrundenergebnis durchspielen; ohne das Präfix gibt es den Knopf nicht.
void testmodusTest(const QString &bildPfad)
{
    Veranstaltung v = demoVeranstaltung();
    v.turniere.resize(1);
    Turnier &t = v.turniere.front();
    t.runden.clear();
    t.meldungen.clear();
    t.ablauf = {};
    v.starter.clear();
    Kontext kontext;
    kontext.v = &v;
    kontext.geaendert = [] {};
    StartlisteSeite liste(kontext);
    liste.zeige(0);
    const bool ohneKnopf = !liste.teststarterKnopf()->isVisibleTo(&liste) && liste.legeTeststarterAn(3) == 0;
    const std::string name = v.titel;
    v.titel = "Test: " + name;
    liste.zeige(0);
    pruefe(ohneKnopf && liste.teststarterKnopf()->isVisibleTo(&liste) && liste.legeTeststarterAn(48) == 48
               && t.meldungen.size() == 48 && liste.tabelle()->rowCount() == 48,
           QStringLiteral("Testmodus: 48 Testpaare in der Startliste angelegt, Knopf nur bei „Test: …“"));
    {
        Veranstaltung w = v;
        w.starter.clear();
        w.turniere[0].meldungen.clear();
        w.turniere[0].wettbewerbsart = "Formation";
        Kontext kw;
        kw.v = &w;
        kw.geaendert = [] {};
        StartlisteSeite teams(kw);
        teams.zeige(0);
        pruefe(teams.teststarterKnopf()->text().startsWith(QStringLiteral("Testteams")) && teams.legeTeststarterAn(8) == 8
                   && w.starter[0].art == StarterArt::Team
                   && teams.tabelle()->item(0, 1)->text() == QStringLiteral("Team Test-1") && teams.tabelle()->item(0, 2)->text().isEmpty(),
               QStringLiteral("Testmodus: Formationsturnier bekommt Teams statt Paare"));
    }
    chairpersonWahl(v, bildPfad);
    formationTestlauf(v);
    soloTestlauf(v, bildPfad);
    if (!bildPfad.isEmpty()) {
        liste.resize(1200, 500);
        liste.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("testmodus-startliste.png")));
    }
    v.titel = name;
    AblaufSeite a(kontext, nullptr);
    a.setzeRueckfrage([](const QString &, const QString &) { return true; });
    a.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
    a.setzeMeldung([](const QString &, const QString &) {});
    a.zeige(0);
    a.weiter();
    a.alleAnwesend();
    a.weiter();
    int zufallsrunden = 0;
    for (int durchlauf = 0; durchlauf < 8 && t.ablauf.schritt == Ablaufschritt::Rundenermittlung; ++durchlauf) {
        if (durchlauf == 0) {
            a.lose(6);
            pruefe(a.gruppenFeld()->value() == 6 && a.losText()->text().count(QStringLiteral("Gruppe 6<")) == 5,
                   QStringLiteral("Rundenermittlung: 48 Paare in 6 Gruppen, je Tanz alle Gruppen lesbar untereinander"));
            if (!bildPfad.isEmpty()) {
                a.resize(1100, 800);
                a.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("testmodus-auslosung-6-gruppen.png")));
            }
        }
        if (istAuswahlrunde(t.runden.back()))
            a.lose(2);
        if (!a.weiter())
            break;
        if (durchlauf == 0) {
            const bool ohne = a.zufallKnopf()->isVisibleTo(&a);
            a.fuelleZufaellig();
            const bool leer = t.runden.back().erfassteZettel.empty();
            v.titel = "Test: " + v.titel;
            a.auffrischen();
            pruefe(!ohne && leer && a.zufallKnopf()->isVisibleTo(&a),
                   QStringLiteral("Testmodus: Zufallsknopf nur bei Veranstaltungen „Test: …“"));
        }
        a.zufallKnopf()->click();
        if (durchlauf == 0 && !bildPfad.isEmpty()) {
            a.resize(1200, 800);
            a.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("testmodus.png")));
        }
        ++zufallsrunden;
        if (!a.weiter() || t.ablauf.schritt != Ablaufschritt::Qualifikation)
            break;
        // Bei Kreuzgleichheit kann der Vorschlag fehlen oder eine Begründung brauchen.
        for (int i = 0; i < a.schnittWahl()->count() && !a.weiterKnopf()->isEnabled(); ++i) {
            a.waehleSchnitt(a.schnittWahl()->itemData(i).toInt());
            a.begruendung()->setText(QStringLiteral("Selbsttest"));
            emit a.begruendung()->textEdited(a.begruendung()->text());
        }
        if (!a.weiter())
            break;
    }
    pruefe(zufallsrunden >= 3 && t.ablauf.schritt == Ablaufschritt::Endrundenergebnis
               && platzierungAusgewertet(t)
               && std::ranges::count(t.ablauf.vermerke, std::string("Testmodus"), &Vermerk::art) == zufallsrunden,
           QStringLiteral("Testmodus: 48 Paare nur mit Zufallswertungen bis zum Endrundenergebnis (%1 Runden), je Runde ein Vermerk")
               .arg(zufallsrunden));

    // In einem Zug bis zur Endrunde: verschiedene Feldgrößen (viele Zufallslagen), ab der Prüfung.
    auto neu = [&](int paare) {
        t.runden.clear();
        t.meldungen.clear();
        t.ablauf = {};
        v.starter.clear();
        legeTeststarterAn(v, 0, paare, StarterArt::Paar);
        a.zeige(0);
    };
    QStringList fehler;
    a.setzeMeldung([&](const QString &, const QString &text) { fehler << text; });
    for (int paare : {5, 7, 8, 13, 20, 25, 37, 48, 60, 97, 150})
        for (int mal = 0; mal < 4; ++mal) {
            neu(paare);
            const bool sichtbar = a.durchlaufKnopf()->isVisibleTo(&a);
            a.durchlaufKnopf()->click();
            const Runde *r = t.runden.empty() ? nullptr : &t.runden.back();
            if (!sichtbar || a.durchlaufKnopf()->isVisibleTo(&a) || !r || !istPlatzierungsrunde(*r)
                || t.ablauf.schritt != Ablaufschritt::Wertung || t.ablauf.runde + 1 != static_cast<int>(t.runden.size())
                || !r->erfassteZettel.empty())
                fehler << QStringLiteral("%1 Paare: Schritt %2").arg(paare).arg(static_cast<int>(t.ablauf.schritt));
        }
    pruefe(fehler.isEmpty(), QStringLiteral("Testmodus: 5 bis 150 Paare in einem Zug bis zur offenen Endrunde %1").arg(fehler.join(u'|')));
    // Fehlende Angabe: anhalten und den Grund nennen. Ohne „Test:“ geschieht nichts.
    neu(20);
    const int tl = t.rollen.turnierleiterId;
    t.rollen.turnierleiterId = 0;
    fehler.clear();
    const bool gehalten = !a.laufeBisEndrunde() && fehler.size() == 1 && fehler[0].contains(QStringLiteral("Turnierleiter"))
                          && t.runden.empty();
    t.rollen.turnierleiterId = tl;
    const std::string testname = v.titel;
    v.titel = "Herbstpokal";
    a.auffrischen();
    pruefe(gehalten && !a.durchlaufKnopf()->isVisibleTo(&a) && !a.laufeBisEndrunde() && t.runden.empty(),
           QStringLiteral("Testmodus: Durchlauf hält bei fehlendem Turnierleiter mit Grund an, ohne „Test:“ kein Durchlauf"));
    v.titel = testname;
    if (!bildPfad.isEmpty()) {
        neu(48);
        a.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("testmodus-durchlauf.png")));
    }
    // AJS-Runden (WDSF) gehen denselben Weg, ohne den Dialog zu öffnen.
    for (const std::string fassung : {"24", "3.0"}) {
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        if (!wdsf || !wdsf->regeln.ajs.vorhanden)
            break;
        Veranstaltung w = wdsfOpenMitMeldungen(20, 20, 0);
        w.titel = "Test: AJS";
        Turnier &x = w.turniere.front();
        beginneTurnier(x, "2027-06-01T10:00:00");
        Kontext kw;
        kw.v = &w;
        kw.geaendert = [] {};
        AblaufSeite aw(kw, nullptr);
        QStringList mw;
        aw.setzeMeldung([&](const QString &, const QString &text) { mw << text; });
        aw.zeige(0);
        aw.weiter();
        std::string f;
        while (x.wertungsrichterIds.size() < 10) {
            Wertungsrichter j;
            j.id = naechsteId(w.wertungsrichter);
            w.wertungsrichter.push_back(j);
            x.wertungsrichterIds.push_back(j.id);
        }
        normalisiere(x);
        const bool um = !x.runden.empty() && stelleRundeAufAjsUm(x, 0, *wdsf, &f, fassung);
        if (um && fassung == "3.0")
            x.runden[0].ajs.gruppen = schlageAjsGruppenVor(x.wertungsrichterIds, 2);
        const bool da = um && aw.laufeBisEndrunde();
        bool gleich = true; // jede Runde nach derselben Fassung wie die erste
        for (const Runde &r : x.runden)
            gleich = gleich && istAjsRunde(r) && r.ajs.regeln.fassung == fassung;
        pruefe(da && gleich && x.runden.size() >= 3 && istPlatzierungsrunde(x.runden.back()) && x.ablauf.schritt == Ablaufschritt::Wertung,
               QStringLiteral("Testmodus: AJS %1 mit 20 Paaren bis zur Endrunde (%2 Runden) %3 %4")
                   .arg(QString::fromStdString(fassung)).arg(x.runden.size()).arg(QString::fromStdString(f), mw.join(u'|')));
    }
}

// Absolute Wertung (WDSF AJS, kern/ajs.h): ein Halbfinale und ein Finale über
// den Dialog durchspielen – erfundene Paare und Werte.
void ajsTest()
{
    qInfo("Absolute Wertung (AJS)");
    const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
    pruefe(wdsf && wdsf->regeln.ajs.vorhanden && wdsf->regeln.ajs.verfahren == "ajs-skating@1" && wdsf->regeln.ajs.fassung == "24",
           QStringLiteral("AJS: Regelwerk WDSF 2027 mit AJS 24 (Verfahren ajs-skating@1) geladen"));
    if (!wdsf || !wdsf->regeln.ajs.vorhanden)
        return;
    Veranstaltung v;
    v.titel = "AJS-Selbsttest (erfunden)";
    v.datumVon = v.datumBis = "2027-03-01";
    v.regelwerk.wdsf = "2027";
    Turnier t;
    t.id = 1;
    t.titel = "Adult Standard (erfunden)";
    t.wettbewerbsart = "Einzel";
    t.turnierform = "WDSF World Open";
    t.startgruppe = "Adult";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    for (int i = 1; i <= 10; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('A' + i - 1));
        w.name = "Wertungsrichter " + w.kennung;
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    Runde hf;
    hf.art = Rundenart::Zwischenrunde;
    for (int i = 0; i < 8; ++i) {
        Starter s;
        s.id = i + 1;
        s.partner.vorname = "Paar";
        s.partner.nachname = std::to_string(i + 1);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = i + 1;
        m.startnummer = 101 + i;
        t.meldungen.push_back(m);
        hf.startnummern.push_back(m.startnummer);
    }
    t.runden.push_back(hf);
    normalisiere(t);
    t.ablauf.runde = 0;
    t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
    v.turniere.push_back(t);

    Kontext kontext;
    kontext.v = &v;
    kontext.regelwerk = wdsf;
    AblaufSeite ablauf(kontext, nullptr);
    ablauf.zeige(0);
    auto *verfahren = ablauf.findChild<QComboBox *>(QStringLiteral("wertungsverfahren"));
    const int ajsIndex = verfahren ? verfahren->findData(static_cast<int>(Wertungsverfahren::Ajs)) : -1;
    pruefe(ajsIndex >= 0 && verfahren->isEnabled() && verfahren->isVisibleTo(&ablauf),
           QStringLiteral("AJS: Wertungssystem in der Rundenermittlung auswählbar"));
    if (ajsIndex < 0)
        return;
    verfahren->setCurrentIndex(ajsIndex);
    verfahren->activated(ajsIndex);
    // Dieser Durchgang prüft AJS 3.0, das wählbar bleibt; AJS 24 prüft tst_ajsdialog.
    std::string wechsel;
    pruefe(v.turniere[0].runden[0].ajs.regeln.fassung == "24" && stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf, &wechsel, "3.0"),
           QStringLiteral("AJS: Vorgabe AJS 24, Wechsel auf AJS 3.0 %1").arg(QString::fromStdString(wechsel)));
    ablauf.auffrischen();
    const bool ajs = istAjsRunde(v.turniere[0].runden[0]);
    pruefe(ajs && ablauf.weiter() && v.turniere[0].ablauf.schritt == Ablaufschritt::Wertung,
           QStringLiteral("AJS: Ab Rundenermittlung ohne Kreuzvorgabe zur AJS-Wertung"));
    if (!ajs)
        return;
    // Stand je Wertungsrichter und Tanz im Ablauf; Zelle und Hauptknopf öffnen den passenden Zettel.
    {
        Runde &r = v.turniere[0].runden[0];
        const AjsRunde vorher = r.ajs;
        QTableWidget *stand = ablauf.ajsStand();
        auto text = [&](int z, int s) { return stand->item(z, s) ? stand->item(z, s)->text() : QString(); };
        auto *status = ablauf.statusZeile();
        pruefe(stand->isVisibleTo(&ablauf) && stand->rowCount() == 10 && stand->columnCount() == 5 && text(9, 4).contains(QStringLiteral("offen"))
                   && ablauf.ajsKopf()->text().contains(QStringLiteral("Toleranz 1,5"))
                   && ablauf.ajsKopf()->text().contains(QStringLiteral("A, C, E, G, I")) && ablauf.ajsErfassenKnopf()->isDefault()
                   && ablauf.zufallKnopf()->isHidden() == false,
               QStringLiteral("AJS-Wertung: Stand je Wertungsrichter und Tanz, Kopfzeile mit Toleranz und Gruppen"));
        pruefe(status && ablauf.standzahl()->text().contains(QStringLiteral("0&nbsp;von&nbsp;50<")) && status->text().contains(QStringLiteral("Offen: ")) && !status->text().contains(QStringLiteral("runde")),
               QStringLiteral("AJS-Wertung: Statuszeile nennt offene Zettel, nicht die Runde"));
        QString gewaehlt;
        // Zettel von A im ersten Tanz füllen; „währenddessen“ trifft ein Digi-Wert von B ein.
        druckoptionenAbfangen() = [&](QDialog &x) {
            auto *a = qobject_cast<AjsRundenDialog *>(&x);
            if (!a)
                return false;
            for (int z = 0; z < 8; ++z)
                a->tippe(z, 1, QStringLiteral("800"));
            setzeAjsWertung(r.ajs, 0, 101, 2, 725);
            return true;
        };
        ablauf.ajsErfassenKnopf()->click();
        pruefe(text(0, 0).contains(QStringLiteral("vollständig")) && text(1, 0).contains(QStringLiteral("1 von 8")) && text(2, 0).contains(QStringLiteral("offen")),
               QStringLiteral("AJS-Wertung: nach dem Dialog neuer Stand, inzwischen eingetroffener Digi-Wert bleibt (%1 | %2 | %3)")
                   .arg(text(0, 0), text(1, 0), text(2, 0)));
        // Doppelklick auf C / Slowfox und danach der Knopf: erster offener Zettel ist A / zweiter Tanz (A 1 ist voll).
        druckoptionenAbfangen() = [&](QDialog &x) {
            for (auto *c : x.findChildren<QComboBox *>())
                if (c->isVisibleTo(&x))
                    gewaehlt += c->currentText() + QLatin1Char('|');
            return false;
        };
        emit stand->cellActivated(2, 3);
        const QString zelle = std::exchange(gewaehlt, QString());
        ablauf.ajsErfassenKnopf()->click();
        druckoptionenAbfangen() = nullptr;
        pruefe(zelle.startsWith(QStringLiteral("C – ")) && zelle.contains(QStringLiteral("Slowfox")) && gewaehlt.startsWith(QStringLiteral("A – "))
                   && gewaehlt.contains(QStringLiteral("Tango")),
               QStringLiteral("AJS-Wertung: Doppelklick öffnet den Zettel, der Knopf den ersten offenen (%1 / %2)").arg(zelle, gewaehlt));
        // Korrektur nach dem Anlegen der nächsten Runde: Bleibt das Feld gleich, bleibt auch die Runde mit allem, was darin steht.
        {
            Turnier &tt = v.turniere[0];
            const Turnier davor = tt;
            for (int d = 0; d < 5; ++d)
                for (int p = 0; p < 8; ++p)
                    for (int wr = 1; wr <= 10; ++wr)
                        setzeAjsWertung(tt.runden[0].ajs, d, 101 + p, wr, 900 - 50 * p);
            const bool angelegt = ablauf.testAjsFolgerunde() && tt.runden.size() == 2 && tt.ablauf.runde == 1;
            const auto feld = angelegt ? tt.runden[1].startnummern : std::vector<int>();
            if (angelegt)
                tt.runden[1].bezeichnung = "Schon begonnen";
            auto zurueck = [&] {
                tt.ablauf.runde = 0;
                tt.ablauf.schritt = Ablaufschritt::Wertung;
                ablauf.zeige(0);
            };
            zurueck();
            setzeAjsWertung(tt.runden[0].ajs, 0, 101, 1, 875);
            const bool gleich = ablauf.testAjsFolgerunde() && tt.runden.size() == 2 && tt.runden[1].bezeichnung == "Schon begonnen"
                                && tt.ablauf.runde == 1 && ajsWertung(tt.runden[0].ajs, 0, 101, 1)->wert1 == 875;
            // Anderes Feld: erst fragen; abgelehnt bleibt alles stehen, nur die Korrektur gilt.
            zurueck();
            for (int d = 0; d < 5; ++d)
                for (int wr = 1; wr <= 10; ++wr)
                    setzeAjsWertung(tt.runden[0].ajs, d, 108, wr, 950);
            int gefragt = 0;
            bool ja = false;
            ablauf.setzeRueckfrage([&](const QString &, const QString &) { ++gefragt; return ja; });
            ablauf.testAjsFolgerunde();
            const bool bleibt = gefragt >= 1 && tt.runden.size() == 2 && tt.runden[1].bezeichnung == "Schon begonnen" && tt.runden[1].startnummern == feld
                                && tt.ablauf.runde == 0 && ajsWertung(tt.runden[0].ajs, 0, 108, 1)->wert1 == 950;
            ja = true;
            const bool neu = ablauf.testAjsFolgerunde() && tt.runden.size() == 2 && tt.runden[1].bezeichnung.empty()
                             && std::find(tt.runden[1].startnummern.begin(), tt.runden[1].startnummern.end(), 108) != tt.runden[1].startnummern.end();
            pruefe(angelegt && gleich && bleibt && neu,
                   QStringLiteral("AJS: Korrektur löscht die schon angelegte Runde nicht ungefragt (%1 %2 %3 %4)").arg(angelegt).arg(gleich).arg(bleibt).arg(neu));
            ablauf.setzeRueckfrage({});
            tt = davor;
        }
        v.turniere[0].runden[0].ajs = vorher; // r gilt nach dem Neuanlegen nicht mehr
        ablauf.zeige(0);
    }
    // Digis am Hauptrechner: AJS wird Tanz für Tanz freigegeben; Stand, Bogen und
    // Korrektur gelten für den gewählten Tanz.
    {
        Webserver web;
        Kontext k2 = kontext;
        k2.server = &web;
        if (web.starte(0) && web.port()) {
            DigiSeite seite(k2, 1);
            seite.zeige(0);
            auto &dd = web.digi();
            auto knopf = [&seite](const QString &anfang) -> QPushButton * {
                for (auto *b : seite.findChildren<QPushButton *>())
                    if (b->text().startsWith(anfang))
                        return b;
                return nullptr;
            };
            auto *frei = seite.findChild<QPushButton *>(QStringLiteral("digiTanzFrei"));
            auto *pins = seite.findChild<QPushButton *>(QStringLiteral("digiPinFrei"));
            const bool vorher = frei && !frei->isEnabled() && dd.freigaben().isEmpty();
            if (pins)
                pins->click();
            const bool erster = vorher && dd.freigaben().size() == 1 && dd.freigaben().first().tanz == 0;
            pruefe(erster && frei->isEnabled() && frei->text() == QStringLiteral("Tanz freigeben: Tango"),
                   QStringLiteral("Digis (AJS): PIN-Freigabe öffnet den ersten Tanz, Knopf bietet den zweiten an"));
            QJsonArray zeile;
            for (int z = 0; z < 8; ++z)
                zeile.append(600 + 25 * z);
            const QString sitzung = dd.anmelden({{"pin", dd.pin(1)}, {"geraet", "Test"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
            const bool ab = erster && dd.sendeAb(sitzung, dd.freigaben().first().id,
                                                 {{"werte", QJsonArray{QJsonValue(zeile)}}, {"revision", 1}}).status == 200;
            if (frei)
                frei->click();
            auto *wahl = seite.findChild<QComboBox *>(QStringLiteral("digiTanz"));
            pruefe(dd.freigaben().size() == 2 && wahl && !wahl->isHidden() && wahl->count() == 5 && wahl->currentIndex() == 1
                       && wahl->itemText(0).contains(QStringLiteral("freigegeben")) && wahl->itemText(2).contains(QStringLiteral("noch nicht")),
                   QStringLiteral("Digis (AJS): zweiter Tanz in der App freigegeben, Tanzwahl steht auf ihm"));
            if (wahl) {
                wahl->setCurrentIndex(0);
                emit wahl->activated(0);
            }
            auto *live = seite.findChild<QTableWidget *>(QStringLiteral("digiLive"));
            // Rückmeldung aus der Erprobung: Unter „Bogen korrigieren“ fand niemand, wie man eine Runde noch einmal freigibt.
            auto *korrektur = knopf(QStringLiteral("Erneut freigeben"));
            pruefe(ab && live && live->rowCount() == 8 && live->columnCount() == 1 && live->item(1, 0)
                       && live->item(1, 0)->text() == QStringLiteral("6,25") && korrektur && korrektur->isEnabled()
                       && korrektur->toolTip().contains(QStringLiteral("Wertungen erfassen")),
                   QStringLiteral("Digis (AJS): abgesendeter Bogen des ersten Tanzes sichtbar und erneut freizugeben"));
            dd.sperre(1, 0);
        } else {
            pruefe(false, QStringLiteral("Digis (AJS): Webserver für die Prüfung gestartet"));
        }
    }
    AjsRundenDialog d(v, v.turniere[0], 0, *wdsf);
    pruefe(d.turnier().runden[0].ajs.toleranz == 150,
           QStringLiteral("AJS: Toleranz für World Open mit 1,5 vorbelegt (Chairperson's Handbook 4.2)"));
    d.setzeToleranz(120);
    pruefe(d.festlegungStand()->text().contains(QStringLiteral("Festlegung vollständig")),
           QStringLiteral("AJS: Gruppen abwechselnd vorgeschlagen, Toleranz 1,2 – Festlegung vollständig"));
    // Paar k: 6,00 + k · 0,25, gerade WR +0,25; WR J gibt Paar 101 einen Ausreißer (2,00).
    auto wert = [](int k, int id) { return 600 + 25 * k + (id % 2 ? 0 : 25); };
    d.waehleZettel(1, 0);
    d.tippe(0, 1, QStringLiteral("830"));
    pruefe(d.erfassungStand()->text().contains(QStringLiteral("Raster")) && !ajsWertung(d.turnier().runden[0].ajs, 0, 101, 1),
           QStringLiteral("AJS-Erfassung: 8,30 sofort als unzulässig gemeldet und nicht übernommen"));
    for (int ti = 0; ti < 5; ++ti)
        for (int id = 1; id <= 10; ++id) {
            d.waehleZettel(id, ti);
            for (int z = 0; z < 8; ++z)
                d.tippe(z, 1, QString::number(z == 0 && id == 10 ? 200 : wert(z, id))); // „650“ → 6,50
        }
    const AjsAuswertung e = werteAjsRunde(d.turnier(), d.turnier().runden[0]);
    pruefe(e.auswertbar && e.paare[7].platz.von == 1 && e.paare[0].platz.von == 8
               && e.paare[0].taenze[0].komponenten[1].gestrichen.back() && !e.paare[0].taenze[0].komponenten[0].gestrichen.back(),
           QStringLiteral("AJS: Halbfinale über die Tastatur erfasst und ausgewertet (Ausreißer gestrichen)"));
    d.waehleZettel(-1, 0);
    pruefe(d.legeFolgerundeAn(6, 0) && d.turnier().runden.size() == 2 && istAjsRunde(d.turnier().runden[1])
               && istPlatzierungsrunde(d.turnier().runden[1]) && ajsTanzart(d.turnier().runden[1], 1) == AjsTanzart::Solo,
           QStringLiteral("AJS: 6 Paare ins Finale, Finale mit Solotänzen an Position 2 und 4 angelegt"));
    d.setzeToleranz(100);
    const Runde &fin = d.turnier().runden[1];
    for (int ti = 0; ti < 5; ++ti)
        for (int id = 1; id <= 10; ++id) {
            d.waehleZettel(id, ti);
            for (int z = 0; z < 6; ++z) {
                d.tippe(z, 1, QString::number(wert(z, id) + 50));
                if (ajsTanzart(fin, ti) == AjsTanzart::Solo)
                    d.tippe(z, 2, QString::number(wert(z, id) + 25));
            }
        }
    const AjsAuswertung ef = werteAjsRunde(d.turnier(), d.turnier().runden[1]);
    pruefe(ef.auswertbar && ef.paare[5].platz.von == 1,
           QStringLiteral("AJS: Finale mit Solotänzen erfasst und ausgewertet"));
    {
        const int nr = d.turnier().runden[1].startnummern[5];
        const bool markiert = d.markiereAusfall(nr, 3, Ausfallart::Aufgabe);
        const AjsAuswertung er = werteAjsRunde(d.turnier(), d.turnier().runden[1]);
        const bool aufgehoben = d.hebeAusfallAuf(nr);
        pruefe(markiert && er.auswertbar && er.paare[5].gewertetBis == 3 && er.paare[5].platz.von > 1 && aufgehoben
                   && werteAjsRunde(d.turnier(), d.turnier().runden[1]).paare[5].platz.von == 1,
               QStringLiteral("AJS: Rückzug ab Tanz 4 markiert (Wertungen bis dahin zählen) und zurückgenommen"));
    }
    d.zeigeErgebnisFuerTest();
    pruefe(d.ergebnis()->rowCount() == 6 && d.aufschluesselung()->toPlainText().contains(QStringLiteral("Median")),
           QStringLiteral("AJS: Ergebnisansicht mit Aufschlüsselung (Median, gestrichene Werte)"));

    v.turniere[0] = d.turnier();
    const Gesamtergebnis g = gesamtergebnisImTurnier(v.turniere[0]);
    pruefe(g.zeilen.size() == 8 && g.zeilen.front().startnummer == 108 && g.zeilen.back().startnummer == 101
               && g.zeilen[6].platz.von == 7,
           QStringLiteral("AJS: Gesamtergebnis – Ausgeschiedene des Halbfinales nach Punkten auf Platz 7 und 8"));
    const Dokument z = erzeuge(v, {Liste::AjsZettel, 0, 1});
    const Dokument r = erzeuge(v, {Liste::AjsErgebnis, 0, 1});
    const Dokument w = erzeuge(v, {Liste::AjsEinzelwertungen, 0, 0});
    auto hinweise = [](const Dokument &x) {
        QStringList l;
        for (const auto &a : x.abschnitte)
            l << a.hinweise;
        return l.join(u'\n');
    };
    auto texteVon = [&](const Dokument &x) { // Spaltenköpfe und Hinweise
        QStringList l{hinweise(x)};
        for (const auto &a : x.abschnitte)
            for (const auto &sp : a.spalten)
                l << sp.titel;
        return l.join(u'\n');
    };
    pruefe(z.fehler.isEmpty() && z.abschnitte.size() == 10 && r.fehler.isEmpty() && w.fehler.isEmpty()
               && hinweise(r).contains(QStringLiteral("Toleranz: 1,0")) && !texteVon(r).contains(QStringLiteral("Abzug"))
               && hinweise(r).contains(QStringLiteral("AJS 3.0")) && hinweise(w).contains(QStringLiteral("[")),
           QStringLiteral("AJS-Druck: Wertungsrichterzettel, Ergebnisliste (Toleranz, Gruppen, Fassung, kein Abzug), Einzelwertungen"));
    {
        Druckauswahl wahl(v);
        wahl.waehle(0, -1);
        const Veranstaltung dtv = demoVeranstaltung();
        Druckauswahl ohneAjs(dtv);
        ohneAjs.waehle(0, -1);
        pruefe(wahl.angebot().contains(Liste::AjsAbweichungen) && wahl.verfuegbar(Liste::AjsAbweichungen)
                   && erzeuge(v, wahl.auftrag(Liste::AjsAbweichungen)).abschnitte.size() == 11
                   && !ohneAjs.angebot().contains(Liste::AjsAbweichungen)
                   && ohneAjs.angebot().contains(Liste::Platzabweichungen) && !wahl.angebot().contains(Liste::Platzabweichungen),
               QStringLiteral("AJS-Druck: Wertungsabweichungen im Dialog „Listen drucken“, ohne AJS nicht angeboten"));
        pruefe(!wahl.angebot().contains(Liste::Wertungstabelle) && !wahl.angebot().contains(Liste::WertungstabelleSkating)
                   && wahl.verfuegbar(Liste::AjsErgebnis) && wahl.verfuegbar(Liste::AjsEinzelwertungen)
                   && ohneAjs.angebot().contains(Liste::WertungstabelleSkating),
               QStringLiteral("AJS-Druck: keine Skating-Tabellen bei absolut gewerteter Endrunde, dafür die AJS-Listen"));
    }
    Veranstaltung zurueck;
    QString fehler;
    const bool geladen = ausJson(nachJson(v), zurueck, &fehler);
    pruefe(geladen && werteAjsRunde(zurueck.turniere[0], zurueck.turniere[0].runden[1]).paare[5].gesamt == ef.paare[5].gesamt
               && zurueck.turniere[0].runden[0].ajs.regeln.fassung == "3.0",
           QStringLiteral("AJS: Runden samt Fassung, Gruppen, Toleranz und Wertungen gespeichert und geladen"));
}

// AJS-Bögen der Digis kommen im Hauptfenster an: Wertung im Modell und im Ablauf,
// Korrektur nur des geöffneten Tanzes, kein Überschreiben von Papierzetteln.
void digiAjsTest(Hauptfenster &f)
{
    const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
    if (!wdsf || !wdsf->regeln.ajs.vorhanden)
        return;
    Veranstaltung v = wdsfOpenMitMeldungen(12, 12, 0);
    v.titel = "AJS-Digis (erfunden)";
    Turnier &t = v.turniere.front();
    beginneTurnier(t, "2027-06-01T10:00:00");
    while (t.wertungsrichterIds.size() < 10) {
        Wertungsrichter j;
        j.id = naechsteId(v.wertungsrichter);
        v.wertungsrichter.push_back(j);
        t.wertungsrichterIds.push_back(j.id);
    }
    t.wertungsrichterIds.resize(10);
    if (t.runden.empty()) {
        Runde r;
        r.art = Rundenart::Vorrunde;
        for (const Meldung &m : t.meldungen)
            r.startnummern.push_back(m.startnummer);
        t.runden.push_back(r);
    }
    normalisiere(t);
    std::string grund;
    if (!stelleRundeAufAjsUm(t, 0, *wdsf, &grund, "3.0")) {
        pruefe(false, QStringLiteral("Digis (AJS) im Hauptfenster: Runde vorbereitet %1").arg(QString::fromStdString(grund)));
        return;
    }
    t.runden[0].ajs.toleranz = 150;
    t.runden[0].ajs.gruppen = schlageAjsGruppenVor(t.wertungsrichterIds, 2);
    t.ablauf.runde = 0;
    t.ablauf.schritt = Ablaufschritt::Wertung;
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    f.setzeVeranstaltung(v);
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    tf->waehleReiter(0);
    auto &d = f.server().digi();
    const Runde &r = f.veranstaltung().turniere.front().runden.front();
    const int n = static_cast<int>(r.startnummern.size()), a = t.wertungsrichterIds[0], b = t.wertungsrichterIds[1];
    QJsonArray zeile;
    for (int i = 0; i < n; ++i)
        zeile.append(700 + 25 * (i % 5));
    auto anfrage = [&](int revision) { return QJsonObject{{"werte", QJsonArray{QJsonValue(zeile)}}, {"revision", revision}}; };
    const QString id = d.gibFrei(t.id, 0);
    auto sitzung = [&](int wr) {
        return d.anmelden({{"pin", d.pin(wr)}, {"geraet", "Test"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
    };
    const QString sa = sitzung(a), sb = sitzung(b);
    const int status = d.sendeAb(sa, id, anfrage(1)).status;
    warteMs(400); // Abgleich der Fenster ist entprellt
    auto zelle = [&](int z) {
        const QTableWidgetItem *i = tf->ablauf()->ajsStand()->item(z, 0);
        return i ? i->text() : QString();
    };
    const DigiBogen *bogen = d.bogen(t.id, 0, a, 0);
    pruefe(status == 200 && ajsZettelstand(f.veranstaltung().turniere.front(), r, a, 0).ist == n && bogen && bogen->uebernommen
               && zelle(0).contains(QStringLiteral("vollständig")) && zelle(1).contains(QStringLiteral("offen")),
           QStringLiteral("Digis (AJS): Bogen steht im Veranstaltungsmodell, der Stand im Ablauf folgt (%1, %2, %3)")
               .arg(status).arg(zelle(0), zelle(1)));
    // Countdown in der Ansicht „Digis“ der Runde: Vorgabe der WDSF, Start und Stopp mit demselben Knopf.
    auto *uhr = tf->findChild<QPushButton *>(QStringLiteral("digiUhr"));
    auto *dauer = tf->findChild<QSpinBox *>(QStringLiteral("digiUhrDauer"));
    if (uhr) {
        tf->ablauf()->zeigeDigiAnsicht(true);
        warteMs(50);
        uhr->click();
        const auto rest = d.uhrRest(t.id, 0, 0);
        uhr->click();
        pruefe(dauer && dauer->value() == ajsMusikdauer(r, 0) && rest && *rest > 60000 && !d.uhrRest(t.id, 0, 0),
               QStringLiteral("Digis (AJS): Countdown mit Vorgabe %1 s startet und stoppt").arg(dauer ? dauer->value() : -1));
        tf->ablauf()->zeigeDigiAnsicht(false);
    } else {
        pruefe(false, QStringLiteral("Digis (AJS): Knopf für den Countdown vorhanden"));
    }
    const bool auf = d.entsperreBogen(t.id, 0, a, QStringLiteral("Selbsttest"), QStringLiteral("Selbsttest"), 0);
    const int leer = ajsZettelstand(f.veranstaltung().turniere.front(), r, a, 0).ist;
    const int neu = d.sendeAb(sa, id, anfrage(2)).status;
    pruefe(auf && leer == 0 && neu == 200 && ajsZettelstand(f.veranstaltung().turniere.front(), r, a, 0).ist == n,
           QStringLiteral("Digis (AJS): Korrektur öffnet den Zettel und nimmt ihn neu an"));
    // Abgleich im Druckdialog: Digi-Daten kommen vom Hauptfenster, auch der geöffnete Bogen steht darin.
    f.oeffneDruckDialog(0, -1);
    warteMs(50);
    if (DruckDialog *dd = f.druckDialog()) {
        QPushButton *knopf = dd->listenKnopf(Liste::DigiAbgleich);
        const auto daten = dd->auswahl().auftrag(Liste::DigiAbgleich).digi;
        const auto stand = daten ? vergleicheDigital(f.veranstaltung().turniere.front(), *daten) : std::vector<DigiRundenvergleich>{};
        pruefe(knopf && knopf->isEnabled() && !stand.empty() && stand[0].anzahl(Bogenvergleich::Gleich) == 1 && stand[0].korrekturen.size() == 1,
               QStringLiteral("Druckdialog: „Abgleich der digitalen Wertung“ verfügbar, ein Bogen ohne Abweichung, eine Korrektur am Gerät"));
        dd->close();
    } else {
        pruefe(false, QStringLiteral("Druckdialog für den Abgleich geöffnet"));
    }
    // Papierzettel von B über den Dialog, dann sendet das Digi von B.
    druckoptionenAbfangen() = [b](QDialog &x) {
        auto *dialog = qobject_cast<AjsRundenDialog *>(&x);
        if (dialog) {
            dialog->waehleZettel(b, 0);
            dialog->tippe(0, 1, QStringLiteral("650"));
        }
        return dialog != nullptr;
    };
    tf->ablauf()->ajsErfassenKnopf()->click();
    druckoptionenAbfangen() = nullptr;
    const int papier = d.sendeAb(sb, id, anfrage(1)).status;
    const AjsEintrag *hand = ajsWertung(r.ajs, 0, r.startnummern.front(), b);
    pruefe(papier == 409 && hand && hand->wert1 == 650,
           QStringLiteral("Digis (AJS): von Hand erfasster Zettel wird nicht überschrieben"));
    f.schliesseTurnierfenster();
    f.setzeVeranstaltung(Veranstaltung{});
}

} // namespace

// Wechsel zwischen Hauptfenster und Turnierfenstern: kein Fenster hält sich über dem Hauptfenster (freiesfenster.h).
void fensterTest(Hauptfenster &f)
{
    f.setzeVeranstaltung(demoVeranstaltung());
    QPointer<TurnierFenster> tf = f.oeffneTurnierfenster(0);
    QPointer<CheckinFenster> checkin = f.oeffneCheckin(0);
    f.oeffneDruckDialog(0, -1);
    QPointer<DruckDialog> druck = f.druckDialog();
    warte();
    if (!tf || !checkin || !druck) {
        pruefe(false, QStringLiteral("Fenster: Turnier, Check-in und Druckdialog offen"));
        return;
    }
#ifndef Q_OS_MACOS
    pruefe(!tf->windowHandle()->transientParent() && !checkin->windowHandle()->transientParent() && !druck->windowHandle()->transientParent(),
           QStringLiteral("Fenster: Turnier, Check-in und Druckdialog lassen das Hauptfenster nach vorn"));
#endif
    druck->close();
    QMenu *menue = f.findChild<QMenu *>(QStringLiteral("fenstermenue"));
    if (menue)
        emit menue->aboutToShow();
    QStringList titel;
    for (const QAction *a : menue ? menue->actions() : QList<QAction *>())
        titel << a->text();
    pruefe(titel.contains(tf->windowTitle().replace(QLatin1Char('&'), QLatin1String("&&"))) && titel.contains(checkin->windowTitle()),
           QStringLiteral("Menü „Fenster“ nennt die offenen Fenster (%1)").arg(titel.join(QStringLiteral(" | "))));
    tf->activateWindow();
    warte();
    const bool vorher = tf->isActiveWindow();
    const QKeyCombination kuerzel = hauptfensterKuerzel()[0];
#ifdef Q_OS_MACOS
    // Auf dem Mac schlägt die Cocoa-Anbindung die Kürzel nach, nicht Qt beim Tastendruck; „offscreen“ hat keine.
    QWindowSystemInterface::handleShortcutEvent(tf->windowHandle(), 0, kuerzel.key(), kuerzel.keyboardModifiers(), 0, 0, 0);
#endif
    for (const QEvent::Type art : {QEvent::KeyPress, QEvent::KeyRelease})
        QWindowSystemInterface::handleKeyEvent(tf->windowHandle(), art, kuerzel.key(), kuerzel.keyboardModifiers());
    warte();
    pruefe(vorher && f.isActiveWindow(), QStringLiteral("Tastenkürzel holt aus dem Turnierfenster das Hauptfenster nach vorn"));
    tf->showMinimized();
    pruefe(f.oeffneTurnierfenster(0) == tf && !tf->isMinimized(), QStringLiteral("Turnier aus der Taskleiste zurückgeholt"));
    f.setzeVeranstaltung(demoVeranstaltung());
    warte();
    pruefe(!tf && !checkin && !druck, QStringLiteral("Veranstaltungswechsel schließt alle Fenster"));
    // Abbau mit offenen Fenstern, wie beim Beenden: Alle gehen mit dem Hauptfenster.
    auto neu = std::make_unique<Hauptfenster>();
    neu->setzeVeranstaltung(demoVeranstaltung());
    neu->show();
    tf = neu->oeffneTurnierfenster(0);
    checkin = neu->oeffneCheckin(0);
    QPointer<VideoSteuerung> video = neu->oeffneVideo(0);
    const bool offen = tf && checkin && video;
    neu.reset();
    pruefe(offen && !tf && !checkin && !video, QStringLiteral("Abbau des Hauptfensters nimmt offene Fenster mit"));
    f.activateWindow();
}

int selbsttest(Hauptfenster &f, bool serverOk, const QString &bildPfad)
{
    fehlerzahl = 0;
    qInfo("Selbsttest der Oberfläche");
    // Sprache der Ausdrucke: der Selbsttest prüft deutsche Drucktexte; die
    // Einstellung des Rechners wird am Ende wiederhergestellt.
    const QVariant druckSpracheVorher = QSettings().value(QStringLiteral("druck/sprache"));
    setzeDruckSprache(DruckSprache::Deutsch);
    pruefe(serverOk, QStringLiteral("Webserver gestartet"));
    pruefe(f.regelwerkGeladen(), QStringLiteral("Regelwerk aus Ressource geladen"));
    {
        // Löschen nimmt die Sicherungen mit: sie sind vollständige Kopien mit allen Personendaten.
        QTemporaryDir dir;
        QString fehler;
        const QString pfad = ordner::neu(dir.path(), QStringLiteral("Papierkorbprobe"), QStringLiteral("2026-05-01"), QString(), &fehler);
        Veranstaltung probe;
        const bool gesichert = !pfad.isEmpty() && lade(pfad, probe)
                               && legeSicherungAn(probe, pfad, Sicherungsanlass::VonHand, Sicherungseinstellungen()).ok;
        const QString sich = sicherungsordner(pfad);
        const bool vorher = gesichert && QFileInfo::exists(sich);
        if (!vorher)
            pruefe(false, QStringLiteral("Papierkorb: Probe mit Sicherung angelegt %1").arg(fehler));
        else if (!ordner::inPapierkorb(pfad, &fehler) && QFileInfo::exists(pfad))
            pruefe(true, QStringLiteral("Papierkorb: in dieser Umgebung nicht verfügbar, Prüfung übersprungen"));
        else
            pruefe(!QFileInfo::exists(pfad) && !QFileInfo::exists(sich),
                   QStringLiteral("Papierkorb: Veranstaltung samt Ordner mit den Sicherungen entfernt %1").arg(fehler));
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("erfassung")) { // nur Papierzettel, in Sekunden
        erfassungTest(f, bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("schutz")) { // Doppelt geöffnet, Mausrad
        schutzTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    pruefe(!geheimspeicher().dauerhaftMoeglich(), QStringLiteral("Testlauf fasst den Schlüsselbund dieses Rechners nicht an"));
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("netz")) { // nur Mehrplatz
        netzSelbsttest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("videofolge")) { // Spaltenkopf und Blättern im Solo
        videoOberflaechentest([](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL").isEmpty())
        videoOberflaechentest([](bool ok, const QString &was) { pruefe(ok, was); });
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("diagnose")) {
        diagnoseTest(f, bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("assistent")) {
        assistentTest(f, bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ablauf")) { // nur zwei Turniere durch alle Schritte
        ablaufTest(f, 7, bildPfad);
        ablaufTest(f, 14, bildPfad);
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("zeitplan")) {
        zeitplanSelbsttest(f, {}, [](bool ok, const QString &text) { pruefe(ok, text); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("fenster")) { // nur der Wechsel zwischen den Fenstern
        fensterTest(f);
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ordner")) { // Startseite, Speichern, Turniere anlegen
        ordnerTest(f, [](const QString &) {}, {});
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("layout")) { // je Schriftgröße, siehe CMakeLists.txt
        layoutTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("checkin")) {
        checkinTest(f, bildPfad);
        checkinZusatzTest(bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("personalplan")) { // nur Personalplanung
        personalplanSelbsttest(f, {}, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("kombiniert")) {
        f.setzeVeranstaltung(demoVeranstaltung());
        kombiniertTest(f);
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("esv")) { // nur Zugang, Abrufe und Senden
        esvNetzTest(demoVeranstaltung(), [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ablauffenster")) { // Turnierablauf und Fenster
        ablauffensterTest(demoVeranstaltung(), [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("runden")) { // nur Schutz begonnener Runden, Start und Korrektur, in Sekunden
        rundenSelbsttest(f, demoVeranstaltung(), [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ablaufuebersicht")) {
        ablaufuebersichtTest(bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    const auto serienfoto = [&f, bildPfad](const QString &name) { // nur mit Bildablage
        auto *l = f.findChild<QDialog *>(QStringLiteral("serienfenster"));
        const QFileInfo i(bildPfad);
        if (l && !bildPfad.isEmpty())
            l->grab().save(i.dir().filePath(i.completeBaseName() + QLatin1Char('-') + name + QStringLiteral(".png")));
    };
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("serienwertung")) {
        serienSelbsttest(f, serienfoto, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("beschluss")) {
        beschlussTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("stammdaten")) { // neue Person, Turnierleitung kopieren
        stammdatenTest([](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ablauf-dtv-einzel")) { // ein ganzes Turnier, alle Ausgaben
        ablaufDtvEinzelTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ablauf-dtv-kombiniert")) { // zwei Turniere gemeinsam getanzt
        ablaufDtvKombiniertTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ablauf-wdsf-einzel")) {
        ablaufWdsfEinzelTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ablauf-dtv-formation")) {
        ablaufDtvFormationTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("ablauf-wdsf-formation")) {
        ablaufWdsfFormationTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("hoffnungsrunde")) {
        hoffnungsrundenTest(f, bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("taf")) { // Regeldatei über TANZTURNIER_REGELWERKE
        tafTest(f, bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("startfolge")) { // nur ein Formationsturnier
        startfolgeTest(f, bildPfad);
        qualifikationsrundeTest(f.veranstaltung(), bildPfad);
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("turniertag")) { // nur der Demo-Turniertag
        const QFileInfo ziel(bildPfad);
        demoturniertagTest(f, bildPfad.isEmpty() ? std::function<QString(const QString &)>() : [ziel](const QString &name) {
            return ziel.dir().filePath(ziel.completeBaseName() + QLatin1Char('-') + name + QStringLiteral(".png"));
        }, [](bool ok, const QString &text) { pruefe(ok, text); });
        return fehlerzahl ? 1 : 0;
    }
    if (qEnvironmentVariable("TANZTURNIER_SELBSTTEST_TEIL") == QLatin1String("wdsf")) { // nur Zugang, Abrufe und Lizenzen der WDSF
        wdsfTest([](bool ok, const QString &was) { pruefe(ok, was); });
        return fehlerzahl ? 1 : 0;
    }
    fensterTest(f);
    schutzTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
    stammdatenTest([](bool ok, const QString &was) { pruefe(ok, was); });
    checkinTest(f, bildPfad);
    checkinZusatzTest(bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
    lizenzTest([](bool ok, const QString &was) { pruefe(ok, was); });
    wdsfTest([](bool ok, const QString &was) { pruefe(ok, was); });
    digiTest(f, bildPfad);
    ablaufTest(f, 7, bildPfad);
    ablaufTest(f, 14, bildPfad);
    startfolgeTest(f, bildPfad);
    qualifikationsrundeTest(f.veranstaltung(), bildPfad);
    erfassungTest(f, bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
    {
        // B5: neue Kürzel stehen in der festen Liste im Menü „Hilfe → Tastenkürzel …“.
        const QString k = f.tastenkuerzelText();
        pruefe(k.contains(strgPlus() + QStringLiteral("Eingabe")) && k.contains(QStringLiteral("Bild ab, Bild auf"))
                   && k.contains(strgPlus() + QStringLiteral("→")) && k.contains(QStringLiteral("X, 1, +, Leertaste")) && k.contains(QStringLiteral("Alt+Buchstabe")),
               QStringLiteral("Hilfe → Tastenkürzel: Zettel fertig, Blättern und Weiter-Kürzel aufgeführt"));
    }
    wdsfCheckinTest();
    exportTest(f, bildPfad);
    digiAblageTest(f);
    digiAjsTest(f);
    ajsTest();
    testmodusTest(bildPfad);
    diagnoseTest(f, bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });
    assistentTest(f, bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); });

    const Veranstaltung demo = demoVeranstaltung();
    const Runde &demoRunde = *endrunde(demo.turniere[0]);
    f.setzeVeranstaltung(demo);
    f.zeigeSeite(Seitenart::Runden, 0);
    warte();
    pruefe(f.rundenSeite()->aktuelleRunde() == 1 && f.rundenSeite()->inhalt()->currentWidget() == f.endrundeSeite(),
           QStringLiteral("Runden-Seite zeigt zuerst die letzte Runde (Endrunde)"));

    const Turnier &t = f.veranstaltung().turniere.at(0);
    pruefe(pruefeEndrunde(demoRunde.wertungen).empty(), QStringLiteral("Demo-Wertungen vollständig und gültig"));
    const Endergebnis erwartet = werteEndrunde(demoRunde.wertungen);
    pruefe(std::any_of(erwartet.plaetze.begin(), erwartet.plaetze.end(),
                       [](const Endplatz &p) { return p.regel == 10; }),
           QStringLiteral("Demo enthält eine Entscheidung nach Regel 10"));
    EndrundeSeite *s = f.endrundeSeite();
    pruefe(vergleiche(s->ergebnis(), t, erwartet), QStringLiteral("Ergebnis in der Endrunde = werteEndrunde"));
    {
        // Beendete Endrunde: wie die Kreuzrunde erst nach „Korrigieren …“ änderbar.
        std::string &beendet = const_cast<Veranstaltung &>(f.veranstaltung()).turniere[0].runden.back().beendet;
        const std::string merk = beendet;
        beendet = "2026-12-26T12:00:00";
        s->zeige(0);
        const bool gesperrt = s->korrigierenKnopf()->isVisibleTo(s) && s->tabelle(0)->nurLesen();
        s->leereTanz(0);
        pruefe(gesperrt && t.runden.back().wertungen == demoRunde.wertungen, QStringLiteral("Beendete Endrunde: Plätze gesperrt"));
        s->setzeRueckfrage([](const QString &, const QString &) { return true; });
        s->korrigierenKnopf()->click();
        pruefe(!s->korrigierenKnopf()->isVisibleTo(s) && !s->tabelle(0)->nurLesen(), QStringLiteral("Beendete Endrunde: nach „Korrigieren …“ änderbar"));
        beendet = merk;
        s->zeige(0);
    }

    // Einen Tanz leeren und komplett über die Tastatur neu eingeben.
    const int tanz = 1;
    s->taenze()->setCurrentIndex(tanz);
    s->leereTanz(tanz);
    pruefe(s->ergebnis()->rowCount() == 0, QStringLiteral("Nach Leeren kein Ergebnis (unvollständig)"));
    WertungsTabelle *tab = s->tabelle(tanz);
    tab->setCurrentCell(0, 0);
    for (int w = 0; w < tab->columnCount(); ++w)
        for (int z = 0; z < tab->rowCount(); ++z)
            taste(tab, demoRunde.wertungen[tanz][static_cast<size_t>(z)][static_cast<size_t>(w)]);
    warte();
    pruefe(endrunde(f.veranstaltung().turniere[0])->wertungen == demoRunde.wertungen,
           QStringLiteral("Tastatureingabe mit Weitersprung übernimmt alle %1 Plätze")
               .arg(tab->rowCount() * tab->columnCount()));
    pruefe(s->taenze()->currentIndex() == tanz + 1, QStringLiteral("Nach letzter Zelle nächster Tanz gewählt"));
    pruefe(vergleiche(s->ergebnis(), f.veranstaltung().turniere[0], erwartet),
           QStringLiteral("Ergebnis nach Tastatureingabe wieder = werteEndrunde"));

    // Doppelten Platz erkennen und markieren.
    s->taenze()->setCurrentIndex(tanz);
    tab->setCurrentCell(0, 0);
    const int richtig = demoRunde.wertungen[tanz][0][0];
    const int doppelt = demoRunde.wertungen[tanz][1][0];
    taste(tab, doppelt);
    warte();
    pruefe(tab->item(0, 0)->background().style() != Qt::NoBrush
               && tab->item(1, 0)->background().style() != Qt::NoBrush,
           QStringLiteral("Doppelter Platz in beiden Zellen markiert"));
    pruefe(s->ergebnis()->rowCount() == 0, QStringLiteral("Bei Doppelplatz kein Ergebnis"));
    tab->setCurrentCell(0, 0);
    taste(tab, richtig);
    warte();
    pruefe(tab->item(0, 0)->background().style() == Qt::NoBrush, QStringLiteral("Markierung nach Korrektur weg"));

    f.zeigeSeite(Seitenart::Ergebnis, 0);
    warte();
    pruefe(vergleiche(f.ergebnisSeite()->ergebnis(), f.veranstaltung().turniere[0], erwartet),
           QStringLiteral("Ergebnisseite = werteEndrunde"));

    // --- Vorrunde (Kreuzrunde) ----------------------------------------------
    const Runde &demoVorrunde = demo.turniere[0].runden[0];
    RundenSeite *rs = f.rundenSeite();
    f.zeigeSeite(Seitenart::Runden, 0);
    rs->waehleRunde(0);
    warte();
    pruefe(rs->inhalt()->currentWidget() == rs->kreuzAnsicht() && rs->kreuzTaenze()->count() == 5,
           QStringLiteral("Vorrunde zeigt Kreuzeingabe mit 5 Tänzen"));
    const Vorrundenergebnis ve = werteVorrunde(demoVorrunde.wertungen, demoVorrunde.zuQualifizieren);
    Rundenlage lage;
    lage.paareDerVorrunde = 9;
    const NaechsteRunde vn = bestimmeNaechsteRunde(ve, demoVorrunde.zuQualifizieren, lage,
                                                   regelnDesTurniers(f.veranstaltung(), f.veranstaltung().turniere.at(0)));
    auto auswertungStimmt = [&] {
        QTableWidget *a = rs->auswertung();
        if (a->rowCount() != 9)
            return false;
        for (int z = 0; z < 9; ++z) {
            const int st = ve.reihenfolge[static_cast<size_t>(z)];
            const bool weiter = std::find(vn.starter.begin(), vn.starter.end(), st) != vn.starter.end();
            if (a->item(z, 1)->text().toInt() != demoVorrunde.startnummern[static_cast<size_t>(st)]
                || a->item(z, 3)->text().toInt() != ve.kreuze[static_cast<size_t>(st)]
                || (a->item(z, 4)->text() == QStringLiteral("✓")) != weiter)
                return false;
        }
        return rs->schnitt()->currentData().toInt() == static_cast<int>(vn.starter.size());
    };
    pruefe(vn.entscheidung == Entscheidung::Endrunde && vn.starter.size() == 6 && !vn.platzgleichheitAmTeiler,
           QStringLiteral("Demo-Vorrunde: 6 von 9 Paaren kommen in die Endrunde (bestimmeNaechsteRunde)"));
    pruefe(auswertungStimmt(), QStringLiteral("Auswertung der Vorrunde = werteVorrunde/bestimmeNaechsteRunde"));
    pruefe(rs->abweichung()->text().isEmpty(), QStringLiteral("Keine Abweichung von der Kreuzvorgabe angezeigt"));

    // Einen Tanz leeren und per Tastatur neu ankreuzen (Leertaste = Kreuz, Eingabe = weiter).
    const int kt = 2;
    rs->kreuzTaenze()->setCurrentIndex(kt);
    rs->leereKreuzTanz(kt);
    KreuzTabelle *kreuze = rs->kreuzTabelle(kt);
    pruefe(!rs->abweichung()->text().isEmpty()
               && kreuze->horizontalHeaderItem(0)->text().contains(QStringLiteral("0/6")),
           QStringLiteral("Leerer Tanz: Abweichung und „0/6“ je Wertungsrichter markiert"));
    kreuze->setCurrentCell(0, 0);
    int gesetzt = 0;
    for (int w = 0; w < kreuze->columnCount(); ++w)
        for (int z = 0; z < kreuze->rowCount(); ++z) {
            const bool an = demoVorrunde.wertungen[kt][static_cast<size_t>(z)][static_cast<size_t>(w)] != 0;
            if (an) {
                tasteCode(kreuze, (z + w) % 2 ? Qt::Key_X : Qt::Key_Space, (z + w) % 2 ? QStringLiteral("x") : QStringLiteral(" "));
                ++gesetzt;
            } else {
                tasteCode(kreuze, Qt::Key_Return);
            }
        }
    warte();
    pruefe(f.veranstaltung().turniere[0].runden[0].wertungen == demoVorrunde.wertungen,
           QStringLiteral("Kreuzeingabe per Leertaste/X mit Weitersprung übernimmt alle %1 Kreuze").arg(gesetzt));
    pruefe(rs->kreuzTaenze()->currentIndex() == kt + 1, QStringLiteral("Nach letzter Zelle nächster Tanz gewählt"));
    pruefe(rs->abweichung()->text().isEmpty() && auswertungStimmt(),
           QStringLiteral("Nach Tastatureingabe: keine Abweichung, Auswertung wieder gleich"));
    // Ein Kreuz zu viel: Markierung; Strich auf derselben Zelle nimmt es zurück.
    rs->kreuzTaenze()->setCurrentIndex(kt);
    const int frei = static_cast<int>(std::find_if(demoVorrunde.wertungen[kt].begin(), demoVorrunde.wertungen[kt].end(),
                                                   [](const std::vector<int> &z) { return z[0] == 0; })
                                      - demoVorrunde.wertungen[kt].begin());
    kreuze->setCurrentCell(frei, 0);
    tasteCode(kreuze, Qt::Key_Space, QStringLiteral(" "));
    pruefe(kreuze->horizontalHeaderItem(0)->text().contains(QStringLiteral("7/6"))
               && rs->abweichung()->text().contains(QStringLiteral("7")),
           QStringLiteral("Zu viele Kreuze: „7/6“ und Hinweis auf Abweichung"));
    kreuze->setCurrentCell(frei, 0);
    tasteCode(kreuze, Qt::Key_Minus, QStringLiteral("-"));
    pruefe(rs->abweichung()->text().isEmpty(), QStringLiteral("Kreuz per Strich wieder gelöscht"));
    {
        // WDSF-Zertifizierung 1.1 bis 1.3: abgegebene Wertungen öffnet nur das Kennwort der Chairperson.
        Veranstaltung &v = const_cast<Veranstaltung &>(f.veranstaltung());
        Turnier &t = v.turniere[0];
        const auto zulassung = t.zulassung;
        const auto beendet = t.runden[0].beendet;
        const auto vermerke = t.ablauf.vermerke;
        t.zulassung = "WDSF Open";
        t.runden[0].beendet = "2026-12-26T12:00:00";
        QStringList fragen, antworten;
        chairKennwortErsatz() = [&](const QString &q) {
            fragen << q;
            return antworten.isEmpty() ? QString() : antworten.takeFirst();
        };
        const auto druecke = [&] {
            const bool an = kreuze->kreuz(frei, 0);
            kreuze->setCurrentCell(frei, 0);
            tasteCode(kreuze, an ? Qt::Key_Minus : Qt::Key_Space, an ? QStringLiteral("-") : QStringLiteral(" "));
            return t.runden[0].wertungen == demoVorrunde.wertungen;
        };
        sperreChairFreigaben();
        // Beendete Runde: erst nach „Korrigieren …“ beschreibbar.
        rs->waehleRunde(0);
        kreuze = rs->kreuzTabelle(kt);
        const bool zuBeendet = rs->korrigierenKnopf()->isVisibleTo(rs) && druecke() && fragen.isEmpty();
        rs->setzeRueckfrage([](const QString &, const QString &) { return true; });
        rs->korrigierenKnopf()->click();
        kreuze = rs->kreuzTabelle(kt);
        pruefe(zuBeendet && !rs->korrigierenKnopf()->isVisibleTo(rs), QStringLiteral("Beendete Runde: Kreuze erst nach „Korrigieren …“ änderbar"));
        const bool ohne = druecke() && fragen.size() == 1 && fragen[0].contains(QStringLiteral("noch kein Kennwort"));
        const bool gesetztK = !setzeChairKennwort(v, QStringLiteral("kurz")) && setzeChairKennwort(v, QStringLiteral("Beispiel 2026"));
        antworten = {QStringLiteral("falsch"), QStringLiteral("auch falsch"), QStringLiteral("nein")};
        const bool falsch = druecke() && fragen.size() == 4;
        rs->leereKreuzTanz(kt); // abgebrochen: nichts geleert
        const bool leeren = t.runden[0].wertungen == demoVorrunde.wertungen;
        antworten = {QStringLiteral("Beispiel 2026")};
        fragen.clear();
        const bool offen = !druecke() && fragen.size() == 1
                           && std::any_of(t.ablauf.vermerke.begin(), t.ablauf.vermerke.end(), [](const auto &x) { return x.art == "Chairperson"; });
        const bool zurueck = druecke() && fragen.size() == 1; // zehn Minuten ohne neue Frage
        sperreChairFreigaben();
        t.zulassung = zulassung;
        const bool dtv = !druecke() && druecke() && fragen.size() == 1; // DTV: frei, nur vermerkt
        chairKennwortErsatz() = {};
        t.runden[0].beendet = beendet;
        t.ablauf.vermerke = vermerke;
        v.chairKennwort = {};
        pruefe(ohne && gesetztK && falsch && leeren && offen && zurueck && dtv,
               QStringLiteral("WDSF: Abgegebene Wertungen ändert nur die Chairperson mit Kennwort, DTV unverändert"));
    }
    {
        // B7: Rückfrage nennt die Zahl der Wertungen; der Knopf nennt die Folge;
        // Startwert im einklappbaren Bereich „Erweitert“.
        int n = 0;
        for (const Runde &r : f.veranstaltung().turniere.front().runden)
            n += erfassteWertungen(r);
        const QString text = rs->ersetzenText(0, true);
        pruefe(n > 0 && text.contains(QStringLiteral("samt %1 erfasster Wertungen").arg(n))
                   && rs->neuBeginnenKnopf()->text().contains(QStringLiteral("löschen")) && rs->erweitertKnopf() && !rs->erweitertKnopf()->isChecked()
                   && !rs->startwert()->isVisibleTo(rs),
               QStringLiteral("Runden: Rückfrage „Neu beginnen“ nennt %1 Wertungen, Knopf nennt das Löschen, Startwert unter „Erweitert“")
                   .arg(n));
        rs->erweitertKnopf()->setChecked(true);
        pruefe(rs->startwert()->isVisibleTo(rs), QStringLiteral("Runden: „Erweitert“ klappt den Startwert auf"));
        rs->erweitertKnopf()->setChecked(false);
    }

    // Auslosung: gespeichert, nie stillschweigend neu
    {
        const int ri = rs->aktuelleRunde();
        auto gespeichert = [&] { return f.veranstaltung().turniere[0].runden[static_cast<size_t>(ri)].auslosung; };
        pruefe(!hatAuslosung(f.veranstaltung().turniere[0].runden[static_cast<size_t>(ri)])
                   && rs->losKnopf()->text() == QStringLiteral("Auslosen") && rs->auslosung()->rowCount() == 0,
               QStringLiteral("Ohne Auslosung: Knopf „Auslosen“, keine Gruppen angezeigt (nichts automatisch gelost)"));
        rs->gruppenzahl()->setValue(2);
        rs->startwert()->setValue(42);
        pruefe(!hatAuslosung(f.veranstaltung().turniere[0].runden[static_cast<size_t>(ri)]),
               QStringLiteral("Gruppenzahl/Startwert ändern lost nicht aus"));
        int fragen = 0;
        rs->setzeRueckfrage([&](const QString &, const QString &) { ++fragen; return true; });
        pruefe(rs->lose() && fragen == 0, QStringLiteral("Erste Auslosung ohne Rückfrage"));
        const Auslosung los = loseGruppen(demoVorrunde.startnummern, 5, 2, 42);
        bool losOk = gespeichert().gruppen == los && gespeichert().herkunft == Losherkunft::Ausgelost
                     && gespeichert().startwert == 42 && rs->auslosung()->rowCount() == 5
                     && rs->auslosung()->columnCount() == 2;
        for (int d = 0; losOk && d < 5; ++d)
            for (int g = 0; losOk && g < 2; ++g) {
                QStringList nr;
                for (int x : los[static_cast<size_t>(d)][static_cast<size_t>(g)])
                    nr << QString::number(x);
                losOk = rs->auslosung()->item(d, g)->text() == nr.join(QStringLiteral(", "));
            }
        pruefe(losOk, QStringLiteral("Auslosung (2 Gruppen, Startwert 42) gespeichert und angezeigt = loseGruppen"));
        pruefe(rs->losKnopf()->text().startsWith(QStringLiteral("Neu auslosen")),
               QStringLiteral("Mit Auslosung heißt der Knopf „Neu auslosen …“"));
        rs->setzeRueckfrage([&](const QString &, const QString &) { ++fragen; return false; });
        rs->startwert()->setValue(7);
        pruefe(!rs->lose() && fragen == 1 && gespeichert().gruppen == los,
               QStringLiteral("„Neu auslosen“ fragt nach; abgelehnt bleibt die Auslosung unverändert"));
        // Erneutes Öffnen und Drucken verwenden die gespeicherte Auslosung
        rs->waehleRunde(ri);
        pruefe(gespeichert().gruppen == los && rs->startwert()->value() == 42,
               QStringLiteral("Erneutes Öffnen der Runde zeigt die gespeicherte Auslosung (Startwert 42)"));
        const Dokument z1 = erzeuge(f.veranstaltung(), {Liste::AuslosungGruppen, 0, ri});
        const Dokument z2 = erzeuge(f.veranstaltung(), {Liste::Wertungsrichterzettel, 0, ri});
        pruefe(z1.fehler.isEmpty() && z2.fehler.isEmpty() && gespeichert().gruppen == los
                   && erzeuge(f.veranstaltung(), {Liste::AuslosungGruppen, 0, ri}).abschnitte[0].zeilen[0].zellen
                          == z1.abschnitte[0].zeilen[0].zellen,
               QStringLiteral("Drucken ändert die Auslosung nicht"));
        // Starterfeld ändert sich: markiert statt verworfen
        Veranstaltung geaendert = f.veranstaltung();
        Runde &gr = geaendert.turniere[0].runden[static_cast<size_t>(ri)];
        gr.startnummern.pop_back();
        for (auto &grTanz : gr.wertungen)
            grTanz.pop_back();
        f.setzeVeranstaltung(geaendert);
        f.zeigeSeite(Seitenart::Runden, 0);
        rs = f.rundenSeite();
        rs->waehleRunde(ri);
        pruefe(!gespeichert().gruppen.empty() && gespeichert().herkunft == Losherkunft::Ausgelost
                   && !auslosungPasst(f.veranstaltung().turniere[0], f.veranstaltung().turniere[0].runden[static_cast<size_t>(ri)])
                   && rs->auslosungInfo()->text().contains(QStringLiteral("Passt nicht mehr"))
                   && !rs->anpassenKnopf()->isHidden(),
               QStringLiteral("Paar fällt weg: Auslosung bleibt, ist als unpassend markiert, „Anpassen …“ angeboten"));
        pruefe(!nichtVerfuegbar(f.veranstaltung(), {Liste::AuslosungGruppen, 0, ri}).isEmpty(),
               QStringLiteral("Unpassende Auslosung: Auslosungslisten im Druck nicht verfügbar"));
        rs->setzeRueckfrage([](const QString &, const QString &) { return false; });
        const Auslosung vorher = gespeichert().gruppen;
        pruefe(!rs->passeAuslosungAn() && gespeichert().gruppen == vorher,
               QStringLiteral("„Anpassen“ ohne Bestätigung ändert nichts"));
        rs->setzeRueckfrage([](const QString &, const QString &) { return true; });
        pruefe(rs->passeAuslosungAn()
                   && auslosungPasst(f.veranstaltung().turniere[0], f.veranstaltung().turniere[0].runden[static_cast<size_t>(ri)])
                   && gespeichert().herkunft == Losherkunft::VonHand,
               QStringLiteral("„Anpassen“ mit Bestätigung: Auslosung passt wieder (von Hand angepasst)"));
        // Externe Auslosung übernehmen, mit Fehlerfällen
        std::vector<int> nummern = f.veranstaltung().turniere[0].runden[static_cast<size_t>(ri)].startnummern;
        std::sort(nummern.begin(), nummern.end());
        QStringList zeilen;
        for (auto it = nummern.rbegin(); it != nummern.rend(); ++it)
            zeilen << QString::number(*it);
        QString fehler;
        pruefe(!rs->uebernehmeExtern({zeilen.mid(1).join(u'\n') + QStringLiteral("\n999")}, true, &fehler)
                   && fehler.contains(QStringLiteral("999")) && fehler.contains(QStringLiteral("fehlt"))
                   && gespeichert().herkunft == Losherkunft::VonHand,
               QStringLiteral("Externe Auslosung mit fremder/fehlender Nummer abgelehnt: %1").arg(fehler.section(u'\n', 0, 0)));
        pruefe(!rs->uebernehmeExtern({QStringLiteral("12 1x")}, true, &fehler) && fehler.contains(QStringLiteral("1x")),
               QStringLiteral("Externe Auslosung: Tippfehler gemeldet"));
        pruefe(rs->uebernehmeExtern({zeilen.join(u'\n')}, true, &fehler)
                   && gespeichert().herkunft == Losherkunft::Extern && !gespeichert().jeTanz
                   && gespeichert().gruppen.size() == 5 && gespeichert().gruppen[4].front().front() == nummern.back(),
               QStringLiteral("Externe Startreihenfolge (je Zeile eine Nummer, alle Tänze gleich) übernommen"));
        pruefe(erzeuge(f.veranstaltung(), {Liste::AuslosungGruppen, 0, ri}).abschnitte[0].hinweise.join(u' ').contains(
                   QStringLiteral("extern übernommen")),
               QStringLiteral("Auslosungsliste vermerkt „extern übernommen“"));
        // Speichern/Laden: Auslosung identisch
        QTemporaryDir losDir;
        const QString losPfad = losDir.filePath(QStringLiteral("los.json"));
        Veranstaltung geladen;
        pruefe(speichere(f.veranstaltung(), losPfad) && lade(losPfad, geladen)
                   && geladen.turniere[0].runden[static_cast<size_t>(ri)].auslosung.gruppen == gespeichert().gruppen
                   && geladen.turniere[0].runden[static_cast<size_t>(ri)].auslosung.herkunft == Losherkunft::Extern,
               QStringLiteral("Auslosung nach Speichern/Laden identisch"));
        // DTV-Turnier: alle drei Losarten wählbar (Anforderungen 2014, 1.2)
        auto *losart = rs->findChild<QComboBox *>(QStringLiteral("losart"));
        losart->setCurrentIndex(1);
        emit losart->activated(1);
        rs->gruppenzahl()->setValue(2);
        pruefe(!losart->isHidden() && losart->count() == 3 && rs->lose() && !gespeichert().jeTanz
                   && gespeichert().gruppen.size() == 5 && gespeichert().gruppen[0].size() == 2
                   && gespeichert().gruppen[4] == gespeichert().gruppen[0],
               QStringLiteral("DTV-Turnier: Auslosung „gleich für alle Tänze“ wählbar"));
        // Formation: von Hand gezogene Startfolge, auch in einer Zeile, bleibt in dieser Reihenfolge
        Veranstaltung vortrag = f.veranstaltung();
        vortrag.turniere[0].runden[static_cast<size_t>(ri)].einzelvortrag = true;
        f.setzeVeranstaltung(vortrag);
        f.zeigeSeite(Seitenart::Runden, 0);
        rs = f.rundenSeite();
        rs->waehleRunde(ri);
        rs->setzeRueckfrage([](const QString &, const QString &) { return true; }); // die Seite ist neu
        fehler.clear();
        const bool eingetragen = rs->uebernehmeExtern({zeilen.join(u' ')}, true, &fehler);
        pruefe(eingetragen
                   && startfolge(f.veranstaltung().turniere[0], f.veranstaltung().turniere[0].runden[static_cast<size_t>(ri)])
                          == std::vector<int>(nummern.rbegin(), nummern.rend()),
               QStringLiteral("Vortrag: von Hand gezogene Startfolge übernommen %1").arg(fehler));
        pruefe(rs->findChild<QComboBox *>(QStringLiteral("losart"))->isHidden(),
               QStringLiteral("Vortrag: keine Wahl der Gruppenbildung"));
        rs->setzeRueckfrage({});
        f.setzeVeranstaltung(demo);
        f.zeigeSeite(Seitenart::Runden, 0);
        rs = f.rundenSeite();
        rs->waehleRunde(0);
    }

    // „Nächste Runde anlegen“ auf einem Stand ohne Endrunde.
    Veranstaltung ohneEndrunde = demo;
    ohneEndrunde.turniere[0].runden.pop_back();
    f.setzeVeranstaltung(ohneEndrunde);
    f.zeigeSeite(Seitenart::Runden, 0);
    rs = f.rundenSeite();
    warte();
    rs->naechsteRundeKnopf()->click();
    warte();
    const Turnier &nt = f.veranstaltung().turniere[0];
    const std::vector<int> erwarteteNr{11, 12, 13, 14, 15, 16};
    pruefe(nt.runden.size() == 2 && istPlatzierungsrunde(nt.runden[1]) && nt.runden[1].startnummern == erwarteteNr
               && rs->aktuelleRunde() == 1 && rs->inhalt()->currentWidget() == f.endrundeSeite()
               && f.endrundeSeite()->taenze()->count() == 5,
           QStringLiteral("„Nächste Runde anlegen“ legt die Endrunde mit Nr. 11–16 an und zeigt sie"));

    f.setzeVeranstaltung(demo);
    f.zeigeSeite(Seitenart::Runden, 0);
    rs = f.rundenSeite();
    warte();

    // Speichern und Laden mit allem, was die Oberfläche erfasst.
    QTemporaryDir dir;
    const QString pfad = dir.filePath(QStringLiteral("demo.json"));
    Veranstaltung geladen;
    const bool rund = speichere(f.veranstaltung(), pfad) && lade(pfad, geladen);
    const Turnier *gt = rund && !geladen.turniere.empty() ? &geladen.turniere[0] : nullptr;
    pruefe(gt && geladen.titel == demo.titel && geladen.turnierstaette.ort == demo.turnierstaette.ort
               && gt->meldungen.size() == 9 && gt->wertungsrichterIds.size() == 5 && gt->taenze == t.taenze
               && gt->runden.size() == 2 && gt->runden[0].art == Rundenart::Vorrunde
               && gt->runden[0].zuQualifizieren == 6 && gt->runden[0].wertungen == demoVorrunde.wertungen
               && endrunde(*gt) && endrunde(*gt)->wertungen == demoRunde.wertungen,
           QStringLiteral("Speichern/Laden erhält Veranstaltung, Startliste, Wertungsrichter, Vor- und Endrunde"));

    stammdatenTest(f, demo, dir.path(), bildPfad);
    equalityTest(f, dir.path());
    doppelstartTest(f);
    kombiniertTest(f);
    errechneteKombinationTest(f);
    f.zeigeSeite(Seitenart::Runden, 0);

    const QFileInfo bildInfo(bildPfad);
    auto variante = [&](const QString &name) {
        return bildInfo.dir().filePath(bildInfo.completeBaseName() + QLatin1Char('-') + name + QStringLiteral(".png"));
    };
    ordnerTest(f, bildPfad.isEmpty() ? std::function<void(const QString &)>()
                                     : [&](const QString &name) { foto(f, variante(name)); },
               bildPfad.isEmpty() ? QString() : variante(QStringLiteral("umbenennen")));
    pruefe(f.pfad().isEmpty() && !f.speicherTaktLaeuft(), QStringLiteral("Nach dem Ordnertest keine Datei mehr am Fenster"));
    demoturniertagTest(f, bildPfad.isEmpty() ? std::function<QString(const QString &)>() : variante,
                       [](bool ok, const QString &text) { pruefe(ok, text); });

    zeitplanSelbsttest(f, bildPfad.isEmpty() ? std::function<void(const QString &)>()
                                             : [&](const QString &name) { foto(f, variante(name)); },
                       [](bool ok, const QString &text) { pruefe(ok, text); });
    personalplanSelbsttest(f, bildPfad.isEmpty() ? std::function<void(const QString &)>()
                                                 : [&](const QString &name) { foto(f, variante(name)); },
                           [](bool ok, const QString &text) { pruefe(ok, text); });

    pruefungSelbsttest(f, {{QStringLiteral("Demo"), demoVeranstaltung()}, {QStringLiteral("Druck-Demo"), druckDemo()},
                           {QStringLiteral("Großveranstaltung"), grossVeranstaltung()}},
                       bildPfad.isEmpty() ? std::function<void(const QString &)>()
                                          : [&](const QString &name) {
                                                if (auto *p = f.findChild<QDialog *>(QStringLiteral("pruefungsfenster")))
                                                    p->grab().save(variante(name));
                                            },
                       [](bool ok, const QString &text) { pruefe(ok, text); });

    ablauffensterTest(demoVeranstaltung(), [](bool ok, const QString &was) { pruefe(ok, was); });
    rundenSelbsttest(f, demoVeranstaltung(), [](bool ok, const QString &was) { pruefe(ok, was); });
    ligaSelbsttest(f, bildPfad.isEmpty() ? std::function<void(const QString &)>()
                                         : [&](const QString &name) {
                                               if (auto *l = f.findChild<QDialog *>(QStringLiteral("ligafenster")))
                                                   l->grab().save(variante(name));
                                           },
                   [](bool ok, const QString &text) { pruefe(ok, text); });

    serienSelbsttest(f, serienfoto, [](bool ok, const QString &text) { pruefe(ok, text); });

    // Großveranstaltung: 87 Turniere in der Navigation, Filter, Sprung in ein Turnier.
    {
        const Veranstaltung gross = grossVeranstaltung();
        f.setzeVeranstaltung(gross);
        QTreeWidget *nav = f.turnierNavigation();
        int aufgeklappt = 0;
        for (int i = 0; i < nav->topLevelItemCount(); ++i)
            aufgeklappt += nav->topLevelItem(i)->isExpanded() ? 1 : 0;
        int navigationsTurniere = 0;
        for (int i = 0; i < nav->topLevelItemCount(); ++i)
            navigationsTurniere += nav->topLevelItem(i)->childCount();
        // Turnier 1 ist gewertet: Turniertag mit „Als Nächstes“ offen, der Rest zugeklappt.
        pruefe(navigationsTurniere == 87 && nav->topLevelItemCount() == 3 && aufgeklappt == 1
                   && nav->topLevelItem(0)->isExpanded() && !f.zeigtAuswahl(),
               QStringLiteral("87 Turniere gruppiert: Als Nächstes offen, Erledigt und der andere Tag zugeklappt"));
        {
            Veranstaltung vorher = gross;
            for (Turnier &tu : vorher.turniere) {
                tu.runden.clear();
                tu.ablauf = {};
                for (Meldung &m : tu.meldungen)
                    m.anwesenheit = Anwesenheit::Offen;
            }
            f.setzeVeranstaltung(vorher);
            pruefe(nav->topLevelItemCount() == 2 && !nav->topLevelItem(0)->isExpanded()
                       && !nav->topLevelItem(1)->isExpanded() && f.uebersichtSeite()->isVisible()
                       && !f.uebersichtSeite()->zeigtTurniertag(),
                   QStringLiteral("Vorbereitung: nach zwei Tagen gruppiert, Übersicht zeigt die Vorbereitung"));
            f.setzeVeranstaltung(gross);
            pruefe(f.uebersichtSeite()->isVisible() && f.uebersichtSeite()->zeigtTurniertag(),
                   QStringLiteral("Begonnene Veranstaltung: Übersicht zeigt den Turniertag"));
        }
        for (int g = 0; g < nav->topLevelItemCount(); ++g) {
            auto *tag = nav->topLevelItem(g);
            if (tag->child(0)->text(0).isEmpty() || !tag->data(0, Qt::DisplayRole).toString().startsWith(QStringLiteral("Erledigt")))
                continue;
            f.zeigeSeite(Seitenart::Veranstaltung);
            auto *verwaltung = f.findChild<QTreeWidget *>(QStringLiteral("navigation"));
            nav->setCurrentItem(tag, 0, QItemSelectionModel::NoUpdate);
            pruefe(nav->currentItem() == tag && verwaltung && verwaltung->currentItem()
                       && f.veranstaltungSeite()->isVisible(),
                   QStringLiteral("Tagesgruppe als aktueller Index erhält die Verwaltungsseite und ihre Auswahl"));

            f.zeigeSeite(Seitenart::Turnier, 0);
            auto *turnier = nav->currentItem();
            nav->setCurrentItem(tag, 0, QItemSelectionModel::NoUpdate);
            pruefe(nav->currentItem() == tag && turnier && turnier->parent() == tag && turnier->isSelected()
                       && f.turnierSeite()->isVisible(),
                   QStringLiteral("Tagesgruppe als aktueller Index erhält die Turnierseite und ihre Auswahl"));
        }
        {
            // Klick auf einen Gruppenkopf leert die Auswahl: Seite und Sperrbereich bleiben.
            f.zeigeSeite(Seitenart::Turnier, 5);
            auto *gewaehlt = nav->currentItem();
            nav->setCurrentItem(gewaehlt->parent(), 0, QItemSelectionModel::Clear);
            pruefe(gewaehlt->isSelected() && f.turnierSeite()->isVisible(),
                   QStringLiteral("Klick auf einen Gruppenkopf lässt das gezeigte Turnier gewählt"));
            // Turnier startet: Die Liste bleibt an ihrer Stelle.
            f.zeigeSeite(Seitenart::Uebersicht);
            nav->expandAll();
            nav->doItemsLayout();
            nav->verticalScrollBar()->setValue(nav->verticalScrollBar()->maximum() / 2);
            const int stand = nav->verticalScrollBar()->value();
            Turnier laufend = f.veranstaltung().turniere[40];
            laufend.ablauf.zustand = Ablaufzustand::Laeuft;
            f.uebernehmeTurnier(laufend, QStringLiteral("Prüfung"));
            pruefe(stand > 0 && nav->verticalScrollBar()->value() == stand && f.uebersichtSeite()->isVisible(),
                   QStringLiteral("Umgruppieren hält den Rollstand der Turnierliste und die Seite"));
            // „Läuft“ zeigt nur den gewählten Tag; Laufendes anderer Tage steht dort nicht.
            const QString andererTag = laufend.datum == "2026-12-20" ? QStringLiteral("2026-12-19") : QStringLiteral("2026-12-20");
            f.tagFilter()->setCurrentIndex(f.tagFilter()->findData(andererTag));
            const bool andererOhne = !nav->topLevelItem(0)->text(0).startsWith(QStringLiteral("Läuft"));
            f.tagFilter()->setCurrentIndex(f.tagFilter()->findData(QString::fromStdString(laufend.datum)));
            pruefe(andererOhne && nav->topLevelItem(0)->text(0).startsWith(QStringLiteral("Läuft")),
                   QStringLiteral("„Läuft“ enthält nur Turniere des gewählten Tages"));
            f.tagFilter()->setCurrentIndex(0);
            {
                pruefe(turnierdatum(QDateTime(QDate(2026, 12, 20), QTime(0, 30))) == QDate(2026, 12, 19)
                           && turnierdatum(QDateTime(QDate(2026, 12, 20), QTime(5, 0))) == QDate(2026, 12, 20),
                       QStringLiteral("Nach Mitternacht gilt noch der Turniertag des Vorabends"));
                bool neinVorgabe = false;
                QTimer::singleShot(0, [&neinVorgabe] {
                    if (auto *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                        neinVorgabe = m->defaultButton() == m->button(QMessageBox::No);
                        m->reject();
                    }
                });
                Systemmeldung::question(&f, QStringLiteral("Prüfung"), QStringLiteral("Löschen?"));
                pruefe(neinVorgabe, QStringLiteral("Rückfrage: Eingabetaste löst „Nein“ aus"));
            }
            // Stammdatenseite offen, dann beginnt der Turniertag: Die untere Liste zeigt alles.
            Veranstaltung vorher = gross;
            for (Turnier &x : vorher.turniere) {
                x.runden.clear();
                x.ablauf = {};
                for (Meldung &m : x.meldungen)
                    m.anwesenheit = Anwesenheit::Offen;
            }
            f.setzeVeranstaltung(vorher);
            f.zeigeSeite(Seitenart::Turniere);
            laufend = f.veranstaltung().turniere[0];
            laufend.ablauf.zustand = Ablaufzustand::Laeuft;
            f.uebernehmeTurnier(laufend, QStringLiteral("Prüfung"));
            auto *unten = f.findChild<QTreeWidget *>(QStringLiteral("navigation"));
            unten->doItemsLayout();
            pruefe(unten->verticalScrollBar()->maximum() == 0 && f.uebersichtSeite()->isHidden(),
                   QStringLiteral("Untere Liste bleibt beim Beginn des Turniertags vollständig sichtbar"));
            f.setzeVeranstaltung(gross);
        }
        f.turnierFilter()->setText(QStringLiteral("Sen. II A"));
        int erwarteteTreffer = 0, sichtbar = 0;
        for (int i = 0; i < 87; ++i) {
            const Turnier &tg = gross.turniere[static_cast<size_t>(i)];
            const QString text = anzeigeTitel(tg, i) + QLatin1Char(' ') + QString::fromStdString(tg.kuerzel)
                                 + QLatin1Char(' ') + QString::fromStdString(tg.turnierNummer);
            erwarteteTreffer += text.contains(QStringLiteral("Sen. II A"), Qt::CaseInsensitive) ? 1 : 0;
        }
        for (int g = 0; g < nav->topLevelItemCount(); ++g)
            for (int j = 0; j < nav->topLevelItem(g)->childCount(); ++j)
                if (nav->topLevelItem(g)->child(j)->data(0, Qt::ToolTipRole).toString().contains(QStringLiteral("Sen. II A"), Qt::CaseInsensitive))
                    sichtbar += nav->topLevelItem(g)->child(j)->isHidden() ? 0 : 1;
        pruefe(erwarteteTreffer > 0 && sichtbar == erwarteteTreffer, QStringLiteral("Filter „Sen. II A“ zeigt %1 von 87 Turnieren").arg(sichtbar));
        {
            // Tag- und Flächenfilter: einzeln und zusammen mit dem Textfilter.
            f.turnierFilter()->clear();
            auto zaehle = [&](auto passt) {
                int soll = 0, ist = 0;
                for (int i = 0; i < 87; ++i)
                    soll += passt(gross.turniere[static_cast<size_t>(i)]) ? 1 : 0;
                for (int g = 0; g < nav->topLevelItemCount(); ++g)
                    for (int j = 0; j < nav->topLevelItem(g)->childCount(); ++j)
                        ist += nav->topLevelItem(g)->child(j)->isHidden() ? 0 : 1;
                return std::pair{soll, ist};
            };
            QComboBox *tagBox = f.tagFilter();
            QComboBox *flBox = f.flaechenFilter();
            pruefe(tagBox && flBox && tagBox->count() == 3 && flBox->count() == 4,
                   QStringLiteral("Tag- und Flächenfilter bieten alle Tage und Flächen an"));
            tagBox->setCurrentIndex(tagBox->findData(QStringLiteral("2026-12-20")));
            auto [s1, i1] = zaehle([](const Turnier &t) { return t.datum == "2026-12-20"; });
            pruefe(s1 > 0 && s1 == i1, QStringLiteral("Tagfilter Sonntag zeigt %1 Turniere").arg(i1));
            flBox->setCurrentIndex(flBox->findData(2));
            auto [s2, i2] = zaehle([](const Turnier &t) { return t.datum == "2026-12-20" && t.flaecheId == 2; });
            pruefe(s2 > 0 && s2 == i2, QStringLiteral("Tag- und Flächenfilter zusammen zeigen %1 Turniere").arg(i2));
            f.turnierFilter()->setText(QStringLiteral("Latein"));
            auto [s3, i3] = zaehle([&](const Turnier &t) {
                return t.datum == "2026-12-20" && t.flaecheId == 2 && t.turnierart == "Latein";
            });
            pruefe(s3 == i3, QStringLiteral("Tag, Fläche und Text kombiniert zeigen %1 Turniere").arg(i3));
            tagBox->setCurrentIndex(0);
            auto [s4, i4] = zaehle([](const Turnier &t) { return t.flaecheId == 2 && t.turnierart == "Latein"; });
            pruefe(s4 == i4, QStringLiteral("Flächen- und Textfilter ohne Tag zeigen %1 Turniere").arg(i4));
            f.zeigeSeite(Seitenart::Turnier, 0); // Turnier 1 liegt auf Fläche A: Filter wird aufgehoben
            pruefe(f.turnierFilter()->text().isEmpty() && tagBox->currentIndex() == 0 && flBox->currentIndex() == 0,
                   QStringLiteral("Sprung zu einem weggefilterten Turnier hebt auch Tag- und Flächenfilter auf"));
        }
        f.turnierFilter()->setText(QStringLiteral("T80"));
        f.zeigeSeite(Seitenart::Startliste, 79);
        warte();
        pruefe(f.turnierfenster().size() == 1 && f.turnierfenster().first()->turnierIndex() == 79
                   && f.startlisteSeite()->isVisible(),
               QStringLiteral("Sprung in Startliste von Turnier 80: eigenes Fenster geöffnet"));
        f.turnierFilter()->setText(QStringLiteral("Latein"));
        f.zeigeSeite(Seitenart::Startliste, 0); // nicht im Filter: Filter wird aufgehoben
        pruefe(f.turnierFilter()->text().isEmpty() && f.turnierfenster().size() == 2
                   && f.turnierfenster().last()->turnierIndex() == 0,
               QStringLiteral("Sprung zu einem weggefilterten Turnier hebt den Filter auf"));
        f.zeigeSeite(Seitenart::Turniere);
        warte();
        pruefe(f.turniereSeite()->tabelle()->rowCount() == 87, QStringLiteral("Turniere-Seite listet 87 Turniere"));
        if (!bildPfad.isEmpty()) {
            foto(f, variante(QStringLiteral("turniere")));
            f.turnierFilter()->setText(QStringLiteral("Sen."));
            f.zeigeSeite(Seitenart::Flaechen);
            foto(f, variante(QStringLiteral("flaechen")));
            f.zeigeSeite(Seitenart::Panels);
            f.panelSeite()->waehlePanel(2);
            foto(f, variante(QStringLiteral("panels")));
            f.turnierFilter()->clear();
            f.zeigeSeite(Seitenart::Starter);
            f.starterSeite()->zeigeNachTurnieren(0);
            foto(f, variante(QStringLiteral("starter-turniere")));
            f.starterSeite()->zeigeAlle();
            f.zeigeSeite(Seitenart::Turnier, 1);
            f.turnierSeite()->reiter()->setCurrentIndex(1);
            emit f.turnierSeite()->panelKnopf()->menu()->aboutToShow();
            foto(f, variante(QStringLiteral("wr-panel")));
            f.turnierSeite()->reiter()->setCurrentIndex(0);
        }
        f.setzeVeranstaltung(demo);
        f.zeigeSeite(Seitenart::Runden, 0);
    }

    // Turnierfenster: zwei gleichzeitig, Änderungen in einem erreichen das andere und das Hauptfenster.
    {
        f.setzeVeranstaltung(demo);
        QMenu menue;
        f.fuelleOeffnenMenue(&menue);
        QStringList texte;
        for (QAction *x : menue.actions())
            texte << x->text();
        const QString alle = texte.join(QLatin1Char('|'));
        pruefe(alle.contains(QStringLiteral("✓   %1").arg(anzeigeTitel(demo.turniere[0], 0)))
                   && alle.contains(QStringLiteral("○   %1").arg(anzeigeTitel(demo.turniere[1], 1)))
                   && alle.contains(QStringLiteral("1 von 2 erledigt")),
               QStringLiteral("„Turnier öffnen“: Tag mit Zustand je Turnier (%1)").arg(alle.left(160)));
        TurnierFenster *a = f.oeffneTurnierfenster(0);
        TurnierFenster *b = f.oeffneTurnierfenster(1);
        if (b) // das Fenster beginnt im geführten Ablauf; der Abgleich hier prüft die Startliste
            b->reiter()->setCurrentWidget(b->startliste());
        warte();
        pruefe(a && b && a != b && f.oeffneTurnierfenster(0) == a && f.turnierfenster().size() == 2
                   && f.offeneTurniere()->count() == 2 && a->isVisible() && b->isVisible(),
               QStringLiteral("Zwei Turnierfenster offen; erneutes Öffnen holt das vorhandene nach vorne"));
        {
            // Je Runde ein Reiter mit Stand und Paarzahl; die Seite folgt dem Reiter und umgekehrt.
            auto texte = [&](TurnierFenster *x) {
                QStringList l;
                for (int i = 0; i < x->reiter()->count(); ++i)
                    if (x->reiter()->isTabVisible(i))
                        l << x->reiter()->tabText(i);
                return l.join(QLatin1Char('|'));
            };
            pruefe(texte(a) == QStringLiteral("Startliste|✓ Vorrunde (9)|✓ Endrunde (6)|Ergebnis")
                       && texte(b) == QStringLiteral("Startliste|○ Check-in|Runden|Ergebnis"),
                   QStringLiteral("Rundenreiter: je Runde einer, vor der ersten Runde nur „Runden“ (%1; %2)").arg(texte(a), texte(b)));
            a->reiter()->setCurrentIndex(2);
            const bool vr = a->runden()->aktuelleRunde() == 0 && a->runden()->isVisibleTo(a);
            a->reiter()->setCurrentIndex(3);
            const bool er = a->ablauf()->isVisibleTo(a) && !a->runden()->isVisibleTo(a); // hier steht das Turnier
            a->reiter()->setCurrentIndex(2);
            a->runden()->waehleRunde(1);
            QApplication::processEvents();
            pruefe(vr && er && a->reiter()->currentIndex() == 3 && a->ablauf()->isVisibleTo(a),
                   QStringLiteral("Rundenreiter: Reiter wählt die Runde, die Seite nimmt den Reiter mit, die laufende zeigt den Ablauf"));

            // Endrunde weg: ihr Reiter bleibt als geplante Runde stehen und verschwindet nicht.
            Turnier &t0 = const_cast<Turnier &>(f.veranstaltung().turniere[0]);
            const Turnier merk = t0;
            a->reiter()->setCurrentIndex(3);
            t0.runden.pop_back();
            t0.ablauf = {};
            a->aktualisiere();
            const bool mit = a->reiter()->currentIndex() == 2 && a->ablauf()->isVisibleTo(a); // zurück zur Vorrunde
            a->reiter()->setCurrentIndex(3);
            auto *hinweis = a->reiter()->currentWidget()->findChild<QLabel *>(QStringLiteral("rundeGeplant"));
            pruefe(mit && texte(a).contains(QStringLiteral("|● Vorrunde (9)|○ ")) && hinweis && hinweis->isVisibleTo(a)
                       && !a->runden()->isVisibleTo(a),
                   QStringLiteral("Rundenreiter: geplante Runde mit Hinweis statt Eingabe (%1)").arg(texte(a)));
            if (!bildPfad.isEmpty()) {
                warte();
                a->grab().save(variante(QStringLiteral("rundenreiter-geplant")));
            }
            t0.runden.clear();
            a->aktualisiere();
            QApplication::processEvents();
            pruefe(texte(a) == QStringLiteral("Startliste|○ Check-in|Runden|Ergebnis") && a->runden()->isVisibleTo(a) && a->runden()->aktuelleRunde() == -1,
                   QStringLiteral("Rundenreiter: ohne Runden wieder ein Reiter (%1)").arg(texte(a)));
            t0 = merk;
            a->aktualisiere();
            a->waehleReiter(0);
        }
        f.zeigeSeite(Seitenart::Ergebnis, 0);
        const bool vorher = f.ergebnisSeite()->ergebnis()->rowCount() > 0;
        a->waehleReiter(2);
        a->runden()->endrundeSeite()->leereTanz(0);
        const Runde *er = endrunde(f.veranstaltung().turniere[0]);
        bool leer = er != nullptr;
        for (const auto &zeile : er->wertungen[0])
            for (int x : zeile)
                leer = leer && x == 0;
        pruefe(vorher && leer && a->standText().contains(QStringLiteral("ER: 6")) && f.geaendert(),
               QStringLiteral("Wertung im Turnierfenster gelöscht: gemeinsames Modell, Stand „%1“").arg(a->standText()));
        pruefe(a->standFeld()->objectName() == QStringLiteral("turnierstand")
                   && a->standFeld()->property("zustand").toString() == QStringLiteral("laeuft")
                   && a->standText().startsWith(QStringLiteral("● läuft")),
               QStringLiteral("Turnierfenster: Zustand als farbiges Feld mit Zeichen (%1)").arg(a->standText()));
        f.abgleichen();
        a->reiter()->setCurrentWidget(a->ergebnis());
        pruefe(f.ergebnisSeite()->ergebnis()->rowCount() == 0 && a->ergebnis()->ergebnis()->rowCount() == 0
                   && b->turnierIndex() == 1 && b->startliste()->tabelle()->rowCount() == 5,
               QStringLiteral("Abgleich: Ergebnis im Hauptfenster und im Fenster leer, anderes Fenster unberührt"));
        f.zeigeSeite(Seitenart::Startliste, 1);
        f.startlisteSeite()->meldeStarter(3);
        f.abgleichen();
        pruefe(b->startliste()->tabelle()->rowCount() == 6,
               QStringLiteral("Meldung im Hauptfenster erscheint im Turnierfenster"));
        f.zeigeSeite(Seitenart::Turniere);
        f.turniereSeite()->verschiebe(0, 1);
        f.abgleichen();
        pruefe(a->turnierIndex() == 1 && b->turnierIndex() == 0 && a->titel() == anzeigeTitel(demo.turniere[0], 0),
               QStringLiteral("Umsortieren: Fenster behalten ihr Turnier"));
        f.turniereSeite()->verschiebe(1, -1);
        {
            // B24: Spalte „Stand“ mit Zeichen und Kurzstand; geöffnete Fenster mit Zeichen;
            // kein „+ Turnier“ mehr in der Navigation.
            f.abgleichen();
            f.turniereSeite()->zeige(-1);
            QTableWidget *tt = f.turniereSeite()->tabelle();
            const int sp = tt->columnCount() - 1;
            QTableWidgetItem *kopfSp = tt->horizontalHeaderItem(sp);
            QTableWidgetItem *z0 = tt->item(0, sp);
            const QString erwarteterStand = QString::fromUtf8(zustandText(turnierstand(f.veranstaltung().turniere[0]).zustand));
            bool offenMitZeichen = f.offeneTurniere()->count() > 0;
            for (int i = 0; i < f.offeneTurniere()->count(); ++i)
                offenMitZeichen &= !f.offeneTurniere()->item(i)->icon().isNull();
            bool plusDa = false;
            for (QPushButton *knopf : f.findChildren<QPushButton *>())
                plusDa |= knopf->text() == QStringLiteral("+ Turnier");
            pruefe(kopfSp && kopfSp->text() == QStringLiteral("Stand") && z0 && !z0->icon().isNull()
                       && z0->text().startsWith(erwarteterStand) && offenMitZeichen && !plusDa,
                   QStringLiteral("B24: Turniertabelle mit Spalte „Stand“ (%1), geöffnete Fenster mit Zeichen, "
                                  "kein „+ Turnier“").arg(z0 ? z0->text() : QString()));
        }
        if (!bildPfad.isEmpty()) {
            a->zeigeRunde(1);
            b->reiter()->setCurrentWidget(b->startliste());
            warte();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            warte();
            pruefe(a->grab().save(variante(QStringLiteral("turnierfenster"))),
                   QStringLiteral("Bildschirmfoto %1").arg(variante(QStringLiteral("turnierfenster"))));
            f.zeigeSeite(Seitenart::Veranstaltung);
            foto(f, variante(QStringLiteral("geoeffnete-turniere")));
        }
        f.turniereSeite()->loesche(1);
        f.abgleichen();
        warte();
        pruefe(f.turnierfenster().size() == 1 && f.turnierfenster().first() == a,
               QStringLiteral("Turnier gelöscht: sein Fenster schließt sich"));
        f.setzeVeranstaltung(demo);
        warte();
        pruefe(f.turnierfenster().isEmpty() && !f.offeneTurniere()->isVisible(),
               QStringLiteral("Neue Veranstaltung im Fenster: Turnierfenster geschlossen"));
        f.zeigeSeite(Seitenart::Runden, 0);
    }

    // Druck: drei Listen als PDF.
    for (Liste liste : {Liste::Startliste, Liste::Ergebnisliste, Liste::Wertungstabelle}) {
        const QString pdf = dir.filePath(listenName(liste) + QStringLiteral(".pdf"));
        QString fehler;
        const int seiten = f.schreibePdf(liste, 0, pdf, &fehler);
        pruefe(seiten > 0 && QFileInfo(pdf).size() > 0,
               QStringLiteral("PDF %1: %2 Seite(n), %3 Byte %4")
                   .arg(listenName(liste))
                   .arg(seiten)
                   .arg(QFileInfo(pdf).size())
                   .arg(fehler));
    }
    {
        Veranstaltung leer = demo;
        leer.turniere[0].runden.clear();
        f.setzeVeranstaltung(leer);
        QString fehler;
        pruefe(f.schreibePdf(Liste::Ergebnisliste, 0, dir.filePath(QStringLiteral("x.pdf")), &fehler) < 0
                   && !fehler.isEmpty(),
               QStringLiteral("Ohne Endrunde keine Ergebnisliste, Meldung: %1").arg(fehler));
        f.setzeVeranstaltung(demo);
        f.zeigeSeite(Seitenart::Runden, 0);
    }

    // Druck: jeder Weg führt in die Vorschau
    {
        QList<QList<Dokument>> vorschauen;
        vorschauAbfangen() = [&](const QList<Dokument> &d) { vorschauen << d; };
        druckoptionenAbfangen() = [](QDialog &) { return true; }; // Urkunden/Startnummern: Vorgaben übernehmen
        const Veranstaltung pd = druckDemo();
        f.setzeVeranstaltung(pd);
        f.zeigeSeite(Seitenart::Startliste, 0);
        warte();
        // Menü „Drucken“: alle Punkte
        QMenu *druckMenue = nullptr;
        for (QAction *a : f.menuBar()->actions())
            if (a->text().contains(QStringLiteral("Drucken")))
                druckMenue = a->menu();
        int punkte = 0, ohneVorschau = 0, nurMeldung = 0;
        if (druckMenue)
            for (QAction *a : druckMenue->actions()) {
                if (a->isSeparator() || a->text().isEmpty() || a->text().contains(QStringLiteral("Listen drucken"))
                    || a->text().contains(QStringLiteral("designer"))) // Gestaltung, keine Liste (designerselbsttest.cpp)
                    continue;
                ++punkte;
                const qsizetype vorher = vorschauen.size();
                QMessageBox *offen = nullptr;
                QTimer::singleShot(0, [&offen] {
                    for (QWidget *w : QApplication::topLevelWidgets())
                        if (auto *m = qobject_cast<QMessageBox *>(w); m && m->isVisible()) {
                            offen = m;
                            m->accept();
                        }
                });
                a->trigger();
                warte();
                if (vorschauen.size() == vorher && !offen)
                    ++ohneVorschau;
                // Stichrunden-Listen ohne angesetzte Stichrunde: Meldung statt Vorschau ist richtig.
                // Ebenso die AJS-Listen ohne Runde mit absoluter Wertung, der leere Zeitplan und die
                // errechnete Kombination, solange keine angelegt ist (errechneteKombinationTest).
                if (vorschauen.size() == vorher && offen
                    && (a->text().contains(QStringLiteral("Stichrunde")) || a->text().contains(QStringLiteral("AJS"))
                        || (a->text().contains(QStringLiteral("Zeitplan")) && f.veranstaltung().zeitplan.tage.empty())
                        || (a->text().contains(QStringLiteral("Errechnete Kombination")) && f.veranstaltung().errechneteKombinationen.empty())))
                    ++nurMeldung;
            }
        // Turnierlisten werden seit dem Turnierfenster-Umbau nur noch über
        // dessen eigenen Druckdialog angeboten. Im Hauptfenster bleiben hier
        // ausschließlich die veranstaltungsweiten Listen.
        const auto erwarteteListen = listenDerEbene(Ebene::Veranstaltung).size();
        pruefe(druckMenue && punkte == static_cast<int>(erwarteteListen) && ohneVorschau == 0
                   && vorschauen.size() + nurMeldung == static_cast<qsizetype>(erwarteteListen),
               QStringLiteral("Menü „Drucken“: alle %1 Listenpunkte öffnen die Vorschau (%2 Vorschauen, %3 ohne)")
                   .arg(punkte)
                   .arg(vorschauen.size())
                   .arg(ohneVorschau));
        bool keinDirektdruck = druckMenue != nullptr;
        if (druckMenue)
            for (QAction *a : druckMenue->actions())
                keinDirektdruck = keinDirektdruck && !a->text().startsWith(QStringLiteral("Als PDF"))
                                  && a->text() != QStringLiteral("Drucken …") && !a->menu();
        pruefe(keinDirektdruck, QStringLiteral("Kein Menüpunkt druckt oder speichert ohne Vorschau"));
        // Knöpfe auf den Seiten
        vorschauen.clear();
        int knoepfe = 0;
        for (Seitenart art : {Seitenart::Startliste, Seitenart::Ergebnis}) {
            f.zeigeSeite(art, 0);
            warte();
            for (QPushButton *b : f.findChildren<QPushButton *>())
                if (b->property("druckListe").isValid() && b->isVisible()) {
                    ++knoepfe;
                    b->click();
                    warte();
                }
        }
        pruefe(knoepfe == 3 && vorschauen.size() == 3 && !vorschauen.last().isEmpty()
                   && vorschauen.last().first().fehler.isEmpty(),
               QStringLiteral("Druckknöpfe der Seiten (%1) öffnen die Vorschau (%2)").arg(knoepfe).arg(vorschauen.size()));
        // Turnierfenster → Dialog mit vorgewähltem Turnier und Runde → Vorschau
        vorschauen.clear();
        TurnierFenster *tf = f.oeffneTurnierfenster(0);
        warte();
        tf->zeigeRunde(0);
        tf->druckKnopf()->click();
        warte();
        DruckDialog *dd = f.druckDialog();
        pruefe(dd && dd->auswahl().turnier() == 0 && dd->auswahl().runde() == 0
                   && dd->turnierListe()->count() == static_cast<int>(pd.turniere.size()) + 1
                   && dd->rundenListe()->item(0)->text() == QStringLiteral("Turnier gesamt"),
               QStringLiteral("Turnierfenster „Drucken …“: Dialog mit Turnier 1 und Vorrunde vorgewählt"));
        if (dd) {
            // Listenangebot der Vorrunde: alle 9 Rundenlisten verfügbar (mit Vorstellungsliste und ausgefüllten Zetteln)
            int an = 0;
            for (int i = 0; i < dd->listenListe()->rowCount(); ++i)
                an += (dd->listenListe()->item(i, 0)->flags() & Qt::ItemIsEnabled) ? 1 : 0;
            pruefe(dd->listenListe()->rowCount() == 9 && an == 9,
                   QStringLiteral("Vorrunde: %1 von %2 Listen verfügbar").arg(an).arg(dd->listenListe()->rowCount()));
            // Endrunde: Auslosungs- und Qualifikationslisten ausgegraut mit Grund
            dd->rundenListe()->setCurrentRow(2);
            int grau = 0;
            QString tip;
            for (int i = 0; i < dd->listenListe()->rowCount(); ++i)
                if (!(dd->listenListe()->item(i, 0)->flags() & Qt::ItemIsEnabled)) {
                    ++grau;
                    tip = dd->listenListe()->item(i, 0)->text().section(u'\n', 1);
                }
            pruefe(dd->auswahl().runde() == 1 && grau == 4 && !tip.isEmpty(),
                   QStringLiteral("Endrunde: 4 Listen ausgegraut, Grund unter dem Namen („%1“)").arg(tip));
            {
                // Der Stil „windows11“ lässt den Text einer Zelle weg, sobald in ihr ein Widget sitzt.
                QTableWidget *l = dd->listenListe();
                WieWindows11 stil;
                l->setStyle(&stil);
                const auto lesbar = [l] {
                    int n = 0;
                    for (int z = 0; z < l->rowCount(); ++z) {
                        l->scrollToItem(l->item(z, 0));
                        const QRect r = l->visualItemRect(l->item(z, 0)).adjusted(32, 3, -4, -3) & l->viewport()->rect();
                        const QImage zeile = l->viewport()->grab(r).toImage().convertToFormat(QImage::Format_Grayscale8);
                        int hell = 0, dunkel = 255;
                        for (int y = 0; y < zeile.height(); ++y)
                            for (int x = 0; x < zeile.width(); ++x) {
                                hell = std::max(hell, qGray(zeile.pixel(x, y)));
                                dunkel = std::min(dunkel, qGray(zeile.pixel(x, y)));
                            }
                        n += hell - dunkel > 80 ? 1 : 0;
                    }
                    return n;
                };
                const int mitGrund = lesbar();
                // Gegenprobe: Widget in der Zelle des Namens, der Fehler von früher.
                l->setCellWidget(0, 0, new QWidget);
                const int verdeckt = lesbar();
                l->removeCellWidget(0, 0);
                l->setStyle(nullptr);
                pruefe(mitGrund == l->rowCount() && verdeckt == mitGrund - 1,
                       QStringLiteral("Druckdialog: alle %1 Namen lesbar, auch wenn der Stil Text unter Widgets weglässt (%2, Gegenprobe %3)")
                           .arg(l->rowCount()).arg(mitGrund).arg(verdeckt));
            }
            // Mehrfachauswahl → ein Auftrag → Vorschau
            dd->rundenListe()->setCurrentRow(1);
            for (int i = 0; i < dd->listenListe()->rowCount(); ++i) {
                QTableWidgetItem *it = dd->listenListe()->item(i, 0);
                const Liste l = static_cast<Liste>(it->data(Qt::UserRole).toInt());
                if (l == Liste::Wertungsrichterzettel || l == Liste::AuslosungGruppen)
                    it->setCheckState(Qt::Checked);
            }
            dd->vorschauKnopf()->click();
            warte();
            pruefe(vorschauen.size() == 1 && vorschauen.first().size() == 2
                       && vorschauen.first()[0].liste == listenName(Liste::Wertungsrichterzettel)
                       && vorschauen.first()[0].runde == QStringLiteral("Vorrunde"),
                   QStringLiteral("Dialog: zwei angehakte Listen → ein Auftrag in die Vorschau"));
            {
                // Leertaste setzt den Haken, Doppelklick auf den Namen öffnet die Vorschau, Pfeil rechts bleibt beim Namen.
                QTableWidget *l = dd->listenListe();
                QTableWidgetItem *it = l->item(l->rowCount() - 1, 0);
                const auto taste = [l](int t) {
                    QKeyEvent an(QEvent::KeyPress, t, Qt::NoModifier, t == Qt::Key_Space ? QStringLiteral(" ") : QString());
                    QCoreApplication::sendEvent(l, &an);
                };
                l->setCurrentItem(it);
                taste(Qt::Key_Right);
                const bool beimNamen = l->currentItem() == it;
                const Qt::CheckState vorher = it->checkState();
                taste(Qt::Key_Space);
                const bool umgeschaltet = it->checkState() != vorher;
                taste(Qt::Key_Space);
                pruefe(beimNamen && umgeschaltet && it->checkState() == vorher,
                       QStringLiteral("Dialog: Haken mit der Leertaste setzen und wegnehmen"));
                vorschauen.clear();
                l->scrollToItem(it);
                const QPointF wo = l->visualItemRect(it).center();
                for (QEvent::Type art : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick, QEvent::MouseButtonRelease}) {
                    QMouseEvent e(art, wo, l->viewport()->mapToGlobal(wo), Qt::LeftButton,
                                  art == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(l->viewport(), &e);
                }
                warte();
                pruefe(vorschauen.size() == 1 && vorschauen.first().size() == 1
                           && vorschauen.first()[0].liste == listenName(static_cast<Liste>(it->data(Qt::UserRole).toInt())),
                       QStringLiteral("Dialog: Doppelklick auf den Namen öffnet nur diese Liste"));
            }
            // Knopf je Liste: nur diese Liste, unabhängig von den Haken
            vorschauen.clear();
            QPushButton *einzeln = dd->listenKnopf(Liste::QualifiziertePaare);
            if (einzeln)
                einzeln->click();
            warte();
            pruefe(einzeln && vorschauen.size() == 1 && vorschauen.first().size() == 1
                       && vorschauen.first()[0].liste == listenName(Liste::QualifiziertePaare),
                   QStringLiteral("Dialog: Knopf in der Zeile öffnet nur diese Liste"));
            if (!bildPfad.isEmpty())
                dd->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-druckdialog.png")));
            dd->rundenListe()->setCurrentRow(2);
            pruefe(dd->listenKnopf(Liste::AuslosungGruppen) && !dd->listenKnopf(Liste::AuslosungGruppen)->isEnabled()
                       && !dd->listenKnopf(Liste::AuslosungGruppen)->toolTip().isEmpty(),
                   QStringLiteral("Dialog: Knopf nicht verfügbarer Listen gesperrt, Grund im Tooltip"));
            if (!bildPfad.isEmpty())
                dd->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-druckdialog-endrunde.png")));
            // Veranstaltungsebene
            dd->turnierListe()->setCurrentRow(0);
            const int uebergreifend = static_cast<int>(listenDerEbene(Ebene::Veranstaltung).size()); // 11 mit Startgeld-Abrechnung
            pruefe(dd->auswahl().ebene() == Ebene::Veranstaltung && dd->listenListe()->rowCount() == uebergreifend
                       && dd->rundenListe()->count() == 0,
                   QStringLiteral("Dialog: Eintrag „Veranstaltung“ zeigt die %1 übergreifenden Listen").arg(uebergreifend));
            dd->close();
        }
        // Auswahl-Logik ohne Dialog: Auswahl → Angebot → PDF; Vorschau speichert PDF
        Druckauswahl wahl(pd);
        wahl.waehle(0, 0);
        wahl.setzeHaken(Liste::Wertungsrichterzettel, true);
        wahl.setzeHaken(Liste::Wertungen, true);
        wahl.setzeHaken(Liste::QualifiziertePaare, true);
        wahl.setzeAusrichtung(Ausrichtung::Quer);
        QString fehler;
        const QList<Dokument> docs = wahl.dokumente(&fehler);
        QTemporaryDir druckDir;
        const QString pdfPfad = druckDir.filePath(QStringLiteral("auswahl.pdf"));
        const int seiten = speicherePdf(docs, pdfPfad, &fehler);
        pruefe(docs.size() == 3 && docs[0].querformat && seiten >= 7 && QFileInfo(pdfPfad).size() > 1000,
               QStringLiteral("Druckauswahl ohne Dialog: 3 Listen quer → PDF mit %1 Seiten, %2 Byte %3")
                   .arg(seiten)
                   .arg(QFileInfo(pdfPfad).size())
                   .arg(fehler));
        wahl.waehle(0, 1);
        pruefe(!wahl.verfuegbar(Liste::AuslosungGruppen) && wahl.verfuegbar(Liste::Wertungen)
                   && wahl.gewaehlt() == QList<Liste>({Liste::Wertungsrichterzettel, Liste::Wertungen}),
               QStringLiteral("Druckauswahl Endrunde: Auslosungsliste nicht verfügbar, Haken nur auf verfügbaren"));
        {
            vorschauAbfangen() = nullptr;
            Vorschau v(docs, QStringLiteral("x.pdf"), druckDir.path(), &f);
            v.setzeQuer(false);
            const QString p2 = druckDir.filePath(QStringLiteral("vorschau.pdf"));
            const int hoch = v.speichereAls(p2);
            pruefe(!v.dokumente().first().querformat && hoch > 0 && hoch <= seiten && QFileInfo(p2).size() > 0,
                   QStringLiteral("Vorschau: Format umstellen und als PDF speichern"));
        }
        vorschauAbfangen() = nullptr;
        if (tf)
            tf->close();
        f.setzeVeranstaltung(demo);
        f.zeigeSeite(Seitenart::Runden, 0);
    }

    if (!bildPfad.isEmpty()) {
        // s und rs gehörten zum Turnierfenster, das oben mit tf->close() geschlossen wurde
        // (WA_DeleteOnClose): beide sind gelöscht (mit QPointer nachgewiesen) und werden hier
        // aus dem neu geöffneten Fenster geholt. Vorher Absturz mit --bildschirmfoto.
        f.zeigeSeite(Seitenart::Runden, 0);
        s = f.endrundeSeite();
        rs = f.rundenSeite();
        s->taenze()->setCurrentIndex(0);
        foto(f, bildPfad);
        rs->waehleRunde(0);
        rs->kreuzTaenze()->setCurrentIndex(0);
        foto(f, variante(QStringLiteral("kreuzrunde")));
        f.zeigeSeite(Seitenart::Ergebnis, 0);
        foto(f, variante(QStringLiteral("ergebnis")));
        f.zeigeSeite(Seitenart::Turnier, 0);
        f.turnierSeite()->reiter()->setCurrentIndex(0);
        foto(f, variante(QStringLiteral("turnier")));
        f.zeigeSeite(Seitenart::Startliste, 0);
        foto(f, variante(QStringLiteral("startliste")));
        f.zeigeSeite(Seitenart::Veranstaltung);
        foto(f, variante(QStringLiteral("veranstaltung")));
        f.zeigeSeite(Seitenart::Starter);
        f.starterSeite()->waehleStarter(1);
        foto(f, variante(QStringLiteral("starter")));
        f.zeigeSeite(Seitenart::Wertungsrichter);
        foto(f, variante(QStringLiteral("wertungsrichter")));
        f.zeigeSeite(Seitenart::Turnier, 1);
        f.turnierSeite()->reiter()->setCurrentIndex(1);
        foto(f, variante(QStringLiteral("wr-zuteilung")));
        f.turnierSeite()->reiter()->setCurrentIndex(2);
        foto(f, variante(QStringLiteral("turnierleitung")));
        f.turnierSeite()->reiter()->setCurrentIndex(0);
    }

    designerSelbsttest(f, druckDemo(), bildPfad, [](bool ok, const QString &was) { pruefe(ok, was); }); // Designer
    sicherungTest(f); // R13
    netzSelbsttest(f, [](bool ok, const QString &was) { pruefe(ok, was); }); // Mehrplatz 2a (netzselbsttest.cpp)
    ablaufDtvEinzelTest(f, [](bool ok, const QString &was) { pruefe(ok, was); }); // ganze Turnierabläufe
    ablaufDtvKombiniertTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
    ablaufWdsfEinzelTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
    ablaufDtvFormationTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });
    ablaufWdsfFormationTest(f, [](bool ok, const QString &was) { pruefe(ok, was); });

    qInfo("Selbsttest: %s", fehlerzahl ? "FEHLGESCHLAGEN" : "bestanden");
    if (druckSpracheVorher.isValid())
        QSettings().setValue(QStringLiteral("druck/sprache"), druckSpracheVorher);
    else
        QSettings().remove(QStringLiteral("druck/sprache"));
    return fehlerzahl ? 1 : 0;
}

Veranstaltung druckDemo()
{
    Veranstaltung v = demoVeranstaltung();
    Turnier &t = v.turniere[0];
    Runde &vr = t.runden[0];
    vr.auslosung.gruppen = loseGruppen(vr.startnummern, static_cast<int>(effektiveTaenze(t, vr).size()), 2, 42);
    vr.auslosung.herkunft = Losherkunft::Ausgelost;
    vr.auslosung.startwert = 42;
    vr.auslosung.zeitpunkt = "2026-12-19T09:40:00";
    // Erfundene Kennungen für die Beispiel-Ausdrucke: Turnierkürzel
    // (Wasserzeichen), Turniernummer und Verbands-IDs (Kennzeile der WR-Zettel),
    // zweibuchstabige WR-Kürzel wie veranstaltungsweit vergeben.
    t.kuerzel = "HC";
    t.turnierNummer = "990001";
    for (std::size_t i = 0; i < v.wertungsrichter.size(); ++i) {
        Wertungsrichter &w = v.wertungsrichter[i];
        w.kennung = std::string(1, char('A' + i)) + std::string(1, char('M' + i));
        w.verbandsId = "WR-" + std::to_string(90001 + i);
    }
    Panel p;
    p.id = 1;
    p.name = "Panel Vormittag";
    for (std::size_t i = 0; i < v.wertungsrichter.size() && i < 5; ++i)
        p.wertungsrichterIds.push_back(v.wertungsrichter[i].id);
    v.panels.push_back(p);
    return v;
}

int schreibeDruckBeispiele(const QString &ordner, QStringList *bericht)
{
    const Veranstaltung v = druckDemo();
    QDir().mkpath(ordner);
    const QDir dir(ordner);
    int fehler = 0;
    auto schreibe = [&](const Druckauftrag &a, const QString &datei) {
        Dokument d = erzeuge(v, a);
        if (!d.fehler.isEmpty()) {
            if (bericht)
                *bericht << QStringLiteral("nicht verfügbar: %1 – %2").arg(datei, d.fehler);
            return;
        }
        d.druckzeit = QStringLiteral("19.12.2026 18:00");
        QString meldung;
        const int seiten = speicherePdf(d, dir.filePath(datei + QStringLiteral(".pdf")), &meldung);
        if (seiten < 0)
            ++fehler;
        if (bericht)
            *bericht << QStringLiteral("%1.pdf: %2 Seite(n)%3").arg(datei).arg(seiten).arg(meldung);
    };
    const Turnier &t = v.turniere[0];
    int kreuzrunde = -1, endrunde_ = -1;
    for (std::size_t i = 0; i < t.runden.size(); ++i)
        (istPlatzierungsrunde(t.runden[i]) ? endrunde_ : kreuzrunde) = static_cast<int>(i);
    for (const Listeneintrag &e : listenkatalog()) {
        Druckauftrag a;
        a.liste = e.liste;
        a.turnierIndex = e.ebene == Ebene::Veranstaltung ? -1 : 0;
        if (e.ebene != Ebene::Runde) {
            schreibe(a, e.kennung);
        } else if (e.liste == Liste::Wertungsrichterzettel || e.liste == Liste::Wertungen
                   || e.liste == Liste::AusgefuellteZettel) {
            a.rundenIndex = kreuzrunde;
            schreibe(a, e.kennung + QStringLiteral("-kreuzrunde"));
            a.rundenIndex = endrunde_;
            schreibe(a, e.kennung + QStringLiteral("-endrunde"));
        } else {
            a.rundenIndex = kreuzrunde;
            schreibe(a, e.kennung);
        }
    }
    return fehler;
}

int schreibeUebersichtFotos(Hauptfenster &f, const QString &ordner)
{
    QDir().mkpath(ordner);
    // Zwei Tage, drei Flächen, 24 Turniere mit erzeugten Meldungen; Tag 1 = heute.
    Veranstaltung v = grossVeranstaltung();
    v.titel = "Herbstpokal Musterstadt 2026";
    const QDate heute = QDate::currentDate();
    v.turniere.erase(v.turniere.begin(), v.turniere.begin() + 2);
    v.turniere.resize(24);
    const char *const vereine[] = {"TSC Blau-Gold Musterstadt", "Grün-Gold-Club Nordheim", "TC Rot-Weiß Lindenau",
                                   "Tanzsportclub Am See", "TSZ Weststadt", "Casino Blau-Weiß"};
    const char *const namen[] = {"Berger", "Keller", "Brandner", "Sommer", "Albrecht", "Winter", "Frank", "Roth", "Seidel", "Wolff"};
    v.starter.clear();
    for (int i = 0; i < 140; ++i) {
        Starter s;
        s.id = i + 1;
        s.globaleNummer = 101 + i;
        s.partner.nachname = namen[i % 10];
        s.partnerin.nachname = namen[(i / 10 + 3) % 10];
        s.verein.name = vereine[(i * i + i / 3) % 6];
        v.starter.push_back(s);
    }
    int paar = 0;
    for (int i = 0; i < 24; ++i) {
        Turnier &t = v.turniere[static_cast<size_t>(i)];
        const bool tag2 = i >= 13;
        const int minuten = 10 * 60 + ((tag2 ? i - 13 : i) / 3) * 75;
        t.titel = t.startgruppe + " " + t.startklasse + " " + t.turnierart;
        t.datum = heute.addDays(tag2 ? 1 : 0).toString(Qt::ISODate).toStdString();
        t.uhrzeit = QStringLiteral("%1:%2").arg(minuten / 60, 2, 10, QLatin1Char('0')).arg(minuten % 60, 2, 10, QLatin1Char('0')).toStdString();
        t.flaecheId = 1 + (tag2 ? i - 13 : i) % 3;
        t.runden.clear();
        t.ablauf = {};
        t.startgeld = 1500;
        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        t.rollen.turnierleiterId = 1;
        const int feld = 6 + (i * 7) % 15;
        for (int n = 0; n < feld; ++n, ++paar) {
            Meldung m;
            m.starterId = 1 + paar % 140;
            m.startnummer = 100 + m.starterId;
            t.meldungen.push_back(m);
        }
    }
    v.datumVon = heute.addDays(12).toString(Qt::ISODate).toStdString();
    const auto bild = [&](const char *name) {
        warteMs(700);
        return f.grab().save(QDir(ordner).filePath(QString::fromLatin1(name) + QStringLiteral(".png")));
    };
    bool ok = true;
    // Vorbereitung: einige Angaben fehlen noch.
    Veranstaltung vor = v;
    for (int i : {7, 11, 15, 19, 22})
        vor.turniere[static_cast<size_t>(i)].wertungsrichterIds.clear();
    for (int i : {15, 22})
        vor.turniere[static_cast<size_t>(i)].flaecheId = 0;
    for (Turnier &t : vor.turniere) {
        const qint64 plus = 12;
        t.datum = QDate::fromString(QString::fromStdString(t.datum), Qt::ISODate).addDays(plus).toString(Qt::ISODate).toStdString();
    }
    vor.turniere[20].meldungen.clear();
    f.resize(1360, 860);
    f.uebersichtSeite()->setzeJetzt(QDateTime(heute, QTime(18, 5)));
    f.setzeVeranstaltung(vor);
    ok = bild("1-vorbereitung") && ok;
    // Turniertag, 13:58 Uhr.
    v.datumVon = heute.toString(Qt::ISODate).toStdString();
    for (int i = 0; i < 13; ++i) {
        Turnier &t = v.turniere[static_cast<size_t>(i)];
        const int da = i < 9 ? 100 : i < 12 ? 70 - 20 * (i - 9) : 0;
        for (size_t n = 0; n < t.meldungen.size(); ++n)
            if (static_cast<int>(n * 100 / t.meldungen.size()) < da)
                t.meldungen[n].anwesenheit = Anwesenheit::Anwesend;
        if (i % 4 == 1)
            t.meldungen.back().status = Meldestatus::Nachgemeldet;
        if (i < 9) {
            t.ablauf.zustand = i < 6 ? Ablaufzustand::Abgeschlossen : Ablaufzustand::Laeuft;
            t.ablauf.beginn = QDateTime(heute, QTime::fromString(QString::fromStdString(t.uhrzeit), QStringLiteral("HH:mm")))
                                  .addSecs(60 * (4 + 2 * i)).toString(Qt::ISODate).toStdString();
        }
        if (i >= 6 && i < 9) {
            Runde r;
            r.art = i == 6 ? Rundenart::Endrunde : Rundenart::Vorrunde;
            for (size_t n = 0; n < (i == 6 ? std::min<size_t>(6, t.meldungen.size()) : t.meldungen.size()); ++n)
                r.startnummern.push_back(t.meldungen[n].startnummer);
            r.zuQualifizieren = i == 6 ? 0 : 6;
            for (int wr = 1; wr <= (i == 6 ? 3 : i == 7 ? 5 : 1); ++wr)
                r.erfassteZettel.push_back(wr);
            t.runden.push_back(r);
        }
    }
    f.uebersichtSeite()->setzeJetzt(QDateTime(heute, QTime(13, 58)));
    f.setzeVeranstaltung(v);
    ok = bild("2-turniertag") && ok;
    f.flaechenFilter()->setCurrentIndex(1);
    ok = bild("3-turniertag-flaeche-a") && ok;
    f.flaechenFilter()->setCurrentIndex(0);
    f.tagFilter()->setCurrentIndex(2);
    ok = bild("4-turniertag-anderer-tag") && ok;
    f.tagFilter()->setCurrentIndex(0);
    f.zeigeSeite(Seitenart::Wertungsrichter);
    ok = bild("5-stammdaten-aufgeklappt") && ok;
    // Zeitplan: alles eingeplant, veröffentlicht, danach eine Fläche später begonnen.
    f.setzeVeranstaltung(vor);
    f.zeigeSeite(Seitenart::Zeitplan);
    ZeitplanSeite *zp = f.zeitplanSeite();
    ok = bild("6-zeitplan-leer") && ok;
    zp->planeAlleEin();
    zp->setzeRueckfrage([](const QString &, const QString &) { return true; });
    zp->veroeffentliche();
    zp->tabelle()->item(0, 0)->setText(QStringLiteral("10:20"));
    ok = bild("7-zeitplan") && ok;
    zp->zeigeRegeln();
    QApplication::processEvents();
    ok = zp->regelliste()->window()->grab().save(QDir(ordner).filePath(QStringLiteral("7b-zeitplan-regeln.png"))) && ok;
    zp->regelliste()->window()->close();
    zp->setzeRueckfrage([](const QString &, const QString &t) { qInfo().noquote() << t; return true; });
    if (zp->optimiere())
        ok = bild("7c-zeitplan-optimiert") && ok;
    {
        // Turniertag, 13:20 Uhr: veröffentlicht, die ersten Turniere getanzt, jede Fläche anders verspätet.
        Veranstaltung w = v;
        for (Turnier &t : w.turniere) {
            t.runden.clear();
            t.ablauf = {};
        }
        for (const Turnier &t : std::vector<Turnier>(w.turniere))
            planeTurnierEin(w, t.id, t.datum, t.flaecheId);
        veroeffentlicheZeitplan(w, heute.toString(Qt::ISODate).toStdString() + "T08:00:00");
        const Zeitplanrechnung plan = berechneZeitplan(w);
        const std::string uhr = QDateTime(heute, QTime(13, 20)).toString(Qt::ISODate).toStdString();
        auto spaeter = [](const std::string &iso, int minuten) {
            return QDateTime::fromString(QString::fromStdString(iso), Qt::ISODate).addSecs(60 * minuten).toString(Qt::ISODate).toStdString();
        };
        const auto tage = w.zeitplan.tage;
        for (const Zeitplantag &tag : tage) {
            const int minuten = tag.flaecheId == 1 ? 3 : tag.flaecheId == 2 ? 14 : -6;
            for (const Zeitplanposition &p : tag.positionen) {
                const Planzeit &z = *plan.zeit(p.id);
                if (p.art != Positionsart::Runde || spaeter(z.start, minuten) >= uhr)
                    continue;
                Turnier &t = *std::ranges::find(w.turniere, p.turnierId, &Turnier::id);
                Runde r;
                r.art = p.runde == "endrunde" ? Rundenart::Endrunde : p.runde == "vorrunde" ? Rundenart::Vorrunde : Rundenart::Zwischenrunde;
                for (int n = 0; n < z.paare; ++n)
                    r.startnummern.push_back(t.meldungen[static_cast<size_t>(n)].startnummer);
                r.zuQualifizieren = r.art == Rundenart::Endrunde ? 0 : std::max(6, z.paare / 2);
                if (p.turnierId % 3 != 0) // bei jedem dritten Turnier Knopf vergessen
                    r.istzeiten = {{spaeter(z.start, minuten), {}, false}};
                if (spaeter(z.ende, minuten) < uhr)
                    r.beendet = spaeter(z.ende, minuten);
                t.runden.push_back(r);
                t.ablauf.zustand = Ablaufzustand::Laeuft;
            }
        }
        zp->setzeUhr([uhr] { return uhr; });
        f.uebersichtSeite()->setzeJetzt(QDateTime(heute, QTime(13, 20)));
        f.setzeVeranstaltung(w);
        f.zeigeSeite(Seitenart::Zeitplan);
        ok = bild("12-zeitplan-turniertag") && ok;
        f.zeigeSeite(Seitenart::Uebersicht);
        ok = bild("13-uebersicht-mit-zeitplan") && ok;
        zp->setzeUhr({});
        f.setzeVeranstaltung(vor);
        zp->planeAlleEin();
    }
    {
        const Veranstaltung &pv = f.veranstaltung();
        const Zeitplanposition &pp = pv.zeitplan.tage.front().positionen.at(2);
        auto zeige = [&](QDialog &dlg, const char *name) {
            dlg.show();
            QApplication::processEvents();
            return dlg.grab().save(QDir(ordner).filePath(QString::fromLatin1(name)));
        };
        PositionDialog a(pv, pp, QStringLiteral("Kin. D Standard, Endrunde"), &f);
        Zeitplanposition frei = pv.zeitplan.tage.front().positionen.at(1);
        PositionDialog b(pv, frei, QStringLiteral("Pause"), &f);
        ZeitvorgabenDialog c(pv, 0, {}, &f);
        ZeitvorgabenDialog e(pv, pp.turnierId, QStringLiteral("Kin. D Standard"), &f);
        ok = zeige(a, "8-position.png") && zeige(b, "9-freier-block.png") && zeige(c, "10-vorgaben.png")
             && zeige(e, "11-vorgaben-turnier.png") && ok;
        Veranstaltung mit = pv;
        mit.zeitplan.hinweise = {{"Eintanzen Fläche B ab 14 Uhr", "Practice on floor B from 14:00", mit.datumVon + "T14:00:00"}};
        DisplaysDialog g(mit, QStringLiteral("http://192.168.1.10:8090"), {}, &f);
        ok = zeige(g, "14-displays.png") && ok;
    }
    return ok ? 0 : 1;
}

} // namespace tz
