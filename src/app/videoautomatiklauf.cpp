#include "videoautomatiklauf.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace tz {

namespace {

qint64 warteschluessel(const Automatikschritt &s) { return (static_cast<qint64>(s.turnierId) << 32) + s.wartetAuf; }

// Ist die Runde weg, steht der Ablauf davor oder ist das Turnier wieder offen?
bool ueberholt(const Veranstaltung &v, qint64 schluessel)
{
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return t.id == static_cast<int>(schluessel >> 32); });
    const int r = static_cast<int>(schluessel & 0xffffffff);
    if (it == v.turniere.end())
        return true;
    if (r == kAutomatikErgebnis)
        return it->ablauf.zustand != Ablaufzustand::Abgeschlossen;
    return r >= static_cast<int>(it->runden.size()) || r > it->ablauf.runde;
}

} // namespace

void VideoAutomatiklauf::beginne()
{
    m_plan = Automatikplan();
    m_gesehen.clear();
    m_ergebnisse.clear();
    m_block = 0;
}

// Der Abgleich nach einer Änderung kommt verzögert: Der Plan muss noch zum Turnier an dieser Stelle passen.
bool VideoAutomatiklauf::planFaellig(const Veranstaltung &v, qint64 jetzt) const
{
    return jetzt >= m_planen || !std::all_of(m_plan.schritte.cbegin(), m_plan.schritte.cend(), [&v](const Automatikschritt &s) {
        const int i = s.wahl.turnier;
        return i < 0 || (i < static_cast<int>(v.turniere.size()) && v.turniere[static_cast<std::size_t>(i)].id == s.turnierId);
    });
}

bool VideoAutomatiklauf::plane(const Veranstaltung &v, Automatikplan neu, qint64 jetzt)
{
    m_planen = jetzt + 30000;
    m_gesehen.removeIf([&v](const auto &x) { return ueberholt(v, x.key()); }); // dann beginnt die Wartezeit neu
    for (const Automatikschritt &s : std::as_const(neu.schritte))
        if (s.wartetAuf >= 0 && !m_gesehen.contains(warteschluessel(s)))
            m_gesehen.insert(warteschluessel(s), jetzt - (s.wartetAuf == kAutomatikErgebnis ? s.abschlussVor * 1000LL : 0));
    const bool andere = neu.lage != m_plan.lage;
    m_plan = std::move(neu);
    if (!andere)
        return false;
    // Neue Lage oder Korrektur: von vorn und kurz warten, ob noch etwas geändert wird.
    m_gezeigt.clear();
    m_reihe = 0;
    m_wieder = 0;
    m_ruhe = jetzt + 10000;
    return true;
}

bool VideoAutomatiklauf::wartet(const Automatikschritt &s, qint64 jetzt, int warten) const
{
    return s.wartetAuf >= 0 && jetzt < m_gesehen.value(warteschluessel(s)) + warten * 60000LL;
}

bool VideoAutomatiklauf::schonGezeigt(int i) const
{
    const QString &merkmal = m_plan.schritte.at(i).merkmal;
    return m_gezeigt.contains(i) || (!merkmal.isEmpty() && m_ergebnisse.contains(merkmal));
}

VideoAutomatiklauf::Tat VideoAutomatiklauf::takt(qint64 jetzt, int warten)
{
    if (jetzt < m_ruhe || (steht() && jetzt < m_bis))
        return {};
    QList<int> wieder;
    for (int i = 0; i < m_plan.schritte.size(); ++i) {
        const Automatikschritt &s = m_plan.schritte.at(i);
        if (wartet(s, jetzt, warten))
            continue;
        if (s.wiederholt) {
            wieder << i;
            continue;
        }
        if (schonGezeigt(i) || (!s.merkmal.isEmpty() && m_plan.laeuft && m_block >= kAutomatikTafeln))
            continue; // nach so vielen Tafeln erst wieder das laufende Turnier
        if (!s.merkmal.isEmpty()) {
            m_ergebnisse.insert(s.merkmal);
            ++m_block;
        }
        m_gezeigt << i;
        return {false, &s};
    }
    if (steht()) {
        m_wieder = jetzt + 60000; // das Tanzen soll zu sehen sein
        return {true, nullptr};
    }
    if (jetzt < m_wieder)
        return {};
    m_block = 0; // danach die nächsten Ergebnisseiten
    return {false, wieder.isEmpty() ? nullptr : &m_plan.schritte.at(wieder.at(m_reihe++ % wieder.size()))};
}

} // namespace tz
