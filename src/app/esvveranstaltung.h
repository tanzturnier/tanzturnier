// Dialog „Aus der ESV …“ der Veranstaltungsauswahl: eine Veranstaltung des
// Vereins bei der ESV wählen, Turniere ankreuzen und daraus eine neue
// Veranstaltung bauen (docs/schnittstelle-esv.md Abschnitt 9). Nur lesend.
#pragma once

#include "esv/esvimport.h"

#include <QDialog>

class QDialogButtonBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTreeWidget;
class QVBoxLayout;

namespace tz {

class EsvVeranstaltungDialog : public QDialog {
    Q_OBJECT
public:
    // Der Client wird aus dem gespeicherten Zugang eingerichtet (richteEsvEin).
    explicit EsvVeranstaltungDialog(QWidget *eltern = nullptr);

    // Nach accept(): die fertige Veranstaltung (ohne Kennung, ungespeichert).
    const Veranstaltung &veranstaltung() const { return m_veranstaltung; }
    const EsvImportbericht &bericht() const { return m_bericht; }

    // Für den Selbsttest
    QPushButton *ladeKnopf() const { return m_laden; }
    QPushButton *anlegeKnopf() const { return m_anlegen; }
    QTableWidget *veranstaltungsliste() const { return m_tabelle; }
    QTreeWidget *turnierliste() const { return m_turniere; }
    QLabel *meldung() const { return m_meldung; }

    void reject() override; // bricht laufende Abrufe ab

private:
    void baueListen(QVBoxLayout *layout);
    void verbinde(QDialogButtonBox *knoepfe);
    void zeigeListe(const QList<EsvVeranstaltungKurz> &l);
    void zeigeTurniere(const EsvVeranstaltungsdaten &daten);
    void ladeListe();
    void gewaehlt();
    void aktualisiere();
    void zeige(const QString &text, bool fehler = false);
    QList<int> angekreuzt() const;

    EsvClient m_client;
    EsvVeranstaltungslader m_lader;
    QList<EsvVeranstaltungKurz> m_liste;
    EsvVeranstaltungsdaten m_daten;
    bool m_datenDa = false, m_laedt = false;
    Veranstaltung m_veranstaltung;
    EsvImportbericht m_bericht;

    QPushButton *m_laden, *m_anlegen;
    QTableWidget *m_tabelle;
    QTreeWidget *m_turniere;
    QLabel *m_meldung;
};

// „Startliste aus der ESV aktualisieren …“ (additiv 2026-12-26): lädt die Startliste der offenen
// Veranstaltung noch einmal und zeigt vor dem Übernehmen, was sich ändert. Geschrieben wird
// erst durch den Aufrufer, in den Stand von dann.
class EsvStartlisteDialog : public QDialog {
    Q_OBJECT
public:
    explicit EsvStartlisteDialog(const Veranstaltung &v, QWidget *eltern = nullptr);

    const EsvVeranstaltungsdaten &daten() const { return m_daten; }

    // Für den Selbsttest
    QPushButton *uebernehmenKnopf() const { return m_uebernehmen; }
    QLabel *meldung() const { return m_meldung; }

    void reject() override;

private:
    void lade();

    const Veranstaltung &m_veranstaltung;
    EsvClient m_client;
    EsvVeranstaltungslader m_lader;
    EsvVeranstaltungsdaten m_daten;
    QPushButton *m_laden, *m_uebernehmen;
    QLabel *m_meldung;
    QPlainTextEdit *m_hinweise;
};

// Ein Satz zu dem, was ein Abgleich geändert hat (oder ändern würde).
QString esvAbgleichText(const EsvAbgleichbericht &b);

} // namespace tz
