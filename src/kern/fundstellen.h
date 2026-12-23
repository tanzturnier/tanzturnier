// Fundstellen je Regelwerksfassung (2026-12-19).
//
// Sichtbare Texte (Abschlussliste, Hinweise, Listen, Turnierbericht, HTML)
// nennen die Nummer der Fassung, nach der das Turnier läuft. Die Nummern
// stehen in der Regeldatei (Feld `fundstellen`, Schlüssel siehe
// fundstellenSchluessel); hier steht nur die Liste der Schlüssel.
//
// Leerer Text = die Regel gibt es in dieser Fassung nicht (z. B. die Zahl der
// geschlagenen Teilnehmenden, C 16.2.2, erst ab TSO 2027). Dann darf ein Text
// sie nicht als Pflicht ausgeben.
#pragma once

#include "kern/regelwerk.h"

#include <string>
#include <vector>

namespace tz {

enum class Fundstelle {
    QualifizierteBekanntgeben,   // 2027 C 16.2.1   · 2026 C 17.3
    ErgebnisAusgeschiedene,      // 2027 C 16.2.2   · 2026 C 16.1
    GeschlageneTeilnehmende,     // 2027 C 16.2.2   · 2026 –
    Turnierbericht,              // 2027 C 16.3.2   · 2026 C 16.2
    WertungszettelEinsenden,     // 2027 C 16.6.1   · 2026 C 16.3.1
    Disqualifikation,            // C 19.1 (beide)
    DisqualifikationBegruendung, // C 19.2 (beide)
    StichrundePflicht,           // 2027 F I 6.5.6.1 · 2026 F I 6.5.5.1
    StichrundeAlleTaenze,        // 2027 F I 6.5.6.2 · 2026 F I 6.5.5.2
    StichrundeGeteilt,           // 2027 F I 6.5.6.3 · 2026 F I 6.5.5.3
    GeneralLookPause,            // 2027 F I 6.5.5   · 2026 F I 6.5.4.6
    PauseZwischenRunden,         // F I 6.5.1.4 (beide)
    GleichstandPlatzEins,        // Anhang 2 Regel 11 (beide)
    VerwarnungSchrittbegrenzung, // 2027 F I 10.2.2 · 2026 F I 10.2.1
    DisqualifikationSchritt,     // 2027 F I 10.2.3/10.2.4 · 2026 F I 10.2.2
    ZweiteVerwarnungSchritt,     // 2027 F I 10.2.3 · 2026 F I 10.2.2/10.2.3
    ErsatzBeiTurnierbeginn,      // D 4.4 (beide)
    ErsatzDurchChairperson,      // D 6.2 (beide)
    ChairpersonVermerk,          // D 6.1 (beide)
    KeinAustauschWertungsrichter,// D 8.2 (beide)
    GenehmigungWrZahl,           // D 8.1.8 (beide)
    WertungsrichterZahl,         // D 8.1 (beide)
    // Aufstieg durch Beschluss (kern/beschluss.h). Optionale Schlüssel: fehlt
    // einer in einer Regeldatei (WDSF, ältere eigene/eingebettete Fassungen),
    // gibt es die Erfassung bzw. den Hinweis dort nicht.
    AufstiegDurchBeschluss,          // Paare: 2027 F I 7.2.4 (mit D 5.5.6) · 2026 F I 7.2.3
    AufstiegDurchBeschlussSolo,      // Solo/Synchro Duo: 2027 F III 76.2.4 · 2026 F III 76.2.3
    BeschlussErsatzbestaetigung,     // LTV-Bestätigung, wenn nicht übermittelt: 2027 F I 7.2.4.4 · 2026 –
    BeschlussErsatzbestaetigungSolo, // 2027 F III 76.2.4.3 · 2026 –
};

// Schlüssel in der Regeldatei, z. B. "turnierbericht".
const char *fundstellenSchluessel(Fundstelle f);
// Muss der Schlüssel in jeder Regeldatei stehen? (nein nur für später
// ergänzte Schlüssel, damit vorhandene Dateien gültig bleiben)
bool fundstellePflicht(Fundstelle f);
// Alle Schlüssel (für die Prüfung der Regeldatei).
const std::vector<Fundstelle> &alleFundstellen();

// Fundstelle ohne Präfix (z. B. "C 16.2.2"); leer, wenn es die Regel in der
// Fassung nicht gibt oder das Regelwerk fehlt.
std::string fundstelle(const Regelwerk &r, Fundstelle f);
// Mit Präfix der Fassung: "TSO C 16.2.2" bzw. leer.
std::string tsoFundstelle(const Regelwerk &r, Fundstelle f);
// Gilt die Regel in der Fassung (Fundstelle nicht leer)?
bool regelGilt(const Regelwerk &r, Fundstelle f);
// Fassungen mit Zeiger (z. B. in Ergebnisstrukturen); nullptr = leer.
std::string fundstelle(const Regelwerk *r, Fundstelle f);

// Legende zur Spalte „Geschl.“: Pflicht mit Fundstelle, wenn die Fassung die
// Angabe verlangt (Schalter geschlageneAusweisen); sonst Angabe des Programms.
std::string geschlagenHinweis(const Regelwerk &r);

} // namespace tz
