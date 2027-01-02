// Übersicht aller Abläufe einer Regelwerksfassung (ablaufplanansicht.h) in Worten, ohne Oberfläche.
#pragma once

#include "kern/ablaufplan.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <vector>

namespace tz {

class Ablaufuebersichttext {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufplanAnsicht)
public:
    // `alle`: sämtliche Abläufe der Fassung; einige Angaben hängen davon ab, ob es neben `a` weitere gibt.
    static QString name(const Ablaufuebersicht &a);
    static QString turnierformen(const std::vector<Ablaufuebersicht> &alle, const Ablaufuebersicht &a);
    static QString absolut(const Ablaufuebersicht &a); // leer = keine absolute Wertung
    // Cup mit demselben Ablauf wie die übrigen Turniere der Art?
    static bool gewoehnlicheRunden(const std::vector<Ablaufuebersicht> &alle, const Ablaufuebersicht &a);

    static QString runde(const Uebersichtsrunde &u);
    static QString wertungen(const Uebersichtsrunde &u);
    static QString danach(const Uebersichtsrunde &u); // je Zeile eine Möglichkeit, der Sonderfall zuletzt

private:
    static QString folge(const Uebersichtsrunde &u, const Uebersichtsfolge &f);
    static QString stelle(const std::string &durch);
};

} // namespace tz
