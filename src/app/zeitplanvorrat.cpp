#include "zeitplanvorrat.h"

#include "anzeigenamen.h"
#include "sprache.h"

#include <QStringList>

#include <initializer_list>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }

// „Sa 19.12., 10:00“, soweit eingetragen.
QString wann(const Turnier &t)
{
    QStringList l;
    if (const QDate d = QDate::fromString(qs(t.datum), Qt::ISODate); d.isValid())
        l << anzeigeLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM.")));
    if (!t.uhrzeit.empty())
        l << qs(t.uhrzeit);
    return l.join(QStringLiteral(", "));
}
} // namespace

Zeitplanvorrat::Zeitplanvorrat(const Zeitplantexte &texte) : m_t(texte)
{
    const auto &turniere = texte.veranstaltung().turniere;
    for (size_t n = 0; n < turniere.size(); ++n)
        nimmAuf(turniere[n], static_cast<int>(n));
    m_eintraege << freieBloecke();
}

void Zeitplanvorrat::nimmAuf(const Turnier &t, int index)
{
    const auto runden = planrunden(m_t.veranstaltung(), t);
    const auto fehlt = positionenDesTurniers(m_t.veranstaltung(), t.id);
    if (fehlt.empty() && !runden.empty())
        return;
    QString text = m_t.namen().turnier(t, index);
    if (runden.empty()) {
        if (t.ablauf.zustand != Ablaufzustand::Ausgefallen && t.ablauf.zustand != Ablaufzustand::Abgeschlossen) {
            text += tr(" – noch keine Runden berechenbar");
            m_eintraege << Vorratseintrag{text, {},
                                          tr("Zu wenige Paare nach dem Check-in, Teil eines kombinierten Turniers oder keine Rundentabelle im "
                                             "Regelwerk. Hier hilft ein eigener Block."), text.contains(QStringLiteral(" – noch keine"))};
        }
        return;
    }
    const bool ganz = fehlt.size() == runden.size() + 1;
    ++m_offen;
    m_ganze += ganz;
    if (const QString w = wann(t); !w.isEmpty())
        text += QStringLiteral(" (%1)").arg(w);
    Vorratseintrag oben;
    oben.text = ganz ? text : text + tr(" – teilweise");
    oben.nutzlast = ganz ? "t:" + QByteArray::number(t.id) : QByteArray();
    oben.offen = !ganz;
    for (const Zeitplanposition &p : fehlt)
        oben.kinder << runde(t, p, runden);
    m_eintraege << oben;
}

Vorratseintrag Zeitplanvorrat::runde(const Turnier &t, const Zeitplanposition &p, const std::vector<Planrunde> &runden) const
{
    const QByteArray nutzlast = "r:" + QByteArray::number(t.id) + ":" + QByteArray::fromStdString(p.runde);
    const auto r = std::find_if(runden.begin(), runden.end(), [&](const Planrunde &x) { return x.kennung == p.runde; });
    if (p.art != Positionsart::Runde || r == runden.end())
        return {tr("Siegerehrung"), nutzlast};
    const QString name = anzeigePlanrunde(m_t.veranstaltung(), t.id, p.runde, r->generalLook);
    return {r->vorlaeufig ? name : (r->erwartet ? tr("%1, etwa %2 Paare") : tr("%1, %2 Paare")).arg(name).arg(r->paare), nutzlast};
}

// Gespeichert wird der deutsche Titel: Pausen und die englischen Anzeigen
// (kern/programm.cpp, blockTitel) erkennen ihn wieder.
Vorratseintrag Zeitplanvorrat::freieBloecke()
{
    Vorratseintrag oben;
    oben.text = tr("Freie Blöcke");
    oben.offen = true;
    for (const auto &[titel, minuten] : std::initializer_list<std::pair<const char *, int>>{
             {QT_TR_NOOP("Pause"), 15}, {QT_TR_NOOP("Ehrung"), 10}, {QT_TR_NOOP("Eintanzen"), 30}, {QT_TR_NOOP("Show"), 15},
             {QT_TR_NOOP("Eigener Block"), 15}})
        oben.kinder << Vorratseintrag{tr("%1, %2 Minuten").arg(tr(titel)).arg(minuten),
                                      "b:" + QByteArray::number(minuten) + ":" + QByteArray(titel)};
    return oben;
}

QString Zeitplanvorrat::reiter() const
{
    return m_offen > 0 ? tr("Noch nicht eingeplant (%1)").arg(m_offen) : tr("Vorrat");
}

} // namespace tz
