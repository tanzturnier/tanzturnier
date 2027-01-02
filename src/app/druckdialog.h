// Dialog „Listen drucken“: dreistufige Auswahl Turnier → Runde → Listen.
//
// Die Auswahl-Logik steckt in `Druckauswahl` (druckauswahl.h, ohne Widgets, auch für den
// Selbsttest); der Dialog zeigt sie nur an. Erster Eintrag der Turnierliste
// ist die Veranstaltung mit den veranstaltungsweiten Listen, erster Eintrag
// der Runden „Turnier gesamt“ mit den Turnierlisten. Listen, die beim Turnier
// grundsätzlich nie vorkommen, sind ausgeblendet; noch nicht verfügbare sind
// ausgegraut, der Grund steht unter dem Namen. Jede Liste hat einen eigenen Knopf
// „Vorschau …“; mit den Haken gehen mehrere zusammen in eine Vorschau. Der einzige Ausgang ist die Vorschau
// (dort Drucken und Als PDF speichern, dort auch das Format hoch/quer).
#pragma once

#include "druckauswahl.h"

#include <functional>
#include <QDialog>

class QComboBox;
class QListWidget;
class QTableWidget;
class QPushButton;
class QLabel;
class QVBoxLayout;

namespace tz {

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
    void baueSpalten(QVBoxLayout *layout);
    void baueFormat(QVBoxLayout *layout);
    void verbindeAuswahl();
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
