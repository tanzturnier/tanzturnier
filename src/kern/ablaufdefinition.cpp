#include "kern/ablaufdefinition.h"

#include "kern/regelwerk.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>

namespace tz {

const char *facettenName(Facette f)
{
    switch (f) {
    case Facette::Auswertung: return "Auswertung";
    case Facette::Planung: return "Planung";
    case Facette::Auswahl: return "Auswahl";
    case Facette::Platzierung: return "Platzierung";
    case Facette::Startfolge: return "Startfolge";
    case Facette::Gleichstand: return "Gleichstand";
    }
    return "";
}

int Phase::gruppengroesse() const
{
    int n = 0;
    for (const Durchgang &d : durchgaenge)
        if (!d.kann && d.starter > 0)
            n = n == 0 ? d.starter : std::min(n, d.starter);
    return n;
}

const char *phasentypName(Phasentyp t)
{
    switch (t) {
    case Phasentyp::Sichtung: return "sichtung";
    case Phasentyp::Auswahl: return "auswahl";
    case Phasentyp::Platzierung: return "platzierung";
    }
    return "";
}

// --- Katalog -----------------------------------------------------------------
// Auswertung: alle Bausteine aus kern/verfahren.h (findeAuswertung) als
// umgesetzt, dazu die im Entwurf vorgesehenen neuen. Übrige Facetten: Tabelle
// des Entwurfs 2.5. „vorhanden, gekapselt“ heißt: die Funktionen gibt es und
// rechnen heute; die Engine (Schritt 5) ruft sie unverändert über die Kennung.
namespace {
std::deque<Bausteinbeschreibung> &katalog()
{
    static std::deque<Bausteinbeschreibung> k = [] {
        std::deque<Bausteinbeschreibung> l;
        for (const Auswertungsbaustein &a : auswertungsbausteine())
            l.push_back({a.kennung, Facette::Auswertung, true, a.bezeichnung, {}, {}});
        auto neu = [&l](Bausteinbeschreibung b) {
            for (const auto &x : l)
                if (x.kennung == b.kennung)
                    return;
            l.push_back(std::move(b));
        };
        using P = Parameterregel;
        neu({"ziffernsumme@1", Facette::Auswertung, false, "neu (Mannschaft, H 12)", {}, {}});
        // Planung
        neu({"einzel-tso-runden@1", Facette::Planung, true,
             "schlageRundenfolgeVor, kreuzvorgabeErsteRunde, Sternchen (gekapselt)", {}, {"vorrunde", "endrunde"}});
        neu({"wdsf-open-runden@1", Facette::Planung, true,
             "wdsfOpenRundenfolge, wdsfGesetzteInFolgerunde, Form-Erkennung istWdsfOpenPaarturnier (gekapselt)", {},
             {"vorrunde", "endrunde"}});
        neu({"ajs-geltung@1", Facette::Planung, true, "ajsVorgesehen, ajsRundentypImTurnier, belegeAjsVor (gekapselt)", {}, {}});
        neu({"rundentabelle@1", Facette::Planung, false, "neu (Form wie WdsfOpenRundenzeile)",
             {P{"tabelle", Parametertyp::Liste, 0, 0, {}}}, {}});
        // Auswahl
        neu({"einzel-tso-schnitt@1", Facette::Auswahl, true, "bestimmeNaechsteRunde, schnittanalyse, Endrundengleichstand (gekapselt)",
             {}, {"zwischenrunde", "endrunde", "entscheidung"}});
        neu({"entscheidung@1", Facette::Auswahl, true, "Entscheidung::Turnierleitung, Runde::schnitt, schnittBegruendung", {},
             {"entscheidung"}});
        neu({kKreuzmehrheit, Facette::Auswahl, true, "kern/formation, mehrheitsschnitte (Formation G I 15.3, WDSF F.7)",
             {P{"mehrheit", Parametertyp::Text, 0, 0, {"mehrAlsHaelfte", "keine"}}, P{"mindestAnteil", Parametertyp::Bruch, 0, 0, {}},
              P{"zuWenige", Parametertyp::Text, 0, 0, {"kreuzsumme"}}, P{"hoechstens", Parametertyp::Zahl, 1, 99, {}},
              P{"beiMehr", Parametertyp::Text, 0, 0, {"kreuzsumme"}},
              P{"hoechstensBeiGleichstand", Parametertyp::Zahl, 1, 99, {}}, P{"mindestens", Parametertyp::Zahl, 1, 99, {}},
              P{"alleBis", Parametertyp::Zahl, 1, 99, {}},
              P{"mitBegruendungAb", Parametertyp::Zahl, 1, 99, {}}, P{"mitBegruendungBis", Parametertyp::Zahl, 1, 99, {}}},
             {"endrunde", "zwischenrunde", "entscheidung"}});
        neu({kKreuzschnitt, Facette::Auswahl, true, "kern/formation, kreuzschnitte (JMC Solo und Duo, TSO I 60.5)",
             {P{"mindestAnteil", Parametertyp::Bruch, 0, 0, {}}, P{"endrunde", Parametertyp::Zahl, 2, 99, {}},
              P{"endrundeBeiGleichstand", Parametertyp::Zahl, 2, 99, {}}},
             {"endrunde", "zwischenrunde", "endrundeMoeglich", "entscheidung"}});
        neu({kZielzahl, Facette::Auswahl, true, "kern/formation, zielzahlschnitte (Diamond Cup, TSO F I 4.12.3)",
             {P{"weiter", Parametertyp::Zahl, 2, 99, {}}, P{"hoechstens", Parametertyp::Zahl, 2, 99, {}},
              P{"runden", Parametertyp::Zahl, 2, 9, {}}},
             {"endrunde", "zwischenrunde", "entscheidung"}});
        neu({kAufsteiger, Facette::Auswahl, true, "kern/formation, aufsteigerschnitte (Hoffnungsrunde)",
             {P{"endrunde", Parametertyp::Zahl, 2, 99, {}}, P{"endrundeBeiGleichstand", Parametertyp::Zahl, 2, 99, {}},
              P{"majoritaet", Parametertyp::Text, 0, 0, {"hinweis", "pflicht"}}, P{"staerken", Parametertyp::Liste, 0, 0, {}}},
             {"endrunde", "zwischenrunde", "entscheidung"}});
        neu({kRundenstaerke, Facette::Auswahl, true, "kern/formation, staerkeschnitte (angestrebte Rundenstärke, TAF L.3.2 a)",
             {P{"staerken", Parametertyp::Liste, 0, 0, {}}, P{"endrunde", Parametertyp::Zahl, 2, 99, {}},
              P{"majoritaet", Parametertyp::Text, 0, 0, {"hinweis", "pflicht"}}},
             {"endrunde", "zwischenrunde", "entscheidung"}});
        neu({"rangschnitt@1", Facette::Auswahl, false, "neu (Teile aus AJS-Folgerunde)",
             {P{"zielgroesse", Parametertyp::ZahlOderText, 1, 999, {"ausPlanung"}},
              P{"gleichstand", Parametertyp::Text, 0, 0, {"geteilt", "entscheidung"}}},
             {}});
        neu({kPunkteschnitt, Facette::Auswahl, true, "kern/formation, punkteschnittVorschlag/-Hindernis (absolute Wertung, WDSF F.7)",
             {P{"mindestAnteil", Parametertyp::Bruch, 0, 0, {}}, P{"vorschlagAnteil", Parametertyp::Bruch, 0, 0, {}},
              P{"alleBis", Parametertyp::Zahl, 1, 99, {}}, P{"hoechstens", Parametertyp::Zahl, 1, 99, {}},
              P{"hoechstensBeiGleichstand", Parametertyp::Zahl, 1, 99, {}}, P{"vorschlag", Parametertyp::Zahl, 1, 99, {}},
              P{"turnierbaum", Parametertyp::Text, 0, 0, {"zweierpotenz"}}, P{"uebrige", Parametertyp::Zahl, 1, 99, {}}},
             {}});
        neu({kBegegnung, Facette::Auswahl, true, "kern/formation, begegnungsschnitte (K.-o., TAF E.1.7.4)", {}, {}});
        // Platzierung
        neu({"platz-nach-rangschluessel@1", Facette::Platzierung, true, "ausgeschiedenePaare, setzeGesamtergebnis", {}, {}});
        // Startfolge
        neu({"gruppen-gelost@1", Facette::Startfolge, true, "kern/auslosung", {}, {}});
        neu({kFolgeJeRunde, Facette::Startfolge, true, "kern/formation, loseStartfolge (Gruppen zu je einer Nummer)", {}, {}});
        neu({kFolgeAufAb, Facette::Startfolge, true, "kern/formation, loseStartfolge nach Startnummern (JMC, TSO I 17.2, 60.4.1)", {}, {}});
        neu({kSetzliste, Facette::Startfolge, true, "kern/formation, setzeBegegnungen", {}, {}});
        // Gleichstand
        neu({"stichrunde-skating@1", Facette::Gleichstand, true, "kern/stichrunde", {}, {}});
        neu({kUntereWr, Facette::Gleichstand, true, "kern/formation, loeseGleichstandMitGruppe (G I 19.3)", {}, {}});
        neu({"geteilt-mittelwert@1", Facette::Gleichstand, true, "werteTanz, plaetzeAusEndrunde", {}, {}});
        return l;
    }();
    return k;
}
} // namespace

const std::deque<Bausteinbeschreibung> &bausteinkatalog() { return katalog(); }

int endrundengroesse(const Bausteinbezug &b)
{
    for (const auto &[name, wert] : b.parameter)
        if (name == "endrunde")
            return std::atoi(wert.c_str());
    return 0;
}

namespace {

// „6,5,8“ zwischen den Klammern; leer, wenn falsch aufgebaut.
std::vector<int> leseZahlen(const std::string &text, std::size_t ab, std::size_t ende)
{
    std::vector<int> zahlen{0};
    for (std::size_t i = ab; i < ende; ++i) {
        if (text[i] == ',')
            zahlen.push_back(0);
        else if (text[i] == '[' || zahlen.back() > 999)
            return {};
        else
            zahlen.back() = zahlen.back() * 10 + (text[i] - '0');
    }
    return zahlen;
}

bool steigtAn(const Rundenstaerke &vorher, const Rundenstaerke &s)
{
    return s.ziel > vorher.ziel && s.mindestens >= vorher.mindestens && s.hoechstens >= vorher.hoechstens;
}

} // namespace

std::vector<Rundenstaerke> rundenstaerken(const Bausteinbezug &b)
{
    std::string text;
    for (const auto &[name, wert] : b.parameter)
        if (name == "staerken")
            text = wert;
    // Kanonisches JSON: „[[6,5,8],[12,10,14]]“. Andere Zeichen als Zahlen, Kommas und Klammern: falsch aufgebaut.
    if (text.size() < 4 || text.find_first_not_of("[]0123456789,") != std::string::npos)
        return {};
    std::vector<Rundenstaerke> l;
    for (std::size_t p = 1; p < text.size() && text[p] == '['; ++p) {
        const std::size_t ende = text.find(']', p);
        if (ende == std::string::npos)
            return {};
        const std::vector<int> zahlen = leseZahlen(text, p + 1, ende);
        if (zahlen.size() != 3)
            return {};
        const Rundenstaerke s{zahlen[0], zahlen[1], zahlen[2]};
        if (s.mindestens < 2 || s.ziel < s.mindestens || s.hoechstens < s.ziel || (!l.empty() && !steigtAn(l.back(), s)))
            return {};
        l.push_back(s);
        p = ende + 1;
        if (p >= text.size() || text[p] != ',')
            break;
    }
    return l;
}

void ergaenzeBausteinkatalog(const Bausteinbeschreibung &b)
{
    for (const auto &x : katalog())
        if (x.kennung == b.kennung)
            return;
    katalog().push_back(b);
}

const Bausteinbeschreibung *findeBaustein(const std::string &kennung)
{
    for (const auto &b : bausteinkatalog())
        if (b.kennung == kennung)
            return &b;
    return nullptr;
}

// --- Implizit aus Schema 1 ---------------------------------------------------

namespace {

Bausteinbezug bezug(const std::string &k)
{
    Bausteinbezug b;
    b.kennung = k;
    return b;
}

Ziel ziel(const std::string &z, const std::string &feld)
{
    Ziel x;
    x.ziel = z;
    x.feld = feld;
    return x;
}

Uebergang wennAusgang(const std::string &ausgang, Ziel z)
{
    Uebergang u;
    u.wenn.ausgang = ausgang;
    u.ziele.push_back(std::move(z));
    return u;
}

Uebergang sonst(Ziel z)
{
    Uebergang u;
    u.wenn.sonst = true;
    u.ziele.push_back(std::move(z));
    return u;
}

} // namespace

void lasseWertungZu(Phase &p, const std::string &wertung, const std::optional<Bausteinbezug> &auswahl,
                    const Kreuzvorgabe &kreuzvorgabe)
{
    Phase v = p;
    v.alternativen.clear();
    v.wertung = wertung;
    if (auswahl) {
        v.auswahl = auswahl;
        v.kreuzvorgabe = kreuzvorgabe;
    }
    p.alternativen.push_back(std::move(v));
}

std::vector<const Phase *> phasenvarianten(const Phase &p)
{
    std::vector<const Phase *> l{&p};
    for (const Phase &v : p.alternativen)
        l.push_back(&v);
    return l;
}

Ablaufdaten impliziteAblaufdaten(const Regelwerk &r)
{
    Ablaufdaten d;
    d.implizit = true;

    Wertungsschema kreuze;
    kreuze.name = "kreuze";
    kreuze.erfassung = "kreuze";
    kreuze.einheit = "tanz";
    kreuze.auswertung = bezug(kKreuzsumme);
    kreuze.rang = "hoeherBesser";
    kreuze.bekanntgabe = "geschlossen";
    d.wertungen.push_back(kreuze);

    Wertungsschema plaetze;
    plaetze.name = "plaetze-skating";
    plaetze.erfassung = "plaetze";
    plaetze.einheit = "tanz";
    plaetze.auswertung = bezug(kSkating);
    plaetze.rang = "niedrigerBesser";
    plaetze.bekanntgabe = "wahl";
    plaetze.sonderfaelle = {"lift", "ausfall"};
    d.wertungen.push_back(plaetze);

    const bool ajs = r.regeln.ajs.vorhanden;
    if (ajs) {
        Wertungsschema a;
        a.name = "ajs";
        a.erfassung = "ajsWerte";
        a.einheit = "tanz";
        a.auswertung = bezug(r.regeln.ajs.verfahren);
        a.rang = "hoeherBesser";
        a.bekanntgabe = "wahl";
        d.wertungen.push_back(a);
    }

    Ablaufdefinition e;
    e.name = "einzel";
    e.implizit = true;
    e.einzelfuehrung = true;
    e.kommentar = "implizit aus Schema 1 (Regel-Engine-Entwurf 2.6)";
    e.planung = bezug(r.regeln.runden.wdsfOpen.empty() ? "einzel-tso-runden@1" : "wdsf-open-runden@1");
    if (ajs)
        e.wertungswahl = bezug("ajs-geltung@1");
    // Einstieg nach dem Ausgang der Planung (wie legeErsteRundeAn). Kein Zweig
    // und keine Phase „sichtung“: die Planung liefert diesen Ausgang nicht, weil
    // der Kern keinen General Look als erste Runde anlegt (Review-Fund 4; die
    // Phase wäre vom Start aus nicht erreichbar). General-Look-Runden aus
    // Altdateien und Importen führt naechsterSchritt im impliziten Ablauf wie
    // bisher in die Endrunde mit allen Paaren (engine.cpp, Altdatenzweig).
    e.start.push_back(wennAusgang("endrunde", ziel("endrunde", "alle")));
    e.start.push_back(sonst(ziel("vorrunde", "alle")));

    auto auswahlphase = [ajs](const std::string &id, const std::string &name, bool wiederholbar) {
        Phase p;
        p.id = id;
        p.name = name;
        p.typ = Phasentyp::Auswahl;
        p.wertung = "kreuze";
        p.wiederholbar = wiederholbar;
        p.hoechstensAusRegeln = wiederholbar;
        p.startfolge = bezug("gruppen-gelost@1");
        p.kreuzvorgabe.art = "tabelle";
        p.auswahl = bezug("einzel-tso-schnitt@1");
        if (ajs) { // nach Punkten bestimmt die Chairperson, wie es weitergeht (kein Schnitt nach Kreuzen)
            Uebergang u;
            u.wenn.wertungen = {"ajs"};
            Ziel z;
            z.ziel = kZielEntscheidung;
            z.durch = "chairperson";
            z.optionen = {"zwischenrunde", "endrunde"};
            u.ziele.push_back(z);
            p.weiter.push_back(u);
        }
        p.weiter.push_back(wennAusgang("zwischenrunde", ziel("zwischenrunde", "gewaehlte")));
        p.weiter.push_back(wennAusgang("endrunde", ziel("endrunde", "gewaehlte")));
        Ziel ent;
        ent.ziel = kZielEntscheidung;
        ent.durch = "schnittgrenze";
        ent.begruendungPflicht = true;
        p.weiter.push_back(sonst(ent));
        p.ausgeschiedene = bezug("platz-nach-rangschluessel@1");
        if (ajs)
            lasseWertungZu(p, "ajs");
        return p;
    };
    e.phasen.push_back(auswahlphase("vorrunde", "Vorrunde", false));
    e.phasen.push_back(auswahlphase("zwischenrunde", "Zwischenrunde", true));
    Phase end;
    end.id = "endrunde";
    end.name = "Endrunde";
    end.typ = Phasentyp::Platzierung;
    end.wertung = "plaetze-skating";
    end.plaetzeAb = 1;
    if (ajs)
        lasseWertungZu(end, "ajs");
    e.phasen.push_back(end);
    if (auswertungAusRegeldatei(r.regeln.verfahrenFuer("stichrunde"))) {
        Stichrundenregel s1;
        s1.zweck = "platzEins";
        s1.baustein = bezug("stichrunde-skating@1");
        s1.baustein.durch = "gleichstandPlatzEins";
        Stichrundenregel s2;
        s2.zweck = "meisterschaft";
        s2.baustein = bezug("stichrunde-skating@1");
        e.stichrunde = {s1, s2};
    }
    for (Wertungsschema &w : d.wertungen)
        w.implizit = true;
    d.ablaeufe.push_back(e);

    for (const Wettbewerbsart &w : r.wettbewerbsarten) {
        Artablauf a;
        a.art = w.name;
        a.teilnehmer.art = "paar";
        a.ablauf = "einzel";
        a.implizit = true;
        d.arten.push_back(a);
    }
    return d;
}

void ergaenzeImplizitenAblauf(Regelwerk &r)
{
    Ablaufdaten &d = r.ablaeufe;
    bool noetig = false;
    for (const Artablauf &a : d.arten)
        noetig = noetig || a.ablauf == kAblaufImplizit;
    if (!noetig || d.ablaufdefinition("einzel"))
        return;
    const Ablaufdaten i = impliziteAblaufdaten(r);
    for (const Wertungsschema &w : i.wertungen)
        if (d.wertung(w.name))
            return;
    d.wertungen.insert(d.wertungen.end(), i.wertungen.begin(), i.wertungen.end());
    d.ablaeufe.insert(d.ablaeufe.end(), i.ablaeufe.begin(), i.ablaeufe.end());
    for (Artablauf &a : d.arten)
        if (a.ablauf == kAblaufImplizit) {
            a.ablauf = "einzel";
            a.implizit = true;
            if (a.teilnehmer.art.empty())
                a.teilnehmer.art = "paar";
        }
}

// --- Prüfung -----------------------------------------------------------------

namespace {

constexpr const char *kRollen[] = {"turnierleiter", "veranstalter", "chairperson"};
constexpr const char *kZustaendigSchluessel[] = {"gleichstandPlatzEins", "ersatzVorBeginn", "ersatzNachBeginn", "schnittgrenze"};

std::string liste(const std::vector<std::string> &l)
{
    std::string s;
    for (const auto &x : l)
        s += (s.empty() ? "" : ", ") + x;
    return s;
}

std::string q(const std::string &s) { return "„" + s + "“"; }

bool nennt(const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); }

// Führt einer der Übergänge in die Phase `id`, unmittelbar oder als Option einer Entscheidung?
bool fuehrtHinein(const std::vector<Uebergang> &l, const std::string &id)
{
    for (const Uebergang &u : l)
        for (const Ziel &z : u.ziele)
            if (z.ziel == id || nennt(z.optionen, id))
                return true;
    return false;
}

// Phasen eines Ablaufs als Graph; Knoten sind die Stellen in `phasen`.
class Ablaufgraph
{
public:
    explicit Ablaufgraph(const Ablaufdefinition &a) : m_a(a), m_n(a.phasen.size()), m_kanten(m_n), m_endetInEntscheidung(m_n, false)
    {
        for (const Uebergang &u : a.start)
            sammleZiele(u, m_start, m_startEntscheidung);
        for (const auto &folge : a.planungsfolgen)
            nimmPlanungsfolge(folge);
        if (a.start.empty() && a.planungsfolgen.empty())
            m_start.push_back(0); // ohne Einstieg und Planungsfolgen: erste Phase
        for (std::size_t i = 0; i < m_n; ++i)
            nimmPhase(i);
    }

