// Kleines ZIP zum Einpacken eines Berichts: jede Datei ganz im Speicher, UTF-8-Namen.
// Der Bericht lässt sich so mit jedem Betriebssystem öffnen. Nur Qt Core.
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <utility>

namespace tz {

using Dateiliste = QList<std::pair<QString, QByteArray>>; // Name im Archiv, Inhalt

QByteArray packeZip(const Dateiliste &dateien);
// Liest nur, was packeZip schreibt; leer bei beschädigtem Inhalt. `hoechstens`: ausgepackte Größe.
Dateiliste entpackeZip(const QByteArray &zip, qint64 hoechstens = qint64(512) << 20);

} // namespace tz
