// Menüs, die jedes Programm hat: „Bearbeiten“ und „Fenster“.
#pragma once

class QMainWindow;

namespace tz {

void baueBearbeitenmenue(QMainWindow *fenster);
void baueFenstermenue(QMainWindow *fenster); // mit den offenen freien Fenstern (freiesfenster.h)

} // namespace tz
