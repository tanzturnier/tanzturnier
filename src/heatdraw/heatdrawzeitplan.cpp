// Der veröffentlichte Zeitplan als HeatDraw-Dokument. Grundlage ist das öffentliche Programm (kern/programm.h), wie
// bei Displays, Webseiten und Online-Tool: keine Blöcke, die noch nicht veröffentlicht oder entfallen sind.
#include "heatdrawabbildung.h"

#include "kern/kombiniert.h"
#include "kern/programm.h"
#include "kern/stammdaten.h"

#include <QDate>

#include <algorithm>

namespace tz {

namespace {

using Stand = Prognosezeit::Stand;

QString q(const std::string &s) { return QString::fromStdString(s); }

// Nur die Titel aus dem Vorrat freier Blöcke lassen sich einordnen; alles andere trägt allein sein Text.
const char *blockart(const std::string &titel)
{
    for (const auto &[name, art] : {std::pair{"Pause", "break"}, std::pair{"Umziehpause", "break"}, std::pair{"Ehrung", "award_ceremony"},
                                    std::pair{"Siegerehrung", "award_ceremony"}, std::pair{"Stellprobe", "rehearsal"}, std::pair{"Check-in", "check_in"}})
        if (titel == name)
            return art;
    return "other";
}

} // namespace

HeatdrawAbbildung::Rundenbezug HeatdrawAbbildung::bezug(const Turnier &getanzt, const Turnier &eigenes, const std::string &kennung) const
{
    const std::vector<Planrunde> plan = planrunden(m_v, getanzt);
    const bool zweiFinale = std::any_of(plan.begin(), plan.end(), [](const Planrunde &p) { return p.kennung == "kleines-finale"; });
    Rundenbezug b;
    int nummer = 0;
    for (const Planrunde &p : plan) {
        QString code;
        if (p.rundenIndex >= 0)
            code = m_codes.at(getanzt.id).at(p.rundenIndex);
        else if (p.kennung == "hoffnungsrunde")
            code = QStringLiteral("R");
        else if (p.kennung == "endrunde")
            code = zweiFinale ? QStringLiteral("FA") : QStringLiteral("F");
        else if (p.kennung == "kleines-finale")
            code = QStringLiteral("FB");
        else if (p.kennung == "vorrunde" || p.kennung.starts_with("zwischenrunde-"))
            code = QString::number(nummer + 1);
        else
            code = heatdrawSchluessel(q(p.kennung)).remove(u'_').toUpper().left(8);
        bool zahl = false;
        code.toInt(&zahl);
        nummer += zahl;
        if (p.kennung != kennung)
            continue;
        b.code = code;
        b.taenze = heatdrawTaenze(p.taenze);
        b.index = p.rundenIndex;
        if (p.rundenIndex >= 0) {
            b.taenze = heatdrawTaenze(effektiveTaenze(getanzt, getanzt.runden[static_cast<std::size_t>(p.rundenIndex)]));
            b.runde = QStringLiteral("r%1").arg(p.rundenIndex + 1);
            b.eigene = m_runden.contains(heatdrawTurnierId(eigenes.id) + u'/' + b.runde);
        }
    }
    return b;
}

// Zeiten und Stand, wie sie für jeden Eintrag gelten; leer ohne geplanten Beginn.
QJsonObject HeatdrawAbbildung::eintrag(const Programmpunkt &x, const Zeitplanposition &p, bool vorbei, bool prognose) const
{
    const Planzeit *plan = m_plan.zeit(p.id);
    QString geplant = zeit(x.geplant);
    if (geplant.isEmpty() && plan) // am Tag selbst eingefügt
        geplant = zeit(plan->start);
    if (geplant.isEmpty())
        return {};
    const bool beendet = vorbei || x.stand == Stand::Beendet;
    QJsonObject o{{"state", beendet ? "finished" : x.stand == Stand::Kommt ? "upcoming" : "running"}, {"plannedStart", geplant}};
    if (plan)
        o["expectedMinutes"] = (plan->dauer + 59) / 60;
    const QString start = zeit(x.start), ende = zeit(x.ende);
    if (x.stand == Stand::Kommt) {
        if (prognose && !start.isEmpty())
            o["estimatedStart"] = start;
    } else if (!start.isEmpty() && !x.geschaetzt) { // ein geschätzter Beginn ist keine Ist-Zeit
        o["actualStart"] = start;
        if (x.stand == Stand::Beendet && !ende.isEmpty())
            o["actualEnd"] = ende;
    }
    return o;
}

// Ein Block eines Turniers; gemeinsam getanzte bekommen je einen Eintrag.
void HeatdrawAbbildung::turnierpunkt(QJsonArray &l, const QJsonObject &vorlage, const Turnier &t, const Zeitplanposition &p) const
{
    if (!feed(heatdrawTurnierId(t.id) + QStringLiteral(".entries")))
        return; // ausgefallen
    std::vector<const Turnier *> turniere = partnerturniere(m_v, t);
    turniere.insert(turniere.begin(), &t);
    for (const Turnier *e : turniere) {
        const QString turnier = heatdrawTurnierId(e->id), id = QStringLiteral("p%1").arg(p.id);
        QJsonObject o = vorlage;
        o["itemId"] = e == &t ? id : id + u'-' + turnier;
        o["competitionId"] = turnier;
        o["kind"] = "award_ceremony";
        QJsonArray dabei = m_offizielle.beiEhrung(t);
        if (p.art != Positionsart::Siegerehrung) {
            const Rundenbezug b = bezug(t, *e, p.runde);
            if (!b.eigene || b.code.isEmpty())
                continue;
            o["kind"] = "round";
            dabei = m_offizielle.inRunde(t, b.index);
            o[QLatin1String(b.runde.isEmpty() ? "roundCode" : "roundId")] = b.runde.isEmpty() ? b.code : b.runde;
            if (p.art == Positionsart::Tanz && p.tanz >= 0 && p.tanz < static_cast<int>(b.taenze.size()))
                o["dances"] = QJsonArray{b.taenze[static_cast<std::size_t>(p.tanz)].code};
        }
        if (!dabei.isEmpty())
            o["officialIds"] = dabei;
        l.append(o);
    }
}

void HeatdrawAbbildung::tag(QJsonArray &l, const std::string &tag) const
{
    std::string jetzt = m_jetzt.toStdString();
    Programm de = berechneProgramm(m_v, tag, jetzt);
    // Vergangener Tag: Stand an seinem Ende, damit die Ist-Zeiten nicht nachträglich verschwinden.
    const bool vorbei = !de.prognose && tag < jetzt.substr(0, 10);
    if (vorbei) {
        jetzt = QDate::fromString(q(tag), Qt::ISODate).addDays(1).toString(Qt::ISODate).toStdString() + "T05:59:00";
        de = berechneProgramm(m_v, tag, jetzt);
    }
    const Programm en = berechneProgramm(m_v, tag, jetzt, true);
    for (std::size_t f = 0; f < de.flaechen.size(); ++f)
        for (std::size_t i = 0; i < de.flaechen[f].punkte.size(); ++i) {
            const Programmpunkt &x = de.flaechen[f].punkte[i];
            const Zeitplanposition &p = *findePosition(m_v.zeitplan, x.positionId);
            QJsonObject o = eintrag(x, p, vorbei, de.prognose);
            if (o.isEmpty())
                continue;
            if (const QString ort = flaeche(de.flaechen[f].flaecheId); !ort.isEmpty())
                o["floorId"] = ort;
            if (const auto t = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
                t != m_v.turniere.end()) {
                turnierpunkt(l, o, *t, p);
                continue;
            }
            o["itemId"] = QStringLiteral("p%1").arg(p.id);
            o["kind"] = QLatin1String(blockart(p.titel));
            if (!x.text.empty())
                o["text"] = QJsonObject{{"de", q(x.text).left(500)}, {"en", q(en.flaechen[f].punkte[i].text).left(500)}};
            l.append(o);
        }
}

std::optional<HeatdrawDokument> HeatdrawAbbildung::zeitplan() const
{
    if (m_v.zeitplan.veroeffentlichtUm.empty())
        return std::nullopt;
    QJsonArray l;
    for (const std::string &t : programmtage(m_v))
        tag(l, t);
    return HeatdrawDokument{HeatdrawDokument::Art::Zeitplan, QStringLiteral("/schedule"), {}, QJsonObject{{"items", l}}};
}

} // namespace tz
