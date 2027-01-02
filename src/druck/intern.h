// Gemeinsame Hilfen der Listen (nur innerhalb von src/druck).
#pragma once

#include "druck.h"
#include "kern/gesamtergebnis.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"

#include <QDateTime>
#include <QFont>
#include <QString>

#include <map>
#include <set>
#include <string>

namespace tz::druckintern {

// Druckschrift Helvetica mit maßgleichem Ersatz. Unter Linux gibt es Helvetica
// meist nicht, und Qt fragt die fontconfig-Ersetzung dafür nicht ab: es nimmt
// eine beliebige serifenlose Schrift wie DejaVu Sans, die rund 10 % breiter
// läuft, sodass Spalten Text kürzen. Deshalb stehen die Ersatzschriften hier.
// `familie`: im Designer gewählte Schrift, leer = Helvetica.
inline QFont druckschrift(const QString &familie = {})
{
    QStringList familien{familie.isEmpty() ? QStringLiteral("Helvetica") : familie};
    if (familien.first() == QStringLiteral("Helvetica") || familien.first() == QStringLiteral("Arial"))
        familien << QStringLiteral("Arial") << QStringLiteral("Liberation Sans") << QStringLiteral("Nimbus Sans");
    QFont f;
    f.setFamilies(familien);
    f.setStyleHint(QFont::SansSerif);
    return f;
}

inline QString q(const std::string &s) { return QString::fromStdString(s); }

// --- Sprache der Ausgabe (uebersetzung.cpp) --------------------------
// Die Erzeuger schreiben deutsche Texte und schicken jeden festen Text durch
// `tx`. Welche Sprache gilt, setzt ein `Sprachrahmen` für die Dauer des
// Erzeugens (je Thread); ohne Rahmen gilt Deutsch. Bei Deutsch gibt `tx` den
// Text unverändert zurück, die deutsche Ausgabe bleibt also gleich.
DruckSprache sprache();
inline bool englisch() { return sprache() == DruckSprache::Englisch; }

class Sprachrahmen {
public:
    explicit Sprachrahmen(DruckSprache s);
    ~Sprachrahmen();
    Sprachrahmen(const Sprachrahmen &) = delete;
    Sprachrahmen &operator=(const Sprachrahmen &) = delete;

private:
    DruckSprache m_vorher;
};

// --- Bezeichnung der Starter (Regel-Engine Schritt 8, Entwurf 5.3) -----------
// Turnier- und rundenbezogene Listen setzen für die Dauer des Erzeugens die
// Starterbezeichnung der Wettbewerbsart (kern/engine.h, starterbezeichnung):
// `tx`/`txk` schicken feste Texte dann durch `mitStarterbezeichnung`
// („Paar“ → „Formation“, „couples“ → „formations“). Ohne Rahmen, bei
// ungültigem Turnier und bei „Paar/Paare“ (Standard, Einzel) bleibt jeder Text
// unverändert. Listen auf Veranstaltungsebene (mehrere Turniere) setzen keinen
// Rahmen. Daten (Namen, Vereine, Layout-Literale des Nutzers) gehen nicht
// durch die Ersetzung.
class Bezeichnungsrahmen {
public:
    Bezeichnungsrahmen(const Veranstaltung &v, int turnierIndex);
    ~Bezeichnungsrahmen();
    Bezeichnungsrahmen(const Bezeichnungsrahmen &) = delete;
    Bezeichnungsrahmen &operator=(const Bezeichnungsrahmen &) = delete;

private:
    Starterbezeichnung m_vorher;
};
// Text mit der Starterbezeichnung des Rahmens (ohne Rahmen/Standard unverändert).
QString mitBezeichnung(const QString &text);
// Gilt eine abweichende Starterbezeichnung (nicht „Paar/Paare“)?
bool abweichendeBezeichnung();

// Fester Text in der Sprache des Rahmens. Schlüssel ist der deutsche Text
// (vor `.arg()`); fehlt die Übersetzung, bleibt er deutsch und wird für
// `fehlendeDruckuebersetzungen()` gemerkt. Gleiche deutsche Wörter mit
// verschiedener Bedeutung: Schlüssel "Kontext|Text" mit `txk`.
QString tx(const char *deutsch);
QString tx(const QString &deutsch);
QString txk(const char *kontext, const char *deutsch);
// Für einen ausdrücklich gewählten Sprachwert ohne Rahmen (Zeichnen: Dokument::sprache);
// ohne Starterbezeichnung.
QString tx(DruckSprache s, const char *deutsch);
// Wie `tx(const QString &)`, aber ohne Starterbezeichnung: für Texte des
// Nutzers (Layout-Literale), die nur übersetzt werden.
QString txOhneBezeichnung(const QString &deutsch);

// Fachbegriffe aus den Daten (kern/begriffe.h): bei Englisch übersetzt, wenn
// bekannt, sonst unverändert.
QString begriffOderWert(const std::string &deutsch);
QString tanzName(const std::string &tanz);      // "Langsamer Walzer" → "Waltz"
QString bezeichnung(const QString &deutsch);    // Turnierbezeichnung wortweise
QString rundeText(const std::string &deutsch, bool vorEndrunde = false);
// Rundenname im Turnier, Semi-final bei Englisch für die letzte Zwischenrunde
// vor der (angelegten oder geplanten) Endrunde.
QString rundeText(const Turnier &t, int index, const Regelwerk &regeln);
QString rundeText(const Turnier &t, int index);
// Hinweis zur Spalte „Geschl.“ (kern/fundstellen.h, geschlagenHinweis).
QString geschlagenHinweisText(const Regelwerk &r);
// Vermerk zum Regelwerk ("nach TSO 2027" → "according to TSO 2027").
QString regelwerkText(const std::string &deutsch);
// Platz mit Ordnungspunkt: Deutsch "7." / Englisch "7"; `platzAusgabe` nimmt
// den Platztext des Kerns ("7.", "7.–9.") und lässt bei Englisch die Punkte weg.
// Fertiger Satz des Kerns (Vermerk, Hinweis) in der Drucksprache (texte/kernsaetze.h).
QString kernsatz(const QString &deutsch);
QString ordnungszahl(const QString &zahl);
QString platzAusgabe(const std::string &platz);
// Dezimalzahl des Kerns ("8,75"): bei Englisch mit Punkt ("8.75").
QString dezimal(const std::string &zahl);
// Datum und Uhrzeit.
QString zeitpunkt(const QDateTime &z, DruckSprache s); // "19.12.2026 14:05" / "19 Dec 2026, 14:05"

// --- Maße der Wertungsrichterzettel (mm) --------------------------------------
// Erzeuger (listen.cpp) und Zeichnung (zeichnen.cpp) rechnen mit denselben
// Werten: Der Erzeuger entscheidet damit, ob alle Tänze einer Kreuzrunde auf
// einen Zettel passen oder je Tanz ein Zettel nötig ist.
namespace zettelmass {
inline constexpr double kenn = 4.5, kopfkasten = 13, rasterKopf = 9, tanzZeile = 8, blockAbstand = 4;
inline constexpr int hoechstensJeBlatt = 5;
// Nutzbare Höhe eines A4-Blatts hoch für einen Zettel (Ränder und Fußzeile abgezogen).
inline constexpr double blattHoehe = 262;
inline constexpr double fuss(int zeilen) { return zeilen >= 3 ? 17 : 13.5; }
inline constexpr int bloecke(int nummern) { return nummern <= 0 ? 1 : (nummern + zettelFelder - 1) / zettelFelder; }
inline constexpr double bloeckeHoehe(int anzahl, int taenze, bool summe)
{
    return anzahl * (rasterKopf + (taenze + (summe ? 1 : 0)) * tanzZeile) + (anzahl - 1) * blockAbstand;
}
// Höhe eines ganzen Zettels mit `zeilen` Zeilen im Fußkasten.
inline constexpr double zettelHoehe(int nummern, int taenze, bool summe, int fussZeilen)
{
    return kenn + kopfkasten + bloeckeHoehe(bloecke(nummern), taenze, summe) + fuss(fussZeilen);
}
// Zettel der Formationen (RJS), abgemessen am DTV-Formular: 190 mm breit; bis zu drei Folgezettel desselben Wertungsrichters je Blatt.
inline constexpr double rjsKopfzeile = 9.1, rjsZeile = 9.75, rjsFuss = 14.3, rjsTitelspalte = 36.6, rjsAbstand = 7.5;
inline constexpr int rjsJeBlatt = 3;
inline constexpr double rjsHoehe(int gebiete) { return kenn + 2 * rjsKopfzeile + (gebiete + 3) * rjsZeile + rjsFuss; }
} // namespace zettelmass

QString paar(const Starter &s);
// Legende zum Equality-Kennzeichen anhängen, wenn es im Dokument steht
// (TSO 2027 Anhang 8); jeder öffentliche Erzeuger mit `paar()` ruft sie.
void ergaenzeEqualityLegende(const Veranstaltung &v, int turnierIndex, DruckSprache sprache, Dokument &d);
QString datum(const std::string &iso);  // "19.12.2026"
QString zahl(double x);                 // 3 → "3", 2.5 → "2,5"
QString tanzKuerzel(const std::string &tanz);
QString platzBereich(int von, int bis); // "7." oder "7.–9."
QString platzZelle(const Ergebniszeile &z); // auch "D" (ohne Platz) und "6. D" (Letzter der Runde, WDSF)
QString disqualifikationsHinweis(const Regelwerk &regeln); // was „D“ in der Platzspalte heißt
QString ausrechnungsTitel(int c);       // Skating-Ausrechnung: "1.", "1.–2.", …
// Rechte Angaben im Kopf von Startliste und Wertungstabelle (Form,
// Startgruppe, Startklasse, Turnierart); t == nullptr: leer zum Ausfüllen.
QList<QPair<QString, QString>> turnierAngaben(const Turnier *t);
// Linke Angaben: „Turnier am“, „in“ (t == nullptr: leer).
QList<QPair<QString, QString>> ortAngaben(const Veranstaltung &v, const Turnier *t);

// Zelle „Verein, LTV“.
// Landesspalte einer Paarliste: LTV, bei der WDSF die Nation.
QString landTitel(const Turnier &t);
QString land(const Turnier &t, const Starter *s);
QString vereinOderNation(const Turnier &t, const Starter *s);
QString vereinUndLtv(const Turnier &t, const Starter *s);
QString vereinUndNation(const Turnier &t, const Starter *s); // Verein, bei der WDSF mit dem Land

// Kopf eines Dokuments; turnierIndex < 0: veranstaltungsweit (ohne Turnier).
// Ungültiger Turnierindex ≥ 0 setzt den Fehler.
Dokument kopf(const Veranstaltung &v, int turnierIndex, Liste liste);

// Veranstaltungsweite Listen (veranstaltungslisten.cpp).
Dokument erzeugeVeranstaltungsliste(const Veranstaltung &v, Liste liste);
// Medaillenspiegel in der Sprache des Rahmens (moderationslisten.cpp).
Dokument medaillenspiegelInhalt(const Veranstaltung &v);
// Startgeld-Abrechnung in der Sprache des Rahmens (startgeldlisten.cpp).
Dokument startgeldabrechnungInhalt(const Veranstaltung &v, bool mitJournal);
// --- Wertungsunterlagen (wertungslisten.cpp), in der Sprache des Rahmens -----
// Tabelle Wertungsrichter × Startnummern; `endrunde`: bis zum Endergebnis.
// Kreuze je Startnummer der Runde, bei AJS 24 aus den Werten umgerechnet.
std::vector<int> rundensummen(const Turnier &t, const Runde &r);
bool rundensummenLiegenVor(const Turnier &t, const Runde &r);
QString summenText(const Runde &r, int summe); // Kreuze, bei AJS ohne Skating Punkte
void wertungsmatrix(Dokument &d, const Veranstaltung &v, const Turnier &t, bool endrunde);
Dokument vorlaeufigeWertungstabelle(const Veranstaltung &v, int turnierIndex);
Dokument wertungstabelleSkating(const Veranstaltung &v, int turnierIndex);
Dokument individuelleWertungen(const Veranstaltung &v, int turnierIndex);
Dokument ergebnisNachLtv(const Veranstaltung &v, int turnierIndex);
Dokument startbuchpunkte(const Veranstaltung &v, int turnierIndex);
// Formation, Gruppe: je Team, wer in welchen Runden getanzt hat (TSO G I 11.11, D 7.1.1); sonst leer
// `nur`: nur diese Startnummern (Bericht eines Partnerturniers); nullptr = alle.
QList<Abschnitt> eingesetzteAbschnitte(const Veranstaltung &v, const Turnier &t, const std::set<int> *nur = nullptr);
Dokument wdsfTurnierbericht(const Veranstaltung &v, int turnierIndex); // immer englisch
Dokument ajsAbweichungsliste(const Veranstaltung &v, int turnierIndex); // vertraulich, nur Chairperson
Dokument platzabweichungsliste(const Veranstaltung &v, int turnierIndex); // ebenso
Dokument offizielleDesTurniers(const Veranstaltung &v, int ti);
Dokument wdsfPruefsummen(const Veranstaltung &v, int ti); // immer englisch
// Unterschriften von Turnierleiter und Beisitzer (unterlagen.cpp): Linien nur bei
// papierhafter Durchführung, sonst Hinweis auf die digitale Signatur (TSO D 7.2).
void setzeUnterschriften(Abschnitt &a, const Veranstaltung &v, const Turnier &t);
// Kurztitel eines Turniers für Legenden: Bezeichnung, sonst „Turnier n“.
QString kurzTitel(const Turnier &t, int index);
// Grund, warum die Skating-Endrunde noch kein Ergebnis hat; leer = auswertbar
// (listen.cpp, dieselbe Prüfung wie Ergebnisliste und Wertungstabelle).
QString endrundeOffen(const Veranstaltung &v, const Turnier &t);

// --- Vom Kern als Daten gelieferte Sätze (uebersetzung.cpp) ----------
// Hinweise zur Schrittbegrenzung (kern/auswertung.h, schritthinweise).
QStringList schrittHinweisZeilen(const Turnier &t, const Regelwerk &regeln);
// Ergebnissatz einer Stichrunde (kern/stichrunde.h, stichrundenBericht);
// leer ohne Ergebnis. Deutsch gleich stichrundenText.
QString stichrundenSatz(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln);

// --- TSO 2027 (listen.cpp) ---------------------------------------------------
// Gesamtergebnis je Startnummer (kern/auswertung, ein Auswertungsweg).
struct Ergebnisstand {
    bool vorhanden = false;
    bool disqualifiziert = false;
    int geschlagen = -1; // C 16.2.2; -1 = ohne Platz
};
std::map<int, Ergebnisstand> ergebnisstand(const Veranstaltung &v, const Turnier &t);
// Zelle „Geschl.“ (C 16.2.2): Zahl oder „–“.
QString geschlagenText(const std::map<int, Ergebnisstand> &m, int startnummer);
// Kurzer Vermerk zum Sonderstart (F I 6.6, C 16.3.4): "" oder „mittanzender Sieger“ / „Aufsteiger“.
QString sonderstartText(Sonderstart s);
// Vermerke der Kontrollkommission (F I 10.2) je Runde, Wortlaut der TSO:
// „Nr. 12 (Vorrunde): Verwarnung wegen Schrittbegrenzung“.
QStringList schrittvermerkZeilen(const Turnier &t, const std::set<int> *nur = nullptr);
// Vermerke der Turnierleitung wegen Trickbegrenzung (Formation, TSO G I 8.3.1), die Probe zuerst.
QStringList trickvermerkZeilen(const Turnier &t, const std::set<int> *nur = nullptr);

} // namespace tz::druckintern
