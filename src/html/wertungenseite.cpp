#include "html/seiten.h"

#include "html/seitenlogik.h"
#include "kern/ajs.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz::htmlseiten {

Wertungenseite::Wertungenseite(const Seitenbau &bau, const Turnier &t, const Lage &l)
    : Seitenbau(bau), t_(t), l_(l), battle_(istBattle(t))
{
}

QString Wertungenseite::html()
{
    const QString titel = T("Wertungen je Paar", "Marks per couple");
    QString s = QStringLiteral("<h1>") + h(turnierName(t_)) + QStringLiteral(" – ") + h(titel) + QStringLiteral("</h1>\n");
    s += unterzeile(t_) + unterseitenNav(t_, l_, wertungenDatei(t_)) + geprueftHinweis(l_);
    sammleSichten();
    s += legende();
    const auto vm = vermerke(t_, l_);
    const std::vector<int> imTurnier = nochImTurnier(t_, l_);
    for (const Ergebniszeile &z : rangliste(t_, l_).zeilen)
        s += karte(z, std::find(imTurnier.begin(), imTurnier.end(), z.startnummer) != imTurnier.end(), vermerkVon(vm, z.startnummer));
    s += erklaerung(battle_ ? QStringList{erklaerungBattle()} : QStringList{erklaerungKreuze(), erklaerungEndrunde()});
    return seite(turnierName(t_) + QStringLiteral(" – ") + titel, brot(&t_, titel), s, wertungenDatei(t_), !l_.ergebnisFertig);
}

// --- Was gezeigt wird -----------------------------------------------------------

void Wertungenseite::sammleSichten()
{
    for (int ri = static_cast<int>(t_.runden.size()) - 1; ri >= 0; --ri) {
        Sicht x{.ri = ri, .endrunde = !istAuswahlrunde(t_.runden[static_cast<std::size_t>(ri)])};
        if (!fuelle(x))
            continue;
        const int wr = !x.w.empty() && !x.w[0].empty() ? static_cast<int>(x.w[0][0].size()) : 0;
        x.kennung = wrKennungen(t_, runde(x), wr);
        for (const auto &d : effektiveTaenze(t_, runde(x)))
            if (std::find(taenze_.begin(), taenze_.end(), d) == taenze_.end())
                taenze_.push_back(d);
        sichten_.push_back(std::move(x));
    }
}

bool Wertungenseite::fuelle(Sicht &x) const
{
    const Runde &r = runde(x);
    if (istAjsRunde(r))
        return false;
    if (x.endrunde) {
        if (!endrundentabelleZeigen(t_, l_, r))
            return false;
        x.e = werteEndrundeImTurnier(t_, r);
        x.w = x.e.wertungen;
        return x.e.auswertbar;
    }
    if (!zeigt(l_, o_.phasen.runden) || !rundeEntschieden(t_, l_, x.ri) || !kreuzeLiegenVor(r))
        return false;
    x.summen = kreuzsummenDerRunde(r);
    x.rang = wertungskreuze(t_, r);
    if (r.eingabeart == Eingabeart::Einzelkreuze)
        x.w = effektiveKreuze(r);
    return true;
}

QString Wertungenseite::kurz(int ri) const
{
    return rundenkuerzel(rundenName(t_, ri), ri == 0 && !istPlatzierungsrunde(t_.runden[0]), en_);
}

// Wie viele Kreuze zum Weiterkommen nötig waren (kleinste Summe unter den Weitergekommenen).
int Wertungenseite::noetig(const Sicht &x) const
{
    if (x.endrunde || x.ri + 1 >= static_cast<int>(t_.runden.size()) || runde(x).begegnungen) // K.-o.: je Paarung, keine gemeinsame Grenze
        return -1;
    return kleinsteSumme(runde(x).startnummern, x.rang, feldDerGewaehlten(t_, x.ri));
}

// --- Kopf der Seite -------------------------------------------------------------

