#include "checkinbetrieb.h"

#include "anzeigenamen.h"
#include "freiesfenster.h"
#include "kern/qsatz.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "netzbetrieb.h"
#include "seiten.h"
#include "uebersicht.h"
#include "server/webserver.h"

#include <QApplication>
#include <QDateTime>
#include <QLineEdit>

#include <algorithm>
#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Checkinbetrieb::Checkinbetrieb(const Fensterzugang &fenster, Wege wege) : QObject(fenster.fenster), m_f(fenster), m_wege(std::move(wege))
{
    // Self-Service-Terminal: bucht wie ein Check-in-Arbeitsplatz, auch in Turniere,
    // die gerade ein anderer Rechner hält.
    m_f.kontext.server->bucheCheckin = [this](const Checkinbuchung &b) { return bucheVomTerminal(b); };
}

void Checkinbetrieb::schliesse()
{
    if (m_dialog)
        m_dialog->close();
    m_dialog = nullptr;
}

void Checkinbetrieb::aktualisiere()
{
    if (m_dialog)
        m_dialog->aktualisiere();
}

CheckinFenster *Checkinbetrieb::oeffne(int turnier, const QString &tag)
{
    if (m_f.zeigtAuswahl())
        return nullptr;
    Netzbetrieb *netz = m_f.betrieb();
    const bool arbeitsplatz = netz && netz->modus() == Netzbetrieb::Modus::Arbeitsplatz;
    if (m_f.nurAnsicht() && !arbeitsplatz) {
        m_f.melde(m_wege.nurAnsichtText(), 6000);
        return nullptr;
    }
    if (!m_dialog) {
        baue(m_f.fenster);
        machFrei(m_dialog);
    }
    m_dialog->aktualisiere();
    m_dialog->setzeBereich({tag.toStdString(), turnier});
    holeNachVorn(m_dialog);
    m_dialog->suchfeld()->setFocus();
    return m_dialog;
}

// Am Turniertag gleich auf den Tag eingestellt, sonst alle Tage.
void Checkinbetrieb::oeffneHeute()
{
    oeffne(-1, tagHeute());
}

CheckinFenster *Checkinbetrieb::bettEin(QWidget *eltern)
{
    if (m_f.zeigtAuswahl() || m_dialog)
        return nullptr;
    baue(eltern);
    m_dialog->setWindowFlags(Qt::Widget);
    m_dialog->aktualisiere();
    m_tag = tagHeute();
    m_dialog->setzeBereich({m_tag->toStdString(), -1});
    return m_dialog;
}

void Checkinbetrieb::baue(QWidget *eltern)
{
    Netzbetrieb *netz = m_f.betrieb();
    const bool arbeitsplatz = netz && netz->modus() == Netzbetrieb::Modus::Arbeitsplatz;
    m_dialog = new CheckinFenster(
        m_f.v,
        [this] {
            m_f.kontext.geaendert();
    m_f.alleNachziehen(); // wer nach der Auslosung dazukommt, muss im Ablauf erscheinen
            m_f.kontext.verteile();
        },
        m_f.kontext.vorschau, eltern);
    m_dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(m_dialog, &QDialog::finished, this, [this] { m_dialog = nullptr; });
    m_tag.reset();
    if (m_heute.isValid())
        m_dialog->setzeUhr([this] { return QDateTime(m_heute, QTime(10, 0)).toString(Qt::ISODate).toStdString(); });
    // Am Arbeitsplatz entscheidet der Hauptrechner, ob gebucht werden kann.
    if (!arbeitsplatz) {
        m_dialog->setzeSperrpruefung(m_f.kontext.turnierBearbeitetVon);
        m_dialog->setzeEinordnung([this](const Checkinbuchung &b) { // wie das Self-Service-Terminal
            return m_f.betrieb() && !m_f.betrieb()->checkinEinordnen(b) ? Texte::tr("Der Check-in konnte im Netz nicht eingeordnet werden.")
                                                                                             : QString();
        });
    }
    // Startgeld: Arbeitsplatz bucht über das Netz, sonst ins Modell.
    m_dialog->setzeZahlungsweg([this](const Zahlung &z, QString *f) { return bucheStartgeld(z, f); },
                                Kasse::diesesRechners(netz ? netz->einstellungen().rechnerName : QString()),
                                arbeitsplatz);
    if (arbeitsplatz) {
        m_dialog->setzeCheckinweg([this](const Checkinbuchung &b, QString *f) { return m_f.betrieb()->checkinStellen(b, f); });
        m_dialog->setzeVerbunden(netz->checkinMoeglich());
    }
}

