#include "html/seiten.h"

#include "kern/ajs.h"
#include "kern/ablauf.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz::htmlseiten {

Turnierseite::Turnierseite(const Seitenbau &bau, const Turnier &t, const Lage &l)
    : Seitenbau(bau), t_(t), l_(l), beendet_(l.zustand == Turnierzustand::Abgeschlossen), zwischenstand_(!l.ergebnisFertig),
      ergebnisZeigen_(zeigt(l, o_.phasen.ergebnis)), mitWertungen_(html_ && wertungenZeigen(t, l))
{
    // Führendes Turnier: Die Rangliste enthält auch die Paare der anderen Startgruppe oder -klasse.
    QStringList partner;
    for (const Turnier &u : v_.turniere)
        if (std::find(t.kombination.mitTurnierIds.begin(), t.kombination.mitTurnierIds.end(), u.id) != t.kombination.mitTurnierIds.end())
            partner << turnierName(u);
    gemeinsamMit_ = partner.join(QStringLiteral(" / "));
}

QString Turnierseite::html() const
{
    const QString name = turnierName(t_);
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(h(name));
    s += kopfangaben(t_, l_);
    if (l_.zustand == Turnierzustand::Ausgefallen) {
        s += hinweis(T("Dieses Turnier fällt aus.", "This competition has been cancelled."));
        return seite(name, brot(nullptr, name), s, htmlTurnierDatei(t_));
    }
    s += unterseitenNav(t_, l_, htmlTurnierDatei(t_)) + geprueftHinweis(l_);
    if (const Turnier *f = fuehrendesTurnier(v_, t_))
        s += mitgefuehrt(*f);
    else
        s += gemeinsamHinweis() + ranglistenteil() + endrunden() + erklaerungen();
    if (zeigt(l_, o_.phasen.deckblatt))
        s += offizielle(t_);
    return seite(name, brot(nullptr, name), s + regelwerkZeile(t_), htmlTurnierDatei(t_), !beendet_);
}

// --- Kombiniertes Turnier -----------------------------------------------------
// TSO F I 6.1/6.2, 7.1.10: Teillisten je Ursprungsturnier aus dem gemeinsamen
// Ergebnis, erst mit dem Endergebnis.

QString Turnierseite::teiltabelle(const Turnier &fuehrend, const Teilergebnis &te) const
{
    const QString kopf = QStringLiteral("<tr>%1%2%3%4</tr>\n")
                             .arg(th(T("Platz", "Rank"), QStringLiteral("f1")), th(T("Gesamt", "Overall"), QStringLiteral("zahl")),
                                  th(T("Nr.", "No."), QStringLiteral("f2 zahl")), th(paarKopf(), QStringLiteral("paar")));
    QString rumpf;
    for (const Teilzeile &z : te.zeilen)
        rumpf += QStringLiteral("<tr id=\"t%1-teil-%2\">%3%4<th scope=\"row\" class=\"f2 zahl\">%2</th>%5</tr>\n")
                     .arg(te.turnierId)
                     .arg(z.startnummer)
                     .arg(td(h(platzOderStrich(z.turnier)), QStringLiteral("f1")),
                          td(h(platzOderStrich(z.gesamt)), QStringLiteral("zahl")),
                          paarZelle(fuehrend, z.startnummer));
    QString teilName;
    for (const Turnier &u : v_.turniere)
        if (u.id == te.turnierId)
            teilName = turnierName(u);
    return tabelle(T("Teilergebnis %1", "Partial result %1").arg(teilName), kopf, rumpf)
           + hinweis(h((te.lautGesamt ? T("Plätze laut Gesamtergebnis (%1).", "Places as in the overall result (%1).")
                                      : T("Plätze nach der Platzierung in der eigenen Startgruppe bzw. Startklasse, neu "
                                          "durchnummeriert; geteilte Plätze bleiben geteilt (%1).",
                                          "Places by ranking within the own age group or class, renumbered; shared "
                                          "places stay shared (%1)."))
                           .arg(q(te.fundstelle))));
}

// `nurTurnier`: 0 = alle.
QString Turnierseite::teiltabellen(const Turnier &fuehrend, int nurTurnier) const
{
    QString x = QStringLiteral("<section aria-labelledby=\"teilergebnis\">\n<h2 id=\"teilergebnis\">%1</h2>\n")
                    .arg(T("Teilergebnisse (kombiniertes Turnier)", "Partial results (combined competition)"));
    for (const Teilergebnis &te : teilergebnisse(v_, fuehrend))
        if (!nurTurnier || te.turnierId == nurTurnier)
            x += teiltabelle(fuehrend, te);
    return x + QStringLiteral("</section>\n");
}

