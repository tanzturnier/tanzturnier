// Was die herausgelösten Teile des Hauptfensters von ihm brauchen. Mehr sollen sie nicht kennen.
#pragma once

#include "seitenart.h"

#include <QString>

#include <functional>

class QWidget;

namespace tz {

struct Kontext;
struct Veranstaltung;

struct Fensterzugang {
    QWidget *fenster = nullptr; // Elternteil der Dialoge
    Veranstaltung &v;
    Kontext &kontext;
    std::function<bool()> zeigtAuswahl; // keine Veranstaltung offen
    std::function<bool()> nurAnsicht;
    std::function<int()> gewaehltesTurnier;
    std::function<void(Seitenart, int turnier)> zeigeSeite;
    std::function<void(const QString &text, int ms)> melde; // Statuszeile
};

} // namespace tz
