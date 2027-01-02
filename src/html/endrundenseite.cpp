#include "html/seiten.h"

#include "html/seitenlogik.h"
#include "kern/ablauf.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz::htmlseiten {

Endrundenseite::Endrundenseite(const Seitenbau &bau, const Turnier &t, const Lage &l, int ri)
    : Seitenbau(bau), t_(t), l_(l), ri_(ri), r_(t.runden[static_cast<std::size_t>(ri)]), e_(werteEndrundeImTurnier(t, r_))
{
    const auto &w = e_.wertungen; // effektiv: Ausfälle und Lift eingetragen
    wr_ = !r_.startnummern.empty() && !w.empty() && !w[0].empty() ? static_cast<int>(w[0][0].size()) : 0;
    kennung_ = wrKennungen(t, r_, wr_, &namen_);
    // Disqualifizierte hinter den platzierten Paaren (C 19.1), Plätze unverändert.
    nachPlatz_ = endrundenAnzeigefolge(t, r_, e_.ergebnis.plaetze);
    std::vector<double> endplaetze;
    for (std::size_t i : nachPlatz_)
        endplaetze.push_back(e_.ergebnis.plaetze[i].platz);
    bereiche_.resize(r_.startnummern.size());
    const auto plaetze = plaetzeAusEndrunde(endplaetze);
    for (std::size_t k = 0; k < plaetze.size(); ++k)
        bereiche_[nachPlatz_[k]] = plaetze[k];
}

QString Endrundenseite::html() const
{
    const QString titel = endrundenTitel(t_, ri_);
    const QString seitentitel = turnierName(t_) + QStringLiteral(" – ") + titel;
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t_)), h(titel));
    s += unterzeile(t_) + unterseitenNav(t_, l_, endrundeDatei(t_, ri_));
    if (feldZurueckgehalten(t_, ri_, regelnDesTurniers(v_, t_))) // OP-1
        return seite(seitentitel, brot(&t_, titel), s + hinweis(T("Das Ergebnis wird geprüft.", "The result is being checked.")), endrundeDatei(t_, ri_));
    const auto &taenze = effektiveTaenze(t_, r_);
    const std::vector<int> paare = nachNummer();
    for (std::size_t ti = 0; ti < e_.wertungen.size() && ti < taenze.size(); ++ti)
        s += tanztabelle(ti, paare);
    s += gesamttabelle() + tanzLegende(taenze) + gleicheSummen() + stichrundenHinweise(t_, ri_)
         + wertungsrichterzeile(kennung_, namen_, QStringLiteral(" ")) + erklaerungen();
    if (!r_.ausfaelle.empty() || !r_.lifts.empty())
        s += hinweis(T("Ausfall oder Lift: Ab dem betroffenen Tanz gilt von jedem Wertungsrichter die schlechteste Wertung.",
                       "Drop-out or lift: the couple receives the lowest mark from every adjudicator from the affected dance on."));
    return seite(seitentitel, brot(&t_, titel), s, endrundeDatei(t_, ri_));
}

// Paare nach Startnummer, ohne die, die nie auf der Fläche standen.
std::vector<int> Endrundenseite::nachNummer() const
{
    std::vector<int> paare;
    for (std::size_t i = 0; i < r_.startnummern.size(); ++i)
        if (!nieGestartet(t_, r_.startnummern[i]))
            paare.push_back(static_cast<int>(i));
    std::sort(paare.begin(), paare.end(), [&](int a, int b) { return r_.startnummern[static_cast<std::size_t>(a)] < r_.startnummern[static_cast<std::size_t>(b)]; });
    return paare;
}

