// Die großen Seiten des HTML-Exports, je Seite eine Klasse (siehe
// htmlexport.h). Jede übernimmt den Seitenbau des Exports samt
// Starterbezeichnung und lebt nur, bis ihr HTML fertig ist. Nur für src/html.
#pragma once

#include "html/seitenbau.h"
#include "kern/kombiniert.h"

namespace tz::htmlseiten {

// Übersicht eines Turniers: Angaben, Rangliste, Plätze der Endrunde.
class Turnierseite : private Seitenbau
{
public:
    Turnierseite(const Seitenbau &bau, const Turnier &t, const Lage &l);
    QString html() const;

private:
    const Turnier &t_;
    const Lage &l_;
    // Als abgeschlossen markiert, aber die letzte Runde ist nicht auswertbar
    // (z. B. Import): nichts „läuft“, die Paare dieser Runde stehen ohne Platz.
    bool beendet_;
    bool zwischenstand_, ergebnisZeigen_;
    bool mitWertungen_;     // Verweise auf „Wertungen je Paar“
    QString gemeinsamMit_;  // führendes Turnier einer Kombination: Namen der mitgeführten

    QString teiltabelle(const Turnier &fuehrend, const Teilergebnis &te) const;
    QString teiltabellen(const Turnier &fuehrend, int nurTurnier) const;
    QString mitgefuehrt(const Turnier &fuehrend) const;
    QString gemeinsamHinweis() const;
    QString ranglistenteil() const;
    QString ranglistentabelle() const;
    QString ranglistentitel() const;
    QString ranglistenhinweise() const;
    QString gruppentitel(const Ergebniszeile &z, bool noch) const;
    QString rangzeile(const Ergebniszeile &z, const QString &platz, bool noch, const QString &vermerk) const;
    bool kreuzeFehlen(int ri) const;
    QString endrunden() const;
    QString endrundentabelle(int ri, const Endrundenauswertung &e) const;
    QString endrundenzeile(const Runde &r, const Endrundenauswertung &e, const Ergebniszeile &z, std::size_t i) const;
    QString endrundenhinweise(int ri, const Endrundenauswertung &e, const Gesamtergebnis &g) const;
    QString erklaerungen() const;
};

// Vorrunde bis Halbfinale: wer weiter ist, mit Kreuzen (Punkten, Stimmen).
class Kreuzrundenseite : private Seitenbau
{
public:
    Kreuzrundenseite(const Seitenbau &bau, const Turnier &t, const Lage &l, int ri);
    QString html();

private:
    const Turnier &t_;
    const Lage &l_;
    const int ri_;
    const Runde &r_;
    bool widerspruch_ = false; // OP-1: das gespeicherte Feld passt nicht mehr zu den Wertungen
    bool weiterBekannt_ = false;
    std::vector<int> naechste_; // Feld der Gewählten
    std::vector<int> zweite_;   // Runden, in denen die Übrigen noch tanzen
    bool hoffnung_ = false;
    bool ajs_ = false, punkte_ = false; // AJS 24 zählt Kreuze, AJS 3.0 Punkte
    bool battle_ = false;               // K.-o.: Stimmen je Paarung (TAF E.1.7.4)
    std::vector<int> summen_;           // entscheidet; beim Diamond Cup mit der Runde davor
    std::vector<bool> hinten_;          // AJS: Rückzug/DQ, ohne Punkte
    bool liegenVor_ = false, offen_ = false;
    bool kreuze_ = false; // Kreuze oder Punkte werden gezeigt
    bool jeTanz_ = false; // Spalten je Tanz aus den Einzelkreuzen
    bool platzspalte_ = false;
    std::map<int, Platzbereich> plaetze_;
    std::vector<std::vector<std::vector<int>>> einzeln_; // Kreuze je Tanz, Paar und Wertungsrichter

    void bereiteVor();
    void uebernimmPunkte();
    bool kommtWeiter(int nr) const;
    // Gruppe in der Tabelle: 0 weiter, dann je Runde der Übrigen eine, zuletzt die Ausgeschiedenen.
    int gruppeVon(int nr) const;
    int gruppeAus() const { return static_cast<int>(zweite_.size()) + 1; }
    int summeVon(std::size_t i) const { return i < summen_.size() ? summen_[i] : 0; }
    QString rundeImSatz(int folge) const;
    QString zielname() const;
    QString kreuzwort() const { return battle_ ? T("Stimmen", "Votes") : T("Kreuze", "Marks"); }
    QString angaben() const;
    QString weiterText() const;
    std::vector<std::size_t> ordnung() const;
    QString paartabelle() const;
    QString tabellentitel() const;
    QString tabellenkopf() const;
    QString gruppentext(int gruppe) const;
    QString paarzeile(std::size_t i, const std::map<int, QStringList> &vm) const;
    QString kreuzzelle(std::size_t i) const;
    QString ausgangzelle(int nr, int gruppe) const;
    QString kreuzabschnitt() const;
    QString kreuzhinweise() const;
    QString einzelkreuze() const;
    QString einzeltabelle(const std::vector<std::vector<int>> &kreuze, const std::vector<std::size_t> &nachNr, const QStringList &kennung) const;
};

// Alle Wertungen eines Paares über alle Runden auf einen Blick, je Paar eine
// kleine Tabelle in der Reihenfolge der Rangliste. Gezeigt wird je Runde nur,
// was auch ihre eigene Seite zeigt.
class Wertungenseite : private Seitenbau
{
public:
    Wertungenseite(const Seitenbau &bau, const Turnier &t, const Lage &l);
    QString html();

private:
    struct Sicht {
        int ri;
        bool endrunde;
        QStringList kennung;
        std::vector<std::vector<std::vector<int>>> w;
        std::vector<int> summen;
        std::vector<int> rang; // wonach entschieden wurde: summen, beim Diamond Cup mit der Runde davor
        Endrundenauswertung e;
    };
    const Turnier &t_;
    const Lage &l_;
    bool battle_;
    std::vector<Sicht> sichten_; // letzte Runde zuerst
    std::vector<std::string> taenze_;