    bool ohneStart() const { return m_start.empty(); }
    bool startEntscheidung() const { return m_startEntscheidung; }

    std::vector<bool> erreichbare() const
    {
        std::vector<bool> erreicht(m_n, false);
        std::vector<int> stapel = m_start;
        while (!stapel.empty()) {
            const int x = stapel.back();
            stapel.pop_back();
            if (erreicht[x])
                continue;
            erreicht[x] = true;
            for (int y : m_kanten[x])
                stapel.push_back(y);
        }
        return erreicht;
    }

    // Phasen, die zu einem Ende führen (Platzierung oder Entscheidung).
    std::vector<bool> mitEnde() const
    {
        std::vector<bool> ende(m_n, false);
        for (std::size_t i = 0; i < m_n; ++i)
            ende[i] = m_a.phasen[i].typ == Phasentyp::Platzierung || m_endetInEntscheidung[i];
        for (bool weiterSuchen = true; weiterSuchen;) {
            weiterSuchen = false;
            for (std::size_t i = 0; i < m_n; ++i)
                if (!ende[i] && std::any_of(m_kanten[i].begin(), m_kanten[i].end(), [&](int k) { return ende[k]; })) {
                    ende[i] = true;
                    weiterSuchen = true;
                }
        }
        return ende;
    }

