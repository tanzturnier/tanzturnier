#include "zettelpruefung.h"

#include "anzeigenamen.h"
#include "papierstand.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <map>

namespace tz {

Zettelpruefung::Zettelpruefung(const Turnier &t, const Runde &r, int wertungsrichterId, const Papierstand &papier)
    : m_t(t), m_r(r), m_id(wertungsrichterId), m_papier(papier)
{
}

std::size_t Zettelpruefung::spalte() const
{
    const auto &ids = effektiveWertungsrichter(m_t, m_r);
    return static_cast<std::size_t>(std::find(ids.begin(), ids.end(), m_id) - ids.begin());
}

int Zettelpruefung::papierfrage() const
{
    if (m_t.ablauf.schritt != Ablaufschritt::Wertung || istAjsRunde(m_r) || erfassungsart(m_r) != Erfassungsart::Kreuze
        || (m_r.eingabeart == Eingabeart::Kreuzsumme && m_r.maske == Eingabemaske::Zettel)) // Summe je Paar: keine Folge von Zeilen
        return 0;
    return m_papier.frage(m_t, m_r);
}

bool Zettelpruefung::leer() const
{
    if (istPlatzierungsrunde(m_r))
        return false;
    const std::size_t w = spalte();
    for (const auto &tanz : m_r.wertungen)
        for (const auto &zeile : tanz)
            if (w < zeile.size() && zeile[w] != 0)
                return false;
    return true;
}

bool Zettelpruefung::veraltet(int tanz) const
{
    if (erfassungsart(m_r) != Erfassungsart::Kreuze || zettelErfasst(m_t, m_r, m_id))
        return false;
    const std::size_t w = spalte();
    for (int d = 0; d < static_cast<int>(std::min(effektiveTaenze(m_t, m_r).size(), m_r.wertungen.size())); ++d) {
        if (tanz >= 0 && d != tanz)
            continue;
        const auto &zeilen = m_r.wertungen[static_cast<size_t>(d)];
        const bool belegt = std::any_of(zeilen.begin(), zeilen.end(), [w](const auto &z) { return w < z.size() && z[w] != 0; })
                            && tanzzettelzustand(m_t, m_r, m_id, d) == Zettelzustand::Offen; // in der Tanzmaske übernommen
        if (m_papier.veraltet(m_t, m_r, m_id, d, belegt))
            return true;
    }
    return false;
}

QString Zettelpruefung::endeOffen(const Tippstand &s) const
{
    if (erfassungsart(m_r) != Erfassungsart::Kreuze || zettelErfasst(m_t, m_r, m_id))
        return {};
    QStringList l;
    for (int nr : s.verschiedene)
        l << QString::number(nr);
    const int z = s.letzteZeile;
    const std::size_t w = spalte();
    if (l.isEmpty() || z < 0 || w >= effektiveWertungsrichter(m_t, m_r).size() || m_r.wertungen.empty())
        return {};
    const bool kreuz = m_r.wertungen.back()[static_cast<std::size_t>(z)][w] != 0;
    if (s.bisEnde || kreuz) { // ein Kreuz im letzten Feld: so weit ist getippt, auch vor einer neuen Antwort
        // Hat das Papier eine Zeile mehr als die Maske, endet es nach dem letzten Kreuz oder mit einem vollen Blatt auch im
        // letzten Feld. Die Tasten sind dieselben wie beim kürzeren Zettel: nachsehen lassen.
        if (!(kreuz || s.blattVoll) || !m_papier.zeileFehlt(m_t, m_r, s.verschiedene))
            return {};
        return tr("steht Nr. %1 auf dem Papier in der zuletzt getippten Zeile? Es gibt Zettel mit und ohne Nr. %2 (F8 fragt neu)")
            .arg(m_r.startnummern[static_cast<std::size_t>(z)])
            .arg(l.join(QStringLiteral(", ")));
    }
    return tr("nicht bis zum letzten Feld getippt, es gibt Zettel mit und ohne Nr. %1 (F8 fragt neu)").arg(l.join(QStringLiteral(", ")));
}

QStringList Zettelpruefung::abweichungen(const Tippstand &s, bool papierOffen) const
{
    QStringList wo;
    if (istPlatzierungsrunde(m_r))
        return wo;
    const auto &taenze = effektiveTaenze(m_t, m_r);
    for (const Kreuzabweichung &x : kreuzabweichungen(m_t, m_r, m_id))
        wo << tr("%1 %2 statt %3").arg(anzeigeTanz(taenze[static_cast<size_t>(x.tanz)])).arg(x.kreuze).arg(m_r.zuQualifizieren);
    std::map<int, QStringList> nichtDa; // Starter → Tänze
    for (const Ausfallkreuz &x : ausfallkreuze(m_t, m_r, m_id))
        nichtDa[x.starter] << anzeigeTanz(taenze[static_cast<size_t>(x.tanz)]);
    for (const auto &[st, wann] : nichtDa)
        wo << tr("Kreuz bei Nr. %1, tanzt dort nicht (%2)").arg(m_r.startnummern[static_cast<size_t>(st)]).arg(wann.join(QStringLiteral(", ")));
    if (s.tasteZuviel) {
        QStringList ohne;
        for (int nr : m_papier.ohneZeile(m_t, m_r))
            ohne << QString::number(nr);
        wo << tr("eine Taste zu viel: Steht Nr. %1 auf diesem Zettel? F8 fragt neu").arg(ohne.join(QStringLiteral(", ")));
    }
    if (!papierOffen && veraltet())
        wo << tr("mit anderen Zeilen getippt als auf dem gedruckten Zettel: bitte von vorn abtippen");
    else if (const QString ende = endeOffen(s); !ende.isEmpty())
        wo << ende;
    return wo;
}

QString summenstand(const Turnier &t, const Runde &r)
{
    int summe = 0;
    for (int n : r.kreuzsummen)
        summe += std::max(0, n);
    const int wr = static_cast<int>(effektiveWertungsrichter(t, r).size()), taenze = static_cast<int>(effektiveTaenze(t, r).size());
    const int soll = wr * taenze * r.zuQualifizieren;
    QStringList ausfall; // Kreuze ab dem Ausfall zählen nicht (F I 6.7.4); von Hand summiert übersieht man das leicht
    const auto &namen = effektiveTaenze(t, r);
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.abTanz > 0 && a.abTanz < static_cast<int>(namen.size()))
            ausfall << Zettelpruefung::tr("Nr. %1: Kreuze ab %2 nicht mitzählen.").arg(a.startnummer).arg(anzeigeTanz(namen[static_cast<std::size_t>(a.abTanz)]));
    // Wer gar nicht antritt, hat keine Kreuze: meist eine verrutschte Zeile.
    QStringList nichtDa;
    for (const Rundenausfall &a : r.ausfaelle)
        if (const auto s = static_cast<size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), a.startnummer) - r.startnummern.begin());
            a.abTanz <= 0 && a.art != Ausfallart::Disqualifikation && s < r.kreuzsummen.size() && r.kreuzsummen[s] > 0)
            nichtDa << QString::number(a.startnummer);
    if (!nichtDa.isEmpty())
        ausfall << Zettelpruefung::tr("⚠ Nr. %1 tanzt in dieser Runde nicht, die Kreuze zählen nicht.").arg(nichtDa.join(QStringLiteral(", ")));
    // Kontrolle gegen Tippfehler; mit Ausfällen oder abweichenden Zetteln kann die Summe zu Recht anders sein.
    if (!kreuzsummenkontrolle(t, r).weichtAb) // sonst steht die Zahl in der Statuszeile
        ausfall.prepend(Zettelpruefung::tr("Kreuze: %1 von %2").arg(summe).arg(soll));
    return ausfall.join(QLatin1Char('\n'));
}

} // namespace tz
