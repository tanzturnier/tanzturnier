#include "stammdaten.h"
#include "kern/satz.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"

#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/engine.h"
#include "kern/zeitplan.h"

#include <algorithm>
#include <map>

namespace tz {

namespace {

template <typename T>
T *findeId(std::vector<T> &liste, int id)
{
    for (auto &e : liste)
        if (e.id == id)
            return &e;
    return nullptr;
}

template <typename T>
const T *findeId(const std::vector<T> &liste, int id)
{
    for (const auto &e : liste)
        if (e.id == id)
            return &e;
    return nullptr;
}

std::string personText(const Person &p)
{
    if (p.vorname.empty())
        return p.nachname;
    if (p.nachname.empty())
        return p.vorname;
    return p.vorname + ' ' + p.nachname;
}

void ersetzeInRunden(Turnier &t, int alt, int neu)
{
    if (alt == neu)
        return;
    for (Runde &r : t.runden) {
        std::replace(r.startnummern.begin(), r.startnummern.end(), alt, neu);
        // Die gespeicherte Auslosung trägt dieselben Nummern.
        for (auto &tanz : r.auslosung.gruppen)
            for (auto &gruppe : tanz)
                std::replace(gruppe.begin(), gruppe.end(), alt, neu);
        for (auto &a : r.ausfaelle)
            a.startnummer = a.startnummer == alt ? neu : a.startnummer;
        for (auto &l : r.lifts)
            l.startnummer = l.startnummer == alt ? neu : l.startnummer;
    }
    for (Stichrunde &s : t.stichrunden)
        std::replace(s.startnummern.begin(), s.startnummern.end(), alt, neu);
}

// Ordnet die Einträge einer Achse nach `neu` um; `alt` ist die bisherige
// Reihenfolge der Schlüssel. Unbekannte neue Schlüssel werden leer.
template <typename Schluessel, typename Wert>
std::vector<Wert> umordnen(std::vector<Wert> &werte, const std::vector<Schluessel> &alt,
                           const std::vector<Schluessel> &neu)
{
    std::vector<Wert> ergebnis(neu.size());
    for (size_t i = 0; i < neu.size(); ++i) {
        const auto it = std::find(alt.begin(), alt.end(), neu[i]);
        const auto ai = static_cast<size_t>(it - alt.begin());
        if (it != alt.end() && ai < werte.size())
            ergebnis[i] = std::move(werte[ai]);
    }
    return ergebnis;
}

} // namespace

std::string grundsprache(const Veranstaltung &v)
{
    return std::any_of(v.turniere.begin(), v.turniere.end(),
                       [](const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF; })
        ? "en"
        : "de";
}

std::string spracheDerNation(const std::string &nation)
{
    // Nur ASCII klein; „Ö“ steht in beiden Schreibweisen in der Liste.
    std::string n;
    for (char c : nation)
        n += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    const auto anfang = n.find_first_not_of(" \t");
    if (anfang == std::string::npos)
        return {};
    n = n.substr(anfang, n.find_last_not_of(" \t") - anfang + 1);
    for (const char *x : {"ger", "de", "deu", "deutschland", "germany", "aut", "at", "österreich", "Österreich", "oesterreich",
                          "austria", "sui", "ch", "che", "schweiz", "switzerland", "lie", "li", "liechtenstein"})
        if (n == x)
            return "de";
    return "en";
}

std::string spracheDesWertungsrichters(const Veranstaltung &v, const Wertungsrichter &w)
{
    if (!w.sprache.empty())
        return w.sprache;
    if (const std::string s = spracheDerNation(w.verein.nation); !s.empty())
        return s;
    return w.verein.ltv.empty() ? grundsprache(v) : "de";
}

Starter *findeStarter(Veranstaltung &v, int id) { return findeId(v.starter, id); }
const Starter *findeStarter(const Veranstaltung &v, int id) { return findeId(v.starter, id); }
Wertungsrichter *findeWertungsrichter(Veranstaltung &v, int id) { return findeId(v.wertungsrichter, id); }
const Wertungsrichter *findeWertungsrichter(const Veranstaltung &v, int id)
{
    return findeId(v.wertungsrichter, id);
}
const Funktionaer *findeFunktionaer(const Veranstaltung &v, int id) { return findeId(v.funktionaere, id); }
const Flaeche *findeFlaeche(const Veranstaltung &v, int id) { return findeId(v.flaechen, id); }

Meldung *findeMeldung(Turnier &t, int startnummer)
{
    for (auto &m : t.meldungen)
        if (m.startnummer == startnummer)
            return &m;
    return nullptr;
}
const Meldung *findeMeldung(const Turnier &t, int startnummer)
{
    return findeMeldung(const_cast<Turnier &>(t), startnummer);
}
Meldung *meldungVon(Turnier &t, int starterId)
{
    for (auto &m : t.meldungen)
        if (m.starterId == starterId)
            return &m;
    return nullptr;
}
const Meldung *meldungVon(const Turnier &t, int starterId)
{
    return meldungVon(const_cast<Turnier &>(t), starterId);
}

const Starter *starterMitNummer(const Veranstaltung &v, const Turnier &t, int startnummer)
{
    const Meldung *m = findeMeldung(t, startnummer);
    return m ? findeStarter(v, m->starterId) : nullptr;
}

const std::vector<std::string> &effektiveTaenze(const Turnier &t, const Runde &r)
{
    return r.taenze.empty() ? t.taenze : r.taenze;
}

const std::vector<int> &effektiveWertungsrichter(const Turnier &t, const Runde &r)
{
    return r.wertungsrichterIds.empty() ? t.wertungsrichterIds : r.wertungsrichterIds;
}

std::string anzeigename(const Starter &s)
{
    if (s.art == StarterArt::Team && !s.teamname.empty())
        return s.teamname;
    const std::string a = personText(s.partner);
    const std::string b = s.art == StarterArt::Einzel ? std::string() : personText(s.partnerin);
    if (b.empty())
        return a;
    if (a.empty())
        return b;
    return a + " / " + b;
}

bool startet(const Meldung &m)
{
    return m.status != Meldestatus::Abgemeldet && m.anwesenheit != Anwesenheit::FehltEntschuldigt
           && m.anwesenheit != Anwesenheit::FehltUnentschuldigt;
}

// --- Startnummern -----------------------------------------------------------

bool startnummerFrei(const Veranstaltung &v, const Turnier &t, int nummer, int starterId)
{
    if (nummer <= 0)
        return false;
    for (const Meldung &m : t.meldungen)
        if (m.startnummer == nummer && m.starterId != starterId)
            return false;
    if (v.startnummernModus == StartnummernModus::JeTurnier)
        return true;
    for (const Turnier &x : v.turniere)
        for (const Meldung &m : x.meldungen)
            if (m.startnummer == nummer && m.starterId != starterId)
                return false;
    for (const Starter &s : v.starter)
        if (s.globaleNummer == nummer && s.id != starterId)
            return false;
    return true;
}

int naechsteStartnummer(const Veranstaltung &v, const Turnier &t, int starterId)
{
    if (const Meldung *m = meldungVon(t, starterId); m && m->startnummer > 0)
        return m->startnummer;
    int hoechste = 0;
    if (v.startnummernModus == StartnummernModus::JeTurnier) {
        for (const Meldung &m : t.meldungen)
            hoechste = std::max(hoechste, m.startnummer);
        return hoechste + 1;
    }
    if (const Starter *s = findeStarter(v, starterId);
        s && s->globaleNummer > 0 && startnummerFrei(v, t, s->globaleNummer, starterId))
        return s->globaleNummer;
    for (const Turnier &x : v.turniere)
        for (const Meldung &m : x.meldungen) {
            if (m.starterId == starterId && m.startnummer > 0 && startnummerFrei(v, t, m.startnummer, starterId))
                return m.startnummer;
            hoechste = std::max(hoechste, m.startnummer);
        }
    for (const Starter &s : v.starter)
        hoechste = std::max(hoechste, s.globaleNummer);
    return hoechste + 1;
}

Meldung &melde(Veranstaltung &v, Turnier &t, int starterId)
{
    if (Meldung *m = meldungVon(t, starterId))
        return *m;
    Meldung m;
    m.starterId = starterId;
    m.startnummer = naechsteStartnummer(v, t, starterId);
    if (v.startnummernModus == StartnummernModus::Einheitlich)
        if (Starter *s = findeStarter(v, starterId); s && s->globaleNummer == 0)
            s->globaleNummer = m.startnummer;
    t.meldungen.push_back(m);
    return t.meldungen.back();
}

bool setzeStartnummer(Veranstaltung &v, Turnier &t, int starterId, int nummer)
{
    if (!startnummerFrei(v, t, nummer, starterId))
        return false;
    if (v.startnummernModus == StartnummernModus::JeTurnier) {
        if (Meldung *m = meldungVon(t, starterId)) {
            ersetzeInRunden(t, m->startnummer, nummer);
            m->startnummer = nummer;
        }
        return true;
    }
    for (Turnier &x : v.turniere)
        if (Meldung *m = meldungVon(x, starterId)) {
            ersetzeInRunden(x, m->startnummer, nummer);
            m->startnummer = nummer;
        }
    if (Starter *s = findeStarter(v, starterId))
        s->globaleNummer = nummer;
    return true;
}

void entferneMeldung(Turnier &t, int starterId)
{
    const auto it = std::find_if(t.meldungen.begin(), t.meldungen.end(),
                                 [&](const Meldung &m) { return m.starterId == starterId; });
    if (it == t.meldungen.end())
        return;
    const int nummer = it->startnummer;
    t.meldungen.erase(it);
    for (Runde &r : t.runden) {
        const auto p = std::find(r.startnummern.begin(), r.startnummern.end(), nummer);
        if (p == r.startnummern.end())
            continue;
        const auto i = p - r.startnummern.begin();
        r.startnummern.erase(p);
        gibPhaseFrei(r); // Starterfeld geändert: neu ableiten (Regel-Engine Schritt 6)
        for (auto &tanz : r.wertungen)
            if (i < static_cast<std::ptrdiff_t>(tanz.size()))
                tanz.erase(tanz.begin() + i);
        if (i < static_cast<std::ptrdiff_t>(r.kreuzsummen.size()))
            r.kreuzsummen.erase(r.kreuzsummen.begin() + i);
        std::erase_if(r.ausfaelle, [&](const Rundenausfall &a) { return a.startnummer == nummer; });
        std::erase_if(r.lifts, [&](const Liftwertung &l) { return l.startnummer == nummer; });
    }
}

bool einheitlichMoeglich(const Veranstaltung &v)
{
    std::map<int, int> nummerVon; // starterId → Nummer
    std::map<int, int> starterMit; // Nummer → starterId
    auto pruefe = [&](int starterId, int nummer) {
        if (nummer <= 0)
            return true;
        const auto [a, neuA] = nummerVon.emplace(starterId, nummer);
        const auto [b, neuB] = starterMit.emplace(nummer, starterId);
        return a->second == nummer && b->second == starterId;
    };
    for (const Starter &s : v.starter)
        if (!pruefe(s.id, s.globaleNummer))
            return false;
    for (const Turnier &t : v.turniere)
        for (const Meldung &m : t.meldungen)
            if (!pruefe(m.starterId, m.startnummer))
                return false;
    return true;
}

void entferneStarter(Veranstaltung &v, int id)
{
    for (Turnier &t : v.turniere)
        entferneMeldung(t, id);
    v.starter.erase(std::remove_if(v.starter.begin(), v.starter.end(), [id](const Starter &s) { return s.id == id; }),
                    v.starter.end());
}

void entferneFunktionaer(Veranstaltung &v, int id)
{
    for (Turnier &t : v.turniere) {
        Rollen &r = t.rollen;
        for (int *rolle : {&r.turnierleiterId, &r.protokollId, &r.chairmanId})
            if (*rolle == id)
                *rolle = 0;
        r.beisitzerIds.erase(std::remove(r.beisitzerIds.begin(), r.beisitzerIds.end(), id), r.beisitzerIds.end());
    }
    v.funktionaere.erase(std::remove_if(v.funktionaere.begin(), v.funktionaere.end(),
                                        [id](const Funktionaer &f) { return f.id == id; }),
                         v.funktionaere.end());
}

void entferneFlaeche(Veranstaltung &v, int id)
{
    for (Turnier &t : v.turniere)
        if (t.flaecheId == id)
            t.flaecheId = 0;
    entferneFlaecheAusZeitplan(v, id);
    v.flaechen.erase(std::remove_if(v.flaechen.begin(), v.flaechen.end(), [id](const Flaeche &f) { return f.id == id; }),
                     v.flaechen.end());
}

int turniereAufFlaeche(const Veranstaltung &v, int flaecheId)
{
    return static_cast<int>(std::count_if(v.turniere.begin(), v.turniere.end(),
                                          [flaecheId](const Turnier &t) { return t.flaecheId == flaecheId; }));
}

// --- Turniere ---------------------------------------------------------------

int dupliziereTurnier(Veranstaltung &v, int index, bool mitMeldungen)
{
    if (index < 0 || index >= static_cast<int>(v.turniere.size()))
        return -1;
    Turnier kopie = v.turniere[static_cast<size_t>(index)];
    kopie.id = naechsteId(v.turniere);
    if (!kopie.titel.empty())
        kopie.titel += " (Kopie)";
    kopie.runden.clear();
    kopie.siegerehrungIst = {};
    // Die Kopie ist ein anderes Turnier: Sie darf nicht die Teilnehmer des Originals bei der WDSF ändern.
    kopie.wdsfZuordnung = {};
    kopie.ablauf.gerichtswechsel.clear();
    if (mitMeldungen) {
        for (Meldung &m : kopie.meldungen) {
            m.anwesenheit = Anwesenheit::Offen;
            m.gesetztFuerRunde = 0;
            m.wdsfTeilnehmer = 0;
        }
    } else {
        kopie.meldungen.clear();
    }
    v.turniere.insert(v.turniere.begin() + index + 1, std::move(kopie));
    return index + 1;
}

int verschiebeTurnier(Veranstaltung &v, int index, int schritte)
{
    const int n = static_cast<int>(v.turniere.size());
    if (index < 0 || index >= n)
        return index;
    const int ziel = std::clamp(index + schritte, 0, n - 1);
    if (ziel == index)
        return index;
    Turnier t = std::move(v.turniere[static_cast<size_t>(index)]);
    v.turniere.erase(v.turniere.begin() + index);
    v.turniere.insert(v.turniere.begin() + ziel, std::move(t));
    return ziel;
}

void sortiereTurniereNachBeginn(Veranstaltung &v)
{
    std::stable_sort(v.turniere.begin(), v.turniere.end(), [](const Turnier &a, const Turnier &b) {
        if (a.datum.empty() != b.datum.empty())
            return b.datum.empty(); // ohne Datum ans Ende
        if (a.datum != b.datum)
            return a.datum < b.datum;
        if (a.uhrzeit.empty() != b.uhrzeit.empty())
            return b.uhrzeit.empty();
        return a.uhrzeit < b.uhrzeit;
    });
}

void entferneTurnier(Veranstaltung &v, int index)
{
    if (index < 0 || index >= static_cast<int>(v.turniere.size()))
        return;
    entferneTurnierAusZeitplan(v, v.turniere[static_cast<size_t>(index)].id);
    v.turniere.erase(v.turniere.begin() + index);
}

const char *zustandText(Turnierzustand z)
{
    switch (z) {
    case Turnierzustand::Laeuft: return "läuft";
    case Turnierzustand::Abgeschlossen: return "abgeschlossen";
    case Turnierzustand::Ausgefallen: return "ausgefallen";
    case Turnierzustand::NichtBegonnen: break;
    }
    return "noch nicht begonnen";
}

Turnierstand turnierstand(const Turnier &t)
{
    Turnierstand st;
    // Gesetzter Zustand des geführten Ablaufs geht vor; „läuft“ wird mit dem
    // Kurzstand der Runden beschrieben.
    switch (t.ablauf.zustand) {
    case Ablaufzustand::Ausgefallen: st.zustand = Turnierzustand::Ausgefallen; return st;
    case Ablaufzustand::Abgeschlossen: st.zustand = Turnierzustand::Abgeschlossen; return st;
    case Ablaufzustand::Laeuft:
        if (t.runden.empty()) {
            st.zustand = Turnierzustand::Laeuft;
            int gemeldet = 0, anwesend = 0;
            for (const Meldung &m : t.meldungen) {
                if (m.status == Meldestatus::Abgemeldet)
                    continue;
                ++gemeldet;
                anwesend += m.anwesenheit == Anwesenheit::Anwesend ? 1 : 0;
            }
            st.kurz = satz("%1 von %2 anw.", anwesend, gemeldet);
            return st;
        }
        break;
    case Ablaufzustand::NichtBegonnen:
    case Ablaufzustand::Unbestimmt: break;
    }
    if (t.runden.empty()) {
        int gemeldet = 0, anwesend = 0;
        for (const Meldung &m : t.meldungen) {
            if (m.status == Meldestatus::Abgemeldet)
                continue;
            ++gemeldet;
            anwesend += m.anwesenheit == Anwesenheit::Anwesend ? 1 : 0;
        }
        if (anwesend > 0)
            st.kurz = satz("%1 von %2 anw.", anwesend, gemeldet);
        return st;
    }
    const Runde &r = t.runden.back();
    if (istPlatzierungsrunde(r) && !r.startnummern.empty() && !r.wertungen.empty()) {
        bool vollstaendig = true;
        for (const auto &tanz : r.wertungen)
            for (const auto &zeile : tanz) {
                vollstaendig = vollstaendig && !zeile.empty();
                for (int w : zeile)
                    vollstaendig = vollstaendig && w != 0;
            }
        if (vollstaendig && t.ablauf.zustand != Ablaufzustand::Laeuft) {
            st.zustand = Turnierzustand::Abgeschlossen;
            return st;
        }
    }
    st.zustand = Turnierzustand::Laeuft;
    // Kurzform von rundenName: „VR“, „HR“ (Hoffnungsrunde), „2. ZwR“, „VF“, „HF“, „ER“.
    std::string name = rundenName(t, static_cast<int>(t.runden.size()) - 1);
    for (const auto &[lang, kurz] : {std::pair{"Vorrunde", "VR"}, {"Hoffnungsrunde", "HR"}, {"Zwischenrunde", "ZwR"},
                                     {"Viertelfinale", "VF"}, {"Halbfinale", "HF"}, {"Endrunde", "ER"}})
        if (const auto i = name.find(lang); i != std::string::npos)
            name.replace(i, std::string(lang).size(), kurz);
    st.kurz = name + ": " + std::to_string(r.startnummern.size());
    return st;
}

const char *standText(const Turnierstand &st) { return st.endeOffen ? "fertig" : zustandText(st.zustand); }

bool endergebnisSteht(const Turnier &t) { return platzierungAusgewertet(t) && !stichrundeUmPlatzEinsOffen(t); }

Turnierstand anzeigestand(const Turnier &t)
{
    Turnierstand st = turnierstand(t);
    if (st.zustand == Turnierzustand::Laeuft && endergebnisSteht(t)) {
        st.zustand = Turnierzustand::Abgeschlossen;
        st.endeOffen = true;
        // Ob eine Stichrunde getanzt wird, entscheidet ein Mensch: Das Ergebnis steht, der Gleichstand wird genannt.
        const bool ohneStichrunde = std::none_of(t.stichrunden.begin(), t.stichrunden.end(),
                                                 [](const Stichrunde &s) { return s.zweck == Stichrundenzweck::PlatzEins; });
        const Gesamtergebnis g = ohneStichrunde ? gesamtergebnisImTurnier(t) : Gesamtergebnis{};
        const bool geteilt = std::any_of(g.zeilen.begin(), g.zeilen.end(),
                                         [](const Ergebniszeile &z) { return z.platz.von == 1 && z.platz.bis > 1; });
        st.kurz = geteilt ? "Platz 1 geteilt" : "Turnierende offen";
    }
    return st;
}

Turnierstand anzeigestand(const Veranstaltung &v, const Turnier &t)
{
    Turnierstand st = anzeigestand(t);
    // Ein ausgefallenes mitgeführtes bleibt ausgefallen, wie in zustandImAblauf.
    if (const Turnier *f = fuehrendesTurnier(v, t); f && st.zustand != Turnierzustand::Ausgefallen) {
        st = anzeigestand(*f);
        st.kurz = "kombiniert";
    }
    return st;
}

bool endergebnisFuerUnterlagen(const Turnier &t)
{
    return turnierstand(t).zustand == Turnierzustand::Abgeschlossen
           || (t.ablauf.zustand == Ablaufzustand::Laeuft && t.ablauf.schritt == Ablaufschritt::Turnierende && endergebnisSteht(t));
}

std::vector<std::pair<std::string, std::vector<int>>> turniereNachTagen(const Veranstaltung &v)
{
    auto turnierDatum = [&v](const Turnier &t) {
        if (!t.datum.empty())
            return t.datum;
        const std::string titel = t.titel;
        const size_t p1 = titel.find('.');
        const size_t p2 = p1 == std::string::npos ? std::string::npos : titel.find('.', p1 + 1);
        if (p1 == std::string::npos || p2 == std::string::npos || v.datumVon.size() < 4)
            return std::string();
        const std::string tag = titel.substr(0, p1);
        const std::string monat = titel.substr(p1 + 1, p2 - p1 - 1);
        if (tag.empty() || monat.empty())
            return std::string();
        return v.datumVon.substr(0, 4) + '-' + (monat.size() == 1 ? "0" + monat : monat) + '-'
               + (tag.size() == 1 ? "0" + tag : tag);
    };
    std::vector<int> folge(v.turniere.size());
    for (size_t i = 0; i < folge.size(); ++i)
        folge[i] = static_cast<int>(i);
    std::stable_sort(folge.begin(), folge.end(), [&](int a, int b) {
        const Turnier &x = v.turniere[static_cast<size_t>(a)];
        const Turnier &y = v.turniere[static_cast<size_t>(b)];
        const std::string datumX = turnierDatum(x);
        const std::string datumY = turnierDatum(y);
        if (datumX.empty() != datumY.empty())
            return datumY.empty();
        if (datumX != datumY)
            return datumX < datumY;
        if (x.uhrzeit.empty() || y.uhrzeit.empty())
            return false; // ohne Uhrzeit: Position entscheidet
        return x.uhrzeit < y.uhrzeit;
    });
    std::vector<std::pair<std::string, std::vector<int>>> tage;
    for (int i : folge) {
        const std::string d = turnierDatum(v.turniere[static_cast<size_t>(i)]);
        if (tage.empty() || tage.back().first != d)
            tage.push_back({d, {}});
        tage.back().second.push_back(i);
    }
    return tage;
}

bool istTurniertag(const Veranstaltung &v)
{
    return std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) {
        const Turnierzustand z = turnierstand(t).zustand;
        return z == Turnierzustand::Laeuft || z == Turnierzustand::Abgeschlossen
               || (z == Turnierzustand::NichtBegonnen
                   && std::any_of(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) {
                          return m.status != Meldestatus::Abgemeldet && m.anwesenheit == Anwesenheit::Anwesend;
                      }));
    });
}

