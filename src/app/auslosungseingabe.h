// Auslosung einer Runde auf der Seite „Runden“: Herkunft und Tabelle der gespeicherten, Prüfung einer von Hand
// eingegebenen. Ohne Oberfläche.
#pragma once

#include "kern/auslosung.h"
#include "kern/modell.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <string>
#include <vector>

namespace tz {

class Losungstext {
    Q_DECLARE_TR_FUNCTIONS(tz::RundenSeite)
public:
    Losungstext(const Turnier &t, const Runde &r) : m_t(t), m_r(r) {}

    bool da() const { return hatAuslosung(m_r); }
    bool passt() const { return auslosungPasst(m_t, m_r); }
    QString herkunft(const QString &fehlerfarbe) const; // HTML
    QStringList spalten() const;          // Gruppen, bei Solotänzen Startpositionen
    QStringList taenze() const;           // Zeilen der gespeicherten Auslosung
    QStringList zeile(int tanz) const;
    // Startnummern der Runde und die gespeicherten Gruppen als Text, wie man sie eingibt
    QString startnummern() const;
    QString eingabetext(int tanz) const;

private:
    bool solo() const;
    const Turnier &m_t;
    const Runde &m_r;
};

// Je Tanz ein Text, eine Zeile je Gruppe; `alleGleich`: nur der erste gilt, für alle Tänze.
// Liefert, was nicht stimmt; leer = `ergebnis` ist vollständig.
std::vector<std::string> leseAuslosung(const Turnier &t, const Runde &r, const QStringList &textJeTanz, bool alleGleich, Auslosung &ergebnis);

} // namespace tz
