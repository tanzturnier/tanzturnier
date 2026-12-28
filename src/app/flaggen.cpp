#include "flaggen.h"

#include "esv/zuordnung.h"
#include "sprache.h"
#include "kern/regelfassung.h"

#include <QFile>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QList>
#include <QLocale>
#include <QStringList>

#include <utility>

namespace tz {

namespace {

QString pfad(const QString &kennung)
{
    return QStringLiteral(":/flaggen/%1.png").arg(kennung);
}

// WDSF-Code, ISO 3166 zwei- und dreistellig, Namen deutsch und englisch (mit | getrennt).
struct Land {
    const char *code;
    const char *iso2;
    const char *iso3;
    const char *namen;
};
constexpr Land kLaender[] = {
    {"ALB", "AL", "ALB", "Albanien|Albania"},
    {"AND", "AD", "AND", "Andorra"},
    {"ARG", "AR", "ARG", "Argentinien|Argentina"},
    {"ARM", "AM", "ARM", "Armenien|Armenia"},
    {"AUS", "AU", "AUS", "Australien|Australia"},
    {"AUT", "AT", "AUT", "Österreich|Austria"},
    {"AZE", "AZ", "AZE", "Aserbaidschan|Azerbaijan"},
    {"BEL", "BE", "BEL", "Belgien|Belgium"},
    {"BIH", "BA", "BIH", "Bosnien und Herzegowina|Bosnia and Herzegovina"},
    {"BLR", "BY", "BLR", "Belarus|Weißrussland|Republic of Belarus"},
    {"BOT", "BW", "BWA", "Botswana|Botsuana"},
    {"BRA", "BR", "BRA", "Brasilien|Brazil"},
    {"BUL", "BG", "BGR", "Bulgarien|Bulgaria"},
    {"CAM", "KH", "KHM", "Kambodscha|Cambodia"},
    {"CAN", "CA", "CAN", "Kanada|Canada"},
    {"CHI", "CL", "CHL", "Chile"},
    {"CHN", "CN", "CHN", "China|Volksrepublik China|People's Republic of China"},
    {"CMR", "CM", "CMR", "Kamerun|Cameroon"},
    {"COD", "CD", "COD", "Demokratische Republik Kongo|Democratic Republic of Congo"},
    {"COL", "CO", "COL", "Kolumbien|Colombia"},
    {"CRO", "HR", "HRV", "Kroatien|Croatia"},
    {"CYP", "CY", "CYP", "Zypern|Cyprus"},
    {"CZE", "CZ", "CZE", "Tschechien|Tschechische Republik|Czechia|Czech Republic"},
    {"DEN", "DK", "DNK", "Dänemark|Denmark"},
    {"DOM", "DO", "DOM", "Dominikanische Republik|Dominican Republic"},
    {"ECU", "EC", "ECU", "Ecuador"},
    {"ESA", "SV", "SLV", "El Salvador"},
    {"ESP", "ES", "ESP", "Spanien|Spain"},
    {"EST", "EE", "EST", "Estland|Estonia"},
    {"FIN", "FI", "FIN", "Finnland|Finland"},
    {"FRA", "FR", "FRA", "Frankreich|France"},
    {"GBR", "GB", "GBR", "Großbritannien|Vereinigtes Königreich|United Kingdom|Great Britain|UK"},
    {"GEO", "GE", "GEO", "Georgien|Georgia"},
    {"GER", "DE", "DEU", "Deutschland|Germany"},
    {"GRE", "GR", "GRC", "Griechenland|Greece"},
    {"GUA", "GT", "GTM", "Guatemala"},
    {"HKG", "HK", "HKG", "Hongkong|Hong Kong|Hong Kong, China"},
    {"HUN", "HU", "HUN", "Ungarn|Hungary"},
    {"INA", "ID", "IDN", "Indonesien|Indonesia"},
    {"IND", "IN", "IND", "Indien|India"},
    {"IRL", "IE", "IRL", "Irland|Ireland"},
    {"ISL", "IS", "ISL", "Island|Iceland"},
    {"ISR", "IL", "ISR", "Israel"},
    {"ITA", "IT", "ITA", "Italien|Italy"},
    {"JPN", "JP", "JPN", "Japan"},
    {"KAZ", "KZ", "KAZ", "Kasachstan|Kazakhstan"},
    {"KGZ", "KG", "KGZ", "Kirgisistan|Kyrgyzstan"},
    {"KOR", "KR", "KOR", "Südkorea|Republik Korea|South Korea|Republic of Korea"},
    {"LAT", "LV", "LVA", "Lettland|Latvia"},
    {"LBN", "LB", "LBN", "Libanon|Lebanon"},
    {"LES", "LS", "LSO", "Lesotho"},
    {"LIE", "LI", "LIE", "Liechtenstein"},
    {"LTU", "LT", "LTU", "Litauen|Lithuania"},
    {"LUX", "LU", "LUX", "Luxemburg|Luxembourg"},
    {"MAC", "MO", "MAC", "Macau|Macao|Macao, China"},
    {"MAR", "MA", "MAR", "Marokko|Morocco"},
    {"MAS", "MY", "MYS", "Malaysia"},
    {"MDA", "MD", "MDA", "Moldau|Moldawien|Republik Moldau|Moldova|Republic of Moldova"},
    {"MEX", "MX", "MEX", "Mexiko|Mexico"},
    {"MGL", "MN", "MNG", "Mongolei|Mongolia"},
    {"MKD", "MK", "MKD", "Nordmazedonien|North Macedonia"},
    {"MLT", "MT", "MLT", "Malta"},
    {"MNE", "ME", "MNE", "Montenegro"},
    {"MON", "MC", "MCO", "Monaco"},
    {"NAM", "NA", "NAM", "Namibia"},
    {"NED", "NL", "NLD", "Niederlande|Netherlands|Holland"},
    {"NEP", "NP", "NPL", "Nepal"},
    {"NOR", "NO", "NOR", "Norwegen|Norway"},
    {"NZL", "NZ", "NZL", "Neuseeland|New Zealand"},
    {"PAN", "PA", "PAN", "Panama"},
    {"PER", "PE", "PER", "Peru"},
    {"PHI", "PH", "PHL", "Philippinen|Philippines"},
    {"POL", "PL", "POL", "Polen|Poland"},
    {"POR", "PT", "PRT", "Portugal"},
    {"ROU", "RO", "ROU", "Rumänien|Romania"},
    {"RSA", "ZA", "ZAF", "Südafrika|South Africa"},
    {"RUS", "RU", "RUS", "Russland|Russische Föderation|Russia|Russian Federation"},
    {"SEN", "SN", "SEN", "Senegal"},
    {"SEY", "SC", "SYC", "Seychellen|Seychelles"},
    {"SGP", "SG", "SGP", "Singapur|Singapore"},
    {"SLO", "SI", "SVN", "Slowenien|Slovenia"},
    {"SMR", "SM", "SMR", "San Marino"},
    {"SRB", "RS", "SRB", "Serbien|Serbia"},
    {"SUI", "CH", "CHE", "Schweiz|Switzerland"},
    {"SVK", "SK", "SVK", "Slowakei|Slovakia"},
    {"SWE", "SE", "SWE", "Schweden|Sweden"},
    {"THA", "TH", "THA", "Thailand"},
    {"TKM", "TM", "TKM", "Turkmenistan"},
    {"TPE", "TW", "TWN", "Chinesisch Taipeh|Chinese Taipei|Taiwan"},
    {"TTO", "TT", "TTO", "Trinidad und Tobago|Trinidad and Tobago"},
    {"TUN", "TN", "TUN", "Tunesien|Tunisia"},
    {"TUR", "TR", "TUR", "Türkei|Türkiye|Turkey"},
    {"UGA", "UG", "UGA", "Uganda"},
    {"UKR", "UA", "UKR", "Ukraine"},
    {"URU", "UY", "URY", "Uruguay"},
    {"USA", "US", "USA", "Vereinigte Staaten|Vereinigte Staaten von Amerika|United States|United States of America"},
    {"UZB", "UZ", "UZB", "Usbekistan|Uzbekistan"},
    {"VIE", "VN", "VNM", "Vietnam"},
    {"ZIM", "ZW", "ZWE", "Simbabwe|Zimbabwe"},
};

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
    const QString roh = QString::fromStdString(nation).trimmed();
    if (roh.isEmpty())
        return {};
    const QString code = roh.toUpper();
    // Erst alle WDSF-Codes, dann ISO: gleiche Kürzel gehen an die WDSF.
    for (const Land &l : kLaender)
        if (code == QLatin1String(l.code))
            return code;
    const QString name = nurBuchstaben(roh);
    for (const Land &l : kLaender) {
        if (code == QLatin1String(l.iso2) || code == QLatin1String(l.iso3))
            return QString::fromLatin1(l.code);
        for (const QString &n : QString::fromUtf8(l.namen).split(QLatin1Char('|')))
            if (!name.isEmpty() && nurBuchstaben(n) == name)
                return QString::fromLatin1(l.code);
    }
    return {};
}

QString laendername(const QString &kennung)
{
    for (const Land &l : kLaender)
        if (kennung == QLatin1String(l.code)) {
            if (aktiveSprache() == Oberflaechensprache::Englisch)
                return QLocale::territoryToString(QLocale::codeToTerritory(QString::fromLatin1(l.iso2)));
            return QString::fromUtf8(l.namen).section(QLatin1Char('|'), 0, 0);
        }
    return kennung;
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
    if (verbandDesTurniers(t) == Verband::WDSF) {
        if (!land.isEmpty())
            return QStringLiteral("land/") + land;
        return verein.nation.empty() && !bund.isEmpty() ? QStringLiteral("land/GER") : QString();
    }
    if (!bund.isEmpty())
        return QStringLiteral("ltv/") + bund;
    return land.isEmpty() || land == QLatin1String("GER") ? QString() : QStringLiteral("land/") + land;
}

QString flaggentext(const QString &kennung)
{
    if (kennung.startsWith(QLatin1String("land/")))
        return kennung.mid(5);
    static const QHash<QString, QString> namen = {
        {QStringLiteral("TBW"), QStringLiteral("Baden-Württemberg")},
        {QStringLiteral("LTVB"), QStringLiteral("Bayern")},
        {QStringLiteral("LTVBerlin"), QStringLiteral("Berlin")},
        {QStringLiteral("LTVBr"), QStringLiteral("Brandenburg")},
        {QStringLiteral("LTVBremen"), QStringLiteral("Bremen")},
        {QStringLiteral("HATV"), QStringLiteral("Hamburg")},
        {QStringLiteral("HTV"), QStringLiteral("Hessen")},
        {QStringLiteral("TMV"), QStringLiteral("Mecklenburg-Vorpommern")},
        {QStringLiteral("NTV"), QStringLiteral("Niedersachsen")},
        {QStringLiteral("TNW"), QStringLiteral("Nordrhein-Westfalen")},
        {QStringLiteral("TRP"), QStringLiteral("Rheinland-Pfalz")},
        {QStringLiteral("SLT"), QStringLiteral("Saarland")},
        {QStringLiteral("LTVS"), QStringLiteral("Sachsen")},
        {QStringLiteral("LTVSA"), QStringLiteral("Sachsen-Anhalt")},
        {QStringLiteral("TSH"), QStringLiteral("Schleswig-Holstein")},
        {QStringLiteral("TTSV"), QStringLiteral("Thüringen")},
    };
    return kennung.startsWith(QLatin1String("ltv/")) ? namen.value(kennung.mid(4)) : QString();
}

QString unbekannteHerkunft(const Verein &verein, const Turnier &t)
{
    if (!flaggeFuer(verein, t).isEmpty())
        return {};
    if (!verein.nation.empty() && laenderkennung(verein.nation).isEmpty())
        return QString::fromStdString(verein.nation);
    if (verbandDesTurniers(t) != Verband::WDSF && !verein.ltv.empty())
        return QString::fromStdString(verein.ltv);
    return {};
}

QImage flaggenbild(const QString &kennung)
{
    // Auch der Bildgeber (videosignal.h) zeichnet, in seinem eigenen Programmfaden.
    static QMutex sperre;
    static QHash<QString, QImage> bilder;
    const QMutexLocker halt(&sperre);
    auto it = bilder.find(kennung);
    if (it == bilder.end())
        it = bilder.insert(kennung, kennung.isEmpty() ? QImage() : QImage(pfad(kennung)));
    return *it;
}

} // namespace tz
