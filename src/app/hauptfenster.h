// Hauptfenster des Turnierbüros. Beim Start die Auswahl der Veranstaltungen
// im Veranstaltungsordner des Rechners; nach dem Öffnen links die Navigation
// (oben die Veranstaltung mit ihren Einstellungsseiten und die Starter,
// darunter die filterbare Turnierliste je mit Startliste/Runden/Ergebnis),
// rechts die Arbeitsseite. Änderungen werden entprellt automatisch in die
// Veranstaltungsdatei gespeichert.
#pragma once

#include "arbeitsseiten.h"
#include "auswahl.h"
#include "checkin.h"
#include "druckdialog.h"
#include "druck/druck.h"
#include "einstellungsseiten.h"
#include "fensterrahmen.h"
#include "fensterzugang.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"
#include "runden.h"
#include "seiten.h"
#include "seitenart.h"
#include "seitensperre.h"
#include "seitenwahl.h"
#include "stammseiten.h"
#include "startgeldzuweisung.h"
#include "turnierfenster.h"
#include "veranstaltungsregelwerk.h"
#include "videoausgabe.h"
#include "server/webserver.h"

#include <memory>

#include <QList>
#include <map>
#include <QPointer>
#include <QSet>
#include <QMainWindow>
#include <QMessageBox>
#include <QString>

#include <QDate>
#include <optional>

class QAction;
class QComboBox;
class QLabel;
class QPushButton;
class QLineEdit;
class QListWidget;
class QMenu;
class QStackedWidget;
class QStatusBar;
class QTimer;
class QTreeWidget;
class QJsonObject;

namespace tz {

class UebersichtSeite;
class PersonalplanSeite;
class Pruefungsfenster;
enum class Sicherungsanlass;
struct Sicherungsergebnis;
class Ausgaben;
class Checkinbetrieb;
class Digianbindung;
class Seitenbereiche;
class Hauptmenue;
class Turnierfensterliste;
class Seitenleiste;
struct Veranstaltungsbefund;
struct Teamaenderung;
class ZeitplanSeite;
class Netzansicht;
class Nuransicht;
class Serverbetrieb;
class Videobetrieb;
class NetzAnbindung;
class UpdateAnbindung;
class AssistentAnbindung;
class DiagnoseAnbindung;
class Netzbetrieb;
class Netzuebernahme;
class LiveExport;
class HeatdrawAusgabe;
class OnlineSender;
class Druckwege;
class Veranstaltungsdatei;
class Verbandsaktionen;
struct GesicherteEingabe;

class Hauptfenster : public QMainWindow {
    Q_OBJECT
public:
    explicit Hauptfenster(QWidget *eltern = nullptr);
    ~Hauptfenster() override;

    const Veranstaltung &veranstaltung() const { return m_veranstaltung; }
    // Ersetzt die Veranstaltung und aktualisiert Anzeige, Titel und Server.
    // Der Dateipfad bleibt unberührt.
    void setzeVeranstaltung(const Veranstaltung &v);
    void ladeAnzeigebilderNeu(); // Zeitplan-Displays
    void zeigeOnlineStand();     // Statuszeile

    // --- Mehrplatz, Stufe 2a (netzdialoge.h) ---------------------------------
    NetzAnbindung *netz() const { return m_netz; }
    UpdateAnbindung *update() const { return m_update; }
    DiagnoseAnbindung *diagnose() const { return m_diagnose; }
    AssistentAnbindung *assistent() const { return m_assistent; }
    // Nur für „Übernehmen“ und „Rückgängig“ eines Vorschlags; danach meldeBearbeitet().
    Veranstaltung &bearbeitbareVeranstaltung() { return m_veranstaltung; }
    void meldeBearbeitet(); // kommt von außen: auch ein eben bedientes Turnierfenster zieht nach
    void meldeTurnierliste() { m_kontext.turnierliste(); } // Turniere, Flächen oder Zeitplan kamen dazu oder fielen weg
    // Im Netz nur, solange niemand Turnierliste oder Flächen bearbeitet; Grund oder leer. Danach vorbereitungLoslassen().
    QString vorbereitungHalten();
    void vorbereitungLoslassen();
    VideoSteuerung *video() const; // nullptr = kein Videofenster offen
    // Verdeckt QMainWindow::statusBar(): Mit nativem Rahmen steht die Zeile unter der Arbeitsseite.
    QStatusBar *statusBar() const { return m_rahmen && m_rahmen->statuszeile() ? m_rahmen->statuszeile() : QMainWindow::statusBar(); }
    // Arbeitsplatz: nur Ansicht (alle Bearbeitungswege gesperrt, nichts wird
    // gespeichert). Einschalten verlässt die offene Veranstaltung (speichert
    // sie vorher); false, wenn das scheitert.
    bool setzeNurAnsicht(bool an);
    bool nurAnsicht() const { return m_nurAnsicht; }
    // Stand vom Hauptrechner übernehmen; die gewählte Seite bleibt.
    void uebernehmeNetzstand(const Veranstaltung &v);
    void setzeNetzHinweis(const QString &text);

