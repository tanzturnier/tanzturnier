#include "html/seiten.h"

#include "html/seitenlogik.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <numeric>

namespace tz::htmlseiten {

namespace {

bool enthaelt(const std::vector<int> &nummern, int nr)
{
    return std::find(nummern.begin(), nummern.end(), nr) != nummern.end();
}

// Ein Eintrag der Angabenliste; `w` ist fertiges HTML.
QString angabe(const QString &k, const QString &w)
{
    return QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n").arg(k, w);
}

} // namespace

Kreuzrundenseite::Kreuzrundenseite(const Seitenbau &bau, const Turnier &t, const Lage &l, int ri)
    : Seitenbau(bau), t_(t), l_(l), ri_(ri), r_(t.runden[static_cast<std::size_t>(ri)])
{
}

QString Kreuzrundenseite::html()
{
    const QString titel = rundenName(t_, ri_);
    const QString seitentitel = turnierName(t_) + QStringLiteral(" – ") + titel;
    const QString wirdGeprueft = hinweis(T("Das Ergebnis wird geprüft.", "The result is being checked."));
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t_)), h(titel));
    s += unterzeile(t_) + unterseitenNav(t_, l_, rundeDatei(t_, ri_));
    if (feldZurueckgehalten(t_, ri_, regelnDesTurniers(v_, t_)) || (l_.wirdGeprueft && ri_ > l_.laufend)) // OP-1: auch das Feld selbst
        return seite(seitentitel, brot(&t_, titel), s + wirdGeprueft, rundeDatei(t_, ri_), true);

    bereiteVor();
    if (widerspruch_)
        s += wirdGeprueft;
    s += angaben() + kreuzabschnitt() + einzelkreuze();
    return seite(seitentitel, brot(&t_, titel), s, rundeDatei(t_, ri_), offen_);
}

void Kreuzrundenseite::bereiteVor()
{
    // OP-1: Passt das gespeicherte Feld nicht mehr zu den Wertungen, nennt die Seite kein „weiter“.
    widerspruch_ = !folgefeldWarnung(t_, ri_, regelnDesTurniers(v_, t_)).empty();
    weiterBekannt_ = !widerspruch_ && ri_ + 1 < static_cast<int>(t_.runden.size());
    if (weiterBekannt_)
        naechste_ = feldDerGewaehlten(t_, ri_);
    // Folgt eine Hoffnungsrunde, ein Kleines Finale oder eine Platzierungsrunde, tanzen die Übrigen dort noch.
    hoffnung_ = folgtHoffnungsrunde(t_, ri_);
    zweite_ = rundenDerUebrigen(t_, ri_);
    ajs_ = istAjsRunde(r_);
    punkte_ = ajs_ && !ajsMitSkating(r_.ajs.regeln);
    battle_ = r_.begegnungen;
    summen_ = wertungskreuze(t_, r_);
    hinten_.assign(r_.startnummern.size(), false);
    liegenVor_ = kreuzeLiegenVor(r_);
    if (ajs_)
        uebernimmPunkte();
    // Bis die nächste Runde feststeht, keine Kreuze und keine Teilsummen –
    // auch dann nicht, wenn schon alle Zettel eingegeben sind.
    offen_ = !rundeEntschieden(t_, l_, ri_);
    kreuze_ = liegenVor_ && !offen_;
    einzeln_ = effektiveKreuze(r_);
    jeTanz_ = kreuze_ && r_.eingabeart != Eingabeart::Kreuzsumme && !ajs_;
    // Plätze aus der gemeinsamen Rangliste: gleiche Zahlen wie auf der Turnierseite.
    if (weiterBekannt_ && ranglisteVorhanden(t_, l_))
        for (const Ergebniszeile &z : rangliste(t_, l_).zeilen)
            if (z.letzteRunde == ri_)
                plaetze_[z.startnummer] = z.platz;
    platzspalte_ = weiterBekannt_ && !plaetze_.empty();
}

// AJS: Punkte statt Kreuze, keine Einzelwertungen (Annahme AJS-A6/A9).
void Kreuzrundenseite::uebernimmPunkte()
{
    const Rundenergebnis e = werteRunde(t_, r_);
    liegenVor_ = e.auswertbar && e.starter.size() == r_.startnummern.size();
    summen_.assign(r_.startnummern.size(), 0);
    for (std::size_t i = 0; liegenVor_ && i < e.starter.size(); ++i) {
        summen_[i] = e.starter[i].letzter ? 0 : e.starter[i].rangschluessel;
        hinten_[i] = e.starter[i].letzter;
    }
}

bool Kreuzrundenseite::kommtWeiter(int nr) const
{
    return enthaelt(naechste_, nr);
}

