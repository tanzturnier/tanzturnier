// Kombinierte Turniere (TSO F I 6.1/6.2, Ergebnisermittlung F I 7.1.10;
// Paket 1, 2026-12-21).
//
// Modell: zwei (TSO: genau zwei, F I 6.2.3) verknüpfte Turniere. Gemeinsam
// getanzt wird im führenden Turnier; nur dort steht `Turnier::kombination`.
// Die Meldungen der Partnerturniere wandern beim Verknüpfen ins führende
// Turnier und tragen ihr Ursprungsturnier (`Meldung::ursprungTurnierId`).
// Rundenablauf, Kreuze, Skating und Gesamtergebnis laufen unverändert über das
// führende Turnier. Neu sind nur:
//  - Verknüpfen/Lösen (`kombiniere`, `loeseKombination`),
//  - die Prüfung der Zulässigkeit nach F I 6.2.3–6.2.5 als Hinweis mit Fundstelle,
//  - Teilergebnisse je Ursprungsturnier nach F I 7.1.10 (welche Liste die Plätze
//    laut Gesamtergebnis behält, steht in `Regeldaten::kombiniert`),
//  - der Vermerk für den Turnierbericht (F I 6.2.7), nur bei Ausgabe.
// Die Gegenrichtung (Partner → führendes Turnier) wird immer abgeleitet.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// Führendes Turnier, in dem ein Partnerturnier aufgegangen ist; nullptr, wenn
// `t` kein Partnerturnier ist.
const Turnier *fuehrendesTurnier(const Veranstaltung &v, const Turnier &t);

// R2-DTV-1: Bei DM, Deutschland-Cup und Rangliste werden vor dem Start keine Startnummern veröffentlicht
// (Webseiten, Live-Feed, Saalmonitor, TV-Dateien). „Vor dem Start“: noch keine Runde angelegt.
bool startnummernVerdeckt(const Veranstaltung &v, const Turnier &t);
// Partnerturniere eines führenden Turniers, die es gibt (in der Reihenfolge von
// `kombination.mitTurnierIds`).
std::vector<const Turnier *> partnerturniere(const Veranstaltung &v, const Turnier &fuehrend);
// Gemeinsam getanzte Turniere, von denen nur ein Teil ein Startgeld hat: Die Paare der übrigen schulden nichts. Hinweis
// mit den Titeln, sonst leer. Ein bewusst eingetragener Betrag 0 ist von „nichts eingetragen“ nicht zu unterscheiden.
std::string startgeldluecke(const std::vector<const Turnier *> &gemeinsam);
// Das führende Turnier und seine Partner, wenn `t` ein führendes ist; sonst leer.
std::vector<const Turnier *> gemeinsamGetanzt(const Veranstaltung &v, const Turnier &t);
// Führendes oder Partnerturnier.
bool istKombiniert(const Veranstaltung &v, const Turnier &t);
// Ursprungsturnier einer Meldung im (führenden) Turnier `t`.
inline int ursprungDerMeldung(const Turnier &t, const Meldung &m)
{
    return m.ursprungTurnierId != 0 ? m.ursprungTurnierId : t.id;
}

// Meldungen, die ein Bericht dieses Turniers nennt: beim Partnerturnier seine Paare im führenden (und noch nicht
// übernommene), sonst alle des Turniers, beim führenden also auch die der Partner (additiv 2026-12-31).
std::vector<const Meldung *> meldungenDesTurniers(const Veranstaltung &v, const Turnier &t);

// Gleiche Wettbewerbsart oder Solo männlich mit Solo weiblich (docs/anforderungen-dtv.md 2.1.3).
bool gemeinsamTanzbar(const Turnier &a, const Turnier &b);

// Zulässigkeit nach F I 6.2.3–6.2.5. Nie eine Sperre: das Urteil ist ein Hinweis.
enum class Kombinationsurteil { Zulaessig, MitAusnahme, Unzulaessig, NichtPruefbar };
struct Kombinationspruefung {
    Kombinationsurteil urteil = Kombinationsurteil::NichtPruefbar;
    std::string art;                  // "Startgruppen" / "Startklassen" / ""
    std::vector<std::string> gruende; // mit Fundstelle, z. B. „Jun I und Jun II aufeinanderfolgend (TSO F I 6.2.4)“
    std::vector<std::string> zusatz;  // weitere Hinweise (Tänze, Turnierform, Altersbereiche)
    // Eine Zeile: „Kombination Jun I D / Jun II D: zulässig (…)“.
    std::string zeile;
};
Kombinationspruefung pruefeKombination(const Veranstaltung &v, const Turnier &a, const Turnier &b);

