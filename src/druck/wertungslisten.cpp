// Wertungsunterlagen eines Turniers:
// Wertungstabelle gesamt/vorläufig (Wertungsrichter × Startnummern),
// Skating-Tabelle mit Regel 10 und 11, individuelle Wertungen je Paar,
// Ergebnis nach LTV und der englische WDSF-Turnierbericht. Plätze und
// Entscheidungen kommen immer aus dem Kern; hier wird nur gezählt und gesetzt.
#include "druck.h"
#include "intern.h"

#include "daten/wdsfpruefsumme.h"

#include "kern/qsatz.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/beschluss.h"
#include "kern/fundstellen.h"
#include "kern/kombiniert.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace tz {

using namespace druckintern;

namespace {

struct Gericht {
    QStringList kennung, name;
};

Gericht gericht(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    Gericht g;
    for (int id : effektiveWertungsrichter(t, r)) {
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        g.kennung << (w ? q(w->kennung) : QStringLiteral("?"));
        g.name << (w ? q(w->name) : QString());
    }
    return g;
}

QString kennungUndName(const Gericht &g, int k)
{
    return g.name[k].isEmpty() ? g.kennung[k] : g.kennung[k] + QStringLiteral(") ") + g.name[k];
}

const Turnier &turnierVon(const Veranstaltung &v, int ti) { return v.turniere[static_cast<std::size_t>(ti)]; }

// Startnummern aller Runden, aufsteigend, ohne die nie auf der Fläche standen.
std::vector<int> alleNummern(const Turnier &t)
{
    std::vector<int> n;
    for (const Runde &r : t.runden)
        n.insert(n.end(), r.startnummern.begin(), r.startnummern.end());
    std::sort(n.begin(), n.end());
    n.erase(std::unique(n.begin(), n.end()), n.end());
    std::erase_if(n, [&](int nr) { return nieGestartet(t, nr); });
    return n;
}

int stelle(const Runde &r, int nr)
{
    const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), nr);
    return it == r.startnummern.end() ? -1 : static_cast<int>(it - r.startnummern.begin());
}

// Vor der Runde Zurückgezogene stehen bei absoluter Wertung ohne Tanzplätze und Summe da.
QString zahlOderLeer(double x) { return x > 0 ? zahl(x) : QString(); }

} // namespace

QString druckintern::summenText(const Runde &r, int summe)
{
    return istAjsRunde(r) && !ajsMitSkating(r.ajs.regeln) ? dezimal(ajsPunkteText(summe)) : QString::number(summe);
}

std::vector<int> druckintern::rundensummen(const Turnier &t, const Runde &r)
{
    if (!istAjsRunde(r)) // AJS ohne Skating: Punkte in Tausendsteln (OP-4)
        return kreuzsummenDerRunde(r);
    std::vector<int> summen;
    for (const AjsPaarergebnis &p : werteAjsRunde(t, r).paare) // Reihenfolge wie die Startnummern
        summen.push_back(p.gesamt);
    summen.resize(r.startnummern.size(), 0);
    return summen;
}

bool druckintern::rundensummenLiegenVor(const Turnier &t, const Runde &r)
{
    return istAjsRunde(r) ? werteAjsRunde(t, r).auswertbar : kreuzeLiegenVor(r);
}

namespace {

// Eine Tabelle der Matrix: Wertungsrichter × höchstens 15 Startnummern.
class Matrixseite {
public:
    static constexpr int jeSeite = 15;

    Matrixseite(const Veranstaltung &v, const Turnier &t, std::vector<int> nummern, bool mehrereSeiten);
    void setzeRunde(std::size_t ri, bool endrunde);
    void setzeErgebnis(const std::map<int, Ergebniszeile> &ergebnis);

    Abschnitt tabelle;
    bool nurSummen = false; // in einer Runde sind nur Kreuzsummen erfasst
    bool offen = false;     // die Endrunde ist noch nicht auswertbar

private:
    template <typename Wert> void zeile(const QString &titel, Wert wert, bool linie)
    {
        Zeile z;
        z.linieDavor = linie;
        z.zellen << titel;
        for (int nr : nummern_)
            z.zellen << wert(nr);
        tabelle.zeilen << z;
    }
    void setzeEndrunde(const Runde &r, const QString &titel);
    void setzeAuswahlrunde(const Runde &r, const QString &titel, bool ersteRunde);
    void setzeKreuzeJeRichter(const Runde &r, bool ersteRunde);
    static QString platz(const Ergebniszeile &z, bool bis);

