// Rechnen an einem Vorlagenlayout für den Editor (videoeditor.h), ohne Oberfläche: Gruppen, Lage,
// Schriftgröße, Kopien und das Zerlegen des Bausteins. Maße im Raster 1920 × 1080.
#pragma once

#include "videovorlage.h"

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QSizeF>
#include <QString>

#include <functional>

namespace tz {

// Alle Elemente der Gruppe von `index`, ohne Gruppe nur es selbst; leer, wenn es das Element nicht gibt.
QList<int> elementgruppe(const Vorlagenlayout &l, int index);

// Auswahl im Editor: `haupt` zeigt seine Eigenschaften (-1 = nichts gewählt), `mit` geht beim Verschieben mit.
struct Elementauswahl {
    int haupt = -1;
    QSet<int> mit;
    bool operator==(const Elementauswahl &) const = default;
};
// Auswahl aus `indizes` bei `anzahl` Elementen; ist `haupt` nicht dabei, führt das hinterste.
Elementauswahl auswahlAus(const QList<int> &indizes, int haupt, int anzahl);
// Dieselbe Auswahl, nachdem sich das Layout geändert hat; ohne Layout ist `anzahl` 0.
Elementauswahl bereinigt(Elementauswahl a, int anzahl);
// Klick mit Umschalttaste: nimmt die Gruppe des getroffenen Elements dazu oder heraus.
QList<int> umgeschaltet(QList<int> gewaehlt, const QList<int> &gruppe, bool dazu);

// Einblendungen, deren Layout sich auf `bild` übertragen lässt. Randstücke und Einblendungen tauschen nicht:
// Die einen haben keinen Baustein, die anderen andere Platzhalter.
QList<Videobild> layoutquellen(const Videovorlage &v, Videobild bild);

// Welche Angaben zum Auftritt sich bei diesem Element ändern lassen.
struct Bewegungsangaben {
    bool zeiten = false; // Verzögerung und Dauer
    bool stuetzpunkte = false;
    bool richtung = false;
    bool operator==(const Bewegungsangaben &) const = default;
};
Bewegungsangaben bewegungsangaben(const Vorlagenelement &e);

// Was der Editor über dem Bild als nächsten Schritt erklärt.
enum class Editorschritt { RandstueckZerlegen, Anklicken, GruppeAufloesen, Gruppieren, BausteinZerlegen, Bearbeiten };
Editorschritt naechsterSchritt(const Vorlagenlayout *l, const Elementauswahl &a, bool randstueck);

// Elemente, die mit den Daten der Szene zu sehen sind (Bedingung, Zeilen, Flagge, Logo).
QSet<int> sichtbareElemente(const Vorlagenlayout &l, const Videoszene &daten, bool logo);

// Bildet den Rahmen `von` auf `nach` ab, Schrift und Zeilenabstand gehen im selben Maß mit.
void bildeRahmenAb(Vorlagenlayout &l, const QList<int> &welche, const QRectF &von, const QRectF &nach);

// `feld` ist das Feld, wie es im Bild steht, `alt` das bisherige; an den gespeicherten Feldern ändert sich dasselbe Maß.
void setzeElementfeld(Vorlagenlayout &l, int index, const QRectF &feld, const QRectF &alt);

// Größere Schrift braucht mehr Höhe: Was in der Gruppe darunter steht, rückt weiter, Flächen dahinter wachsen mit.
void setzeElementschrift(Vorlagenlayout &l, int index, double groesse);

// Kopien der Elemente `welche` (aufsteigend) über dem obersten Original, leicht versetzt; mehrere bilden die Gruppe
// `gruppe`. Liefert die Stellen der Kopien. `gezeigt`: Feld eines Elements, wie es im Bild steht.
QList<int> dupliziereElemente(Vorlagenlayout &l, const QList<int> &welche, const QString &gruppe, const std::function<QRectF(int)> &gezeigt,
                              const std::function<QString(const QString &)> &kopiename);

// Die Platte des Logos in den Teilen einer Bauchbinde so breit wie sein Bild, wie in der mitgelieferten Einblendung.
void passeLogoplatteAn(Vorlagenlayout &teile, const QSizeF &logo);
// Setzt in `teile` die übrigen Elemente von `alt` dazu: Die Teile stehen an der Stelle, in der Größe und Ebene
// seines Bausteins. Liefert die Stelle des ersten Teils.
int ersetzeBaustein(const Vorlagenlayout &alt, Vorlagenlayout &teile);

// Der erste freie Platz von oben, damit Neues nicht auf dem Balken liegt; ohne freien Platz ganz oben.
QRectF freierPlatz(QRectF platz, const QList<QRectF> &belegt);

// Rahmen `feld`, um `d` gezogen an `griff` (0 links oben, dann im Uhrzeigersinn; -1 = verschoben). Gerastet, außer bei `frei`.
enum class Seitenverhaeltnis { Frei, AnDenEcken, Immer };
QRectF gezogenerRahmen(const QRectF &feld, int griff, const QPointF &d, bool frei, Seitenverhaeltnis verhaeltnis);

} // namespace tz