    // --- Veranstaltungsordner und Auswahl -----------------------------------
    // Ordner setzen; merken = in den Einstellungen ablegen.
    void setzeVeranstaltungsordner(const QString &pfad, bool merken);
    QString veranstaltungsordner();
    // Speichert die offene Veranstaltung und zeigt die Auswahl. false, wenn
    // der Nutzer abbricht (z. B. Speichern fehlgeschlagen).
    bool zeigeAuswahl();
    bool zeigtAuswahl() const;
    AuswahlSeite *auswahlSeite() const { return m_auswahl; }
    // Sprachwechsel auf der Auswahlseite: main.cpp ersetzt das Fenster durch ein neues.
    bool sprachwechselGewuenscht() const { return m_sprachwechsel; }
    // Öffnet eine Veranstaltungsdatei (ohne Dialoge); die bisherige wird vorher gespeichert.
    bool oeffneVeranstaltungsdatei(const QString &pfad, QString *fehler = nullptr);
    QString pfad() const;
    bool geaendert() const;
    // Sofort speichern (nur mit Dateipfad). Fehler erscheinen in der Statuszeile.
    bool speichereJetzt(QString *fehler = nullptr);
    QString speicherfehler() const; // letzter Versuch gescheitert: warum; sonst leer
    void sichereCodeschluessel(); // Geheimnis der Check-in-Codes, falls die Datei noch keines hat
    // Rechner, an dem das Turnier gerade offen ist; leer = keiner.
    QString turnierBearbeitetVon(int turnierId) const { return m_kontext.turnierBearbeitetVon ? m_kontext.turnierBearbeitetVon(turnierId) : QString(); }
    // Speichert und löst die Datei vom Fenster (danach kein automatisches Speichern).
    bool schliesseDatei();
    bool speicherTaktLaeuft() const;

    // Startet den Webserver (Port ab 8090, in Zweierschritten). false = kein Port frei.
    bool starteServer();
    Webserver &server() { return m_server; }
    const Webserver &server() const { return m_server; }

    // Wählt eine Seite in der Navigation (turnier = Index, -1 für Veranstaltung).
    void zeigeSeite(Seitenart art, int turnier = -1);
    RundenSeite *rundenSeite() const;
    EndrundeSeite *endrundeSeite() const;
    ErgebnisSeite *ergebnisSeite() const;
    TurnierSeite *turnierSeite() const { return m_seiten.turnier; }
    VeranstaltungSeite *veranstaltungSeite() const { return m_seiten.veranstaltung; }
    StartlisteSeite *startlisteSeite() const;
    StarterSeite *starterSeite() const { return m_seiten.starter; }
    WertungsrichterSeite *wertungsrichterSeite() const { return m_seiten.wertungsrichter; }
    TurniereSeite *turniereSeite() const { return m_seiten.turniere; }
    UebersichtSeite *uebersichtSeite() const { return m_seiten.uebersicht; }
    ZeitplanSeite *zeitplanSeite() const { return m_seiten.zeitplan; }
    PersonalplanSeite *personalplanSeite() const { return m_seiten.personalplan; }
    Pruefungsfenster *zeigePruefung();                  // „Veranstaltung prüfen“ (nicht modal)
    void zeigeBefund(const Veranstaltungsbefund &b);    // Sprung zur betroffenen Stelle
    FlaechenSeite *flaechenSeite() const { return m_seiten.flaechen; }
    PanelSeite *panelSeite() const { return m_seiten.panels; }
    QLineEdit *turnierFilter() const;
    QComboBox *tagFilter() const;
    QComboBox *flaechenFilter() const;