Turnierzustand zustandImAblauf(const Veranstaltung &v, const Turnier &t)
{
    const Turnierzustand z = anzeigestand(t).zustand;
    if (z == Turnierzustand::Ausgefallen)
        return z;
    const Turnier *f = fuehrendesTurnier(v, t);
    return f ? anzeigestand(*f).zustand : z;
}

std::string aktuellerTag(const Veranstaltung &v, const std::string &heute)
{
    const auto tage = turniereNachTagen(v);
    if (tage.empty() || std::any_of(tage.begin(), tage.end(), [&](const auto &t) { return t.first == heute; }))
        return heute;
    for (Turnierzustand z : {Turnierzustand::Laeuft, Turnierzustand::NichtBegonnen})
        for (const auto &[tag, turniere] : tage)
            for (int i : turniere)
                if (zustandImAblauf(v, v.turniere[static_cast<size_t>(i)]) == z)
                    return tag;
    return tage.back().first;
}

std::vector<Turniergruppe> turniergruppen(const Veranstaltung &v, const std::string &heute)
{
    const auto tage = turniereNachTagen(v);
    std::vector<Turniergruppe> gruppen;
    if (!istTurniertag(v)) {
        for (const auto &[tag, turniere] : tage)
            gruppen.push_back({tag, turniere});
        return gruppen;
    }
    const std::string aktuell = aktuellerTag(v, heute);
    Turniergruppe laeuft{"laeuft", {}}, naechste{"naechste", {}}, erledigt{"erledigt", {}};
    std::vector<Turniergruppe> andere;
    for (const auto &[tag, turniere] : tage) {
        Turniergruppe rest{tag, {}};
        for (int i : turniere) {
            const Turnierzustand z = zustandImAblauf(v, v.turniere[static_cast<size_t>(i)]);
            if (tag != aktuell)
                rest.turniere.push_back(i);
            else
                (z == Turnierzustand::Laeuft            ? laeuft
                 : z == Turnierzustand::NichtBegonnen ? naechste
                                                        : erledigt)
                    .turniere.push_back(i);
        }
        andere.push_back(std::move(rest));
    }
    gruppen = {std::move(laeuft), std::move(naechste), std::move(erledigt)};
    gruppen.insert(gruppen.end(), andere.begin(), andere.end());
    std::erase_if(gruppen, [](const Turniergruppe &g) { return g.turniere.empty(); });
    return gruppen;
}

