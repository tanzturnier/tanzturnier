// „Speichern unter“: wohin die Veranstaltung soll.
#pragma once

#include <QString>

#include <functional>

class QWidget;

namespace tz {

struct Veranstaltung;

// offen: Pfad der geöffneten Datei, leer = noch nie gespeichert; ablage: der Ordner aller Veranstaltungen.
// Leer = abgebrochen. Direkt im Ordner gewählt, bekommt die Datei ihren eigenen Unterordner.
QString waehleSpeicherziel(QWidget *eltern, const Veranstaltung &v, const QString &offen, const std::function<QString()> &ablage);

} // namespace tz