    // Erster Kreis über mehrere Phasen: {letzte Phase darin, „a → b → a“}. Die Wiederholung einer Phase (Selbstkante) zählt nicht.
    std::optional<std::pair<std::size_t, std::string>> kreis() const
    {
        Suche s{std::vector<int>(m_n, 0), {}, {}};
        for (std::size_t i = 0; i < m_n && !s.kreis; ++i)
            if (s.farbe[i] == 0)
                besuche(static_cast<int>(i), s);
        return s.kreis;
    }

private:
    struct Suche
    {
        std::vector<int> farbe; // 0 neu, 1 auf dem Stapel, 2 fertig
        std::vector<int> weg;
        std::optional<std::pair<std::size_t, std::string>> kreis;
    };

    int index(const std::string &id) const
    {
        for (std::size_t i = 0; i < m_n; ++i)
            if (m_a.phasen[i].id == id)
                return static_cast<int>(i);
        return -1;
    }

    void sammleZiele(const Uebergang &u, std::vector<int> &aus, bool &entscheidung) const
    {
        for (const Ziel &z : u.ziele) {
            if (z.ziel == kZielEntscheidung) {
                entscheidung = true;
                for (const auto &o : z.optionen)
                    if (int k = index(o); k >= 0)
                        aus.push_back(k);
            } else if (int k = index(z.ziel); k >= 0) {
                aus.push_back(k);
            }
        }
    }

    void nimmPlanungsfolge(const std::vector<std::string> &folge)
    {
        if (!folge.empty())
            if (int k = index(folge.front()); k >= 0)
                m_start.push_back(k);
        for (std::size_t i = 1; i < folge.size(); ++i) {
            const int x = index(folge[i - 1]), y = index(folge[i]);
            if (x >= 0 && y >= 0)
                m_kanten[x].insert(y);
        }
    }

    void nimmPhase(std::size_t i)
    {
        const Phase &p = m_a.phasen[i];
        for (const Uebergang &u : p.weiter) {
            std::vector<int> aus;
            bool entscheidung = false;
            sammleZiele(u, aus, entscheidung);
            m_endetInEntscheidung[i] = m_endetInEntscheidung[i] || entscheidung;
            m_kanten[i].insert(aus.begin(), aus.end());
        }
        for (const std::string &f : {p.hoffnungsrunde, p.finalaufteilung.kleinesFinale, p.finalaufteilung.grossesFinale})
            if (const int k = f.empty() ? -1 : index(f); k >= 0)
                m_kanten[i].insert(k);
    }

    void besuche(int x, Suche &s) const
    {
        s.farbe[x] = 1;
        s.weg.push_back(x);
        for (int y : m_kanten[x]) {
            if (s.kreis)
                return;
            if (y == x)
                continue;
            if (s.farbe[y] == 1) {
                std::string text;
                for (auto it = std::find(s.weg.begin(), s.weg.end(), y); it != s.weg.end(); ++it)
                    text += m_a.phasen[*it].id + " → ";
                s.kreis = {static_cast<std::size_t>(x), text + m_a.phasen[y].id};
            } else if (s.farbe[y] == 0) {
                besuche(y, s);
            }
        }
        s.weg.pop_back();
        s.farbe[x] = 2;
    }

    const Ablaufdefinition &m_a;
    std::size_t m_n;
    std::vector<std::set<int>> m_kanten;
    std::vector<bool> m_endetInEntscheidung;
    std::vector<int> m_start;
    bool m_startEntscheidung = false;
};

class Pruefung
{
public:
    explicit Pruefung(Regelwerk &r) : r(r), d(r.ablaeufe) {}

    std::vector<Ablaufmeldung> fuehreAus()
    {
        for (const auto &w : r.wettbewerbsarten)
            for (const auto &f : w.turnierformen)
                alleFormen.insert(f.kuerzel);
        pruefeEindeutig();
        berechneOffeneKontexte();
        for (std::size_t i = 0; i < d.wertungen.size(); ++i)
            pruefeWertung(i);
        for (std::size_t i = 0; i < d.ablaeufe.size(); ++i)
            pruefeAblauf(i);
        for (std::size_t i = 0; i < d.arten.size(); ++i)
            pruefeArt(i);
        pruefeErfordert();
        berechneStartbarkeit();
        for (std::size_t i = 0; i < d.beispiele.size(); ++i)
            pruefeBeispiel(i);
        return m;
    }

private:
    Regelwerk &r;
    Ablaufdaten &d;
    std::vector<Ablaufmeldung> m;
    std::set<std::string> alleFormen;
    std::vector<bool> ablaufOffen, wertungOffen;
    std::vector<std::vector<bool>> phaseOffen;
    // Kennung → Fundorte (Pfad, im offenen Kontext?)
    std::map<std::string, std::vector<std::pair<std::string, bool>>> benutzt;

    void fehl(const std::string &pfad, const std::string &text) { m.push_back({pfad, text}); }

    static std::string ablaufPfad(const Ablaufdefinition &a) { return "ablaeufe." + a.name; }
    static std::string wertungPfad(const Wertungsschema &w) { return "wertungen." + w.name; }
    static std::string phasenPfad(const Ablaufdefinition &a, std::size_t i)
    {
        return ablaufPfad(a) + ".phasen[" + std::to_string(i) + "]";
    }
    std::string artPfad(std::size_t i) const { return "wettbewerbsarten[" + std::to_string(i) + "]"; }

    bool durchGueltig(const std::string &s) const
    {
        for (const char *x : kRollen)
            if (s == x)
                return true;
        for (const char *x : kZustaendigSchluessel)
            if (s == x)
                return true;
        return false;
    }

    void pruefeDurch(const std::string &pfad, const std::string &durch)
    {
        if (!durch.empty() && !durchGueltig(durch))
            fehl(pfad, "unbekannte Zuständigkeit " + q(durch)
                           + " (erlaubt: turnierleiter, veranstalter, chairperson oder ein Schlüssel aus regeln.zustaendig: "
                             "gleichstandPlatzEins, ersatzVorBeginn, ersatzNachBeginn, schnittgrenze)");
    }

    void pruefeForm(const std::string &pfad, const std::string &form)
    {
        if (!alleFormen.count(form))
            fehl(pfad, "unbekannte Turnierform " + q(form) + " (keine Wettbewerbsart der Datei führt sie)");
    }

    void pruefeEindeutig()
    {
        std::set<std::string> namen;
        for (const auto &w : d.wertungen)
            if (!namen.insert(w.name).second)
                fehl(wertungPfad(w), "Name doppelt");
        namen.clear();
        for (const auto &a : d.ablaeufe) {
            if (!namen.insert(a.name).second)
                fehl(ablaufPfad(a), "Name doppelt");
            std::set<std::string> ids;
            for (std::size_t i = 0; i < a.phasen.size(); ++i) {
                const Phase &p = a.phasen[i];
                if (!ids.insert(p.id).second)
                    fehl(phasenPfad(a, i) + ".id", "Phase " + q(p.id) + " doppelt");
                if (p.id == kZielEntscheidung)
                    fehl(phasenPfad(a, i) + ".id", "„entscheidung“ ist als Ziel reserviert und keine Phasenkennung");
            }
        }
        namen.clear();
        // Nur Schema 2: Schema-1-Dateien laden unverändert wie bisher.
        for (std::size_t i = 0; !d.implizit && i < r.wettbewerbsarten.size(); ++i)
            if (!namen.insert(r.wettbewerbsarten[i].name).second)
                fehl(artPfad(i) + ".name", "Wettbewerbsart " + q(r.wettbewerbsarten[i].name) + " doppelt");
        for (std::size_t i = 0; i < d.arten.size(); ++i)
            if (!r.wettbewerbsart(d.arten[i].art))
                fehl(artPfad(i) + ".name", "Angaben zu unbekannter Wettbewerbsart " + q(d.arten[i].art));
    }

    // Offener Kontext (Entwurf 2.2, Auftrag Schritt 4): Ein Baustein, den es
    // noch nicht gibt, darf nur dort stehen, wo der Status ausdrücklich „offen“
    // ist – am Verweis selbst, an der Phase, am Ablauf, am Wertungsschema oder
    // an allen Wettbewerbsarten, die den Ablauf bzw. die Wertung nutzen.
    void berechneOffeneKontexte()
    {
        ablaufOffen.assign(d.ablaeufe.size(), false);
        phaseOffen.assign(d.ablaeufe.size(), {});
        for (std::size_t i = 0; i < d.ablaeufe.size(); ++i) {
            const Ablaufdefinition &a = d.ablaeufe[i];
            bool genutzt = false, alleOffen = true;
            for (const auto &art : d.arten)
                if (nutztAblauf(art, a.name)) {
                    genutzt = true;
                    alleOffen = alleOffen && art.offen;
                }
            ablaufOffen[i] = a.offen || (genutzt && alleOffen);
            for (const auto &p : a.phasen)
                phaseOffen[i].push_back(p.offen || ablaufOffen[i]);
        }
        wertungOffen.assign(d.wertungen.size(), false);
        for (std::size_t w = 0; w < d.wertungen.size(); ++w) {
            bool genutzt = false, alleOffen = true;
            for (std::size_t i = 0; i < d.ablaeufe.size(); ++i)
                for (std::size_t k = 0; k < d.ablaeufe[i].phasen.size(); ++k)
                    if (d.ablaeufe[i].phasen[k].wertung == d.wertungen[w].name) {
                        genutzt = true;
                        alleOffen = alleOffen && phaseOffen[i][k];
                    }
            wertungOffen[w] = d.wertungen[w].offen || (genutzt && alleOffen);
        }
    }

