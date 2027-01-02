// Startgeld: Soll je Meldung, Buchungen je Starter, Abrechnung.
// Reines C++ ohne Oberfläche (Modell: kern/modell.h, Turnier::startgeld,
// Meldung::gebuehr, Veranstaltung::zahlungen). Beträge immer in ganzen Cent.
//
// Festlegungen (2026-12-20):
// - Soll einer Meldung: abgemeldet → 0; befreit → 0; abweichend → fester
//   Betrag (ersetzt Gebühr und Zuschlag); sonst Gebühr des Turniers, bei
//   Meldestatus „nachgemeldet“ zuzüglich Nachmeldezuschlag. Die Anwesenheit
//   ändert das Soll nicht (wer gemeldet ist, schuldet das Startgeld; Erlass
//   über „befreit“).
// - Bezahlt wird je Starter (Summe seiner Buchungen, Rücknahmen negativ). Ein
//   Starter mit mehreren Meldungen zahlt die Summe.
// - „Bezahlt je Turnier“ ist eine feste Verteilung: Das Bezahlte eines
//   Starters füllt seine Meldungen in der Reihenfolge der Turnierliste der
//   Veranstaltung, jede bis zu ihrem Soll. Was danach übrig bleibt, ist
//   Überzahlung des Starters und keinem Turnier zugeordnet.
// - Offen je Starter = Soll − Bezahlt, nie negativ; Überzahlt = Bezahlt − Soll,
//   nie negativ. Gesamt: bezahlt = alle Buchungen (inkl. Überzahlung).
#pragma once