// --- Panels -----------------------------------------------------------------

Panel *findePanel(Veranstaltung &v, int id) { return findeId(v.panels, id); }
const Panel *findePanel(const Veranstaltung &v, int id) { return findeId(v.panels, id); }

void entfernePanel(Veranstaltung &v, int id)
{
    v.panels.erase(std::remove_if(v.panels.begin(), v.panels.end(), [id](const Panel &p) { return p.id == id; }),
                   v.panels.end());
}

bool wendePanelAn(const Veranstaltung &v, Turnier &t, int panelId)
{
    const Panel *p = findePanel(v, panelId);
    if (!p)
        return false;
    std::vector<int> neu;
    for (const Wertungsrichter &w : v.wertungsrichter)
        if (std::find(p->wertungsrichterIds.begin(), p->wertungsrichterIds.end(), w.id) != p->wertungsrichterIds.end())
            neu.push_back(w.id);
    if (turnierHatBegonnen(t) && neu != t.wertungsrichterIds)
        return false;
    setzeWertungsrichter(t, neu);
    return true;
}

// --- Wertungsrichter --------------------------------------------------------

std::string wrKennung(int index)
{
    std::string k;
    for (int i = index + 1; i > 0; i = (i - 1) / 26)
        k.insert(k.begin(), static_cast<char>('A' + (i - 1) % 26));
    return k;
}

