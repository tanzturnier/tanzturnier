// Frühere Stände der Stammdaten und Flächen, je Kopf-Ausschnitt: Daran erkennt ein Arbeitsplatz nach einem Wechsel des
// Hauptrechners, dass dort eine ältere Fassung geöffnet ist. Gegenstück zum Empfangsverlauf der Turniere (netzvergleich.h),
// liegt aber auf der Platte (Netzablage::kopfverlauf()). Prüfliste und Meldungen schreibt der Netzbetrieb.
#pragma once

#include "netzvergleich.h"

#include <functional>

namespace tz {

class Kopfverlauf {
public:
    struct Ausschnitt {
        QString bereich;
        QJsonObject teil;
    };
    // Legt den zuletzt empfangenen Stand in die Prüfliste. false: misslungen.
    using Sichern = std::function<bool(const QString &bereich, const QJsonObject &zuletzt)>;

    // Liest die Datei einmal je Veranstaltung. Was älter als sieben Tage ist, zählt nicht mehr.
    void lade(const QString &veranstaltung, const QString &pfad);
    // Ganz oder gar nicht; ohne frühere Stände entfällt die Datei.
    bool schreibe(const QString &pfad, QString *fehler = nullptr) const;

    // Empfangene Ausschnitte vormerken. Ist einer nach einem Wechsel der Bereitstellung auf einem früheren Stand, geht der
    // zuletzt empfangene vorher an `sichere`; misslingt das, bleibt der Verlauf, und die nächste Bereitstellung versucht es
    // wieder. true: Die Datei ist zu schreiben.
    bool vergleiche(const QString &bereitstellung, const QList<Ausschnitt> &heute, const Sichern &sichere);
    // Hier geändert und vom Hauptrechner bestätigt, der neue Kopf ist noch nicht da. true: Die Datei ist zu schreiben.
    bool merkeBestaetigt(const QString &veranstaltung, const QString &bereitstellung, const Ausschnitt &a);
    void vergiss();

private:
    void merke(const Ausschnitt &a);

    QMap<QString, Empfangsverlauf::Empfangen> m_bereiche;
    QString m_veranstaltung;
    QString m_bereitstellung;
};

} // namespace tz
