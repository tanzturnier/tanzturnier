// Eigenes Fenster für die Durchführung eines Turniers (Startliste, Runden,
// Ergebnis). Mehrere Fenster arbeiten gleichzeitig auf derselben
// Veranstaltung im Speicher des Hauptfensters; das Fenster merkt sich sein
// Turnier über die ID, damit Umsortieren es nicht vertauscht.
#pragma once

#include "ablaufseite.h"
#include "runden.h"
#include "seiten.h"

#include <QWidget>
#include <QPointer>

class QTabWidget;
class QLabel;
class QPushButton;

namespace tz {

class Netzbetrieb;

class TurnierFenster : public QWidget {
    Q_OBJECT
public:
    // `kontext` gehört dem Fenster; `v` ist die Veranstaltung des Hauptfensters.
    TurnierFenster(const Kontext &kontext, int turnierId, QWidget *eltern = nullptr);

    int turnierId() const { return m_id; }
    // Index des Turniers in der Veranstaltung oder -1 (gelöscht).
    int turnierIndex() const;
    // Lädt die gezeigte Seite neu (nach Änderungen anderswo). false, wenn das
    // Turnier nicht mehr existiert.
    bool aktualisiere();
    QString titel() const;
    void aktualisiereStand();
    void verbindeNetz(); // auch später, wenn der Netzbetrieb erst nach dem Öffnen beginnt
    QString standText() const; // „● läuft · VR: 36“ (Feld mit Eigenschaft „zustand“)
    // Wählt einen der Arbeitsreiter: 0 Ablauf, 1 Startliste, 2 Runden,
    // 3 Ergebnis, 4 Digis.
    void waehleReiter(int index);

    QTabWidget *reiter() const { return m_reiter; }
    AblaufSeite *ablauf() const { return m_ablauf; }
    StartlisteSeite *startliste() const { return m_startliste; }
    RundenSeite *runden() const { return m_runden; }
    ErgebnisSeite *ergebnis() const { return m_ergebnis; }
    QPushButton *druckKnopf() const { return m_drucken; }
    QPushButton *tabletKnopf() const { return m_tablet; }
    QLabel *standFeld() const { return m_stand; }

signals:
    void geschlossen(TurnierFenster *f);
    void geaendert(TurnierFenster *f); // Modell in diesem Fenster bearbeitet

protected:
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    void zeigeReiter();
    void setzeBearbeiten(bool erlaubt, const QString &inhaber = {});
    Kontext m_k;
    int m_id;
    QLabel *m_stand;
    QString m_standText; // vollständiger Stand (die Plakette kürzt ihn im Reiter „Ablauf“)
    QLabel *m_sperrHinweis;
    QTabWidget *m_reiter;
    AblaufSeite *m_ablauf;
    StartlisteSeite *m_startliste;
    RundenSeite *m_runden;
    ErgebnisSeite *m_ergebnis;
    QPushButton *m_drucken;
    QPushButton *m_tablet;
    QPushButton *m_sperrErneut;
    QPointer<Netzbetrieb> m_netzbetrieb;
    QString m_sperrInhaber;
    void fordereAn();
    void zeigeNurAnsicht(const QString &text);
    bool m_anfrageOffen = false; // Antwort auf „Bearbeiten“ steht aus
    bool m_hatte = false;        // dieses Fenster durfte zuletzt bearbeiten
    bool m_nurWeilAus = false;   // Antrag aus „Nur Ansicht“, weil das Netz gerade aus ist
    bool m_bearbeiten = true;    // Felder sind frei (ohne Netz immer)
    QPointer<QWidget> m_fokusVorher;
    bool m_schliesst = false;
};

} // namespace tz
