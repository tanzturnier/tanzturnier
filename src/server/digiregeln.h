// Regeln der digitalen Wertung: was eine Freigabe verlangt, wann ein Bogen vollständig ist und ob die Freigabe noch zur
// Runde passt. Freie Funktionen über das Modell, ohne Dienst, Netz und Uhr.
#pragma once

#include "server/digidaten.h"

#include <QString>
#include <QStringList>

#include <set>
#include <string>
#include <vector>

namespace tz::digi {

// Starterbezeichnung der Wettbewerbsart (Regel-Engine Schritt 8, kern/engine.h)
// in festen Texten eines Turniers; „Paar/Paare“ (Einzel) und ohne Turnier
// unverändert. Nur auf feste Texte vor .arg() anwenden.
QString starterSatz(const Veranstaltung &v, const Turnier *t, const QString &text);

// Ausgefallene Paare eines Tanzes (Runde::ausfaelle, ab diesem Tanz): für sie
// wird kein Wert verlangt (AJS: werteAjs zählt sie ab abTanz nicht).
std::set<int> ausgefalleneImTanz(const Runde &r, int tanz);
// Startnummern mit „L“ in einem Tanz des Bogens.
std::vector<int> liftsImTanz(const std::vector<std::vector<int>> &lifts, std::size_t tanz);
// Letzter Platz eines Tanzes: Neben einem „L“, der schlechtesten Wertung (TSO F I 6.7.2), ist es der letzte der
// Runde, sonst die Zahl der Paare, die Plätze bekommen.
int letzterPlatz(int n, int lifts, int starter);
// Wie viele Paare teilen sich den Platz `letzter`, ein „L“ mitgezählt, wenn die übrigen der `n` Paare mit Platz
// genau 1 bis zur Zahl der übrigen haben? 0 = das Muster passt nicht.
int mehrereLetzte(const std::vector<int> &plaetze, int n, int lifts, int letzter);
// Absolute Wertung: Wer ausgefallen ist, bleibt in seiner Gruppe, wertet aber nicht mehr.
bool wertetNicht(const Runde *r, int wertungsrichterId);

inline bool istAjs(const DigiFreigabe &f) { return f.tanz >= 0; }
bool istEndrunde(const Veranstaltung &v, const DigiFreigabe &f);
int kreuzvorgabe(const Veranstaltung &v, const DigiFreigabe &f);
bool meldetPaare(const Veranstaltung &v, const DigiFreigabe &f); // fehlende Paare melden: WDSF-Turniere
// WDSF-Turnier (Zertifizierung 7.18): nur genau die Vorgabe gilt, solange noch so viele Paare tanzen.
bool kreuzzahlFest(const Veranstaltung &v, const DigiFreigabe &f);
// Der Wertungsrichter erkennt einen Lift und wertet „L“ (TSO F I 6.7.2), in jeder Runde. WDSF und absolute
// Wertung kennen das nicht, bei Formationen sind es 0 Punkte in TQ (G I 17.6).
bool liftErlaubt(const Veranstaltung &v, const DigiFreigabe &f);
// Kennzahl des Tanzes für DigiBogen::fest: ändert sich mit Vorgabe und Ausfällen.
int festStand(const Veranstaltung &v, const DigiFreigabe &f, int tanz);
// Gebiete, die der Wertungsrichter bepunktet (nur bei einem Vortrag je Runde).
std::vector<std::string> gebieteVon(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId);
// Abweichungen zwischen Punktsummen und Kreuzen/Plätzen des Bogens, Sätze.
QStringList punktBefunde(const Veranstaltung &v, const DigiFreigabe &f, const std::vector<std::string> &gebiete,
                         const std::vector<std::vector<int>> &punkte, const std::vector<int> &werte);
int fertigeTaenze(const Veranstaltung &v, const DigiFreigabe &f, const std::vector<std::vector<int>> &werte, const std::vector<std::vector<int>> &lifts);

struct AjsAufgabe {
    int gruppe = -1;
    bool solo = false;
    int werte = 1;             // Werte je Paar (1 Gruppentanz, 2 Solotanz; AJS 24: 1 bis 4)
    bool skating = false;      // AJS 24: Kreuze oder Plätze statt Punktsumme
    QStringList komponenten;   // je Wert die Komponenten ("TQ + PS" bzw. "TQ", "PS")
};
AjsAufgabe ajsVorgabe(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId);
int fehlendeAjsWerte(const Veranstaltung &v, const DigiFreigabe &f, const DigiBogen &b);
// AJS 24: im Finale doppelte Werte, sonst ein Gleichstand an der Grenze; je Stelle ein Satz.
QStringList unklareAjsWerte(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId, const std::vector<int> &w1,
                            const std::vector<std::vector<int>> &weitere);

bool passtNoch(const Veranstaltung &v, const DigiFreigabe &f);
// Hat nur das Wertungsgericht gewechselt (Ersatz auf demselben Platz) und bleibt jeder andere in seiner Gruppe?
// Verglichen werden die Fingerabdrücke (digiAjsAbdruck).
bool nurGerichtGewechselt(const std::string &alt, const std::string &neu);
// Siehe DigiDienst::freigabeHindernis und DigiDienst::rundeFertig.
QString freigabeHindernis(const Veranstaltung &v, int turnierId, int rundenIndex, int tanz);
bool rundeFertig(const DigiStand &s, int turnierId, int rundenIndex, int wertungsrichterId);

} // namespace tz::digi
