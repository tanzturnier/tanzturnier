// Selbsttest-Schritt Fensterlayout: Kein Fenster braucht mehr Platz als ein Bildschirm mit 1280 x 720 Punkten
// (1920 x 1080 bei 150 %), auch nicht mit größerer Schrift und englischen Texten. Läuft allein, die Schriftgröße gilt fürs
// ganze Programm: TANZTURNIER_SELBSTTEST_TEIL=layout, der Bildschirm steht in einer Datei der Qt-Plattform
// „offscreen“ (ctest app_layout_96, _110, _144).
// Anlass: Prüfrunde 2026-12-31, FL-1 bis FL-5, FL-7, FL-8 und FL-10.
#include "ablaufplanansicht.h"
#include "checkin.h"
#include "demo.h"
#include "demoturnier.h"
#include "designer.h"
#include "auswahl.h"
#include "displaysdialog.h"
#include "esvzugang.h"
#include "feedausgabe.h"
#include "feeddialog.h"
#include "hauptfenster.h"
#include "uebersicht.h"
#include "videoausgabe.h"
#include "zugangsdialog.h"

#include "kern/checkin.h"
#include "kern/stammdaten.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QDir>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabWidget>
#include <QToolButton>
#include <QTreeWidget>

#include <algorithm>
#include <functional>

namespace tz {

QStringList gequetscht(const QWidget &fenster, bool grob); // lizenzselbsttest.cpp

namespace {

constexpr QSize kPlatz(1280, 680); // 720 ohne Titelleiste
constexpr qreal kZielbreite = 19.4; // Probetext in Vielfachen der Schrifthöhe

void beruhige()
{
    for (int i = 0; i < 6; ++i) // Qt reicht eine Änderung Layout für Layout nach außen
        QApplication::processEvents();
}

QSize mindest(QWidget &w)
{
    beruhige();
    const QSize s = w.minimumSizeHint().expandedTo(w.minimumSize());
    return w.layout() ? s.expandedTo(w.layout()->totalMinimumSize()) : s;
}

// Dieselbe Schrift läuft je Rechner verschieden breit, im Debian-Abbild auf GitHub rund 5 % breiter als mit dem Qt von
// qt.io. Solange es dieses Objekt gibt, stehen alle Texte so weit.
class BreiteSchrift {
public:
    BreiteSchrift() : m_vorher(QApplication::font())
    {
        QFont f = m_vorher;
        // Nur bis zu dieser Breite: Wo die Schrift schon so weit läuft, kommt nichts dazu.
        const QFontMetricsF m(f);
        const qreal ist = m.horizontalAdvance(QStringLiteral("Startnummern vergeben und drucken")) / QFontInfo(f).pixelSize();
        f.setLetterSpacing(QFont::PercentageSpacing, std::max(100.0, 100 * kZielbreite / ist));
        QApplication::setFont(f);
    }
    ~BreiteSchrift() { QApplication::setFont(m_vorher); }

private:
    QFont m_vorher;
};

QString text(const QSize &s) { return QStringLiteral("%1 x %2").arg(s.width()).arg(s.height()); }

const QAbstractScrollArea *rollbereich(const QWidget *w, const QWidget *bis)
{
    for (const QWidget *p = w->parentWidget(); p && p != bis; p = p->parentWidget())
        if (const auto *r = qobject_cast<const QAbstractScrollArea *>(p))
            return r;
    return nullptr;
}

// Knöpfe außerhalb des Fensters (Turnierfenster sind eigene Fenster und zählen nicht mit) und Rollbereiche, deren
// Inhalt seitlich unerreichbar abgeschnitten ist.
QStringList unerreichbar(const QWidget &fenster)
{
    QStringList fund;
    for (const QAbstractButton *b : fenster.findChildren<QAbstractButton *>())
        if (b->isVisible() && b->window() == &fenster && !b->text().isEmpty() && !rollbereich(b, &fenster) && !fenster.rect().contains(QRect(b->mapTo(&fenster, QPoint()), b->size())))
            fund << QStringLiteral("Knopf „%1“ außerhalb").arg(b->text());
    for (const QScrollArea *r : fenster.findChildren<QScrollArea *>())
        if (r->isVisible() && r->widget() && r->horizontalScrollBarPolicy() == Qt::ScrollBarAlwaysOff
            && r->widget()->minimumSizeHint().width() > r->viewport()->width())
            fund << QStringLiteral("Inhalt %1 breit, zu sehen %2").arg(r->widget()->minimumSizeHint().width()).arg(r->viewport()->width());
    return fund;
}

} // namespace

void layoutTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    // Offen auf dem kleinen Bildschirm: passt hinein, alle Knöpfe erreichbar, kein Feld gequetscht.
    const auto passt = [&](QWidget &w, const QString &was) {
        w.show();
        const QSize m = mindest(w);
        w.resize(kPlatz);
        beruhige();
        const QStringList fund = unerreichbar(w) + gequetscht(w, true);
        pruefe(m.width() <= kPlatz.width() && m.height() <= kPlatz.height() && fund.isEmpty(),
               QStringLiteral("Layout: %1 passt auf 1280 x 720 (mindestens %2) %3").arg(was, text(m), fund.join(QStringLiteral("; "))));
    };
    const Veranstaltung demo = demoVeranstaltung();

