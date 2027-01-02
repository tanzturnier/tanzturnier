#include "kern/formation.h"
#include "kern/satz.h"

#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/kombiniert.h"
#include "kern/regelwerk.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <optional>

namespace tz {

namespace {

const std::string *parameter(const Bausteinbezug &b, const char *name)
{
    for (const auto &[n, w] : b.parameter)
        if (n == name)
            return &w;
    return nullptr;
}

// Texte liegen im JSON-Wortlaut vor, also mit Anführungszeichen (daten/regelwerkdatei.cpp, leseBezug).
bool textParameterIst(const Bausteinbezug &b, const char *name, const char *text)
{
    const std::string *w = parameter(b, name);
    return w && *w == '"' + std::string(text) + '"';
}

int zahlAus(const Bausteinbezug &b, const char *name)
{
    const std::string *w = parameter(b, name);
    return w ? std::atoi(w->c_str()) : 0;
}

// "[1,2]" → kleinste ganze Zahl ≥ Anteil von `n`; ohne Angabe 0. Die Form hat
// der Lader geprüft (Parametertyp::Bruch).
int mindestzahl(const Bausteinbezug &b, int n, const char *name = "mindestAnteil", bool kaufmaennisch = false)
{
    const std::string *w = parameter(b, name);
    if (!w)
        return 0;
    const auto auf = w->find('['), komma = w->find(',');
    if (auf == std::string::npos || komma == std::string::npos)
        return 0;
    const int z = std::atoi(w->c_str() + auf + 1), nenner = std::atoi(w->c_str() + komma + 1);
    if (nenner <= 0)
        return 0;
    return kaufmaennisch ? (2 * n * z + nenner) / (2 * nenner) : (n * z + nenner - 1) / nenner;
}

std::string mal(int n) { return std::to_string(n); }

int kreuzeVon(const Runde &r, const std::vector<int> &summen, int startnummer)
{
    const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), startnummer);
    const auto i = static_cast<std::size_t>(it - r.startnummern.begin());
    return i < summen.size() ? summen[i] : 0;
}

// Aktive Starter, beste Kreuzsumme zuerst, bei gleicher Summe nach dem Redance am Schnitt, sonst nach Startnummer.
std::vector<std::pair<int, int>> rangliste(const Turnier &t, const Runde &r) // {Kreuze, Startnummer}
{
    const std::vector<int> summen = wertungskreuze(t, r);
    std::vector<std::pair<int, int>> l;
    for (int nr : aktiveStarter(t, r))
        l.push_back({kreuzeVon(r, summen, nr), nr});
    const std::map<int, int> rang = reihungNachRedance(t, r);
    const auto von = [&](int nr) { const auto it = rang.find(nr); return it == rang.end() ? 0 : it->second; };
    std::sort(l.begin(), l.end(), [&](const auto &a, const auto &b) {
        if (a.first != b.first)
            return a.first > b.first;
        return von(a.second) != von(b.second) ? von(a.second) < von(b.second) : a.second < b.second;
    });
    return l;
}

int mehrheit(const Turnier &t, const Runde &r) { return static_cast<int>(effektiveWertungsrichter(t, r).size()) / 2 + 1; }

} // namespace

namespace {

int kreuzeNachAnteil(const Kreuzvorgabe &k, int n)
{
    const int z = n * k.zaehler;
    const int soll = k.rundung == "auf"             ? (z + k.nenner - 1) / k.nenner
                     : k.rundung == "kaufmaennisch" ? (2 * z + k.nenner) / (2 * k.nenner)
                                                    : z / k.nenner;
    return k.hoechstens > 0 ? std::min(soll, k.hoechstens) : soll;
}

int kreuzeNachStufen(const Kreuzvorgabe &k, int feld)
{
    int soll = 0;
    for (const auto &[bis, kreuze] : k.stufen)
        if (soll == 0 && (bis == 0 || feld <= bis))
            soll = kreuze;
    // Mehr Starter, als die Stufen vorsehen: mindestens die Hälfte (I 60.5.1).
    if (k.haelfteregel)
        soll = std::max(soll, soll < feld ? (feld + 1) / 2 : 0);
    return soll;
}

} // namespace

int kreuzvorgabeDerPhase(const Phase &p, int n, const std::string &form, int teiler)
{
    const Kreuzvorgabe &k = p.kreuzvorgabe;
    int soll = 0;
    for (const auto &[f, zahl] : k.jeForm)
        if (f == form)
            soll = zahl;
    if (soll == 0 && k.art == "fest")
        soll = k.fest;
    if (soll == 0 && k.art == "anteil" && k.nenner > 0)
        soll = kreuzeNachAnteil(k, n);
    if (soll == 0 && k.art == "stufen")
        soll = kreuzeNachStufen(k, teiler > 0 && teiler < n ? teiler : n);
    if (soll == 0)
        return 0;
    return std::max(1, std::min(soll, n - 1));
}

int alleWeiterBis(const Phase &p) { return p.auswahl && p.auswahl->kennung == kKreuzmehrheit ? zahlAus(*p.auswahl, "alleBis") : 0; }

// WDSF Synchro und Choreographic: keine Mehrheitsregel wie bei der Formation,
// es entscheidet die Reihenfolge nach Kreuzen in den Grenzen der Phase.
static bool ohneMehrheit(const Bausteinbezug &b)
{
    const std::string *w = parameter(b, "mehrheit");
    return w && w->find("keine") != std::string::npos;
}

const Phase *mehrheitsphase(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const Phase *p = kreuzphase(t, ri, regeln);
    return p && p->auswahl->kennung == kKreuzmehrheit && !ohneMehrheit(*p->auswahl) ? p : nullptr;
}

