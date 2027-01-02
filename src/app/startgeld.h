// Startgeld in der Oberfläche (2026-12-20): Kassieren im Check-in
// (StartgeldBereich im Paar-Dialog) und die Übersicht „Startgeld“ mit Soll,
// bezahlt und offen je Starter. Die Rechnung steckt in kern/startgeld, die
// Gebühr je Turnier in den Turnierdaten (Reiter „Startgeld“).
//
// Belege (startgeldquittung, startgeldabrechnung in druck/druck.h) gehen wie
// jeder Druck nur in die Vorschau, in der gespeicherten Drucksprache: Knopf
// „Quittung …“ im Bereich (Paar-Dialog im Check-in, Starter-Dialog der
// Übersicht) und in der Übersicht „Quittung …“ und „Abrechnung …“.
//
// Gebucht wird immer über einen Zahlungsweg: am Hauptrechner/Einzelplatz ins
// Modell (Hauptfenster::bucheStartgeld, sofort gespeichert), am Arbeitsplatz
// als Auftrag an den Hauptrechner (Netzbetrieb::zahlungStellen). Keine
// Unterschriftsfelder.
#pragma once

#include "kern/startgeld.h"

#include <QDialog>
#include <QGroupBox>
#include <QPointer>

#include <functional>
#include <optional>
#include <string>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace tz {

// Bucht eine Zahlung oder Rücknahme; false mit Fehlertext.
using Zahlungsweg = std::function<bool(const Zahlung &, QString *fehler)>;

// Wer kassiert: Rechnername (Mehrplatz-Name, sonst Hostname) und Benutzer.
struct Kasse {
    QString rechner;
    QString benutzer;
    // Vorgabe: Hostname und angemeldeter Benutzer des Betriebssystems.
    static Kasse diesesRechners(const QString &rechnerName = {});
};

// Wird Startgeld in der Veranstaltung genutzt (Gebühr in einem Turnier,
// abweichende Gebühr einer Meldung oder schon eine Buchung)?
bool startgeldGenutzt(const Veranstaltung &v);
// Neue Buchung mit eindeutiger Kennung (UUID) und Zeitpunkt `jetzt` (leer = Systemuhr).
Zahlung neueZahlung(int starterId, Cent betrag, Zahlart art, const Kasse &k, const std::string &jetzt = {});

// Stand und Buchungen eines Starters mit „bezahlt buchen“ und „zurücknehmen“.
class StartgeldBereich : public QGroupBox {
    Q_OBJECT
public:
    StartgeldBereich(const Veranstaltung &v, int starterId, QWidget *eltern = nullptr);

    void setzeZahlungsweg(Zahlungsweg w) { m_weg = std::move(w); }
    void setzeKasse(const Kasse &k) { m_kasse = k; }
    void setzeUhr(std::function<std::string()> uhr) { m_uhr = std::move(uhr); }
    // Arbeitsplatz: Buchungen erscheinen erst nach der Bestätigung des Hauptrechners.
    void setzeUeberNetz(bool an) { m_ueberNetz = an; }
    // Turniere (IDs), die der Check-in gerade zeigt. Abgerechnet wird je Starter über alle: Steckt im Soll mehr, steht dabei,
    // woraus es sich zusammensetzt.
    void setzeArbeitsbereich(std::vector<int> turnierIds);
    // Über den offenen Betrag hinaus zu buchen geht nur nach dieser Rückfrage (Vorgabe: Meldungsfenster); true = buchen.
    void setzeRueckfrage(std::function<bool(const QString &text)> f) { m_rueckfrage = std::move(f); }
    // Stand, Buchungen und Betragsfeld (vorbelegt mit dem offenen Betrag).
    void aktualisiere();
    // Nach Änderungen von außen (Netz, anderes Fenster): Stand und Buchungen.
    // Hat sich der offene Betrag geändert, steht es in der Meldung; ein
    // unberührtes Betragsfeld folgt ihm, ein eingetragener Betrag bleibt. Am
    // Arbeitsplatz endet hier das Warten auf die Bestätigung, sobald die Buchung
    // im Stand des Hauptrechners steht.
    void aktualisiereStand();
    // Arbeitsplatz: der Hauptrechner hat die gestellte Buchung abgelehnt; der eingegebene Betrag steht wieder im Feld.
    // `unbestaetigt`: Es ist offen, ob gebucht ist, das Feld bleibt leer.
    void zahlungAbgelehnt(const std::string &kennung, const QString &grund, bool unbestaetigt = false);
    // Arbeitsplatz: eine gestellte Buchung ist noch nicht zurück (Buchen gesperrt).
    bool wartet() const { return !m_wartetAuf.empty(); }

