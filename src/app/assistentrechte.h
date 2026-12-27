// Was der Anwender dem KI-Assistenten erlaubt hat (ADR-37). Gilt je Rechner und steht nie in
// der Veranstaltungsdatei: Eine fremde Datei darf nichts freischalten.
#pragma once

namespace tz {

enum class Assistentbereich { Video, Hilfe, Vorbereitung };
// Jede Stufe schließt die davor ein. `Aendern` vergibt die Oberfläche nicht: Kein Werkzeug braucht es.
enum class Assistentstufe { Aus, Lesen, Vorschlagen, Aendern };

struct Assistentrechte {
    bool an = false;
    Assistentstufe video = Assistentstufe::Vorschlagen; // Vorgabe nach dem Einschalten
    Assistentstufe hilfe = Assistentstufe::Aus; // Hilfe und Diagnose, nie mehr als lesen; eigens freizugeben (ADR-37)
    Assistentstufe vorbereitung = Assistentstufe::Aus; // Turniere und Zeitplan, höchstens vorschlagen; eigens freizugeben
    bool bilder = false; // Logos und Bilder der Vorlagen in Vorschauen zeigen

    static Assistentrechte laden();
    void speichern() const;
    bool erlaubt(Assistentbereich b, Assistentstufe s) const;
    bool operator==(const Assistentrechte &) const = default;
};

} // namespace tz