    const Veranstaltung &v_;
    const Turnier &t_;
    const std::vector<int> nummern_;
};

Matrixseite::Matrixseite(const Veranstaltung &v, const Turnier &t, std::vector<int> nummern, bool mehrereSeiten)
    : v_(v), t_(t), nummern_(std::move(nummern))
{
    tabelle.spaltenlinien = true;
    tabelle.spalten.append({tx("Namen der Wertungsrichter"), 5});
    for (int nr : nummern_)
        tabelle.spalten.append({QString::number(nr), 1, false, true});
    for (int k = static_cast<int>(nummern_.size()); k < jeSeite && mehrereSeiten; ++k)
        tabelle.spalten.append({QString(), 1, false, true}); // Spalten auf jeder Seite gleich breit
}

void Matrixseite::setzeRunde(std::size_t ri, bool endrunde)
{
    const Runde &r = t_.runden[ri];
    const bool auswahl = istAuswahlrunde(r);
    if (!auswahl && !endrunde)
        return;
    const QString name = rundeText(t_, static_cast<int>(ri), regelnDesTurniers(v_, t_));
    const bool das = rundeMitArtikel(rundenName(t_, static_cast<int>(ri))).rfind("das ", 0) == 0;
    if (ri > 0)
        zeile(das ? tx("Qualifiziert: %1").arg(name) : tx("Qual. für die %1").arg(name),
              [&](int nr) { return stelle(r, nr) >= 0 ? QStringLiteral("X") : QString(); }, true);
    const QString titel = das ? tx("Ergebnis: %1").arg(name) : tx("Ergebnis der %1").arg(name);
    if (auswahl)
        setzeAuswahlrunde(r, titel, ri == 0);
    else
        setzeEndrunde(r, titel);
}

void Matrixseite::setzeEndrunde(const Runde &r, const QString &titel)
{
    const Endrundenauswertung e = werteEndrundeImTurnier(t_, r);
    offen |= !e.auswertbar;
    zeile(titel, [&](int nr) {
        const int i = stelle(r, nr);
        if (i < 0 || !e.auswertbar)
            return QString();
        const double summe = e.ergebnis.plaetze[static_cast<std::size_t>(i)].summe;
        return istAjsPunkterunde(r) ? summenText(r, static_cast<int>(std::lround(summe * 1000))) : zahlOderLeer(summe); // Punkte
    }, true);
}

// Je Wertungsrichter die Kreuze über alle Tänze.
void Matrixseite::setzeKreuzeJeRichter(const Runde &r, bool ersteRunde)
{
    const auto kreuze = effektiveKreuze(r);
    const Gericht g = gericht(v_, t_, r);
    for (int k = 0; k < g.kennung.size(); ++k)
        zeile(kennungUndName(g, k), [&](int nr) {
            const int stelleInRunde = stelle(r, nr);
            if (stelleInRunde < 0)
                return QString();
            const auto i = static_cast<std::size_t>(stelleInRunde), spalte = static_cast<std::size_t>(k);
            return QString::number(std::count_if(kreuze.begin(), kreuze.end(), [&](const auto &tanz) {
                return i < tanz.size() && spalte < tanz[i].size() && tanz[i][spalte];
            }));
        }, k == 0 && !ersteRunde);
}

void Matrixseite::setzeAuswahlrunde(const Runde &r, const QString &titel, bool ersteRunde)
{
    const bool liegtVor = rundensummenLiegenVor(t_, r) || (istAjsRunde(r) && !ajsMitSkating(r.ajs.regeln));
    if (liegtVor && !istAjsRunde(r)) {
        if (r.eingabeart == Eingabeart::Einzelkreuze)
            setzeKreuzeJeRichter(r, ersteRunde);
        else
            nurSummen = true;
    }
    // Wert der Runde an der Stelle des Paares; leer, wenn es nicht dabei war oder nichts vorliegt.
    const auto ausRunde = [&](int nr, const std::vector<int> &werte, auto text) {
        const int i = stelle(r, nr);
        return i >= 0 && liegtVor && i < static_cast<int>(werte.size()) ? text(werte[static_cast<std::size_t>(i)]) : QString();
    };
    const auto summen = rundensummen(t_, r);
    zeile(titel, [&](int nr) { return ausRunde(nr, summen, [&](int x) { return summenText(r, x); }); }, true);
    if (!r.kreuzeAusRunden.empty()) { // Diamond Cup: danach wird ausgewählt und platziert
        const auto rang = wertungskreuze(t_, r);
        zeile(tx("Kreuze aus %1 Runden").arg(r.kreuzeAusRunden.size() + 1),
              [&](int nr) { return ausRunde(nr, rang, [](int x) { return QString::number(x); }); }, false);
    }
}

// „Platz von“ bzw. „Platz bis“.
QString Matrixseite::platz(const Ergebniszeile &z, bool bis)
{
    const Platzbereich &p = z.platz;
    if (bis)
        return p.ohnePlatz() || p.von == p.bis ? QString() : QString::number(p.bis);
    if (z.status == Ergebnisstatus::Disqualifiziert) { // WDSF: Letzter der Runde, sonst ohne Platz
        const QString d = txk("Platzzelle", "D");
        return p.ohnePlatz() ? d : QStringLiteral("%1 %2").arg(p.von).arg(d);
    }
    return p.ohnePlatz() ? QString() : QString::number(p.von);
}

void Matrixseite::setzeErgebnis(const std::map<int, Ergebniszeile> &ergebnis)
{
    const auto angabe = [&](int nr, auto text) {
        const auto it = ergebnis.find(nr);
        return it == ergebnis.end() ? QString() : text(it->second);
    };
    zeile(tx("Platz von"), [&](int nr) { return angabe(nr, [](const Ergebniszeile &z) { return platz(z, false); }); }, true);
    zeile(tx("Platz bis"), [&](int nr) { return angabe(nr, [](const Ergebniszeile &z) { return platz(z, true); }); }, false);
    zeile(tx("Geschlagene Paare"), [&](int nr) {
        return angabe(nr, [](const Ergebniszeile &z) { return z.geschlagen < 0 ? QString() : QString::number(z.geschlagen); });
    }, true);
}

} // namespace

