// Arbeitsseiten des Turnierbüros: Veranstaltung, Turnier, Startliste,
// Endrunde (Wertungseingabe) und Ergebnis. Die zentralen Listen
// (Wertungsrichter, Offizielle, Starter) stehen in stammseiten.h. Alle Seiten bearbeiten die
// Veranstaltung des Hauptfensters direkt und melden jede Änderung über
// `Kontext::geaendert`; Turnier anlegen/löschen meldet `Kontext::struktur`.
#pragma once

#include "ergebniszeilen.h" // zahlText, platzText
#include "namenstext.h"
#include "druck/druck.h"
#include "kern/modell.h"
#include "kern/stammdaten.h"
#include "kern/regelwerk.h"
#include "kern/regelfassung.h"
#include "turniertitel.h" // anzeigeTitel

#include <QColor>
#include <QIcon>
#include <QTableWidget>
#include <QWidget>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDialog;
class QFormLayout;
class QTimeEdit;
class QLabel;
class QLayout;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSplitter;
class QStackedWidget;
class QTabWidget;
class QVBoxLayout;

namespace tz {

class FormSpiegel;
class Webserver;

struct Teamaenderung; // kern/aufstellung.h
struct Checkinbuchung; // kern/checkin.h

struct Kontext {
    Webserver *server = nullptr;
    std::function<void(int turnier)> checkin; // Check-in öffnen (-1: alle Tage)
    std::function<void(int turnier)> wrCheckin; // Check-in im Wertungsrichter-Modus
    Veranstaltung *v = nullptr;
    const Regelwerk *regelwerk = nullptr;
    std::function<void()> geaendert;          // Inhalt bearbeitet
    // Eingabe auf der Seite gesperrt (nur Ansicht, Sperrbereich im Netz)? Fordert den
    // Bereich dabei an. Für native Felder, die am Eventfilter der Ansichtssperre vorbeigehen.
    std::function<bool(QWidget *)> eingabeGesperrt;
    std::function<void()> regelwerkGewechselt; // TSO-Fassung der Veranstaltung umgestellt
    std::function<void(int turnier)> struktur; // Turniere angelegt/gelöscht
    // Drucken führt immer in die Vorschau; gedruckt bzw. als PDF gespeichert
    // wird erst dort.
    std::function<void(Liste, int turnier)> drucken;
    // Dialog „Listen drucken“ mit vorgewähltem Turnier (-1: keins) und Runde (-1: keine).
    std::function<void(int turnier, int runde)> druckDialog;
    // Fertige Dokumente in die Vorschau (Urkunden, Startnummern, Unterlagen einer Runde).
    std::function<void(const QList<Dokument> &)> vorschau;
    std::function<void(const QList<Dokument> &)> druckvorschau; // dieselbe Vorschau, „Drucken …“ vorgewählt
    // Turnierliste umgestellt (neu, dupliziert, sortiert, gelöscht), die
    // aktuelle Seite bleibt stehen; nur die Navigation wird neu aufgebaut.
    std::function<void()> turnierliste;
    std::function<void(int turnier)> zeigeTurnier; // zur Turnierseite springen
    // Dialog „Ergebnisse als Webseiten exportieren“ (turnier >= 0: nur dieses Turnier).
    std::function<void(int turnier)> htmlExport;
    // Runde entschieden, Endrundenergebnis festgestellt oder Turnier abgeschlossen
    // (Turnier-ID); löst ggf. den automatischen Webseiten-Export aus.
    std::function<void(int turnierId)> rundeAbgeschlossen;
    // Dialog „ESV-Ergebnisdatei/-Ausfallmeldung speichern“ (nur Datei, kein Versand).
    std::function<void(int turnier, bool ausfall)> esvDatei;
    // Dialog „Errechnete Kombination“ (kombinationsdialog.h).
    std::function<void()> errechneteKombination;
    // Dialog „Startgelder festlegen“ für viele Turniere (startgeldzuweisung.h).
    std::function<void()> startgelderFestlegen;
    // Turnierseite im Hauptfenster mit dem Reiter „Wertungsrichter“ (Zuteilung zum Turnier).
    std::function<void(int turnier)> wertungsrichterZuteilen;
    // Ebenso mit dem Reiter „Turnierleitung“.
    std::function<void(int turnier)> turnierleitungEintragen;
    // Zentrale Liste der Wertungsrichter (Name, Verein, Kennung).
    std::function<void(int turnier)> wertungsrichterStammdaten;
    // R13: Sicherung vor dem Ersetzen von Runden. kannSichern: Sicherung
    // eingeschaltet und Veranstaltung gespeichert. sichereVorErsetzen legt die
    // Sicherung des aktuellen Stands an; false mit Grund in `fehler`.
    std::function<bool()> kannSichern;
    // Netzbetrieb (2026-12-21): Rechnername, wenn ein anderer Rechner das
    // Turnier (ID) gerade bearbeitet – dann darf es nicht gelöscht werden.
    std::function<QString(int turnierId)> turnierBearbeitetVon;
    // Hauptrechner: Änderungen sofort an die Arbeitsplätze geben, nicht erst mit dem nächsten Takt.
    std::function<void()> verteile;
    // Adresse des Webservers für Displays („http://…:8090“, leer = läuft nicht)
    // und: Logo oder Sponsoren der Displays neu gewählt.
    std::function<QString()> webadresse;
    std::function<void()> anzeigebilderGewaehlt;
    // Dialog „Online-Tool …“ (Zeitplan ins Internet, docs/online-tool.md).
    std::function<void()> onlineTool;
    // Netzbetrieb (2026-12-21): Turnierliste für Löschen/Anlegen halten
    // (leer = gehalten, danach loslassen; sonst Grund mit Rechnername).
    std::function<QString()> turnierlisteHalten;
    std::function<void()> turnierlisteLoslassen;
    // Netzbetrieb (2026-12-21): Grund, wenn Starterdaten (zentrale Liste,
    // einheitliche Startnummern) hier nicht geändert werden dürfen – am
    // Arbeitsplatz gehören sie dem Hauptrechner. Leer = erlaubt.
    std::function<QString()> starterGesperrt;
    // Ebenso für neue Einträge in der Wertungsrichterliste. Leer = erlaubt.
    std::function<QString()> wertungsrichterGesperrt;
    std::function<bool(QString *fehler)> sichereVorErsetzen;
    // Dieser Rechner ist Arbeitsplatz (Stand vom Hauptrechner, auch wenn die Verbindung gerade fehlt).
    std::function<bool()> arbeitsplatz;
    // Am Arbeitsplatz: Check-in an den Hauptrechner stellen; false mit Grund, wenn das nicht geht.
    std::function<bool(const Checkinbuchung &, QString *fehler)> checkinStellen;
    // Grund, wenn ein neuer Starter hier gerade nicht nachgemeldet werden kann. Leer = erlaubt.
    std::function<QString()> nachmeldenGesperrt;
    // Am Arbeitsplatz: An einem Team des Turniers wurden Aktive oder Startende geändert; vor geaendert().
    std::function<void(int turnierId, int starterId, const Teamaenderung &a)> teamGeaendert;
    // Ebenso, bevor ein Starter samt Wertungen herausgenommen wird (paarsperre.h).
    std::function<bool(QString *fehler)> sichereVorHerausnehmen;
    // Nach einer Sperre: alle öffentlichen Ausgaben jetzt, nicht erst nach ihrer Ruhezeit. Rückgabe: was von Hand
    // zu tun bleibt, sonst leer.
    std::function<QString()> veroeffentlicheSofort;
};

// Letzte Endrunde des Turniers oder nullptr.
Runde *endrunde(Turnier &t);
const Runde *endrunde(const Turnier &t);
// Unterscheidet Turniere, die gleich heißen: „ (So. 20.12., 14:30)“, nur mit dem, was verschieden ist. Sonst leer.
QString titelzusatz(const Veranstaltung &v, int index);
// Beschriftungen der Tag- und Flächenfilter: „So. 20.12.“, „Fläche A“.
QString tagFilterText(const std::string &iso);
QString flaechenFilterText(const Flaeche &f);
// "Anna Maria Schmidt" → Vorname "Anna Maria", Nachname "Schmidt".
QPushButton *knopf(const QString &text, QWidget *eltern = nullptr);
// Platz als Text: "3." bzw. "2.–3." bei geteilten Plätzen.
// Sonderstart (F I 6.6, C 16.3.4): Name („ohne Besonderheit“, „mittanzender
// Sieger“, „Aufsteiger“) und Zusatz für Paarnamen („ (Aufsteiger)“, sonst leer).
QString sonderstartName(Sonderstart s);
QString sonderstartZusatz(Sonderstart s);
// TSO D 2.2: Turnierleiter/Beisitzer nach Turnierbeginn nur mit Begründung
// wechseln. Fragt (über `abfrage` oder einen Eingabedialog) nach der
// Begründung und schreibt den Vermerk für den Turnierbericht. false =
// abgebrochen oder ohne Begründung; dann bleibt alles wie es war.
bool leitungswechselBestaetigt(QWidget *eltern, const Veranstaltung &v, Turnier &t, const Rollen &neu,
                               const std::string &jetzt,
                               const std::function<QString(const QString &, const QString &)> &abfrage);
// Strg-Taste für Kürzeltexte: „Strg+“ (Windows/Linux) bzw. „⌘“ (macOS),
// wie Qt sie für Qt::CTRL anzeigt.
QString strgPlus();
// Zustand eines Turniers als Zeichen (○ ● ✓ ⊘), Farbe (nur zusätzlich) und Symbol.
QString zustandsZeichen(Turnierzustand z);
QColor zustandsFarbe(Turnierzustand z);
QIcon zustandsSymbol(Turnierzustand z);

// R13/B7: Rückfrage vor dem Ersetzen der Runden ab Index `ab` (Runden-Reiter,
// geführter Ablauf). Text nennt die Zahl der erfassten Wertungen und ob vorher
// gesichert wird; `anlass` (optional) steht vorne und ersetzt den Satz, wie neu
// angelegt wird. `ersatzlos`: die Runden fallen weg, neue entstehen nicht. Leer,
// wenn es ab `ab` keine Runde gibt.
QString rundenErsetzenText(const Kontext &k, const Turnier &t, int ab, bool ersteRunde, const QString &anlass = {},
                           bool ersatzlos = false);
// Satz „Vorher wird automatisch eine Sicherung …“ bzw. „nicht möglich …“.
QString sicherungVorErsetzenText(const Kontext &k);
// Stellt die Rückfrage (Vorgabeknopf „Nein“; `frage` ersetzt den Dialog, z. B.
// im Selbsttest) und legt bei vorhandenen Wertungen vorher eine Sicherung an,
// wenn möglich; scheitert sie, Meldung und false. Ersetzt selbst nichts. `verb`: Aufschrift
// des Knopfs, wenn die Runden ersatzlos wegfallen („Runde stornieren“).
bool bestaetigeRundenErsetzen(QWidget *eltern, const Kontext &k, const Turnier &t, int ab, bool ersteRunde,
                              const QString &titel, const QString &anlass,
                              const std::function<bool(const QString &, const QString &)> &frage,
                              const std::function<void(const QString &, const QString &)> &meldung = {}, const QString &verb = {});

// Turnier einer Seite: Position in der Liste, gemerkt mit der Kennung. Wird anderswo ein Turnier gelöscht oder
// verschoben, zeigt die Seite weiter auf dasselbe Turnier; ist es weg, auf keines (-1).
class Turnierbezug {
public:
    explicit Turnierbezug(Kontext &k) : m_k(k) {}
    Turnierbezug &operator=(int index)
    {
        m_index = index;
        const auto &l = m_k.v->turniere;
        m_id = index >= 0 && index < static_cast<int>(l.size()) ? l[static_cast<size_t>(index)].id : 0;
        return *this;
    }
    operator int() const
    {
        const auto &l = m_k.v->turniere;
        if (m_index < 0 || m_id == 0 || (m_index < static_cast<int>(l.size()) && l[static_cast<size_t>(m_index)].id == m_id))
            return m_index;
        for (size_t i = 0; i < l.size(); ++i)
            if (l[i].id == m_id)
                return static_cast<int>(i);
        return -1;
    }

private:
    Kontext &m_k;
    int m_index = -1;
    int m_id = 0;
};

class Seite : public QWidget {
    Q_OBJECT
public:
    explicit Seite(Kontext &k, QWidget *eltern = nullptr);
    // Lädt die Seite neu aus dem Modell (turnier = -1 für Veranstaltung).
    virtual void zeige(int turnier) = 0;

protected:
    Turnier *turnier() const;
    // true: Das Turnier ist abgeschlossen, die Eingabe wird abgelehnt. Korrekturen gehen nur
    // über „Turnier wieder öffnen“ im Reiter „Abschluss“ (mit Vermerk im Turnierbericht).
    bool abgeschlossen(bool melden = true);
    QLabel *ueberschrift(const QString &text);
    // Knopf „… “ für eine Liste: öffnet die Druckvorschau (von dort drucken oder PDF).
    QPushButton *druckKnopf(const QString &text, Liste liste);
    Kontext &m_k;
    Turnierbezug m_turnier{m_k};
};

class VeranstaltungSeite : public Seite {
    Q_OBJECT
public:
    explicit VeranstaltungSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    // Reichweite der Startnummern. Passen die vergebenen Nummern nicht dazu, mit Rückfrage;
    // abgelehnt, wenn auch eine neue Vergabe nicht ginge. Vergeben wird auf der Seite
    // „Starter“. Öffentlich für den Selbsttest.
    void modusGewaehlt(int index);
    // Regelwerksfassung (ADR 2026-12-19). Öffentlich für den Selbsttest.
    QComboBox *tsoWahl() const { return m_tso; }
    QComboBox *wdsfWahl() const { return m_wdsf; }
    QComboBox *tafWahl() const { return m_taf; }
    QDateEdit *vonFeld() const { return m_von; }
    QDateEdit *bisFeld() const { return m_bis; }
    QLabel *datumHinweis() const { return m_datumHinweis; }
    void fassungGewaehlt();
    // Eigene Regelwerke (ADR „Regelwerk als Daten“); öffentlich für den Selbsttest.
    QCheckBox *wdsfZuerstWahl() const { return m_wdsfZuerst; }
    QCheckBox *dreistelligWahl() const { return m_dreistellig; }
    QLineEdit *uebrigeAbFeld() const { return m_uebrigeAb; }
    QLabel *nummernHinweis() const { return m_nummernHinweis; }
    bool spieleRegelwerkEin(const QString &pfad);
    QString regelwerkExportstart() const; // Vorgabe des Speichern-Dialogs, immer mit Ordner
    bool exportiereRegelwerk(const QString &pfad);
    QLabel *fassungInfo() const { return m_fassungInfo; }
    void setzeMeldung(std::function<void(const QString &, const QString &)> f) { m_meldung = std::move(f); }
    // Ersatz für Rückfragen (Selbsttest).
    void setzeRueckfrage(std::function<bool(const QString &, const QString &)> f) { m_frage = std::move(f); }

private:
    bool frage(const QString &titel, const QString &text, const QString &verb = {});
    std::function<bool(const QString &, const QString &)> m_frage;
    QComboBox *m_tso = nullptr, *m_wdsf = nullptr;
    QComboBox *m_taf = nullptr; // nur sichtbar, wenn die Veranstaltung ein TAF-Turnier hat
    QLabel *m_tafName = nullptr;
    QComboBox *fassungswahl(Verband v) const { return v == Verband::TAF ? m_taf : v == Verband::WDSF ? m_wdsf : m_tso; }
    QLabel *m_fassungInfo = nullptr, *m_fassungListe = nullptr;
    std::function<void(const QString &, const QString &)> m_meldung;
    void fuelleFassungen();
    void melde(const QString &titel, const QString &text);
    void uebernehme();
    void pruefeEnddatum();
    void zeigeDatumHinweis(const QString &text, bool warnung);
    QLineEdit *feld(const QString &platzhalter);
    QLayout *baueDatum();
    QLayout *baueVerein(QLineEdit *&name, QLineEdit *&ltv);
    QLayout *baueNummern();
    void baueFassungen(QFormLayout *form);
    void baueVerwaltung(QFormLayout *form);
    void spiegeleAngaben();
    void spiegeleNummernUndRegeln();
    void zeigeFassungen();
    void folgeDatum(const std::string &neuVon);
    void uebernimmDatum(const std::string &neuVon);
    QPushButton *m_ablaufplan = nullptr, *m_einspielen = nullptr, *m_exportieren = nullptr;
    QLabel *m_datumHinweis = nullptr;
    QLineEdit *m_titel, *m_staette, *m_anschrift, *m_plz, *m_ort;
    QLineEdit *m_veranstalter, *m_veranstalterLtv, *m_ausrichter, *m_ausrichterLtv;
    QDateEdit *m_von, *m_bis;
    QComboBox *m_modus;
    QCheckBox *m_wdsfZuerst = nullptr, *m_dreistellig = nullptr;
    QLineEdit *m_uebrigeAb = nullptr;
    QLabel *m_uebrigeAbText = nullptr, *m_nummernHinweis = nullptr;
    void nummernEinstellungGeaendert();
    void zeigeNummernEinstellung();
    QLabel *m_zusammenfassung;
    FormSpiegel *m_spiegel = nullptr; // Anzeige in Systemelementen, sonst Qt-Felder
};

class TurnierSeite : public Seite {
    Q_OBJECT
public:
    explicit TurnierSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;

