// Hauptfenster des Turnierbüros. Beim Start die Auswahl der Veranstaltungen
// im Veranstaltungsordner des Rechners; nach dem Öffnen links die Navigation
// (oben die Veranstaltung mit ihren Einstellungsseiten und die Starter,
// darunter die filterbare Turnierliste je mit Startliste/Runden/Ergebnis),
// rechts die Arbeitsseite. Änderungen werden entprellt automatisch in die
// Veranstaltungsdatei gespeichert.
#pragma once

#include "auswahl.h"
#include "checkin.h"
#include "druckdialog.h"
#include "druck/druck.h"
#include "daten/dateisperre.h"
#include "einstellungsseiten.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"
#include "runden.h"
#include "seiten.h"
#include "seitensperre.h"
#include "stammseiten.h"
#include "startgeldzuweisung.h"
#include "turnierfenster.h"
#include "videoausgabe.h"
#include "server/digisuche.h"
#include "server/webserver.h"

#include <memory>

#include <QElapsedTimer>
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
class QTreeWidgetItem;
class QToolBar;
class QVBoxLayout;
class QJsonObject;

namespace tz {

class UebersichtSeite;
class PersonalplanSeite;
class Pruefungsfenster;
enum class Sicherungsanlass;
struct Sicherungsergebnis;
struct Turnierfilter;
struct Veranstaltungsbefund;
struct Teamaenderung;
class ZeitplanSeite;
class NativRahmen;
class NetzAnbindung;
class UpdateAnbindung;
class AssistentAnbindung;
class DiagnoseAnbindung;
class Netzbetrieb;
class LiveExport;
class TvLiveExport;
class FeedAusgabe;
class OnlineSender;
struct GesicherteEingabe;

enum class Seitenart {
    Veranstaltung, Wertungsrichter, Offizielle, Starter, Turnier, Startliste, Runden, Ergebnis,
    Turniere, Flaechen, Panels, Uebersicht, Zeitplan, Personalplan,
    Video // keine Seite: öffnet das Fenster der Videoausgabe
};

class Hauptfenster : public QMainWindow {
    Q_OBJECT
public:
    explicit Hauptfenster(QWidget *eltern = nullptr);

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
    void meldeBearbeitet()
    {
        m_kontext.geaendert();
        m_abgleichQuellen.clear(); // kommt von außen: auch ein eben bedientes Turnierfenster zieht nach
    }
    void meldeTurnierliste() { m_kontext.turnierliste(); } // Turniere, Flächen oder Zeitplan kamen dazu oder fielen weg
    // Im Netz nur, solange niemand Turnierliste oder Flächen bearbeitet; Grund oder leer. Danach vorbereitungLoslassen().
    QString vorbereitungHalten();
    void vorbereitungLoslassen();
    VideoSteuerung *video() const { return m_video; }
    // Verdeckt QMainWindow::statusBar(): Mit nativem Rahmen steht die Zeile unter der Arbeitsseite.
    QStatusBar *statusBar() const { return m_statuszeile ? m_statuszeile : QMainWindow::statusBar(); }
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
    QString pfad() const { return m_pfad; }
    bool geaendert() const { return m_geaendert; }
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
    TurnierSeite *turnierSeite() const { return m_turnierSeite; }
    VeranstaltungSeite *veranstaltungSeite() const { return m_veranstaltungSeite; }
    StartlisteSeite *startlisteSeite() const;
    StarterSeite *starterSeite() const { return m_starter; }
    WertungsrichterSeite *wertungsrichterSeite() const { return m_wertungsrichter; }
    TurniereSeite *turniereSeite() const { return m_turniere; }
    UebersichtSeite *uebersichtSeite() const { return m_uebersicht; }
    ZeitplanSeite *zeitplanSeite() const { return m_zeitplan; }
    PersonalplanSeite *personalplanSeite() const { return m_personalplan; }
    Pruefungsfenster *zeigePruefung();                  // „Veranstaltung prüfen“ (nicht modal)
    void zeigeBefund(const Veranstaltungsbefund &b);    // Sprung zur betroffenen Stelle
    FlaechenSeite *flaechenSeite() const { return m_flaechen; }
    PanelSeite *panelSeite() const { return m_panels; }
    QLineEdit *turnierFilter() const { return m_filter; }
    QComboBox *tagFilter() const { return m_tagFilter; }
    QComboBox *flaechenFilter() const { return m_flaechenFilter; }

