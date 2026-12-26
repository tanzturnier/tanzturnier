// Veranstaltungsordner des Rechners: eine Datei je Veranstaltung im eigenen
// Format (.json). Alles hier ohne Dialoge, damit der Selbsttest es direkt
// aufrufen kann; die Rückfragen stellt die Auswahlseite.
#pragma once

#include "kern/modell.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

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
    QString kennung; // Veranstaltungskennung (Mehrplatz), leer bei alten Dateien
};

namespace ordner {

constexpr const char *kEndung = "json";

// Dokumente/Tanzturnier/Veranstaltungen.
QString standardOrdner();
// Gemerkter Ordner (QSettings) oder der Standardordner.
QString gemerkterOrdner();
void merkeOrdner(const QString &pfad);

// Alle Veranstaltungen im Ordner, nach Datum absteigend (neueste zuerst),
// ohne Datum am Ende. Unlesbare Dateien erscheinen mit lesbar = false.
QList<Veranstaltungseintrag> liste(const QString &ordner);

// Titel anderer Veranstaltungen, die am Tag vor `von` enden oder am Tag nach `bis`
// beginnen (docs/anforderungen-dtv.md 2.8). Testveranstaltungen und `ausser` (Pfad) zählen nicht.
QStringList anNachbartagen(const QList<Veranstaltungseintrag> &liste, const QDate &von, const QDate &bis, const QString &ausser = {});

// Freier Dateiname aus Datum und Titel („2026-12-19 Herbstpokal.json“),
// bei Gleichnamigkeit mit „ (2)“ usw. Legt den Ordner bei Bedarf an.
QString freierPfad(const QString &ordner, const QString &titel, const QString &datum);

// Neue Veranstaltungskennung (UUID) für den Mehrplatzbetrieb. Vergeben bei
// „Neu“, „Duplizieren“, „Speichern unter“ und beim ersten Speichern alter
// Dateien ohne Kennung.
QString neueVeranstaltungskennung();
// Neue, leere Veranstaltung anlegen; liefert den Pfad oder leer (fehler).
QString neu(const QString &ordner, const QString &titel, const QString &datumIso, const QString &ort,
            QString *fehler = nullptr);
// Kopie mit Titel „… (Kopie)“ im selben Ordner; liefert den neuen Pfad.
QString dupliziere(const QString &pfad, QString *fehler = nullptr);
// In den Papierkorb, samt Digi-Zustand, Digi-Protokoll und dem Ordner mit den Sicherungen
// neben der Datei (alle enthalten Personendaten). Sicherungen im zweiten Ziel bleiben liegen.
// false mit `fehler` auch dann, wenn die Datei im Papierkorb liegt, die Sicherungen aber nicht.
bool inPapierkorb(const QString &pfad, QString *fehler = nullptr);

} // namespace ordner
} // namespace tz
