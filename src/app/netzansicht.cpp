#include "netzansicht.h"

#include "ablaufseite.h"
#include "arbeitsseiten.h"
#include "checkinbetrieb.h"
#include "druckdialog.h"
#include "druckwege.h"
#include "turnierfilter.h"
#include "esv/esvimport.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "netz/protokoll.h"
#include "netzbetrieb.h"
#include "seitenbereiche.h"
#include "server/webserver.h"
#include "serverbetrieb.h"
#include "turnierfenster.h"
#include "turnierfensterliste.h"
#include "veranstaltungsdatei.h"
#include "videobetrieb.h"

#include <QApplication>
#include <QStackedWidget>
#include <QTimer>

#include <optional>
#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Netzansicht::Netzansicht(const Fensterzugang &fenster, const Teile &teile, Wege wege)
    : QObject(fenster.fenster), m_f(fenster), m_t(teile), m_wege(std::move(wege))
{
}

Netzbetrieb *Netzansicht::betrieb() const
{
    Netzbetrieb *nb = m_f.betrieb();
    return nb && nb->modus() != Netzbetrieb::Modus::Aus ? nb : nullptr;
}

// Mit gehaltener Sperre geht die Änderung als Auftrag an den Hauptrechner, sonst gilt dessen Stand.
void Netzansicht::bearbeitetAmArbeitsplatz()
{
    // Arbeitsplatz mit gehaltenem Kopf-Ausschnitt (2026-12-21): als Auftrag
    // an den Hauptrechner, nicht zurücksetzen.
    Netzbetrieb *nb = betrieb();
    const TurnierFenster *quelle = m_t.fenster->quelle();
    if (nb && quelle && nb->haeltSperre(quelle->turnierId())) {
        // Turnierfenster: Den Auftrag hat das Fenster schon gestellt, hier folgen die anderen Ansichten.
        m_t.fenster->nachAenderung();
        m_wege.leisteNachziehen();
        return;
    }
    if (nb && m_t.bereiche->haelt()) {
        if (const auto id = netz::turnierAusBereich(m_t.bereiche->gehalten()))
            nb->turnierBearbeitet(*id); // Turnierseite/Startliste mit Turniersperre
        else
            nb->kopfBearbeitet(m_t.bereiche->gehalten());
        m_t.fenster->ausHauptfenster(); // ein Turnierfenster kann dasselbe Turnier zeigen, es schreibt nach Zeilen
        m_wege.titelNachziehen();
        m_wege.leisteNachziehen();
        return;
    }
    // Sicherheitsnetz: am Arbeitsplatz gilt nur der Stand des Hauptrechners.
    if (Netzbetrieb *roh = m_f.betrieb(); roh && roh->empfangen()) {
        if (nb && quelle)
            if (const QString pfad = nb->sichereVerspaetete(quelle->turnierId()); !pfad.isEmpty()) {
                nb->zeigeEmpfangenes();
                m_f.melde(Texte::tr("Das Turnier wird hier nicht mehr geführt. Die letzte Eingabe liegt unter „Nicht übertragene Eingaben“ (Netzwerkstatus)."), 20000);
                return;
            }
        QTimer::singleShot(0, roh, &Netzbetrieb::zeigeEmpfangenes);
    }
    m_f.melde(Texte::tr("Änderung nicht übernommen. %1").arg(m_wege.nurAnsichtText()), 5000);
}

// Die gezeigte Startliste nach einem Check-in von außen neu laden, aber nicht,
// solange darin getippt wird.
void Netzansicht::zeigeStartlisteNeu()
{
    if (m_f.zeigtAuswahl() || m_wege.seitenwahl().art != Seitenart::Startliste)
        return;
    QWidget *fokus = QApplication::focusWidget();
    if (fokus && m_t.seiten->stapel->isAncestorOf(fokus) && fokus->inherits("QLineEdit")) {
        QTimer::singleShot(700, this, &Netzansicht::zeigeStartlisteNeu);
        return;
    }
    m_wege.zeigeWieder(m_wege.seitenwahl());
}

