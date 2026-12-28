// Self-Service-Check-in im Browser (/checkin, docs/checkin-terminal.md): Suche,
// Angebot und Buchung für ein Terminal, das jeder im Saal bedienen kann.
// Reine Funktionen ohne HTTP; erreichbar nur für gekoppelte Terminals
// (/api/terminal/…, Kopplung wie beim Tablet, leitungszugang.h).
//
// Das Terminal vermerkt nur Anwesenheit. Was jemand entscheiden oder kassieren
// muss, verweist es an den Schalter: entschuldigt oder als fehlend vermerkt,
// offenes Startgeld, schon angelegte erste Runde, Nachmeldung, Wertungsrichter.
#pragma once

#include "kern/checkin.h"
#include "kern/modell.h"

#include <QJsonObject>
#include <QString>

#include <optional>
#include <string>
#include <vector>

namespace tz {

struct Terminaleinstellung {
    bool nurKennung = false;     // nur ID oder gedruckter Code, weder Name noch Startnummer
    bool trotzStartgeld = false; // auch mit offenem Startgeld einchecken, mit Hinweis
    QString hinweis;             // freier Text nach dem Check-in, z. B. „Startnummern am Schalter“
};

// Suche am Terminal. `art`: "leer", "keine", "viele" (zu ungenau), "auswahl"
// (treffer: id, name, verein), "paar" (paar wie terminalPaar), "altcode"
// (gedruckter Code mit falschem Zusatz, bei `nurKennung` auch ohne) oder
// "wertungsrichter". Mehr als kTerminalTreffer Treffer gibt es nie zurück: Das
// Terminal soll keine Startliste zum Blättern sein.
inline constexpr int kTerminalTreffer = 6;
QJsonObject terminalSuche(const Veranstaltung &v, const std::string &tag, const Terminaleinstellung &e, const QString &eingabe);

// Ein Starter mit seinen Turnieren am Tag; je Turnier `lage`: "offen" (kann
// hier einchecken), "da" (mit `um`) oder "schalter" (mit `warum`: "abwesend",
// "begonnen", "startgeld"). Leer, wenn er an dem Tag nicht gemeldet ist.
QJsonObject terminalPaar(const Veranstaltung &v, const std::string &tag, const Terminaleinstellung &e, int starterId);

// Buchung für die gewählten Turniere; nullopt, wenn keines davon offen ist.
// Nicht (mehr) offene werden ausgelassen.
std::optional<Checkinbuchung> terminalBuchung(const Veranstaltung &v, const std::string &tag, const Terminaleinstellung &e,
                                              int starterId, const std::vector<int> &turnierIds, const std::string &jetzt);

} // namespace tz
