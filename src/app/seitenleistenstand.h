// Was die Seitenleiste zeigt, ohne Oberfläche: Angaben je Turnierzeile und der
// Stand für den nativen Rahmen (Aufbau: nativ/nativrahmen.h, setzeStand).
#pragma once

#include "kern/stammdaten.h"
#include "seitenart.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

// Turnierzeile neben dem Namen: Kurzstand rechts, ausführlicher als Hinweis.
struct Turnierzeile {
    Turnierzustand zustand = Turnierzustand::NichtBegonnen;
    QString rechts, hinweis;
};
Turnierzeile turnierzeile(const Veranstaltung &v, int turnier, bool turniertag);

// Ob eine Gruppe der Turnierliste offen ist: der Wunsch des Nutzers, sonst Laufendes und
// Nächstes immer, das übrige nur in der Vorbereitung, solange es überschaubar bleibt.
bool gruppeOffen(const QString &schluessel, const QHash<QString, bool> &wunsch, bool turniertag, int gruppen, int turniere);

struct Leistenzeile {
    Seitenart art = Seitenart::Uebersicht;
    int turnier = -1;
    QString titel, zusatz, hinweis;
    bool gewaehlt = false;
};

struct Leistengruppe {
    QString schluessel, titel; // Schlüssel wie Turniergruppe::schluessel
    bool offen = true;
    QList<Leistenzeile> zeilen; // nur die sichtbaren
};

struct Leistenfilter {
    QString id, titel;
    int wahl = 0;
    QStringList optionen;
};

struct Leisteninhalt {
    QList<Leistengruppe> gruppen;
    QStringList fenster; // geöffnete Turnierfenster
    QList<Leistenzeile> schnell, stammdaten;
    bool stammdatenOffen = false;
    QList<Leistenfilter> filter;
};

QJsonObject seitenleistenstand(const Veranstaltung &v, const Leisteninhalt &inhalt);

} // namespace tz