// Alle Hinweise zur Kombination eines Turniers (führend oder Partner): Urteil,
// Zahl der Turniere (6.2.3), fehlende Genehmigung (6.2.6/6.2.7), fehlende
// Partnerturniere, noch nicht übernommene Meldungen. Leer, wenn nicht kombiniert.
std::vector<std::string> kombinationshinweise(const Veranstaltung &v, const Turnier &t);

// Hindernis vor dem Start: führendes Turnier ohne vermerkte Genehmigung (wenn
// die Regeldaten sie verlangen) oder mit noch nicht übernommenen Meldungen.
// Leer = keins.
std::string kombinationshindernis(const Veranstaltung &v, const Turnier &fuehrend);

// Verknüpfen: Meldungen des Partners wandern ins führende Turnier (mit
// Ursprung), die Genehmigung wird vermerkt. Abgelehnt (Meldung, nichts
// geändert): gleiche oder unbekannte Turniere, ein Turnier hat schon Runden,
// Partner ist schon führend/kombiniert, verschiedene Wettbewerbsart,
// gleiche Startnummer in beiden Turnieren, derselbe Starter in beiden. Ist
// der Partner schon verknüpft, werden nur liegen gebliebene Meldungen übernommen
// und die Genehmigung aktualisiert; das geht auch nach dem Anlegen der ersten
// Runde, solange nachgemeldet werden darf (nachmeldungZuSpaet).
std::string kombiniere(Veranstaltung &v, int fuehrendId, int partnerId, const std::string &genehmigtVon,
                       const std::string &genehmigtAm);
// Lösen (nur vor der ersten Runde): Meldungen zurück in ihre Ursprungsturniere.
std::string loeseKombination(Veranstaltung &v, int fuehrendId);
// Die Meldungen der Partner zurück in ihre Turniere, auch wenn schon Runden stehen (vor dem Löschen).
void gibPartnermeldungenZurueck(Veranstaltung &v, Turnier &fuehrend);
// Solange Turniere kombiniert sind, steht jede Meldung im führenden; die zum Partner trägt dort dessen ID als Ursprung.
// Wer meldet, schreibt mit melde() (kern/startnummern.h), das sich daran hält. Ein Starter steht in der Kombination
// höchstens einmal.
Turnier &meldeort(Veranstaltung &v, Turnier &t);
int meldeortIndex(const Veranstaltung &v, int turnier);
// Die Meldung zu genau diesem Turnier, auch wenn sie im führenden steht; im führenden nicht die der Partner.
const Meldung *meldungZu(const Veranstaltung &v, const Turnier &t, int starterId);
// Meldungen, die noch im Partnerturnier stehen: nur aus Dateien älterer Programmstände. Abgemeldete zählen nicht.
int offeneMeldungenImPartner(const Veranstaltung &v, const Turnier &fuehrend);
// Derselbe Stand als Hinweis mit dem nächsten Schritt; leer, wenn nichts offen ist.
std::string partnermeldungenHinweis(const Veranstaltung &v, const Turnier &fuehrend);
// Warum ein Starter hier nicht gemeldet werden darf: in der Kombination schon gemeldet (Startgeld und Meldung wären
// doppelt). Leer = zulässig.
std::string kombinationSperrtMeldung(const Veranstaltung &v, const Turnier &t, int starterId);
// Im anderen Turnier der Kombination abgemeldet und noch in keiner Runde: Das Paar darf nach Rückfrage zu `t` wechseln.
// Liefert das bisherige Turnier, sonst nullptr. Befund KG-3.
const Turnier *bisherigesTurnierDerAbmeldung(const Veranstaltung &v, const Turnier &t, int starterId);
// Ordnet diese Meldung `t` zu; Status und Anwesenheit setzt der Aufrufer wie bei jeder Nachmeldung. Das bisherige
// Turnier führt das Paar danach nicht mehr, auch nicht als „fehlt“ in der Ergebnisdatei der ESV.
bool setzeMeldungUm(Veranstaltung &v, const Turnier &t, int starterId);

