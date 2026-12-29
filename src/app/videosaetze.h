// Mitgelieferte Videovorlagen: die Grafiksätze der Verbände (assets/videosaetze/README.md).
//
// Sie liegen im Programm. Die Veranstaltung nennt nur ihre Kennung („satz:dtv“);
// so bleibt ihre Datei klein, und im Mehrplatzbetrieb gehen keine Bilder über das Netz.
// Ändern lassen sie sich nicht; im Editor entsteht aus ihnen eine eigene Kopie.
//
// Dazu das Einlesen eines Ordners mit fertigen Grafiken als eigene Vorlage.
#pragma once

#include "videovorlage.h"

#include <QSize>

namespace tz {

struct Turnier;

struct Videosatz {
    QString kennung, name;
};
const QList<Videosatz> &videosaetze();
// Der Satz, Bilder und Schriften angemeldet; nullptr = diese Programmfassung kennt ihn nicht (nur im Hauptfaden).
std::shared_ptr<const Videovorlage> videosatz(const QString &kennung);
// Welcher Satz zu Verband und Turnierform passt. Nur ein Vorschlag, gewählt wird er von Hand.
QString vorgeschlagenerVideosatz(const Turnier &t);

// --- Ordner mit fertigen Grafiken -------------------------------------------------
// Bereinigt: fast Durchsichtiges (Alpha bis 2 von 255) wird ganz durchsichtig, der leere
// Rand fällt weg. `inhalt` = was vom Bild übrig ist; leer, wenn es ganz durchsichtig war.
QImage bereinigeGrafik(const QImage &bild, QRect *inhalt);

enum class Grafikziel { Keins, Einblendung, AlleListen, AlleBauchbinden };
struct Grafikdatei {
    QString pfad;
    QSize groesse;
    Grafikziel ziel = Grafikziel::Keins; // nach dem Dateinamen vorgeschlagen
    Videobild einblendung{};             // bei Grafikziel::Einblendung
    bool jeZeile = false;                // Balken, der sich in jeder Zeile wiederholt
    int ebene = 1;                       // 0 = Hintergrund, 1 = Balken, 2 = darauf
};
// PNG und JPEG des Ordners, nach Namen geordnet.
QList<Grafikdatei> grafikenIn(const QString &ordner);
// Mitgelieferte Sätze, deren Dateien mindestens zur Hälfte so heißen: Aufbau und Schrift lassen sich übernehmen.
QStringList saetzeMitDateinamen(const QList<Grafikdatei> &dateien);
// Vorlage mit dem Aufbau eines mitgelieferten Satzes und den Bildern des Ordners.
// `uebernommen` = Dateien, die im Ordner fehlen; dort bleibt das mitgelieferte Bild.
bool vorlageWieSatz(const QString &satz, const QList<Grafikdatei> &dateien, Videovorlage &v, QStringList *uebernommen, QString *fehler);
// Vorlage nach der Zuordnung in `dateien`: je Einblendung die Bilder, darauf die Texte des einfachen Layouts.
bool vorlageAusGrafiken(const QList<Grafikdatei> &dateien, Videovorlage &v, QString *fehler);

} // namespace tz