static const Phase *auswahlphase(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (regeln.ablaeufe.implizit || regeln.ablaeufe.ablaeufe.empty() || ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return nullptr;
    // Ohne Ausführbarkeitsprüfung: hier wird nur die Phase nachgeschlagen, eine
    // Sperre meldet der geführte Ablauf (ablaufsperre).
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (b.implizit || !b.ablauf)
        return nullptr;
    const Phase *p = b.ablauf->phase(phaseDerRunde(t, ri));
    if (p)
        p = &phaseMitWertung(*p, *b.daten, t.runden[static_cast<std::size_t>(ri)]);
    return p && p->auswahl ? p : nullptr;
}

const Phase *kreuzphase(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const Phase *p = auswahlphase(t, ri, regeln);
    return p && (p->auswahl->kennung == kKreuzmehrheit || p->auswahl->kennung == kKreuzschnitt || p->auswahl->kennung == kAufsteiger
                 || p->auswahl->kennung == kRundenstaerke || p->auswahl->kennung == kBegegnung)
               ? p
               : nullptr;
}

const Phase *zielzahlphase(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const Phase *p = auswahlphase(t, ri, regeln);
    return p && p->auswahl->kennung == kZielzahl ? p : nullptr;
}

std::vector<int> aktiveStarter(const Turnier &t, const Runde &r)
{
    // Wer erst später disqualifiziert wurde, war in dieser Runde dabei: das Feld ändert sich nicht rückwirkend.
    const auto it = std::find_if(t.runden.begin(), t.runden.end(), [&r](const Runde &x) { return &x == &r; });
    std::vector<int> weg = it == t.runden.end() ? disqualifizierte(t) : disqualifizierteBis(t, static_cast<int>(it - t.runden.begin()));
    for (const Rundenausfall &a : r.ausfaelle)
        weg.push_back(a.startnummer);
    std::vector<int> l;
    for (int nr : r.startnummern)
        if (std::find(weg.begin(), weg.end(), nr) == weg.end())
            l.push_back(nr);
    return l;
}

std::vector<int> mehrheitsfeld(const Turnier &t, const Runde &r, int anzahl)
{
    if (r.begegnungen)
        return siegerDerBegegnungen(t, r);
    std::vector<int> l;
    for (const auto &[kreuze, nr] : rangliste(t, r))
        if (static_cast<int>(l.size()) < anzahl)
            l.push_back(nr);
    std::sort(l.begin(), l.end());
    return l;
}

int starterMitMehrheit(const Turnier &t, const Runde &r)
{
    const int m = mehrheit(t, r);
    int n = 0;
    for (const auto &[kreuze, nr] : rangliste(t, r))
        n += kreuze >= m;
    return n;
}

// Lässt die Regel bei Gleichstand gar keine Zahl zu (G I 15.3.1 gegen 15.3.5), entscheidet die Turnierleitung (D 4.5.3)
// unter den Zahlen ab `mindest`, bei denen alle Gleichen zusammenbleiben. Sonst stünde das Turnier.
// `endrundeBis` > 0: Mehr passen nicht in die Endrunde, dann folgt eine weitere Zwischenrunde (JMC, Entscheidung 30.12.2026).
static void oeffneBeiSackgasse(Schnittanalyse &a, int mindest, const std::string &fund, int endrundeBis = 0)
{
    for (const Schnittoption &o : a.optionen)
        if (o.zulaessigkeit != Zulaessigkeit::Unzulaessig)
            return;
    for (Schnittoption &o : a.optionen)
        if (o.paare >= mindest) {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            const bool weitere = endrundeBis > 0 && o.paare > endrundeBis;
            if (weitere)
                o.ziel = Rundenziel::Zwischenrunde;
            o.begruendung = weitere ? satz("Wegen des Gleichstands ist keine Zahl nach der Regel möglich%1: weitere Zwischenrunde nach Entscheidung der Turnierleitung mit Begründung.", fund)
                                    : satz("Wegen des Gleichstands ist keine Zahl nach der Regel möglich%1: Entscheidung der Turnierleitung mit Begründung.", fund);
        }
}

namespace {

std::string schnittfund(const Phase &p)
{
    std::string fund;
    for (const auto &q : p.auswahl->fundstellen.empty() ? p.fundstellen : p.auswahl->fundstellen)
        fund += (fund.empty() ? " (" : ", ") + q;
    return fund.empty() ? fund : fund + ")";
}

// Zahlen, bei denen niemand mit gleicher Kreuzsumme getrennt wird.
std::vector<int> summengrenzen(const std::vector<std::pair<int, int>> &liste)
{
    const int n = static_cast<int>(liste.size());
    std::vector<int> schnitte;
    for (int k = 1; k <= n; ++k)
        if (k == n || liste[static_cast<std::size_t>(k) - 1].first != liste[static_cast<std::size_t>(k)].first)
            schnitte.push_back(k);
    return schnitte;
}

// Option anfügen; die zur Zahl der Regel gehörende ist der Vorschlag.
void nimmOption(Schnittanalyse &a, Schnittoption o, int soll)
{
    if (o.paare == soll)
        a.vorschlag = static_cast<int>(a.optionen.size());
    a.optionen.push_back(std::move(o));
}

// Entscheidung und Starter der nächsten Runde nach dem Vorschlag.
void uebernimmVorschlag(Schnittanalyse &a, const Runde &r, const std::vector<std::pair<int, int>> &liste)
{
    if (a.vorschlag < 0)
        return;
    const Schnittoption &o = a.optionen[static_cast<std::size_t>(a.vorschlag)];
    a.basis.entscheidung = o.ziel == Rundenziel::Endrunde ? Entscheidung::Endrunde : Entscheidung::Zwischenrunde;
    for (int i = 0; i < o.paare; ++i)
        a.basis.starter.push_back(static_cast<int>(
            std::find(r.startnummern.begin(), r.startnummern.end(), liste[static_cast<std::size_t>(i)].second)
            - r.startnummern.begin()));
}

// Schnitt nach der Mehrheit der Kreuze (kKreuzmehrheit).
class Mehrheitsschnitt
{
public:
    Mehrheitsschnitt(const Turnier &t, int ri, const Phase &p, const std::vector<std::pair<int, int>> &liste)
        : m_t(t), m_ri(ri), m_p(p), m_b(*p.auswahl), m_r(t.runden[static_cast<std::size_t>(ri)]), m_liste(liste),
          m_n(static_cast<int>(liste.size())), m_nachZahl(ohneMehrheit(m_b)),
          m_mehrheit(m_nachZahl ? std::min(m_n, m_r.zuQualifizieren) : starterMitMehrheit(t, m_r)),
          m_angetreten(gestarteteDerRunde(m_r)), m_wdsf(verbandDesTurniers(t) == Verband::WDSF),
          m_schnitte(summengrenzen(liste)), m_fund(schnittfund(p))
    {
        m_mindest = std::min(m_n, std::max({2, mindestzahl(m_b, m_angetreten), zahlAus(m_b, "mindestens")}));
        m_hoechst = zahlAus(m_b, "hoechstens");
        m_freiAb = zahlAus(m_b, "mitBegruendungAb") > 0
                       ? std::min(m_mindest, std::max({2, mindestzahl(m_b, m_angetreten), zahlAus(m_b, "mitBegruendungAb")}))
                       : m_mindest;
        m_freiBis = zahlAus(m_b, "mitBegruendungBis");
        m_hoechstGleich = std::max(m_hoechst, zahlAus(m_b, "hoechstensBeiGleichstand"));
    }

    Schnittanalyse analyse(const Regelwerk &regeln)
    {
        Schnittanalyse a;
        a.maxZwischenrunden = 1;
        const bool alle = m_angetreten <= alleWeiterBis(m_p);
        setzeRegelfall(alle);
        if (m_hoechst > 0 && m_soll > m_hoechst)
            begrenze();
        a.basis.platzgleichheitAmTeiler = !alle && m_soll > 0 && m_soll != (m_nachZahl ? std::max(m_mehrheit, m_mindest) : m_mehrheit)
                                          && m_mehrheit >= (m_nachZahl ? 1 : m_mindest);
        a.basis.moeglicheSchnitte = m_schnitte;
        // WDSF: Schließen sich Hälfte und Höchstzahl aus, wählt die Chairperson zwischen beiden Seiten.
        m_abwaegen = m_soll == 0 && m_wdsf;
        for (int k : m_schnitte)
            if (m_abwaegen && k >= 2 && k <= m_hoechst)
                m_zuWenige = k;

        const Ablaufbezug bezug = ablaufDesTurniers(m_t, regeln, false);
        for (int k : m_schnitte) {
            if (k < 2)
                continue;
            Schnittoption o;
            o.paare = k;
            o.ziel = zielVon(bezug, k);
            beurteile(o);
            nimmOption(a, std::move(o), m_soll);
        }
        oeffneBeiSackgasse(a, m_mindest, m_fund);
        uebernimmVorschlag(a, m_r, m_liste);
        return a;
    }

private:
    // Kleinster Schnitt ab `ab`, ohne einen 0.
    int schnittAb(int ab) const
    {
        const auto it = std::find_if(m_schnitte.begin(), m_schnitte.end(), [ab](int k) { return k >= ab; });
        return it == m_schnitte.end() ? 0 : *it;
    }

    void setzeRegelfall(bool alle)
    {
        if (alle) {
            m_soll = m_n;
            m_warum = satz("bis zu %1 am Start: Vor- und Endrunde mit allen", mal(alleWeiterBis(m_p)));
        } else if (m_nachZahl) {
            m_soll = schnittAb(std::max(m_mehrheit, m_mindest));
            m_warum = satz("%1 nach der Zahl der Kreuze", mal(m_soll));
        } else if (m_mehrheit >= m_mindest) {
            const int wr = static_cast<int>(effektiveWertungsrichter(m_t, m_r).size());
            m_soll = m_mehrheit;
            m_warum = satz("%1 mit Mehrheit der Kreuze (mindestens %2 von %3)", mal(m_mehrheit), mal(wr / 2 + 1), mal(wr));
        } else {
            m_soll = schnittAb(m_mindest);
            m_warum = satz("nur %1 mit Mehrheit der Kreuze; mindestens %2 kommen weiter, aufgefüllt nach Kreuzsumme", mal(m_mehrheit),
                           mal(m_mindest));
        }
    }

    // Mehr als die Höchstzahl: der nächste Schnitt, den die Regel zulässt.
    void begrenze()
    {
        int unter = 0;
        for (int k : m_schnitte)
            if (k <= m_hoechst)
                unter = k;
        const int ueber = schnittAb(m_hoechst + 1);
        // WDSF: Auch die Höchstzahl selbst darf nicht unter der Hälfte liegen (Entscheidung 30.12.2026).
        if (unter == m_hoechst && (!m_wdsf || unter >= m_mindest)) {
            m_soll = unter;
            m_warum = satz("höchstens %1 in der nächsten Runde, ausgewählt nach Kreuzsumme", mal(m_hoechst));
        } else if (ueber > 0 && ueber <= m_hoechstGleich && (!m_wdsf || ueber >= m_mindest)) {
            m_soll = ueber;
            m_warum = satz("Gleichstand am Schnitt: %1 statt %2", mal(ueber), mal(m_hoechst));
        } else if (unter >= m_mindest) {
            m_soll = unter;
            m_warum = satz("Gleichstand am Schnitt: höchstens %1 in der nächsten Runde", mal(m_hoechst));
        } else {
            m_soll = 0; // die Regel lässt keinen Schnitt zu: Turnierleitung
        }
    }

    // Welche Phase folgt bei dieser Zahl? Nur der Graph, kein Baustein.
    Rundenziel zielVon(const Ablaufbezug &bezug, int k) const
    {
        Graphlage lage;
        lage.starter = m_angetreten;
        lage.gewaehlt = k;
        lage.uebrige = m_n - k;
        lage.turnierform = m_t.turnierform;
        lage.wertung = m_p.wertung;
        for (int i = 0; i <= m_ri; ++i)
            lage.getanzt.push_back({phaseDerRunde(m_t, i), 1});
        const Engineschritt s = naechsterSchritt(*bezug.ablauf, m_p.id, lage);
        const bool auswahl = s.art == Schrittart::Phase && s.ziele.front().typ == Phasentyp::Auswahl;
        return auswahl ? Rundenziel::Zwischenrunde : Rundenziel::Endrunde;
    }

    void beurteile(Schnittoption &o) const
    {
        const int k = o.paare;
        if (k == m_soll) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung = m_warum + m_fund + ".";
        } else if (m_abwaegen && (k == m_zuWenige || (k > m_hoechstGleich && k >= m_mindest))) {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = k < m_mindest ? satz("Weniger als die Hälfte (%1), dafür nicht mehr als %2%3: Die Chairperson entscheidet mit Begründung.", m_mindest, m_hoechst, m_fund)
                                          : satz("Mehr als %1, dafür mindestens die Hälfte (%2)%3: Die Chairperson entscheidet mit Begründung.", m_hoechst, m_mindest, m_fund);
        } else if (k < m_freiAb) {
            o.zulaessigkeit = Zulaessigkeit::Unzulaessig;
            o.begruendung = satz("Weniger als %1 in der nächsten Runde%2.", mal(m_freiAb), m_fund);
        } else if (m_hoechstGleich > 0 && k > std::max(m_hoechstGleich, m_freiBis) && (m_soll > 0 || m_freiBis > 0)) {
            o.zulaessigkeit = Zulaessigkeit::Unzulaessig;
            o.begruendung = satz("Mehr als %1 in der nächsten Runde%2.", mal(std::max(m_hoechstGleich, m_freiBis)), m_fund);
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = abweichung(k);
        }
    }

    std::string abweichung(int k) const
    {
        if ((m_freiAb < m_mindest || m_freiBis > 0) && (k < m_mindest || k > m_hoechstGleich))
            return satz("Vorgesehen sind %1%2; eine andere Zahl entscheidet die Turnierleitung mit Begründung.", mal(m_hoechst), m_fund);
        if (m_hoechstGleich > 0 && k > m_hoechstGleich) // keine Zahl erfüllt Hälfte und Höchstzahl (G I 15.3.1 gegen 15.3.5)
            return satz("Mehr als %1 in der nächsten Runde%2. Wegen des Gleichstands ist keine Zahl nach der Regel möglich: Entscheidung der Turnierleitung mit Begründung.",
                        mal(m_hoechstGleich), m_fund);
        return m_nachZahl ? satz("Abweichend von der verlangten Zahl%1: Entscheidung der Turnierleitung mit Begründung.", m_fund)
                          : satz("Abweichend von der Mehrheit der Kreuze%1: Entscheidung der Turnierleitung mit Begründung.", m_fund);
    }

    const Turnier &m_t;
    int m_ri;
    const Phase &m_p;
    const Bausteinbezug &m_b;
    const Runde &m_r;
    const std::vector<std::pair<int, int>> &m_liste;
    int m_n;
    bool m_nachZahl; // Ohne Mehrheitsregel zählt die verlangte Kreuzzahl, wie bei den Paaren.
    int m_mehrheit;
    int m_angetreten;
    bool m_wdsf;
    std::vector<int> m_schnitte;
    std::string m_fund;
    // „Mindestens die Hälfte der Formationen der Vorrunde“: gerechnet auf das
    // zur Runde Angetretenen (G I 15.3.1, 16.1), höchstens die, die noch tanzen können.
    int m_mindest = 0;
    int m_hoechst = 0;
    // DM (G I 17.4): Die TSO nennt nur, wie viele jeder Wertungsrichter ermittelt. Andere Zahlen von
    // `mitBegruendungAb` (nie unter dem Mindestanteil) bis `mitBegruendungBis` entscheidet die Turnierleitung.
    int m_freiAb = 0;
    int m_freiBis = 0;
    int m_hoechstGleich = 0; // Zulassung bei Gleichstand an der Höchstzahl (WDSF F.7.4: 6, bei Gleichstand 7).
    int m_soll = 0;
    std::string m_warum;
    bool m_abwaegen = false;
    int m_zuWenige = 0;
};

} // namespace

Schnittanalyse mehrheitsschnitte(const Turnier &t, int ri, const Phase &p, const Regelwerk &regeln)
{
    const auto liste = rangliste(t, t.runden[static_cast<std::size_t>(ri)]);
    if (liste.empty()) {
        Schnittanalyse a;
        a.maxZwischenrunden = 1;
        return a;
    }
    return Mehrheitsschnitt(t, ri, p, liste).analyse(regeln);
}

// Rundenstärke, in deren Spielraum `anzahl` liegt. Die Spielräume überlappen bei eigener Musik (TAF L.3.2 b):
// Dann geht die mit genau diesem Ziel vor, sonst die nächstgelegene.
static std::optional<Rundenstaerke> staerkeFuer(const Bausteinbezug &b, int anzahl)
{
    std::optional<Rundenstaerke> l;
    for (const Rundenstaerke &s : rundenstaerken(b))
        if (anzahl >= s.mindestens && anzahl <= s.hoechstens && (!l || std::abs(s.ziel - anzahl) < std::abs(l->ziel - anzahl)))
            l = s;
    return l;
}

// „majoritaet“: „hinweis“ – wer unter den ersten `k` höchstens die Hälfte der möglichen Kreuze hat (TAF L.3.2,
// Annahme TAF-A1). Nur ein Satz an der Auswahl, niemand scheidet deshalb aus.
static std::string majoritaetHinweis(const Turnier &t, const Runde &r, const std::vector<std::pair<int, int>> &liste, int k, const Bausteinbezug &b)
{
    const int moeglich = static_cast<int>(effektiveWertungsrichter(t, r).size() * effektiveTaenze(t, r).size());
    if (!parameter(b, "majoritaet"))
        return {};
    std::vector<int> nummern;
    for (int i = 0; i < k && i < static_cast<int>(liste.size()); ++i)
        if (2 * liste[static_cast<std::size_t>(i)].first <= moeglich)
            nummern.push_back(liste[static_cast<std::size_t>(i)].second);
    std::sort(nummern.begin(), nummern.end());
    std::string text;
    for (int nr : nummern)
        text += (text.empty() ? "" : ", ") + std::to_string(nr);
    return text.empty() ? text : satz(" Darunter mit höchstens der Hälfte der %1 möglichen Kreuze: Nr. %2.", moeglich, text);
}

