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

#include <QHash>

namespace tz {

struct EsvVeranstaltungsdaten {
    EsvVeranstaltung veranstaltung;
    EsvStartliste startliste;
    // Alle Lizenzträger, zusammen mit der Startliste geladen (1.4); leer = nicht geliefert, siehe `hinweise`.
    QList<EsvLizenztraeger> lizenztraeger;
    int lizenzjahr = 0;
    // Wettbewerbsart → alle Starter, nur für Turniere mit Nachmeldeerlaubnis (5.1).
    QHash<QString, QList<EsvStarter>> nachmelder;
    QStringList hinweise; // was beim Laden der Zusatzlisten nicht ging
};

// Übernimmt das Programm dieses Turnier? Einzelwettbewerbe Standard, Latein
// und Kombination, Formationen Standard/Latein und die JMC-Wettbewerbe
// (Formation, Small Group, Solo, Duo) sowie Solo und Duo in Standard und Latein
// (Annahme: Schlüssel Solo/Duo mit Turnierart Std/Lat); sonst steht in `grund`, warum nicht.
// Führt das gewählte Regelwerk JMC nicht (TSO 2026), werden die Turniere nur
// angelegt; der Bericht sagt es.
bool esvTurnierUebernehmbar(const EsvTurnier &t, QString *grund = nullptr);

// Schlüssel der ESV in die Begriffe des Programms (Regelwerksdatei dtv-tso-*.json).
QString esvStartgruppeLang(const QString &schluessel); // „Hgr“ → „Hauptgruppe“, „Jug/Hgr“ → „Jugend/Hauptgruppe“
QString esvTurnierartLang(const QString &schluessel);  // „Std“ → „Standard“; Unbekanntes bleibt
QString esvLigaLang(const QString &schluessel);        // „1BL“ → „1. Bundesliga“; Klassen und Unbekanntes bleiben
// Wettbewerbsart im Programm: „FormationStdLat“ → „Formation“ (Regelwerksdatei);
// JMC behält den Schlüssel der ESV („FormationJMC“, „SmallGroup“, „Solo“, „Duo“ …).
// Solo/Duo mit Turnierart Std/Lat sind die Arten „SoloStdLat“ und „Synchro Duo“.
QString esvWettbewerbsartIntern(const QString &schluessel, const QString &turnierart = {});
// JMC-Wettbewerb (Formation, Small Group, Solo, Duo)? Solo/Duo Std/Lat nicht.
bool esvIstJmc(const QString &wettbewerbsart, const QString &turnierart = {});
bool esvIstSoloDuoStdLat(const QString &wettbewerbsart, const QString &turnierart);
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
// Darf die Startliste geladen werden? Leer = ja. Nur Veranstaltungen aus der ESV und solche mit einem
// WDSF-Turnier, dessen Turniernummer des DTV nachgetragen ist (oder dessen WDSF-Nummer die ESV nennt);
// nach dem finalen Meldestand nur, solange kein Turnier begonnen hat.
QString esvAbgleichGrund(const Veranstaltung &v);
// Überschreibt Stammdaten, Startbuch und Meldungen mit dem Stand der ESV. Stehen bleiben
// Startnummern, Check-in, von Hand Gemeldetes und Abmeldungen im Programm (sie gehen vor);
// begonnene Turniere behalten ihr Starterfeld.
// WDSF-Turniere, die nicht aus der ESV stammen, werden dabei mit ihrem Turnier der ESV verknüpft
// (esvZuordnung) und ergänzt: Uhrzeit, Startgeld, Fläche, Turnierleitung, DTV-Nummern. Starter und Offizielle,
// die schon von der WDSF da sind, werden wiedererkannt (abgleich/personenabgleich.h), nicht doppelt angelegt.
EsvAbgleichbericht aktualisiereAusEsv(Veranstaltung &v, const EsvVeranstaltungsdaten &daten);
// Turniere der ESV → Index der noch nicht verknüpften WDSF-Turniere in `v`: gleiche Turniernummer, sonst die
// WDSF-Nummer. Widersprechen Turnierart, Startgruppe oder WDSF-Nummer, bleibt das Turnier weg und steht in `hinweise`.
QHash<int, int> esvZuordnung(const Veranstaltung &v, const EsvVeranstaltung &e, QStringList *hinweise = nullptr);
// Am Vortag und an den Veranstaltungstagen fehlt der finale Meldestand.
bool esvMeldestandFehlt(const Veranstaltung &v, const QDate &heute);
QString esvMeldestandText(int status); // „final“, „nicht final“ …

// Stammdaten eines Lizenzträgers der ESV in eine Person der Veranstaltung:
// Name (mit Titel), Verein, LTV, Nation und, wenn geliefert, die WDSF-ID.
// Was die ESV nicht nennt, bleibt stehen. true: es hat sich etwas geändert.
bool uebernimmEsvStammdaten(Wertungsrichter &w, const EsvLizenztraeger &l);
bool uebernimmEsvStammdaten(Funktionaer &f, const EsvLizenztraeger &l);

// Wettbewerbsart eines Turniers als Schlüssel der ESV („Formation“ → „FormationStdLat“).
QString esvWettbewerbsartSchluessel(const Turnier &t);
// Nachmelder mit den Daten der ESV anlegen oder ergänzen (5.1): Stammdaten und Startbuch. Nennt die ESV keine
// Namen (1.6.2), bleiben die eingetragenen stehen und änderbar. false: ohne Personen geliefert.
bool uebernimmNachmelder(Starter &s, const EsvStarter &es, const Turnier &t);
// Passt der Eintrag der ESV zu diesem Starter (Starter-ID oder dieselben Personen)?
bool istDerselbeStarter(const Starter &s, const EsvStarter &es);

class EsvVeranstaltungslader : public QObject {
    Q_OBJECT
public:
    explicit EsvVeranstaltungslader(EsvClient &client, QObject *eltern = nullptr);

    void ladeListe();
    // Veranstaltung, Startliste und alle Lizenzträger. Fehlen nur die Lizenzträger, kommt der Rest mit Hinweis.
    void ladeDaten(int veranstaltung);
    // Startliste zu dieser Veranstaltung. Ist sie noch keiner der ESV zugeordnet, sucht der Lader im Zeitraum
    // die Veranstaltung, zu der eines ihrer WDSF-Turniere gehört.
    void ladeStartliste(const Veranstaltung &v);
    void abbrechen();                  // danach kommt kein Signal mehr

signals:
    void listeGeladen(const QList<tz::EsvVeranstaltungKurz> &liste);
    void datenGeladen(const tz::EsvVeranstaltungsdaten &daten);
    void fehlgeschlagen(const QString &text);

private:
    void sucheIn(int lauf, const Veranstaltung &v, QList<int> kandidaten, const QString &letzterFehler);
    void ladeZusatz(int lauf);
    void ladeNachmelder(int lauf, QStringList arten);

    EsvClient &m_client;
    EsvVeranstaltungsdaten m_daten;
    QList<EsvLizenztraeger> m_lizenztraeger; // je Lader und Jahr nur einmal abrufen
    int m_lizenzjahr = 0;
    int m_lauf = 0; // verwirft Antworten eines abgebrochenen Laufs
    int m_offen = 0;
};

} // namespace tz
