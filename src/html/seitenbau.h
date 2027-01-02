// Gemeinsame Bausteine der HTML-Seiten (siehe htmlexport.h): Texte in beiden
// Sprachen, Formatierung, Lage eines Turniers und die Teile, die auf mehreren
// Seiten stehen. Die einzelnen Seiten leiten davon ab. Nur für src/html.
#pragma once

#include "html/htmlexport.h"

#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/errechnetekombination.h"
#include "kern/freigabe.h"
#include "kern/gesamtergebnis.h"
#include "kern/programm.h"
#include "kern/stichrunde.h"

#include <QString>
#include <QStringList>

#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace tz::htmlseiten {

inline const QString kStil = QStringLiteral("ergebnisse.css");
inline const QString kZeitplan = QStringLiteral("zeitplan.html");
inline const QString kPaare = QStringLiteral("paare.html"); // alle Paare A–Z
inline const QString kVereine = QStringLiteral("vereine.html"); // dieselben nach Vereinen
inline const QString kEigenerStil = QStringLiteral("eigenes.css"); // CSS der Vorlage des Nutzers

inline QString q(const std::string &s) { return QString::fromStdString(s); }
inline QString h(const QString &s) { return s.toHtmlEscaped(); } // < > & " – Attribute stehen immer in "…"
inline QString h(const std::string &s) { return h(q(s)); }

// Was der Export im Lauf festlegt und alle Seiten brauchen.
struct Exportstand {
    QString logo; // Dateiname im Zielordner oder leer
    QString vorlageKopf, vorlageFuss; // Schnipsel des Nutzers (roh)
    bool eigenesCss = false;          // eigenes.css wird geschrieben und eingebunden
    bool standardStil = true;         // ergebnisse.css einbinden
    QString stand;
    std::string jetzt; // Zeitpunkt des Exports, ISO 8601
    std::set<QString> behalten; // eigene Dateien früherer Exporte, die stehen bleiben
    std::set<int> mitSeite;     // Turnier-IDs mit Übersichtsseite im Zielordner
};

// Lage eines Turniers für die Seiten.
struct Lage : Freigabestand {
    std::string beginn;          // erste Runde ausgelost, aber noch nicht dran: erwarteter Beginn "HH:MM"
    bool seite = false;          // bekommt eine eigene Seite
    bool sichtbar = true;        // steht auf der Übersicht
    int phase = 0;               // 0 vor Start, 1 nach Start, 2 nach Ende (HtmlPhasen)
    bool wirdGeprueft = false;   // R4-MP-1: die Runde `laufend` passt nach einer Korrektur nicht mehr zum Feld der nächsten
};

class Seitenbau
{
public:
    Seitenbau(const Veranstaltung &v, const HtmlExportOptionen &o, const Exportstand &x)
        : v_(v), o_(o), en_(o.sprache == HtmlSprache::Englisch), html_(o.html || !o.text), x_(x)
    {
    }

protected:
    const Veranstaltung &v_;
    const HtmlExportOptionen &o_;
    bool en_;
    bool html_; // Webseiten schreiben (sonst nur Text)
    const Exportstand &x_;

    bool imUmfang(const Turnier &t) const;

    // Feste Texte; auf den Seiten eines Turniers mit der Starterbezeichnung
    // seiner Wettbewerbsart (Schritt 8, kern/engine.h). Standard „Paar/Paare“
    // (Einzel) und die Übersicht über alle Turniere bleiben unverändert.
    QString T(const char *de, const char *en) const;
    mutable Starterbezeichnung bezeichnung_; // Turnier, dessen Seiten gerade entstehen
    // Setzt die Starterbezeichnung für die Dauer der Seiten eines Turniers.
    struct Bezeichnungsrahmen {
        const Seitenbau &e;
        Starterbezeichnung vorher;
        Bezeichnungsrahmen(const Seitenbau &ex, const Turnier &t)
            : e(ex), vorher(ex.bezeichnung_)
        {
            e.bezeichnung_ = starterbezeichnung(t, regelnDesTurniers(e.v_, t));
        }
        ~Bezeichnungsrahmen() { e.bezeichnung_ = vorher; }
        Bezeichnungsrahmen(const Bezeichnungsrahmen &) = delete;
        Bezeichnungsrahmen &operator=(const Bezeichnungsrahmen &) = delete;
    };

    // Gehört die Stichrunde zum Finale `ri`? Solche aus der Qualifikation stehen beim letzten.
    static bool zurRunde(const Turnier &t, const Stichrunde &st, int ri);
    // Ergebnissatz einer Stichrunde (leer ohne Ergebnis). Deutsch genau
    // stichrundenText; Englisch derselbe Wortlaut wie der Druck
    // (druck/uebersetzung.cpp, stichrundenSatz), Plätze ohne Ordnungspunkt.
    QString stichrundenVermerk(const Turnier &t, const Stichrunde &st) const;
    // Alle Stichrunden zum Finale `ri` als Hinweise unter der Tabelle.
    QString stichrundenHinweise(const Turnier &t, int ri) const;