QString Wertungenseite::legende() const
{
    QString s = hinweis(battle_ ? T("K.-o.-Runden: Zahl der Stimmen, darunter die Wertungsrichter, von denen sie kommen („alle“ = jeder). "
                                    "Battle um Platz 1 oder 3: Platz, darunter die Wertungsrichter und ihre Plätze.",
                                    "Knock-out rounds: number of votes, below the adjudicators who voted for the couple (“all” = every one). "
                                    "Battle for place 1 or 3: place, below the adjudicators and the places they gave.")
                                : T("Kreuzrunden: Zahl der Kreuze, darunter die Wertungsrichter, von denen sie kommen („alle“ = jeder). "
                                    "Endrunde: Platz im Tanz, darunter die Wertungsrichter und ihre Plätze. Kreuze: viele sind gut. Plätze: eine kleine Summe ist gut.",
                                    "Preliminary rounds: number of marks, below the adjudicators who marked the couple (“all” = every one). Final: place in the dance, below "
                                    "the adjudicators and the places they gave. Marks: more is better. Places: a lower total is better."));
    s += wertungsrichter();
    QStringList kuerzel;
    for (const Sicht &x : sichten_)
        kuerzel.prepend(kurz(x.ri) + QStringLiteral(" = ") + rundenName(t_, x.ri));
    return s + hinweis(h(kuerzel.join(QStringLiteral(", ")))) + tanzLegende(taenze_);
}

// Wer hinter den Kennungen steht: alle Wertungsrichter, auch ersetzte.
QString Wertungenseite::wertungsrichter() const
{
    QStringList wr;
    std::vector<int> ids = t_.wertungsrichterIds;
    for (int id : ehemaligeWertungsrichter(t_))
        ids.push_back(id);
    for (std::size_t i = 0; i < ids.size(); ++i)
        if (const Wertungsrichter *w = findeWertungsrichter(v_, ids[i]))
            wr << (w->kennung.empty() ? q(wrKennung(static_cast<int>(i))) : q(w->kennung)) + QStringLiteral(": ") + q(w->name);
    return wr.isEmpty() ? QString() : hinweis(T("Wertungsrichter:", "Adjudicators:") + u' ' + h(wr.join(QStringLiteral("; "))));
}

// --- Ein Paar ---------------------------------------------------------------------

QString Wertungenseite::stelle(const Ergebniszeile &z, bool noch) const
{
    if (noch && l_.wirdGeprueft)
        return T("Ergebnis wird geprüft", "result being checked");
    if (noch)
        return l_.zustand == Turnierzustand::Abgeschlossen ? QStringLiteral("–") : T("noch im Turnier", "still competing");
    return z.platz.ohnePlatz() ? T("ohne Platz", "without rank") : T("Platz %1", "Rank %1").arg(platz(z.platz));
}

QString Wertungenseite::karte(const Ergebniszeile &z, bool noch, const QString &vermerk) const
{
    QString rumpf;
    for (const Sicht &x : sichten_) {
        const auto &nummern = runde(x).startnummern;
        const auto it = std::find(nummern.begin(), nummern.end(), z.startnummer);
        if (it == nummern.end())
            continue;
        const auto i = static_cast<std::size_t>(it - nummern.begin());
        rumpf += rundenzeile(x, i);
        if (!noch && z.letzteRunde == x.ri)
            rumpf += ausgeschieden(x, i);
    }
    QString s = QStringLiteral("<table class=\"liste karte\" id=\"t%1-w-%2\">\n<caption>").arg(t_.id).arg(z.startnummer);
    s += h(stelle(z, noch)) + QStringLiteral(" · ") + T("Nr. %1", "No. %1").arg(z.startnummer) + QStringLiteral(" · ") + h(paarName(t_, z.startnummer));
    if (const QString v = o_.vereine ? vereinVon(t_, z.startnummer) : QString(); !v.isEmpty())
        s += QStringLiteral(" <span class=\"verein\">") + h(v) + QStringLiteral("</span>");
    if (!vermerk.isEmpty())
        s += QStringLiteral(" <span class=\"vermerk\">(") + h(vermerk) + QStringLiteral(")</span>");
    s += QStringLiteral("</caption>\n");
    if (rumpf.isEmpty())
        rumpf = QStringLiteral("<tr><td colspan=\"%1\">").arg(taenze_.size() + 2) + T("Wertungen liegen nicht vor.", "Marks are not available.")
                + QStringLiteral("</td></tr>\n");
    else
        s += kartenkopf();
    return s + QStringLiteral("<tbody>\n") + rumpf + QStringLiteral("</tbody>\n</table>\n");
}

QString Wertungenseite::kartenkopf() const
{
    return QStringLiteral("<thead>\n<tr>") + th(T("Runde", "Round")) + tanzspalten(taenze_, QStringLiteral("mitte"))
           + th(T("Summe", "Total"), QStringLiteral("zahl")) + QStringLiteral("</tr>\n</thead>\n");
}

