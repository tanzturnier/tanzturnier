#include "hauptmenue.h"

#include "anzeigenamen.h"
#include "ausgaben.h"
#include "chairfreigabe.h"
#include "checkinbetrieb.h"
#include "digiseite.h"
#include "digiuebersicht.h"
#include "druck/druck.h"
#include "druckwege.h"
#include "expertenmodus.h"
#include "freiesfenster.h"
#include "ligafenster.h"
#include "seiten.h"
#include "serienfenster.h"
#include "sprachmenue.h"
#include "tvliveexport.h"
#include "verbandsaktionen.h"
#include "zugangsdialog.h"

#include <QAction>
#include <QCoreApplication>
#include <QMenu>
#include <QMenuBar>
#include <QMetaObject>

#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Hauptmenue::Hauptmenue(const Fensterzugang &fenster, QMenuBar *leiste, Teile teile, Wege wege)
    : QObject(fenster.fenster), m_f(fenster), m_leiste(leiste), m_teile(teile), m_wege(std::move(wege))
{
}

void Hauptmenue::schalte(bool offen, bool nurLesen)
{
    for (QAction *a : std::as_const(m_arbeit))
        a->setEnabled(offen && (!nurLesen || m_lesend.contains(a)));
    m_video->setEnabled(offen); // rein lesend, auch „nur Ansicht“
    for (QAction *a : std::as_const(m_offen))
        a->setEnabled(offen);
    for (QAction *a : std::as_const(m_designer))
        a->setEnabled(offen && !m_f.nurAnsicht());
}

void Hauptmenue::baueDatei()
{
#ifdef Q_OS_MACOS
    QMenu *datei = m_leiste->addMenu(Texte::tr("Ablage")); // so heißt das Menü in deutschen Mac-Programmen
#else
    QMenu *datei = m_leiste->addMenu(Texte::tr("&Datei"));
#endif
    datei->addAction(Texte::tr("Veranstaltung &wechseln …"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O), m_f.fenster,
                     m_wege.veranstaltungWechseln);
    datei->addAction(Texte::tr("Andere Datei &öffnen …"), QKeySequence::Open, m_f.fenster, m_wege.oeffnen);
    datei->addSeparator();
    m_arbeit << datei->addAction(Texte::tr("Jetzt &speichern"), QKeySequence::Save, m_f.fenster, m_wege.speichern);
    m_arbeit << datei->addAction(Texte::tr("Speichern &unter …"), QKeySequence::SaveAs, m_f.fenster,
                                          m_wege.speichernUnter);
    m_arbeit << datei->addAction(Texte::tr("Si&cherungen …"), m_f.fenster, m_wege.sicherungen);
    datei->addSeparator();
    m_lesend << datei->addAction(Texte::tr("Ergebnisse als &Webseiten exportieren …"), this,
                                 [this] { m_teile.ausgaben->oeffneHtmlExport(-1); });
    m_arbeit << m_lesend;
    m_arbeit << datei->addAction(Texte::tr("TV-&Grafik-Export-Ordner festlegen …"), m_teile.ausgaben, &Ausgaben::legeTvExportOrdnerFest);
    QAction *tvAus = datei->addAction(Texte::tr("TV-Grafik-Export ausschalten"), this, [this] {
        speichereTvExportOrdner(m_f.v, QString(), QString());
        m_f.melde(Texte::tr("TV-Grafik-Export ausgeschaltet. Die vorhandenen Dateien bleiben liegen."), 6000);
    });
    connect(datei, &QMenu::aboutToShow, tvAus, [this, tvAus] { tvAus->setVisible(!tvExportOrdner(m_f.v).isEmpty()); });
    tvAus->setVisible(false);
    m_arbeit << datei->addAction(Texte::tr("E&rgebnisdaten für Grafik und Medien …"), m_teile.ausgaben, &Ausgaben::zeigeErgebnisdaten);
    m_arbeit << datei->addAction(Texte::tr("&HeatDraw …"), m_teile.ausgaben, &Ausgaben::zeigeHeatdraw);
    baueProgrammeintraege(datei);
}

