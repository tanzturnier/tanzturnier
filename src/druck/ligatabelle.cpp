// Ligatabelle (kern/ligatabelle.h) als Ausdruck: Platz, Formation, Platzziffer je
// Turnier, Summe; darunter Gleichstände mit Rechenweg, Hinweise und die Turniere.
#include "druck.h"
#include "intern.h"

#include "kern/formation.h"
#include "kern/ligatabelle.h"

namespace tz {

using namespace druckintern;

// Gleichstände mit Rechenweg.
static Abschnitt gleichstaende(const Ligatabelle &e)
{
    Abschnitt g;
    g.ueberschrift = txk("Liga", "Gleichstände (Skating, die Ligaturniere als Tänze)");
    for (const Ligagleichstand &x : e.gleichstaende) {
        g.hinweise << kernsatz(q(x.titel));
        for (const std::string &s : x.schritte)
            g.hinweise << QStringLiteral("   ") + kernsatz(q(s));
    }
    g.hinweise << txk("Liga", "Gezählt sind die Platzziffern (Regel 10) bzw. Wertungen (Regel 11), in Klammern steht ihre Summe.");
    return g;
}

Dokument ligatabelle(const Ligazusammenstellung &z, DruckSprache spracheWahl)
{
    const Sprachrahmen sprachrahmen(spracheWahl);
    const auto l = [](const char *deutsch) { return txk("Liga", deutsch); };
    const auto dezimalstelle = [](const std::string &s) { return englisch() ? q(s).replace(u',', u'.') : q(s); };
    Dokument d;
    d.liste = l("Ligatabelle");
    d.kennung = QStringLiteral("ligatabelle");
    d.sprache = spracheWahl;
    d.querformat = true;
    d.veranstaltung = z.titel.empty() ? l("Ligatabelle") : q(z.titel);
    if (!z.regeln.regelwerk.empty())
        d.regelwerk = regelwerkText("nach " + z.regeln.regelwerk);
    const Ligatabelle e = werteLiga(z);
    if (e.zeilen.empty() || z.turniere.empty()) {
        d.fehler = QStringLiteral("Die Ligatabelle ist leer.");
        return d;
    }

    Abschnitt t;
    t.spalten = {{tx("Platz"), 1.1}, {l("Formation"), 4.2}, {tx("Verein"), 3.6}};
    for (std::size_t i = 0; i < z.turniere.size(); ++i)
        t.spalten.append({l("Turnier %1").arg(i + 1), 1.3, true});
    t.spalten.append({tx("Summe"), 1.1, true});
    t.spaltenlinien = true;
    for (const Ligazeile &x : e.zeilen) {
        const Ligaformation *f = findeLigaformation(z, x.formationId);
        Zeile r;
        r.zellen << (x.platz.ohnePlatz() ? QString() : platzBereich(x.platz.von, x.platz.bis) + (x.offen ? QStringLiteral(" ?") : QString()))
                 << q(f->name) << q(f->verein);
        for (const Ligazelle &c : x.zellen)
            r.zellen << dezimalstelle(ligazellenText(c));
        r.zellen << dezimalstelle(platzzifferText(x.summe));
        t.zeilen << r;
    }
    t.hinweise << l("n = nicht angetreten, D = disqualifiziert, A = abgebrochen, – = Platzziffer fehlt, ? = Reihenfolge offen");
    d.abschnitte << t;

    if (!e.gleichstaende.empty())
        d.abschnitte << gleichstaende(e);
    if (!e.hinweise.empty()) {
        Abschnitt h;
        h.ueberschrift = tx("Hinweise");
        for (const std::string &s : e.hinweise)
            h.hinweise << kernsatz(q(s));
        d.abschnitte << h;
    }
    Abschnitt w;
    w.ueberschrift = l("Ligaturniere");
    w.zusammenhalten = true;
    w.spalten = {{tx("Nr."), 0.5, true}, {tx("Datum"), 1.2}, {l("Ort"), 2.4}, {l("Turnier"), 4.5}, {l("Quelle"), 2.4}};
    for (std::size_t i = 0; i < z.turniere.size(); ++i) {
        const Ligaturnier &x = z.turniere[i];
        w.zeilen.append({{QString::number(i + 1), datum(x.datum), q(x.ort), bezeichnung(q(x.titel)),
                          x.vonHand() ? l("von Hand ergänzt") : l("Veranstaltungsdatei")}});
    }
    d.abschnitte << w;
    return d;
}

} // namespace tz
