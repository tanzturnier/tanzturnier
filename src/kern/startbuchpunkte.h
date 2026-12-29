// Punkte, Platzierung und Aufstieg für das Startbuch nach einem Turnier, gerechnet nach der Startbuchregel der
// Wettbewerbsart in der Regeldatei (Startbuchregel in kern/regelwerk.h; TAF-Reglement F.2.8.8, F.2.8.14, F.2.8.15).
// Das Ergebnis ist eine Liste zum Eintragen; am Buchstand des Paares ändert das Programm nichts.
//
// - Geschlagen ist, wer einen schlechteren Platz hat; Platzgleiche, Disqualifizierte und nie Angetretene zählen nicht
//   (Annahme TAF-A9). Das eigene Paar zählt als Teilnehmer.
// - Geteilter Platz: Mindestpunkte des besseren Platzes (Annahme TAF-A14).
// - Bisheriger Stand: was beim Check-in aus dem Buch eingetragen ist, dazu die schon beendeten Turniere derselben
//   Veranstaltung in derselben Disziplin, Altersgruppe und Klasse.
#pragma once

#include "kern/aufstieg.h"
#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <string>
#include <vector>

namespace tz {

// Startbuchregel der Art, nullptr = keine (alle Arten von DTV und WDSF).
const Startbuchregel *startbuchregel(const Veranstaltung &v, const Turnier &t);
// Führt ein Paar in diesem Turnier überhaupt ein Startbuch (Junioren beim Discofox nicht)?
bool mitStartbuch(const Startbuchregel &r, const Turnier &t);
// Nächsthöhere Klasse nach der Regel, "" = keine.
std::string naechsteStartbuchklasse(const Startbuchregel &r, const std::string &klasse);
// Genügt der Stand für den Aufstieg? Eine der Grenzen reicht (F.2.8.15.3, Annahme TAF-A11). Unbekannt ohne Stand (< 0).
Dreiwert startbuchGrenzeErreicht(const Startbuchregel &r, int punkte, int platzierungen);
// „5 Platzierungen und 150 Punkte oder 400 Punkte“
std::string startbuchgrenzenText(const Startbuchregel &r);

// --- Beim Check-in ---------------------------------------------------------------
// Was aus dem vorgelegten Startbuch einzutragen ist: je Disziplin und Altersgruppe der gemeldeten Turniere eine Angabe.
struct Startbuchangabe {
    std::string art, startgruppe;
    std::vector<int> turniere;            // Indizes der Turniere
    std::string gemeldeteKlasse;          // mehrere mit „/“
    std::vector<std::string> klassen;     // zur Auswahl
    std::string startklasse;              // laut Buch, leer = noch nichts eingetragen
    int punkte = -1, platzierungen = -1;  // -1 = nicht eingetragen
    std::string hinweis;                  // Satz des Kerns, leer = nichts zu sagen
    bool operator==(const Startbuchangabe &) const = default;
};
std::vector<Startbuchangabe> startbuchangaben(const Veranstaltung &v, const std::vector<int> &turniere, int starterId);
// Trägt Klasse, Punkte und Platzierungen ein; ersetzt den bisherigen Eintrag derselben Disziplin und Altersgruppe.
// Leere Klasse löscht ihn.
void trageStartbuchEin(Starter &s, const Startbuchstand &b);
// Gehört der Stand zu einer Disziplin der Veranstaltung, die nach einer Startbuchregel gewertet wird?
bool mitStartbuchregel(const Veranstaltung &v, const Startbuchstand &b);
// Steht noch `vorher` im Buch (Klasse, Punkte, Platzierungen; leere Klasse = kein Eintrag) oder schon `neu`?
bool startbuchUnveraendert(const Starter &s, const Startbuchstand &vorher, const Startbuchstand &neu);

// Buchstand des Paares für Disziplin, Altersgruppe und Klasse des Turniers, nullptr = keiner eingetragen.
const Startbuchstand *startbuchstand(const Starter &s, const Turnier &t);

struct Startbuchzeile {
    int startnummer = 0;
    int starterId = 0;
    Platzbereich platz;
    int geschlagen = 0;
    int mindestpunkte = 0;
    int punkte = 0;            // das Höhere aus geschlagenen Paaren und Mindestpunkten
    bool platzierung = false;
    int punkteVorher = -1;     // -1 = kein Buchstand bekannt
    int platzierungenVorher = -1;
    int punkteNachher() const { return punkteVorher < 0 ? -1 : punkteVorher + punkte; }
    int platzierungenNachher() const { return platzierungenVorher < 0 ? -1 : platzierungenVorher + (platzierung ? 1 : 0); }
    Dreiwert aufstieg = Dreiwert::Unbekannt;
    bool direktaufstieg = false;
    std::string hinweis;       // Satz des Kerns
};

struct Startbuchergebnis {
    std::string grund;         // leer = gerechnet, sonst warum nicht
    int teilnehmer = 0;
    int jeGeschlagenes = 0, hoechstens = 0;
    std::string naechsteKlasse;
    std::vector<Startbuchzeile> zeilen; // in der Reihenfolge des Ergebnisses
};
Startbuchergebnis startbuchergebnis(const Veranstaltung &v, const Turnier &t);

// Stand des Paares samt der beendeten Turniere dieser Veranstaltung; punkte < 0 = nicht bekannt.
struct Startbuchsumme {
    int punkte = -1, platzierungen = -1;
    std::string aufgestiegenMit; // Titel des Turniers dieser Veranstaltung, das den Aufstieg brachte
};
Startbuchsumme startbuchsumme(const Veranstaltung &v, const Turnier &t, int starterId);

} // namespace tz
