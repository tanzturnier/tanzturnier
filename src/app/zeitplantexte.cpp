#include "zeitplantexte.h"

#include "anzeigenamen.h"
#include "kern/stammdaten.h"

#include <QDateTime>

#include <set>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

QList<QDate> plantage(const Veranstaltung &v)
{
    const auto datum = [](const std::string &iso) { return QDate::fromString(QString::fromStdString(iso), Qt::ISODate); };
    std::set<QDate> tage;
    const QDate von = datum(v.datumVon), bis = datum(v.datumBis);
    if (von.isValid())
        for (QDate d = von; d <= (bis.isValid() ? std::min(bis, von.addDays(30)) : von) || d == von; d = d.addDays(1))
            tage.insert(d);
    for (const Turnier &t : v.turniere)
        if (const QDate d = datum(t.datum); d.isValid())
            tage.insert(d);
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (const QDate d = datum(t.tag); d.isValid() && !t.positionen.empty())
            tage.insert(d);
    return {tage.begin(), tage.end()};
}

QString planuhr(const std::string &iso) { return iso.size() >= 16 ? qs(iso.substr(11, 5)) : QString(); }

int sekundenAmTag(const std::string &iso, const QDate &tag)
{
    const QDateTime z = QDateTime::fromString(qs(iso), Qt::ISODate);
    return static_cast<int>(tag.daysTo(z.date())) * 86400 + z.time().msecsSinceStartOfDay() / 1000;
}

QString minutenText(int sekunden) { return QString::number((sekunden + 59) / 60); }

Zeitplantexte::Zeitplantexte(const Veranstaltung &v, const Zeitplanrechnung &rechnung, const Zeitplanprognose *prognose, QString tag, Plannamen namen)
    : m_v(v), m_rechnung(rechnung), m_prognose(prognose), m_tag(std::move(tag)), m_namen(std::move(namen))
{
}

QList<int> Zeitplantexte::flaechen() const
{
    QList<int> l;
    for (const Flaeche &f : m_v.flaechen)
        l << f.id;
    // „Ohne Fläche“ nur, wenn es keine gibt oder schon etwas dort steht.
    const bool ohne = std::any_of(m_v.zeitplan.tage.begin(), m_v.zeitplan.tage.end(), [&](const Zeitplantag &t) {
        return t.flaecheId == 0 && qs(t.tag) == m_tag && !t.positionen.empty();
    });
    if (l.isEmpty() || ohne)
        l << 0;
    return l;
}

const Zeitplantag *Zeitplantexte::plan(int flaecheId) const
{
    const Zeitplantag *plan = nullptr;
    for (const Zeitplantag &t : m_v.zeitplan.tage)
        if (qs(t.tag) == m_tag && t.flaecheId == flaecheId)
            plan = &t;
    return plan;
}

std::pair<std::string, std::string> Zeitplantexte::zeiten(int id) const
{
    if (const Prognosezeit *l = lauf(id))
        return {l->start, l->ende};
    const Planzeit *z = m_rechnung.zeit(id);
    return z ? std::pair{z->start, z->ende} : std::pair<std::string, std::string>{};
}

QString Zeitplantexte::flaechenName(int id) const
{
    const Flaeche *f = findeFlaeche(m_v, id);
    return f ? tr("Fläche %1").arg(qs(f->kuerzel)) : tr("Ohne Fläche");
}

QString Zeitplantexte::turnierName(int id) const
{
    const auto &ts = m_v.turniere;
    for (size_t i = 0; i < ts.size(); ++i)
        if (ts[i].id == id)
            return m_namen.turnier(ts[i], static_cast<int>(i));
    return tr("Turnier %1").arg(id);
}

QString Zeitplantexte::positionsName(const Zeitplanposition &p, const Planzeit *z) const
{
    if (p.art == Positionsart::FreierBlock)
        return {};
    if (p.art == Positionsart::Siegerehrung)
        return tr("Siegerehrung");
    QString n = anzeigePlanrunde(m_v, p.turnierId, p.runde, z && z->generalLook);
    if (p.art == Positionsart::Tanz)
        n += QStringLiteral(" – ") + (z && !z->taenze.empty() ? anzeigeTanz(z->taenze.front()) : tr("Tanz %1").arg(p.tanz + 1));
    return n;
}

QString Zeitplantexte::nennung(int id) const
{
    const Zeitplanposition *p = findePosition(m_v.zeitplan, id);
    if (!p)
        return {};
    return p->art == Positionsart::FreierBlock ? anzeigeBlocktitel(p->titel)
                                               : turnierName(p->turnierId) + QStringLiteral(", ") + positionsName(*p, m_rechnung.zeit(id));
}

// Mit Artikel: „die Endrunde“, „das Halbfinale“.
QString Zeitplantexte::rundeMitArtikel(int turnierId, const std::string &runde, bool dativ) const
{
    if (runde.empty())
        return dativ ? tr("der Siegerehrung") : tr("die Siegerehrung");
    const Turnier *t = findeTurnierMitId(m_v, turnierId);
    return t ? anzeigePlanrundeMitArtikel(m_v, *t, runde, dativ) : anzeigeRundeMitArtikel(planrundenName(runde), dativ);
}

QString Zeitplantexte::verstossText(const Planverstoss &x) const
{
    if (x.art == Planverstoss::Art::Pause)
        return tr("%1: Vor %2 liegen nur %3 von %4 Minuten Pflichtpause.")
            .arg(turnierName(x.turnierId), rundeMitArtikel(x.turnierId, x.runde, true)).arg(x.istMinuten).arg(x.sollMinuten);
    const Zeitplanposition *vor = findePosition(m_v.zeitplan, x.vorherigeId);
    QString runde = rundeMitArtikel(x.turnierId, x.runde, false);
    runde[0] = runde[0].toUpper();
    return tr("%1: %2 beginnt, bevor %3 zu Ende ist.")
        .arg(turnierName(x.turnierId), runde, vor ? rundeMitArtikel(x.turnierId, vor->runde, false) : tr("die Runde davor"));
}

const Flaechenverspaetung *Zeitplantexte::verspaetung(int flaecheId) const
{
    if (m_prognose)
        for (const Flaechenverspaetung &f : m_prognose->flaechen)
            if (f.flaecheId == flaecheId && f.bekannt)
                return &f;
    return nullptr;
}

QString Zeitplantexte::verspaetungText(int flaecheId) const
{
    const Flaechenverspaetung *f = verspaetung(flaecheId);
    if (!f)
        return {};
    return f->minuten == 0  ? tr("im Plan")
           : f->minuten < 0 ? tr("%1 min vor dem Plan").arg(-f->minuten)
                            : tr("%1 min hinter dem Plan").arg(f->minuten);
}

bool Zeitplantexte::istVerspaetet(int flaecheId) const
{
    const Flaechenverspaetung *f = verspaetung(flaecheId);
    return f && f->minuten >= 5; // Schwelle wie in der Übersicht
}

} // namespace tz