int hoechstensMitMajoritaet(const Turnier &t, int ri, const Phase &p)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const auto liste = rangliste(t, r);
    const int n = static_cast<int>(liste.size());
    if (!p.auswahl || !textParameterIst(*p.auswahl, "majoritaet", "pflicht"))
        return n;
    const int moeglich = static_cast<int>(effektiveTaenze(t, r).size() * effektiveWertungsrichter(t, r).size());
    const int mit = static_cast<int>(std::count_if(liste.begin(), liste.end(), [&](const auto &x) { return 2 * x.first > moeglich; }));
    return mit >= 2 ? mit : n;
}

namespace {

// Wie viele mehr als die Hälfte der möglichen Kreuze haben. „pflicht“ (L.3.2 b): Nur sie kommen weiter,
// sonst zählt jeder Starter als einer mit Majorität.
struct Majoritaet
{
    bool pflicht = false;
    int moeglich = 0;
    int mit = 0;
};

Majoritaet majoritaetDerRunde(const Turnier &t, const Runde &r, const Bausteinbezug &b, const std::vector<std::pair<int, int>> &liste)
{
    Majoritaet m;
    m.pflicht = textParameterIst(b, "majoritaet", "pflicht");
    m.moeglich = static_cast<int>(effektiveTaenze(t, r).size() * effektiveWertungsrichter(t, r).size());
    m.mit = !m.pflicht ? static_cast<int>(liste.size())
                       : static_cast<int>(std::count_if(liste.begin(), liste.end(), [&](const auto &x) { return 2 * x.first > m.moeglich; }));
    return m;
}

// Schnitt nach angestrebter Rundenstärke (kRundenstaerke).
class Staerkeschnitt
{
public:
    Staerkeschnitt(const Turnier &t, int ri, const Phase &p, const std::vector<std::pair<int, int>> &liste)
        : m_t(t), m_r(t.runden[static_cast<std::size_t>(ri)]), m_b(*p.auswahl), m_liste(liste), m_n(static_cast<int>(liste.size())),
          m_finale(endrundengroesse(m_b)), m_teiler(std::min(m_n, m_r.zuQualifizieren > 0 ? m_r.zuQualifizieren : m_finale)),
          m_band(staerkeFuer(m_b, m_teiler).value_or(Rundenstaerke{m_teiler, m_teiler, m_teiler})),
          m_major(majoritaetDerRunde(t, m_r, m_b, liste)),
          m_alleMitMajoritaet(m_major.pflicht && m_major.mit >= 2 && m_major.mit <= m_band.hoechstens), m_fund(schnittfund(p))
    {
    }

    Schnittanalyse analyse()
    {
        Schnittanalyse a;
        a.maxZwischenrunden = 2;
        a.basis.moeglicheSchnitte = kreuzgrenzen(m_t, m_r);
        m_soll = sollNachMajoritaet(sollNachStaerke(a.basis.moeglicheSchnitte));
        a.basis.platzgleichheitAmTeiler = m_soll != m_teiler && !(m_alleMitMajoritaet && m_soll == m_major.mit);
        for (int k : a.basis.moeglicheSchnitte) {
            if (k < 2)
                continue;
            Schnittoption o;
            o.paare = k;
            o.ziel = k <= m_finale ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde;
            o.zulaessigkeit = k == m_soll || imSpielraum(k) ? Zulaessigkeit::Zulaessig : Zulaessigkeit::Turnierleitung;
            o.begruendung = nachStaerke(k);
            if (!m_major.pflicht)
                o.begruendung += majoritaetHinweis(m_t, m_r, m_liste, k, m_b);
            else
                beurteileMajoritaet(o);
            nimmOption(a, std::move(o), m_soll);
        }
        uebernimmVorschlag(a, m_r, m_liste);
        return a;
    }

private:
    bool imSpielraum(int k) const { return k >= m_band.mindestens && k <= m_band.hoechstens; }

    // So viele wie verlangt, bei Gleichstand alle Gleichstehenden, wenn der Spielraum reicht; sonst knapp darunter.
    int sollNachStaerke(const std::vector<int> &schnitte) const
    {
        int soll = 0;
        for (int k : schnitte)
            if (soll == 0 && k >= m_teiler && (k <= m_band.hoechstens || k == m_n))
                soll = k;
        if (soll != 0 && (soll != m_n || m_n <= m_band.hoechstens))
            return soll;
        soll = 0;
        for (int k : schnitte)
            if (k < m_teiler && k >= m_band.mindestens)
                soll = k;
        return soll;
    }

    int sollNachMajoritaet(int soll) const
    {
        const int mit = m_major.mit;
        if (mit >= 2 && (soll > mit || (soll == 0 && mit < m_teiler)))
            soll = mit;
        // Wer die Majorität hat, kommt weiter, solange die Rundenstärke reicht (Annahme TAF-A51).
        return m_alleMitMajoritaet ? std::max(soll, mit) : soll;
    }

    std::string nachStaerke(int k) const
    {
        if (k == m_soll && k == m_n && m_n <= m_teiler)
            return satz("Nach Ausfällen sind nur %1 übrig: Alle kommen weiter.", k);
        if (k == m_teiler)
            return satz("Die ersten %1 nach Kreuzsumme%2.", k, m_fund);
        if (k == m_soll && k > m_teiler)
            return satz("Gleichstand am Schnitt: %1 statt %2, angestrebt sind %3 bis %4%5.", k, m_teiler, m_band.mindestens, m_band.hoechstens, m_fund);
        if (imSpielraum(k))
            return satz("%1 statt %2, angestrebt sind %3 bis %4%5.", k, m_teiler, m_band.mindestens, m_band.hoechstens, m_fund);
        return satz("Außerhalb der angestrebten %1 bis %2%3: Entscheidung der Turnierleitung mit Begründung.", m_band.mindestens,
                    m_band.hoechstens, m_fund);
    }

    // „pflicht“: Die Majorität geht der Rundenstärke vor.
    void beurteileMajoritaet(Schnittoption &o) const
    {
        const int k = o.paare, mit = m_major.mit, moeglich = m_major.moeglich;
        if (k > mit) {
            o.zulaessigkeit = mit >= 2 ? Zulaessigkeit::Unzulaessig : Zulaessigkeit::Turnierleitung;
            o.begruendung = mit >= 2 ? satz("Nur %1 haben mehr als die Hälfte der %2 möglichen Kreuze%3; ohne Majorität kommt niemand weiter.", mit, moeglich, m_fund)
                                     : satz("Weniger als zwei haben mehr als die Hälfte der %1 möglichen Kreuze%2: Entscheidung der Turnierleitung mit Begründung.", moeglich, m_fund);
        } else if (m_alleMitMajoritaet && k < mit) {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Mehr als die Hälfte der %1 möglichen Kreuze haben %2%3: Sollen nicht alle weiterkommen, entscheidet die Turnierleitung mit Begründung.", moeglich, mit, m_fund);
        } else if (k == m_soll && k == mit && k != m_teiler) {
            o.zulaessigkeit = Zulaessigkeit::Zulaessig;
            o.begruendung = satz("Alle %1 mit mehr als der Hälfte der %2 möglichen Kreuze%3.", k, moeglich, m_fund);
        } else if (mit > m_band.hoechstens) { // zu viele: Paper-Redance (Annahme TAF-A47)
            o.begruendung += satz(" Eine Majorität haben %1: Es zählt die Kreuzsumme, bei Gleichstand am Schnitt der Redance.", mit);
        }
    }

    const Turnier &m_t;
    const Runde &m_r;
    const Bausteinbezug &m_b;
    const std::vector<std::pair<int, int>> &m_liste;
    int m_n;
    int m_finale;
    int m_teiler;
    Rundenstaerke m_band;
    Majoritaet m_major;
    bool m_alleMitMajoritaet;
    std::string m_fund;
    int m_soll = 0;
};

} // namespace

Schnittanalyse staerkeschnitte(const Turnier &t, int ri, const Phase &p)
{
    const auto liste = rangliste(t, t.runden[static_cast<std::size_t>(ri)]);
    if (liste.empty()) {
        Schnittanalyse a;
        a.maxZwischenrunden = 2;
        return a;
    }
    return Staerkeschnitt(t, ri, p, liste).analyse();
}

bool kreuzschnittZurEndrunde(const Phase &p, int anzahl) { return p.auswahl && anzahl <= zahlAus(*p.auswahl, "endrunde"); }

namespace {

// Sieht der Ablauf nach dieser Phase noch eine Zwischenrunde vor? Nach der letzten bleibt nur die Endrunde.
bool folgtAuswahl(const Turnier &t, const Phase &p, const Regelwerk &regeln)
{
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln, false);
    if (!bezug.ablauf)
        return false;
    for (const Uebergang &u : p.weiter)
        for (const Ziel &z : u.ziele)
            if (const Phase *zp = bezug.ablauf->phase(z.ziel); zp && zp->typ == Phasentyp::Auswahl)
                return true;
    return false;
}

// Schnitt am Teiler nach Kreuzsumme (kKreuzschnitt).
class Kreuzschnitt
{
public:
    Kreuzschnitt(const Turnier &t, int ri, const Phase &p, const Regelwerk &regeln, const std::vector<std::pair<int, int>> &liste)
        : m_r(t.runden[static_cast<std::size_t>(ri)]), m_liste(liste), m_erste(ri == 0), m_zwischenrunde(folgtAuswahl(t, p, regeln)),
          m_schnitte(summengrenzen(liste)), m_fund(schnittfund(p))
    {
        const Bausteinbezug &b = *p.auswahl;
        const int n = static_cast<int>(liste.size());
        m_finale = zahlAus(b, "endrunde");
        m_finaleGleich = std::max(m_finale, zahlAus(b, "endrundeBeiGleichstand"));
        // Mindestens die Hälfte der Runde, außer nach Gleichstand in der Runde davor
        // (I 60.5.2) und zur Endrunde nach der zweiten Zwischenrunde (I 60.5.1).
        const bool gleichstandVorher = mehrAlsVerlangt(t, ri);
        const int haelfte = std::min(n, std::max(2, mindestzahl(b, gestarteteDerRunde(m_r))));
        m_mindestFinale = gleichstandVorher || !m_zwischenrunde ? 2 : haelfte;
        m_mindestZwischen = gleichstandVorher ? 2 : haelfte;
        m_teiler = std::min(n, m_r.zuQualifizieren > 0 ? m_r.zuQualifizieren : m_finale);
        m_mitGleichen = n;
        for (int k : m_schnitte) {
            if (k >= m_teiler && k < m_mitGleichen)
                m_mitGleichen = k;
            if (k <= m_finale)
                m_unter = k;
        }
    }

    Schnittanalyse analyse()
    {
        Schnittanalyse a;
        a.maxZwischenrunden = 2;
        a.basis.moeglicheSchnitte = m_schnitte;
        a.basis.platzgleichheitAmTeiler = m_mitGleichen > m_teiler;
        setzeRegelfall();
        for (int k : m_schnitte)
            if (k >= 2)
                nimmOption(a, option(k), m_soll);
        oeffneBeiSackgasse(a, 2, m_fund, m_finaleGleich);
        uebernimmVorschlag(a, m_r, m_liste);
        return a;
    }

private:
    void setzeRegelfall()
    {
        if (m_teiler > m_finale && m_zwischenrunde) {
            m_soll = m_mitGleichen;
            m_ziel = Rundenziel::Zwischenrunde;
            m_warum = m_mitGleichen > m_teiler ? satz("Gleichstand am Teiler %1: alle Gleichstehenden kommen weiter", mal(m_teiler))
                                               : satz("die ersten %1 nach Kreuzsumme", mal(m_teiler));
        } else if (m_mitGleichen <= m_finale) {
            m_soll = m_mitGleichen;
            m_warum = satz("Endrunde mit %1", mal(m_mitGleichen));
        } else if (m_mitGleichen <= m_finaleGleich) {
            m_soll = m_mitGleichen;
            m_wahl = m_erste && m_zwischenrunde;
            m_warum = m_wahl ? satz("Gleichstand bis zum %1. Platz: Endrunde mit %1 ohne Zwischenrunde möglich", mal(m_mitGleichen))
                             : satz("Gleichstand bis zum %1. Platz: Endrunde mit %1", mal(m_mitGleichen));
        } else if (m_unter >= m_mindestFinale) {
            m_soll = m_unter;
            m_warum = satz("Gleichstand bis zum %1. Platz: Endrunde mit der größten möglichen Zahl bis %2", mal(m_mitGleichen), mal(m_finale));
        } else if (m_zwischenrunde) {
            m_soll = m_mitGleichen;
            m_ziel = Rundenziel::Zwischenrunde;
            m_warum = satz("Gleichstand bis zum %1. Platz und bis %2 weniger als die Hälfte: Zwischenrunde mit allen Gleichstehenden",
                           mal(m_mitGleichen), mal(m_finale));
        } // sonst lässt die Regel keinen Schnitt zu: Turnierleitung
    }

