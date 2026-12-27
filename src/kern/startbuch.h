// Startbuch-Kontrolle beim Check-in: je Sektion (Standard / Latein, soweit für
// die gemeldeten Turniere des Bereichs relevant) die gemeldete Klasse, der
// vorliegende Buchstand (Starter::startbuch, so wie geliefert) und die
// Aufstiegsgrenze. Nichts wird fortgeschrieben oder neu berechnet; die
// Kontrolle zeigt nur, was vorliegt, mit Quelle und Stand.
//
// Aufstiegsgrenze: aus der Aufstiegstabelle, die das Regelwerk des Turniers
// nennt (regelnDesTurniers → Regelschalter::aufstiegstabelle), solange die
// Tabelle für den Turniertag gilt; sonst die Grenze, die die Quelle des
// Buchstands mitliefert; sonst keine.
//
// Hinweise sind nur Anzeige: Sie verhindern das Einchecken nicht, und beim
// Speichern wird nicht nachgefragt; die Entscheidung liegt bei der Turnierleitung.
#pragma once

#include "kern/aufstieg.h"
#include "kern/checkin.h"

#include <functional>
#include <string>
#include <vector>

namespace tz {

// Aufsteigend nach Dringlichkeit.
enum class Startbuchhinweis { Keiner, AufstiegErfuellt, KlasseWeichtAb, KeineDaten };
// „Keine Buchdaten vorhanden – Startbuch vorlegen lassen.“ usw.; leer bei Keiner.
const char *startbuchhinweisText(Startbuchhinweis h);

struct Startbuchsektion {
    std::string turnierart;          // "Standard" / "Latein"
    std::vector<int> turniere;       // gemeldete Turniere des Bereichs in dieser Sektion
    std::string gemeldeteKlasse;     // Klasse der Turniere (regulär gemeldet), mehrere mit „/“
    bool daten = false;              // ein Buchstand liegt vor
    Startbuchstand stand;            // nur bei `daten`
    int grenzePunkte = -1;           // -1 = keine Grenze bekannt
    int grenzePlatzierungen = -1;
    int grenzeBisPlatz = 0;
    std::string grenzeQuelle;        // woher die Grenze stammt (Anzeige)
    Startbuchhinweis hinweis = Startbuchhinweis::Keiner;
};

struct Startbuchpruefung {
    // Leer: keine gemeldeten Turniere mit Startbuch-Bezug im Bereich – Bereich ausblenden.
    std::vector<Startbuchsektion> sektionen;
    Startbuchhinweis dringendster = Startbuchhinweis::Keiner;
};

// Liefert die geladene Aufstiegstabelle zum Dateinamen aus dem Regelwerk
// (z. B. "dtv-aufstieg.json"), nullptr wenn keine vorliegt.
using Aufstiegstabellenwahl = std::function<const Aufstiegstabelle *(const std::string &datei)>;

// Startbuch-Bezug: DTV-Turnier, Turnierart Standard oder Latein, bekannte
// Startgruppe, Klasse angegeben, kein Breitensport/keine Formation. WDSF,
// Breitensport und Formationen haben keinen.
bool hatStartbuchbezug(const Veranstaltung &v, const Turnier &t);
// Tanzt das Turnier die Klasse aus dem Startbuch? Auch in einer zusammen
// durchgeführten („B“ in „B/A/S“, TSO F III 71.6, 71.7), wenn das Regelwerk sie führt.
bool klasseGehoertZum(const Veranstaltung &v, const Turnier &t, const std::string &startklasse);

Startbuchpruefung pruefeStartbuch(const Veranstaltung &v, const Checkinbereich &b, int starterId,
                                  const Aufstiegstabellenwahl &tabelle = {});

// Paare des Turniers, deren Startbuch in dieser Turnierart eine andere Klasse nennt
// (Startnummern aufsteigend; docs/anforderungen-dtv.md 2.7, additiv 2026-12-26). Ohne
// Abgemeldete und Fehlende, ohne mittanzende Sieger und Aufsteiger, ohne Paare ohne Buchdaten.
std::vector<int> abweichendeKlassen(const Veranstaltung &v, const Turnier &t);

} // namespace tz