    // FL-1
    for (const auto &[art, name] : {std::pair{LayoutArt::Urkunde, QStringLiteral("Urkundendesigner")}, {LayoutArt::Startnummer, QStringLiteral("Startnummerndesigner")}}) {
        LayoutDesigner d(demo, art, {});
        passt(d, name);
        d.fuegeEin(LayoutObjektArt::Text); // Eigenschaften rechts
        passt(d, name + QStringLiteral(" mit gewähltem Text"));
        const BreiteSchrift breit;
        LayoutDesigner b(demo, art, {});
        b.fuegeEin(LayoutObjektArt::Text);
        passt(b, name + QStringLiteral(", breitere Schrift"));
    }

    // FL-2: Doppelstart und eine Buchung, dazu Startbuch und Startgeld
    {
        Veranstaltung v = demo;
        for (Turnier &t : v.turniere) {
            t.runden.clear();
            for (Meldung &m : t.meldungen)
                m.anwesenheit = Anwesenheit::Offen;
        }
        Turnier zweites = v.turniere.front();
        zweites.id = 9001;
        zweites.titel.clear();
        zweites.turnierart = zweites.turnierart == "Latein" ? "Standard" : "Latein";
        v.turniere.push_back(zweites);
        v.turniere.front().startgeld = v.turniere.back().startgeld = 1200;
        const int id = v.turniere.front().meldungen.front().starterId;
        bucheZahlung(v, neueZahlung(id, 500, Zahlart::Bar, Kasse{QStringLiteral("Selbsttest"), {}}, "2026-12-19T09:00:00"));
        PaarCheckinDialog d(v, {}, id);
        d.show();
        beruhige();
        const auto *r = d.findChild<QScrollArea *>();
        // Rollen erst, wenn der Bildschirm nicht mehr hergibt.
        pruefe(d.zeilen().size() >= 2 && d.startgeldBereich()->buchungen()->rowCount() == 1 && (d.height() >= d.screen()->availableGeometry().height() - 40 || !r || r->verticalScrollBar()->maximum() == 0),
               QStringLiteral("Layout: Check-in je Paar öffnet so hoch wie nötig (%1)").arg(text(d.size())));
        passt(d, QStringLiteral("Check-in je Paar mit Doppelstart und Buchung"));
    }

