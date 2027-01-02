#include "stammdaten.h"
#include "kern/satz.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/errechnetekombination.h"

#include "kern/kombiniert.h"
#include "kern/personalplan.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/startgeld.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "kern/engine.h"
#include "kern/zeitplan.h"
#include "kern/auslosung.h"

#include <algorithm>
#include <map>
#include <utility>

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
    // R2-MOD-3: Sprache je Turnier; der gemeinsame Rahmen ist nur bei lauter WDSF-Turnieren englisch.
    return !v.turniere.empty() && std::all_of(v.turniere.begin(), v.turniere.end(),
                       [](const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF; })
        ? "en"
        : "de";
}

// Ohne Leerzeichen am Rand, nur ASCII klein.
static std::string nationKlein(const std::string &nation)
{
    std::string n;
    for (char c : nation)
        n += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    const auto anfang = n.find_first_not_of(" \t");
    return anfang == std::string::npos ? std::string() : n.substr(anfang, n.find_last_not_of(" \t") - anfang + 1);
}

bool istDeutschland(const std::string &nation)
{
    const std::string n = nationKlein(nation);
    return n == "ger" || n == "de" || n == "deu" || n == "deutschland" || n == "germany";
}

std::string spracheDerNation(const std::string &nation)
{
    const std::string n = nationKlein(nation);
    if (n.empty())
        return {};
    if (istDeutschland(n))
        return "de";
    // „Ö“ steht in beiden Schreibweisen in der Liste.
    for (const char *x : {"aut", "at", "österreich", "Österreich", "oesterreich",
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
    const bool wdsf = std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF; });
    return w.verein.ltv.empty() && wdsf ? "en" : "de"; // R2-MOD-3: auch in gemischten Veranstaltungen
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

bool entferneStarter(Veranstaltung &v, int id)
{
    if (std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return meldungVon(t, id) && !teilnahmeGesperrt(v, t, id).empty(); }))
        return false;
    for (Turnier &t : v.turniere)
        entferneMeldung(t, id);
    v.starter.erase(std::remove_if(v.starter.begin(), v.starter.end(), [id](const Starter &s) { return s.id == id; }),
                    v.starter.end());
    return true;
}

