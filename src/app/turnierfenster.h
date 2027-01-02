// Eigenes Fenster für die Durchführung eines Turniers (Startliste, Runden,
// Ergebnis). Mehrere Fenster arbeiten gleichzeitig auf derselben
// Veranstaltung im Speicher des Hauptfensters; das Fenster merkt sich sein
// Turnier über die ID, damit Umsortieren es nicht vertauscht.
#pragma once

#include "ablaufseite.h"
#include "runden.h"
#include "seiten.h"
#include "kern/zeitplan.h"

#include <QWidget>
#include <QPointer>

#include <vector>

class QTabWidget;
class QLabel;
class QPushButton;

namespace tz {

class DigiSeite;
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
    // Wählt einen der Arbeitsbereiche: 0 Ablauf, 1 Startliste, 2 Runden (die
    // zuletzt gezeigte, sonst die letzte angelegte), 3 Ergebnis, 4 Digis. Das ist
    // nicht die Stelle in der Reiterleiste: Dort hat jede Runde ihren Reiter.
    void waehleReiter(int index);

    // Reiter der Runde `runde` (Index in Turnier::runden oder dahinter: geplante Runde).
    void zeigeRunde(int runde);

    QTabWidget *reiter() const { return m_reiter; }
    AblaufSeite *ablauf() const { return m_ablauf; }
    DigiSeite *digis() const { return m_digis; }
    StartlisteSeite *startliste() const { return m_startliste; }
    RundenSeite *runden() const { return m_runden; }
    ErgebnisSeite *ergebnis() const { return m_ergebnis; }
    QPushButton *druckKnopf() const { return m_drucken; }
    QLabel *standFeld() const { return m_stand; }

signals:
    void geschlossen(TurnierFenster *f);
    void geaendert(TurnierFenster *f); // Modell in diesem Fenster bearbeitet

protected:
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    QWidget *baueKopfzeile();
    void zeigeReiter();
    void passeReiterzahlAn(size_t anzahl);
    void beschrifteRundenreiter(const Turnier &t, size_t k, const QString &plan);
    void aktualisiereRundenreiter();
    void folgeRunde(int runde); // RundenSeite hat selbst gewechselt (z. B. nächste Runde angelegt)
    int rundenreiter() const;   // Runde des gewählten Reiters, -1 = kein Rundenreiter
    Seite *aktuelleSeite() const;
    void legeEin(QWidget *reiter, Seite *seite); // Seite in den Reiter umziehen; nullptr = Hinweis der geplanten Runde
    void setzeBearbeiten(bool erlaubt, const QString &inhaber = {});
    Kontext m_k;
    int m_id;
    QLabel *m_stand;
    QString m_standText; // vollständiger Stand (die Plakette kürzt ihn über dem geführten Ablauf)
    QLabel *m_sperrHinweis;
    QTabWidget *m_reiter;
    AblaufSeite *m_ablauf;
    StartlisteSeite *m_startliste;
    RundenSeite *m_runden; // eine Seite für alle Runden, liegt im gewählten Rundenreiter
    std::vector<QWidget *> m_rundenreiter; // stets mindestens einer, ab Stelle kErsteRunde
    std::vector<Rundenstation> m_stationen; // dazu; leer = noch keine Runde
    // m_ablauf hat keinen festen Reiter: Er steht dort, wo das Turnier gerade ist. „Check-in“ und
    // „Abschluss“ sind nur sichtbar, solange er dort steht, dazwischen nimmt ihn der Reiter der Runde auf.
    QWidget *m_checkinreiter, *m_abschlussreiter;
    QWidget *ablaufreiter() const;
    int m_ablaufrunde = -1;   // Runde, an der der Ablauf arbeitet: Ihr Reiter zeigt m_ablauf statt m_runden
    DigiSeite *m_digis; // steht in m_ablauf
    QPushButton *m_digiKnopf;
    ErgebnisSeite *m_ergebnis;
    QPushButton *m_drucken;
    QPushButton *m_sperrErneut;
    QPointer<Netzbetrieb> m_netzbetrieb;
    QString m_sperrInhaber;
    void fordereAn();
    void zeigeNurAnsicht(const QString &text);
    bool amArbeitsplatz() const { return m_k.arbeitsplatz && m_k.arbeitsplatz(); }
    void sperreBeantwortet(int id, bool erteilt, const QString &inhaber);
    void sperrenGeaendert();
    void sperreVerloren(int id, const QString &grund);
    void netzGeaendert();
    void netzGeaendertAmArbeitsplatz();
    void zeigeVerbindung(); // „Ohne Verbindung …“, solange hier weitergewertet wird
    QLabel *m_ohneVerbindung;
    bool m_wartetAufNetz = false; // Arbeitsplatz: anfordern, sobald die Verbindung steht
    bool m_anfrageOffen = false; // Antwort auf „Bearbeiten“ steht aus
    bool m_hatte = false;        // dieses Fenster durfte zuletzt bearbeiten
    bool m_nurWeilAus = false;   // Antrag aus „Nur Ansicht“, weil das Netz gerade aus ist
    bool m_bearbeiten = true;    // Felder sind frei (ohne Netz immer)
    QPointer<QWidget> m_fokusVorher;
    bool m_schliesst = false;
};

} // namespace tz