    // Für den Selbsttest.
    QTabWidget *reiter() const { return m_reiter; }
    QTableWidget *wertungsrichterTabelle() const { return m_wr; }
    // Zuteilung ohne Dialog in die Turniere `ziele` kopieren.
    void kopiereZuteilung(const std::vector<int> &ziele);
    // Wertungsrichter aus einem Panel übernehmen (ohne Rückfrage).
    bool uebernehmePanel(int panelId);
    // Fläche zuordnen (0 = keine).
    void setzeFlaeche(int flaecheId);
    // Dialog „in andere Turniere kopieren“ für die Turnierleitung oder die Wertungsrichter; „Kopieren“ führt es aus.
    std::unique_ptr<QDialog> kopierdialog(bool leitung);
    QPushButton *leitungKopierenKnopf() const { return m_leitungKopieren; }
    QPushButton *panelKnopf() const { return m_panelKnopf; }
    // Grund, warum die Zuteilung nur angezeigt wird (nach der ersten Wertung).
    QLabel *zuteilungGesperrt() const { return m_wrGesperrt; }
    // Ersatz für die Begründungsabfrage bei Leitungswechsel und Korrektur der Zuteilung (Selbsttest).
    void setzeBegruendungsabfrage(std::function<QString(const QString &, const QString &)> f) { m_abfrage = std::move(f); }
    QComboBox *turnierleiterWahl() const { return m_turnierleiter; }
    QPushButton *protokollKnopf() const { return m_protokoll; }
    QPushButton *musikKnopf() const { return m_musik; }
    // Reiter „Wertungsrichter“ (Zuteilung zum Turnier) zeigen.
    void zeigeWertungsrichter() { m_reiter->setCurrentIndex(1); }
    void beginneNeu(); // neues Turnier: Reiter „Allgemein“, Eingabe bei der Startgruppe
    void zeigeTurnierdaten() { m_reiter->setCurrentIndex(0); }
    void zeigeTurnierleitung() { m_reiter->setCurrentIndex(2); }
    void zeigeStartgeld() { m_reiter->setCurrentIndex(3); }
    // Reiter „Startgeld“: Gebühr und Nachmeldezuschlag (Text in Euro, z. B. "12,50").
    QLineEdit *startgeldFeld() const { return m_startgeld; }
    QLineEdit *turnierNummer() const { return m_nummer; }
    void setzeVerbandsfrage(std::function<bool(const QString &)> f) { m_verbandsfrage = std::move(f); } // für Tests, statt des Dialogs
    void setzeVerbandshinweis(std::function<void(const QString &)> f) { m_verbandshinweis = std::move(f); } // ebenso
    // Nach dem Löschen: Ein neues Turnier bekommt dieselbe Nummer und darf die Angaben des alten nicht erben.
    void vergissGeloeschte();
    void vergissWechsel() { m_vorWechsel.clear(); } // andere Veranstaltung
    QComboBox *verbandWahl() const { return m_verband; } // Daten: false = DTV/WDSF, true = TAF
    QComboBox *wettbewerbsartWahl() const { return m_wettbewerbsart; }
    QComboBox *turnierformWahl() const { return m_turnierform; }
    QComboBox *startgruppenWahl() const { return m_startgruppe; }
    QComboBox *startklassenWahl() const { return m_startklasse; }
    QLineEdit *zulassungFeld() const { return m_zulassung; }
    QComboBox *beisitzerWahl() const { return m_beisitzer; }
    QString wertungsrichterWarnung() const;
    QLineEdit *nachmeldezuschlagFeld() const { return m_nachmeldezuschlag; }

private:
    std::function<QString(const QString &, const QString &)> m_abfrage;
    void fuegeReiterAn(QWidget *seite, const QString &titel, const std::function<void(FormSpiegel &)> &fuelle, bool rollt = false);
    void baueAllgemein();
    void baueTitelUndBeginn(QWidget *allgemein);
    void baueKennungen(QWidget *allgemein);
    void baueWettbewerb(QWidget *allgemein);
    void bauePlanung(QWidget *allgemein);
    void spiegeleAllgemein(FormSpiegel &f);
    void baueWertungsrichter();
    void baueTurnierleitung();
    void baueStartgeld();
    // Je Zeile im Formular des Reiters ein Feld
    QLineEdit *textfeld(QWidget *allgemein, const QString &beschriftung, std::string Turnier::*feld);
    QComboBox *auswahl(QWidget *allgemein, const QString &beschriftung);
    QComboBox *rolle(QWidget *seite, const QString &beschriftung);
    QPushButton *mehrere(QWidget *seite, const QString &beschriftung, std::vector<int> Rollen::*feld);
    QLineEdit *betragsfeld(QWidget *seite, const QString &name);
    void loesche();
    void fuelleAuswahl();
    void auswahlGeaendert(QComboBox *box);
    void taenzeUebernehmen();
    void fuelleTaenze();
    int tanzanzahl() const; // > 0: so viele Tänze sind zu wählen (Klasse E)
    void fuelleWertungsrichter();
    void wrAngekreuzt(QTableWidgetItem *item);
    void pruefeWertungsrichter();
    void fuelleRollen();
    void rolleGewaehlt();
    void waehlePersonen(const QString &rolle, std::vector<int> Rollen::*feld);
    std::optional<std::vector<int>> frageNachPersonen(const QString &rolle, const std::vector<int> &bisher);
    void panelMenue();
    void beginnUebernehmen();
    void zeigeNummernHinweis();
    bool abgewiesen(const std::string &grund);
    QLabel *m_sperre = nullptr; // warum eine Angabe nicht (mehr) änderbar ist
    QLabel *m_nummernHinweis = nullptr;
    void startgeldUebernehmen();
    static QString startgeldHinweisText(const Turnier &t);
    const Regelwerk *regelwerk() const; // zur Auswahl: das des Verbands, nach dem das Turnier läuft
    const Wettbewerbsart *wettbewerbsart() const;
    void verbandGewaehlt();
    void zulassungGeaendert();
    void weiseZulassungZurueck(const std::string &grund);
    void stelleUm(Turnier neu, bool wdsf);
    bool bestaetigeUmstellung(const Turnier &alt, const Turnier &neu, Verband ziel);
    std::string wechselschluessel(const Turnier &t) const;
    std::optional<std::string> m_zulassungVorher; // vor der laufenden Eingabe
    struct Verbandswechsel {
        Turnier vorher, nachher; // unmittelbar vor und nach dem Umstellen
        bool vorgaben = false;   // `nachher` sind die Vorgaben des Verbands, nicht ein früherer Stand
    };
    std::map<std::string, Verbandswechsel> m_vorWechsel; // letzter Wechsel des Verbands, für den Weg zurück
    std::function<bool(const QString &)> m_verbandsfrage;
    std::function<void(const QString &)> m_verbandshinweis;
    void zeigeVerband();

