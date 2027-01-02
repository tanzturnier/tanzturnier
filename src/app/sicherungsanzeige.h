// Sicherungskopien der offenen Veranstaltung (daten/sicherung.h) und ihr Stand in der Statuszeile.
#pragma once

#include <QString>

#include <functional>

class QStatusBar;
class QWidget;

namespace tz {

struct Veranstaltung;

// Der Sicherungsdienst wird ein Kind des Fensters.
void baueSicherungsstatus(QWidget *fenster, QStatusBar *zeile, std::function<const Veranstaltung *()> veranstaltung, std::function<QString()> pfad);

} // namespace tz
