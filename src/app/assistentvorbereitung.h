// Vorbereitung durch den KI-Assistenten (ADR-37, Stufe 3): Turniere, Flächen und Zeitplan aus
// einer Ausschreibung vorschlagen. Der Vorschlag ist ein eigener Typ und nie eine Veranstaltung.
//
// Gerechnet wird immer auf einer Kopie, mit denselben Funktionen wie auf der Seite „Zeitplan“
// (planeTurnierEin, berechneZeitplan, pruefePlanregeln). Es kommt nur etwas hinzu: Vorhandene
// Turniere, Flächen und Planpositionen bleiben, wie sie sind.
#pragma once

#include "kern/modell.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

struct Vorbereitungsvorschlag {
    enum class Stand { Offen, Uebernommen };
    QString kennung; // „v4“, gezählt mit den Videovorschlägen
    QString name;    // vom Assistenten, gesäubert
    QString notiz;
    QDateTime zeit;
    Stand stand = Stand::Offen;
    QJsonObject inhalt; // `flaechen`, `turniere`, `zeitplan`, `offene_fragen` nach vorbereitungsschema()
    QJsonObject zugang; // was beim Übernehmen dazukam; Grundlage von „Rückgängig“
};

struct Vorbereitungsbefund {
    enum class Art { Verstoss, Unklar, Hinweis };
    Art art = Art::Hinweis;
    QString wo;      // Schlüssel im Vorschlag („t1“), „vorhanden-3“ oder ein Tag; leer = im Ganzen
    QString wer;     // dasselbe für den Menschen
    QString text;    // für den Menschen
    QString assistent; // für den Assistenten, wenn der Text Namen enthalten könnte
    QString fundstelle;
    bool nurMensch = false;
};
struct Vorbereitungszeile {
    QString wo;    // wie oben; leer = freier Block
    QString titel; // Turnier oder Block
    QString runden; // „Vorrunde, Endrunde, Siegerehrung“
    int paare = 0;
    bool erwartet = false;
    std::string beginn, ende; // ISO 8601; leer = ohne Uhrzeit
};
struct Vorbereitungstag {
    QString tag, flaeche;    // Tag ISO; Fläche für den Menschen
    QString flaechenbezug;   // „vorhanden-2“ oder Kürzel einer neuen
    bool ergaenzt = false;   // dort stand schon ein Plan
    std::string beginn, ende;
    QList<Vorbereitungszeile> zeilen;
};
struct Vorbereitungsprobe {
    QStringList fehlerAssistent; // dieselben ohne Titel vorhandener Turniere
    QStringList fehler;    // so nicht anlegbar oder nicht mehr übernehmbar
    QStringList rueckfragen; // danach fragt der Dialog vor dem Übernehmen
    QJsonArray leereTage;    // vorhandene Plantage ohne Einträge, die der Vorschlag füllt: für „Rückgängig“
    bool formfehler = false; // davon mindestens einer im Aufbau, nicht am Stand der Veranstaltung
    Veranstaltung danach;  // Kopie mit allem; nur ohne Fehler
    QList<Vorbereitungsbefund> befunde;
    QList<Vorbereitungstag> tage;
    QList<int> neueTurniere, neueFlaechen, neuePositionen; // Kennungen in `danach`
    int zahl(Vorbereitungsbefund::Art a) const;
};

// Felder des Inhalts, für das Eingabeschema des Werkzeugs und die Prüfung beim Übernehmen.
QJsonObject vorbereitungsfelder();
// Das Neue daraus, wie es in der Datei stünde: `flaechen`, `turniere`, `positionen`.
QJsonObject zugangAus(const Vorbereitungsprobe &p);
// Baut den Vorschlag auf einer Kopie auf und prüft ihn. `jetzt` ISO 8601.
Vorbereitungsprobe pruefeVorbereitung(const Veranstaltung &v, const QJsonObject &inhalt, const std::string &jetzt);
// Läuft, ist ausgelost, abgeschlossen oder ausgefallen: Der Assistent lässt es in Ruhe.
bool unberuehrbar(const Turnier &t);

// --- Antworten an den Assistenten, ohne Personen und freie Texte ----------------
// Kopie zum Rechnen für den Assistenten: Meldungen namenlos, unter sechs Paaren immer sechs, kein Wertungsgericht. Sonst
// verrieten berechnete Zeiten die Zahl der Paare und Hinweise auf Doppeleinsätze, wer wo antritt.
Veranstaltung ohnePersonen(const Veranstaltung &v);
// `art` leer: Übersicht der Wettbewerbsarten beider Verbände.
QJsonObject vorbereitungRegeln(const Veranstaltung &v, const QString &verband, const QString &art);
QJsonObject vorbereitungStand(const Veranstaltung &v);
QJsonObject vorbereitungErgebnis(const Vorbereitungsprobe &p);

// --- Nur vom Knopf „Übernehmen“ und „Rückgängig“ aufzurufen ---------------------
bool uebernimmVorbereitung(Veranstaltung &v, Vorbereitungsvorschlag &x, QString *fehler);
bool nimmVorbereitungZurueck(Veranstaltung &v, const Vorbereitungsvorschlag &x, QString *fehler);

} // namespace tz
