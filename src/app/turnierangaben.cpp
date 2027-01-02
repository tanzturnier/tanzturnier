#include "turnierangaben.h"

#include "anzeigenamen.h"

#include "kern/ablauf.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"

#include <algorithm>
#include <tuple>

namespace tz {

const Regelwerk *Turnierangaben::regelwerk() const
{
    const Verband verband = verbandDesTurniers(m_t);
    return verband != Verband::DTV ? &regelnDerVeranstaltung(m_v, verband) : m_dtv;
}

const Wettbewerbsart *Turnierangaben::wettbewerbsart() const
{
    const Regelwerk *r = regelwerk();
    return r ? r->wettbewerbsart(m_t.wettbewerbsart) : nullptr;
}

std::string Turnierangaben::setze(Angabe angabe, std::string wert)
{
    const auto angaben = [this] {
        return std::tie(m_t.wettbewerbsart, m_t.turnierform, m_t.startgruppe, m_t.startklasse, m_t.turnierart, m_t.taenze);
    };
    const auto vorher = std::make_tuple(m_t.wettbewerbsart, m_t.turnierform, m_t.startgruppe, m_t.startklasse, m_t.turnierart, m_t.taenze);
    std::string grund;
    switch (angabe) {
    case Angabe::Wettbewerbsart: grund = setzeWettbewerbsart(wert); break;
    case Angabe::Turnierform: m_t.turnierform = wert; break;
    case Angabe::Startgruppe: setzeStartgruppe(wert); break;
    case Angabe::Startklasse: wechsleStartklasse(m_t, wettbewerbsart(), wert); break; // Tänze folgen der Klasse, eigene Auswahl bleibt
    case Angabe::Turnierart: grund = setzeTurnierart(wert); break;
    }
    if (!grund.empty())
        return grund;
    if (angabe == Angabe::Wettbewerbsart || angabe == Angabe::Turnierform)
        setzeMeisterschaftsplaetze();
    if (angaben() != vorher) // UX3-2: Ergebnisliste, Bericht und ESV-Datei nennen diese Angaben
        unterlagenVeraltet(m_t);
    return {};
}

std::string Turnierangaben::setzeWettbewerbsart(const std::string &wert)
{
    if (wert != m_t.wettbewerbsart && turnierGewertet(m_t)) // UX3-4, wie bei der Turnierart
        return satz("Für dieses Turnier sind schon Wertungen erfasst. Die Wettbewerbsart lässt sich nicht mehr ändern.");
    m_t.wettbewerbsart = wert;
    // Andere Wettbewerbsart, andere Listen: Was es dort nicht gibt, bekommt den
    // ersten Wert der Art (Formation: Liga statt Startklasse, „Vortrag“ statt
    // Tänze). Sind schon Runden angelegt, bleibt alles stehen.
    if (const Wettbewerbsart *wa = wettbewerbsart(); wa && m_t.runden.empty())
        passeAnWettbewerbsart(m_t, *wa);
    return {};
}

std::string Turnierangaben::setzeTurnierart(const std::string &wert)
{
    if (wert != m_t.turnierart && turnierGewertet(m_t))
        return satz("Für dieses Turnier sind schon Wertungen erfasst. Die Turnierart lässt sich nicht mehr ändern.");
    m_t.turnierart = wert;
    const Wettbewerbsart *wa = wettbewerbsart();
    if (wa && wa->turnierart(wert))
        belegeTaenzeVor(m_t, *wa);
    return {};
}

// WDSF Solo und Synchro: Juvenile I tanzt weniger Tänze. Nur wenn die Tänze bisher die der alten Gruppe waren.
void Turnierangaben::setzeStartgruppe(const std::string &wert)
{
    const Wettbewerbsart *wa = wettbewerbsart();
    const auto alt = wa ? wa->vorbelegteTaenze(m_t.turnierart, m_t.startklasse, m_t.startgruppe) : std::vector<std::string>{};
    m_t.startgruppe = wert;
    const auto neu = wa ? wa->vorbelegteTaenze(m_t.turnierart, m_t.startklasse, wert) : alt;
    if (neu != alt && m_t.taenze == alt)
        setzeTaenze(m_t, neu); // mit Wertungen bleiben die Tänze stehen
}

void Turnierangaben::setzeMeisterschaftsplaetze()
{
    if (!m_dtv || !m_t.stichrunden.empty())
        return;
    const Stichrundenregel *q = qualifikationsregel(m_t, *m_dtv);
    if (q && q->zweck == "qualifikation") {
        if (m_t.meisterschaftsplaetze == 0 && q->berechtigt.size() == 1)
            m_t.meisterschaftsplaetze = q->berechtigt.front();
    } else if (!meisterschaftsplaetzeMoeglich(m_t, *m_dtv)) {
        m_t.meisterschaftsplaetze = 0;
    }
}

static std::string tanzliste(const Turnier &t)
{
    QStringList l;
    for (const std::string &tanz : t.taenze)
        l << anzeigeTanz(tanz);
    return l.join(QStringLiteral(", ")).toStdString();
}

QStringList verlustBeimUmstellen(const Turnier &alt, const Turnier &neu)
{
    QStringList verlust;
    const auto feld = [&verlust](const QString &name, const std::string &a, const std::string &b) {
        if (a != b && !a.empty())
            verlust << Turnierangaben::tr("%1: %2 → %3").arg(name, QString::fromStdString(a), b.empty() ? Turnierangaben::tr("leer") : QString::fromStdString(b));
    };
    feld(Turnierangaben::tr("Wettbewerbsart"), alt.wettbewerbsart, neu.wettbewerbsart);
    feld(Turnierangaben::tr("Turnierform"), alt.turnierform, neu.turnierform);
    feld(Turnierangaben::tr("Startgruppe"), alt.startgruppe, neu.startgruppe);
    feld(Turnierangaben::tr("Startklasse"), alt.startklasse, neu.startklasse);
    feld(Turnierangaben::tr("Turnierart"), alt.turnierart, neu.turnierart);
    feld(Turnierangaben::tr("Tänze"), tanzliste(alt), tanzliste(neu));
    if (alt.meisterschaftsplaetze != neu.meisterschaftsplaetze && alt.meisterschaftsplaetze > 0)
        verlust << Turnierangaben::tr("Meisterschaftsplätze: %1 → %2").arg(alt.meisterschaftsplaetze).arg(neu.meisterschaftsplaetze);
    if (alt.rollen.beisitzerIds.size() != neu.rollen.beisitzerIds.size())
        verlust << Turnierangaben::tr("Beisitzer: entfällt");
    return verlust;
}

void uebernimmAngaben(Turnier &t, const Turnier &a)
{
    t.wettbewerbsart = a.wettbewerbsart;
    t.turnierform = a.turnierform;
    t.startgruppe = a.startgruppe;
    t.startklasse = a.startklasse;
    t.turnierart = a.turnierart;
    t.taenze = a.taenze;
    t.meisterschaftsplaetze = a.meisterschaftsplaetze;
}

bool gleicheAngaben(const Turnier &a, const Turnier &b)
{
    return a.wettbewerbsart == b.wettbewerbsart && a.turnierform == b.turnierform && a.startgruppe == b.startgruppe && a.startklasse == b.startklasse
           && a.turnierart == b.turnierart && a.taenze == b.taenze && a.meisterschaftsplaetze == b.meisterschaftsplaetze;
}

} // namespace tz