    // --- Turnierfenster -----------------------------------------------------
    // Öffnet das Turnier (Index) in einem eigenen Fenster oder holt das schon
    // offene nach vorne.
    TurnierFenster *oeffneTurnierfenster(int turnier);
    QList<TurnierFenster *> turnierfenster() const;
    void schliesseTurnierfenster();
    QListWidget *offeneTurniere() const { return m_offeneListe; }
    // Menü „Turnier öffnen“: Tage mit ihren Turnieren, Zustand und Kurzstand.
    void fuelleOeffnenMenue(QMenu *menue);
    // Gleicht Fenster und Hauptfenster sofort ab (sonst entprellt).
    void abgleichen();
    // Netzbetrieb::abgeloest() hat sich geändert: Menü und Hinweis nachziehen.
    void abloesungGeaendert();
    CheckinFenster *oeffneCheckin(int turnier = -1, const QString &tag = {}); // tag: ISO, leer = alle Tage
    // Arbeitsplatz: Antwort auf einen Wertungsrichter-Check-in aus einem Turnierfenster; false, wenn sie zu keinem gehört.
    bool wrCheckinErgebnis(const QString &kennung, bool gebucht, const QString &grund);
    CheckinFenster *checkinFenster() const { return m_checkin; } // offenes Check-in-Fenster oder nullptr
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
    void setzeHeute(const QDate &tag) { m_heute = tag; } // Selbsttest: Datum für den Check-in; vor dem Öffnen setzen
    // Videoausgabe (Einblendungen); rein lesend, auch am Arbeitsplatz „nur Ansicht“.
    VideoSteuerung *oeffneVideo(int turnier = -1);
    // Export-Dialoge (exportdialoge.h); turnier -1 = gewähltes bzw. ganze Veranstaltung.
    void oeffneHtmlExport(int turnier = -1);
    LiveExport *liveExport() const { return m_liveExport; }
    OnlineSender *onlineSender() const { return m_online; }
    void oeffneEsvDatei(int turnier, bool ausfall);
    QTreeWidget *turnierNavigation() const { return m_turnierNav; }

    bool regelwerkGeladen() const { return !m_regelwerk.wettbewerbsarten.empty(); }
    // Prüfsummen-Abweichung beim Öffnen (ADR „Regelwerk als Daten“): Rückfrage
    // „beim gespeicherten Stand bleiben?“; Ersatz für den Selbsttest.
    void setzeRegelwerkRueckfrage(std::function<bool(const QString &, const QString &)> f) { m_regelwerkFrage = std::move(f); }
    // Hinweis ohne Wahl (Altdatei ohne eingebetteten Stand); Ersatz für Tests/Selbsttest.
    void setzeRegelwerkMeldung(std::function<void(const QString &, const QString &)> f) { m_regelwerkMeldung = std::move(f); }
    // Die Datei steht als „auf einem anderen Rechner geöffnet“ da: trotzdem öffnen? Ersatz für den Selbsttest.
    void setzeSperrfrage(std::function<bool(const QString &, const QString &)> f) { m_sperrfrage = std::move(f); }
    // Ein anderer hat die Datei geändert, seit dieses Fenster sie gelesen oder geschrieben hat: seinen Stand
    // als Sicherung ablegen und mit dem hier gezeigten überschreiben.
    bool ueberschreibeFremdes(QString *fehler = nullptr);
    // Lader-Warnungen der Regeldateien beim Start (unbekannte Zusatzfelder).
    QStringList regelwerkWarnungen() const { return m_regelwerkWarnungen; }
    QString regelwerkHinweis() const { return m_regelwerkHinweis; }
    const Regelwerk &regelwerk() const { return m_regelwerk; }