    static bool nutztAblauf(const Artablauf &art, const std::string &name)
    {
        if (art.ablauf == name)
            return true;
        for (const auto &[f, a] : art.ablaufJeForm)
            if (a == name)
                return true;
        return std::any_of(art.ablaufJeStartgruppe.begin(), art.ablaufJeStartgruppe.end(), [&](const Gruppenablauf &g) { return g.ablauf == name; });
    }

    // Laufende Turniere erkennen ihren Ablauf an der Phase der ersten Runde (ablaufDesTurniers): Auswahlphasen des
    // Gruppenablaufs dürfen deshalb im sonst geltenden Ablauf nicht vorkommen.
    void pruefeGruppenablaeufe(const Artablauf &art, const Wettbewerbsart *w, const std::string &W)
    {
        for (std::size_t i = 0; i < art.ablaufJeStartgruppe.size(); ++i) {
            const Gruppenablauf &g = art.ablaufJeStartgruppe[i];
            const std::string G = W + ".ablaufJeStartgruppe[" + std::to_string(i) + "]";
            if (w && !nennt(w->startgruppen, g.startgruppe))
                fehl(G + ".startgruppe", "Startgruppe " + q(g.startgruppe) + " gibt es in dieser Wettbewerbsart nicht");
            const Ablaufdefinition *a = d.ablaufdefinition(g.ablauf);
            if (!a)
                fehl(G + ".ablauf", "Ablauf " + q(g.ablauf) + " gibt es nicht");
            for (const std::string &f : g.turnierformen) {
                if (w && !w->turnierform(f))
                    fehl(G + ".turnierformen", "Turnierform " + q(f) + " gibt es in dieser Wettbewerbsart nicht");
                for (std::size_t k = 0; k < i; ++k)
                    if (const Gruppenablauf &x = art.ablaufJeStartgruppe[k]; x.startgruppe == g.startgruppe && nennt(x.turnierformen, f))
                        fehl(G + ".turnierformen", "Turnierform " + q(f) + " steht für " + q(g.startgruppe) + " schon in Eintrag " + std::to_string(k));
                pruefeUnterscheidbar(a, d.ablaufdefinition(art.ablaufFuer(f)), G);
            }
        }
    }

    void pruefeUnterscheidbar(const Ablaufdefinition *a, const Ablaufdefinition *sonst, const std::string &G)
    {
        if (!a || !sonst || sonst == a)
            return;
        for (const Phase &p : a->phasen)
            if (p.typ != Phasentyp::Platzierung && sonst->phase(p.id))
                fehl(G + ".ablauf", "Phase " + q(p.id) + " heißt im Ablauf " + q(sonst->name) + " genauso; laufende Turniere wären nicht zu unterscheiden");
    }

    void pruefeBezug(const Bausteinbezug &b, const std::string &pfad, Facette erwartet, bool kontextOffen)
    {
        pruefeDurch(pfad + ".durch", b.durch);
        if (b.kennung.empty()) {
            if (!b.offen)
                fehl(pfad + ".baustein", "fehlt (Pflichtfeld)");
            return;
        }
        const bool offenHier = kontextOffen || b.offen;
        benutzt[b.kennung].push_back({pfad, offenHier});
        const Bausteinbeschreibung *k = findeBaustein(b.kennung);
        if (!k) {
            // Eine Kennung, die der Katalog nicht kennt, braucht „offen“ am
            // Verweis selbst: Ein offener Zusammenhang (Art, Ablauf, Phase)
            // soll keinen Tippfehler wie „kreuzmehrhiet@1“ durchlassen.
            if (!b.offen)
                fehl(pfad + ".baustein", "unbekannter Baustein " + q(b.kennung)
                                             + " (in diesem Programmstand nicht vorhanden; zulässig nur mit „status“: „offen“ "
                                               "am Verweis selbst)");
            return;
        }
        if (k->facette != erwartet)
            fehl(pfad + ".baustein", "Baustein " + q(b.kennung) + " rechnet für die Facette " + facettenName(k->facette)
                                         + ", hier ist " + facettenName(erwartet) + " verlangt");
        else if (!k->umgesetzt && !offenHier)
            fehl(pfad + ".baustein", "Baustein " + q(b.kennung)
                                         + " ist in diesem Programmstand noch nicht umgesetzt; zulässig nur in einer Phase, "
                                           "einem Ablauf, einer Wertung oder Wettbewerbsart mit „status“: „offen“");
    }

    void pruefeWertung(std::size_t wi)
    {
        const Wertungsschema &w = d.wertungen[wi];
        const std::string W = wertungPfad(w);
        const bool offen = wertungOffen[wi];
        if (w.auswertung)
            pruefeBezug(*w.auswertung, W + ".auswertung", Facette::Auswertung, offen);
        for (std::size_t i = 0; i < w.gleichstand.size(); ++i)
            pruefeBezug(w.gleichstand[i], W + ".gleichstand[" + std::to_string(i) + "]", Facette::Gleichstand, offen);
        // Entwurf 4.5: Einheit „vortrag“ nicht mit Skating über mehrere Tänze.
        if (w.einheit == "vortrag" && w.auswertung && w.auswertung->kennung == kSkating)
            fehl(W + ".auswertung", "skating@1 rechnet über mehrere Tänze; bei Einheit „vortrag“ ist majoritaet@1 zu verwenden");
        if (w.wrGruppen && w.wrGruppen->gebiete.size() > 0 && w.wrGruppen->gebiete.size() != w.wrGruppen->namen.size())
            fehl(W + ".wrGruppen.gebiete", "je Gruppe in namen eine Liste von Wertungsgebieten erwartet");
        bool genutzt = d.implizit || w.implizit;
        for (const auto &a : d.ablaeufe)
            for (const auto &p : a.phasen)
                for (const Phase *v : phasenvarianten(p))
                    genutzt = genutzt || v->wertung == w.name;
        if (!genutzt)
            fehl(W, "wird von keiner Phase verwendet");
    }

    void pruefeBedingung(const Bedingung &b, const std::string &pfad, const Ablaufdefinition &a,
                         const Bausteinbeschreibung *ausgangsquelle, const std::string &quellenText, const Phase *von)
    {
        const bool istStart = von == nullptr;
        for (std::size_t i = 0; i < b.wertungen.size(); ++i) {
            const std::string W = pfad + ".wertung[" + std::to_string(i) + "]";
            if (istStart) {
                fehl(W, "„wertung“ gibt es erst nach einer Runde, nicht beim Einstieg");
                continue;
            }
            const auto l = phasenvarianten(*von);
            if (std::none_of(l.begin(), l.end(), [&](const Phase *v) { return v->wertung == b.wertungen[i]; }))
                fehl(W, "Wertung " + q(b.wertungen[i]) + " ist in Phase " + q(von->id) + " nicht zugelassen");
        }
        pruefeAusgang(b, pfad, ausgangsquelle, quellenText, von);
        if (istStart && (b.gewaehlt.gesetzt() || b.uebrige.gesetzt()))
            fehl(pfad, "„gewaehlt“ und „uebrige“ gibt es erst nach einer Auswahl, nicht beim Einstieg");
        if (!b.getanztPhase.empty() && !a.phase(b.getanztPhase))
            fehl(pfad + ".getanzt.phase", "Phase " + q(b.getanztPhase) + " gibt es im Ablauf nicht");
        for (std::size_t i = 0; i < b.turnierformen.size(); ++i)
            pruefeForm(pfad + ".turnierform[" + std::to_string(i) + "]", b.turnierformen[i]);
    }

    void pruefeAusgang(const Bedingung &b, const std::string &pfad, const Bausteinbeschreibung *ausgangsquelle, const std::string &quellenText,
                       const Phase *von)
    {
        if (b.ausgang.empty())
            return;
        // Eine andere Wertung kann eine eigene Auswahl mit eigenen Ausgängen haben.
        if (von)
            for (const Phase &v : von->alternativen)
                if (const Bausteinbeschreibung *x = v.auswahl ? findeBaustein(v.auswahl->kennung) : nullptr; x && nennt(x->ausgaenge, b.ausgang))
                    return;
        if (!ausgangsquelle) {
            if (quellenText.empty())
                fehl(pfad + ".ausgang", "Bedingung „ausgang“ braucht einen Baustein, der Ausgänge liefert (hier keiner)");
        } else if (!nennt(ausgangsquelle->ausgaenge, b.ausgang)) {
            fehl(pfad + ".ausgang", "Ausgang " + q(b.ausgang) + " liefert " + ausgangsquelle->kennung + " nicht (liefert: "
                                        + (ausgangsquelle->ausgaenge.empty() ? std::string("keine") : liste(ausgangsquelle->ausgaenge))
                                        + ")");
        }
    }

    void pruefeUebergaenge(const std::vector<Uebergang> &l, const std::string &pfad, const Ablaufdefinition &a, const Phase *von,
                           bool kontextOffen, const std::optional<Bausteinbezug> &ausgangsbezug)
    {
        const Bausteinbeschreibung *quelle = nullptr;
        std::string quellenText;
        if (ausgangsbezug && !ausgangsbezug->kennung.empty()) {
            quelle = findeBaustein(ausgangsbezug->kennung);
            if (!quelle)
                quellenText = ausgangsbezug->kennung; // unbekannt: Fehler steht am Verweis
        } else if (ausgangsbezug && ausgangsbezug->offen) {
            quellenText = "offen";
        }
        for (std::size_t i = 0; i < l.size(); ++i) {
            const Uebergang &u = l[i];
            const std::string U = pfad + "[" + std::to_string(i) + "]";
            if (u.wenn.sonst && i + 1 != l.size())
                fehl(U + ".sonst", "„sonst“ ist nur als letzter Eintrag erlaubt");
            if (!u.wenn.sonst)
                pruefeBedingung(u.wenn, U + ".wenn", a, quelle, quellenText, von);
            if (u.uebrige)
                pruefeBezug(*u.uebrige, U + ".uebrige", Facette::Platzierung, kontextOffen);
            for (std::size_t k = 0; k < u.ziele.size(); ++k)
                pruefeZiel(u.ziele[k], U + ".ziele[" + std::to_string(k) + "]", a, von);
        }
        if (!l.empty() && !l.back().wenn.sonst)
            fehl(pfad + "[" + std::to_string(l.size() - 1) + "]",
                 "der letzte Eintrag muss {\"sonst\": true} sein (erster Treffer gilt; ohne „sonst“ bliebe ein Fall offen)");
    }

