// Takt der Automatik (videoautomatik.h), ohne Oberfläche und ohne eigene Uhr: Welche Einblendung des
// Plans ist jetzt an der Reihe, wann geht sie weg? Zeiten in Millisekunden seit dem Einschalten.
#pragma once

#include "videoautomatik.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>

namespace tz {

class VideoAutomatiklauf {
public:
    void beginne(); // eben eingeschaltet
    const Automatikplan &plan() const { return m_plan; }
    // Neuer Blick auf Uhrzeit und Zeitplan nötig? Auch, wenn der Plan nicht mehr zu den Turnieren passt.
    bool planFaellig(const Veranstaltung &v, qint64 jetzt) const;
    // true = die Lage ist eine andere: Was von der Automatik steht, muss weg.
    bool plane(const Veranstaltung &v, Automatikplan neu, qint64 jetzt);
    void ohneRuhe() { m_ruhe = 0; }

    struct Tat {
        bool leeren = false;
        const Automatikschritt *zeige = nullptr;
    };
    // `warten`: Minuten, bis Paare einer Folgerunde und das Ergebnis kommen dürfen.
    Tat takt(qint64 jetzt, int warten);

    bool steht() const { return m_bis >= 0; } // auf Sendung ist ein Bild der Automatik
    void stehtBis(qint64 bis) { m_bis = bis; }
    void istWeg() { m_bis = -1; }

private:
    bool wartet(const Automatikschritt &s, qint64 jetzt, int warten) const;
    bool schonGezeigt(int i) const;

    Automatikplan m_plan;
    qint64 m_bis = -1;     // so lange steht das jetzige Bild, -1 = keins von der Automatik
    qint64 m_ruhe = 0;     // vorher kommt nichts, die Lage hat sich eben geändert
    qint64 m_wieder = 0;   // nächste wiederkehrende Einblendung
    qint64 m_planen = 0;   // nächster Blick auf Uhrzeit und Zeitplan
    QHash<qint64, qint64> m_gesehen; // Turnier und Runde oder Ergebnis → seit wann bekannt
    QSet<QString> m_ergebnisse;      // schon gezeigte Ergebnisseiten
    int m_block = 0;       // Ergebnisseiten seit der letzten Pause
    QList<int> m_gezeigt;  // Schritte, die einmal kommen und schon zu sehen waren
    int m_reihe = 0;       // Stelle unter den wiederkehrenden
};

} // namespace tz
