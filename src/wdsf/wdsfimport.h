// Veranstaltung der WDSF (alle Wettbewerbe an einem Ort, „event group“) als
// neue Veranstaltung im Programm anlegen (docs/schnittstelle-wdsf.md
// Abschnitt 7, „Veranstaltung laden“).
//
// Zwei Teile: `WdsfVeranstaltungslader` holt die Daten (nur lesend),
// `veranstaltungAusWdsf` baut daraus das Datenmodell. Übernommen werden
// Wettbewerbe, Wertungsrichter und Chairperson, Paare mit Startnummer und
// MIN. Ergebnisse und Wertungen werden nicht übernommen.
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
// für Paare; sonst steht in `grund`, warum nicht.
bool wdsfWettbewerbUebernehmbar(const WdsfWettbewerb &w, QString *grund = nullptr);

// Begriffe der WDSF in die des Programms (Regelwerksdatei wdsf-*.json).
QString wdsfTurnierform(const QString &art);         // „WORLD OPEN NS“ → „WDSF World Open“
QString wdsfStartgruppe(const QString &altersgruppe); // „JUNIOR II“ → „Junior II“
QString wdsfTurnierart(const QString &disziplin);     // „LATIN“ → „Latein“; leer = unbekannt

struct WdsfImportbericht {
    int turniere = 0, paare = 0, meldungen = 0, wertungsrichter = 0;
    QStringList hinweise; // was nicht eins zu eins ging, als Sätze
};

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
    void ladeDaten(const WdsfGruppe &gruppe, const QList<WdsfWettbewerb> &wettbewerbe);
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
