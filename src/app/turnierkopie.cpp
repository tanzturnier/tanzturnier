#include "turnierkopie.h"

#include "anzeigenamen.h"
#include "turniertitel.h"

#include "kern/ablauf.h"
#include "kern/begriffe.h"
#include "kern/engine.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

QString rollenname(const Turnier &t, Planrolle r)
{
    switch (r) {
    case Planrolle::Turnierleiter: return kernText(leiterbezeichnung(t));
    case Planrolle::Beisitzer: return Turnierkopie::tr("Beisitzer");
    case Planrolle::Chairperson: return Turnierkopie::tr("Chairperson");
    case Planrolle::Protokoll: return Turnierkopie::tr("Protokoll");
    case Planrolle::Musik: return Turnierkopie::tr("Musik/DJ");
    case Planrolle::Wertungsrichter: break;
    }
    return {};
}

Turnierkopie::Turnierkopie(const Veranstaltung &v, int quelle, bool leitung) : m_v(v), m_quelle(quelle), m_leitung(leitung)
{
    sammleRollen();
    sammleZiele();
}

void Turnierkopie::sammleRollen()
{
    const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_quelle)];
    for (const Planrolle r : kLeitungsrollen) {
        QStringList personen;
        for (int id : eingeteilte(t, r))
            if (const Funktionaer *f = findeFunktionaer(m_v, id))
                personen << QString::fromStdString(f->name);
        if (!personen.isEmpty())
            m_rollen.push_back({r, rollenname(t, r), personen});
    }
}

void Turnierkopie::sammleZiele()
{
    for (int i = 0; i < static_cast<int>(m_v.turniere.size()); ++i) {
        if (i == m_quelle)
            continue;
        const Turnier &x = m_v.turniere[static_cast<std::size_t>(i)];
        Ziel z{x.id, anzeigeTitel(x, i), {}, turnierHatBegonnen(x)};
        if (z.begonnen) {
            z.text = tr("%1 – hat begonnen").arg(z.text);
            z.hinweis = m_leitung ? tr("Das Turnier hat begonnen: Turnierleiter und Beisitzer wechseln während des Turniers nicht (TSO D 2.2). Einen begründeten Ausnahmefall im Turnier selbst eintragen.")
                                  : tr("Das Turnier hat begonnen: Das Wertungsgericht wird nicht mehr als Ganzes getauscht. Ausfall oder Ersatz: Turnierfenster, Reiter der laufenden Runde, „Wertungsrichter: Ausfall / Tausch …“.");
        } else {
            m_rolleFehlt = m_rolleFehlt
                           || std::any_of(m_rollen.begin(), m_rollen.end(), [&x](const Rolle &r) { return !rolleVorgesehen(x, r.rolle); });
        }
        m_ziele.push_back(std::move(z));
    }
}

QString Turnierkopie::titel() const { return m_leitung ? tr("Turnierleitung kopieren") : tr("Zuteilung kopieren"); }

QString Turnierkopie::kopf() const
{
    const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_quelle)];
    const QString titel = anzeigeTitel(t, m_quelle);
    return m_leitung ? tr("Diese Aufgaben von „%1“ in andere Turniere übernehmen:").arg(titel)
                     : tr("Die %1 Wertungsrichter von „%2“ in diese Turniere übernehmen:").arg(t.wertungsrichterIds.size()).arg(titel);
}

std::vector<Planrolle> Turnierkopie::besetzt() const
{
    std::vector<Planrolle> r;
    for (const Rolle &x : m_rollen)
        r.push_back(x.rolle);
    return r;
}

QString Turnierkopie::mitLeitung() const
{
    QStringList namen;
    for (const Rolle &x : m_rollen)
        namen << x.name;
    return tr("Turnierleitung mitkopieren (%1)").arg(namen.join(QStringLiteral(", ")));
}

Kopierergebnis kopiereInTurniere(Veranstaltung &v, int vonId, const std::vector<int> &nachIds, const std::vector<Planrolle> &rollen,
                                 bool nurLeitung)
{
    const auto &turniere = v.turniere;
    const auto stelle = [&turniere](int id) {
        const auto x = std::find_if(turniere.begin(), turniere.end(), [id](const Turnier &y) { return y.id == id; });
        return x == turniere.end() ? -1 : static_cast<int>(x - turniere.begin());
    };
    const int quelle = stelle(vonId);
    std::vector<int> nach;
    for (int id : nachIds)
        nach.push_back(stelle(id));
    if (quelle < 0 || nach.empty())
        return {};
    Kopierergebnis e{true, {}};
    for (int i : nach)
        if (i >= 0)
            e.vorher.emplace_back(i, turniere[static_cast<std::size_t>(i)].rollen);
    if (!nurLeitung)
        kopiereWertungsrichter(v, quelle, nach);
    kopiereTurnierleitung(v, quelle, nach, rollen);
    return e;
}

std::vector<Neueintrag> neuInDerLeitung(const Veranstaltung &v, const Rollenstand &vorher)
{
    std::vector<Neueintrag> neu;
    for (const auto &[index, rollen] : vorher) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(index)];
        Turnier alt = t;
        alt.rollen = rollen;
        for (const Planrolle r : {Planrolle::Turnierleiter, Planrolle::Beisitzer, Planrolle::Chairperson}) {
            const std::vector<int> schon = eingeteilte(alt, r);
            for (int id : eingeteilte(t, r))
                if (const Funktionaer *f = std::find(schon.begin(), schon.end(), id) == schon.end() ? findeFunktionaer(v, id) : nullptr)
                    neu.push_back({index, r, f});
        }
    }
    return neu;
}

std::vector<int> mitBisherigerFolge(const std::vector<int> &bisher, const std::vector<int> &gewaehlt)
{
    const auto enthaelt = [](const std::vector<int> &l, int id) { return std::find(l.begin(), l.end(), id) != l.end(); };
    std::vector<int> neu;
    for (int id : bisher)
        if (enthaelt(gewaehlt, id))
            neu.push_back(id);
    for (int id : gewaehlt)
        if (!enthaelt(neu, id))
            neu.push_back(id);
    return neu;
}

} // namespace tz
