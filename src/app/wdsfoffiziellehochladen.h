// Dialog „WDSF: Offizielle hochladen …“ im Menü „Turnier“: ruft ab, wen die WDSF
// zum Wettbewerb schon führt, zeigt, wer fehlt, und meldet die Fehlenden erst nach
// Bestätigung (docs/schnittstelle-wdsf.md Abschnitt 7, „Offizielle hochladen“).
// Nach jedem Lauf wird neu abgerufen, damit niemand zweimal gemeldet wird. Wie beim
// Hochladen der Ergebnisse braucht es eine Programmlizenz mit dem Modul WDSF.
#pragma once

#include "wdsf/wdsfoffizielle.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

namespace tz {

class WdsfOffizielleHochladenDialog : public QDialog {
    Q_OBJECT
public:
    // `v` muss den Dialog überleben; gelesen wird nur. Der Abruf beginnt beim Öffnen.
    WdsfOffizielleHochladenDialog(const QString &token, const Veranstaltung &v, int turnierId, QWidget *eltern = nullptr);

    // Läuft gerade ein Lauf, hält Schließen ihn an; der Dialog bleibt, bis die laufende Anfrage beantwortet ist.
    void reject() override;

    // Nach dem Schließen: am Turnier festzuhalten (uebernimmWdsfKennungen). Leer, wenn nichts gesendet wurde.
    int wettbewerb() const { return m_wettbewerb; }
    std::vector<WdsfOffizielleneintrag> kennungen() const;

    // Für den Selbsttest
    void setzeBasis(const QUrl &basis) { m_client.setzeBasis(basis); }
    WdsfClient &client() { return m_client; }
    const WdsfOffiziellenplan &plan() const { return m_plan; }
    const WdsfOffiziellenergebnis &ergebnis() const { return m_ergebnis; }
    bool laeuft() const { return m_melder.laeuft(); }
    bool laedt() const { return m_laedt; }
    QPlainTextEdit *vorschau() const { return m_vorschau; }
    QCheckBox *bestaetigung() const { return m_bestaetigung; }
    QPushButton *sendeKnopf() const { return m_senden; }
    QPushButton *abrufKnopf() const { return m_abrufen; }
    QLabel *zielzeile() const { return m_ziel; }
    QLabel *meldung() const { return m_meldung; }

private:
    const Turnier *turnier() const;
    void rufeAb();
    void gescheitert(const WdsfFehler &f);
    void zeigePlan();
    void aktualisiere();
    void sende();
    void fertig(const WdsfOffiziellenergebnis &e);
    void zeige(const QString &text, bool fehler = false);

    const Veranstaltung &m_v;
    int m_turnierId, m_wettbewerb = 0;
    WdsfClient m_client;
    WdsfOffiziellenmelder m_melder;
    WdsfOffiziellenplan m_plan;
    WdsfOffiziellenergebnis m_ergebnis;
    std::vector<WdsfOffizielleneintrag> m_gesendet; // aller Läufe
    QString m_bericht; // des letzten Laufs, bleibt über den Abruf danach stehen
    bool m_laedt = false, m_geladen = false;
    int m_lauf = 0;

    QLabel *m_ziel, *m_meldung;
    QPlainTextEdit *m_vorschau;
    QCheckBox *m_bestaetigung;
    QProgressBar *m_balken;
    QPushButton *m_abrufen, *m_senden, *m_schliessen;
};

} // namespace tz
