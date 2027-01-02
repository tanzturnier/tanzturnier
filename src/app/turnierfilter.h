// Filter der Turnierliste in der Seitenleiste und die Texte ihrer Gruppen, ohne
// Oberfläche. Die Auswahlfelder und den Baum führt das Hauptfenster.
#pragma once

#include "kern/modell.h"

#include <QSet>
#include <QString>

#include <optional>

namespace tz {

struct Turnierfilter {
    static constexpr int kAlleFlaechen = -1;
    static constexpr int kOhneFlaeche = 0; // keine oder eine gelöschte Fläche

    QString text;               // leer = jeder Name
    std::optional<QString> tag; // ISO-Tag, ohne Wert = alle Tage
    int flaeche = kAlleFlaechen;
    QSet<int> bekannteFlaechen;

    bool aktiv() const;
    // Tag, Fläche und Suchtext, wie sie an der Zeile des Turniers stehen.
    bool passt(const QString &turniertag, int turnierflaeche, const QString &suchtext) const;
};

QSet<int> flaechenIds(const Veranstaltung &v);

// Kopfzeile einer Gruppe; Schlüssel wie Turniergruppe::schluessel (kern/stammdaten.h).
QString gruppenZeile(const QString &schluessel, int sichtbar, int gesamt, bool gefiltert);
// Überschrift der Liste: „TURNIERE (45)“, gefiltert „TURNIERE (3 von 45)“.
QString turnierlistenKopf(int sichtbar, int gesamt, bool gefiltert);

// Jedes Turnier hat einen Tag: fehlt er (ältere Importe), zuerst „TT.MM.“ am
// Titelanfang, sonst der Veranstaltungsbeginn, ohne diesen der heutige Tag.
void ergaenzeTurniertageAusTiteln(Veranstaltung &v);

} // namespace tz
