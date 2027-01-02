#include "heatdrawoffizielle.h"

#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QJsonObject>
#include <QSet>

#include <algorithm>

namespace tz {

namespace {

// Länger als erlaubt ist es keine Nummer; gekürzt wäre sie die eines anderen.
QString nummer(const std::string &s)
{
    const QString n = QString::fromStdString(s).trimmed();
    return n.size() <= 32 ? n : QString();
}

// Alle Gerichte des Turniers: das eingetragene und die der Runden, auch vor einem Ersatz.
std::vector<int> alleRichter(const Turnier &t)
{
    std::vector<int> l = t.wertungsrichterIds;
    for (const Runde &r : t.runden)
        for (int id : effektiveWertungsrichter(t, r))
            if (std::find(l.begin(), l.end(), id) == l.end())
                l.push_back(id);
    return l;
}

struct Aufgabe {
    const char *code;
    std::vector<int> ids;
};

std::vector<Aufgabe> aufgabenDerLeitung(const Turnier &t)
{
    const Rollen &r = t.rollen;
    return {{"competition_director", {r.turnierleiterId}},
            {"assessor", r.beisitzerIds},
            {"chairperson", {r.chairmanId}},
            {"scrutineer", r.protokollIds},
            {"music", r.musikIds}};
}

} // namespace

HeatdrawOffizielle::HeatdrawOffizielle(const Veranstaltung &v) : m_v(v)
{
    if (!v.heatdraw.offizielle)
        return;
    // Id -> ist die Nummer eine des DTV? Wer nur bei Turnieren des TAF dabei ist, trägt dort dessen Nummer.
    std::map<int, bool> richter, funktionaere;
    for (const Turnier &t : v.turniere) {
        if (t.ablauf.zustand == Ablaufzustand::Ausgefallen || fuehrendesTurnier(v, t))
            continue;
        const bool dtv = verbandDesTurniers(t) != Verband::TAF;
        for (int id : alleRichter(t))
            richter[id] |= dtv;
        for (const Aufgabe &a : aufgabenDerLeitung(t))
            for (int id : a.ids)
                funktionaere[id] |= dtv;
    }
    for (const auto &[id, dtv] : richter)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            m_richter[id] = merke(QStringLiteral("w%1").arg(id), w->wdsfId, dtv ? w->verbandsId : std::string());
    for (const auto &[id, dtv] : funktionaere)
        if (const Funktionaer *f = findeFunktionaer(v, id))
            m_funktionaere[id] = merke(QStringLiteral("o%1").arg(id), f->wdsfId, dtv ? f->verbandsId : std::string());
}

// Wer in einem Turnier wertet und ein anderes leitet, steht im Programm zweimal und ist hier eine Person.
QString HeatdrawOffizielle::merke(const QString &id, const std::string &min, const std::string &dtv)
{
    const Person neu{id, nummer(min), nummer(dtv)};
    if (neu.min.isEmpty() && neu.dtv.isEmpty())
        return {};
    for (Person &p : m_personen)
        if ((!neu.min.isEmpty() && p.min == neu.min) || (!neu.dtv.isEmpty() && p.dtv == neu.dtv)) {
            if (p.min.isEmpty())
                p.min = neu.min;
            if (p.dtv.isEmpty())
                p.dtv = neu.dtv;
            return p.id;
        }
    m_personen.push_back(neu);
    return id;
}

QJsonArray HeatdrawOffizielle::personen() const
{
    QJsonArray l;
    for (const Person &p : m_personen) {
        QJsonObject o{{"officialId", p.id}};
        if (!p.min.isEmpty())
            o["wdsfMin"] = p.min;
        if (!p.dtv.isEmpty())
            o["nationalId"] = QJsonObject{{"federation", "DTV"}, {"number", p.dtv}};
        l.append(o);
    }
    return l;
}

static QStringList kennungen(const std::map<int, QString> &m, const std::vector<int> &ids)
{
    QStringList l;
    for (int id : ids)
        if (const auto it = m.find(id); it != m.end() && !it->second.isEmpty() && !l.contains(it->second))
            l << it->second;
    return l;
}

QStringList HeatdrawOffizielle::gericht(const std::vector<int> &ids) const { return kennungen(m_richter, ids); }
QStringList HeatdrawOffizielle::funktionaere(const std::vector<int> &ids) const { return kennungen(m_funktionaere, ids); }

QStringList HeatdrawOffizielle::leitung(const Turnier &t) const
{
    QStringList l;
    for (const Aufgabe &a : aufgabenDerLeitung(t))
        l << funktionaere(a.ids);
    return l;
}

QJsonArray HeatdrawOffizielle::aufgaben(const Turnier &t) const
{
    QJsonArray l;
    QSet<QString> da;
    for (int id : alleRichter(t)) {
        const QStringList wer = gericht({id});
        if (wer.isEmpty() || da.contains(wer.first()))
            continue;
        da.insert(wer.first());
        QJsonObject o{{"officialId", wer.first()}, {"role", "adjudicator"}};
        const QString buchstabe = QString::fromStdString(findeWertungsrichter(m_v, id)->kennung).trimmed();
        if (!buchstabe.isEmpty() && buchstabe.size() <= 3)
            o["letter"] = buchstabe;
        l.append(o);
    }
    for (const Aufgabe &a : aufgabenDerLeitung(t))
        for (const QString &id : funktionaere(a.ids))
            l.append(QJsonObject{{"officialId", id}, {"role", a.code}});
    return l;
}

QJsonArray HeatdrawOffizielle::inRunde(const Turnier &t, int runde) const
{
    const bool da = runde >= 0 && runde < static_cast<int>(t.runden.size());
    QStringList dran = gericht(da ? effektiveWertungsrichter(t, t.runden[static_cast<std::size_t>(runde)]) : t.wertungsrichterIds);
    const QStringList alle = gericht(alleRichter(t));
    if (QSet<QString>(dran.begin(), dran.end()) == QSet<QString>(alle.begin(), alle.end()))
        return {};
    dran << leitung(t);
    dran.removeDuplicates();
    return QJsonArray::fromStringList(dran);
}

QJsonArray HeatdrawOffizielle::beiEhrung(const Turnier &t) const
{
    return QJsonArray::fromStringList(funktionaere({t.rollen.turnierleiterId}));
}

} // namespace tz