    // Drucken: jeder Weg endet in der Vorschau (zeigeVorschau), siehe vorschau.h.
    void druckeListe(Liste liste, int turnier);         // Vorschau einer Liste
    // Für Liste::DigiAbgleich, samt der eben erst getippten Änderungen.
    std::shared_ptr<const DigiVergleichsdaten> digiVergleichsdaten(int turnier);
    void oeffneDruckDialog(int turnier, int runde);      // „Listen drucken“ (nicht modal)
    void oeffneDesigner(LayoutArt art);                 // Urkunden-/Startnummerndesigner (Menü „Drucken“)
    DruckDialog *druckDialog() const { return m_druckDialog; }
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
    QLabel *seitenHinweis() const { return m_seitenHinweis; }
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
    void esvAusfaelleMelden();         // alle noch nicht gemeldeten Ausfälle (additiv 2026-12-26)
    void esvStartlisteAktualisieren(); // Startliste der ESV noch einmal laden (additiv 2026-12-26)
    void pruefeEsvMeldestand();         // Hinweis beim Öffnen, wenn der finale Stand fehlt
    void wdsfUebernehmen(bool nurOffizielle = false);
    void wdsfAktualisieren(); // alle WDSF-Turniere der Veranstaltung
    // Vom Gerät gemeldetes Paar in die laufende Runde nehmen und die Bögen neu freigeben (WDSF 7.21).
    bool nimmFehlendesPaarAuf(int turnierId, int rundenIndex, int startnummer, const QString &wer);
    void wdsfLizenzen();      // Bestand herunterladen, Lizenzen prüfen, im Bestand suchen
    void esvRangliste();
    void wdsfRangliste();     // Weltrangliste und Sternpaare zum gewählten Turnier
    void wdsfOffizielleHochladen(); // Wertungsgericht, Chairperson, Protokoll und Musik des gewählten Turniers zur WDSF
    void wdsfHochladen();     // Ergebnisse des gewählten Turniers zur WDSF, mit Vorschau, Bestätigung und Programmlizenz
    bool tafTurnierGewaehlt(int index); // sagt es auch: kein Austausch mit der WDSF
    void zeigeWdsfKnopf();
    QPushButton *m_wdsfKnopf = nullptr;
    void zeigeLizenz();         // Hilfe → Programmlizenz …
    void zeigeLizenzhinweis();  // Statuszeile: ESV-Turniere, aber keine Programmlizenz zum Senden
    QPushButton *m_lizenzKnopf = nullptr;
    QString turnierlisteHalten();
    void turnierlisteLoslassen();
    // Menü „Hilfe“: Liste der Tastenkürzel (aus den Menüs gelesen); öffentlich für den Selbsttest.
    QString tastenkuerzelText() const;
    QLabel *veranstaltungsKopf() const { return m_marke; }

signals:
    // Änderung oder neuer Stand (der Hauptrechner verteilt ihn im Netz).
    void standGeaendert();
    // Sicherung wiederhergestellt oder Datei geöffnet: nicht weitergearbeitet, sondern ersetzt.
    void standErsetzt();

private:
    void zeigeLigatabelle();
    void zeigeSerienwertung();
    void oeffne();
    bool speichern();
    bool speichernUnter();
    void automatischSpeichern();
    void meldeSpeicherfehler(const QString &meldung);
    bool verlasseVeranstaltung();
    void zeigeArbeitsbereich();
    void oeffneCheckinHeute();
    void wechsleSprache();
    void filtereTurniere();
    void passeLeistenbreiteAn(); // Turniernamen der Liste ungekürzt, soweit das Fenster es hergibt
    void fuelleTurnierFilter();   // Auswahl für Tag und Fläche aus der Veranstaltung
    void hebeTurnierFilterAuf();  // Text, Tag und Fläche zurücksetzen
    Turnierfilter gewaehlterFilter() const;
    QTreeWidgetItem *aktuellesItem() const;
    void navigationsBaumGewaehlt(QTreeWidget *baum);
    void aenderungAusFenster(TurnierFenster *f);
    void fuelleOffeneListe();
    void aktualisiereNavigationsfarben();
    void aktualisiereNavigationszeilen();
    // Nativer Rahmen (nativ/nativrahmen.h): Die Qt-Bäume bleiben das Modell der
    // Navigation, der Rahmen zeigt sie an und meldet Klicks zurück.
    void verbindeRahmen();
    void baueBearbeitenMenue();
    void baueFensterMenue();
    void spiegeleNavigation();
    void waehleNavigation(const QString &id);
    int gewaehltesTurnier() const;
    QString druckOrdner() const;
    void neuesTurnier();
    // nutzer = false: Änderung aus dem Netz, Filter und Rollstand bleiben.
    void baueNavigation(Seitenart art, int turnier, bool nutzer = true);
    // Gezeigte Seite unabhängig von Baum und Index, um sie nach einem Wechsel
    // des Modells wiederzufinden.
    struct Seitenwahl {
        Seitenart art;
        int turnierId = 0;
        int index = -1; // Turnier
    };
    Seitenwahl seitenwahl() const;
    // Dieselbe Seite nach dem Modellwechsel; Turnier weg: Übersicht mit Meldung.
    void zeigeWieder(Seitenwahl w);
    void zieheLeisteNach();
    QTreeWidgetItem *fuelleNavigation(Seitenart art, int turnier);
    std::vector<Turniergruppe> aktuelleGruppen() const;
    void gruppiereNeu();
    bool gruppeOffen(const QString &schluessel) const;
    void passeNavigationshoeheAn();
    void navigationGewaehlt();
    void bearbeitet();
    void startgelderFestlegen();
    void aktualisiereTitel();
    bool frageVerwerfen();
    void fehler(const QString &titel, const QString &text);

