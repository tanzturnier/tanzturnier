#include "ajsfolgerunde.h"

#include "kern/engine.h"
#include "kern/regelwerk.h"
#include "kern/satz.h"

#include <cstdlib>

namespace tz {

AjsFolgerunde::AjsFolgerunde(const Turnier &t, int runde, const Regelwerk &regelwerk, const AjsAuswertung &e, int anzahl)
    : m_regelwerk(regelwerk)
    , m_eigener(punkteschnittphase(t, runde, regelwerk) != nullptr)
{
    if (m_eigener) {
        Schrittanfrage anfrage;
        anfrage.runde = runde;
        anfrage.paare = anzahl;
        const Engineschritt schritt = naechsterSchritt(t, regelwerk, anfrage);
        m_zumFinale = !schritt.ziele.empty() && schritt.ziele.front().typ == Phasentyp::Platzierung;
    } else {
        m_zumFinale = anzahl <= regelwerk.regeln.runden.endrundePaare;
    }
    m_w = ajsWeiterkommende(e, anzahl, m_zumFinale);
    if (m_eigener) {
        // Der eigene Ablauf begrenzt das Finale (F.7.3, F.7.4): dann bleibt manchmal nur eine der beiden Zahlen.
        m_wahl = punkteschnittWahl(t, runde, anzahl, regelwerk);
        m_abwaegung = m_wahl.abwaegung;
        return;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(runde)];
    m_wahl = Punkteschnittwahl{m_w.mitAllen, m_w.ohne, {}, {}};
    if (m_w.gleichstandAnGrenze && m_w.mitAllen >= static_cast<int>(r.startnummern.size()) && !ajsAlleGleichstehend(r, e, m_zumFinale))
        m_wahl.alle = 0; // lehnt das Anlegen ab
}

AjsFolgerunde::Lage AjsFolgerunde::lage() const
{
    if (m_abwaegung.noetig())
        return Lage::Abwaegung;
    if (!m_w.gleichstandAnGrenze)
        return Lage::Klar;
    return m_w.wahl ? Lage::Gleichstand : Lage::AlleWeiter;
}

int AjsFolgerunde::antwort(int gewuenscht) const
{
    if (m_wahl.alle == 0 && m_wahl.ohne == 0)
        return 1;
    return gewuenscht == 1 && m_wahl.alle == 0 ? 0 : gewuenscht;
}

Rundenart AjsFolgerunde::rundenart(int paare) const
{
    const auto &runden = m_regelwerk.regeln.runden;
    const bool finale = m_eigener ? m_zumFinale : paare <= runden.endrundePaare || (m_zumFinale && m_w.wahl && paare <= runden.endrundeHoechstens);
    return finale ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
}

std::string AjsFolgerunde::vermerkAbwaegung(int n, const std::string &grund) const
{
    const Punkteschnittabwaegung &a = m_abwaegung;
    return n < a.mindest
               ? satz("AJS: %1 kommen weiter, weniger als die Hälfte (%2), Höchstzahl %3: %4", n, a.mindest, a.hoechstens, grund)
               : satz("AJS: %1 kommen weiter, mehr als die Höchstzahl %2, die Hälfte wären %3: %4", n, a.hoechstens, a.mindest, grund);
}

std::string AjsFolgerunde::vermerkAlleWeiter(int n)
{
    return satz("AJS: Gleichstand an der Grenze, alle Gleichstehenden kommen weiter (%1 Paare, HB 3.11)", n);
}

std::string AjsFolgerunde::vermerkGleichstand(int n, bool alle)
{
    return alle ? satz("AJS: Gleichstand an der Grenze, alle Gleichstehenden kommen weiter (%1 Paare)", n)
                : satz("AJS: Gleichstand an der Grenze, keines der gleichstehenden Paare kommt weiter (%1 Paare)", n);
}

int redanceGrenze(const Turnier &t, int runde, const Regelwerk &regelwerk, int weiter)
{
    if (const Phase *p = punkteschnittphase(t, runde, regelwerk); p && p->auswahl)
        for (const auto &[name, wert] : p->auswahl->parameter)
            if (name == "uebrige")
                weiter += std::atoi(wert.c_str());
    return weiter;
}

} // namespace tz