    Schnittoption option(int k) const
    {
        Schnittoption o;
        o.paare = k;
        o.ziel = k == m_soll ? m_ziel : k <= m_finaleGleich || !m_zwischenrunde ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde;
        const int mindest = o.ziel == Rundenziel::Endrunde ? m_mindestFinale : m_mindestZwischen;
        if (k == m_soll) {
            o.zulaessigkeit = m_wahl ? Zulaessigkeit::Zulaessig : Zulaessigkeit::Pflicht;
            o.begruendung = m_warum + m_fund + ".";
        } else if (k < mindest) {
            o.zulaessigkeit = Zulaessigkeit::Unzulaessig;
            o.begruendung = satz("Weniger als %1 in der nächsten Runde%2.", mal(mindest), m_fund);
        } else if (o.ziel == Rundenziel::Endrunde && k > m_finaleGleich) {
            o.zulaessigkeit = Zulaessigkeit::Unzulaessig;
            o.begruendung = satz("Mehr als %1 in der nächsten Runde%2.", mal(m_finaleGleich), m_fund);
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Abweichend vom Teiler%1: Entscheidung der Turnierleitung mit Begründung.", m_fund);
        }
        return o;
    }

    const Runde &m_r;
    const std::vector<std::pair<int, int>> &m_liste;
    bool m_erste;
    bool m_zwischenrunde;
    std::vector<int> m_schnitte;
    std::string m_fund;
    int m_finale = 0;
    int m_finaleGleich = 0;
    int m_mindestFinale = 0;
    int m_mindestZwischen = 0;
    int m_teiler = 0;
    int m_mitGleichen = 0; // kleinster Schnitt ab dem Teiler
    int m_unter = 0;       // größter Schnitt bis zur Endrundengröße
    int m_soll = 0;
    bool m_wahl = false; // Endrunde möglich, aber nicht vorgeschrieben (I 60.5.3)
    Rundenziel m_ziel = Rundenziel::Endrunde;
    std::string m_warum;
};

} // namespace

Schnittanalyse kreuzschnitte(const Turnier &t, int ri, const Phase &p, const Regelwerk &regeln)
{
    const auto liste = rangliste(t, t.runden[static_cast<std::size_t>(ri)]);
    if (liste.empty()) {
        Schnittanalyse a;
        a.maxZwischenrunden = 2;
        return a;
    }
    return Kreuzschnitt(t, ri, p, regeln, liste).analyse();
}

// --- Vorgegebene Zahl (Diamond Cup) -------------------------------------------------

int zahlParameter(const Bausteinbezug &b, const char *name) { return zahlAus(b, name); }

int zielzahlBei(const Phase &p, int n)
{
    const int weiter = p.auswahl ? zahlAus(*p.auswahl, "weiter") : 0;
    return weiter > 0 ? std::min(weiter, n) : n;
}

void setzeZielangaben(Runde &r, const Phase &p, int ri)
{
    r.zielzahl = 0;
    r.kreuzeAusRunden.clear();
    if (!p.auswahl || p.auswahl->kennung != kZielzahl)
        return;
    const int weiter = zahlAus(*p.auswahl, "weiter");
    r.zielzahl = weiter > 0 ? weiter : kAlleWeiter;
    for (int j = std::max(0, ri + 1 - zahlAus(*p.auswahl, "runden")); j < ri; ++j)
        r.kreuzeAusRunden.push_back(j);
}

namespace {

// Schnitt auf die vorgegebene Zahl (kZielzahl).
class Zielzahlschnitt
{
public:
    Zielzahlschnitt(const Turnier &t, int ri, const Phase &p, const Vorrundenergebnis &e)
        : m_t(t), m_p(p), m_r(t.runden[static_cast<std::size_t>(ri)]), m_e(e), m_n(static_cast<int>(e.reihenfolge.size()) - e.abwesend),
          m_weiter(zahlAus(*p.auswahl, "weiter")), m_hoechstens(zahlAus(*p.auswahl, "hoechstens")), m_ziel(zielzahlBei(p, m_n)),
          m_fund(schnittfund(p)), m_mitGleichen(m_n)
    {
        for (int k : e.moeglicheSchnitte) {
            if (k >= m_ziel && k < m_mitGleichen)
                m_mitGleichen = k;
            if (k <= m_ziel)
                m_unter = std::max(m_unter, k);
        }
    }

    Schnittanalyse analyse(const Regelwerk &regeln) const
    {
        Schnittanalyse a;
        a.maxZwischenrunden = 2;
        a.basis.moeglicheSchnitte = m_e.moeglicheSchnitte;
        a.basis.platzgleichheitAmTeiler = m_mitGleichen > m_ziel;
        // Gleichstand schon unter den Ersten und mehr, als in die Endrunde passen: kein Regelfall, unten entscheidet die Turnierleitung.
        const int soll = !zuViele() ? m_mitGleichen : m_unter >= 2 ? m_unter : 0;
        // Ob danach die Endrunde folgt, steht in den Übergängen der Phase (kleine Felder).
        const Ablaufbezug bezug = ablaufDesTurniers(m_t, regeln, false);
        for (int k : m_e.moeglicheSchnitte) {
            if (k < 2)
                continue;
            Schnittoption o;
            o.paare = k;
            o.ziel = inEndrunde(bezug, k) ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde;
            beurteile(o, soll);
            nimmOption(a, std::move(o), soll);
        }
        oeffneBeiSackgasse(a, 2, m_fund, m_hoechstens);
        if (a.vorschlag >= 0) {
            const Schnittoption &o = a.optionen[static_cast<std::size_t>(a.vorschlag)];
            a.basis.entscheidung = o.ziel == Rundenziel::Endrunde ? Entscheidung::Endrunde : Entscheidung::Zwischenrunde;
            a.basis.starter.assign(m_e.reihenfolge.begin(), m_e.reihenfolge.begin() + o.paare);
        }
        return a;
    }

private:
    bool zuViele() const { return m_hoechstens > 0 && m_mitGleichen > m_hoechstens; }

    std::string warum() const
    {
        if (m_weiter == 0)
            return satz("Nach dieser Runde scheidet niemand aus");
        if (zuViele())
            return satz("Gleichstand bis zum %1. Platz: Endrunde mit der größten möglichen Zahl bis %2", m_mitGleichen, m_ziel);
        if (m_mitGleichen > m_ziel)
            return satz("Gleichstand auf Platz %1: alle Gleichstehenden kommen weiter", m_ziel);
        if (m_ziel < m_weiter)
            return satz("Nicht mehr als %1 in der Runde: alle kommen weiter", m_weiter);
        return m_r.kreuzeAusRunden.empty() ? satz("die ersten %1 nach Kreuzsumme", m_ziel)
                                           : satz("die ersten %1 nach der Summe der Kreuze aus %2 Runden", m_ziel, m_r.kreuzeAusRunden.size() + 1);
    }

    bool inEndrunde(const Ablaufbezug &bezug, int k) const
    {
        Graphlage lage;
        lage.starter = m_n;
        lage.gewaehlt = k;
        lage.uebrige = static_cast<int>(m_r.startnummern.size()) - k;
        lage.turnierform = m_t.turnierform;
        lage.wertung = m_p.wertung;
        lage.ausgang = "zwischenrunde";
        const Engineschritt s = bezug.ablauf ? naechsterSchritt(*bezug.ablauf, m_p.id, lage) : Engineschritt{};
        return s.art == Schrittart::Phase && !s.ziele.empty() && s.ziele.front().typ == Phasentyp::Platzierung;
    }

    void beurteile(Schnittoption &o, int soll) const
    {
        if (o.paare == soll) {
            o.zulaessigkeit = Zulaessigkeit::Pflicht;
            o.begruendung = warum() + m_fund + ".";
        } else if (m_weiter == 0) {
            o.zulaessigkeit = Zulaessigkeit::Unzulaessig;
            o.begruendung = satz("Nach dieser Runde scheidet niemand aus") + m_fund + ".";
        } else if (m_hoechstens > 0 && o.paare > m_hoechstens) {
            o.zulaessigkeit = Zulaessigkeit::Unzulaessig;
            o.begruendung = satz("Mehr als %1 in der nächsten Runde%2.", m_hoechstens, m_fund);
        } else {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Abweichend von den vorgesehenen %1%2: Entscheidung der Turnierleitung mit Begründung.", m_weiter, m_fund);
        }
    }

    const Turnier &m_t;
    const Phase &m_p;
    const Runde &m_r;
    const Vorrundenergebnis &m_e;
    int m_n;
    int m_weiter;
    int m_hoechstens;
    int m_ziel;
    std::string m_fund;
    int m_mitGleichen; // kleinster Schnitt ab der Zielzahl
    int m_unter = 0;   // größter Schnitt bis zur Zielzahl
};

} // namespace

Schnittanalyse zielzahlschnitte(const Turnier &t, int ri, const Phase &p, const Regelwerk &regeln)
{
    const Vorrundenergebnis e = vorrundenergebnis(t, ri);
    if (static_cast<int>(e.reihenfolge.size()) - e.abwesend <= 0) {
        Schnittanalyse a;
        a.maxZwischenrunden = 2;
        return a;
    }
    return Zielzahlschnitt(t, ri, p, e).analyse(regeln);
}

// --- Hoffnungsrunde ---------------------------------------------------------------

std::vector<int> kreuzgrenzen(const Turnier &t, const Runde &r)
{
    const auto liste = rangliste(t, r);
    const std::map<int, int> rang = reihungNachRedance(t, r);
    const auto gleich = [&](int a, int b) {
        const auto x = rang.find(a), y = rang.find(b);
        return (x == rang.end() ? 0 : x->second) == (y == rang.end() ? 0 : y->second);
    };
    std::vector<int> schnitte;
    for (std::size_t k = 1; k <= liste.size(); ++k)
        if (k == liste.size() || liste[k - 1].first != liste[k].first || !gleich(liste[k - 1].second, liste[k].second))
            schnitte.push_back(static_cast<int>(k));
    return schnitte;
}

void passeRestplanAn(const Turnier &t, std::vector<GeplanteRunde> &rest, GeplanteRunde endrunde, const Regelwerk &regeln)
{
    if (std::none_of(t.runden.begin(), t.runden.end(), [](const Runde &r) { return !r.direktWeiter.empty(); }))
        return;
    if (rest.empty())
        rest.push_back(std::move(endrunde));
    const Runde &h = t.runden.back();
    if (h.direktWeiter.empty())
        return;
    // Direkt Qualifizierte und Aufsteiger tanzen zusammen; die Zahlen stehen fest.
    const int ri = static_cast<int>(t.runden.size()) - 1;
    const int paare = h.schnitt > 0 ? h.schnitt + static_cast<int>(direktQualifizierte(t, ri).size()) : verlangteStarter(t, ri);
    const Phase *phase = kreuzphase(t, ri, regeln);
    if (phase && kreuzschnittZurEndrunde(*phase, paare)) {
        rest.erase(rest.begin(), rest.end() - 1);
    } else if (phasentypDerArt(rest.front().art) == Phasentyp::Platzierung) {
        GeplanteRunde zwischen;
        zwischen.art = Rundenart::Zwischenrunde;
        rest.insert(rest.begin(), std::move(zwischen));
    }
    rest.front().paare = paare;
}

