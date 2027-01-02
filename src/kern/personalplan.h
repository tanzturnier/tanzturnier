// Personalplanung (docs/personalplanung.md): Wer kann welches Turnier werten
// oder leiten? Geprüft werden Lizenz, Verfügbarkeit, gleichzeitige Einsätze und
// die Regeln zum Wertungsgericht, die sich aus den Daten ablesen lassen.
//
// Eingeteilt wird direkt im Turnier (`wertungsrichterIds`, `rollen`); ein eigener
// Plan daneben könnte davon abweichen. Zeiten kommen aus dem Zeitplan, am
// Turniertag aus der Prognose.
#pragma once

#include "kern/modell.h"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace tz {

// --- Lizenzen ----------------------------------------------------------------

enum class Planrolle { Wertungsrichter, Turnierleiter, Beisitzer, Chairperson, Protokoll, Musik };

// Aufsteigend schwer. `Klaeren` = aus den Daten nicht zu entscheiden oder erlaubt, aber beachtenswert.
enum class Eignungsstufe { Passt, Klaeren, Nein };
struct Eignungsbefund {
    enum class Art { Lizenz, Zeit, Regel } art = Art::Lizenz;
    Eignungsstufe stufe = Eignungsstufe::Passt;
    std::string text;
    // Woran es liegt, wenn eine gemeinsame Prüfung den Befund einordnen muss
    // (kern/veranstaltungspruefung.h).
    enum class Grund { Keiner, Gleichzeitig, Landesverband, Verein, TanztSelbst, ZweiteAufgabe } grund = Grund::Keiner;
    int andererTurnierId = 0; // nur Gleichzeitig
};

// Was die TSO (K 1, Fassung 2027) für das Turnier verlangt.
struct Lizenzbedarf {
    enum class Bereich { Paartanz, Formation, Jmc, Wdsf, Taf } bereich = Bereich::Paartanz;
    // Paartanz: 1 = C, 2 = A, 3 = S, 0 = Startklasse unbekannt.
    // Formation und JMC: 1 = I, 2 = II genügt.
    int stufe = 0;
    bool standard = false, latein = false; // A und S gelten je Turnierart
    // DM, DC und RLT: nur S-Lizenz mit Nominierung (S/I; ESV: „WR-S-DM-…“, „WR-S-RL-…“).
    bool nominierung = false;
    bool meisterschaft = false; // DM, DC: „WR-S-DM-…“
    std::string text;           // „WR-A Standard oder höher“
};
Lizenzbedarf lizenzbedarf(const Veranstaltung &v, const Turnier &t);

// Titel des Turniers, ohne Titel aus Art, Startgruppe, Klasse und Turnierart.
std::string titelOderArt(const Turnier &t);

// Vorgesehene Zahl der Wertungsrichter nach dem Regelwerk; 0 = nicht hinterlegt.
int besetzungssoll(const Veranstaltung &v, const Turnier &t);

// Lizenz der ESV für Turnierleiter und Beisitzer: „TL“, bei JMC „TL-JMC“.
std::string leitungslizenz(const Turnier &t);

// Beurteilt die Lizenzen laut ESV (Schreibweise dort: „WR-A-Std“). Ohne Rücksicht auf Jahr und Herkunft.
Eignungsbefund beurteileWrLizenz(const Lizenzbedarf &b, const std::vector<std::string> &lizenzen);

// --- Einsatzzeiten -------------------------------------------------------------

struct Einsatzzeit {
    struct Block {
        std::string tag;      // Tag des Zeitplans; nach Mitternacht der Vortag
        std::string von, bis; // ISO 8601 mit Sekunden
        int flaecheId = 0;
    };
    int turnierId = 0;
    std::vector<Block> runden;         // nur Runden, für die Wertungsrichter
    std::vector<Block> mitEhrung;      // dazu die Siegerehrung, für die Turnierleitung
    // Nicht eingeplant: Beginn laut Turnier, Dauer aus den voraussichtlichen Runden.
    bool geschaetzt = false;
    bool ohneZeit = true; // weder Zeitplan noch Turnier nennen eine Uhrzeit
    const std::vector<Block> &bloecke(Planrolle r) const { return r == Planrolle::Wertungsrichter ? runden : mitEhrung; }
};
// Je Turnier ein Eintrag; ohne Zeitplan und Uhrzeit bleiben die Blöcke leer. Mit
// `jetzt` (ISO 8601, Ortszeit) gelten für diesen Tag die voraussichtlichen
// Zeiten, und beendete Blöcke zählen nicht mehr.
std::vector<Einsatzzeit> einsatzzeiten(const Veranstaltung &v, const std::string &jetzt = {});

