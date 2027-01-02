#include "netzwege.h"

#include "netzbetrieb.h"
#include "seiten.h"

#include <QCoreApplication>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

Netzbetrieb *aktiv(const Fensterzugang &f) // nullptr, solange der Mehrplatzbetrieb aus ist
{
    Netzbetrieb *nb = f.betrieb();
    return nb && nb->modus() != Netzbetrieb::Modus::Aus ? nb : nullptr;
}

} // namespace

void verbindeNetzwege(const Fensterzugang &f)
{
    f.kontext.starterGesperrt = [f] {
        return f.nurAnsicht() ? Texte::tr("Starterdaten und Startnummern, die für mehrere Turniere gelten, ändert nur der Hauptrechner (zentrale "
                                 "Starterliste); hier nur Meldungen dieses Turniers.")
                            : QString();
    };
    f.kontext.arbeitsplatz = [f] { return f.nurAnsicht(); };
    f.kontext.teamGeaendert = [f](int turnierId, int starterId, const Teamaenderung &a) {
        if (Netzbetrieb *nb = aktiv(f))
            nb->teamGeaendert(turnierId, starterId, a);
    };
    f.kontext.nachmeldenGesperrt = [f] {
        if (!f.nurAnsicht() || f.v.startnummernModus == StartnummernModus::JeTurnier)
            return QString();
        const Netzbetrieb *nb = aktiv(f);
        return nb && nb->kannBuchen() ? QString()
                                      : Texte::tr("Die Startnummern gelten für mehrere Turniere. Ohne Verbindung zum Hauptrechner lässt sich hier keine "
                                           "vergeben, sie könnte schon an einem anderen Rechner ausgegeben sein. Bitte warten, bis die Verbindung steht.");
    };
    f.kontext.wertungsrichterGesperrt = [f] {
        return f.nurAnsicht() ? Texte::tr("Steht die Person nicht in der Liste, trägt sie der Hauptrechner unter „Wertungsrichter“ ein.") : QString();
    };
    f.kontext.turnierBearbeitetVon = [f](int turnierId) {
        Netzbetrieb *nb = aktiv(f);
        return nb ? nb->sperreBei(turnierId) : QString();
    };
    f.kontext.verteile = [f] {
        if (Netzbetrieb *nb = aktiv(f); nb && nb->modus() == Netzbetrieb::Modus::Hauptrechner)
            nb->standJetztSenden();
    };
    f.kontext.checkinStellen = [f](const Checkinbuchung &b, QString *fehler) {
        if (Netzbetrieb *nb = aktiv(f))
            return nb->checkinStellen(b, fehler);
        if (fehler)
            *fehler = Texte::tr("Warten auf Verbindung zum Hauptrechner. Es wurde nichts gespeichert.");
        return false;
    };
}

} // namespace tz