    // --- Turnierfenster -----------------------------------------------------
    // Öffnet das Turnier (Index) in einem eigenen Fenster oder holt das schon
    // offene nach vorne.
    TurnierFenster *oeffneTurnierfenster(int turnier);
    QList<TurnierFenster *> turnierfenster() const;
    void schliesseTurnierfenster();
    QListWidget *offeneTurniere() const;
    // Menü „Turnier öffnen“: Tage mit ihren Turnieren, Zustand und Kurzstand.
    void fuelleOeffnenMenue(QMenu *menue);
    // Gleicht Fenster und Hauptfenster sofort ab (sonst entprellt).
    void abgleichen();
    // Netzbetrieb::abgeloest() hat sich geändert: Menü und Hinweis nachziehen.
    void abloesungGeaendert();
    CheckinFenster *oeffneCheckin(int turnier = -1, const QString &tag = {}); // tag: ISO, leer = alle Tage
    // Arbeitsplatz: Antwort auf einen Wertungsrichter-Check-in aus einem Turnierfenster; false, wenn sie zu keinem gehört.
    bool wrCheckinErgebnis(const QString &kennung, bool gebucht, const QString &grund);
    CheckinFenster *checkinFenster() const; // offenes Check-in-Fenster oder nullptr
    // Startgeld buchen (Zahlung oder Rücknahme): Hauptrechner/Einzelplatz ins
    // Modell und sofort speichern, Arbeitsplatz als Auftrag an den Hauptrechner.
    bool bucheStartgeld(const Zahlung &z, QString *fehler = nullptr);
    // Hauptrechner: Check-in-Buchung eines Arbeitsplatzes; bucht, speichert, verteilt.
    bool bucheCheckin(const Checkinbuchung &b, QString *fehler = nullptr);
    // Arbeitsplatz, der das Turnier hält: Buchung in den eigenen Stand eintragen.
    void trageCheckinNach(int turnierId, const Checkinbuchung &b);
    // Fürs reine Check-in-Programm (checkinplatz.h): Fenster als Teil von `eltern`.
    CheckinFenster *bettCheckinEin(QWidget *eltern);
    // Eingebetteter Check-in, der über Nacht offen bleibt: auf den neuen Tag stellen, außer am Platz ist etwas anderes gewählt.
    void zieheCheckintagNach();
    void setzeHeute(const QDate &tag); // Selbsttest: Datum für den Check-in; vor dem Öffnen setzen
    // Videoausgabe (Einblendungen); rein lesend, auch am Arbeitsplatz „nur Ansicht“.
    VideoSteuerung *oeffneVideo(int turnier = -1);
    // Export-Dialoge (exportdialoge.h); turnier -1 = gewähltes bzw. ganze Veranstaltung.
    void oeffneHtmlExport(int turnier = -1);
    LiveExport *liveExport() const;
    OnlineSender *onlineSender() const;
    HeatdrawAusgabe *heatdraw() const;
    void oeffneEsvDatei(int turnier, bool ausfall);
    QTreeWidget *turnierNavigation() const;

    bool regelwerkGeladen() const { return !m_regelwerk->regeln().wettbewerbsarten.empty(); }
    // Prüfsummen-Abweichung beim Öffnen (ADR „Regelwerk als Daten“): Rückfrage
    // „beim gespeicherten Stand bleiben?“; Ersatz für den Selbsttest.
    void setzeRegelwerkRueckfrage(std::function<bool(const QString &, const QString &)> f) { m_regelwerk->setzeFrage(std::move(f)); }
    // Hinweis ohne Wahl (Altdatei ohne eingebetteten Stand); Ersatz für Tests/Selbsttest.
    void setzeRegelwerkMeldung(std::function<void(const QString &, const QString &)> f) { m_regelwerk->setzeMeldung(std::move(f)); }
    // Die Datei steht als „auf einem anderen Rechner geöffnet“ da: trotzdem öffnen? Ersatz für den Selbsttest.
    void setzeSperrfrage(std::function<bool(const QString &, const QString &)> f);
    // Ein anderer hat die Datei geändert, seit dieses Fenster sie gelesen oder geschrieben hat: seinen Stand
    // als Sicherung ablegen und mit dem hier gezeigten überschreiben.
    bool ueberschreibeFremdes(QString *fehler = nullptr);
    // Lader-Warnungen der Regeldateien beim Start (unbekannte Zusatzfelder).
    QStringList regelwerkWarnungen() const { return m_regelwerk->warnungen(); }
    QString regelwerkHinweis() const { return m_regelwerk->hinweis(); }
    const Regelwerk &regelwerk() const { return m_regelwerk->regeln(); }

