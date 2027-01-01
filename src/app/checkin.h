// Check-in über die ganze Veranstaltung (aus dem Hauptfenster, Menü „Turnier“):
// Arbeitsbereich Tag/alle Tage oder ein Turnier, Schnellsuche mit einem Feld
// (Nachname-Teil, Startnummer oder Verbands-ID), Trefferliste, Dialog je Paar
// mit allen Meldungen des Bereichs. Bedienung ganz per Tastatur: tippen,
// Pfeil runter in die Treffer, Eingabe öffnet das Paar, dort Eingabe =
// „Speichern und Startnummer drucken“. Die Logik steckt in kern/checkin.
//
// Erweiterung 2026-12-20: Umschalter „Paare | Wertungsrichter“ mit eigenem
// Dialog je Wertungsrichter, Uhrzeit des Eincheckens, Startbuch-Bereich im
// Paar-Dialog (kern/startbuch) und gedruckte Codes für den Handscanner: Der
// Scanner tippt den Code mit Eingabetaste ins Suchfeld; bei genau einem Treffer
// öffnet sich der Dialog sofort, danach ist das Suchfeld leer und hat den Fokus.
//
// Startgeld (2026-12-20): Im Paar-Dialog der Bereich „Startgeld“ (offener
// Betrag, „bezahlt buchen“, rücknehmbar), gebucht sofort über den Zahlungsweg
// (nicht erst mit „Speichern“: Geld ist dann schon geflossen).
// Knopf „Startgeld …“ öffnet die Übersicht (startgeld.h).
//
// Check-in-Platz (2026-12-28): Am Arbeitsplatz gehen Anwesenheit und Nachmeldung
// als Buchung an den Hauptrechner (kern/checkin.h, netzbetrieb.h). Der Dialog
// bleibt offen, bis der Hauptrechner bestätigt hat; das Modell ändert nur er.
// Ohne Verbindung nimmt der Check-in nichts an. checkinplatz.h bettet das
// Fenster in das reine Check-in-Programm ein.
#pragma once

#include "esv/esvtypen.h"
#include "kern/checkin.h"
#include "kern/startbuch.h"
#include "kern/startbuchpunkte.h"
#include "druck/druck.h"
#include "startgeld.h"

#include <QDialog>
#include <QHash>
#include <QPointer>

#include <functional>
#include <optional>
#include <set>
#include <map>
#include <string>

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTabBar;
class QTableWidget;
class QPushButton;
class QVBoxLayout;
class QToolButton;

namespace tz {

// Uhr für den Zeitpunkt des Eincheckens (ISO 8601); leer = Systemuhr.
using Checkinuhr = std::function<std::string()>;

// Stellt eine Buchung an den Hauptrechner; false mit Grund, wenn das nicht geht.
using Checkinweg = std::function<bool(const Checkinbuchung &, QString *fehler)>;

// Eine gestellte Buchung: fertig, wenn der Hauptrechner bestätigt hat und sein
// Stand hier angekommen ist. Hält ein anderer Rechner das Turnier, kann der Stand
// länger brauchen; dann genügt nach kFristMs die Bestätigung.
class Checkinwarten : public QObject {
    Q_OBJECT
public:
    static constexpr int kFristMs = 4000;
    using QObject::QObject;
    // `sichtbar`: Steht die Buchung schon im Stand dieses Rechners?
    bool stelle(const Checkinweg &weg, Checkinbuchung b, std::function<bool()> sichtbar, QString *fehler);
    bool wartet() const { return !m_kennung.isEmpty(); }
    // Antwort des Hauptrechners; false, wenn sie nicht zu dieser Buchung gehört.
    bool ergebnis(const QString &kennung, bool gebucht, const QString &grund);
    void standNeu(); // neuer Stand vom Hauptrechner

signals:
    void fertig();
    void abgelehnt(const QString &grund);

private:
    void schliesseAb();
    QString m_kennung;
    bool m_bestaetigt = false;
    std::function<bool()> m_sichtbar;
};

class PaarCheckinDialog : public QDialog {
    Q_OBJECT
public:
    PaarCheckinDialog(Veranstaltung &v, const Checkinbereich &b, int starterId, QWidget *eltern = nullptr, Checkinuhr uhr = {});

