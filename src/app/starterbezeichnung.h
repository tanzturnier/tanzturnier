// Starterbezeichnung in turnierbezogenen Texten der Oberfläche (Regel-Engine
// Schritt 8, Entwurf 5.3): feste Texte mit „Paar/Paare“ gehen durch die
// zentrale Abfrage der Wettbewerbsart (kern/engine.h). Bei „Paar/Paare“
// (Einzel, Schema 1) bleibt der Text unverändert. Auf englischer Oberfläche
// ersetzt sie „couple/couples“; im Satz klein („8 formations“). Nur auf
// feste Texte vor `.arg()` anwenden, nie auf Daten (Namen, Vereine).
#pragma once

#include "sprache.h"

#include "kern/engine.h"
#include "kern/regelfassung.h"

#include <QString>

#include <vector>

namespace tz {

inline QString mitBezeichnung(const QString &text, Starterbezeichnung b)
{
    if (aktiveSprache() == Oberflaechensprache::Deutsch)
        return QString::fromStdString(mitStarterbezeichnung(text.toStdString(), b, false));
    auto klein = [](std::string &wort) {
        if (!wort.empty() && wort[0] >= 'A' && wort[0] <= 'Z')
            wort[0] = static_cast<char>(wort[0] - 'A' + 'a');
    };
    klein(b.einzahlEnglisch);
    klein(b.mehrzahlEnglisch);
    return QString::fromStdString(mitStarterbezeichnung(text.toStdString(), b, true));
}

inline QString starterText(const Veranstaltung &v, const Turnier &t, const QString &text)
{
    const Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(v, t));
    if (b.standard())
        return text;
    return mitBezeichnung(text, b);
}

// Fertiger, schon übersetzter Satz des Kerns: Fundstellen der Art und „Paare“ in
// der Mehrzahl. Nur bei Arten mit eigenen Fundstellen (Solo und Synchro Duo
// Standard/Latein); sonst unverändert.
inline QString regelText(const Veranstaltung &v, const Turnier &t, const QString &text)
{
    Starterbezeichnung b = starterbezeichnung(t, regelnDesTurniers(v, t));
    if (b.fundstellenErsatz.empty() && !b.taf)
        return text;
    b.nurMehrzahl = true;
    return mitBezeichnung(text, b);
}

// Gilt für das Turnier eine andere Bezeichnung als „Paar/Paare“? Dann nehmen
// Sätze mit Artikel oder Genus („das Paar“, „des Paares“) eine neutrale Fassung
// (meist in der Mehrzahl); bei Einzel bleibt der bisherige Satz.
inline bool starterAbweichend(const Veranstaltung &v, const Turnier &t)
{
    return starterbezeichnung(t, regelnDesTurniers(v, t)).eigeneWoerter();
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
    return mitBezeichnung(text, b);
}

} // namespace tz
