// Selbsttest-Schritt Papierzettel (2026-12-25): tippt Zettel wie das
// Turnierbüro, Taste für Taste an das Feld mit dem Tastenfokus. So fällt auf,
// wenn der Fokus verloren geht, ein Griff zur Maus nötig wird oder die
// Reihenfolge am Bildschirm nicht zum gedruckten Zettel passt.
#include "ablaufseite.h"
#include "demo.h"
#include "druckdialog.h"
#include "druckoptionen.h"
#include "expertenmodus.h"
#include "druck/druck.h"
#include "hauptfenster.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "kern/regelfassung.h"
#include "runden.h"
#include "server/webserver.h"
#include "systemfarben.h"
#include "tanzmaske.h"
#include "turnierfenster.h"
#include "vorschau.h"
#include "zettelleiste.h"

#include <QSettings>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QDir>
#include <QKeyEvent>
#include <QPrinter>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRadioButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTableWidget>
#include <QTimer>
#include <QToolTip>
#include <qpa/qwindowsysteminterface.h>

#include <algorithm>
#include <functional>
#include <random>
#include <tuple>

namespace tz {

namespace {

void druecke(QWidget *fenster, int key, const QString &text = QString(), Qt::KeyboardModifiers mod = Qt::NoModifier,
             bool wiederholt = false)
{
    if (QWidget *w = fenster->focusWidget()) {
        QKeyEvent e(QEvent::KeyPress, key, mod, text, wiederholt);
        QApplication::sendEvent(w, &e);
    }
}

void ziffer(QWidget *fenster, int z)
{
    druecke(fenster, Qt::Key_0 + z, QString::number(z), Qt::KeypadModifier);
}

void eingabe(QWidget *fenster, Qt::KeyboardModifiers mod = Qt::KeypadModifier)
{
    druecke(fenster, Qt::Key_Enter, QStringLiteral("\r"), mod);
}

void warte() // länger als die Sperren gegen doppeltes Drücken
{
    QElapsedTimer u;
    u.start();
    while (u.elapsed() < 550)
        QApplication::processEvents(QEventLoop::AllEvents, 20);
}

// Eingabe nach jedem Tanz und Kreuzsummen je Wertungsrichter (tanzmaske.h), Taste für Taste.
void maskenTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    qInfo("Eingabemasken tippen");
    constexpr int paare = 9;
    TurnierFenster *tf = nullptr;
    auto bild = [&](const QString &name) {
        if (bildPfad.isEmpty())
            return;
        QApplication::processEvents();
        tf->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("maske-%1.png").arg(name)));
    };
    auto turnier = [&f]() -> const Turnier & { return f.veranstaltung().turniere.front(); };
    auto oeffne = [&]() -> AblaufSeite * { // neue Veranstaltung, Vorrunde ausgelost
        Veranstaltung v = demoVeranstaltung();
        v.turniere.resize(1);
        Turnier &t = v.turniere.front();
        t.runden.clear();
        t.meldungen.clear();
        t.ablauf = {};
        t.turnierform = "OT";
        for (int i = 0; i < paare; ++i) {
            Meldung m;
            m.starterId = v.starter[static_cast<std::size_t>(i)].id;
            m.startnummer = 101 + i;
            t.meldungen.push_back(m);
        }
        f.setzeVeranstaltung(v);
        tf = f.oeffneTurnierfenster(0);
        tf->resize(1280, 760);
        AblaufSeite *a = tf->ablauf();
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
        a->setzeMeldung([](const QString &, const QString &text) { qInfo("Ablauf: %s", qPrintable(text)); });
        a->setzeUhr([] { return std::string("2026-12-19T10:00:00"); });
        a->weiter();
        a->alleAnwesend();
        a->weiter();
        a->lose(2);
        return a;
    };
    auto stelle = [](AblaufSeite *a, Eingabeart art, Eingabemaske maske) {
        const int i = a->eingabeIndex(art, maske);
        a->eingabeart()->setCurrentIndex(i);
        emit a->eingabeart()->activated(i);
        return i >= 0;
    };
    auto zahl = [&](int n) {
        for (const QChar c : QString::number(n))
            if (auto *feld = qobject_cast<QLineEdit *>(tf->focusWidget()))
                feld->insert(c);
            else
                ziffer(tf, c.digitValue());
    };

    // --- Kreuze nach jedem Tanz -----------------------------------------------
    AblaufSeite *a = oeffne();
    const bool waehlbar = stelle(a, Eingabeart::Einzelkreuze, Eingabemaske::Tanz);
    pruefe(waehlbar && a->weiter() && turnier().ablauf.schritt == Ablaufschritt::Wertung && a->tanzmaske()->isVisibleTo(a),
           QStringLiteral("Eingabemasken: Kreuze nach jedem Tanz gewählt, Maske offen"));
    if (turnier().ablauf.schritt != Ablaufschritt::Wertung)
        return;
    Tanzmaske *m = a->tanzmaske();
    MaskenTabelle *z = m->tabelle();
    auto runde = [&]() -> const Runde & { return turnier().runden[static_cast<std::size_t>(turnier().ablauf.runde)]; };
    const int nt = static_cast<int>(effektiveTaenze(turnier(), runde()).size()), nw = static_cast<int>(effektiveWertungsrichter(turnier(), runde()).size());
    const int soll = runde().zuQualifizieren;
    auto wert = [&](int d, int p, int w) { return runde().wertungen[static_cast<std::size_t>(d)][static_cast<std::size_t>(p)][static_cast<std::size_t>(w)]; };
    auto id = [&](int w) { return effektiveWertungsrichter(turnier(), runde())[static_cast<std::size_t>(w)]; };
    auto zustand = [&](int w, int d) { return tanzzettelzustand(turnier(), runde(), id(w), d); };

    const bool fokus = tf->focusWidget() == m->schnelleingabe();
    warte();
    eingabe(tf); // leerer Zettel wird nicht übernommen
    const bool leer = zustand(0, 0) == Zettelzustand::Offen && m->richter() == 0;
    zahl(999);
    eingabe(tf);
    const bool unbekannt = m->stand()->text().contains(QStringLiteral("999")) && m->schnelleingabe()->text().isEmpty();
    zahl(103);
    eingabe(tf);
    const bool gesetzt = wert(0, 2, 0) == 1;
    zahl(103);
    eingabe(tf);
    pruefe(fokus && leer && unbekannt && gesetzt && wert(0, 2, 0) == 0,
           QStringLiteral("Eingabemasken: Schnelleingabe setzt und löscht das Kreuz, meldet fremde Nummern und übernimmt keinen leeren Zettel"));
    for (int p = 0; p < soll - 1; ++p) { // ein Kreuz zu wenig
        zahl(101 + p);
        eingabe(tf);
    }
    eingabe(tf);
    const bool haelt = zustand(0, 0) == Zettelzustand::Offen && m->richter() == 0 && m->stand()->text().contains(QStringLiteral("statt"))
                       && m->stand()->objectName() == QStringLiteral("warnung");
    bild(QStringLiteral("kreuze-abweichung"));
    zahl(101 + soll - 1);
    eingabe(tf);
    eingabe(tf);
    eingabe(tf); // doppelt gedrückt
    pruefe(haelt && zustand(0, 0) == Zettelzustand::Fertig && m->richter() == 1 && z->item(paare - 1, 0)->text() == QStringLiteral("–")
               && tf->focusWidget() == m->schnelleingabe(),
           QStringLiteral("Eingabemasken: falsche Kreuzzahl hält an, der volle Zettel geht mit leerer Eingabe zum nächsten Wertungsrichter"));

    // Zweiter Zettel: Zeile für Zeile mit dem Ziffernblock, beginnend aus der Schnelleingabe.
    warte();
    druecke(tf, Qt::Key_Plus, QStringLiteral("+"), Qt::KeypadModifier);
    const bool tabelle = tf->focusWidget() == z && z->currentRow() == 1 && wert(0, 0, 1) == 1;
    druecke(tf, Qt::Key_Minus, QStringLiteral("-"), Qt::KeypadModifier);
    const bool strich = z->item(1, 1)->text() == QStringLiteral("–") && z->currentRow() == 2;
    druecke(tf, Qt::Key_Backspace);
    druecke(tf, Qt::Key_Asterisk, QStringLiteral("*"), Qt::KeypadModifier);
    const bool stern = wert(0, 1, 1) == 1;
    for (int p = 2; p < paare; ++p)
        ziffer(tf, p < soll ? 1 : 0);
    bild(QStringLiteral("kreuze"));
    eingabe(tf);
    pruefe(tabelle && strich && stern && zustand(1, 0) == Zettelzustand::Fertig && m->richter() == 2 % nw && tf->focusWidget() == z,
           QStringLiteral("Eingabemasken: Kreuz und Strich feldweise getippt, danach nächster Wertungsrichter"));
    // Der Rest des Tanzes, danach geht es von selbst in den nächsten; der letzte Zettel führt zu „Weiter“.
    bool folge = true;
    for (int d = 0; d < nt; ++d)
        for (int w = d == 0 ? 2 : 0; w < nw; ++w) {
            folge = folge && m->tanz() == d && m->richter() == w;
            for (int p = 0; p < paare; ++p)
                ziffer(tf, p < soll ? 1 : 0);
            warte();
            eingabe(tf);
        }
    pruefe(folge && runde().erfassteZettel.size() == static_cast<std::size_t>(nw) && runde().erfassteTanzzettel.empty()
               && a->weiterKnopf()->isEnabled() && tf->focusWidget() == a->weiterKnopf(),
           QStringLiteral("Eingabemasken: Tanz für Tanz bis „Weiter“, alle Zettel gelten als erfasst"));
    a->weiter();
    a->waehleSchnitt(soll);
    a->weiter();
    pruefe(turnier().ablauf.schritt == Ablaufschritt::Rundenermittlung && turnier().ablauf.runde == 1 && runde().maske == Eingabemaske::Tanz,
           QStringLiteral("Eingabemasken: die Endrunde folgt der Eingabe nach jedem Tanz"));
    if (turnier().ablauf.runde != 1)
        return;

    // --- Endrunde, offen: Paar für Paar ---------------------------------------
    const bool offen = stelle(a, Eingabeart::Einzelkreuze, Eingabemaske::TanzOffen);
    bild(QStringLiteral("runde"));
    a->weiter();
    const int n = static_cast<int>(runde().startnummern.size());
    bool quer = offen && tf->focusWidget() == z;
    for (int p = 0; p < n; ++p)
        for (int w = 0; w < nw; ++w) {
            quer = quer && z->currentRow() == p && z->currentColumn() == w;
            ziffer(tf, (p + (w == 0 ? 1 : 0)) % n + 1); // A wertet anders als die übrigen
        }
    bild(QStringLiteral("endrunde-offen"));
    const Tanzrechnung x = rechneTanz(turnier(), runde(), 0);
    pruefe(quer && tanzzustand(turnier(), runde(), 0) == Zettelzustand::Fertig && x.plaetze.size() == static_cast<std::size_t>(n) && x.plaetze.front() == 1
               && z->item(0, nw + n)->text() == QStringLiteral("1") && z->item(0, nw + n + 1)->text() == QStringLiteral("1"),
           QStringLiteral("Eingabemasken: offene Wertung läuft Paar für Paar, Platz und Summe stehen daneben"));
    const Hindernis stand = weiterHindernis(f.veranstaltung(), turnier(), {});
    pruefe(QString::fromStdString(stand.text).startsWith(QStringLiteral("1 von %1 Tänzen erfasst").arg(nt)) && m->stand()->objectName() == QStringLiteral("hinweis"),
           QStringLiteral("Eingabemasken: der Stand oben zählt fertige Tänze (%1)").arg(QString::fromStdString(stand.text)));
    eingabe(tf);
    pruefe(m->tanz() == (nt > 1 ? 1 : 0), QStringLiteral("Eingabemasken: Eingabe nach dem letzten Feld öffnet den nächsten Tanz"));

    // --- verdeckt: Zettel für Zettel, doppelter Platz ---------------------------
    a->zurueck();
    stelle(a, Eingabeart::Einzelkreuze, Eingabemaske::Tanz);
    const bool behalten = tanzzustand(turnier(), runde(), 0) == Zettelzustand::Fertig;
    a->weiter();
    bool runter = m->tanz() == 1;
    for (int d = 1; d < nt; ++d)
        for (int w = 0; w < nw; ++w)
            for (int p = 0; p < n; ++p) {
                runter = runter && m->tanz() == d && z->currentRow() == p && z->currentColumn() == w;
                ziffer(tf, d == 1 && w == 0 && p == 1 ? 1 : p + 1); // Zettel A: Platz 1 doppelt
                if (p == n - 1 && w == nw - 1) {
                    warte();
                    eingabe(tf);
                    if (d == 1) {
                        const bool steht = m->tanz() == 1 && z->currentColumn() == 0 && m->stand()->text().contains(QStringLiteral("doppelt"));
                        bild(QStringLiteral("endrunde-doppelt"));
                        z->setCurrentCell(1, 0);
                        ziffer(tf, 2);
                        pruefe(steht && tanzzustand(turnier(), runde(), 1) == Zettelzustand::Fertig,
                               QStringLiteral("Eingabemasken: doppelter Platz hält den Tanz an und ist nach der Berichtigung erledigt"));
                        eingabe(tf);
                    }
                }
            }
    pruefe(behalten && runter, QStringLiteral("Eingabemasken: verdeckte Wertung läuft Zettel für Zettel, Umstellen behält die Plätze"));
    pruefe(a->weiterKnopf()->isEnabled() && tf->focusWidget() == a->weiterKnopf(), QStringLiteral("Eingabemasken: Endrunde vollständig, Fokus auf „Weiter“"));
    // Ziffer außerhalb der Plätze und Nur-Ansicht ändern nichts.
    m->waehleTanz(0);
    const int vorher = wert(0, 0, 0);
    ziffer(tf, 9);
    const bool ungueltig = n < 9 && wert(0, 0, 0) == vorher && z->currentRow() == 0;
    a->setzeNurAnsicht(true);
    ziffer(tf, vorher == 1 ? 2 : 1);
    a->setzeNurAnsicht(false);
    pruefe(ungueltig && wert(0, 0, 0) == vorher, QStringLiteral("Eingabemasken: unmöglicher Platz und Nur Ansicht tragen nichts ein"));
    pruefe(tf->minimumSizeHint().height() <= 760, QStringLiteral("Eingabemasken: passt auf ein Notebook (Mindesthöhe %1)").arg(tf->minimumSizeHint().height()));
    tf->close();

    // --- Kreuz für ein nicht angetretenes Paar ----------------------------------
    a = oeffne();
    stelle(a, Eingabeart::Einzelkreuze, Eingabemaske::Tanz);
    a->weiter();
    m = a->tanzmaske();
    Rundenausfall fehlt;
    fehlt.startnummer = 101;
    a->trageAusfallEin(fehlt);
    m->nimmFokus();
    warte();
    for (int p = soll - 1; p >= 0; --p) { // 101 zuletzt
        m->schnelleingabe()->setText(QString::number(101 + p));
        m->schnelleingabe()->setFocus();
        eingabe(tf);
    }
    const bool sofort = wert(0, 0, 0) == 1 && m->stand()->text().contains(QStringLiteral("101")) && m->stand()->objectName() == QStringLiteral("warnung");
    warte();
    eingabe(tf);
    const bool angehalten = zustand(0, 0) == Zettelzustand::Offen && m->stand()->text().contains(QStringLiteral("101"));
    eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
    pruefe(sofort && angehalten && zustand(0, 0) == Zettelzustand::Fertig && wert(0, 0, 0) == 1,
           QStringLiteral("Eingabemasken: Kreuz für ein nicht angetretenes Paar wird gemeldet, hält den Zettel an und bleibt nach Strg+Eingabe stehen (%1/%2)").arg(sofort).arg(angehalten));
    tf->close();

    // --- Kreuzsummen je Wertungsrichter ----------------------------------------
    a = oeffne();
    stelle(a, Eingabeart::Kreuzsumme, Eingabemaske::Summenzettel);
    a->weiter();
    m = a->tanzmaske();
    z = m->tabelle();
    warte();
    bool halt = false, summen = tf->focusWidget() == z;
    for (int w = 0; w < nw; ++w) {
        summen = summen && z->currentColumn() == w && z->currentRow() == 0;
        if (w == 0)
            ziffer(tf, 9); // mehr Kreuze als Tänze
        for (int p = 0; p < paare; ++p) {
            ziffer(tf, w == 0 && p == 0 ? nt - 1 : p < soll ? nt : 0);
            if (nt > 9)
                eingabe(tf);
        }
        warte();
        eingabe(tf);
        if (w == 0) {
            halt = m->stand()->text().contains(QStringLiteral("statt")) && z->currentColumn() == 0;
            bild(QStringLiteral("summenzettel"));
            z->setCurrentCell(0, 0);
            ziffer(tf, nt);
            eingabe(tf);
        }
    }
    pruefe(summen && halt && runde().kreuzsummen.front() == nt * nw && runde().kreuzsummen.back() == 0 && a->weiterKnopf()->isEnabled()
               && tf->focusWidget() == a->weiterKnopf(),
           QStringLiteral("Eingabemasken: Kreuzsummen je Wertungsrichter ergeben die Kreuzsumme, falsche Summe hält an"));
    // Fällt ein Wertungsrichter aus, zählen die übrigen Zettel weiter.
    a->setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Test"); });
    const bool weg = a->wertungsrichterFaelltAus(id(0), QStringLiteral("Kreislauf"), true, true);
    const int ohne = runde().kreuzsummen.front();
    const bool zurueck = a->nimmWrWechselZurueck();
    pruefe(weg && ohne == nt * (nw - 1) && zurueck && runde().kreuzsummen.front() == nt * nw,
           QStringLiteral("Eingabemasken: Ausfall eines Wertungsrichters zieht nur seinen Summenzettel ab, Zurücknehmen stellt ihn wieder her"));
    tf->close();
}

} // namespace

