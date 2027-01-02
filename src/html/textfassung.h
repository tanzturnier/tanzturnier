// Textfassung der HTML-Seiten (siehe htmlexport.h). Nur für src/html.
#pragma once

#include <QString>

namespace tz::htmlseiten {

// Die Textdateien entstehen aus dem Inhalt (<main>) genau der HTML-Seiten, die
// der Export erzeugt. Damit gibt es keine zweite Entscheidung darüber, was
// veröffentlicht wird: was die Seite zurückhält, fehlt auch im Text. Gelesen
// wird nur das eigene, feste Markup der Seiten (Überschriften, Angabenlisten,
// Tabellen mit caption/th/td, Hinweise, Turnierliste der Übersicht).
QString htmlZuText(const QString &html);

} // namespace tz::htmlseiten
