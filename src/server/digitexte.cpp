#include "digitexte.h"
#include "digihilfen.h"
#include "monitorfolge.h"

#include "kern/begriffe.h"
#include "kern/engine.h"
#include "kern/qsatz.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

namespace tz::digi {

QString tanzEnglisch(const std::string &tanz)
{
    const std::string e = englischerBegriff(tanz);
    return q(e.empty() ? tanz : e);
}

void setzeNamen(QJsonObject &o, const Veranstaltung &v, const Turnier &t, int rundenIndex)
{
    const std::string titel = turnierTitel(t);
    o["turnier"] = q(titel);
    o["turnierEn"] = q(englischeBezeichnung(titel));
    o["rundenName"] = q(rundenName(t, rundenIndex));
    o["rundenNameEn"] = q(rundenNameEnglisch(t, rundenIndex, regelnDesTurniers(v, t)));
    if (const Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(v, t)); b.eigeneWoerter()) { // sonst „Paare“
        o["starter"] = q(b.mehrzahl);
        o["starterEn"] = tanzEnglisch(b.mehrzahl);
    }
}

QString wrText(const Veranstaltung &v, int wertungsrichterId)
{
    const Wertungsrichter *w = findeWertungsrichter(v, wertungsrichterId);
    if (!w)
        return QSATZ("WR %1").arg(wertungsrichterId);
    return (QString::fromStdString(w->kennung) + QLatin1Char(' ') + QString::fromStdString(w->name)).trimmed();
}

QJsonObject wrJson(const Veranstaltung &v, int wertungsrichterId)
{
    const Wertungsrichter *w = findeWertungsrichter(v, wertungsrichterId);
    return QJsonObject{{"id", wertungsrichterId},
                       {"kennung", w ? q(w->kennung) : QString()},
                       {"name", w ? q(w->name) : QString()},
                       {"sprache", q(w ? spracheDesWertungsrichters(v, *w) : grundsprache(v))}};
}

QString rundenText(const Veranstaltung &v, int turnierId, int rundenIndex)
{
    for (const Turnier &t : v.turniere)
        if (t.id == turnierId) {
            const QString runde = rundenIndex >= 0 && rundenIndex < static_cast<int>(t.runden.size())
                                      ? QString::fromStdString(rundenName(t, rundenIndex))
                                      : QSATZ("Runde %1").arg(rundenIndex + 1);
            return QString::fromStdString(turnierTitel(t)) + QStringLiteral(" · ") + runde;
        }
    return QSATZ("Turnier %1 · Runde %2").arg(turnierId).arg(rundenIndex + 1);
}

QJsonObject rundenDaten(const Veranstaltung &v, int turnierId, int rundenIndex, const QString &freigabeId)
{
    QJsonObject o{{"turnierId", turnierId}, {"runde", rundenIndex}, {"rundenText", rundenText(v, turnierId, rundenIndex)}};
    if (!freigabeId.isEmpty())
        o["freigabe"] = freigabeId;
    return o;
}

} // namespace tz::digi
