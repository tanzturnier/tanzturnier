// Zeilen der Tabelle im Zeitplan, ohne Oberfläche: Texte, Hilfen, was sich eintippen lässt
// und was hervorzuheben ist. Die Farben setzt die Seite „Zeitplan“.
#pragma once

#include "zeitplantexte.h"

#include <array>

namespace tz {

namespace planspalte {
enum Spalte { Beginn, Ende, Punkt, Paare, Gruppen, Taenze, Dauer, NichtVor, Bemerkung, Spaltenzahl };
}

struct Planzelle {
    QString text, hilfe;
    bool bearbeitbar = false;
};

struct Planzeile {
    int positionId = 0; // 0 = Kopfzeile einer Fläche
    int flaecheId = 0;
    std::array<Planzelle, planspalte::Spaltenzahl> zellen;
    int ernst = Planhinweis::Vorschlag; // Farbe der Bemerkung ab Planhinweis::Weich
    bool laeuft = false;
    bool gedaempft = false;          // Vergangenes und freie Blöcke, ohne die Bemerkung
    bool bemerkungGedaempft = false; // entfallene Runde
};

class Zeitplantabelle {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    Zeitplantabelle(const Zeitplantexte &texte, const QList<Planhinweis> &hinweise) : m_t(texte), m_hinweise(hinweise) {}
    QList<Planzeile> zeilen() const; // leer ohne Tag

private:
    Planzeile kopfzeile(int flaecheId, const Zeitplantag *plan) const;
    Planzeile zeile(const Zeitplanposition &p, int flaecheId) const;
    void setzeRundenangaben(Planzeile &z, const Zeitplanposition &p, const Planzeit &t, bool fest) const;
    QString geplant(const Zeitplanposition &p, const Planzeit &t) const;
    QString laufText(const Zeitplanposition &p) const;
    QStringList bemerkungen(const Zeitplanposition &p, const Planzeit &t, int flaecheId, int ernst) const;
    QStringList vonHand(const Zeitplanposition &p, const Planzeit &t) const;
    int ernst(int positionId) const;

    const Zeitplantexte m_t;
    const QList<Planhinweis> m_hinweise;
};

// Was in die Zellen „Gruppen“ und „Min.“ getippt wurde.
struct Zelleneingabe {
    int zahl = -1; // -1 = geleert, wieder berechnen
    QString fehler; // leer = gültig
};
class Zellenpruefung {
    Q_DECLARE_TR_FUNCTIONS(tz::ZeitplanSeite)
public:
    static Zelleneingabe lies(const QString &text, bool gruppen, bool freierBlock);
};

// "9", "9:30", "0930", "9.30" → "09:30"; leer bleibt leer, sonst nullopt.
std::optional<QString> leseUhrzeit(const QString &eingabe);

} // namespace tz
