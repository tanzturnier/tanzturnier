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

#include <optional>
#include <string>
#include <vector>

namespace tz {

// Soll einer Meldung im Turnier nach den Festlegungen oben.
Cent sollDerMeldung(const Turnier &t, const Meldung &m);

struct StartgeldMeldung {
    int turnier = 0;     // Index in Veranstaltung::turniere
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
    Cent bar = 0;        // Buchungen nach Zahlart (Rücknahmen mit der Zahlart der zurückgenommenen)
    Cent ueberweisung = 0;
    Cent sonstige = 0;
    int starterMitOffen = 0;
};

struct Startgeldabrechnung {
    // Starter mit Soll > 0 oder mindestens einer Buchung, in der Reihenfolge der
    // Starterliste; Buchungen zu einer StarterId ohne Eintrag (gelöscht) hinten,
    // damit Summe der Zeilen = gesamt.
    std::vector<StartgeldStarter> starter;
    std::vector<StartgeldTurnier> turniere; // alle Turniere, in Listenreihenfolge
    StartgeldSumme gesamt;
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
// vorhandenen, nicht schon zurückgenommenen Zahlung desselben Starters, mit
// genau dem negativen Betrag.
std::string bucheZahlung(Veranstaltung &v, const Zahlung &z, bool *neu = nullptr);
// Gegenbuchung zu `original` (Betrag negativ, gleiche Zahlart).
Zahlung ruecknahmeVon(const Zahlung &original, const std::string &kennung, const std::string &zeitpunkt,
                      const std::string &rechner, const std::string &benutzer);
const Zahlung *findeZahlung(const Veranstaltung &v, const std::string &kennung);
bool istZurueckgenommen(const Veranstaltung &v, const std::string &kennung);
// Buchungen eines Starters in Buchungsreihenfolge.
std::vector<const Zahlung *> zahlungenDesStarters(const Veranstaltung &v, int starterId);

// --- Anzeige und Eingabe ------------------------------------------------------

// "1.234,50 €"; negative Beträge mit „−“.
std::string betragText(Cent c);
// Liest "12", "12,5", "12,50", "12.50", "1.234,50", "12,50 €"; höchstens zwei
// Nachkommastellen, nicht negativ. Leere Eingabe = 0.
std::optional<Cent> leseBetrag(const std::string &text);
std::string zahlartText(Zahlart a);

} // namespace tz