int Kreuzrundenseite::gruppeVon(int nr) const
{
    if (kommtWeiter(nr))
        return 0;
    for (std::size_t g = 0; g < zweite_.size(); ++g)
        if (enthaelt(t_.runden[static_cast<std::size_t>(zweite_[g])].startnummern, nr))
            return static_cast<int>(g) + 1;
    return gruppeAus();
}

QString Kreuzrundenseite::rundeImSatz(int folge) const
{
    const QString name = folge >= 0 ? rundenName(t_, folge) : T("nächste Runde", "next round");
    return en_ ? name : QString::fromStdString(rundeMitArtikel(name.toStdString()));
}

QString Kreuzrundenseite::zielname() const
{
    return rundeImSatz(rundeDerGewaehlten(t_, ri_));
}

QString Kreuzrundenseite::angaben() const
{
    QString dl = angabe(T("Paare", "Couples"), QString::number(gestartetePaare(t_, r_)));
    if (r_.zuQualifizieren > 0 && !battle_ && !(ajs_ && ajsBuchstaben(r_.ajs.regeln)))
        dl += angabe(T("Kreuzvorgabe", "Marks required"),
                     (ajs_ && !punkte_ ? T("%1 je Wertungsrichter, Tanz und Kriterium", "%1 per adjudicator, dance and criterion")
                                       : T("%1 je Wertungsrichter und Tanz", "%1 per adjudicator and dance"))
                         .arg(r_.zuQualifizieren));
    dl += angabe(T("Weiter", "Qualified"), weiterBekannt_ ? h(weiterText()) : T("steht noch nicht fest", "not decided yet"));
    return QStringLiteral("<dl class=\"angaben\">\n") + dl + QStringLiteral("</dl>\n");
}

QString Kreuzrundenseite::weiterText() const
{
    QString weiter = T("%1 Paare in %2", "%1 couples to the %2").arg(naechste_.size()).arg(zielname());
    const auto von = std::count_if(naechste_.begin(), naechste_.end(), [&](int nr) { return enthaelt(r_.startnummern, nr); });
    if (von < static_cast<std::ptrdiff_t>(naechste_.size())) // gesetzte Paare, Nachrücker
        weiter += T(", davon %1 aus dieser Runde", ", %1 of them from this round").arg(von);
    if (kreuze_ && !punkte_ && !battle_)
        if (const int grenze = kleinsteSumme(r_.startnummern, summen_, naechste_); grenze >= 0)
            weiter += T(" (ab %1 Kreuzen)", " (from %1 marks)").arg(grenze);
    if (const std::size_t direkt = direktQualifizierte(t_, ri_).size(); direkt > 0)
        weiter += T(", dazu %1 direkt qualifiziert", ", plus %1 qualified directly").arg(direkt);
    if (hoffnung_)
        return weiter + T(", %1 in die Hoffnungsrunde", ", %1 to the redance").arg(t_.runden[static_cast<std::size_t>(ri_) + 1].startnummern.size());
    for (int j : zweite_)
        weiter += T(", %1 in %2", ", %1 to the %2").arg(t_.runden[static_cast<std::size_t>(j)].startnummern.size()).arg(rundeImSatz(j));
    return weiter;
}

// --- Tabelle der Paare ----------------------------------------------------------

std::vector<std::size_t> Kreuzrundenseite::ordnung() const
{
    std::vector<std::size_t> o(r_.startnummern.size());
    std::iota(o.begin(), o.end(), std::size_t{0});
    std::stable_sort(o.begin(), o.end(), [&](std::size_t a, std::size_t b) {
        if (const int x = gruppeVon(r_.startnummern[a]), y = gruppeVon(r_.startnummern[b]); weiterBekannt_ && x != y)
            return x < y;
        if (kreuze_ && summeVon(a) != summeVon(b))
            return summeVon(a) > summeVon(b);
        return r_.startnummern[a] < r_.startnummern[b];
    });
    return o;
}

// Summe und Ausgang vor den Tänzen: auf dem Handy ohne Wischen sichtbar.
QString Kreuzrundenseite::tabellenkopf() const
{
    QString kopf = QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 zahl")) + th(paarKopf(), QStringLiteral("paar"));
    if (kreuze_)
        kopf += th(punkte_ ? T("Punkte", "Points") : kreuzwort(), QStringLiteral("zahl"));
    if (platzspalte_)
        kopf += th(T("Platz", "Rank"), QStringLiteral("ausgang"));
    if (jeTanz_)
        kopf += tanzspalten(effektiveTaenze(t_, r_), QStringLiteral("zahl"));
    return kopf + QStringLiteral("</tr>\n");
}

