// Ergebnisdatei im Format der DTV-ESV-Schnittstelle „Ergebnisse (schreibend)“.
//
// Erzeugt den Inhalt, den ein Turnierprogramm per
//   POST /api/v1/ergebnis/{turnierId}
// an die ESV senden würde – hier nur als Datei/Dokument, OHNE Versand.
// Quellen und Feldtabellen: docs/schnittstelle-esv.md, Abschnitt „Ergebnisdatei“.
//
// Zwei Fassungen:
//   Version::V1_6_2 – Doku 1.6.2 (gültig). Feldumfang = JSON-Schema Level 1
//                      (ergebnis-level1.json). Dass Level 1 genau 1.6.2
//                      entspricht, ist eine Folgerung aus der Doku 2.0.0
//                      („Content Negotiation …“: Level 1 = bisherige Struktur),
//                      nicht ausdrücklich belegt. Endergebnis wird hier nur über
//                      den Header X-DTV-Pruefsumme angezeigt.
//   Version::V2_0_0 – Doku 2.0.0-wip (nicht final). Feldumfang = Level 2
//                      (ergebnis-level2.json), Endergebnis über `endergebnis`.
//
// Grundsatz: Nichts erfinden. Felder, die das Modell (noch) nicht kennt,
// werden leer (null) übertragen, wo das Schema es zulässt; wo das Schema einen
// Wert verlangt, steht das, was das Modell hat, und ein Befund der Schwere
// `Fehler` sagt, dass die Datei so nicht angenommen würde.
#pragma once

#include "kern/modell.h"
#include "kern/skating.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QList>
#include <QString>

#include <optional>
#include <vector>