QString Turnierseite::mitgefuehrt(const Turnier &fuehrend) const
{
    QString s = hinweis(h(T("Kombiniertes Turnier: gemeinsam getanzt in „%1“, Plätze getrennt je Ursprungsturnier.",
                            "Combined competition: danced together in “%1”, places determined separately for each original "
                            "competition.")
                              .arg(turnierName(fuehrend))));
    if (lage(fuehrend).seite && (imUmfang(fuehrend) || x_.behalten.count(htmlTurnierDatei(fuehrend))))
        s += QStringLiteral("<p><a href=\"") + htmlTurnierDatei(fuehrend) + QStringLiteral("\">")
             + h(T("Zu „%1“ mit allen Runden", "Go to “%1” with all rounds").arg(turnierName(fuehrend))) + QStringLiteral("</a></p>\n");
    if (ergebnisZeigen_ && l_.ergebnisFertig)
        s += teiltabellen(fuehrend, t_.id);
    return s;
}

QString Turnierseite::gemeinsamHinweis() const
{
    if (gemeinsamMit_.isEmpty())
        return {};
    QString x = h(T("Kombiniertes Turnier: gemeinsam getanzt mit „%1“.", "Combined competition: danced together with “%1”.").arg(gemeinsamMit_));
    if (ergebnisZeigen_ && l_.ergebnisFertig)
        x += u' ' + h(T("Das Gesamtergebnis führt alle Paare; die Plätze dieses Turniers:", "The overall result lists all couples; the places of this competition:"))
             + QStringLiteral(" <a href=\"") + htmlTurnierDatei(t_) + QStringLiteral("#teilergebnis\">") + T("Teilergebnisse", "Partial results") + QStringLiteral("</a>");
    return hinweis(x);
}

// --- Rangliste ----------------------------------------------------------------
// Rangliste über alle Runden. Bei laufendem Turnier stehen die Paare der
// noch nicht entschiedenen Runde ohne Platz („noch im Turnier“); Plätze
// gibt es nur für Paare, die in einer entschiedenen Runde ausgeschieden sind.

QString Turnierseite::ranglistenteil() const
{
    const QString nichtBegonnen = T("Das Turnier hat noch nicht begonnen.", "The competition has not started yet.");
    if (!ergebnisZeigen_) {
        if (l_.phase != 0 || t_.meldungen.empty() || !zeigt(l_, o_.phasen.startliste))
            return {};
        return QStringLiteral("<p class=\"hinweis\">%1 <a href=\"%2\">%3</a></p>\n")
            .arg(nichtBegonnen, startlisteDatei(t_), T("Zur Startliste", "Go to the start list"));
    }
    if (ranglisteVorhanden(t_, l_))
        return ranglistentabelle();
    if (l_.laufend >= 0 && !l_.wirdGeprueft) {
        if (beendet_)
            return hinweis(h(T("%1: Es liegt kein auswertbares Ergebnis vor.", "No valid result is available for the %1.").arg(rundenName(t_, 0))));
        return hinweis(h((l_.beginn.empty() ? T("%1 läuft; ein Zwischenstand liegt noch nicht vor.", "%1 in progress; no standings yet.")
                                            : T("Das Turnier hat noch nicht begonnen. Zuerst: %1.", "The competition has not started yet. First: %1."))
                             .arg(laufendeRunde(t_, l_))));
    }
    return t_.runden.empty() ? hinweis(nichtBegonnen) : QString();
}

QString Turnierseite::gruppentitel(const Ergebniszeile &z, bool noch) const
{
    if (!noch) {
        const bool endrunde = z.letzteRunde >= 0 && istPlatzierungsrunde(t_.runden[static_cast<std::size_t>(z.letzteRunde)]);
        return endrunde ? rundenName(t_, z.letzteRunde) : T("ausgeschieden %1", "eliminated %1").arg(inRunde(t_, z.letzteRunde));
    }
    if (l_.wirdGeprueft)
        return T("Ergebnis wird geprüft", "result being checked");
    return beendet_ ? T("%1 ohne Ergebnis", "%1 without result").arg(rundenName(t_, l_.laufend)) : T("noch im Turnier", "still competing");
}