    // Geplante Zustände (erst „Speichern“ schreibt sie ins Modell).
    void setzeZustand(int zeile, Anwesenheit a);
    void alleAnwesend();
    // Speichert; Fehlertexte (z. B. entschuldigt ohne Einstellung) in `fehler`.
    bool speichere(QString *fehler = nullptr);
    // Startnummern-Dokumente für die anwesenden Meldungen (je Nummer `kopien()` Mal).
    QList<Dokument> startnummernDokumente() const;
    int kopien() const;
    bool druckGewuenscht() const { return m_drucken; }
    // `art`: mittanzender Sieger / Aufsteiger (F I 6.6, C 16.3.4), sonst Keine.
    // Hat der Starter eine Nummer, die im WDSF-Turnier nicht zulässig ist, fragt der Dialog,
    // ob er eine freie von 10 bis 999 bekommt.
    bool nachmelden(int turnier, QString *fehler = nullptr, Sonderstart art = Sonderstart::Keine);
    // Nachmeldung wieder herausnehmen (R2-CH-4): vorgemerkt bis zum Speichern. Grund in `fehler`, wenn es nicht geht.
    bool nimmNachmeldungZurueck(int zeile, QString *fehler = nullptr);
    QPushButton *ruecknahmeKnopf() const { return m_ruecknahme; }
    // Ersatz für die Rückfrage (Selbsttest).
    void setzeRueckfrage(std::function<bool(const QString &)> f) { m_frage = std::move(f); }
    // Name des Rechners, der das Turnier (ID) gerade bearbeitet; leer = frei.
    void setzeSperrpruefung(std::function<QString(int)> f) { m_bearbeitetVon = std::move(f); }
    // Ordnet eine Buchung für Turniere, die gerade ein anderer Rechner bearbeitet, ins Netzprotokoll ein: Er übernimmt sie
    // dann in seinen Stand. Fehltext oder leer. Ohne diesen Weg wird das Speichern abgelehnt.
    using Einordnung = std::function<QString(const Checkinbuchung &)>;
    void setzeEinordnung(Einordnung f) { m_einordnen = std::move(f); }
    // Gesperrter Starter (kern/paarsperre.h): Hinweis ohne Grund.
    QLabel *nachmeldeGrund() const { return m_nachGrund; }
    QLabel *sperrhinweis() const { return m_sperrhinweis; }
    QLabel *meldung() const { return m_meldung; }
    // Turniere, deren erste Runde ohne das Paar schon angelegt ist; leer = keine.
    QString rundenHinweis(const Veranstaltung &v) const;
    QComboBox *sonderstartWahl() const { return m_sonderart; }
    // Hinweis über der Knopfzeile (z. B. „keine Meldung im Arbeitsbereich“ nach einem Scan).
    void setzeHinweis(const QString &text);
    void setzeUhr(Checkinuhr uhr) { m_uhr = std::move(uhr); }
    // Aufstiegstabellen für die Startbuch-Grenzen (Vorgabe: mitgelieferte Ressource).
    void setzeAufstiegstabellen(Aufstiegstabellenwahl wahl);

    // Startgeld: Buchungsweg und Kasse; ohne Weg ist der Bereich nur Anzeige.
    void setzeZahlungsweg(Zahlungsweg w, const Kasse &k, bool ueberNetz = false);
    // Arbeitsplatz: über das Netz buchen statt ins Modell.
    void setzeCheckinweg(Checkinweg w);
    // „Speichern“ bzw. „Speichern und Startnummer drucken“. Am Arbeitsplatz schließt
    // der Dialog erst nach der Antwort des Hauptrechners.
    void schliesseAb(bool drucken);
    Checkinwarten *warten() const { return m_warten; }
    void standNeu(); // Arbeitsplatz: neuer Stand vom Hauptrechner
    StartgeldBereich *startgeldBereich() const { return m_startgeld; }