QString Wertungenseite::rundenzeile(const Sicht &x, std::size_t i) const
{
    const auto &rt = effektiveTaenze(t_, runde(x));
    QString zeile = QStringLiteral("<tr><th scope=\"row\"><abbr title=\"") + h(rundenName(t_, x.ri)) + QStringLiteral("\">") + h(kurz(x.ri))
                    + QStringLiteral("</abbr></th>");
    for (const auto &tanz : taenze_) {
        const auto d = static_cast<std::size_t>(std::find(rt.begin(), rt.end(), tanz) - rt.begin());
        zeile += td(d < x.w.size() && i < x.w[d].size() ? tanzzelle(x, d, i) : QString(), QStringLiteral("mitte"));
    }
    return zeile + td(summenzelle(x, i), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
}

QString Wertungenseite::tanzzelle(const Sicht &x, std::size_t d, std::size_t i) const
{
    const std::vector<int> &werte = x.w[d][i];
    // Nur mehrstellige Angaben brauchen einen Abstand (spart Breite).
    const bool mehrstellig = std::any_of(x.kennung.begin(), x.kennung.end(), [](const QString &k) { return k.size() > 1; });
    if (x.endrunde) {
        const bool lang = runde(x).startnummern.size() > 9;
        const bool einKennzeichen = std::all_of(x.kennung.begin(), x.kennung.end(), [](const QString &k) { return k.size() == 1; });
        QStringList einzeln;
        for (int wert : werte)
            einzeln << QString::number(wert);
        return QStringLiteral("<strong>") + h(zahl(x.e.ergebnis.tanzplaetze[d][i])) + QStringLiteral("</strong><br>")
               + (!lang && einKennzeichen ? QStringLiteral("<span class=\"einzeln wr\">") + h(x.kennung.join(QString())) + QStringLiteral("</span><br>") : QString())
               + QStringLiteral("<span class=\"einzeln\">") + h(einzeln.join(lang ? QStringLiteral(" ") : QString())) + QStringLiteral("</span>");
    }
    QStringList von;
    for (std::size_t w = 0; w < werte.size(); ++w)
        if (werte[w])
            von << x.kennung.value(static_cast<int>(w));
    const bool alle = von.size() > 1 && von.size() == static_cast<qsizetype>(werte.size());
    return QStringLiteral("<strong>") + QString::number(von.size()) + QStringLiteral("</strong><br><span class=\"einzeln\">")
           + (alle ? T("alle", "all") : h(von.join(mehrstellig ? QStringLiteral(" ") : QString()))) + QStringLiteral("</span>");
}

QString Wertungenseite::summenzelle(const Sicht &x, std::size_t i) const
{
    const Runde &r = runde(x);
    if (x.endrunde)
        return h(endrundenzahl(r, x.e.ergebnis.plaetze[i].summe)) + QStringLiteral("<br><span class=\"einzeln\">") + T("Plätze", "places") + QStringLiteral("</span>");
    return QString::number(i < x.summen.size() ? x.summen[i] : 0) + QStringLiteral("<br><span class=\"einzeln\">")
           + (battle_ ? T("Stimmen", "votes") : T("Kreuze", "marks"))
           + (!r.kreuzeAusRunden.empty() && i < x.rang.size() ? QStringLiteral("<br>") + T("zusammen %1", "total %1").arg(x.rang[i]) : QString())
           + QStringLiteral("</span>");
}

// Leer, wenn es in dieser Runde keine gemeinsame Grenze gab oder das Paar sie erreicht hat.
QString Wertungenseite::ausgeschieden(const Sicht &x, std::size_t i) const
{
    const int summe = i < x.rang.size() ? x.rang[i] : 0;
    const int grenze = noetig(x);
    if (grenze <= summe)
        return {};
    return QStringLiteral("<tr class=\"aus\"><td colspan=\"%1\">").arg(taenze_.size() + 2)
           + h((runde(x).kreuzeAusRunden.empty() ? T("Ausgeschieden %1: %2 Kreuze, zum Weiterkommen waren %3 nötig.", "Eliminated %1: %2 marks, %3 were needed to advance.")
                                                 : T("Ausgeschieden %1: zusammen %2 Kreuze, zum Weiterkommen waren %3 nötig.", "Eliminated %1: %2 marks in total, %3 were needed to advance."))
                   .arg(inRunde(t_, x.ri)).arg(summe).arg(grenze))
           + QStringLiteral("</td></tr>\n");
}

} // namespace tz::htmlseiten