// Kreuzrunden verschiedener Größe Taste für Taste: Die Marke geht dieselben Felder ab wie der gedruckte Zettel,
// beiderseits der Grenze, ab der jeder Tanz einen eigenen Zettel hat (druck.h, zettelaufteilung).
static void papierfolgeTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    const std::vector<std::string> alle{"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep", "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};
    for (const auto &[paare, tanzzahl] : {std::pair{16, 5}, {45, 5}, {46, 5}, {60, 5}, {30, 10}, {31, 10}, {76, 3}}) {
        Veranstaltung v = demoVeranstaltung();
        v.turniere.resize(1);
        Turnier &neu = v.turniere.front();
        neu.runden.clear();
        neu.meldungen.clear();
        neu.ablauf = {};
        neu.taenze.assign(alle.begin(), alle.begin() + tanzzahl);
        while (static_cast<int>(v.starter.size()) < paare) {
            Starter s = v.starter.front();
            s.id = naechsteId(v.starter);
            s.globaleNummer = 100 + s.id;
            s.partner.nachname = "Testpaar " + std::to_string(s.id);
            v.starter.push_back(s);
        }
        for (int i = 0; i < paare; ++i) {
            Meldung m;
            m.starterId = v.starter[static_cast<std::size_t>(i)].id;
            m.startnummer = 100 + (i * 7) % paare; // nicht in Meldefolge
            if (paare % 7 == 0)
                m.startnummer = 100 + i;
            neu.meldungen.push_back(m);
        }
        f.setzeVeranstaltung(v);
        TurnierFenster *tf = f.oeffneTurnierfenster(0);
        AblaufSeite *a = tf->ablauf();
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
        a->setzeMeldung([](const QString &, const QString &text) { qInfo("Ablauf: %s", qPrintable(text)); });
        a->setzeUhr([] { return std::string("2026-12-19T10:00:00"); });
        a->weiter();
        a->alleAnwesend();
        a->weiter();
        a->lose(4);
        a->weiter();
        ZettelTabelle *z = a->zettel();
        const Turnier &t = f.veranstaltung().turniere.front();
        QStringList papier, getippt;
        const Dokument d = erzeuge(f.veranstaltung(), {Liste::Wertungsrichterzettel, 0, 0});
        const QString erster = d.zettel.isEmpty() ? QString() : d.zettel.front().kuerzel;
        int blaetter = 0;
        for (const WrZettel &x : d.zettel) {
            if (x.kuerzel != erster) // der Stapel des ersten Wertungsrichters
                break;
            ++blaetter;
            for (int von = 0; von < x.nummern.size(); von += zettelFelder)
                for (const QString &tanz : x.taenze)
                    for (const QString &nr : x.nummern.mid(von, zettelFelder))
                        papier << tanz + u' ' + nr;
        }
        if (t.ablauf.schritt == Ablaufschritt::Wertung && a->zettelLeiste()->index() == 0)
            for (int i = 0; i < paare * tanzzahl && z->currentRow() >= 0; ++i) {
                getippt << QString::fromStdString(t.taenze[static_cast<std::size_t>(z->currentColumn())]) + u' '
                               + QString::number(t.runden.front().startnummern[static_cast<std::size_t>(z->currentRow())]);
                ziffer(tf, 0);
            }
        int gleich = 0;
        while (gleich < std::min(papier.size(), getippt.size()) && papier[gleich] == getippt[gleich])
            ++gleich;
        pruefe(papier.size() == paare * tanzzahl && papier == getippt,
               QStringLiteral("Papierzettel: %1 Paare, %2 Tänze auf %3 Blatt, Eingabe in der Folge des Ausdrucks (%4 von %5 Feldern)")
                   .arg(paare).arg(tanzzahl).arg(blaetter).arg(gleich).arg(papier.size()));
        tf->close();
    }
}

