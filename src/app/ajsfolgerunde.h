// Wer nach einer absolut gewerteten Runde weiterkommt: welche Zahlen die Regeln zulassen, was die Chairperson
// entscheiden muss, welche Runde folgt und was im Turnierbericht steht. Ohne Oberfläche.
#pragma once

#include "kern/ajs.h"
#include "kern/formation.h"
#include "kern/modell.h"

#include <string>

namespace tz {

class AjsFolgerunde {
public:
    enum class Lage {
        Klar,        // die verlangte Zahl geht auf
        Abwaegung,   // Hälfte und Höchstzahl gehen nicht zusammen: Die Chairperson entscheidet
        AlleWeiter,  // WDSF (HB 3.11, Rules E.8.1.2): alle Gleichstehenden kommen weiter
        Gleichstand, // vor dem Finale: alle Gleichstehenden oder keines
    };
    AjsFolgerunde(const Turnier &t, int runde, const Regelwerk &regelwerk, const AjsAuswertung &e, int anzahl);

    Lage lage() const;
    const AjsAuswahl &auswahl() const { return m_w; }
    const Punkteschnittabwaegung &abwaegung() const { return m_abwaegung; }
    // Beim Gleichstand: Zahl mit allen und ohne die Gleichstehenden, 0 = lässt die Regel nicht zu
    const Punkteschnittwahl &wahl() const { return m_wahl; }
    // -1 = fragen, 0 = keines, 1 = alle; berichtigt, was nicht geht. Geht beides nicht, lehnt das Anlegen mit Grund ab.
    int antwort(int gewuenscht) const;
    Rundenart rundenart(int paare) const;

    std::string vermerkAbwaegung(int paare, const std::string &grund) const;
    static std::string vermerkAlleWeiter(int paare);
    static std::string vermerkGleichstand(int paare, bool alle);

private:
    const Regelwerk &m_regelwerk;
    bool m_eigener;  // eigener Ablauf (Formation): welche Runde folgt, sagt der Ablauf, nicht die Zahl
    bool m_zumFinale = false;
    AjsAuswahl m_w;
    Punkteschnittabwaegung m_abwaegung;
    Punkteschnittwahl m_wahl;
};

// So viele der Setzliste tanzen weiter (Crew-Battle: Platz 3 und 4 auch noch).
int redanceGrenze(const Turnier &t, int runde, const Regelwerk &regelwerk, int weiter);

} // namespace tz
