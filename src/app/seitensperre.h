// Sperrbereich der gezeigten Seite im Netz (2026-12-21, mehrplatz.md §6/§7), ohne
// Oberfläche: anfordern bei der ersten Eingabe, freigeben beim Verlassen der Seite,
// Hinweis über der Seite. Welcher Bereich zur Seite gehört, weiß das Hauptfenster.
#pragma once

#include <QCoreApplication>
#include <QString>

#include <functional>
#include <utility>

namespace tz {

// Was das Hauptfenster über die gezeigte Seite weiß.
struct Seitenlage {
    QString bereich;           // leer: Seite ohne Sperre oder kein Netzbetrieb
    bool nurAnsicht = false;   // Fenster zeigt nur an (Hauptfenster::nurAnsicht)
    bool arbeitsplatz = false; // Betriebsart im Netz: Die Antwort auf eine Anforderung kommt später
    bool bearbeitbar = false;  // am Arbeitsplatz mit Sperre bearbeitbar
    bool abgeloest = false;    // ein anderer Rechner ist jetzt Hauptrechner
};

struct Seitenhinweis {
    QString text;       // leer = kein Hinweis
    bool fremd = false; // hier gerade nicht bearbeitbar
};

class Seitensperre {
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
public:
    // Weg zum Netzbetrieb. Am Hauptrechner kommt die Antwort (beantwortet()) noch
    // während `anfordern`, am Arbeitsplatz später.
    struct Wege {
        std::function<bool(const QString &bereich)> haelt;
        std::function<void(const QString &bereich)> anfordern;
        std::function<void(const QString &bereich)> freigeben;
        std::function<void()> hinweisGeaendert;
    };
    explicit Seitensperre(Wege wege) : m_wege(std::move(wege)) {}

    // Von der Seite angeforderter oder gehaltener Bereich.
    const QString &bereich() const { return m_bereich; }
    // true = Eingabe schlucken. `anfordern`: Die Eingabe darf die Sperre holen (Drücken, nicht Loslassen).
    bool eingabe(const Seitenlage &seite, bool anfordern);
    // false: Die Antwort gilt nicht dem Bereich dieser Seite.
    bool beantwortet(const QString &bereich, bool erteilt);
    void gibAb();
    // Seite gewechselt: gibt ab, was nicht zur jetzt gezeigten Seite gehört.
    void verlasse(const QString &jetzigerBereich);

    // `name`: Anzeigename des Bereichs; `bei`: Rechner, der ihn hält, sonst leer.
    Seitenhinweis hinweis(const Seitenlage &seite, const QString &name, const QString &bei) const;
    static QString ablehnung(const QString &name, const QString &bei);

private:
    Wege m_wege;
    QString m_bereich;
    bool m_angefragt = false;
};

} // namespace tz
