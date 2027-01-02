// Ein Papierzettel der absoluten Wertung beim Abtippen: prüft jede Eingabe, trägt sie in die Runde ein und
// sagt, was noch fehlt. Ohne Oberfläche; die Tabelle dazu steht im AjsRundenDialog.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>

#include <string>
#include <vector>

namespace tz {

struct AjsKomponentenregel;

class AjsZettel {
    Q_DECLARE_TR_FUNCTIONS(tz::AjsRundenDialog)
public:
    // wertungsrichterId -1 = Abzüge der Chairperson; felder = Werte je Paar
    AjsZettel(Turnier &t, int runde, int tanz, int wertungsrichterId, int felder);

    // Beide liefern, warum nichts eingetragen wurde; leer = eingetragen.
    QString setzeAbzug(int nr, const QString &text, const std::string &grund);
    // `nummern` in der Reihenfolge des Zettels: im Finale darf kein Wert zweimal stehen.
    QString setzeWert(int nr, int feld, const QString &text, const std::vector<int> &nummern);
    QString anzeige(const QString &text, int feld) const;       // „875“ → „8,75“
    bool ausreisser(int nr, int feld) const;                    // weit neben den übrigen Werten des Zettels
    QString stand(const Veranstaltung &v) const;

private:
    bool tanzt(std::size_t starter) const;
    QString pruefe(int nr, int feld, const QString &text, int wert, const std::vector<int> &nummern) const;
    QString schonVergeben(int nr, int feld, int wert, const std::vector<int> &nummern) const;
    int offeneFelder() const;
    QString erlaubt() const;
    QString vergeben(const AjsKomponentenregel &k) const;

    Turnier &m_t;
    Runde &m_r;
    int m_tanz;
    int m_wr;
    int m_felder;
};

} // namespace tz
