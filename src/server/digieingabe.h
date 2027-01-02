// Was ein Digi schickt, lesen und prüfen: Entwürfe und Abgaben gegen die Freigabe und den bisherigen Bogen. Entscheidet
// nur und antwortet; gebucht, gespeichert und gemeldet wird im DigiDienst.
#pragma once

#include "server/digidaten.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include <optional>
#include <string>
#include <vector>

namespace tz::digi {

// Gelesener Bogen. Bei absoluter Wertung eine Zeile in `werte`, die weiteren Werte je Paar in `werte2`.
struct DigiEingabe {
    std::vector<std::vector<int>> werte;
    std::vector<std::vector<int>> werte2;
    std::vector<std::string> gebiete; // die der Wertungsrichter bepunktet
    std::vector<std::vector<int>> punkte;
    std::vector<std::vector<int>> lifts;
    std::vector<int> paareImTanz; // so viele bekommen einen Platz
    std::vector<int> fest;
    std::vector<std::vector<int>> unterschrift;
    int revision = 0;
    bool warnung = false; // der Wertungsrichter hat Abweichungen bestätigt
};

// Kreuze oder Plätze der ganzen Runde. Eine Antwort heißt: nichts buchen (abgelehnt, veraltet oder schon da).
std::optional<DigiAntwort> pruefeEingabe(const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId, const QJsonObject &anfrage,
                                         bool nurEntwurf, DigiEingabe *e);
// Dasselbe für einen Tanz der absoluten Wertung.
std::optional<DigiAntwort> pruefeAjsEingabe(const DigiStand &s, const DigiFreigabe &f, int wertungsrichterId, const QJsonObject &anfrage,
                                            bool nurEntwurf, DigiEingabe *e);

// Was sich an einem Bogen ändert, für das Protokoll: je Zelle {tanz, startnummer, alt, neu} oder {tanz, startnummer, lift}.
struct DigiAenderungen {
    QJsonArray zellen;
    int gesetzt = 0;       // Werte ungleich 0
    int fertigVorher = -1; // fertige Tänze des bisherigen Bogens, -1 = er passt nicht zur Freigabe
};
DigiAenderungen aenderungen(const Veranstaltung &v, const DigiFreigabe &f, const DigiBogen &alt, const DigiEingabe &neu);
// „Tango Nr. 12: 0→1, …“
QString zellenText(const QJsonArray &zellen);

} // namespace tz::digi
