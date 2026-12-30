// HTML-Ergebnisexport: die Ergebnisse einer Veranstaltung als statische
// Webseiten, die ein Verein auf seinen Webserver legt oder direkt aus dem
// Dateisystem öffnet.
//
// - rein statisch: kein JavaScript, keine externen Verweise (keine CDNs,
//   keine Webschriften), UTF-8, nur relative Links in einem flachen Ordner –
//   funktioniert aus dem Dateisystem und in jedem Unterordner eines Servers;
// - eine Startseite `index.html`, je Turnier eine Übersichtsseite und
//   Unterseiten (Startliste, je Kreuzrunde, Wertungstabelle der Endrunde),
//   eine gemeinsame Stildatei;
// - Dateinamen aus der Turnier-ID („turnier-3.html“), nie aus Titeln;
// - Inhalte ausschließlich aus den Auswertungsfunktionen des Kerns
//   (kern/auswertung.h, kern/rundenablauf.h, kern/gesamtergebnis.h);
// - ein wiederholter Export überschreibt die eigenen Dateien und entfernt nur
//   eigene, nicht mehr erzeugte Seiten (laut Verzeichnis `.tanzturnier-html`
//   im Zielordner); fremde Dateien bleiben unberührt;
// - wahlweise dieselben Seiten als reiner Text (.txt, UTF-8, feste Spalten),
//   abgeleitet aus genau den Seiten, die auch als HTML entstehen – damit gilt
//   dieselbe Freigabe (Phasen, Zwischenstände, Runden in der Eingabe);
// - optional eine eigene Vorlage des Nutzers (CSS, Kopf-/Fußzeile, Bilder),
//   die roh eingesetzt wird; Inhalte aus den Daten bleiben maskiert.
//
// Ablauf in zwei Schritten: planeHtmlExport() erzeugt alle Inhalte (liest das
// übergebene Modell; in einem Arbeits-Thread nur mit einer eigenen Kopie), ein
// ExportZiel übernimmt den Plan (schreibt nur Dateien, darf in einem
// Arbeits-Thread laufen).
// exportiereHtml() macht beides nacheinander in den lokalen Ordner.
#pragma once

#include "kern/modell.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

#include <array>
#include <map>

