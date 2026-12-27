// Werkzeuge des KI-Assistenten (ADR-37), Stufe 1: Videoeinblendungen, Stufe 2: Hilfe und Diagnose,
// Stufe 3: Vorbereitung.
//
// Sie sehen die Veranstaltung nur als const und schreiben allein in den Vorschlagspeicher.
// Was hinausgeht, entsteht hier aus einzelnen erlaubten Angaben; freie Texte laufen durch den
// Namensschutz, Vorschauen zeigen Beispieldaten.
#pragma once

#include "assistentdiagnose.h"
#include "assistentrechte.h"
#include "assistentvorschlag.h"

#include <QJsonArray>
#include <QJsonObject>

#include <functional>

namespace tz {

class Assistentwerkzeuge {
public:
    struct Umgebung {
        const Veranstaltung *veranstaltung = nullptr; // nullptr = keine offen
        bool nurAnsicht = false;                      // Arbeitsplatz ohne Schreibrecht: nur lesen
        bool sendetGerade = false;                    // Videoausgabe läuft: Vorschauen klein halten
        Programmlage lage;                            // für die Diagnose
    };
    struct Ergebnis {
        QJsonObject ergebnis; // MCP: `content`, `isError`
        bool unbekannt = false;
        QString geaendert; // Kennung eines angelegten oder geänderten Vorschlags
        bool messen = false; // Eingabe und Rechte stimmen, es fehlen die Messwerte: noch einmal mit ihnen rufen
    };

    Assistentwerkzeuge(std::function<Umgebung()> umgebung, Vorschlagspeicher &speicher) : m_umgebung(std::move(umgebung)), m_speicher(speicher) {}

    // Freigegebene Werkzeuge in fester Reihenfolge.
    QJsonArray liste(const Assistentrechte &r) const;
    Ergebnis rufe(const Assistentrechte &r, const QString &name, const QJsonObject &eingabe, const QList<Befund> *gemessen = nullptr);
    static bool zeichnet(const QString &name); // braucht Rechenzeit für Bilder

private:
    std::function<Umgebung()> m_umgebung;
    Vorschlagspeicher &m_speicher;
};

} // namespace tz
