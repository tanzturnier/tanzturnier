// „Errechnete Kombination“ (TSO F I 6.8.3.2, kern/errechnetekombination.h): aus
// einem Standard- und einem Lateinturnier das Ergebnis der Kombination. Gespeichert
// wird nur die Verknüpfung; die Tabelle wird bei jeder Anzeige neu gerechnet.
// Geöffnet über fuehreAus() (druckoptionen.h), damit der Selbsttest ersetzen kann.
#pragma once

#include "seiten.h"

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;
class QVBoxLayout;

namespace tz {

class KombinationsDialog : public QDialog {
    Q_OBJECT
public:
    explicit KombinationsDialog(Kontext &k, QWidget *eltern = nullptr);

    // Ohne Rückfrage (Knöpfe rufen sie; auch Selbsttest).
    bool legeAn();       // die gewählten beiden Turniere
    void entferne();     // die gewählte Kombination
    int gewaehlt() const; // ID, 0 = keine
    // Für den Selbsttest
    QListWidget *liste() const { return m_liste; }
    QComboBox *vorschlag() const { return m_vorschlag; }
    QComboBox *standard() const { return m_standard; }
    QComboBox *latein() const { return m_latein; }
    QLineEdit *titel() const { return m_titel; }
    QTableWidget *tabelle() const { return m_tabelle; }
    QLabel *stand() const { return m_stand; }
    QPushButton *anlegen() const { return m_anlegen; }
    QPushButton *drucken() const { return m_drucken; }
    QPushButton *siegerehrung() const { return m_siegerehrung; }
    QPushButton *urkunden() const { return m_urkunden; }

private:
    void baueNeu(QVBoxLayout *l);
    void baueErgebnis(QVBoxLayout *l);
    QPushButton *baueKnoepfe(QVBoxLayout *l); // liefert „Schließen“
    void verbinde(const QPushButton *zu);
    void fuelleListe(int auswahl);
    void fuelleAuswahl();
    void zeige();
    void aktualisiereAnlegen();
    void druckeListe(bool siegerehrung);
    void druckeUrkunden();
    Kontext &m_k;
    QListWidget *m_liste;
    QComboBox *m_vorschlag, *m_standard, *m_latein;
    QPushButton *m_anlegen, *m_entfernen, *m_drucken, *m_siegerehrung, *m_urkunden;
    QLabel *m_anlegenHinweis, *m_stand, *m_titelText;
    QLineEdit *m_titel;
    QTableWidget *m_tabelle;
};

} // namespace tz