void entferneFunktionaer(Veranstaltung &v, int id)
{
    for (Turnier &t : v.turniere) {
        Rollen &r = t.rollen;
        for (int *rolle : {&r.turnierleiterId, &r.chairmanId})
            if (*rolle == id)
                *rolle = 0;
        for (std::vector<int> *rolle : {&r.beisitzerIds, &r.protokollIds, &r.musikIds})
            rolle->erase(std::remove(rolle->begin(), rolle->end(), id), rolle->end());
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
    if (kopie.ausEsv)
        kopie.turnierNummer.clear();
    kopie.ausEsv = kopie.esvNachmeldung = false;
    kopie.esvRanglistenId.clear();
    kopie.esvWettbewerbsart.clear();
    kopie.dqAufruecken = false;
    kopie.esvGesperrt.clear();
    kopie.ablauf.gerichtswechsel.clear();
    kopie.ablauf.esvAngenommen = false;
    kopie.ablauf.wdsfHochgeladen.clear();
    for (Meldung &m : kopie.meldungen)
        m.abmeldungAusEsv = false;
    // Sonst führten zwei Turniere denselben Partner; dessen Paare gehören nicht zur Kopie.
    kopie.kombination = {};
    std::erase_if(kopie.meldungen, [](const Meldung &m) { return m.ursprungTurnierId != 0; });
    if (mitMeldungen) {
        for (Meldung &m : kopie.meldungen) {
            m.anwesenheit = Anwesenheit::Offen;
            m.gesetztFuerRunde = 0;
            m.wdsfTeilnehmer = 0;
            m.ausEsv = false;
        }
    } else {
        kopie.meldungen.clear();
    }
    v.turniere.insert(v.turniere.begin() + index + 1, std::move(kopie));
    return index + 1;
}

std::string nachmeldungGesperrt(const Turnier &t, Sonderstart art)
{
    if (!t.ausEsv || t.esvNachmeldung || art != Sonderstart::Keine)
        return {};
    return satz("Die ESV erlaubt zu diesem Turnier keine Nachmeldungen. Mittanzende Sieger und Aufsteiger bitte im Check-in "
                "als solche nachmelden.");
}

std::string nachmeldungGesperrt(const Veranstaltung &v, const Turnier &t, int starterId, Sonderstart art)
{
    const std::string grund = kombinationSperrtMeldung(v, t, starterId);
    return grund.empty() ? nachmeldungGesperrt(t, art) : grund;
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
    const int weg = v.turniere[static_cast<size_t>(index)].id;
    entferneTurnierAusZeitplan(v, weg);
    // Ist es ein Partnerturnier, bleiben seine Paare im führenden und gehören dann diesem. Die ID darf nirgends stehen bleiben:
    // Sonst fehlen sie in der ESV-Datei, und das nächste neue Turnier mit dieser ID wäre ungefragt Partner.
    for (Turnier &f : v.turniere) {
        if (std::erase(f.kombination.mitTurnierIds, weg) == 0)
            continue;
        for (Meldung &m : f.meldungen)
            if (m.ursprungTurnierId == weg) {
                // Sie schulden weiter die Gebühr ihres Turniers, nicht still die des führenden (R4-KW-1).
                Meldung aktiv = m; // eine Abmeldung schuldet nichts, kann aber zurückgenommen werden
                if (aktiv.status == Meldestatus::Abgemeldet)
                    aktiv.status = Meldestatus::Regulaer;
                if (const Cent soll = sollDerMeldung(v.turniere[static_cast<size_t>(index)], aktiv); soll != sollDerMeldung(f, aktiv))
                    m.gebuehr = {Gebuehrart::Abweichend, soll};
                m.ursprungTurnierId = 0;
                f.ablauf.esvErstellt = false; // die gespeicherte ESV-Datei nennt sie noch nicht
            }
        if (!f.kombination.gesetzt())
            f.kombination = {}; // auch der Genehmigungsvermerk galt nur dieser Kombination
    }
    gibPartnermeldungenZurueck(v, v.turniere[static_cast<size_t>(index)]); // die Paare der Partner bleiben gemeldet
    v.turniere.erase(v.turniere.begin() + index);
    raeumeErrechneteKombinationen(v);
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

namespace {

struct Meldestand {
    int gemeldet = 0;
    int anwesend = 0;
};

Meldestand meldestand(const Turnier &t)
{
    Meldestand x;
    for (const Meldung &m : t.meldungen) {
        if (m.status == Meldestatus::Abgemeldet)
            continue;
        ++x.gemeldet;
        x.anwesend += m.anwesenheit == Anwesenheit::Anwesend ? 1 : 0;
    }
    return x;
}

// Platzierungsrunde, in der keine Wertung mehr fehlt
bool endrundeVollstaendig(const Runde &r)
{
    if (!istPlatzierungsrunde(r) || r.startnummern.empty() || r.wertungen.empty())
        return false;
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            if (zeile.empty() || std::find(zeile.begin(), zeile.end(), 0) != zeile.end())
                return false;
    return true;
}

// Kurzform von rundenName: „VR“, „HR“ (Hoffnungsrunde), „2. ZwR“, „VF“, „HF“, „ER“.
std::string kurzerRundenname(std::string name)
{
    for (const auto &[lang, kurz] : {std::pair{"Vorrunde", "VR"}, {"Hoffnungsrunde", "HR"}, {"Zwischenrunde", "ZwR"},
                                     {"Viertelfinale", "VF"}, {"Halbfinale", "HF"}, {"Endrunde", "ER"}})
        if (const auto i = name.find(lang); i != std::string::npos)
            name.replace(i, std::string(lang).size(), kurz);
    return name;
}

} // namespace

Turnierstand turnierstand(const Turnier &t)
{
    Turnierstand st;
    // Gesetzter Zustand des geführten Ablaufs geht vor; „läuft“ wird mit dem
    // Kurzstand der Runden beschrieben.
    if (t.ablauf.zustand == Ablaufzustand::Ausgefallen) {
        st.zustand = Turnierzustand::Ausgefallen;
        return st;
    }
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen) {
        st.zustand = Turnierzustand::Abgeschlossen;
        return st;
    }
    const bool laeuft = t.ablauf.zustand == Ablaufzustand::Laeuft;
    if (t.runden.empty()) {
        if (laeuft)
            st.zustand = Turnierzustand::Laeuft;
        const Meldestand m = meldestand(t);
        if (laeuft || m.anwesend > 0)
            st.kurz = satz("%1 von %2 anw.", m.anwesend, m.gemeldet);
        return st;
    }
    const Runde &r = t.runden.back();
    if (!laeuft && endrundeVollstaendig(r)) {
        st.zustand = Turnierzustand::Abgeschlossen;
        return st;
    }
    st.zustand = Turnierzustand::Laeuft;
    st.kurz = kurzerRundenname(rundenName(t, static_cast<int>(t.runden.size()) - 1)) + ": " + std::to_string(r.startnummern.size());
    return st;
}

const char *standText(const Turnierstand &st) { return st.endeOffen ? "fertig" : zustandText(st.zustand); }

bool endergebnisSteht(const Turnier &t)
{
    return t.voll ? endergebnisSteht(*t.voll) : platzierungAusgewertet(t) && !stichrundeUmPlatzEinsOffen(t);
}

Turnierstand anzeigestand(const Turnier &t)
{
    Turnierstand st = turnierstand(t);
    // Solange in der Erfassung noch korrigiert wird (Schritt Wertung), ist nichts „fertig“.
    // Ohne geführten Ablauf (ältere Dateien) sagt der Schritt nichts.
    const bool inErfassung = t.ablauf.zustand == Ablaufzustand::Laeuft && t.ablauf.schritt < Ablaufschritt::Endrundenergebnis;
    if (st.zustand == Turnierzustand::Laeuft && !inErfassung && endergebnisSteht(t)) {
        st.zustand = Turnierzustand::Abgeschlossen;
        st.endeOffen = true;
        // Ob eine Stichrunde getanzt wird, entscheidet ein Mensch: Das Ergebnis steht, der Gleichstand wird genannt.
        const bool ohneStichrunde = std::none_of(t.stichrunden.begin(), t.stichrunden.end(),
                                                 [](const Stichrunde &s) { return s.zweck == Stichrundenzweck::PlatzEins; });
        // Sichtung: Wer in dieselbe Klasse eingestuft ist, teilt keinen Platz.
        const bool einstufung = istSichtung(t);
        const Gesamtergebnis g = ohneStichrunde && !einstufung ? gesamtergebnisImTurnier(t) : Gesamtergebnis{};
        const bool geteilt = std::any_of(g.zeilen.begin(), g.zeilen.end(),
                                         [](const Ergebniszeile &z) { return z.platz.von == 1 && z.platz.bis > 1; });
        st.kurz = geteilt ? "Platz 1 geteilt" : "Turnierende offen";
    }
    return st;
}

namespace {

// Mit den Regeln des Turniers: Vor der Entscheidung über eine mögliche Stichrunde ist nichts „fertig“.
Turnierstand anzeigestandMitRegeln(const Veranstaltung &v, const Turnier &t)
{
    Turnierstand st = anzeigestand(t);
    if (!st.endeOffen || t.ablauf.zustand != Ablaufzustand::Laeuft)
        return st;
    if (const Stichrundenanlass a = stichrundeUmPlatzEins(t, regelnDesTurniers(v, t)); a.moeglich && !bleibtGeteilt(t, a)) {
        st.zustand = Turnierzustand::Laeuft;
        st.endeOffen = false;
        st.gleichstandOffen = true;
        st.kurz = a.siegerDisqualifiziert ? "Redance offen" : a.platz.von == 1 ? "Platz 1 geteilt" : "";
    }
    return st;
}

} // namespace

Turnierstand anzeigestand(const Veranstaltung &v, const Turnier &t)
{
    Turnierstand st = anzeigestandMitRegeln(v, t);
    // Ein ausgefallenes mitgeführtes bleibt ausgefallen, wie in zustandImAblauf.
    if (const Turnier *f = fuehrendesTurnier(v, t); f && st.zustand != Turnierzustand::Ausgefallen) {
        st = anzeigestandMitRegeln(v, *f);
        st.kurz = "kombiniert";
    }
    return st;
}

bool endergebnisFuerUnterlagen(const Turnier &t)
{
    return turnierstand(t).zustand == Turnierzustand::Abgeschlossen
           || (t.ablauf.zustand == Ablaufzustand::Laeuft && t.ablauf.schritt == Ablaufschritt::Turnierende && endergebnisSteht(t));
}

// Datum des Turniers, notfalls aus dem Titel („3.10. …“) und dem Jahr der Veranstaltung
static std::string turnierDatum(const Veranstaltung &v, const Turnier &t)
{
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
}

std::vector<std::pair<std::string, std::vector<int>>> turniereNachTagen(const Veranstaltung &v)
{
    std::vector<int> folge(v.turniere.size());
    for (size_t i = 0; i < folge.size(); ++i)
        folge[i] = static_cast<int>(i);
    const auto frueher = [&](int a, int b) {
        const Turnier &x = v.turniere[static_cast<size_t>(a)];
        const Turnier &y = v.turniere[static_cast<size_t>(b)];
        const std::string datumX = turnierDatum(v, x);
        const std::string datumY = turnierDatum(v, y);
        if (datumX.empty() != datumY.empty())
            return datumY.empty();
        if (datumX != datumY)
            return datumX < datumY;
        if (x.uhrzeit.empty() || y.uhrzeit.empty())
            return false; // ohne Uhrzeit: Position entscheidet
        return x.uhrzeit < y.uhrzeit;
    };
    // Nicht mit std::stable_sort: Ohne Uhrzeit ist die Ordnung nicht durchgängig (10:00, offen, 9:00), und jede
    // Standardbibliothek macht daraus eine andere Folge. Ein Turnier rückt nur vor, solange sein Vorgänger später beginnt.
    for (auto i = folge.begin(); i != folge.end(); ++i)
        for (auto j = i; j != folge.begin() && frueher(*j, *(j - 1)); --j)
            std::iter_swap(j, j - 1);
    std::vector<std::pair<std::string, std::vector<int>>> tage;
    for (int i : folge) {
        const std::string d = turnierDatum(v, v.turniere[static_cast<size_t>(i)]);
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
    return anzeigestand(v, t).zustand;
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

Wertungsrichter neuerWertungsrichter(const Veranstaltung &v)
{
    const auto &pool = v.wertungsrichter;
    Wertungsrichter w;
    w.id = naechsteId(pool);
    for (int i = 0; w.kennung.empty(); ++i)
        if (const std::string k = wrKennung(i); std::none_of(pool.begin(), pool.end(), [&](const Wertungsrichter &x) { return x.kennung == k; }))
            w.kennung = k;
    return w;
}

void vergebeKennungen(Veranstaltung &v)
{
    for (size_t i = 0; i < v.wertungsrichter.size(); ++i)
        v.wertungsrichter[i].kennung = wrKennung(static_cast<int>(i));
}

bool istBreitensportwettbewerb(const Turnier &t) { return t.turnierform == "BSW"; }

Turnier vorlageTurnier(const Veranstaltung &v, const Regelwerk *regelwerk)
{
    Turnier t;
    t.id = naechsteId(v.turniere);
    t.datum = v.datumVon;
    if (regelwerk && !regelwerk->wettbewerbsarten.empty()) {
        const Wettbewerbsart &wa = regelwerk->wettbewerbsarten.front();
        t.wettbewerbsart = wa.name;
        t.turnierform = "OT";
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "D";
        t.turnierart = "Standard";
        t.taenze = wa.vorbelegteTaenze(t.turnierart, t.startklasse, t.startgruppe);
    }
    if (v.flaechen.size() == 1)
        t.flaecheId = v.flaechen.front().id;
    return t;
}

void passeAnWettbewerbsart(Turnier &t, const Wettbewerbsart &w)
{
    const auto passe = [](std::string &feld, const std::vector<std::string> &liste) {
        if (std::find(liste.begin(), liste.end(), feld) == liste.end())
            feld = liste.empty() ? std::string() : liste.front();
    };
    std::vector<std::string> formen, arten;
    for (const auto &x : w.turnierformen)
        formen.push_back(x.kuerzel);
    for (const auto &x : w.turnierarten)
        arten.push_back(x.name);
    passe(t.turnierform, formen);
    passe(t.startgruppe, w.startgruppen);
    passe(t.startklasse, w.startklassen);
    passe(t.turnierart, arten);
    if (w.turnierart(t.turnierart))
        belegeTaenzeVor(t, w);
}

std::string verbandswechselHindernis(const Veranstaltung &v, const Turnier &t, bool vonAussen)
{
    if (!t.runden.empty())
        return satz("Der Verband lässt sich nicht mehr ändern: Es sind schon Runden angelegt. Dafür zuerst „Alle Runden löschen und neu beginnen …“ wählen.");
    if (t.ausEsv && !vonAussen)
        return satz("Das Turnier kommt aus der ESV des DTV; der Verband steht fest.");
    if (t.kombination.gesetzt() || fuehrendesTurnier(v, t))
        return satz("Das Turnier ist mit einem anderen kombiniert. Bitte zuerst die Kombination aufheben.");
    return {};
}

std::string zulassungHindernis(const Veranstaltung &v, const Turnier &t, const std::string &neu)
{
    const auto wdsf = [](const std::string &s) { return s.rfind("WDSF", 0) == 0; };
    if (verbandDesTurniers(t) == Verband::TAF || wdsf(neu) == wdsf(t.zulassung) || (wdsf(neu) && wdsf(t.turnierform)))
        return {}; // der Verband bleibt
    if (t.ausEsv && t.runden.empty() && wdsf(neu))
        return satz("Das Turnier kommt aus der ESV. Gehört es zur WDSF, bitte die WDSF-Nummer eintragen und „WDSF aktualisieren“ wählen.");
    return verbandswechselHindernis(v, t);
}

bool wechsleVerband(Veranstaltung &v, Turnier &t, bool taf)
{
    if (taf == (verbandDesTurniers(t) == Verband::TAF))
        return true;
    if (!verbandswechselHindernis(v, t).empty())
        return false;
    if (taf) {
        const std::string kennung = fassungDerVeranstaltung(v, Verband::TAF);
        if (kennung.empty())
            return false;
        v.regelwerk.taf = kennung;
        t.verband = verbandKennung(Verband::TAF);
        t.rollen.beisitzerIds.clear(); // gibt es dort nicht
    } else {
        t.verband.clear();
    }
    const Regelwerk &r = regelnDerVeranstaltung(v, taf ? Verband::TAF : Verband::DTV);
    if (r.wettbewerbsarten.empty())
        return true; // Fassung nicht geladen: Die Prüfung vor dem Start sagt es
    if (!r.wettbewerbsart(t.wettbewerbsart))
        t.wettbewerbsart = r.wettbewerbsarten.front().name;
    passeAnWettbewerbsart(t, *r.wettbewerbsart(t.wettbewerbsart));
    return true;
}

bool passeAnZulassung(const Veranstaltung &v, Turnier &t)
{
    const auto wdsf = [](const std::string &s) { return s.rfind("WDSF", 0) == 0; };
    if (verbandDesTurniers(t) == Verband::TAF || wdsf(t.zulassung) == wdsf(t.turnierform) || !verbandswechselHindernis(v, t).empty())
        return false;
    const bool ziel = wdsf(t.zulassung);
    const Regelwerk &r = regelnDerVeranstaltung(v, ziel ? Verband::WDSF : Verband::DTV);
    if (r.wettbewerbsarten.empty())
        return false; // Fassung nicht geladen
    if (!r.wettbewerbsart(t.wettbewerbsart))
        t.wettbewerbsart = r.wettbewerbsarten.front().name;
    const Wettbewerbsart &art = *r.wettbewerbsart(t.wettbewerbsart);
    if (const char *offen = ziel ? "WDSF Open" : "OT"; art.turnierform(offen)) // sonst die erste, bei der WDSF die WM
        t.turnierform = offen;
    passeAnWettbewerbsart(t, art);
    return true;
}

void uebernimmVerband(Veranstaltung &v, Turnier &neu)
{
    const bool alleTaf = v.turniere.size() > 1 && std::all_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) {
        return &t == &neu || verbandDesTurniers(t) == Verband::TAF;
    });
    if (alleTaf)
        wechsleVerband(v, neu, true);
}

std::string aenderungGesperrt(const Veranstaltung &v, const Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t); // kombiniert: dort wird getanzt, gewertet und abgeschlossen
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen || (f && f->ablauf.zustand == Ablaufzustand::Abgeschlossen))
        return satz("Das Turnier ist abgeschlossen. Änderungen nur nach „Korrektur: Turnier wieder öffnen …“.");
    return {};
}