    // Drucken: jeder Weg endet in der Vorschau (zeigeVorschau), siehe vorschau.h.
    void druckeListe(Liste liste, int turnier);         // Vorschau einer Liste
    // Für Liste::DigiAbgleich, samt der eben erst getippten Änderungen.
    std::shared_ptr<const DigiVergleichsdaten> digiVergleichsdaten(int turnier);
    void oeffneDruckDialog(int turnier, int runde);      // „Listen drucken“ (nicht modal)
    DruckDialog *druckDialog() const;
    // Druck ohne Dialoge: Liste als PDF schreiben. Seitenzahl oder -1.
    int schreibePdf(Liste liste, int turnier, const QString &pfad, QString *fehler = nullptr);

    // Arbeitsplatz „nur Ansicht“: verständlicher Hinweis mit dem Namen des
    // Hauptrechners, soweit bekannt (Statusleiste, Netzwerkleiste).
    QString nurAnsichtText() const;
    // --- Sperrbereiche im Netz (2026-12-21) -----------------------------------
    // Sperrbereich der gewählten Seite („veranstaltung“, „flaechen“,
    // „turniere“, „turnier:<id>“) oder leer (Seite ohne Sperre).
    QString seitenBereich() const;
    // Hinweis über dem Arbeitsbereich („Wird gerade an Rechner … bearbeitet –
    // nur Ansicht“); NetzAnbindung ruft es bei jeder Sperränderung.
    void aktualisiereSeitenHinweis();
    // Antwort auf die Anforderung der Seite (NetzAnbindung); melden = Statuszeile.
    void seitenBereichBeantwortet(const QString &bereich, bool erteilt, const QString &bei, bool melden = true);
    QLabel *seitenHinweis() const;
    // Hauptrechner: Kopf-Ausschnitt eines Sperrinhabers übernehmen, speichern
    // und verteilen. false mit Grund, wenn er nicht anwendbar war.
    // Hauptrechner: Turnier eines Sperrinhabers (Turnierseite/Startliste am
    // Arbeitsplatz) übernehmen, speichern und verteilen.
    bool uebernehmeTurnier(const Turnier &t, const QString &von);
    // Hauptrechner: geht mit der nächsten Speicherung in die Datei, ist für sich keine Änderung der Veranstaltung.
    void setzeNetzstand(const Netzstand &n) { m_veranstaltung.netz = n; }
    // Hauptrechner: am Arbeitsplatz nachgemeldeter Starter (kommt vor seinem Turnier).
    void uebernehmeStarter(const Starter &s);
    QStringList uebernehmeTeam(const Starter &team, const Teamaenderung &a); // wer sich nicht eintragen ließ
    // Arbeitsplatz: noch nicht übertragener Stand von vor einem Absturz oder Adresswechsel.
    void uebernehmeLaufenden(const Turnier &t, const QList<Starter> &neueStarter);
    // Hauptrechner: Turniere mit freigegebenen PINs oder Bögen hält er selbst, dort wird digital gewertet.
    void gleicheDigiSperrenAb();
    bool uebernehmeKopfteil(const QString &bereich, const QJsonObject &teil, const QString &von,
                            const QString &vonKennung = QString(), QString *fehler = nullptr);
    // Prüfliste (2026-12-21): gesicherte, nicht übertragene Eingabe in die
    // offene Veranstaltung übernehmen. Verlangt die Sperre des Bereichs, wenn
    // der Rechner im Netz teilnimmt. Arbeitsplatz: geht als normaler Auftrag
    // an den Hauptrechner (kopfBearbeitet/turnierBearbeitet); sonst speichern
    // und verteilen wie jede Bearbeitung. false mit Grund.
    bool uebernehmeGesicherteEingabe(const GesicherteEingabe &e, QString *fehler = nullptr);
    // Turnierliste kurz für eine Aktion halten (Löschen/Anlegen eines
    // Turniers). Leer = gehalten (danach turnierlisteLoslassen), sonst Grund.
    // Menü Turnier: Offizielle und Startliste des gewählten Turniers aus der WDSF-Datenbank.
    void pruefeEsvMeldestand();         // Hinweis beim Öffnen, wenn der finale Stand fehlt
    // Vom Gerät gemeldetes Paar in die laufende Runde nehmen und die Bögen neu freigeben (WDSF 7.21).
    bool nimmFehlendesPaarAuf(int turnierId, int rundenIndex, int startnummer, const QString &wer);
    QString turnierlisteHalten();
    void turnierlisteLoslassen();
    // Menü „Hilfe“: Liste der Tastenkürzel (aus den Menüs gelesen); öffentlich für den Selbsttest.
    QString tastenkuerzelText() const;
    QLabel *veranstaltungsKopf() const;

signals:
    // Änderung oder neuer Stand (der Hauptrechner verteilt ihn im Netz).
    void standGeaendert();
    // Sicherung wiederhergestellt oder Datei geöffnet: nicht weitergearbeitet, sondern ersetzt.
    void standErsetzt();

private:
    void oeffne();
    bool speichern();
    bool speichernUnter();
    bool verlasseVeranstaltung();
    void zeigeArbeitsbereich();
    void wechsleSprache();
    void fuelleOffeneListe();
    void aktualisiereNavigationsfarben();
    void rahmenaktion(const QString &name);
    int gewaehltesTurnier() const;
    QString druckOrdner() const;
    void neuesTurnier();
    // nutzer = false: Änderung aus dem Netz, Filter und Rollstand bleiben.
    void baueNavigation(Seitenart art, int turnier, bool nutzer = true);
    Seitenwahl seitenwahl() const;
    // Dieselbe Seite nach dem Modellwechsel; Turnier weg: Übersicht mit Meldung.
    void zeigeWieder(const Seitenwahl &w);
    void zieheLeisteNach();
    void bearbeitet();
    void startgelderFestlegen();
    void aktualisiereTitel();
    void fehler(const QString &titel, const QString &text);

