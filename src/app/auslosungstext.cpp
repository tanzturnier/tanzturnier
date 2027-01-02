#include "auslosungstext.h"

#include "anzeigenamen.h"
#include "namenstext.h"

#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/formation.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <map>

namespace tz {

QString nummernText(const std::vector<int> &nummern, const QString &trenner)
{
    QStringList l;
    for (int n : nummern)
        l << QString::number(n);
    return l.join(trenner);
}

int gruppenzahl(const Auslosung &a)
{
    std::size_t n = 0;
    for (const auto &tanz : a)
        n = std::max(n, tanz.size());
    return static_cast<int>(n);
}

QString Auslosungstext::gross(const QString &html) const
{
    return QStringLiteral("<div style='font-size:%1'>%2</div>").arg(m_stil.gross, html);
}

QStringList Auslosungstext::begegnungen(const Runde &r)
{
    QStringList l;
    if (r.auslosung.gruppen.empty())
        return l;
    int i = 0;
    for (const std::vector<int> &p : r.auslosung.gruppen.front()) {
        ++i;
        l << (p.size() == 2 ? tr("Battle %1: %2 gegen %3").arg(i).arg(p[0]).arg(p[1])
                            : tr("Battle %1: %2 (Freilos)").arg(i).arg(p.empty() ? 0 : p[0]));
    }
    return l;
}

QString Auslosungstext::partner(const Turnier &anderes, const Runde &r) const
{
    const auto zelle = [](const QString &x) { return QStringLiteral("<td style='padding:3px 20px 3px 0; vertical-align:top'>%1</td>").arg(x.toHtmlEscaped()); };
    const auto &taenze = effektiveTaenze(m_t, r);
    QString zeilen = QStringLiteral("<tr>") + zelle(tr("Tanz")) + zelle(istPlatzierungsrunde(r) ? tr("Durchgang") : tr("Gruppe"))
                     + zelle(tr("Nr. %1 + Nr. %2").arg(anzeigeWettbewerbsart(m_t.wettbewerbsart), anzeigeWettbewerbsart(anderes.wettbewerbsart)))
                     + QStringLiteral("</tr>");
    for (std::size_t d = 0; d < r.partner.size(); ++d) {
        std::map<int, QStringList> gruppen;
        for (const Partnerzuteilung &p : r.partner[d])
            gruppen[p.gruppe] << QStringLiteral("%1 + %2%3").arg(p.startnummer).arg(p.partner).arg(p.gewertet ? QString() : QStringLiteral("*"));
        bool erste = true;
        for (const auto &[g, paare] : gruppen) {
            zeilen += QStringLiteral("<tr>") + zelle(erste && d < taenze.size() ? anzeigeTanz(taenze[d]) : QString()) + zelle(QString::number(g))
                      + zelle(paare.join(QStringLiteral(",   "))) + QStringLiteral("</tr>");
            erste = false;
        }
    }
    QString html = QStringLiteral("<table cellspacing='0'>%1</table>").arg(zeilen);
    const bool weitere = std::any_of(r.partner.begin(), r.partner.end(), [](const auto &tanz) {
        return std::any_of(tanz.begin(), tanz.end(), [](const Partnerzuteilung &p) { return !p.gewertet; });
    });
    if (weitere)
        html += QStringLiteral("<p>%1</p>").arg(tr("* weiterer Durchgang, wird nicht gewertet").toHtmlEscaped());
    return html;
}

QString Auslosungstext::auslosung(const Runde &r) const
{
    if (r.begegnungen) // K.-o.: die Gruppen sind Paarungen, für alle Tänze dieselben
        return gross(begegnungen(r).join(QStringLiteral("<br>")));
    const Auslosung &los = r.auslosung.gruppen;
    const auto &taenze = effektiveTaenze(m_t, r);
    auto tanz = [&](std::size_t d) {
        return QStringLiteral("<b>%1</b>")
            .arg((d < taenze.size() ? anzeigeTanz(taenze[d]) : tr("Tanz %1").arg(d + 1)).toHtmlEscaped());
    };
    auto nummern = [](std::vector<int> g) {
        std::sort(g.begin(), g.end());
        return nummernText(g, QStringLiteral("&nbsp; "));
    };
    auto zelle = [](const QString &x) { return QStringLiteral("<td style='padding:3px 24px 3px 0'>%1</td>").arg(x); };
    auto grau = [this](const QString &x) {
        return QStringLiteral("<span style='color:%1'>%2</span>").arg(m_stil.gedaempft, x);
    };
    const int anzahl = gruppenzahl(los);
    const bool breit = anzahl <= 4;
    QString zeilen;
    if (breit) {
        zeilen = QStringLiteral("<tr>") + zelle(QString());
        for (int g = 0; g < anzahl; ++g)
            zeilen += zelle(grau(tr("Gruppe %1").arg(g + 1)));
        zeilen += QStringLiteral("</tr>");
    }
    for (std::size_t d = 0; d < los.size(); ++d) {
        if (breit)
            zeilen += QStringLiteral("<tr>") + zelle(tanz(d));
        for (std::size_t g = 0; g < los[d].size(); ++g)
            zeilen += breit ? zelle(nummern(los[d][g]))
                            : QStringLiteral("<tr>") + zelle(g == 0 ? tanz(d) : QString())
                                  + zelle(grau(tr("Gruppe %1").arg(g + 1))) + zelle(nummern(los[d][g]))
                                  + QStringLiteral("</tr>");
        if (breit)
            zeilen += QStringLiteral("</tr>");
    }
    return gross(QStringLiteral("<table cellspacing='0'>%1</table>").arg(zeilen));
}

QString Auslosungstext::vortraege(const Runde &r, const std::function<QString(int)> &richter) const
{
    const std::vector<int> folge = tz::startfolge(m_t, r);
    QString los = !hatAuslosung(r) ? QString()
          : folge.empty() ? QStringLiteral("<p style='color:%1'><b>%2</b></p>")
                                .arg(m_stil.fehler,
                                     tr("Die Startfolge passt nicht mehr zum Starterfeld – bitte neu auslosen oder festlegen.").toHtmlEscaped())
                          : startfolge(folge);
    QStringList gruppen;
    for (const Wrgruppe &g : r.wrGruppen) {
        QStringList wr;
        for (int id : g.wertungsrichterIds)
            wr << richter(id);
        const QString gebiete = QString::fromStdString(gebieteText(g));
        gruppen << tr("WR-Gruppe „%1“%2: %3")
                       .arg(QString::fromStdString(g.name), gebiete.isEmpty() ? QString() : QStringLiteral(" (") + gebiete + QLatin1Char(')'),
                            wr.isEmpty() ? tr("noch nicht gelost") : wr.join(QStringLiteral(", ")));
    }
    if (istAjsRunde(r) && !ajsMitSkating(r.ajs.regeln)) // AJS 24: alle werten alles
        for (std::size_t i = 0; i < r.ajs.gruppen.size() && i < r.ajs.regeln.gruppen.size(); ++i) {
            QStringList wr;
            for (int id : r.ajs.gruppen[i])
                wr << richter(id);
            gruppen << tr("Gruppe %1: %2").arg(QString::fromStdString(r.ajs.regeln.gruppen[i]), wr.join(QStringLiteral(", ")));
        }
    if (!gruppen.isEmpty())
        los += QStringLiteral("<p>%1</p>").arg(gruppen.join(QLatin1Char('\n')).toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")));
    return los;
}

QString Auslosungstext::startfolge(const std::vector<int> &folge) const
{
    const auto zelle = [](const QString &x, bool rechts) {
        return QStringLiteral("<td%1 style='padding:2px 16px 2px 0'>%2</td>").arg(rechts ? QStringLiteral(" align='right'") : QString(), x);
    };
    QString zeilen;
    for (std::size_t i = 0; i < folge.size(); ++i) {
        const Starter *s = starterMitNummer(m_v, m_t, folge[i]);
        zeilen += QStringLiteral("<tr>")
                  + zelle(QStringLiteral("<span style='color:%1'>%2.</span>").arg(m_stil.gedaempft).arg(i + 1), true)
                  + zelle(QStringLiteral("<b>%1</b>").arg(folge[i]), true) + zelle(s ? paarName(*s).toHtmlEscaped() : QString(), false)
                  + QStringLiteral("</tr>");
    }
    return gross(QStringLiteral("<table cellspacing='0'>%1</table>").arg(zeilen));
}

QString Auslosungstext::solofolgen(const Runde &r) const
{
    const auto &taenze = effektiveTaenze(m_t, r);
    QString zeilen, reihe;
    int spalte = 0;
    for (std::size_t d = 0; d < taenze.size(); ++d) {
        const std::vector<int> folge = solofolge(m_t, r, static_cast<int>(d));
        if (folge.empty())
            continue;
        reihe += QStringLiteral("<td valign='top' style='padding:6px 32px 0 0'><b>%1</b>%2</td>")
                     .arg(tr("%1 (solo)").arg(anzeigeTanz(taenze[d])).toHtmlEscaped(), startfolge(folge));
        if (++spalte % 2 == 0) {
            zeilen += QStringLiteral("<tr>%1</tr>").arg(reihe);
            reihe.clear();
        }
    }
    if (!reihe.isEmpty())
        zeilen += QStringLiteral("<tr>%1</tr>").arg(reihe);
    return QStringLiteral("<table cellspacing='0'>%1</table>").arg(zeilen);
}

} // namespace tz
