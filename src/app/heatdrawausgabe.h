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
    struct Wahl {
        bool an = false, test = false, offizielle = false;
        bool operator==(const Wahl &) const = default;
    };
    Wahl wahl() const; // `an`: von hier
    // Ändert die Veranstaltung (geaendert()). Ein anderes Testkennzeichen ergibt eine neue Kennung; was unter der alten
    // von hier aus gesendet wurde, wird beim Dienst zurückgezogen, auch noch nach einem Neustart.
    void schalte(const Wahl &w);
    void schalte(bool an)
    {
        Wahl w = wahl();
        w.an = an;
        schalte(w);
    }

    // Senden ist die Vorgabe, solange niemand entschieden hat. Nur das normal gestartete Programm schaltet sie ein, nie
    // Selbsttest, Demo oder Prüfstände.
    void setzeVorgabe(bool an) { m_vorgabe = an; }
    bool vorgabeGilt() const; // noch nicht entschieden, hier möglich und nicht vorbei
    void bearbeitet();        // wie aenderung(), dazu greift die Vorgabe; bloßes Öffnen zählt nicht

    void aenderung();        // der Stand könnte neu sein; gesendet wird kurz darauf
    void schliesseAb(int ms = 3000); // vor dem Schließen: Anstehendes noch hinaus, höchstens so lange

    HeatdrawSender &sender() { return m_sender; }
    void setzeOrdner(const QString &o) { m_ordner = o; } // Tests: Ablage der Versionen
    void setzeRuhe(int ms) { m_ruhe.setInterval(ms); }   // Tests

signals:
    void vorgabeGreift(); // ab jetzt wird gesendet, ohne dass jemand eingeschaltet hat
    void geaendert(); // die Veranstaltung hat eine andere Kennung oder Schalterstellung
    void standGeaendert();

private:
    void sende();
    bool beginne(); // false: hier ist nichts zu senden
    void neueKennung();
    void kennzeichenFest();
    void merkeRueckzug(const std::string &eventId);
    void raeumeAuf();
    void zurueckgezogen(const QString &eventId, bool weg, int warteSekunden);
    QString standDatei(const std::string &eventId) const;
    void sichere(const HeatdrawStand &s) const;

    Veranstaltung &m_v;
    HeatdrawSender m_sender;
    QTimer m_ruhe, m_takt, m_aufraeumen;
    std::function<bool()> m_erlaubt;
    QString m_datei, m_ordner;
    std::string m_laufend; // eventId, für die der Sender läuft
    bool m_neuVergeben = false, m_vorgabe = false, m_vorgabeFaellig = false;
};

} // namespace tz