    Veranstaltung m_veranstaltung;
    Regelwerk m_regelwerk;                       // Regelwerk der Fassung der Veranstaltung
    std::function<bool(const QString &, const QString &)> m_regelwerkFrage;
    std::function<void(const QString &, const QString &)> m_regelwerkMeldung;
    QStringList m_regelwerkWarnungen;
    QString m_regelwerkHinweis;
    bool pruefeRegelwerksstand(Veranstaltung &v);
    void waehleRegelwerk();
    Kontext m_kontext;
    Startgeldverlauf m_startgeldVerlauf; // zum Zurücknehmen, nur für die geöffnete Veranstaltung
    QString m_pfad;
    std::unique_ptr<Dateisperre> m_sperre; // solange m_pfad geöffnet ist
    Dateistand m_dateistand;               // zuletzt gelesen oder geschrieben
    std::function<bool(const QString &, const QString &)> m_sperrfrage;
    QPointer<QMessageBox> m_fremdBox;
    bool m_fremdGemeldet = false;
    bool sperreDatei(const QString &pfad, std::unique_ptr<Dateisperre> &sperre, QString *fehler);
    void loeseDatei(); // m_pfad samt Sperre und Stand vergessen
    void zeigeNichtGespeichert(const QString &meldung);
    void meldeFremdeAenderung(const QString &meldung);
    bool m_geaendert = false;
    Webserver m_server;
    DigiSuche m_digiSuche; // die Digi-App findet diesen Rechner von selbst
    QTimer *m_serverTakt = nullptr;

