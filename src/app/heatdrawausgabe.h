// Senden an HeatDraw aus dem laufenden Programm (docs/heatdraw.md): Schalter, Kennung, Versionsstand und Auslöser.
// Gesendet wird von einer Stelle: vom Hauptrechner, und dort nur aus der Datei, in der es eingeschaltet wurde. Eine
// Sicherung oder Kopie, die jemand zu Hause öffnet, ersetzt so nicht den Stand des laufenden Turniers.
#pragma once

#include "heatdraw/heatdrawsender.h"
#include "kern/modell.h"

#include <QObject>
#include <QTimer>

#include <functional>

namespace tz {

class HeatdrawAusgabe : public QObject {
    Q_OBJECT
public:
    enum class Schalter { Aus, AndereStelle, An }; // AndereStelle: eingeschaltet, aber an einem anderen Rechner oder in einer anderen Datei

    // `v` muss länger leben als dieses Objekt.
    explicit HeatdrawAusgabe(Veranstaltung &v, QObject *eltern = nullptr);

    void setzeDatei(const QString &pfad) { m_datei = pfad; }
    void setzeErlaubnis(std::function<bool()> f) { m_erlaubt = std::move(f); } // nur der Hauptrechner sendet
    bool erlaubt() const { return !m_erlaubt || m_erlaubt(); }

    Schalter schalter() const;
    void schalte(bool an); // ändert die Veranstaltung (geaendert())

    void aenderung();        // der Stand könnte neu sein; gesendet wird kurz darauf
    void schliesseAb(int ms = 3000); // vor dem Schließen: Anstehendes noch hinaus, höchstens so lange

    HeatdrawSender &sender() { return m_sender; }
    void setzeOrdner(const QString &o) { m_ordner = o; } // Tests: Ablage der Versionen
    void setzeRuhe(int ms) { m_ruhe.setInterval(ms); }   // Tests

signals:
    void geaendert(); // die Veranstaltung hat eine andere Kennung oder Schalterstellung
    void standGeaendert();

private:
    void sende();
    bool beginne(); // false: hier ist nichts zu senden
    void neueKennung();
    QString standDatei() const;
    void sichere(const HeatdrawStand &s) const;

    Veranstaltung &m_v;
    HeatdrawSender m_sender;
    QTimer m_ruhe, m_takt;
    std::function<bool()> m_erlaubt;
    QString m_datei, m_ordner;
    std::string m_laufend; // eventId, für die der Sender läuft
    bool m_neuVergeben = false;
};

} // namespace tz