std::string fassungswechselGesperrt(const Veranstaltung &v, Verband verband)
{
    for (const Turnier &t : v.turniere)
        if (verbandDesTurniers(t) == verband && !aenderungGesperrt(v, t).empty())
            return satz("„%1“ ist abgeschlossen und bleibt bei seiner Regelwerksfassung. Turniere nach einer anderen Fassung bitte in einer eigenen "
                        "Veranstaltung anlegen oder das Turnier vorher mit „Korrektur: Turnier wieder öffnen …“ öffnen.", titelOderArt(t));
    return {};
}

bool wechsleFassung(Veranstaltung &v, Verband verband, const std::string &kennung, const std::string &jetzt)
{
    if (!fassungswechselGesperrt(v, verband).empty())
        return false;
    const Fassungsfelder &feld = fassungsfelder(verband);
    const std::string bisher = fassungsName(verband, fassungDerVeranstaltung(v, verband));
    (v.regelwerk.*feld.pruefsumme).clear();
    (v.regelwerk.*feld.inhalt).clear();
    v.regelwerk.*feld.mitgeliefert = false;
    v.regelwerk.*feld.kennung = kennung;
    for (Turnier &t : v.turniere)
        if (verbandDesTurniers(t) == verband && turnierHatBegonnen(t)) {
            vermerke(t, jetzt, "Regelstand", satz("Regelwerksfassung nach Turnierbeginn umgestellt: „%1“ statt „%2“.", fassungsName(verband, kennung), bisher));
            unterlagenVeraltet(t);
        }
    return true;
}