Schnittanalyse direktschnitte(const Turnier &t, int ri)
{
    Schnittanalyse a;
    a.maxZwischenrunden = 1;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    a.basis.moeglicheSchnitte = kreuzgrenzen(t, r);
    a.basis.entscheidung = Entscheidung::Zwischenrunde;
    const int n = static_cast<int>(aktiveStarter(t, r).size());
    const bool finale = folgtKleinesFinale(t, ri); // statt der Hoffnungsrunde Kleines und Großes Finale
    const int direkt = static_cast<int>((finale ? direktImGrossenFinale(t, ri) : direktQualifizierte(t, ri + 1)).size());
    if (finale)
        a.basis.entscheidung = Entscheidung::Endrunde;
    for (int k : a.basis.moeglicheSchnitte) {
        if (k < 2 || k > n - 2)
            continue;
        if (k == direkt)
            a.vorschlag = static_cast<int>(a.optionen.size());
        if (finale)
            a.optionen.push_back({k, Rundenziel::Endrunde, Zulaessigkeit::Zulaessig,
                                  satz("Direkt im Großen Finale; alle übrigen tanzen das Kleine Finale, dessen Sieger danach auch das Große.")});
        else
            a.optionen.push_back({k, Rundenziel::Zwischenrunde, Zulaessigkeit::Zulaessig,
                              satz("Direkt weiter; alle übrigen tanzen die Hoffnungsrunde.")});
    }
    return a;
}

namespace {

// Aufsteiger aus der Hoffnungsrunde zu den direkt Qualifizierten (kAufsteiger).
class Aufsteigerschnitt
{
public:
    Aufsteigerschnitt(const Turnier &t, int ri, const Phase &p)
        : m_t(t), m_r(t.runden[static_cast<std::size_t>(ri)]), m_b(*p.auswahl), m_liste(rangliste(t, m_r)),
          m_n(static_cast<int>(m_liste.size())), m_direkt(static_cast<int>(direktQualifizierte(t, ri).size())),
          m_finale(zahlAus(m_b, "endrunde")), m_finaleGleich(std::max(m_finale, zahlAus(m_b, "endrundeBeiGleichstand"))),
          m_band(staerkeFuer(m_b, m_direkt + m_r.zuQualifizieren)), m_major(majoritaetDerRunde(t, m_r, m_b, m_liste)),
          m_alleMitMajoritaet(m_major.pflicht && m_band && m_major.mit >= 1 && m_direkt + m_major.mit >= 2
                              && m_direkt + m_major.mit <= m_band->hoechstens)
    {
    }

    Schnittanalyse analyse()
    {
        Schnittanalyse a;
        a.maxZwischenrunden = 1;
        a.basis.moeglicheSchnitte = kreuzgrenzen(m_t, m_r);
        setzeSoll(a.basis.moeglicheSchnitte);
        a.basis.platzgleichheitAmTeiler = m_soll != std::min(m_n, m_r.zuQualifizieren) && !(m_alleMitMajoritaet && m_soll == m_major.mit);
        if (m_n == 0 && m_direkt >= 2) { // alle Starter der Hoffnungsrunde ausgefallen
            setzeNurDirekte(a);
            return a;
        }
        for (int k : a.basis.moeglicheSchnitte)
            if (m_direkt + k >= 2)
                nimmOption(a, option(k), m_soll);
        uebernimmVorschlag(a, m_r, m_liste);
        return a;
    }

private:
    bool imSpielraum(int k) const { return m_band && m_direkt + k >= m_band->mindestens && m_direkt + k <= m_band->hoechstens; }

    void setzeSoll(const std::vector<int> &schnitte)
    {
        // Der kleinste Schnitt mit so vielen Aufsteigern, wie vor der Runde festgelegt wurde.
        for (int k : schnitte)
            if (m_soll == 0 && k >= std::min(m_n, m_r.zuQualifizieren))
                m_soll = k;
        // Angestrebte Rundenstärke (TAF L.3.2 a): Reicht der Spielraum für alle Gleichstehenden nicht, knapp darunter.
        if (m_band && m_soll > m_r.zuQualifizieren && !imSpielraum(m_soll))
            for (int k : schnitte)
                if (k < m_r.zuQualifizieren && imSpielraum(k))
                    m_soll = k;
        // „pflicht“ (L.3.2 b): wie bei staerkeschnitte.
        if (m_major.mit >= 1 && m_direkt + m_major.mit >= 2)
            m_soll = std::min(m_soll, m_major.mit);
        // Wer die Majorität hat, kommt weiter, solange die Rundenstärke reicht (Annahme TAF-A51, wie bei staerkeschnitte).
        if (m_alleMitMajoritaet)
            m_soll = std::max(m_soll, m_major.mit);
    }

    void setzeNurDirekte(Schnittanalyse &a) const
    {
        a.basis.moeglicheSchnitte = {0};
        a.optionen.push_back({0, m_direkt <= m_finale ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde, Zulaessigkeit::Pflicht,
                              satz("In der Hoffnungsrunde ist niemand mehr übrig: Die %1 direkt Qualifizierten tanzen allein weiter.", m_direkt)});
        a.vorschlag = 0;
        a.basis.entscheidung = m_direkt <= m_finale ? Entscheidung::Endrunde : Entscheidung::Zwischenrunde;
    }

    Schnittoption option(int k) const
    {
        Schnittoption o;
        o.paare = k;
        o.ziel = m_direkt + k <= (k > m_r.zuQualifizieren ? m_finaleGleich : m_finale) ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde;
        o.zulaessigkeit = m_band ? (k == m_soll || imSpielraum(k) ? Zulaessigkeit::Zulaessig : Zulaessigkeit::Turnierleitung)
                          : k == m_soll ? Zulaessigkeit::Pflicht : Zulaessigkeit::Turnierleitung;
        o.begruendung = nachStaerke(k);
        if (!m_major.pflicht)
            o.begruendung += majoritaetHinweis(m_t, m_r, m_liste, k, m_b);
        else
            beurteileMajoritaet(o);
        return o;
    }

    std::string nachStaerke(int k) const
    {
        const int verlangt = m_r.zuQualifizieren;
        if (imSpielraum(k) && k != verlangt)
            return satz("%1 statt %2 Aufsteiger, mit den %3 direkt Qualifizierten %4 in der nächsten Runde; angestrebt sind %5 bis %6.", k,
                        verlangt, m_direkt, m_direkt + k, m_band->mindestens, m_band->hoechstens);
        if (k != m_soll)
            return satz("Abweichend von den festgelegten %1 Aufsteigern: Entscheidung der Turnierleitung mit Begründung.", verlangt);
        if (k > verlangt)
            return satz("Gleichstand am Schnitt: %1 statt %2 Aufsteiger, mit den %3 direkt Qualifizierten %4 in der nächsten Runde.", k,
                        verlangt, m_direkt, m_direkt + k);
        if (k < verlangt)
            return satz("Nach Ausfällen sind nur %1 übrig: Alle steigen auf, mit den %2 direkt Qualifizierten %3 in der nächsten Runde.", k, m_direkt,
                        m_direkt + k);
        return satz("%1 Aufsteiger, mit den %2 direkt Qualifizierten %3 in der nächsten Runde.", k, m_direkt, m_direkt + k);
    }

    // „pflicht“: Die Majorität geht der Rundenstärke vor.
    void beurteileMajoritaet(Schnittoption &o) const
    {
        const int k = o.paare, mit = m_major.mit, moeglich = m_major.moeglich;
        if (k > mit) {
            o.zulaessigkeit = mit >= 1 ? Zulaessigkeit::Unzulaessig : Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Nur %1 haben mehr als die Hälfte der %2 möglichen Kreuze%3; ohne Majorität kommt niemand weiter.", mit, moeglich, std::string());
        } else if (m_alleMitMajoritaet && k < mit) {
            o.zulaessigkeit = Zulaessigkeit::Turnierleitung;
            o.begruendung = satz("Mehr als die Hälfte der %1 möglichen Kreuze haben %2%3: Sollen nicht alle weiterkommen, entscheidet die Turnierleitung mit Begründung.", moeglich, mit, std::string());
        } else if (k == m_soll && k == mit && k != m_r.zuQualifizieren) {
            o.begruendung = satz("Alle %1 mit mehr als der Hälfte der %2 möglichen Kreuze%3.", k, moeglich, std::string());
        }
    }

    const Turnier &m_t;
    const Runde &m_r;
    const Bausteinbezug &m_b;
    std::vector<std::pair<int, int>> m_liste;
    int m_n;
    int m_direkt;
    int m_finale;
    int m_finaleGleich;
    std::optional<Rundenstaerke> m_band;
    Majoritaet m_major;
    bool m_alleMitMajoritaet;
    int m_soll = 0;
};

} // namespace

Schnittanalyse aufsteigerschnitte(const Turnier &t, int ri, const Phase &p)
{
    return Aufsteigerschnitt(t, ri, p).analyse();
}

// --- Schnitt nach absoluter Wertung ---------------------------------------------