    // Bucht den Betrag aus dem Feld mit der gewählten Zahlart. Danach bleibt das
    // Feld leer: Ein zweites Enter bucht nicht den Rest.
    bool buche(QString *fehler = nullptr);
    // Nimmt die Buchung zurück (Gegenbuchung); `betrag` 0 = alles, was noch offen ist.
    bool nimmZurueck(const std::string &kennung, QString *fehler = nullptr, Cent betrag = 0, const QString &grund = {},
                     std::optional<Zahlart> art = {}); // leer = wie gezahlt
    // Rückfrage des Knopfs: Betrag (höchstens der genannte) und Grund; leer = abgebrochen (Vorgabe: Fenster, dort auch die Zahlart).
    using Ruecknahmefrage = std::function<std::optional<std::pair<Cent, QString>>(Cent hoechstens)>;
    void setzeRuecknahmefrage(Ruecknahmefrage f) { m_ruecknahmefrage = std::move(f); }
    // Quittung des Starters in die Vorschau (nur mit mindestens einer Buchung
    // im Stand; am Arbeitsplatz erst nach der Bestätigung). false mit Grund.
    bool zeigeQuittung(QString *fehler = nullptr);

    QLabel *stand() const { return m_stand; }
    QLabel *anteile() const { return m_anteile; }
    QLineEdit *betragFeld() const { return m_betrag; }
    QComboBox *zahlartWahl() const { return m_zahlart; }
    QPushButton *buchenKnopf() const { return m_buchen; }
    QPushButton *zuruecknehmenKnopf() const { return m_zurueck; }
    QPushButton *quittungKnopf() const { return m_quittung; }
    QTableWidget *buchungen() const { return m_tabelle; }
    QLabel *meldung() const { return m_meldung; }

signals:
    void gebucht();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void nimmGewaehlteZurueck();
    void meldeAenderung(const StartgeldStarter &s);
    void zeigeAnteile(const StartgeldStarter &s);
    void fuelleZahlungen(const std::vector<const Zahlung *> &liste);
    QString buchungshindernis(const std::optional<Cent> &betrag) const;
    QString frageUeberzahlung(const StartgeldStarter &davor, Cent betrag);
    std::string jetzt() const;
    void sperreBisBestaetigt(const std::string &kennung);
    void belegeVor(Cent offen);
    bool betragUnberuehrt() const;
    std::string m_wartetAuf;
    QString m_vorbelegt;          // was das Programm ins Betragsfeld gesetzt hat
    std::optional<Cent> m_offen;  // zuletzt gezeigt; leer = noch nichts zu vergleichen
    Cent m_bezahltErwartet = 0;   // nach der gestellten Buchung (Arbeitsplatz)
    QString m_gestellt;           // Betrag der gestellten Buchung, wie eingegeben; leer bei einer Rücknahme
    bool m_leerNachBuchung = false, m_unbestaetigt = false, m_bucht = false;
    std::function<bool(const QString &)> m_rueckfrage;
    struct Ruecknahmewahl {
        Cent betrag = 0;
        QString grund;
        Zahlart art = Zahlart::Bar; // der Auszahlung
    };
    std::optional<Ruecknahmewahl> frageRuecknahme(Cent hoechstens, Zahlart gezahlt);
    Ruecknahmefrage m_ruecknahmefrage;
    const Veranstaltung &m_v;
    int m_starter;
    Zahlungsweg m_weg;
    Kasse m_kasse;
    std::function<std::string()> m_uhr;
    bool m_ueberNetz = false;
    std::optional<std::vector<int>> m_arbeitsbereich; // leer: nicht im Check-in
    QLabel *m_stand;
    QLabel *m_anteile;
    QLineEdit *m_betrag;
    QComboBox *m_zahlart;
    QPushButton *m_buchen;
    QPushButton *m_zurueck;
    QPushButton *m_quittung;
    QTableWidget *m_tabelle;
    // Objektname der Meldung: "warnung" (rot), "erfolg" (gebucht), "hinweis" (nur übertragen).
    void melde(const QString &text, const char *art = "warnung");
    QLabel *m_meldung;
};