    QStackedWidget *m_zentral = nullptr;
    QStatusBar *m_statuszeile = nullptr;
    NativRahmen *m_rahmen = nullptr; // nullptr = Qt-Navigation
    bool m_spiegelnGeplant = false;
    AuswahlSeite *m_auswahl = nullptr;
    bool m_sprachwechsel = false;
    QWidget *m_arbeit = nullptr;
    QTreeWidget *m_navigation = nullptr;   // Starter, Stammdaten
    QTreeWidget *m_turnierNav = nullptr;   // Turniere
    // Eintrag der gezeigten Seite. Ein Klick auf einen Gruppenkopf leert die
    // Auswahl des Baums; Seite und Sperrbereich hängen deshalb nur hieran.
    QTreeWidgetItem *m_gewaehlt = nullptr;
    QLineEdit *m_filter = nullptr;
    QComboBox *m_tagFilter = nullptr;       // Daten: ISO-Tag, leer = alle Tage
    QComboBox *m_flaechenFilter = nullptr;  // Daten: Flächen-ID, -1 = alle Flächen
    QLabel *m_turnierKopf = nullptr;
    QLabel *m_marke = nullptr; // Kopf der Navigation: Name der Veranstaltung
    void zeigeKurzanleitung();
    void zeigeTastenkuerzel();
    void zeigeUeber();
    QTreeWidgetItem *m_stammdaten = nullptr;  // klappbare Gruppe in m_navigation
    std::vector<Turniergruppe> m_gruppen;     // Stand der Turniernavigation
    QHash<QString, bool> m_klappwunsch;       // Gruppenschlüssel -> vom Nutzer auf/zu
    QStackedWidget *m_stapel = nullptr;
    TurniereSeite *m_turniere = nullptr;
    UebersichtSeite *m_uebersicht = nullptr;
    ZeitplanSeite *m_zeitplan = nullptr;
    PersonalplanSeite *m_personalplan = nullptr;
    FlaechenSeite *m_flaechen = nullptr;
    PanelSeite *m_panels = nullptr;
    QTimer *m_speicherTakt = nullptr;
    QElapsedTimer m_offenSeit; // erste noch nicht gespeicherte Änderung
    QLabel *m_speicherStatus = nullptr;
    bool m_speicherFehlerGemeldet = false;
    QList<QAction *> m_arbeitsAktionen;
    QList<QAction *> m_offenAktionen;    // brauchen nur eine geöffnete Veranstaltung (Check-in, Startgeld)
    QList<QAction *> m_designerAktionen; // ändern die Veranstaltung: nicht am Arbeitsplatz „nur Ansicht“
    QList<QPointer<TurnierFenster>> m_fenster;
    QPointer<TurnierFenster> m_aktivesFenster;
    QListWidget *m_offeneListe = nullptr;
    QLabel *m_offenKopf = nullptr;
    QTimer *m_abgleichTakt = nullptr;
    QSet<TurnierFenster *> m_abgleichQuellen; // Fenster, aus denen Änderungen kamen
    bool m_abgleichAusHaupt = false;
    TurnierFenster *m_quelleJetzt = nullptr;
    bool m_ausNetz = false; // bearbeitet() für ein Turnier vom Arbeitsplatz: nur dessen Fenster nachladen
    QSet<int> m_digiSperren;
    VeranstaltungSeite *m_veranstaltungSeite = nullptr;
    WertungsrichterSeite *m_wertungsrichter = nullptr;
    OffizielleSeite *m_offizielle = nullptr;
    StarterSeite *m_starter = nullptr;
    TurnierSeite *m_turnierSeite = nullptr;
    StartlisteSeite *m_startliste = nullptr;
    RundenSeite *m_runden = nullptr;
    ErgebnisSeite *m_ergebnis = nullptr;
    QLabel *m_adresse = nullptr;
    QPointer<DruckDialog> m_druckDialog;
    QPointer<Pruefungsfenster> m_pruefung;
    void baueCheckin(QWidget *eltern);
    QString checkinTagHeute() const;
    void zeigeStartlisteNeu();
    QPointer<CheckinFenster> m_checkin;
    std::optional<QString> m_checkinTag; // zuletzt selbst eingestellt, nur eingebettet
    QDate m_heute;
    OnlineSender *m_online = nullptr;   // Zeitplan ans Online-Tool
    QLabel *m_onlineStatus = nullptr;
    QToolButton *m_webStatus = nullptr; // Stand der Webseiten im Netz, mit Menü
    void zeigeWebStand();
    LiveExport *m_liveExport = nullptr; // automatischer Webseiten-Export nach jeder Runde
    TvLiveExport *m_tvExport = nullptr; // Dateien für die Fernsehgrafik, ebenso
    FeedAusgabe *m_feed = nullptr, *m_feedRegie = nullptr; // Ergebnisdaten, öffentlich und vorab für die Regie
    bool m_wirdGeladen = false; // standGeaendert kommt vom Öffnen, nicht von einer Änderung
    QPointer<VideoSteuerung> m_video;
    QAction *m_videoAktion = nullptr;

