// Untermenü „Sprache / Language“ zur Wahl aus sprache.h.
#pragma once

#include <functional>

class QMenu;
class QWidget;

namespace tz {

// `sofort`: wechselt gleich, falls möglich (true); sonst gilt die Wahl ab dem nächsten Start.
void baueSprachmenue(QMenu *menue, QWidget *fenster, const std::function<bool()> &sofort = {});

} // namespace tz