// Befunde UX3-1 und PF3-1 vom 1.1.2027: Ein Paar tritt nicht an, seine Zeile fehlt auf dem Papier (vor dem Druck ausgetragen)
// oder steht dort noch (danach ausgefallen). Beide Zettel werden in ihrer Folge getippt, und kein Kreuz verrutscht unbemerkt.
static void nichtAngetretenTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    qInfo("Zettel mit nicht angetretenem Paar");
    constexpr int paare = 9, weg = 4; // Zeile der Nr. 105
    TurnierFenster *tf = nullptr;
    const auto oeffne = [&](Eingabemaske maske, Eingabeart art = Eingabeart::Einzelkreuze, int anzahl = 9) {
        Veranstaltung v = demoVeranstaltung();
        v.turniere.resize(1);
        Turnier &t = v.turniere.front();
        t.runden.clear();
        t.meldungen.clear();
        t.ablauf = {};
        t.turnierform = "OT";
        for (int i = 0; i < anzahl; ++i) {
            Meldung m;
            m.starterId = v.starter[static_cast<std::size_t>(i)].id;
            m.startnummer = 101 + i;
            t.meldungen.push_back(m);
        }
        f.setzeVeranstaltung(v);
        tf = f.oeffneTurnierfenster(0);
        tf->resize(1280, 760);
        AblaufSeite *a = tf->ablauf();
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
        a->setzeMeldung([](const QString &, const QString &text) { qInfo("Ablauf: %s", qPrintable(text)); });
        a->setzeUhr([] { return std::string("2026-12-19T10:00:00"); });
        a->weiter();
        a->alleAnwesend();
        a->weiter();
        a->lose(2);
        const int i = a->eingabeIndex(art, maske);
        a->eingabeart()->setCurrentIndex(i);
        emit a->eingabeart()->activated(i);
        return a;
    };
    const auto runde = [&]() -> Runde & { return const_cast<Runde &>(f.veranstaltung().turniere.front().runden.front()); };
    Rundenausfall fehlt;
    fehlt.startnummer = 101 + weg;
    fehlt.art = Ausfallart::NichtAngetreten;
    // Nach wem gefragt wird, 0 = alles beantwortet.
    const auto frage = [&](AblaufSeite *a) {
        const auto *l = a->findChild<QLabel *>(QStringLiteral("papierfrage"));
        static const QRegularExpression nummer(QStringLiteral("<b>\\D*(\\d+)"));
        return l && l->isVisible() ? nummer.match(l->text()).captured(1).toInt() : 0;
    };
    const auto ja = [&] { druecke(tf, Qt::Key_J, QStringLiteral("j")); };
    const auto nein = [&] { druecke(tf, Qt::Key_N, QStringLiteral("n")); };
    const auto haken = [&](AblaufSeite *a) {
        const auto l = a->findChild<QWidget *>(QStringLiteral("papierwahl"))->findChildren<QCheckBox *>();
        return l.size() == 1 && l.front()->isVisible() ? l.front() : nullptr;
    };
    const auto kreuze = [&](int d, int w) {
        QString s;
        for (const auto &zeile : runde().wertungen[static_cast<std::size_t>(d)])
            s += zeile[static_cast<std::size_t>(w)] ? u'x' : u'.';
        return s;
    };
    const auto foto = [&](const QString &name) {
        if (!bildPfad.isEmpty())
            tf->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("papier-%1.png").arg(name)));
    };

    // --- vor dem Druck ausgetragen: Die Nummer fehlt auf dem Papier ---
    AblaufSeite *a = oeffne(Eingabemaske::Zettel);
    runde().ausfaelle.push_back(fehlt);
    a->weiter();
    ZettelTabelle *z = a->zettel();
    const int taenze = z->columnCount(), soll = runde().zuQualifizieren;
    const auto tippe = [&](const QString &zeilen) { // je Tanz dieselben Zeichen, x oder .
        for (int d = 0; d < taenze; ++d)
            for (const QChar c : zeilen)
                ziffer(tf, c == u'x' ? 1 : 0);
    };
    // Kreuze so, dass vor und hinter der fehlenden Zeile welche stehen.
    QString ohne;
    for (int p = 0; p < paare - 1; ++p)
        ohne += p < soll - (paare - 1 - weg) || p >= weg ? u'x' : u'.';
    const QString ganz = ohne.left(weg) + u'.' + ohne.mid(weg);
    // Ohne Antwort kein Wert: Das Programm weiß nicht, in welcher Zeile getippt wird.
    ziffer(tf, 1);
    pruefe(frage(a) == 105 && !haken(a) && kreuze(0, 0) == QString(paare, u'.') && a->zettelStand()->text().contains(QStringLiteral("105")),
           QStringLiteral("Nicht angetreten: vor dem ersten Kreuz wird gefragt, ob die Nummer auf dem Zettel steht"));
    foto(QStringLiteral("frage"));
    nein();
    QCheckBox *k = haken(a);
    const bool kopf = z->verticalHeaderItem(weg)->text() == QStringLiteral("105 (A)");
    tippe(ohne);
    bool richtig = true;
    for (int d = 0; d < taenze; ++d)
        richtig = richtig && kreuze(d, 0) == ganz;
    foto(QStringLiteral("fehlt"));
    pruefe(ohne.count(u'x') == soll && ohne.contains(u'.') && k && !k->isChecked() && kopf && richtig && a->zettelStand()->text().contains(QStringLiteral("Kreuzzahl stimmt")),
           QStringLiteral("Nicht angetreten, fehlt auf dem Papier: Die Eingabe überspringt die Zeile (%1)").arg(kreuze(0, 0)));
    warte();
    eingabe(tf);
    pruefe(a->zettelLeiste()->index() == 1, QStringLiteral("Nicht angetreten, fehlt auf dem Papier: eine Eingabetaste übernimmt"));
    // Mit Maus oder Pfeil in die Zeile: kein Kreuz.
    z->setCurrentCell(weg, 0);
    ziffer(tf, 1);
    pruefe(kreuze(0, 1) == QString(paare, u'.') && a->zettelStand()->isVisibleTo(a) && a->zettelStand()->text().contains(QStringLiteral("105")),
           QStringLiteral("Nicht angetreten: Ein Kreuz in der übersprungenen Zeile wird abgelehnt und gemeldet"));
    // Steht die Nummer doch auf dem Papier, ist am Ende eine Taste zu viel: nicht still übernehmen.
    a->zettelLeiste()->knopf(0)->click();
    a->zettelLeiste()->knopf(1)->click();
    z->setFocus();
    tippe(ohne);
    ziffer(tf, 0);
    const bool keinHaken = !a->zettelStand()->text().contains(QStringLiteral("Kreuzzahl stimmt")) || !a->zettelStand()->isVisibleTo(a);
    warte();
    eingabe(tf);
    pruefe(keinHaken && a->zettelLeiste()->index() == 1 && !zettelErfasst(f.veranstaltung().turniere.front(), runde(), a->zettelLeiste()->id(1)),
           QStringLiteral("Nicht angetreten: eine Taste zu viel hält den Zettel an (%1)").arg(a->statusZeile()->text()));
    // Neu beantwortet: von vorn, jetzt mit der Zeile.
    druecke(tf, Qt::Key_F8);
    const bool nochmal = frage(a) == 105;
    ja();
    k = haken(a);
    const bool vorn = k && k->isChecked() && nochmal && z->currentRow() == 0 && z->currentColumn() == 0;
    warte();
    druecke(tf, Qt::Key_Enter, QStringLiteral("\r"), Qt::KeypadModifier | Qt::ControlModifier);
    pruefe(a->zettelLeiste()->index() == 1 && a->statusZeile()->text().contains(QStringLiteral("von vorn")),
           QStringLiteral("Nicht angetreten: Nach geänderter Antwort wird der halbe Zettel nicht übernommen (%1)").arg(a->statusZeile()->text()));
    tippe(ganz);
    richtig = true;
    for (int d = 0; d < taenze; ++d)
        richtig = richtig && kreuze(d, 1) == ganz;
    warte();
    eingabe(tf);
    pruefe(k && vorn && richtig && a->zettelLeiste()->index() == 2, QStringLiteral("Nicht angetreten, steht auf dem Papier: beantwortet läuft die Eingabe durch die Zeile"));
    tf->close();

    // --- nach dem Druck ausgefallen: Die Nummer steht auf dem Papier ---
    a = oeffne(Eingabemaske::Zettel);
    a->weiter();
    a->trageAusfallEin(fehlt);
    z = a->zettel();
    z->setFocus();
    const bool offen = frage(a) == 105 && !haken(a); // auch nach einem Ausfall in der Erfassung wird nicht geraten
    ja();
    k = haken(a);
    QString falsch = ganz; // ein Kreuz beim Ausgefallenen statt beim Ersten: Die Zahl stimmt, das Ergebnis nicht
    falsch[0] = u'.';
    falsch[weg] = u'x';
    for (int i = 0; i <= weg; ++i)
        ziffer(tf, falsch[i] == u'x' ? 1 : 0);
    const bool sofort = a->zettelStand()->isVisibleTo(a) && a->zettelStand()->text().contains(QStringLiteral("Nr. 105 tanzt hier nicht"));
    for (int i = weg + 1; i < paare; ++i)
        ziffer(tf, falsch[i] == u'x' ? 1 : 0);
    for (int d = 1; d < taenze; ++d)
        for (const QChar c : ganz)
            ziffer(tf, c == u'x' ? 1 : 0);
    const QString spalte = z->horizontalHeaderItem(0)->text();
    const bool nichtStimmt = !a->zettelStand()->isVisibleTo(a) || !a->zettelStand()->text().contains(QStringLiteral("Kreuzzahl stimmt"));
    foto(QStringLiteral("steht"));
    warte();
    eingabe(tf);
    const auto erfasst = [&] { return zettelErfasst(f.veranstaltung().turniere.front(), runde(), a->zettelLeiste()->id(0)); };
    const bool haelt = !erfasst() && a->zettelLeiste()->index() == 0 && a->statusZeile()->text().contains(QStringLiteral("105"));
    pruefe(offen && k && k->isChecked() && sofort && nichtStimmt && haelt && spalte.contains(QStringLiteral("%1+1 (A)").arg(soll - 1)),
           QStringLiteral("Nicht angetreten: Ein Kreuz dort wird sofort gemeldet, zählt nicht mit und hält den Zettel an (%1, %2)").arg(spalte.simplified(), a->statusZeile()->text()));
    eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
    pruefe(erfasst() && kreuze(0, 0) == falsch, QStringLiteral("Nicht angetreten: Strg+Eingabe übernimmt wie abgegeben"));
    tf->runden()->zeige(0);
    const KreuzTabelle *x = tf->runden()->kreuzTabelle(0); // Gegenlesen im Reiter „Runden“
    const bool gegenlesen = x && x->verticalHeaderItem(weg)->text().startsWith(QStringLiteral("105 (A)"))
                            && x->horizontalHeaderItem(0)->text().contains(QStringLiteral("%1+1 (A)").arg(soll - 1));
    pruefe(gegenlesen, QStringLiteral("Nicht angetreten: im Reiter „Runden“ sind Zeile und Kreuz zu erkennen"));
    // Richtiger Zettel, nach dem letzten Kreuz aufgehört: ohne Nachfrage annehmen.
    z->setFocus();
    QString frueh = QString(paare, u'.');
    for (int p = 0, n = 0; p < paare && n < soll; ++p)
        if (p != weg) {
            frueh[p] = u'x';
            ++n;
        }
    for (int d = 0; d + 1 < taenze; ++d)
        for (const QChar c : ganz)
            ziffer(tf, c == u'x' ? 1 : 0);
    for (const QChar c : frueh.left(frueh.lastIndexOf(u'x') + 1))
        ziffer(tf, c == u'x' ? 1 : 0);
    eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
    pruefe(a->zettelLeiste()->index() == 2 && kreuze(taenze - 1, 1) == frueh,
           QStringLiteral("Nicht angetreten, Antwort bekannt: richtiger Zettel wird vor dem letzten Feld angenommen (%1)").arg(a->statusZeile()->text()));
    // Anderer Druck auf dem Stapel: F8 und N.
    druecke(tf, Qt::Key_F8);
    nein();
    tippe(ohne);
    warte();
    eingabe(tf);
    pruefe(kreuze(0, 2) == ganz && zettelErfasst(f.veranstaltung().turniere.front(), runde(), a->zettelLeiste()->id(2)),
           QStringLiteral("Nicht angetreten, gemischter Stapel: F8 und N stellen auf den Zettel ohne die Nummer um"));
    tf->close();

    // --- Eingabe nach jedem Tanz, die Nummer fehlt auf dem Papier ---
    a = oeffne(Eingabemaske::Tanz);
    runde().ausfaelle.push_back(fehlt);
    a->weiter();
    Tanzmaske *m = a->tanzmaske();
    warte();
    druecke(tf, Qt::Key_Plus, QStringLiteral("+"), Qt::KeypadModifier);
    const bool tanzfrage = frage(a) == 105 && kreuze(0, 0) == QString(paare, u'.') && m->stand()->text().contains(QStringLiteral("105"));
    nein();
    druecke(tf, Qt::Key_Plus, QStringLiteral("+"), Qt::KeypadModifier); // aus der Schnelleingabe in die erste Zeile
    for (const QChar c : ohne.mid(1))
        ziffer(tf, c == u'x' ? 1 : 0);
    const bool tanz = kreuze(0, 0) == ganz && m->stand()->text().contains(QStringLiteral("stimmt"));
    ziffer(tf, 0); // eine zu viel
    warte();
    eingabe(tf);
    pruefe(tanzfrage && tanz && m->richter() == 0 && m->stand()->text().contains(QStringLiteral("105")) && haken(a) && !haken(a)->isChecked(),
           QStringLiteral("Nicht angetreten, Eingabe je Tanz: überspringt die Zeile, eine Taste zu viel hält an (%1, %2)").arg(kreuze(0, 0), m->stand()->text()));
    tf->close();

    // --- Kreuzsummen: je Wertungsrichter und je Paar ---
    a = oeffne(Eingabemaske::Summenzettel, Eingabeart::Kreuzsumme);
    a->weiter();
    a->trageAusfallEin(fehlt); // steht auf dem Papier, die Summe gehört dem Paar darüber
    m = a->tanzmaske();
    m->nimmFokus();
    warte();
    ja();
    for (int p = 0; p < paare; ++p)
        ziffer(tf, falsch[p] == u'x' ? taenze : 0);
    warte();
    eingabe(tf);
    pruefe(zettelsumme(runde(), effektiveWertungsrichter(f.veranstaltung().turniere.front(), runde()).front(), 105) == taenze && m->richter() == 0
               && m->stand()->text().contains(QStringLiteral("105")),
           QStringLiteral("Nicht angetreten, Summe je Wertungsrichter: Kreuze dort halten den Zettel an (%1)").arg(m->stand()->text()));
    tf->close();
    a = oeffne(Eingabemaske::Zettel, Eingabeart::Kreuzsumme);
    a->weiter();
    a->trageAusfallEin(fehlt);
    a->kreuzsummen()->item(weg, 2)->setText(QStringLiteral("3"));
    pruefe(a->kreuzsummen()->item(weg, 0)->text() == QStringLiteral("105 (A)") && a->summenStand()->text().contains(QStringLiteral("105 tanzt in dieser Runde nicht")),
           QStringLiteral("Nicht angetreten, Kreuzsumme je Paar: Zeile zu erkennen, Kreuze dort gemeldet (%1)").arg(a->summenStand()->text()));
    tf->close();

    // --- Zweite Gegenprüfung vom 1.1.2027 ---------------------------------------------------------------------------------
    // N1: Die erste Nummer fehlt, steht aber auf dem Papier: Die Summen beginnen in ihrer Zeile.
    Rundenausfall erster = fehlt;
    erster.startnummer = 101;
    a = oeffne(Eingabemaske::Summenzettel, Eingabeart::Kreuzsumme);
    a->weiter();
    a->trageAusfallEin(erster);
    m = a->tanzmaske();
    m->nimmFokus();
    warte();
    ja();
    const bool obenAn = m->tabelle()->currentRow() == 0 && m->stand()->text() == QStringLiteral("Weiter bei Nr. 101");
    const auto summen = [&](int w) {
        QStringList l;
        for (int nr : runde().startnummern)
            l << QString::number(zettelsumme(runde(), effektiveWertungsrichter(f.veranstaltung().turniere.front(), runde())[static_cast<std::size_t>(w)], nr));
        return l.join(u',');
    };
    QStringList blatt;
    for (int p = 0; p < paare; ++p) {
        const int x = p == 0 ? 0 : p <= soll ? taenze : 0;
        blatt << QString::number(x);
        ziffer(tf, x);
    }
    warte();
    eingabe(tf);
    pruefe(obenAn && summen(0) == blatt.join(u',') && m->richter() == 1,
           QStringLiteral("Summenzettel, erste Nummer nicht angetreten, steht auf dem Papier: Die Eingabe beginnt in ihrer Zeile (%1)").arg(summen(0)));
    for (const QString &x : std::as_const(blatt))
        ziffer(tf, x.toInt());
    ziffer(tf, 0);
    warte();
    eingabe(tf);
    pruefe(m->richter() == 1 && m->stand()->text().contains(QStringLiteral("Eine Taste zu viel")),
           QStringLiteral("Summenzettel: eine Taste zu viel hält auch ohne übersprungene Zeile an (%1)").arg(m->stand()->text()));
    tf->close();

    // N2: Jeder Druckweg fragt neu. N3: Nach der Antwort steht da, wo es weitergeht.
    const auto vorher = vorschauAbfangen();
    vorschauAbfangen() = [](const QList<Dokument> &) {};
    a = oeffne(Eingabemaske::Zettel);
    a->weiter();
    a->trageAusfallEin(fehlt);
    a->zettel()->setFocus();
    QStringList wege;
    const auto gefragt = [&](const QString &weg, const std::function<void()> &drucke) {
        if (frage(a) == 105)
            ja();
        const bool bekannt = frage(a) == 0;
        drucke();
        if (!bekannt || frage(a) != 105)
            wege << weg;
        tf->activateWindow();
        a->zettel()->setFocus();
    };
    gefragt(QStringLiteral("Unterlage"), [&] {
        for (const AblaufSeite::Unterlage u : a->unterlagen()) // der Druck baut die Liste neu
            if (u.code == static_cast<int>(Liste::Wertungsrichterzettel)) {
                a->druckeUnterlage(u);
                return;
            }
    });
    gefragt(QStringLiteral("Listen drucken, eine Liste"), [&] { // dorthin führen Druckknopf, Strg+P und das Menü „Drucken“
        f.oeffneDruckDialog(0, 0);
        if (QPushButton *k = f.druckDialog()->listenKnopf(Liste::Wertungsrichterzettel))
            k->click();
    });
    gefragt(QStringLiteral("Listen drucken, angehakt"), [&] {
        QTableWidget *listen = f.druckDialog()->listenListe();
        for (int i = 0; i < listen->rowCount(); ++i)
            if (listen->item(i, 0)->data(Qt::UserRole).toInt() == static_cast<int>(Liste::Wertungsrichterzettel))
                listen->item(i, 0)->setCheckState(Qt::Checked);
        f.druckDialog()->vorschauKnopf()->click();
        f.druckDialog()->close();
    });
    gefragt(QStringLiteral("PDF"), [&] {
        QTemporaryDir ordner;
        Vorschau v({erzeuge(f.veranstaltung(), druckauftrag(Liste::Wertungsrichterzettel, 0, 0))}, QStringLiteral("x.pdf"), ordner.path());
        if (frage(a) != 0)
            wege << QStringLiteral("nur angesehen");
        v.speichereAls(ordner.filePath(QStringLiteral("x.pdf")));
    });
    gefragt(QStringLiteral("Drucker"), [&] {
        QTemporaryDir ordner;
        QPrinter drucker;
        drucker.setOutputFormat(QPrinter::PdfFormat);
        drucker.setOutputFileName(ordner.filePath(QStringLiteral("x.pdf")));
        Vorschau({erzeuge(f.veranstaltung(), druckauftrag(Liste::Wertungsrichterzettel, 0, 0))}, QStringLiteral("x.pdf"), ordner.path()).druckeAuf(drucker);
    });
    pruefe(wege.isEmpty(), QStringLiteral("Nicht angetreten: Nach jedem Druck der Zettel wird neu gefragt (%1)").arg(wege.join(QStringLiteral(", "))));
    ja();
    pruefe(a->zettelStand()->isVisibleTo(a) && a->zettelStand()->text() == QStringLiteral("Weiter bei Nr. 101"),
           QStringLiteral("Nicht angetreten: Nach der Antwort steht da, bei welcher Nummer es weitergeht (%1)").arg(a->zettelStand()->text()));
    tf->close();

    // N2b: Zettel aus Ausdrucken vor und nach dem Ausfall, F8 vergessen. Hinter der Lücke verrutscht alles, die Kreuzzahl stimmt trotzdem.
    const auto gedruckt = [&] { zeigeVorschau({erzeuge(f.veranstaltung(), druckauftrag(Liste::Wertungsrichterzettel, 0, 0))}, nullptr); };
    const QString neuerDruck = QStringLiteral("xxxx.xx."), alterDruck = QStringLiteral("xxxx.xx..");
    for (const bool gemischt : {true, false}) {
        a = oeffne(Eingabemaske::Tanz);
        gedruckt();
        a->zieheZurueck(105, false, 0);
        if (gemischt)
            gedruckt();
        a->weiter();
        m = a->tanzmaske();
        m->tabelle()->setFocus();
        ja();
        const auto reihe = [&](const QString &zeichen) {
            for (const QChar c : zeichen)
                ziffer(tf, c == u'x' ? 1 : 0);
            warte();
        };
        reihe(alterDruck);
        eingabe(tf);
        const bool bisEnde = m->richter() == 1; // am letzten Feld ohne Nachfrage
        m->tabelle()->setFocus();
        reihe(neuerDruck);
        eingabe(tf);
        eingabe(tf);
        const bool weiter = m->richter() == 2;
        eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
        const bool strg = m->richter() == 2;
        if (!gemischt) { // nur ein Ausdruck: wie bisher
            pruefe(bisEnde && weiter, QStringLiteral("Ein einziger Ausdruck: vor dem letzten Feld wird ohne Nachfrage übernommen"));
            tf->close();
            continue;
        }
        pruefe(soll == neuerDruck.count(u'x') && bisEnde && !weiter && strg,
               QStringLiteral("Gemischter Stapel, F8 vergessen: nicht bis zum letzten Feld getippt hält an, Strg+Eingabe übernimmt (%1/%2/%3)").arg(bisEnde).arg(weiter).arg(strg));
        tf->close();
        // Zettel: nach dem letzten Kreuz aufgehört. Erst die Rückfrage, dann weiter bis zum Ende, und die Eingabetaste genügt.
        a = oeffne(Eingabemaske::Zettel);
        gedruckt();
        a->zieheZurueck(105, false, 0);
        gedruckt();
        a->weiter();
        a->zettel()->setFocus();
        ja();
        const QString letzte = QStringLiteral("xxxx.xx");
        for (int d = 0; d + 1 < taenze; ++d)
            reihe(alterDruck);
        reihe(letzte);
        eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
        const bool haelt = a->zettelLeiste()->index() == 0 && a->statusZeile()->text().contains(QStringLiteral("nicht bis zum letzten Feld")) && a->zettel()->currentRow() == 7;
        foto(QStringLiteral("gemischt"));
        reihe(alterDruck.mid(letzte.size()));
        eingabe(tf);
        pruefe(haelt && a->zettelLeiste()->index() == 1, QStringLiteral("Gemischter Stapel, Zettel: vor dem letzten Feld wird gefragt, danach genügt die Eingabetaste (%1)").arg(haelt));
        tf->close();
    }

    // Umgekehrt (Zufallslauf auf dem Mac, 1.1.2027): Das Programm kennt den kürzeren Zettel, getippt wird der längere und nach dem letzten
    // Kreuz aufgehört. Das trifft genau das letzte Feld, und die Kreuzzahl stimmt. Dieselben Tasten wie beim kürzeren: nachsehen lassen.
    for (const bool summenzettel : {false, true}) {
        a = summenzettel ? oeffne(Eingabemaske::Summenzettel, Eingabeart::Kreuzsumme) : oeffne(Eingabemaske::Tanz);
        gedruckt();
        a->zieheZurueck(105, false, 0);
        gedruckt();
        a->weiter();
        m = a->tanzmaske();
        m->tabelle()->setFocus();
        nein();
        const auto reihe = [&](const QString &zeichen) {
            for (const QChar c : zeichen)
                ziffer(tf, c == u'x' ? (summenzettel ? taenze : 1) : 0);
            warte();
        };
        reihe(QStringLiteral("xxxx..xx"));
        eingabe(tf);
        const bool haelt = m->richter() == 0 && m->stand()->text().contains(QStringLiteral("Steht Nr. 109 auf dem Papier in der zuletzt getippten Zeile"));
        foto(QStringLiteral("letztezeile"));
        reihe(QStringLiteral(".")); // die Zeile, die das Papier mehr hat
        eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
        const bool zuviel = m->richter() == 0 && m->stand()->text().contains(QStringLiteral("Eine Taste zu viel"));
        eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
        const bool strg = m->richter() == 1;
        m->tabelle()->setFocus();
        reihe(neuerDruck); // letzte Zeile leer: ohne Nachfrage
        eingabe(tf);
        pruefe(haelt && zuviel && strg && m->richter() == 2,
               QStringLiteral("Gemischter Stapel, %1: Kreuz im letzten Feld der kürzeren Fassung hält an (%2/%3/%4/%5)")
                   .arg(summenzettel ? QStringLiteral("Summen") : QStringLiteral("Kreuze je Tanz")).arg(haelt).arg(zuviel).arg(strg).arg(m->richter()));
        tf->close();
    }
    // Eingabe je Tanz: ein volles Blatt der kürzeren Fassung; falsche Kreuzzahl und offenes Ende stehen in einer Meldung.
    a = oeffne(Eingabemaske::Tanz, Eingabeart::Einzelkreuze, 16);
    gedruckt();
    a->zieheZurueck(105, false, 0);
    gedruckt();
    a->weiter();
    m = a->tanzmaske();
    m->tabelle()->setFocus();
    nein();
    ziffer(tf, 1);
    warte();
    eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
    const bool beides = m->stand()->text().contains(QStringLiteral("1 Kreuze statt")) && m->stand()->text().contains(QStringLiteral("Nicht bis zum letzten Feld"));
    m->waehleRichter(0);
    for (int z = 0; z < 15; ++z)
        ziffer(tf, z < runde().zuQualifizieren);
    warte();
    eingabe(tf);
    pruefe(beides && m->richter() == 0 && m->stand()->text().contains(QStringLiteral("Steht Nr. 116 auf dem Papier")),
           QStringLiteral("Gemischter Stapel, Kreuze je Tanz: volles Blatt und falsche Kreuzzahl (%1, %2)").arg(beides).arg(m->stand()->text()));
    tf->close();
    // Der ganze Zettel ist getippt, mit Kreuz im letzten Feld; dieselbe Antwort noch einmal: kein Zweifel. Dazu der Knopf „Zettel fertig“.
    for (const Eingabemaske maske : {Eingabemaske::Tanz, Eingabemaske::Zettel}) {
        a = oeffne(maske);
        gedruckt();
        a->zieheZurueck(105, false, 0);
        gedruckt();
        a->weiter();
        const bool zettel = maske == Eingabemaske::Zettel;
        zettel ? a->zettel()->setFocus() : a->tanzmaske()->tabelle()->setFocus();
        ja();
        const auto reihe = [&](const QString &zeichen) {
            for (const QChar c : zeichen)
                ziffer(tf, c == u'x');
        };
        const auto richter = [&] { return zettel ? a->zettelLeiste()->index() : a->tanzmaske()->richter(); };
        for (int d = 0; d < (zettel ? taenze : 1); ++d)
            reihe(QStringLiteral("xx...xxxx"));
        druecke(tf, Qt::Key_F8);
        ja();
        warte();
        eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
        pruefe(richter() == 1, QStringLiteral("Gemischter Stapel, Maske %1: voller Zettel nach neuer Antwort ohne Nachfrage (%2)").arg(static_cast<int>(maske)).arg(a->statusZeile()->text()));
        if (zettel) {
            a->zettel()->setFocus();
            for (int d = 0; d < taenze; ++d)
                reihe(d + 1 < taenze ? alterDruck : QStringLiteral("xxxx.xx"));
            a->zettelFertig()->click();
            const bool haelt = richter() == 1 && a->statusZeile()->text().contains(QStringLiteral("nicht bis zum letzten Feld"));
            pruefe(haelt, QStringLiteral("Gemischter Stapel: „Zettel fertig“ fragt wie die Eingabetaste (%1)").arg(a->statusZeile()->text()));
        }
        tf->close();
    }
    // Ein übernommener Summenzettel wird berichtigt: Eine andere Antwort danach verwirft ihn nicht.
    a = oeffne(Eingabemaske::Summenzettel, Eingabeart::Kreuzsumme);
    a->weiter();
    a->trageAusfallEin(fehlt);
    m = a->tanzmaske();
    m->tabelle()->setFocus();
    ja();
    for (const QChar c : alterDruck)
        ziffer(tf, c == u'x' ? taenze : 0);
    warte();
    eingabe(tf);
    const bool uebernommen = m->richter() == 1;
    m->waehleRichter(0);
    m->tabelle()->setCurrentCell(0, 0);
    ziffer(tf, taenze - 1);
    druecke(tf, Qt::Key_F8);
    nein();
    const QString danach = m->stand()->text();
    m->tabelle()->setCurrentCell(0, 0);
    ziffer(tf, taenze);
    pruefe(uebernommen && !danach.contains(QStringLiteral("von vorn")) && summen(0) == QStringLiteral("%1,%1,%1,%1,0,%1,%1,0,0").arg(taenze),
           QStringLiteral("Summenzettel: Berichtigen und anders antworten verwirft den übernommenen nicht (%1, %2)").arg(danach, summen(0)));
    tf->close();
    // Derselbe Fall auf dem Zettel mit allen Tänzen; mit 16 Paaren endet die kürzere Fassung mit dem vollen Blatt, auch ohne Kreuz.
    for (const int anzahl : {9, 16}) {
        a = oeffne(Eingabemaske::Zettel, Eingabeart::Einzelkreuze, anzahl);
        gedruckt();
        a->zieheZurueck(105, false, 0);
        gedruckt();
        a->weiter();
        a->zettel()->setFocus();
        nein();
        const int zeilen = anzahl - 1, kreuzzahl = runde().zuQualifizieren;
        const auto tippeZettel = [&](bool kreuzUnten) {
            for (int d = 0; d < a->zettel()->columnCount(); ++d)
                for (int z = 0; z < zeilen; ++z)
                    ziffer(tf, kreuzUnten ? z >= zeilen - kreuzzahl : z < kreuzzahl);
            warte();
            eingabe(tf);
        };
        tippeZettel(anzahl == 9);
        const QString letzte = QString::number(100 + anzahl);
        const bool haelt = a->zettelLeiste()->index() == 0
                           && a->statusZeile()->text().contains(QStringLiteral("steht Nr. %1 auf dem Papier in der zuletzt getippten Zeile").arg(letzte));
        eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
        const bool strg = a->zettelLeiste()->index() == 1;
        bool ohneFrage = true;
        if (anzahl == 9) {
            a->zettel()->setFocus();
            tippeZettel(false);
            ohneFrage = a->zettelLeiste()->index() == 2;
        }
        pruefe(haelt && strg && ohneFrage, QStringLiteral("Gemischter Stapel, Zettel mit %1 Paaren: letztes Feld der kürzeren Fassung (%2/%3/%4, %5)")
                                                .arg(anzahl).arg(haelt).arg(strg).arg(ohneFrage).arg(a->statusZeile()->text()));
        tf->close();
    }

    // Endrunde: Alt + Kennung holt diesen Wertungsrichter, auch wenn andere Felder offen sind oder der Tanz voll ist. Sonst landet die
    // Berichtigung still bei einem anderen (Gegenprüfung vom 1.1.2027).
    for (const Eingabemaske maske : {Eingabemaske::Tanz, Eingabemaske::TanzOffen}) {
        a = oeffne(maske, Eingabeart::Einzelkreuze, 6);
        a->weiter();
        QTableWidget *tab = a->tanzmaske()->tabelle();
        tab->setFocus();
        warte();
        const bool quer = maske == Eingabemaske::TanzOffen;
        const int nw = static_cast<int>(effektiveWertungsrichter(f.veranstaltung().turniere.front(), runde()).size());
        const auto platz = [&](int st, int w) { return runde().wertungen.front()[static_cast<std::size_t>(st)][static_cast<std::size_t>(w)]; };
        const auto holeB = [&] { druecke(tf, Qt::Key_B, QStringLiteral("b"), Qt::AltModifier); };
        for (int i = 0; i < 2 * (quer ? nw : 6) + 1; ++i) // zwei Zettel oder zwei Paare und ein Feld
            ziffer(tf, quer ? i / nw + 1 : i % 6 + 1);
        holeB();
        const bool halb = tab->currentColumn() == 1 && tab->currentRow() == (quer ? 2 : 0);
        for (int w = 0; w < nw; ++w)
            for (int st = 0; st < 6; ++st) {
                tab->setCurrentCell(st, w);
                ziffer(tf, st + 1);
            }
        tab->setCurrentCell(0, 3);
        holeB();
        const bool voll = tab->currentColumn() == 1 && tab->currentRow() == 0;
        ziffer(tf, 2);
        pruefe(istPlatzierungsrunde(runde()) && halb && voll && platz(0, 1) == 2 && platz(0, 0) == 1,
               QStringLiteral("Endrunde, Maske %1: Alt + Kennung holt den gewählten Wertungsrichter (%2/%3, A %4, B %5)")
                   .arg(static_cast<int>(maske)).arg(halb).arg(voll).arg(platz(0, 0)).arg(platz(0, 1)));
        tf->close();
    }

    // Endrunde: Fällt das Paar aus, auf dem die Marke steht, geht sie gleich weiter; die nächste Ziffer gilt dem nächsten Paar.
    for (const Eingabemaske maske : {Eingabemaske::Zettel, Eingabemaske::Tanz, Eingabemaske::TanzOffen}) {
        a = oeffne(maske, Eingabeart::Einzelkreuze, 6);
        a->weiter();
        const bool zettel = maske == Eingabemaske::Zettel;
        QTableWidget *tab = zettel ? static_cast<QTableWidget *>(a->zettel()) : a->tanzmaske()->tabelle();
        tab->setFocus();
        warte();
        tab->setCurrentCell(2, 0);
        Rundenausfall x = fehlt;
        x.startnummer = 103;
        x.art = Ausfallart::Aufgabe;
        a->trageAusfallEin(x);
        const bool weiter = istPlatzierungsrunde(runde()) && (maske == Eingabemaske::TanzOffen ? tab->currentRow() == 3 && tab->currentColumn() == 0 : tab->currentRow() == 3);
        ziffer(tf, 3);
        const bool gilt = runde().wertungen.front()[3].front() == 3;
        // Im letzten Feld: zurück auf das vorige, dort überschreibt keine Ziffer den Platz.
        tab->setCurrentCell(4, tab->currentColumn());
        const int spalte = zettel ? tab->columnCount() - 1 : static_cast<int>(effektiveWertungsrichter(f.veranstaltung().turniere.front(), runde()).size()) - 1;
        tab->setCurrentCell(4, spalte);
        ziffer(tf, 4);
        tab->setCurrentCell(5, spalte);
        x.startnummer = 106;
        a->trageAusfallEin(x);
        const bool zurueck = tab->currentRow() == 4 && tab->currentColumn() == spalte;
        ziffer(tf, 5);
        const int tanz = zettel ? spalte : 0, w = zettel ? 0 : spalte;
        pruefe(weiter && gilt && zurueck && runde().wertungen[static_cast<std::size_t>(tanz)][4][static_cast<std::size_t>(w)] == 4,
               QStringLiteral("Endrunde, Maske %1: Die Marke verlässt das ausgefallene Paar (%2/%3/%4)").arg(static_cast<int>(maske)).arg(weiter).arg(gilt).arg(zurueck));
        tf->close();
    }

    // --- Zufallslauf (Rückschritt zu UX3-1 vom 1.1.2027): Kein Zettel darf still falsch sein. -----------------------------
    // Gedruckt wird wirklich, vor oder nach dem Ausfall; getippt wird, was auf diesem Papier steht, in dessen Folge.
    // Alle drei Masken. Liegen Zettel aus zwei Ausdrucken auf dem Stapel, wird F8 auch einmal vergessen (N2b).
    int zettelZahl = 0, unnoetig = 0, nachfragen = 0, vergessen = 0, verrutscht = 0;
    QStringList still;
    for (unsigned lauf = 0; lauf < 66; ++lauf) {
        std::mt19937 zufall(4711 + lauf);
        const auto unter = [&](int n) { return static_cast<int>(zufall() % static_cast<unsigned>(n)); };
        const auto mische = [&](auto &l) { // std::shuffle mischt je Standardbibliothek anders: Mac und Linux prüften verschiedene Fälle
            for (int i = static_cast<int>(l.size()); i > 1; --i)
                std::swap(l[static_cast<std::size_t>(i - 1)], l[static_cast<std::size_t>(unter(i))]);
        };
        const bool formation = lauf % 5 == 0, jeTanz = lauf % 3 == 1, summen = lauf % 3 == 2, tabelle = jeTanz || summen;
        const int n = formation ? 7 : 9 + unter(4);
        a = oeffne(summen ? Eingabemaske::Summenzettel : jeTanz ? Eingabemaske::Tanz : Eingabemaske::Zettel, summen ? Eingabeart::Kreuzsumme : Eingabeart::Einzelkreuze, n);
        const auto t = [&]() -> const Turnier & { return f.veranstaltung().turniere.front(); };
        if (formation) { // Startfolge statt aufsteigender Nummern
            std::vector<std::vector<int>> folge;
            for (int nr : runde().startnummern)
                folge.push_back({nr});
            mische(folge);
            runde().einzelvortrag = true;
            runde().auslosung.gruppen.assign(runde().auslosung.gruppen.size(), folge);
        }
        const auto drucke = [&] {
            std::vector<int> l;
            const Dokument d = erzeuge(f.veranstaltung(), druckauftrag(Liste::Wertungsrichterzettel, 0, 0));
            zeigeVorschau({d}, nullptr);
            for (const QString &x : d.zettel.value(0).nummern)
                l.push_back(x.toInt());
            return l;
        };
        std::vector<int> weg{101 + unter(n)};
        if (n > 9 && unter(3) == 0)
            weg.push_back(weg.front() == 101 ? 102 : 101);
        // 0: vor dem Druck zurückgezogen, 1: danach (C), 2: erst in der Erfassung vermerkt (D), 3: mitten im Zettel
        const int wann = lauf % 2 ? 1 : unter(4);
        std::vector<int> papier;
        if (wann > 0)
            papier = drucke();
        const auto vermerke = [&] {
            for (int nr : weg) {
                Rundenausfall x;
                x.startnummer = nr;
                x.art = Ausfallart::NichtAngetreten;
                a->trageAusfallEin(x);
            }
        };
        if (wann < 2)
            for (int nr : weg)
                a->zieheZurueck(nr, false, 0);
        std::vector<std::vector<int>> stapel; // zwei Ausdrucke, beide schon vor der Erfassung
        if (wann == 1 && unter(3) > 0)
            stapel = {papier, drucke()};
        if (wann == 0)
            papier = drucke();
        a->weiter();
        if (wann == 2)
            vermerke();
        const auto neuesFenster = [&] {
            tf->close();
            tf = f.oeffneTurnierfenster(0);
            tf->activateWindow();
            a = tf->ablauf();
            a->setzeRueckfrage([](const QString &, const QString &) { return true; });
            QApplication::processEvents();
        };
        if (unter(3) == 0)
            neuesFenster();
        const auto marke = [&] { tabelle ? a->tanzmaske()->tabelle()->setFocus() : a->zettel()->setFocus(); };
        std::vector<int> bekannt; // dieses Papier kennt das Programm aus den Antworten
        const auto antworte = [&](const std::vector<int> &blatt) {
            if (frage(a) > 0)
                bekannt = blatt;
            for (int nr = frage(a); nr > 0; nr = frage(a)) {
                ++nachfragen;
                std::find(blatt.begin(), blatt.end(), nr) != blatt.end() ? ja() : nein();
                if (frage(a) == nr)
                    return;
            }
        };
        const auto vonVorn = [&] { return (tabelle ? a->tanzmaske()->stand() : a->zettelStand())->text().contains(QStringLiteral("von vorn")); };
        const int taenze = static_cast<int>(effektiveTaenze(t(), runde()).size()), soll = runde().zuQualifizieren;
        bool gemischt = !stapel.empty();
        for (int w = 0; w < 3; ++w) {
            bool umstellen = false;
            if (!stapel.empty()) {
                const auto &naechster = stapel[static_cast<std::size_t>(unter(2))];
                umstellen = w > 0 && naechster != papier;
                papier = naechster;
            } else if (w == 2 && wann == 1) { // erst jetzt noch einmal gedruckt: das Programm fragt von selbst
                papier = drucke();
                gemischt = true;
            }
            const bool ohneF8 = umstellen && unter(4) > 0;
            vergessen += ohneF8;
            for (int teil = 0; teil < (jeTanz ? taenze : 1); ++teil) {
                if (jeTanz)
                    a->tanzmaske()->waehleTanz(teil);
                if (tabelle)
                    a->tanzmaske()->waehleRichter(w);
                marke();
                // Was der Wertungsrichter gekreuzt hat; manchmal eins bei einem, der nicht tanzt.
                std::vector<std::vector<int>> kreuzt; // je Tanz die Nummern
                bool daneben = false;
                for (int d = 0; d < (jeTanz ? 1 : taenze); ++d) {
                    std::vector<int> l = papier;
                    mische(l);
                    if (unter(8) != 0)
                        std::stable_partition(l.begin(), l.end(), [&](int nr) { return std::find(weg.begin(), weg.end(), nr) == weg.end(); });
                    l.resize(static_cast<std::size_t>(soll));
                    daneben = daneben || std::any_of(l.begin(), l.end(), [&](int nr) { return std::find(weg.begin(), weg.end(), nr) != weg.end(); });
                    kreuzt.push_back(l);
                }
                const bool frueh = unter(2) && !summen; // nach dem letzten Kreuz aufhören
                if (umstellen && !ohneF8 && teil == 0)
                    druecke(tf, Qt::Key_F8);
                antworte(papier);
                std::vector<int> tasten; // der ganze Zettel
                std::size_t letztes = 0;  // hinter dem letzten Kreuz
                if (summen)
                    for (int nr : papier)
                        tasten.push_back(static_cast<int>(std::ranges::count_if(kreuzt, [nr](const auto &x) { return std::ranges::find(x, nr) != x.end(); })));
                else
                    for (const auto &x : kreuzt)
                        for (int nr : papier) {
                            tasten.push_back(std::ranges::find(x, nr) != x.end());
                            if (tasten.back())
                                letztes = tasten.size();
                        }
                const int mitten = wann == 3 && w == 0 && teil == 0 ? 1 + unter(static_cast<int>(papier.size()) - 1) : -1;
                const auto tippeVon = [&](std::size_t von, std::size_t bis) {
                    for (; von < bis; ++von)
                        ziffer(tf, tasten[von]);
                };
                const std::size_t bis = frueh ? letztes : tasten.size();
                tippeVon(0, mitten >= 0 ? static_cast<std::size_t>(mitten) : bis);
                if (mitten >= 0) { // jetzt erst wird der Ausfall vermerkt
                    vermerke();
                    const bool neu = unter(2);
                    if (neu)
                        neuesFenster();
                    marke();
                    antworte(papier);
                    if (neu || vonVorn()) { // nach dem Neustart weiß niemand mehr, wo er war
                        if (tabelle)
                            a->tanzmaske()->waehleRichter(w);
                        else
                            a->zettel()->setzeAnfang();
                        marke();
                        if (summen && !vonVorn()) // die Marke steht auf dem ersten leeren Feld
                            a->tanzmaske()->tabelle()->setCurrentCell(0, w);
                        tippeVon(0, bis);
                    } else {
                        tippeVon(static_cast<std::size_t>(mitten), tasten.size());
                    }
                }
                const auto &ids = effektiveWertungsrichter(t(), runde());
                const int id = ids[static_cast<std::size_t>(w)];
                const auto uebernommen = [&] { return summen ? a->tanzmaske()->richter() != w : jeTanz ? tanzzettelzustand(t(), runde(), id, teil) != Zettelzustand::Offen : zettelErfasst(t(), runde(), id); };
                const auto wieAufDemPapier = [&] {
                    if (summen)
                        return std::ranges::all_of(runde().startnummern, [&](int nr) {
                            const auto p = std::ranges::find(papier, nr);
                            return std::max(0, zettelsumme(runde(), id, nr)) == (p == papier.end() ? 0 : tasten[static_cast<std::size_t>(p - papier.begin())]);
                        });
                    for (std::size_t d = 0; d < kreuzt.size(); ++d)
                        for (std::size_t z = 0; z < runde().startnummern.size(); ++z)
                            if ((runde().wertungen[jeTanz ? static_cast<std::size_t>(teil) : d][z][static_cast<std::size_t>(w)] != 0)
                                != (std::find(kreuzt[d].begin(), kreuzt[d].end(), runde().startnummern[z]) != kreuzt[d].end()))
                                return false;
                    return true;
                };
                if (tabelle || !frueh)
                    eingabe(tf);
                else
                    eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
                ++zettelZahl;
                const bool gleich = uebernommen(), stimmt = wieAufDemPapier();
                // Gemischter Stapel: Vor dem letzten Feld wird immer gefragt, und wenn eine Zeile fehlt, auch bei einem Kreuz in der letzten.
                const bool mitFrage = gemischt && (frueh || (!bekannt.empty() && bekannt != papier) || (tasten.back() != 0 && static_cast<int>(papier.size()) < n));
                if (!gleich && !daneben && stimmt && !mitFrage)
                    ++unnoetig;
                if (!gleich && !stimmt && ohneF8) { // angehalten: jetzt F8, neu antworten, noch einmal von vorn
                    ++verrutscht;
                    druecke(tf, Qt::Key_F8);
                    antworte(papier);
                    tippeVon(0, tasten.size());
                    eingabe(tf);
                }
                for (int i = 0; i < 2 && !uebernommen(); ++i) // vor dem letzten Feld geht die Eingabetaste nur ein Feld weiter: dann meldet erst Strg+Eingabe
                    eingabe(tf, Qt::KeypadModifier | Qt::ControlModifier);
                if (!uebernommen() || !wieAufDemPapier() || (gleich && (daneben || !stimmt)))
                    still << QStringLiteral("Lauf %1 Fall %2 Zettel %3/%4").arg(lauf).arg(wann).arg(w).arg(teil);
            }
        }
        tf->close();
    }
    pruefe(still.isEmpty() && zettelZahl > 200 && nachfragen > 60 && vergessen > 10 && verrutscht > 10, QStringLiteral("Nicht angetreten, Zufallslauf: %1 Zettel, %2 Antworten, %4-mal F8 vergessen, %5 angehalten, keiner still falsch (%3)")
                                                                        .arg(zettelZahl).arg(nachfragen).arg(still.join(u',')).arg(vergessen).arg(verrutscht));
    pruefe(unnoetig == 0, QStringLiteral("Nicht angetreten, Zufallslauf: richtige Zettel werden ohne Nachfrage angenommen (%1 angehalten)").arg(unnoetig));
    vorschauAbfangen() = vorher;
}