bool turnierGewertet(const Turnier &t)
{
    return std::any_of(t.runden.begin(), t.runden.end(), rundeGewertet)
        || std::any_of(t.stichrunden.begin(), t.stichrunden.end(), stichrundeGewertet);
}

std::string taenzeGesperrt(const Turnier &t, const std::vector<std::string> &neu)
{
    if (neu == t.taenze)
        return {};
    const auto bleibt = [&](const std::string &tanz) { return std::find(neu.begin(), neu.end(), tanz) != neu.end(); };
    const std::string grund = satz("Für dieses Turnier sind schon Wertungen erfasst. Die Tänze lassen sich nicht mehr so ändern, sonst gingen Wertungen verloren.");
    // Absolute Wertung und Abzüge stehen unter der Nummer des Tanzes: Dort darf nur hinten etwas dazukommen.
    const bool nurAngehaengt = neu.size() >= t.taenze.size() && std::equal(t.taenze.begin(), t.taenze.end(), neu.begin());
    for (const Runde &r : t.runden) {
        if (!r.taenze.empty() || !rundeGewertet(r))
            continue; // eigene Tänze der Runde bleiben, wie sie sind
        if (!r.beendet.empty() || !r.erfassteZettel.empty() || (!nurAngehaengt && (!r.ajs.wertungen.empty() || !r.ajs.abzuege.empty())))
            return grund;
        for (std::size_t d = 0; d < t.taenze.size(); ++d) {
            if (bleibt(t.taenze[d]))
                continue;
            const bool gewertet = d < r.wertungen.size()
                && std::any_of(r.wertungen[d].begin(), r.wertungen[d].end(), [](const auto &zeile) {
                       return std::any_of(zeile.begin(), zeile.end(), [](int w) { return w != 0; });
                   });
            if (gewertet || std::any_of(r.lifts.begin(), r.lifts.end(), [&](const Liftwertung &l) { return l.tanz == t.taenze[d]; })
                || std::any_of(r.kreuzsummen.begin(), r.kreuzsummen.end(), [](int k) { return k > 0; }) || !r.erfassteTanzzettel.empty())
                return grund;
        }
    }
    for (const Stichrunde &s : t.stichrunden)
        if (s.taenze.empty() && stichrundeGewertet(s))
            return grund;
    return {};
}