    QLabel *m_kopf;
    QComboBox *m_verband = nullptr;
    QFormLayout *m_form = nullptr, *m_rollenForm = nullptr;
    QLabel *m_wrGesperrt = nullptr;
    QTabWidget *m_reiter;
    QLineEdit *m_titel, *m_nummer, *m_wdsfNummer, *m_kuerzel, *m_zulassung;
    QDateEdit *m_datum;
    QTimeEdit *m_uhrzeit;
    QComboBox *m_flaeche;
    QLineEdit *m_erwartet; // Turnier::erwartetePaare
    QLineEdit *m_berechtigt; // Turnier::meisterschaftsplaetze, nur bei Qualifikationsturnieren wählbar
    QComboBox *m_wettbewerbsart, *m_turnierform, *m_startgruppe, *m_startklasse, *m_turnierart;
    QLabel *m_taenzeHinweis;
    QListWidget *m_taenze;
    QTableWidget *m_wr;
    QLabel *m_wrZaehler;
    QLabel *m_wrWarnung;
    QPushButton *m_panelKnopf;
    QPushButton *m_leitungKopieren;
    QComboBox *m_turnierleiter, *m_beisitzer, *m_chairman;
    QPushButton *m_protokoll, *m_musik; // mehrere Personen: Knopf mit den Namen, öffnet die Auswahl
    QLineEdit *m_startgeld = nullptr, *m_nachmeldezuschlag = nullptr;
    QLabel *m_startgeldHinweis = nullptr;
    QList<FormSpiegel *> m_spiegel; // je Reiter mit Systemformular
    bool m_fuellt = false;
};

// Ein anderer Rechner bearbeitet ein Turnier, in dem sich mit der Nummer des Starters auch
// die Meldung in `t` ändern würde: Text mit Turnier und Rechner, sonst leer.
QString nummerGesperrt(const Kontext &k, const Turnier &t, int starterId);

// Startliste eines Turniers = seine Meldungen. Namen und Verein gehören dem
// Starter der zentralen Liste; Bearbeiten wirkt in allen Turnieren.
class StartlisteSeite : public Seite {
    Q_OBJECT
public:
    explicit StartlisteSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;

