#include "druckwege.h"

#include "anzeigenamen.h"
#include "designer.h"
#include "druckdialog.h"
#include "druckoptionen.h"
#include "fenstergroesse.h"
#include "freiesfenster.h"
#include "kern/qsatz.h"
#include "ordner.h"
#include "seiten.h"
#include "server/webserver.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "vorschau.h"

#include <QCoreApplication>
#include <QDate>

#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Druckwege::Druckwege(const Fensterzugang &fenster, std::function<QString()> ordner, std::function<void(Liste, int)> gedruckt)
    : QObject(fenster.fenster), m_f(fenster), m_ordner(std::move(ordner)), m_gedruckt(std::move(gedruckt))
{
}

DruckDialog *Druckwege::dialog() const { return m_dialog; }

void Druckwege::schliesseDialog()
{
    if (m_dialog)
        m_dialog->close();
}

// Fragt im Dialog nach den Angaben und baut das Dokument; ohne Wert = abgebrochen.
template<typename Dialog, typename Baue>
std::optional<Dokument> Druckwege::frage(int turnier, const Baue &baue)
{
    Dialog dlg(m_f.v, turnier, m_f.fenster);
    const bool ok = fuehreAus(dlg);
    if (dlg.uebernimm(m_f.v, ok)) // Darstellung, Layouts aus dem Designer, gewähltes Layout
        m_f.kontext.geaendert();
    return ok ? std::optional(baue(dlg.auftrag())) : std::nullopt;
}

void Druckwege::druckeListe(Liste liste, int turnier)
{
    if (liste == Liste::CheckinCodes)
        sichereCodeschluessel();
    const QString name = kernText(listenName(liste));
    const bool veranstaltungsweit = eintrag(liste).ebene == Ebene::Veranstaltung;
    const bool alleTurniere = liste == Liste::Startnummern && turnier < 0; // Auswahl im Dialog
    if (!veranstaltungsweit && !alleTurniere && (turnier < 0 || turnier >= static_cast<int>(m_f.v.turniere.size()))) {
        Systemmeldung::information(m_f.fenster, name, Texte::tr("Bitte links zuerst ein Turnier wählen."));
        return;
    }
    if (liste == Liste::Startnummern || liste == Liste::Urkunden) {
        druckeGestaltetes(liste, turnier, name);
        return;
    }
    const Dokument d = erzeuge(m_f.v, druckauftrag(liste, veranstaltungsweit ? -1 : turnier));
    if (!d.fehler.isEmpty()) {
        Systemmeldung::information(m_f.fenster, Texte::tr("%1 – nicht möglich").arg(name),
                                 Texte::tr("Die Liste „%1“ lässt sich noch nicht drucken:\n\n%2").arg(name, kernText(d.fehler)));
        return;
    }
    m_gedruckt(liste, veranstaltungsweit ? -1 : turnier);
    zeigeVorschau({d}, m_f.fenster, QString(), m_ordner());
}

// Urkunden und Startnummern brauchen Angaben (Auswahl, Format) – erst der Dialog.
void Druckwege::druckeGestaltetes(Liste liste, int turnier, const QString &name)
{
    const std::optional<Dokument> d = liste == Liste::Startnummern
                                          ? frage<StartnummernDialog>(turnier, [this](const auto &a) { return startnummern(m_f.v, a); })
                                          : frage<UrkundenDialog>(turnier, [this](const auto &a) { return urkunden(m_f.v, a); });
    if (!d)
        return;
    if (!d->fehler.isEmpty()) {
        Systemmeldung::information(m_f.fenster, Texte::tr("%1 – nicht möglich").arg(name), kernText(d->fehler));
        return;
    }
    zeigeVorschau({*d}, m_f.fenster, QString(), m_ordner());
}

void Druckwege::oeffneDruckDialog(int turnier, int runde)
{
    if (m_dialog)
        m_dialog->close();
    // Dort lassen sich auch Codes drucken; Vergangenes bleibt unverändert.
    if (QString::fromStdString(m_f.v.datumBis) >= QDate::currentDate().toString(Qt::ISODate))
        sichereCodeschluessel();
    m_dialog = new DruckDialog(m_f.v, turnier, runde, m_ordner(), m_f.fenster);
    m_dialog->auswahl().setzeDigidaten([this](int t) { return digiVergleichsdaten(t); });
    m_dialog->aktualisiere();
    m_dialog->setzeGedrucktMelder([this](Liste liste, int t) { m_gedruckt(liste, t); });
    m_dialog->setAttribute(Qt::WA_DeleteOnClose);
    machFrei(m_dialog);
    holeNachVorn(m_dialog);
}

void Druckwege::oeffneDesigner(LayoutArt art)
{
    if (m_f.nurAnsicht())
        return; // Layouts gehören zur Veranstaltung, die ändert nur der Hauptrechner
    const bool urkunde = art == LayoutArt::Urkunde;
    LayoutDesigner d(m_f.v, art, urkunde ? m_f.v.urkundenLayout : m_f.v.startnummernLayout,
                     m_f.fenster);
    if (!fuehreAus(d))
        return;
    m_f.v.layouts = d.layouts();
    m_f.v.layoutBilder = benutzteLayoutBilder(m_f.v.layouts, d.bilder(), m_f.v.startnummernWerbebild);
    // Welches Layout gedruckt wird, entscheidet weiter der Druckdialog. Nur ein
    // gelöschtes Layout fällt hier auf die Vorgabe zurück.
    std::string &wahl = urkunde ? m_f.v.urkundenLayout : m_f.v.startnummernLayout;
    if (urkunde ? !findeLayout(m_f.v.layouts, wahl) : !gueltigeStartnummernWahl(m_f.v.layouts, wahl))
        wahl.clear();
    m_f.kontext.geaendert();
}

std::shared_ptr<const DigiVergleichsdaten> Druckwege::digiVergleichsdaten(int turnier)
{
    if (turnier < 0 || turnier >= static_cast<int>(m_f.v.turniere.size()))
        return {};
    // Eine eben getippte Änderung steht noch nicht im Protokoll (Takt des Servers).
    m_f.kontext.server->digi().pruefeHandaenderungen(m_f.v, anmeldename());
    return std::make_shared<const DigiVergleichsdaten>(m_f.kontext.server->digi().vergleichsdaten(m_f.v.turniere[static_cast<std::size_t>(turnier)].id));
}

int Druckwege::schreibePdf(Liste liste, int turnier, const QString &pfad, QString *meldung)
{
    const Dokument d = erzeuge(m_f.v, {liste, turnier});
    if (!d.fehler.isEmpty()) {
        if (meldung)
            *meldung = d.fehler;
        return -1;
    }
    return speicherePdf(d, pfad, meldung);
}

// Alte Dateien haben noch kein Geheimnis für die gedruckten Codes. Es entsteht erst,
// wenn es gebraucht wird: vor dem Drucken der Codes und vor dem Koppeln eines Terminals.
void Druckwege::sichereCodeschluessel()
{
    if (m_f.nurAnsicht() || m_f.zeigtAuswahl() || !m_f.v.checkin.codeSchluessel.empty())
        return;
    m_f.v.checkin.codeSchluessel = ordner::neuerCodeschluessel();
    m_f.kontext.geaendert(); // speichern und an die Arbeitsplätze verteilen
}

} // namespace tz