    void pruefeZiel(const Ziel &z, const std::string &Z, const Ablaufdefinition &a, const Phase *von)
    {
        if (z.ziel == kZielEntscheidung) {
            if (z.durch.empty())
                fehl(Z + ".durch", "fehlt (Pflichtfeld bei Ziel „entscheidung“)");
            pruefeDurch(Z + ".durch", z.durch);
            for (std::size_t o = 0; o < z.optionen.size(); ++o)
                if (!a.phase(z.optionen[o]))
                    fehl(Z + ".optionen[" + std::to_string(o) + "]", "Phase " + q(z.optionen[o]) + " gibt es im Ablauf nicht");
            return;
        }
        const Phase *p = a.phase(z.ziel);
        if (!p)
            fehl(Z + ".ziel", "Phase " + q(z.ziel) + " gibt es im Ablauf nicht");
        if (!von && z.feld != "alle")
            fehl(Z + ".feld", "beim Einstieg nur „alle“");
        if (von && p == von && !von->wiederholbar)
            fehl(Z + ".ziel", "Phase " + q(von->id) + " zeigt auf sich selbst, ist aber nicht „wiederholbar“");
    }

    // Platzbereiche: Ziele, die gemeinsam erreicht werden (ein Übergang, oder
    // je Option einer Entscheidung, oder Ende einer Planungsfolge), enthalten
    // genau eine Platzierungsphase mit „ab“; jede mit „anschliessendAn“ hängt
    // an einer Phase derselben Gruppe.
    void pruefePlatzgruppe(const Ablaufdefinition &a, const std::vector<std::string> &ziele, const std::string &pfad)
    {
        std::vector<const Phase *> pl;
        for (const auto &z : ziele)
            if (const Phase *p = a.phase(z); p && p->typ == Phasentyp::Platzierung)
                pl.push_back(p);
        if (pl.empty())
            return;
        int mitAb = 0;
        for (const Phase *p : pl) {
            if (p->plaetzeAb > 0)
                ++mitAb;
            else if (!p->anschliessendAn.empty()
                     && std::find(ziele.begin(), ziele.end(), p->anschliessendAn) == ziele.end())
                fehl(pfad, "Platzbereich von " + q(p->id) + " schließt an " + q(p->anschliessendAn)
                               + " an, die hier nicht zugleich erreicht wird");
        }
        if (mitAb != 1)
            fehl(pfad, "auf diesem Weg vergeben " + std::to_string(mitAb)
                           + " Platzierungsphasen Plätze „ab“; genau eine erwartet (Entwurf 4.5)");
    }

    // „hoechstens": "ausRegeln" (Review-Fund 2): Die Höchstzahl aus
    // regeln.runden.zwischenrundenHoechstens rechnet nur die Schnittanalyse von
    // einzel-tso-schnitt@1, nicht die Engine. Daher nur zulässig, wenn die Phase
    // selbst damit auswählt (ihre Wiederholungen begrenzt die Schnittanalyse).
    // Von außen führt höchstens ein Übergang je Weg hinein (Kreise über mehrere
    // Phasen lehnt die Graphprüfung ab), also mit null getanzten Runden; wählt
    // dort kein einzel-tso-schnitt@1 (Einstieg, andere Auswahl, Entscheidung),
    // muss die Regel für jede Starterzahl mindestens eine Zwischenrunde erlauben.
    void pruefeHoechstensAusRegeln(const Ablaufdefinition &a)
    {
        const auto &grenzen = r.regeln.runden.zwischenrundenHoechstens;
        const bool immerEine = !grenzen.empty() && grenzen.front().abPaare <= 0
                               && std::all_of(grenzen.begin(), grenzen.end(), [](const auto &g) { return g.hoechstens >= 1; });
        for (std::size_t i = 0; i < a.phasen.size(); ++i) {
            const Phase &p = a.phasen[i];
            if (!p.hoechstensAusRegeln)
                continue;
            const std::string P = phasenPfad(a, i) + ".hoechstens";
            if (!nachEinzelschnitt(p)) {
                fehl(P, "„ausRegeln“ nur mit Auswahl einzel-tso-schnitt@1 (nur dessen Schnittanalyse rechnet "
                        "regeln.runden.zwischenrundenHoechstens)");
                continue;
            }
            if (const std::string von = immerEine ? std::string() : eingangOhneEinzelschnitt(a, p); !von.empty())
                fehl(P, "„ausRegeln“: von " + von + " führt ein Übergang ohne einzel-tso-schnitt@1 hinein, aber "
                        "regeln.runden.zwischenrundenHoechstens erlaubt nicht für jede Starterzahl eine Zwischenrunde");
        }
    }

    static bool nachEinzelschnitt(const Phase &p) { return p.auswahl && p.auswahl->kennung == "einzel-tso-schnitt@1"; }

    static std::string eingangOhneEinzelschnitt(const Ablaufdefinition &a, const Phase &p)
    {
        if (fuehrtHinein(a.start, p.id))
            return "dem Einstieg";
        for (const Phase &x : a.phasen)
            if (x.id != p.id && !nachEinzelschnitt(x) && fuehrtHinein(x.weiter, p.id))
                return "Phase " + q(x.id);
        return {};
    }

    // „finalaufteilung“: zwei Platzierungsphasen, das Kleine Finale schließt an das Große an und wird nur so erreicht.
    void pruefeFinalaufteilung(const Ablaufdefinition &a, const Phase &p, const std::string &P)
    {
        if (!p.finalaufteilung.vorgesehen())
            return;
        const std::string F = P + ".finalaufteilung";
        if (p.typ != Phasentyp::Auswahl)
            return fehl(F, "nur bei Typ auswahl");
        const Phase *k = a.phase(p.finalaufteilung.kleinesFinale), *g = a.phase(p.finalaufteilung.grossesFinale);
        if (!k || !g || k == g)
            return fehl(F, "zwei verschiedene Phasen des Ablaufs erwartet");
        if (k->typ != Phasentyp::Platzierung || k->anschliessendAn != g->id)
            fehl(F, "Phase " + q(k->id) + " braucht Typ platzierung und Plätze anschließend an " + q(g->id));
        if (g->typ != Phasentyp::Platzierung || g->plaetzeAb != 1)
            fehl(F, "Phase " + q(g->id) + " braucht Typ platzierung und Plätze ab 1");
    }

    // „hoffnungsrunde“: eigene Auswahlphase mit aufsteiger@1, die nur auf diesem Weg erreicht wird.
    void pruefeHoffnungsrunde(const Ablaufdefinition &a, const Phase &p, const std::string &P)
    {
        if (p.auswahl && p.auswahl->kennung == kAufsteiger) {
            const auto von = std::count_if(a.phasen.begin(), a.phasen.end(), [&](const Phase &x) { return x.hoffnungsrunde == p.id; });
            if (von != 1)
                fehl(P + ".auswahl", std::string(kAufsteiger) + " nur in einer Phase, die genau eine andere als „hoffnungsrunde“ nennt");
        }
        if (p.hoffnungsrunde.empty())
            return;
        const std::string H = P + ".hoffnungsrunde";
        if (p.typ != Phasentyp::Auswahl)
            return fehl(H, "nur bei Typ auswahl");
        if (p.wiederholbar)
            fehl(H, "nicht bei „wiederholbar“: sie wird höchstens einmal eingeschoben");
        const Phase *h = a.phase(p.hoffnungsrunde);
        if (!h || h == &p)
            return fehl(H, h ? "eine andere Phase erwartet" : "Phase " + q(p.hoffnungsrunde) + " gibt es im Ablauf nicht");
        pruefeAlsHoffnungsrunde(*h, H);
        bool sonst = fuehrtHinein(a.start, h->id);
        for (const Phase &x : a.phasen)
            sonst = sonst || fuehrtHinein(x.weiter, h->id);
        for (const auto &folge : a.planungsfolgen)
            sonst = sonst || nennt(folge, h->id);
        if (sonst)
            fehl(H, "in die Phase " + q(h->id) + " führt außerdem ein Übergang; sie wird nur auf Wunsch der Turnierleitung eingeschoben");
    }

    // Was in der Phase `h` stehen muss, die als Hoffnungsrunde dient.
    void pruefeAlsHoffnungsrunde(const Phase &h, const std::string &H)
    {
        if (h.typ != Phasentyp::Auswahl || !h.auswahl || h.auswahl->kennung != kAufsteiger)
            fehl(H, "Phase " + q(h.id) + " braucht Typ auswahl und die Auswahl " + kAufsteiger);
        if (h.wiederholbar || !h.hoffnungsrunde.empty())
            fehl(H, "Phase " + q(h.id) + " darf weder wiederholbar sein noch selbst eine Hoffnungsrunde nennen");
        if (!h.kreuzvorgabe.art.empty() || !h.kreuzvorgabe.jeForm.empty())
            fehl(H, "Phase " + q(h.id) + ": „kreuzvorgabe“ nicht zulässig, verlangt werden so viele Kreuze wie Aufsteiger");
        for (const Uebergang &u : h.weiter)
            for (const Ziel &z : u.ziele)
                if (z.ziel != kZielEntscheidung && z.feld != "gewaehlte")
                    fehl(H, "Phase " + q(h.id) + ": als Feld nur „gewaehlte“ (direkt Qualifizierte und Aufsteiger)");
    }

    // rundenstaerke@1 rechnet nur mit den Stärken und der größten Endrunde.
    void pruefeRundenstaerke(const Phase &p, const std::string &P)
    {
        if (!p.auswahl || p.auswahl->offen)
            return;
        // Nach der Hoffnungsrunde freiwillig: Spielraum der nächsten Runde samt den direkt Qualifizierten.
        const bool aufsteiger = p.auswahl->kennung == kAufsteiger
            && std::any_of(p.auswahl->parameter.begin(), p.auswahl->parameter.end(), [](const auto &x) { return x.first == "staerken"; });
        if (p.auswahl->kennung != kRundenstaerke && !aufsteiger)
            return;
        const std::vector<Rundenstaerke> l = rundenstaerken(*p.auswahl);
        const std::string S = P + ".auswahl.parameter";
        if (l.empty())
            return fehl(S + ".staerken", "Liste [[Ziel, mindestens, höchstens], …] erwartet, aufsteigend, mindestens ist wenigstens 2");
        if (endrundengroesse(*p.auswahl) < l.front().hoechstens)
            fehl(S + ".endrunde", "fehlt oder ist kleiner als die kleinste Rundenstärke");
    }