namespace tz {

enum class HtmlSprache { Deutsch, Englisch };

// Welche Turniere neu geschrieben werden; die Übersicht `index.html` wird
// immer neu geschrieben, Seiten anderer Turniere bleiben unverändert stehen.
enum class HtmlUmfang { Veranstaltung, Tag, Turnier };

// Vorgegebene Farbschemata; `Eigene` nimmt HtmlExportOptionen::farbe.
enum class HtmlFarbschema { Blau, Gruen, Rot, Grau, Eigene };

// Welche Inhalte je Phase des Turniers erscheinen: [0] vor dem Start,
// [1] nach dem Start (läuft), [2] nach dem Ende. Die Übersichtsseite des
// Turniers mit Kopf und Zustand gibt es immer.
struct HtmlPhasen {
    std::array<bool, 3> deckblatt{true, true, true};          // Turnierleitung und Wertungsrichter
    std::array<bool, 3> startliste{true, true, true};         // eigene Seite; bleibt stehen (Links aus dem Vorfeld)
    std::array<bool, 3> ergebnis{false, true, true};          // (Zwischen-)Ergebnis und Endrunde auf der Übersicht
    std::array<bool, 3> runden{false, true, true};            // je Kreuzrunde eine Seite mit Kreuzen
    std::array<bool, 3> endrundentabelle{false, false, true}; // Wertungstabelle der Endrunde (Skating)
};

// Phasen für die Einstellungen: je Inhalt drei Ziffern („111/111/011/011/001“,
// Reihenfolge wie in HtmlPhasen). Unlesbar oder leer: Vorgabe.
QString htmlPhasenText(const HtmlPhasen &p);
HtmlPhasen htmlPhasenAusText(const QString &text);

// Eigene Vorlage des Nutzers (docs/html-export.md, „Eigenes Layout“). Die
// Schnipsel und das CSS werden ungeprüft und unmaskiert eingesetzt – sie
// stammen vom Nutzer selbst; Platzhalter darin werden durch maskierte Werte
// ersetzt. Ausdrücklich angegebene Texte gehen den Dateien des Ordners vor.
struct HtmlVorlage {
    // Vorlagenordner (optional): kopf.html, fuss.html, stil.css und Bilder
    // (png, jpg, jpeg, gif, svg, webp), die als „vorlage-<name>“ kopiert werden.
    QString ordner;
    QString cssDatei;   // eigenes CSS (statt stil.css des Ordners); wird zu eigenes.css
    QString kopfHtml;   // Schnipsel über dem Seitenkopf (statt kopf.html des Ordners)
    QString fussHtml;   // Schnipsel über dem Seitenfuß (statt fuss.html des Ordners)
    bool stilErsetzen = false; // true: ergebnisse.css nicht einbinden, nur das eigene CSS
    bool leer() const { return ordner.isEmpty() && cssDatei.isEmpty() && kopfHtml.isEmpty() && fussHtml.isEmpty(); }
};

// Platzhalter in Kopf-/Fußzeile, je mit Bedeutung (für Dialog und Doku).
QList<QPair<QString, QString>> htmlVorlagenPlatzhalter(HtmlSprache sprache = HtmlSprache::Deutsch);

struct HtmlExportOptionen {
    QString titel;      // leer: Titel der Veranstaltung
    QString untertitel; // leer: Datum und Ort der Veranstaltung
    QString logoPfad;   // optional: Bilddatei (png, jpg, gif, svg, webp); wird als logo.<endung> kopiert
    HtmlFarbschema farbschema = HtmlFarbschema::Blau;
    QString farbe = QStringLiteral("#1d4f7a"); // nur bei HtmlFarbschema::Eigene: "#rrggbb"; ungültig: Blau
    bool wertungenJeWertungsrichter = true;   // Einzelwertungen (Kreuze, Plätze) je Wertungsrichter
    // auch in Turnieren, deren Regelwerk sie nicht vorsieht (schalter.einzelwertungenVeroeffentlichen)
    bool wertungenAuchGegenRegel = false;
    bool vereine = true;                      // Spalte Verein
    bool zwischenstaende = true;              // false: nur abgeschlossene Turniere bekommen Seiten
    // Endergebnis und Wertungstabelle der Endrunde erst, wenn das Turnier
    // abgeschlossen ist (nach der Siegerehrung). Bis dahin zeigen die Seiten
    // eine fertig gewertete Endrunde genau wie eine laufende – auch der Export
    // von Hand. Dieselbe Regel wie am Saalmonitor (server/monitorfolge.h).
    bool ergebnisErstNachAbschluss = true;
    // Suchmaschinen: false schreibt auf jede Seite „noindex“ (Namen von
    // Teilnehmenden, auch Minderjährigen).
    bool suchmaschinen = false;
    // „Alle Paare A–Z“ und „Nach Vereinen“: Namen, Vereine, Turniere und Stand je Paar.
    bool paarlisten = true;
    HtmlPhasen phasen;
    HtmlUmfang umfang = HtmlUmfang::Veranstaltung;
    QString tag;                              // HtmlUmfang::Tag: ISO-Datum "2026-10-03"
    int turnierId = 0;                        // HtmlUmfang::Turnier
    // Nur Turniere neu schreiben, deren Inhalt sich seit dem letzten Export
    // geändert hat (Inhalts-Hash je Turnier im Verzeichnis `.tanzturnier-html`).
    bool nurGeaenderte = false;
    bool nichtDurchgefuehrteAlsAusgefallen = false; // Turniere ohne Runde gelten als „fällt aus“
    bool ausgefalleneNichtExportieren = false;      // ausgefallene weder auf der Übersicht noch als Seite
    HtmlSprache sprache = HtmlSprache::Deutsch; // feste Texte; Daten (Tänze, Namen) bleiben wie erfasst
    QDateTime zeitstempel;                    // „Stand“ im Fuß; ungültig: jetzt (Tests setzen ihn fest)
    // Formate: Webseiten und/oder Textdateien (mindestens eins; beide aus: nur HTML).
    bool html = true;
    bool text = false;                        // je Seite eine .txt mit demselben Inhalt
    HtmlVorlage vorlage;                      // eigenes Layout (nur HTML)
};

struct HtmlExportErgebnis {
    bool ok = false;
    QStringList dateien;  // geschriebene Dateien, relativ zum Zielordner
    QStringList behalten; // eigene Dateien früherer Exporte, die unverändert stehen bleiben
    QStringList entfernt; // eigene Dateien eines früheren Exports, die nicht mehr erzeugt werden
    QStringList fehler;   // lesbare Fehlermeldungen (Ordner nicht beschreibbar, Logo fehlt, …)
    QStringList hinweise; // nicht blockierend (z. B. Turnier ohne Seite wegen Option)
    // Nur beim Hochladen (src/upload): Server und übertragene bzw. dort entfernte Dateien.
    QString server;           // Anzeige "SFTP server/verzeichnis", leer = nicht hochgeladen
    QStringList hochgeladen;
    QStringList serverEntfernt;
    bool erneutVersuchen = false; // Hochladen vorübergehend gescheitert: später ohne Zutun neu versuchen
};

// Fertig erzeugter, noch nicht geschriebener Export. Enthält nur Bytes und
// Dateinamen, keinen Verweis auf das Modell.
struct HtmlExportPlan {
    QString zielordner;                    // lokaler Ordner mit dem Verzeichnis `.tanzturnier-html`
    std::map<QString, QByteArray> dateien; // zu schreiben, relativ zum Zielordner
    QStringList behalten;                  // eigene Dateien früherer Exporte, die stehen bleiben
    QStringList veraltet;                  // eigene Dateien früherer Exporte, die zu entfernen sind
    QByteArray verzeichnis;                // neuer Inhalt von `.tanzturnier-html`
    QStringList fehler;
    QStringList hinweise;
};

// Erzeugt den Export (liest Modell und Verzeichnis des Zielordners, schreibt nichts).
HtmlExportPlan planeHtmlExport(const Veranstaltung &v, const QString &zielordner,
                               const HtmlExportOptionen &optionen = {});

// Wohin ein geplanter Export geht. Die Umsetzung „lokaler Ordner“ schreibt die
// Dateien, entfernt veraltete eigene Dateien und führt das Verzeichnis nach.
// Das Hochladen (src/upload, ServerZiel) setzt darauf auf: es lässt zuerst den
// lokalen Ordner schreiben und gleicht dann den Server mit ihm ab.
// uebernimm() berührt nur Dateien und das Netz, nie das Modell, und darf
// deshalb in einem Arbeits-Thread laufen; abbrechen() darf aus einem anderen
// Thread kommen und beendet einen laufenden uebernimm()-Aufruf bald.
class ExportZiel {
public:
    virtual ~ExportZiel() = default;
    virtual QString beschreibung() const = 0;
    virtual HtmlExportErgebnis uebernimm(const HtmlExportPlan &plan) = 0;
    virtual void abbrechen() {}
};

// Der Zielordner des Plans auf diesem Rechner (auch Netzlaufwerk, USB-Stick).
class LokalerOrdner final : public ExportZiel {
public:
    QString beschreibung() const override;
    HtmlExportErgebnis uebernimm(const HtmlExportPlan &plan) override;
};

// Schreibt den Export nach `zielordner` (wird angelegt, wenn nötig):
// planeHtmlExport() und LokalerOrdner::uebernimm() nacheinander.
HtmlExportErgebnis exportiereHtml(const Veranstaltung &v, const QString &zielordner,
                                  const HtmlExportOptionen &optionen = {});

// Optionen für den automatischen Export nach einer Runde: wie gespeichert,
// aber nur das auslösende Turnier (die Übersicht wird immer neu geschrieben),
// nur geänderte Inhalte und Zeitstempel „jetzt“. Phasen, Zwischenstände und
// alle übrigen Freigaben bleiben unverändert – der automatische Export zeigt
// nie mehr als ein Export von Hand.
HtmlExportOptionen liveExportOptionen(HtmlExportOptionen gespeichert, int turnierId);

// Dateiname der Übersichtsseite eines Turniers ("turnier-<id>.html").
QString htmlTurnierDatei(const Turnier &t);

} // namespace tz