QString Turnierseite::rangzeile(const Ergebniszeile &z, const QString &platz, bool noch, const QString &vermerk) const
{
    const QString geschlagen = noch || z.geschlagen < 0 ? QStringLiteral("–") : QString::number(z.geschlagen);
    const QString podest = !zwischenstand_ && !z.platz.ohnePlatz() && z.platz.von <= 3
                               ? QStringLiteral(" class=\"platz%1\"").arg(z.platz.von)
                               : QString();
    const QString wertungen = mitWertungen_ ? wertungenDatei(t_) + QStringLiteral("#t%1-w-%2").arg(t_.id).arg(z.startnummer) : QString();
    return QStringLiteral("<tr id=\"t%1-nr-%2\"%3>").arg(t_.id).arg(z.startnummer).arg(podest) + td(h(platz), QStringLiteral("f1"))
           + QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(z.startnummer) + paarZelle(t_, z.startnummer, vermerk, wertungen)
           + td(geschlagen, QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
}

QString Turnierseite::ranglistentitel() const
{
    if (!zwischenstand_)
        return gemeinsamMit_.isEmpty() ? T("Ergebnis", "Result")
                                       : h(T("Gesamtergebnis (gemeinsam mit „%1“)", "Overall result (together with “%1”)").arg(gemeinsamMit_));
    return beendet_ && !l_.wirdGeprueft ? T("Ergebnis (unvollständig)", "Result (incomplete)")
                                        : T("Zwischenstand nach %1", "Standings after %1").arg(h(rundenName(t_, l_.laufend - 1)));
}

QString Turnierseite::ranglistentabelle() const
{
    const auto vm = vermerke(t_, l_);
    const Gesamtergebnis g = zwischenstand_ ? rangliste(t_, l_) : nachKlassen(t_, rangliste(t_, l_)); // Sichtung: nicht nach dem Rechenwert
    const std::vector<int> imTurnier = nochImTurnier(t_, l_);
    const std::map<int, std::string> klassen = sichtungsklassen(t_); // Sichtung: Klasse statt Platz
    // Gegliedert nach der erreichten Runde. Letzte Spalte C 16.2.2 (TSO
    // 2027): Zahl der geschlagenen Teilnehmenden je Paar.
    const QString kopf = QStringLiteral("<tr>") + th(istSichtung(t_) ? T("Klasse", "Class") : T("Platz", "Rank"), QStringLiteral("f1")) + th(T("Nr.", "No."), QStringLiteral("f2 zahl"))
                         + th(paarKopf(), QStringLiteral("paar")) + th(T("Paare geschlagen", "Couples beaten"), QStringLiteral("zahl umbruch"))
                         + QStringLiteral("</tr>\n");
    QString rumpf, gruppe;
    for (const Ergebniszeile &z : g.zeilen) {
        const bool noch = std::find(imTurnier.begin(), imTurnier.end(), z.startnummer) != imTurnier.end();
        const QString titel = gruppentitel(z, noch);
        if (titel != gruppe)
            rumpf += gruppenzeile(titel, 4);
        gruppe = titel;
        const auto klasse = klassen.find(z.startnummer);
        const QString platz = noch ? QStringLiteral("–") : klasse != klassen.end() ? q(klasse->second) : platzZelle(z);
        rumpf += rangzeile(z, platz, noch, vermerkVon(vm, z.startnummer));
    }
    return QStringLiteral("<section aria-labelledby=\"rangliste\">\n<h2 id=\"rangliste\">%1</h2>\n").arg(ranglistentitel())
           + tabelle(T("Rangliste", "Ranking"), kopf, rumpf) + ranglistenhinweise() + QStringLiteral("</section>\n")
           + (!zwischenstand_ && t_.kombination.gesetzt() ? teiltabellen(t_, 0) : QString());
}

// Ausgeschieden wurde in dieser Runde, aber nur der gemeinsame Platzbereich ist bekannt.
bool Turnierseite::kreuzeFehlen(int ri) const
{
    const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
    if (!istAuswahlrunde(r) || ri + 1 >= static_cast<int>(t_.runden.size()) || kreuzeLiegenVor(r))
        return false;
    return !istAjsRunde(r) || (!ajsMitSkating(r.ajs.regeln) && !ajsBuchstaben(r.ajs.regeln)); // dort einzelne Plätze
}

QString Turnierseite::ranglistenhinweise() const
{
    QString s;
    if (zwischenstand_ && !l_.wirdGeprueft)
        s += hinweis(beendet_ ? h(T("%1: Es liegt kein auswertbares Ergebnis vor; die Paare stehen ohne Platz.",
                                    "No valid result is available for the %1; its couples are listed without a rank.")
                                      .arg(rundenName(t_, l_.laufend)))
                              : T("Vorläufig: Paare ohne Platz tanzen noch.", "Provisional: couples without a rank are still competing."));
    if (mitWertungen_)
        s += hinweis(T("Ein Klick auf den Namen zeigt alle Wertungen dazu.", "Select a couple to see all of its marks."));
    QStringList ohneKreuze;
    for (int ri = 0; ri < static_cast<int>(t_.runden.size()); ++ri)
        if (kreuzeFehlen(ri))
            ohneKreuze << rundenName(t_, ri);
    if (!ohneKreuze.isEmpty())
        s += hinweis(h(T("Kreuze liegen nicht vor (%1): angegeben ist der gemeinsame Platzbereich der dort ausgeschiedenen Paare.",
                         "Marks are not available (%1): the shared range of places of the couples eliminated there is given.")
                           .arg(ohneKreuze.join(QStringLiteral(", ")))));
    return s;
}

// --- Endrunde -----------------------------------------------------------------

// Endrunde mit Plätzen je Tanz; Großes vor Kleinem Finale.
QString Turnierseite::endrunden() const
{
    if (!ergebnisZeigen_ || l_.wirdGeprueft)
        return {};
    if (istSichtung(t_) && l_.ergebnisFertig)
        return {}; // Plätze und Punkte bleiben intern (TAF K.2, D.9.2), die Klassen stehen oben
    QString s;
    for (int ri = static_cast<int>(t_.runden.size()) - 1; ri >= 0; --ri) {
        const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
        if (!istPlatzierungsrunde(r))
            continue;
        const QString anker = ri + 1 == static_cast<int>(t_.runden.size()) ? QStringLiteral("endrunde") : QStringLiteral("endrunde-%1").arg(ri + 1);
        s += QStringLiteral("<section aria-labelledby=\"%1\">\n<h2 id=\"%1\">").arg(anker)
             + h(l_.ergebnisFertig ? rundenName(t_, ri) : laufendeRunde(t_, l_)) + QStringLiteral("</h2>\n");
        const Endrundenauswertung e = werteEndrundeImTurnier(t_, r);
        if (!l_.ergebnisFertig || !e.auswertbar) {
            // Ob die Endrunde schon ausgewertet ist, verrät die Seite nicht.
            return s + QStringLiteral("<p class=\"hinweis\">%1</p>\n</section>\n")
                           .arg(beendet_ ? T("Das Ergebnis liegt nicht vor.", "The result is not available.")
                                : l_.wartetAufAbschluss ? T("Das Ergebnis steht hier, sobald das Turnier abgeschlossen ist.",
                                                            "The result will be shown here once the competition is closed.")
                                                        : T("Das Ergebnis liegt noch nicht vor.", "No result yet."));
        }
        s += endrundentabelle(ri, e) + QStringLiteral("</section>\n");
    }
    return s;
}

QString Turnierseite::endrundenzeile(const Runde &r, const Endrundenauswertung &e, const Ergebniszeile &z, std::size_t i) const
{
    QString zeile = QStringLiteral("<tr id=\"t%1-er-%2\">").arg(t_.id).arg(z.startnummer);
    zeile += td(h(platzZelle(z)), QStringLiteral("f1"));
    zeile += QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(z.startnummer);
    zeile += td(h(kurzName(t_, z.startnummer)), QStringLiteral("kurz"));
    // Leer: vor der Runde zurückgezogen.
    const double summe = e.ergebnis.plaetze[i].summe;
    zeile += td(h(summe > 0 ? endrundenzahl(r, summe) : QString()), QStringLiteral("zahl"));
    for (std::size_t d = 0; d < effektiveTaenze(t_, r).size(); ++d) {
        const double platz = e.ergebnis.tanzplaetze[d][i];
        zeile += td(h(platz > 0 ? zahl(platz) : QString()), QStringLiteral("zahl"));
    }
    return zeile + QStringLiteral("</tr>\n");
}

QString Turnierseite::endrundentabelle(int ri, const Endrundenauswertung &e) const
{
    const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
    const auto &taenze = effektiveTaenze(t_, r);
    const QString kopf = QStringLiteral("<tr>") + th(T("Platz", "Rank"), QStringLiteral("f1")) + th(T("Nr.", "No."), QStringLiteral("f2 zahl"))
                         + th(T("Paar", "Couple"), QStringLiteral("kurz")) + th(T("Summe", "Total"), QStringLiteral("zahl"))
                         + tanzspalten(taenze, QStringLiteral("zahl")) + QStringLiteral("</tr>\n");
    const Gesamtergebnis g = gesamtergebnisImTurnier(t_, regelnDesTurniers(v_, t_));
    QString rumpf;
    bool mitD = false;
    for (const Ergebniszeile &z : g.zeilen) {
        const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer);
        if (z.letzteRunde != ri || it == r.startnummern.end())
            continue;
        mitD |= z.status == Ergebnisstatus::Disqualifiziert && !z.platz.ohnePlatz(); // WDSF: Letzter der Runde
        rumpf += endrundenzeile(r, e, z, static_cast<std::size_t>(it - r.startnummern.begin()));
    }
    QString s = tabelle(T("Plätze je Tanz", "Places per dance"), kopf, rumpf, QStringLiteral("eng"));
    if (mitD)
        s += hinweis(T("D = disqualifiziert, letzter Platz der Runde; die übrigen Paare rücken auf.",
                       "DQ = disqualified, last place of the round; the other couples move up."));
    return s + tanzLegende(taenze) + endrundenhinweise(ri, e, g);
}