    // FL-5
    {
        FeedAusgabe oeffentlich(demo, FeedZugang::Oeffentlich), regie(demo, FeedZugang::Regie);
        FeedDialog d(demo, QString(), oeffentlich, regie);
        passt(d, QStringLiteral("Ergebnisdaten"));
        d.findChild<QTabWidget *>()->setCurrentIndex(1);
        passt(d, QStringLiteral("Ergebnisdaten, Regie"));
    }
    for (const auto reiter : {ZugangsDialog::Reiter::Esv, ZugangsDialog::Reiter::Wdsf}) {
        ZugangsDialog d(reiter);
        passt(d, reiter == ZugangsDialog::Reiter::Esv ? QStringLiteral("Zugangsdaten DTV") : QStringLiteral("Zugangsdaten WDSF"));
    }
    {
        ZugangsDialog d(ZugangsDialog::Reiter::Esv);
        d.show();
        d.resize(d.width(), 300);
        d.esv()->setzeEingabe(QStringLiteral("http://esv.example.org"), QString(), QString(), QString()); // unbrauchbar, nichts wird gespeichert
        d.accept();
        beruhige();
        const QLabel *m = d.esv()->meldung();
        const auto *r = d.findChild<QScrollArea *>();
        pruefe(d.isVisible() && r && r->viewport()->rect().contains(QRect(m->mapTo(r->viewport(), QPoint()), m->size()).center()),
               QStringLiteral("Layout: Zugangsdaten rollen zum Grund, warum sich nicht speichern lässt"));
    }
    {
        DisplaysDialog d(demo, QStringLiteral("http://192.168.100.100:8090"), {});
        passt(d, QStringLiteral("Displays im Saal"));
    }
    {
        AblaufplanAnsicht d("DTV", "2027", nullptr);
        passt(d, QStringLiteral("Ablaufplan"));
    }
    {
        VideoSteuerung d(demo);
        d.setzeVorschaumodus(true);
        passt(d, QStringLiteral("Videosteuerung im Vorschau-Modus"));
        const BreiteSchrift breit;
        VideoSteuerung b(demo);
        b.setzeVorschaumodus(true);
        passt(b, QStringLiteral("Videosteuerung im Vorschau-Modus, breitere Schrift"));
    }

    // FL-8 und FL-10: Startseite, auch mit langem Ordnerpfad
    {
        Hauptfenster start;
        start.auswahlSeite()->setzeOrdner(QDir::tempPath() + QStringLiteral("/Tanzsportabteilung") + QStringLiteral("/Unterordner mit langem Namen").repeated(6) + QStringLiteral("/Letzter"), false);
        start.zeigeAuswahl();
        passt(start, QStringLiteral("Startseite"));
        // Nur die Startseite selbst, dazu Menü und Statuszeile; verdeckte Seiten zählen nicht.
        const int seite = start.auswahlSeite()->minimumSizeHint().height(), zentral = start.centralWidget()->minimumSizeHint().height();
        pruefe(start.zeigtAuswahl() && zentral <= seite + 4, QStringLiteral("Layout: Startseite ist nicht höher als ihr Inhalt (%1, Inhalt %2)").arg(zentral).arg(seite));
        const QLabel *o = start.auswahlSeite()->ordnerText();
        pruefe(o->text().contains(QStringLiteral("…")) && o->text().endsWith(QStringLiteral("Letzter")) && o->toolTip().contains(QStringLiteral("Tanzsportabteilung/Unterordner")),
               QStringLiteral("Layout: langer Ordnerpfad in der Mitte gekürzt, ganz in der Sprechblase: %1").arg(o->text()));
    }

    // Hauptfenster
    const QDate heute = turnierdatum();
    const QDateTime jetzt(heute, QTime(14, 0));
    f.setzeVeranstaltung(laufendeDemoVeranstaltung(jetzt));
    f.uebersichtSeite()->setzeJetzt(jetzt);
    auto *nav = f.findChild<QTreeWidget *>(QStringLiteral("navigation"));
    QTreeWidgetItem *stammdaten = nullptr;
    for (int i = 0; nav && i < nav->topLevelItemCount(); ++i)
        if (nav->topLevelItem(i)->childCount())
            stammdaten = nav->topLevelItem(i);
    if (stammdaten)
        stammdaten->setExpanded(false);
    for (const auto &[art, name] : {std::pair{Seitenart::Uebersicht, "Übersicht"}, {Seitenart::Zeitplan, "Zeitplan"}, {Seitenart::Personalplan, "Personalplanung"},
                                    {Seitenart::Starter, "Starter"}, {Seitenart::Veranstaltung, "Veranstaltung"}, {Seitenart::Turniere, "Turniere"},
                                    {Seitenart::Flaechen, "Flächen"}, {Seitenart::Wertungsrichter, "Wertungsrichter"}, {Seitenart::Offizielle, "Turnierleitung"},
                                    {Seitenart::Panels, "Wertungsgerichte"}}) {
        f.zeigeSeite(art);
        passt(f, QStringLiteral("Hauptfenster, Seite „%1“").arg(QString::fromUtf8(name)));
    }
    {
        const BreiteSchrift breit;
        Hauptfenster b; // offene Fenster behalten ihre Schrift
        b.setzeVeranstaltung(f.veranstaltung());
        b.zeigeSeite(Seitenart::Starter);
        auto *seite = b.findChild<StarterSeite *>();
        for (const bool nachTurnieren : {false, true}) {
            nachTurnieren ? seite->zeigeNachTurnieren(0) : seite->zeigeAlle();
            passt(b, QStringLiteral("Starter %1, breitere Schrift").arg(nachTurnieren ? QStringLiteral("nach Turnieren") : QStringLiteral("alle")));
        }
    }

