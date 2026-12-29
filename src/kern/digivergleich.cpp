#include "kern/digivergleich.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

namespace tz {

namespace {

int stelle(const std::vector<int> &v, int x)
{
    const auto it = std::find(v.begin(), v.end(), x);
    return it == v.end() ? -1 : static_cast<int>(it - v.begin());
}

bool enthaelt(const std::vector<int> &v, int x) { return stelle(v, x) >= 0; }

// Wert des Bogens für den i-ten Starter; `tanz` ist der Index in der Runde.
DigiWert wertAn(const DigiAbgabe &b, int tanz, std::size_t i)
{
    const std::size_t zeile = b.tanz >= 0 ? 0 : static_cast<std::size_t>(tanz);
    DigiWert w;
    if (b.tanz >= 0)
        w.wert = -1;
    if (zeile < b.werte.size() && i < b.werte[zeile].size())
        w.wert = b.werte[zeile][i];
    if (b.tanz >= 0) {
        if (!b.werte2.empty() && i < b.werte2[0].size())
            w.wert2 = b.werte2[0][i];
        if (b.werte2.size() > 1 && i < b.werte2[1].size())
            w.wert3 = b.werte2[1][i];
        if (b.werte2.size() > 2 && i < b.werte2[2].size())
            w.wert4 = b.werte2[2][i];
        if (b.werte2.size() > 3 && i < b.werte2[3].size())
            w.wert5 = b.werte2[3][i];
    } else if (zeile < b.lifts.size()) {
        w.lift = enthaelt(b.lifts[zeile], b.startnummern[i]);
    }
    return w;
}

DigiWert rundenwert(const Turnier &t, const Runde &r, int wrId, int tanz, int starter)
{
    DigiWert w;
    const int nr = r.startnummern[static_cast<std::size_t>(starter)];
    if (istAjsRunde(r)) {
        w.wert = -1;
        if (const AjsEintrag *e = ajsWertung(r.ajs, tanz, nr, wrId)) {
            w.wert = e->wert1;
            w.wert2 = e->wert2;
            w.wert3 = e->wert3;
            w.wert4 = e->wert4;
            w.wert5 = e->wert5;
        }
        return w;
    }
    const int j = stelle(effektiveWertungsrichter(t, r), wrId);
    const auto d = static_cast<std::size_t>(tanz), s = static_cast<std::size_t>(starter);
    if (j >= 0 && d < r.wertungen.size() && s < r.wertungen[d].size() && static_cast<std::size_t>(j) < r.wertungen[d][s].size())
        w.wert = r.wertungen[d][s][static_cast<std::size_t>(j)];
    w.lift = feldIstLift(t, r, tanz, starter, j);
    return w;
}

// Ausgefallene werden bei absoluter Wertung nicht übernommen: kein Unterschied.
bool faelltAus(const Runde &r, int tanz, int nr)
{
    return istAjsRunde(r) && std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &a) {
               return a.startnummer == nr && a.abTanz <= tanz;
           });
}

using Schluessel = std::pair<int, int>; // Wertungsrichter, Tanz

} // namespace

int DigiRundenvergleich::anzahl(Bogenvergleich b) const
{
    return static_cast<int>(std::count_if(boegen.begin(), boegen.end(), [b](const DigiBogenstand &x) { return x.stand == b; }));
}

int DigiRundenvergleich::abweichungen() const
{
    int n = 0;
    for (const DigiBogenstand &b : boegen)
        n += static_cast<int>(b.abweichungen.size());
    return n;
}

std::optional<DigiWert> bogenwert(const DigiAbgabe &b, int tanz, int startnummer)
{
    const int i = stelle(b.startnummern, startnummer);
    if (i < 0 || tanz < 0 || tanz >= static_cast<int>(b.taenze.size()) || (b.tanz >= 0 && b.tanz != tanz))
        return {};
    return wertAn(b, tanz, static_cast<std::size_t>(i));
}