#include "kern/modell.h"

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace tz {

// Index des Turniers, dessen Startgeld die Meldung `m` aus v.turniere[turnier] schuldet: gemeinsam getanzt (F I 6.1)
// das Ursprungsturnier; fehlt es, das führende.
int startgeldturnier(const Veranstaltung &v, int turnier, const Meldung &m);
// Soll einer Meldung nach den Festlegungen oben; `t` ist das Turnier aus startgeldturnier().
Cent sollDerMeldung(const Turnier &t, const Meldung &m);
// Dasselbe mit angenommener Gebühr und angenommenem Zuschlag (Vorschau).
Cent sollDerMeldung(Cent startgeld, Cent zuschlag, const Meldung &m);

struct StartgeldMeldung {
    int turnier = 0;     // Index in Veranstaltung::turniere, dessen Startgeld gilt (startgeldturnier)
    int gemeldetIn = 0;  // Index des Turniers, in dem die Meldung steht; anders nur bei gemeinsam getanzten
    int startnummer = 0;
    Meldestatus status = Meldestatus::Regulaer;
    Gebuehrart art = Gebuehrart::Vorgabe;
    Cent soll = 0;
    Cent bezahlt = 0;    // zugeteilt nach der Verteilungsregel
    Cent offen = 0;
};

struct StartgeldStarter {
    int starterId = 0;
    std::vector<StartgeldMeldung> meldungen; // in Turnierreihenfolge, auch abgemeldete (Soll 0)
    Cent soll = 0;
    Cent bezahlt = 0;
    Cent offen = 0;
    Cent ueberzahlt = 0;
    int buchungen = 0;   // Anzahl Buchungen inkl. Rücknahmen
};

struct StartgeldTurnier {
    int turnier = 0;     // Index in Veranstaltung::turniere
    Cent soll = 0;
    Cent bezahlt = 0;    // Summe der zugeteilten Beträge
    Cent offen = 0;
    int meldungen = 0;          // nicht abgemeldete Meldungen
    int offeneMeldungen = 0;    // davon mit offenem Betrag
};

struct StartgeldSumme {
    Cent soll = 0;
    Cent bezahlt = 0;    // alle Buchungen (Kasse), inkl. Überzahlungen
    Cent offen = 0;
    Cent ueberzahlt = 0;
    Cent bar = 0;        // Buchungen nach Zahlart (Rücknahmen mit der Zahlart der Auszahlung)
    Cent ueberweisung = 0;
    Cent sonstige = 0;
    int starterMitOffen = 0;
};

struct StartgeldVerein {
    std::string verein; // Verein, ohne Verein die Nation; leer = keins von beiden oder gelöscht
    int starter = 0;
    Cent soll = 0;
    Cent bezahlt = 0;   // wie je Starter, also mit Überzahlungen
    Cent offen = 0;
};

struct Startgeldabrechnung {
    // Starter mit Soll > 0 oder mindestens einer Buchung, in der Reihenfolge der
    // Starterliste; Buchungen zu einer StarterId ohne Eintrag (gelöscht) hinten,
    // damit Summe der Zeilen = gesamt.
    std::vector<StartgeldStarter> starter;
    std::vector<StartgeldTurnier> turniere; // alle Turniere, in Listenreihenfolge
    StartgeldSumme gesamt;
    // Aufschlüsselungen (R2-KW-4); von `soll`/`offen` der Tages- und Kassensummen ist nichts gefüllt.
    std::map<std::string, StartgeldSumme> jeTag;   // Buchungstag „JJJJ-MM-TT“; eine Rücknahme zählt an ihrem Tag
    std::map<std::string, StartgeldSumme> jeKasse; // Rechner und Benutzer, wie „Kassiert von“
    std::vector<StartgeldVerein> vereine;          // nach Name
};

// Die Abrechnung der ganzen Veranstaltung (Grundlage für Anzeige und Druck).
Startgeldabrechnung berechneStartgeld(const Veranstaltung &v);
// Ein einzelner Starter (auch ohne Soll und Buchung: dann alles 0).
StartgeldStarter startgeldDesStarters(const Veranstaltung &v, int starterId);

// --- Buchen ------------------------------------------------------------------

// Bucht eine Zahlung oder Rücknahme. Fehlertext oder leer. Ist eine Buchung
// mit derselben Kennung schon vorhanden, ändert sich nichts (leer, `neu`
// false): erneut übertragene Buchungen zählen nicht doppelt.
// Geprüft: Kennung, Starter vorhanden; Zahlung > 0; Rücknahme nur einer
// vorhandenen Zahlung desselben Starters, negativ und höchstens bis zu dem, was
// davon noch nicht zurückgegeben ist (Teilerstattung, R2-KW-5).
std::string bucheZahlung(Veranstaltung &v, const Zahlung &z, bool *neu = nullptr);
// Gegenbuchung über den ganzen Betrag von `original` (negativ); für eine Teilerstattung den Betrag ändern, für eine
// Auszahlung auf anderem Weg (Überweisung bar erstattet, R4-KW-2) die Zahlart.
Zahlung ruecknahmeVon(const Zahlung &original, const std::string &kennung, const std::string &zeitpunkt,
                      const std::string &rechner, const std::string &benutzer);
const Zahlung *findeZahlung(const Veranstaltung &v, const std::string &kennung);
bool istZurueckgenommen(const Veranstaltung &v, const std::string &kennung); // vollständig
// Was von der Zahlung noch zurückgegeben werden kann; 0 bei einer Rücknahme oder unbekannter Kennung.
Cent nochRuecknehmbar(const Veranstaltung &v, const std::string &kennung);
// Von den Buchungen, die `stand` fehlen, die nicht nachzutragen sind (Kennungen): Zahlung samt vollständiger Rücknahme
// in derselben Zahlart hebt sich auf; eine Rücknahme, deren Zahlung weder im Stand noch unter den fehlenden ist, ginge allein nicht zu buchen.
std::set<std::string> nichtNachzutragen(const std::vector<Zahlung> &fehlend, const Veranstaltung &stand);
// Buchungen eines Starters in Buchungsreihenfolge.
std::vector<const Zahlung *> zahlungenDesStarters(const Veranstaltung &v, int starterId);

// --- Startgeld mehrerer Turniere festlegen -------------------------------------

struct Startgeldsatz {
    Cent startgeld = 0;
    Cent zuschlag = 0; // Nachmeldezuschlag
    bool operator==(const Startgeldsatz &) const = default;
};
Startgeldsatz startgeldsatz(const Turnier &t);

// Obergrenze für „Unter 8“, Kinder, Junioren und Jugend (TSO C 14). Nur Hinweis: Das Programm rechnet mit jedem Betrag.
// Der Nachmeldezuschlag zählt nicht mit (Annahme: C 14 spricht nur von Start- oder Meldegebühr). Landesmeisterschaften
// regelt der LTV (C 14.1), dort und bei allen übrigen Turnieren: leer.
struct Startgeldgrenze {
    Cent jeTurnier = 0;
    Cent jeTag = 0; // je Turniertag und Starter, 0 = keine
    std::string fundstelle;
};
std::optional<Startgeldgrenze> startgeldgrenze(const Turnier &t);
// Hinweis zum eingetragenen Startgeld, leer = innerhalb der Grenze.
std::string startgeldHinweis(const Turnier &t);

// Eine Änderung nennt immer den Stand, auf dem sie beruht. Weicht das Turnier inzwischen
// davon ab, wird es nicht angefasst: So überschreibt weder das Zuweisen noch das
// Zurücknehmen etwas, das niemand gesehen hat.
struct Startgeldaenderung {
    int turnierId = 0;
    Startgeldsatz vorher, nachher;
};

struct Startgeldergebnis {
    std::vector<Startgeldaenderung> gesetzt;
    std::vector<Startgeldaenderung> gesperrt;  // ein anderer Rechner bearbeitet das Turnier
    std::vector<Startgeldaenderung> veraltet;  // Stand weicht von `vorher` ab
    std::vector<Startgeldaenderung> geloescht; // Turnier gibt es nicht mehr
};
// Ändert nur Turnier::startgeld und Turnier::nachmeldezuschlag. Abweichungen je Meldung
// und Buchungen bleiben. `gesperrt` (darf leer sein): true, wenn das Turnier nicht
// geändert werden darf.
Startgeldergebnis setzeStartgelder(Veranstaltung &v, const std::vector<Startgeldaenderung> &aenderungen,
                                   const std::function<bool(int turnierId)> &gesperrt = {});
// Dieselben Änderungen rückwärts (Zurücknehmen).
std::vector<Startgeldaenderung> umgekehrt(const std::vector<Startgeldaenderung> &aenderungen);

// Was die Änderungen für Starter bedeuten, die schon gezahlt haben (Buchungen in Summe > 0).
struct Startgeldfolgen {
    std::map<int, int> bezahlteMeldungen; // Turnier-ID → Meldungen solcher Starter, deren Soll sich ändert
    int starter = 0;           // solche Starter, deren Soll sich insgesamt ändert
    Cent mehrOffen = 0;        // Veränderung gegenüber jetzt, negativ = weniger
    Cent mehrUeberzahlt = 0;
    int eigeneGebuehr = 0;     // Meldungen mit Befreiung oder abweichendem Betrag in den geänderten Turnieren
};
Startgeldfolgen startgeldfolgen(const Veranstaltung &v, const std::vector<Startgeldaenderung> &aenderungen);

// --- Anzeige und Eingabe ------------------------------------------------------

// "1.234,50 €"; negative Beträge mit „−“.
std::string betragText(Cent c);
// Liest "12", "12,5", "12,50", "12.50", "1.234,50", "12,50 €"; höchstens zwei
// Nachkommastellen, nicht negativ. Leere Eingabe = 0.
std::optional<Cent> leseBetrag(const std::string &text);
std::string zahlartText(Zahlart a);

} // namespace tz