// Befunde der Prüfrunde vom 31.12.2026 zu Runden, Schnitt und Turnierfenster.
static void rundenBefundeTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    qInfo("Befunde zu Runden und Turnierfenster");
    constexpr int paare = 9;
    TurnierFenster *tf = nullptr;
    AblaufSeite *a = nullptr;
    auto turnier = [&f]() -> Turnier & { return const_cast<Turnier &>(f.veranstaltung().turniere.front()); };
    auto richteEin = [&] {
        a = tf->ablauf();
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
        a->setzeMeldung([](const QString &, const QString &text) { qInfo("Ablauf: %s", qPrintable(text)); });
        a->setzeUhr([] { return std::string("2026-12-19T10:00:00"); });
    };
    auto zeigeFenster = [&] {
        tf = f.oeffneTurnierfenster(0);
        tf->activateWindow();
        richteEin();
        QApplication::processEvents();
    };
    auto lade = [&](int gemeldet) {
        Veranstaltung v = demoVeranstaltung();
        v.turniere.resize(1);
        Turnier &t = v.turniere.front();
        t.runden.clear();
        t.meldungen.clear();
        t.ablauf = {};
        for (int i = 0; i < gemeldet; ++i) {
            Meldung m;
            m.starterId = v.starter[static_cast<std::size_t>(i)].id;
            m.startnummer = 101 + i;
            t.meldungen.push_back(m);
        }
        f.setzeVeranstaltung(v);
        zeigeFenster();
    };
    auto bisVorrunde = [&] {
        lade(paare);
        a->weiter();
        a->alleAnwesend();
        a->weiter();
        a->lose(2);
    };
    auto tippe = [](int key, const QString &text) { // an das Feld mit der Tastatur, wie beim Tippen
        if (QWidget *w = QApplication::focusWidget()) {
            QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
            QApplication::sendEvent(w, &e);
        }
        QApplication::processEvents(); // Tabellenfelder übernehmen erst in der Ereignisschleife
    };

    // PF-1: Fenster mitten in der Eingabe geschlossen und neu geöffnet, sofort weitergetippt. Nichts geht verloren.
    for (const auto &[art, maske, name] : {std::tuple{Eingabeart::Einzelkreuze, Eingabemaske::Zettel, QStringLiteral("Zettel")},
                                           {Eingabeart::Einzelkreuze, Eingabemaske::Tanz, QStringLiteral("je Tanz")},
                                           {Eingabeart::Kreuzsumme, Eingabemaske::Zettel, QStringLiteral("Kreuzsummen")}}) {
        bisVorrunde();
        const int i = a->eingabeIndex(art, maske);
        a->eingabeart()->setCurrentIndex(i);
        emit a->eingabeart()->activated(i);
        a->weiter();
        const Runde &r = turnier().runden.front();
        const bool summen = art == Eingabeart::Kreuzsumme;
        if (summen) {
            tippe(Qt::Key_4, QStringLiteral("4"));
            tippe(Qt::Key_Return, QStringLiteral("\r"));
            tippe(Qt::Key_3, QStringLiteral("3")); // steht noch offen im Feld, ohne Eingabetaste
        } else {
            for (const QString &x : {QStringLiteral("x"), QStringLiteral("-"), QStringLiteral("x")})
                tippe(x == QStringLiteral("x") ? Qt::Key_X : Qt::Key_Minus, x);
        }
        const auto wert = [&](int p) { return summen ? r.kreuzsummen[static_cast<std::size_t>(p)] : r.wertungen[0][static_cast<std::size_t>(p)][0]; };
        tf->close();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
        const bool bewahrt = summen ? wert(0) == 4 && wert(1) == 3 : wert(0) == 1 && wert(1) == 0 && wert(2) == 1;
        zeigeFenster();
        tf->aktualisiere(); // verzögerter Abgleich des Hauptfensters nach den letzten Eingaben
        const QLabel *hinweis = maske == Eingabemaske::Tanz ? a->tanzmaske()->stand() : a->zettelStand();
        const bool stand = summen || (hinweis->isVisibleTo(a) && hinweis->text().contains(QStringLiteral("weiter bei Nr. 104")));
        if (summen) {
            tippe(Qt::Key_5, QStringLiteral("5"));
            tf->aktualisiere(); // Abgleich mitten im Tippen
            QApplication::processEvents();
            tippe(Qt::Key_Return, QStringLiteral("\r"));
        } else {
            tippe(Qt::Key_X, QStringLiteral("x"));
        }
        const bool gelandet = summen ? wert(0) == 4 && wert(2) == 5 : wert(0) == 1 && wert(3) == 1;
        const QString fokus = QApplication::focusWidget() ? QString::fromLatin1(QApplication::focusWidget()->metaObject()->className()) : QStringLiteral("keiner");
        pruefe(bewahrt && stand && gelandet,
               QStringLiteral("Turnierfenster neu geöffnet (%1): Eingaben erhalten (%2), Hinweis (%3), die nächste Taste landet im offenen Feld (%4, Fokus %5)")
                   .arg(name).arg(bewahrt).arg(stand).arg(gelandet).arg(fokus));
        tf->close();
    }

    // R4-PF-1 (Prüfrunde 4, 2027-01-01): Angefangen ist der Zettel des dritten Wertungsrichters, der erste fehlt noch. Nach dem
    // Neuöffnen steht der angefangene da, nicht der erste offene.
    for (const auto &[endrunde, art, maske, name] : {std::tuple{false, Eingabeart::Einzelkreuze, Eingabemaske::Zettel, QStringLiteral("Kreuze, Zettel")},
                                                     {false, Eingabeart::Einzelkreuze, Eingabemaske::Tanz, QStringLiteral("Kreuze je Tanz")},
                                                     {false, Eingabeart::Kreuzsumme, Eingabemaske::Summenzettel, QStringLiteral("Kreuzsummen je Wertungsrichter")},
                                                     {true, Eingabeart::Einzelkreuze, Eingabemaske::Zettel, QStringLiteral("Endrunde, Zettel")},
                                                     {true, Eingabeart::Einzelkreuze, Eingabemaske::Tanz, QStringLiteral("Endrunde je Tanz")}}) {
        lade(endrunde ? 6 : paare); // sechs Paare tanzen gleich die Endrunde
        a->weiter();
        a->alleAnwesend();
        a->weiter();
        a->lose(endrunde ? 1 : 2);
        const int i = a->eingabeIndex(art, maske);
        a->eingabeart()->setCurrentIndex(i);
        emit a->eingabeart()->activated(i);
        a->weiter();
        const Runde &r = turnier().runden.front();
        const bool summen = art == Eingabeart::Kreuzsumme, inMaske = maske != Eingabemaske::Zettel;
        constexpr int wr = 2;
        const int id = effektiveWertungsrichter(turnier(), r)[wr];
        const auto wert = [&](int p, int w) {
            return summen ? zettelsumme(r, effektiveWertungsrichter(turnier(), r)[static_cast<std::size_t>(w)], r.startnummern[static_cast<std::size_t>(p)])
                          : r.wertungen[0][static_cast<std::size_t>(p)][static_cast<std::size_t>(w)];
        };
        const auto tippeWert = [&](int x) {
            if (!endrunde && !summen) {
                tippe(Qt::Key_X, QStringLiteral("x"));
                return;
            }
            tippe(Qt::Key_0 + x, QString::number(x)); // eine Ziffer je Feld, die Marke geht von selbst weiter
        };
        const auto waehle = [&](int w) { inMaske ? a->tanzmaske()->waehleRichter(w) : emit a->zettelLeiste()->geklickt(w); };
        waehle(wr);
        if (inMaske && !endrunde && !summen)
            a->tanzmaske()->tabelle()->setFocus(); // sonst stünde die Schnelleingabe bereit
        for (int x : {1, 2, 3})
            tippeWert(x);
        const bool getippt = istPlatzierungsrunde(r) == endrunde && r.maske == maske && wert(0, wr) > 0 && wert(1, wr) > 0 && wert(2, wr) > 0 && wert(0, 0) <= 0;
        tf->close();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
        zeigeFenster();
        const int gewaehlt = inMaske ? a->tanzmaske()->richter() : a->zettelLeiste()->index();
        const QLabel *hinweis = inMaske ? a->tanzmaske()->stand() : a->zettelStand();
        // Der Endrundenzettel nennt das Feld nicht eigens, dort steht nur die Marke.
        const bool stand = (endrunde && !inMaske) || (hinweis->isVisibleTo(a) && hinweis->text().contains(QStringLiteral("weiter bei Nr. 104")));
        const QString text = hinweis->text();
        if (inMaske && !endrunde && !summen)
            a->tanzmaske()->tabelle()->setFocus();
        tippeWert(4);
        const bool gelandet = wert(3, wr) > 0 && wert(0, 0) <= 0;
        pruefe(getippt && id > 0 && gewaehlt == wr && stand && gelandet,
               QStringLiteral("R4-PF-1, %1: neu geöffnet steht der angefangene Zettel da (getippt %2, Wertungsrichter %3, Hinweis „%4“, nächste Taste dort %5)")
                   .arg(name).arg(getippt).arg(gewaehlt).arg(text).arg(gelandet));
        tf->close();
    }

    // PF-2: „Korrigieren …“ tippt sich wie die Erfassung.
    {
        KreuzTabelle k;
        k.setRowCount(4);
        k.setColumnCount(2);
        const auto taste = [&k](int key, const QString &text) {
            QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
            QApplication::sendEvent(&k, &e);
        };
        const auto bild = [&k] {
            QString s;
            for (int z = 0; z < 4; ++z)
                s += k.kreuz(z, 0) ? u'x' : u'-';
            return s + QString::number(k.currentRow()) + QString::number(k.currentColumn());
        };
        for (int z = 0; z < 4; ++z)
            k.setzeKreuz(z, 0, true);
        k.setCurrentCell(0, 0);
        for (const QString &x : {QStringLiteral("x"), QStringLiteral("x"), QStringLiteral("-"), QStringLiteral("x")})
            taste(x == QStringLiteral("x") ? Qt::Key_X : Qt::Key_Minus, x);
        const QString buchstaben = bild();
        k.setCurrentCell(0, 0);
        for (const QString &x : {QStringLiteral("0"), QStringLiteral("1"), QStringLiteral("+"), QStringLiteral("/")})
            taste(0, x);
        const QString block = bild();
        k.setCurrentCell(0, 0);
        taste(Qt::Key_Space, QStringLiteral(" "));
        taste(Qt::Key_Backspace, {}); // nimmt die letzte Eingabe zurück, nicht das Kreuz des nächsten Paars
        pruefe(buchstaben == QStringLiteral("xx-x01") && block == QStringLiteral("-xx-01") && bild() == QStringLiteral("-xx-00"),
               QStringLiteral("Korrigieren: Tasten setzen und löschen wie beim Erfassen, ohne umzuschalten (%1, %2, %3)").arg(buchstaben, block, bild()));
    }

    // TL-1, UX-5: Vorrunde mit lauter verschiedenen Kreuzzahlen, jeder Schnitt ist möglich.
    bisVorrunde();
    a->weiter();
    const auto setzeKreuze = [&](const std::vector<int> &reihe) { // reihe[0] hat die meisten Kreuze
        Runde &r = turnier().runden.front();
        for (std::size_t i = 0; i < reihe.size(); ++i) {
            int noch = 2 * static_cast<int>(reihe.size() - i);
            for (auto &tanz : r.wertungen)
                for (int &x : tanz[static_cast<std::size_t>(reihe[i])])
                    x = noch-- > 0;
        }
        r.erfassteZettel = effektiveWertungsrichter(turnier(), r);
    };
    setzeKreuze({0, 1, 2, 3, 4, 5, 6, 7, 8});
    a->zeige(0);
    a->weiter();
    {
        const Schnittanalyse an = schnittanalyse(turnier(), 0, regelnDesTurniers(f.veranstaltung(), turnier()));
        int verboten = 0;
        QStringList erlaubt;
        for (const Schnittoption &o : an.optionen) {
            const bool nie = an.optionen[static_cast<std::size_t>(schnittoption(an, o.paare))].zulaessigkeit == Zulaessigkeit::Unzulaessig;
            if (nie)
                verboten = o.paare;
            else if (!erlaubt.contains(QString::number(o.paare)))
                erlaubt << QString::number(o.paare);
        }
        a->waehleSchnitt(verboten);
        const QString status = a->statusZeile()->text();
        pruefe(turnier().ablauf.schritt == Ablaufschritt::Qualifikation && verboten > 0 && !erlaubt.isEmpty() && !a->begruendung()->isVisibleTo(a)
                   && !a->weiterKnopf()->isEnabled() && status.contains(QStringLiteral("Zulässig: %1.").arg(erlaubt.join(QStringLiteral(", ")))),
               QStringLiteral("Qualifikation: unzulässige Paarzahl (%1) ohne Begründungsfeld, die zulässigen stehen dabei (%2)").arg(verboten).arg(status));
        const auto berichtHat = [&](const QString &was) {
            const Dokument d = erzeuge(f.veranstaltung(), {Liste::Turnierbericht, 0, 0});
            for (const auto &x : d.abschnitte)
                for (const auto &z : x.zeilen)
                    if (z.zellen.join(u' ').contains(was))
                        return true;
            return false;
        };
        emit a->begruendung()->textEdited(QStringLiteral("Testgrund Halle"));
        const bool vorher = berichtHat(QStringLiteral("Testgrund Halle"));
        a->waehleSchnitt(verboten);
        const bool bleibt = turnier().runden.front().schnittBegruendung == "Testgrund Halle"; // dieselbe Zahl: nichts verworfen
        a->waehleSchnitt(6);
        pruefe(vorher && bleibt && turnier().runden.front().schnittBegruendung.empty() && !berichtHat(QStringLiteral("Testgrund Halle"))
                   && !a->begruendung()->isVisibleTo(a),
               QStringLiteral("Qualifikation: Mit einer anderen Paarzahl verfällt die Begründung und steht nicht im Turnierbericht"));
        turnier().runden.front().schnittBegruendung = "Testgrund Halle";
        turnier().runden.front().schnitt = 0; // gilt nicht mehr: der Vorschlag tritt an die Stelle
        a->zeige(0);
        pruefe(turnier().runden.front().schnitt == 6 && turnier().runden.front().schnittBegruendung.empty(),
               QStringLiteral("Qualifikation: Auch der Vorschlag anstelle einer ungültigen Zahl übernimmt deren Begründung nicht"));
    }

    // TL-2: Ausfall in der Endrunde.
    a->weiter(); // Endrunde angelegt
    a->weiter();
    const auto endrunde = [&]() -> Runde & { return turnier().runden.back(); };
    const int nw = static_cast<int>(effektiveWertungsrichter(turnier(), endrunde()).size());
    const auto werte = [&](int von, int bis) {
        for (auto &tanz : endrunde().wertungen)
            for (std::size_t p = 0; p < tanz.size(); ++p)
                for (int w = von; w < bis; ++w)
                    tanz[p][static_cast<std::size_t>(w)] = static_cast<int>(p) + 1;
    };
    werte(0, 2);
    a->zeige(0);
    {
        QString ohneHaken, mitHaken, leerer, voller;
        QTimer::singleShot(0, a, [&] {
            QWidget *d = QApplication::activeModalWidget();
            if (!d)
                return;
            auto *wer = d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"));
            auto *haken = d->findChild<QCheckBox *>(QStringLiteral("wrAusfallStreichen"));
            auto *geltung = d->findChild<QLabel *>(QStringLiteral("ablaufstatus"));
            d->findChild<QRadioButton *>(QStringLiteral("wrAusfallWeiter"))->setChecked(true);
            wer->setCurrentIndex(0);
            voller = haken->text();
            wer->setCurrentIndex(nw - 1);
            leerer = haken->text();
            ohneHaken = geltung->text();
            haken->setChecked(true);
            mitHaken = geltung->text();
            d->close();
        });
        a->wrAusfallAktion()->trigger();
        pruefe(ohneHaken.contains(QStringLiteral("ist die letzte")) && !ohneHaken.contains(QStringLiteral("nächsten Runde"))
                   && ohneHaken.contains(QStringLiteral("„Auch in der laufenden Runde“ ankreuzen"))
                   && mitHaken.contains(QStringLiteral("ohne den Ausgefallenen")) && !mitHaken.contains(QStringLiteral("nächsten Runde")),
               QStringLiteral("Ausfall in der Endrunde: Hinweis nennt keine nächste Runde und folgt dem Haken (%1 | %2)").arg(ohneHaken, mitHaken));
        pruefe(voller.contains(QStringLiteral("streichen")) && !leerer.isEmpty() && !leerer.contains(QStringLiteral("streichen")),
               QStringLiteral("Ausfall in der Endrunde: Ohne erfasste Wertung ist vom Streichen keine Rede (%1)").arg(leerer));
    }

    // PF-3: Vorrunde nach der Endrunde korrigiert, ein anderes Paar käme weiter.
    werte(0, nw);
    a->zeige(0);
    const QString passtNicht = QStringLiteral("Das Starterfeld passt nach einer Korrektur nicht mehr");
    const bool vorherStill = !a->hinweise()->text().contains(passtNicht);
    setzeKreuze({0, 1, 2, 3, 4, 6, 5, 7, 8});
    a->zeige(0);
    const bool beimWerten = turnier().ablauf.schritt == Ablaufschritt::Wertung && a->hinweise()->isVisibleTo(a) && a->hinweise()->text().contains(passtNicht);
    a->weiter();
    pruefe(vorherStill && beimWerten && turnier().ablauf.schritt == Ablaufschritt::Endrundenergebnis && a->hinweise()->isVisibleTo(a)
               && a->hinweise()->text().contains(passtNicht),
           QStringLiteral("Korrigierte Vorrunde: Endrunde und Ergebnis nennen das unpassende Starterfeld (%1)").arg(a->hinweise()->text()));

    // UX-6: Strg+P im Turnierfenster.
    if (f.druckDialog())
        f.druckDialog()->close();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    tf->activateWindow();
    warte();
    const bool ohneDialog = !f.druckDialog() && tf->isActiveWindow();
