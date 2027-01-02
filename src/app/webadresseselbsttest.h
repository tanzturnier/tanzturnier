// Selbsttest: Die Webserver-Adresse in der Statuszeile ist ein Knopf und öffnet die Seite im Browser.
#pragma once

#include <functional>

class QString;

namespace tz {

class Hauptfenster;

void webadresseTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe);

} // namespace tz