bool setzeTaenze(Turnier &t, const std::vector<std::string> &neu)
{
    if (!taenzeGesperrt(t, neu).empty())
        return false;
    for (Runde &r : t.runden)
        if (r.taenze.empty())
            r.wertungen = umordnen(r.wertungen, t.taenze, neu);
    t.taenze = neu;
    normalisiere(t);
    return true;
}

void belegeTaenzeVor(Turnier &t, const Wettbewerbsart &w)
{
    if (w.tanzanzahl(t.turnierart, t.startklasse, t.startgruppe) > 0
        && (!t.runden.empty() || w.taenzeRegelgerecht(t.taenze, t.turnierart, t.startklasse, t.startgruppe)))
        return;
    setzeTaenze(t, w.vorbelegteTaenze(t.turnierart, t.startklasse, t.startgruppe));
}

void wechsleStartklasse(Turnier &t, const Wettbewerbsart *w, const std::string &klasse)
{
    const std::string alt = std::exchange(t.startklasse, klasse);
    const Turnierart *art = w ? w->turnierart(t.turnierart) : nullptr;
    if (!art || !t.runden.empty())
        return;
    // Gleiche Vorgabe (C → B, dieselbe Klasse noch einmal gewählt): nichts anzupassen.
    if (w->tanzanzahl(t.turnierart, alt, t.startgruppe) == w->tanzanzahl(t.turnierart, klasse, t.startgruppe)
        && w->taenzeFuer(t.turnierart, alt, t.startgruppe) == w->taenzeFuer(t.turnierart, klasse, t.startgruppe))
        return;
    if (t.taenze == art->taenze || t.taenze == w->vorbelegteTaenze(t.turnierart, alt, t.startgruppe)
        || w->taenzeRegelgerecht(t.taenze, t.turnierart, alt, t.startgruppe))
        setzeTaenze(t, w->vorbelegteTaenze(t.turnierart, klasse, t.startgruppe));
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
    for (const Gerichtswechsel &w : t.ablauf.gerichtswechsel) // auch wer vor seiner ersten Wertung ausfiel
        sammle({w.altId});
    return l;
}