// Wertungsrichter × Startnummern, je 15 Startnummern eine Tabelle auf eigener
// Seite: je Auswahlrunde die Kreuze jedes Wertungsrichters über alle Tänze,
// „Ergebnis der …“ und „Qual. für die …“; mit `endrunde` dazu das Ergebnis der
// Endrunde, der Platzbereich und die geschlagenen Paare.
void druckintern::wertungsmatrix(Dokument &d, const Veranstaltung &v, const Turnier &t, bool endrunde)
{
    const std::vector<int> nummern = alleNummern(t);
    d.angabenLinks = ortAngaben(v, &t);
    d.angabenLinks << QPair<QString, QString>{tx("Paare"), QString::number(nummern.size())};
    d.angabenRechts = turnierAngaben(&t);

    std::map<int, Ergebniszeile> ergebnis;
    if (endrunde)
        for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)).zeilen)
            ergebnis[z.startnummer] = z;

    bool nurSummen = false, offen = false;
    const int n = static_cast<int>(nummern.size());
    for (int von = 0; von < n; von += Matrixseite::jeSeite) {
        Matrixseite s(v, t, {nummern.begin() + von, nummern.begin() + std::min(n, von + Matrixseite::jeSeite)}, n > Matrixseite::jeSeite);
        s.tabelle.neueSeite = von > 0;
        for (std::size_t ri = 0; ri < t.runden.size(); ++ri)
            s.setzeRunde(ri, endrunde);
        if (endrunde)
            s.setzeErgebnis(ergebnis);
        nurSummen |= s.nurSummen;
        offen |= s.offen;
        d.abschnitte << s.tabelle;
    }
    if (d.abschnitte.isEmpty())
        return;
    Abschnitt &letzter = d.abschnitte.last();
    if (nurSummen)
        letzter.hinweise << tx("Erfasst wurden nur Kreuzsummen.");
    if (offen)
        letzter.hinweise << tx("Die Endrunde ist noch nicht auswertbar.");
    setzeUnterschriften(letzter, v, t);
}

Dokument druckintern::vorlaeufigeWertungstabelle(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::VorlaeufigeWertungstabelle);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = turnierVon(v, ti);
    if (std::none_of(t.runden.begin(), t.runden.end(), [](const Runde &r) {
            return istAuswahlrunde(r) && !istAjsRunde(r) && kreuzeLiegenVor(r);
        })) {
        d.fehler = QSATZ("Für keine Vor- oder Zwischenrunde sind Kreuze erfasst.");
        return d;
    }
    wertungsmatrix(d, v, t, false);
    return d;
}

// --- Skating-Tabelle -----------------------------------------------------------

namespace {

// Rechenweg der Endrunde nach Regel 10 und 11 für die Paare mit gleicher Summe.
class Gleichstandsrechnung {
public:
    // `ordnung`: Stellen der Paare, die auf der Fläche standen, in der Reihenfolge der Tabelle.
    Gleichstandsrechnung(const Endrundenauswertung &e, std::size_t paare, const std::vector<std::size_t> &ordnung);

    // Das Paar steht in der Tabelle der Regel.
    bool gilt(std::size_t i, int regel) const
    {
        return gruppe_[i].groesse > 1 && (regel == 10 || plaetze_[i].regel == 11 || plaetze_[i].geteilt);
    }
    int letzteSpalte(std::size_t i, int regel) const;
    QString zelle(std::size_t i, int c, int regel, int letzte) const;

private:
    // Gleichstandsgruppe eines Paares: erster umstrittener Platz und Größe.
    struct Gruppe {
        int ab = 1, groesse = 0;
    };
    std::pair<int, double> zaehle(std::size_t i, int c, int regel) const;
    bool gleicheGruppe(std::size_t i, std::size_t j, int regel) const { return gilt(j, regel) && plaetze_[j].summe == plaetze_[i].summe; }
    bool mehrheitErreicht(std::size_t i, int c) const;

    const Endrundenauswertung &e_;
    const std::vector<Endplatz> &plaetze_;
    std::vector<Gruppe> gruppe_;
    int mehrheit_;
};

Gleichstandsrechnung::Gleichstandsrechnung(const Endrundenauswertung &e, std::size_t paare, const std::vector<std::size_t> &ordnung)
    : e_(e), plaetze_(e.ergebnis.plaetze), gruppe_(paare)
{
    for (std::size_t i = 0; i < paare; ++i)
        for (std::size_t j : ordnung) {
            gruppe_[i].ab += plaetze_[j].summe < plaetze_[i].summe;
            gruppe_[i].groesse += plaetze_[j].summe == plaetze_[i].summe;
        }
    const int wr = paare && !e.wertungen.empty() ? static_cast<int>(e.wertungen[0][0].size()) : 0;
    mehrheit_ = wr * static_cast<int>(e.wertungen.size()) / 2 + 1;
}

// Anzahl und Summe der Plätze bis c: Regel 10 über die Tanzplätze, Regel 11 über alle Einzelwertungen.
std::pair<int, double> Gleichstandsrechnung::zaehle(std::size_t i, int c, int regel) const
{
    std::pair<int, double> x{0, 0};
    const auto nimm = [&](double platz) {
        if (platz <= c) {
            ++x.first;
            x.second += platz;
        }
    };
    if (regel == 10) {
        for (const auto &tanz : e_.ergebnis.tanzplaetze)
            nimm(tanz[i]);
        return x;
    }
    for (const auto &tanz : e_.wertungen)
        for (int p : tanz[i])
            if (p > 0)
                nimm(p);
    return x;
}

// Ein Paar der Gruppe hat bei Platz c die Mehrheit der Einzelwertungen.
bool Gleichstandsrechnung::mehrheitErreicht(std::size_t i, int c) const
{
    for (std::size_t j = 0; j < gruppe_.size(); ++j)
        if (gleicheGruppe(i, j, 11) && zaehle(j, c, 11).first >= mehrheit_)
            return true;
    return false;
}

// Letzter Platz, um den das Paar noch gestritten hat (der letzte Platz einer Gruppe bleibt übrig);
// 0, wenn die Regel für das Paar nicht gebraucht wurde.
int Gleichstandsrechnung::letzteSpalte(std::size_t i, int regel) const
{
    if (!gilt(i, regel))
        return 0;
    int letzte = std::clamp(static_cast<int>(std::floor(plaetze_[i].platz)), gruppe_[i].ab, gruppe_[i].ab + gruppe_[i].groesse - 2);
    if (regel == 11) // weiter bis zum Platz, an dem ein Paar der Gruppe die Mehrheit hat
        while (letzte < static_cast<int>(gruppe_.size()) && !mehrheitErreicht(i, letzte))
            ++letzte;
    return letzte;
}

QString Gleichstandsrechnung::zelle(std::size_t i, int c, int regel, int letzte) const
{
    if (letzte == 0 || c < gruppe_[i].ab || c > letzte)
        return {};
    const auto x = zaehle(i, c, regel);
    bool gleich = false; // Summe nur, wo die Anzahl nicht trennt
    for (std::size_t j = 0; j < gruppe_.size(); ++j)
        gleich |= j != i && x.first > 0 && gleicheGruppe(i, j, regel) && zaehle(j, c, regel).first == x.first;
    return gleich ? QStringLiteral("%1 (%2)").arg(x.first).arg(zahl(x.second)) : QString::number(x.first);
}

// Disqualifiziert nach der Endrunde: Die Rechnung bleibt, der Platz ist der des Endergebnisses.
// Leer, wenn niemand aus der Endrunde disqualifiziert ist.
std::map<int, QString> berichtigtePlaetze(const Turnier &t, const Runde &r, const Regelwerk &regeln)
{
    std::map<int, QString> berichtigt;
    if (const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln);
        std::any_of(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &z) { return z.status == Ergebnisstatus::Disqualifiziert && stelle(r, z.startnummer) >= 0; }))
        for (const Ergebniszeile &z : g.zeilen)
            berichtigt[z.startnummer] = platzZelle(z);
    return berichtigt;
}