    // --- Formatierung ---------------------------------------------------------
    QString datum(const std::string &iso) const;
    // OP-6: Punkte der absoluten Wertung mit drei Stellen wie im Druck, sonst Platzziffern.
    QString endrundenzahl(const Runde &r, double x) const;
    QString zahl(double x) const;
    // Fachbegriff aus den Daten (Tanz, Turnierart); englisch wie in Druck und Feed, unbekannt wie erfasst.
    QString begriff(const std::string &deutsch) const;
    QString tanzKuerzel(const std::string &tanz) const;
    QString turnierName(const Turnier &t) const;
    // Rundenname des Kerns („Vorrunde“, „Halbfinale“, „Kleines Finale“).
    QString rundenName(const Turnier &t, int index) const;
    // „in der Vorrunde“, „im Halbfinale“, „im Großen Finale“.
    QString inRunde(const Turnier &t, int index) const;
    QString paarName(const Turnier &t, int nr) const;
    // Legende zum Equality-Kennzeichen; leer ohne Equality-Paar (Einzel bytegleich).
    QString equalityHinweis(const Turnier &t) const;
    QString vereinVon(const Turnier &t, int nr) const;
    QString startgruppeLang(const QString &gruppe) const;
    QString paarKopf() const { return o_.vereine ? T("Paar / Verein", "Couple / Club") : T("Paar", "Couple"); }
    // Paar, darunter Verein und Vermerk: schmaler als eigene Spalten (Handy).
    // `ziel`: der Name führt dorthin (z. B. zu allen Wertungen des Paares).
    QString paarZelle(const Turnier &t, int nr, const QString &vermerk = QString(), const QString &ziel = QString()) const;
    static QString vermerkVon(const std::map<int, QStringList> &vm, int nr);
    // Zwischenüberschrift in einer Tabelle, über alle Spalten.
    static QString gruppenzeile(const QString &text, int spalten);
    // „7.–9.“, englisch ohne Ordnungspunkte „7–9“ wie im Druck.
    QString platz(const Platzbereich &p) const;
    QString platzOderStrich(const Platzbereich &p) const { return p.ohnePlatz() ? QStringLiteral("–") : platz(p); }
    // Disqualifiziert mit Platz (WDSF: Letzter der Runde): „6. D“ wie in den anderen Ausgaben.
    QString platzZelle(const Ergebniszeile &z) const;
    // Eigener Kurzname oder nur Nachnamen: für Tabellen mit vielen Spalten (Handy).
    QString kurzName(const Turnier &t, int nr) const;
    // Startnummer mit Nachnamen in einer stehenbleibenden Spalte.
    QString nummerMitName(const Turnier &t, int nr) const;
    QString hinweis(const QString &textHtml) const { return QStringLiteral("<p class=\"hinweis\">") + textHtml + QStringLiteral("</p>\n"); }
    // Aufklappbare Erklärung der Fachbegriffe (ohne Skript).
    QString erklaerung(const QStringList &absaetze) const;
    QString erklaerungKreuze() const;
    QString erklaerungEndrunde() const;
    // Battle (TAF E.1.6, E.1.7.4): Setzliste nach Buchstaben, danach Stimmen statt Kreuzen und Plätzen.
    bool istBattle(const Turnier &t) const; // am Ablauf: Crews und zwei Starter tanzen ohne K.-o.-Runden
    QString erklaerungSetzliste() const;
    QString erklaerungBattle() const;
    QString erklaerungKlassen(const Turnier &t) const;
    QString tanzLegende(const std::vector<std::string> &taenze) const;
    // Spaltenköpfe: je Tanz das Kürzel, je Wertungsrichter die Kennung (`namen` wie aus wrKennungen).
    QString tanzspalten(const std::vector<std::string> &taenze, const QString &klasse) const;
    static QString wertungsrichterspalten(const QStringList &kennung, const QStringList &namen);
    // „Wertungsrichter: A: …; B: …“, ohne Namen nur die Kennung.
    QString wertungsrichterzeile(const QStringList &kennung, const QStringList &namen, const QString &trenner) const;
    // Datum und Uhrzeit unter der Überschrift der Unterseiten.
    QString unterzeile(const Turnier &t) const;
    QString wann(const Turnier &t) const;
    QStringList wrKennungen(const Turnier &t, const Runde &r, int anzahl, QStringList *namen = nullptr) const;

    // --- Dateinamen -----------------------------------------------------------
    static QString startlisteDatei(const Turnier &t) { return QStringLiteral("turnier-%1-startliste.html").arg(t.id); }
    static QString rundeDatei(const Turnier &t, int i) { return QStringLiteral("turnier-%1-runde-%2.html").arg(t.id).arg(i + 1); }
    static QString wertungenDatei(const Turnier &t) { return QStringLiteral("turnier-%1-wertungen.html").arg(t.id); }
    // Kleines und Großes Finale: die zuletzt getanzte behält den kurzen Namen.
    static QString endrundeDatei(const Turnier &t, int ri);

