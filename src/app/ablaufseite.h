// Geführter Turnierablauf im Turnierfenster (steht im Reiter der laufenden Runde, davor in „Check-in“, danach in „Abschluss“): ein Schritt
// nach dem anderen von der Prüfung vor dem Start bis zum Turnierende, für ein
// Einzelturnier mit Papierwertung. Oben Turnier, Runde und Schritt; unten
// „Zurück“ (reine Navigation), „Sonderfall …“ (Menü mit allem Seltenen), der
// Stand in einer Zeile und „Weiter“. Rechts alle Unterlagen des
// Schritts (jede öffnet die Vorschau). Die Steuerung steckt in kern/ablauf (ohne Oberfläche); die
// Seite zeigt sie an und fragt nach, wo etwas ersetzt würde. Der Stand liegt
// im Turnier (Turnier::ablauf) und wird mit der Veranstaltung gespeichert.
#pragma once

#include "druck/druck.h"
#include "eingabetabelle.h"
#include "kern/personalplan.h"
#include "kern/ablauf.h"
#include "auslosungstext.h"
#include "papierstand.h"
#include "unterlagenliste.h"
#include "zettelpruefung.h"
#include "wrausfalldialog.h"
#include "statuszeile.h"
#include "zetteltabelle.h"
#include "seiten.h"
#include "vorschau.h"

#include <QElapsedTimer>
#include <QRandomGenerator>
#include <QTableWidget>

#include <functional>
#include <optional>
#include <random>
#include <string>
#include <map>
#include <tuple>
#include <utility>

class QGridLayout;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QGroupBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTimer;

namespace tz {

class DigiSeite;
enum class Farbrolle;
struct AjsZettelstand;
struct Beschlussrahmen;
struct Nachmeldung;
struct Stichrundenanlass;

class RundenSeite;
class Tanzmaske;
class ZettelLeiste;
class WrAnwesenheitsliste;
class AjsRundenDialog;
class AufstellungsDialog;
enum class AjsDialogSeite;

class AblaufSeite : public Seite {
    Q_OBJECT
public:
    AblaufSeite(Kontext &k, RundenSeite *runden, QWidget *eltern = nullptr);
    void zeige(int turnier) override;


    // „Weiter“ mit allen Übergängen (Turnier beginnen, Runden anlegen,
    // abschließen); false, wenn gesperrt oder abgelehnt.
    bool weiter();
    // Von der Seite „Runden“ aus, solange es keine Runde gibt: Turnier beginnen und die erste Runde anlegen, mit denselben Prüfungen
    // und Rückfragen wie Schritt für Schritt. Ist niemand eingecheckt, tanzen alle Gemeldeten (Nachtrag eines getanzten Turniers).
    // false: `grund` nennt das Hindernis; leer = in einer Rückfrage abgebrochen.
    bool beginneMitErsterRunde(int turnier, QString *grund);
    void zurueck();