QString Kreuzrundenseite::gruppentext(int gruppe) const
{
    if (gruppe == 0)
        return T("weiter in %1", "advanced to the %1").arg(zielname());
    if (gruppe == gruppeAus())
        return T("ausgeschieden", "eliminated");
    return hoffnung_ ? T("in der Hoffnungsrunde", "in the redance")
                     : T("weiter in %1", "advanced to the %1").arg(rundeImSatz(zweite_[static_cast<std::size_t>(gruppe) - 1]));
}

QString Kreuzrundenseite::kreuzzelle(std::size_t i) const
{
    if (!ajs_)
        return td(q(wertungskreuzeText(t_, r_, r_.startnummern[i])), QStringLiteral("zahl"));
    return td(hinten_[i] ? QStringLiteral("–") : punkte_ ? h(ajsPunkteText(summeVon(i))) : QString::number(summeVon(i)), QStringLiteral("zahl"));
}

QString Kreuzrundenseite::ausgangzelle(int nr, int gruppe) const
{
    const auto p = plaetze_.find(nr);
    return td(gruppe == 0             ? T("weiter", "advanced")
              : gruppe < gruppeAus()  ? h(rundenName(t_, zweite_[static_cast<std::size_t>(gruppe) - 1]))
              : p == plaetze_.end()   ? QStringLiteral("–")
                                      : h(platzOderStrich(p->second)),
              QStringLiteral("ausgang"));
}

QString Kreuzrundenseite::paarzeile(std::size_t i, const std::map<int, QStringList> &vm) const
{
    const int nr = r_.startnummern[i];
    const int gruppe = gruppeVon(nr);
    const bool weiter = weiterBekannt_ && gruppe == 0;
    QString klasse;
    if (weiterBekannt_ && (gruppe == 0 || gruppe == gruppeAus()))
        klasse = weiter ? QStringLiteral(" class=\"weiter\"") : QStringLiteral(" class=\"aus\"");
    QString z = QStringLiteral("<tr id=\"t%1-r%2-%3\"%4><th scope=\"row\" class=\"f1 zahl\">%3</th>").arg(t_.id).arg(ri_ + 1).arg(nr).arg(klasse);
    z += paarZelle(t_, nr, weiter ? QString() : vermerkVon(vm, nr));
    if (kreuze_)
        z += kreuzzelle(i);
    if (platzspalte_)
        z += ausgangzelle(nr, gruppe);
    for (std::size_t d = 0; jeTanz_ && d < effektiveTaenze(t_, r_).size(); ++d) {
        const std::vector<int> kreuze = d < einzeln_.size() && i < einzeln_[d].size() ? einzeln_[d][i] : std::vector<int>{};
        z += td(QString::number(std::count_if(kreuze.begin(), kreuze.end(), [](int x) { return x != 0; })), QStringLiteral("zahl"));
    }
    return z + QStringLiteral("</tr>\n");
}

QString Kreuzrundenseite::paartabelle() const
{
    const int spalten = 2 + (kreuze_ ? 1 : 0) + (platzspalte_ ? 1 : 0) + (jeTanz_ ? static_cast<int>(effektiveTaenze(t_, r_).size()) : 0);
    const auto vm = vermerke(t_, l_);
    QString rumpf;
    int letzteGruppe = -1;
    for (std::size_t i : ordnung()) {
        if (const int gruppe = gruppeVon(r_.startnummern[i]); weiterBekannt_ && letzteGruppe != gruppe) {
            letzteGruppe = gruppe;
            rumpf += gruppenzeile(gruppentext(gruppe), spalten);
        }
        rumpf += paarzeile(i, vm);
    }
    QString s = tabelle(tabellentitel(), tabellenkopf(), rumpf, QStringLiteral("eng"));
    if (weiterBekannt_ && !liegenVor_ && letzteGruppe == gruppeAus()) // die Ausgeschiedenen stehen zuletzt
        s += hinweis(T("Die ausgeschiedenen Paare teilen sich den Platzbereich der Runde.",
                       "The eliminated couples share the range of places of the round."));
    return s;
}

QString Kreuzrundenseite::tabellentitel() const
{
    return !kreuze_  ? T("Paare der Runde", "Couples of the round")
           : punkte_ ? T("Punkte je Paar", "Points per couple")
           : battle_ ? T("Stimmen je Paar", "Votes per couple")
                     : T("Kreuze je Paar", "Marks per couple");
}

