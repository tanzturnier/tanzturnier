// Prüfliste „Turnier abschlussfähig" für ein Einzelturnier mit Papierwertung
// ohne ESV-Übertragung. Reine Funktion: aus einfachen Ja/Nein- und
// Zählangaben, die die Oberfläche aus dem Turnier zusammenträgt, eine Liste
// offener Punkte mit TSO-Fundstelle. Leer = abschlussfähig.
#pragma once

#include "kern/regelwerk.h"

#include <string>
#include <vector>

namespace tz {

struct Rundenstand {
    std::string bezeichnung;              // z. B. "Vorrunde", "Endrunde"
    bool endrunde = false;
    bool wertungenVollstaendig = false;   // alle Felder eingegeben
    // Blockierende Eingabefehler, z. B. aus pruefeEndrunde. Abweichende Kreuzzahl
    // (pruefeKreuzzahl) gehört nicht hierher: die Papierwertung gilt wie abgegeben
    // (offene Frage F11).
    std::vector<std::string> pruefhinweise;
    bool naechsteRundeFestgelegt = true;  // nur Kreuzrunden (D 4.5)
    bool qualifizierteBekanntgegeben = true; // C 16.2.1 / D 4.5.4 (nur Kreuzrunden)
    bool ausgeschiedeneAusgehaengt = true;   // C 16.2.2 (nach jeder Runde)
};

struct Abschlusslage {
    const Regelwerk *regeln = nullptr; // Regelwerk des Turniers (Fundstellen); nullptr = ohne Fundstellen
    std::vector<Rundenstand> runden;
    // Turnierleitung (D 2.1) und Wertungsgericht (D 8)
    bool turnierleiterBenannt = false;
    bool beisitzerBenannt = false;
    bool beisitzerIstTurnierleiter = false; // nurTurnierleiterAlsBeisitzer
    bool chairpersonBenannt = false; // nur WDSF: dort statt Turnierleiter und Beisitzer
    std::vector<std::string> wertungsgerichtFehler; // Fehler aus pruefeWertungsgericht, Klartext
    std::vector<std::string> wertungsgerichtHinweise; // Zahl nur wegen eines vermerkten Ausfalls anders: kein offener Punkt
    bool wertungsgerichtFest = false;     // Runden sind gewertet, das Gericht ist nicht mehr änderbar
    // Sonderfälle
    int stichrundenOffen = 0;             // F I 6.5.6.1
    int stichrundenWeiterGeteilt = 0;     // 6.5.6.3 – Entscheidung offen
    std::string partnermeldungen;         // kombiniert: partnermeldungenHinweis, leer = nichts liegen geblieben
    int ausfaelleUnvollstaendig = 0;      // pruefeAusfall nicht leer
    int disqualifikationenOhneBegruendung = 0; // C 19.2
    std::vector<int> liftOhneDisqualifikation; // Startnummern: Mehrheit erkannte Lift, nicht disqualifiziert (F I 6.7.2, G I 17.6)
    // Unterlagen
    bool turnierberichtErstellt = false;  // C 16.3.2
    int berichtspflichtigeVorfaelleOhneVermerk = 0; // C 16.3.2, C 19.2, C 12.5, D 11.8
    std::vector<std::string> feldAbweichend; // Runden, deren Feld nach einer Korrektur nicht mehr zur Runde davor passt
    std::vector<std::string> feldEntscheidet; // je Eintrag die Runde davor, in der entschieden wird
    bool entscheidungenBegruendet = true; // C 16.3.2: Entscheidungen des Turnierleiters mit Begründung
    bool ergebnislisteErstellt = false;
    bool aufstiegBerechnet = false;       // F I 7.1 (nur Turniere I. Ordnung relevant)
    bool ersterOrdnung = true;
    // D 7.2: Unterschriften nur bei papierhafter Durchführung. Im Normalfall werden
    // die Unterlagen in die ESV hochgeladen und dort von Turnierleiter und Beisitzer
    // digital signiert; dann ist die Unterschrift kein offener Punkt.
    bool papierhaft = false;
    bool unterschriftenTurnierleitung = false; // nur bei papierhaft geprüft
    // Ergebnis geht per ESV-Datei an den Verband (DTV); dort signieren TL und
    // Beisitzer digital. Nicht bei WDSF-Turnieren und nicht bei papierhafter Durchführung.
    bool esvNoetig = false;
    bool esvErstellt = false;
    bool esvAngenommen = false;      // die ESV hat das Ergebnis angenommen, nicht nur als Datei gespeichert
    bool wdsfUploadVeraltet = false; // zur WDSF hochgeladen, aber unvollständig oder seither geändert
    // Mitgetanzte Turniere (kern/kombiniert.h), deren eigene ESV-Datei noch fehlt.
    struct EsvPartner {
        int turnierId = 0;
        std::string titel;
    };
    std::vector<EsvPartner> esvPartnerOffen;
    bool wertungszettelZurEinsendung = false;  // C 16.6.1 (Einsendung binnen 3 Tagen)
    bool breitensport = false;            // nichts geht an die ESV oder den Verband
    bool datensicherung = false;          // keine TSO-Pflicht, Betriebsanforderung
};

// Was die Oberfläche zu einem offenen Punkt direkt anbieten kann. `Keine`:
// nur über die Ursache (Daten korrigieren) oder „Trotzdem abschließen“ mit
// Begründung zu erledigen.
enum class Abschlussaktion {
    Keine,
    Ergebnisliste,   // Ergebnisliste in der Vorschau erzeugen
    Turnierbericht,  // Turnierbericht in der Vorschau erzeugen
    Unterschriften,  // außerhalb erledigt: als unterschrieben vermerken (nur papierhaft)
    Wertungszettel,  // außerhalb erledigt: als bereitgelegt vermerken
    Wertungsgericht, // zur Zuteilung der Wertungsrichter (Fehler im Wertungsgericht)
    Turnierleitung,  // zu den Rollen des Turniers (Turnierleiter, Beisitzer, Chairperson, Supervisor)
    EsvDatei,        // ESV-Ergebnisdatei speichern (Dialog)
};

struct Abschlusspunkt {
    std::string text;
    Abschlussaktion aktion = Abschlussaktion::Keine;
    // Fehler oder Regelverstoß (Wertungsgericht, Eingabefehler, keine Endrunde):
    // Hindernisart Blockiert. Sonst normale Restarbeit (Unterlagen, Bereitlegen): Wartet.
    bool fehler = false;
    // false: im Programm nicht mehr zu beheben (Wertungsgericht nach gewerteten
    // Runden); bleibt nur der Abschluss mit Begründung, wenn die Eingabe stimmt.
    bool korrigierbar = true;
    int turnierId = 0; // EsvDatei: ein mitgetanztes Turnier; 0 = dieses
};

// Offene Punkte, je ein Satz mit Fundstelle und passender Aktion. Leer = abschlussfähig.
std::vector<Abschlusspunkt> offeneAbschlusspunkte(const Abschlusslage &lage);
// Nur die Sätze von offeneAbschlusspunkte.
std::vector<std::string> offenePunkteZumAbschluss(const Abschlusslage &lage);
// Bereits erledigte Punkte als positive Sätze (für die Anzeige unter den offenen).
std::vector<std::string> erledigteAbschlusspunkte(const Abschlusslage &lage);

} // namespace tz