void vergebeKennungen(Veranstaltung &v)
{
    for (size_t i = 0; i < v.wertungsrichter.size(); ++i)
        v.wertungsrichter[i].kennung = wrKennung(static_cast<int>(i));
}

void setzeTaenze(Turnier &t, const std::vector<std::string> &neu)
{
    for (Runde &r : t.runden)
        if (r.taenze.empty())
            r.wertungen = umordnen(r.wertungen, t.taenze, neu);
    t.taenze = neu;
    normalisiere(t);
}

std::vector<int> gruppeImNeuenGericht(const std::vector<int> &gruppe, const std::vector<int> &alt, const std::vector<int> &neu)
{
    std::vector<int> l;
    for (int id : gruppe) {
        const auto i = static_cast<std::size_t>(std::find(alt.begin(), alt.end(), id) - alt.begin());
        if (std::find(neu.begin(), neu.end(), id) != neu.end())
            l.push_back(id);
        else if (alt.size() == neu.size() && i < neu.size() && std::find(alt.begin(), alt.end(), neu[i]) == alt.end())
            l.push_back(neu[i]);
    }
    return l;
}

std::vector<int> ehemaligeWertungsrichter(const Turnier &t)
{
    std::vector<int> l;
    auto sammle = [&](const std::vector<int> &ids) {
        for (int id : ids)
            if (std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), id) == t.wertungsrichterIds.end()
                && std::find(l.begin(), l.end(), id) == l.end())
                l.push_back(id);
    };
    for (const Runde &r : t.runden)
        sammle(r.wertungsrichterIds);
    for (const Stichrunde &s : t.stichrunden)
        sammle(s.wertungsrichterIds);
    return l;
}