    // FL-3
    f.zeigeSeite(Seitenart::Veranstaltung);
    if (auto *verwalten = f.veranstaltungSeite()->findChild<QToolButton *>(QStringLiteral("regelwerkeVerwalten")); verwalten && verwalten->isVisible()) {
        const int vorher = mindest(f).height();
        verwalten->setChecked(true);
        const int offen = mindest(f).height();
        passt(f, QStringLiteral("Hauptfenster mit „Regelwerke verwalten“"));
        verwalten->setChecked(false);
        pruefe(offen == vorher, QStringLiteral("Layout: „Regelwerke verwalten“ vergrößert das Hauptfenster nicht (%1, vorher %2)").arg(offen).arg(vorher));
    }

    // FL-7: Turniertag und Vorbereitung. Seitlich rollen wäre erreichbar, die Karten sollen aber ohne das passen.
    for (const bool turniertag : {true, false}) {
        if (!turniertag) {
            Veranstaltung v = demo; // noch nichts begonnen, niemand eingecheckt
            const std::string spaeter = heute.addDays(30).toString(Qt::ISODate).toStdString();
            v.datumVon = v.datumBis = spaeter;
            for (Turnier &t : v.turniere) {
                t.datum = spaeter;
                t.runden.clear();
                t.stichrunden.clear();
                for (Meldung &m : t.meldungen)
                    m.anwesenheit = Anwesenheit::Offen;
            }
            f.setzeVeranstaltung(v);
        }
        f.zeigeSeite(Seitenart::Uebersicht);
        f.uebersichtSeite()->zeige(-1);
        passt(f, turniertag ? QStringLiteral("Übersicht am Turniertag") : QStringLiteral("Übersicht in der Vorbereitung"));
        const auto *r = f.uebersichtSeite()->findChild<QScrollArea *>();
        pruefe(f.uebersichtSeite()->zeigtTurniertag() == turniertag && r && r->widget() && r->widget()->width() <= r->viewport()->width(),
               QStringLiteral("Layout: Übersicht nicht breiter als das Sichtfenster (%1 in %2)")
                   .arg(r && r->widget() ? r->widget()->width() : -1).arg(r ? r->viewport()->width() : -1));
    }
    f.uebersichtSeite()->setzeJetzt({});

    // FL-4
    f.setzeVeranstaltung(laufendeDemoVeranstaltung(jetzt));
    for (int i = 0; i < 5; ++i)
        f.oeffneTurnierfenster(i);
    if (stammdaten) // der Baum kann neu gefüllt sein
        for (int i = 0; i < nav->topLevelItemCount(); ++i)
            if (nav->topLevelItem(i)->childCount())
                nav->topLevelItem(i)->setExpanded(true);
    pruefe(f.offeneTurniere()->count() == 5, QStringLiteral("Layout: fünf Turnierfenster offen"));
    passt(f, QStringLiteral("Hauptfenster mit fünf Turnierfenstern und offenen Stammdaten"));
    if (nav && nav->isVisible()) {
        f.resize(kPlatz);
        f.zeigeSeite(Seitenart::Panels); // letzter Eintrag der Stammdaten
        beruhige();
        const QTreeWidgetItem *i = nav->currentItem();
        pruefe(i && nav->viewport()->rect().contains(nav->visualItemRect(i).center()), QStringLiteral("Layout: gewählte Stammdatenseite ist in der Leiste zu sehen"));
        // Reicht die Höhe, stehen die Listen ganz da.
        f.resize(kPlatz.width(), 1500);
        beruhige();
        pruefe(nav->verticalScrollBar()->maximum() == 0 && f.offeneTurniere()->verticalScrollBar()->maximum() == 0,
               QStringLiteral("Layout: im hohen Fenster rollen Navigation und Fensterliste nicht"));
    }
    f.schliesseTurnierfenster();
}

} // namespace tz