    Veranstaltung m_veranstaltung;
    std::unique_ptr<Veranstaltungsregelwerk> m_regelwerk; // Regelwerk der Fassung der Veranstaltung
    Kontext m_kontext;
    Startgeldverlauf m_startgeldVerlauf; // zum Zurücknehmen, nur für die geöffnete Veranstaltung
    Webserver m_server;
    std::unique_ptr<Serverbetrieb> m_serverbetrieb;
    Arbeitsseiten m_seiten;

    AuswahlSeite *m_auswahl = nullptr;
    bool m_sprachwechsel = false;
    Seitenleiste *m_leiste = nullptr;
    QPointer<Fensterrahmen> m_rahmen; // wird beim Zerstören vor später angelegten Kindern gelöscht; die fragen evtl. noch nach der Statuszeile
    bool m_ausNetz = false; // bearbeitet() für ein Turnier vom Arbeitsplatz: nur dessen Fenster nachladen
    QPointer<Pruefungsfenster> m_pruefung;
    bool m_wirdGeladen = false; // standGeaendert kommt vom Öffnen, nicht von einer Änderung

    NetzAnbindung *m_netz = nullptr;     // Mehrplatz Stufe 2a
    UpdateAnbindung *m_update = nullptr;
    DiagnoseAnbindung *m_diagnose = nullptr;
    AssistentAnbindung *m_assistent = nullptr;
    bool m_nurAnsicht = false;
    void nurAnsichtAktionen();
    void schalteMenues(bool nurLesen);
    void merkeDruck(Liste liste, int turnier);
    // Sperrbereiche (2026-12-21): Anfordern bei der ersten Eingabe auf der
    // Seite, Freigeben beim Verlassen der Seite/Veranstaltung.
    QObject *m_seitenSperre = nullptr;
    Netzbetrieb *aktiverNetzbetrieb() const;

    Verbandsaktionen *m_verband = nullptr;
    Druckwege *m_druck = nullptr;
    Ausgaben *m_ausgaben = nullptr;
    Seitenbereiche *m_bereiche = nullptr;
    Hauptmenue *m_menue = nullptr;
    Videobetrieb *m_video = nullptr;
    Nuransicht *m_ansicht = nullptr;
    Netzansicht *m_netzansicht = nullptr;
    Turnierfensterliste *m_turnierfenster = nullptr;
    Digianbindung *m_digis = nullptr;
    Checkinbetrieb *m_checkin = nullptr;
    std::unique_ptr<Netzuebernahme> m_netzuebernahme;
    Veranstaltungsdatei *m_datei = nullptr;
    Fensterzugang fensterzugang(); // für die herausgelösten Teile

    // Aufbau, in der Reihenfolge des Konstruktors
    void baueTeile();
    void baueMenues();
    void richteServerEin();
    void verbindeKontext();
    void verbindeDruckUndCheckin();
    void verbindeAblaufaktionen();
    QString veroeffentlicheSofort();
    void setzeProgrammstil();
    void baueLeiste();
    QWidget *baueSeitenrahmen();
    void baueAuswahl();
    void baueStatusanzeigen();
    void baueNetzansicht();

protected:
    void closeEvent(QCloseEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
};

} // namespace tz
