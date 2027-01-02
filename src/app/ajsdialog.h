// Absolute Wertung (WDSF AJS) einer Runde: Gruppen und
// Toleranz festlegen, Papierzettel erfassen, Ergebnis mit Aufschlüsselung,
// Folgerunde anlegen (kern/ajs.h). Arbeitet auf einer Kopie des Turniers:
// Wertungen und Abzüge gehen Feld für Feld an den Sofortspeicher, alles andere
// (Gruppen, Toleranz, Ausfälle, Folgerunde) erst mit „Übernehmen“. Geöffnet über fuehreAus() (druckoptionen.h),
// damit der Selbsttest ersetzen kann.
#pragma once

#include "ajszettel.h"

#include "kern/modell.h"

#include <QDialog>

#include <functional>
#include <optional>
#include <string>

class QComboBox;
class QFormLayout;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTabWidget;
class QTableWidget;
class QTableWidgetItem;

namespace tz {

struct AjsRegeln;
struct Regelwerk;
class AjsFestlegung;
class AjsFolgerunde;
enum class AjsDialogSeite { Festlegung, Erfassung, Ergebnis };

class EingabeTabelle;

class AjsRundenDialog : public QDialog
{
    Q_OBJECT
public:
    AjsRundenDialog(const Veranstaltung &v, const Turnier &t, int rundenIndex, const Regelwerk &regeln,
                    QWidget *eltern = nullptr, AjsDialogSeite seite = AjsDialogSeite::Erfassung);
    // Erfasst einen Redance in seinem eigenen Dialog (StichrundenDialog); true = übernommen. Der Aufrufer
    // gibt ihn herein, damit diese Maske ohne das Turnierfenster auskommt.
    using RedanceErfassen = std::function<bool(const Veranstaltung &, const Turnier &, Stichrunde &, QWidget *)>;
    void setzeRedanceErfassen(RedanceErfassen f) { m_redanceErfassen = std::move(f); }
    const Turnier &turnier() const { return m_t; }
    // Ergebnis einer AJS-Runde, auch für die Rundenreiter: füllt die Tabelle (leer, solange nicht
    // auswertbar) und liefert Hinweise oder was noch fehlt; Aufschlüsselung einer Zeile daraus.
    static QString fuelleErgebnistabelle(QTableWidget *tabelle, const Veranstaltung &v, const Turnier &t, const Runde &r);
    static QString aufschluesselung(const Veranstaltung &v, const Turnier &t, const Runde &r, int zeile);
    int rundenIndex() const { return m_ri; }
    std::vector<std::string> vermerke() const { return m_vermerke; }
    std::size_t vermerkeVorFolgerunde() const { return m_vorFolgerunde; } // danach nur noch, was zur Folgerunde gehört
    // Digi-Bögen, die während der Bearbeitung eintrafen, in die Kopie des Dialogs nehmen.
    void uebernehmeEingetroffene(const AjsRunde &beginn, const AjsRunde &aktuell);

    // Für Selbsttest und Tastatur
    void setzeToleranz(int hundertstel);
    bool setzeFassung(const std::string &fassung); // eine aus ajsFassungen; nur ohne Wertungen
    void setzeKriterien(int zahl);                 // Werte je Paar im Gruppentanz (AJS 24)
    void setzeKreuze(int zahl);                    // verlangte Kreuze der Auswahlrunde (AJS 24)
    // Der Wertungsrichter hat an der Grenze gewählt: Startnummern, die das Kreuz bekommen (AJS 24).
    bool waehleAnGrenze(int spalte, const std::vector<int> &startnummern);
    void setzeGruppe(int wertungsrichterId, int gruppe);
    void setzeAusgefallen(int wertungsrichterId, bool aus);
    void waehleZettel(int wertungsrichterId, int tanz); // wertungsrichterId -1 = Abzüge
    // Tippt `text` in Zeile/Spalte der Erfassung (wie über die Tastatur).
    void tippe(int zeile, int spalte, const QString &text);
    // Folgerunde: `alleGleichstehenden` entscheidet einen Gleichstand an der
    // Grenze ohne Rückfrage (0 = keines, 1 = alle, -1 = fragen).
    // Mit 1 kommt keines weiter, wenn alle zusammen zu viele fürs Finale sind (F.7.4).
    bool legeFolgerundeAn(int anzahl, int alleGleichstehenden = -1);
    // Rückzug bzw. Disqualifikation eines Paares in dieser Runde (Chairperson's
    // Handbook 1.22, 1.2/1.11): abTanz 0 = vor der Runde, sonst ab diesem Tanz.
    // Ersetzt einen vorhandenen Eintrag des Paares; Vermerk im Protokoll.
    bool markiereAusfall(int startnummer, int abTanz, Ausfallart art, const std::string &begruendung = {});
    // Rückzug zurücknehmen (HB 1.23), solange die Runde läuft.
    bool hebeAusfallAuf(int startnummer, const std::string &begruendung = {}); // Disqualifikation: nur mit Begründung
    void zeigeErgebnisFuerTest();
    void zeigeErfassungsstand();
    void zumErstenOffenen(); // erstes leere Feld des Zettels
    QTableWidget *erfassung() const;
    QTableWidget *ergebnis() const { return m_ergebnis; }
    QPlainTextEdit *aufschluesselung() const { return m_detail; }
    QLabel *festlegungStand() const { return m_festStand; }
    QLabel *erfassungStand() const { return m_erfStand; }

