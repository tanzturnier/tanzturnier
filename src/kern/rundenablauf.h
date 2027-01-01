// Rundenablauf eines Einzel-Turniers nach DTV-TSO Teil F Teil I, Abschnitt 6.5:
// vorgeschlagene Rundenfolge aus der Paarzahl und Bestimmung der Teilnehmer der
// nächsten Runde aus dem Ergebnis einer Vor- oder Zwischenrunde.
// Reine Funktionen, keine Oberfläche. Entscheidungen, die die TSO der
// Turnierleitung überlässt oder nicht regelt, werden gekennzeichnet, nicht erfunden.
#pragma once

#include "kern/regelwerk.h"

#include "kern/modell.h"
#include "kern/vorrunde.h"

#include <string>
#include <vector>

namespace tz {

// Eine Runde im Vorschlag. `generalLook` kennzeichnet die Sichtungsrunde ohne
// Kreuze bei 2 bis 6 Paaren (TSO F I 6.5.4.6); sie wird als Vorrunde geführt,
// weil `Rundenart` keinen eigenen Wert dafür hat.
struct GeplanteRunde {
    Rundenart art = Rundenart::Endrunde;
    int paare = 0;  // Zielgröße (erste Runde: alle gemeldeten Paare)
    int kreuze = 0; // Kreuze je Wertungsrichter und Tanz; 0 bei Endrunde und General Look
    bool generalLook = false;
    // Nur bei eigenem Ablauf der Regeldatei (ablaufvorschau); sonst leer/falsch.
    std::string name;           // Anzeigename der Phase, z. B. „Kleines Finale“
    std::string phase;          // Phasen-id
    bool einzelvortrag = false; // jeder Starter tanzt allein (Formation)
};

// `regeln`: Regelwerk des Turniers (regelnDesTurniers, kern/regelfassung.h).
// Tabelle, Fortsetzungsverfahren und Sternchenregeln stehen in der Regeldatei.

// Stammt die Rundenfolge nicht aus einer Tabelle der WDSF, sondern aus einem Vorschlag (sehr große Felder)?
bool wdsfPlanIstVorschlag(const Turnier &t, int paare, const Regelwerk &regeln);

// Vorgeschlagene Rundenfolge für `paare` Paare in der ersten Runde.
// Leer bei weniger als 2 Paaren (6.5.1.1) und bei mehr als 192 Paaren
// (die Kreuzvorgabetabelle 6.5.4.6 endet dort) oder ohne Rundentabelle im Regelwerk.
// `turnierart`: Höchstzahl der Runden (6.5.1.2, Kombination vier); dann folgt auf
// die Zwischenrunden der Tabelle gleich die Endrunde.
std::vector<GeplanteRunde> schlageRundenfolgeVor(int paare, bool mitGeneralLook,
                                                 const Regelwerk &regeln, const std::string &turnierart = {});
// Größte Paarzahl, für die der Verband eine Kreuzvorgabe nennt (ohne Annahmen); 0 = keine Tabelle.
int groessteTabellenzahl(const Regelwerk &regeln);
// Wo die TSO für diese Paarzahl schweigt oder sich widerspricht (für die Prüfung vor dem Start).
std::vector<std::string> rundenfolgeHinweise(const Turnier &t, int paare, const Regelwerk &regeln);
bool istWdsfOpenPaarturnier(const Turnier &t); // Open/International Open, Standard oder Latein
bool istTenDance(const Turnier &t);
// Läuft das Turnier nach dem WDSF Competition Management (Rundentabelle,
// Freilose, Gleichstand nach E.8.1.2)? Open nach wdsfOpen, alle anderen
// Paarturniere und Ten Dance nach wdsfTabelle, wenn die Fassung sie hat.
bool nachWdsfPlan(const Turnier &t, const Regelwerk &regeln);
bool istWdsfMeisterschaftOderCup(const Turnier &t); // ohne Ranglistenturniere
// Form, deren Ablauf eine Turnierform teilt: „WDSF Open WM“ und „WDSF PD WM“ wie „WDSF WM“,
// „WDSF PD Open“ wie „WDSF Open“. Alle übrigen unverändert.
std::string wdsfGrundform(const std::string &turnierform);
// Die Regeldatei führt die Turnierform nicht für diese Wettbewerbsart: Hinweis, sonst leer. „Kennt das Regelwerk nicht“
// heißt es nur, wenn auch keine andere Wettbewerbsart sie führt und sie keine bekannte Grundform hat (R2-WC-2).
std::string turnierformHinweis(const Regelwerk &regeln, const Wettbewerbsart &w, const std::string &turnierform);
// Rundenfolge dazu; leer, wenn die Tabelle für die Paarzahl nichts sagt.
std::vector<GeplanteRunde> wdsfRundenfolge(const Turnier &t, int paare, int gesetzte, const Regelwerk &regeln);
int wdsfHoechstensGesetzt(const Turnier &t, int paare, const Regelwerk &regeln); // -1 = keine Angabe
std::vector<int> wdsfGesetztePaare(const Turnier &t, bool nurAnwesende);
bool wdsfMitFreilosen(const Turnier &t, const Regelwerk &regeln); // Gesetzte fehlen in der ersten Runde
std::vector<int> wdsfGesetzteInFolgerunde(const Turnier &t, int ri, const Regelwerk &regeln);
// Warnung mit Startnummern: Freilose und Sternchenpaare, die in der Runde nach `ri` einsteigen, dort aber ohne Check-in
// fehlen würden. ri = -1: vor der ersten Runde, alle. Leer = keine, auch in Turnieren ohne Check-in.
std::string uneingecheckteGesetzte(const Turnier &t, int ri, const Regelwerk &regeln);
std::vector<GeplanteRunde> wdsfOpenRundenfolge(int paare, int gesetzte, const Regelwerk &regeln);
// Eigener Ablauf der Regeldatei mit eigener Kreuzvorgabe (Formation): läuft nicht
// nach der Einzeltabelle.
bool hatEigenenRundenplan(const Turnier &t, const Regelwerk &regeln);
// Voraussichtliche Folge eines solchen Ablaufs. Wie viele Starter die Mehrheit
// der Kreuze bekommen, steht erst nach der Runde fest; angenommen wird die
// Kreuzvorgabe. Ab der ersten Runde des Turniers, in Tanzfolge.
std::vector<GeplanteRunde> ablaufvorschau(const Turnier &t, int starter, const Regelwerk &regeln);
std::vector<GeplanteRunde> rundenplanDesTurniers(const Turnier &t, bool nurAnwesende, const Regelwerk &regeln);

// Kreuze je Wertungsrichter und Tanz in der ersten Runde laut Tabelle 6.5.4.6;
// 0, wenn keine Kreuzrunde vorgesehen ist (bis 6 Paare) oder die Tabelle nichts sagt.
int kreuzvorgabeErsteRunde(int paare, const Regelwerk &regeln);

// 6.5.4.7: Die Kreuzvorgabe sinkt um die Zahl der Paare, die für die nächste
// Runde per Sternchen gesetzt sind (nie unter 0).
int kreuzvorgabeOhneGesetzte(int kreuzvorgabe, int gesetzteFuerNaechsteRunde);

// Sternchen (Setzen in eine spätere Runde) nach den Sternchenregeln des
// Regelwerks (TSO 2027: DM und RLT erst ab 18 Paaren, F I 4.2.4.1, 4.4.4.1).
// Leer = kein Hinweis.
std::string pruefeSternchen(const std::string &turnierform, int paareImTurnier, int gesetzte,
                            const Regelwerk &regeln);

// --- Sternchenpaare im Turnier (TSO 2027 F I 4.2.4, 4.4.4, 6.5.4.7) ---------
// Ein Paar mit Meldung::gesetztFuerRunde = n (n ≥ 2) tanzt die Runden 1 … n−1
// nicht und steigt in Runde n ein (ein Stern: n = 2, erste Zwischenrunde;
// zwei Sterne: n = 3, zweite Zwischenrunde). Das gilt nur, wenn die
// Sternchenregeln des Regelwerks greifen (sternchenWirksam); sonst tanzen
// gesetzte Paare wie alle anderen ab der ersten Runde. WDSF Open hat einen
// eigenen Weg (wdsfGesetzte…).

// Zeile der Vergabetabelle 4.2.4.5; nullptr: bei so vielen Paaren keine Sterne.
const Sternchenregeln::Zeile *sternchenzeile(int paare, const Regelwerk &regeln);

// „Paare im Turnier“ für Tabelle 6.5.4.6 und die Sternchenschwelle: ohne
// Runden die startenden Paare (bei `nurAnwesende` nur anwesende, gesetzte
// Paare auch ohne Check-in, Annahme STERN-1 in kern/annahmen.h); mit Runden
// die Paare der ersten Runde plus die gesetzten, die nicht in ihr stehen.
// `vorErsterRunde`: vorhandene Runden nicht beachten (erste Runde neu anlegen).
int sternchenPaareImTurnier(const Turnier &t, bool nurAnwesende, bool vorErsterRunde = false);

// Greifen die Sternchenregeln? Regelwerk sieht sie vor, Turnierform in
// regeln.sternchen.formen, mindestens ein gesetztes Paar, kein WDSF-Open-Turnier.
// Unter regeln.sternchen.mindestpaare Paaren nur, wenn die Rundenfolge die
// Zwischenrunde der Gesetzten vorsieht (STERN-2).
bool sternchenWirksam(const Turnier &t, const Regelwerk &regeln, bool nurAnwesende = true,
                      bool vorErsterRunde = false);

// Startende Paare (aufsteigend), die für Runde `runde` (1-basiert) gesetzt
// sind; leer, wenn die Regeln nicht greifen. Ohne Check-in-Filter: das ist
// die geplante Zahl für den Abzug nach 6.5.4.7.
std::vector<int> sternchenpaareFuerRunde(const Turnier &t, int runde, const Regelwerk &regeln,
                                         bool nurAnwesende = true, bool vorErsterRunde = false);

// Alle startenden gesetzten Paare (gesetztFuerRunde ≥ 2), leer, wenn die
// Regeln nicht greifen: sie fehlen in der ersten Runde.
std::vector<int> sternchenpaare(const Turnier &t, const Regelwerk &regeln, bool nurAnwesende = true,
                                bool vorErsterRunde = false);

// Gesetzte Paare, die in die Runde nach `rundenIndex` eingefügt werden. Wird
// mit Check-in gearbeitet (kein Paar der ersten Runde ist „offen“), nur die
// anwesenden – wie bei WDSF-Freilosen.
std::vector<int> sternchenInFolgerunde(const Turnier &t, int rundenIndex, const Regelwerk &regeln);

// Gesetzte Paare, die noch in keiner Runde stehen, aber noch einsteigen
// (anwesend bzw. Turnier ohne Check-in). Solange es welche gibt, darf keine
// Endrunde angelegt werden – sie fielen sonst aus dem Ergebnis.
// `bisRunde`: nur die Runden 0 … bisRunde ansehen (−1 = alle).
std::vector<int> offeneSternchenpaare(const Turnier &t, const Regelwerk &regeln, int bisRunde = -1);

// Leer, wenn die erste Runde mit den Sternchen so angelegt werden kann; sonst
// der Grund: ein Paar ist für eine Runde gesetzt, die nach der Rundenfolge
// keine Zwischenrunde ist.
std::string sternchenSperreErsteRunde(const Turnier &t, const Regelwerk &regeln, bool nurAnwesende);

// Hinweise zu Sternchen im Schritt Prüfung (Schwelle, zwei Sterne, Tabelle
// 4.2.4.5, Kreuzvorgabe nach Abzug). Leer = nichts zu melden.
std::vector<std::string> sternchenHinweise(const Turnier &t, const Regelwerk &regeln);

// Lage der ausgewerteten Runde, soweit die Sonderfälle der TSO sie brauchen.
struct Rundenlage {
    int paareDerVorrunde = 0;          // Paare in der ersten Runde des Turniers
    int getanzteZwischenrunden = 0;    // inklusive der gerade ausgewerteten, falls sie eine ist
    // In die nächste Runde steigen Sternchenpaare ein: Sie ist immer eine Zwischenrunde, auch wenn die
    // Kreuzvorgabe nach dem Abzug (6.5.4.7) schon bei der Endrundengröße liegt (STERN-5).
    bool gesetzteSteigenEin = false;
};

enum class Entscheidung {
    Zwischenrunde,
    Endrunde,
    Turnierleitung, // die TSO regelt den Fall nicht ausdrücklich
};

struct NaechsteRunde {
    Entscheidung entscheidung = Entscheidung::Turnierleitung;
    std::vector<int> starter;        // Starter-Indizes (wie in Vorrundenergebnis), meiste Kreuze zuerst
    bool platzgleichheitAmTeiler = false; // mehr Paare als der Teiler kommen weiter (6.5.4.3)
    std::vector<int> moeglicheSchnitte;   // zur Entscheidung durch die Turnierleitung
};

// Wer kommt weiter? `teiler` ist die geplante Zielgröße der nächsten Runde aus
// der Rundenfolge (nicht aus der tatsächlichen Paarzahl neu bestimmt, 6.5.4.3).
// Ein Teiler bis endrundePaare bedeutet: die nächste Runde soll die Endrunde sein.
// Endrundengröße und Gleichstandsregeln (6.5.4.4) aus `regeln.regeln.runden`.
NaechsteRunde bestimmeNaechsteRunde(const Vorrundenergebnis &ergebnis, int teiler,
                                    const Rundenlage &lage, const Regelwerk &regeln);

// --- Auswertung einer Kreuzrunde im Turnier ---------------------------------

// Auswertung einer Vor-/Zwischenrunde mit den Funktionen oben.
struct Kreuzauswertung {
    Vorrundenergebnis ergebnis;
    NaechsteRunde naechste;
    Rundenlage lage;
    int teiler = 0; // = Runde::zuQualifizieren (Kreuze je WR und Tanz = Zielgröße)
};
Kreuzauswertung werteKreuzrunde(const Turnier &t, int rundenIndex, const Regelwerk &regeln);

// Startnummern, die bis einschließlich dieser Runde disqualifiziert sind (Ausfall, Schritt- oder Trickbegrenzung).
// So viele Paare kamen über den Schnitt in die Runde; Nachgerückte zählen nicht.
int paareOhneNachgerueckte(const Runde &r);
std::vector<int> disqualifizierteBis(const Turnier &t, int rundenIndex);
// Zählt das Turnier die Plätze hinter Disqualifizierten noch wie vor dem 30.12.2026? Nur, solange es abgeschlossen ist.
bool alteDqPlaetze(const Turnier &t);
// Kreuzsummen und Reihenfolge der Runde ohne die Disqualifizierten: Der Schnitt
// wird ermittelt, als hätten sie nicht teilgenommen (C 19.1).
Vorrundenergebnis vorrundenergebnis(const Turnier &t, int rundenIndex);

// Index der letzten Vor-/Zwischenrunde, -1 wenn es keine gibt.
int letzteKreuzrunde(const Turnier &t);

// Startnummern (aufsteigend), die nach der Auswertung der Kreuzrunde
// weiterkommen (Vorschlag aus NaechsteRunde::starter); leer, wenn nichts zu
// entscheiden ist.
std::vector<int> qualifizierte(const Turnier &t, int rundenIndex, const Regelwerk &regeln);

// Ausgeschiedenes Paar einer Kreuzrunde mit Platzbereich. Maßgeblich ist die
// tatsächlich angelegte nächste Runde (die Turnierleitung legt den Schnitt
// fest): ausgeschieden ist, wer in Runde i, aber in keiner späteren Runde steht
// (Hoffnungsrunde, gesetzte Paare).
// Die Plätze schließen an die Paare der späteren Runden an; Paare mit
// gleich vielen Kreuzen teilen sich einen Platzbereich.
struct AusgeschiedenesPaar {
    int startnummer = 0;
    int kreuze = 0;
    int platzVon = 0;
    int platzBis = 0;
    // Für die Runde liegen keine Kreuze vor (z. B. Import ohne Kreuze): dann
    // ist nur der durch die Rundenzugehörigkeit gesicherte Bereich bekannt,
    // alle Ausgeschiedenen der Runde teilen ihn; `kreuze` ist -1.
    bool ohneKreuze = false;
    // Disqualifiziert (C 19.1): am Ende der Liste, im DTV ohne Platz (platzVon = platzBis = 0).
    bool disqualifiziert = false;
};
// Liegen für die Kreuzrunde Kreuze vor (mindestens eine Wertung ≠ 0 bzw.
// eine erfasste Kreuzsumme > 0)?
bool kreuzeLiegenVor(const Runde &r);

// Kreuzwertungen der Runde mit angewandten Ausfällen (F I 6.7.4: ab dem
// betroffenen Tanz kein Kreuz). Gespeicherte Wertungen bleiben unberührt.
std::vector<std::vector<std::vector<int>>> effektiveKreuze(const Runde &r);

// Kreuzsumme je Starter (Reihenfolge wie `startnummern`): bei Einzelkreuzen
// aus effektiveKreuze, bei Eingabeart::Kreuzsumme die eingegebene Summe
// (offen = 0; ein Ausfall ab dem ersten Tanz setzt 0, sonst gilt die Summe
// wie eingegeben – Annahme).
std::vector<int> kreuzsummenDerRunde(const Runde &r);
// Kreuze, nach denen die Runde auswählt und platziert, je Starter wie r.startnummern: die der Runde und dazu die der
// Runden in Runde::kreuzeAusRunden (Diamond Cup, TSO F I 4.12.3). Wer dort nicht dabei war, bringt von dort nichts mit.
std::vector<int> wertungskreuze(const Turnier &t, const Runde &r);
// Dieselbe Zahl zum Anzeigen: „23“, mit früheren Runden „23 (12 + 11)“.
std::string wertungskreuzeText(const Turnier &t, const Runde &r, int startnummer);
// Starter, die nach der Runde weiterkommen sollen: meist die Kreuzvorgabe, sonst Runde::zielzahl.
inline constexpr int kAlleWeiter = -1;
int zielDerRunde(const Runde &r);

// Stand das Paar nie auf der Fläche? Es gehört dann nicht zum Starterfeld: kein Platz, zählt nicht als geschlagen.
// Gestartet ist, wer zum ersten Tanz die Fläche betritt (F I 6.5.1.5, G I 16.1, I 59.1; Entscheidung des Nutzers
// 2026-12-30, auch für WDSF und TAF). Maßgeblich ist der Vermerk „nicht angetreten“ ab dem ersten Tanz in jeder
// Runde, in der es steht, auch in einer direkten Endrunde. Wer im ersten Tanz abbricht (Aufgabe, Verletzung), ist
// gestartet und bekommt die schlechteste Wertung (F I 6.7.5). Disqualifizierte zählen nie dazu.
// Ebenso, wer gemeldet ist und in keiner der angelegten Runden steht (nicht aufgenommen, vorher gesperrt).
bool nieGestartet(const Turnier &t, int startnummer);
// Beim Check-in anwesend und doch nie gestartet: fehlt. `entschuldigt` nach dem Vermerk der Runde, ohne Vermerk ja.
bool fehltTrotzCheckin(const Turnier &t, const Meldung &m, bool *entschuldigt = nullptr);
// Davon die, die in keiner Runde stehen; am Turnierende fragt das Programm nach ihnen.
std::vector<int> anwesendOhneRunde(const Turnier &t);
// Paare der Runde ohne die nie gestarteten (Zahl der Starter in Drucken und im Netz).
int gestartetePaare(const Turnier &t, const Runde &r);
// Starter, die zu dieser Runde angetreten sind: alle außer denen mit „nicht angetreten“ ab dem ersten Tanz (auch
// Rückzug vor der Runde). Wer in der Runde ausfällt oder disqualifiziert wird, zählt mit (TSO G I 16.1). Gilt für
// „mindestens die Hälfte“ und „höchstens so viele“.
int gestarteteDerRunde(const Runde &r);
// Paare der Auswahlrunde, für die Wertungen vorliegen, aber kein einziges Kreuz, und die noch nicht als
// ausgefallen vermerkt sind: Haben sie überhaupt getanzt?
std::vector<int> ohneJedesKreuz(const Runde &r);
// Trägt „nicht angetreten“ ab dem ersten Tanz nach der Runde ein bzw. nimmt es zurück. Eine Disqualifikation und
// ein Rückzug mit Nachrücker oder geänderter Auslosung bleiben unberührt. Liefert die geänderten Startnummern;
// lag für eine davon schon ein Kreuz vor, wird der gewählte Schnitt verworfen.
bool nachtragAenderbar(const Runde &r, int startnummer);
std::vector<int> trageNichtAngetreteneNach(Turnier &t, int rundenIndex, const std::vector<int> &nichtAngetreten, bool entschuldigt);

// Leer, wenn die Runde keine Kreuzrunde ist oder keine nächste Runde hat.
// Wer nie gestartet ist (nieGestartet), fehlt.
// Reihenfolge: bester Platz zuerst, bei gleichem Platz nach Startnummer.
std::vector<AusgeschiedenesPaar> ausgeschiedenePaare(const Turnier &t, int rundenIndex);

// Hoffnungsrunde (Redance, z. B. aus einem Import): eine Kreuzrunde nach
// einer Kreuzrunde, die nur Paare der Runde davor tanzen und an der deren
// Qualifizierte vorbeigehen (sie stehen erst in der Runde danach wieder).
// Im Ablauf angelegt nennt sie die direkt Qualifizierten (Runde::direktWeiter);
// sonst erkannt aus den Starterfeldern. Kein eigener Rundenart-Wert.
bool istHoffnungsrunde(const Turnier &t, int rundenIndex);
// Folgt auf die Runde eine im Ablauf angelegte Hoffnungsrunde?
bool folgtHoffnungsrunde(const Turnier &t, int rundenIndex);
// Folgen auf die Runde Kleines und Großes Finale mit „+1“ (Phase::finalaufteilung, Runde::siegerWeiter)?
bool folgtKleinesFinale(const Turnier &t, int rundenIndex);
// Wer aus Runde `rundenIndex` direkt im Großen Finale steht (ohne den Sieger des Kleinen), aufsteigend; sonst leer.
std::vector<int> direktImGrossenFinale(const Turnier &t, int rundenIndex);
// Sieger des ausgewerteten Kleinen Finales `rundenIndex`; bei geteiltem ersten Platz alle Ersten (Annahme TAF-A15).
// Ohne Disqualifizierte. Leer: nicht ausgewertet oder keine Runde mit Runde::siegerWeiter.
std::vector<int> siegerDesKleinenFinales(const Turnier &t, int rundenIndex);
// Direkt Qualifizierte der angelegten Hoffnungsrunde ohne die bis dahin
// Disqualifizierten und in der Runde davor Ausgefallenen; leer bei jeder anderen Runde.
std::vector<int> direktQualifizierte(const Turnier &t, int hoffnungsrunde);
// Lag in der Runde davor Gleichstand am Teiler, tanzen hier also mehr als dort
// verlangt? Nach einer Hoffnungsrunde ohne die direkt Qualifizierten gezählt.
bool mehrAlsVerlangt(const Turnier &t, int rundenIndex);
// Starter, die nach der Runde verlangt sind (Teiler); nach einer Hoffnungsrunde
// die direkt Qualifizierten und die verlangten Aufsteiger. 0 = keine Runde.
int verlangteStarter(const Turnier &t, int rundenIndex);
// Kleinste Zahl für `Runde::schnitt`: 2, in einer angelegten Hoffnungsrunde 1
// (die direkt Qualifizierten kommen dazu), ebenso nach Begegnungen: Fallen beide
// einer Begegnung aus, bleibt im Halbfinale nur ein Sieger. 0, wenn in der
// Hoffnungsrunde alle ausgefallen sind.
int mindestschnitt(const Turnier &t, const Runde &r);

// Abgeschlossene Turniere, deren Zählung sich gegenüber der Datei geändert hat (Veranstaltung::alteZaehlung):
// Turnier-ID und die Startnummern, die nicht angetreten sind und deshalb nicht mehr mitzählen.
std::vector<std::pair<int, std::vector<int>>> andersGezaehlte(const Veranstaltung &v);

// Fehlen in den Folgerunden der Kreuzrunde bisher die Besten? Dann ist erst
// die Hoffnungsrunde (oder das Kleine Finale) angelegt, und „qualifiziert“ und
// „ausgeschieden“ wären vertauscht: istHoffnungsrunde erkennt sie erst mit der
// Runde danach. Maßstab: Mindestens zwei Startnummern ohne Ausfall haben mehr
// Kreuze als jede, die weitertanzt (eine allein kann verzichtet haben).
bool folgerundeOhneBeste(const Turnier &t, int rundenIndex);

// Startnummern aller Runden NACH `rundenIndex` (aufsteigend, ohne Doppel).
// Wer aus Runde i hier steht, endet nicht in Runde i: er ist weitergekommen
// oder bekommt seinen Platz in einer späteren (auch parallelen) Platzierungs-
// phase (robust gegen Hoffnungsrunden, gesetzte Paare, Nachrücker). Für
// „ausgeschieden in Runde i“ und den ersten Platz der Ausgeschiedenen.
std::vector<int> nummernSpaetererRunden(const Turnier &t, int rundenIndex);

// Starter der Runde, die weitergekommen sind (aufsteigend): sie stehen in einer
// späteren Runde, die nicht aus den Übrigen dieser Runde gespeist wird
// (Runde::feldAus, Schritt 3: Kleines Finale, Platzierungsrunde). Ohne
// Feldherkunft gleich „Starter der Runde, die in einer späteren Runde stehen“.
// Folgt eine angelegte Hoffnungsrunde: nur die direkt Qualifizierten.
std::vector<int> weitergekommene(const Turnier &t, int rundenIndex);
// Runde, in der die Gewählten dieser Runde weitertanzen: sonst die nächste, nach
// einer Auswahl für zwei Finals das Große (das Kleine wird davor getanzt).
// Die direkt Qualifizierten tanzen erst nach der Hoffnungsrunde weiter.
// -1, solange keine Folgerunde angelegt ist.
int rundeDerGewaehlten(const Turnier &t, int rundenIndex);
// Runden, die die Übrigen dieser Runde tanzen: Hoffnungsrunde, Kleines Finale, Platzierungsrunde. Sie sind nicht
// „ausgeschieden“, solange sie dort noch tanzen. Leer = die Übrigen sind ausgeschieden (additiv 2026-12-31).
std::vector<int> rundenDerUebrigen(const Turnier &t, int rundenIndex);
// Startnummern, die nach der Runde weitertanzen: das Feld von rundeDerGewaehlten,
// vor einer angelegten Hoffnungsrunde die direkt Qualifizierten (auch solange
// deren nächste Runde noch fehlt), nach ihr nur die Aufsteiger.
std::vector<int> feldDerGewaehlten(const Turnier &t, int rundenIndex);
// Name dieser Runde im Satz („die 1. Zwischenrunde“); „die nächste Runde“,
// solange sie nach einer Hoffnungsrunde noch nicht angelegt ist.
std::string zielDerGewaehlten(const Turnier &t, int rundenIndex, bool dativ = false);
// Rundenname im Satz (1. und 4. Fall): „die Endrunde“, „das Große Finale“, „das Halbfinale“;
// `dativ`: „der Endrunde“, „dem Großen Finale“.
std::string rundeMitArtikel(const std::string &name, bool dativ = false);

// Name nach der Lage im Turnier: erste Kreuzrunde „Vorrunde“, weitere
// „n. Zwischenrunde“, Hoffnungsrunde „Hoffnungsrunde“, sonst „Endrunde“. In einem
// WDSF-Turnier heißt die letzte Zwischenrunde vor der Endrunde „Halbfinale“, die davor
// „Viertelfinale“. Nur zur Anzeige; Schlüssel ist der Rundenindex bzw. Planrunde::kennung.
std::string rundenName(const Turnier &t, int rundenIndex);
// Auswahlrunde, aus der nach ihrer Vorgabe (Runde::zuQualifizieren) das Finale hervorgeht.
bool folgtFinaleNachVorgabe(const Runde &r);
// Derselbe Name englisch (kern/begriffe.h); „Semi-final“ für die Zwischenrunde,
// auf die laut Turnier oder Rundenplan die Endrunde folgt.
std::string rundenNameEnglisch(const Turnier &t, int rundenIndex, const Regelwerk &regeln);

// Vorgabe der Gruppenzahl für die Auslosung: eine Gruppe je angefangene 8 Paare
// (im Zeitplan einstellbar: `paareJeGruppe`).
int standardGruppenzahl(int paare, int paareJeGruppe = 8);

} // namespace tz
