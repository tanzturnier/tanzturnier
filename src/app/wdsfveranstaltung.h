// Dialog „Aus der WDSF-Datenbank …“ der Veranstaltungsauswahl: eine
// Veranstaltung der WDSF suchen, Wettbewerbe wählen und daraus eine neue
// Veranstaltung bauen (docs/schnittstelle-wdsf.md Abschnitt 7). Nur lesend.
#pragma once

#include "wdsf/wdsfimport.h"

#include <QDialog>

class QDateEdit;
class QCheckBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QTreeWidget;
class QVBoxLayout;

namespace tz {

class WdsfVeranstaltungDialog : public QDialog {
    Q_OBJECT
public:
    explicit WdsfVeranstaltungDialog(const QString &token, QWidget *eltern = nullptr);

    // Nach accept(): die fertige Veranstaltung (ohne Kennung, ungespeichert).
    const Veranstaltung &veranstaltung() const { return m_veranstaltung; }
    const WdsfImportbericht &bericht() const { return m_bericht; }

    // Für den Selbsttest
    void setzeBasis(const QUrl &basis) { m_client.setzeBasis(basis); }
    void setzeZeitraum(const QDate &von, const QDate &bis) const;
    WdsfClient &client() { return m_client; }
    QPushButton *suchKnopf() const { return m_suchen; }
    QPushButton *anlegeKnopf() const { return m_anlegen; }
    QTableWidget *gruppenliste() const { return m_gruppen; }
    QTreeWidget *wettbewerbsliste() const { return m_wettbewerbe; }
    QLineEdit *titelfeld() const { return m_titel; }
    QCheckBox *ergebnisseWahl() const { return m_ergebnisse; }
    QLineEdit *ortfeld() const { return m_ort; }
    QLabel *meldung() const { return m_meldung; }
    static bool ohneEsv(const QList<WdsfWettbewerb> &l); // mindestens ein Wettbewerb in Deutschland

    void reject() override; // bricht laufende Abrufe ab

private:
    void baueSuche(QVBoxLayout *layout);
    void baueListen(QVBoxLayout *layout);
    QDialogButtonBox *baueAngaben(QVBoxLayout *layout);
    void verbinde(QDialogButtonBox *knoepfe);
    void zeigeWettbewerbe(const QList<WdsfWettbewerb> &l);
    void zeigeTreffer(const QList<WdsfGruppe> &treffer);
    void suche();
    void gruppeGewaehlt();
    void lade();
    void aktualisiere();
    void zeige(const QString &text, bool fehler = false);
    QList<WdsfWettbewerb> gewaehlt() const;

    WdsfClient m_client;
    WdsfVeranstaltungslader m_lader;
    QList<WdsfGruppe> m_treffer;
    QList<WdsfWettbewerb> m_liste;
    QHash<QString, QString> m_kuerzel; // Ländername klein → Kürzel
    Veranstaltung m_veranstaltung;
    WdsfImportbericht m_bericht;
    bool m_laedt = false;
    int m_suchlauf = 0;

    QDateEdit *m_von, *m_bis;
    QLineEdit *m_ort, *m_titel;
    QCheckBox *m_ergebnisse;
    QPushButton *m_suchen, *m_anlegen;
    QTableWidget *m_gruppen;
    QTreeWidget *m_wettbewerbe;
    QProgressBar *m_fortschritt;
    QLabel *m_meldung;
};

} // namespace tz
