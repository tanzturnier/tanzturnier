// Meldungen und Rückfragen im Aufbau des Systems: macOS über NSAlert, Windows
// wie der Inhaltsdialog von WinUI (Überschrift, Text, kein Fragezeichen).
// Ohne setzeNativ(true) (Linux, Selbsttest, Testprogramme) bleibt es bei der
// QMessageBox mit unverändertem Text.
#pragma once

#include <QMessageBox>

namespace tz {

struct Systemmeldung {
    using Knopf = QMessageBox::StandardButton;
    using Knoepfe = QMessageBox::StandardButtons;

    static void setzeNativ(bool an);

    static Knopf question(QWidget *eltern, const QString &titel, const QString &text,
                          Knoepfe knoepfe = Knoepfe(QMessageBox::Yes | QMessageBox::No),
                          Knopf vorgabe = QMessageBox::NoButton);
    static Knopf information(QWidget *eltern, const QString &titel, const QString &text,
                             Knoepfe knoepfe = QMessageBox::Ok, Knopf vorgabe = QMessageBox::NoButton);
    static Knopf warning(QWidget *eltern, const QString &titel, const QString &text,
                         Knoepfe knoepfe = QMessageBox::Ok, Knopf vorgabe = QMessageBox::NoButton);
    static Knopf critical(QWidget *eltern, const QString &titel, const QString &text,
                          Knoepfe knoepfe = QMessageBox::Ok, Knopf vorgabe = QMessageBox::NoButton);

    // Rückfrage, deren Knöpfe sagen, was geschieht: „Neu auslosen“ / „Abbrechen“. Der
    // Anfangsbuchstabe des Verbs ist das Kürzel; Eingabe (Vorgabe) und Esc brechen ab.
    static bool bestaetige(QWidget *eltern, const QString &titel, const QString &text, const QString &verb,
                           QMessageBox::Icon symbol = QMessageBox::Question);

    // Fertig zusammengestellte Box (eigene Knöpfe) statt box.exec().
    // Titel gesondert: QMessageBox verwirft ihn auf dem Mac.
    static int zeige(QMessageBox &box, const QString &titel);

    // Kam die Meldung erst, als das Hauptfenster schon zu war, endet das Programm sonst nie: Qt zählt ein Fenster mit
    // Besitzer nicht als letztes. Danach aufrufen; ohne sichtbares Fenster beendet es das Programm.
    static void beendeOhneFenster();
};

} // namespace tz
