// Die eigenen Daten als Dokumente der HeatDraw-Schnittstelle (docs/heatdraw.md): Veranstaltung, Turniere mit
// Startern, Runden mit Auslosung, Endergebnisse und Zeitplan. Rein: kein Netz, keine Dateien, keine Uhr.
// Gleiches Modell und gleicher Zeitpunkt ergeben gleiche Dokumente.
//
// Was hinaus darf, entscheidet allein der öffentliche Zugang der Ergebnisdaten (feed/feed.h). Aus ihm kommen
// Stand, Gruppen, Rundenergebnis und Plätze; hier wird nur umgeschrieben und um die Kennungen ergänzt.
// Testkennzeichen und Einsätze der Offiziellen nach Veranstaltung::heatdraw.
//
// Nicht enthalten: Geburtsdaten, Wertungen, Namen von Teammitgliedern, Gründe für Ausfälle.
#pragma once

#include "kern/modell.h"

#include <QJsonObject>
#include <QString>

#include <vector>

namespace tz {

struct HeatdrawDokument {
    enum class Art { Veranstaltung, Turnier, Runde, Ergebnis, Zeitplan };
    Art art = Art::Veranstaltung;
    QString pfad;        // hinter /v1/events/<eventId>: "", "/competitions/t7", "/competitions/t7/rounds/r1" …
    QString titel;       // Turnier und Runde für Meldungen im Programm, leer bei Veranstaltung und Zeitplan
    QJsonObject inhalt;  // ohne `version`
    QByteArray pruefsumme = {}; // des Inhalts
};

struct HeatdrawUmfeld {
    QString jetzt;    // ISO 8601, Ortszeit ohne Abstand
    QString zeitzone; // IANA, z. B. „Europe/Berlin“
};

enum class HeatdrawHindernis { Keins, OhneDatum, OhneZeitzone };

struct HeatdrawSatz {
    HeatdrawHindernis hindernis = HeatdrawHindernis::Keins; // dann ohne Dokumente
    std::vector<HeatdrawDokument> dokumente;                // Übergeordnete vor untergeordneten, Zeitplan zuletzt
};

QByteArray heatdrawPruefsumme(const QJsonObject &inhalt);
HeatdrawSatz heatdrawDokumente(const Veranstaltung &v, const HeatdrawUmfeld &umfeld);

} // namespace tz