const Phase *punkteschnittphase(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (regeln.ablaeufe.implizit || regeln.ablaeufe.ablaeufe.empty() || ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return nullptr;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    const Phase *p = b.implizit || !b.ablauf ? nullptr : b.ablauf->phase(phaseDerRunde(t, ri));
    if (p)
        p = &phaseMitWertung(*p, *b.daten, t.runden[static_cast<std::size_t>(ri)]);
    return p && p->auswahl && p->auswahl->kennung == kPunkteschnitt ? p : nullptr;
}

int punkteschnittVorschlag(const Phase &p, int n)
{
    const Bausteinbezug &b = *p.auswahl;
    int k = n <= zahlAus(b, "alleBis") ? n : mindestzahl(b, n, "vorschlagAnteil", true);
    if (const int v = zahlAus(b, "vorschlag"); v > 0)
        k = std::min(n, v);
    if (k == 0)
        k = n;
    if (const int h = zahlAus(b, "hoechstens"); h > 0)
        k = std::min(k, h);
    if (parameter(b, "turnierbaum")) // Setzliste: 16 ab 16 Startern (TAF E.1.7.4), 8 ab 10, sonst 4 (IDO Rule Book 3, Breaking 8 b)
        k = std::min(k, n >= 16 ? 16 : n >= 10 ? 8 : n >= 4 ? 4 : 2);
    return std::max({2, k, mindestzahl(b, n)});
}

static int gewerteteDerRunde(const AjsAuswertung &e)
{
    return static_cast<int>(std::count_if(e.rangfolge.begin(), e.rangfolge.end(), [&](std::size_t i) { return !e.paare[i].letzter; }));
}

static int angetreteneDerRunde(const AjsAuswertung &e)
{
    return static_cast<int>(std::count_if(e.paare.begin(), e.paare.end(), [](const AjsPaarergebnis &p) { return !p.nichtAngetreten; }));
}

// Mindestens die Hälfte der Runde, aber nie mehr, als gewertet wurden: Ausgefallene und Disqualifizierte können nicht weiterkommen.
static int punkteschnittMindestens(const Bausteinbezug &b, const AjsAuswertung &e)
{
    return std::max(2, std::min(mindestzahl(b, angetreteneDerRunde(e)), gewerteteDerRunde(e)));
}

std::string punkteschnittHindernis(const Phase &p, const AjsAuswertung &e, int anzahl)
{
    const Bausteinbezug &b = *p.auswahl;
    const int n = angetreteneDerRunde(e);
    const std::string fund = schnittfund(p);
    const int mindest = punkteschnittMindestens(b, e);
    if (anzahl < mindest)
        return satz("Mindestens die Hälfte der Runde kommt weiter: %1 von %2%3.", mindest, n, fund);
    if (anzahl > n)
        return satz("Die Runde hat nur %1 Starter.", n);
    if (parameter(b, "turnierbaum") && (anzahl & (anzahl - 1)) != 0)
        return satz("Für die Begegnungen braucht es 2, 4, 8 oder 16 Starter, nicht %1%2. Stehen am Schnitt mehrere gleich, entscheidet ein Redance.", anzahl, fund);
    // Wer tanzt noch um Platz 3 (Crews, TAF E.1.6)? Gleiche an dieser Grenze klärt ein Redance, nicht die Startnummer.
    const int bis = anzahl + zahlAus(b, "uebrige");
    if (bis > anzahl && bis < n) {
        const AjsPaarergebnis &x = e.paare[e.rangfolge[static_cast<std::size_t>(bis) - 1]], &y = e.paare[e.rangfolge[static_cast<std::size_t>(bis)]];
        if (!x.letzter && !y.letzter && x.platz == y.platz)
            return satz("Auf Platz %1 stehen Nr. %2 und Nr. %3 gleich: Vor der nächsten Runde entscheidet ein Redance%4.", x.platz.von, x.startnummer, y.startnummer, fund);
    }
    const int h = zahlAus(b, "hoechstens");
    if (h > 0 && anzahl > h) {
        const int gleich = zahlAus(b, "hoechstensBeiGleichstand");
        const AjsAuswahl w = ajsWeiterkommende(e, h, true);
        if (!(w.gleichstandAnGrenze && anzahl == w.mitAllen && anzahl <= gleich))
            return gleich > h ? satz("Höchstens %1 in der nächsten Runde, bei Gleichstand an der Grenze %2%3.", h, gleich, fund)
                              : satz("Höchstens %1 in der nächsten Runde%2.", h, fund);
    }
    return {};
}

Punkteschnittabwaegung punkteschnittAbwaegung(const Phase &p, const AjsAuswertung &e)
{
    Punkteschnittabwaegung x;
    const Bausteinbezug &b = *p.auswahl;
    const int h = zahlAus(b, "hoechstens");
    // Battles: Gleiche trennt dort ein Redance (TAF E.1.6).
    if (h <= 0 || zahlAus(b, "uebrige") > 0 || parameter(b, "turnierbaum") || !e.auswertbar)
        return x;
    const int mindest = punkteschnittMindestens(b, e), gewertet = gewerteteDerRunde(e);
    int weniger = 0, mehr = 0;
    for (int k = 2; k <= gewertet; ++k) {
        const AjsAuswahl w = ajsWeiterkommende(e, k, false);
        if (w.gleichstandAnGrenze || w.mitAllen != k)
            continue; // trennt Gleiche
        if (punkteschnittHindernis(p, e, k).empty())
            return x; // die Regel lässt eine Zahl zu
        if (k <= h)
            weniger = k;
        if (k >= mindest && mehr == 0)
            mehr = k;
    }
    x.zuWenige = weniger;
    x.zuViele = mehr;
    if (weniger == 0 && mehr == 0)
        return x;
    x.mindest = mindest;
    x.hoechstens = h;
    const std::string fund = schnittfund(p);
    x.grund = weniger > 0 && mehr > 0
                  ? satz("Mindestens die Hälfte (%1) und höchstens %2 in der nächsten Runde gehen hier nicht zusammen%3. Möglich sind %4 "
                         "(weniger als die Hälfte) oder %5 (mehr als die Höchstzahl). Die Chairperson entscheidet mit Begründung.",
                         mindest, h, fund, weniger, mehr)
                  : satz("Mindestens die Hälfte (%1) und höchstens %2 in der nächsten Runde gehen hier nicht zusammen%3. Wegen "
                         "Gleichstand sind nur %4 möglich. Die Chairperson entscheidet mit Begründung.",
                         mindest, h, fund, std::max(weniger, mehr));
    return x;
}

Punkteschnittwahl punkteschnittWahl(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    Punkteschnittwahl x;
    const Phase *p = punkteschnittphase(t, ri, regeln);
    if (!p)
        return x;
    const AjsAuswertung e = werteAjsRunde(t, t.runden[static_cast<std::size_t>(ri)]);
    if (!e.auswertbar)
        return x;
    x.abwaegung = punkteschnittAbwaegung(*p, e);
    if (x.abwaegung.noetig()) {
        x.hindernis = x.abwaegung.grund;
        return x;
    }
    Schrittanfrage anfrage;
    anfrage.runde = ri;
    anfrage.paare = anzahl;
    const Engineschritt schritt = naechsterSchritt(t, regeln, anfrage);
    const bool zumFinale = !schritt.ziele.empty() && schritt.ziele.front().typ == Phasentyp::Platzierung;
    const AjsAuswahl w = ajsWeiterkommende(e, anzahl, zumFinale);
    x.hindernis = punkteschnittHindernis(*p, e, w.mitAllen);
    if (x.hindernis.empty())
        x.alle = w.mitAllen;
    if (w.wahl) {
        const std::string h = punkteschnittHindernis(*p, e, w.ohne);
        if (h.empty())
            x.ohne = w.ohne;
        else if (x.hindernis.empty())
            x.hindernis = h;
    }
    return x;
}

// --- Begegnungen im K.-o. ------------------------------------------------------------

std::vector<int> turnierbaum(int plaetze)
{
    static const std::vector<int> alle{1, 16, 9, 8, 5, 12, 13, 4, 3, 14, 11, 6, 7, 10, 15, 2}; // TAF E.1.6, Schaubild
    std::vector<int> l;
    for (int p : alle)
        if (p <= plaetze)
            l.push_back(p);
    return l;
}

std::map<int, int> setzplaetze(const Turnier &t, int ri)
{
    std::map<int, int> rang;
    for (int i = std::min(ri, static_cast<int>(t.runden.size())) - 1; i >= 0; --i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        if (r.begegnungen)
            continue;
        if (istAjsRunde(r))
            for (const AjsPaarergebnis &p : werteAjsRunde(t, r).paare)
                rang[p.startnummer] = p.platz.von;
        break;
    }
    return rang;
}

namespace {

// Platz der Starter im Turnierbaum, 0 = leer: die Sieger der vorherigen Begegnungen in deren Reihenfolge.
std::vector<int> baumAusVorrunde(const Runde &vorher, const Runde &r)
{
    std::vector<int> reihe;
    for (const std::vector<int> &paarung : vorher.auslosung.gruppen.front()) {
        const auto weiter = std::find_if(paarung.begin(), paarung.end(), [&](int nr) { return std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end(); });
        reihe.push_back(weiter == paarung.end() ? 0 : *weiter);
    }
    return reihe;
}

// Dasselbe für die erste Runde mit Begegnungen: nach Setzplatz, bei gleichem gelost.
std::vector<int> baumNachSetzplatz(const Turnier &t, int ri, std::uint64_t startwert)
{
    std::vector<int> gesetzt = t.runden[static_cast<std::size_t>(ri)].startnummern;
    std::sort(gesetzt.begin(), gesetzt.end());
    Zufall z(startwert);
    for (std::size_t i = gesetzt.size(); i > 1; --i)
        std::swap(gesetzt[i - 1], gesetzt[z.unter(i)]);
    const std::map<int, int> rang = setzplaetze(t, ri);
    const auto platz = [&](int nr) { const auto it = rang.find(nr); return it == rang.end() ? static_cast<int>(rang.size()) + 1 : it->second; };
    std::stable_sort(gesetzt.begin(), gesetzt.end(), [&](int a, int b) { return platz(a) < platz(b); });
    int plaetze = 2;
    while (plaetze < static_cast<int>(gesetzt.size()))
        plaetze *= 2;
    std::vector<int> reihe;
    for (int p : turnierbaum(plaetze))
        reihe.push_back(p <= static_cast<int>(gesetzt.size()) ? gesetzt[static_cast<std::size_t>(p) - 1] : 0);
    return reihe;
}

// Je zwei Nachbarn im Turnierbaum; ohne Gegner steht einer allein.
std::vector<std::vector<int>> paarungenAus(const std::vector<int> &reihe)
{
    std::vector<std::vector<int>> paarungen;
    for (std::size_t i = 0; i < reihe.size(); i += 2) {
        std::vector<int> p;
        for (std::size_t k = i; k < i + 2 && k < reihe.size(); ++k)
            if (reihe[k] > 0)
                p.push_back(reihe[k]);
        if (!p.empty())
            paarungen.push_back(std::move(p));
    }
    return paarungen;
}

} // namespace

void setzeBegegnungen(Turnier &t, int ri, std::uint64_t startwert, const std::string &zeitpunkt)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return;
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const Runde *vorher = ri > 0 ? &t.runden[static_cast<std::size_t>(ri) - 1] : nullptr;
    const bool folge = vorher && vorher->begegnungen && !vorher->auslosung.gruppen.empty();
    const std::vector<std::vector<int>> paarungen = paarungenAus(folge ? baumAusVorrunde(*vorher, r) : baumNachSetzplatz(t, ri, startwert));
    r.auslosung = {};
    r.auslosung.gruppen = baueAuslosung({paarungen}, static_cast<int>(effektiveTaenze(t, r).size()), true);
    r.auslosung.herkunft = Losherkunft::Ausgelost;
    r.auslosung.jeTanz = false;
    r.auslosung.startwert = static_cast<int>(startwert % 1000000);
    r.auslosung.zeitpunkt = zeitpunkt;
}

int siegerDerBegegnung(const Turnier &t, const Runde &r, const std::vector<int> &paarung)
{
    const std::vector<int> aktiv = aktiveStarter(t, r);
    std::vector<int> da;
    for (int nr : paarung)
        if (std::find(aktiv.begin(), aktiv.end(), nr) != aktiv.end())
            da.push_back(nr);
    if (da.size() == 1)
        return da.front();
    const std::vector<int> summen = kreuzsummenDerRunde(r);
    for (int nr : da)
        if (kreuzeVon(r, summen, nr) >= mehrheit(t, r))
            return nr;
    return 0;
}

std::vector<int> siegerDerBegegnungen(const Turnier &t, const Runde &r)
{
    std::vector<int> l;
    if (!r.auslosung.gruppen.empty())
        for (const std::vector<int> &p : r.auslosung.gruppen.front())
            if (const int nr = siegerDerBegegnung(t, r, p); nr > 0)
                l.push_back(nr);
    std::sort(l.begin(), l.end());
    return l;
}

namespace {

// Zettel (ab 1), der in dieser Paarung bei beiden ein Kreuz hat; 0 = keiner.
std::size_t doppelterZettel(const Runde &r, const std::vector<std::vector<int>> &tanz, const std::vector<int> &paarung)
{
    std::map<std::size_t, int> stimmen;
    for (int nr : paarung) {
        const auto s = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin());
        if (s >= tanz.size())
            continue;
        for (std::size_t w = 0; w < tanz[s].size(); ++w)
            if (tanz[s][w] > 0 && ++stimmen[w] > 1)
                return w + 1;
    }
    return 0;
}

// Ein Wertungsrichter stimmt je Begegnung nur für einen; sonst hätten womöglich beide die Mehrheit.
std::string zuVieleStimmen(const Turnier &t, const Runde &r)
{
    const std::vector<std::vector<int>> &paarungen = r.auslosung.gruppen.front();
    if (r.eingabeart == Eingabeart::Einzelkreuze) {
        for (const auto &tanz : r.wertungen)
            for (const std::vector<int> &p : paarungen)
                if (const std::size_t zettel = doppelterZettel(r, tanz, p))
                    return satz("Begegnung Nr. %1 gegen Nr. %2: Zettel %3 hat bei beiden ein Kreuz.", p.front(), p.back(), zettel);
        return {};
    }
    const std::vector<int> summen = kreuzsummenDerRunde(r);
    const int stimmen = static_cast<int>(effektiveTaenze(t, r).size() * effektiveWertungsrichter(t, r).size());
    for (const std::vector<int> &p : paarungen)
        if (p.size() == 2 && std::max(0, kreuzeVon(r, summen, p[0])) + std::max(0, kreuzeVon(r, summen, p[1])) > stimmen)
            return satz("Begegnung Nr. %1 gegen Nr. %2: mehr Kreuze als die %3 möglichen.", p[0], p[1], stimmen);
    return {};
}

} // namespace