bool wertungsrichterErsetzt(const Turnier &t, int id)
{
    const auto &l = t.ablauf.gerichtswechsel;
    const auto w = std::find_if(l.rbegin(), l.rend(), [id](const Gerichtswechsel &x) { return x.altId == id; });
    return w != l.rend() && w->neuId != 0;
}

std::vector<int> ausgefalleneOhneErsatz(const Turnier &t, int ri)
{
    std::vector<int> l;
    const auto dazu = [&l](int id) {
        if (std::find(l.begin(), l.end(), id) == l.end())
            l.push_back(id);
    };
    for (const Gerichtswechsel &w : t.ablauf.gerichtswechsel) {
        if (ri >= 0 && w.gestrichen.runde == ri) // ein Ersatz wertet erst danach
            dazu(w.altId);
        if (ri >= 0 && ri < w.abRunde)
            continue;
        if (w.neuId == 0 || std::erase(l, w.neuId) > 0) // kommt ein Ausgefallener für einen anderen, bleibt dessen Platz offen
            dazu(w.altId);
        else
            std::erase(l, w.altId);
    }
    return l;
}

std::vector<int> wiederEingefuegt(std::vector<int> ids, const std::vector<int> &vorher, int id)
{
    // Vor den Nächsten, der damals nach ihm kam; nach Kennung, denn auch andere können inzwischen fehlen.
    const auto ab = std::find(vorher.begin(), vorher.end(), id);
    ids.insert(std::find_if(ids.begin(), ids.end(), [&](int x) { return std::find(ab, vorher.end(), x) != vorher.end(); }), id);
    return ids;
}

