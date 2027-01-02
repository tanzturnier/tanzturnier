// Wertungsabweichungen je Wertungsrichter bei absoluter Wertung (AJS) und in
// Endrunden mit Plätzen, nur für die Chairperson. Rechnung in
// kern/ajsabweichung.h und kern/platzabweichung.h, Aufbau und Grenzen in
// docs/wertungsabweichung.md. Der Bericht stellt Abweichungen fest und wertet
// sie nicht; er gehört nicht in Unterlagenpaket, Exporte oder Moderation.
#include "intern.h"

#include "kern/ajs.h"
#include "kern/ajsabweichung.h"
#include "kern/platzabweichung.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

using namespace druckintern;

namespace {

// So viele Wertungsspalten passen neben die Differenzen auf A4 quer.
constexpr int kHoechstensWertspalten = 14;

QString differenz(int h) { return dezimal(ajsDifferenzText(h)); }
QString wert(int h) { return dezimal(ajsWertText(h)); }
QString oderStrich(const std::string &s) { return s.empty() ? QStringLiteral("–") : q(s); }

QString richterTitel(const Veranstaltung &v, int id)
{
    const Wertungsrichter *w = findeWertungsrichter(v, id);
    const QString kennung = w && !w->kennung.empty() ? q(w->kennung) : QString::number(id);
    return tx("Wertungsrichter %1%2").arg(kennung, w && !w->name.empty() ? QStringLiteral(" – ") + q(w->name) : QString());
}

QString gruppenText(const AjsAbweichungsrichter &r)
{
    QStringList l;
    for (const auto &g : r.gruppen) {
        const QString name = g == "alle" ? tx("alle") : q(g); // AJS 24 hat keine Gruppen
        if (!g.empty() && !l.contains(name))
            l << name;
    }
    return l.join(QStringLiteral(", "));
}

// AJS 24 hat keine Toleranz: dann keine Angaben dazu.
bool mitToleranz(const Turnier &t, const AjsAbweichungen &e)
{
    return std::any_of(e.runden.begin(), e.runden.end(),
                       [&](int ri) { return !ajsMitSkating(t.runden[static_cast<std::size_t>(ri)].ajs.regeln); });
}

// Überschriften der Wertspalten eines Tanzes, eine je Wert des Wertungsrichters.
QStringList wertspalten(const Runde &r, std::size_t ti, const QString &tanz, int wertungsrichter)
{
    if (!ajsMitSkating(r.ajs.regeln) && ajsTanzart(r, static_cast<int>(ti)) != AjsTanzart::Solo)
        return {tanz};
    const int g = ajsGruppeVon(r.ajs, wertungsrichter);
    if (g < 0)
        return {tanz + u' '};
    QStringList l;
    for (const AjsSpalte &s : ajsSpalten(r.ajs, static_cast<int>(ti), g))
        l << (l.isEmpty() ? tanz + u' ' : QString()) + q(s.kuerzel);
    return l;
}

// Runden, deren Einzelwertungen auf das Blatt passen: von der letzten rückwärts.
std::size_t ersteGezeigteRunde(const Turnier &t, const AjsAbweichungen &e)
{
    int spalten = 0;
    for (std::size_t k = e.runden.size(); k-- > 0;) {
        const Runde &r = t.runden[static_cast<std::size_t>(e.runden[k])];
        for (std::size_t ti = 0; ti < effektiveTaenze(t, r).size(); ++ti)
            spalten += ajsMitSkating(r.ajs.regeln)                                    ? static_cast<int>(ajsSpalten(r.ajs, static_cast<int>(ti)).size())
                       : ajsTanzart(r, static_cast<int>(ti)) == AjsTanzart::Solo ? 2
                                                                                 : 1;
        if (spalten > kHoechstensWertspalten && k + 1 < e.runden.size())
            return k + 1;
    }
    return 0;
}

Abschnitt uebersicht(const Veranstaltung &v, const Turnier &t, const AjsAbweichungen &e, const AjsAbweichungsschwellen &s)
{
    Abschnitt a;
    a.ueberschrift = tx("Übersicht");
    a.spalten = {{tx("WR"), 0.5}, {tx("Name"), 3}, {tx("Nation"), 0.8}, {txk("AJS", "Gruppe"), 1.1}, {tx("Niveau"), 0.9, true},
                 {tx("Paare ab %1").arg(wert(s.leicht)), 1.2, true}, {tx("Differenz"), 1, true}, {tx("bei Nr."), 0.8, true},
                 {tx("Nation"), 0.8}, {tx("Paare"), 0.8, true}, {tx("bereinigt"), 1, true}};
    a.spaltengruppen = {{QString(), 6}, {tx("Größte Abweichung"), 3}, {tx("Eigene Nation"), 2}};
    const bool toleranz = mitToleranz(t, e);
    if (toleranz) {
        a.spalten.append({tx("Außer Toleranz"), 1.4, true});
        a.spaltengruppen.append({QString(), 1});
    }
    for (const AjsAbweichungsrichter &r : e.richter) {
        const Wertungsrichter *w = findeWertungsrichter(v, r.wertungsrichterId);
        Zeile z;
        z.zellen << (w && !w->kennung.empty() ? q(w->kennung) : QString::number(r.wertungsrichterId)) << (w ? q(w->name) : QString())
                 << oderStrich(r.nation) << gruppenText(r) << differenz(r.niveau) << QString::number(r.auffaellig);
        const AjsAbweichungspaar *g = r.groesste >= 0 ? &r.paare[static_cast<std::size_t>(r.groesste)] : nullptr;
        if (g && g->bereinigt != 0) {
            z.zellen << differenz(g->bereinigt) << QString::number(g->startnummer) << oderStrich(g->nation);
            z.stile[6].ton = g->stufe;
            z.stile[8].fett = g->eigeneNation;
        } else {
            z.zellen << QStringLiteral("–") << QString() << QString();
        }
        z.zellen << QString::number(r.eigenePaare) << (r.eigenePaare ? differenz(r.eigeneDifferenz) : QStringLiteral("–"));
        if (r.eigenePaare)
            z.stile[10].ton = ajsAbweichungsstufe(r.eigeneDifferenz, s);
        if (toleranz)
            z.zellen << tx("%1 von %2").arg(r.gestrichen).arg(r.wertungen);
        a.zeilen << z;
    }
    QStringList runden, offen;
    for (int ri : e.runden)
        runden << rundeText(t, ri);
    for (int ri : e.offen)
        offen << rundeText(t, ri);
    a.hinweise << tx("Ausgewertet: %1.").arg(runden.join(QStringLiteral(", ")));
    if (!offen.isEmpty())
        a.hinweise << tx("Noch nicht auswertbar und nicht enthalten: %1.").arg(offen.join(QStringLiteral(", ")));
    a.hinweise << tx("Verglichen wird jede Wertung mit dem Median der anderen Wertungsrichter derselben Gruppe für dasselbe Paar, "
                     "denselben Tanz und dieselbe Komponente. Die Differenz ist das Mittel dieser Abstände, + heißt höher als die anderen.")
               << tx("Niveau: Median der Differenzen über alle Paare, je Runde bestimmt. So viel höher oder tiefer wertet der "
                     "Wertungsrichter durchgehend. Die bereinigte Differenz ist die Differenz ohne dieses Niveau.")
               << tx("Hinterlegt ist die bereinigte Differenz: hellgrau ab %1, grau ab %2, schwarz ab %3. Diese Schwellen sind eine "
                     "Annahme des Programms, eine Vorgabe der WDSF liegt nicht vor.")
                      .arg(wert(s.leicht), wert(s.deutlich), wert(s.stark))
               << tx("Der Bericht stellt Abweichungen fest und sagt nichts über ihren Grund. Wer die Skala weiter ausnutzt als die "
                     "anderen, liegt bei vorderen Paaren im Plus und bei hinteren im Minus.");
    if (!toleranz)
        a.hinweise << tx("AJS 24 kennt keine Gruppen: Verglichen wird mit allen übrigen Wertungsrichtern.");
    if (e.nationFehlt)
        a.hinweise << tx("Bei mindestens einem Paar oder Wertungsrichter ist keine Nation erfasst; dort fehlt der Vergleich mit der eigenen Nation.");
    a.hinweise << tx("Vertraulich: nur für die Chairperson. Nicht aushängen, nicht veröffentlichen.");
    return a;
}

namespace {

// Spalten der Einzelwertungen: je Runde eine Gruppe, darin je Tanz die Werte des Wertungsrichters.
void setzeWertspalten(Abschnitt &a, const Turnier &t, const AjsAbweichungen &e, int richterId, std::size_t erste)
{
    for (std::size_t ei = erste; ei < e.runden.size(); ++ei) {
        const Runde &runde = t.runden[static_cast<std::size_t>(e.runden[ei])];
        const auto &taenze = effektiveTaenze(t, runde);
        int spalten = 0;
        for (std::size_t ti = 0; ti < taenze.size(); ++ti)
            for (const QString &titel : wertspalten(runde, ti, tanzKuerzel(taenze[ti]), richterId)) {
                a.spalten.append({titel, 0.9, true});
                ++spalten;
            }
        a.spaltengruppen.append({rundeText(t, e.runden[ei]), spalten});
    }
}

// Werte eines Tanzes; fehlende Zellen bleiben leer. Liefert, ob einer gestrichen ist.
bool setzeTanzwerte(Zeile &z, const AjsAbweichungstanz *tanz, std::size_t zellen)
{
    bool gestrichen = false;
    for (std::size_t i = 0; i < zellen; ++i) {
        if (!tanz || i >= tanz->werte.size()) {
            z.zellen << QString();
            continue;
        }
        if (tanz->werte[i].gestrichen) {
            z.stile[static_cast<int>(z.zellen.size())].durchgestrichen = true;
            gestrichen = true;
        }
        z.zellen << wert(tanz->werte[i].wert);
    }
    return gestrichen;
}

// Einzelwertungen eines Paares ab Runde `erste`. Liefert, ob eine gestrichen ist.
bool setzeEinzelwertungen(Zeile &z, const Turnier &t, const AjsAbweichungen &e, const AjsAbweichungspaar &p, int richterId, std::size_t erste)
{
    bool gestrichen = false;
    for (std::size_t ei = erste; ei < e.runden.size(); ++ei) {
        const Runde &runde = t.runden[static_cast<std::size_t>(e.runden[ei])];
        for (std::size_t ti = 0; ti < effektiveTaenze(t, runde).size(); ++ti) {
            const AjsAbweichungstanz *tanz = nullptr;
            for (const auto &x : p.taenze)
                if (x.runde == e.runden[ei] && x.tanz == static_cast<int>(ti))
                    tanz = &x;
            gestrichen |= setzeTanzwerte(z, tanz, static_cast<std::size_t>(wertspalten(runde, ti, QString(), richterId).size()));
        }
    }
    return gestrichen;
}

// Platz, Nummer, Nation und die Mittelwerte eines Paares.
Zeile abweichungszeile(const AjsAbweichungspaar &p)
{
    Zeile z;
    z.zellen << (p.platz.ohnePlatz() ? QStringLiteral("–") : platzAusgabe(platzText(p.platz))) << QString::number(p.startnummer)
             << oderStrich(p.nation);
    if (p.vergleichbar) {
        z.zellen << wert(p.andere) << wert(p.eigene) << differenz(p.differenz) << differenz(p.bereinigt);
        z.stile[6].ton = p.stufe;
    } else {
        z.zellen << QString() << QString() << QStringLiteral("–") << QStringLiteral("–");
    }
    if (p.eigeneNation)
        z.stile[2] = {p.stufe, true};
    return z;
}

} // namespace

Abschnitt richterblatt(const Veranstaltung &v, const Turnier &t, const AjsAbweichungen &e, const AjsAbweichungsrichter &r,
                       const AjsAbweichungsschwellen &s)
{
    const std::size_t erste = ersteGezeigteRunde(t, e);
    Abschnitt a;
    a.neueSeite = true;
    a.spaltenlinien = true;
    a.ueberschrift = richterTitel(v, r.wertungsrichterId) + (r.nation.empty() ? QString() : QStringLiteral(" (") + q(r.nation) + u')');
    QStringList k{tx("Gruppe: %1").arg(gruppenText(r)), tx("Niveau: %1").arg(differenz(r.niveau)),
                  tx("Paare ab %1: %2 von %3").arg(wert(s.leicht)).arg(r.auffaellig).arg(r.paare.size())};
    if (mitToleranz(t, e))
        k << tx("außerhalb der Toleranz: %1 von %2 Wertungen").arg(r.gestrichen).arg(r.wertungen);
    if (r.eigenePaare > 0)
        k << tx("eigene Nation: %1 (Paare: %2)").arg(differenz(r.eigeneDifferenz)).arg(r.eigenePaare);
    a.kopfzeilen << k.join(QStringLiteral("  ·  "));

    a.spalten = {{tx("Platz"), 1, true}, {tx("Nr."), 0.8, true}, {tx("Nation"), 1, false, true}, {tx("Andere"), 1, true},
                 {tx("Eigene"), 1, true}, {tx("Differenz"), 1, true}, {tx("Bereinigt"), 1, true}};
    a.spaltengruppen = {{tx("Paar"), 3}, {tx("Mittelwerte"), 4}};
    setzeWertspalten(a, t, e, r.wertungsrichterId, erste);
    bool gestrichen = false, eigene = false;
    for (const AjsAbweichungspaar &p : r.paare) {
        Zeile z = abweichungszeile(p);
        gestrichen |= setzeEinzelwertungen(z, t, e, p, r.wertungsrichterId, erste);
        eigene |= p.eigeneNation;
        a.zeilen << z;
    }
    if (!mitToleranz(t, e))
        a.hinweise << tx("AJS 24 kennt keine Gruppen: Verglichen wird mit allen übrigen Wertungsrichtern.");
    a.hinweise << tx("Andere: Median der übrigen Wertungsrichter der Gruppe. Bereinigt: Differenz ohne das Niveau dieses "
                     "Wertungsrichters. Hinterlegt ab %1, %2 und %3 (Annahme des Programms).")
                      .arg(wert(s.leicht), wert(s.deutlich), wert(s.stark));
    if (eigene)
        a.hinweise << tx("Nation fett: eigene Nation des Wertungsrichters, hinterlegt wie die bereinigte Differenz.");
    if (gestrichen)
        a.hinweise << tx("Durchgestrichen: außerhalb der Toleranz, zählt nicht für das Ergebnis des Paares, hier aber für die Differenz.");
    if (erste > 0) {
        QStringList l;
        for (std::size_t ei = 0; ei < erste; ++ei)
            l << rundeText(t, e.runden[ei]);
        a.hinweise << tx("In den Mittelwerten enthalten, aber aus Platzgründen ohne Einzelwertungen: %1.").arg(l.join(QStringLiteral(", ")));
    }
    return a;
}

// --- Endrunden mit Plätzen ----------------------------------------------------

QString herkunftTitel(const Platzabweichungen &e) { return e.nachLtv ? tx("LTV") : tx("Nation"); }

Abschnitt platzUebersicht(const Veranstaltung &v, const Turnier &t, const Platzabweichungen &e, const Platzabweichungsschwellen &s)
{
    Abschnitt a;
    a.ueberschrift = tx("Übersicht");
    a.spalten = {{tx("WR"), 0.5}, {tx("Name"), 3}, {herkunftTitel(e), 0.8}, {tx("Paare ab %1").arg(wert(s.leicht)), 1.2, true},
                 {tx("Differenz"), 1, true}, {tx("bei Nr."), 0.8, true}, {herkunftTitel(e), 0.8}, {tx("Paare"), 0.8, true},
                 {tx("Differenz"), 1, true}};
    a.spaltengruppen = {{QString(), 4}, {tx("Größte Abweichung"), 3}, {e.nachLtv ? tx("Eigener LTV") : tx("Eigene Nation"), 2}};
    for (const Platzabweichungsrichter &r : e.richter) {
        const Wertungsrichter *w = findeWertungsrichter(v, r.wertungsrichterId);
        Zeile z;
        z.zellen << (w && !w->kennung.empty() ? q(w->kennung) : QString::number(r.wertungsrichterId)) << (w ? q(w->name) : QString())
                 << oderStrich(r.herkunft) << QString::number(r.auffaellig);
        const Platzabweichungspaar *g = r.groesste >= 0 ? &r.paare[static_cast<std::size_t>(r.groesste)] : nullptr;
        if (g && g->differenz != 0) {
            z.zellen << differenz(g->differenz) << QString::number(g->startnummer) << oderStrich(g->herkunft);
            z.stile[4].ton = g->stufe;
            z.stile[6].fett = g->eigeneHerkunft;
        } else {
            z.zellen << QStringLiteral("–") << QString() << QString();
        }
        z.zellen << QString::number(r.eigenePaare) << (r.eigenePaare ? differenz(r.eigeneDifferenz) : QStringLiteral("–"));
        if (r.eigenePaare)
            z.stile[8].ton = ajsAbweichungsstufe(r.eigeneDifferenz, {s.leicht, s.deutlich, s.stark});
        a.zeilen << z;
    }
    QStringList runden, offen;
    for (int ri : e.runden)
        runden << rundeText(t, ri);
    for (int ri : e.offen)
        offen << rundeText(t, ri);
    a.hinweise << tx("Ausgewertet: %1.").arg(runden.join(QStringLiteral(", ")));
    if (!offen.isEmpty())
        a.hinweise << tx("Noch nicht auswertbar und nicht enthalten: %1.").arg(offen.join(QStringLiteral(", ")));
    a.hinweise << tx("Verglichen wird jeder Platz mit dem Median der Plätze der anderen Wertungsrichter für dasselbe Paar und denselben "
                     "Tanz. Die Differenz ist das Mittel dieser Abstände in Plätzen, + heißt besser gesetzt als von den anderen.")
               << tx("Hinterlegt: hellgrau ab %1, grau ab %2, schwarz ab %3 Plätzen. Diese Schwellen sind eine Annahme des Programms, "
                     "eine Vorgabe des Verbands liegt nicht vor.")
                      .arg(wert(s.leicht), wert(s.deutlich), wert(s.stark))
               << tx("Der Bericht stellt Abweichungen fest und sagt nichts über ihren Grund. Jeder Platz wird nur einmal vergeben: Setzt "
                     "jemand ein Paar weit nach vorn, rücken die überholten Paare bei ihm um einen Platz nach hinten.");
    if (e.herkunftFehlt)
        a.hinweise << (e.nachLtv ? tx("Bei mindestens einem Paar oder Wertungsrichter ist kein LTV erfasst; dort fehlt der Vergleich mit dem eigenen LTV.")
                                 : tx("Bei mindestens einem Paar oder Wertungsrichter ist keine Nation erfasst; dort fehlt der Vergleich mit der eigenen Nation."));
    a.hinweise << tx("Vertraulich: nur für die Chairperson. Nicht aushängen, nicht veröffentlichen.");
    return a;
}

namespace {

// Platz, Nummer, Herkunft und die Mittelwerte eines Paares.
Zeile platzabweichungszeile(const Platzabweichungspaar &p)
{
    Zeile z;
    z.zellen << (p.platz.ohnePlatz() ? QStringLiteral("–") : platzAusgabe(platzText(p.platz))) << QString::number(p.startnummer)
             << oderStrich(p.herkunft);
    if (p.vergleichbar) {
        z.zellen << wert(p.andere) << wert(p.eigene) << differenz(p.differenz);
        z.stile[5].ton = p.stufe;
    } else {
        z.zellen << QString() << QString() << QStringLiteral("–");
    }
    if (p.eigeneHerkunft)
        z.stile[2] = {p.stufe, true};
    return z;
}

// Vergebener Platz in einem Tanz, „L“ bei Lift.
QString vergebenerPlatz(const Platzabweichungspaar &p, int runde, int tanz)
{
    QString zelle;
    for (const Platzabweichungswert &w : p.werte)
        if (w.runde == runde && w.tanz == tanz)
            zelle = w.lift ? QStringLiteral("L") : w.platz > 0 ? QString::number(w.platz) : QString();
    return zelle;
}

} // namespace

Abschnitt platzblatt(const Veranstaltung &v, const Turnier &t, const Platzabweichungen &e, const Platzabweichungsrichter &r)
{
    Abschnitt a;
    a.zusammenhalten = true; // kurze Tabellen: mehrere Wertungsrichter je Blatt
    a.spaltenlinien = true;
    a.ueberschrift = richterTitel(v, r.wertungsrichterId) + (r.herkunft.empty() ? QString() : QStringLiteral(" (") + q(r.herkunft) + u')');
    a.spalten = {{tx("Platz"), 1, true}, {tx("Nr."), 0.8, true}, {herkunftTitel(e), 1, false, true}, {tx("Andere"), 1, true},
                 {tx("Eigene"), 1, true}, {tx("Differenz"), 1, true}};
    a.spaltengruppen = {{tx("Paar"), 3}, {tx("Mittelwerte"), 3}};
    std::vector<std::pair<int, int>> taenzeDerRunden; // Runde, Tanz
    for (int ri : e.runden) {
        const auto &taenze = effektiveTaenze(t, t.runden[static_cast<std::size_t>(ri)]);
        for (const auto &tanz : taenze)
            a.spalten.append({tanzKuerzel(tanz), 0.8, true});
        a.spaltengruppen.append({rundeText(t, ri), static_cast<int>(taenze.size())});
        for (std::size_t ti = 0; ti < taenze.size(); ++ti)
            taenzeDerRunden.emplace_back(ri, static_cast<int>(ti));
    }
    bool eigene = false, lift = false;
    for (const Platzabweichungspaar &p : r.paare) {
        Zeile z = platzabweichungszeile(p);
        eigene |= p.eigeneHerkunft;
        for (const auto &[ri, ti] : taenzeDerRunden) {
            const QString zelle = vergebenerPlatz(p, ri, ti);
            lift |= zelle == QLatin1String("L");
            z.zellen << zelle;
        }
        a.zeilen << z;
    }
    if (eigene)
        a.hinweise << (e.nachLtv ? tx("LTV fett: eigener LTV des Wertungsrichters, hinterlegt wie die Differenz.")
                                 : tx("Nation fett: eigene Nation des Wertungsrichters, hinterlegt wie die Differenz."));
    if (lift)
        a.hinweise << tx("L = Lift erkannt, nicht in der Differenz enthalten.");
    return a;
}

} // namespace

