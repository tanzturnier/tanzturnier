// Dieselben Starter und Offiziellen in ESV und WDSF wiedererkennen, nur an Kennungen, nie am Namen.
//
// Ein WDSF-Turnier in Deutschland steht in beiden Systemen, und beide liefern vor dem Turnier
// eine Startliste. Die ESV nennt Starter-ID, DTV-Nummern und, wenn vorhanden, die MIN. Die WDSF
// nennt Paarkennung und MIN, aber nie eine Nummer des DTV. Die MIN ist also die gemeinsame Nummer.
// Fehlt sie bei der ESV, lässt sich der Starter nicht zuordnen; der Import nennt ihn dann.
#pragma once

#include "kern/modell.h"

#include <QString>
#include <QStringList>

#include <string>
#include <vector>

namespace tz {

// Startgruppe des DTV („Hauptgruppe“) in der Schreibweise der WDSF („Adult“) und zurück; leer = keine Entsprechung.
QString wdsfGruppeZurDtvGruppe(const QString &dtv);
QString dtvGruppeZurWdsfGruppe(const QString &wdsf);

enum class Gleichheit {
    Nein,
    Teilweise, // eine Person an der Nummer, bei der anderen fehlt eine gemeinsame; Team: mehr als der halbe Kader
    Nummer,    // alle Personen an DTV-Nummer oder MIN
    Kennung,   // Starter-ID der ESV oder Paarkennung bzw. Team-ID der WDSF
};

// Vergleicht die Personen zweier Paare oder Solisten. `getauscht`: Partner und Partnerin stehen andersherum.
Gleichheit gleichePersonen(const Starter &a, const Starter &b, bool *getauscht = nullptr);

struct Startertreffer {
    int starterId = 0; // 0 = keiner
    Gleichheit art = Gleichheit::Nein;
    bool getauscht = false;
};
// Sucht `gesucht` in der Starterliste. Kennungen darin: paarId (nur mit ausEsv) und wdsfKennung. „Teilweise“ zählt
// nur für Starter, die in `turnier` gemeldet sind: Dort kann eine Person nur einmal starten.
Startertreffer findeGleichenStarter(const Veranstaltung &v, const Starter &gesucht, const Turnier *turnier = nullptr);

// Fehlt die Kennung, an der sich der Starter bei der WDSF wiederfinden lässt (MIN einer Person, Team-ID)?
bool ohneWdsfNummer(const Starter &s);

// Paare und Solisten eines Turniers mit einer gemeinsamen Person (gleiche DTV-Nummer oder MIN): „12 A – B / 40 A – C“.
QStringList doppeltGemeldet(const Veranstaltung &v, const Turnier &t);

// Offizielle an DTV-ID oder MIN. Ältere Dateien führen die MIN als Verbands-ID, aber nie bei Einträgen aus der ESV.
template <typename P>
P *findeOffiziellen(std::vector<P> &liste, const std::string &dtv, const std::string &min)
{
    for (P &x : liste)
        if ((!dtv.empty() && x.verbandsId == dtv) || (!min.empty() && (x.wdsfId == min || (!x.ausEsv && x.verbandsId == min))))
            return &x;
    return nullptr;
}

} // namespace tz