bool rundeGewertet(const Runde &r)
{
    return erfassteWertungen(r) > 0 || !r.erfassteZettel.empty() || !r.lifts.empty() || !r.beendet.empty();
}

bool stichrundeGewertet(const Stichrunde &s)
{
    if (!s.erfassteZettel.empty())
        return true;
    for (const auto &tanz : s.wertungen)
        for (const auto &zeile : tanz)
            if (std::any_of(zeile.begin(), zeile.end(), [](int w) { return w != 0; }))
                return true;
    return false;
}

bool wertungsgerichtGesperrt(const Turnier &t)
{
    return t.ablauf.zustand == Ablaufzustand::Abgeschlossen || std::any_of(t.runden.begin(), t.runden.end(), rundeGewertet)
           || std::any_of(t.stichrunden.begin(), t.stichrunden.end(), stichrundeGewertet);
}

int gerichtswechselAbRunde(const Turnier &t)
{
    // Runden vor der laufenden sind vorbei, auch wenn (etwa nach einem Import) nichts erfasst ist.
    int ab = turnierHatBegonnen(t) ? std::max(0, t.ablauf.runde) : 0;
    for (int i = ab; i < static_cast<int>(t.runden.size()); ++i)
        if (rundeGewertet(t.runden[static_cast<std::size_t>(i)]))
            ab = i + 1;
    return ab;
}

