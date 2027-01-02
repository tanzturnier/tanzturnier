// Sicherungskopien der offenen Veranstaltung (daten/sicherung.h) und ihr Stand in der Statuszeile.
#pragma once

#include "fensterzugang.h"

#include <QString>

#include <functional>

class QStatusBar;
class QWidget;

namespace tz {

class Veranstaltungsdatei;
enum class Sicherungsanlass;
struct Veranstaltung;

// Der Sicherungsdienst wird ein Kind des Fensters.
void baueSicherungsstatus(QWidget *fenster, QStatusBar *zeile, std::function<const Veranstaltung *()> veranstaltung, std::function<QString()> pfad);
// Liste der Sicherungen, nicht modal, ein Fenster je Hauptfenster (R13). Nach dem Wiederherstellen ist die Datei schon geschrieben.
void zeigeSicherungen(const Fensterzugang &f, Veranstaltungsdatei &datei, std::function<void(const Veranstaltung &)> wiederhergestellt);
// Vor einem Eingriff, der Wertungen kosten kann. Am Arbeitsplatz hält sie der Rechner selbst fest.
bool sichereJetzt(const Fensterzugang &f, Sicherungsanlass anlass, QString *fehler);

} // namespace tz