// Wertungen eines Tanzes und der Rechenweg, gezeigt genau bis zur
// entscheidenden Spalte (Regeln 5 bis 8).
QString Endrundenseite::tanztabelle(std::size_t tanz, const std::vector<int> &paare) const
{
    const auto &wt = e_.wertungen[tanz];
    const Skatingweg weg = skatingweg(wt, paare, wr_);
    const std::size_t feld = paare.size();
    // Der Platz gleich hinter den Wertungen, der Rechenweg danach.
    QString kopf = QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 nr")) + wertungsrichterspalten(kennung_, namen_)
                   + th(T("Platz", "Place"), QStringLiteral("zahl platz"));
    for (std::size_t c = 1; c <= feld; ++c)
        kopf += th(c == 1 ? QStringLiteral("1") : QStringLiteral("1–%1").arg(c), QStringLiteral("mitte skat"));
    QString rumpf;
    for (int paar : paare) {
        const auto i = static_cast<std::size_t>(paar);
        const int nr = r_.startnummern[i];
        rumpf += QStringLiteral("<tr id=\"t%1-d%2-%3\">").arg(t_.id).arg(tanz + 1).arg(nr) + nummerMitName(t_, nr);
        for (int x = 0; x < wr_; ++x)
            rumpf += td(QString::number(wt[i][static_cast<std::size_t>(x)]), QStringLiteral("mitte"));
        rumpf += td(h(zahl(e_.ergebnis.tanzplaetze[tanz][i])), QStringLiteral("zahl platz"));
        for (std::size_t c = 0; c < feld; ++c) {
            if (static_cast<int>(c) >= weg.bis[i]) {
                rumpf += td(QStringLiteral("·"), QStringLiteral("mitte skat fertig"));
                continue;
            }
            const int a = weg.anzahl[i][c];
            rumpf += td(weg.mitSumme[i][c] ? QStringLiteral("%1 (%2)").arg(a).arg(weg.summe[i][c]) : a == 0 ? QStringLiteral("–") : QString::number(a),
                        QStringLiteral("mitte skat"));
        }
        rumpf += QStringLiteral("</tr>\n");
    }
    return tabelle(begriff(effektiveTaenze(t_, r_)[tanz]), kopf + QStringLiteral("</tr>\n"), rumpf, QStringLiteral("eng"));
}

// Gesamt: Summe der Tanzplätze, Platz, entscheidende Regel.
QString Endrundenseite::gesamttabelle() const
{
    const QString kopf = QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 nr")) + th(T("Platz", "Place"), QStringLiteral("zahl platz"))
                         + th(T("Summe", "Total"), QStringLiteral("zahl")) + tanzspalten(effektiveTaenze(t_, r_), QStringLiteral("zahl"))
                         + th(T("Regel", "Rule")) + QStringLiteral("</tr>\n");
    // Platz wie in der Rangliste (Disqualifikation: ohne Platz, Aufrücken nach
    // den Annahmen des Kerns); nur ohne Eintrag dort der Platz der Endrunde.
    const Gesamtergebnis gesamt = gesamtergebnisImTurnier(t_, regelnDesTurniers(v_, t_));
    QString rumpf;
    for (std::size_t i : nachPlatz_) {
        const Endplatz &p = e_.ergebnis.plaetze[i];
        const int nr = r_.startnummern[i];
        const auto it = std::find_if(gesamt.zeilen.begin(), gesamt.zeilen.end(), [&](const Ergebniszeile &z) { return z.startnummer == nr && z.letzteRunde == ri_; });
        const Ergebniszeile *imGesamt = it == gesamt.zeilen.end() ? nullptr : &*it;
        rumpf += QStringLiteral("<tr id=\"t%1-g-%2\">").arg(t_.id).arg(nr) + nummerMitName(t_, nr)
                 + td(h(imGesamt ? platzZelle(*imGesamt) : platz(bereiche_[i])), QStringLiteral("zahl platz")) + td(h(zahl(p.summe)), QStringLiteral("zahl"));
        for (const auto &tp : e_.ergebnis.tanzplaetze)
            rumpf += td(h(zahl(tp[i])), QStringLiteral("zahl"));
        rumpf += td(h(regeltext(p, imGesamt))) + QStringLiteral("</tr>\n");
    }
    return tabelle(T("Gesamt", "Overall"), kopf, rumpf, QStringLiteral("eng"));
}

