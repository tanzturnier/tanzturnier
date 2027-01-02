// Videoausgabe, erste Schicht: was eingeblendet werden soll (Videowahl) und die
// fertigen Texte dazu (Videoszene). Ohne Zeichnen und Fenster, siehe videoausgabe.h.
#pragma once

#include "kern/modell.h"

#include <QDateTime>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QTime>

#include <memory>

namespace tz {

struct Videovorlage;

enum class Videobild {
    Nichts,          // nur Hintergrund (Kamerabild bleibt frei)
    Tanz,            // Bauchbinde: Turnier, Runde, aktueller Tanz
    Paar,            // Bauchbinde: Startnummer, Namen, Verein
    Offizieller,     // Bauchbinde: Turnierleitung oder Wertungsrichter
    Einteilung,      // Gruppe der Rundenauslosung mit Startnummern
    Qualifizierte,   // Startnummern für die nächste Runde
    Ausgeschiedene,  // in dieser Runde ausgeschiedene Paare
    Ergebnis,        // Ergebnisliste, seitenweise
    Wertung,         // Endrunde: Plätze je Tanz und Summe
    Siegerehrung,    // ein Platz groß
    Pause,           // Pausentafel
    Infotext,        // freie Bauchbinde, zwei Zeilen
    Uhr,             // Uhrzeit oben rechts
    Eroeffnung,      // Titeltafel: Veranstaltung, Turnier, Ort
    Wertungsgericht, // alle Wertungsrichter der Runde
    Zwischenstand,   // laufende Endrunde: Plätze der schon gewerteten Tänze
    Podest,          // die ersten drei nebeneinander
    Zeitplan,        // laufender und nächste Blöcke der Fläche, seitenweise
    AlsNaechstes,    // Bauchbinde: Zeit und nächster Block der Fläche
    KissAndCry,      // absolute Wertung: Punkte eines Paars im gewählten Tanz, schrittweise
    Tanzpunkte,      // Ergebnis nach Tanz: Plätze aller Paare im gewählten Tanz, absolute Wertung mit Kategorien
};

QString videobildName(Videobild b);
// Ändert sich mit der Uhr: Zeiten nach der Prognose des Zeitplans.
inline bool ausZeitplan(Videobild b) { return b == Videobild::Zeitplan || b == Videobild::AlsNaechstes; }
// Ist die Uhrzeit auf der Pausentafel erreicht? Über Mitternacht: höchstens zwölf Stunden voraus.
inline bool pauseVorbei(const QTime &bis, const QTime &jetzt)
{
    return bis.isValid() && (jetzt.secsTo(bis) + 86400 - 1) % 86400 >= 43200;
}
// Zeigt das Bild, wer gewonnen hat? Dann braucht die Fernsteuerung die Freigabe.
inline bool verraetErgebnis(Videobild b)
{
    return b == Videobild::Ergebnis || b == Videobild::Wertung || b == Videobild::Siegerehrung || b == Videobild::Podest;
}

// Was gezeigt werden soll. Indizes beziehen sich auf die Veranstaltung.
struct Videowahl {
    Videobild bild = Videobild::Nichts;
    int turnier = -1;      // Index in Veranstaltung::turniere
    int runde = -1;        // Index in Turnier::runden
    int tanz = 0;          // Index in den Tänzen der Runde
    int gruppe = 0;        // Index der Gruppe der Auslosung
    int startnummer = 0;   // Paar
    int offizieller = 0;   // > 0: Funktionär-ID, < 0: -Wertungsrichter-ID
    int platz = 0;         // Siegerehrung: Index der Ergebniszeile
    int seite = 0;         // Listen: Seite; Kiss and Cry: so viele Felder sind aufgedeckt
    QString text1, text2;  // Infotext
    QTime pauseBis;        // Pause: „Weiter um …“, ungültig = ohne Zeit
    QString pauseMit;      // Pause: was danach kommt, darf leer sein
    QDateTime jetzt;       // Zeitplan und Pause: Uhrzeit dazu, ungültig = jetzt
    bool namen = false;    // Einteilung: Paare mit Namen statt Startnummern und nächster Gruppe
    bool tanzspalten = true; // Wertung, Zwischenstand: Die Vorlage zeigt Zahlen je Tanz (videovorlage.h, zeigtTanzspalten)
};

inline constexpr int kNeutralerPlatz = 99; // Platz ohne Medaillenfarbe (Zwischenstand)
inline constexpr int kOhnePlatz = -1; // disqualifiziert oder ohne Platz

struct Videozeile {
    QString links;  // Platz oder Startnummer
    QString mitte;  // Name
    QString rechts; // Verein
    QString rechtsUnten; // Bundesland oder Ländercode
    int rang = 0;   // Platz für die Medaillenfarbe; 0 = `links` ist kein Platz, kOhnePlatz = graues Feld
    QString flagge; // Kennung für flaggenbild(), "" = keine
    QString kuerzel; // Liste mit Zahlen: Nation neben der Flagge („GER“), weil `rechts` dort fehlt
    bool hervor = false; // Liste: hervorgehoben (wer eben getanzt hat)
    QStringList mitteKurz; // kürzere Fassungen des Namens, längste zuerst
    QString nummer;        // Startnummer, auch wenn links der Platz steht
    QString nation;        // Ländercode („GER“), leer ohne Land
    QStringList werte;     // je Eintrag in Videoszene::spalten, statt `rechts`; leer = `rechts` über die Spalten
    bool operator==(const Videozeile &) const = default;
};

enum class Videoform { Leer, Bauchbinde, Liste, Nummern, Tafel, Uhr, Podest, Punkte };

// Vorlage, nach der die Szene gezeichnet wird (videovorlage.h); leer = Auslieferungszustand.
// Gleich ist, was gleich aussieht: derselbe Zeiger oder derselbe Inhalt.
struct Vorlagenzeiger {
    std::shared_ptr<const Videovorlage> p;
    bool operator==(const Vorlagenzeiger &o) const;
};

struct Videoszene {
    Videoform form = Videoform::Leer;
    QString kennung;          // Bauchbinde: Feld links (Startnummer, Platz)
    QString titel;            // Hauptzeile bzw. Kopfzeile
    QStringList titelKurz;    // Bauchbinde: kürzere Fassungen des Namens, längste zuerst
    QString oberzeile;        // Bauchbinde: schmale Zeile über dem Balken (Turnier und Runde)
    QString untertitel;       // zweite Zeile
    QStringList untertitelKurz; // Fassungen ohne ganze Teile, ausführlichste zuerst (Bauchbinde, Kopf im Grafiksatz)
    bool untertitelOhneLogo = false; // `untertitel` nur ohne Logo; mit Logo gilt die erste kürzere Fassung
    QString hervorgehoben;    // Tafel: Zeile zwischen Titel und Untertitel („Weiter um 15:30 Uhr“)
    QString flagge;           // Bauchbinde: Kennung für flaggenbild(), "" = keine
    // Liste; bei Punkte die Felder: links Kürzel (leer = Ergebnisfeld), mitte Name,
    // rechts Wert (leer = noch verdeckt), rechtsUnten Zusatz, rang Platz.
    QList<Videozeile> zeilen;
    // Steht unabhängig vom Bild, weicht aber großen Tafeln: oben links der Tanz
    // („Tango“, „Endrunde · Tanz 2 von 5“, leer = keine), oben rechts die kleine Uhr.
    QString ecke1, ecke2;
    bool zusatzuhr = false;
    QStringList spalten;      // Liste mit Zahlen: Spaltenköpfe, sonst leer
    QString legende;          // Liste: schmale Zeile unter der letzten („TQ Technical Quality · …“)
    bool summenspalte = false; // die letzte Spalte ist die Summe
    int rang = 0;             // Siegerehrung: Platz für die Medaillenfarbe
    bool sieger = false;      // Siegerehrung, Platz 1: größere Bauchbinde, Lichtstreif beim Auftritt
    QString herkunftHinweis;  // nicht erkannte Nation/LTV (nur für die Steuerung)
    QStringList nummern;      // Nummernraster
    QString danachTitel;      // Nummernraster: wer als Nächstes tanzt („Danach: Tango, Gruppe 1 / 2“), leer = niemand
    QStringList danach;       // … und die Startnummern dazu
    bool kopfImLayout = false; // Nummernraster: Turnier und Runde zeigt das Layout, darunter nur Schrift ohne Kacheln (setzt das Zeichnen)
    int seiten = 1;           // Listen: Anzahl Seiten
    QString hinweis;          // warum nichts gezeigt wird (nur für die Steuerung)
    // Für eigene Vorlagen: welche Einblendung es ist, weitere Platzhalter
    // („turnier“, „runde“, „tanz“, „veranstaltung“) und die Vorlage selbst. Sie
    // reist mit der Szene, damit ein neues Layout erst mit dem nächsten Bild auf Sendung geht.
    Videobild bild = Videobild::Nichts;
    QMap<QString, QString> felder;
    // Dieselben Angaben für die Tafel am Rand: Sie gehört zu ihrem eigenen Turnier, nicht zur Einblendung daneben.
    QMap<QString, QString> randfelder;
    Vorlagenzeiger vorlage;
    bool operator==(const Videoszene &) const = default;
};

inline constexpr int kVideoZeilenJeSeite = 8;
// Bis zu so vielen Paaren erscheinen Qualifizierte, Battles und auf Wunsch die Einteilung
// (Videowahl::namen) mit Namen (seitenweise), darüber als Nummernraster.
inline constexpr int kVideoNamenHoechstens = 24;
// Startnummern je Seite, damit die Ziffern lesbar bleiben; neben der nächsten Gruppe („Danach“) so viele je Feld.
inline constexpr int kVideoNummernJeSeite = 96;
inline constexpr int kVideoNummernGeteilt = 48;

// Texte in der Sendesprache des gewählten Turniers (videoEnglisch), die Hinweise für den
// Bediener (`hinweis`, `herkunftHinweis`) immer in der Sprache der Oberfläche.
Videoszene baueVideoszene(const Veranstaltung &v, const Videowahl &w);
// Ist die Sendesprache dieses Turniers Englisch, egal wie die Oberfläche steht? Bei der WDSF.
bool videoEnglisch(const Turnier &t);
// Anzeigename des Starters mit der Startnummer im Turnier ("" wenn unbekannt).
QString videoStarterName(const Veranstaltung &v, const Turnier &t, int startnummer);
// Rundenname für Zuschauer: wie rundenName(), Runden aus den Übrigen heißen „Kleines Finale“.
QString videoRundenName(const Veranstaltung &v, const Turnier &t, int runde);
// Wie viele Gruppen, Battles oder Durchgänge (Jack & Jill, Finale) sich bei der Einteilung wählen lassen, mindestens 1.
int videoGruppen(const Turnier &t, const Runde &r);
// Finale mit zugelosten Partnern: Jeder tanzt mit jedem, statt Gruppen gibt es Durchgänge.
bool videoDurchgaenge(const Runde &r);
// Zweite Zeile der Tafel oben links: „Endrunde · Tanz 2 von 5“, bei nur einem Tanz die Runde.
QString videoRundeTanz(const Veranstaltung &v, const Turnier &t, int runde, int tanz);
// Turniertitel; ohne Titel aus Startgruppe, Klasse und Art.
QString videoTurnierName(const Turnier &t);
// Dasselbe für das, was alle auf der Fläche angeht: Gemeinsam getanzt (führendes Turnier) nennt es alle Klassen.
QString videoKlassenName(const Veranstaltung &v, const Turnier &t);
// Letzte Runde ist eine Endrunde, vollständig ausgewertet, und keine angesetzte
// Stichrunde um Platz 1 steht noch aus. Gemeinsam getanzte Turniere (F I 6): das führende entscheidet für beide.
bool videoErgebnisSteht(const Veranstaltung &v, const Turnier &t);
// Kommt diese Endrunde nach Plätzen hinter einer anderen (Kleines Finale)?
bool videoNachrangig(const Turnier &t, int runde);
// Wie videoErgebnisSteht; das Kleine Finale steht schon, wenn es selbst gewertet ist.
bool videoWertungSteht(const Turnier &t, int runde);
// Endrunde mit einem Vortrag und offen gezeigten Plätzen (DTV-Formation)?
bool videoOffenePlaetze(const Runde &r);
// Zwischenstand nach dem letzten Auftritt? Dann zeigt er die Wertung und braucht deren Freigabe.
bool videoIstEndstand(const Veranstaltung &v, const Videowahl &w);
// Platz 1 ist geteilt und die angesetzte Stichrunde noch nicht ausgewertet?
bool videoStichrundeOffen(const Veranstaltung &v, const Turnier &t);

} // namespace tz
