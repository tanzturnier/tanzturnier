// Aufstieg durch Beschluss (TSO 2027 D 5.5.6, F I 7.2.4, F III 76.2.4;
// TSO 2026 F I 7.2.3, F III 76.2.3; 2026-12-20).
//
// Regel (in eigenen Worten):
//  - Landesmeisterschaft der A-Klasse: die ersten drei Paare bzw. Solisten /
//    Synchro Duos können nach Beschluss des LTV aufsteigen.
//  - Landesmeisterschaft der D-, C- und B-Klasse: Endrundenteilnehmer können
//    nach Beschluss des LTV aufsteigen.
//  - Nur Paare: Deutschland-Cup Hauptgruppe A Standard/Latein, die Plätze 1
//    bis 3 müssen aufsteigen.
//  - Nur TSO 2027: wirksam mit der Verkündung; fehlt der Aufstieg im
//    übermittelten Endergebnis, gilt ersatzweise die Bestätigung durch den LTV
//    (F I 7.2.4.3/7.2.4.4, F III 76.2.4.2/76.2.4.3; Fundstelle
//    beschlussErsatzbestaetigung[Solo], unter 2026 leer → kein Hinweis darauf).
// Der Beisitzer beaufsichtigt die Eintragung über die Erfassungsmaske (D 5.5.6).
//
// Ob die Regel gilt, sagt die Regeldatei (Fundstellen aufstiegDurchBeschluss
// für Paare, aufstiegDurchBeschlussSolo für Solo/Synchro Duo). Festlegungen,
// wo die TSO schweigt (konservativ: im Zweifel gesperrt, weil der LTV einen
// fehlenden Eintrag bestätigen kann, ein falscher Eintrag aber an die ESV ginge):
//  AdB1 Geteilter Platz über die Grenze (z. B. 3.–4. bei LM A/DC): erfassbar,
//     die Oberfläche fragt nach. Rückmeldung Johannes Koch vom 30.12.2026: Bei der
//     LM entscheidet der LTV nach eigenen Regeln, beim DC sollten beide aufsteigen
//     (sie zählen dort zu den Pflichtaufstiegen).
//  AdB2 In der Endrunde disqualifizierte Paare (ohne Platz): nicht erfassbar.
//  AdB3 Nur Hauptgruppe (nicht Hauptgruppe II) zählt als „Hauptgruppe“ beim DC.
//  AdB4 Wettbewerbsarten: Einzel/Paar (leer = Einzel) nach F I; „Solo…“
//     (Solo, SoloMaennlich, SoloWeiblich) und „Duo“/„Synchro Duo“ nach F III.
//     Andere (Formation, Mannschaft, Small Group) gesperrt.
//  AdB5 „Übermittelt“ kennt das Programm nicht (es speichert die ESV-Datei nur).
//     Nach dem Speichern der ESV-Datei fragt die Oberfläche, ob schon
//     hochgeladen wurde; eine Änderung setzt den Merker „ESV-Datei erstellt“
//     zurück (die Datei muss neu gespeichert werden). Nach dem Abschluss nur
//     über „Turnier wieder öffnen“.
//  AdB6 DC-Pflicht (7.2.4.2): kein automatischer Eintrag; fehlende Einträge
//     sind ein Hinweis (Maske, ESV-Prüfung), keine Abschlusssperre.
//  AdB7 Gemeinsame LM (F I 4.7.6.3, F III 73.3.5.3; 2026-12-31): Es zählt der Platz
//     im eigenen Landesverband. Gemeinsam ist eine LM, wenn Starter aus mehreren
//     Landesverbänden gemeldet sind; ein Kennzeichen dafür gibt es nicht. Starter ohne
//     Landesverband zählen bei jedem mit, für sie selbst gilt der Gesamtplatz.
//  AdB8 Gemeinsam getanzte Turniere (F I 6.1/6.2, 7.1.10; R3-DTV-3): Form, Klasse und Platz zählen nach dem
//     Turnier, für das das Paar gemeldet ist. Endrundenteilnehmer ist, wer in der gemeinsamen Endrunde tanzte.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace tz {