void Hauptmenue::baueProgrammeintraege(QMenu *datei)
{
    datei->addSeparator();
    // Nur bei eingeschaltetem Expertenmodus: der Schalter zum Ausschalten.
    QAction *experteAus = datei->addAction(Texte::tr("Expertenmodus ausschalten"), this, [] { setzeExpertenmodus(false); });
    experteAus->setObjectName(QStringLiteral("expertenmodusAus"));
    experteAus->setMenuRole(QAction::NoRole);
    experteAus->setVisible(expertenmodus());
    connect(&Expertenmodus::instanz(), &Expertenmodus::geaendert, experteAus, [experteAus] { experteAus->setVisible(expertenmodus()); });
    baueSprachmenue(datei, m_f.fenster, [this] {
        if (!m_f.zeigtAuswahl())
            return false;
        QMetaObject::invokeMethod(m_f.fenster, m_wege.spracheWechseln, Qt::QueuedConnection);
        return true;
    });
    datei->addSeparator();
    QAction *beenden = datei->addAction(Texte::tr("&Beenden"), QKeySequence::Quit, m_f.fenster, &QWidget::close);
    beenden->setMenuRole(QAction::QuitRole); // macOS: „Tanzturnier beenden“ im Programmmenü
}

void Hauptmenue::baueTurnier()
{
    QMenu *turnier = m_leiste->addMenu(Texte::tr("&Turnier"));
    turnier->addAction(Texte::tr("&Neues Turnier"), QKeySequence(Qt::CTRL | Qt::Key_T), m_f.fenster,
                       m_wege.neuesTurnier);
    turnier->addAction(Texte::tr("Alle &Turniere …"), this, [this] { m_f.zeigeSeite(Seitenart::Turniere, -1); });
    QAction *pruefungAktion = turnier->addAction(Texte::tr("Veranstaltung &prüfen …"), m_f.fenster, m_wege.pruefen);
    QMenu *oeffnenUnter = turnier->addMenu(Texte::tr("Turnier &öffnen"));
    connect(oeffnenUnter, &QMenu::aboutToShow, this, [this, oeffnenUnter] { m_wege.fuelleOeffnen(oeffnenUnter); });
    QAction *checkinAktion = turnier->addAction(Texte::tr("&Check-in …"), m_teile.checkin, &Checkinbetrieb::oeffneHeute);
    QAction *startgeldAktion = turnier->addAction(Texte::tr("&Startgeld …"), this, [this] {
        if (CheckinFenster *c = m_teile.checkin->oeffne(-1))
            c->oeffneStartgeld();
    });
    turnier->addAction(Texte::tr("Startgelder festlegen …"), m_f.fenster, m_wege.startgelder);
    QAction *terminalAktion = turnier->addAction(Texte::tr("Check-in-Ter&minal …"), this, [this] {
        m_teile.druck->sichereCodeschluessel();
        zeigeTerminalDialog(*m_f.kontext.server, m_f.fenster);
    });
    turnier->addAction(Texte::tr("Di&gis …"), this, [this] { zeigeDigiUebersicht(*m_f.kontext.server, m_f.fenster); });
    QAction *kombinationAktion = turnier->addAction(Texte::tr("Errechnete K&ombination …"), this, [this] { m_f.kontext.errechneteKombination(); });
    m_video = turnier->addAction(Texte::tr("&Videoausgabe …"), m_f.fenster, m_wege.video);
    turnier->addSeparator();
    m_teile.verband->baueMenue(turnier);
    m_arbeit << turnier->addAction(Texte::tr("&Kennwort der Chairperson …"), this, &Hauptmenue::setzeChairKennwort);
    turnier->addSeparator();
    // Rechnet nur mit fremden Dateien: auch ohne geöffnete Veranstaltung und am Arbeitsplatz.
    QAction *ligaAktion = turnier->addAction(Texte::tr("&Ligatabelle …"), this, &Hauptmenue::zeigeLigatabelle);
    QAction *serienAktion = turnier->addAction(Texte::tr("Se&rienwertung …"), this, &Hauptmenue::zeigeSerienwertung);
    QAction *zugangAktion = turnier->addAction(Texte::tr("&Zugangsdaten DTV/WDSF …"), this,
                                               [this] { ZugangsDialog(ZugangsDialog::Reiter::Esv, m_f.fenster).exec(); });
    // Das Menü selbst bleibt am Arbeitsplatz erreichbar (Videoausgabe ist rein
    // lesend); gesperrt werden seine übrigen Einträge (schalte).
    for (QAction *a : turnier->actions())
        // Prüfung: liest nur. Check-in/Startgeld: am Arbeitsplatz zum Kassieren (Buchung geht an den Hauptrechner).
        // Zugangsdaten: gehören zum Rechner, also auch in der Veranstaltungsauswahl.
        if (a != m_video && a != checkinAktion && a != startgeldAktion && a != pruefungAktion && a != zugangAktion && a != ligaAktion && a != serienAktion && !a->isSeparator())
            m_arbeit << a;
    // Ohne geöffnete Veranstaltung täten sie wortlos nichts: dort ausgrauen.
    m_offen << checkinAktion << startgeldAktion << pruefungAktion;
    m_designer << kombinationAktion << terminalAktion; // ebenso, und nur am Hauptrechner
}