// Plätze je Tanz und ihre Summe. `platz`: Platz des Paares an einer Stelle der Runde.
template <typename Platz>
Abschnitt tanzplatztabelle(const Turnier &t, const Runde &r, const Endrundenauswertung &e, const std::vector<std::size_t> &ordnung, Platz platz)
{
    const auto &plaetze = e.ergebnis.plaetze;
    Abschnitt s;
    s.ueberschrift = tx("Platz in Tanz");
    s.spaltenlinien = true;
    s.zusammenhalten = true;
    s.spalten = {{tx("Nr."), 0.8, true}};
    for (const auto &tanz : effektiveTaenze(t, r))
        s.spalten.append({tanzKuerzel(tanz), 1, false, true});
    s.spalten.append({tx("Summe"), 1.2, false, true});
    s.spalten.append({tx("Platz"), 1.2, false, true});
    for (std::size_t i : ordnung) {
        Zeile z;
        z.zellen << QString::number(r.startnummern[i]);
        for (const auto &tanz : e.ergebnis.tanzplaetze)
            z.zellen << zahlOderLeer(tanz[i]);
        // Platz nur, wo die Summe allein entschieden hat; sonst steht er unter Regel 10 oder 11.
        z.zellen << zahlOderLeer(plaetze[i].summe)
                 << (plaetze[i].regel == 9 && !plaetze[i].geteilt ? platz(i) : QString());
        s.zeilen << z;
    }
    return s;
}

// Rechenweg nach Regel 10 oder 11.
template <typename Platz>
Abschnitt regeltabelle(const Runde &r, const Gleichstandsrechnung &rechnung, const std::vector<Endplatz> &plaetze,
                       const std::vector<std::size_t> &ordnung, int regel, Platz platz)
{
    const int n = static_cast<int>(r.startnummern.size());
    Abschnitt a;
    a.ueberschrift = regel == 10 ? tx("Regel 10 (Anzahl der Tanzplätze und deren Summe)")
                                 : tx("Regel 11 (Anzahl der Einzelwertungen und deren Summe)");
    a.spaltenlinien = true;
    a.zusammenhalten = true;
    a.spalten = {{tx("Nr."), 0.8, true}};
    for (int c = 1; c <= n; ++c)
        a.spalten.append({ausrechnungsTitel(c), 1, false, true});
    a.spalten.append({tx("Platz"), 1.2, false, true});
    for (std::size_t i : ordnung) {
        Zeile z;
        z.zellen << QString::number(r.startnummern[i]);
        const int letzte = rechnung.letzteSpalte(i, regel);
        for (int c = 1; c <= n; ++c)
            z.zellen << rechnung.zelle(i, c, regel, letzte);
        const bool hier = letzte > 0 && (regel == 11 || (plaetze[i].regel == 10 && !plaetze[i].geteilt));
        z.zellen << (hier ? platz(i) : QString());
        a.zeilen << z;
    }
    return a;
}

} // namespace

Dokument druckintern::wertungstabelleSkating(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::WertungstabelleSkating);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = turnierVon(v, ti);
    if (const Runde *p = platzierungsrunde(t); p && istAjsPunkterunde(*p)) {
        d.fehler = QSATZ("Die Endrunde wird absolut gewertet (AJS); dafür gibt es die Ergebnisliste AJS und die Einzelwertungen AJS.");
        return d;
    }
    if (const QString offen = endrundeOffen(v, t); !offen.isEmpty()) {
        d.fehler = offen;
        return d;
    }
    const Runde &r = *platzierungsrunde(t);
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    const auto &plaetze = e.ergebnis.plaetze;
    std::vector<std::size_t> ordnung = endrundenAnzeigefolge(t, r, plaetze); // ohne Paare, die nie auf der Fläche standen
    std::sort(ordnung.begin(), ordnung.end(),
              [&](std::size_t a, std::size_t b) { return r.startnummern[a] < r.startnummern[b]; });
    const std::map<int, QString> berichtigt = berichtigtePlaetze(t, r, regelnDesTurniers(v, t));
    const auto platz = [&](std::size_t i) {
        const auto b = berichtigt.find(r.startnummern[i]);
        return b == berichtigt.end() ? zahl(plaetze[i].platz) : b->second;
    };
    d.abschnitte << tanzplatztabelle(t, r, e, ordnung, platz);
    const Gleichstandsrechnung rechnung(e, r.startnummern.size(), ordnung);
    for (int regel : {10, 11})
        if (std::any_of(ordnung.begin(), ordnung.end(), [&](std::size_t i) { return rechnung.gilt(i, regel); }))
            d.abschnitte << regeltabelle(r, rechnung, plaetze, ordnung, regel, platz);
    QStringList &hinweise = d.abschnitte.last().hinweise;
    if (std::any_of(plaetze.begin(), plaetze.end(), [](const Endplatz &p) { return p.geteilt; }))
        hinweise << tx("Geteilter Platz: auch Regel 11 trennt die Paare nicht.");
    if (!berichtigt.empty())
        hinweise << disqualifikationsHinweis(regelnDesTurniers(v, t));
    if (d.abschnitte.size() == 1)
        hinweise << tx("Kein Gleichstand in der Summe; Regel 10 und 11 wurden nicht gebraucht.");
    for (const Stichrunde &sr : t.stichrunden)
        if (aendertPlaetze(sr))
            if (const QString x = stichrundenSatz(t, sr, regelnDesTurniers(v, t)); !x.isEmpty())
                hinweise << x;
    setzeUnterschriften(d.abschnitte.last(), v, t);
    return d;
}