struct Beschlussrahmen {
    bool erlaubt = false;
    bool pflicht = false;   // DC Hgr A (7.2.4.2): Plätze 1–3 müssen aufsteigen
    int bisPlatz = 0;       // 3 bei LM A und DC; 0 = alle Endrundenteilnehmer
    std::string fundstelle; // "TSO F I 7.2.4" bzw. leer
    std::string ersatzbestaetigung; // "TSO F I 7.2.4.4" (nur 2027) bzw. leer
    std::string text;       // gesperrt: Grund; erlaubt: wer erfasst werden kann
};
// Ob und für wen das Turnier einen Aufstieg durch Beschluss zulässt
// (unabhängig vom Ergebnis).
Beschlussrahmen beschlussrahmen(const Turnier &t, const Regelwerk &regeln);
// Dasselbe mit den gemeinsam getanzten Turnieren: erlaubt, sobald eines davon es zulässt (AdB8).
Beschlussrahmen beschlussrahmen(const Veranstaltung &v, const Turnier &t);

// Was die Prüfung aus der Veranstaltung braucht.
struct Beschlussangaben {
    std::vector<int> ohneAufstieg; // Equality-Paare (TSO 2027 Anhang 8; kern/equality.h startnummernOhneAufstieg): nie zulässig
    std::map<int, std::string> ltv; // nur bei gemeinsamer LM (AdB7): Startnummer → Landesverband
    // Nur bei gemeinsam getanzten Turnieren (AdB8): Startnummer → was im eigenen Turnier gilt.
    struct Eigenes {
        int turnierId = 0;
        Beschlussrahmen rahmen;
        Platzbereich platz;
        bool lautGesamt = false; // Platz laut Gesamtergebnis (F I 7.1.10.x.1): Die Paare des Partners zählen mit
        // leer = ohne Platz im Teilergebnis
    };
    std::map<int, Eigenes> eigenes;
    Beschlussangaben(std::vector<int> ohne = {}) : ohneAufstieg(std::move(ohne)) {}
};
Beschlussangaben beschlussangaben(const Veranstaltung &v, const Turnier &t);
// Platz, der für die Grenze zählt: bei gemeinsamer LM der im eigenen Landesverband, sonst der des Ergebnisses.
Platzbereich beschlussplatz(const Gesamtergebnis &g, int startnummer, const Beschlussangaben &a);

// Grund, warum für das Paar kein Aufstieg durch Beschluss erfasst werden
// kann; leer = zulässig. Verlangt eine auswertbare Endrunde.
std::string beschlussUnzulaessig(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g,
                                 int startnummer, const Beschlussangaben &angaben = {});
// Startnummern, für die ein Beschluss zulässig ist (Reihenfolge des Ergebnisses).
std::vector<int> beschlussKandidaten(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g,
                                     const Beschlussangaben &angaben = {});
// Die davon, die einen Platz über die Grenze hinaus teilen (3.–4. bei LM A und DC): vor dem Eintrag
// nachfragen (AdB1). Leer ohne Grenze.
std::vector<int> beschlussGeteilterGrenzplatz(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g,
                                              const Beschlussangaben &angaben = {});

enum class Beschlusssperre {
    Frei,
    EsvDateiErstellt, // Rückfrage: schon hochgeladen? (AdB5)
    Abgeschlossen,    // nur nach „Turnier wieder öffnen“
};
Beschlusssperre beschlusssperre(const Turnier &t);

// Erfasst den Beschluss (Vermerk „Aufstieg durch Beschluss“ für den
// Turnierbericht). Fehlertext oder leer. Setzt `ablauf.esvErstellt` zurück.
std::string setzeAufstiegDurchBeschluss(Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g,
                                        int startnummer, const std::string &bemerkung,
                                        const std::string &zeitpunkt, const Beschlussangaben &angaben = {});
// Nimmt den Beschluss zurück (Vermerk). Fehlertext oder leer.
std::string nimmAufstiegDurchBeschlussZurueck(Turnier &t, int startnummer, const std::string &zeitpunkt);

// DC Hgr A: Startnummern auf Platz 1–3 ohne erfassten Beschluss (7.2.4.2).
std::vector<int> fehlendePflichtaufstiege(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g,
                                          const Beschlussangaben &angaben = {});

// ESV-Feld `aufstieg`: 2, wenn ein erfasster Beschluss weiterhin zulässig ist,
// sonst 0. Ist ein erfasster Beschluss nicht (mehr) zulässig, steht der Grund
// in `befund`.
int esvAufstieg(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g, int startnummer,
                std::string *befund = nullptr, const Beschlussangaben &angaben = {});

// Erfasst und weiterhin zulässig: nur dann steht der Vermerk in Ergebnisliste,
// Startliste mit Ergebnis und HTML (gleich esvAufstieg == 2).
bool beschlussWirksam(const Turnier &t, const Regelwerk &regeln, const Gesamtergebnis &g, int startnummer,
                      const Beschlussangaben &angaben = {});

} // namespace tz