// Liegt das Ereignis nach der Abgabe?
static bool danach(const DigiEreignis &e, const DigiAbgabe &a) { return e.nr && a.nr ? e.nr > a.nr : e.ms >= a.ms; }

bool bogenVergleichbar(const Turnier &t, const Runde &r, const DigiAbgabe &b)
{
    return enthaelt(effektiveWertungsrichter(t, r), b.wertungsrichterId) && effektiveTaenze(t, r) == b.taenze
           && istAjsRunde(r) == (b.tanz >= 0) && b.tanz < static_cast<int>(b.taenze.size()) && r.eingabeart == Eingabeart::Einzelkreuze;
}

bool wertungVorhanden(const Turnier &t, const Runde &r, int wrId, int tanz)
{
    if (istAjsRunde(r))
        return std::any_of(r.ajs.wertungen.begin(), r.ajs.wertungen.end(), [&](const AjsEintrag &e) {
            return e.wertungsrichterId == wrId && (tanz < 0 || e.tanz == tanz) && (e.wert1 >= 0 || e.wert2 >= 0);
        });
    if (enthaelt(r.erfassteZettel, wrId)
        || std::any_of(r.lifts.begin(), r.lifts.end(), [&](const Liftwertung &l) { return l.wertungsrichterId == wrId; }))
        return true;
    const int j = stelle(effektiveWertungsrichter(t, r), wrId);
    if (j < 0)
        return false;
    for (const auto &d : r.wertungen)
        for (const auto &s : d)
            if (static_cast<std::size_t>(j) < s.size() && s[static_cast<std::size_t>(j)] != 0)
                return true;
    // Kreuzsummen nennen den Wertungsrichter nur auf dem Summenzettel; sonst zählt, was für die Runde da ist.
    return r.eingabeart == Eingabeart::Kreuzsumme
           && std::any_of(r.kreuzsummen.begin(), r.kreuzsummen.end(), [](int x) { return x >= 0; });
}

std::vector<DigiZelle> bogenGegenRunde(const Turnier &t, const Runde &r, const DigiAbgabe &b)
{
    std::vector<DigiZelle> l;
    const int taenze = static_cast<int>(b.taenze.size());
    for (int d = b.tanz >= 0 ? b.tanz : 0; d < (b.tanz >= 0 ? b.tanz + 1 : taenze); ++d)
        for (std::size_t i = 0; i < b.startnummern.size(); ++i) {
            const int nr = b.startnummern[i], s = stelle(r.startnummern, nr);
            if (s < 0 || faelltAus(r, d, nr))
                continue;
            const DigiZelle z{d, nr, wertAn(b, d, i), rundenwert(t, r, b.wertungsrichterId, d, s)};
            if (z.alt != z.neu)
                l.push_back(z);
        }
    return l;
}