QString Turnierseite::endrundenhinweise(int ri, const Endrundenauswertung &e, const Gesamtergebnis &g) const
{
    const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
    const bool ajs = istAjsRunde(r), ajsSkating = ajs && ajsMitSkating(r.ajs.regeln);
    QString s;
    if (ajsSkating)
        s += hinweis(T("Absolute Wertung (WDSF): Die Punkte werden je Wertungsrichter und Kriterium zu Plätzen, gewertet nach dem Skatingsystem. Einzelwertungen werden nicht veröffentlicht.",
                       "Absolute judging system (WDSF): scores become places per adjudicator and criterion, evaluated by the skating system. Individual marks are not published."));
    else if (ajs)
        s += hinweis(T("Absolute Wertung (WDSF): veröffentlicht werden Platz und Punkte, nicht die Einzelwertungen.",
                       "Absolute judging system (WDSF): places and points are published, not the individual marks."));
    if (std::any_of(e.ergebnis.plaetze.begin(), e.ergebnis.plaetze.end(), [](const Endplatz &p) { return p.regel == 10 || p.regel == 11; }))
        s += hinweis(ajsSkating ? T("Bei gleicher Summe nach Skating-Regel 10/11 entschieden.", "Ties in the total decided by skating rules 10/11.")
                                : T("Bei gleicher Summe nach Skating-Regel 10/11 entschieden (siehe Wertungstabelle).",
                                    "Ties in the total decided by skating rules 10/11 (see marks)."));
    // Geteilt nur, was es im Ergebnis noch ist (eine Stichrunde trennt).
    if (std::any_of(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &z) { return z.letzteRunde == ri && z.platz.bis > z.platz.von; }))
        s += hinweis(T("Geteilter Platz: auch Regel 11 trennt die Paare nicht.", "Shared place: rule 11 does not separate the couples."));
    return s + stichrundenHinweise(t_, ri);
}

QString Turnierseite::erklaerungen() const
{
    if (!ergebnisZeigen_ || t_.runden.empty() || istAjsRunde(t_.runden.back()))
        return {};
    const bool battle = istBattle(t_);
    return erklaerung({battle ? erklaerungSetzliste() : erklaerungKreuze(), battle ? erklaerungBattle() : erklaerungEndrunde(),
                       T("%1 sagt, wie viele Paare dieses Turniers schlechter platziert sind.",
                         "%1 is the number of couples in this competition ranked behind the couple.")
                           .arg(T("„", "“") + T("Paare geschlagen", "Couples beaten") + T("“", "”")), // der Spaltenkopf, auch mit „Crews“
                       erklaerungKlassen(t_)});
}

} // namespace tz::htmlseiten
