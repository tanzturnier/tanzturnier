// Dialog „WDSF: Offizielle, Startliste und Ergebnisse übernehmen …“ im Menü
// „Turnier“: holt zu einem bestehenden Turnier die Offiziellen, die Startliste
// und auf Wunsch die schon gewerteten Runden des Wettbewerbs bei der WDSF
// (Wechsel der Software mitten im Turnier), zeigt, was sich ändern würde, und übernimmt es
// erst auf Knopfdruck (docs/schnittstelle-wdsf.md Abschnitt 7). Nur lesend.
#pragma once

#include "wdsf/wdsfimport.h"

#include <QDialog>
#include <QTime>

class QFormLayout;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

namespace tz {

// Bericht einer Übernahme als Text für Vorschau und Meldung.
QString wdsfUebernahmeText(const WdsfImportbericht &b, const WdsfUebernahme &was, bool mitHinweisen = true);

// Ein Satz zu den übernommenen Runden (auch für „Veranstaltung angelegt“).
QString wdsfErgebnisText(const WdsfImportbericht &b);

// Zeigt das Ergebnis einer Übernahme: die Zusammenfassung, darunter die
// Hinweise in einem Feld mit Rollbalken, damit auch ein langer Bericht auf
// den Bildschirm passt und sich schließen lässt.
void zeigeWdsfBericht(QWidget *eltern, const QString &titel, const QString &zusammenfassung, const QStringList &hinweise);

class WdsfTurnierDialog : public QDialog {
    Q_OBJECT
public:
    // `v` muss den Dialog überleben; gelesen wird nur, die Vorschau rechnet auf einer Kopie.
    // `nurOffizielle`: „Offizielle herunterladen“, nur sie sind angekreuzt.
    WdsfTurnierDialog(const QString &token, const Veranstaltung &v, int turnierId, QWidget *eltern = nullptr, bool nurOffizielle = false);

    // Nach accept(): die geladenen Daten, auf den aktuellen Stand anzuwenden.
    const WdsfWettbewerbsdaten &daten() const { return m_daten; }
    WdsfUebernahme auswahl() const;
    QString kuerzel(const QString &land) const; // Ländername der WDSF → Kürzel des Programms

    // Für den Selbsttest
    void setzeBasis(const QUrl &basis) { m_client.setzeBasis(basis); }
    WdsfClient &client() { return m_client; }
    QLineEdit *nummernfeld() const { return m_nummer; }
    QComboBox *wettbewerbsliste() const { return m_liste; }
    QPushButton *abrufKnopf() const { return m_abrufen; }
    QPushButton *uebernehmKnopf() const { return m_uebernehmen; }
    QCheckBox *offizielleWahl() const { return m_offizielle; }
    QCheckBox *startlisteWahl() const { return m_startliste; }
    QCheckBox *ergebnisseWahl() const { return m_ergebnisse; }
    QCheckBox *ersetzenWahl() const { return m_ersetzen; }
    QPlainTextEdit *vorschau() const { return m_vorschau; }
    QLabel *meldung() const { return m_meldung; }
    void zeigeTreffer(const QList<WdsfWettbewerb> &l, bool gruppePasst, const QString &ort, const QDate &tag);
    void sucheWettbewerbe(); // Wettbewerbe am Tag des Turniers in die Liste

    void reject() override;

private:
    QFormLayout *baueFormular(const Turnier *t, bool nurOffizielle);
    void verbindeLader();
    const Turnier *turnier() const;
    void rufeAb();
    void aktualisiere();
    void zeige(const QString &text, bool fehler = false);

    const Veranstaltung &m_v;
    int m_turnierId;
    WdsfClient m_client;
    WdsfVeranstaltungslader m_lader;
    WdsfWettbewerbsdaten m_daten;
    QHash<QString, QString> m_kuerzel;
    bool m_laedt = false, m_geladen = false;
    int m_lauf = 0;

    QLineEdit *m_nummer;
    QComboBox *m_liste;
    QCheckBox *m_offizielle, *m_startliste, *m_ergebnisse, *m_ersetzen;
    QPushButton *m_abrufen, *m_uebernehmen;
    QProgressBar *m_fortschritt;
    QPlainTextEdit *m_vorschau;
    QLabel *m_meldung;
};

// Dialog „WDSF-Daten aktualisieren“: holt für alle Turniere der Veranstaltung,
// die eine Wettbewerbsnummer der WDSF tragen, den aktuellen Stand (Offizielle,
// Startliste, Runden mit Wertungen), zeigt je Turnier, was sich ändert, und
// übernimmt auf Knopfdruck. Beliebig oft wiederholbar; der Abruf beginnt beim
// Öffnen. Nur lesend.
class WdsfAktualisierenDialog : public QDialog {
    Q_OBJECT
public:
    struct Posten {
        int turnierId = 0;
        WdsfWettbewerbsdaten daten;
    };
    WdsfAktualisierenDialog(const QString &token, const Veranstaltung &v, QWidget *eltern = nullptr);

    // Turniere der Veranstaltung mit Wettbewerbsnummer der WDSF (Index in v.turniere).
    static std::vector<int> wdsfTurniere(const Veranstaltung &v);

    const QList<Posten> &posten() const { return m_posten; } // nach accept()
    WdsfUebernahme auswahl() const;
    QString kuerzel(const QString &land) const;

    // Für den Selbsttest
    void setzeBasis(const QUrl &basis) { m_client.setzeBasis(basis); }
    QPushButton *abrufKnopf() const { return m_abrufen; }
    QPushButton *uebernehmKnopf() const { return m_uebernehmen; }
    QPlainTextEdit *vorschau() const { return m_vorschau; }
    QLabel *meldung() const { return m_meldung; }
    QCheckBox *ergebnisseWahl() const { return m_ergebnisse; }
    QCheckBox *abweichendeWahl() const { return m_abweichende; }
    WdsfClient &client() { return m_client; }

    void reject() override;

private:
    void verbindeLader();
    void rufeAb();
    void aktualisiere();
    void uebernimm();
    void zeigeVorschau();
    void zeige(const QString &text, bool fehler = false);

    const Veranstaltung &m_v;
    WdsfClient m_client;
    WdsfVeranstaltungslader m_lader;
    WdsfVeranstaltungsdaten m_daten; // zuletzt abgerufen
    QTime m_abgerufen;
    QList<Posten> m_posten;
    QHash<QString, QString> m_kuerzel;
    bool m_laedt = false, m_geladen = false;
    int m_inDeutschland = 0;  // abgerufene Turniere in Deutschland, die nicht aus der ESV stammen
    bool m_ohneEsv = false;   // für sie bestätigt

    QListWidget *m_liste;
    QCheckBox *m_ergebnisse, *m_ersetzen, *m_abweichende;
    QPushButton *m_abrufen, *m_uebernehmen;
    QProgressBar *m_fortschritt;
    QPlainTextEdit *m_vorschau;
    QLabel *m_meldung;
};

} // namespace tz