    const std::vector<Checkinzeile> &zeilen() const { return m_zeilen; }
    QTableWidget *tabelle() const { return m_tabelle; }
    QGroupBox *startbuchBereich() const { return m_startbuch; }
    // Startbuch eines Nachmelders mit der Starterliste der ESV abgleichen (docs/anforderungen-dtv.md 5.1);
    // gespeichert wird es erst mit dem Dialog.
    QPushButton *esvAbgleichKnopf() const { return m_esvAbgleich; }
    QLabel *startbuchHinweis() const { return m_startbuchHinweis; }
    QGroupBox *startbuchangaben() const { return m_buchangaben; }
    QLabel *startbuchangabenHinweis() const { return m_buchHinweis; }
    QLabel *zulassungHinweis() const { return m_zulassungHinweis; }

private:
    void fuelle();
    void zeigeStand(int zeile); // Spalte „Check-in“
    void nachmeldenFreigeben();
    void zeigeSonderart();
    void fuelleStartbuch();
    // Startbücher, deren Stand hier eingetragen wird (Disziplinen mit Startbuchregel, TAF F.2.8.8).
    void fuelleStartbuchangaben();
    void uebernimmStartbuchangabe(int zeile);
    std::vector<Startbuchstand> geaenderteStartbuecher(std::vector<Startbuchstand> *vorher = nullptr) const;
    struct Buchzeile { QComboBox *klasse; QSpinBox *punkte, *platzierungen; };
    QGroupBox *m_buchangaben = nullptr;
    QWidget *m_buchfelder = nullptr;
    QLabel *m_buchHinweis = nullptr;
    std::vector<Buchzeile> m_buchzeilen;
    std::vector<Startbuchangabe> m_angaben;
    std::vector<Startbuchstand> m_buchBeimOeffnen; // dagegen wird verglichen: m_v ändert sich über das Netz
    int nachmeldeTurnier() const; // Index des ersten nachgemeldeten Turniers mit Erlaubnis der ESV, -1 = keins
    void gleicheMitEsvAb();
    QPushButton *m_esvAbgleich = nullptr;
    std::optional<EsvStarter> m_esvStarter;
    Veranstaltung &m_v;
    Veranstaltung m_entwurf;
    std::vector<int> m_nachmeldungen;
    std::set<int> m_ruecknahmen; // Turnierindex einer Nachmeldung, die beim Speichern zurückgenommen wird
    QPushButton *m_ruecknahme = nullptr;
    std::map<int, Sonderstart> m_sonderstarts; // Turnierindex → Art der Nachmeldung
    std::map<int, int> m_umnummern;            // Turnierindex → neue Nummer
    std::function<bool(const QString &)> m_frage;
    std::function<QString(int)> m_bearbeitetVon;
    Einordnung m_einordnen;
    QLabel *m_sperrhinweis = nullptr;
    QString wdsfHinweis() const;
    void zeigeHinweise();
    Checkinbereich m_bereich;
    int m_starter;
    std::set<int> m_andererTag; // Turniere, für die „anwesend“ nicht vorgeschlagen wurde
    std::vector<Checkinzeile> m_zeilen;
    QTableWidget *m_tabelle;
    QComboBox *m_nachTurnier;
    QPushButton *m_nachKnopf = nullptr;
    QLabel *m_nachGrund = nullptr; // warum „Nachmelden“ gesperrt ist
    QComboBox *m_sonderart = nullptr;
    QSpinBox *m_kopien;
    QLabel *m_meldung;
    QGroupBox *m_startbuch = nullptr;
    QTableWidget *m_startbuchTabelle = nullptr;
    QLabel *m_startbuchHinweis = nullptr;
    QLabel *m_startbuchQuelle = nullptr;
    QLabel *m_zulassungHinweis = nullptr; // Equality-Paar: Zulassungshinweise (TSO 2027 Anhang 8)
    Aufstiegstabellenwahl m_tabellen;
    Checkinuhr m_uhr;
    bool m_drucken = false;
    StartgeldBereich *m_startgeld = nullptr;
    QList<QWidget *> m_checkinBedienung; // gesperrt, solange eine Buchung unterwegs ist
    Checkinweg m_weg;                    // Arbeitsplatz
    Checkinwarten *m_warten;
    QPushButton *m_schliessen;
    Checkinbuchung buchung() const;
    // Turnier, zu dem hier nachgemeldet wurde und dessen Meldung in `ort` steht (kombiniert das führende); -1 = keins.
    int nachgemeldetZu(int ort) const;
    void sperreBedienung(bool an);
    void nachBuchung(const Checkinbuchung &b);
};

// Ein Wertungsrichter an einem Tag: Name, Einsätze, Einchecken/Auschecken.
// Einen Einsatzplan je Wertungsrichter gibt es im Druck nicht (der vorhandene
// Plan ist veranstaltungsweit), daher kein „… und drucken“.
class WrCheckinDialog : public QDialog {
    Q_OBJECT
public:
    WrCheckinDialog(Veranstaltung &v, const std::string &tag, int wertungsrichterId, QWidget *eltern = nullptr);