// --- Individuelle Wertungen -------------------------------------------------------

namespace {

bool wertungenErfasst(const Runde &r)
{
    return istAuswahlrunde(r) ? istAjsRunde(r) || kreuzeLiegenVor(r) : !r.wertungen.empty() && !ohneWertungen(r);
}

// Leere Tabelle für ein Wertungsgericht: je Wertungsrichter eine Spalte.
Abschnitt gerichtstabelle(const Gericht &g)
{
    Abschnitt a;
    a.zusammenhalten = true;
    a.spaltenlinien = true;
    a.spalten = {{tx("Runde"), 2.6}, {tx("Tanz"), 0.8}};
    for (const QString &k : g.kennung)
        a.spalten.append({k, 1, false, true});
    a.spalten.append({tx("Summe"), 1, false, true});
    QStringList l;
    for (int k = 0; k < g.kennung.size(); ++k)
        l << (g.name[k].isEmpty() ? g.kennung[k] : g.kennung[k] + QStringLiteral(": ") + g.name[k]);
    a.hinweise << l.join(QStringLiteral(", "));
    return a;
}

// Auswahlrunde: je Wertungsrichter ein Zeichen je Tanz. `i`: Stelle des Paares in der Runde.
void setzeKreuzzeilen(Abschnitt &a, const Turnier &t, const Runde &r, std::size_t i, const QString &name, int richter)
{
    const auto kreuze = effektiveKreuze(r);
    Zeile z;
    z.zellen << name << QString();
    for (std::size_t k = 0; k < static_cast<std::size_t>(richter); ++k) {
        QString x;
        if (r.eingabeart == Eingabeart::Einzelkreuze)
            for (const auto &tanz : kreuze)
                x += i < tanz.size() && k < tanz[i].size() && tanz[i][k] ? QStringLiteral("x") : QStringLiteral("-");
        z.zellen << x;
    }
    const auto summen = rundensummen(t, r);
    z.zellen << (i < summen.size() ? summenText(r, summen[i]) : QString());
    a.zeilen << z;
    if (const auto rang = wertungskreuze(t, r); !r.kreuzeAusRunden.empty() && i < rang.size()) {
        Zeile gesamt;
        gesamt.zellen << tx("Kreuze aus %1 Runden").arg(r.kreuzeAusRunden.size() + 1) << QString();
        for (int k = 0; k < richter; ++k)
            gesamt.zellen << QString();
        gesamt.zellen << QString::number(rang[i]);
        a.zeilen << gesamt;
    }
}

// Platzierungsrunde: je Tanz eine Zeile mit den Plätzen.
void setzePlatzzeilen(Abschnitt &a, const Turnier &t, const Runde &r, std::size_t i, const QString &name, int richter)
{
    const auto &taenze = effektiveTaenze(t, r);
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    for (std::size_t ta = 0; ta < taenze.size() && ta < e.wertungen.size(); ++ta) {
        Zeile z;
        z.zellen << (ta == 0 ? name : QString()) << tanzKuerzel(taenze[ta]);
        const auto &w = e.wertungen[ta][i];
        for (int k = 0; k < richter; ++k) {
            const int p = k < static_cast<int>(w.size()) ? w[static_cast<std::size_t>(k)] : 0;
            z.zellen << (p > 0 ? QString::number(p) : QString());
        }
        z.zellen << (e.auswertbar ? zahlOderLeer(e.ergebnis.tanzplaetze[ta][i]) : QString());
        a.zeilen << z;
    }
}

// Alle Wertungen eines Paares. Je Wertungsgericht eine Tabelle: wechselt es zwischen den Runden, gelten andere Spalten.
QList<Abschnitt> wertungenDesPaares(const Veranstaltung &v, const Turnier &t, int nr, int &meisteWr)
{
    QStringList spaltenKennung;
    QList<Abschnitt> teile;
    for (std::size_t ri = 0; ri < t.runden.size(); ++ri) {
        const Runde &r = t.runden[ri];
        const int i = stelle(r, nr);
        if (i < 0 || !wertungenErfasst(r) || istAjsRunde(r))
            continue;
        const Gericht g = gericht(v, t, r);
        const int richter = static_cast<int>(g.kennung.size());
        meisteWr = std::max(meisteWr, richter);
        if (teile.isEmpty() || spaltenKennung != g.kennung) {
            spaltenKennung = g.kennung;
            teile << gerichtstabelle(g);
        }
        const QString name = rundeText(t, static_cast<int>(ri), regelnDesTurniers(v, t));
        (istAuswahlrunde(r) ? setzeKreuzzeilen : setzePlatzzeilen)(teile.last(), t, r, static_cast<std::size_t>(i), name, richter);
    }
    return teile;
}

// `gestartet`: Paare, die mindestens einmal auf der Fläche standen.
QString platzzeileDesPaares(const Ergebniszeile &z, std::ptrdiff_t gestartet)
{
    if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz())
        return tx("Platz: %1").arg(platzZelle(z).isEmpty() ? QStringLiteral("–") : platzZelle(z));
    return tx("Platz: %1 von %2 Paaren · geschlagene Paare: %3")
        .arg(platzBereich(z.platz.von, z.platz.bis))
        .arg(gestartet)
        .arg(std::max(0, z.geschlagen));
}

} // namespace

