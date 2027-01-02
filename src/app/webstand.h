// Was die Statuszeile über die Webseiten der Veranstaltung sagt.
#pragma once

#include <QDateTime>
#include <QString>

#include <optional>

namespace tz {

struct Weblage {
    bool live = false;       // nach jeder Runde automatisch
    bool hochladen = false;  // auf den Server, sonst nur in den Ordner
    bool laeuft = false;     // Export gerade unterwegs
    bool andereDatei = false; // die Seiten kamen bisher aus einer anderen Datei
    QString bisherigeDatei;
    bool ok = true;          // letzter Lauf vollständig
    QDateTime zuletztOk;     // letzter vollständiger Lauf
    QDateTime imNetz;        // letztes vollständiges Hochladen
    QString ergebnis;        // letzter Lauf als Satz, leer = noch keiner
};

struct Webanzeige {
    QString text;
    QString hinweis;
    bool fehler = false;
};

// Ohne Wert: nichts anzuzeigen. `heute`: dann genügt die Uhrzeit.
std::optional<Webanzeige> webanzeige(const Weblage &l, const QDate &heute);

} // namespace tz