    // Schreiben direkt ins Modell; Fehlertext in `fehler`.
    bool einchecken(QString *fehler = nullptr);
    bool auschecken(QString *fehler = nullptr); // vermerkt „abgemeldet“
    void setzeHinweis(const QString &text);
    void setzeUhr(Checkinuhr uhr) { m_uhr = std::move(uhr); }
    QLabel *zustandAnzeige() const { return m_zustand; }
    // Arbeitsplatz: wie PaarCheckinDialog.
    void setzeCheckinweg(Checkinweg w) { m_weg = std::move(w); }
    void schliesseAb(WrAnwesenheit z);
    Checkinwarten *warten() const { return m_warten; }

private:
    bool setze(WrAnwesenheit z, QString *fehler);
    void zeigeZustand();
    Veranstaltung &m_v;
    std::string m_tag;
    int m_wr;
    QLabel *m_zustand;
    QLabel *m_meldung;
    Checkinuhr m_uhr;
    Checkinweg m_weg;
    Checkinwarten *m_warten;
    QPushButton *m_schliessen;
    QList<QWidget *> m_bedienung;
};

// Die Wertungsrichter eines Turniers mit Auswahl der Anwesenheit, direkt im geführten Ablauf. Der Vermerk
// gilt wie im Check-in-Fenster für den ganzen Tag und nimmt denselben Weg: am Hauptrechner ins Modell,
// am Arbeitsplatz als Buchung, mit gesperrter Liste bis zur Bestätigung.
class WrAnwesenheitsliste : public QWidget {
    Q_OBJECT
public:
    struct Zeile {
        int wertungsrichterId = 0;
        QStringList spalten; // Kennung, Name, …
        bool operator==(const Zeile &) const = default;
    };
    // `nebeneinander`: so viele Wertungsrichter stehen in einer Zeile.
    explicit WrAnwesenheitsliste(int nebeneinander, QWidget *eltern = nullptr);

    void setzeUhr(Checkinuhr uhr) { m_uhr = std::move(uhr); }
    // Ohne `tag` nur die Namen: Dann lässt sich niemand einchecken.
    void zeige(Veranstaltung &v, const std::string &tag, const QList<Zeile> &zeilen);
    void setzeCheckinweg(Checkinweg w) { m_weg = std::move(w); } // Arbeitsplatz, sonst leer
    bool allesAnwesend() const;
    void standNeu(); // Anwesenheit außerhalb geändert, am Arbeitsplatz auch: neuer Stand vom Hauptrechner
    // Antwort des Hauptrechners; false, wenn sie nicht zu einer Buchung dieser Liste gehört.
    bool ergebnis(const QString &kennung, bool gebucht, const QString &grund);
    void buche(const std::vector<int> &wertungsrichterIds, WrAnwesenheit z);

