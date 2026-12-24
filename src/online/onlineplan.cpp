#include "onlineplan.h"

#include "kern/programm.h"
#include "kern/zeitplan.h"
#include "server/monitorfolge.h"

#include <QDate>
#include <QDateTime>
#include <QJsonArray>

#include <algorithm>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

// Ortszeit mit Abstand zu UTC: Der Server steht womöglich in einer anderen Zeitzone.
QString mitZone(const std::string &iso)
{
    const QDateTime d = QDateTime::fromString(q(iso), Qt::ISODate);
    return d.isValid() ? d.toOffsetFromUtc(d.offsetFromUtc()).toString(Qt::ISODate) : QString();
}

const char *artName(Positionsart a)
{
    switch (a) {
    case Positionsart::Runde: return "runde";
    case Positionsart::Tanz: return "tanz";
    case Positionsart::Siegerehrung: return "siegerehrung";
    case Positionsart::FreierBlock: break;
    }
    return "block";
}

} // namespace

QJsonObject onlinePlan(const Veranstaltung &v, const QString &jetzt)
{
    if (v.zeitplan.veroeffentlichtUm.empty())
        return {};
    const Zeitplanrechnung plan = berechneZeitplan(v);
    QJsonArray bloecke;
    for (const std::string &tag : programmtage(v)) {
        std::string zeit = jetzt.toStdString();
        Programm de = berechneProgramm(v, tag, zeit);
        // Vergangener Tag: Stand an seinem Ende, damit die Ist-Zeiten nicht nachträglich verschwinden.
        const bool vorbei = !de.prognose && tag < zeit.substr(0, 10);
        if (vorbei) {
            zeit = QDate::fromString(q(tag), Qt::ISODate).addDays(1).toString(Qt::ISODate).toStdString() + "T05:59:00";
            de = berechneProgramm(v, tag, zeit);
        }
        const Programm en = berechneProgramm(v, tag, zeit, true);
        for (std::size_t f = 0; f < de.flaechen.size(); ++f)
            for (std::size_t i = 0; i < de.flaechen[f].punkte.size(); ++i) {
                const Programmpunkt &x = de.flaechen[f].punkte[i];
                const Zeitplanposition &p = *findePosition(v.zeitplan, x.positionId);
                const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
                const bool kommt = x.stand == Prognosezeit::Stand::Kommt;
                const bool beendet = vorbei || x.stand == Prognosezeit::Stand::Beendet;
                QJsonObject o{{"kennung", QString::number(x.positionId)},
                              {"tag", q(tag)},
                              {"flaeche", q(de.flaechen[f].name)},
                              {"reihenfolge", static_cast<int>(i) + 1},
                              {"art", QLatin1String(artName(p.art))},
                              {"turnier", t == v.turniere.end() ? QString() : q(turnierTitel(*t))},
                              {"text", q(x.text)},
                              {"textEn", q(en.flaechen[f].punkte[i].text)},
                              {"dauer", plan.zeit(x.positionId)->dauer},
                              {"beginntVonSelbst", p.startetVonSelbst},
                              {"endetVonSelbst", p.endetVonSelbst},
                              {"stand", beendet ? "beendet" : kommt ? "kommt" : "laeuft"}};
                // Fehlende Angaben fehlen ganz, statt leer zu sein.
                const auto setze = [&](const char *name, const QString &wert) {
                    if (!wert.isEmpty())
                        o[QLatin1String(name)] = wert;
                };
                setze("geplant", mitZone(x.geplant));
                if (!p.nichtVor.empty())
                    setze("nichtVor", mitZone(tag + "T" + p.nichtVor + ":00"));
                if (!kommt) {
                    setze("istBeginn", mitZone(x.start));
                    if (x.stand == Prognosezeit::Stand::Beendet && !x.start.empty())
                        setze("istEnde", mitZone(x.ende));
                    if (x.geschaetzt)
                        o["geschaetzt"] = true;
                }
                bloecke.append(o);
            }
    }
    return QJsonObject{{"version", kOnlinePlanVersion},
                       {"veranstaltung", QJsonObject{{"kennung", q(v.kennung)}, {"titel", q(v.titel)}}},
                       {"veroeffentlichtUm", mitZone(v.zeitplan.veroeffentlichtUm)},
                       {"bloecke", bloecke}};
}

} // namespace tz