Dokument druckintern::individuelleWertungen(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::IndividuelleWertungen);
    if (!d.fehler.isEmpty())
        return d;
    // Gemeinsam getanzte Turniere: jedes mit seinen Paaren und Plätzen, die Wertungen stehen im führenden.
    const Turnier &eigenes = turnierVon(v, ti);
    const Turnierendstand stand = endstandDesTurniers(v, eigenes);
    const Turnier &t = *stand.getanzt;
    if (std::none_of(t.runden.begin(), t.runden.end(), wertungenErfasst)) {
        d.fehler = QSATZ("Für das Turnier sind noch keine Wertungen erfasst.");
        return d;
    }
    d.ohneKopf = true;
    // Ergebnis nur, wenn es feststeht (dieselbe Prüfung wie die Ergebnisliste).
    std::map<int, Ergebniszeile> ergebnis;
    if (endrundeOffen(v, t).isEmpty())
        for (const Ergebniszeile &z : stand.ergebnis.zeilen)
            ergebnis[z.startnummer] = z;
    std::vector<int> nummern = alleNummern(t);
    if (stand.kombiniert)
        std::erase_if(nummern, [&](int nr) {
            const Meldung *m = findeMeldung(t, nr);
            return !m || ursprungDerMeldung(t, *m) != eigenes.id;
        });
    const QString turnierZeile = d.turnier + QStringLiteral(" · ") + datum(t.datum.empty() ? v.datumVon : t.datum)
                                 + (v.turnierstaette.ort.empty() ? QString() : QStringLiteral(" · ") + q(v.turnierstaette.ort));
    const auto gestartet = std::count_if(nummern.begin(), nummern.end(), [&](int n) { return !nieGestartet(t, n); });
    int meisteWr = 0;
    for (int nr : nummern) {
        QList<Abschnitt> teile = wertungenDesPaares(v, t, nr, meisteWr);
        if (teile.isEmpty())
            continue;
        const Starter *s = starterMitNummer(v, t, nr);
        Abschnitt &erster = teile.first();
        erster.ueberschrift = QStringLiteral("%1) %2").arg(nr).arg(s ? paar(*s) : QString());
        erster.kopfzeilen << turnierZeile;
        if (const auto it = ergebnis.find(nr); it != ergebnis.end())
            erster.kopfzeilen << platzzeileDesPaares(it->second, gestartet);
        teile.last().schnittlinie = true;
        d.abschnitte << teile;
    }
    if (d.abschnitte.isEmpty()) {
        d.fehler = QSATZ("Die Runden werden absolut gewertet (AJS); dafür gibt es die Einzelwertungen AJS.");
        return d;
    }
    d.querformat = meisteWr > 9; // breite Wertungsgerichte passen nur quer
    return d;
}

// --- Ergebnis nach LTV ------------------------------------------------------------

namespace {

// Platz unter den Paaren desselben Verbands; `zeilen`: alle Paare des Verbands.
QString platzImVerband(const Ergebniszeile &z, const std::vector<Ergebniszeile> &zeilen)
{
    if (z.status == Ergebnisstatus::Disqualifiziert)
        return txk("Platzzelle", "D");
    if (z.platz.ohnePlatz())
        return QStringLiteral("–");
    int von = 1, gleiche = 0;
    for (const Ergebniszeile &x : zeilen)
        if (x.status != Ergebnisstatus::Disqualifiziert && !x.platz.ohnePlatz()) {
            von += x.platz.von < z.platz.von;
            gleiche += x.platz.von == z.platz.von;
        }
    return platzBereich(von, von + gleiche - 1);
}

} // namespace

Dokument druckintern::ergebnisNachLtv(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::ErgebnisNachLtv);
    if (!d.fehler.isEmpty())
        return d;
    // Gemeinsam getanzte Turniere: jedes mit seinen Paaren und Plätzen.
    const Turnierendstand stand = endstandDesTurniers(v, turnierVon(v, ti));
    const Turnier &t = *stand.getanzt;
    if (const QString offen = endrundeOffen(v, t); !offen.isEmpty()) {
        d.fehler = offen;
        return d;
    }
    // Gruppe: LTV, sonst Nation; Paare ohne beides zuerst wie Gäste.
    std::map<QString, std::vector<Ergebniszeile>> gruppen;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen) {
        const Starter *s = starterMitNummer(v, t, z.startnummer);
        const QString g = !s ? QString() : q(s->verein.ltv.empty() ? s->verein.nation : s->verein.ltv);
        gruppen[g].push_back(z);
    }
    Abschnitt a;
    a.spalten = {{tx("Nr."), 0.7, true}, {tx("Paar"), 5}, {tx("Verein"), 4},
                 {tx("Platz LTV"), 1.2, false, true},
                 {stand.kombiniert ? tx("Platz") : tx("Platz gesamt"), 1.4, false, true}}; // gemeinsam getanzt: Platz im eigenen Turnier
    for (const auto &[name, zeilen] : gruppen) {
        a.zeilen.append({{name.isEmpty() ? tx("Ohne LTV") : name}, false, true});
        for (const Ergebniszeile &z : zeilen) {
            const Starter *s = starterMitNummer(v, t, z.startnummer);
            const QString gesamt = platzZelle(z);
            a.zeilen.append({{QString::number(z.startnummer), s ? paar(*s) : QString(), s ? q(s->verein.name) : QString(),
                              platzImVerband(z, zeilen), gesamt.isEmpty() ? QStringLiteral("–") : gesamt}});
        }
    }
    a.hinweise << tx("Platz LTV: Reihenfolge der Paare desselben Verbands im Gesamtergebnis.");
    d.abschnitte << a;
    return d;
}