    QComboBox *auswahl(int wertungsrichterId) const { return m_auswahl.value(wertungsrichterId); }
    QPushButton *alleKnopf() const { return m_alle; }
    QLabel *meldung() const { return m_meldung; }
    bool wartet() const { return m_warten->wartet(); }

signals:
    void gebucht();       // im Modell geändert
    void uebertragen();   // der Hauptrechner hat gebucht

private:
    void stelleNaechste();
    void sperre(bool an);
    void melde(const QString &text);
    void zeigeStand();

    int m_nebeneinander;
    Veranstaltung *m_v = nullptr;
    std::string m_tag;
    QList<Zeile> m_zeilen;
    bool m_gebaut = false;
    Checkinuhr m_uhr;
    Checkinweg m_weg;
    Checkinwarten *m_warten;
    std::vector<int> m_rest; // noch zu stellen: eine Buchung nach der anderen
    WrAnwesenheit m_ziel = WrAnwesenheit::Anwesend;
    QWidget *m_feld = nullptr;
    QVBoxLayout *m_platz;
    QHash<int, QComboBox *> m_auswahl;
    QPushButton *m_alle;
    QLabel *m_meldung;
    QPointer<QWidget> m_fokus, m_ausweich; // Feld der Wahl; wohin der Fokus beim Sperren ging
};

class CheckinFenster : public QDialog {
    Q_OBJECT
public:
    CheckinFenster(Veranstaltung &v, std::function<void()> geaendert,
                   std::function<void(const QList<Dokument> &)> vorschau, QWidget *eltern = nullptr);

    void setzeBereich(const Checkinbereich &b);
    void suche(const QString &text);
    void aktualisiere(); // nach Änderungen von außen (anderes Fenster)
    // Öffnet den Paar-Dialog; `ersatz` (Selbsttest) statt exec().
    void oeffnePaar(int starterId, const QString &hinweis = {});
    void setzeDialogErsatz(std::function<bool(PaarCheckinDialog &)> f) { m_ersatz = std::move(f); }
    // Wertungsrichter-Modus („Paare | Wertungsrichter“).
    void setzeWrModus(bool an);
    bool wrModus() const;
    void oeffneWertungsrichter(int wertungsrichterId, const QString &hinweis = {});
    void setzeWrDialogErsatz(std::function<bool(WrCheckinDialog &)> f) { m_wrErsatz = std::move(f); }
    // Eingabetaste im Suchfeld (auch vom Handscanner): Code → Dialog sofort, sonst
    // die gewählte Trefferzeile öffnen.
    void bestaetigeEingabe();
    void setzeUhr(Checkinuhr uhr) { m_uhr = std::move(uhr); }
    void setzeEinordnung(PaarCheckinDialog::Einordnung f) { m_einordnen = std::move(f); }
    QLabel *leerhinweis() const { return m_leer; }
    // Siehe PaarCheckinDialog::setzeSperrpruefung.
    void setzeSperrpruefung(std::function<QString(int)> f) { m_bearbeitetVon = std::move(f); }
    // Startgeld: Buchungsweg (Hauptfenster::bucheStartgeld) und Kasse.
    // `ueberNetz`: Arbeitsplatz (Buchung geht an den Hauptrechner).
    void setzeZahlungsweg(Zahlungsweg w, const Kasse &k, bool ueberNetz = false);
    // Arbeitsplatz: Check-in über das Netz. Die Einstellungen ändert dann nur der Hauptrechner.
    void setzeCheckinweg(Checkinweg w);
    // Arbeitsplatz: ohne Verbindung Hinweis zeigen und keine Dialoge öffnen.
    void setzeVerbunden(bool an, const QString &grund = {}); // grund: Text des Hinweises statt der Vorgabe
    bool dialogOffen() const { return m_paarDialog || m_wrDialog; }
    // Antwort des Hauptrechners; false, wenn der Dialog dazu schon geschlossen ist.
    // `wer` nennt dann das Paar bzw. den Wertungsrichter der Buchung.
    bool checkinErgebnis(const QString &kennung, bool gebucht, const QString &grund, QString *wer = nullptr);
    QLabel *bestaetigung() const { return m_bestaetigung; } // „Gespeichert: …“
    QLabel *rundenhinweis() const { return m_rundenhinweis; } // erste Runde steht schon ohne das Paar
    // Übersicht „Startgeld“ öffnen (auch Knopf „Startgeld …“).
    StartgeldFenster *oeffneStartgeld();
    // Arbeitsplatz: der Hauptrechner hat eine Buchung abgelehnt oder nicht mehr
    // bestätigt; der offene Paar-Dialog gibt „Bezahlt buchen“ wieder frei.
    void zahlungNichtGebucht(const std::string &kennung, const QString &grund, bool unbestaetigt = false);
    QPushButton *startgeldKnopf() const { return m_startgeldKnopf; }