    NetzAnbindung *m_netz = nullptr;     // Mehrplatz Stufe 2a
    UpdateAnbindung *m_update = nullptr;
    DiagnoseAnbindung *m_diagnose = nullptr;
    AssistentAnbindung *m_assistent = nullptr;
    bool m_nurAnsicht = false;
    QToolBar *m_netzLeiste = nullptr;
    QLabel *m_netzHinweis = nullptr;
    QObject *m_ansichtsSperre = nullptr;
    void nurAnsichtAktionen();
    void schalteNebenAktionen();
    void merkeDruck(Liste liste, int turnier);
    // Sperrbereiche (2026-12-21): Anfordern bei der ersten Eingabe auf der
    // Seite, Freigeben beim Verlassen der Seite/Veranstaltung.
    QObject *m_seitenSperre = nullptr;
    QLabel *m_seitenHinweis = nullptr;
    Netzbetrieb *aktiverNetzbetrieb() const;
    bool apBearbeitbar(const QString &bereich) const;
    bool seiteEingabe(QWidget *w, bool anfordern); // true = Eingabe schlucken
    Seitenlage seitenlage(const Netzbetrieb *nb, const QString &bereich) const;
    Seitensperre::Wege sperrwege();
    Seitensperre m_bereichssperre{sperrwege()};

    // Aufbau, in der Reihenfolge des Konstruktors
    void meldeRegelwerkeAn();
    void richteServerEin();
    void verbindeDigis();
    Runde *aktuelleRunde(int id, int ri);
    QString digiAbgabeHindernis(const DigiFreigabe &f, int wr); // leer = Bogen darf kommen
    void uebernehmeDigiBogen(int id, int ri, int wr, int tanz);
    void digiRundeFreigegeben(int id, int ri, int tanz);
    QString starteBlockVomTablet(int id, bool zurueck);
    QString bucheCheckinVomTerminal(const Checkinbuchung &b);
    bool darfDigiEntsperren(const DigiBogen &b);
    void digiBogenEntsperrt(int id, int ri, int wr, int tanz, const QString &begruendung, const QString &wer);
    void digiPaarFehlt(int id, int ri, int wr, int nr);
    void verbindeKontext();
    void verbindeDruckUndCheckin();
    void baueAusgaben(); // Webseiten, Fernsehgrafik, Ergebnisdaten, Online-Tool
    void verbindeAblaufaktionen();
    bool sichereJetzt(Sicherungsanlass anlass, QString *fehler);
    QString veroeffentlicheSofort();
    void setzeProgrammstil();
    QWidget *baueLeiste();
    QTreeWidget *richteBaumEin(const QString &name, QTreeWidget *b);
    void baueStammdatenNavigation();
    void baueTurnierfilter(QVBoxLayout *layout);
    void baueTurniernavigation(QVBoxLayout *layout);
    void baueOffeneListe(QVBoxLayout *layout);
    void baueOeffnenKnopf(QVBoxLayout *layout);
    void baueSeiten();
    void verbindeUebersicht();
    QWidget *baueSeitenrahmen();
    void baueArbeitsteiler(QWidget *leiste, QWidget *seitenRahmen);
    void baueAuswahl();
    void baueZentral(QWidget *seitenRahmen);
    void baueNativeStatuszeile(QVBoxLayout *seitenLayout, QVBoxLayout *zentralLayout);
    void baueStatusanzeigen();
    void baueSicherungsstatus();
    void zeigeSicherung(QLabel *status, const Sicherungsergebnis &r, Sicherungsanlass a);
    void baueStatusknoepfe();
    void baueWebstatus();
    void aktualisiereWebseiten();
    void baueTakte();
    void baueDateimenue();
    void zeigeSicherungen();
    void legeTvExportOrdnerFest();
    void zeigeErgebnisdaten();
    void baueProgrammeintraege(QMenu *datei);
    void baueTurniermenue();
    void setzeChairKennwort();
    void baueVerbandseintraege(QMenu *turnier); // ESV und WDSF
    void baueDruckmenue();
    void baueHilfemenue();

protected:
    void closeEvent(QCloseEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
};

} // namespace tz
