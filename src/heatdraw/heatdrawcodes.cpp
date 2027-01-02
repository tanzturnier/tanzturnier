#include "heatdrawcodes.h"

#include "kern/begriffe.h"
#include "kern/zeitplan.h"

#include <QJsonObject>

#include <algorithm>
#include <map>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

const std::map<std::string, const char *> &bekannteTaenze()
{
    static const std::map<std::string, const char *> t = {
        {"Langsamer Walzer", "waltz"}, {"Tango", "tango"},           {"Wiener Walzer", "viennese_waltz"},
        {"Slowfox", "slow_foxtrot"},   {"Quickstep", "quickstep"},   {"Samba", "samba"},
        {"Cha-Cha-Cha", "cha_cha_cha"}, {"Cha Cha Cha", "cha_cha_cha"}, {"Rumba", "rumba"},
        {"Paso Doble", "paso_doble"},  {"Jive", "jive"},             {"Discofox", "discofox"},
        {"Salsa", "salsa"},            {"Vortrag", "performance"},
    };
    return t;
}

HeatdrawTanz tanz(const std::string &name)
{
    if (const auto it = bekannteTaenze().find(name); it != bekannteTaenze().end())
        return {QLatin1String(it->second), {}, {}};
    const std::string en = englischerBegriff(name);
    const QString englisch = q(en.empty() ? name : en);
    return {heatdrawSchluessel(englisch), q(name), englisch};
}

} // namespace

QString heatdrawSchluessel(const QString &name)
{
    QString s;
    const QString klein = name.toLower().replace(QChar(u'ä'), QLatin1String("ae")).replace(QChar(u'ö'), QLatin1String("oe")).replace(QChar(u'ü'), QLatin1String("ue")).replace(QChar(u'ß'), QLatin1String("ss"));
    for (const QChar c : klein) {
        if ((c >= u'a' && c <= u'z') || (c >= u'0' && c <= u'9'))
            s += c;
        else if (!s.isEmpty() && !s.endsWith(u'_'))
            s += u'_';
    }
    if (s.isEmpty() || s.front() < u'a')
        s.prepend(QStringLiteral("x_"));
    s = s.left(40);
    while (s.endsWith(u'_'))
        s.chop(1);
    return s;
}

std::vector<HeatdrawTanz> heatdrawTaenze(const std::vector<std::string> &taenze)
{
    std::vector<HeatdrawTanz> l;
    for (const std::string &name : taenze) {
        HeatdrawTanz x = tanz(name);
        const QString basis = x.code;
        const auto belegt = [&] { return std::any_of(l.begin(), l.end(), [&](const HeatdrawTanz &y) { return y.code == x.code; }); };
        for (int n = 2; belegt(); ++n) { // zweimal derselbe Tanz: der zweite heißt „tango_2“
            const QString zusatz = QStringLiteral("_%1").arg(n);
            x.code = basis.left(40 - zusatz.size()) + zusatz;
            const std::string en = englischerBegriff(name);
            x.de = QStringLiteral("%1 (%2)").arg(q(name)).arg(n);
            x.en = QStringLiteral("%1 (%2)").arg(q(en.empty() ? name : en)).arg(n);
        }
        l.push_back(x);
    }
    return l;
}

QJsonArray heatdrawTanzliste(const std::vector<HeatdrawTanz> &taenze)
{
    QJsonArray a;
    for (const HeatdrawTanz &x : taenze) {
        QJsonObject o{{"code", x.code}};
        if (!x.de.isEmpty())
            o["name"] = QJsonObject{{"de", x.de}, {"en", x.en}};
        a.append(o);
    }
    return a;
}

QStringList heatdrawDisziplinen(const Turnier &t)
{
    const QString art = q(t.turnierart).trimmed(), wettbewerb = q(t.wettbewerbsart).trimmed();
    for (const auto &[name, code] : {std::pair{"Discofox", "discofox"}, std::pair{"Salsa", "salsa"}})
        if (wettbewerb.startsWith(QLatin1String(name)) || art == QLatin1String(name))
            return {QLatin1String(code)};
    const bool schau = wettbewerb == QLatin1String("ShowDance");
    if (art.startsWith(QLatin1String("Standard"))) // auch „Standard (5 Paare)“
        return {schau ? QStringLiteral("showdance_standard") : QStringLiteral("standard")};
    if (art.startsWith(QLatin1String("Latein")))
        return {schau ? QStringLiteral("showdance_latin") : QStringLiteral("latin")};
    if (art == QLatin1String("JMC") || art == QLatin1String("Jazz"))
        return {art.toLower()};
    if (art == QLatin1String("Kombination") || art == QStringLiteral("Zehn Tänze"))
        return {QStringLiteral("standard"), QStringLiteral("latin")};
    if (!art.isEmpty() || !wettbewerb.isEmpty())
        return {heatdrawSchluessel(art.isEmpty() ? wettbewerb : art)};
    // Ohne Angabe sagen es die Tänze.
    const auto latein = std::count_if(t.taenze.begin(), t.taenze.end(), istLateintanz);
    QStringList l;
    if (latein < static_cast<std::ptrdiff_t>(t.taenze.size()))
        l << QStringLiteral("standard");
    if (latein > 0)
        l << QStringLiteral("latin");
    return l.isEmpty() ? QStringList{QStringLiteral("other")} : l;
}

} // namespace tz
