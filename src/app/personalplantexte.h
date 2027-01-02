// Was die Seite „Personalplanung“ zeigt, ohne Oberfläche: Urteile als Text, Liste der Turniere mit dem Stand ihrer
// Besetzung, Einsätze je Person, Lücken, Vorschau zum Ersatz für einen ganzen Tag. Geprüft wird in kern/personalplan.h.
#pragma once

#include "kern/personalplan.h"

#include <QCoreApplication>
#include <QStringList>

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace tz {

// „✓“, „?“ und „✕“
QString eignungszeichen(Eignungsstufe s);
// Was gegen die Person spricht, das Schwerste zuerst; ohne Einwand „passt“.
QString eignungstext(const Eignung &e);
// Alle Befunde, je Zeile einer (Tooltip).
QString eignungsliste(const Eignung &e);

// Tage der Veranstaltung und ihrer Turniere (ISO), aufsteigend.
std::vector<std::string> veranstaltungstage(const Veranstaltung &v);
QString verfuegbarkeitstext(const Verfuegbarkeit &x); // „Sa. 13.03. 09:00–18:00“
QString angabenText(const std::vector<Verfuegbarkeit> &l);
// Angaben, die in allen Listen gleich stehen.
std::vector<Verfuegbarkeit> gemeinsameAngaben(const std::vector<std::vector<Verfuegbarkeit>> &listen);

// Alle Aufgaben in der Folge der Anzeige
inline constexpr Planrolle kPlanrollen[] = {Planrolle::Wertungsrichter, Planrolle::Turnierleiter, Planrolle::Beisitzer,
                                            Planrolle::Chairperson, Planrolle::Protokoll, Planrolle::Musik};
// Person der Planung: Wertungsrichter und Funktionäre haben getrennte Nummern.
using Planperson = std::pair<bool, int>; // (Wertungsrichter?, ID)

// Trifft die Suche den Namen, den Verein oder die Lizenzen? Leer = ja.
bool passtZurSuche(const QString &suche, const QString &name, const QString &verein, const QString &lizenz);

// Wie viele Personen fehlen in dieser Aufgabe; 0 oder weniger = niemand.
int fehlendePersonen(const Veranstaltung &v, const Turnier &t, Planrolle r);

// Turniere je Person; eines zählt einmal, auch bei zwei Aufgaben darin. `plan` nullptr = ohne Zeiten.
std::map<Planperson, QStringList> einsaetzeJePerson(const Veranstaltung &v, const Personalplan *plan);

class Personalplantexte {
    Q_DECLARE_TR_FUNCTIONS(tz::PersonalplanSeite)
public:
    struct Turnierzeile {
        int turnierId = 0;
        QString beginn, ende, flaeche, titel, richter, leitung, stand;
        Eignungsstufe stufe = Eignungsstufe::Passt;
        bool gedaempft = false; // nur offen, niemand passt nicht
    };
    struct Turnierliste {
        std::vector<Turnierzeile> zeilen; // nach Beginn, ohne Uhrzeit zuletzt
        QString stand;                    // „2 von 7 Turnieren noch offen“, unabhängig vom Filter
    };
    // `tag` leer = alle Tage
    static Turnierliste turnierliste(const Veranstaltung &v, const Personalplan &plan, const std::string &tag, bool nurOffene);

    // Vorschau zum Ersatz für einen ganzen Tag
    struct Ersatzvorschau {
        std::set<int> vorgesehen; // Turniere, in denen ersetzt wird
        QStringList ersetzt, bleibt;
        QString text(const QString &wer) const;
    };
    static Ersatzvorschau ersatzvorschau(const Veranstaltung &v, const std::vector<Ersatzzeile> &zeilen, const QString &ersatz);

    // Turniere, in denen eine der Personen eingeteilt ist, obwohl sie zeitlich nicht kann.
    struct Ersatzbedarf {
        int zahl = 0;
        QString meldung; // leer, wenn niemand ersetzt werden muss
    };
    static Ersatzbedarf ersatzbedarf(const Veranstaltung &v, const Personalplan &plan, const std::set<Planperson> &wer);

private:
    static Turnierzeile turnierzeile(const Veranstaltung &v, int index, const Personalplan::Besetzung &b);
    static QString besetzungstext(const Personalplan::Besetzung &b);
};

} // namespace tz
