// Zeilen und Spalten der Ergebnistabelle in Worten, ohne Oberfläche: Plätze nach Stichrunde und Disqualifikation,
// Skating-Regel, geschlagene Paare, die kurzen Fassungen (Sichtung, Partnerturnier) und was zum Ergebnis noch fehlt.
#pragma once

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/gesamtergebnis.h"
#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <map>
#include <vector>

namespace tz {

QString zahlText(double wert);                    // "3" bzw. "3,5"
QString platzText(double platz, int anzahlGleich); // "1." oder "2.–3." bei geteiltem Platz

struct Ergebnisspalte {
    QString name;
    QString hinweis; // Tooltip; leer = keiner
    bool versteckt = false;
};

struct Endrundenzeile {
    int startnummer = 0;
    QString platz;
    QString paar, paarHinweis;
    QStringList taenze; // Platz oder Punkte je Tanz
    QString summe;
    QString regel, regelHinweis;
    QString geschlagen;
    bool nachStichrunde = false; // die Stichrunde hat den Platz entschieden
};

// Ergebnis ohne Tanzplätze: Klassen einer Sichtung oder die Plätze eines Partnerturniers.
struct Kurzzeile {
    QString vorn;
    int startnummer = 0;
    int geschlagen = -2; // -2: Spalte entfällt
};

// Die Zeilen einer ausgewerteten Platzierungsrunde, in der Folge der Anzeige.
class Endrundenzeilen {
    Q_DECLARE_TR_FUNCTIONS(tz::ErgebnisTabelle)
public:
    // Turnier, Runde (aus diesem Turnier) und Auswertung müssen so lange leben wie dieses Objekt.
    Endrundenzeilen(const Veranstaltung &v, const Turnier &t, const Runde &r, const Endrundenauswertung &a);
    std::vector<Endrundenzeile> zeilen() const;

private:
    void sammleStichrunde();
    void ordneNachStichrunde();
    Endrundenzeile zeile(std::size_t i) const;
    QString platzfeld(std::size_t i, bool disqualifiziert) const;
    void setzePaar(Endrundenzeile &z) const;
    void setzeWerte(Endrundenzeile &z, std::size_t i) const;
    void setzeRegel(Endrundenzeile &z, const Endplatz &p) const;
    const Ergebniszeile *gesamtzeile(int startnummer) const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Runde &m_r;
    const Endergebnis &m_e;
    bool m_punkte;
    AjsAuswertung m_absolut; // nur Punkterunden; Paare wie die Startnummern
    Gesamtergebnis m_gesamt;
    std::map<int, Platzbereich> m_imGesamt;
    std::map<int, Platzbereich> m_durchStichrunde;
    std::vector<std::size_t> m_folge;
};

class Ergebnistext {
    Q_DECLARE_TR_FUNCTIONS(tz::ErgebnisTabelle)
public:
    Ergebnistext(const Veranstaltung &v, const Turnier &t) : m_v(v), m_t(t) {}

    std::vector<Ergebnisspalte> spalten(const Runde &r) const;
    // Was zum Ergebnis der Runde fehlt; leer = auswertbar. `r` nullptr = noch nicht angelegt.
    QString ohneWertung(const Runde *r) const; // vor der Auswertung
    static QString nichtAuswertbar(const Endrundenauswertung &a);
    // Kombiniertes Turnier: getanzt wird im führenden, hier stehen die eigenen Plätze (F I 7.1.10).
    static QString wartetAuf(const Turnier &fuehrend);
    std::vector<Kurzzeile> partnerzeilen() const;
    std::vector<Kurzzeile> sichtungszeilen() const; // TAF F.2.8.10: Klassen statt Plätzen und Punkten

private:
    const Veranstaltung &m_v;
    const Turnier &m_t;
};

} // namespace tz
