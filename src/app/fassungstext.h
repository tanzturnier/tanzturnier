// Regelwerksfassungen auf der Seite „Veranstaltung“ in Worten: was gilt, was von der Vorgabe abweicht, was beim Umstellen
// wegfällt, und wonach ein neues Datum fragt. Dazu die Zusammenfassung der Veranstaltung. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"
#include "kern/regelfassung.h"

#include <QCoreApplication>
#include <QString>

#include <optional>
#include <string>

namespace tz {

class Fassungstext {
    Q_DECLARE_TR_FUNCTIONS(tz::VeranstaltungSeite)
public:
    explicit Fassungstext(const Veranstaltung &v) : m_v(v) {}

    QString info() const;
    QString zusammenfassung() const;
    // Liegt für den Verband ein in der Datei gespeicherter Stand vor, der vom
    // installierten abweicht (oder dessen Fassung gar nicht installiert ist)? Er
    // fiele beim Wechsel der Fassung weg; die Auswahl bietet ihn nicht wieder an.
    bool gespeicherterStandFaelltWeg(Verband verband) const;
    QString standFaelltWeg(Verband verband) const;

    // Fassung, die zum neuen Anfangsdatum gehört. Leer = die bisherige bleibt.
    struct Datumswechsel {
        std::string kennung;
        QString frage; // leer: wechselt still mit dem Datum
    };
    std::optional<Datumswechsel> datumswechsel(Verband verband, const std::string &neuVon) const;

private:
    QString herkunft() const; // Vorgabe aus dem Datum oder Abweichung davon
    QString nichtGeladen(Verband verband, const Regelwerk &rw) const;

    const Veranstaltung &m_v;
};

} // namespace tz
