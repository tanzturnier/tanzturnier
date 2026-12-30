// Vorläufige Sperre eines Starters (additiv 2026-12-29): Er verschwindet überall, wo Zuschauer oder Medien
// hinsehen, und tanzt nicht weiter. Gelöscht wird nichts; die Rücknahme stellt alles wieder her.
// Der Grund wird nirgends gespeichert.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"

#include <optional>
#include <string>
#include <vector>

namespace tz {

struct Regelwerk;

inline bool istGesperrt(const Starter &s) { return s.gesperrt; }
bool istGesperrt(const Veranstaltung &v, int starterId);
bool hatGesperrte(const Veranstaltung &v);

// Andere Starter, in denen dieselbe Person tanzt (Solo, anderer Partner, Formation). Die Sperre gilt
// nur für den einen Eintrag; die Oberfläche weist auf die übrigen hin.
std::vector<int> weitereStarterDerPersonen(const Veranstaltung &v, int starterId);

// Beim Anlegen der ersten Runde zählen Gesperrte nicht mit, denn Rundenart und Kreuzvorgabe folgen aus der Zahl der
// tanzenden Paare (TSO F I 6.5.4.6). `t` ist eine Kopie: Wer in die erste Runde käme, gilt darin als fehlend. Paare
// mit Freilos oder Sternchen bleiben gezählt, sie steigen später ein und treten dort nicht an (gleicheSperrenAb).
void lasseGesperrteAus(const Veranstaltung &v, Turnier &t, bool nurAnwesende, const Regelwerk &regeln);
// legeErsteRundeAn ohne die Gesperrten; ihre Anwesenheit bleibt, wie sie ist.
bool legeErsteRundeOhneGesperrteAn(const Veranstaltung &v, Turnier &t, bool nurAnwesende, const Regelwerk &regeln,
                                   std::string *fehler = nullptr, int manuelleKreuzvorgabe = 0, const std::string &option = {});

struct Sperrabgleich {
    std::vector<int> herausgenommen; // Startnummern
    std::vector<int> wiederDabei;
    bool leer() const { return herausgenommen.empty() && wiederDabei.empty(); }
};
// Bringt die noch nicht begonnenen Runden des Turniers mit den Sperren in Einklang: Gesperrte treten nicht an
// (Rundenausfall::sperre, mit Platz in der Auslosung), nach der Rücknahme sind sie wieder dabei. Begonnene Runden
// und erfasste Wertungen bleiben unberührt. Beliebig oft aufrufbar; schreibt je Änderung einen Vermerk.
Sperrabgleich gleicheSperrenAb(const Veranstaltung &v, Turnier &t, const std::string &jetzt);

// Vermerk für den Turnierbericht, auch wenn sich kein Feld ändert. Ohne Grund: Den hält das Programm nirgends fest.
void vermerkeSperre(Turnier &t, int startnummer, bool gesperrt, const std::string &jetzt);

// Die Veranstaltung, wie die Öffentlichkeit sie sehen darf: ohne gesperrte Starter. Jede Ausgabe nach
// draußen (Webseiten, Saalmonitor, Web-Schnittstelle, Ergebnisdaten, TV-Export, Videoausgabe) beginnt hiermit.
//
// Die Plätze der übrigen bleiben richtig: Runden und Turniere der Fassung verweisen auf das volle Original
// (`voll`), die Auswertungen des Kerns rechnen damit und lassen die Gesperrten erst im Ergebnis weg. Ihr Platz
// bleibt als Lücke. Ohne Sperre wird nichts kopiert. `v` muss länger leben als dieses Objekt.
class OeffentlicheFassung {
public:
    explicit OeffentlicheFassung(const Veranstaltung &v);
    OeffentlicheFassung(const OeffentlicheFassung &) = delete;
    OeffentlicheFassung &operator=(const OeffentlicheFassung &) = delete;
    const Veranstaltung &v() const { return m_kopie ? *m_kopie : m_v; }
    // Dasselbe Turnier in dieser Fassung (Turniere fallen nie weg).
    const Turnier &turnier(const Turnier &t) const;

private:
    const Veranstaltung &m_v;
    std::optional<Veranstaltung> m_kopie;
};

// Für die Auswertungen: Zeilen der Gesperrten aus dem Ergebnis nach `verborgen`; Hinweise (nennen Nummern) entfallen.
Gesamtergebnis ohneVerborgene(Gesamtergebnis g, const Turnier &t);
// Umkehrung, für Teilergebnisse mit neu gezählten Plätzen.
Gesamtergebnis mitVerborgenen(Gesamtergebnis g);
// Steht der i-te Starter des vollen Feldes auch in `r`?
inline bool stehtImFeld(const Runde &r, std::size_t i)
{
    const int nr = r.voll->startnummern[i];
    for (int n : r.startnummern)
        if (n == nr)
            return true;
    return false;
}
// Entfernt aus einer Liste, die wie das volle Feld sortiert ist, was in `r` nicht steht.
template <class T> void nurImFeld(std::vector<T> &l, const Runde &r)
{
    std::vector<T> neu;
    for (std::size_t i = 0; i < l.size() && i < r.voll->startnummern.size(); ++i)
        if (stehtImFeld(r, i))
            neu.push_back(std::move(l[i]));
    l = std::move(neu);
}

} // namespace tz