QString Checkinbetrieb::tagHeute() const
{
    const std::string heute = (m_heute.isValid() ? m_heute : turnierdatum()).toString(Qt::ISODate).toStdString();
    const std::string tag = checkinStarttag(m_f.v, heute);
    // Der Tagesfilter der Turnierliste zählt nur, wenn heute nicht getanzt wird: Sonst wäre ein anderer Tag unbemerkt vorbelegt.
    if (!tag.empty() && tag != heute)
        if (const QString gewaehlt = m_wege.gefilterterTag(); !gewaehlt.isEmpty())
            return gewaehlt;
    return QString::fromStdString(tag);
}

void Checkinbetrieb::zieheTagNach()
{
    if (!m_dialog || !m_tag || QApplication::activeModalWidget())
        return;
    const QString tag = tagHeute();
    if (tag == *m_tag)
        return;
    if (const Checkinbereich b = m_dialog->bereich(); b.turnier < 0 && b.tag == m_tag->toStdString()) // sonst gilt die Wahl am Platz
        m_dialog->setzeBereich({tag.toStdString(), -1});
    m_tag = tag;
}

bool Checkinbetrieb::bucheStartgeld(const Zahlung &z, QString *fehler)
{
    Netzbetrieb *netz = m_f.betrieb();
    if (m_f.nurAnsicht()) {
        if (netz && netz->modus() == Netzbetrieb::Modus::Arbeitsplatz)
            return netz->zahlungStellen(z, fehler); // erscheint mit dem nächsten Stand des Hauptrechners
        if (fehler)
            *fehler = m_wege.nurAnsichtText();
        return false;
    }
    bool neu = false;
    const QString e = QString::fromStdString(bucheZahlung(m_f.v, z, &neu));
    if (netz && netz->modus() == Netzbetrieb::Modus::Hauptrechner)
        netz->zahlungVermerken(z, e);
    if (!e.isEmpty()) {
        if (fehler)
            *fehler = e;
        return false;
    }
    if (neu) {
        m_f.kontext.geaendert(); // verteilt den Stand (Kopf) an die Arbeitsplätze
        m_f.speichereSofort(); // Geld: nicht erst mit dem Speichertakt
    }
    return true;
}

bool Checkinbetrieb::buche(const Checkinbuchung &b, QString *fehler)
{
    const QString e = m_f.nurAnsicht() || m_f.zeigtAuswahl() ? Texte::tr("Die Veranstaltung ist am Hauptrechner nicht geöffnet.")
                                                     : QString::fromStdString(tz::bucheCheckin(m_f.v, b));
    if (!e.isEmpty()) {
        if (fehler)
            *fehler = e;
        return false;
    }
    m_f.kontext.geaendert();
    m_f.alleNachziehen(); // verteilt den Stand und zieht Check-in und Turnierfenster nach
    m_wege.startlisteNeu();
    m_f.speichereSofort(); // sofort; scheitert es, erfährt es der Arbeitsplatz mit der Bestätigung (speicherfehler)
    return true;
}

QString Checkinbetrieb::bucheVomTerminal(const Checkinbuchung &b)
{
    if (m_f.nurAnsicht() || m_f.zeigtAuswahl())
        return Texte::tr("Eingecheckt wird am Hauptrechner.");
    Veranstaltung probe = m_f.v;
    if (const std::string e = tz::bucheCheckin(probe, b); !e.empty())
        return kernText(e);
    if (m_f.betrieb() && !m_f.betrieb()->checkinEinordnen(b))
        return Texte::tr("Der Check-in konnte im Netz nicht eingeordnet werden.");
    QString fehler;
    buche(b, &fehler);
    m_f.kontext.server->setzeVeranstaltung(m_f.v); // die Antwort zeigt den neuen Stand
    return fehler;
}

void Checkinbetrieb::trageNach(int turnierId, const Checkinbuchung &b)
{
    const auto it = std::ranges::find(m_f.v.turniere, turnierId, &Turnier::id);
    if (!m_f.nurAnsicht() || it == m_f.v.turniere.end() || !trageCheckinEin(*it, b))
        return;
    m_wege.nachgetragen();
}

} // namespace tz