    // Tänze der Phase: in jeder Wettbewerbsart mit diesem Ablauf muss es sie geben, sonst tanzte die Runde still alle.
    void pruefePhasentaenze(const Ablaufdefinition &a, const Phase &p, const std::string &P)
    {
        for (std::size_t i = 0; i < d.arten.size() && i < r.wettbewerbsarten.size(); ++i) {
            if (p.taenzeImWechsel.empty() || !nutztAblauf(d.arten[i], a.name))
                continue;
            for (const auto &folge : p.taenzeImWechsel)
                for (const std::string &tanz : folge)
                    for (const Turnierart &x : r.wettbewerbsarten[i].turnierarten)
                        if (std::find(x.taenze.begin(), x.taenze.end(), tanz) == x.taenze.end())
                            fehl(P + ".taenze", "Tanz " + q(tanz) + " gibt es in " + q(r.wettbewerbsarten[i].name) + ", Turnierart " + q(x.name) + " nicht");
        }
    }

    void pruefeAblauf(std::size_t ai)
    {
        Ablaufdefinition &a = d.ablaeufe[ai];
        const std::string A = ablaufPfad(a);
        if (a.phasen.empty()) {
            fehl(A + ".phasen", "mindestens eine Phase erwartet");
            return;
        }
        if (a.planung)
            pruefeBezug(*a.planung, A + ".planung", Facette::Planung, ablaufOffen[ai]);
        if (a.wertungswahl)
            pruefeBezug(*a.wertungswahl, A + ".wertungswahl", Facette::Planung, ablaufOffen[ai]);
        pruefeUebergaenge(a.start, A + ".start", a, nullptr, ablaufOffen[ai], a.planung);
        // Planung mit benannten Ausgängen, aber ohne „start“: die Engine stiege
        // sonst mit der ersten Phase ein und überginge die Ausgänge (Review-Fund 4).
        if (a.start.empty() && a.planungsfolgen.empty() && a.planung && !a.planung->kennung.empty())
            if (const Bausteinbeschreibung *pb = findeBaustein(a.planung->kennung); pb && !pb->ausgaenge.empty())
                fehl(A + ".start", "fehlt: die Planung " + a.planung->kennung + " liefert Ausgänge (" + liste(pb->ausgaenge)
                                       + "), ohne „start“ würden sie übergangen");

        for (std::size_t i = 0; i < a.phasen.size(); ++i)
            pruefePhase(a, a.phasen[i], phasenPfad(a, i), phaseOffen[ai][i]);
        for (std::size_t i = 0; i < a.stichrunde.size(); ++i) {
            const Stichrundenregel &s = a.stichrunde[i];
            const std::string S = A + ".stichrunde[" + std::to_string(i) + "]";
            pruefeBezug(s.baustein, S, Facette::Gleichstand, ablaufOffen[ai]);
            for (std::size_t k = 0; k < s.turnierformen.size(); ++k)
                pruefeForm(S + ".turnierform[" + std::to_string(k) + "]", s.turnierformen[k]);
            if (s.platzBis < s.platzVon)
                fehl(S + ".plaetze", "bis kleiner als von");
        }
        for (std::size_t i = 0; i < a.pflichtschritte.size(); ++i)
            if (a.pflichtschritte[i].vor != "ersteRunde" && !a.phase(a.pflichtschritte[i].vor))
                fehl(A + ".pflichtschritte[" + std::to_string(i) + "].vor", "„ersteRunde“ oder eine Phase des Ablaufs erwartet");
        pruefeHoechstensAusRegeln(a);
        pruefeGraph(ai);
        bool genutzt = false;
        for (const auto &art : d.arten)
            genutzt = genutzt || nutztAblauf(art, a.name);
        if (!genutzt)
            fehl(A, "wird von keiner Wettbewerbsart verwendet");
    }

    void pruefePhase(const Ablaufdefinition &a, const Phase &p, const std::string &P, bool offen)
    {
        pruefePflichtfelder(a, p, P);
        pruefeHoffnungsrunde(a, p, P);
        pruefeFinalaufteilung(a, p, P);
        pruefeRundenstaerke(p, P);
        pruefePhasentaenze(a, p, P);
        if (p.wiederholbar && p.hoechstens <= 0 && !p.hoechstensAusRegeln)
            fehl(P + ".hoechstens", "fehlt (Pflichtfeld bei „wiederholbar“: Zahl oder „ausRegeln“)");
        if (!p.wiederholbar && (p.hoechstens > 0 || p.hoechstensAusRegeln))
            fehl(P + ".hoechstens", "nur bei „wiederholbar“");
        if (p.startfolge)
            pruefeBezug(*p.startfolge, P + ".startfolge", Facette::Startfolge, offen);
        if (p.auswahl)
            pruefeBezug(*p.auswahl, P + ".auswahl", Facette::Auswahl, offen);
        if (p.ausgeschiedene)
            pruefeBezug(*p.ausgeschiedene, P + ".ausgeschiedene", Facette::Platzierung, offen);
        for (std::size_t k = 0; k < p.kreuzvorgabe.jeForm.size(); ++k)
            pruefeForm(P + ".kreuzvorgabe.jeForm." + p.kreuzvorgabe.jeForm[k].first, p.kreuzvorgabe.jeForm[k].first);
        pruefeUebergaenge(p.weiter, P + ".weiter", a, &p, offen, p.auswahl);
        pruefeWeitereWertungen(p, P, offen);
    }

    void pruefePflichtfelder(const Ablaufdefinition &a, const Phase &p, const std::string &P)
    {
        if (p.typ == Phasentyp::Sichtung) {
            if (!p.wertung.empty() && !d.wertung(p.wertung))
                fehl(P + ".wertung", "Wertungsschema " + q(p.wertung) + " gibt es nicht");
        } else if (p.wertung.empty()) {
            fehl(P + ".wertung", "fehlt (Pflichtfeld bei Typ " + std::string(phasentypName(p.typ)) + ")");
        } else if (!d.wertung(p.wertung)) {
            fehl(P + ".wertung", "Wertungsschema " + q(p.wertung) + " gibt es nicht");
        }
        if (p.typ == Phasentyp::Auswahl && !p.auswahl)
            fehl(P + ".auswahl", "fehlt (Pflichtfeld bei Typ auswahl)");
        if (p.typ != Phasentyp::Auswahl && p.auswahl)
            fehl(P + ".auswahl", "nur bei Typ auswahl");
        if (p.typ == Phasentyp::Platzierung) {
            pruefePlaetze(a, p, P);
        } else {
            if (p.weiter.empty())
                fehl(P + ".weiter", "fehlt (Pflichtfeld bei Typ " + std::string(phasentypName(p.typ)) + ")");
            if (p.plaetzeAb > 0 || !p.anschliessendAn.empty())
                fehl(P + ".plaetze", "nur bei Typ platzierung");
        }
    }

    void pruefePlaetze(const Ablaufdefinition &a, const Phase &p, const std::string &P)
    {
        if (!p.weiter.empty())
            fehl(P + ".weiter", "eine Phase vom Typ platzierung ist ein Ende; „weiter“ nicht zulässig");
        if (p.plaetzeAb <= 0 && p.anschliessendAn.empty())
            fehl(P + ".plaetze", "fehlt (Pflichtfeld bei Typ platzierung)");
        if (p.anschliessendAn.empty())
            return;
        const Phase *b = a.phase(p.anschliessendAn);
        if (!b)
            fehl(P + ".plaetze.anschliessendAn", "Phase " + q(p.anschliessendAn) + " gibt es im Ablauf nicht");
        else if (b->typ != Phasentyp::Platzierung)
            fehl(P + ".plaetze.anschliessendAn", "Phase " + q(p.anschliessendAn) + " vergibt keine Plätze");
    }

    void pruefeWeitereWertungen(const Phase &p, const std::string &P, bool offen)
    {
        if (!p.alternativen.empty() && p.typ == Phasentyp::Sichtung)
            fehl(P + ".weitereWertungen", "nicht bei Typ sichtung");
        std::set<std::string> zugelassen{p.wertung};
        for (std::size_t k = 0; k < p.alternativen.size(); ++k) {
            const Phase &v = p.alternativen[k];
            const std::string V = P + ".weitereWertungen[" + std::to_string(k) + "]";
            if (!d.wertung(v.wertung))
                fehl(V, "Wertungsschema " + q(v.wertung) + " gibt es nicht");
            if (!zugelassen.insert(v.wertung).second)
                fehl(V, "Wertung " + q(v.wertung) + " ist in dieser Phase schon zugelassen");
            if (v.auswahl && (!p.auswahl || v.auswahl->kennung != p.auswahl->kennung)) {
                if (p.typ != Phasentyp::Auswahl)
                    fehl(V + ".auswahl", "nur bei Typ auswahl");
                pruefeBezug(*v.auswahl, V + ".auswahl", Facette::Auswahl, offen);
            }
        }
    }

    // Graph (Entwurf 4.5): Start vorhanden, Erreichbarkeit, Ende, Kreise.
    void pruefeGraph(std::size_t ai)
    {
        const Ablaufdefinition &a = d.ablaeufe[ai];
        const std::string A = ablaufPfad(a);
        const Ablaufgraph graph(a);
        if (graph.ohneStart())
            fehl(A + ".start", graph.startEntscheidung() ? "keine Startphase (eine Entscheidung ohne Optionen ist kein Einstieg)"
                                                         : "keine Startphase");
        const std::vector<bool> erreicht = graph.erreichbare(), fuehrtZumEnde = graph.mitEnde();
        bool endeErreichbar = false;
        for (std::size_t i = 0; i < a.phasen.size(); ++i) {
            if (!erreicht[i])
                fehl(phasenPfad(a, i), "Phase " + q(a.phasen[i].id) + " ist vom Start aus nicht erreichbar");
            endeErreichbar = endeErreichbar || (erreicht[i] && a.phasen[i].typ == Phasentyp::Platzierung);
        }
        if (!endeErreichbar)
            fehl(A + ".phasen", "kein Ende: keine erreichbare Phase vom Typ platzierung");
        for (std::size_t i = 0; i < a.phasen.size(); ++i)
            if (erreicht[i] && !fuehrtZumEnde[i])
                fehl(phasenPfad(a, i), "von Phase " + q(a.phasen[i].id) + " führt kein Weg zu einer Platzierung oder Entscheidung");
        // Kreise: nur die Wiederholung einer Phase mit „wiederholbar“ (Selbstkante).
        if (const auto kreis = graph.kreis())
            fehl(phasenPfad(a, kreis->first) + ".weiter", "Kreis über die Phasen " + kreis->second
                                                              + "; erlaubt ist nur die Wiederholung einer Phase mit „wiederholbar“");
        pruefePlatzbereiche(a);
    }

