// Dialog „WDSF: Ergebnisse hochladen …“ im Menü „Turnier“: zeigt, was an die
// WDSF gesendet würde, und sendet erst, wenn jemand das bestätigt und auf den
// Knopf drückt; dazu braucht es eine Programmlizenz mit dem Modul WDSF (docs/schnittstelle-wdsf.md Abschnitt 7, „Ergebnisse
// hochladen“). Nur hier schaltet das Programm das Schreiben am Client ein, für
// die Dauer eines Laufs.
#pragma once

#include "wdsf/wdsfupload.h"

#include <QDate>
#include <QDialog>

class QCheckBox;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

namespace tz {

class WdsfHochladenDialog : public QDialog {
    Q_OBJECT
public:
    // Der Plan entsteht beim Öffnen; gesendet wird genau, was in der Vorschau steht.
    WdsfHochladenDialog(const QString &token, const Veranstaltung &v, int index, QWidget *eltern = nullptr);

    // Läuft gerade ein Lauf, hält Schließen ihn an; der Dialog bleibt, bis die laufende Anfrage beantwortet ist.
    void reject() override;

    // Für den Selbsttest
    void setzeBasis(const QUrl &basis);
    WdsfClient &client() { return m_client; }
    const WdsfUploadplan &plan() const { return m_plan; }
    const WdsfUploadergebnis &ergebnis() const { return m_ergebnis; }
    bool versucht() const { return m_versucht; } // in diesem Dialog wurde ein Hochladen gestartet
    // Strittige Nummern gingen nicht mit; Teilnehmer, die nur die WDSF führt, sind dort noch offen.
    bool vollstaendig() const { return m_ergebnis.ganz() && m_konflikte.isEmpty() && m_ergebnis.nurBeiDerWdsf.isEmpty(); }
    bool laeuft() const { return m_hochlader.laeuft(); }
    QPlainTextEdit *vorschau() const { return m_vorschau; }
    QCheckBox *bestaetigung() const { return m_bestaetigung; }
    QPushButton *sendeKnopf() const { return m_senden; }
    QLabel *zielzeile() const { return m_ziel; }
    QLabel *meldung() const { return m_meldung; }

private:
    void zeigeZiel();
    void zeigeVorschau();
    void sende();
    void fertig(const WdsfUploadergebnis &e);

    WdsfClient m_client;
    WdsfHochlader m_hochlader;
    WdsfUploadplan m_plan;
    QList<WdsfNummernkonflikt> m_konflikte; // beim Senden gefunden, nicht mehr in m_plan
    QDate m_lizenztag;
    bool m_versucht = false;
    WdsfUploadergebnis m_ergebnis;
    QLabel *m_ziel, *m_meldung;
    QPlainTextEdit *m_vorschau;
    QCheckBox *m_bestaetigung;
    QProgressBar *m_balken;
    QPushButton *m_senden, *m_schliessen;
};

} // namespace tz
