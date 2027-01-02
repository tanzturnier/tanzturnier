// Stand einer Kreuzrunde auf der Seite „Runden“: Abweichungen von der Vorgabe, Reihenfolge, möglicher Schnitt
// und was danach folgt. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"
#include "kern/rundenablauf.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace tz {

struct Platzbereich;

int kreuzeVon(const Runde &r, size_t tanz, size_t wr); // Kreuze eines Wertungsrichters in einem Tanz

class Kreuzrundenstand {
    Q_DECLARE_TR_FUNCTIONS(tz::RundenSeite)
public:
    struct Zeile {
        QStringList spalten; // Platz, Nummer, Paar, Kreuze
        bool weiter = false;
    };
    // `gewaehlt`: in der Auswahl „Weiter kommen“ eingestellt; gilt nur, wenn der Schnitt möglich ist.
    Kreuzrundenstand(const Veranstaltung &v, const Turnier &t, int runde, std::optional<int> gewaehlt = std::nullopt);

    QString abweichungen() const; // leer = alles wie vorgegeben
    const std::vector<int> &moeglicheSchnitte() const { return m_e.moeglicheSchnitte; }
    int schnitt() const { return m_schnitt; }
    Rundenart naechsteArt() const;
    bool naechsteMoeglich() const { return m_schnitt > 0 && m_schnitt <= static_cast<int>(m_r.startnummern.size()); }
    std::vector<Zeile> zeilen() const; // Disqualifizierte am Ende, ohne Platz
    QString entscheidung(const QString &fehlerfarbe) const; // HTML

private:
    void nimmMehrheit();
    int waehleSchnitt(std::optional<int> gewaehlt) const;
    bool moeglich(int schnitt) const;
    QString falscheKreuzzahl() const;
    QString kreuzeBeiAbwesenden() const;
    bool feldOffen() const;
    QString platz(int z) const;
    QString folge(const QString &fehlerfarbe) const;
    QString stichrunde() const;

    const Veranstaltung &m_v;
    const Turnier &m_t;
    int m_ri;
    const Runde &m_r;
    const Regelwerk &m_regeln;
    Vorrundenergebnis m_e;
    NaechsteRunde m_x;
    int m_teiler;
    QString m_mehrheit; // Begründung, wenn nicht der Teiler entscheidet
    int m_schnitt;
};

} // namespace tz