    // Platzbereiche je gemeinsam erreichter Zielgruppe, „anschliessendAn“ ohne Kreis.
    void pruefePlatzbereiche(const Ablaufdefinition &a)
    {
        const std::string A = ablaufPfad(a);
        pruefeZielgruppen(a, a.start, A + ".start");
        for (std::size_t i = 0; i < a.phasen.size(); ++i)
            pruefeZielgruppen(a, a.phasen[i].weiter, phasenPfad(a, i) + ".weiter");
        for (std::size_t i = 0; i < a.planungsfolgen.size(); ++i)
            if (!a.planungsfolgen[i].empty())
                pruefePlatzgruppe(a, {a.planungsfolgen[i].back()},
                                  A + ".planung.parameter.tabelle[" + std::to_string(i) + "].folge");
        for (std::size_t i = 0; i < a.phasen.size(); ++i) {
            std::set<std::string> gesehen;
            const Phase *p = &a.phasen[i];
            while (p && !p->anschliessendAn.empty()) {
                if (!gesehen.insert(p->id).second) {
                    fehl(phasenPfad(a, i) + ".plaetze.anschliessendAn", "Kreis in „anschliessendAn“");
                    break;
                }
                p = a.phase(p->anschliessendAn);
            }
        }
    }

    void pruefeZielgruppen(const Ablaufdefinition &a, const std::vector<Uebergang> &l, const std::string &pfad)
    {
        for (std::size_t i = 0; i < l.size(); ++i) {
            const std::string Z = pfad + "[" + std::to_string(i) + "].ziele";
            std::vector<std::string> ziele;
            for (const Ziel &z : l[i].ziele) {
                if (z.ziel == kZielEntscheidung)
                    for (const std::string &o : z.optionen)
                        pruefePlatzgruppe(a, {o}, Z);
                else
                    ziele.push_back(z.ziel);
            }
            pruefePlatzgruppe(a, ziele, Z);
        }
    }

    void pruefeArt(std::size_t i)
    {
        const Artablauf &art = d.arten[i];
        const std::string W = artPfad(i);
        const Wettbewerbsart *w = r.wettbewerbsart(art.art);
        if (!art.ablauf.empty() && !d.ablaufdefinition(art.ablauf))
            fehl(W + ".ablauf", "Ablauf " + q(art.ablauf) + " gibt es nicht");
        for (const auto &[f, a] : art.ablaufJeForm) {
            if (w && !w->turnierform(f))
                fehl(W + ".ablaufJeForm." + f, "Turnierform " + q(f) + " gibt es in dieser Wettbewerbsart nicht");
            if (!d.ablaufdefinition(a))
                fehl(W + ".ablaufJeForm." + f, "Ablauf " + q(a) + " gibt es nicht");
        }
        pruefeGruppenablaeufe(art, w, W);
        if (!w)
            return;
        if (art.ablauf.empty())
            for (const auto &f : w->turnierformen)
                if (art.ablaufFuer(f.kuerzel).empty())
                    fehl(W + ".ablaufJeForm", "Turnierform " + q(f.kuerzel) + " hat keinen Ablauf (weder „ablauf“ noch „ablaufJeForm“)");
        for (const auto &f : w->turnierformen)
            pruefeWertungsrichterzahl(art, f, W);
    }

    // Erste Wertung des Ablaufs, die gleich große WR-Gruppen verlangt.
    const Wertungsschema *mitGleichenGruppen(const Ablaufdefinition &a) const
    {
        for (const Phase &p : a.phasen)
            for (const Phase *v : phasenvarianten(p))
                if (const Wertungsschema *ws = d.wertung(v->wertung); ws && ws->wrGruppen && ws->wrGruppen->gleichGross)
                    return ws;
        return nullptr;
    }

    void pruefeWertungsrichterzahl(const Artablauf &art, const Turnierform &f, const std::string &W)
    {
        const Ablaufdefinition *a = d.ablaufdefinition(art.ablaufFuer(f.kuerzel));
        const Wertungsschema *ws = a ? mitGleichenGruppen(*a) : nullptr;
        for (int z : f.wertungsrichterZulaessig) {
            if (art.wrGerade && z % 2 != 0)
                fehl(W + ".wertungsrichter.gerade", "Turnierform " + q(f.kuerzel) + " lässt " + std::to_string(z)
                                                        + " Wertungsrichter zu; verlangt ist eine gerade Zahl");
            if (ws && z % 2 != 0)
                fehl(W + ".turnierformen", "Turnierform " + q(f.kuerzel) + " lässt " + std::to_string(z)
                                               + " Wertungsrichter zu, Wertung " + q(ws->name)
                                               + " verlangt gleich große WR-Gruppen (nur mit gerader Zahl)");
        }
    }

    // Fundort in ergänzten Teilen (ergaenzeImplizitenAblauf), die nicht in der Datei stehen?
    bool ausImplizitem(const std::string &pfad) const
    {
        for (const auto &a : d.ablaeufe)
            if (a.implizit && pfad.starts_with(ablaufPfad(a) + "."))
                return true;
        for (const auto &w : d.wertungen)
            if (w.implizit && pfad.starts_with(wertungPfad(w) + "."))
                return true;
        return false;
    }

    void pruefeErfordert()
    {
        if (d.implizit)
            return;
        std::set<std::string> gelistet;
        for (std::size_t i = 0; i < d.erfordert.size(); ++i) {
            const std::string &k = d.erfordert[i];
            const std::string E = "bausteine.erfordert[" + std::to_string(i) + "]";
            if (!gelistet.insert(k).second) {
                fehl(E, "Baustein " + q(k) + " doppelt");
                continue;
            }
            const auto it = benutzt.find(k);
            if (it == benutzt.end()) {
                fehl(E, "Baustein " + q(k) + " wird in der Datei nicht verwendet");
                continue;
            }
            // Ob der Baustein umgesetzt ist, prüft jeder Verweis selbst (nicht
            // umgesetzt nur unter „status“: „offen“; dann bleibt der Ablauf gesperrt).
        }
        for (const auto &[k, orte] : benutzt) {
            if (gelistet.count(k))
                continue;
            for (const auto &[pfad, offen] : orte)
                if (!offen && !ausImplizitem(pfad)) {
                    fehl("bausteine.erfordert", "Baustein " + q(k) + " wird verwendet (" + pfad + "), steht aber nicht in der Liste");
                    break;
                }
        }
    }

    // Was einen Ablauf sperrt (Entwurf 2.2: „status“: „offen“ ist kein
    // Ladefehler, macht den Ablauf aber nicht startbar; nie raten).
    void sammleOffenesBezug(const std::optional<Bausteinbezug> &b, const std::string &pfad, std::vector<std::string> &g)
    {
        if (!b)
            return;
        if (b->offen)
            g.push_back(pfad + ": status offen");
        for (const auto &p : b->offeneParameter)
            g.push_back(pfad + ".parameter." + p + ": status offen");
        if (!b->kennung.empty()) {
            const Bausteinbeschreibung *k = findeBaustein(b->kennung);
            if (!k)
                g.push_back(pfad + ": Baustein " + b->kennung + " unbekannt");
            else if (!k->umgesetzt)
                g.push_back(pfad + ": Baustein " + b->kennung + " noch nicht umgesetzt");
        }
    }

    void sammleOffenesWertung(const Wertungsschema &w, std::vector<std::string> &g)
    {
        const std::string W = wertungPfad(w);
        if (w.offen)
            g.push_back(W + ": status offen");
        if (w.erfassungOffen)
            g.push_back(W + ".erfassung: status offen");
        if (w.auswertung && w.auswertung->kennung.empty())
            g.push_back(W + ".auswertung: status offen");
        else
            sammleOffenesBezug(w.auswertung, W + ".auswertung", g);
        if (w.wrGruppen && w.wrGruppen->offen)
            g.push_back(W + ".wrGruppen: status offen");
        for (std::size_t i = 0; i < w.gleichstand.size(); ++i)
            sammleOffenesBezug(w.gleichstand[i], W + ".gleichstand[" + std::to_string(i) + "]", g);
        if (w.ajs.toleranzOffen)
            g.push_back(W + ".ajs.toleranz: status offen");
        if (w.ajs.rundungOffen)
            g.push_back(W + ".ajs.rundung: status offen");
    }

    void berechneStartbarkeit()
    {
        for (Ablaufdefinition &a : d.ablaeufe) {
            a.sperrgruende = offenes(a);
            a.startbar = a.sperrgruende.empty();
            const bool hatBeispiel = std::any_of(d.beispiele.begin(), d.beispiele.end(), [&](const Beispielrechnung &b) { return b.ablauf == a.name; });
            if (a.startbar && !d.implizit && !a.implizit && !hatBeispiel)
                fehl(ablaufPfad(a), "startbarer Ablauf ohne Beispielrechnung (beispiele; Entwurf 4.5, Entscheidung 10)");
        }
        for (auto &art : d.arten)
            art.startbar = !art.offen && alleStartbar(art);
    }

    bool alleStartbar(const Artablauf &art) const
    {
        std::set<std::string> namen;
        if (!art.ablauf.empty())
            namen.insert(art.ablauf);
        for (const auto &[f, a] : art.ablaufJeForm)
            namen.insert(a);
        for (const Gruppenablauf &g : art.ablaufJeStartgruppe)
            namen.insert(g.ablauf);
        return !namen.empty() && std::all_of(namen.begin(), namen.end(), [&](const std::string &n) {
            const Ablaufdefinition *a = d.ablaufdefinition(n);
            return a && a->startbar;
        });
    }

    std::vector<std::string> offenes(const Ablaufdefinition &a)
    {
        const std::string A = ablaufPfad(a);
        std::vector<std::string> g;
        if (a.offen)
            g.push_back(A + ": status offen");
        for (const auto &o : a.offenePunkte)
            g.push_back(A + "." + o.feld + ": status offen");
        sammleOffenesBezug(a.planung, A + ".planung", g);
        sammleOffenesBezug(a.wertungswahl, A + ".wertungswahl", g);
        for (std::size_t i = 0; i < a.stichrunde.size(); ++i)
            sammleOffenesBezug(a.stichrunde[i].baustein, A + ".stichrunde[" + std::to_string(i) + "]", g);
        std::set<std::string> wertungen;
        for (std::size_t i = 0; i < a.phasen.size(); ++i) {
            sammleOffenesPhase(a.phasen[i], phasenPfad(a, i), g);
            for (const Phase *v : phasenvarianten(a.phasen[i]))
                if (!v->wertung.empty())
                    wertungen.insert(v->wertung);
        }
        for (const auto &n : wertungen)
            if (const Wertungsschema *w = d.wertung(n))
                sammleOffenesWertung(*w, g);
        return g;
    }

