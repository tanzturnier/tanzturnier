#include "leitungswechsel.h"

#include "anzeigenamen.h"

#include "kern/ablauf.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <QObject>
#include <QStringList>

#include <algorithm>

namespace tz {

Leitungswechsel::Leitungswechsel(const Veranstaltung &v, const Turnier &t, const Rollen &neu)
    : m_v(v), m_t(t), m_neu(neu),
      m_d22(verbandDesTurniers(t) != Verband::TAF
            && (t.rollen.turnierleiterId != neu.turnierleiterId || t.rollen.beisitzerIds != neu.beisitzerIds))
{
    for (const auto &h : pruefeLeitungswechsel(t.rollen, neu, turnierHatBegonnen(t), verbandDesTurniers(t)))
        m_hinweise.push_back(h.text);
    if (!turnierHatBegonnen(t))
        return;
    Turnier danach = t;
    danach.rollen = neu;
    m_doppelt = doppelrollenHinweise(v, danach);
    const std::vector<std::string> schon = doppelrollenHinweise(v, t);
    std::erase_if(m_doppelt, [&schon](const std::string &x) { return std::find(schon.begin(), schon.end(), x) != schon.end(); });
}

QString Leitungswechsel::frage() const
{
    QStringList texte;
    for (const std::string &x : m_hinweise)
        texte << kernText(x);
    for (const std::string &x : m_doppelt)
        texte << kernText(x);
    return texte.join(QLatin1Char('\n'))
           + (m_d22 ? QObject::tr("\n\nNur in begründeten Ausnahmefällen. Begründung für den Turnierbericht:")
                    : QObject::tr("\n\nBegründung für den Turnierbericht:"));
}

std::string Leitungswechsel::name(int id) const
{
    const Funktionaer *f = id ? findeFunktionaer(m_v, id) : nullptr;
    return f ? f->name : std::string("–");
}

std::string Leitungswechsel::vermerk(const QString &begruendung) const
{
    const Rollen &alt = m_t.rollen;
    const auto erster = [](const std::vector<int> &ids) { return ids.empty() ? 0 : ids.front(); };
    std::string text;
    if (alt.turnierleiterId != m_neu.turnierleiterId)
        text += verbandDesTurniers(m_t) == Verband::TAF
                    ? satz("Supervisor gewechselt: %1 → %2. ", name(alt.turnierleiterId), name(m_neu.turnierleiterId))
                    : satz("Turnierleiter gewechselt: %1 → %2. ", name(alt.turnierleiterId), name(m_neu.turnierleiterId));
    if (alt.beisitzerIds != m_neu.beisitzerIds)
        text += satz("Beisitzer gewechselt: %1 → %2. ", name(erster(alt.beisitzerIds)), name(erster(m_neu.beisitzerIds)));
    if (alt.chairmanId != m_neu.chairmanId)
        text += satz("Chairperson gewechselt: %1 → %2. ", name(alt.chairmanId), name(m_neu.chairmanId));
    for (const std::string &x : m_doppelt)
        text += x + " ";
    return text + (m_d22 ? satz("Begründung: %1 (TSO D 2.2)", begruendung.toStdString()) : satz("Begründung: %1", begruendung.toStdString()));
}

} // namespace tz
