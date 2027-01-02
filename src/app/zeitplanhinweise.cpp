#include "zeitplanhinweise.h"

#include "anzeigenamen.h"
#include "kern/stammdaten.h"
#include "sprache.h"

#include <QStringList>

#include <map>
#include <set>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

Zeitplanhinweise::Zeitplanhinweise(const Zeitplantexte &texte, const std::vector<Regelergebnis> &pruefung) : m_t(texte)
{
    nimmRegeln(pruefung);
    nimmUeberschneidungen();
    nimmAbweichungen();
    nimmAufteilungen();
    nimmTurnierdaten();
    ordne();
}

void Zeitplanhinweise::nimmRegeln(const std::vector<Regelergebnis> &pruefung)
{
    for (const Regelergebnis &r : pruefung)
        for (const Planbefund &b : r.befunde)
            if (r.regel != Planregel::Gleichzeitig) // eigene Einträge mit Namen
                m_liste.append({QStringLiteral("%1: %2").arg(m_t.nennung(b.positionId), kernText(b.text)), b.positionId, {}, {},
                                b.verstoss ? Planhinweis::Hart : Planhinweis::Weich});
}

// Je Turnierpaar ein Eintrag, gekennzeichnet werden alle betroffenen Blöcke.
void Zeitplanhinweise::nimmUeberschneidungen()
{
    const Veranstaltung &v = m_t.veranstaltung();
    std::map<std::pair<int, int>, std::pair<qsizetype, int>> paare; // → Zeile, weitere Stellen
    for (const Planueberschneidung &u : pruefeUeberschneidungen(v)) {
        const Zeitplanposition *pa = findePosition(v.zeitplan, u.positionA), *pb = findePosition(v.zeitplan, u.positionB);
        const auto [neu, erster] = paare.try_emplace(std::minmax({pa->turnierId, pb->turnierId}), m_liste.size(), 0);
        if (!erster)
            ++neu->second.second;
        m_liste.append({erster ? ueberschneidung(u) : QString(), u.positionA, {}, {}, Planhinweis::Weich});
        m_liste.append({{}, u.positionB, {}, {}, Planhinweis::Weich}); // nur Kennzeichen am zweiten Block
    }
    for (const auto &[turniere, stelle] : paare)
        if (stelle.second > 0)
            m_liste[stelle.first].text += stelle.second == 1 ? tr(" (und an einer weiteren Stelle)")
                                                             : tr(" (und an %1 weiteren Stellen)").arg(stelle.second);
}

QString Zeitplanhinweise::ueberschneidung(const Planueberschneidung &u) const
{
    const Veranstaltung &v = m_t.veranstaltung();
    QStringList wer;
    for (int id : u.wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            wer << tr("WR %1").arg(w->name.empty() ? qs(w->kennung) : qs(w->name));
    for (int id : u.starterIds)
        if (const Starter *s = findeStarter(v, id))
            wer << m_t.namen().paar(*s);
    return tr("%1 und %2 laufen gleichzeitig, beide brauchen: %3")
        .arg(m_t.nennung(u.positionA), m_t.nennung(u.positionB),
             wer.size() > 3 ? wer.mid(0, 3).join(QStringLiteral(", ")) + tr(" und %1 weitere").arg(wer.size() - 3)
                            : wer.join(QStringLiteral(", ")));
}

void Zeitplanhinweise::nimmAbweichungen()
{
    const Veranstaltung &v = m_t.veranstaltung();
    for (const Planabweichung &a : pruefeZeitplan(v)) {
        const QString runde = a.runde.empty() ? tr("Siegerehrung")
                                              : anzeigePlanrunde(v, a.turnierId, a.runde) + (a.tanz >= 0 ? tr(", Tanz %1").arg(a.tanz + 1) : QString());
        const bool fehlt = a.art == Planabweichung::Art::Fehlt;
        m_liste.append({(fehlt ? tr("%1: Die Meldungen ergeben jetzt auch „%2“, im Plan fehlt sie.")
                               : tr("%1: „%2“ entfällt nach den heutigen Meldungen."))
                            .arg(m_t.turnierName(a.turnierId), runde),
                        fehlt ? a.nachPositionId : a.positionId, fehlt ? tr("In den Plan einfügen") : tr("Aus dem Plan nehmen"),
                        [a](Veranstaltung &x) { return uebernimmAbweichung(x, a); }, Planhinweis::Vorschlag});
    }
}

void Zeitplanhinweise::nimmAufteilungen()
{
    for (const Planzeit &z : m_t.rechnung().zeiten)
        if (z.aufteilungVorgeschlagen)
            m_liste.append({tr("%1: %2 Gruppen, je Tanz in eigene Blöcke aufteilen?").arg(m_t.nennung(z.positionId)).arg(z.gruppen),
                            z.positionId, tr("Je Tanz aufteilen"),
                            [id = z.positionId](Veranstaltung &x) { return teileJeTanz(x, id); }, Planhinweis::Vorschlag});
}

// Turnier steht im Plan auf anderem Tag oder anderer Fläche als in den Turnierdaten.
void Zeitplanhinweise::nimmTurnierdaten()
{
    const Veranstaltung &v = m_t.veranstaltung();
    std::set<int> genannt;
    for (const Zeitplantag &t : v.zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen) {
            const Turnier *x = p.art == Positionsart::FreierBlock ? nullptr : findeTurnierMitId(v, p.turnierId);
            if (!x || !genannt.insert(p.turnierId).second)
                continue; // nur die erste Position zählt, das ist der Turnierbeginn
            if (const QString anders = andereAngaben(*x, t); !anders.isEmpty())
                m_liste.append({tr("%1: In den Turnierdaten steht noch %2. Danach richten sich Saalmonitor und Tablet.")
                                    .arg(m_t.turnierName(p.turnierId), anders),
                                p.id, {}, {}, Planhinweis::Vorschlag});
        }
}

QString Zeitplanhinweise::andereAngaben(const Turnier &t, const Zeitplantag &plan) const
{
    QStringList l;
    if (t.flaecheId != 0 && t.flaecheId != plan.flaecheId)
        l << m_t.flaechenName(t.flaecheId);
    if (!t.datum.empty() && t.datum != plan.tag)
        l << anzeigeLocale().toString(QDate::fromString(qs(t.datum), Qt::ISODate), datumsmuster(QStringLiteral("dddd, dd.MM.")));
    return l.join(QStringLiteral(", "));
}

// Kennzeichen hinten, damit die Zeilen der Liste zu den Einträgen passen.
void Zeitplanhinweise::ordne()
{
    const auto ende = std::stable_partition(m_liste.begin(), m_liste.end(), [](const Planhinweis &h) { return !h.text.isEmpty(); });
    m_zeilen = static_cast<int>(ende - m_liste.begin());
}

int Zeitplanhinweise::ernst() const
{
    int ernst = Planhinweis::Vorschlag;
    for (int i = 0; i < m_zeilen; ++i)
        ernst = std::max(ernst, m_liste[i].art);
    return ernst;
}

QString Zeitplanhinweise::zeile(const Planhinweis &h)
{
    return (h.art == Planhinweis::Hart    ? tr("Verstoß: ")
            : h.art == Planhinweis::Weich ? tr("Achtung: ")
            : h.vorschlag                 ? tr("Vorschlag: ")
                                          : tr("Hinweis: ")) + h.text;
}

} // namespace tz