// Ein Turnier kam aus dem Netz. Mehrere Arbeitsplätze schreiben im Sekundentakt: Nachgeladen wird
// nur, was dieses Turnier zeigt, sonst verlöre die Eingabe hier ständig ihre Stelle.
void Netzansicht::zeigeTurnierNeu(int turnierId)
{
    const Seitenwahl gezeigt = m_wege.seitenwahl();
    QWidget *fokus = QApplication::focusWidget();
    const bool tippt = fokus && m_t.seiten->stapel->isAncestorOf(fokus) && (fokus->inherits("QLineEdit") || fokus->inherits("QAbstractSpinBox") || fokus->inherits("QComboBox") || QApplication::activePopupWidget());
    if (gezeigt.turnierId == turnierId || ((gezeigt.art == Seitenart::Turniere || gezeigt.art == Seitenart::Starter) && !tippt))
        m_wege.zeigeWieder(gezeigt);
    for (TurnierFenster *f : m_t.fenster->alle())
        if (f->turnierId() == turnierId)
            f->aktualisiere();
    m_wege.offeneListeNeu();
    m_t.checkin->aktualisiere();
    m_t.video->aktualisiere();
}

// Nach einem Stand vom Hauptrechner; `vorher`: Turniere davor. Geführte Fenster
// bleiben, wie sie sind (Eingabemarke); alle anderen zeigen den neuen Stand.
void Netzansicht::zieheFensterNach(const QList<int> &vorher)
{
    const Netzbetrieb *nb = betrieb();
    const QList<int> jetzt = turnierIds(m_f.v);
    const bool verschoben = jetzt != vorher;
    for (TurnierFenster *f : m_t.fenster->alle())
        if ((jetzt.indexOf(f->turnierId()) != vorher.indexOf(f->turnierId()) || !nb || !nb->haeltSperre(f->turnierId())) && !f->aktualisiere())
            f->close(); // Turnier gelöscht
        else
            f->ablauf()->wrStandNeu(); // gilt je Tag, kommt also auch beim hier geführten Turnier vom Hauptrechner
    if (verschoben)
        m_t.druck->schliesseDialog(); // gehört zum bisherigen Stand
    else if (DruckDialog *d = m_t.druck->dialog())
        d->aktualisiere();
}

// Hier wird gerade ein gehaltener Ausschnitt bearbeitet: Der Rest kommt vom Hauptrechner.
void Netzansicht::uebernehmeNebenEingabe(const Veranstaltung &v, const Seitenwahl &gezeigt, const QList<int> &vorher)
{
    m_f.v = v;
    normalisiere(m_f.v);
    zieheFensterNach(vorher);
    m_t.checkin->aktualisiere();
    m_t.server.setzeVeranstaltung(m_f.v);
    m_wege.titelNachziehen();
    // Die bearbeitete Seite nur neu laden, wenn ihr Turnier verschoben ist:
    // Sie schriebe sonst in ein anderes.
    if (turnierVerschoben(m_f.v, gezeigt))
        m_wege.zeigeWieder(gezeigt);
    else
        m_wege.leisteNachziehen();
}

void Netzansicht::uebernehme(const Veranstaltung &empfangen)
{
    if (!m_f.nurAnsicht())
        return;
    // Gehaltener Kopf-Ausschnitt (2026-12-21): eigene Eingaben bleiben, der
    // Rest kommt vom Hauptrechner; die bearbeitete Seite wird nicht neu gebaut.
    Netzbetrieb *nb = betrieb();
    const bool haelt = m_t.bereiche->haelt() && !m_f.zeigtAuswahl();
    // Ebenso Turniere, die hier in einem Fenster geführt werden (oder deren Fenster zu ist, der Stand aber noch unterwegs).
    std::optional<Veranstaltung> gemischt = nb && !m_f.zeigtAuswahl() && (haelt || nb->fuehrtTurniere()) ? nb->mitEmpfangenemKopf(m_f.v) : std::nullopt;
    const Veranstaltung &v = gemischt ? *gemischt : empfangen;
    const Seitenwahl gezeigt = m_wege.seitenwahl();
    const QList<int> vorher = turnierIds(m_f.v);
    if (gemischt && haelt) {
        uebernehmeNebenEingabe(v, gezeigt, vorher);
        return;
    }
    m_f.v = v;
    normalisiere(m_f.v);
    ergaenzeTurniertageAusTiteln(m_f.v);
    belegeRegelwerkVor(m_f.v);
    m_wege.regelwerkWaehlen();
    m_t.datei->verwirf();
    m_wege.arbeitsbereichZeigen();
    m_t.video->aktualisiere(); // Modell ersetzt: Listen neu, Auswahl soweit möglich behalten
    m_t.checkin->aktualisiere(); // Startgeld-Buchungen vom Hauptrechner
    m_wege.zeigeWieder(gezeigt);
    zieheFensterNach(vorher);
    m_t.serverbetrieb->reicheSofortWeiter();
    m_wege.titelNachziehen();
}

} // namespace tz