std::vector<DigiRundenvergleich> vergleicheDigital(const Turnier &t, const DigiVergleichsdaten &daten)
{
    std::vector<DigiRundenvergleich> alle;
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        DigiRundenvergleich v;
        v.runde = ri;
        std::map<Schluessel, const DigiAbgabe *> letzte;
        for (const DigiAbgabe &a : daten.abgaben)
            if (a.runde == ri)
                letzte[{a.wertungsrichterId, a.tanz}] = &a;
        const bool ajs = istAjsRunde(r);
        const auto &gericht = effektiveWertungsrichter(t, r);
        const int taenze = static_cast<int>(effektiveTaenze(t, r).size());

        // Reihenfolge des Wertungsgerichts, dahinter Bögen von anderen (ersetzt, ausgefallen).
        std::vector<Schluessel> folge;
        for (int wr : gericht)
            for (int d = ajs ? 0 : -1; d < (ajs ? taenze : 0); ++d)
                folge.emplace_back(wr, d);
        for (const auto &[k, a] : letzte)
            if (std::find(folge.begin(), folge.end(), k) == folge.end())
                folge.push_back(k);

        for (const Schluessel &k : folge) {
            const auto [wr, tanz] = k;
            DigiBogenstand b;
            b.wertungsrichterId = wr;
            b.tanz = tanz;
            const auto it = letzte.find(k);
            const DigiAbgabe *a = it == letzte.end() ? nullptr : it->second;
            const bool wertung = wertungVorhanden(t, r, wr, tanz);
            // Seit der letzten Abgabe zur Korrektur geöffnet?
            const DigiEreignis *offen = nullptr;
            for (const DigiEreignis &e : daten.ereignisse)
                if (a && e.art == DigiEreignis::Art::Entsperrt && e.runde == ri && e.wertungsrichterId == wr && e.tanz == tanz && danach(e, *a))
                    offen = &e;
            // Den ganzen Zettel am Turnierrechner gelöscht: eine Änderung wie jede andere.
            const bool geloescht = a && std::any_of(daten.ereignisse.begin(), daten.ereignisse.end(), [&](const DigiEreignis &e) {
                return e.art == DigiEreignis::Art::Handaenderung && e.runde == ri && e.wertungsrichterId == wr && e.tanz == tanz && danach(e, *a);
            });
            if (ajs && enthaelt(gericht, wr) && ajsAusgefallen(r.ajs, wr) && (a || wertung || !letzte.empty())) {
                b.stand = Bogenvergleich::Ausgefallen;
            } else if (!a) {
                // „Vom Papier“ nur, wenn das Protokoll eine Abgabe ausschließt.
                const bool lueckenlos = daten.protokollOk && !daten.pruefung.empty() && !letzte.empty();
                b.stand = !wertung ? Bogenvergleich::Offen
                          : r.eingabe == Eingabeweg::Digital && !lueckenlos ? Bogenvergleich::KeineDigiDaten : Bogenvergleich::Papier;
            } else if (!enthaelt(gericht, wr)) {
                b.stand = Bogenvergleich::NichtImGericht;
            } else if (!bogenVergleichbar(t, r, *a)) {
                b.stand = Bogenvergleich::NichtVergleichbar;
            } else if (!wertung && (offen || !geloescht)) {
                b.stand = offen ? Bogenvergleich::KorrekturOffen : Bogenvergleich::WertungFehlt;
            } else if (r.eingabe == Eingabeweg::Papier || (!a->uebernommen && !offen)) {
                b.stand = Bogenvergleich::NichtUebernommen;
            } else {
                for (int nr : a->startnummern)
                    if (!enthaelt(r.startnummern, nr))
                        b.nurAufBogen.push_back(nr);
                for (int nr : r.startnummern)
                    if (!enthaelt(a->startnummern, nr))
                        b.nurInRunde.push_back(nr);
                for (const DigiZelle &z : bogenGegenRunde(t, r, *a)) {
                    DigiAbweichung x;
                    x.zelle = z;
                    if (offen) {
                        x.ms = offen->ms;
                        x.wer = offen->wer;
                        x.grund = offen->grund;
                        x.nachEntsperren = true;
                    }
                    for (const DigiEreignis &e : daten.ereignisse)
                        if (e.art == DigiEreignis::Art::Handaenderung && e.runde == ri && e.wertungsrichterId == wr && e.tanz == tanz
                            && danach(e, *a) && std::any_of(e.zellen.begin(), e.zellen.end(), [&](const DigiZelle &y) {
                                   return y.tanz == z.tanz && y.startnummer == z.startnummer && y.neu == z.neu;
                               })) {
                            x.ms = e.ms;
                            x.wer = e.wer;
                            x.grund = e.grund;
                            x.beimLaden = e.beimLaden;
                            x.nachEntsperren = false;
                        }
                    b.abweichungen.push_back(std::move(x));
                }
                b.stand = !b.abweichungen.empty() ? Bogenvergleich::Abweichend
                          : b.nurAufBogen.empty() && b.nurInRunde.empty() ? Bogenvergleich::Gleich : Bogenvergleich::Teilweise;
            }
            v.boegen.push_back(std::move(b));
        }

        for (const DigiEreignis &e : daten.ereignisse) {
            if (e.runde != ri)
                continue;
            const DigiAbgabe *vorher = nullptr, *nachher = nullptr;
            for (const DigiAbgabe &a : daten.abgaben) {
                if (a.runde != ri || a.wertungsrichterId != e.wertungsrichterId || a.tanz != e.tanz)
                    continue;
                if (danach(e, a))
                    vorher = &a;
                else if (!nachher)
                    nachher = &a;
            }
            if (e.art == DigiEreignis::Art::Entsperrt) {
                DigiKorrektur k{e.wertungsrichterId, e.tanz, e.ms, nachher ? nachher->ms : 0, e.wer, e.grund, {}, vorher && nachher && vorher->punkte != nachher->punkte};
                if (vorher && nachher && vorher->taenze == nachher->taenze)
                    for (std::size_t i = 0; i < nachher->startnummern.size(); ++i) {
                        const int s = stelle(vorher->startnummern, nachher->startnummern[i]);
                        for (int d = e.tanz >= 0 ? e.tanz : 0; d < (e.tanz >= 0 ? e.tanz + 1 : static_cast<int>(nachher->taenze.size())); ++d) {
                            const DigiWert leer{e.tanz >= 0 ? -1 : 0, -1, false};
                            const DigiZelle z{d, nachher->startnummern[i], s < 0 ? leer : wertAn(*vorher, d, static_cast<std::size_t>(s)),
                                              wertAn(*nachher, d, i)};
                            if (z.alt != z.neu)
                                k.zellen.push_back(z);
                        }
                    }
                std::stable_sort(k.zellen.begin(), k.zellen.end(), [](const DigiZelle &x, const DigiZelle &y) { return x.tanz < y.tanz; });
                v.korrekturen.push_back(std::move(k));
            }
        }

        // Was am Turnierrechner geändert wurde und nicht mehr gilt, soll nicht spurlos aus dem Bericht fallen.
        for (const DigiEreignis &e : daten.ereignisse) {
            if (e.art != DigiEreignis::Art::Handaenderung || e.runde != ri)
                continue;
            const auto it = letzte.find({e.wertungsrichterId, e.tanz});
            const auto b = std::find_if(v.boegen.begin(), v.boegen.end(), [&](const DigiBogenstand &x) {
                return x.wertungsrichterId == e.wertungsrichterId && x.tanz == e.tanz;
            });
            if (it == letzte.end())
                continue;
            if (!danach(e, *it->second)) { // danach neu abgegeben
                v.zurueckgenommen.push_back(e);
                continue;
            }
            if (b == v.boegen.end() || (!b->verglichen() && b->stand != Bogenvergleich::Teilweise)) {
                v.zurueckgenommen.push_back(e); // z. B. danach zur Korrektur geöffnet
                continue;
            }
            DigiEreignis nur = e;
            nur.zellen.clear();
            for (const DigiZelle &z : e.zellen) {
                const int i = stelle(it->second->startnummern, z.startnummer);
                const bool weichtAb = std::any_of(b->abweichungen.begin(), b->abweichungen.end(), [&](const DigiAbweichung &x) {
                    return x.zelle.tanz == z.tanz && x.zelle.startnummer == z.startnummer;
                });
                if (i >= 0 && !weichtAb && z.neu == wertAn(*it->second, z.tanz, static_cast<std::size_t>(i)))
                    nur.zellen.push_back(z);
            }
            if (!nur.zellen.empty())
                v.zurueckgenommen.push_back(std::move(nur));
        }
        alle.push_back(std::move(v));
    }
    return alle;
}

} // namespace tz