namespace tz::esv {

enum class Version { V1_6_2, V2_0_0 };

enum class Schwere {
    Hinweis, // Datei formal in Ordnung, Inhalt aber angenommen/vereinfacht
    Fehler,  // Datei verletzt Schema oder Pflichtangabe der Doku
};

struct Befund {
    Schwere schwere = Schwere::Hinweis;
    QString text;
};

struct Optionen {
    Version version = Version::V2_0_0;
    // Endergebnis (Turnier beendet). Leer = aus dem Turnierzustand
    // (endergebnisFuerUnterlagen).
    std::optional<bool> endergebnis;
};

struct Ergebnisdatei {
    QJsonDocument dokument;
    // Genau die Bytes, die gespeichert/gesendet werden (kompaktes JSON, UTF-8).
    // Die Prüfsumme gilt nur für diese Bytes; nicht neu serialisieren.
    QByteArray daten;
    // Nur Version 1.6.2 mit Endergebnis: Wert für den Header X-DTV-Pruefsumme.
    QString pruefsumme;
    bool endergebnis = false;
    std::optional<int> turnierId;  // ESV-Turnier-ID für die URL (aus Turnier::turnierNummer)
    QString mediaType;             // Content-Type laut Doku
    QList<Befund> befunde;
    bool fehlerfrei() const;
};

// Prüft vor dem Erzeugen, was fehlt oder nicht abbildbar ist (deutsche Texte).
QList<Befund> pruefeErgebnis(const Veranstaltung &v, int turnierIndex, const Optionen &o = {});

// Erzeugt das Ergebnisdokument. Befunde wie pruefeErgebnis.
Ergebnisdatei erzeugeErgebnis(const Veranstaltung &v, int turnierIndex, const Optionen &o = {});

// Ausfallmeldung eines Turniers: Rumpf für POST /api/v1/ausgefallen/{turnierId}
// (Doku 1.6.2/2.0.0-wip „Ausgefallenes Turnier (schreibend)“): einziges Feld
// `vorkommnisse` (optional). Das in 2.0.0 genannte Schema turnierausfall.json
// ist im öffentlichen Repository nicht enthalten – Struktur nur aus dem
// Doku-Text. Nutzt dieselbe Ergebnisdatei-Struktur (ohne Prüfsumme).
// Darf der jetzige Stand nicht hochgeladen werden (docs/anforderungen-dtv.md 1.7.2, 1.7.3)? Leer = erlaubt, sonst der
// Grund: Eine Runde hat absolute Wertung (docs/schnittstelle-esv.md 8.13), die Besten einer Runde stehen in keiner Folgerunde (Hoffnungsrunde oder B-Finale zuerst angelegt), oder es ist
// ein Zwischenstand einer Formation oder Gruppe (eine Stichrunde könnte ihn noch ändern).
QString uploadSperre(const Turnier &t, bool endergebnis);

Ergebnisdatei erzeugeAusfallmeldung(const Veranstaltung &v, int turnierIndex, const Optionen &o = {});

// Kompaktes JSON in UTF-8 (RFC 4627, Zeichen außerhalb ASCII direkt in UTF-8,
// was die Doku zulässt, Abschnitt „Kodierung“).
QByteArray serialisiere(const QJsonDocument &d);

// Doku 1.6.2, „Ergebnisse (schreibend)“: „Die Prüfsumme besteht aus den ersten
// 6 Stellen des SHA-1-Hashs des JSON-Datenstreams.“ Hier: SHA-1 über genau
// `daten`, hexadezimal, Kleinbuchstaben (wie das Beispiel „ff621b“), erste 6
// Zeichen. Vor/nach gzip ist nicht dokumentiert (hier: unkomprimiert).
QString pruefsumme(const QByteArray &daten);

// --- Bausteine (auch für Tests gegen die offiziellen Beispielfragmente) ------

// Kreuzwertung eines Starters in einer Runde (Typ K/FK/JK):
// [ [Tanz1, …, TanzN, Summe WR] je WR …, Gesamtsumme ].
struct WrKreuze {
    std::vector<std::optional<double>> taenze; // null = nicht getanzt / keine Einzelkreuze
    std::optional<double> summe;               // Summe dieses WR
};
QJsonArray kreuzwertung(const std::vector<WrKreuze> &jeWr, double gesamtsumme);

// Platzwertung eines Starters in einer End-/Stichrunde (Typ P/FP/JP):
// je Tanz [WR1, …, WRn, Platzziffer, Platzziffer-Summe]; nicht getanzt = null.
// Platzziffer-Summe = laufende Summe der Platzziffern bis zu diesem Tanz
// (so im offiziellen Beispiel er.json: 1, 3, 6).
QJsonArray platzwertung(const std::vector<std::optional<std::vector<int>>> &jeTanzWr,
                        const std::vector<double> &platzziffern);

// Endrundentabelle (Majoritätsausrechnung, Regeln 5–8) für alle Tänze einer
// Runde: [Tanz][Starter][Platzspalte] = {anzahl, summe} bzw. null, sobald der
// Starter in einer früheren Spalte platziert war. `summe` nur, wo sie zur
// Entscheidung gebraucht wurde. `plaetze` liefert die dabei vergebenen Plätze
// je [Tanz][Starter] zum Abgleich mit werteTanz().
QJsonArray endrundentabelle(const std::vector<TanzWertungen> &wertungen,
                            std::vector<std::vector<double>> *plaetze = nullptr);

// Skatingtabelle (Regeln 10/11) einer Endrunde: {regel10, regel11}, je Starter
// [[Zelle je Platzspalte], Platz oder null]. Zellen nur dort, wo die
// Ausrechnung (Spiegel von kern::werteSumme) sie betrachtet; `summe` nur bei
// gleicher Anzahl. `plaetze` aus werteSumme/werteEndrunde. regel11 = null,
// wenn Regel 11 nicht angewandt wurde.
QJsonObject skatingtabelle(const std::vector<std::vector<double>> &tanzplaetze,
                           const std::vector<TanzWertungen> &wertungen, const std::vector<Endplatz> &plaetze);

} // namespace tz::esv