void setzeWertungsrichter(Turnier &t, const std::vector<int> &neu)
{
    const bool wechsel = neu != t.wertungsrichterIds;
    const int ab = gerichtswechselAbRunde(t);
    for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
        Runde &r = t.runden[static_cast<std::size_t>(i)];
        if (i < ab) { // gewertet oder vorbei: behält das bisherige Wertungsgericht
            if (wechsel && r.wertungsrichterIds.empty())
                r.wertungsrichterIds = t.wertungsrichterIds;
            continue;
        }
        const std::vector<int> alt = effektiveWertungsrichter(t, r);
        for (Wrgruppe &g : r.wrGruppen)
            g.wertungsrichterIds = gruppeImNeuenGericht(g.wertungsrichterIds, alt, neu);
        r.ajs.gruppen = ajsGruppenImGericht(r.ajs.gruppen, alt, neu);
        r.wertungsrichterIds.clear();
        r.wertungen.clear(); // nichts erfasst; normalisiere stellt die Spalten her
    }
    for (Stichrunde &s : t.stichrunden) {
        if (stichrundeGewertet(s)) {
            if (wechsel && s.wertungsrichterIds.empty())
                s.wertungsrichterIds = t.wertungsrichterIds;
            continue;
        }
        s.wertungsrichterIds = neu;
        for (auto &tanz : s.wertungen)
            for (auto &zeile : tanz)
                zeile.assign(neu.size(), 0);
    }
    t.wertungsrichterIds = neu;
    normalisiere(t);
}