    void sammleOffenesPhase(const Phase &p, const std::string &P, std::vector<std::string> &g)
    {
        if (p.offen)
            g.push_back(P + ": status offen");
        sammleOffenesBezug(p.startfolge, P + ".startfolge", g);
        sammleOffenesBezug(p.auswahl, P + ".auswahl", g);
        sammleOffenesBezug(p.ausgeschiedene, P + ".ausgeschiedene", g);
        if (p.kreuzvorgabe.offen)
            g.push_back(P + ".kreuzvorgabe: status offen");
        if (p.kreuzvorgabe.rundungOffen)
            g.push_back(P + ".kreuzvorgabe.rundung: status offen");
        for (std::size_t k = 0; k < p.weiter.size(); ++k)
            sammleOffenesBezug(p.weiter[k].uebrige, P + ".weiter[" + std::to_string(k) + "].uebrige", g);
        for (std::size_t k = 0; k < p.alternativen.size(); ++k) {
            const Phase &v = p.alternativen[k];
            const std::string V = P + ".weitereWertungen[" + std::to_string(k) + "]";
            if (v.auswahl && (!p.auswahl || v.auswahl->kennung != p.auswahl->kennung))
                sammleOffenesBezug(v.auswahl, V + ".auswahl", g);
            if (v.kreuzvorgabe.offen && !p.kreuzvorgabe.offen)
                g.push_back(V + ".kreuzvorgabe: status offen");
            if (v.kreuzvorgabe.rundungOffen && !p.kreuzvorgabe.rundungOffen)
                g.push_back(V + ".kreuzvorgabe.rundung: status offen");
        }
    }

    void pruefeBeispiel(std::size_t bi)
    {
        const Beispielrechnung &b = d.beispiele[bi];
        const std::string B = "beispiele[" + std::to_string(bi) + "]";
        const Ablaufdefinition *a = d.ablaufdefinition(b.ablauf);
        if (!a)
            fehl(B + ".ablauf", "Ablauf " + q(b.ablauf) + " gibt es nicht");
        pruefeBeispielturnier(b, B);
        std::set<int> starter;
        for (std::size_t i = 0; i < b.starter.size(); ++i)
            if (b.starter[i] < 1 || !starter.insert(b.starter[i]).second)
                fehl(B + ".starter[" + std::to_string(i) + "]", "Startnummer ab 1 und ohne Doppel erwartet");
        if (b.starter.empty())
            fehl(B + ".starter", "mindestens ein Starter erwartet");
        if (b.wertungsrichter < 1)
            fehl(B + ".wertungsrichter", "mindestens 1 erwartet");
        if (b.runden.empty())
            fehl(B + ".runden", "mindestens eine Runde erwartet");
        for (std::size_t ri = 0; ri < b.runden.size(); ++ri)
            pruefeBeispielrunde(b, b.runden[ri], a, starter, B + ".runden[" + std::to_string(ri) + "]");
        pruefeErwartetes(b, a, starter, B);
    }

    void pruefeBeispielturnier(const Beispielrechnung &b, const std::string &B)
    {
        const Wettbewerbsart *w = nullptr;
        if (!b.wettbewerbsart.empty()) {
            w = r.wettbewerbsart(b.wettbewerbsart);
            const Artablauf *art = d.art(b.wettbewerbsart);
            if (!w)
                fehl(B + ".wettbewerbsart", "Wettbewerbsart " + q(b.wettbewerbsart) + " gibt es nicht");
            else if (art && !nutztAblauf(*art, b.ablauf))
                fehl(B + ".ablauf", "Wettbewerbsart " + q(b.wettbewerbsart) + " verwendet den Ablauf " + q(b.ablauf) + " nicht");
            else if (art && !b.turnierform.empty() && art->ablaufFuer(b.turnierform, b.startgruppe) != b.ablauf)
                fehl(B + ".turnierform", "Turnierform " + q(b.turnierform) + " läuft nicht nach " + q(b.ablauf));
        }
        if (!b.turnierform.empty()) {
            if (w && !w->turnierform(b.turnierform))
                fehl(B + ".turnierform", "Turnierform " + q(b.turnierform) + " gibt es in dieser Wettbewerbsart nicht");
            else if (!w)
                pruefeForm(B + ".turnierform", b.turnierform);
        }
        if (!b.startgruppe.empty() && (!w || std::find(w->startgruppen.begin(), w->startgruppen.end(), b.startgruppe) == w->startgruppen.end()))
            fehl(B + ".startgruppe", "Startgruppe " + q(b.startgruppe) + " gibt es in dieser Wettbewerbsart nicht");
    }

    void pruefeBeispielrunde(const Beispielrechnung &b, const Beispielrunde &br, const Ablaufdefinition *a, const std::set<int> &starter,
                             const std::string &R)
    {
        const Phase *p = a ? a->phase(br.phase) : nullptr;
        if (a && !p)
            fehl(R + ".phase", "Phase " + q(br.phase) + " gibt es im Ablauf nicht");
        for (std::size_t i = 0; i < br.starter.size(); ++i)
            if (!starter.count(br.starter[i]))
                fehl(R + ".starter[" + std::to_string(i) + "]", "Startnummer " + std::to_string(br.starter[i])
                                                                     + " steht nicht in beispiel.starter");
        if (!br.entscheidung.empty() && a && !a->phase(br.entscheidung))
            fehl(R + ".entscheidung", "Phase " + q(br.entscheidung) + " gibt es im Ablauf nicht");
        const std::size_t zahl = br.starter.empty() ? b.starter.size() : br.starter.size();
        const Phase *gewaehlt = p && !br.wertung.empty() ? gewaehlteVariante(*p, br.wertung, R) : p;
        const Wertungsschema *schema = gewaehlt ? d.wertung(gewaehlt->wertung) : nullptr;
        if (schema && schema->erfassung == "ajsWerte" && !schema->ajs.regeln.vorhanden)
            fehl(R + ".wertung", "die absolute Wertung nach regeln.ajs kann ein Beispiel nicht erfassen");
        const int jeWr = schema && schema->ajs.regeln.vorhanden ? schema->ajs.regeln.werteJeWrSolo : 1; // absolute Wertung eines Vortrags
        if (br.wertungen.empty() && p && p->typ != Phasentyp::Sichtung)
            fehl(R + ".wertungen", "fehlt (Pflichtfeld außer bei Typ sichtung)");
        for (std::size_t t = 0; t < br.wertungen.size(); ++t) {
            const std::string T = R + ".wertungen[" + std::to_string(t) + "]";
            if (br.wertungen[t].size() != zahl) {
                fehl(T, std::to_string(zahl) + " Zeilen (je Starter) erwartet, gefunden " + std::to_string(br.wertungen[t].size()));
                continue;
            }
            for (std::size_t s = 0; s < zahl; ++s)
                pruefeZeile(br.wertungen[t][s], b.wertungsrichter, jeWr, T + "[" + std::to_string(s) + "]");
        }
    }

    // Die in der Phase zugelassene Variante mit dieser Wertung.
    const Phase *gewaehlteVariante(const Phase &p, const std::string &wertung, const std::string &R)
    {
        const Phase *gewaehlt = nullptr;
        for (const Phase *v : phasenvarianten(p))
            if (v->wertung == wertung)
                gewaehlt = v;
        if (!gewaehlt)
            fehl(R + ".wertung", "Wertung " + q(wertung) + " ist in Phase " + q(p.id) + " nicht zugelassen");
        return gewaehlt;
    }

    // Werte eines Starters, je Wertungsrichter `jeWr`.
    void pruefeZeile(const std::vector<int> &zeile, int wertungsrichter, int jeWr, const std::string &Z)
    {
        const int soll = wertungsrichter * jeWr;
        if (static_cast<int>(zeile.size()) != soll)
            fehl(Z, std::to_string(soll)
                        + (jeWr == 1   ? std::string(" Werte (je Wertungsrichter)")
                           : jeWr == 2 ? std::string(" Werte (zwei je Wertungsrichter)")
                                       : " Werte (" + std::to_string(jeWr) + " je Wertungsrichter)")
                        + " erwartet, gefunden " + std::to_string(zeile.size()));
        if (std::any_of(zeile.begin(), zeile.end(), [](int x) { return x < 0; }))
            fehl(Z, "keine negativen Werte");
    }

    void pruefeErwartetes(const Beispielrechnung &b, const Ablaufdefinition *a, const std::set<int> &starter, const std::string &B)
    {
        if (!b.erwarteteFolge.empty()) {
            bool gleich = b.erwarteteFolge.size() == b.runden.size();
            for (std::size_t i = 0; gleich && i < b.runden.size(); ++i)
                gleich = b.erwarteteFolge[i] == b.runden[i].phase;
            for (std::size_t i = 0; i < b.erwarteteFolge.size(); ++i)
                if (a && !a->phase(b.erwarteteFolge[i]))
                    fehl(B + ".erwartet.folge[" + std::to_string(i) + "]", "Phase " + q(b.erwarteteFolge[i]) + " gibt es im Ablauf nicht");
            if (!gleich)
                fehl(B + ".erwartet.folge", "passt nicht zur Folge der Phasen in runden");
        }
        std::set<int> plaetze;
        for (std::size_t i = 0; i < b.erwartetePlaetze.size(); ++i) {
            const Beispielplatz &x = b.erwartetePlaetze[i];
            const std::string X = B + ".erwartet.plaetze[" + std::to_string(i) + "]";
            if (!starter.count(x.startnummer))
                fehl(X + ".startnummer", "Startnummer " + std::to_string(x.startnummer) + " steht nicht in beispiel.starter");
            else if (!plaetze.insert(x.startnummer).second)
                fehl(X + ".startnummer", "Startnummer " + std::to_string(x.startnummer) + " doppelt");
            if (x.platz < 1)
                fehl(X + ".platz", "Platz ab 1 erwartet");
        }
        if (b.erwartetePlaetze.empty() && b.erwarteteFolge.empty())
            fehl(B + ".erwartet", "mindestens „folge“ oder „plaetze“ erwartet");
    }
};

} // namespace

std::vector<Ablaufmeldung> pruefeAblaufdaten(Regelwerk &r)
{
    return Pruefung(r).fuehreAus();
}

} // namespace tz