    QLineEdit *suchfeld() const { return m_suche; }
    QTableWidget *treffer() const { return m_treffer; }
    QComboBox *bereichWahl() const { return m_bereichWahl; }
    QCheckBox *nurOffene() const { return m_nurOffene; }
    Checkinbereich bereich() const;
    QLabel *zahl() const { return m_zahl; }   // Stand im Kopfband: „2 von 9 Paare anwesend · 7 offen“
    QLabel *stand() const { return m_stand; } // Meldung unter der Liste, sonst verborgen
    QLabel *verbindungshinweis() const { return m_verbindung; }
    // „Einstellungen …“ (Nachmeldungen, Entschuldigte einchecken) im eigenen Dialog.
    QPushButton *einstellungenKnopf() const { return m_einstellungenKnopf; }
    QDialog *einstellungenDialog() const { return m_einstellungen; }

    void reject() override; // eingebettet (Check-in-Platz) schließt Esc nicht

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    // Text mit der gemeinsamen Starterbezeichnung der Turniere des Bereichs.
    QString starterImBereich(const QString &text) const;
    void fuelleBereiche();
    void sucheWertungsrichter(const QString &text);
    void zeigeZahl();
    void beschrifteBereiche();
    void meldeAehnliche();
    void melde(const QString &text); // leer = verbergen
    void oeffneZeile(int zeile);
    QCheckBox *m_nurOffene = nullptr;
    Veranstaltung &m_v;
    std::function<void()> m_geaendert;
    std::function<void(const QList<Dokument> &)> m_vorschau;
    std::function<bool(PaarCheckinDialog &)> m_ersatz;
    std::function<QString(int)> m_bearbeitetVon;
    PaarCheckinDialog::Einordnung m_einordnen;
    QLabel *m_leer = nullptr; // Suche ohne Treffer
    bool m_aehnlich = false;  // die Liste zeigt nur ähnliche Namen: die Eingabetaste im Suchfeld öffnet nichts
    std::function<bool(WrCheckinDialog &)> m_wrErsatz;
    Checkinuhr m_uhr;
    QComboBox *m_bereichWahl, *m_nachmeldung;
    QCheckBox *m_entschuldigte;
    QDialog *m_einstellungen;
    QLabel *m_einstellungenHinweis;
    QPushButton *m_einstellungenKnopf;
    QTabBar *m_modus;
    QLineEdit *m_suche;
    QTableWidget *m_treffer;
    QLabel *m_zahl;
    QLabel *m_stand;
    Checkinweg m_weg; // Arbeitsplatz, sonst leer
    bool m_verbunden = true;
    QLabel *m_verbindung;
    QPointer<WrCheckinDialog> m_wrDialog;
    QLabel *m_bestaetigung, *m_rundenhinweis;
    bool m_ungesichert = false; // letzte Bestätigung: Der Hauptrechner kann gerade nicht speichern
    QHash<QString, QString> m_gestellt; // Kennung -> wer, solange unbeantwortet
    void bestaetige(const QString &wer, const QString &rundenhinweis = {});
    Checkinweg wegFuer(const QString &wer);
    Zahlungsweg m_zahlungsweg;
    Kasse m_kasse;
    bool m_ueberNetz = false;
    QPushButton *m_startgeldKnopf = nullptr;
    QPointer<StartgeldFenster> m_startgeldFenster;
    QPointer<PaarCheckinDialog> m_paarDialog; // offener Paar-Dialog (Stand von außen nachziehen)
};

} // namespace tz