    // --- Lage des Turniers ----------------------------------------------------
    Lage lage(const Turnier &t) const;
    // Erste Runde ausgelost, aber laut Zeitplan (sonst laut Ausschreibung) noch
    // nicht dran: der erwartete Beginn "HH:MM", sonst leer.
    std::string beginnErwartet(const Turnier &t) const;
    // Die Punkte des Turniers im veröffentlichten Zeitplan seines Tages, mit erwarteter Zeit.
    std::vector<Programmpunkt> programmpunkte(const Turnier &t) const;
    QString geprueftHinweis(const Lage &l) const;
    // Startnummern der offenen Runde (beide Finals zusammen).
    static std::vector<int> nochImTurnier(const Turnier &t, const Lage &l) { return tz::nochImTurnier(t, l.laufend); }
    // „Endrunde“, „Kleines Finale und Großes Finale“.
    QString laufendeRunde(const Turnier &t, const Lage &l) const;
    QString endrundenTitel(const Turnier &t, int ri) const { return T("Wertungstabelle %1", "Marks: %1").arg(rundenName(t, ri)); }
    static bool zeigt(const Lage &l, const std::array<bool, 3> &phasen) { return phasen[static_cast<std::size_t>(l.phase)]; }
    // Manche Regelwerke lassen die Einzelwertungen nicht veröffentlichen (TAF F.2.7); dann nur auf ausdrücklichen Wunsch.
    bool einzelwertungen(const Turnier &t) const;
    bool endrundentabelleZeigen(const Turnier &t, const Lage &l, const Runde &r) const;
    QString zustandsText(const Turnier &t, const Lage &l) const;
    static QString zustandsKlasse(const Lage &l);

    // Die eine Rangliste, aus der alle Seiten ihre Plätze nehmen: Endergebnis
    // oder Zwischenstand. So stimmen Rundenseiten und Ergebnis immer überein.
    Gesamtergebnis rangliste(const Turnier &t, const Lage &l) const;
    static bool ranglisteVorhanden(const Turnier &t, const Lage &l) { return !t.runden.empty() && (l.ergebnisFertig || l.laufend >= 1); }
    // Vermerke je Startnummer, neutral (ohne Begründung, Verletzung als Aufgabe).
    // Was in der offenen Runde geschieht, erst mit ihrer Entscheidung: der Saal
    // erfährt es zuerst. „Aufstieg durch Beschluss“ nennt die Treppchenplätze
    // und steht deshalb nur neben dem freigegebenen Endergebnis.
    std::map<int, QStringList> vermerke(const Turnier &t, const Lage &l) const;
    QString ausfallvermerk(const Turnier &t, const Ausfall &a) const;
    // TSO 2027 F I 7.2.4: nur erfasste und weiterhin zulässige Beschlüsse
    // (wie in der ESV-Datei; erfasst wird erst nach dem Endrundenergebnis).
    std::vector<int> aufsteigerDurchBeschluss(const Turnier &t) const;

    // --- Bausteine ------------------------------------------------------------
    QString seite(const QString &titel, const QString &brot, const QString &inhalt, const QString &datei, bool laeuft = false) const;
    QString tabelle(const QString &beschriftung, const QString &kopf, const QString &rumpf,
                    const QString &klasse = QString()) const;
    static QString th(const QString &text, const QString &klasse = QString());
    static QString td(const QString &textHtml, const QString &klasse = QString());
    QString brot(const Turnier *t, const QString &aktuell) const;
    QString unterseitenNav(const Turnier &t, const Lage &l, const QString &aktuell) const;
    bool wertungenZeigen(const Turnier &t, const Lage &l) const;
    // Verweis auf ein Paar: Rangliste, sonst Startliste, sonst die Turnierseite.
    bool imTeilergebnis(const Turnier &fuehrend, int nr) const;
    QString paarVerweis(const Turnier &t, const Lage &l, int nr) const;
    QString naechsteRundeText(const Turnier &t) const;
    QString naechsteRunde(const Turnier &t) const;
    QString regelwerkZeile(const Turnier &t) const;
    QString offizielle(const Turnier &t) const;
    QString kopfangaben(const Turnier &t, const Lage &l) const;
    // Errechnete Kombination (TSO F I 6.8.3.2): eigene Seite.
    static QString kombinationDatei(const ErrechneteKombination &k) { return QStringLiteral("kombination-%1.html").arg(k.id); }
    QString kopfTitel() const { return o_.titel.isEmpty() ? q(v_.titel) : o_.titel; }
    QString kopfUntertitel() const;
    QString veranstaltungsDatum() const;
    QString setzePlatzhalter(const QString &roh, const QString &seitentitel) const;
};

} // namespace tz::htmlseiten