Dokument druckintern::ajsAbweichungsliste(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::AjsAbweichungen);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
    const AjsAbweichungsschwellen s;
    const AjsAbweichungen e = ajsAbweichungen(v, t, s);
    if (e.runden.empty()) {
        d.fehler = e.offen.empty() ? QStringLiteral("Im Turnier ist keine Runde mit absoluter Wertung (AJS).")
                                   : QStringLiteral("Noch keine AJS-Runde ist vollständig gewertet und auswertbar.");
        return d;
    }
    d.abschnitte << uebersicht(v, t, e, s);
    for (const AjsAbweichungsrichter &r : e.richter)
        d.abschnitte << richterblatt(v, t, e, r, s);
    return d;
}

Dokument druckintern::platzabweichungsliste(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::Platzabweichungen);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
    const Platzabweichungsschwellen s;
    const Platzabweichungen e = platzabweichungen(v, t, s);
    if (e.runden.empty()) {
        d.fehler = e.offen.empty() ? QStringLiteral("Im Turnier ist keine Endrunde mit Plätzen.")
                                   : QStringLiteral("Die Endrunde ist noch nicht auswertbar.");
        return d;
    }
    d.abschnitte << platzUebersicht(v, t, e, s);
    for (const Platzabweichungsrichter &r : e.richter)
        d.abschnitte << platzblatt(v, t, e, r);
    if (d.abschnitte.size() > 1)
        d.abschnitte[1].neueSeite = true;
    return d;
}

} // namespace tz