#ifdef Q_OS_MACOS
    // Auf dem Mac schlägt die Cocoa-Anbindung die Kürzel nach, nicht Qt beim Tastendruck; „offscreen“ hat keine.
    QWindowSystemInterface::handleShortcutEvent(tf->windowHandle(), 0, Qt::Key_P, Qt::ControlModifier, 0, 0, 0);
#endif
    for (const QEvent::Type art : {QEvent::KeyPress, QEvent::KeyRelease})
        QWindowSystemInterface::handleKeyEvent(tf->windowHandle(), art, Qt::Key_P, Qt::ControlModifier);
    warte();
    pruefe(ohneDialog && f.druckDialog() && f.druckDialog()->auswahl().turnier() == 0, QStringLiteral("Turnierfenster: Strg+P öffnet „Listen drucken“ mit diesem Turnier"));
    if (f.druckDialog())
        f.druckDialog()->close();

    // UX-4: fehlende Rolle am Turnierende, zu wenige Meldungen vor dem Start: Abhilfe daneben.
    turnier().rollen.beisitzerIds.clear();
    a->weiter();
    {
        QPushButton *knopf = nullptr;
        for (int i = 0; i < a->offenePunkte()->count(); ++i)
            if (auto *z = a->offenePunkte()->item(i); z->text().startsWith(QStringLiteral("Beisitzer nicht benannt")))
                knopf = a->offenePunkte()->itemWidget(z)->findChild<QPushButton *>();
        if (knopf)
            knopf->click();
        warte();
        auto *reiter = f.turnierSeite() ? f.turnierSeite()->findChild<QTabWidget *>() : nullptr;
        pruefe(turnier().ablauf.schritt == Ablaufschritt::Turnierende && knopf && reiter && reiter->tabText(reiter->currentIndex()) == QStringLiteral("Turnierleitung"),
               QStringLiteral("Turnierende: „Beisitzer nicht benannt“ führt per Knopf zur Turnierleitung"));
    }
    tf->close();
    lade(1);
    {
        auto *knopf = a->findChild<QPushButton *>(QStringLiteral("starterHinzufuegen"));
        const bool da = knopf && knopf->isVisibleTo(a) && a->statusZeile()->text().contains(QStringLiteral("Weniger als zwei"));
        QString dialog;
        if (da) {
            QTimer::singleShot(0, [&dialog] {
                if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                    dialog = d->windowTitle();
                    d->reject();
                }
            });
            knopf->click();
        }
        const QString reiter = tf->reiter()->tabText(tf->reiter()->currentIndex());
        tf->close();
        lade(paare);
        knopf = a->findChild<QPushButton *>(QStringLiteral("starterHinzufuegen"));
        pruefe(da && dialog == QStringLiteral("Starter hinzufügen") && reiter == QStringLiteral("Startliste") && knopf && !knopf->isVisibleTo(a),
               QStringLiteral("Prüfung: „Weniger als zwei gemeldete Paare“ bietet „Starter hinzufügen …“ (%1, %2)").arg(dialog, reiter));
    }
    tf->close();
}