// --- WDSF-Turnierbericht ------------------------------------------------------------

namespace {

Abschnitt wdsfWertungsrichter(const Veranstaltung &v, const Turnier &t)
{
    Abschnitt wr;
    wr.ueberschrift = QStringLiteral("Adjudicators");
    wr.spalten = {{QString(), 0.6}, {QStringLiteral("Name"), 4}, {QStringLiteral("Country"), 4}};
    for (int id : t.wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            wr.zeilen.append({{q(w->kennung) + u')', q(w->name), q(w->verein.nation.empty() ? w->verein.name : w->verein.nation)}});
    return wr;
}

Abschnitt wdsfFinale(const Veranstaltung &v, const Turnier &t)
{
    Abschnitt fin;
    fin.ueberschrift = QStringLiteral("Result of the Final");
    fin.spalten = {{QStringLiteral("Pl."), 0.6, true}, {QStringLiteral("Couple"), 4}, {QStringLiteral("Country"), 4}};
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)).zeilen) {
        if (stelle(*platzierungsrunde(t), z.startnummer) < 0)
            continue;
        const Starter *s = starterMitNummer(v, t, z.startnummer);
        fin.zeilen.append({{platzZelle(z).isEmpty() ? QStringLiteral("–") : platzZelle(z), s ? paar(*s) : QString(),
                            !s ? QString() : s->verein.nation.empty() ? vereinUndLtv(t, s) : q(s->verein.nation)}});
    }
    return fin;
}

// Getanzte und gesetzte Paare je Runde.
Abschnitt wdsfStatistik(const Veranstaltung &v, const Turnier &t)
{
    Abschnitt st;
    st.ueberschrift = QStringLiteral("Statistics");
    st.zusammenhalten = true;
    st.spalten = {{QStringLiteral("Round"), 3}};
    Zeile getanzt{{QStringLiteral("No. of couples danced")}}, gesetzt{{QStringLiteral("No. of couples set")}};
    for (std::size_t ri = 0; ri < t.runden.size(); ++ri) {
        st.spalten.append({rundeText(t, static_cast<int>(ri), regelnDesTurniers(v, t)), 1.2, false, true});
        getanzt.zellen << QString::number(gestartetePaare(t, t.runden[ri]));
        // Gesetzte Paare steigen in dieser Runde ein (Sternchen: 1. bzw. 2. Zwischenrunde).
        int neu = 0;
        for (const Meldung &m : t.meldungen)
            neu += ri > 0 && m.gesetztFuerRunde == static_cast<int>(ri) + 1 && stelle(t.runden[ri], m.startnummer) >= 0;
        gesetzt.zellen << (neu ? QString::number(neu) : QStringLiteral("-"));
    }
    st.zeilen << getanzt << gesetzt;
    return st;
}

} // namespace

Dokument druckintern::wdsfTurnierbericht(const Veranstaltung &v, int ti)
{
    // Der Bericht geht an die WDSF und ist deshalb immer englisch.
    const Sprachrahmen sprachrahmen(DruckSprache::Englisch);
    Dokument d = kopf(v, ti, Liste::WdsfTurnierbericht);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = turnierVon(v, ti);
    if (const QString offen = endrundeOffen(v, t); !offen.isEmpty()) {
        d.fehler = offen;
        return d;
    }
    d.titel = QStringLiteral("Competition Report");
    d.angabenZusatz = QStringLiteral("World DanceSport Federation");
    const Funktionaer *chair = t.rollen.chairmanId ? findeFunktionaer(v, t.rollen.chairmanId) : nullptr;
    d.angabenLinks = {{QStringLiteral("Date & Location"),
                       datum(t.datum.empty() ? v.datumVon : t.datum) + QStringLiteral(" - ") + q(v.turnierstaette.ort)},
                      {QStringLiteral("Competition"), d.turnier},
                      {QStringLiteral("Title"), q(v.titel)}};
    d.angabenRechts = {{QStringLiteral("Organizer"), q(v.veranstalter.name)},
                       {QStringLiteral("Executor"), q(v.ausrichter.name)},
                       {QStringLiteral("Chairperson"), chair ? q(chair->name) : QString()}};
    d.abschnitte << wdsfWertungsrichter(v, t) << wdsfFinale(v, t) << wdsfStatistik(v, t);
    d.abschnitte << eingesetzteAbschnitte(v, t);
    return d;
}

// --- Offizielle des Turniers (WDSF-Zertifizierung 3.10) ---------------------------

Dokument druckintern::offizielleDesTurniers(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::OffizielleDesTurniers);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = turnierVon(v, ti);
    Abschnitt a;
    a.spalten = {{tx("Funktion"), 2.4}, {tx("Name"), 3.6}, {tx("Verein / Land"), 3.6}, {tx("Lizenznummer"), 1.8}};
    const auto leitung = [&](const QString &funktion, int id) {
        if (const Funktionaer *f = id ? findeFunktionaer(v, id) : nullptr)
            a.zeilen.append({{funktion, q(f->name), q(f->verein.nation.empty() ? f->verein.name : f->verein.nation), q(f->verbandsId)}});
    };
    leitung(tx("Chairperson"), t.rollen.chairmanId);
    leitung(tx(q(leiterbezeichnung(t))), t.rollen.turnierleiterId);
    for (int id : t.rollen.beisitzerIds)
        leitung(tx("Beisitzer"), id);
    for (int id : t.rollen.protokollIds)
        leitung(tx("Protokoll"), id);
    for (int id : t.rollen.musikIds)
        leitung(tx("Musik/DJ"), id);
    // MT3-3: Gemeinsam getanzt gilt das Gericht des führenden Turniers; Ausgefallene sind gekennzeichnet.
    const Turnier *f = fuehrendesTurnier(v, t);
    const Turnier &getanzt = f ? *f : t;
    const auto &aus = getanzt.ablauf.ajsAusgefallen;
    for (int id : getanzt.wertungsrichterIds)
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            a.zeilen.append({{tx("Wertungsrichter %1").arg(q(w->kennung)),
                              std::find(aus.begin(), aus.end(), id) == aus.end() ? q(w->name) : tx("%1 (ausgefallen)").arg(q(w->name)),
                              q(w->verein.nation.empty() ? w->verein.name : w->verein.nation), q(w->verbandsId)}});
    if (a.zeilen.isEmpty()) {
        d.fehler = QSATZ("Dem Turnier sind weder Turnierleitung noch Wertungsrichter zugeteilt.");
        return d;
    }
    d.abschnitte << a;
    return d;
}

