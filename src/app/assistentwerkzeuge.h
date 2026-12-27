// Werkzeuge des KI-Assistenten (ADR-37), Stufe 1: Videoeinblendungen.
//
// Sie sehen die Veranstaltung nur als const und schreiben allein in den Vorschlagspeicher.
// Was hinausgeht, entsteht hier aus einzelnen erlaubten Angaben; freie Texte laufen durch den
// Namensschutz, Vorschauen zeigen Beispieldaten.
#pragma once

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
    };
    struct Ergebnis {
        QJsonObject ergebnis; // MCP: `content`, `isError`
        bool unbekannt = false;
        QString geaendert; // Kennung eines angelegten oder geänderten Vorschlags
    };

    Assistentwerkzeuge(std::function<Umgebung()> umgebung, Vorschlagspeicher &speicher) : m_umgebung(std::move(umgebung)), m_speicher(speicher) {}

    // Freigegebene Werkzeuge in fester Reihenfolge.
    QJsonArray liste(const Assistentrechte &r) const;
    Ergebnis rufe(const Assistentrechte &r, const QString &name, const QJsonObject &eingabe);
    static bool zeichnet(const QString &name); // braucht Rechenzeit für Bilder

private:
    std::function<Umgebung()> m_umgebung;
    Vorschlagspeicher &m_speicher;
};

} // namespace tz
