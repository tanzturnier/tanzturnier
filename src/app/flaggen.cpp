#include "flaggen.h"

#include "esv/zuordnung.h"
#include "kern/regelfassung.h"

#include <QFile>
#include <QHash>
#include <QList>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace tz {

namespace {

QString pfad(const QString &kennung)
{
    return QStringLiteral(":/flaggen/%1.png").arg(kennung);
}

// Nur Buchstaben, klein: "Baden-Württemberg" und "baden württemberg" gleich.
QString nurBuchstaben(const QString &s)
{
    QString aus;
    for (const QChar c : s)
        if (c.isLetter())
            aus += c.toLower();
    return aus;
}

} // namespace

QString laenderkennung(const std::string &nation)
{
    const QString n = QString::fromStdString(nation).trimmed().toUpper();
    if (n == QLatin1String("DE") || n == QLatin1String("DEU"))
        return QStringLiteral("GER");
    if (n.size() != 3 || !std::all_of(n.begin(), n.end(), [](QChar c) { return c >= u'A' && c <= u'Z'; }))
        return {};
    return QFile::exists(pfad(QStringLiteral("land/") + n)) ? n : QString();
}

QString bundeslandkennung(const std::string &ltv)
{
    if (const QString k = esv::landesverband(ltv); !k.isEmpty())
        return k;
    // Längere Namen vor den darin enthaltenen: "Niedersachsen", "Sachsen-Anhalt" vor "Sachsen".
    static const QList<std::pair<QString, QString>> laender = {
        {QStringLiteral("badenwürttemberg"), QStringLiteral("TBW")},
        {QStringLiteral("bayern"), QStringLiteral("LTVB")},
        {QStringLiteral("berlin"), QStringLiteral("LTVBerlin")},
        {QStringLiteral("brandenburg"), QStringLiteral("LTVBr")},
        {QStringLiteral("bremen"), QStringLiteral("LTVBremen")},
        {QStringLiteral("hamburg"), QStringLiteral("HATV")},
        {QStringLiteral("hamburger"), QStringLiteral("HATV")},
        {QStringLiteral("hessen"), QStringLiteral("HTV")},
        {QStringLiteral("hessischer"), QStringLiteral("HTV")},
        {QStringLiteral("mecklenburgvorpommern"), QStringLiteral("TMV")},
        {QStringLiteral("niedersachsen"), QStringLiteral("NTV")},
        {QStringLiteral("niedersächsischer"), QStringLiteral("NTV")},
        {QStringLiteral("nordrheinwestfalen"), QStringLiteral("TNW")},
        {QStringLiteral("rheinlandpfalz"), QStringLiteral("TRP")},
        {QStringLiteral("saarland"), QStringLiteral("SLT")},
        {QStringLiteral("saarländischer"), QStringLiteral("SLT")},
        {QStringLiteral("sachsenanhalt"), QStringLiteral("LTVSA")},
        {QStringLiteral("sachsen"), QStringLiteral("LTVS")},
        {QStringLiteral("schleswigholstein"), QStringLiteral("TSH")},
        {QStringLiteral("thüringen"), QStringLiteral("TTSV")},
        {QStringLiteral("thüringer"), QStringLiteral("TTSV")},
    };
    const QString s = nurBuchstaben(QString::fromStdString(ltv));
    for (const auto &[name, kennung] : laender)
        if (s.contains(name))
            return kennung;
    return {};
}

QString flaggeFuer(const Verein &verein, const Turnier &t)
{
    const QString land = laenderkennung(verein.nation);
    const QString bund = bundeslandkennung(verein.ltv);
    const bool nationOffen = verein.nation.empty();
    if (verbandDesTurniers(t) == Verband::WDSF) {
        if (!land.isEmpty())
            return QStringLiteral("land/") + land;
        return nationOffen && !bund.isEmpty() ? QStringLiteral("land/GER") : QString();
    }
    if (!land.isEmpty() && land != QLatin1String("GER"))
        return QStringLiteral("land/") + land;
    // Eine unbekannte ausländische Nation nicht als Bundesland ausgeben.
    if (land.isEmpty() && !nationOffen)
        return {};
    return bund.isEmpty() ? QString() : QStringLiteral("ltv/") + bund;
}

QImage flaggenbild(const QString &kennung)
{
    static QHash<QString, QImage> bilder;
    auto it = bilder.find(kennung);
    if (it == bilder.end())
        it = bilder.insert(kennung, kennung.isEmpty() ? QImage() : QImage(pfad(kennung)));
    return *it;
}

} // namespace tz
