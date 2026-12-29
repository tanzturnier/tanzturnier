// Punkte, Platzierung und Aufstieg nach einem Turnier zum Eintragen ins Startbuch (kern/startbuchpunkte.h).
#include "druck.h"
#include "intern.h"

#include "kern/qsatz.h"
#include "kern/stammdaten.h"
#include "kern/startbuchpunkte.h"

namespace tz {

using namespace druckintern;

Dokument druckintern::startbuchpunkte(const Veranstaltung &v, int ti)
{
    Dokument d = kopf(v, ti, Liste::Startbuchpunkte);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
    const Startbuchergebnis e = startbuchergebnis(v, t);
    if (!e.grund.empty()) {
        d.fehler = kernsatz(q(e.grund));
        return d;
    }
    const Startbuchregel &regel = *startbuchregel(v, t);
    const bool buch = mitStartbuch(regel, t);
    const auto zahl = [](int n) { return n < 0 ? QStringLiteral("–") : QString::number(n); };
    Abschnitt a;
    a.spalten = {{tx("Platz"), 1, false, true}, {tx("Nr."), 0.8, true}, {tx("Paar"), 5}, {tx("geschlagen"), 1.4, false, true},
                 {tx("Punkte"), 1.2, false, true}, {tx("Platzierung"), 1.5, false, true}};
    if (buch) {
        a.spalten << Spalte{tx("Punkte neu"), 1.4, false, true} << Spalte{tx("Platzierungen neu"), 1.8, false, true} << Spalte{tx("Vermerk"), 4.5};
    } else {
        a.spalten << Spalte{tx("Vermerk"), 4.5};
    }
    for (const Startbuchzeile &z : e.zeilen) {
        const Starter *s = findeStarter(v, z.starterId);
        QStringList zellen{platzBereich(z.platz.von, z.platz.bis), QString::number(z.startnummer), s ? paar(*s) : QString(),
                           QString::number(z.geschlagen), QString::number(z.punkte), z.platzierung ? tx("ja") : QStringLiteral("–")};
        if (z.platz.ohnePlatz())
            zellen[0] = zellen[3] = QStringLiteral("–");
        if (buch)
            zellen << zahl(z.punkteNachher()) << zahl(z.platzierungenNachher());
        zellen << kernsatz(q(z.hinweis));
        a.zeilen.append({zellen});
    }
    a.hinweise << tx("Punkte: %1 je geschlagenem, nicht platzgleichem Paar, höchstens %2; für vordere Plätze gelten Mindestpunkte. Der höhere Wert zählt.")
                      .arg(e.jeGeschlagenes)
                      .arg(e.hoechstens);
    a.hinweise << tx("Platzierung: Teilnahme am Finale und mindestens %1 % von %2 Teilnehmern geschlagen.").arg(regel.platzierungAbProzent).arg(e.teilnehmer);
    if (!buch)
        a.hinweise << tx("In dieser Altersgruppe wird kein Startbuch geführt.");
    else if (!e.naechsteKlasse.empty())
        a.hinweise << tx("Aufstieg in die %1-Klasse: %2. Er gilt sofort.").arg(q(e.naechsteKlasse), kernsatz(q(startbuchgrenzenText(regel))));
    if (buch)
        a.hinweise << tx("„Neu“ rechnet mit dem Stand, der beim Check-in aus dem Startbuch eingetragen wurde, und mit früheren Turnieren dieser "
                         "Veranstaltung. Bei Abweichungen gilt die offizielle Rangliste.");
    d.abschnitte << a;
    d.querformat = buch;
    return d;
}

} // namespace tz