// --- Verfügbarkeit ---------------------------------------------------------------

const Verfuegbarkeit *verfuegbarkeitAm(const std::vector<Verfuegbarkeit> &l, const std::string &tag);
// Ersetzt den Eintrag des Tages; `x.tag` muss gesetzt sein.
void setzeVerfuegbarkeit(std::vector<Verfuegbarkeit> &l, const Verfuegbarkeit &x);
void entferneVerfuegbarkeit(std::vector<Verfuegbarkeit> &l, const std::string &tag);

// --- Eignung -----------------------------------------------------------------------

struct Eignung {
    int personId = 0; // Wertungsrichter::id bzw. Funktionaer::id, je nach Rolle
    std::vector<Eignungsbefund> befunde;
    bool anwesend = false; // laut Wertungsrichter-Check-in da
    int einsaetze = 0;     // Turniere der Person am selben Tag, ohne dieses
    Eignungsstufe stufe() const;
    Eignungsstufe stufe(Eignungsbefund::Art art) const; // schwerster Befund der Art
};

// Fehlende Lizenzdaten kommen von außen: örtlicher Bestand der ESV und der WDSF.
struct Lizenzquellen {
    std::function<EsvLizenzstand(const std::string &dtvId, int jahr)> esv;
    std::function<Eignungsbefund(const Turnier &t, Planrolle r, int personId)> wdsf;
};

// Vorbereitete Prüfung: rechnet Zeitplan und Belegungen einmal. Gilt, solange
// sich die Veranstaltung nicht ändert.
class Personalplan {
public:
    explicit Personalplan(const Veranstaltung &v, Lizenzquellen quellen = {}, const std::string &jetzt = {});

    const Einsatzzeit *zeit(int turnierId) const;
    // `statt`: Person derselben Rolle, die dafür ausscheidet; sie zählt im Wertungsgericht nicht mit.
    Eignung pruefe(const Turnier &t, Planrolle r, int personId, int statt = 0) const;
    // Alle, die in der Rolle noch nicht eingeteilt sind; die Geeigneten zuerst, darunter
    // zuerst Anwesende, dann die mit den wenigsten Einsätzen.
    std::vector<Eignung> kandidaten(const Turnier &t, Planrolle r, int statt = 0) const;

    struct Besetzung {
        int soll = 0, ist = 0; // Wertungsrichter; soll 0 = im Regelwerk nicht hinterlegt
        bool ohneLeitung = false; // Turnierleiter oder Beisitzer fehlt, bei WDSF die Chairperson
        int nein = 0, klaeren = 0; // Eingeteilte mit diesem Ergebnis
        bool vollstaendig() const { return ist > 0 && ist >= soll && !ohneLeitung; }
    };
    Besetzung besetzung(const Turnier &t) const;

private:
    struct Belegung {
        int turnierId = 0;
        Planrolle rolle = Planrolle::Wertungsrichter;
    };
    struct Eintrag;
    Eintrag eintrag(Planrolle r, int id) const;
    void pruefeLizenz(Eignung &e, const Turnier &t, Planrolle r, const Eintrag &p) const;
    void pruefeZeit(Eignung &e, const Turnier &t, Planrolle r, const Eintrag &p) const;
    void pruefeRegeln(Eignung &e, const Turnier &t, Planrolle r, const Eintrag &p, int statt) const;
    void pruefeDtvLizenz(Eignung &e, const Turnier &t, const Eintrag &p) const;
    void pruefeVerfuegbarkeit(Eignung &e, const Eintrag &p, const std::string &tag, const std::pair<std::string, std::string> &spanne) const;
    std::map<int, std::set<Planrolle>> andereEinsaetze(const Turnier &t, const Eintrag &p) const;
    void pruefeAndereEinsaetze(Eignung &e, const Turnier &t, const Eintrag &p, const Einsatzzeit *z, const std::vector<Einsatzzeit::Block> &bloecke) const;
    void pruefeZweiteAufgabe(Eignung &e, const Turnier &t, Planrolle r, const Eintrag &p) const;
    void pruefeTanztSelbst(Eignung &e, const Turnier &t, const Eintrag &p) const;
    struct Gerichtsherkunft;
    Gerichtsherkunft gerichtsherkunft(const Turnier &t, const Eintrag &p, int statt) const;
    void pruefeHerkunft(Eignung &e, const Turnier &t, const Eintrag &p, int statt) const;
    void pruefeGleichenVerein(Eignung &e, const Turnier &t, const Eintrag &p, const Gerichtsherkunft &g, bool startetVerein) const;

