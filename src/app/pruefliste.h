// Prüfliste der nicht übertragenen Eingaben (Mehrplatz, 2026-12-21).
//
// Lehnt der Hauptrechner eine Eingabe ab oder geht eine Sperre verloren,
// sichert der Arbeitsplatz seinen Stand des Bereichs als JSON unter
// `<datenOrdner>/nicht-uebertragen/` (Netzbetrieb::sichereKopfteil,
// Netzbetrieb::sichereEingabe). Hier liegen die reinen Funktionen ohne
// Oberfläche: Dateien lesen, mit dem aktuellen Stand vergleichen, auf ein
// Modell anwenden und erledigte Dateien mit Vermerk ablegen. Der Dialog
// steht in prueflistedialog.cpp, der Auftragsweg in netzbetrieb.cpp.
// Konzept: docs/architektur/mehrplatz.md §7.2 und §12 Nr. 6.
//
// Dateiformat (beide Arten; mit * markierte Felder additiv seit 2026-12-21):
//   veranstaltung, veranstaltungName, grund, zeit (ISO), stand
//   Kopf-Ausschnitt: bereich („veranstaltung“, „flaechen“, „turniere“),
//                    stand = kopfteil() (Turnierliste* mit „bekannt“)
//   Turnier:         turnier (Zahl), bereich* („turnier:<id>“),
//                    stand = Turnier wie in nachJson()["turniere"][i]
//   Check-in:        bereich „checkin“ (kPruefCheckin, seit 2026-12-30),
//                    stand = {buchungen: [checkinbuchungNachJson …]}, starter =
//                    die Betroffenen. Ältere Stände zeigen „Unbekannter Bereich“.
//   Startgeld:       bereich „startgeld“ (kPruefStartgeld, seit 2026-12-31),
//                    stand = {zahlungen: [zahlungNachJson …]}, starter wie oben
//   *rechner, *rechnerKennung, *hauptrechner
// Erledigte Dateien wandern mit dem Feld „erledigt“ (aktion, zeit, rechner,
// vermerk) nach `uebernommen/` bzw. `verworfen/`; nichts wird gelöscht oder
// überschrieben.
#pragma once

#include "kern/aufstellung.h"
#include "kern/checkin.h"
#include "kern/modell.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

namespace tz {

struct GesicherteEingabe {
    QString pfad;
    QString veranstaltung;      // Kennung
    QString veranstaltungName;
    QString bereich;            // Sperrbereich („veranstaltung“, „turnier:7“ …)
    QString grund;
    QDateTime zeit;
    QString rechner;            // Name des sichernden Rechners (alte Dateien: leer)
    QString hauptrechner;       // Hauptrechner zur Zeit der Sicherung (alte Dateien: leer)
    QJsonObject stand;
    QJsonArray starter;         // am Arbeitsplatz nachgemeldet, dem Hauptrechner noch unbekannt, oder am Team geändert (teamsAus)
    bool nurTeam = false;       // gesichert ist nur die Änderung am Team; `stand` weicht nicht ab und wird nicht übernommen
    QString fehler;             // nicht leer: Datei unlesbar (wird trotzdem gelistet)
    bool lesbar() const { return fehler.isEmpty(); }
};

QList<Starter> starterAus(const QJsonArray &l);
// Am Arbeitsplatz geänderte Teams reisen in derselben Liste, mit ihrer Änderung in einem eigenen Feld des Starters. Es steht
// nur in Aufträgen und gesicherten Eingaben, nie in der Veranstaltungsdatei.
struct Teameingabe {
    Starter team;
    Teamaenderung aenderung;
};
QJsonObject mitTeamaenderung(QJsonObject starter, const Teamaenderung &a);
QList<Teameingabe> teamsAus(const QJsonArray &starter);

// Unterordner für die gesicherten Eingaben.
QString nichtUebertragenOrdner(const QString &datenOrdner);
// Liest eine Datei. Unlesbare Dateien kommen mit `fehler` zurück, nie still weg.
GesicherteEingabe leseGesicherteEingabe(const QString &pfad);
// Alle offenen Dateien (nur *.json direkt im Ordner), älteste zuerst.
QList<GesicherteEingabe> gesicherteEingaben(const QString &datenOrdner);

// Eine Zeile des Vergleichs gesicherter Stand <-> aktueller Stand. Beide
// Richtungen: „aktuell“ leer heißt „nur in der Sicherung“, „gesichert“ leer
// heißt „nur im aktuellen Stand“.
struct Pruefunterschied {
    QString was;
    QString aktuell;
    QString gesichert;
    QString hinweis;            // was beim Übernehmen damit passiert
};
QList<Pruefunterschied> vergleicheMitStand(const Veranstaltung &v, const GesicherteEingabe &e);

// Zahlungen eines Startgeld-Eintrags, die hier noch fehlen, und was sich nicht buchen lässt.
struct Zahlungsnachtrag {
    QList<Zahlung> zahlungen;
    QStringList hindernisse;
    QList<Pruefunterschied> zeilen;
};
Zahlungsnachtrag offeneZahlungen(const Veranstaltung &v, const GesicherteEingabe &e);

// Runden und Wertungen, die hier stehen und beim Übernehmen wegfielen; leer = keine.
QStringList prueflisteVerlust(const Veranstaltung &v, const GesicherteEingabe &e);

// Kann die Eingabe auf diese Veranstaltung angewendet werden? Leer = ja.
QString prueflisteHindernis(const Veranstaltung &v, const GesicherteEingabe &e);
// Wendet die gesicherte Eingabe an. Kopf-Ausschnitte über wendeKopfteilAn
// (nur die Felder des Bereichs). Turnierliste: Reihenfolge und neue Turniere;
// Turniere, die die Sicherung nicht kannte, bleiben (keine Löschungen aus
// einer alten Sicherung ohne „bekannt“). Turnier: der ganze Turnierstand wird
// ersetzt, bei `nurTeam` nichts davon. `gesperrt`: Turniere, die ein anderer Rechner hält.
bool wendeGesicherteEingabeAn(Veranstaltung &v, const GesicherteEingabe &e, const QSet<int> &gesperrt = {},
                              QString *fehler = nullptr);
// Bereich „checkin“: was dem aktuellen Stand davon noch fehlt, als Buchungen, die von ihm ausgehen (je Turnier eine, neue
// Kennungen). `hindernisse`: was sich nicht buchen lässt, z. B. weil Starter oder Turnier hier fehlen.
struct Checkinnachtrag {
    QList<Checkinbuchung> buchungen;
    QStringList hindernisse;
};
Checkinnachtrag offeneCheckins(const Veranstaltung &v, const GesicherteEingabe &e);
enum class Pruefablage { Uebernommen, Verworfen };
// Legt die Datei mit Vermerk im Unterordner ab (eindeutiger Name, nie
// überschreiben) und entfernt das Original. false mit Grund; dann bleibt die
// Datei, wo sie war.
bool legeGesicherteEingabeAb(const QString &pfad, Pruefablage art, const QString &rechner, const QString &vermerk,
                             QString *ziel = nullptr, QString *fehler = nullptr);

} // namespace tz
