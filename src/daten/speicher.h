// Speichern und Laden im eigenen Format (JSON, eine Datei je Veranstaltung)
// sowie Laden des Regelwerks.
#pragma once

#include "daten/regelwerkdatei.h"

#include "kern/aufstieg.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <QFileDevice>
#include <QJsonObject>
#include <QString>
#include <functional>

namespace tz {

struct Checkinbuchung; // kern/checkin.h

// Version 2: zentrale Starter-/Wertungsrichterlisten mit Meldungen und
// Zuteilungen je Turnier. Version-1-Dateien werden beim Laden überführt.
// Neue Felder kommen additiv ohne neue Version (fehlt → Vorgabe), damit ältere
// Programmstände im Mehrplatzbetrieb den Stand weiter lesen, z. B. Startgeld
// 2026-12-20: Turnier "startgeld", Meldung "startgeld", oben "zahlungen".
// Designer 2026-12-20: oben "layouts", "layoutBilder", "layoutWahl" (daten/layoutdatei.h).
// Zeitplan 2026-12-24: oben "zeitplan", Turnier "zeitvorgaben" und
// "siegerehrungIst", Runde "istzeiten", Fläche "maxPaare" (docs/zeitplan.md).
// Version 3 (Regel-Engine Schritt 6, 2026-12-21): je Runde "phase",
// "phasentyp", "plaetze", "feldAus", "schnappschuss" (nur, was gesetzt ist).
// Eigene Version statt additiv, weil ein älterer Stand diese Felder still
// überginge und Runden paralleler Platzierungsphasen falsch rechnen würde;
// er lehnt Format 3 ab. Beim Laden von Format 1/2 ergänzt kern/phasenstand.h
// Phase und Schnappschuss aus der heutigen Ableitung. Strenge Prüfung: siehe
// ausJson. Additive Felder ohne neue Version bleiben die Regel, solange ein
// älterer Stand sie gefahrlos übergehen kann.
// Version 4 (2026-12-29): wie 3, dazu an einer Hoffnungsrunde "direktWeiter" (Startnummern, die an ihr vorbeigehen).
// Geschrieben wird sie nur, wenn eine Runde das Feld hat: Ein älterer Stand hielte die direkt Qualifizierten sonst für
// ausgeschieden. Dateien ohne Hoffnungsrunde bleiben bei 3 und bytegleich.
// Version 5 (2026-12-29): dazu je TAF-Turnier "verband": "TAF" und oben "regelwerk.taf…". Geschrieben wird sie nur mit
// einem TAF-Turnier: Ein älterer Stand rechnete es sonst nach der TSO und böte an, es der ESV zu senden.
// Version 6 (2026-12-30): dazu "gesperrt" am Starter und "sperre" am Ausfall (vorläufige Sperre) oder "duell" an einer
// Runde (Duell-Finale). Geschrieben wird sie nur, wenn eines davon vorkommt: Ein älterer Stand überginge es, zeigte ein
// gesperrtes Paar öffentlich und verlöre das Feld beim Speichern. Alle anderen Dateien bleiben bei 3 bis 5 und bytegleich.
// Version 7 (2026-12-31): für "nachmeldungOffen" an der Meldung, "digitalAbgegeben" an der Runde und "esvRanglistenId" am
// Turnier. Geschrieben wird sie nur, wenn eines davon vorkommt: Ein älterer Stand löschte sie beim Speichern still, damit
// hielte eine unbestätigte Nachmeldung nichts mehr auf und unterschriebene Bögen wären wieder von Hand änderbar.
// Version 8 (2026-12-31): für "ausfaelle" an der Stichrunde. Geschrieben wird sie nur, wenn dort eines steht: Ein älterer Stand
// hielte gemeinsame letzte Plätze für Eingabefehler, ließe die Stichrunde nicht gelten und löschte den Vermerk beim Speichern.
// Ebenso mit "dqPlatzFrei" an einem Turnier: Ohne das Feld rechnete er beim nächsten Öffnen andere Plätze. Jeder Stand, der
// Format 8 liest, kennt es; eine eigene Version braucht es nicht.
// Version 9 (2027-01-01): für "zielzahl" und "kreuzeAusRunden" an der Runde (Diamond Cup). Geschrieben wird sie nur, wenn eines
// davon vorkommt: Ein älterer Stand hielte die Kreuzvorgabe für die Zielzahl und zählte nur die Kreuze der letzten Runde.
// Version 10 (2027-01-01): für "esvWettbewerbsart" am Turnier, "abmeldungAusEsv" an der Meldung, "esvAngenommen" und
// "wdsfHochgeladen" am Ablauf und "teams" im Netzstand. Geschrieben wird sie nur, wenn eines davon vorkommt: Ein älterer Stand
// löschte sie beim Speichern still. Danach fehlte die Kennung der ESV, eine Abmeldung von dort ließe sich nicht mehr von dort
// zurücknehmen, und angenommene Ergebnisse gälten als nicht gesendet.
// Beschreibung für andere Programme: dateiformat/ (Schema, Beispiele, Änderungen); neue Felder dort eintragen, sonst schlägt tst_dateiformat fehl.
constexpr int kFormatVersion = 3;
constexpr int kFormatHoffnungsrunde = 4;
constexpr int kFormatTaf = 5;
constexpr int kFormatSperreDuell = 6;
constexpr int kFormatNachmeldungUnterschrift = 7;
constexpr int kFormatStichrundenausfall = 8;
constexpr int kFormatZielzahl = 9;
constexpr int kFormatSchnittstellen = 10;
constexpr int kFormatHoechstens = kFormatSchnittstellen; // bis hierher liest dieser Stand

QJsonObject nachJson(const Veranstaltung &v);
// Lehnt ab (Meldung in `fehler`, `v` unverändert): Format > kFormatHoechstens
// („neuerer Programmstand“), unbekanntes runde.verfahren, unbekannter
// Phasentyp, unbekannte feldAus.liste, Baustein im Schnappschuss, den dieser
// Stand nicht umgesetzt hat (je mit Feldpfad turniere[i].runden[j]…).
bool ausJson(const QJsonObject &json, Veranstaltung &v, QString *fehler = nullptr);
// Ein Turnier, genau wie es in nachJson unter "turniere" steht, ohne den Rest
// der Veranstaltung (Netz: Turnierteil, ohne Regelwerk-Serialisierung).
QJsonObject turnierNachJson(const Turnier &t);

// Eine Startgeld-Buchung als JSON (Datei und Netz-Nutzlast). false: unbrauchbar
// (ohne Kennung, Starter oder Betrag).
QJsonObject zahlungNachJson(const Zahlung &z);
bool zahlungAusJson(const QJsonObject &o, Zahlung &z);
// Check-in-Buchung für das Netz (kern/checkin.h); steht nie in der Datei.
QJsonObject checkinbuchungNachJson(const Checkinbuchung &b);
bool checkinbuchungAusJson(const QJsonObject &o, Checkinbuchung &b);

// R2-DB-6: darunter warnt das Programm; die Fehlermeldung nennt dann die volle Platte.
constexpr qint64 kPlatzWarngrenze = 500LL * 1024 * 1024;
QString plattenWarnung(const QString &pfad); // leer = genug Platz
QString mitPlattenursache(const QString &pfad, const QString &fehler);
std::function<qint64(const QString &)> &freierPlatzErsatz(); // Tests: freie Bytes
// R2-DS-4: nur für das eigene Konto lesbar (unter Windows ohne Wirkung).
void nurFuerBesitzer(QFileDevice &f);

// Veranstaltungsdatei für die Weitergabe (Problembericht): ohne den Prüfwert zum Kennwort der Chairperson (R2-DS-3).
QByteArray ohneKennwortPruefwert(const QByteArray &datei);

// Schreibt über eine temporäre Datei, damit ein Absturz mitten im Speichern
// die vorhandene Datei nicht beschädigt. `geschrieben`: Inhalt der Datei (für dateisperre.h).
bool speichere(const Veranstaltung &v, const QString &pfad, QString *fehler = nullptr, QByteArray *geschrieben = nullptr);
bool lade(const QString &pfad, Veranstaltung &v, QString *fehler = nullptr);
// Wie ausJson, für eine ganze Datei: lehnt auch Meldungen ab, zu denen die Starterliste fehlt. Im Netz geht dagegen ein
// Turnier ohne seine Starter auf den Weg.
bool ausDatei(const QJsonObject &json, Veranstaltung &v, QString *fehler = nullptr);
// Nur die Angaben für die Liste der Veranstaltungen, ein Bruchteil der Zeit von lade(). Lehnt dieselben Dateien ab.
struct Veranstaltungskopf {
    QString kennung, titel, datumVon, datumBis, ort;
    int turniere = 0;
    bool neueresFormat = false; // auch bei Ablehnung gesetzt
};
bool ladeKopf(const QString &pfad, Veranstaltungskopf &k, QString *fehler = nullptr);

// Regeldateien: daten/regelwerkdatei.h

// Aufstiegstabelle (regelwerk/dtv-aufstieg.json, Anhang 5 und Turnierrang).
// Die Zuordnung der Startgruppen-Bezeichnungen des Modells auf die Schlüssel
// der Tabelle: aufstiegsStartgruppe in kern/aufstieg.h.
bool ladeAufstiegstabelle(const QByteArray &json, Aufstiegstabelle &t, QString *fehler = nullptr);

} // namespace tz