// Jeder Punkt führt in die Vorschau; gedruckt oder gespeichert wird dort.
void Hauptmenue::baueDruck()
{
    QMenu *drucken = m_leiste->addMenu(Texte::tr("&Drucken"));
    drucken->addAction(Texte::tr("&Listen drucken …"), QKeySequence::Print, this,
                       [this] { m_teile.druck->oeffneDruckDialog(m_f.gewaehltesTurnier(), -1); });
    drucken->addSection(Texte::tr("Veranstaltung"));
    for (Liste liste : listenDerEbene(Ebene::Veranstaltung))
        drucken->addAction(kernText(listenName(liste)) + QStringLiteral(" …"), this, [this, liste] { m_teile.druck->druckeListe(liste, -1); });
    // Designer für Urkunden und Startnummern: auch ohne den Umweg über die Druckdialoge.
    drucken->addSection(Texte::tr("Gestaltung"));
    QAction *urkundenDesigner =
        drucken->addAction(Texte::tr("&Urkundendesigner …"), this, [this] { m_teile.druck->oeffneDesigner(LayoutArt::Urkunde); });
    urkundenDesigner->setToolTip(Texte::tr("Urkunden-Layouts gestalten"));
    QAction *nummernDesigner =
        drucken->addAction(Texte::tr("&Startnummerndesigner …"), this, [this] { m_teile.druck->oeffneDesigner(LayoutArt::Startnummer); });
    nummernDesigner->setToolTip(Texte::tr("Startnummern-Layouts gestalten"));
    // Am Arbeitsplatz „nur Ansicht“ bleibt das Menü Drucken frei; die Designer wären dort wirkungslos.
    m_designer << urkundenDesigner << nummernDesigner;
    m_arbeit << drucken->menuAction();
    m_lesend << drucken->menuAction();
}

void Hauptmenue::setzeChairKennwort()
{
    if (m_f.zeigtAuswahl() || m_f.nurAnsicht()) // im Netz nur am Hauptrechner
        return;
    if (frageNeuesChairKennwort(m_f.fenster, m_f.v)) {
        m_f.kontext.geaendert();
        m_f.melde(Texte::tr("Kennwort der Chairperson gesetzt."), 10000);
    }
}

void Hauptmenue::zeigeLigatabelle()
{
    if (auto *offen = m_f.fenster->findChild<LigaFenster *>()) {
        holeNachVorn(offen);
        return;
    }
    auto *f = new LigaFenster(m_wege.ordner(), m_f.fenster);
    machFrei(f);
    f->setAttribute(Qt::WA_DeleteOnClose);
    holeNachVorn(f);
}

void Hauptmenue::zeigeSerienwertung()
{
    if (auto *offen = m_f.fenster->findChild<SerienFenster *>()) {
        holeNachVorn(offen);
        return;
    }
    auto *f = new SerienFenster(m_wege.ordner(), m_f.fenster);
    machFrei(f);
    f->setAttribute(Qt::WA_DeleteOnClose);
    holeNachVorn(f);
}

} // namespace tz
