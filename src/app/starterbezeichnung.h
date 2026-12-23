// Starterbezeichnung in turnierbezogenen Texten der Oberfläche (Regel-Engine
// Schritt 8, Entwurf 5.3): feste Texte mit „Paar/Paare“ gehen durch die
// zentrale Abfrage der Wettbewerbsart (kern/engine.h). Bei „Paar/Paare“
// (Einzel, Schema 1) bleibt der Text unverändert. Die Oberfläche ist deutsch
// (kein QTranslator für eigene Texte), daher ohne englische Formen. Nur auf
// feste Texte vor `.arg()` anwenden, nie auf Daten (Namen, Vereine).
#pragma once

#include "kern/engine.h"
#include "kern/regelfassung.h"

#include <QString>

#include <vector>

namespace tz {

inline QString starterText(const Veranstaltung &v, const Turnier &t, const QString &text)
{
    const Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(v, t));
    if (b.standard())
        return text;
    return QString::fromStdString(mitStarterbezeichnung(text.toStdString(), b, false));
}

// Gilt für das Turnier eine andere Bezeichnung als „Paar/Paare“? Dann nehmen
// Sätze mit Artikel oder Genus („das Paar“, „des Paares“) eine neutrale Fassung
// (meist in der Mehrzahl); bei Einzel bleibt der bisherige Satz.
inline bool starterAbweichend(const Veranstaltung &v, const Turnier &t)
{
    return !starterbezeichnung(t, regelnDesTurniers(v, t)).standard();
}

// Gemeinsame Bezeichnung mehrerer Turniere (Check-in über Tag/Veranstaltung):
// nur wenn alle genannten Turniere dieselbe abweichende Bezeichnung tragen,
// sonst der Text unverändert („Paar“).
inline QString starterTextGemeinsam(const Veranstaltung &v, const std::vector<const Turnier *> &turniere,
                                    const QString &text)
{
    if (turniere.empty())
        return text;
    const Starterbezeichnung b = starterbezeichnung(*turniere.front(), regelnDesTurniers(v, *turniere.front()));
    if (b.standard())
        return text;
    for (const Turnier *t : turniere) {
        const Starterbezeichnung c = starterbezeichnung(*t, regelnDesTurniers(v, *t));
        if (c.einzahl != b.einzahl || c.mehrzahl != b.mehrzahl)
            return text;
    }
    return QString::fromStdString(mitStarterbezeichnung(text.toStdString(), b, false));
}

} // namespace tz
