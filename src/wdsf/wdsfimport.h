// Veranstaltung der WDSF (alle Wettbewerbe an einem Ort, „event group“) als
// neue Veranstaltung im Programm anlegen (docs/schnittstelle-wdsf.md
// Abschnitt 7, „Veranstaltung laden“).
//
// Zwei Teile: `WdsfVeranstaltungslader` holt die Daten (nur lesend),
// `veranstaltungAusWdsf` baut daraus das Datenmodell. Übernommen werden
// Wettbewerbe, Wertungsrichter und Chairperson, Paare mit Startnummer und
// MIN, Formationen mit Teamnamen und Thema, auf Wunsch die Runden mit ihren
// Wertungen (uebernimmWdsfErgebnisse).
#pragma once

#include "kern/modell.h"
#include "wdsfclient.h"

#include <QHash>
#include <QSet>

#include <functional>
#include <set>

namespace tz {

struct WdsfWettbewerbsdaten {
    WdsfWettbewerb wettbewerb;
    QList<WdsfOffizieller> offizielle; // mit Aufgabe, Buchstabe, MIN
    QList<WdsfTeilnehmer> teilnehmer;  // mit Athleten
};
struct WdsfVeranstaltungsdaten {
    WdsfGruppe gruppe;
    QList<WdsfWettbewerbsdaten> wettbewerbe;
};

// Kann das Programm diesen Wettbewerb führen? Standard, Latein und Zehn Tänze
// für Paare, Solo und Formationen Standard und Latein; sonst steht in `grund`,
// warum nicht.
// Wettbewerbe in Deutschland lassen sich nur mit `ohneEsv` aus der WDSF anlegen (wdsfErstEsvGrund).
bool wdsfWettbewerbUebernehmbar(const WdsfWettbewerb &w, QString *grund = nullptr, bool ohneEsv = false);

// WDSF-Turniere in Deutschland kommen zuerst aus der ESV, erst danach folgt die WDSF (Anforderung 1.1
// des DTV; docs/schnittstelle-esv.md 9.5b). Nicht leer: Der Wettbewerb findet in Deutschland statt und
// `turnier` stammt nicht aus der ESV; dann wird nichts übernommen.
QString wdsfErstEsvGrund(const WdsfWettbewerb &w, const Turnier &turnier);

// Begriffe der WDSF in die des Programms (Regelwerksdatei wdsf-*.json).
QString wdsfTurnierform(const QString &art);         // „WORLD OPEN NS“ → „WDSF World Open“
QString wdsfStartgruppe(const QString &altersgruppe); // „JUNIOR II“ → „Junior II“
QString wdsfTurnierart(const QString &disziplin);     // „LATIN“, „FORMATION LATIN“ → „Latein“; leer = unbekannt
QString wdsfWettbewerbsart(const QString &disziplin); // „Einzel“ oder „Formation“
QString wdsfEinzeltanz(const QString &disziplin);     // „SAMBA“, „SOLO CHA CHA CHA“ → „Samba“, „Cha-Cha-Cha“; leer = kein Einzeltanz
// Standard, Latein, Kombination oder ein einzelner Tanz daraus, auch als „PD …“, „RISING STAR …“, „SOLO …“.
// Alles andere (Salsa Shine, Jazz, Show Dance …) wird mit dem Namen der Disziplin als Turnierart übernommen.
bool wdsfDisziplinBekannt(const QString &disziplin);
bool wdsfSolo(const QString &disziplin);              // „SOLO LATIN“, „SOLO STANDARD“

// Wettbewerbsart und Turnierart des Regelwerks zu einem Wettbewerb außerhalb der Paarturniere:
// Solo, Synchro, Choreographic, ShowDance, Team Match, Caribbean, Stage, Hip Hop, Folklore, Street
// und Smooth. Die Kategorie (Solo weiblich, Duo, Small Team …) steht bei der WDSF teils nur im
// Namen des Wettbewerbs. Leere Felder: nichts Passendes, oder nicht eindeutig.
struct WdsfArt {
    std::string wettbewerbsart, turnierart;
};
WdsfArt wdsfArtDesWettbewerbs(const WdsfWettbewerb &w, const Regelwerk &regeln);
// Turnierform und Startgruppe mit der Professional Division und den Rising Stars, die in der
// Disziplin oder im Namen stehen: „PD LATIN“, „WORLD CHAMPIONSHIP“, „ADULT“ → „WDSF PD WM“, „PD Adult“.
std::pair<std::string, std::string> wdsfFormUndGruppe(const WdsfWettbewerb &w, const Regelwerk &regeln);

struct WdsfImportbericht {
    int turniere = 0, wertungsrichter = 0; // nur beim Anlegen einer Veranstaltung
    int paare = 0, meldungen = 0;          // neu angelegte Starter, neue Meldungen
    int wertungsrichterNeu = 0, offizielleNeu = 0;
    int nummernGeaendert = 0; // Startnummern schon gemeldeter Paare angeglichen
    int ergaenzt = 0;         // bekannte Starter, bei denen MIN, Paar-ID oder Land nachgetragen wurde
    bool gerichtGesetzt = false; // Wertungsgericht des Turniers neu zugeteilt
    // Ergebnisse (uebernimmWdsfErgebnisse)
    int runden = 0;    // übernommene Runden
    int turniereMitErgebnissen = 0;
    int ohneErgebnisse = 0; // Turniere, zu denen die WDSF noch keine Ergebnisse führt; kein Hinweis, sondern der Normalfall vorher
    int abgeschlossen = 0; // davon mit Endergebnis als abgeschlossen übernommen
    int rundenVerworfen = 0; // Runden des Turniers, für die jetzt der Stand der WDSF gilt
    int rundenUnveraendert = 0; // Runden, zu denen die WDSF nichts anderes hat: sie bleiben, wie sie hier stehen
    int rundenRoh = 0; // davon abweichend vom Rundenplan des Regelwerks angelegt
    int plaetzeVerglichen = 0, plaetzeGleich = 0; // Plätze des Programms gegen die der WDSF
    QString ohneEndergebnis; // Endrunde erwartet, aber kein vollständiges Ergebnis: der Grund
    QString nichtZugeordnet; // Starter oder Wertungsrichter mit Wertungen, die das Programm nicht zuordnen kann
    // Zuordnung des letzten Laufs von uebernimmWdsfWettbewerb, für die Ergebnisse:
    QHash<int, int> starterZuTeilnehmer;  // Teilnehmer-ID der WDSF → Starter-ID
    QHash<int, int> richterZuOffiziellem; // Offiziellen-ID der WDSF → Wertungsrichter-ID
    std::set<int> toleranzGenannt;        // Runden (Index), zu denen die WDSF eine Toleranz nennt; sonst steht dort die Vorgabe des Regelwerks
    QStringList hinweise; // was nicht eins zu eins ging, als Sätze
};

// Offizielle und Startliste eines Wettbewerbs in ein Turnier der Veranstaltung
// übernehmen; das Turnier kann schon Wertungsrichter und Meldungen haben.
// Bekannte Personen und Paare, auch die aus der ESV, werden wiedererkannt (abgleich/personenabgleich.h)
// und nur ergänzt, nie überschrieben; niemand wird abgemeldet oder entfernt.
// Hat das Turnier schon Runden, bleiben Wertungsgericht, Meldungen und
// Startnummern stehen, und der Bericht nennt die Abweichungen.
struct WdsfUebernahme {
    bool offizielle = true;
    bool startliste = true;
    // Runden mit Wertungen, soweit die WDSF sie hat; braucht Offizielle und Startliste.
    bool ergebnisse = false;
    // Nur mit `ergebnisse`: Runden, die das Turnier schon hat, vorher verwerfen.
    bool rundenErsetzen = false;
    // Auch ersetzen, was hier anders steht als bei der WDSF (eigene Ausfälle, Disqualifikationen, Starter, Plätze, Wertungen,
    // Stichrunden). false: Die Runden bleiben dann stehen. Der Bericht nennt die Startnummern in beiden Fällen.
    bool auchAbweichende = true;
    // Turnier in Deutschland trotzdem ohne ESV übernehmen; nur nach ausdrücklicher Bestätigung im Dialog.
    bool ohneEsv = false;
};
void uebernimmWdsfWettbewerb(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, const WdsfUebernahme &was,
                             WdsfImportbericht &bericht, const std::function<QString(const QString &)> &nation = {});

// Ergebnisse des Wettbewerbs als Runden ins Turnier: Kreuze der Vor- und
// Zwischenrunden, Plätze der Endrunde, absolute Wertung (TQ, MM, PS, CP). Für
// den Wechsel der Software mitten im Turnier und für abgeschlossene Turniere.
// Vorher muss uebernimmWdsfWettbewerb mit demselben `bericht` gelaufen sein
// (Zuordnung der Paare und Wertungsrichter); das Turnier darf keine Runden
// haben. Die Runden entstehen über den Ablauf des Programms (kern/ablauf.h);
// führt die WDSF eine Runde anders als der Rundenplan des Regelwerks, steht sie
// wie bei der WDSF und der Bericht nennt es. Der Ablauf steht danach an der
// letzten Runde bei der Wertung. Liegt das Endergebnis vor und ist der
// Wettbewerb vorbei (bei der WDSF „Closed“ oder Turniertag vor `jetzt`), ist das
// Turnier abgeschlossen, ohne erfundene Beginn- und Endzeit. Am Turniertag
// selbst bleibt der Abschluss von Hand: Er gibt das Ergebnis im Saal frei. `jetzt`: ISO 8601, Beginn des Turniers im
// Programm. false = nichts übernommen.
struct Regelwerk;
bool uebernimmWdsfErgebnisse(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, const Regelwerk &regeln,
                             WdsfImportbericht &bericht, const std::string &jetzt);

// Alles nach `was` in einem Zug, für die Dialoge: mit `rundenErsetzen` fallen
// zuerst die Runden des Turniers weg (nur wenn die WDSF mindestens so viele
// Runden, die Wertungen, das Endergebnis und den Abschluss hat wie das Turnier; weicht er ab, siehe `auchAbweichende`), dann Offizielle und Startliste, dann die Ergebnisse. Das Regelwerk
// ist das des Turniers (regelnDesTurniers). Steht wdsfErstEsvGrund entgegen, bleibt alles, wie es ist, und der Bericht nennt es.
int wdsfRundenzahl(const WdsfWettbewerbsdaten &d); // Runden, zu denen die WDSF Wertungen hat
void uebernimmWdsf(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, WdsfUebernahme was, WdsfImportbericht &bericht,
                   const std::function<QString(const QString &)> &nation, const std::string &jetzt);

// Nummer des Wettbewerbs bei der WDSF, 0 = keine. Steht in Turnier::wdsfNummer.
// Dateien vom 2026-12-24 vor der Trennung führten sie in der Turniernummer:
// Bei einem WDSF-Turnier ohne WDSF-Nummer gilt deshalb die Turniernummer, wenn
// sie eine Zahl ist. Die nächste Übernahme trägt sie ins richtige Feld um.
int wdsfWettbewerbsnummer(const Turnier &t);

// --- Weltrangliste und Sternpaare (wdsfrangliste.cpp) ---------------------------

// Welche Rangliste gehört zum Turnier? Altersgruppe und Disziplin in der
// Schreibweise der WDSF, Division „General“, Stand am Ersten des Turniermonats
// (Grundlage der Freilose, WRL-Regeln § 7). false mit Grund, wenn es zum
// Turnier keine Paar-Rangliste gibt (Formation, Solo, kein WDSF-Turnier).
bool wdsfRanglisteZumTurnier(const Turnier &t, WdsfRanglistenFilter &filter, QString *grund = nullptr);

// Eine Zeile der Rangliste, dem Turnier gegenübergestellt.
struct WdsfSternzeile {
    int platz = 0, punkte = 0;
    QString name, land;
    int starterId = 0;   // 0 = nicht in diesem Turnier gemeldet
    int startnummer = 0;
    bool startet = false;    // gemeldet und nicht abgemeldet oder fehlend
    bool vorschlag = false;  // Freilos nach Platz und Höchstzahl
    int gesetztFuerRunde = 0; // Stand im Turnier
};
struct WdsfSternvorschlag {
    QList<WdsfSternzeile> zeilen; // Reihenfolge der Rangliste
    int paare = 0;       // startende Paare im Turnier
    int inRangliste = 0; // davon in der Rangliste gefunden
    int hoechstens = -1; // Freilose laut Rundentabelle des Regelwerks, -1 = keine Angabe
    int grenze = 50;     // nur bis zu diesem Platz gibt es ein Freilos (Competition Management 1.13)
};
// Ordnet die Rangliste den Meldungen zu (Kennung des Paares, sonst beide MIN)
// und schlägt die Freilose vor: die bestplatzierten startenden Paare bis zur
// Höchstzahl, nur Plätze 1 bis `grenze`.
WdsfSternvorschlag wdsfSternpaare(const Veranstaltung &v, const Turnier &t, const QList<WdsfRanglistenplatz> &rangliste, const Regelwerk &regeln);
// Schreibt die Plätze in die Meldungen (Meldung::weltranglistenplatz, Stand im
// Turnier) und setzt die Freilose: `gesetzt` (Starter-IDs) bekommt „gesetzt
// für Runde 2“, wer bisher gesetzt war und nicht mehr gewählt ist, verliert
// es. Hat das Turnier schon Runden, bleiben die Freilose, wie sie sind.
// Rückgabe: Zahl der geänderten Freilose.
int uebernimmSternpaare(Turnier &t, const WdsfSternvorschlag &vorschlag, const QSet<int> &gesetzt, const QDate &stand);

// Neue Veranstaltung aus den Daten. Wettbewerbe, die nicht übernehmbar sind,
// bleiben weg und stehen im Bericht. `nation` wandelt den Ländernamen der WDSF
// („Germany“) in das Kürzel des Programms („GER“); ohne sie bleibt der Name.
// `ohneEsv`: Wettbewerbe in Deutschland trotzdem anlegen (docs/schnittstelle-esv.md 9.5b).
Veranstaltung veranstaltungAusWdsf(const WdsfVeranstaltungsdaten &daten, const QString &titel, WdsfImportbericht *bericht = nullptr,
                                   const std::function<QString(const QString &)> &nation = {}, bool ohneEsv = false);

// Holt eine Veranstaltung in zwei Schritten: erst die Wettbewerbe der Gruppe
// (zur Auswahl), dann zu den gewählten die Offiziellen und die Teilnehmer.
// Jeder Teilnehmer braucht einen eigenen Abruf, weil Namen und MIN der
// einzelnen Personen nur dort stehen.
class WdsfVeranstaltungslader : public QObject {
    Q_OBJECT
public:
    explicit WdsfVeranstaltungslader(WdsfClient &client, QObject *eltern = nullptr);

