// Daten der ESV-Schnittstelle „Turnierprogramme“, so wie die lesenden Aufrufe
// sie liefern (docs/schnittstelle-esv.md, Abschnitt 9). Reine Ablage ohne Logik.
//
// Gilt für beide Fassungen: 1.6.2 (Level 1) und 2.0.0-wip (Level 2). Felder,
// die es erst ab Level 2 gibt, bleiben bei 1.6.2 leer. Schlüssel der ESV
// (Wettbewerbsart, Turnierform, Startgruppe, Startklasse, Turnierart, LTV,
// Lizenz) bleiben Text in der Schreibweise der ESV: Die Listen sind zwischen
// den Fassungen gewachsen, eine feste Aufzählung würde Unbekanntes verschlucken.
// Kennungen: Veranstaltung, Turnier, Starter und Verein sind Zahlen (0 = keine),
// die Personen-ID (DTV-Nummer) ist Text.
#pragma once

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

struct EsvLandesverband {
    int id = 0;
    QString name; // Schlüssel, z. B. „TBW“
};

// Verein, Veranstalter oder Ausrichter.
struct EsvVerein {
    int id = 0;
    QString name;
    EsvLandesverband ltv;
    QString telefon, email; // nur Ausrichter der Veranstaltung
};

struct EsvVeranstaltungKurz {
    int id = 0;
    QDate von, bis;
    QString ort, titel;
};

// Funktionär oder Lizenzträger (Wertungsrichter, Turnierleiter, Beisitzer, Chairperson).
struct EsvLizenztraeger {
    QString id; // Personen-ID (DTV-Nummer)
    QString wdsfMin, lizenzNr, titel, vorname, nachname;
    EsvVerein club;
    QString staat;
    QStringList lizenzen; // z. B. „TL“, „WR-A-Std“
};

struct EsvFlaeche {
    QString id; // Bezeichnung, eindeutig in der Veranstaltung
    QString typ;
    double laenge = 0, breite = 0; // Meter
};

struct EsvTurnier {
    int id = 0;
    QDateTime von, bis;
    QString startzeit;           // wie im Tanzspiegel veröffentlicht
    QString startzeitKorrigiert; // vom Ausrichter geändert, sonst leer
    QString titel;
    EsvVerein veranstalter, ausrichter;
    QString flaeche; // EsvFlaeche::id
    QString wettbewerbsart, turnierform, startgruppe, startklasseLiga, turnierart;
    QStringList zulassung; // WDSF, EU, DTV oder Landesverbände
    bool wanderpokal = false, aufstiegsturnier = false;
    int turnierrang = 0;
    QString ranglistenId;
    int wdsfTurnierId = 0;
    QString startgebuehr; // Zahl in Euro oder freier Text
    QString bemerkungen;
    QStringList wertungsrichter; // Personen-IDs
    QString turnierleiter, beisitzer, chairman;
};

struct EsvVeranstaltung {
    int id = 0;
    QDate von, bis;
    QString staetteName, staetteAnschrift, staettePlz, staetteOrt;
    EsvVerein veranstalter, ausrichter;
    QString titel, bemerkung;
    QList<EsvLizenztraeger> wertungsrichter, funktionaere;
    QList<EsvFlaeche> flaechen;
    QList<EsvTurnier> turniere;
};

struct EsvPerson {
    QString id; // Personen-ID (DTV-Nummer)
    QString titel, vorname, nachname;
    QString geschlecht; // „m“ oder „w“
    QString wdsfMin, nationalitaet;
    bool startaufstellung = false; // ab Level 2, nur Gruppen und Formationen
};

struct EsvMeldung {
    int turnierId = 0;
    bool meldung = true; // false = Abmeldung
    QDateTime bestaetigt;
    int startNr = 0; // 0 = keine
    bool startsperre = false;
};

// Stand des Startbuchs in einer Turnierart; -1 = nicht geliefert.
struct EsvStartbuch {
    QString wettbewerbsart; // ab Level 2
    QString turnierart, startgruppe, startliga, startklasse, naechsteStartklasse;
    int punkteIst = -1, punkteZiel = -1;
    int platzierungenIst = -1, platzierungenZiel = -1;
    int minPunkte = -1, platzierungBis = -1;
    bool laufzettel = false, verwarnungSchrittbegrenzung = false;
};

struct EsvStarter {
    int id = 0;
    // Nur Formation, Small Group, Mannschaft; Trainer und Musiktitel ab Level 2.
    bool team = false;
    QString teamName, kapitaen, trainer, musikTitel;
    QList<EsvPerson> personen;
    EsvVerein club;
    QString staat;
    QList<EsvMeldung> meldungen;
    QList<EsvStartbuch> startbuch;
    // Ab Level 2, nur Gruppen und Formationen; -1 = nicht geliefert bzw. keine Grenze.
    int aufstellungMin = -1, aufstellungMax = -1, aufstellungAusland = -1;
    int aufstellungVersion = -1; // Version der Startkarte (team.aufstellungVersion); null = 0, -1 = nicht geliefert
};

struct EsvStartliste {
    // 0 = Meldungen noch nicht gestartet, 1 = Meldestand nicht final,
    // 2 = final; -1 = nicht geliefert (Gesamtliste einer Wettbewerbsart).
    int status = -1;
    QList<int> nachmeldungen; // Turnier-IDs mit Nachmeldeerlaubnis
    QList<int> digitaleStartaufstellung; // Turnier-IDs, bei denen die Teams digital aufstellen
    QList<EsvStarter> starter;
};

// Startaufstellung eines Teams für ein Turnier (GET /startaufstellung/…).
struct EsvStartaufstellung {
    int turnier = 0, mannschaft = 0;
    int startkarte = 0; // aktuelle Version der Startkarte, nur zur Anzeige: weiter die eigene senden
    int version = 0;    // Version der Aufstellung
    QDateTime erstelltAm, gelesenAm;
    QList<EsvPerson> einsatz, ersatz;
};

struct EsvRanglistenplatz {
    int starter = 0;
    int rang = 0, rangDm = 0; // Rangliste; Platz der vorhergehenden DM
    QList<EsvPerson> personen;
    EsvVerein club;
    double punkte = 0;
    int anzahlTurniere = 0;
};

struct EsvRangliste {
    QString id; // z. B. „Hgr-Std“
    QDate stand;
    QList<EsvRanglistenplatz> starter;
};

struct EsvAufstiegskriterium {
    QString klasse, zielklasse; // Zielklasse leer = kein Aufstieg
    int punkte = 0, plaetze = 0, bisPlatz = 0;
    bool doppelstart = false;
};

struct EsvAufstiegstabelle {
    QStringList startgruppen;
    QString turnierart;
    QList<EsvAufstiegskriterium> kriterien;
};

struct EsvAufstiegstabellen {
    QStringList ltv; // Landesverbände, für die die Tabellen gelten
    int minPunkte = 0;
    QList<EsvAufstiegstabelle> tabellen;
};

// Antwort der ESV auf einen schreibenden Zugriff.
struct EsvAntwort {
    int code = 0; // HTTP- bzw. ESV-Code (200, 400 … 610)
    QString fehler, detail;
};

// Eine PDF-Datei für den Upload der Wertungsrichterzettel.
struct EsvPdf {
    QString dateiname;
    QByteArray inhalt;
};

} // namespace tz