std::string offeneBegegnung(const Turnier &t, const Runde &r)
{
    if (r.auslosung.gruppen.empty())
        return satz("Die Paarungen fehlen.");
    if (std::string s = zuVieleStimmen(t, r); !s.empty())
        return s;
    const std::vector<int> aktiv = aktiveStarter(t, r);
    for (const std::vector<int> &p : r.auslosung.gruppen.front()) {
        const bool leer = std::none_of(p.begin(), p.end(), [&](int nr) { return std::find(aktiv.begin(), aktiv.end(), nr) != aktiv.end(); });
        if (!leer && siegerDerBegegnung(t, r, p) == 0)
            return satz("Begegnung Nr. %1 gegen Nr. %2: niemand hat die Mehrheit aller Wertungsrichter. Beide tanzen noch einmal, danach muss jeder Wertungsrichter entscheiden.",
                        p.front(), p.back());
    }
    return {};
}

Schnittanalyse begegnungsschnitte(const Turnier &t, int ri, const Phase &p)
{
    Schnittanalyse a;
    a.maxZwischenrunden = 4;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    a.basis.entscheidung = Entscheidung::Turnierleitung;
    if (!offeneBegegnung(t, r).empty())
        return a;
    const std::vector<int> sieger = siegerDerBegegnungen(t, r);
    if (sieger.empty())
        return a;
    const int k = static_cast<int>(sieger.size());
    const bool finale = k <= 2;
    std::string fund;
    for (const auto &q : p.fundstellen)
        fund += (fund.empty() ? " (" : ", ") + q;
    if (!fund.empty())
        fund += ")";
    a.basis.moeglicheSchnitte = {k};
    a.basis.entscheidung = finale ? Entscheidung::Endrunde : Entscheidung::Zwischenrunde;
    for (int nr : sieger)
        a.basis.starter.push_back(static_cast<int>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin()));
    a.optionen.push_back({k, finale ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde, Zulaessigkeit::Pflicht,
                          satz("Die Sieger der %1 Begegnungen kommen weiter%2.", k, fund)});
    a.vorschlag = 0;
    return a;
}

// --- Startfolge, WR-Gruppen ----------------------------------------------------

// „+1“: Wer das Kleine Finale gewonnen hat, tanzt im Großen als Letzter (TAF K.8).
static void stelleSiegerAnsEnde(const Turnier &t, int ri, std::vector<int> &reihe)
{
    const std::vector<int> sieger = siegerDesKleinenFinales(t, ri - 1);
    std::stable_partition(reihe.begin(), reihe.end(), [&](int nr) { return std::find(sieger.begin(), sieger.end(), nr) == sieger.end(); });
}

void loseStartfolge(Turnier &t, int ri, std::uint64_t startwert, const std::string &zeitpunkt)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return;
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (r.begegnungen)
        return setzeBegegnungen(t, ri, startwert, zeitpunkt);
    std::vector<int> reihe = r.startnummern;
    if (r.folgeNachNummer) {
        std::sort(reihe.begin(), reihe.end());
        if (ri % 2 == 1)
            std::reverse(reihe.begin(), reihe.end());
        startwert = 0;
    } else {
        Zufall z(startwert);
        for (std::size_t i = reihe.size(); i > 1; --i)
            std::swap(reihe[i - 1], reihe[z.unter(i)]);
    }
    stelleSiegerAnsEnde(t, ri, reihe);
    std::vector<std::vector<int>> einteilung;
    for (int nr : reihe)
        einteilung.push_back({nr});
    r.auslosung.gruppen = baueAuslosung({einteilung}, static_cast<int>(effektiveTaenze(t, r).size()), true);
    r.auslosung.herkunft = Losherkunft::Ausgelost;
    r.auslosung.jeTanz = false;
    r.auslosung.startwert = static_cast<int>(startwert % 1000000);
    r.auslosung.zeitpunkt = zeitpunkt;
}

bool istVortragswettbewerb(const Turnier &t) { return t.taenze.size() == 1 && t.taenze.front() == "Vortrag"; }

bool setzeStartfolge(Turnier &t, int ri, const std::vector<int> &folge, const std::string &zeitpunkt)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return false;
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    std::vector<std::vector<int>> einteilung;
    for (int nr : folge)
        einteilung.push_back({nr});
    const int taenze = static_cast<int>(effektiveTaenze(t, r).size());
    const Auslosung a = baueAuslosung({einteilung}, taenze, true);
    if (!pruefeAuslosung(a, antretendePaare(r), taenze).empty())
        return false;
    r.auslosung.gruppen = a;
    r.auslosung.herkunft = Losherkunft::VonHand;
    r.auslosung.jeTanz = false;
    r.auslosung.startwert = 0;
    r.auslosung.zeitpunkt = zeitpunkt;
    return true;
}

std::vector<int> umgekehrteStartfolge(const Turnier &t, int ri)
{
    if (ri < 1 || ri >= static_cast<int>(t.runden.size()))
        return {};
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    // Kleines und Großes Finale kommen beide aus der Vorrunde, nicht auseinander.
    int aus = r.feldAus.runde >= 0 && r.feldAus.runde < ri ? r.feldAus.runde : ri - 1;
    if (folgtHoffnungsrunde(t, aus - 1)) // die letzte Runde, die alle Starter getanzt haben
        --aus;
    std::vector<int> folge = startfolge(t, t.runden[static_cast<std::size_t>(aus)]);
    if (folge.empty())
        return {};
    std::reverse(folge.begin(), folge.end());
    const std::vector<int> feld = antretendePaare(r);
    std::erase_if(folge, [&](int nr) { return std::find(feld.begin(), feld.end(), nr) == feld.end(); });
    for (int nr : feld) // wer dort nicht getanzt hat, zuletzt
        if (std::find(folge.begin(), folge.end(), nr) == folge.end())
            folge.push_back(nr);
    stelleSiegerAnsEnde(t, ri, folge);
    return folge;
}

std::vector<int> startfolge(const Turnier &t, const Runde &r)
{
    std::vector<int> l;
    if (!hatAuslosung(r) || !auslosungPasst(t, r) || r.auslosung.gruppen.empty())
        return l;
    for (const auto &g : r.auslosung.gruppen.front())
        l.insert(l.end(), g.begin(), g.end());
    return l;
}

namespace {

std::vector<int> geloste(std::vector<int> reihe, std::uint64_t startwert)
{
    // Eigene Zufallsfolge: die Startfolge desselben Startwerts soll nicht
    // dieselbe Vertauschung liefern.
    Zufall z(startwert ^ 0x9E3779B97F4A7C15ULL);
    for (std::size_t i = reihe.size(); i > 1; --i)
        std::swap(reihe[i - 1], reihe[z.unter(i)]);
    return reihe;
}

} // namespace

void verteileWrGruppen(std::vector<Wrgruppe> &gruppen, const std::vector<int> &wr, std::uint64_t startwert)
{
    if (gruppen.empty())
        return;
    const std::vector<int> reihe = geloste(wr, startwert);
    for (Wrgruppe &g : gruppen)
        g.wertungsrichterIds.clear();
    for (std::size_t i = 0; i < reihe.size(); ++i)
        gruppen[i % gruppen.size()].wertungsrichterIds.push_back(reihe[i]);
    // Innerhalb der Gruppe in der Reihenfolge des Wertungsgerichts (Spalten).
    for (Wrgruppe &g : gruppen)
        std::sort(g.wertungsrichterIds.begin(), g.wertungsrichterIds.end(), [&](int a, int b) {
            return std::find(wr.begin(), wr.end(), a) < std::find(wr.begin(), wr.end(), b);
        });
}

void loseWrGruppen(Turnier &t, int ri, std::uint64_t startwert)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return;
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const bool ajs = istAjsRunde(r) && r.ajs.gruppen.size() > 1;
    if (r.wrGruppen.empty() && !ajs)
        return;
    const std::vector<int> &wr = effektiveWertungsrichter(t, r);
    if (ajs) {
        const std::vector<int> reihe = geloste(wr, startwert);
        r.ajs.gruppen = schlageAjsGruppenVor(reihe, static_cast<int>(r.ajs.gruppen.size()));
        for (std::vector<int> &g : r.ajs.gruppen)
            std::sort(g.begin(), g.end(), [&](int a, int b) {
                return std::find(wr.begin(), wr.end(), a) < std::find(wr.begin(), wr.end(), b);
            });
        return;
    }
    verteileWrGruppen(r.wrGruppen, wr, startwert);
    vergissGruppenluecken(t, ri);
}

std::string wrGruppenHindernis(const Turnier &t, const Runde &r)
{
    if (r.wrGruppen.empty())
        return {};
    std::map<int, int> zahl;
    bool leer = true;
    for (const Wrgruppe &g : r.wrGruppen)
        for (int id : g.wertungsrichterIds) {
            ++zahl[id];
            leer = false;
        }
    if (leer)
        return satz("Die WR-Gruppen sind noch nicht gelost.");
    const auto &wr = effektiveWertungsrichter(t, r);
    for (int id : wr)
        if (zahl[id] != 1)
            return satz("Die WR-Gruppen passen nicht zum Wertungsgericht: bitte neu losen.");
    if (zahl.size() != wr.size())
        return satz("Die WR-Gruppen passen nicht zum Wertungsgericht: bitte neu losen.");
    for (const Wrgruppe &g : r.wrGruppen)
        if (g.wertungsrichterIds.size() != r.wrGruppen.front().wertungsrichterIds.size())
            return wr.size() % r.wrGruppen.size() == 0
                       ? satz("Die WR-Gruppen sind nicht gleich groß: bitte neu losen.")
                       : satz("Die WR-Gruppen sind nicht gleich groß; es braucht eine gerade Zahl von Wertungsrichtern. Auswege unter „Sonderfall …“: einen "
                              "Ersatz einsetzen, den Ausfall zurücknehmen oder einen weiteren Wertungsrichter herausnehmen. Danach die Gruppen neu losen.");
    return {};
}

// Index der Runde im Turnier, auch zu einer Kopie mit weniger Startern (ohneStarter in kern/auswertung); -1 = keine davon,
// etwa eine Stichrunde.
static int rundenindex(const Turnier &t, const Runde &r)
{
    for (std::size_t i = 0; i < t.runden.size(); ++i)
        if (&t.runden[i] == &r)
            return static_cast<int>(i);
    for (std::size_t i = 0; i < t.runden.size(); ++i) {
        const Runde &x = t.runden[i];
        if (x.art == r.art && x.einzelvortrag == r.einzelvortrag && x.phase == r.phase && x.bezeichnung == r.bezeichnung && x.wrGruppen == r.wrGruppen
            && x.wertungsrichterIds == r.wertungsrichterIds
            && std::all_of(r.startnummern.begin(), r.startnummern.end(),
                           [&x](int n) { return std::find(x.startnummern.begin(), x.startnummern.end(), n) != x.startnummern.end(); }))
            return static_cast<int>(i);
    }
    return -1;
}