    void ladeWettbewerbe(const WdsfGruppe &gruppe);
    void ladeDaten(const WdsfGruppe &gruppe, const QList<WdsfWettbewerb> &wettbewerbe, const WdsfUebernahme &was = {});
    void abbrechen(); // danach kommt kein Signal mehr

signals:
    void wettbewerbeGeladen(const QList<tz::WdsfWettbewerb> &wettbewerbe);
    void fortschritt(int erledigt, int gesamt);
    void datenGeladen(const tz::WdsfVeranstaltungsdaten &daten);
    void fehlgeschlagen(const QString &text);

private:
    void schritt();
    void erledigt(); // eine Antwort weniger offen
    void fehler(const WdsfFehler &f);
    template <typename T> bool gilt(int lauf, const WdsfErgebnis<T> &e);
    void ladeWettbewerb(qsizetype i, bool status, const WdsfUebernahme &was); // `i`: Stelle des Wettbewerbs
    void nimmStatus(qsizetype i, const WdsfWettbewerb &neu);
    void nimmTeilnehmerliste(qsizetype i, const QList<WdsfTeilnehmer> &liste);
    void nimmTeilnehmer(qsizetype i, qsizetype k, WdsfTeilnehmer ganz);

    WdsfClient &m_client;
    WdsfVeranstaltungsdaten m_daten;
    int m_lauf = 0; // verwirft Antworten eines abgebrochenen Laufs
    int m_offen = 0, m_gesamt = 0;
    bool m_gescheitert = false;
    bool m_mitErgebnissen = false;
};

} // namespace tz