QString Endrundenseite::regeltext(const Endplatz &p, const Ergebniszeile *imGesamt) const
{
    if (imGesamt && imGesamt->status == Ergebnisstatus::Disqualifiziert)
        return T("disqualifiziert", "disqualified");
    const QString regel = p.regel == 9 ? QString() : QStringLiteral("R%1").arg(p.regel);
    if (!p.geteilt)
        return regel;
    if (imGesamt && imGesamt->platz.von == imGesamt->platz.bis && !t_.stichrunden.empty())
        return regel + (regel.isEmpty() ? QString() : QStringLiteral(", ")) + T("Stichrunde", "dance-off");
    return regel + (regel.isEmpty() ? QString() : QStringLiteral(" ")) + T("geteilt", "shared");
}

// Gleiche Summe: mit den Zahlen von Regel 10 zeigen, wer warum vorn liegt.
QString Endrundenseite::gleicheSummen() const
{
    std::map<double, std::vector<std::size_t>> nachSumme;
    for (std::size_t i : nachPlatz_)
        if (e_.ergebnis.plaetze[i].regel >= 10)
            nachSumme[e_.ergebnis.plaetze[i].summe].push_back(i);
    QString s;
    for (const auto &[summe, gleich] : nachSumme)
        if (gleich.size() >= 2)
            s += gleicheSumme(summe, gleich);
    return s;
}

QString Endrundenseite::gleicheSumme(double summe, const std::vector<std::size_t> &gleich) const
{
    int platz = static_cast<int>(r_.startnummern.size());
    for (std::size_t i : gleich)
        platz = std::min(platz, bereiche_[i].von);
    QStringList teile;
    bool r11 = false;
    for (std::size_t i : gleich) {
        int anzahl = 0;
        double sum = 0;
        for (const auto &tp : e_.ergebnis.tanzplaetze)
            if (tp[i] <= platz) {
                ++anzahl;
                sum += tp[i];
            }
        teile << T("Nr. %1: %2-mal (Summe %3)", "No. %1: %2 times (total %3)").arg(r_.startnummern[i]).arg(anzahl).arg(zahl(sum));
        r11 |= e_.ergebnis.plaetze[i].regel == 11;
    }
    QString x = T("Gleiche Summe %1, Regel 10 zählt die Tanzplätze %2 und besser – %3.",
                  "Equal total %1, rule 10 counts dance places %2 and better – %3.")
                    .arg(zahl(summe), QString::number(platz), teile.join(QStringLiteral(", ")));
    if (r11)
        x += u' ' + T("Wo auch das gleich ist, entscheiden alle Wertungen aller Tänze zusammen (Regel 11).",
                      "Where this is equal too, all marks of all dances together decide (rule 11).");
    return hinweis(h(x));
}

QString Endrundenseite::erklaerungen() const
{
    return erklaerung(
        {istBattle(t_) ? erklaerungBattle() : erklaerungEndrunde(),
         T("Die Spalten 1, 1–2, 1–3 zeigen den Rechenweg: wie viele Wertungsrichter diesen oder einen besseren Platz vergeben "
           "haben. Wer zuerst die Mehrheit (%1) erreicht, bekommt den Platz. In Klammern steht bei gleicher Mehrheit die "
           "Summe dieser Plätze: die kleinere gewinnt. Ist auch sie gleich, entscheidet die nächste Spalte. Ein Strich heißt: kein "
           "Wertungsrichter, ein Punkt: schon entschieden.",
           "The columns 1, 1–2, 1–3 show the calculation: how many adjudicators placed the couple there or better. The first couple "
           "to reach the majority (%1) gets the place. For equal majorities the sum of those places is given in brackets: the lower "
           "one wins. If it is equal too, the next column decides. A dash means no adjudicator, a dot: already decided.")
             .arg(wr_ / 2 + 1),
         T("R10 und R11: Bei gleicher Summe entscheidet zuerst, wer mehr der umstrittenen oder besseren Tanzplätze hat (Skating-Regel "
           "10), danach zählen alle Wertungen zusammen (Regel 11). „Geteilt“: auch Regel 11 trennt die Paare nicht.",
           "R10 and R11: for equal totals the couple with more dance places at or above the contested place wins (skating rule 10), "
           "then all marks count together (rule 11). “Shared”: rule 11 does not separate the couples either.")});
}

} // namespace tz::htmlseiten
