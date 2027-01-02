// Dreistufige Auswahl Turnier → Runde → Listen hinter dem Dialog „Listen drucken“ und der Unterlagenliste der Ablaufseite, ohne Widgets.
#pragma once

#include "druck/druck.h"

#include <functional>
#include <memory>
#include <QList>
#include <QSet>

namespace tz {

class Druckauswahl {
public:
    explicit Druckauswahl(const Veranstaltung &v) : m_v(&v) {}

    // turnier = -1: Veranstaltung; runde = -1: Turnier gesamt.
    void waehle(int turnier, int runde);
    int turnier() const { return m_turnier; }
    int runde() const { return m_runde; }
    Ebene ebene() const;
    // Listen der gewählten Ebene, ohne die beim Turnier grundsätzlich nicht
    // vorkommenden (siehe vorgesehen()).
    QList<Liste> angebot() const;
    // false: Liste kommt bei diesem Turnier nach Wertungsverfahren/Regelwerk nie
    // vor und wird ausgeblendet (AJS-Listen ohne AJS, Stichrunden-Listen, wenn das
    // Regelwerk keine vorsieht oder sie nach der ausgewerteten Endrunde nicht mehr
    // anfallen kann). Listen mit vorhandenen Daten sind immer vorgesehen.
    bool vorgesehen(Liste liste) const;
    QString grund(Liste liste) const;          // leer = verfügbar
    bool verfuegbar(Liste liste) const { return grund(liste).isEmpty(); }

    void setzeHaken(Liste liste, bool an);
    bool haken(Liste liste) const { return m_haken.contains(static_cast<int>(liste)); }
    QList<Liste> gewaehlt() const;             // angehakt und verfügbar, in Katalogreihenfolge
    void setzeAusrichtung(Ausrichtung a) { m_ausrichtung = a; }
    Ausrichtung ausrichtung() const { return m_ausrichtung; }
    void setzeZettelJeBlatt(int n) { m_zettelJeBlatt = n; }
    int zettelJeBlatt() const { return m_zettelJeBlatt; }
    // Sprache der Ausdrucke; Vorgabe Deutsch, der Dialog setzt die gespeicherte.
    void setzeSprache(DruckSprache s) { m_sprache = s; }
    DruckSprache sprache() const { return m_sprache; }
    // Siegerehrungsliste: false vom letzten Endrundenplatz zu Platz 1 (Vorgabe), true ab Platz 1.
    void setzeSiegerehrungAbPlatzEins(bool an) { m_siegerehrungAbPlatzEins = an; }
    void setzeNachGruppen(bool an) { m_nachGruppen = an; }
    bool siegerehrungAbPlatzEins() const { return m_siegerehrungAbPlatzEins; }

    // Quelle für Liste::DigiAbgleich (Turnierindex); ohne sie gilt: keine Digi-Daten auf diesem Rechner.
    void setzeDigidaten(std::function<std::shared_ptr<const DigiVergleichsdaten>(int)> quelle) { m_digidaten = std::move(quelle); }

    Druckauftrag auftrag(Liste liste) const;
    // Dokumente der gewählten Listen (ein Druckauftrag). Leer + Fehler, wenn nichts gewählt.
    QList<Dokument> dokumente(QString *fehler = nullptr) const;

private:
    const Veranstaltung *m_v;
    int m_turnier = -1;
    int m_runde = -1;
    QSet<int> m_haken;
    Ausrichtung m_ausrichtung = Ausrichtung::Vorgabe;
    int m_zettelJeBlatt = 1;
    DruckSprache m_sprache = DruckSprache::Deutsch;
    bool m_siegerehrungAbPlatzEins = false;
    bool m_nachGruppen = false;
    std::function<std::shared_ptr<const DigiVergleichsdaten>(int)> m_digidaten;
};

} // namespace tz
