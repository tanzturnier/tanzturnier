#include "arbeitsseiten.h"

#include "einstellungsseiten.h"
#include "gestaltung.h"
#include "personalplanseite.h"
#include "runden.h"
#include "seiten.h"
#include "stammseiten.h"
#include "uebersicht.h"
#include "umbruchzeile.h"
#include "zeitplanseite.h"

#include <QLayout>

#include <initializer_list>
#include <utility>

namespace tz {

Arbeitsseiten::Arbeitsseiten(QWidget *fenster, Wege wege) : m_fenster(fenster), m_wege(std::move(wege)) {}

void Arbeitsseiten::baue(Kontext &kontext)
{
    stapel = new Seitenstapel;
    veranstaltung = new VeranstaltungSeite(kontext);
    wertungsrichter = new WertungsrichterSeite(kontext);
    offizielle = new OffizielleSeite(kontext);
    starter = new StarterSeite(kontext);
    turnier = new TurnierSeite(kontext);
    startliste = new StartlisteSeite(kontext);
    runden = new RundenSeite(kontext);
    ergebnis = new ErgebnisSeite(kontext);
    turniere = new TurniereSeite(kontext);
    flaechen = new FlaechenSeite(kontext);
    uebersicht = new UebersichtSeite(kontext);
    verbindeUebersicht();
    panels = new PanelSeite(kontext);
    zeitplan = new ZeitplanSeite(kontext);
    personalplan = new PersonalplanSeite(kontext);
    for (QWidget *s : std::initializer_list<QWidget *>{veranstaltung, wertungsrichter, offizielle, starter,
                                                       turnier, startliste, runden, ergebnis, turniere,
                                                       flaechen, panels, uebersicht, zeitplan, personalplan}) {
        s->layout()->setContentsMargins(abstand::kGruppe, abstand::kMittel, abstand::kGruppe, abstand::kMittel);
        stapel->addWidget(s);
    }
    uebersicht->layout()->setContentsMargins(0, 0, 0, 0); // ihr Kopfband reicht bis an den Rand
}

void Arbeitsseiten::verbindeUebersicht()
{
    QObject::connect(uebersicht, &UebersichtSeite::seiteGewuenscht, m_fenster, [this](int art) { m_wege.zeigeSeite(static_cast<Seitenart>(art), -1); });
    QObject::connect(uebersicht, &UebersichtSeite::turnierGewuenscht, m_fenster, [this](int nummer) {
        // Vorbereitung: Turnierdaten; Turniertag: gleich das Turnierfenster.
        if (uebersicht->zeigtTurniertag())
            m_wege.oeffneTurnier(nummer);
        else
            m_wege.zeigeSeite(Seitenart::Turnier, nummer);
    });
    QObject::connect(uebersicht, &UebersichtSeite::wertungsrichterGewuenscht, m_fenster, [this](int nummer) {
        m_wege.zeigeSeite(Seitenart::Turnier, nummer);
        turnier->zeigeWertungsrichter();
    });
    QObject::connect(uebersicht, &UebersichtSeite::checkinGewuenscht, m_fenster, m_wege.checkin);
    QObject::connect(uebersicht, &UebersichtSeite::pruefungGewuenscht, m_fenster, m_wege.pruefung);
    QObject::connect(uebersicht, &UebersichtSeite::startgeldGewuenscht, m_fenster, m_wege.startgeld);
    // Tageswechsel: „Als Nächstes“ gilt ab Mitternacht für den neuen Tag.
    QObject::connect(uebersicht, &UebersichtSeite::minuteVergangen, m_fenster, m_wege.minuteVergangen);
}

void Arbeitsseiten::zeige(Seitenart art, int nummer)
{
    Seite *seite = nullptr;
    switch (art) {
    case Seitenart::Veranstaltung: seite = veranstaltung; break;
    case Seitenart::Wertungsrichter: seite = wertungsrichter; break;
    case Seitenart::Offizielle: seite = offizielle; break;
    case Seitenart::Starter: seite = starter; break;
    case Seitenart::Turnier: seite = turnier; break;
    case Seitenart::Startliste: seite = startliste; break;
    case Seitenart::Runden: seite = runden; break;
    case Seitenart::Ergebnis: seite = ergebnis; break;
    case Seitenart::Turniere: seite = turniere; break;
    case Seitenart::Flaechen: seite = flaechen; break;
    case Seitenart::Uebersicht: seite = uebersicht; break;
    case Seitenart::Zeitplan: seite = zeitplan; break;
    case Seitenart::Personalplan: seite = personalplan; break;
    case Seitenart::Panels: seite = panels; break;
    case Seitenart::Video: return; // öffnet ein Fenster (oeffneVideo), keine Seite
    }
    seite->zeige(nummer);
    stapel->setCurrentWidget(seite);
}

void Arbeitsseiten::ziehePlaeneNach()
{
    if (stapel->currentWidget() == zeitplan)
        zeitplan->nachziehen(); // geänderte Meldungen ändern Gruppen und Dauern
    if (stapel->currentWidget() == personalplan)
        personalplan->nachziehen();
}

} // namespace tz
