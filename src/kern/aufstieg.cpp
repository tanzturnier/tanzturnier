#include "aufstieg.h"
#include "kern/satz.h"

#include <algorithm>

namespace tz {

std::string Aufstiegstabelle::naechsteKlasse(const std::string &k) const
{
    for (std::size_t i = 0; i + 1 < klassenfolge.size(); ++i)
        if (klassenfolge[i] == k)
            return klassenfolge[i + 1];
    return {};
}

const Aufstiegsregel *Aufstiegstabelle::regel(const std::string &gruppe, const std::string &art,
                                              const std::string &klasse) const
{
    const std::string ziel = naechsteKlasse(klasse);
    if (ziel.empty())
        return nullptr;
    for (const auto &r : regeln)
        if (r.startgruppe == gruppe && r.turnierart == art && r.inKlasse == ziel)
            return &r;
    return nullptr;
}

int Aufstiegstabelle::turnierrang(const std::string &form) const
{
    if (std::find(ersterOrdnung.begin(), ersterOrdnung.end(), form) != ersterOrdnung.end())
        return 1;
    if (std::find(zweiterOrdnung.begin(), zweiterOrdnung.end(), form) != zweiterOrdnung.end())
        return 2;
    return 0;
}

namespace {
std::string normal(const std::string &s)
{
    std::string n;
    for (char c : s) {
        if (c == '.' || c == ' ' || c == '-' || c == '_')
            continue;
        n += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    return n;
}
} // namespace

static std::string mitZiffer(const std::string &name, const std::string &rest)
{
    static const char *roemisch[] = {"i", "ii", "iii", "iv", "v"};
    static const char *ziffer[] = {"1", "2", "3", "4", "5"};
    static const char *gross[] = {"I", "II", "III", "IV", "V"};
    if (rest.empty())
        return name == "Hauptgruppe" ? name : std::string();
    const int hoechstens = name == "Hauptgruppe" || name == "Junioren" ? 2 : 5;
    for (int i = 0; i < hoechstens; ++i)
        if (rest == roemisch[i] || rest == ziffer[i])
            return name + " " + gross[i];
    return {};
}

std::string aufstiegsStartgruppe(const std::string &gruppe)
{
    const std::string n = normal(gruppe);
    struct Paar { const char *vorne; const char *name; };
    // Längere Präfixe zuerst; die römische Ziffer am Ende entscheidet.
    static const Paar praefixe[] = {{"hauptgruppe", "Hauptgruppe"}, {"hgr", "Hauptgruppe"}, {"hg", "Hauptgruppe"},
                                    {"senioren", "Senioren"},       {"sen", "Senioren"},    {"s", "Senioren"},
                                    {"junioren", "Junioren"},       {"jun", "Junioren"},    {"jugend", "Jugend"},
                                    {"jug", "Jugend"},              {"kinder", "Kinder"},   {"kin", "Kinder"},
                                    {"kind", "Kinder"}};
    for (const Paar &p : praefixe) {
        const std::string v = p.vorne;
        if (n.rfind(v, 0) != 0)
            continue;
        const std::string rest = n.substr(v.size());
        const std::string name = p.name;
        if (name == "Jugend")
            return rest.empty() ? name : std::string();
        if (name == "Kinder") // F I 1.7: Kinder I und II zusammen
            return rest.empty() || rest == "i" || rest == "ii" || rest == "i/ii" || rest == "1" || rest == "2"
                       ? name
                       : std::string();
        return mitZiffer(name, rest);
    }
    return {};
}

std::string aufstiegsTurnierart(const std::string &art)
{
    const std::string n = normal(art);
    if (n == "standard" || n == "std" || n == "st")
        return "Standard";
    if (n == "latein" || n == "lat" || n == "la")
        return "Latein";
    return {};
}

namespace {

// 7.1.5: geschlagen und nicht platzgleich = Platz beginnt hinter meinem Bereich.
int geschlagenePaare(const std::vector<Aufstiegseingabe> &paare, const Aufstiegseingabe &p)
{
    return static_cast<int>(std::count_if(paare.begin(), paare.end(), [&](const Aufstiegseingabe &q) {
        return !q.disqualifiziert && !q.platz.ohnePlatz() && q.platz.von > p.platz.bis;
    }));
}

// Platzierung und Aufstieg nach der Regel der Klasse
void rechneNachRegel(Aufstiegszeile &z, const Aufstiegseingabe &p, const Aufstiegsregel &regel)
{
    z.platzierung = p.platz.von <= regel.bisPlatz; // 7.1.2: besserer Platz zählt
    if (!p.bisherigePunkte || !p.bisherigePlatzierungen) {
        z.hinweis = satz("Startbuchstand fehlt: Aufstieg nicht berechenbar");
        return;
    }
    const bool punkteOk = *p.bisherigePunkte + z.punkte >= regel.punkte;
    const bool plaetzeOk = *p.bisherigePlatzierungen + (z.platzierung ? 1 : 0) >= regel.platzierungen;
    z.aufstieg = punkteOk && plaetzeOk ? Dreiwert::Ja : Dreiwert::Nein;
}

} // namespace

std::vector<Aufstiegszeile> berechneAufstieg(const Aufstiegsturnier &t,
                                             const std::vector<Aufstiegseingabe> &paare,
                                             const Aufstiegstabelle &tab)
{
    std::vector<Aufstiegszeile> zeilen;
    const Aufstiegsregel *regel = tab.regel(t.startgruppe, t.turnierart, t.startklasse);
    const bool ohnePunkte = std::find(tab.klassenOhnePunkte.begin(), tab.klassenOhnePunkte.end(),
                                      t.startklasse)
                            != tab.klassenOhnePunkte.end();

    for (const auto &p : paare) {
        Aufstiegszeile &z = zeilen.emplace_back();
        z.startnummer = p.startnummer;
        z.platz = p.platz;
        if (!t.ersterOrdnung) {
            z.aufstieg = Dreiwert::Nein;
            z.hinweis = satz("Kein Turnier I. Ordnung: keine Aufstiegspunkte und -plätze (TSO F I 7.1.1)");
            continue;
        }
        if (p.disqualifiziert || p.platz.ohnePlatz()) {
            z.aufstieg = Dreiwert::Nein;
            z.hinweis = p.disqualifiziert ? satz("Disqualifiziert: keine Punkte, keine Platzierung (C 19.1)")
                                          : satz("Ohne Platz");
            continue;
        }
        if (!ohnePunkte)
            z.punkte = std::min(geschlagenePaare(paare, p), tab.punkteHoechstens);
        if (regel) {
            rechneNachRegel(z, p, *regel);
        } else if (ohnePunkte) {
            z.hinweis = satz("Sonderklasse: keine Aufstiegspunkte (TSO F I 7.1.5)");
            z.aufstieg = Dreiwert::Nein;
        } else {
            z.hinweis = satz("Keine Aufstiegsregel für %1 %2 %3 in der Tabelle: Platzierung/Aufstieg nicht berechenbar",
                             t.startgruppe, t.turnierart, t.startklasse);
        }
    }
    return zeilen;
}

Dreiwert aufstiegsgrenzeErreicht(int punkte, int platzierungen, int grenzePunkte, int grenzePlatzierungen)
{
    if (grenzePunkte <= 0 && grenzePlatzierungen <= 0)
        return Dreiwert::Unbekannt;
    if ((grenzePunkte > 0 && punkte < 0) || (grenzePlatzierungen > 0 && platzierungen < 0))
        return Dreiwert::Unbekannt;
    const bool punkteOk = grenzePunkte <= 0 || punkte >= grenzePunkte;
    const bool plaetzeOk = grenzePlatzierungen <= 0 || platzierungen >= grenzePlatzierungen;
    return punkteOk && plaetzeOk ? Dreiwert::Ja : Dreiwert::Nein;
}

std::vector<Aufstiegseingabe> aufstiegseingaben(const Gesamtergebnis &g)
{
    std::vector<Aufstiegseingabe> e;
    for (const auto &z : g.zeilen) {
        Aufstiegseingabe a;
        a.startnummer = z.startnummer;
        a.platz = z.platz;
        a.disqualifiziert = z.status == Ergebnisstatus::Disqualifiziert;
        e.push_back(a);
    }
    return e;
}

} // namespace tz
