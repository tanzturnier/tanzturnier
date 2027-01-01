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
#include "abgleich/importpunkt.h"
#include "kern/modell.h"

#include <QHash>

namespace tz {

struct EsvVeranstaltungsdaten {
    EsvVeranstaltung veranstaltung;
    EsvStartliste startliste;
    // Alle Lizenzträger, zusammen mit der Startliste geladen (1.4); leer = nicht geliefert, siehe `hinweise`.
    QList<EsvLizenztraeger> lizenztraeger;
    int lizenzjahr = 0;        // Jahr, für das die Lizenzen gelten
    int lizenzjahrGefragt = 0; // das der Veranstaltung; die ESV kann für ein anderes geantwortet haben
    // Wettbewerbsart → alle Starter, nur für Turniere mit Nachmeldeerlaubnis (5.1).
    QHash<QString, QList<EsvStarter>> nachmelder;
    QStringList hinweise; // was beim Laden der Zusatzlisten nicht ging
};

// Übernimmt das Programm dieses Turnier? Einzelwettbewerbe Standard, Latein
// und Kombination, Formationen Standard/Latein und die JMC-Wettbewerbe
// (Formation, Small Group, Solo, Duo) sowie Solo (auch „SoloMaennlich“ und „SoloWeiblich“)
// und Duo in Standard und Latein (Turnierart Std/Lat); sonst steht in `grund`, warum nicht.
// Führt das gewählte Regelwerk JMC nicht (TSO 2026), werden die Turniere nur
// angelegt; der Bericht sagt es.
bool esvTurnierUebernehmbar(const EsvTurnier &t, QString *grund = nullptr);

// Schlüssel der ESV in die Begriffe des Programms (Regelwerksdatei dtv-tso-*.json).
QString esvStartgruppeLang(const QString &schluessel); // „Hgr“ → „Hauptgruppe“, „Jug/Hgr“ → „Jugend/Hauptgruppe“
QString esvTurnierartLang(const QString &schluessel);  // „Std“ → „Standard“, „TG“ → „Standard“; Unbekanntes bleibt
// Ein Tanz als Turnierart (Klasse E): „TG“ → „Tango“, dazu die Turnierart „Standard“; leer = kein Tanz.
QString esvEinzeltanz(const QString &schluessel, QString *turnierart = nullptr);
QString esvLigaLang(const QString &schluessel);        // „1BL“ → „1. Bundesliga“; Klassen und Unbekanntes bleiben
// Wettbewerbsart im Programm: „FormationStdLat“ → „Formation“ (Regelwerksdatei);
// JMC behält den Schlüssel der ESV („FormationJMC“, „SmallGroup“, „Solo“, „Duo“ …).
// Solo/Duo mit Turnierart Std/Lat sind die Arten „SoloStdLat“ und „Synchro Duo“.
QString esvWettbewerbsartIntern(const QString &schluessel, const QString &turnierart = {});
// Turnierform im Programm; weicht bei Einladung und 1. Bundesliga von der ESV ab.
QString esvTurnierformIntern(const EsvTurnier &t);
// JMC-Wettbewerb (Formation, Small Group, Solo, Duo)? Solo/Duo Std/Lat nicht.
bool esvIstJmc(const QString &wettbewerbsart, const QString &turnierart = {});
bool esvIstSoloDuoStdLat(const QString &wettbewerbsart, const QString &turnierart);
QString esvTurnierKurz(const EsvTurnier &t);           // „Hauptgruppe D Standard“, „Formation Hauptgruppe 1. Bundesliga Latein“

struct EsvImportbericht {
    int turniere = 0, starter = 0, meldungen = 0, wertungsrichter = 0;
    QList<Importpunkt> punkte; // was fehlt, was zu tun ist, Stand; in dieser Reihenfolge
    QStringList hinweise;      // dasselbe als Text, je Punkt einer mit allen Einzelheiten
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
// Starter, die in einem WDSF-Turnier schon von der WDSF da sind, werden wiedererkannt
// (abgleich/personenabgleich.h), nicht doppelt angelegt.
EsvAbgleichbericht aktualisiereAusEsv(Veranstaltung &v, const EsvVeranstaltungsdaten &daten);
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
// Namen, bleiben die eingetragenen stehen und änderbar. false: ohne Personen geliefert.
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
    void abbrechen();                  // danach kommt kein Signal mehr

signals:
    void schritt(const QString &text); // was gerade geladen wird, als Satz für die Oberfläche
    void listeGeladen(const QList<tz::EsvVeranstaltungKurz> &liste);
    void datenGeladen(const tz::EsvVeranstaltungsdaten &daten);
    void fehlgeschlagen(const QString &text);

private:
    void ladeZusatz(int lauf);
    void ladeNachmelder(int lauf, QStringList arten);

    EsvClient &m_client;
    EsvVeranstaltungsdaten m_daten;
    QList<EsvLizenztraeger> m_lizenztraeger; // je Lader und Jahr nur einmal abrufen
    int m_lizenzjahr = 0, m_lizenzjahrGefragt = 0;
    QString m_jahrhinweis;
    int m_lauf = 0; // verwirft Antworten eines abgebrochenen Laufs
    int m_offen = 0;
};

} // namespace tz
