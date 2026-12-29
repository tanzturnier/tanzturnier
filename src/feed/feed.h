// Ergebnisdaten für Grafik und Medien (docs/live-ergebnisdaten.md): Startliste,
// Runden und Gesamtstand jedes Turniers als JSON-Dokumente in einem eigenen
// Format mit englischen Feldnamen, beschrieben in ergebnisdaten.schema.json.
//
// feedDokumente() liest nur das Modell und kennt weder Versionen noch Dateien;
// die führt feedstand.h. Gleiches Modell, gleiche Dokumente.
//
// Freigabe nach kern/freigabe.h, wie bei den Webseiten. Was sich in einer
// offenen Runde ergibt (Wertungen, Disqualifikation, Stichrunde nach dem
// Finale), ändert an den öffentlichen Dokumenten kein Zeichen. Sonst verriete
// schon die neue Version, dass etwas feststeht. Eine neue Fassung bringen nur
// Änderungen am Feld: Rückzug (heats), Kreuzvorgabe (advance), Anwesenheit.
//
// Nicht enthalten: Geburtsdaten, Verbandsnummern, Begründungen von Ausfällen,
// Namen der Wertungsrichter.
#pragma once

#include "kern/modell.h"

#include <QJsonObject>
#include <QString>

#include <vector>

namespace tz {

// Öffentlich: erst was der Saal weiß. Regie: vollständig Gewertetes schon vorher.
enum class FeedZugang { Oeffentlich, Regie };

struct FeedOptionen {
    FeedZugang zugang = FeedZugang::Oeffentlich;
    bool einzelwertungen = true; // Kreuze und Plätze je Wertungsrichter (nur Buchstaben)
};

struct FeedDokument {
    QString art;     // "entries", "round", "ranking"
    QString kennung; // "t7", "t7.r2", "t7.s1"
    QString status;  // "start_list", "live", "unofficial", "official"
    bool vorab = false;  // so noch nicht öffentlich (nur Regie)
    QJsonObject inhalt;  // ohne Kopf (Version, Zeit, Status …)
    QString name() const { return kennung + u'.' + art; } // eindeutig je Veranstaltung und Zugang
};

// Alle Dokumente der Veranstaltung, je Turnier entries, rounds, ranking.
// Ausgefallene Turniere und solche, die in einem anderen mitgetanzt werden,
// haben keine. Formationen und Runden mit absoluter Wertung folgen in Stufe 2:
// Formationen haben nur die Startliste, bei absoluter Wertung fehlt die Runde.
std::vector<FeedDokument> feedDokumente(const Veranstaltung &v, const FeedOptionen &optionen = {});

} // namespace tz
