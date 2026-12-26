// Veranstaltung der ESV als neue Veranstaltung im Programm anlegen
// (docs/schnittstelle-esv.md Abschnitt 9, „Veranstaltung laden“).
//
// Zwei Teile: `EsvVeranstaltungslader` holt die Daten (nur lesend, in der
// Reihenfolge der Doku: Liste, Veranstaltung, Startliste), `veranstaltungAusEsv`
// baut daraus das Datenmodell. Übernommen werden Turnierstätte, Flächen,
// Turniere mit ESV-Turnier-ID, Wertungsrichter und Turnierleitung, Starter mit
// DTV-Nummern, Startbuch und Meldungen. Ergebnisse gibt es bei der ESV nicht
// zu lesen.
#pragma once

#include "esvclient.h"
#include "kern/modell.h"

namespace tz {

struct EsvVeranstaltungsdaten {
    EsvVeranstaltung veranstaltung;
    EsvStartliste startliste;
};

// Übernimmt das Programm dieses Turnier? Einzelwettbewerbe Standard, Latein
// und Kombination, Formationen Standard/Latein und die JMD-Wettbewerbe
// (Formation, Small Group, Solo, Duo); sonst steht in `grund`, warum nicht.
// Für JMD hat das Regelwerk noch keinen Ablauf: Die Turniere werden angelegt,
// der Bericht sagt es.
bool esvTurnierUebernehmbar(const EsvTurnier &t, QString *grund = nullptr);

// Schlüssel der ESV in die Begriffe des Programms (Regelwerksdatei dtv-tso-*.json).
QString esvStartgruppeLang(const QString &schluessel); // „Hgr“ → „Hauptgruppe“, „Jug/Hgr“ → „Jugend/Hauptgruppe“
QString esvTurnierartLang(const QString &schluessel);  // „Std“ → „Standard“; Unbekanntes bleibt
QString esvLigaLang(const QString &schluessel);        // „1BL“ → „1. Bundesliga“; Klassen und Unbekanntes bleiben
// Wettbewerbsart im Programm: „FormationStdLat“ → „Formation“ (Regelwerksdatei);
// JMD behält den Schlüssel der ESV („FormationJMD“, „SmallGroup“, „Solo“, „Duo“ …).
QString esvWettbewerbsartIntern(const QString &schluessel);
bool esvIstJmd(const QString &wettbewerbsart);
QString esvTurnierKurz(const EsvTurnier &t);           // „Hauptgruppe D Standard“, „Formation Hauptgruppe 1. Bundesliga Latein“

struct EsvImportbericht {
    int turniere = 0, starter = 0, meldungen = 0, wertungsrichter = 0;
    QStringList hinweise; // was nicht eins zu eins ging, als Sätze
};

// Neue Veranstaltung aus den Daten. `turniere`: ESV-Turnier-IDs, die
// übernommen werden sollen (leer = alle). Nicht übernehmbare bleiben weg und
// stehen im Bericht.
Veranstaltung veranstaltungAusEsv(const EsvVeranstaltungsdaten &daten, const QList<int> &turniere = {}, EsvImportbericht *bericht = nullptr);

// --- Startliste erneut laden (additiv 2026-12-26; docs/anforderungen-dtv.md 1.2 bis 1.2.4, 1.2.10) ---

struct EsvAbgleichbericht {
    int neu = 0;           // Meldungen dazugekommen
    int abgemeldet = 0;    // neu als abgemeldet geführt
    int entfernt = 0;      // von der ESV nicht mehr genannt
    int gesperrt = 0;      // wegen Startsperre entfernt
    int aktualisiert = 0;  // Starter mit neu geschriebenen Stammdaten und Startbuch
    QStringList hinweise;
    QString fehler;        // nicht leer: nichts übernommen
};
// Darf die Startliste noch einmal geladen werden? Leer = ja. Nur Veranstaltungen aus der ESV;
// nach dem finalen Meldestand nur, solange kein Turnier begonnen hat.
QString esvAbgleichGrund(const Veranstaltung &v);
// Überschreibt Stammdaten, Startbuch und Meldungen mit dem Stand der ESV. Stehen bleiben
// Startnummern, Check-in, von Hand Gemeldetes und Abmeldungen im Programm (sie gehen vor);
// begonnene Turniere behalten ihr Starterfeld.
EsvAbgleichbericht aktualisiereAusEsv(Veranstaltung &v, const EsvVeranstaltungsdaten &daten);
// Am Vortag und an den Veranstaltungstagen fehlt der finale Meldestand.
bool esvMeldestandFehlt(const Veranstaltung &v, const QDate &heute);
QString esvMeldestandText(int status); // „final“, „nicht final“ …

// Stammdaten eines Lizenzträgers der ESV in eine Person der Veranstaltung:
// Name (mit Titel), Verein, LTV, Nation und, wenn geliefert, die WDSF-ID.
// Was die ESV nicht nennt, bleibt stehen. true: es hat sich etwas geändert.
bool uebernimmEsvStammdaten(Wertungsrichter &w, const EsvLizenztraeger &l);
bool uebernimmEsvStammdaten(Funktionaer &f, const EsvLizenztraeger &l);

class EsvVeranstaltungslader : public QObject {
    Q_OBJECT
public:
    explicit EsvVeranstaltungslader(EsvClient &client, QObject *eltern = nullptr);

    void ladeListe();
    void ladeDaten(int veranstaltung); // Veranstaltung und Startliste
    void abbrechen();                  // danach kommt kein Signal mehr

signals:
    void listeGeladen(const QList<tz::EsvVeranstaltungKurz> &liste);
    void datenGeladen(const tz::EsvVeranstaltungsdaten &daten);
    void fehlgeschlagen(const QString &text);

private:
    EsvClient &m_client;
    EsvVeranstaltungsdaten m_daten;
    int m_lauf = 0; // verwirft Antworten eines abgebrochenen Laufs
    int m_offen = 0;
};

} // namespace tz
