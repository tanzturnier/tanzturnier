// Angaben zum Wettbewerb eines Turniers (Wettbewerbsart, Form, Gruppe, Klasse, Turnierart) ändern, samt allem, was
// davon abhängt: Tänze, Vorgaben der Art und Meisterschaftsplätze. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <string>

namespace tz {

enum class Angabe { Wettbewerbsart, Turnierform, Startgruppe, Startklasse, Turnierart };

class Turnierangaben {
    Q_DECLARE_TR_FUNCTIONS(tz::TurnierSeite)
public:
    // `dtv`: Regelwerk des DTV, nullptr = keines geladen
    Turnierangaben(const Veranstaltung &v, const Regelwerk *dtv, Turnier &t) : m_v(v), m_dtv(dtv), m_t(t) {}

    const Regelwerk *regelwerk() const; // zur Auswahl: das des Verbands, nach dem das Turnier läuft
    const Wettbewerbsart *wettbewerbsart() const;
    // Liefert, warum es nicht geht (Satz des Kerns); leer = gesetzt.
    std::string setze(Angabe angabe, std::string wert);

private:
    std::string setzeWettbewerbsart(const std::string &wert);
    std::string setzeTurnierart(const std::string &wert);
    void setzeStartgruppe(const std::string &wert);
    void setzeMeisterschaftsplaetze();

    const Veranstaltung &m_v;
    const Regelwerk *m_dtv;
    Turnier &m_t;
};

// Was beim Umstellen von `alt` auf `neu` an eingetragenen Angaben wechselt, je Angabe eine Zeile.
QStringList verlustBeimUmstellen(const Turnier &alt, const Turnier &neu);
// Dieselben Angaben zum Wettbewerb (Wettbewerbsart bis Meisterschaftsplätze)?
bool gleicheAngaben(const Turnier &a, const Turnier &b);
void uebernimmAngaben(Turnier &t, const Turnier &a);

} // namespace tz
