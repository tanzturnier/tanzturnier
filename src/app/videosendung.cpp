#include "videosendung.h"

#include "kern/stammdaten.h"

#include <algorithm>
#include <cstddef>

namespace tz {

namespace {

// Unabhängig vom Turnier; bei der Pause bestimmt es nur die Sprache.
bool ohneTurnier(Videobild b)
{
    return b == Videobild::Nichts || b == Videobild::Infotext || b == Videobild::Uhr || b == Videobild::Pause;
}

// Entscheidungen und Auslosung nicht vor den Augen der Zuschauer umschreiben: nach einer
// Korrektur wegnehmen, der Bediener prüft und sendet neu.
bool istEntscheidung(Videobild b)
{
    return verraetErgebnis(b) || b == Videobild::Zwischenstand || b == Videobild::Tanzpunkte || b == Videobild::Qualifizierte
        || b == Videobild::Ausgeschiedene || b == Videobild::Einteilung;
}

// Der Platz gilt für den Augenblick des Aufdeckens. Kommt danach das nächste Paar
// in die Wertung, bleibt er stehen; ändern sich die eigenen Punkte, geht alles weg.
Sendeurteil punkteurteil(const Videoszene &alt, const Videoszene &neu)
{
    Videoszene jetzt = neu;
    if (!alt.zeilen.isEmpty() && !jetzt.zeilen.isEmpty() && !alt.zeilen.last().rechtsUnten.isEmpty()) // „1 von 3“
        jetzt.zeilen.last() = alt.zeilen.last();
    // Offene Wertung: Mit der letzten Formation kommt der Platz als weiteres Feld dazu.
    if (!alt.zeilen.isEmpty() && alt.zeilen.last().rechts.isEmpty())
        jetzt.seiten = alt.seiten;
    if (!(jetzt == alt))
        return Sendeurteil::PunkteGeaendert;
    return neu.seiten > alt.seiten ? Sendeurteil::PlatzDa : Sendeurteil::Bleibt;
}

Sendeurteil urteil(const Veranstaltung &v, const Sendestand &s, int turnier, const Videoszene &neu)
{
    const Videobild b = s.wahl.bild;
    if (neu.form == Videoform::Leer)
        return Sendeurteil::NichtDarstellbar;
    if (b == Videobild::Paar || b == Videobild::KissAndCry) {
        const Starter *st = starterMitNummer(v, v.turniere[static_cast<std::size_t>(turnier)], s.wahl.startnummer);
        if (!st || st->id != s.starterId)
            return Sendeurteil::AndererStarter;
    }
    if (b == Videobild::KissAndCry)
        return punkteurteil(s.szene, neu);
    return istEntscheidung(b) && !(neu == s.szene) ? Sendeurteil::DatenGeaendert : Sendeurteil::Aktualisiert;
}

} // namespace

Sendepruefung pruefeSendestand(const Veranstaltung &v, const Sendestand &s)
{
    Sendepruefung p;
    p.turnier = s.wahl.turnier;
    if (ohneTurnier(s.wahl.bild) && s.wahl.bild != Videobild::Pause)
        return p;
    if (s.turnierId != 0) {
        const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [&s](const Turnier &t) { return t.id == s.turnierId; });
        if (it != v.turniere.end())
            p.turnier = static_cast<int>(it - v.turniere.begin());
        else if (!ohneTurnier(s.wahl.bild))
            p.urteil = Sendeurteil::TurnierWeg;
    }
    if (ohneTurnier(s.wahl.bild) || p.urteil == Sendeurteil::TurnierWeg)
        return p;
    Videowahl w = s.wahl;
    w.turnier = p.turnier;
    p.szene = baueVideoszene(v, w);
    p.urteil = urteil(v, s, p.turnier, p.szene);
    return p;
}

bool gleicheSendung(Videobild bild, const Videowahl &a, const Videowahl &b)
{
    if (a.bild != bild || a.turnier != b.turnier || a.runde != b.runde)
        return false;
    switch (bild) {
    case Videobild::Tanz: return a.tanz == b.tanz;
    case Videobild::Einteilung: return a.tanz == b.tanz && a.gruppe == b.gruppe;
    case Videobild::Paar: return a.startnummer == b.startnummer;
    case Videobild::Tanzpunkte: return a.tanz == b.tanz;
    case Videobild::KissAndCry: return a.startnummer == b.startnummer && a.tanz == b.tanz;
    case Videobild::Offizieller: return a.offizieller == b.offizieller;
    case Videobild::Siegerehrung: return a.platz == b.platz;
    default: return true;
    }
}

} // namespace tz