    void accept() override; // hält an, solange ein unzulässiger Wert im Zettel steht
    void reject() override; // fragt, bevor nicht gespeicherte Änderungen verworfen werden
    // Speichert ein Feld sofort in der Veranstaltung (wertungsrichterId -1 = Abzug); false: nicht gespeichert.
    using Sofortspeicher = std::function<bool(const AjsRunde &stand, int tanz, int startnummer, int wertungsrichterId)>;
    void setzeSofortspeicher(Sofortspeicher f) { m_speichere = std::move(f); }
    QLabel *fortschritt() const { return m_fortschritt; }
    // Ersatz für die Rückfrage beim Abbrechen (Test).
    void setzeRueckfrage(std::function<bool()> f) { m_frage = std::move(f); }

private:
    Runde &runde() { return m_t.runden[static_cast<std::size_t>(m_ri)]; }
    const Runde &runde() const { return m_t.runden[static_cast<std::size_t>(m_ri)]; }
    QWidget *baueFestlegung();
    QWidget *baueErfassung();
    QWidget *baueErgebnis();
    void fuelleFestlegung();
    void fuelleVerfahren(const AjsFestlegung &f);
    void fuelleKriterien(const AjsFestlegung &f);
    void fuelleGruppen(const AjsRegeln &regeln);
    void fuelleZettelwahl();
    void zettelGewechselt();
    void fuelleErfassung();
    QStringList zettelkopf();
    void fuelleZettelzeile(int zeile);
    AjsZettel zettel();                     // der gewählte
    void fuelleErgebnis();
    void feldFertig(int zeile, int spalte); // Eingabetaste: nächstes Feld, am Zettelende der nächste offene Zettel
    bool naechsterOffenerZettel();          // wie gedruckt: alle Tänze eines Wertungsrichters; false: keiner offen
    void blaettere(int richtung);
    bool haltAnRotemFeld();                 // unzulässiger Wert im Zettel: dorthin, Signalton; false: keiner
    void gespeichert(int tanz, int startnummer, int wertungsrichterId);
    void zeigeFortschritt();
    std::vector<int> nummernfolge() const;  // wie auf dem gedruckten Zettel
    void zeigeDetail(int zeile);
    bool zettelUnklar();                    // Gleichstand an der Grenze offen: Auswahl zeigen
    void fuelleGrenzwahl();
    void wertGeaendert(QTableWidgetItem *i);
    void pruefeRoteFelder(int ausserZeile, int spalte);
    std::string abzugsgrund(int zeile) const;
    void grundGeaendert(int zeile);
    void frageAusfall();
    int fragePaar();
    int frageVorfall();
    int frageTanz();
    std::string frageBegruendung(bool disqualifikationBleibt);
    bool ersetzeVermerk(const Rundenausfall &bisher);
    bool folgerundeAngelegt(int anzahl, int alle);
    std::optional<int> weiterkommende(const AjsFolgerunde &folge, int anzahl, int alle);
    std::optional<int> wiegeAb(const AjsFolgerunde &folge, bool automatisch);
    int frageGleichstand(const AjsFolgerunde &folge);
    bool redanceGeklaert(int weiter, bool automatisch);
    void redance();            // Gleichstand in der Setzliste (buchstaben@1)
    std::optional<std::string> frageRedanceverzicht(const QString &text);
    void vermerke(const std::string &text);
    QString wrName(int id) const;

    const Veranstaltung &m_v;
    const Regelwerk &m_regeln;
    RedanceErfassen m_redanceErfassen;
    Turnier m_t;
    int m_ri = 0;
    int m_beginn = 0; // Runde beim Öffnen (m_ri wechselt mit der Folgerunde)
    std::vector<std::string> m_vermerke;
    std::size_t m_vorFolgerunde = 0;
    bool m_fuellt = false;
    bool m_eingegeben = false; // etwas erfasst, das noch nicht gespeichert ist
    Sofortspeicher m_speichere;
    AjsRunde m_start; // Festlegungen beim Öffnen (Rückfrage beim Abbrechen)
    int m_startKreuze = 0;
    std::vector<int> m_nummern;             // Startnummer je Zeile der Erfassung
    std::pair<int, int> m_gezeigt{-1, -1};  // Stand der beiden Auswahlfelder zum gezeigten Zettel
    QString m_zuletzt;                      // zuletzt vollständig gewordener Zettel
    QLabel *m_fortschritt = nullptr;
    QPushButton *m_ok = nullptr;
    std::function<bool()> m_frage;
    QTabWidget *m_tabs = nullptr;
    QLabel *m_geltung = nullptr;
    QComboBox *m_toleranz = nullptr;
    QFormLayout *m_festForm = nullptr;
    QComboBox *m_fassung = nullptr;
    QComboBox *m_kriterien = nullptr;
    QSpinBox *m_kreuze = nullptr;
    QPushButton *m_vorschlag = nullptr;
    QPushButton *m_redance = nullptr;
    QWidget *m_grenzwahl = nullptr;         // „Gleichstand an der Grenze“ unter dem Zettel
    std::vector<int> m_gewaehlt;            // dort schon angetippte Startnummern
    QTableWidget *m_gruppen = nullptr;
    QLabel *m_festStand = nullptr;
    QComboBox *m_wr = nullptr;
    QComboBox *m_tanz = nullptr;
    EingabeTabelle *m_erfassung = nullptr;
    QLabel *m_erfStand = nullptr;
    QTableWidget *m_ergebnis = nullptr;
    QPlainTextEdit *m_detail = nullptr;
    QSpinBox *m_weiter = nullptr;
};

} // namespace tz
