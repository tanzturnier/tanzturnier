// Veranstaltung der WDSF (alle Wettbewerbe an einem Ort, „event group“) als
// neue Veranstaltung im Programm anlegen (docs/schnittstelle-wdsf.md
// Abschnitt 7, „Veranstaltung laden“).
//
// Zwei Teile: `WdsfVeranstaltungslader` holt die Daten (nur lesend),
// `veranstaltungAusWdsf` baut daraus das Datenmodell. Übernommen werden
// Wettbewerbe, Wertungsrichter und Chairperson, Paare mit Startnummer und
// MIN, Formationen mit Teamnamen und Thema. Ergebnisse und Wertungen werden
// nicht übernommen.
#pragma once

#include "kern/modell.h"
#include "wdsfclient.h"

#include <functional>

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
bool wdsfWettbewerbUebernehmbar(const WdsfWettbewerb &w, QString *grund = nullptr);

// Begriffe der WDSF in die des Programms (Regelwerksdatei wdsf-*.json).
QString wdsfTurnierform(const QString &art);         // „WORLD OPEN NS“ → „WDSF World Open“
QString wdsfStartgruppe(const QString &altersgruppe); // „JUNIOR II“ → „Junior II“
QString wdsfTurnierart(const QString &disziplin);     // „LATIN“, „FORMATION LATIN“ → „Latein“; leer = unbekannt
QString wdsfWettbewerbsart(const QString &disziplin); // „Einzel“ oder „Formation“
bool wdsfSolo(const QString &disziplin);              // „SOLO LATIN“, „SOLO STANDARD“

struct WdsfImportbericht {
    int turniere = 0, wertungsrichter = 0; // nur beim Anlegen einer Veranstaltung
    int paare = 0, meldungen = 0;          // neu angelegte Starter, neue Meldungen
    int wertungsrichterNeu = 0, offizielleNeu = 0;
    int nummernGeaendert = 0; // Startnummern schon gemeldeter Paare angeglichen
    int ergaenzt = 0;         // bekannte Starter, bei denen MIN, Paar-ID oder Land nachgetragen wurde
    bool gerichtGesetzt = false; // Wertungsgericht des Turniers neu zugeteilt
    QStringList hinweise; // was nicht eins zu eins ging, als Sätze
};

// Offizielle und Startliste eines Wettbewerbs in ein Turnier der Veranstaltung
// übernehmen; das Turnier kann schon Wertungsrichter und Meldungen haben.
// Bekannte Personen und Paare werden wiedererkannt (MIN, Paar-ID, sonst Name)
// und nur ergänzt, nie überschrieben; niemand wird abgemeldet oder entfernt.
// Hat das Turnier schon Runden, bleiben Wertungsgericht, Meldungen und
// Startnummern stehen, und der Bericht nennt die Abweichungen.
struct WdsfUebernahme {
    bool offizielle = true;
    bool startliste = true;
};
void uebernimmWdsfWettbewerb(Veranstaltung &v, Turnier &turnier, const WdsfWettbewerbsdaten &d, const WdsfUebernahme &was,
                             WdsfImportbericht &bericht, const std::function<QString(const QString &)> &nation = {});

// Neue Veranstaltung aus den Daten. Wettbewerbe, die nicht übernehmbar sind,
// bleiben weg und stehen im Bericht. `nation` wandelt den Ländernamen der WDSF
// („Germany“) in das Kürzel des Programms („GER“); ohne sie bleibt der Name.
Veranstaltung veranstaltungAusWdsf(const WdsfVeranstaltungsdaten &daten, const QString &titel, WdsfImportbericht *bericht = nullptr,
                                   const std::function<QString(const QString &)> &nation = {});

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
    void fehler(const WdsfFehler &f);

    WdsfClient &m_client;
    WdsfVeranstaltungsdaten m_daten;
    int m_lauf = 0; // verwirft Antworten eines abgebrochenen Laufs
    int m_offen = 0, m_gesamt = 0;
    bool m_gescheitert = false;
};

} // namespace tz