void stimmeGerichtswechselAb(Turnier &t)
{
    const auto drin = [](const std::vector<int> &l, int id) { return std::find(l.begin(), l.end(), id) != l.end(); };
    const bool ajs = !t.ablauf.ajsAusgefallen.empty();
    std::vector<int> jetzt = t.wertungsrichterIds;
    const std::vector<Gerichtswechsel> alle = t.ablauf.gerichtswechsel;
    for (std::size_t i = alle.size(); i-- > 0;) {
        Gerichtswechsel &w = t.ablauf.gerichtswechsel[i];
        w.nachher = jetzt;
        if (w.neuId == 0) {
            if (!drin(jetzt, w.altId))
                jetzt = wiederEingefuegt(jetzt, w.vorher, w.altId);
        } else if (const auto x = std::find(jetzt.begin(), jetzt.end(), w.neuId); x != jetzt.end()) {
            Turnier davor; // nur die früheren Wechsel: War er da schon ausgefallen?
            davor.ablauf.gerichtswechsel.assign(alle.begin(), alle.begin() + static_cast<std::ptrdiff_t>(i));
            if (drin(ausgefalleneOhneErsatz(davor), w.altId) && !ajs)
                jetzt.erase(x);
            else
                *x = w.altId;
        }
        w.vorher = jetzt;
    }
}