bool aendereZuteilung(Turnier &t, const std::vector<int> &neu)
{
    if (neu == t.wertungsrichterIds)
        return true;
    if (wertungsgerichtGesperrt(t))
        return false;
    setzeWertungsrichter(t, neu);
    return true;
}

void kopiereWertungsrichter(Veranstaltung &v, int vonTurnier, const std::vector<int> &nachTurnieren)
{
    if (vonTurnier < 0 || vonTurnier >= static_cast<int>(v.turniere.size()))
        return;
    const std::vector<int> ids = v.turniere[static_cast<size_t>(vonTurnier)].wertungsrichterIds;
    for (int i : nachTurnieren)
        if (i >= 0 && i < static_cast<int>(v.turniere.size()) && i != vonTurnier
            && !turnierHatBegonnen(v.turniere[static_cast<size_t>(i)]))
            setzeWertungsrichter(v.turniere[static_cast<size_t>(i)], ids);
}

bool wertungsrichterHatGewertet(const Veranstaltung &v, int id)
{
    auto drin = [id](const std::vector<int> &ids) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    for (const Turnier &t : v.turniere) {
        for (const Runde &r : t.runden)
            if (rundeGewertet(r) && drin(effektiveWertungsrichter(t, r)))
                return true;
        for (const Stichrunde &s : t.stichrunden)
            if (stichrundeGewertet(s) && drin(s.wertungsrichterIds.empty() ? t.wertungsrichterIds : s.wertungsrichterIds))
                return true;
    }
    return false;
}

void vermerkeWertungsrichterangaben(Veranstaltung &v, const Wertungsrichter &alt, const Wertungsrichter &neu, const std::string &jetzt)
{
    auto verein = [](const Wertungsrichter &w) {
        std::string s = w.verein.name;
        for (const std::string &x : {w.verein.ltv, w.verein.nation})
            if (!x.empty())
                s += (s.empty() ? "" : ", ") + x;
        return s.empty() ? satz("ohne Angabe") : s;
    };
    const std::string wer = neu.kennung + " " + (alt.name.empty() ? neu.name : alt.name);
    std::vector<std::string> texte;
    if (alt.kennung != neu.kennung) {
        const std::string &name = alt.name.empty() ? neu.name : alt.name;
        texte.push_back(satz("Kennung des Wertungsrichters %1 geändert: %2 → %3", name.empty() ? satz("ohne Namen") : name,
                             alt.kennung.empty() ? satz("ohne Angabe") : alt.kennung, neu.kennung.empty() ? satz("ohne Angabe") : neu.kennung));
    }
    if (alt.name != neu.name)
        texte.push_back(satz("Name des Wertungsrichters %1 geändert: %2 → %3", neu.kennung,
                             alt.name.empty() ? satz("ohne Angabe") : alt.name, neu.name.empty() ? satz("ohne Angabe") : neu.name));
    if (verein(alt) != verein(neu))
        texte.push_back(satz("Verein des Wertungsrichters %1 geändert: %2 → %3", wer, verein(alt), verein(neu)));
    for (Turnier &t : v.turniere) {
        const std::vector<int> frueher = ehemaligeWertungsrichter(t);
        if (!turnierHatBegonnen(t)
            || (std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), neu.id) == t.wertungsrichterIds.end()
                && std::find(frueher.begin(), frueher.end(), neu.id) == frueher.end()))
            continue;
        for (const std::string &x : texte)
            t.ablauf.vermerke.push_back({jetzt, "Wertungsgericht", x});
    }
}