// Ist in der Runde jemand aus der Gruppe ausgefallen, für den dort niemand eingerückt ist? Die Größe allein zeigt es nicht:
// Fehlt zugleich ein oberer Wertungsrichter, sind die Gruppen wieder gleich groß.
static bool gruppeHatLuecke(const Turnier &t, const Runde &r, int gruppe)
{
    const int ri = rundenindex(t, r);
    if (ri < 0)
        return false;
    const auto &l = t.ablauf.gerichtswechsel;
    const auto &ids = r.wrGruppen[static_cast<std::size_t>(gruppe)].wertungsrichterIds;
    const auto drin = [&ids](int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    return std::any_of(l.begin(), l.end(), [&](const Gerichtswechsel &w) {
        const auto &g = w.gestrichen;
        return g.runde == ri && std::find(g.wrGruppen.begin(), g.wrGruppen.end(), gruppe) != g.wrGruppen.end() && !drin(w.altId)
               && std::none_of(l.begin(), l.end(), [&](const Gerichtswechsel &e) { return e.altId == w.altId && e.neuId != 0 && drin(e.neuId); });
    });
}

void vergissGruppenluecken(Turnier &t, int ri)
{
    for (Gerichtswechsel &w : t.ablauf.gerichtswechsel)
        if (w.gestrichen.runde == ri)
            w.gestrichen.wrGruppen.clear();
}

std::string gleichstandGruppeHindernis(const Turnier &t, const Runde &r)
{
    const auto g = std::find_if(r.wrGruppen.begin(), r.wrGruppen.end(), [&](const Wrgruppe &x) { return x.name == r.gleichstandGruppe; });
    if (g == r.wrGruppen.end() || g->wertungsrichterIds.empty())
        return satz("Gleichstand: Die WR-Gruppe „%1“ ist nicht gelost; die Regel über ihre Wertungen lässt sich "
                    "nicht anwenden, der Platz bleibt geteilt.",
                    r.gleichstandGruppe);
    const auto &wr = effektiveWertungsrichter(t, r);
    std::size_t zugeteilt = 0, groesste = 0;
    for (const Wrgruppe &x : r.wrGruppen) {
        zugeteilt += x.wertungsrichterIds.size();
        groesste = std::max(groesste, x.wertungsrichterIds.size());
    }
    if (zugeteilt != wr.size() || !std::all_of(wr.begin(), wr.end(), [&](int id) { return wrGruppe(r, id) != nullptr; }))
        return satz("Gleichstand: Die WR-Gruppen passen nicht zum Wertungsgericht; die Regel über die Wertungen der Gruppe „%1“ lässt sich "
                    "nicht anwenden, der Platz bleibt geteilt.",
                    r.gleichstandGruppe);
    if (g->wertungsrichterIds.size() < groesste || gruppeHatLuecke(t, r, static_cast<int>(g - r.wrGruppen.begin())))
        return satz("Gleichstand: In der WR-Gruppe „%1“ ist ein Wertungsrichter ausgefallen. Dafür gibt es keine Regel, der Platz bleibt geteilt.",
                    r.gleichstandGruppe);
    return {};
}

const Wrgruppe *wrGruppe(const Runde &r, int id)
{
    for (const Wrgruppe &g : r.wrGruppen)
        if (std::find(g.wertungsrichterIds.begin(), g.wertungsrichterIds.end(), id) != g.wertungsrichterIds.end())
            return &g;
    return nullptr;
}

std::string gebieteText(const Wrgruppe &g)
{
    std::string s;
    for (const auto &x : g.gebiete)
        s += (s.empty() ? "" : "/") + x;
    return s;
}

// --- Gleichstand ---------------------------------------------------------------

namespace {

// Majorität nur der Wertungsrichter der Gruppe über alle Starter. Die Reihenfolge der
// Gleichstehenden darin ist dieselbe wie unter ihnen allein: Regeln 5–8
// vergleichen je Starter Zahl und Summe der eigenen Wertungen.
std::vector<double> rangDerGruppe(const Endrundenauswertung &e, const Turnier &t, const Runde &r)
{
    const auto &wr = effektiveWertungsrichter(t, r);
    std::vector<std::size_t> spalten;
    for (std::size_t w = 0; w < wr.size(); ++w)
        if (const Wrgruppe *g = wrGruppe(r, wr[w]); g && g->name == r.gleichstandGruppe)
            spalten.push_back(w);
    TanzWertungen teil;
    for (const auto &zeile : e.wertungen.front()) {
        teil.emplace_back();
        for (std::size_t w : spalten)
            teil.back().push_back(w < zeile.size() ? zeile[w] : 0);
    }
    return werteTanz(teil);
}

// Verteilt die Plätze ab `platz` (Mittelwert der Gleichstehenden) neu; liefert den Hinweis dazu.
std::string verteileGleichstand(Endrundenauswertung &e, const Runde &r, double platz, std::vector<std::size_t> &gruppe, const std::vector<double> &rang)
{
    std::stable_sort(gruppe.begin(), gruppe.end(), [&](std::size_t a, std::size_t b) { return rang[a] < rang[b]; });
    const int k = static_cast<int>(gruppe.size());
    const int erster = static_cast<int>(platz - (k - 1) / 2.0 + 0.5);
    std::string text;
    bool getrennt = false;
    for (int i = 0; i < k;) {
        int j = i;
        while (j < k && rang[gruppe[static_cast<std::size_t>(j)]] == rang[gruppe[static_cast<std::size_t>(i)]])
            ++j;
        getrennt = getrennt || i > 0;
        for (int x = i; x < j; ++x) {
            const std::size_t s = gruppe[static_cast<std::size_t>(x)];
            Endplatz &p = e.ergebnis.plaetze[s];
            p.platz = erster + (i + j - 1) / 2.0;
            p.summe = p.platz;
            p.geteilt = j - i > 1;
            e.ergebnis.tanzplaetze.front()[s] = p.platz;
            text += (text.empty() ? "Nr. " : x > i ? " und Nr. " : " vor Nr. ") + std::to_string(r.startnummern[s]);
        }
        i = j;
    }
    return getrennt ? satz("Gleichstand auf Platz %1: entschieden durch die Wertungen der Gruppe „%2“, %3.", erster,
                           r.gleichstandGruppe, text)
                    : satz("Gleichstand auf Platz %1: auch nach den Wertungen der Gruppe „%2“ gleich, der Platz bleibt geteilt.",
                           erster, r.gleichstandGruppe);
}

} // namespace

void loeseGleichstandMitGruppe(Endrundenauswertung &e, const Turnier &t, const Runde &r)
{
    if (!e.auswertbar || r.gleichstandGruppe.empty() || e.wertungen.size() != 1 || e.ergebnis.tanzplaetze.size() != 1)
        return;
    std::map<double, std::vector<std::size_t>> gleich;
    for (std::size_t i = 0; i < e.ergebnis.plaetze.size(); ++i)
        if (e.ergebnis.plaetze[i].geteilt)
            gleich[e.ergebnis.plaetze[i].platz].push_back(i);
    if (gleich.empty())
        return;
    if (std::string h = gleichstandGruppeHindernis(t, r); !h.empty()) {
        e.hinweise.push_back(std::move(h));
        return;
    }
    const std::vector<double> rang = rangDerGruppe(e, t, r);
    for (auto &[platz, gruppe] : gleich)
        e.hinweise.push_back(verteileGleichstand(e, r, platz, gruppe, rang));
}

// --- Platzziffern ----------------------------------------------------------------

std::string platzzifferText(int zehntel)
{
    std::string s = std::to_string(zehntel / 10);
    if (zehntel % 10)
        s += "," + std::to_string(zehntel % 10);
    return s;
}

namespace {

// Platzziffern (G I 20) aus dem Gesamtergebnis.
class Platzziffernrechnung
{
public:
    Platzziffernrechnung(const Turnier &t, const Regelwerk &regeln, const Platzziffern &regel, const std::vector<int> &nur)
        : m_t(t), m_regel(regel), m_nur(nur), m_g(gesamtergebnisImTurnier(t, regeln))
    {
        // Kombiniertes Turnier (I 12.1): nur die Starter eines der Turniere, neu durchgezählt.
        if (nur.empty())
            return;
        const std::vector<Teilzeile> teil = teilzeilen(m_g, nur, false);
        std::erase_if(m_g.zeilen, [&](const Ergebniszeile &z) { return !dabei(z.startnummer); });
        for (std::size_t i = 0; i < m_g.zeilen.size() && i < teil.size(); ++i)
            m_g.zeilen[i].platz = teil[i].turnier;
    }

    std::vector<Platzziffer> ziffern() const
    {
        std::vector<Platzziffer> l;
        std::vector<int> nichtAngetreten;
        for (const Ergebniszeile &z : m_g.zeilen) {
            if (z.status != Ergebnisstatus::Disqualifiziert && fehlte(z))
                nichtAngetreten.push_back(z.startnummer);
            else if (const std::optional<Platzziffer> p = ziffer(z))
                l.push_back(*p);
        }
        for (const Meldung &m : m_t.meldungen)
            if (dabei(m.startnummer) && m.status != Meldestatus::Abgemeldet && (!startet(m) || nieGestartet(m_t, m.startnummer)))
                nichtAngetreten.push_back(m.startnummer);
        int schlechteste = 0;
        for (const Platzziffer &p : l)
            schlechteste = std::max(schlechteste, p.zehntel);
        for (int nr : nichtAngetreten) // G I 20.3
            l.push_back({nr, schlechteste + 10 * m_regel.nichtAngetretenZuschlag,
                         satz("nicht angetreten: schlechteste Platzziffer + %1", m_regel.nichtAngetretenZuschlag), Platzzifferart::NichtAngetreten});
        return l;
    }

private:
    // Wer abbricht, bekommt den letzten Platz seiner Runde (G I 20.4, I 22.4); wer dort
    // sonst gleich oder schlechter stand, rückt auf. Nicht Angetretene stehen dahinter.
    enum Rang { Getanzt, Abgebrochen, Gefehlt };

    bool dabei(int nr) const { return m_nur.empty() || std::find(m_nur.begin(), m_nur.end(), nr) != m_nur.end(); }

    bool ausfall(int nr, Ausfallart art) const
    {
        for (const Runde &r : m_t.runden)
            for (const Rundenausfall &a : r.ausfaelle)
                if (a.startnummer == nr && a.art == art)
                    return true;
        return false;
    }

    bool fehlte(const Ergebniszeile &z) const { return z.letzteRunde == 0 && ausfall(z.startnummer, Ausfallart::NichtAngetreten); }

    Rang rangVon(const Ergebniszeile &z) const
    {
        if (fehlte(z))
            return Gefehlt;
        return ausfall(z.startnummer, Ausfallart::Aufgabe) || ausfall(z.startnummer, Ausfallart::Verletzung) ? Abgebrochen : Getanzt;
    }

    Platzbereich platzMitAbbruch(const Ergebniszeile &z) const
    {
        const Rang rang = rangVon(z);
        int von = z.platz.von, bis = z.platz.bis, letzterDerRunde = 0, hinten = 0, gleiche = 0;
        for (const Ergebniszeile &x : m_g.zeilen) {
            if (x.status != Ergebnisstatus::Platziert || x.platz.von <= 0 || x.letzteRunde != z.letzteRunde)
                continue;
            letzterDerRunde = std::max(letzterDerRunde, x.platz.bis);
            const Rang r = rangVon(x);
            hinten += r > rang;
            gleiche += r == rang;
            if (r > rang) {
                von -= x.platz.von < z.platz.von;
                bis -= x.platz.von <= z.platz.von;
            }
        }
        return rang == Getanzt ? Platzbereich{von, bis} : Platzbereich{letzterDerRunde - hinten - gleiche + 1, letzterDerRunde - hinten};
    }

    std::optional<Platzziffer> ziffer(const Ergebniszeile &z) const
    {
        Platzziffer p;
        p.startnummer = z.startnummer;
        if (z.status == Ergebnisstatus::Disqualifiziert) {
            p.zehntel = 10 * static_cast<int>(m_g.zeilen.size()); // G I 20.5
            p.grund = satz("disqualifiziert: letzter Platz des Turniers");
            p.art = Platzzifferart::Disqualifiziert;
            return p;
        }
        if (z.platz.von <= 0)
            return std::nullopt;
        const Platzbereich platz = platzMitAbbruch(z);
        p.zehntel = 5 * (platz.von + platz.bis); // Mittelwert geteilter Plätze, G I 20.2
        if (rangVon(z) == Abgebrochen) {
            p.grund = satz("Vortrag abgebrochen: letzter Platz der Runde");
            p.art = Platzzifferart::Abbruch;
        }
        return p;
    }

    const Turnier &m_t;
    const Platzziffern &m_regel;
    const std::vector<int> &m_nur;
    Gesamtergebnis m_g;
};

} // namespace

std::vector<Platzziffer> platzziffern(const Turnier &t, const Regelwerk &regeln, const std::vector<int> &nur)
{
    if (regeln.ablaeufe.implizit || regeln.ablaeufe.ablaeufe.empty())
        return {};
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (b.implizit || !b.ablauf || !b.ablauf->platzziffern.vorhanden || !platzierungAusgewertet(t))
        return {};
    const Platzziffern &regel = b.ablauf->platzziffern;
    if (!regel.turnierformen.empty() && std::find(regel.turnierformen.begin(), regel.turnierformen.end(), t.turnierform) == regel.turnierformen.end())
        return {};
    return Platzziffernrechnung(t, regeln, regel, nur).ziffern();
}

} // namespace tz
