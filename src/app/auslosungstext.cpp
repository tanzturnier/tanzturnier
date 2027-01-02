#include "auslosungstext.h"

#include "anzeigenamen.h"
#include "namenstext.h"

#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/formation.h"
#include "kern/partnerlosung.h"
#include "kern/regelfassung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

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
          : folge.empty() ? fehler(tr("Die Startfolge passt nicht mehr zum Starterfeld – bitte neu auslosen oder festlegen."))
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

QString Auslosungstext::fehler(const QString &text) const
{
    return QStringLiteral("<p style='color:%1'><b>%2</b></p>").arg(m_stil.fehler, text.toHtmlEscaped());
}

QString Auslosungstext::runde(int gruppen, const std::function<QString(int)> &richter) const
{
    const int ri = m_t.ablauf.runde;
    const Runde &r = m_t.runden[static_cast<std::size_t>(ri)];
    QString los;
    if (r.einzelvortrag) {
        los = vortraege(r, richter);
    } else if (!istAuswahlrunde(r)) {
        los = finale(r);
    } else if (!hatAuslosung(r)) {
        // Dass die Auslosung fehlt, steht neben „Weiter“.
        if (const std::string h = heathinweis(m_v, m_t, ri, gruppen); !h.empty())
            los = QStringLiteral("<p>%1</p>").arg(kernText(h).toHtmlEscaped());
    } else {
        if (!auslosungPasst(m_t, r))
            los = fehler(tr("Passt nicht mehr zum Starterfeld – bitte neu auslosen oder unter „Sonderfall …“ eingeben."));
        los += auslosung(r);
    }
    return mitPartnerlosung(m_t, regelnDesTurniers(m_v, m_t)) ? mitPartnern(los, r) : los;
}

QString Auslosungstext::finale(const Runde &r) const
{
    const bool ajs = istAjsRunde(r), duell = istDuellfinale(r), solo = hatSolotaenze(m_t, r);
    const auto auftritte = auftritteDerRunde(m_t, r);
    const bool beides = std::any_of(auftritte.begin(), auftritte.end(), [](const auto &x) { return x.second; }) && !ajs;
    QStringList zeilen;
    for (const auto &[tanz, allein] : auftritte)
        zeilen << QStringLiteral("%1. ").arg(zeilen.size() + 1)
                      + (allein ? tr("%1 (solo)") : beides ? tr("%1 (Gruppe)") : QStringLiteral("%1")).arg(anzeigeTanz(tanz)).toHtmlEscaped();
    QString los = gross(zeilen.join(QStringLiteral("<br>")));
    if (duell)
        los += QStringLiteral("<p>%1</p>").arg(tr("Duell-Finale: Je Tanz tanzen dreimal zwei Paare, jedes Paar trifft einmal auf jedes andere.").toHtmlEscaped());
    else
        los += solotaenzeVorbelegt(r);
    if (!(solo || duell) || !hatAuslosung(r))
        return los;
    if (duell)
        return los + (duelleGelost(m_t, r) ? QString() : fehler(tr("Passt nicht mehr zum Starterfeld – bitte neu auslosen oder unter „Sonderfall …“ eingeben.")))
               + auslosung(r);
    return los + (solofolgenGelost(m_t, r) ? solofolgen(r)
                                           : fehler(tr("Die Startfolge passt nicht mehr zum Starterfeld – bitte neu auslosen oder festlegen.")));
}

QString Auslosungstext::solotaenzeVorbelegt(const Runde &r) const
{
    const Regelwerk &regeln = regelnDesTurniers(m_v, m_t);
    const bool ajs = istAjsRunde(r), solo = hatSolotaenze(m_t, r);
    const auto folgen = solofolgenDerOrte(m_t, regeln);
    const int hier = ajs ? solofolgeFuerOrt(folgen, m_v.turnierstaette.ort) : -1;
    if (hier >= 0 && folgen[static_cast<std::size_t>(hier)].duell)
        return fehler(tr("Der Grand Slam in %1 endet mit einem Duell-Finale: bitte unter „Solotänze …“ wählen.").arg(QString::fromStdString(m_v.turnierstaette.ort)));
    // Für diese Turnierformen liegt keine Liste der Solotänze vor (Handbook 4.2: Grand Slam eigene Liste).
    if (solo && ajs && (m_t.turnierform.find("Grand Slam") != std::string::npos || m_t.turnierform.find("Grand Prix") != std::string::npos))
        return QStringLiteral("<p>%1</p>").arg((folgen.empty()
                                                    ? tr("Vorbelegt sind die Solotänze der World Open und der Meisterschaften. "
                                                         "Bitte mit den Vorgaben dieses Turniers vergleichen, zu ändern unter „Solotänze …“.")
                                                    : tr("Vorbelegt sind die Solotänze der World Open und der Meisterschaften. Grand Slams haben je Ort "
                                                         "eine eigene Tanzfolge: unter „Solotänze …“ den Ort wählen.")).toHtmlEscaped());
    if (const int jahr = solo ? solotaenzeAusJahr(regeln, m_t.datum.empty() ? m_v.datumVon : m_t.datum) : 0)
        return QStringLiteral("<p>%1</p>").arg(tr("Vorbelegt sind die Solotänze des Jahres %1. Die WDSF legt sie jedes Jahr neu fest: "
                                                  "bitte vergleichen, zu ändern unter „Solotänze …“.").arg(jahr).toHtmlEscaped());
    return {};
}

QString Auslosungstext::mitPartnern(const QString &los, const Runde &r) const
{
    const Regelwerk &regeln = regelnDesTurniers(m_v, m_t);
    const int ti = m_v.turniere.empty() ? -1 : static_cast<int>(&m_t - m_v.turniere.data()), ri = m_t.ablauf.runde;
    if (const std::string h = partnerlosungHindernis(m_v, ti, ri, regeln); !h.empty())
        return QStringLiteral("<p>%1</p>").arg(kernText(h).toHtmlEscaped()) + los;
    if (r.partner.empty())
        return QStringLiteral("<p>%1</p>").arg(tr("Die Partner sind noch nicht gelost.").toHtmlEscaped()) + los;
    // Die Paarungen stehen hier: für Ansage, Kontrolle und Rückfragen am Pult.
    const QString tabelle = partner(m_v.turniere[static_cast<std::size_t>(partnerturnier(m_v, ti, regeln))], r);
    if (!partnerlosungPasst(m_v, ti, ri, regeln))
        return fehler(tr("Die Partner passen nicht mehr zu den Antretenden, bitte neu losen.")) + tabelle;
    return istAuswahlrunde(r) ? tabelle : tabelle + los; // die Gruppen stehen mit den Partnern darin
}

} // namespace tz
