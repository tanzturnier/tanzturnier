// Freigabe der Ergebnisse für die Videoausgabe, ohne Oberfläche: Was darf ohne Rückfrage auf
// Sendung? Eine Freigabe gilt nur für den Stand, der ihr zugrunde lag; jede Korrektur hebt sie auf.
#pragma once

#include "videoszene.h"

#include <QHash>
#include <QSet>
#include <QString>

#include <functional>

namespace tz {

class VideoFreigaben {
public:
    enum class Stufe { Gesperrt, Siegerehrung, Alles };
    // Wofür eine Freigabe aus der Vorschau gilt: nur dieser Tanz, nur das Kleine Finale, nur der
    // jetzige Zwischenstand, die Plätze einzeln oder das ganze Ergebnis.
    enum class Umfang { Tanz, Finale, Zwischenstand, Siegerehrung, Alles };

    explicit VideoFreigaben(const Veranstaltung &v)
        : m_v(v)
    {
    }

    // Turnier::id, ohne Kennung aus dem Index.
    int schluessel(int turnier) const;
    Stufe stufe(int turnier) const;
    void setze(int turnier, Stufe s);
    void siegerGezeigt(int turnier); // jetzt gibt es nichts mehr zu verraten
    // Darf `bild` mit der Auswahl `w` ohne Rückfrage hinaus? `szene` ist das Bild in der Vorschau.
    bool freigegeben(Videobild bild, const Videowahl &w, const Videoszene &szene) const;
    // Darf der Platz nach offener Wertung für `w` hinaus?
    bool platzFrei(const Videowahl &w) const;

    Umfang umfang(Videobild bild, const Videowahl &w) const;
    QString stand(Videobild bild, const Videowahl &w) const; // Plätze, für die eine Freigabe von `bild` gilt
    void gibFrei(Videobild bild, const Videowahl &w);

    // Freigaben aller Turniere gegen das Modell; `hinweis` beschreibt, was erloschen ist.
    void pruefe(const std::function<QString(const Turnier &)> &hinweis);
    bool istErloschen(int turnier) const { return m_erloschen.contains(schluessel(turnier)); }
    const QHash<int, QString> &erloschen() const { return m_erloschen; } // Hinweise, bis neu freigegeben ist

private:
    struct Freigabe {
        QString stand;
        Stufe stufe = Stufe::Gesperrt;
    };
    const Turnier *turnier(int i) const;
    const Runde *runde(const Videowahl &w) const;
    QString listenstand(Videobild bild, Videowahl w) const; // Inhalt aller Seiten zum Vergleichen
    QString tanzstand(const Videowahl &w) const;            // Turnier, Runde, Tanz und Plätze
    bool nurDieserTanz(Videobild bild, const Videowahl &w) const; // Ergebnis nach Tanz im Skatingsystem
    bool nurNachrangig(Videobild bild, const Videowahl &w) const; // zeigt nur ein Kleines Finale
    bool offenePlaetze(Videobild bild, const Videowahl &w) const; // Kiss and Cry mit Plätzen: verrät das Ergebnis

    const Veranstaltung &m_v;
    // Jeweils schluessel() → Stand bei der Freigabe.
    QHash<int, Freigabe> m_freigaben;
    QHash<int, QString> m_finale;
    QHash<int, QString> m_zwischenstand;
    QSet<QString> m_taenze; // tanzstand()
    QHash<int, QString> m_erloschen;
};

} // namespace tz
