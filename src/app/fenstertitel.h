// Titel des Hauptfensters, je System anders. „[*]“ ersetzt Qt durch das Zeichen für „geändert“.
#pragma once

#include <QString>

namespace tz {

QString auswahltitel(); // keine Veranstaltung offen
QString fenstertitel(const QString &veranstaltung, bool nurAnsicht);

} // namespace tz
