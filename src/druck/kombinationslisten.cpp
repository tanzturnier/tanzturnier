// Errechnete Kombination (TSO F I 6.8.3.2, kern/errechnetekombination.h): Liste
// mit beiden Plätzen, bereinigten Plätzen und Summe, und dieselbe Reihenfolge
// als Siegerehrungsliste. Gerechnet wird im Kern bei jedem Erzeugen neu.
#include "druck.h"
#include "intern.h"

#include "kern/errechnetekombination.h"
#include "kern/qsatz.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

using namespace druckintern;

namespace {

const Turnier *turnierMitId(const Veranstaltung &v, int id)
{
    for (const Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}

QString turnierText(const Veranstaltung &v, int id)
{
    const Turnier *t = turnierMitId(v, id);
    if (!t)
        return {};
    const QString name = bezeichnung(turnierBezeichnung(*t)), tag = datum(t->datum);
    return tag.isEmpty() ? name : name + QStringLiteral(" (") + tag + u')';
}

// Je Turnier eigene Nummern möglich: dann beide, erst Standard.
QString nummern(int standard, int latein)
{
    return standard == latein ? QString::number(standard) : QStringLiteral("%1 / %2").arg(standard).arg(latein);
}

QString platz(const Platzbereich &p) { return platzAusgabe(platzText(p)); }

// Wie gerechnet ist und wer warum keinen Platz hat.
void setzeRechenhinweise(Abschnitt &a, const Veranstaltung &v, const Kombinationsergebnis &e)
{
    a.hinweise << tx("Errechnet nach %1: gewertet sind nur Paare, die in beiden Turnieren gestartet sind. Std. und Lat. = Platz im "
                     "Turnier, bereinigt = Reihenfolge nur dieser Paare. Die bereinigten Plätze werden addiert, die kleinste "
                     "Summe gewinnt; gleiche Summe = geteilter Platz (kein Skating).").arg(q(e.fundstelle));
    if (e.mitMittelwert)
        a.hinweise << tx("Geteilte bereinigte Plätze gehen mit ihrem Mittelwert in die Summe ein.");
    for (const KombinationOhnePlatz &o : e.ohnePlatz) {
        const Starter *s = findeStarter(v, o.starterId);
        QStringList gruende;
        for (const std::string &g : o.gruende)
            gruende << kernsatz(q(g));
        a.hinweise << tx("Nicht gewertet: Nr. %1 %2 (%3).")
                          .arg(nummern(o.nummerStandard, o.nummerLatein), s ? paar(*s) : QString(), gruende.join(QStringLiteral("; ")));
    }
}

Abschnitt abschnitt(const Veranstaltung &v, const ErrechneteKombination &k, const Kombinationsergebnis &e, bool siegerehrung)
{
    Abschnitt a;
    a.kopfzeilen << tx("Standard: %1").arg(turnierText(v, k.standardId)) << tx("Latein: %1").arg(turnierText(v, k.lateinId));
    if (!e.hindernis.empty()) {
        a.kopfzeilen << tx("Noch kein Ergebnis: %1").arg(kernsatz(q(e.hindernis)));
        return a;
    }
    const auto nummernVerschieden = [](const auto &l) {
        return std::any_of(l.begin(), l.end(), [](const auto &z) { return z.nummerStandard != z.nummerLatein; });
    };
    const bool zweiNummern = nummernVerschieden(e.zeilen) || nummernVerschieden(e.ohnePlatz);
    a.spalten = {{tx("Platz"), 0.9, true}, {tx("Nr."), zweiNummern ? 1.2 : 0.6, true}, {tx("Paar"), 4.4}, {tx("Verein"), 3.4}};
    if (siegerehrung) {
        a.zeilenFaktor = 1.4; // zum Ablesen am Mikrofon
    } else {
        a.spalten.append({txk("Kombination", "Std."), 0.9, true});
        a.spalten.append({txk("Kombination", "bereinigt"), 1.05, true});
        a.spalten.append({txk("Kombination", "Lat."), 0.9, true});
        a.spalten.append({txk("Kombination", "bereinigt"), 1.05, true});
        a.spalten.append({tx("Summe"), 0.9, true});
    }
    std::vector<Kombinationszeile> zeilen = e.zeilen;
    if (siegerehrung) // vom letzten Platz zu Platz 1
        std::stable_sort(zeilen.begin(), zeilen.end(),
                         [](const Kombinationszeile &x, const Kombinationszeile &y) { return x.p.platz.von > y.p.platz.von; });
    const Turnier *standard = turnierMitId(v, k.standardId);
    for (const Kombinationszeile &z : zeilen) {
        const Starter *s = findeStarter(v, z.starterId);
        Zeile l;
        l.hervorheben = siegerehrung && z.p.platz.von == 1;
        l.zellen << platz(z.p.platz) << nummern(z.nummerStandard, z.nummerLatein) << (s ? paar(*s) : QString()) << (standard ? vereinUndLtv(*standard, s) : QString());
        if (!siegerehrung)
            l.zellen << platz(z.p.platzStandard) << platz(z.p.bereinigtStandard) << platz(z.p.platzLatein)
                     << platz(z.p.bereinigtLatein) << zahl(z.p.summe());
        a.zeilen << l;
    }
    if (zweiNummern)
        a.hinweise << tx("Nr. = Startnummer im Standard- und im Lateinturnier, wo sie verschieden sind.");
    if (siegerehrung) {
        a.hinweise << tx("Siegerehrung vom letzten Platz zu Platz 1.");
    } else {
        setzeRechenhinweise(a, v, e);
    }
    return a;
}

} // namespace

Dokument errechneteKombinationsliste(const Veranstaltung &v, int kombination, bool siegerehrung, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    Dokument d = kopf(v, -1, Liste::ErrechneteKombinationen);
    if (siegerehrung)
        d.titel = tx("Siegerehrungsliste");
    std::vector<const ErrechneteKombination *> l;
    for (const ErrechneteKombination &k : v.errechneteKombinationen)
        if (kombination == 0 || k.id == kombination)
            l.push_back(&k);
    if (l.empty()) {
        d.fehler = QSATZ("Es ist keine errechnete Kombination angelegt (Menü „Turnier“, „Errechnete Kombination …“).");
        return d;
    }
    QString hindernis;
    bool ergebnis = false;
    for (const ErrechneteKombination *k : l) {
        const Kombinationsergebnis e = errechneteKombination(v, *k);
        if (e.hindernis.empty())
            ergebnis = true;
        else if (hindernis.isEmpty())
            hindernis = q(e.hindernis);
        Abschnitt a = abschnitt(v, *k, e, siegerehrung);
        const QString titel = bezeichnung(q(kombinationstitel(v, *k)));
        if (l.size() == 1) {
            d.turnier = titel;
            if (const Turnier *t = turnierMitId(v, k->standardId))
                d.regelwerk = regelwerkText(regelwerkVermerk(v, *t));
        } else {
            a.ueberschrift = titel;
            a.neueSeite = !d.abschnitte.isEmpty();
        }
        d.abschnitte << a;
    }
    if (!ergebnis)
        d.fehler = hindernis;
    return d;
}

} // namespace tz
