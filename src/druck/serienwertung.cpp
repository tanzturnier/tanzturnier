// Serienwertung (kern/serienwertung.h) als Ausdruck: Platz, Paar, je Turnier Platz und
// Punkte, Summe; darunter Hinweise und die Turniere der Serie.
#include "druck.h"
#include "intern.h"

#include "kern/serienwertung.h"

namespace tz {

using namespace druckintern;

Dokument serienwertung(const Serienzusammenstellung &z, DruckSprache spracheWahl)
{
    const Sprachrahmen sprachrahmen(spracheWahl);
    const auto l = [](const char *deutsch) { return txk("Serie", deutsch); };
    Dokument d;
    d.liste = l("Serienwertung");
    d.kennung = QStringLiteral("serienwertung");
    d.sprache = spracheWahl;
    d.querformat = true;
    d.veranstaltung = z.titel.empty() ? l("Serienwertung") : q(z.titel);
    if (!z.regelwerk.empty())
        d.regelwerk = regelwerkText("nach " + z.regelwerk);
    const Serienwertung e = werteSerie(z);
    if (e.zeilen.empty() || z.turniere.empty()) {
        d.fehler = QStringLiteral("Die Serienwertung ist leer.");
        return d;
    }

    Abschnitt t;
    t.spalten = {{tx("Platz"), 1.1}, {l("Paar"), 4.6}, {tx("Verein"), 3.4}};
    int nr = 0;
    for (const Serienturnier &x : z.turniere)
        t.spalten.append({x.abschluss ? l("Abschluss") : l("Turnier %1").arg(++nr), 1.5, true});
    t.spalten.append({tx("Punkte"), 1.1, true});
    t.spaltenlinien = true;
    for (const Serienzeile &x : e.zeilen) {
        const Serienpaar *p = findeSerienpaar(z, x.paarId);
        Zeile r;
        r.zellen << (x.platz.ohnePlatz() ? QString() : platzBereich(x.platz.von, x.platz.bis)) << q(p->name) << q(p->verein);
        for (const Serienzelle &c : x.zellen)
            r.zellen << q(serienzellenText(c));
        r.zellen << QString::number(x.summe);
        t.zeilen << r;
    }
    t.hinweise << l("Je Turnier Platz / Punkte. In Klammern: zählt nicht, weil bessere Wertungen vorliegen. D = disqualifiziert.")
               << l("Es zählen die besten %1 Qualifikationsturniere, das Abschlussturnier doppelt.").arg(e.gewertet);
    d.abschnitte << t;

    if (!e.hinweise.empty()) {
        Abschnitt h;
        h.ueberschrift = tx("Hinweise");
        for (const std::string &s : e.hinweise)
            h.hinweise << kernsatz(q(s));
        d.abschnitte << h;
    }
    Abschnitt w;
    w.ueberschrift = l("Turniere der Serie");
    w.zusammenhalten = true;
    w.spalten = {{tx("Nr."), 1.2}, {tx("Datum"), 1.2}, {l("Ort"), 2.4}, {l("Turnier"), 4.5}, {l("Quelle"), 2.4}};
    nr = 0;
    for (const Serienturnier &x : z.turniere)
        w.zeilen.append({{x.abschluss ? l("Abschluss") : QString::number(++nr), datum(x.datum), q(x.ort), bezeichnung(q(x.titel)),
                          x.vonHand() ? l("von Hand ergänzt") : l("Veranstaltungsdatei")}});
    d.abschnitte << w;
    return d;
}

} // namespace tz
