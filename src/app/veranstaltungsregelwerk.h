// Das Regelwerk der geöffneten Veranstaltung: Regeldateien anmelden, Fassung wählen und beim
// Öffnen gegen den gespeicherten Stand halten (ADR „Regelwerk als Daten“).
#pragma once

#include "fensterzugang.h"
#include "kern/regelwerk.h"

#include <QStringList>

namespace tz {

class Veranstaltungsregelwerk {
public:
    using Frage = std::function<bool(const QString &titel, const QString &text)>;
    using Meldung = std::function<void(const QString &titel, const QString &text)>;
    explicit Veranstaltungsregelwerk(const Fensterzugang &fenster);

    void meldeAn();                     // beim Start
    void waehle();                      // Fassung der Veranstaltung; der Verweis auf regeln() bleibt gültig
    bool pruefeStand(Veranstaltung &v); // wahr = die Veranstaltung wurde geändert

    const Regelwerk &regeln() const { return m_regelwerk; }
    const QStringList &warnungen() const { return m_warnungen; } // unbekannte Zusatzfelder der Regeldateien
    const QString &hinweis() const { return m_hinweis; }
    void setzeFrage(Frage f) { m_frage = std::move(f); }       // Ersatz für den Selbsttest
    void setzeMeldung(Meldung f) { m_meldung = std::move(f); } // ebenso

private:
    Fensterzugang m_f;
    Regelwerk m_regelwerk;
    Frage m_frage;
    Meldung m_meldung;
    QStringList m_warnungen;
    QString m_hinweis;
};

} // namespace tz