    // Ersatz für Dialoge (Selbsttest): Rückfrage Ja/Nein, Texteingabe, Meldung, Uhr.
    void setzeRueckfrage(std::function<bool(const QString &, const QString &)> f) { m_frage = std::move(f); }
    bool testAjsFolgerunde();  // Testmodus: Folgerunde einer AJS-Runde ohne Dialog
    void setzeTexteingabe(std::function<QString(const QString &, const QString &)> f) { m_text = std::move(f); }
    // Turnierleiter umstellen wie in der Auswahl (Selbsttest); Rückfrage über setzeTexteingabe.
    QComboBox *turnierleiterWahl() const { return m_tl; }
    // Aufstellungen der anstehenden Runde (Formation, Gruppe; docs/anforderungen-dtv.md 2.10).
    // `online`: gleich nachsehen, welche Teams bei der ESV aufgestellt haben.
    void aufstellungen(bool online = false);
    // Für Prüfungen ohne Dialog: Tänze der laufenden Runde in neuer Folge.
    bool setzeTanzfolgeDerRunde(const std::vector<std::string> &taenze);
    QPushButton *tanzfolgeKnopf() const { return m_tanzfolge; }
    // „Tanz weglassen …“ ohne Dialog; `tanz` leer = wieder alle. Fragt nach, wenn die Auslosung betroffen ist.
    bool lasseTanzDerRundeWeg(const std::string &tanz, const QString &entschiedenVon);
    QPushButton *tanzWeglassenKnopf() const { return m_tanzWeglassen; }
    QPushButton *onlineKnopf(bool vorDemTurnier) const { return vorDemTurnier ? m_onlineVorher : m_onlineRunde; }
    QPushButton *aufstellungKnopf(bool vorDemTurnier) const { return vorDemTurnier ? m_aufstellungVorher : m_aufstellungRunde; }
    void waehleTurnierleiter(int index);
    // Kombiniertes Turnier (TSO F I 6.1/6.2), Schritt „Prüfung“: Partnerturnier,
    // Genehmigung, Knöpfe; Teilergebnisse im Endrundenergebnis (auch Selbsttest).
    QComboBox *kombiPartner() const { return m_kombiPartner; }
    QLineEdit *kombiGenehmigtVon() const { return m_kombiVon; }
    QLineEdit *kombiGenehmigtAm() const { return m_kombiAm; }
    QPushButton *kombiKnopf() const { return m_kombiKnopf; }
    QPushButton *kombiLoesenKnopf() const { return m_kombiLoesen; }
    QLabel *kombiText() const { return m_kombiText; }
    QLabel *teilergebnisAnzeige() const { return m_teilErgebnis; }
    void setzeMeldung(std::function<void(const QString &, const QString &)> f) { m_meldung = std::move(f); }
    void setzeUhr(std::function<std::string()> f) { m_uhr = std::move(f); }

signals:
    void starterGewuenscht(); // es fehlen Meldungen: Startliste zeigen und Starter hinzufügen

protected:
    void keyPressEvent(QKeyEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override; // Zettel, Tanzmaske, Schnelleingabe: erst die Frage zum gedruckten Zettel

public:

    // Ohne Dialog (Knöpfe rufen sie nach ihrer Abfrage; auch Selbsttest).
    void setzeAnwesenheit(int startnummer, Anwesenheit a);
    QSpinBox *vorgabe() const { return m_vorgabe; } // Selbsttest
    void alleAnwesend();
    bool losePartnerDerRunde(); // Jack & Jill (kern/partnerlosung.h)
    bool lose(int gruppen, int ri = -1); // -1: laufende Runde; sonst eine spätere mit Vorträgen (spaetereVortragsrunde)
    // Startfolge eines Vortragswettbewerbs selbst bestimmen (ohne Dialog; Rückfrage, wenn schon eine vorliegt).
    bool legeStartfolgeFest(const std::vector<int> &folge, int ri = -1);
    // Startfolgen der Solotänze eines Finales selbst bestimmen, je Solotanz eine (ohne Dialog; Rückfrage wie oben).
    bool legeSolofolgenFest(const std::vector<std::vector<int>> &folgen);
    // Nach der Vorrunde stehen Kleines und Großes Finale fest: Vor dem Kleinen lässt sich auch die Startfolge des
    // Großen schon losen. Nächste angelegte Runde mit Vorträgen nach der laufenden, sonst -1.
    int spaetereVortragsrunde() const;
    void trageAusfallEin(const Rundenausfall &a);
    // Rückzug vor der Runde zurücknehmen (Rückfrage, Vermerk); false, wenn abgelehnt oder gesperrt.
    bool nimmRueckzugZurueckMitFrage(int startnummer);
    // Starter dieses Turniers vorläufig sperren (kern/paarsperre.h) bzw. die Sperre aufheben; 0 = Auswahl zeigen.
    void sperreDialog(bool aufheben, int startnummer = 0);
    bool nimmNachrueckenZurueckMitFrage(); // mit dem Knopf Nachgerückte (nicht für ein bestimmtes Paar)
    // Mehrplatzbetrieb: An einem anderen Rechner wird bearbeitet, hier nur ansehen und blättern.
    void setzeNurAnsicht(bool an);
    // Schrittbegrenzung (TSO F I 10) in der aktuellen Runde; ohne Dialog (Selbsttest).
    void trageSchrittvermerkEin(int startnummer, bool disqualifikation);
    // Wie trageSchrittvermerkEin; liegt in dieser Turnierart schon eine Verwarnung vor, wird aus einer
    // weiteren nach Rückfrage die Disqualifikation. false: abgebrochen, nichts vermerkt.
    bool vermerkeSchrittbegrenzung(int startnummer, bool disqualifikation);
    void entferneSchrittvermerkFuer(int startnummer);
    bool schrittkontrolleFreigegeben() const;
    // Trickbegrenzung bei Formationen (TSO G I 8.3.1, kern/trickbegrenzung.h): Vermerk für die Probe
    // (kTrickProbe) oder die aktuelle Runde setzen und zurücknehmen; ohne Dialog (Selbsttest).
    void trageTrickvermerkEin(int runde, int startnummer, bool disqualifikation);
    void entferneTrickvermerkFuer(int runde, int startnummer);
    void trickDialog();
    void relegationDialog(); // JMC: wer bei der DM um die Startplätze tanzt (I 24.5)
    QAction *trickAktion() const { return m_trick; }
    QAction *relegationAktion() const { return m_relegation; }
    // weiterOhne: mit den übrigen weiterwerten; false, wenn dafür zu wenige bleiben (Meldung).
    bool wertungsrichterFaelltAus(int wrId, const QString &begruendung, bool weiterOhne, bool auchLaufendeRunde = false);
    // Letzten Ausfall oder Ersatz zurücknehmen, mit Rückfrage und Vermerk; false = gesperrt (Meldung) oder verneint.
    bool nimmWrWechselZurueck();
    // F2: Ersatzwertungsrichter nach pruefeWertungsrichterErsatz (vor Beginn
    // Turnierleiter, danach nur mit bestätigter Entscheidung der Chairperson
    // und Begründung; ohne benannte Chairperson mit `entschiedenVon` und
    // Begründung). Auch als Tausch ohne Ausfall. false = abgelehnt (Meldung).
    bool ersetzeWertungsrichter(int altId, int neuId, const QString &begruendung, bool chairpersonBestaetigt, bool auchLaufendeRunde = false,
                                const QString &entschiedenVon = {});
    // Der Wechsel gilt schon, der Ausgefallene wertet aber noch diese Runde: auch dort streichen.
    bool streicheWertungsrichter(int wrId, const QString &begruendung);
    // Ab welcher Runde ein Ausfall oder Ersatz jetzt gilt, wie im Dialog „Wertungsrichter: Ausfall / Tausch“.
    // `auchLaufende`: der Ausgefallene wird schon in der laufenden Runde gestrichen.
    QString gerichtswechselText(bool auchLaufende = false) const;
    QAction *wrAusfallAktion() const { return m_wrAusfall; }
    QAction *nichtAngetretenAktion() const { return m_nichtAngetreten; }
    QAction *kreuzeUmsetzenAktion() const { return m_kreuzeUmsetzen; }
    // F1: Genehmigung nach TSO D 8.1.8 bestätigen (wer/wann); false bei leerem Text.
    bool bestaetigeGenehmigung(const QString &durch);
    // B5: Zettel des gewählten Wertungsrichters als vollständig vermerken und zum
    // nächsten noch offenen wechseln (Fokus aufs erste Feld); sind alle erfasst,
    // Fokus auf „Weiter“. Blättern: nächster (+1) / voriger (-1) Wertungsrichter.
    void zettelFertigUndWeiter();
    // Testmodus: offene Wertungen der Runde zufällig ausfüllen (kern/testmodus.h).
    void fuelleZufaellig();
    QPushButton *zufallKnopf() const { return m_zufall; }
    // Testmodus: alle Schritte bis zur Wertung der Endrunde ausführen (Check-in,
    // Auslosung, Wertungen, Schnitt); die Endrunde selbst bleibt offen. Hält an,
    // wo eine Angabe fehlt, und nennt den Grund. true = Endrunde erreicht.
    bool laufeBisEndrunde();
    // Startwert für Zufallswertungen und Auslosung: gleicher Wert, gleicher Durchlauf (Selbsttest).
    // Sonst sind die Wertungen zufällig und die Auslosung richtet sich nach der Uhrzeit. Auch die
    // Auslosung zählt: Die Einteilung der Wertungsrichter in Gruppen ändert die Punkte.
    void setzeStartwert(unsigned startwert)
    {
        m_startwerte.seed(startwert);
        m_losung.emplace(startwert);
    }
    QPushButton *durchlaufKnopf() const { return m_durchlauf; }
    void blaettereWertungsrichter(int richtung);
    QGroupBox *genehmigungBox() const { return m_genehmigungBox; }
    QPushButton *stichrundenKnopf() const { return m_stichKnopf; }
    QPushButton *meisterschaftsStichKnopf() const { return m_meisterStichKnopf; }
    QLabel *stichrundenStand() const { return m_stichStand; }
    QAction *beschlussAktion() const { return m_beschluss; }
    // Stichrunde ansetzen (falls nötig mit Rückfrage) und Erfassung öffnen (kern/stichrunde.h).
    void stichrunde(bool platzEins);
    void redance();                                   // Redance am Schnitt ansetzen oder erfassen
    void erfasseStichrunde(int index, const QString &titel);
    void stichrundeEntfernen();
    void rueckeNachAn(const std::vector<int> &nummern);
    void waehleSchnitt(int paare);
    // Hoffnungsrunde nach dieser Kreuzrunde festlegen oder ändern (Dialog) und mit ihr weitermachen; false: abgebrochen.
    // `ersetzenBestaetigt`: Rückfrage und Sicherung der schon angelegten Runden sind erledigt.
    bool legeHoffnungsrundeFest(bool ersetzenBestaetigt = false);
    bool nimmHoffnungsrundeWeg();
    // Kleines und Großes Finale nach dieser Kreuzrunde festlegen oder ändern (TAF K.8); false: abgebrochen.
    bool legeFinaleFest(bool ersetzenBestaetigt = false);
    bool nimmFinaleWeg();
    // Je Eintrag eine Zeile mit Name und Druckknopf, der direkt die Vorschau öffnet (unterlagenliste.h).
    using Unterlage = tz::Unterlage;
    void druckeUnterlage(const Unterlage &u, Vorschauweg weg = Vorschauweg::Ansehen); // immer erst die Vorschau
    // Liste des Turniers in der Vorschau öffnen (vermerkt Ergebnisliste/Turnierbericht als erstellt).
    void zeigeListe(Liste liste, int runde = -1);
    // Nach Änderungen an anderer Stelle (Turnierdaten): Status neu, in der
    // Prüfung auch die Angaben; Eingaben anderer Schritte bleiben unberührt.
    void auffrischen();
    // B1: Abschluss trotz offener Punkte, nur mit Begründung (Vermerk im
    // Turnierbericht). false: Begründung leer, keine offenen Punkte oder
    // falscher Schritt.
    bool schliesseTrotzdemAb(const QString &begruendung);
    QString ohneRundeHinweis(const Turnier &t) const;

    // Für den Selbsttest
    QLabel *kopf() const { return m_kopf; }
    QLabel *schrittleiste() const { return m_leiste; }
    QLabel *standzahl() const { return m_zahl; } // „3 von 5 Zettel erfasst“, die Zahl groß
    QLabel *statusZeile() const { return m_status; } // Tooltip: der volle Sperrgrund, leer = „Weiter“ geht
    QPushButton *sonderfallKnopf() const { return m_sonderfall; }
    QPushButton *wrZuteilenKnopf() const { return m_wrZuteilen; }
    QPushButton *trotzdemKnopf() const { return m_trotzdem; }
    QLabel *hinweise() const { return m_hinweise; }
    QLabel *rundenHinweise() const { return m_rundenHinweise; }
    QLabel *losText() const { return m_losText; }
    QSpinBox *gruppenFeld() const { return m_gruppen; }
    QPushButton *losKnopf() const { return m_losen; }
    QPushButton *folgeKnopf() const { return m_folge; }
    QGroupBox *spaetereLosung() const { return m_losSpaeter; }
    QPushButton *spaeterLosKnopf() const { return m_losenSpaeter; }
    QPushButton *spaeterFolgeKnopf() const { return m_folgeSpaeter; }
    QAction *externAktion() const { return m_extern; }
    // Rückzug vor der Runde; nachruecker 0 = niemand rückt nach.
    void zieheZurueck(int startnummer, bool entschuldigt, int nachruecker);
    QAction *nachrueckAktion() const { return m_nachruecken; }
    QPushButton *weiterKnopf() const { return m_weiter; }
    QPushButton *zurueckKnopf() const { return m_zurueck; }
    QPushButton *laeuftKnopf() const { return m_laeuft; } // Startsignal für den Zeitplan
    QLabel *laufText() const { return m_laufText; }
    const QList<Unterlage> &unterlagen() const { return m_unterlagen; }
    QComboBox *unterlagenWahl() const { return m_unterlagenWahl; }
    QPushButton *berichtKnopf() const { return m_berichtKnopf; } // in jedem Schritt; versteckt, wenn die Liste ihn schon nennt
    QPushButton *druckeinstellungenKnopf() const { return m_druckeinstellungen; }
    // Je Liste einer, in der Reihenfolge von unterlagen(); ohne die festen Knöpfe darunter.
    QList<QPushButton *> unterlagenKnoepfe(Vorschauweg weg = Vorschauweg::Drucken) const;
    QLabel *startwarnung() const { return m_warnung; } // roter Kasten (kern/ablauf.h, startwarnungen)
    // Anwesende, die in der ersten Runde fehlen, zulosen (mit Rückfrage); der Knopf steht am Warnkasten.
    bool nimmNachtragAuf();
    QPushButton *nachtragKnopf() const { return m_nachtragKnopf; }
    QPushButton *wrEincheckenKnopf() const { return m_wrEinchecken; }
    // Wertungsrichter mit Auswahl der Anwesenheit im Schritt „Prüfung“ bzw. „Check-in“.
    QLabel *beschlussHinweis() const { return m_beschlussHinweis; }
    WrAnwesenheitsliste *wrListe(Ablaufschritt s) const { return s == Ablaufschritt::Checkin ? m_wrCheckinliste : m_wrPruefliste; }
    bool wrCheckinErgebnis(const QString &kennung, bool gebucht, const QString &grund); // Arbeitsplatz
    void wrStandNeu();
    QTableWidget *checkinTabelle() const { return m_checkin; }
    QPushButton *ajsErfassenKnopf() const { return m_ajsErfassen; }
    QTableWidget *ajsStand() const { return m_ajsStand; }
    QLabel *ajsKopf() const { return m_ajsKopf; }
    static QString ajsKopfText(const Veranstaltung &v, const Turnier &t, const Runde &r); // Toleranz und Gruppen
    void setzeDigis(DigiSeite *digis); // Ansicht „Digis“ im Schritt „Wertungen erfassen“
    void zeigeDigiAnsicht(bool digis);
    QPushButton *digiAnsichtKnopf() const { return m_zuDigis; }
    QAction *neuBeginnenAktion() const { return m_neuBeginnen; }
    QAction *stornoAktion() const { return m_storno; }
    QPushButton *stornoKnopf() const { return m_stornoKnopf; }
    bool storniere(); // laufende Runde verwerfen und die Wahl davor wieder öffnen (fragt nach)
    ZettelLeiste *zettelLeiste() const { return m_zettelLeiste; }
    QLabel *zettelName() const { return m_zettelName; }
    ZettelTabelle *zettel() const { return m_zettel; }
    QPushButton *alleAnwesendKnopf() const { return m_alleAnwesend; }
    QCheckBox *zettelFertig() const { return m_zettelFertig; }
    QLabel *zettelStand() const { return m_zettelStand; }
    QCheckBox *genehmigtNachweis() const { return m_genehmigt; }
    QTableWidget *kreuzsummen() const { return m_summen; }
    QLabel *zettelseite() const { return m_zettelSeite; }
    QLabel *summenStand() const { return m_summenStand; }
    QComboBox *eingabeart() const { return m_eingabeart; }
    // Eintrag der Auswahl „Eingabe“; -1, wenn es ihn in dieser Runde nicht gibt.
    int eingabeIndex(Eingabeart art, Eingabemaske maske) const;
    Tanzmaske *tanzmaske() const { return m_maske; }
    QComboBox *schnittWahl() const { return m_schnittWahl; }
    QLineEdit *begruendung() const { return m_begruendung; }
    QPushButton *hoffnungsrundenKnopf() const { return m_hoffnung; }
    QPushButton *hoffnungsrundeWegKnopf() const { return m_hoffnungWeg; }
    QPushButton *finaleKnopf() const { return m_finale; }
    QPushButton *redanceKnopf() const { return m_redance; }
    QTableWidget *qualifikation() const { return m_quali; }
    ErgebnisTabelle *ergebnis() const { return m_ergebnis; }
    QListWidget *offenePunkte() const { return m_offen; }
    QCheckBox *unterschrieben() const { return m_unterschrieben; }
    QCheckBox *papierhaft() const { return m_papierhaft; }
    QCheckBox *zettelEingesandt() const { return m_eingesandt; }
    QSpinBox *zuschauer() const { return m_zuschauer; }
    QPushButton *esvKnopf() const { return m_esvDatei; }

    // Was „Weiter“ prüft und wie der Knopf heißt, auch ohne offenes Fenster (KI-Assistent). Der Text
    // ist leer, wo er von der Folgerunde abhängt.
    static Ablaufkontext kontextFuer(const Veranstaltung &v, const Turnier *t, const Regelwerk *regelwerk);
    static QString weiterText(Ablaufschritt schritt, bool trotzdem = false);

private:
    struct Ajsstelle {
        int tanz = 0, startnummer = 0, wertungsrichterId = 0; // Wertungsrichter < 0 = Abzug
    };
    void zeigeBeschluss(const Turnier &t); // Aufstieg durch Beschluss
    void zeigeGerichtswechsel(const Turnier &t, bool moeglich);
    void zeigeKombieintraege(const Turnier &t);
    QString pruefinfo(const Turnier &t) const;
    void zeigeGenehmigung(const Turnier &t);
    void ordneRollen(const Turnier &t);
    std::pair<QString, Farbrolle> ajsZelle(const Runde &r, int wertungsrichterId, const AjsZettelstand &s, bool unklar) const; // Stand eines Zettels
    void fuelleKombipartner(const Turnier &t, const Turnier *fuehrend);
    void ersterOffenerAjsZettel(const Turnier &t, const Runde &r, int &wertungsrichterId, int &tanz) const;
    bool speichereAjsWert(AjsRunde &beginn, int turnierId, int ri, const AjsRunde &stand, const Ajsstelle &stelle); // sofort in die Veranstaltung
    void vermerkeAjsKorrektur(Turnier &t, int ri, const AjsRunde &ziel, const AjsRunde &stand, const Ajsstelle &stelle);
    static std::string ajsFeldtext(const AjsRunde &a, const Ajsstelle &stelle); // alle Werte dieses Felds
    bool ajsEingabenFreigegeben(const AjsRunde &beginn, const AjsRunde &neu, int ri);
    bool testRundenermittlung(); // falsch = angehalten
    void baueKopf(QVBoxLayout *l);
    void baueLaufzeile(QVBoxLayout *l);
    void baueWarnkasten(QVBoxLayout *l);
    void baueUnterlagenfeld();
    QVBoxLayout *baueUnterlagenspalte();
    void baueFusszeile(QVBoxLayout *l);
    void baueSperreintraege(); // und das Löschen von Runden, im Menü „Sonderfall …“
    void verbindeWeiter();
    QHBoxLayout *bauePruefknoepfe(QWidget *w);
    void baueGenehmigung(QWidget *w);
    void baueKombination(QWidget *w);
    void aendereAusfall(); // Turnier fällt aus oder doch nicht
    void aendereTanzfolge();
    void baueRundenform(QWidget *w);
    void baueLosung(QWidget *w);
    void baueSpaetereLosung(QWidget *w);
    void waehleRueckzugZurueck();
    void baueRueckzugzeile(QWidget *w, QVBoxLayout *l);
    void verbindeRunde();
    void baueTestleiste(QWidget *w, QVBoxLayout *seite);
    void baueAnsichtleiste(QWidget *w, QVBoxLayout *seite);
    void baueAjsWertung(QWidget *w, QVBoxLayout *seite);
    QWidget *baueZettelseite(QWidget *w); // Zettel je Wertungsrichter
    void maskensumme(int starter, int spalte, int summe);
    void verbindeMaske();
    void notiereVorkommnis();
    void baueWertungseintraege(); // im Menü „Sonderfall …“
    void bauePapierwahl(QWidget *w);
    void holeZettel(QChar k); // Alt + Kennbuchstabe
    void zettelHaken(bool an); // „Zettel vollständig“
    void kreuzsummeGetippt(QTableWidgetItem *i);
    void entferneVermerk(); // den gewählten
    void verbindeZettel();
    void entferneSonstigenVermerk(Runde &r, int z); // Schritt-, Trickvermerk oder Verwarnung
    void entferneAusfall(Runde *r, int z);
    void genehmigtHaken(bool an);
    void frageTrotzdemAb();
    void frageWiederOeffnen();
    void verbindeEnde();
    void fuelleWertungsverfahren(const Turnier &t, const Runde &r);
    void zeigeRundeninfo(const Turnier &t, const Runde &r, const Regelwerk &regeln);
    void fuelleEingabeart(const Turnier &t, const Runde &r, bool kreuz);
    void zeigeLosung(const Turnier &t, const Runde &r);
    void zeigeGruppenwahl(const Turnier &t, const Runde &r, bool gelost, bool partner);
    QString losTitel(const Turnier &t, const Runde &r) const;
    void zeigeNachruecken(const Turnier &t);
    void zeigePaarfaelle(const Turnier &t, const Runde *r, bool wertung); // Ausfall, nicht angetreten, Kreuze umsetzen
    void uebernimmAufstellungen(Turnier &t, const AufstellungsDialog &d);
    int ersterOffenerZettel(const Turnier &t, const Runde &r) const; // Platz in der Leiste, dahinter: alle erfasst
    bool nachmeldungenGeklaert();
    std::optional<QList<Dokument>> dokumenteZu(Turnier &t, const Unterlage &u); // leer: abgebrochen
    QString nachtragFrage(const Turnier &t, const std::vector<int> &fehlen, int kreuze) const;
    void meldeNachtrag(const Turnier &t, const std::vector<int> &fehlen, bool digital); // nach der Aufnahme in eine ausgeloste Runde
    void ordneStichrundeAn(const Stichrundenanlass &a, bool platzEins, const QString &titel); // mit Rückfrage
    Dokument erzeugeListe(Turnier &t, Liste liste, int ri); // merkt Bericht und Ergebnisliste als erstellt
    void mahneNeuenUpload(Turnier &t, const Regelwerk &regeln);
    std::map<int, Teamaenderung> uebernimmStammdaten(const Turnier &t, const AufstellungsDialog &d);
    void zeigeSperreintraege(const Turnier &t);
    bool legeKreuzzettelAb(); // falsch = bleibt liegen
    void zeigePlatzluecke(const Turnier &t, const Runde &r);
    Ablaufkontext kontext() const;
    std::string jetzt() const;
    // verb = Beschriftung des bestätigenden Knopfs, z. B. „Neu auslosen“ (daneben „Abbrechen“);
    // leer = Ja/Nein, nur für echte Wissensfragen.
    bool frage(const QString &titel, const QString &text, const QString &verb = {}) const;
    // Zusatz zur Rückfrage beim Abschließen, wenn das Ergebnis damit von selbst ins Netz geht.
    QString netzhinweis() const;
    // Gleichstand um Platz 1: beide Entscheidungen werden vermerkt, Abbruch nicht.
    enum class Gleichstandwahl { Abbruch, Stichrunde, Geteilt };
    Gleichstandwahl frageGleichstand(const QString &titel, const QString &text) const;
    void meldung(const QString &titel, const QString &text) const;
    Runde *runde() const;

    QWidget *bauePruefung();
    QWidget *baueCheckin();
    QWidget *baueRundenermittlung();
    QWidget *baueWertung();
    QWidget *baueQualifikation();
    QWidget *baueErgebnis();
    QWidget *baueEnde();

    void aktualisiere();       // alles neu aus dem Modell
    void aktualisiereStart();  // „Start der Runde melden“ (docs/zeitplan.md)
    void aktualisiereStatus(); // nur Kopf, Hinweise, Sperrgrund
    void zeigeKopf(const Turnier &t);
    void zeigeSchritthinweise(const Turnier &t, const Ablaufkontext &k, const std::vector<Startwarnung> &warnungen);
    struct Weiterlage { // „Weiter“ geht, ist aber noch nicht dran
        bool startfehler = false, paareOffen = false, summenFalsch = false;
    };
    Weiterlage weiterlage(const Turnier &t, const std::vector<Startwarnung> &warnungen) const;
    void zeigeWeiter(const Turnier &t, const Ablaufkontext &k, bool frei, const Weiterlage &lage);
    void zeigeReparatur(const Turnier &t, const Ablaufkontext &k, const Hindernis &hindernis); // Knöpfe neben dem Sperrgrund
    void zeigeStatuszeile(const Statuszeile &s, const Hindernis &hindernis);
    void fuelleSchritt();
    void hideEvent(QHideEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void fuelleUnterlagen();
    void baueUnterlagenzeile(const Unterlage &u, int zeile);
    void fuelleUnterlagenWahl(const Turnier &t); // nach einem Schrittwechsel wieder „Aktueller Schritt“
    void fuellePruefung();
    void fuelleCheckin();
    void fuelleRundenermittlung();
    void waehleWertungsverfahren();
    // Erfassung ab dem Zettel des Wertungsrichters im Tanz; 0 = erster offener Zettel.
    bool ajsDialog(AjsDialogSeite seite, int wertungsrichterId = 0, int tanz = 0);
    bool uebernehmeAjs(const AjsRundenDialog &d); // Ergebnis des Dialogs ins Turnier
    void fuelleAjsStand();     // Stand je Wertungsrichter und Tanz
    bool testWertung();        // Testmodus: Wertungen füllen, bis ein Schnitt möglich ist
    void testSchnitt();        // Testmodus: zulässigen Schnitt wählen
    void fuelleWertung();
    void zeigeGesperrte(const Turnier &t, const Runde &r);
    void fuelleSummen(const Turnier &t, const Runde &r);
    void fuelleZettelleiste(const Turnier &t, const Runde &r);
    void holeBeginnNach();
    void beginneErfassung(); // Eintritt in den Schritt: erster offener Zettel, Fokus in die Tabelle
    void fuelleZettel();
    struct Zettelzahlen { // je Tanz, wie auf dem Zettel
        std::vector<int> kreuze, ausgefallen;
    };
    void beschrifteZettel(const Turnier &t, const Runde &r);
    QTableWidgetItem *zettelfeld(const Turnier &t, const Runde &r, int s, int d, int spalte, int x) const;
    Zettelzahlen fuelleZettelfelder(const Turnier &t, const Runde &r, int spalte);
    void ordneZettel(const Turnier &t, const Runde &r);
    void zeigeKreuzstand(const Turnier &t, const Runde &r, const Zettelzahlen &zahlen, bool fertig);
    void zeigePlatzstand(const Turnier &t, const Runde &r);
    bool springeZumOffenenFeld(); // Platzierungsrunde: Hinweis auf offene Felder; false: keine
    void fuelleQualifikation();
    void fuelleQualifikationstabelle(const Turnier &t, const Runde &r, const std::vector<Qualifikationszeile> &zeilen);
    void fuelleSchnittwahl(const Turnier &t, const Runde &r, const Schnittanalyse &a);
    void zeigeSonderrunden(const Turnier &t, const Runde &r); // Hoffnungsrunde, Kleines und Großes Finale, Redance
    void zeigeSchnittbegruendung(const Turnier &t, const Runde &r, const Schnittanalyse &a);
    void fuelleErgebnis(const Turnier &t);
    QLabel *m_sperrHinweis = nullptr;
    QLabel *m_paarungen = nullptr; // K.-o.: wer gegen wen, über der Erfassung
    QAction *m_nachmeldenSonder = nullptr;
    void passeOffeneAn(); // Zeilenhöhen der offenen Abschlusspunkte
    void fuelleEnde();
    void fuelleAngaben(const Turnier &t);
    void baueOffenenPunkt(const Turnier &t, const Abschlusspunkt &p);
    QString abschlussaktionText(const Abschlusspunkt &p) const; // leer = kein Knopf
    void fuehreAbschlussaktionAus(Abschlussaktion art, bool zuteilung, int turnierId);
    void geaendert();

    void zettelWert(int zeile, int spalte, int wert);
    bool setzeWertung(int zeile, int tanz, int spalte, int wert); // ins Modell, mit Vermerk; false: nur Ansicht
    void waehleEingabe(int index);
    bool maskeOffen() const; // Tanzmaske statt Zettel oder Kreuzsummen
    void zettelEnde();
    void pruefeNachEingabe(int spalte); // Ton und Text zum eben geänderten Zettel
    void pruefePlatzNachEingabe(const Turnier &t, const Runde &r, int spalte);
    bool zettelLeer() const;
    void beginneZettel();
    bool zeigePlatzmangel(); // springt zum Tanz mit doppeltem oder unmöglichem Platz
    bool berichtsangabeErlaubt();
    void berichtsangabeGeaendert(); // Zuschauer, Vorkommnisse
    QStringList abweichungenText() const; // „Tango 5 statt 6“, je Tanz des gewählten Zettels; Kreuze bei Ausgefallenen; Zweifel an der Zeilenzahl
    // Steht ein nicht angetretenes Paar auf dem gedruckten Zettel? Geraten wird nie (papierstand.h): Ohne Antwort nimmt die
    // Erfassung keinen Wert an, der von der Zeile abhängt.
    void zeigePapierwahl();
    void beantworte(int startnummer, std::optional<bool> steht); // leer: neu fragen
    int papierfrage() const; // Startnummer, nach der zu fragen ist, sonst 0
    bool papierTaste(QKeyEvent *e); // J und N beantworten die Frage, F8 stellt sie neu
    void meldePapierfrage();
    Zettelpruefung zettelpruefung(const Turnier &t, const Runde &r) const; // der gewählte Zettel
    Zettelpruefung::Tippstand tippstand(const Turnier &t, const Runde &r) const;
    bool zettelVeraltet(int tanz = -1) const; // ohne Tanz: der ganze Zettel
    QString zettelEndeOffen() const; // Stapel aus verschiedenen Ausdrucken, Zettel nicht bis zum letzten Feld getippt
    void meldeAbweichung();              // hält an; der nächste Druck auf Strg+Eingabe übernimmt wie abgegeben
    void zeigeZettelseite();
    void zeigeVorgabehinweis();
    void zeigeLoshinweis();
    void zeigeSummenstand(); // Kontrolle: alle Kreuze gegen Wertungsrichter × Tänze × Vorgabe
    bool summenWeichenAb() const; // alles eingegeben, die Summe aller Kreuze stimmt aber nicht
    void summeWeiter(int zeile); // Kreuzsummen: nächstes Paar, nach dem letzten das erste offene oder „Weiter“
    // Nach einer geänderten Wertung: gedruckte Ergebnisliste und Bericht gelten nicht mehr als erstellt.
    void wertungGeaendert();
    void fokusErfassung(); // nach einem Dialog zurück auf den Zettel
    void meldeNurAnsicht();
    void fokusAjs(); // „Wertungen erfassen …“, wenn alles da ist „Weiter“
    int schnittvorschlag() const; // Paare des Vorschlags, 0 = keiner
    // Nach dem Schrittwechsel: Fokus auf die nächste Hauptaktion; ein zweiter Druck im selben Zug gilt nicht.
    void fokusNachSchritt();
    void waehleWertungsrichter(int index);
    void ausfallDialog();
    void nichtAngetretenDialog(); // nach der Runde bemerkt: mehrere auf einmal austragen
    void kreuzeUmsetzenDialog();
    void schrittDialog();
    void verwarnungDialog(); // TAF H.9
    void trickGeaendert(int runde);
    bool beschlussErlaubt(const Turnier &t, const Beschlussrahmen &rahmen, const QString &titel); // sonst mit Meldung
    using Beschlusswahl = std::vector<std::pair<int, bool>>; // Startnummer, angekreuzt
    // Rückfrage, wenn sich bei einem geteilten Platz an der Grenze etwas ändert.
    bool geteilterPlatzBestaetigt(const Turnier &t, const Beschlusswahl &wahl, const std::vector<int> &geteilt, const Beschlussrahmen &rahmen, const QString &titel);
    void beschlussDialog(); // Aufstieg durch Beschluss (TSO D 5.5.6, F I 7.2.4)
    void aktualisiereSonderfaelle(); // Einträge im Menü „Sonderfall …“ nach Schritt und Runde
    void wrAusfallDialog();
    bool frageOhneErsatzWeiter(const Turnier &t, const WrAusfallDialog::Auswahl &a, const QString &folge);
    bool uebernimmWrAusfall(const WrAusfallDialog::Auswahl &a); // false: bei der Rückfrage abgebrochen
    Ablaufzugriff zugriff(); // für die Dialoge des Ablaufs
    void nachrueckDialog();
    enum class Folgerunde { Ersetzen, Behalten, Abbruch };
    Folgerunde frageFolgerunde(int rundenIndex, const std::vector<int> &soll); // Folgerunde passt nach einer Korrektur nicht mehr
    void sperreSchritte();
    void rueckzugDialog(); // Paar tritt zur noch nicht begonnenen Runde nicht an
    void startfolgeDialog(int ri);
    void solofolgenDialog();
    Auslosungstext auslosungstext(const Turnier &t) const; // mit Schrift und Farben der Seite
    void fuelleSpaetereLosung();
    void wrGruppenDialog();            // WR-Gruppen von Hand (Formation, TSO G I 18.1)
    QString wrName(int id) const;      // "A Nachname" im Wertungsgericht der Runde
    bool nachmeldenGesperrt(); // mit Meldung
    // Spricht nichts gegen die Meldung eines schon geführten Starters? Sonst mit Meldung.
    bool vorhandenerMeldbar(const Turnier &t, const Turnier &zu, const Starter &vorhanden, bool wechselt, bool arbeitsplatz);
    int uebernimmStarter(const Turnier &t, const Nachmeldung &n, Starter *vorhanden, bool arbeitsplatz); // Id des Starters
    void nachmeldeDialog();
    void rolleGewaehlt(Planrolle rolle);

    bool m_zettelGeaendert = false;    // seit der Zettel offen ist
    bool m_abweichungGemeldet = false; // Meldung steht, bis alle Tänze stimmen
    QStringList m_gemeldet;            // Abweichungen der letzten Meldung
    bool m_nurAnsicht = false;
    bool m_tasteZuviel = false, m_bisEnde = false; // und auf dem Zettel sind Zeilen übersprungen
    Papierstand m_papier;
    bool m_strgUebernimmt = false;     // Abweichung gemeldet und seither nichts geändert
    RundenSeite *m_runden;
    QAction *m_neuBeginnen;
    QAction *m_storno;
    QPushButton *m_stornoKnopf;
    // Erfassung am Rechner oder Digis; die Wahl steht nur da, wenn in diesem Turnier Digis im Einsatz sind.
    DigiSeite *m_digis = nullptr;
    QWidget *m_ansichtLeiste;
    QPushButton *m_zurErfassung, *m_zuDigis;
    bool m_digisDa = false, m_digiAnsicht = false;
    void zeigeWertungsansicht();
    QObject *m_radsperre; // Mausrad verstellt keine Felder in rollenden Listen und Seiten
    bool m_fuellt = false;
    std::function<bool(const QString &, const QString &)> m_frage;
    std::function<QString(const QString &, const QString &)> m_text;
    bool aufstellungGeprueft(int runde); // false: Warnung gezeigt und „zurück“ gewählt
    QPushButton *m_tanzfolge = nullptr; // nur WDSF-Turniere
    QPushButton *m_tanzWeglassen = nullptr; // WDSF, Vor- und Zwischenrunde mit fünf Tänzen
    void waehleWeggelassenenTanz();
    QPushButton *m_solotaenze = nullptr; // Finale mit Solotänzen (WDSF)
    void waehleSolotaenze();
    QPushButton *m_aufstellungVorher = nullptr, *m_aufstellungRunde = nullptr, *m_onlineVorher = nullptr, *m_onlineRunde = nullptr;
    std::function<void(const QString &, const QString &)> m_meldung;
    std::function<std::string()> m_uhr;
    std::mt19937 m_startwerte{QRandomGenerator::global()->generate()}; // Testmodus
    std::optional<std::mt19937> m_losung; // nur mit setzeStartwert

    QLabel *m_kopf, *m_zahl, *m_leiste, *m_status, *m_hinweise;
    QPushButton *m_sonderfall = nullptr, *m_ablaufplan = nullptr, *m_webseiten = nullptr, *m_berichtKnopf = nullptr;
    QGridLayout *m_druckRaster = nullptr;
    QMenu *m_sonderMenue = nullptr;
    QAction *m_ausfall = nullptr; // „Turnier fällt aus …“ bzw. „Ausfall zurücknehmen …“
    QPushButton *m_starterHinzu;
    QPushButton *m_wrZuteilen; // Reparaturaktion neben dem Blocker (B3)
    QStackedWidget *m_stapel;
    QList<Unterlage> m_unterlagen;
    // Welche Listen die Spalte zeigt: aktueller Schritt, Turnier gesamt oder eine Runde. Der Ablauf bleibt stehen.
    QComboBox *m_unterlagenWahl = nullptr;
    int m_unterlagenGezeigt = -2; // dazu gehören die Knöpfe und ihre Namen
    QPushButton *m_druckeinstellungen = nullptr;
    std::tuple<int, Ablaufschritt, int> m_unterlagenStand{-1, Ablaufschritt::Pruefung, -1}; // Turnier, Schritt, Runde
    QWidget *m_unterlagenFeld;
    QWidget *m_unterlagenRolle = nullptr; // rollt m_unterlagenFeld
    // Startwarnungen: Kasten mit Reparaturaktionen; pulst dreimal, wenn etwas neu auffällt.
    void setzeZettelAbweichung(const QString &text);
    QString regelsatz(const QString &deutsch) const;
    QString regelsatz(const std::string &deutsch) const;
    QString zahltext(const Hindernis &h) const; // Kopf: „3 von 5 Zettel erfasst“
    void zeigeStartwarnungen(const std::vector<Startwarnung> &warnungen);
    void pulse(bool an);
    QLabel *m_warnung;
    QPushButton *m_wrEinchecken, *m_wrPruefen, *m_nachtragKnopf;
    QAction *m_wrWechselZurueck = nullptr; // Menü „Sonderfall …“
    QAction *m_wrAusfall = nullptr;
    QTimer *m_pulsUhr;
    int m_pulse = 0;
    QString m_warnungAlt;
    QPushButton *m_zurueck, *m_weiter;
    QLabel *m_laufText = nullptr;
    QPushButton *m_laeuft = nullptr, *m_laeuftZurueck = nullptr;
    int m_planposition = 0; // Block im Zeitplan, zu dem die drei gehören
    // Prüfung
    QLabel *m_pruefInfo;
    QLabel *m_beschlussHinweis = nullptr; // Ergebnis: wo Beschlussaufsteiger eingetragen werden, danach wer es ist
    WrAnwesenheitsliste *m_wrPruefliste = nullptr, *m_wrCheckinliste = nullptr;
    QWidget *m_wrCheckinfeld = nullptr; // im Check-in: nur, wenn beim Betreten jemand fehlte
    int m_wrFeldFuer = 0;               // Turnier-ID dazu
    WrAnwesenheitsliste *baueWrListe(int nebeneinander, QWidget *eltern);
    void fuelleWrListe();
    QComboBox *m_tl, *m_beisitzer, *m_chair;
    QFormLayout *m_pruefForm = nullptr;
    QGroupBox *m_genehmigungBox;
    QLabel *m_genehmigungText;
    QLineEdit *m_genehmigungDurch;
    QPushButton *m_genehmigungKnopf;
    // Kombiniertes Turnier (TSO F I 6.1/6.2)
    QGroupBox *m_kombiBox = nullptr;
    // Kombinieren ist die Ausnahme: der Block erscheint erst über das Menü oder wenn das
    // Turnier schon kombiniert ist.
    QAction *m_kombiOeffnen = nullptr;
    QAction *m_uebernehmen = nullptr;
    bool m_kombiOffen = false;
    QLabel *m_kombiText = nullptr;
    QComboBox *m_kombiPartner = nullptr;
    QLineEdit *m_kombiVon = nullptr, *m_kombiAm = nullptr;
    QPushButton *m_kombiKnopf = nullptr, *m_kombiLoesen = nullptr;
    void kombinieren();
    bool anderswoBearbeitet(const std::vector<int> &turnierIds, const QString &titel);
    void kombinationLoesen();
    void meldungenUebernehmen();
    QString kombiNurAmHauptrechner() const;
    void fuelleKombination();
    // Check-in
    QTableWidget *m_checkin;
    QPushButton *m_alleAnwesend = nullptr;
    QPushButton *m_nachmeldenKnopf = nullptr; // Text mit Starterbezeichnung
    QLabel *m_begruendungZeile = nullptr; // nur sichtbar, wo eine Begründung nötig oder eingetragen ist
    // Rundenermittlung
    QLabel *m_rundenHinweise, *m_rundeInfo, *m_losText;
    QSpinBox *m_vorgabe, *m_gruppen;
    QComboBox *m_losart; // Turniere von WDSF und DTV: auch feste Gruppen
    QLabel *m_losHinweis = nullptr;
    QLabel *m_vorgabeHinweis = nullptr; // Kreuzvorgabe unter der Hälfte
    QFormLayout *m_rundenForm;
    QComboBox *m_wertungsverfahren, *m_eingabeart;
    QPushButton *m_ajsFestlegung;
    QPushButton *m_losen, *m_folge, *m_rueckzugWeg, *m_nachrueckenWeg;
    QAction *m_extern, *m_nachruecken, *m_rueckzug, *m_sperren, *m_entsperren;
    QLabel *m_rueckzugListe;
    QAction *m_wrGruppen = nullptr;
    QGroupBox *m_losGruppe = nullptr;
    QGroupBox *m_losSpaeter = nullptr; // Startfolge des Großen Finales neben der des Kleinen
    QPushButton *m_losenSpaeter = nullptr, *m_folgeSpaeter = nullptr;
    QPushButton *m_partnerLosen = nullptr;
    QLabel *m_losTextSpaeter = nullptr;
    // Wertung
    QStackedWidget *m_wertungStapel;
    QWidget *m_klassischeWertung, *m_ajsWertung;
    QPushButton *m_ajsErfassen;
    QLabel *m_ajsKopf;       // Toleranz und Gruppen
    QTableWidget *m_ajsStand; // nur lesend; Doppelklick oder Eingabe öffnet den Zettel
    QWidget *m_testleiste = nullptr;
    QPushButton *m_zufall = nullptr;
    QPushButton *m_durchlauf = nullptr;
    ZettelLeiste *m_zettelLeiste; // Wahl und Zustand der Zettel
    QLabel *m_zettelName;         // gewählter Wertungsrichter
    ZettelTabelle *m_zettel;
    QCheckBox *m_zettelFertig;
    QElapsedTimer m_schrittUhr; // seit dem letzten Schrittwechsel, gegen doppeltes Enter
    std::pair<int, int> m_erfasst{-1, -1}; // Turnier und Runde, deren Erfassung begonnen ist
    bool m_beginnOffen = false; // begonnen, als die Seite noch nicht zu sehen oder gesperrt war
    QLabel *m_zettelStand;
    QString m_zettelAnfang; // zuletzt gezeigter Hinweis „Angefangener Zettel, weiter bei Nr. …“
    Tanzmaske *m_maske = nullptr;
    EingabeTabelle *m_summen;
    QLabel *m_summenStand = nullptr;
    QString m_zettelAbweichung; // für die Statuszeile, leer = keine
    QLabel *m_zettelGruppen = nullptr;
    QWidget *m_papierwahl = nullptr; // Frage und Antworten zu den nicht angetretenen Paaren, über Zettel und Tanzmaske
    QLabel *m_papierText = nullptr;
    QPushButton *m_papierJa = nullptr, *m_papierNein = nullptr;
    QLabel *m_zettelSeite = nullptr; // „Seite 2 von 4“ des gedruckten Zettels
    QListWidget *m_ausfaelle;
    QAction *m_nichtAngetreten = nullptr;
    QAction *m_kreuzeUmsetzen = nullptr; // WDSF, auf Anordnung der Chairperson
    QAction *m_vorkommnis = nullptr, *m_ausfallPaar = nullptr, *m_schritt = nullptr, *m_trick = nullptr, *m_relegation = nullptr, *m_verwarnung = nullptr; // im Menü „Sonderfall …“
    QPushButton *m_vermerkWeg = nullptr; // wie die Liste der Vermerke nur sichtbar, wenn es einen gibt
    QPushButton *m_tastenhilfe = nullptr;
    // Qualifikation
    QTableWidget *m_quali;
    QComboBox *m_schnittWahl;
    QLineEdit *m_begruendung;
    QLabel *m_schnittInfo;
    QPushButton *m_hoffnung = nullptr, *m_hoffnungWeg = nullptr; // nur, wo der Ablauf eine Hoffnungsrunde vorsieht
    QPushButton *m_finale = nullptr, *m_finaleWeg = nullptr; // Kleines und Großes Finale, ebenso
    QPushButton *m_redance = nullptr;                        // Kreuzgleichstand am Schnitt (TAF K.6)
    // Ergebnis
    ErgebnisTabelle *m_ergebnis;
    QPushButton *m_stichKnopf = nullptr;
    QPushButton *m_meisterStichKnopf = nullptr;
    QAction *m_stichWeg = nullptr;
    QLabel *m_stichStand = nullptr;
    QLabel *m_teilErgebnis = nullptr; // kombiniertes Turnier: Teilergebnisse je Ursprungsturnier
    QAction *m_ausfallmeldung = nullptr;
    QPushButton *m_beschlussKnopf = nullptr;
    QAction *m_beschluss = nullptr; // Endrundenergebnis und Turnierende (Rücknahme bis zur Übermittlung)
    // Ende
    QSpinBox *m_zuschauer;
    QPlainTextEdit *m_vorkommnisse;
    QCheckBox *m_unterschrieben, *m_eingesandt, *m_genehmigt;
    QCheckBox *m_papierhaft = nullptr;
    QListWidget *m_offen;
    QPushButton *m_wiederOeffnen;
    QPushButton *m_trotzdem;
    QPushButton *m_esvDatei;
};

} // namespace tz