// Kleinere Befunde der Prüfrunde vom 31.12.2026: TL-5 bis TL-7, PF-4, PF-5, UX-13, GV-07.
static void rundenKleinigkeitenTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    qInfo("Kleinere Befunde zu Runden und Erfassung");
    TurnierFenster *tf = nullptr;
    AblaufSeite *a = nullptr;
    QString gemeldet;
    auto turnier = [&f](std::size_t i = 0) -> Turnier & { return const_cast<Turnier &>(f.veranstaltung().turniere[i]); };
    auto frageJa = [&] { a->setzeRueckfrage([](const QString &, const QString &) { return true; }); };
    auto lade = [&](int paare) { // zwei gleiche Turniere, das erste offen und in der Rundenermittlung
        Veranstaltung v = demoVeranstaltung();
        v.turniere.resize(1);
        Turnier &t = v.turniere.front();
        t.runden.clear();
        t.meldungen.clear();
        t.ablauf = {};
        for (int i = 0; i < paare; ++i) {
            Meldung m;
            m.starterId = v.starter[static_cast<std::size_t>(i)].id;
            m.startnummer = 101 + i;
            t.meldungen.push_back(m);
        }
        v.turniere.push_back(t);
        v.turniere.back().id = t.id + 1;
        f.setzeVeranstaltung(v);
        tf = f.oeffneTurnierfenster(0);
        tf->activateWindow();
        a = tf->ablauf();
        frageJa();
        a->setzeMeldung([&](const QString &, const QString &text) { gemeldet = text; });
        a->setzeUhr([] { return std::string("2026-12-19T10:00:00"); });
        a->weiter();
        a->alleAnwesend();
        a->weiter();
        QApplication::processEvents();
    };

    // TL-6: gleichnamige Turniere.
    lade(9);
    {
        TurnierFenster *zweites = f.oeffneTurnierfenster(1);
        const auto titel = [&] {
            tf->aktualisiere();
            zweites->aktualisiere();
            return std::pair(tf->windowTitle(), zweites->windowTitle());
        };
        turnier(0).uhrzeit = "10:00";
        turnier(1).uhrzeit = "14:30";
        const auto zeit = titel();
        turnier(1).uhrzeit = "10:00";
        const auto gleich = titel();
        turnier(1).datum = "2026-12-20";
        const auto tag = titel();
        turnier(1).titel = "Anderes Turnier";
        const auto verschieden = titel();
        pruefe(zeit.first.contains(QStringLiteral("(10:00)")) && zeit.second.contains(QStringLiteral("(14:30)")) && gleich.first != gleich.second
                   && tag.first != tag.second && tag.second.contains(QStringLiteral("20.12.")) && !verschieden.first.contains(QStringLiteral("(10:00)"))
                   && verschieden.first.startsWith(tf->titel() + QStringLiteral(" –")),
               QStringLiteral("Gleichnamige Turniere: Fenstertitel unterscheiden sich (%1 | %2 | %3)").arg(zeit.second, gleich.second, tag.second));
        zweites->close();
        tf->activateWindow();
    }

    // TL-5: Gruppenzahl und Losart über einer Auslosung, zu der sie nicht passen.
    {
        auto *hinweis = a->findChild<QLabel *>(QStringLiteral("losHinweis"));
        auto *losart = a->findChild<QComboBox *>(QStringLiteral("losart"));
        const auto zeigt = [&] { return hinweis && hinweis->isVisibleTo(a) && hinweis->text().contains(QStringLiteral("Neu auslosen")); };
        const auto waehle = [&](int i) {
            losart->setCurrentIndex(i);
            emit losart->activated(i);
        };
        waehle(0);
        const bool ohneLos = !zeigt();
        a->lose(2);
        const bool frisch = !zeigt();
        a->gruppenFeld()->setValue(3);
        const bool zahl = zeigt();
        a->gruppenFeld()->setValue(2);
        const bool zurueck = !zeigt();
        waehle(1);
        const bool art = zeigt();
        a->zurueck();
        a->weiter();
        const bool wieder = turnier().ablauf.schritt == Ablaufschritt::Rundenermittlung && turnier().runden.front().auslosung.jeTanz && zeigt();
        a->lose(2);
        const bool neuGelost = !turnier().runden.front().auslosung.jeTanz && !zeigt();
        waehle(2);
        const bool fest = zeigt();
        a->lose(2);
        pruefe(ohneLos && frisch && zahl && zurueck && art && wieder && neuGelost && fest && !zeigt(),
               QStringLiteral("Auslosung: Hinweis, wenn Gruppenzahl oder Losart nicht zur vorhandenen passen (%1%2%3%4%5%6%7%8)")
                   .arg(ohneLos).arg(frisch).arg(zahl).arg(zurueck).arg(art).arg(wieder).arg(neuGelost).arg(fest));
    }

    // GV-07: Paar in die auf den Digis offene Runde aufgenommen.
    a->weiter();
    {
        DigiDienst &digi = f.server().digi();
        const int id = turnier().id;
        warte();
        digi.setzePinFreigabe(id, true, QStringLiteral("Test"));
        const auto offen = [&] { // Paare der gültigen Freigabe
            for (const DigiFreigabe &x : digi.freigaben())
                if (x.turnierId == id && x.passt)
                    return static_cast<int>(x.startnummern.size());
            return 0;
        };
        const int vorher = offen();
        Meldung m;
        m.starterId = f.veranstaltung().starter[9].id;
        m.startnummer = 110;
        m.anwesenheit = Anwesenheit::Anwesend;
        turnier().meldungen.push_back(m);
        gemeldet.clear();
        const bool aufgenommen = a->nimmNachtragAuf();
        warte();
        pruefe(vorher == 9 && aufgenommen && offen() == 10 && gemeldet.contains(QStringLiteral("übernehmen die geänderte Runde von selbst"))
                   && !gemeldet.contains(QStringLiteral("neu frei")),
               QStringLiteral("Paar in die offene Runde aufgenommen: Digis bekommen sie von selbst (%1, %2), die Meldung verlangt keine Freigabe (%3)")
                   .arg(vorher).arg(offen()).arg(gemeldet.section(u'\n', -2)));
        digi.setzePinFreigabe(id, false, QStringLiteral("Test"));
        warte();
    }

    // UX-13: Die Tastenhilfe verschwindet beim Tippen.
    ZettelTabelle *z = a->zettel();
    ZettelLeiste *leiste = a->zettelLeiste();
    leiste->knopf(0)->click();
    {
        auto *hilfe = a->findChild<QPushButton *>(QStringLiteral("tastenhilfe"));
        hilfe->click();
        QApplication::processEvents();
        const bool da = QToolTip::isVisible();
        warte();
        const bool bleibt = QToolTip::isVisible();
        druecke(tf, Qt::Key_X, QStringLiteral("x"));
        warte(); // blendet kurz verzögert aus
        pruefe(da && bleibt && !QToolTip::isVisible() && turnier().runden.front().wertungen[0][0][0] == 1,
               QStringLiteral("Zettel: Tastenhilfe verschwindet mit der ersten Taste (%1%2)").arg(da).arg(bleibt));
        QToolTip::hideText();
        druecke(tf, Qt::Key_Backspace);
    }

    // PF-4: Abweichung am letzten Feld gemeldet und ohne Eingabetaste berichtigt.
    {
        const Runde &r = turnier().runden.front();
        const int soll = r.zuQualifizieren;
        const auto tippe = [&] { // im ersten Tanz ein Kreuz zu viel
            z->setCurrentCell(0, 0);
            for (int d = 0; d < z->columnCount(); ++d)
                for (int p = 0; p < z->rowCount(); ++p)
                    ziffer(tf, p < soll + (d == 0 ? 1 : 0) ? 1 : 0);
        };
        const auto erfasst = [&](int i) { return zettelErfasst(turnier(), r, leiste->id(i)); };
        tippe();
        const bool genannt = a->statusZeile()->text().contains(QStringLiteral("%1 statt %2").arg(soll + 1).arg(soll));
        z->setCurrentCell(soll, 0);
        ziffer(tf, 0);
        const bool stimmt = a->zettelStand()->text().contains(QStringLiteral("Kreuzzahl stimmt"));
        eingabe(tf);
        pruefe(genannt && stimmt && erfasst(0) && leiste->index() == 1,
               QStringLiteral("Papierzettel: am letzten Feld gemeldete Abweichung berichtigt, eine Eingabetaste übernimmt (%1%2)").arg(genannt).arg(stimmt));
        leiste->knopf(1)->click();
        warte();
        tippe();
        eingabe(tf, Qt::ControlModifier);
        const bool zeigtStelle = !erfasst(1) && leiste->index() == 1 && z->currentRow() == 0 && z->currentColumn() == 0;
        eingabe(tf, Qt::ControlModifier);
        pruefe(zeigtStelle && erfasst(1), QStringLiteral("Papierzettel: Strg+Eingabe am letzten Feld zeigt erst die Stelle, dann übernimmt sie"));
    }

    // TL-7: Der Knopf sagt, was geschieht.
    {
        const auto frage = [&](const std::function<void()> &aktion) {
            std::pair<QString, QString> gezeigt;
            QTimer::singleShot(0, a, [&gezeigt] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    gezeigt = {box->button(QMessageBox::Yes)->text().remove(u'&'), box->text()};
                    box->button(QMessageBox::Cancel)->click();
                }
            });
            a->setzeRueckfrage({});
            aktion();
            frageJa();
            return gezeigt;
        };
        const auto [knopf, text] = frage([&] { a->storniere(); });
        for (auto &tanz : turnier().runden.front().wertungen)
            for (auto &zeile : tanz)
                std::fill(zeile.begin(), zeile.end(), 0);
        turnier().runden.front().erfassteZettel.clear();
        const auto [knopf2, ohneWertung] = frage([&] { a->storniere(); });
        pruefe(knopf == QStringLiteral("Runde stornieren") && knopf2 == knopf && text.contains(QStringLiteral("gelöscht")) && turnier().runden.size() == 1
                   && ohneWertung.contains(QStringLiteral("(noch ohne Wertungen) wird gelöscht")) && !ohneWertung.contains(QStringLiteral("ersetzt")),
               QStringLiteral("„Runde stornieren“ wird mit „%1“ bestätigt, von Ersetzen ist keine Rede (%2)").arg(knopf, ohneWertung.section(u'\n', 2, 2)));
    }
    tf->close();

    // PF-5: doppelter Platz im Endrundenzettel.
    lade(6);
    for (int i = 0; i < 3 && turnier().ablauf.schritt != Ablaufschritt::Wertung; ++i) {
        if (turnier().ablauf.schritt == Ablaufschritt::Rundenermittlung && !hatAuslosung(turnier().runden.front()))
            a->lose(1);
        a->weiter();
    }
    z = a->zettel();
    leiste = a->zettelLeiste();
    warte();
    {
        for (int d = 0; d < z->columnCount(); ++d)
            for (int p = 0; p < z->rowCount(); ++p)
                ziffer(tf, d == 1 && p == 3 ? 3 : p + 1); // im zweiten Tanz 1 2 3 3 5 6
        const auto markiert = [&] {
            QStringList l;
            for (int d = 0; d < z->columnCount(); ++d)
                for (int p = 0; p < z->rowCount(); ++p)
                    if (z->item(p, d)->background().color() == markierung(Farbrolle::Fehler, 70) && z->item(p, d)->data(kDoppelterPlatz).toBool())
                        l << QStringLiteral("%1/%2").arg(p).arg(d);
            return l.join(u' ');
        };
        const QString doppelt = markiert();
        eingabe(tf);
        const bool dort = leiste->index() == 0 && z->currentRow() == 2 && z->currentColumn() == 1;
        z->setCurrentCell(3, 1);
        ziffer(tf, 4);
        const QString danach = markiert();
        eingabe(tf);
        pruefe(doppelt == QStringLiteral("2/1 3/1") && dort && danach.isEmpty() && zettelErfasst(turnier(), turnier().runden.front(), leiste->id(0))
                   && leiste->index() == 1,
               QStringLiteral("Endrundenzettel: beide Felder mit doppeltem Platz markiert (%1), Eingabe springt zum ersten (%2)").arg(doppelt).arg(dort));
    }
    tf->close();
}

void erfassungTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    rundenBefundeTest(f, pruefe);
    rundenKleinigkeitenTest(f, pruefe);
    maskenTest(f, bildPfad, pruefe);
    papierfolgeTest(f, pruefe);
    nichtAngetretenTest(f, bildPfad, pruefe);
    constexpr int paare = 48;
    qInfo("Papierzettel tippen (%d Paare)", paare);
    Veranstaltung v = demoVeranstaltung();
    v.turniere.resize(1);
    Turnier &vorlage = v.turniere.front();
    vorlage.runden.clear();
    vorlage.meldungen.clear();
    vorlage.ablauf = {};
    while (static_cast<int>(v.starter.size()) < paare) {
        Starter s = v.starter.front();
        s.id = naechsteId(v.starter);
        s.globaleNummer = 100 + s.id;
        s.partner.nachname = "Testpaar " + std::to_string(s.id);
        v.starter.push_back(s);
    }
    for (int i = 0; i < paare; ++i) {
        Meldung m;
        m.starterId = v.starter[static_cast<std::size_t>(i)].id;
        m.startnummer = 101 + i;
        vorlage.meldungen.push_back(m);
    }
    f.setzeVeranstaltung(v);
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    tf->resize(1280, 760); // Notebook im Turnierbüro
    AblaufSeite *a = tf->ablauf();
    a->setzeRueckfrage([](const QString &, const QString &) { return true; });
    a->setzeMeldung([](const QString &, const QString &text) { qInfo("Ablauf: %s", qPrintable(text)); });
    a->setzeUhr([] { return std::string("2026-12-19T10:00:00"); });
    const Turnier &t = f.veranstaltung().turniere.front();
    auto bild = [&](const QString &name) {
        if (bildPfad.isEmpty())
            return;
        QApplication::processEvents();
        tf->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("erfassung-%1.png").arg(name)));
    };
    a->weiter();
    a->alleAnwesend();
    a->weiter();
    a->lose(4);
    pruefe(a->weiter() && t.ablauf.schritt == Ablaufschritt::Wertung, QStringLiteral("Papierzettel: Erfassung der Vorrunde offen"));
    if (t.ablauf.schritt != Ablaufschritt::Wertung)
        return;
    QWidget *fenster = tf;
    ZettelTabelle *z = a->zettel();
    ZettelLeiste *leiste = a->zettelLeiste();
    // Runde 0 über den Index holen: das Anlegen der nächsten Runde verschiebt den Speicher.
    auto runde = [&t](int ri) -> const Runde & { return t.runden[static_cast<std::size_t>(ri)]; };
    const int taenze = z->columnCount(), soll = runde(0).zuQualifizieren;
    auto kreuz = [&](int d, int p) { return (p + 7 * d) % paare < soll; };
    int tasten = 0;
    qint64 langsamste = 0;
    // Ein Zettel, wie er gedruckt ist: bei 48 Paaren und 5 Tänzen hat jeder Tanz seinen Zettel mit allen Paaren.
    const int block = std::min(paare, zettelaufteilung(t, runde(0)).block());
    auto tippe = [&](const std::function<bool(int, int)> &wert) {
        for (int von = 0; von < paare; von += block)
            for (int d = 0; d < taenze; ++d)
                for (int p = von; p < std::min(paare, von + block); ++p) {
                    QElapsedTimer eine;
                    eine.start();
                    ziffer(fenster, wert(d, p) ? 1 : 0);
                    QApplication::processEvents();
                    langsamste = std::max(langsamste, eine.nsecsElapsed());
                    ++tasten;
                }
    };
    auto stimmt = [&](int w) {
        for (int d = 0; d < taenze; ++d)
            for (int p = 0; p < paare; ++p)
                if ((runde(0).wertungen[static_cast<std::size_t>(d)][static_cast<std::size_t>(p)][static_cast<std::size_t>(w)] != 0) != kreuz(d, p))
                    return false;
        return true;
    };
    auto erfasst = [&](int w) { return zettelErfasst(t, runde(0), leiste->id(w)); };

    QElapsedTimer uhr;
    uhr.start();
    tippe(kreuz);
    const double jeTaste = static_cast<double>(uhr.elapsed()) / tasten;
    qInfo("  %d Tasten je Zettel, %.1f ms je Taste, langsamste %.1f ms", tasten + 1, jeTaste, static_cast<double>(langsamste) / 1e6);
    pruefe(stimmt(0) && a->zettelseite()->text() == QStringLiteral("Papierseite 5 von 5"),
           QStringLiteral("Papierzettel: %1 Paare in der Folge des Ausdrucks getippt (%2 je Tanz)").arg(paare).arg(block));
    bild(QStringLiteral("zettel-getippt"));
    ziffer(fenster, kreuz(taenze - 1, paare - 1) ? 0 : 1); // eine Taste zu viel
    pruefe(stimmt(0) && a->zettelStand()->text().contains(QStringLiteral("Kreuzzahl stimmt")),
           QStringLiteral("Papierzettel: eine Taste zu viel überschreibt das letzte Feld nicht"));
    eingabe(fenster);
    eingabe(fenster); // versehentlich zweimal
    pruefe(erfasst(0) && leiste->index() == 1 && z->currentRow() == 0 && z->currentColumn() == 0 && fenster->focusWidget() == z,
           QStringLiteral("Papierzettel: stimmt die Kreuzzahl, übernimmt eine Eingabetaste und öffnet den nächsten Zettel"));

    // Vertippt: Rücktaste nimmt genau die letzte Eingabe zurück, auch über den Tanzwechsel.
    ziffer(fenster, 1);
    ziffer(fenster, 1);
    druecke(fenster, Qt::Key_Backspace);
    const bool zurueckgenommen = z->currentRow() == 1 && z->item(0, 0)->text() != QString() && z->item(1, 0)->text().isEmpty();
    druecke(fenster, Qt::Key_Backspace);
    const bool nochmal = z->currentRow() == 0 && z->item(0, 0)->text().isEmpty();
    ziffer(fenster, 7); // bedeutungslose Taste: bleibt stehen (und piept)
    const bool steht = z->currentRow() == 0;
    z->setCurrentCell(block - 1, 0);
    ziffer(fenster, 1);
    const bool naechsterTanz = z->currentRow() == 0 && z->currentColumn() == 1;
    druecke(fenster, Qt::Key_Backspace);
    pruefe(zurueckgenommen && nochmal && steht && naechsterTanz && z->currentRow() == block - 1 && z->currentColumn() == 0,
           QStringLiteral("Papierzettel: Rücktaste geht zur letzten Eingabe zurück, unbekannte Ziffern verschieben nichts"));
    // Mit den Pfeiltasten angesteuertes Feld: Rücktaste leert dieses, nicht das davor.
    ziffer(fenster, 1);
    z->setCurrentCell(block - 1, 0);
    druecke(fenster, Qt::Key_Backspace);
    pruefe(z->currentRow() == block - 1 && z->item(block - 1, 0)->text().isEmpty(),
           QStringLiteral("Papierzettel: Rücktaste leert ein angesteuertes Feld selbst"));

    // Anfang des Stapels: Bild auf lässt Zettel und Feld stehen.
    leiste->knopf(0)->click();
    z->setCurrentCell(3, 1);
    druecke(fenster, Qt::Key_PageUp);
    pruefe(leiste->index() == 0 && z->currentRow() == 3 && z->currentColumn() == 1,
           QStringLiteral("Papierzettel: Bild auf am ersten Zettel ändert nichts"));
    // An einem anderen Rechner gesperrt: keine Taste trägt etwas ein, danach geht es normal weiter.
    a->setzeNurAnsicht(true);
    ziffer(fenster, kreuz(1, 3) ? 0 : 1);
    const bool nichts = stimmt(0) && !a->weiterKnopf()->isEnabled();
    const bool rollbar = z->isEnabled() && !leiste->isEnabled();
    a->setzeNurAnsicht(false);
    pruefe(nichts && rollbar && leiste->isEnabled(), QStringLiteral("Papierzettel: Nur Ansicht nimmt keine Wertung an, der Zettel lässt sich rollen"));
    // Nach Gruppen gedruckt: Der Hinweis erscheint und macht das Fenster nicht breiter.
    {
        const Druckvorgaben alt = druckvorgaben();
        const int breite = fenster->minimumSizeHint().width();
        Druckvorgaben gruppen = alt;
        gruppen.nachGruppen = true;
        setzeDruckvorgaben(gruppen);
        leiste->knopf(1)->click();
        QApplication::processEvents();
        bool hinweis = false;
        for (const QLabel *l : a->findChildren<QLabel *>())
            hinweis |= l->isVisible() && l->text().contains(QStringLiteral("nach Gruppen gedruckt"));
        const int danach = fenster->minimumSizeHint().width();
        setzeDruckvorgaben(alt);
        leiste->knopf(0)->click();
        QApplication::processEvents();
        pruefe(hinweis == hatAuslosung(runde(0)) && hinweis && danach <= breite,
               QStringLiteral("Papierzettel: Hinweis auf nach Gruppen gedruckte Zettel, Fenster bleibt so breit (%1, %2)").arg(breite).arg(danach));
    }
    // Platzzettel: Wer nicht antritt, bekommt keinen Platz. In jedem Tanz überspringt die Marke seine Zeile.
    {
        ZettelTabelle p;
        p.setRowCount(4);
        p.setColumnCount(2);
        for (int d = 0; d < 2; ++d)
            for (int s = 0; s < 4; ++s)
                p.setItem(s, d, new QTableWidgetItem(s == 0 || s == 2 ? QStringLiteral(" (A)") : QString()));
        p.setzeModus(true, 4);
        QList<int> felder;
        QObject::connect(&p, &ZettelTabelle::wertGeaendert, &p, [&](int zeile, int spalte, int wert) {
            felder << zeile * 100 + spalte * 10 + wert;
            p.item(zeile, spalte)->setText(QString::number(wert));
        });
        p.setzeAnfang();
        for (int wert : {1, 2, 2, 1}) {
            QKeyEvent e(QEvent::KeyPress, Qt::Key_0 + wert, Qt::KeypadModifier, QString::number(wert));
            QApplication::sendEvent(&p, &e);
        }
        const bool uebersprungen = felder == QList<int>{101, 302, 112, 311} && p.voll();
        felder.clear();
        p.setCurrentCell(2, 0);
        QKeyEvent e(QEvent::KeyPress, Qt::Key_3, Qt::KeypadModifier, QStringLiteral("3"));
        QApplication::sendEvent(&p, &e);
        pruefe(uebersprungen && felder.isEmpty(), QStringLiteral("Papierzettel: Plätze überspringen nicht angetretene Paare in jedem Tanz"));
    }
    // Ein Paar trat nicht an: „(A)“ ist kein Kreuz, der leere Zettel beginnt beim ersten Feld.
    const_cast<Runde &>(runde(0)).ausfaelle.push_back({runde(0).startnummern.back(), 0, Ausfallart::NichtAngetreten, false, {}, {}});
    leiste->knopf(1)->click();
    pruefe(z->item(z->rowCount() - 1, 0)->text().contains(QStringLiteral("(A)")) && z->currentRow() == 0 && z->currentColumn() == 0
               && !a->zettelStand()->isVisibleTo(a),
           QStringLiteral("Papierzettel: mit einem ausgefallenen Paar beginnt ein leerer Zettel beim ersten Feld"));
    const_cast<Runde &>(runde(0)).ausfaelle.clear();
    leiste->knopf(0)->click();
    leiste->knopf(1)->click();
    z->setFocus();

    // Kreuz übersehen: Eingabe übernimmt nicht und nennt den Tanz; Strg+Eingabe übernimmt wie abgegeben.
    z->setCurrentCell(0, 0);
    tippe([&](int d, int p) { return kreuz(d, p) && !(d == 1 && p == 0); });
    eingabe(fenster);
    const bool haelt = !erfasst(1) && leiste->index() == 1 && z->currentColumn() == 1 && !a->zettelStand()->isVisibleTo(a)
                       && a->statusZeile()->property("zustand").toString() == QStringLiteral("wartet")
                       && a->statusZeile()->text().contains(QStringLiteral("%1 statt %2").arg(soll - 1).arg(soll));
    bild(QStringLiteral("kreuz-fehlt"));
    druecke(fenster, Qt::Key_Enter, QStringLiteral("\r"), Qt::ControlModifier | Qt::KeypadModifier, true); // gehalten
    const bool gehalten = !erfasst(1);
    eingabe(fenster, Qt::ControlModifier | Qt::KeypadModifier);
    pruefe(haelt && gehalten && erfasst(1) && leiste->index() == 2,
           QStringLiteral("Papierzettel: falsche Kreuzzahl hält an und nennt den Tanz, Strg+Eingabe übernimmt wie abgegeben (%1)")
               .arg(a->zettelStand()->text()));

    // Abweichung gleich berichtigt: Eingabe übernimmt von dort aus, ohne den Zettel nochmals zu durchlaufen.
    tippe([&](int d, int p) { return kreuz(d, p) && !(d == 1 && p == 0); });
    eingabe(fenster);
    const bool steht2 = leiste->index() == 2;
    z->setCurrentCell(0, 1);
    ziffer(fenster, 1);
    const bool stimmtText = a->zettelStand()->text().contains(QStringLiteral("Kreuzzahl stimmt"));
    eingabe(fenster);
    pruefe(steht2 && stimmtText && erfasst(2) && leiste->index() == 3,
           QStringLiteral("Papierzettel: berichtigter Zettel wird mit einer Eingabetaste übernommen"));

    while (leiste->index() >= 0 && !erfasst(leiste->index())) {
        tippe(kreuz);
        eingabe(fenster);
    }
    auto pause = [] { // länger als die Sperre gegen doppeltes Drücken
        QElapsedTimer u;
        u.start();
        while (u.elapsed() < 550)
            QApplication::processEvents(QEventLoop::AllEvents, 20);
    };
    const bool alle = a->weiterKnopf()->isEnabled() && fenster->focusWidget() == a->weiterKnopf();
    eingabe(fenster); // gleich hinterher: wertet noch nicht aus
    const bool zuSchnell = t.ablauf.schritt == Ablaufschritt::Wertung;
    pause();
    eingabe(fenster);
    const bool auswertung = zuSchnell && t.ablauf.schritt == Ablaufschritt::Qualifikation;
    eingabe(fenster); // doppelt gedrückt
    druecke(fenster, Qt::Key_Enter, QStringLiteral("\r"), Qt::KeypadModifier, true); // und gehalten
    pruefe(alle && auswertung && t.ablauf.schritt == Ablaufschritt::Qualifikation && t.runden.size() == 1,
           QStringLiteral("Papierzettel: nach dem letzten Zettel führt die Eingabetaste zur Auswertung, doppelt gedrückt legt sie keine Runde an"));
    bild(QStringLiteral("qualifikation"));
    // „Nur Ansicht“: Wer weiterkommt, lässt sich nachlesen; ändern lässt sich nichts.
    {
        QWidget *seite = a->findChild<QStackedWidget *>()->currentWidget();
        auto *liste = seite->findChild<QTableWidget *>();
        auto *schnitt = seite->findChild<QComboBox *>();
        const bool vorherAn = schnitt->isEnabled();
        a->setzeNurAnsicht(true);
        const bool lesbar = liste->isEnabled() && !schnitt->isEnabled();
        a->setzeNurAnsicht(false);
        pruefe(lesbar && liste->isEnabled() && schnitt->isEnabled() == vorherAn,
               QStringLiteral("Nur Ansicht: Qualifikation lässt sich rollen, der Schnitt ist gesperrt"));
    }
    // Erst bei der Qualifikation fällt auf, dass zwei Paare nicht getanzt haben: Nummern tippen, austragen, zurücknehmen.
    {
        Turnier &offen = const_cast<Turnier &>(t);
        const auto runden = offen.runden;
        const Turnierablauf ablauf = offen.ablauf;
        const std::vector<int> verdacht = ohneJedesKreuz(offen.runden[0]);
        const int mitKreuz = [&] {
            for (int nr : offen.runden[0].startnummern)
                if (std::find(verdacht.begin(), verdacht.end(), nr) == verdacht.end())
                    return nr;
            return 0;
        }();
        const int letzte = offen.runden[0].startnummern.back() == mitKreuz ? offen.runden[0].startnummern.front() : offen.runden[0].startnummern.back();
        const auto feld = gesamtergebnisImTurnier(offen).zeilen.size();
        QString gefragt, stand;
        int vorgemerkt = -1;
        bool vorschlag = false, falsch = false;
        a->setzeRueckfrage([&](const QString &, const QString &x) { gefragt = x; return true; });
        const auto dialog = [&](QDialog &d) {
            auto *nummer = d.findChild<QLineEdit *>(QStringLiteral("nichtAngetretenNummer"));
            auto *liste = d.findChild<QTableWidget *>(QStringLiteral("nichtAngetretenListe"));
            auto *filter = d.findChild<QCheckBox *>(QStringLiteral("nichtAngetretenFilter"));
            auto *zahl = d.findChild<QLabel *>(QStringLiteral("nichtAngetretenStand"));
            if (!nummer || !liste || !filter || !zahl)
                return false;
            vorgemerkt = 0;
            int sichtbar = 0;
            for (int z = 0; z < liste->rowCount(); ++z) {
                vorgemerkt += liste->item(z, 0)->checkState() == Qt::Checked;
                sichtbar += !liste->isRowHidden(z);
            }
            vorschlag = verdacht.empty() ? sichtbar == liste->rowCount() : filter->isChecked() && sichtbar >= static_cast<int>(verdacht.size());
            nummer->setText(QStringLiteral("99999"));
            emit nummer->returnPressed();
            falsch = zahl->text().contains(QStringLiteral("99999"));
            for (int nr : {mitKreuz, letzte}) {
                nummer->setText(QString::number(nr));
                emit nummer->returnPressed();
            }
            stand = zahl->text();
            if (!bildPfad.isEmpty())
                d.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("erfassung-nicht-angetreten.png")));
            return true;
        };
        const auto vorher = druckoptionenAbfangen();
        druckoptionenAbfangen() = dialog;
        const bool sichtbar = a->nichtAngetretenAktion()->isVisible();
        a->nichtAngetretenAktion()->trigger();
        const bool aus = vorgemerkt == 0 && offen.runden[0].ausfaelle.size() == 2 && nieGestartet(offen, mitKreuz) && nieGestartet(offen, letzte)
                         && gesamtergebnisImTurnier(offen).zeilen.size() == feld - 2 && gefragt.contains(QString::number(mitKreuz))
                         && offen.ablauf.vermerke.size() == ablauf.vermerke.size() + 1 && offen.runden[0].schnitt >= 2;
        a->nichtAngetretenAktion()->trigger(); // dieselben Nummern noch einmal: Haken wieder weg
        const bool zurueck = vorgemerkt == 2 && offen.runden[0].ausfaelle.empty() && offen.ablauf.vermerke.size() == ablauf.vermerke.size() + 2
                             && gesamtergebnisImTurnier(offen).zeilen.size() == feld;
        druckoptionenAbfangen() = vorher;
        pruefe(sichtbar && vorschlag && falsch && aus && zurueck,
               QStringLiteral("Nicht angetreten: bei der Qualifikation zwei Paare über die Nummer austragen und zurücknehmen (%1, %2)").arg(stand, gefragt));
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
        offen.runden = runden;
        offen.ablauf = ablauf;
        a->auffrischen();
    }
    // Abgeschlossen, dann am Netz gesperrt und wieder frei: Angaben zum Bericht bleiben zu.
    {
        Turnier &offen = const_cast<Turnier &>(t);
        const Turnierablauf sicher = offen.ablauf;
        offen.ablauf.schritt = Ablaufschritt::Turnierende;
        offen.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        a->auffrischen();
        auto *zuschauer = a->findChild<QSpinBox *>(QStringLiteral("zuschauer"));
        a->setzeNurAnsicht(true);
        zuschauer->setEnabled(true); // die Freigabe des Fensters schaltet erst einmal alles ein
        a->setzeNurAnsicht(false);
        const bool zu = !zuschauer->isEnabled();
        const int vorher = offen.ablauf.zuschauer;
        zuschauer->setValue(vorher + 250);
        QApplication::processEvents();
        pruefe(zu && offen.ablauf.zuschauer == vorher && zuschauer->value() == vorher,
               QStringLiteral("Abgeschlossenes Turnier: nach der Netzfreigabe bleiben die Angaben zum Bericht gesperrt"));
        offen.ablauf = sicher;
        a->auffrischen();
        a->weiterKnopf()->setFocus();
    }

    // Korrektur, bevor es weitergeht: der vorbelegte Schnitt folgt dem neuen Vorschlag.
    const int schnittVorher = runde(0).schnitt;
    a->zurueck();
    const bool schutz = fenster->focusWidget() != z; // eine Taste ändert keinen fertigen Zettel
    druecke(fenster, Qt::Key_X, QStringLiteral("x"));
    pruefe(schutz && stimmt(0), QStringLiteral("Papierzettel: zurück in eine fertig erfasste Runde ändert eine Taste nichts"));
    const Runde sicher = runde(0);
    for (int w = 0; w < leiste->anzahl(); ++w) { // zwei Paare tauschen ihre Kreuze: Schnitt bleibt möglich, Vorschlag wird neu bestimmt
        leiste->knopf(w)->click();
        for (int d = 0; d < taenze; ++d)
            for (int p = 0; p < paare; ++p)
                if (const bool soll2 = p < soll + 1; (sicher.wertungen[static_cast<std::size_t>(d)][static_cast<std::size_t>(p)][static_cast<std::size_t>(w)] != 0) != soll2)
                    z->trageEin(p, d, soll2);
    }
    a->weiter();
    pruefe(runde(0).schnitt == soll + 1, QStringLiteral("Papierzettel: nach der Korrektur gilt der neue Schnittvorschlag (%1 statt %2)")
                                             .arg(runde(0).schnitt).arg(schnittVorher));

    // Bis zur nächsten Runde nur mit der Eingabetaste.
    a->weiterKnopf()->setFocus();
    pause();
    eingabe(fenster);
    const bool angelegt = t.ablauf.schritt == Ablaufschritt::Rundenermittlung && t.ablauf.runde == 1 && fenster->focusWidget() == a->losKnopf();
    bild(QStringLiteral("naechste-runde"));
    eingabe(fenster);
    const bool gelost = hatAuslosung(runde(1)) && fenster->focusWidget() == a->weiterKnopf();
    {
        // WDSF-Zertifizierung 2.6: nur Einzelwertungen.
        Turnier &offen = const_cast<Turnier &>(t);
        const std::string zulassung = offen.zulassung;
        const auto summen = [&] { return a->eingabeIndex(Eingabeart::Kreuzsumme, Eingabemaske::Zettel) >= 0 || a->eingabeIndex(Eingabeart::Kreuzsumme, Eingabemaske::Summenzettel) >= 0; };
        const bool dtv = summen();
        const Eingabeart art = offen.runden[1].eingabeart; // eine schon auf Summen gestellte Runde zeigt sie weiter
        offen.runden[1].eingabeart = Eingabeart::Einzelkreuze;
        offen.zulassung = "WDSF Open";
        a->zeige(0);
        const bool wdsf = !summen() && a->eingabeIndex(Eingabeart::Einzelkreuze, Eingabemaske::Tanz) >= 0;
        offen.zulassung = zulassung;
        offen.runden[1].eingabeart = art;
        a->zeige(0);
        pruefe(dtv && wdsf && summen(), QStringLiteral("WDSF: Kreuzsummen sind nicht wählbar, bei DTV-Turnieren schon"));
    }
    const int nurSumme = a->eingabeIndex(Eingabeart::Kreuzsumme, Eingabemaske::Zettel);
    a->eingabeart()->setCurrentIndex(nurSumme);
    emit a->eingabeart()->activated(nurSumme);
    pause();
    a->weiterKnopf()->setFocus();
    eingabe(fenster);
    pruefe(angelegt && gelost && t.ablauf.schritt == Ablaufschritt::Wertung,
           QStringLiteral("Papierzettel: Runde anlegen, auslosen und Wertung starten je mit einer Eingabetaste"));

    // Ein Wertungsrichter fällt mitten in der Runde aus: Summen geleert, Rücknahme stellt sie wieder her.
    a->setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Test"); });
    {
        auto &r = const_cast<Runde &>(runde(1));
        r.kreuzsummen.assign(r.startnummern.size(), 4);
        const auto vorher = effektiveWertungsrichter(t, runde(1));
        const bool weg = a->wertungsrichterFaelltAus(vorher.front(), QStringLiteral("Kreislauf"), true, true);
        const bool leer = std::all_of(runde(1).kreuzsummen.begin(), runde(1).kreuzsummen.end(), [](int n) { return n < 0; })
                          && effektiveWertungsrichter(t, runde(1)).size() + 1 == vorher.size();
        const bool zurueck = a->nimmWrWechselZurueck();
        pruefe(weg && leer && zurueck && effektiveWertungsrichter(t, runde(1)) == vorher && runde(1).kreuzsummen.front() == 4,
               QStringLiteral("Papierzettel: Ausfall eines Wertungsrichters leert die Kreuzsummen, Zurücknehmen stellt sie wieder her"));
        const_cast<Runde &>(runde(1)).kreuzsummen.assign(runde(1).startnummern.size(), -1);
        a->auffrischen();
        a->zurueck();
        const int nr = runde(1).startnummern[1];
        const std::size_t feld = runde(1).startnummern.size();
        const auto lose = runde(1).auslosung.gruppen;
        a->zieheZurueck(nr, false, 0);
        const bool ohne = auslosungPasst(t, runde(1)) && runde(1).ausfaelle.size() == 1;
        const bool dabei = a->nimmRueckzugZurueckMitFrage(nr);
        pruefe(ohne && dabei && runde(1).ausfaelle.empty() && runde(1).startnummern.size() == feld && auslosungPasst(t, runde(1))
                   && runde(1).auslosung.gruppen.size() == lose.size(),
               QStringLiteral("Papierzettel: Rückzug vor der Runde lässt sich zurücknehmen, die Auslosung bleibt"));

        // Vorläufige Sperre: ohne Zustimmung bleibt alles; gesperrt tritt das Paar nicht an, danach ist alles wie vorher.
        const auto losung = runde(1).auslosung.gruppen;
        const auto kreuze = runde(0).wertungen;
        // Ohne Expertenmodus kein Sperren; ein gesperrtes Paar lässt sich trotzdem freigeben.
        const auto aktion = [&](const char *name) { return a->findChild<QAction *>(QLatin1String(name)); };
        const bool anfangsAus = !expertenmodus() && !aktion("starterSperren")->isVisible();
        setzeExpertenmodus(true);
        const bool an = aktion("starterSperren")->isVisible()
                        && QSettings().value(QStringLiteral("expertenmodus")).toBool(); // neu gelesen, wie nach einem Neustart
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
        a->setzeMeldung([](const QString &, const QString &) {});
        a->sperreDialog(false, nr);
        setzeExpertenmodus(false);
        const bool frei = !aktion("starterSperren")->isVisible() && aktion("starterEntsperren")->isVisible();
        a->sperreDialog(true, nr);
        pruefe(anfangsAus && an && frei && !starterMitNummer(f.veranstaltung(), t, nr)->gesperrt && !aktion("starterEntsperren")->isVisible()
                   && runde(1).auslosung.gruppen == losung,
               QStringLiteral("Expertenmodus: Sperren nur mit ihm, „Sperre aufheben …“ immer"));
        QString gefragt;
        a->setzeRueckfrage([&](const QString &, const QString &q) { gefragt = q; return false; });
        a->sperreDialog(false, nr);
        const Starter *paar = starterMitNummer(f.veranstaltung(), t, nr);
        const bool abgelehnt = !gefragt.isEmpty() && paar && !paar->gesperrt && runde(1).ausfaelle.empty();
        a->setzeRueckfrage([](const QString &, const QString &) { return true; });
        a->setzeMeldung([](const QString &, const QString &) {});
        a->sperreDialog(false, nr);
        const bool gesperrt = paar && paar->gesperrt && runde(1).ausfaelle.size() == 1 && runde(1).ausfaelle[0].sperre;
        const auto *liste = a->findChild<QLabel *>(QStringLiteral("rueckzugListe"));
        const bool angezeigt = liste && liste->text().contains(QStringLiteral("Nr. %1 vorläufig gesperrt").arg(nr));
        bild(QStringLiteral("gesperrt"));
        a->sperreDialog(true, nr);
        pruefe(abgelehnt && gesperrt && angezeigt && !paar->gesperrt && runde(1).ausfaelle.empty()
                   && runde(1).auslosung.gruppen == losung && runde(0).wertungen == kreuze,
               QStringLiteral("Vorläufige Sperre: Paar tritt nicht an, nach dem Aufheben sind Auslosung und Wertungen wie vorher"));
        a->weiter();
    }

    // Kreuzsummen: Zahl und Eingabetaste, ungültige bleiben stehen.
    auto summe = [&](int n) {
        for (const QChar c : QString::number(n))
            ziffer(fenster, c.digitValue());
        eingabe(fenster);
        QApplication::processEvents();
    };
    QTableWidget *s = a->kreuzsummen();
    const bool fokus = fenster->focusWidget() == s && s->currentRow() == 0 && s->currentColumn() == 2;
    summe(999);
    const bool ungueltig = s->currentRow() == 0 && runde(1).kreuzsummen.front() < 0;
    for (int p = 0; p < s->rowCount(); ++p)
        summe(p % 2 ? 12 : 9);
    bild(QStringLiteral("kreuzsummen"));
    pruefe(fokus && ungueltig && runde(1).kreuzsummen.front() == 9 && runde(1).kreuzsummen[1] == 12
               && a->statusZeile()->text().contains(QStringLiteral("Kreuze: "))
               && a->weiterKnopf()->text() == QStringLiteral("Trotzdem auswerten ›") && !a->weiterKnopf()->property("hauptaktion").toBool()
               && std::none_of(runde(1).kreuzsummen.begin(), runde(1).kreuzsummen.end(), [](int n) { return n < 0; })
               && fenster->focusWidget() == s,
           QStringLiteral("Papierzettel: Kreuzsummen nur mit Ziffernblock, unmögliche Summe wird nicht übernommen"));
    // Berichtigt, bis die Summe aller Kreuze stimmt: dann führt die Eingabetaste zu „Weiter“.
    const int hoechstens = leiste->anzahl() * taenze;
    for (int p = 0; p < s->rowCount(); ++p)
        summe(p < runde(1).zuQualifizieren ? hoechstens : 0);
    pruefe(fenster->focusWidget() == a->weiterKnopf(),
           QStringLiteral("Papierzettel: erst mit stimmender Kreuzsumme geht die Eingabetaste zu „Weiter“"));
    pruefe(tf->minimumSizeHint().height() <= 760,
           QStringLiteral("Turnierfenster passt auf ein Notebook (Mindesthöhe %1)").arg(tf->minimumSizeHint().height()));
    tf->close();

    // Endrunde mit sechs Paaren: Plätze tippen, ein Zettel mit zwei Lücken geht zurück und kommt wieder.
    v.turniere.front().meldungen.resize(6);
    f.setzeVeranstaltung(v);
    tf = f.oeffneTurnierfenster(0);
    tf->resize(1280, 760);
    a = tf->ablauf();
    a->setzeRueckfrage([](const QString &, const QString &) { return true; });
    a->setzeMeldung([](const QString &, const QString &text) { qInfo("Ablauf: %s", qPrintable(text)); });
    a->setzeUhr([] { return std::string("2026-12-19T10:00:00"); });
    const Turnier &e = f.veranstaltung().turniere.front();
    a->weiter();
    a->alleAnwesend();
    for (int i = 0; i < 3 && e.ablauf.schritt != Ablaufschritt::Wertung; ++i) {
        if (e.ablauf.schritt == Ablaufschritt::Rundenermittlung && !hatAuslosung(e.runden.front()))
            a->lose(1);
        a->weiter();
    }
    const bool offen = e.ablauf.schritt == Ablaufschritt::Wertung && !e.runden.empty() && erfassungsart(e.runden.front()) == Erfassungsart::Plaetze;
    pruefe(offen, QStringLiteral("Endrundenzettel: Erfassung offen"));
    if (!offen)
        return;
    z = a->zettel();
    leiste = a->zettelLeiste();
    const int felder = z->rowCount() * z->columnCount();
    auto fertig = [&](int i) { return zettelErfasst(e, e.runden.front(), leiste->id(i)); };
    auto feld = [&] { return z->currentColumn() * z->rowCount() + z->currentRow(); };
    auto platz = [&] { ziffer(tf, z->currentRow() + 1); };
    for (int k = 0; k < felder; ++k)
        k == 3 || k == 10 ? eingabe(tf) : platz();
    eingabe(tf);
    const bool ersteLuecke = leiste->index() == 0 && feld() == 3;
    platz();
    eingabe(tf, Qt::ControlModifier);
    const bool zweiteLuecke = leiste->index() == 0 && feld() == 10;
    eingabe(tf, Qt::ControlModifier);
    pruefe(ersteLuecke && zweiteLuecke && leiste->index() == 1 && !fertig(0),
           QStringLiteral("Endrundenzettel: zwei Lücken werden nacheinander gezeigt, erst dann geht der Zettel zurück"));
    bool jeEineTaste = true;
    for (int w = 1; w < leiste->anzahl(); ++w) {
        jeEineTaste &= leiste->index() == w;
        for (int k = 0; k < felder; ++k)
            platz();
        eingabe(tf);
        jeEineTaste &= fertig(w);
    }
    pruefe(jeEineTaste, QStringLiteral("Endrundenzettel: eine Taste je Platz, die Eingabetaste holt den nächsten Zettel"));
    const bool wiederDa = leiste->index() == 0 && feld() == 10;
    platz();
    eingabe(tf);
    pruefe(wiederDa && fertig(0) && tf->focusWidget() == a->weiterKnopf(),
           QStringLiteral("Endrundenzettel: der zurückgelegte kommt wieder; Lücke gefüllt, eine Eingabetaste übernimmt ihn"));
    tf->close();
}

} // namespace tz
