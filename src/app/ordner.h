// Veranstaltungsordner des Rechners: je Veranstaltung ein Unterordner mit der
// Datei im eigenen Format und allem, was dazugehört (ADR-35):
//   <ordner>/<name>/<name>.json, <name>.digi, <name>.digiprotokoll, <name>.sicherungen/
// Bis 2026-12-26 lag alles nebeneinander im Ordner; solche Dateien liest
// liste() weiter, raeumeEin() ordnet sie ein. Alles hier ohne Dialoge, damit der Selbsttest es direkt
// aufrufen kann; die Rückfragen stellt die Auswahlseite.
#pragma once

#include "kern/modell.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

namespace tz {

struct Veranstaltungseintrag {
    QString pfad;
    QString titel;
    QString datumVon; // ISO
    QString datumBis;
    QString ort;
    int turniere = 0;
    QDateTime geaendert;
    bool lesbar = true;
    QString fehler; // bei !lesbar
    bool neueresFormat = false; // bei !lesbar: nicht beschädigt, nur neuer als dieses Programm
    QString kennung; // Veranstaltungskennung (Mehrplatz), leer bei alten Dateien
};

namespace ordner {

constexpr const char *kEndung = "json";

// Dokumente/Tanzturnier/Veranstaltungen.
QString standardOrdner();
// Gemerkter Ordner (QSettings) oder der Standardordner. TANZTURNIER_VERANSTALTUNGEN geht
// vor: Der Selbsttest darf den echten Ordner nie anfassen (raeumeEin verschiebt Dateien).
QString gemerkterOrdner();
void merkeOrdner(const QString &pfad);
// Erster Zugriff auf den Ordner in einem Nebenfaden, die Oberfläche läuft weiter. macOS hält ihn an, bis der
// Benutzer die Frage nach dem Zugriff auf „Dokumente“ beantwortet hat, ein Netzlaufwerk bis zur Verbindung.
// `dauertAn` wird einmal gerufen, wenn der Zugriff nach `geduldMs` noch aussteht. `zugriff` ersetzt ihn im Test.
void warteAufZugriff(const QString &ordner, const std::function<void()> &dauertAn = {}, int geduldMs = 1000,
                     const std::function<void()> &zugriff = {});

// Warum sich der Ordner nicht nutzen oder anlegen lässt, als Satz; leer = nichts zu sehen. Unter Windows sieht Qt nicht
// jede Sperre, das Anlegen kann trotzdem scheitern.
QString hindernis(const QString &ordner);

// Vorgabe für einen Speichern-Dialog, immer mit Ordner: `ordner`, sonst der gemerkte, sonst „Dokumente“.
QString speichervorgabe(const QString &name, const QString &ordner = {});

// Alle Veranstaltungen im Ordner und seinen Unterordnern (eine Ebene), nach Datum absteigend (neueste zuerst),
// ohne Datum am Ende. Unlesbare Dateien erscheinen mit lesbar = false.
QList<Veranstaltungseintrag> liste(const QString &ordner);

// Titel anderer Veranstaltungen, die am Tag vor `von` enden oder am Tag nach `bis`
// beginnen (docs/anforderungen-dtv.md 2.8). Testveranstaltungen und `ausser` (Pfad) zählen nicht.
QStringList anNachbartagen(const QList<Veranstaltungseintrag> &liste, const QDate &von, const QDate &bis, const QString &ausser = {});

// Freier Pfad aus Datum und Titel („2026-12-19 Herbstpokal/2026-12-19 Herbstpokal.json“),
// bei Gleichnamigkeit mit „ (2)“ usw. Den Unterordner legt erst speichereNeu() an.
QString freierPfad(const QString &ordner, const QString &titel, const QString &datum);

// Wie freierPfad, mit fertigem Namen ohne Endung.
QString freierPfadFuer(const QString &ordner, const QString &name);
// Hat die Datei ihren eigenen Unterordner (gleicher Name)?
bool imEigenenOrdner(const QString &pfad);
// Ordner, in dem die Veranstaltung liegt: der über ihrem eigenen Unterordner,
// bei einer einzelnen Datei deren Ordner.
QString ordnerVon(const QString &pfad);
// Wie speichere(), legt aber den Unterordner an (bei Misserfolg wieder weg).
bool speichereNeu(const Veranstaltung &v, const QString &pfad, QString *fehler = nullptr);

// Ordnet einzeln liegende Veranstaltungen samt allen Begleitdateien (gleicher Name
// vor dem Punkt) in eigene Unterordner. Nur aufrufen, solange keine Veranstaltung
// geöffnet ist. Verschiebt nur, was lade() als Veranstaltung liest, je Veranstaltung
// ganz oder gar nicht. Liegt am Ziel schon eine, bleibt die Datei, wo sie ist.
// Was in den letzten `ruheSekunden` beschrieben wurde, bleibt bis zum nächsten Mal liegen:
// Ein zweites Programm könnte es offen haben und schriebe sonst am alten Ort weiter.
constexpr int kRuheSekunden = 600;
struct Einordnung {
    QHash<QString, QString> umgezogen; // alter Pfad → neuer Pfad
    QStringList fehler;                // je nicht verschobener Veranstaltung ein Satz
};
Einordnung raeumeEin(const QString &ordner, int ruheSekunden = kRuheSekunden);

// Neue Veranstaltungskennung (UUID) für den Mehrplatzbetrieb. Vergeben bei
// „Neu“, „Duplizieren“, „Speichern unter“ und beim ersten Speichern alter
// Dateien ohne Kennung.
QString neueVeranstaltungskennung();
// Neues Geheimnis für die gedruckten Check-in-Codes (kern/checkin.h). „Speichern
// unter“ behält das alte, damit gedruckte Codes weiter gelten.
std::string neuerCodeschluessel();
// Neue, leere Veranstaltung anlegen; liefert den Pfad oder leer (fehler).
QString neu(const QString &ordner, const QString &titel, const QString &datumIso, const QString &ort,
            QString *fehler = nullptr);
// Kopie mit Titel „… (Kopie)“ in eigenem Unterordner daneben; liefert den neuen Pfad.
QString dupliziere(const QString &pfad, QString *fehler = nullptr);
// Neuer Titel für eine nicht geöffnete Veranstaltung. Nur der Titel in der Datei ändert sich, alles andere bleibt,
// auch Felder, die dieser Programmstand nicht kennt, und die Kennung. Datei und Unterordner behalten ihren Namen wie bei
// einer Änderung im Feld „Titel“: Sicherungen, Digi-Zustand und gemerkte Pfade hängen daran.
// Lehnt ab, solange ein anderes Fenster oder ein anderer Rechner die Datei offen hat.
bool benenneUm(const QString &pfad, const QString &titel, QString *fehler = nullptr);
// Weitergeben als einzelne Datei: Die Veranstaltungsdatei wird unverändert nach `ziel` kopiert. Digi-Zustand (PINs),
// Protokoll und Sicherungen bleiben hier. `ziel` darf nicht im Veranstaltungsordner `ordner` liegen, sonst
// stünde die Kopie als zweite Veranstaltung in der Liste. `fremdesBild`: Hintergrundbild der Urkunden, das nur
// als Pfad in der Datei steht und deshalb nicht mitgeht (leer = keins).
bool exportiere(const QString &ordner, const QString &pfad, const QString &ziel, QString *fehler = nullptr,
                QString *fremdesBild = nullptr);
// Weitergegebene Datei in einen eigenen Unterordner übernehmen; `quelle` bleibt unverändert. Kennung und
// Codeschlüssel bleiben, es ist dieselbe Veranstaltung. `alsKopie` (sie liegt hier schon): Titel „… (importiert)“
// und neue Kennung; der Codeschlüssel bleibt wie bei „Speichern unter“, damit gedruckte Codes weiter gelten.
QString importiere(const QString &ordner, const QString &quelle, bool alsKopie, QString *fehler = nullptr);
// In den Papierkorb, samt Digi-Zustand, Digi-Protokoll und dem Ordner mit den Sicherungen
// neben der Datei (alle enthalten Personendaten). Im eigenen Unterordner geht dieser ganz,
// außer es liegt noch eine andere Veranstaltung darin. Sicherungen im zweiten Ziel bleiben liegen.
// false mit `fehler` auch dann, wenn die Datei im Papierkorb liegt, die Sicherungen aber nicht.
bool ordnerGehtMit(const QString &pfad); // geht der ganze Unterordner mit?
bool inPapierkorb(const QString &pfad, QString *fehler = nullptr);

} // namespace ordner
} // namespace tz