    // Ohne Dialog (auch für den Selbsttest): vorhandenen Starter melden bzw.
    // neuen Starter anlegen und melden. Liefert die Zeile oder -1.
    int meldeStarter(int starterId);
    bool meldenImFuehrenden(); // mit Hinweis, wohin
    int neuerStarter();
    // Testmodus (kern/testmodus.h): erfundene Starter anlegen und melden – Paare,
    // Teams oder Einzelstarter, je nach Turnier; liefert ihre Zahl.
    int legeTeststarterAn(int anzahl);
    QPushButton *teststarterKnopf() const { return m_teststarter; }
    void fuegeHinzu(); // Dialog „Starter hinzufügen“
    QTableWidget *tabelle() const { return m_tabelle; }
    // Innerhalb der Starter-Seite: ohne eigene Überschrift und Ränder.
    void setzeEingebettet();
    std::function<void()> beiAenderung; // zusätzlich zu Kontext::geaendert, für die umgebende Seite

private:
    void geaendert();
    void zelleGeaendert(QTableWidgetItem *item);
    void entferne();
    void zeigeSperrknopf();
    using Meldungswert = std::function<void(Meldung &, int)>; // gewählten Eintrag in die Meldung setzen
    void zeileFuellen(int zeile, const Meldung &m);
    void fuelleStarter(int zeile, const Meldung &m);
    void fuelleAuswahl(int zeile, int spalte, std::span<const char *const> texte, int wert, const Meldungswert &setzen);
    void meldungGewaehlt(int zeile, const Meldungswert &setzen, int wert);
    void fuelleSetzung(int zeile, const Meldung &m);
    bool aendereNummer(Turnier &t, const Meldung &m, QTableWidgetItem *item);
    QPushButton *m_sperren;
    QPushButton *m_teststarter;
    QLabel *m_kopf;
    QTableWidget *m_tabelle;
    QLabel *m_hinweis;
    QLabel *m_zaehler;
    bool m_fuellt = false;
};

// Eingabetabelle eines Tanzes: Zeilen = Paare, Spalten = Wertungsrichter.
// Ziffern tragen den Platz ein und springen zum nächsten Paar (bei 10 und
// mehr Paaren nach der zweiten Ziffer oder Eingabe). Entf/Rück löschen.
class WertungsTabelle : public QTableWidget {
    Q_OBJECT
public:
    explicit WertungsTabelle(QWidget *eltern = nullptr);
    void setzeWert(int zeile, int spalte, int platz);
    void setzeNurLesen(bool an) { m_nurLesen = an; } // abgeschlossenes Turnier: Tasten ändern nichts
    bool nurLesen() const { return m_nurLesen; }

signals:
    void wertGeaendert(int starter, int wertungsrichter, int platz);
    void ende(); // letzte Zelle verlassen

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    void weiter();
    int m_puffer = 0;
    int m_pufferZeile = -1, m_pufferSpalte = -1;
    bool m_nurLesen = false;
};

class ErgebnisTabelle : public QTableWidget {
    Q_OBJECT
public:
    explicit ErgebnisTabelle(QWidget *eltern = nullptr);
    // Wertet die Endrunde aus; false, wenn sie (noch) nicht auswertbar ist. Ohne
    // `nur` stehen weitere Finals (Kleines Finale) mit ihren Plätzen darunter.
    bool zeige(const Veranstaltung &v, const Turnier &t, QString *grund = nullptr, const Runde *nur = nullptr);
    // Erklärung der Spalten nach `zeige`; „SR“ nur, wenn es in der Tabelle steht.
    QString legende() const; // leer, wenn nichts zu erklären ist

private:
    void zeigeKurz(const Veranstaltung &v, const Turnier &getanzt, const QString &spalte, const std::vector<Kurzzeile> &zeilen);
    void setzeSpaltenzahl(int anzahl);
    void setzeSpalten(const std::vector<Ergebnisspalte> &spalten);
    void haengeAn(const Veranstaltung &v, const Turnier &t, const Runde &r, const Endrundenauswertung &a);
    void haengeWeitereFinalsAn(const Veranstaltung &v, const Turnier &t, const Runde &gezeigt);
    bool m_mitStichrunde = false;
};

class EndrundeSeite : public Seite {
    Q_OBJECT
public:
    explicit EndrundeSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;

