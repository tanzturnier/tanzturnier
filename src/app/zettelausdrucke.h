// Welche Wertungsrichterzettel dieser Platz in dieser Sitzung gedruckt oder als PDF gespeichert hat, gleich auf welchem Weg
// (gemeldet von vorschau.cpp). Die Erfassung fragt danach neu, wer auf dem Zettel steht, und erkennt Runden mit verschiedenen
// Ausdrucken. Gespeichert wird nichts.
#pragma once

#include "druck/druck.h"
#include "kern/modell.h"
#include "papierstand.h"

#include <QObject>

#include <map>
#include <set>
#include <utility>
#include <vector>

namespace tz {

class Zettelausdrucke : public QObject {
    Q_OBJECT
public:
    static Zettelausdrucke &hier();
    void merke(const QList<Dokument> &dokumente);
    void vergiss(); // andere Veranstaltung
    // Startnummern der laufenden Runde, die nur auf einem Teil der Ausdrucke stehen; leer: alle Zettel haben dieselben Zeilen.
    std::vector<int> verschieden(const Turnier &t, const Runde &r) const;
    // Eine davon hat nach der letzten Antwort gerade keine Zeile: Andere Zettel des Stapels können länger sein.
    bool zeileFehlt(const Turnier &t, const Runde &r, const Papierstand &papier) const;

signals:
    void gedruckt(int turnierId, int runde);

private:
    struct Stapel {
        std::vector<int> startnummern;     // der Runde; mit anderen ist es eine neue
        std::set<std::vector<int>> ohne;   // je Fassung: wer auf dem Papier fehlt
    };
    std::map<std::pair<int, int>, Stapel> m_stapel; // Turnier, Runde
};

} // namespace tz