    const Runde &runde(const Sicht &x) const { return t_.runden[static_cast<std::size_t>(x.ri)]; }
    void sammleSichten();
    bool fuelle(Sicht &x) const; // false: diese Runde zeigt ihre Wertungen nicht
    QString kurz(int ri) const;
    int noetig(const Sicht &x) const;
    QString legende() const;
    QString wertungsrichter() const;
    QString stelle(const Ergebniszeile &z, bool noch) const;
    QString karte(const Ergebniszeile &z, bool noch, const QString &vermerk) const;
    QString kartenkopf() const;
    QString rundenzeile(const Sicht &x, std::size_t i) const;
    QString tanzzelle(const Sicht &x, std::size_t d, std::size_t i) const;
    QString summenzelle(const Sicht &x, std::size_t i) const;
    QString ausgeschieden(const Sicht &x, std::size_t i) const;
};

// Wertungstabelle einer Endrunde mit dem Rechenweg des Skatingsystems.
class Endrundenseite : private Seitenbau
{
public:
    Endrundenseite(const Seitenbau &bau, const Turnier &t, const Lage &l, int ri);
    QString html() const;

private:
    const Turnier &t_;
    const Lage &l_;
    const int ri_;
    const Runde &r_;
    Endrundenauswertung e_;
    int wr_ = 0; // Zahl der Wertungsrichter
    QStringList kennung_, namen_;
    std::vector<std::size_t> nachPlatz_; // Anzeigefolge der Gesamttabelle
    std::vector<Platzbereich> bereiche_; // Platz in der Endrunde je Paar

    std::vector<int> nachNummer() const;
    QString tanztabelle(std::size_t tanz, const std::vector<int> &paare) const;
    QString gesamttabelle() const;
    QString regeltext(const Endplatz &p, const Ergebniszeile *imGesamt) const;
    QString gleicheSummen() const;
    QString gleicheSumme(double summe, const std::vector<std::size_t> &gleich) const;
    QString erklaerungen() const;
};

// Alle Paare mit ihren Turnieren und dem Stand: der kürzeste Weg vom Handy zum
// eigenen Ergebnis. Nach Nachname (jedes Paar unter beiden Namen) oder nach
// Vereinen. Wie die Übersicht bei jedem Export neu.
class Paareseite : private Seitenbau
{
public:
    Paareseite(const Seitenbau &bau, const std::map<int, Lage> &lagen, bool nachVereinen);
    QString html(); // leer: keine Seite

private:
    struct Eintrag {
        const Starter *s = nullptr;
        QStringList turniere; // fertige Verweise mit Stand
    };
    struct Zeile {
        QString gruppe, schluessel, name; // gruppe: Schlüssel des Vereins oder leer
        const Eintrag *e;
    };
    // Was ein Turnier zu seinen Paaren sagt.
    struct Turnierstaende {
        std::map<int, QString> stand;
        QString sonst;
        std::map<int, const Turnier *> herkunft; // Kombination: eigenes Turnier je Startnummer
        std::set<int> imTeil;                    // steht in einem Teilergebnis
    };
    const std::map<int, Lage> &lagen_;
    const bool nachVereinen_;
    std::map<int, Eintrag> nachId_;

    void sammle(const Turnier &t, const Lage &l);
    Turnierstaende staende(const Turnier &t, const Lage &l) const;
    void ausRangliste(Turnierstaende &x, const Turnier &t, const Lage &l, const QString &naechste) const;
    void ausTeilergebnissen(Turnierstaende &x, const Turnier &t) const;
    std::map<int, const Turnier *> herkunftJePaar(const Turnier &t) const;
    QString verweis(const Turnierstaende &x, const Turnier &t, const Lage &l, int nr) const;
    std::vector<Zeile> zeilen() const;
    QString rumpf(const std::vector<Zeile> &liste, QStringList &buchstaben) const;
    QString buchstabenleiste(const QStringList &buchstaben) const;
};

} // namespace tz::htmlseiten