    // Für den Selbsttest.
    QTabWidget *taenze() const { return m_taenzeTabs; }
    WertungsTabelle *tabelle(int tanz) const;
    ErgebnisTabelle *ergebnis() const { return m_ergebnis; }
    void leereTanz(int tanz);
    // Innerhalb der Runden-Seite: ohne eigene Überschrift und Ränder.
    void setzeEingebettet();
    // Gezeigte Platzierungsrunde bei mehreren (Kleines/Großes Finale); -1 = die um Platz 1.
    void setzeRunde(int runde) { m_runde = runde; }
    void setzeRueckfrage(std::function<bool(const QString &, const QString &)> f) { m_frage = std::move(f); }
    QPushButton *korrigierenKnopf() const { return m_korrigieren; }

private:
    void baueEingabe();
    void baueErgebnis();
    void gibFrei();
    void legeAn();
    bool darfErsetzen(Turnier &t, const Runde &alt);
    void baueTabellen();
    void wertGeaendert(int tanz, int starter, int wr, int platz);
    void markiere(int tanz);
    void aktualisiereAuswertung();
    Runde *platzrunde(Turnier &t) const;
    bool beendetGesperrt() const; // beendete Runde, noch nicht über „Korrigieren …“ freigegeben

    int m_runde = -1;
    QPushButton *m_korrigieren = nullptr;
    std::pair<int, int> m_entsperrt{-1, -1}; // Turnier-ID, Runde
    std::function<bool(const QString &, const QString &)> m_frage;
    QLabel *m_kopf;
    QLabel *m_hinweis;
    QPushButton *m_anlegen;
    QStackedWidget *m_inhalt;
    QSplitter *m_split;
    QLabel *m_leer;
    QTabWidget *m_taenzeTabs;
    QListWidget *m_meldungen;
    QLabel *m_ergebnisStatus;
    QLabel *m_bedienung = nullptr, *m_legende = nullptr; // Texte mit Starterbezeichnung
    ErgebnisTabelle *m_ergebnis;
};

class ErgebnisSeite : public Seite {
    Q_OBJECT
public:
    explicit ErgebnisSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    ErgebnisTabelle *ergebnis() const { return m_ergebnis; }

private:
    QLabel *m_kopf;
    QLabel *m_status;
    QLabel *m_legende = nullptr; // Text mit Starterbezeichnung
    ErgebnisTabelle *m_ergebnis;
};

} // namespace tz