// Nach unterlagenVeraltet am führenden Turnier: Auch die ESV-Dateien der Partner nennen das alte Ergebnis und gelten als
// nicht erstellt. Läuft nach jeder Änderung am maßgeblichen Stand. true: mindestens ein Partner geändert.
bool setzePartnermerkerZurueck(Veranstaltung &v);

// Teilergebnis je Ursprungsturnier (F I 7.1.10).
struct Teilzeile {
    int startnummer = 0;
    Platzbereich gesamt;  // Platz im gemeinsamen Gesamtergebnis
    Platzbereich turnier; // Platz im Ursprungsturnier
};
struct Teilergebnis {
    int turnierId = 0;
    std::string titel;
    std::string startgruppe, startklasse; // wie am Ursprungsturnier
    // true: Plätze laut Gesamtergebnis (7.1.10.x.1), false: nach der
    // Platzierung in der eigenen Startgruppe/Startklasse, neu durchnummeriert,
    // geteilte Plätze bleiben geteilt (7.1.10.x.2).
    bool lautGesamt = false;
    std::string fundstelle; // mit Präfix, z. B. "TSO F I 7.1.10.1.2"
    std::vector<Teilzeile> zeilen;
};
// Leer, wenn `fuehrend` kein führendes Turnier ist. Erst das führende Turnier,
// dann die Partner.
std::vector<Teilergebnis> teilergebnisse(const Veranstaltung &v, const Turnier &fuehrend, const Gesamtergebnis &g);
std::vector<Teilergebnis> teilergebnisse(const Veranstaltung &v, const Turnier &fuehrend);
// Teilergebnis des Ursprungsturniers `turnierId` (nullptr: keins).
const Teilergebnis *teilergebnisVon(const std::vector<Teilergebnis> &l, int turnierId);
// Reine Rechnung (für Tests): Zeilen von `g`, deren Startnummer in `nummern`
// steht; `lautGesamt` übernimmt die Plätze, sonst neu durchnummeriert.
std::vector<Teilzeile> teilzeilen(const Gesamtergebnis &g, const std::vector<int> &nummern, bool lautGesamt);

// Endstand eines Turniers, wie ihn Urkunden, Siegerehrung, Medaillenspiegel, Video und Webseiten nennen: nur die eigenen
// Paare, mit ihren Plätzen in diesem Turnier. Bei einem gemeinsam getanzten Turnier sind das die des Teilergebnisses
// (F I 7.1.10), für das führende ebenso wie für den Partner. Wer Plätze eines Turniers ausgibt, nimmt sie von hier.
struct Turnierendstand {
    const Turnier *getanzt = nullptr; // hat Runden, Meldungen, Wertungen und Ablauf: das führende, sonst das Turnier selbst
    bool kombiniert = false;
    // Zeilen in der Reihenfolge des gemeinsamen Ergebnisses. `geschlagen` nach F I 7.1.10.x.3/4: laut Gesamtergebnis
    // zählen nur die eigenen Paare, bei der anderen Liste die beider Turniere.
    Gesamtergebnis ergebnis;
};
Turnierendstand endstandDesTurniers(const Veranstaltung &v, const Turnier &t);
// Wird die Zeile bei der Siegerehrung aufgerufen? Die Paare der Endrunde; bei gemeinsam getanzten Turnieren auch, wer
// ohne die gemeinsame Endrunde auf den Plätzen 1 bis 3 seines Turniers steht.
bool gehoertZurSiegerehrung(const Turnierendstand &e, const Ergebniszeile &z);
// Dazu das Kleine Finale: wer auf der Siegerehrungsliste (Papier und Tablet) steht (MT3-7).
bool stehtAufSiegerehrungsliste(const Turnierendstand &e, const Ergebniszeile &z);

// Vermerk für den Turnierbericht unter „besondere Vorkommnisse“ (F I 6.2.7);
// leer, wenn nicht kombiniert. `englisch`: englischer Text.
std::string kombinationsvermerk(const Veranstaltung &v, const Turnier &t, bool englisch = false);

} // namespace tz