bool rundeGewertet(const Runde &r)
{
    return erfassteWertungen(r) > 0 || !r.erfassteZettel.empty() || !r.erfassteTanzzettel.empty() || !r.lifts.empty() || !r.beendet.empty();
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

// Sind in der Runde Wertungen gestrichen, hat sie begonnen, auch wenn nun nichts mehr darin steht: Ein Ersatz wertet erst danach.
static bool hatStreichung(const Turnier &t, int ri)
{
    return std::any_of(t.ablauf.gerichtswechsel.begin(), t.ablauf.gerichtswechsel.end(),
                       [ri](const Gerichtswechsel &w) { return w.gestrichen.runde == ri; });
}

int begonneneRundeMit(const Turnier &t, int starterId)
{
    const Meldung *m = meldungVon(t, starterId);
    if (!m || m->startnummer <= 0)
        return -1;
    bool begonnen = false; // von hinten: Hat eine spätere Runde begonnen, ist die davor getanzt
    for (int i = static_cast<int>(t.runden.size()) - 1; i >= 0; --i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        begonnen = begonnen || rundeGewertet(r) || hatStreichung(t, i)
                   || std::any_of(r.istzeiten.begin(), r.istzeiten.end(), [](const Istzeit &z) { return !z.start.empty(); });
        if (begonnen && std::find(r.startnummern.begin(), r.startnummern.end(), m->startnummer) != r.startnummern.end())
            return i;
    }
    return -1;
}

std::string teilnahmeGesperrt(const Veranstaltung &v, const Turnier &t, int starterId)
{
    if (std::string grund = aenderungGesperrt(v, t); !grund.empty())
        return grund;
    const int ri = begonneneRundeMit(t, starterId);
    if (ri < 0)
        return {};
    return satz("Nr. %1 steht in einer Runde, die schon begonnen hat (%2), und bleibt deshalb im Turnier. Einen Ausfall trägt die Turnierleitung im "
                "Turnierfenster im Schritt „Wertungen erfassen“ ein: „Sonderfall …“, „Ausfall / Disqualifikation …“.",
                meldungVon(t, starterId)->startnummer, rundenName(t, ri));
}

std::string anwesenheitGesperrt(const Veranstaltung &v, const Turnier &t, int starterId, Anwesenheit neu)
{
    const Meldung *m = meldungVon(t, starterId);
    if (!m || m->anwesenheit == neu)
        return {};
    const bool nimmtTeil = neu == Anwesenheit::Anwesend || (neu == Anwesenheit::Offen && m->anwesenheit != Anwesenheit::Anwesend);
    return nimmtTeil ? aenderungGesperrt(v, t) : teilnahmeGesperrt(v, t, starterId);
}

bool wertungsgerichtGesperrt(const Turnier &t)
{
    return t.ablauf.zustand == Ablaufzustand::Abgeschlossen || std::any_of(t.runden.begin(), t.runden.end(), rundeGewertet)
           || std::any_of(t.ablauf.gerichtswechsel.begin(), t.ablauf.gerichtswechsel.end(), [](const Gerichtswechsel &w) { return w.gestrichen.runde >= 0; })
           || std::any_of(t.stichrunden.begin(), t.stichrunden.end(), stichrundeGewertet);
}

int gerichtswechselAbRunde(const Turnier &t)
{
    // Runden vor der laufenden sind vorbei, auch wenn (etwa nach einem Import) nichts erfasst ist.
    int ab = turnierHatBegonnen(t) ? std::max(0, t.ablauf.runde) : 0;
    for (int i = ab; i < static_cast<int>(t.runden.size()); ++i)
        if (rundeGewertet(t.runden[static_cast<std::size_t>(i)]) || hatStreichung(t, i))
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

namespace {

std::string vereinOderOhne(const Wertungsrichter &w)
{
    std::string s = w.verein.name;
    for (const std::string &x : {w.verein.ltv, w.verein.nation})
        if (!x.empty())
            s += (s.empty() ? "" : ", ") + x;
    return s.empty() ? satz("ohne Angabe") : s;
}

std::vector<std::string> geaenderteAngaben(const Wertungsrichter &alt, const Wertungsrichter &neu)
{
    const auto oderOhne = [](const std::string &x) { return x.empty() ? satz("ohne Angabe") : x; };
    const std::string &name = alt.name.empty() ? neu.name : alt.name;
    std::vector<std::string> texte;
    if (alt.kennung != neu.kennung)
        texte.push_back(satz("Kennung des Wertungsrichters %1 geändert: %2 → %3", name.empty() ? satz("ohne Namen") : name,
                             oderOhne(alt.kennung), oderOhne(neu.kennung)));
    if (alt.name != neu.name)
        texte.push_back(satz("Name des Wertungsrichters %1 geändert: %2 → %3", neu.kennung, oderOhne(alt.name), oderOhne(neu.name)));
    if (const std::string a = vereinOderOhne(alt), n = vereinOderOhne(neu); a != n)
        texte.push_back(satz("Verein des Wertungsrichters %1 geändert: %2 → %3", neu.kennung + " " + name, a, n));
    return texte;
}

bool wertetOderWertete(const Turnier &t, int id)
{
    const auto drin = [id](const std::vector<int> &ids) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    return drin(t.wertungsrichterIds) || drin(ehemaligeWertungsrichter(t));
}

std::string turniertitel(const Turnier &t)
{
    std::string titel = t.titel;
    if (titel.empty())
        for (const std::string &x : {artzusatz(t), t.startgruppe, t.startklasse, artImNamen(t)})
            if (!x.empty())
                titel += (titel.empty() ? "" : " ") + x;
    return titel.empty() ? satz("Turnier %1", t.id) : titel;
}

// Gehört der Wertungsrichter zu einem Wechsel, der sich noch zurücknehmen lässt?
bool imGemerktenWechsel(const Turnier &t, int id, bool imGericht)
{
    if (!letzterGerichtswechsel(t))
        return false;
    const auto drin = [id](const std::vector<int> &ids) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    return std::any_of(t.ablauf.gerichtswechsel.begin(), t.ablauf.gerichtswechsel.end(), [&](const Gerichtswechsel &x) {
        return x.altId == id || x.neuId == id || (!imGericht && (drin(x.vorher) || drin(x.nachher)));
    });
}

} // namespace

void vermerkeWertungsrichterangaben(Veranstaltung &v, const Wertungsrichter &alt, const Wertungsrichter &neu, const std::string &jetzt)
{
    const std::vector<std::string> texte = geaenderteAngaben(alt, neu);
    for (Turnier &t : v.turniere)
        if (turnierHatBegonnen(t) && wertetOderWertete(t, neu.id))
            for (const std::string &x : texte)
                t.ablauf.vermerke.push_back({jetzt, "Wertungsgericht", x});
}

std::string wertungsrichterEntfernenGesperrt(const Veranstaltung &v, int id)
{
    const Wertungsrichter *w = findeWertungsrichter(v, id);
    const std::string name = w ? (w->name.empty() ? w->kennung : w->name) : std::to_string(id);
    if (wertungsrichterHatGewertet(v, id))
        return satz("„%1“ gehört zum Wertungsgericht einer Runde, in der schon Wertungen erfasst sind, und bleibt deshalb in der Liste.", name);
    for (const Turnier &t : v.turniere) {
        if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen || t.ablauf.zustand == Ablaufzustand::Ausgefallen)
            continue;
        // Der Wechsel zuerst: Wer als Ersatz eingesetzt ist, geht über die Rücknahme wieder heraus.
        const bool imGericht = turnierHatBegonnen(t) && wertetOderWertete(t, id);
        if (imGemerktenWechsel(t, id, imGericht))
            return satz("„%1“ ist im Turnier „%2“ Teil eines gemerkten Wechsels im Wertungsgericht und bleibt deshalb in der Liste. "
                        "Zum Entfernen zuerst im Ablauf unter „Wertungsrichter: Ausfall / Tausch …“ den Wechsel zurücknehmen.",
                        name, turniertitel(t));
        if (imGericht)
            return satz("„%1“ gehört zum Wertungsgericht des laufenden Turniers „%2“ und bleibt deshalb in der Liste. Einen Ausfall oder Tausch im "
                        "Ablauf unter „Wertungsrichter: Ausfall / Tausch …“ eintragen.",
                        name, turniertitel(t));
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
        rechneZettelsummen(t, r);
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

bool auslosungSteht(const Runde &r)
{
    return hatAuslosung(r) && (!r.beendet.empty() || !r.lifts.empty() || !ohneWertungen(r) || erfassteWertungen(r) > 0);
}

int erfassteWertungen(const Runde &r)
{
    int n = static_cast<int>(r.ajs.wertungen.size());
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            for (int w : zeile)
                n += w != 0;
    if (r.maske == Eingabemaske::Summenzettel)
        return n + static_cast<int>(r.zettelsummen.size());
    for (int k : r.kreuzsummen)
        n += k >= 0;
    return n;
}

} // namespace tz