QString Kreuzrundenseite::kreuzabschnitt() const
{
    QString s = QStringLiteral("<section aria-labelledby=\"kreuze\">\n<h2 id=\"kreuze\">%1</h2>\n")
                    .arg(!kreuze_ ? T("Teilnehmer", "Couples") : punkte_ ? T("Punkte", "Points") : kreuzwort());
    if (offen_)
        s += hinweis(T("Die Wertungen stehen hier, sobald die nächste Runde feststeht.",
                       "The marks will be shown here once the next round has been decided."));
    else if (!kreuze_)
        s += hinweis(T("Die Wertungen dieser Runde liegen nicht vor.", "The marks of this round are not available."));
    if (kreuze_ && !ajs_ && !r_.kreuzeAusRunden.empty())
        s += hinweis(T("Für Weiterkommen und Platz zählen die Kreuze aus %1 Runden zusammen. In Klammern stehen die der einzelnen Runden.",
                       "The marks of %1 rounds count together for qualifying and ranking. The marks of each round are given in brackets.")
                         .arg(r_.kreuzeAusRunden.size() + 1));
    return s + paartabelle() + kreuzhinweise() + QStringLiteral("</section>\n");
}

QString Kreuzrundenseite::kreuzhinweise() const
{
    QString s;
    if (jeTanz_)
        s += tanzLegende(effektiveTaenze(t_, r_));
    if (kreuze_ && !ajs_)
        s += erklaerung({battle_ ? erklaerungBattle() : erklaerungKreuze()});
    if (kreuze_ && !ajs_ && r_.eingabeart == Eingabeart::Kreuzsumme)
        s += hinweis(T("Erfasst wurde nur die Kreuzsumme je Paar; Einzelkreuze liegen nicht vor.",
                       "Only the total per couple was recorded; individual marks are not available."));
    if (!r_.ausfaelle.empty())
        s += hinweis(battle_ ? T("Ausgefallene Paare erhalten keine Stimme.", "Couples who dropped out receive no votes.")
                             : T("Ausgefallene Paare erhalten ab dem betroffenen Tanz kein Kreuz.",
                                 "Couples who dropped out receive no marks from the affected dance on."));
    return s;
}

// --- Einzelkreuze je Wertungsrichter ----------------------------------------------

QString Kreuzrundenseite::einzelkreuze() const
{
    if (!jeTanz_ || !einzelwertungen(t_) || einzeln_.empty())
        return {};
    const auto &taenze = effektiveTaenze(t_, r_);
    QStringList namen;
    const QStringList kennung = wrKennungen(t_, r_, einzeln_[0].empty() ? 0 : static_cast<int>(einzeln_[0][0].size()), &namen);
    std::vector<std::size_t> nachNr(r_.startnummern.size());
    std::iota(nachNr.begin(), nachNr.end(), std::size_t{0});
    std::sort(nachNr.begin(), nachNr.end(), [&](std::size_t a, std::size_t b) { return r_.startnummern[a] < r_.startnummern[b]; });
    QString s = QStringLiteral("<section aria-labelledby=\"einzel\">\n<h2 id=\"einzel\">%1</h2>\n")
                    .arg(battle_ ? T("Stimmen je Wertungsrichter", "Votes per adjudicator") : T("Kreuze je Wertungsrichter", "Marks per adjudicator"));
    for (std::size_t d = 0; d < einzeln_.size() && d < taenze.size(); ++d)
        s += tabelle(begriff(taenze[d]), QStringLiteral("<tr>") + th(T("Nr.", "No."), QStringLiteral("f1 nr")) + wertungsrichterspalten(kennung, namen)
                                             + th(T("Summe", "Total"), QStringLiteral("zahl")) + QStringLiteral("</tr>\n"),
                     einzeltabelle(einzeln_[d], nachNr, kennung), QStringLiteral("eng"));
    return s + wertungsrichterzeile(kennung, namen, QStringLiteral(": ")) + QStringLiteral("</section>\n");
}

// Rumpf für einen Tanz, mit den Summen je Wertungsrichter am Ende.
QString Kreuzrundenseite::einzeltabelle(const std::vector<std::vector<int>> &kreuze, const std::vector<std::size_t> &nachNr, const QStringList &kennung) const
{
    QString b;
    std::vector<int> jeWr(static_cast<std::size_t>(kennung.size()), 0);
    for (std::size_t i : nachNr) {
        QString z = QStringLiteral("<tr>") + nummerMitName(t_, r_.startnummern[i]);
        int summe = 0;
        for (std::size_t w = 0; w < jeWr.size(); ++w) {
            const bool x = i < kreuze.size() && w < kreuze[i].size() && kreuze[i][w];
            z += x ? QStringLiteral("<td class=\"mitte\">×</td>") : QStringLiteral("<td class=\"mitte\"></td>");
            summe += x;
            jeWr[w] += x;
        }
        b += z + td(QString::number(summe), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
    }
    b += QStringLiteral("<tr class=\"summe\"><th scope=\"row\" class=\"f1 nr\">") + T("Summe", "Total") + QStringLiteral("</th>");
    for (int anzahl : jeWr)
        b += td(QString::number(anzahl), QStringLiteral("mitte"));
    return b + td(QString::number(std::accumulate(jeWr.begin(), jeWr.end(), 0)), QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
}

} // namespace tz::htmlseiten
