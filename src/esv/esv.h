// Ergebnisdatei im Format der DTV-ESV-Schnittstelle „Ergebnisse (schreibend)“.
//
// Erzeugt den Inhalt, den ein Turnierprogramm per
//   POST /api/v1/ergebnis/{turnierId}
// an die ESV senden würde – hier nur als Datei/Dokument, OHNE Versand.
// Quellen und Feldtabellen: docs/schnittstelle-esv.md, Abschnitt „Ergebnisdatei“.
//
// Fassung 2.0 der Schnittstelle (Doku 2.0.0-wip), Level 2: Feldumfang wie
// ergebnis-level2.json, das Endergebnis meldet das Feld `endergebnis`. Die
// Fassung 1.6.2 nimmt die ESV nicht mehr an (Auskunft vom 2026-12-29).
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

enum class Schwere {
    Hinweis, // Datei formal in Ordnung, Inhalt aber angenommen/vereinfacht
    Fehler,  // Datei verletzt Schema oder Pflichtangabe der Doku
};

struct Befund {
    Schwere schwere = Schwere::Hinweis;
    QString text;
};

struct Optionen {
    // Endergebnis (Turnier beendet). Leer = aus dem Turnierzustand
    // (endergebnisFuerUnterlagen).
    std::optional<bool> endergebnis;
};

struct Ergebnisdatei {
    QJsonDocument dokument;
    // Genau die Bytes, die gespeichert/gesendet werden (kompaktes JSON, UTF-8).
    QByteArray daten;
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

// Kombiniertes Turnier, geändert an einem Arbeitsplatz: `neu` ersetzt gleich das führende Turnier in `v`. Passt eine schon
// abgegebene ESV-Datei eines Partners danach nicht mehr? Der Arbeitsplatz überträgt nur das führende Turnier.
bool partnerdateiVeraltet(const Veranstaltung &v, const Turnier &neu);
// Ersetzt das Turnier mit der ID von `t` als Ganzes (vom Arbeitsplatz, aus „Nicht übertragene Eingaben“) und zieht die
// ESV-Merker der gemeinsam getanzten Turniere nach. false: gibt es nicht.
bool ersetzeTurnier(Veranstaltung &v, const Turnier &t);

// Ausfallmeldung eines Turniers: Rumpf für POST /api/v1/ausgefallen/{turnierId}
// (Doku 2.0.0-wip „Ausgefallenes Turnier (schreibend)“): einziges Feld
// `vorkommnisse` (optional). Das dort genannte Schema turnierausfall.json
// ist im öffentlichen Repository nicht enthalten – Struktur nur aus dem
// Doku-Text. Nutzt dieselbe Ergebnisdatei-Struktur.
// Darf der jetzige Stand nicht hochgeladen werden (docs/anforderungen-dtv.md 1.7.2, 1.7.3)? Leer = erlaubt, sonst der
// Grund: Die Besten einer Runde stehen in keiner Folgerunde (Hoffnungsrunde oder B-Finale zuerst angelegt), oder es ist
// ein Zwischenstand einer Formation oder Gruppe (eine Stichrunde könnte ihn noch ändern).
QString uploadSperre(const Turnier &t, bool endergebnis);
// Beim Partner einer Kombination stehen die Runden im führenden Turnier; dann gilt dessen Sperre.
QString uploadSperre(const Veranstaltung &v, int turnierIndex, bool endergebnis);

Ergebnisdatei erzeugeAusfallmeldung(const Veranstaltung &v, int turnierIndex);

// Kompaktes JSON in UTF-8 (RFC 4627, Zeichen außerhalb ASCII direkt in UTF-8,
// was die Doku zulässt, Abschnitt „Kodierung“).
QByteArray serialisiere(const QJsonDocument &d);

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
