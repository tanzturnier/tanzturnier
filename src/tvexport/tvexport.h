// TV-/Grafik-Export: nach jeder entschiedenen Runde und nach Korrekturen schreibt das Programm für
// jedes Turnier CSV- (und XML-)Dateien in einen Ordner, aus dem eine Fernseh-
// Grafik die aktuellen Stände liest. Geschrieben wird das
// bestehende Dateiformat dieser Grafik, damit die Grafikseite unverändert
// weiterläuft (der Sender muss nichts anpassen).
//
// Erzeugte Dateien je Turnier, unter <ziel>/turnier-<id>/:
//   current/data.csv     aktueller (Zwischen-)Stand
//   overall/data.csv     Gesamtstand über alle Runden
//   final/results.csv    Endergebnis (erst nach „Turnier abschließen“)
//   starters.csv         Startliste
//   data.xml             dieselben Daten als XML (Couples/Heats)
//
// Freigabe wie bei den Webseiten (kern/freigabe.h): Bis zum Abschluss des
// Turniers stehen die Paare der offenen Runde ohne Platz und score in data.csv,
// final/results.csv fehlt. Wird ein Turnier wieder geöffnet, verschwindet sie.
//
// Spalten (komma-getrennt, UTF-8, LF):
//   data.csv     : start number,rank,name,country,score
//   results.csv  : start number,rank,name,country,score,qual
//   starters.csv : start number,name,country
//   Sichtung (TAF F.2.8.10): rank nennt die Klasse, score bleibt leer, Reihenfolge nach Klasse und Startnummer.
//   score als %1.2f; country als voller Ländername (Nation-Code → Name).
//
// ACHTUNG – nachzuprüfen an einer echten Beispieldatei der Sendergrafik: Die genaue
// Bedeutung von `score` und `qual`, Encoding/Zeilenende und die exakte
// Ordnerverschachtelung (möglich sind auch ein `TV\`-Ordner sowie `_R\`/`_F\`)
// sind erschlossen und noch an keiner Beispieldatei bestätigt. Die Feldabbildung ist bewusst an einer Stelle
// gebündelt (zeileFuer), damit sie leicht anzupassen ist.
//
// Ablauf in zwei Schritten wie der HTML-Export (src/html): planeTvExport()
// liest das Modell (muss im Modell-Thread laufen, schreibt nichts),
// schreibeTvExport() schreibt die Dateien (darf in einem Arbeits-Thread laufen).
#pragma once

#include "kern/modell.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QStringList>

#include <map>

namespace tz {

struct TvExportOptionen {
    bool land = true;        // Spalte country füllen
    bool xml = true;         // zusätzlich data.xml je Turnier schreiben
    QDateTime zeitstempel;   // ungültig = jetzt (Tests setzen ihn fest)
    int turnierId = 0;       // 0 = alle Turniere; sonst nur dieses
};

// Fertig erzeugter, noch nicht geschriebener Export: nur Bytes und Dateinamen,
// kein Verweis auf das Modell (darf so in einen Arbeits-Thread wandern).
struct TvExportPlan {
    QString zielordner;
    std::map<QString, QByteArray> dateien; // zu schreiben, relativ zum Zielordner
    QStringList veraltet;                  // gehören zu einem überholten Stand: löschen, falls vorhanden
    QStringList fehler;
    QStringList hinweise;
};

struct TvExportErgebnis {
    bool ok = false;
    QStringList dateien;  // geschriebene Dateien, relativ zum Zielordner
    QStringList fehler;
};

// Erzeugt den Export (liest Modell, schreibt nichts).
TvExportPlan planeTvExport(const Veranstaltung &v, const QString &zielordner,
                           const TvExportOptionen &optionen = {});

// Schreibt einen geplanten Export in den Zielordner (legt Unterordner an).
TvExportErgebnis schreibeTvExport(const TvExportPlan &plan);

// planeTvExport() und schreibeTvExport() nacheinander.
TvExportErgebnis exportiereTv(const Veranstaltung &v, const QString &zielordner,
                              const TvExportOptionen &optionen = {});

// Voller englischer Ländername aus einem Nation-Code ("GER" → "Germany").
// Unbekannt oder leer: der Code selbst (bzw. leer).
QString landName(const QString &nation);

} // namespace tz