std::string wertungsrichterEntfernenGesperrt(const Veranstaltung &v, int id)
{
    const Wertungsrichter *w = findeWertungsrichter(v, id);
    const std::string name = w ? (w->name.empty() ? w->kennung : w->name) : std::to_string(id);
    if (wertungsrichterHatGewertet(v, id))
        return satz("„%1“ gehört zum Wertungsgericht einer Runde, in der schon Wertungen erfasst sind, und bleibt deshalb in der Liste.", name);
    const auto drin = [id](const std::vector<int> &ids) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    for (const Turnier &t : v.turniere) {
        if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen || t.ablauf.zustand == Ablaufzustand::Ausgefallen)
            continue;
        std::string titel = t.titel;
        if (titel.empty())
            for (const std::string &x : {t.startgruppe, t.startklasse, t.turnierart})
                if (!x.empty())
                    titel += (titel.empty() ? "" : " ") + x;
        if (titel.empty())
            titel = satz("Turnier %1", t.id);
        // Der Wechsel zuerst: Wer als Ersatz eingesetzt ist, geht über die Rücknahme wieder heraus.
        bool getauscht = false, betroffen = false;
        if (letzterGerichtswechsel(t))
            for (const Gerichtswechsel &x : t.ablauf.gerichtswechsel) {
                getauscht |= x.altId == id || x.neuId == id;
                betroffen |= drin(x.vorher) || drin(x.nachher);
            }
        const bool imGericht = turnierHatBegonnen(t) && (drin(t.wertungsrichterIds) || drin(ehemaligeWertungsrichter(t)));
        if (getauscht || (betroffen && !imGericht))
            return satz("„%1“ ist im Turnier „%2“ Teil eines gemerkten Wechsels im Wertungsgericht und bleibt deshalb in der Liste. "
                        "Zum Entfernen zuerst im Ablauf unter „Wertungsrichter fällt aus …“ den Wechsel zurücknehmen.",
                        name, titel);
        if (imGericht)
            return satz("„%1“ gehört zum Wertungsgericht des laufenden Turniers „%2“ und bleibt deshalb in der Liste. Einen Ausfall im "
                        "Ablauf unter „Wertungsrichter fällt aus …“ eintragen.",
                        name, titel);
    }
    return {};
}

bool entferneWertungsrichter(Veranstaltung &v, int id)
{
    if (!wertungsrichterEntfernenGesperrt(v, id).empty())
        return false;
    auto ohne = [id](std::vector<int> ids) {
        ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
        return ids;
    };
    for (Turnier &t : v.turniere) {
        for (Runde &r : t.runden) {
            if (r.wertungsrichterIds.empty())
                continue;
            const auto neu = ohne(r.wertungsrichterIds);
            for (auto &tanz : r.wertungen)
                for (auto &zeile : tanz)
                    zeile = umordnen(zeile, r.wertungsrichterIds, neu);
            r.wertungsrichterIds = neu;
            for (Wrgruppe &g : r.wrGruppen)
                g.wertungsrichterIds = ohne(g.wertungsrichterIds);
        }
        setzeWertungsrichter(t, ohne(t.wertungsrichterIds));
        // Ein Wechsel, an dem er beteiligt war, lässt sich nicht mehr zurücknehmen.
        std::erase_if(t.ablauf.gerichtswechsel, [&](const Gerichtswechsel &w) { return ohne(w.vorher) != w.vorher || ohne(w.nachher) != w.nachher; });
    }
    for (Panel &p : v.panels)
        p.wertungsrichterIds = ohne(p.wertungsrichterIds);
    v.wertungsrichter.erase(std::remove_if(v.wertungsrichter.begin(), v.wertungsrichter.end(),
                                           [id](const Wertungsrichter &w) { return w.id == id; }),
                            v.wertungsrichter.end());
    return true;
}

void normalisiere(Turnier &t)
{
    for (Runde &r : t.runden) {
        const size_t nt = effektiveTaenze(t, r).size();
        const size_t nw = effektiveWertungsrichter(t, r).size();
        r.wertungen.resize(nt);
        for (auto &tanz : r.wertungen) {
            tanz.resize(r.startnummern.size());
            for (auto &zeile : tanz)
                zeile.resize(nw, 0);
        }
        if (r.eingabeart == Eingabeart::Kreuzsumme || !r.kreuzsummen.empty())
            r.kreuzsummen.resize(r.startnummern.size(), -1);
    }
}

void normalisiere(Veranstaltung &v)
{
    for (Turnier &t : v.turniere)
        normalisiere(t);
}

bool ohneWertungen(const Runde &r)
{
    if (!r.ajs.wertungen.empty()) // absolute Wertung (additiv 2026-12-20)
        return false;
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            for (int w : zeile)
                if (w != 0)
                    return false;
    return true;
}

int erfassteWertungen(const Runde &r)
{
    int n = static_cast<int>(r.ajs.wertungen.size());
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            for (int w : zeile)
                n += w != 0;
    for (int k : r.kreuzsummen)
        n += k >= 0;
    return n;
}

} // namespace tz