    const Veranstaltung &m_v;
    Lizenzquellen m_quellen;
    std::map<int, Einsatzzeit> m_zeiten;
    std::map<std::string, std::vector<Belegung>> m_belegungen; // Personenschlüssel → Einsätze
    std::map<int, int> m_fuehrend;                            // kombiniertes Turnier → führendes, sonst kein Eintrag
    std::map<std::string, std::set<std::string>> m_aktive;     // Tag → Schlüssel der Tanzenden
};

// Eingeteilte einer Rolle, und das Setzen. Wertungsrichter stehen in der Reihenfolge der
// zentralen Liste (Spalten der Wertung).
std::vector<int> eingeteilte(const Turnier &t, Planrolle r);
std::vector<int> wertungsgerichtMit(const Veranstaltung &v, const Turnier &t, int neu, int statt);
Rollen rollenMit(const Rollen &r, Planrolle rolle, int neu, int statt);

// Ein Wertungsrichter fällt für den Tag aus: in allen Turnieren mit ihm, die noch nicht begonnen haben, durch denselben
// ersetzen (R2-GV-5). Hier nur die Vorschau, eingeteilt wird je Turnier über aendereZuteilung.
struct Ersatzzeile {
    enum class Stand { Uebernehmen, Begonnen, Gesperrt, SchonImGericht };
    int turnierId = 0;
    Stand stand = Stand::Uebernehmen;
    std::string rechner;               // nur Gesperrt
    std::vector<std::string> bedenken; // nur Uebernehmen: Regelverstöße danach, Lizenz und Zeit
};
// `bearbeitetVon`: Rechner, der das Turnier gerade hält; leer = frei.
std::vector<Ersatzzeile> planeSammelersatz(const Veranstaltung &v, const std::string &tag, int altId, int neuId,
                                           const std::function<std::string(int)> &bearbeitetVon = {}, const Lizenzquellen &quellen = {},
                                           const std::string &jetzt = {});

// Turnierleitung in andere Turniere übernehmen.
inline constexpr Planrolle kLeitungsrollen[] = {Planrolle::Turnierleiter, Planrolle::Beisitzer, Planrolle::Chairperson, Planrolle::Protokoll, Planrolle::Musik};
// Kennt der Verband des Turniers die Rolle? Turnierleiter nicht bei der WDSF, Beisitzer nur beim DTV (beisitzerVorgesehen),
// Chairperson nicht beim TAF. Der Turnierleiter ist beim TAF der Supervisor.
bool rolleVorgesehen(const Turnier &t, Planrolle r);
// Name für den Vergleich von Personen ohne Nummer: Groß-/Kleinschreibung und Leerzeichen zählen nicht. Leer ohne Namen.
std::string namensschluessel(const std::string &name);
// Kopiert `rollen` eines Turniers in andere (Indizes) und ersetzt dort, wer bisher eingetragen war. Im Ziel bleiben
// unverändert: im Ausgangsturnier unbesetzte Rollen, Rollen, die der Verband des Ziels nicht kennt, und begonnene Turniere
// (TSO D 2.2: kein Wechsel von Turnierleiter und Beisitzer während des Turniers). Liefert die Zahl der geänderten Turniere.
int kopiereTurnierleitung(Veranstaltung &v, int vonTurnier, const std::vector<int> &nachTurnieren, const std::vector<Planrolle> &rollen);

} // namespace tz
