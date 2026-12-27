// Fehlerberichte (docs/diagnose.md): Inhalt zusammenstellen, verschließen, in den
// Ausgang legen. Gesendet wird von Berichtsender, auch später und von einem anderen
// Programmlauf aus. Ohne Oberfläche, auch der Wächter benutzt es.
#pragma once

#include "diagnose/zip.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace tz {

// „KMT-427“: am Telefon leicht zu nennen, keine verwechselbaren Buchstaben. Nicht
// weltweit eindeutig; dafür trägt jeder Bericht zusätzlich eine UUID.
QString neueBerichtsnummer();
// Eingabe von Hand („kmt 427“) in dieselbe Form; leer, wenn es keine Nummer ist.
QString berichtsnummerAus(const QString &eingabe);

struct Bericht {
    QString nummer = neueBerichtsnummer();
    QString kennung; // UUID
    QString art;     // „problem“, „absturz“, „beendet“, „haenger“
    QString version;
    Dateiliste dateien;

    Bericht();
    // Text oder Daten; zu große Dateien behalten nur das Ende.
    void nimm(const QString &name, const QByteArray &inhalt);
    // Die Protokolle der letzten `laeufe` Läufe, neuester zuerst.
    void nimmLaeufe(const QString &basis, int laeufe = 3);

    QJsonObject kopf() const; // steht unverschlüsselt vor dem Bericht
    QByteArray zip() const;
};

// Öffentlicher Schlüssel aus berichtschluessel.txt, leer: noch keiner angelegt. Dann
// verlässt kein Bericht den Rechner von selbst.
QByteArray berichtSchluessel();
void setzeBerichtSchluessel(const QByteArray &oeffentlich); // Tests und Leser

// Verschlossen als Bytes; leer ohne Schlüssel.
QByteArray verschlossen(const Bericht &b);
// Legt den Bericht verschlossen in <basis>/ausgang. false ohne Schlüssel oder Platz.
bool legeInAusgang(const Bericht &b, const QString &basis, QString *fehler = nullptr);
QStringList ausgang(const QString &basis); // Dateien, älteste zuerst
QString berichtsendung(); // Endung mit Punkt

// Wahl des Anwenders (Vorgabe: an) und Notbremse gegen Absturzschleifen.
bool berichteAutomatisch();
void setzeBerichteAutomatisch(bool an);
void verwirfAutomatische(const QString &basis); // wartende Absturzberichte; von Hand gemeldete bleiben
bool automatischErlaubt(const QString &basis);

} // namespace tz