// --- Vereinbarung der Prüfsummen (WDSF-Zertifizierung 3.14) -----------------------

namespace {

// Wer in einer Runde gewertet hat, auch Ersatz und Ausgeschiedene.
std::vector<int> alleWertungsrichter(const Turnier &t)
{
    std::vector<int> wr = t.wertungsrichterIds;
    for (const Runde &r : t.runden)
        for (int id : effektiveWertungsrichter(t, r))
            if (std::find(wr.begin(), wr.end(), id) == wr.end())
                wr.push_back(id);
    return wr;
}

// Prüfsummen eines Wertungsrichters je Runde; `luecke`, wenn eine fehlt.
Abschnitt pruefsummenDesRichters(const Veranstaltung &v, const Turnier &t, int id, bool &luecke)
{
    Abschnitt a;
    a.zusammenhalten = true;
    a.spalten = {{QStringLiteral("Round"), 2.6}, {QStringLiteral("Code"), 0.8, false, true}, {QStringLiteral("Checksum"), 1.6, true}};
    a.hoechstBreiteMm = 110;
    QStringList kurz;
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        const auto &ids = effektiveWertungsrichter(t, t.runden[static_cast<std::size_t>(ri)]);
        if (std::find(ids.begin(), ids.end(), id) == ids.end())
            continue;
        const int s = wdsfPruefsummeDerRunde(t, ri, id);
        luecke = luecke || s < 0;
        const QString code = q(wdsfRundenkuerzel(t, ri)), wert = s < 0 ? QStringLiteral("–") : QString::number(s);
        a.zeilen.append({{rundeText(t, ri, regelnDesTurniers(v, t)), code, wert}});
        kurz << code + QLatin1Char(':') + wert;
    }
    a.hinweise << QStringLiteral("Checksums: %1").arg(kurz.join(QStringLiteral(", ")));
    return a;
}

} // namespace

Dokument druckintern::wdsfPruefsummen(const Veranstaltung &v, int ti)
{
    const Sprachrahmen sprachrahmen(DruckSprache::Englisch); // geht an die WDSF
    Dokument d = kopf(v, ti, Liste::WdsfPruefsummen);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = turnierVon(v, ti);
    if (verbandDesTurniers(t) != Verband::WDSF) { // nur WDSF
        d.fehler = QSATZ("Prüfsummen werden nur bei WDSF-Turnieren vereinbart.");
        return d;
    }
    if (const QString offen = endrundeOffen(v, t); !offen.isEmpty()) {
        d.fehler = offen;
        return d;
    }
    d.titel = QStringLiteral("Scoring Checksum Agreement");
    const auto name = [&](int id) {
        const Funktionaer *f = id ? findeFunktionaer(v, id) : nullptr;
        return f ? q(f->name) : QString();
    };
    QStringList protokoll;
    for (int id : t.rollen.protokollIds)
        if (const QString n = name(id); !n.isEmpty())
            protokoll << n;
    const QString chair = name(t.rollen.chairmanId), scrutineer = protokoll.join(QStringLiteral(", "));
    d.angabenLinks = {{QStringLiteral("Date & Location"), datum(t.datum.empty() ? v.datumVon : t.datum) + QStringLiteral(" - ") + q(v.turnierstaette.ort)},
                      {QStringLiteral("Competition"), d.turnier},
                      {QStringLiteral("Title"), q(v.titel)}};
    d.angabenRechts = {{QStringLiteral("Chairperson"), chair}, {QStringLiteral("Scrutineer"), scrutineer}};
    bool erste = true, luecke = false;
    for (int id : alleWertungsrichter(t)) {
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        if (!w)
            continue;
        Abschnitt a = pruefsummenDesRichters(v, t, id, luecke);
        a.unterschriften << QStringLiteral("Adjudicator %1").arg(q(w->name)) << (scrutineer.isEmpty() ? QStringLiteral("Scrutineer") : QStringLiteral("Scrutineer %1").arg(scrutineer))
                         << (chair.isEmpty() ? QStringLiteral("Chairperson") : QStringLiteral("Chairperson %1").arg(chair));
        for (const char *fuer : {"adjudicator", "scrutineer", "chairperson"}) {
            Abschnitt x = a;
            x.ueberschrift = QStringLiteral("Adjudicator %1: %2 (copy for the %3)").arg(q(w->kennung), q(w->name), QLatin1String(fuer));
            x.neueSeite = !erste && fuer[0] == 'a'; // je Wertungsrichter ein Blatt mit drei Exemplaren
            x.schnittlinie = fuer[0] != 'c';
            d.abschnitte << x;
        }
        erste = false;
    }
    if (luecke)
        d.abschnitte.last().hinweise << QStringLiteral("– = no checksum: marks of this round are incomplete or were entered as totals.");
    return d;
}

} // namespace tz
