// Dialog „Listen drucken“: dreistufige Auswahl Turnier → Runde → Listen.
//
// Die Auswahl-Logik steckt in `Druckauswahl` (ohne Widgets, auch für den
// Selbsttest); der Dialog zeigt sie nur an. Erster Eintrag der Turnierliste
// ist die Veranstaltung mit den veranstaltungsweiten Listen, erster Eintrag
// der Runden „Turnier gesamt“ mit den Turnierlisten. Listen, die beim Turnier
// grundsätzlich nie vorkommen, sind ausgeblendet; noch nicht verfügbare sind
// ausgegraut, der Grund steht unter dem Namen. Jede Liste hat einen eigenen Knopf
// „Vorschau …“; mit den Haken gehen mehrere zusammen in eine Vorschau. Der einzige Ausgang ist die Vorschau
// (dort Drucken und Als PDF speichern, dort auch das Format hoch/quer).
#pragma once

#include "druck/druck.h"

#include <functional>
#include <memory>
#include <QDialog>
#include <QList>
#include <QSet>

class QComboBox;
class QListWidget;
class QTableWidget;
class QPushButton;
class QLabel;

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

class DruckDialog : public QDialog {
    Q_OBJECT
public:
    DruckDialog(const Veranstaltung &v, int turnier, int runde, const QString &ordner, QWidget *eltern = nullptr);

    Druckauswahl &auswahl() { return m_auswahl; }
    // Anzeige nach Änderungen an der Veranstaltung neu aufbauen (Auswahl bleibt).
    void aktualisiere();
    // Wie der Knopf „Angehakte zusammen …“.
    void vorschau();

    QListWidget *turnierListe() const { return m_turniere; }
    QListWidget *rundenListe() const { return m_runden; }
    QTableWidget *listenListe() const { return m_listen; }
    QPushButton *vorschauKnopf() const { return m_vorschau; }
    QPushButton *listenKnopf(Liste liste) const; // Knopf „Vorschau …“ in der Zeile, nullptr: nicht im Angebot
    QComboBox *spracheAuswahl() const { return m_sprache; }
    QComboBox *siegerehrungAuswahl() const { return m_siegerehrung; }

    // Wird gerufen, sobald eine Liste eines Turniers fehlerfrei in die Vorschau geht
    // (Merker „Turnierbericht/Ergebnisliste erstellt“ der Abschlussliste, Hauptfenster).
    void setzeGedrucktMelder(std::function<void(Liste, int)> melder) { m_gedruckt = std::move(melder); }

private:
    void fuelleTurniere();
    void fuelleRunden();
    void fuelleListen();
    void richteZeilenEin(); // Zeilenhöhe nach Text und Knopf, mit Luft
    void zeigeEine(Liste liste);

    const Veranstaltung &m_v;
    std::function<void(Liste, int)> m_gedruckt;
    Druckauswahl m_auswahl;
    QString m_ordner;
    bool m_fuellt = false;
    QListWidget *m_turniere, *m_runden;
    QTableWidget *m_listen; // Spalte 0 Haken und Name, Spalte 1 Knopf „Vorschau …“
    QComboBox *m_zettelJeBlatt, *m_sprache, *m_siegerehrung, *m_reihenfolge;
    QLabel *m_hinweis;
    QPushButton *m_vorschau;
};

} // namespace tz
