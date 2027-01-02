#include "endrundentext.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QStringList>

#include <algorithm>

namespace tz {

Platzpruefung::Platzpruefung(const std::vector<std::vector<int>> &plaetze, std::size_t wertungsrichter)
    : m_anzahl(plaetze.size() + 1, 0)
{
    for (const auto &paar : plaetze) {
        m_spalte.push_back(paar[wertungsrichter]);
        if (gueltig(m_spalte.back()))
            ++m_anzahl[static_cast<std::size_t>(m_spalte.back())];
    }
    for (std::size_t p = 1; p < m_anzahl.size(); ++p) {
        if (m_anzahl[p] == 0)
            m_fehlt.push_back(static_cast<int>(p));
        else if (m_anzahl[p] > 1)
            m_doppelt.push_back(static_cast<int>(p));
    }
}

bool Platzpruefung::istDoppelt(std::size_t paar) const
{
    const int p = m_spalte[paar];
    return gueltig(p) && m_anzahl[static_cast<std::size_t>(p)] > 1;
}

// Starterbezeichnung (Schritt 8): „zum nächsten Paar“ abweichend neutral, Einzel unverändert.
QString Endrundentext::bedienung(bool gesperrt) const
{
    if (gesperrt)
        return tr("Die Runde ist beendet. Ändern erst über „Korrigieren …“.");
    return starterAbweichend(m_v, m_t) ? tr("Ziffer = Platz, springt zur nächsten Startnummer. "
                                            "Entf löscht, Eingabetaste springt weiter.")
                                       : tr("Ziffer = Platz, springt zum nächsten Paar. "
                                            "Entf löscht, Eingabetaste springt weiter.");
}

QString Endrundentext::umfang() const
{
    const auto &richter = m_r ? effektiveWertungsrichter(m_t, *m_r) : m_t.wertungsrichterIds;
    const auto &taenze = m_r ? effektiveTaenze(m_t, *m_r) : m_t.taenze;
    QStringList hinweis;
    if (m_r)
        hinweis << starterText(m_v, m_t, tr("%1 Paare · %2 Wertungsrichter · %3 Tänze"))
                       .arg(m_r->startnummern.size())
                       .arg(richter.size())
                       .arg(taenze.size());
    if (richter.empty())
        hinweis << tr("Keine Wertungsrichter zugeteilt (Seite Turnier, Reiter Wertungsrichter).");
    if (taenze.empty())
        hinweis << tr("Keine Tänze gewählt (Seite Turnier).");
    return hinweis.join(QStringLiteral(" — "));
}

QString Endrundentext::anlegenKnopf() const
{
    const int kreuzrunde = letzteKreuzrunde(m_t);
    if (kreuzrunde >= 0) {
        const QString quelle = anzeigeRunde(m_v, m_t, kreuzrunde);
        const int paare = static_cast<int>(qualifizierte(m_t, kreuzrunde, regelnDesTurniers(m_v, m_t)).size());
        return m_r ? tr("Neu aus %1 anlegen …").arg(quelle)
                   : starterText(m_v, m_t, tr("Endrunde aus %1 anlegen (%2 Paare)")).arg(quelle).arg(paare);
    }
    const int teilnehmer = static_cast<int>(
        std::count_if(m_t.meldungen.begin(), m_t.meldungen.end(), [](const Meldung &m) { return startet(m); }));
    return m_r ? tr("Neu aus Startliste anlegen …")
               : starterText(m_v, m_t, tr("Endrunde aus Startliste anlegen (%1 Paare)")).arg(teilnehmer);
}

QString Endrundentext::nochKeine() const
{
    return starterText(m_v, m_t,
                       letzteKreuzrunde(m_t) >= 0 ? tr("Für dieses Turnier gibt es noch keine Endrunde.\n\n"
                                                       "Sie wird aus den Paaren angelegt, die nach der letzten Kreuzrunde "
                                                       "weiterkommen.")
                                                  : tr("Für dieses Turnier gibt es noch keine Endrunde.\n\n"
                                                       "Sie wird aus allen gemeldeten und anwesenden Paaren der Startliste "
                                                       "angelegt."));
}

static QString liste(const std::vector<int> &zahlen)
{
    QStringList s;
    for (int z : zahlen)
        s << QString::number(z);
    return s.join(QStringLiteral(", "));
}

QString Endrundentext::pruefhinweis(const QString &richter, const Platzpruefung &p)
{
    QStringList tip{richter};
    if (!p.fehlt().empty())
        tip << tr("fehlt: %1").arg(liste(p.fehlt()));
    if (!p.doppelt().empty())
        tip << tr("doppelt: %1").arg(liste(p.doppelt()));
    return tip.join(QLatin1Char('\n'));
}

QString Endrundentext::neuAnlegen(int wertungen)
{
    return wertungen > 0 ? tr("Die vorhandene Endrunde samt %1 erfasster %2 wird gelöscht und neu angelegt.")
                               .arg(wertungen)
                               .arg(wertungen == 1 ? tr("Wertung") : tr("Wertungen"))
                         : tr("Die vorhandene Endrunde enthält Wertungen, die dabei gelöscht werden.");
}

Endrundenstarter endrundenstarter(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    Endrundenstarter s;
    // Ablauf nicht startbar/ausführbar (Regel-Engine Schritt 5): keine Endrunde.
    if (const std::string sperre = ablaufsperre(t, regeln); !sperre.empty()) {
        s.hindernis = kernText(sperre);
        return s;
    }
    // Gibt es eine Vor-/Zwischenrunde, kommen die Paare aus deren Auswertung.
    const int kreuzrunde = letzteKreuzrunde(t);
    if (kreuzrunde >= 0) {
        // Sternchenpaare steigen nur in Zwischenrunden ein (F I 4.2.4.1).
        if (const auto offen = offeneSternchenpaare(t, regeln, kreuzrunde); !offen.empty()) {
            s.hindernis = Endrundentext::tr("Es stehen noch Sternchenpaare aus (%1); sie sind für eine Zwischenrunde "
                                            "gesetzt. Bitte auf der Kreuzrunde „Nächste Runde anlegen“ verwenden.")
                              .arg(liste(offen));
            return s;
        }
        s.nummern = qualifizierte(t, kreuzrunde, regeln);
    } else if (t.runden.empty()) {
        s.ersteRunde = true;
        return s;
    } else {
        for (const Meldung &m : t.meldungen)
            if (startet(m))
                s.nummern.push_back(m.startnummer);
        std::sort(s.nummern.begin(), s.nummern.end());
    }
    if (static_cast<int>(s.nummern.size()) < mindestpaareAmTurniertag(t, regeln))
        s.hindernis = kreuzrunde >= 0 ? Endrundentext::tr("Die Auswertung der letzten Kreuzrunde ergibt keine Endrunde. "
                                                          "Bitte die Kreuze vervollständigen oder auf der Kreuzrunde "
                                                          "„Nächste Runde anlegen“ verwenden.")
                                      : starterText(v, t, Endrundentext::tr("Es braucht mindestens zwei gemeldete oder anwesende Paare."));
    return s;
}

} // namespace tz