// Gebühren eines Starters je Meldung (Vorgabe/befreit/abweichend) und Kasse.
class StartgeldStarterDialog : public QDialog {
    Q_OBJECT
public:
    StartgeldStarterDialog(Veranstaltung &v, int starterId, std::function<void()> geaendert, bool nurKasse,
                           QWidget *eltern = nullptr);
    ~StartgeldStarterDialog() override;
    StartgeldBereich *kasse() const { return m_kasse; }
    QTableWidget *meldungen() const { return m_tabelle; }
    // Gebühr der Meldung in Zeile `zeile` setzen (Betrag nur bei Abweichend).
    bool setzeGebuehr(int zeile, Gebuehrart art, Cent betrag = 0, QString *fehler = nullptr);

private:
    void fuelle();
    Veranstaltung &m_v;
    int m_starter;
    std::function<void()> m_geaendert;
    bool m_nurKasse;
    QTableWidget *m_tabelle;
    StartgeldBereich *m_kasse;
};

// Übersicht „Startgeld“: Soll/bezahlt/offen je Starter, Filter „nur offene“,
// Summen je Zahlart. Doppelklick öffnet den Starter.
class StartgeldFenster : public QDialog {
    Q_OBJECT
public:
    StartgeldFenster(Veranstaltung &v, std::function<void()> geaendert, QWidget *eltern = nullptr);

    void setzeZahlungsweg(Zahlungsweg w) { m_weg = std::move(w); }
    void setzeKasse(const Kasse &k) { m_kasse = k; }
    // Arbeitsplatz: Gebühren nur ansehen, kassieren über das Netz.
    void setzeNurKasse(bool an) { m_nurKasse = an; }
    void aktualisiere(); // auch die Kasse eines daraus geöffneten Paares
    void zahlungAbgelehnt(const std::string &kennung, const QString &grund, bool unbestaetigt = false);
    void oeffneStarter(int starterId);
    // Belege in die Vorschau: Quittung des gewählten Starters, Abrechnung der
    // Veranstaltung (mit Journal nach dem Häkchen). false mit Grund.
    bool zeigeQuittung(int starterId, QString *fehler = nullptr);
    bool zeigeAbrechnung(QString *fehler = nullptr);
    // Selbsttest/Tests: statt exec().
    void setzeDialogErsatz(std::function<void(StartgeldStarterDialog &)> f) { m_ersatz = std::move(f); }

    QTableWidget *tabelle() const { return m_tabelle; }
    QCheckBox *nurOffene() const { return m_nurOffene; }
    QLineEdit *suche() const { return m_suche; }
    QLabel *summe() const { return m_summe; }
    QPushButton *quittungKnopf() const { return m_quittung; }
    QPushButton *abrechnungKnopf() const { return m_abrechnung; }
    QCheckBox *mitJournal() const { return m_mitJournal; }

private:
    Veranstaltung &m_v;
    std::function<void()> m_geaendert;
    Zahlungsweg m_weg;
    Kasse m_kasse;
    bool m_nurKasse = false;
    QPointer<StartgeldStarterDialog> m_starterDialog;
    std::function<void(StartgeldStarterDialog &)> m_ersatz;
    QLineEdit *m_suche;
    QCheckBox *m_nurOffene;
    QTableWidget *m_tabelle;
    QLabel *m_summe;
    QPushButton *m_quittung;
    QPushButton *m_abrechnung;
    QCheckBox *m_mitJournal;
};

} // namespace tz
