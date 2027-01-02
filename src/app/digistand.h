// Was die Seite „Digis“ zeigt, ohne Oberfläche: Tanzwahl, Zeile je Wertungsrichter, Bogen, Hinweis.
// Grundlage sind der Stand des Digi-Dienstes (DigiDienst::status) und das Turnier.
#pragma once

#include "kern/modell.h"
#include "server/digidienst.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace tz {

enum class Digiton { Neutral, Gut, Schlecht };

struct Digizeile {
    int id = 0;
    bool ausgefallen = false; // absolute Wertung: steht noch in der Gruppe, wertet nicht mehr
    QString name, verbindung, kontakt, akku, taenze, bogenstand;
    Digiton verbindungston = Digiton::Neutral, akkuton = Digiton::Neutral;
    const DigiBogen *bogen = nullptr; // passt zur Runde, wie sie jetzt ist
    bool erfasst = false;
    bool abgesendet = false; // laut Gerät; nur dann lässt sich der Bogen erneut freigeben
};

// Bogen eines Wertungsrichters als Tabelle: Zeile je Paar, Spalte je Tanz oder Wert.
struct Digitabelle {
    QStringList spalten, paare;
    QList<QStringList> zellen;
    int breite = 0; // kann über die Überschriften hinausgehen
};

struct Digihinweis {
    QString text;
    bool tanzFreizugeben = false; // der Knopf für den nächsten Tanz geht
};

class Digistand {
public:
    using Bogensuche = std::function<const DigiBogen *(int wertungsrichter, int tanz)>;
    // `t` muss länger leben als der Stand.
    Digistand(const Veranstaltung &v, const Turnier &t, const QJsonObject &status);

    const Runde *runde() const { return m_r; }
    int rundenIndex() const { return m_ri; }
    bool absolut() const { return m_ajs; }
    int tanzzahl() const { return static_cast<int>(m_taenze.size()); }

    // Absolut gewertete Runden gibt der Rechner Tanz für Tanz frei.
    int tanzVorschlag() const { return std::max(0, m_letzterFreier); } // der zuletzt freigegebene
    QString tanzname(int tanz) const;
    QString tanzeintrag(int tanz) const; // „2. Tango – freigegeben“
    QString freigabeknopf() const;
    // -1 = ganze Runde. Alles Folgende gilt für diese Wahl.
    void waehle(int tanz);
    int tanz() const { return m_tanz; }
    bool frei() const { return m_frei; }
    // Runde steht bei „Wertungen erfassen“ und das Turnier läuft.
    bool bereit() const { return m_bereit; }

    const std::vector<int> &wertungsrichter() const { return m_ids; }
    int vorauswahl() const; // der erste mit Verbindung
    Digizeile zeile(int id, const Bogensuche &bogen) const;
    Digitabelle tabelle(const DigiBogen &b) const;
    // `hindernis` wird nur gefragt, wenn die ganze Runde auf ihre Freigabe wartet.
    Digihinweis hinweis(bool serverLaeuft, bool pinsFrei, int erfasst, const std::function<QString()> &hindernis) const;

private:
    QJsonObject geraet(int id) const;
    QString akkutext(const QJsonObject &w) const;
    QString taenzetext(const QJsonObject &w) const;
    QString bogenstandtext(const Digizeile &z, bool warnungBestaetigt) const;
    QString zelle(const DigiBogen &b, int paar, int spalte) const;
    Digihinweis tanzhinweis(int erfasst) const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const QJsonObject m_status;
    int m_ri;
    const Runde *m_r;
    bool m_ajs;
    std::vector<std::string> m_taenze;
    std::vector<int> m_ids;
    QHash<int, QJsonObject> m_jeTanz; // Freigaben der Runde (Kreuze und Plätze: eine unter -1)
    int m_naechster = -1, m_letzterFreier = -1, m_freieTaenze = 0;
    int m_tanz = -1;
    QJsonObject m_aktiv;
    bool m_frei = false, m_bereit;
    QJsonArray m_geraete;
};

// „Digi-Abgabe · 14:03:22 · WDSF-Prüfsumme 0042“; ohne Bogen, dass noch keine Eingabe da ist.
QString digiBogenzeile(const DigiBogen *b);
// „1:05“, aufgerundet; leer, wenn keine Uhr läuft.
QString digiRestzeit(const std::optional<qint64> &ms);
// Werte eines abgesendeten Bogens für den Ausdruck, je Paar einer; `zeile` zählt die Tänze im Bogen.
QStringList digiDruckwerte(const DigiBogen &b, std::size_t zeile, const Runde &r);

} // namespace tz
