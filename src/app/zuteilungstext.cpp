#include "zuteilungstext.h"

#include "anzeigenamen.h"

#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/fundstellen.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

std::vector<int> zuteilungMit(const Veranstaltung &v, const Turnier &t, int id, bool an)
{
    std::vector<int> neu;
    for (const Wertungsrichter &w : v.wertungsrichter) {
        const bool drin = w.id == id ? an
                                     : std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), w.id)
                                           != t.wertungsrichterIds.end();
        if (drin)
            neu.push_back(w.id);
    }
    return neu;
}

std::string berichtigungsvermerk(const Veranstaltung &v, const Turnier &t, int id, bool an, const QString &grund)
{
    const Wertungsrichter *w = findeWertungsrichter(v, id);
    const std::string wer = w ? w->kennung + " " + w->name : std::to_string(id);
    const std::string fs = tsoFundstelle(regelnDesTurniers(v, t), Fundstelle::KeinAustauschWertungsrichter);
    const std::string kein = fs.empty() ? satz("kein Austausch") : satz("kein Austausch, %1", fs);
    return (an ? satz("Zuteilung vor der ersten Erfassung berichtigt (%1): %2 zugeteilt", kein, wer)
               : satz("Zuteilung vor der ersten Erfassung berichtigt (%1): %2 abgewählt", kein, wer))
           + satz(". Begründung: %1", grund.toStdString());
}

Zuteilungswarnung::Zuteilungswarnung(const Veranstaltung &v, const Turnier &t, const Wettbewerbsart *art)
    : m_v(v), m_t(t), m_form(QString::fromStdString(t.turnierform))
{
    if (!art)
        return;
    for (const auto &f : art->turnierformen)
        if (f.kuerzel == t.turnierform) {
            m_minimum = f.wertungsrichterMin;
            m_form = QString::fromStdString(f.name);
            if (verbandDesTurniers(t) != Verband::TAF) // dort nur ein Hinweis (kern/ablaufhinweise.cpp)
                m_zahl = pruefeWertungsrichterzahl(static_cast<int>(t.wertungsrichterIds.size()), f.wertungsrichterZulaessig,
                                                   f.wertungsrichterGenehmigungMoeglich, f.name, regelnDesTurniers(v, t));
        }
}

QStringList Zuteilungswarnung::zurAnzahl() const
{
    const int n = static_cast<int>(m_t.wertungsrichterIds.size());
    if (m_zahl.status != WrZahl::InOrdnung) // derselbe Satz wie in der Prüfung vor dem Start
        return {kernText(m_zahl.text)};
    QStringList w;
    if (n < m_minimum)
        w << tr("%1 Wertungsrichter zugeteilt – für %2 sind mindestens %3 vorgesehen.")
                 .arg(n)
                 .arg(m_form.isEmpty() ? tr("diese Turnierform") : kernText(m_form))
                 .arg(m_minimum);
    const std::vector<int> zulaessig = wertungsgerichtslage(m_v, m_t, 0).zulaessig;
    if (n > 0 && n % 2 == 0 && !geradeWertungsrichterzahlVorgesehen(m_t)
        && std::find(zulaessig.begin(), zulaessig.end(), n) == zulaessig.end())
        w << tr("Gerade Anzahl: Eine Mehrheit ist dann nicht immer eindeutig. Üblich ist eine "
                "ungerade Zahl von Wertungsrichtern.");
    return w;
}

QStringList Zuteilungswarnung::texte() const
{
    QStringList w = zurAnzahl();
    for (const Pruefhinweis &p : pruefeWertungsgericht(wertungsgerichtslage(m_v, m_t, 0))) // Vereine, Doppelrollen wie vor dem Start
        if (!p.zahl && !p.abweichung)
            w << kernText(p.text);
    for (const std::string &x : doppelrollenHinweise(m_v, m_t)) // R4-BC-1
        w << kernText(x);
    return w;
}

} // namespace tz
