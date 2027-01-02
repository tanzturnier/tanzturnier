// Druckwege des Hauptfensters: einzelne Listen, Dialog „Listen drucken“, Urkunden und
// Startnummern samt Designer. Jeder Weg endet in der Vorschau (vorschau.h).
#pragma once

#include "druck/druck.h"
#include "fensterzugang.h"

#include <QObject>
#include <QPointer>

#include <memory>
#include <optional>

namespace tz {

class DruckDialog;

class Druckwege final : public QObject {
public:
    // `ordner`: Startordner für PDF-Dateien. `gedruckt`: Liste eines Turniers ging in die Vorschau.
    Druckwege(const Fensterzugang &fenster, std::function<QString()> ordner, std::function<void(Liste, int turnier)> gedruckt);

    void druckeListe(Liste liste, int turnier);
    void oeffneDruckDialog(int turnier, int runde); // „Listen drucken“ (nicht modal)
    DruckDialog *dialog() const;
    void schliesseDialog();
    void oeffneDesigner(LayoutArt art); // Urkunden-/Startnummerndesigner
    // Für Liste::DigiAbgleich, samt der eben erst getippten Änderungen.
    std::shared_ptr<const DigiVergleichsdaten> digiVergleichsdaten(int turnier);
    // Druck ohne Dialoge: Liste als PDF schreiben. Seitenzahl oder -1.
    int schreibePdf(Liste liste, int turnier, const QString &pfad, QString *fehler);
    void sichereCodeschluessel(); // vor dem Druck von Check-in-Codes: Schlüssel der Veranstaltung anlegen

private:
    template<typename Dialog, typename Baue>
    std::optional<Dokument> frage(int turnier, const Baue &baue);
    void druckeGestaltetes(Liste liste, int turnier, const QString &name);

    Fensterzugang m_f;
    std::function<QString()> m_ordner;
    std::function<void(Liste, int)> m_gedruckt;
    QPointer<DruckDialog> m_dialog;
};

} // namespace tz
