#include "startlistentext.h"

#include "anzeigenamen.h"
#include "namenstext.h"
#include "sprache.h"

#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QDate>
#include <QStringList>

#include <algorithm>

namespace tz {

bool Startlistentext::nummerDoppelt(int startnummer) const
{
    return std::count_if(m_t.meldungen.begin(), m_t.meldungen.end(),
                         [startnummer](const Meldung &m) { return m.startnummer == startnummer; })
           > 1;
}

QString Startlistentext::zaehler() const
{
    const auto anwesend = std::count_if(m_t.meldungen.begin(), m_t.meldungen.end(),
                                        [](const Meldung &m) { return m.anwesenheit == Anwesenheit::Anwesend; });
    return tr("%1 gemeldet · %2 anwesend").arg(m_t.meldungen.size()).arg(static_cast<int>(anwesend));
}

QString Startlistentext::hinweise() const
{
    QStringList hinweise;
    for (const Meldung &m : m_t.meldungen)
        if (const Starter *s = findeStarter(m_v, m.starterId); s && s->gesperrt)
            hinweise << tr("Nr. %1 ist vorläufig gesperrt: öffentlich nicht zu sehen, tanzt nicht weiter.").arg(m.startnummer);
    if (std::any_of(m_t.meldungen.begin(), m_t.meldungen.end(), [this](const Meldung &m) { return nummerDoppelt(m.startnummer); }))
        hinweise << tr("Startnummern sind nicht eindeutig (rot markiert).");
    for (const std::string &n : {nummernkonfliktHinweis(m_v, m_t), wdsfNummernHinweis(m_v, m_t)})
        if (!n.empty())
            hinweise << kernText(n);
    // Sternchenregeln (DM/RLT): Schwelle, Tabelle 4.2.4.5, Kreuzvorgabe nach Abzug.
    for (const std::string &s : sternchenHinweise(m_t, regelnDesTurniers(m_v, m_t)))
        hinweise << kernText(s);
    return hinweise.join(QLatin1Char('\n'));
}

QString Startlistentext::setzungshinweis(const Meldung &m) const
{
    QStringList hilfe;
    if (m.weltranglistenplatz > 0)
        hilfe << tr("Weltrangliste der WDSF: Platz %1 (Stand %2).")
                     .arg(m.weltranglistenplatz)
                     .arg(QDate::fromString(QString::fromStdString(m_t.weltranglisteStand), Qt::ISODate)
                              .toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))));
    if (!m_t.runden.empty())
        hilfe << tr("Nach dem Anlegen der ersten Runde nicht mehr änderbar.");
    return hilfe.join(QLatin1Char('\n'));
}

QString Startlistentext::nummerAbgelehnt(bool zahl, int nummer) const
{
    if (!zahl || nummer <= 0)
        return tr("Bitte eine positive ganze Zahl eingeben.");
    switch (m_v.startnummernModus) {
    case StartnummernModus::Einheitlich: return tr("Startnummer %1 ist in der Veranstaltung schon vergeben.").arg(nummer);
    case StartnummernModus::JeTag: return tr("Startnummer %1 ist an diesem Turniertag schon vergeben.").arg(nummer);
    default: return tr("Startnummer %1 ist schon vergeben.").arg(nummer);
    }
}

std::string meldungGesperrt(const Veranstaltung &v, const Turnier &t, const Meldung &alt, const Meldung &neu)
{
    std::string grund = aenderungGesperrt(v, t);
    if (grund.empty())
        grund = anwesenheitGesperrt(v, t, alt.starterId, neu.anwesenheit);
    if (grund.empty() && neu.status == Meldestatus::Abgemeldet && alt.status != neu.status)
        grund = teilnahmeGesperrt(v, t, alt.starterId);
    return grund;
}

static void uebernimmName(Person &ziel, const QString &text)
{
    Person p = personAus(text);
    p.dtvId = ziel.dtvId;
    p.wdsfId = ziel.wdsfId;
    ziel = p;
}

void uebernimmStarterzelle(Starter &s, int spalte, const QString &text)
{
    if (spalte == 1 && s.art == StarterArt::Team)
        s.teamname = text.trimmed().toStdString();
    else if (spalte == 1)
        uebernimmName(s.partner, text);
    else if (spalte == 2)
        uebernimmName(s.partnerin, text);
    else if (spalte == 3)
        s.verein.name = text.trimmed().toStdString();
}

} // namespace tz
