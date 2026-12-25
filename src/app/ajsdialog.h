// Absolute Wertung (WDSF AJS) einer Runde: Gruppen und
// Toleranz festlegen, Papierzettel erfassen, Ergebnis mit Aufschlüsselung,
// Folgerunde anlegen (kern/ajs.h). Arbeitet auf einer Kopie des Turniers;
// übernommen wird erst mit OK. Geöffnet über fuehreAus() (druckoptionen.h),
// damit der Selbsttest ersetzen kann.
#pragma once

#include "kern/modell.h"

#include <QDialog>

#include <functional>

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QSpinBox;
class QTabWidget;
class QTableWidget;
class QTableWidgetItem;

namespace tz {

struct Regelwerk;
enum class AjsDialogSeite { Festlegung, Erfassung, Ergebnis };

class EingabeTabelle;

class AjsRundenDialog : public QDialog
{
    Q_OBJECT
public:
    AjsRundenDialog(const Veranstaltung &v, const Turnier &t, int rundenIndex, const Regelwerk &regeln,
                    QWidget *eltern = nullptr, AjsDialogSeite seite = AjsDialogSeite::Erfassung);
    const Turnier &turnier() const { return m_t; }
    int rundenIndex() const { return m_ri; }
    std::vector<std::string> vermerke() const { return m_vermerke; }
    // Digi-Bögen, die während der Bearbeitung eintrafen, in die Kopie des Dialogs nehmen.
    void uebernehmeEingetroffene(const AjsRunde &beginn, const AjsRunde &aktuell);

    // Für Selbsttest und Tastatur
    void setzeToleranz(int hundertstel);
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
    bool hebeAusfallAuf(int startnummer);
    void zeigeErgebnisFuerTest();
    void zeigeErfassungsstand();
    QTableWidget *erfassung() const;
    QTableWidget *ergebnis() const { return m_ergebnis; }
    QPlainTextEdit *aufschluesselung() const { return m_detail; }
    QLabel *festlegungStand() const { return m_festStand; }
    QLabel *erfassungStand() const { return m_erfStand; }

    void reject() override; // fragt, bevor erfasste Werte verworfen werden
    // Ersatz für die Rückfrage beim Abbrechen (Test).
    void setzeRueckfrage(std::function<bool()> f) { m_frage = std::move(f); }

private:
    Runde &runde() { return m_t.runden[static_cast<std::size_t>(m_ri)]; }
    const Runde &runde() const { return m_t.runden[static_cast<std::size_t>(m_ri)]; }
    void fuelleFestlegung();
    void fuelleErfassung();
    void fuelleErgebnis();
    void feldFertig(int zeile, int spalte); // Eingabetaste: nächstes Feld, am Zettelende der nächste offene Zettel
    bool naechsterOffenerZettel();          // Tanz für Tanz, wie die Zettel hereinkommen; false: keiner offen
    void zeigeDetail(int zeile);
    void wertGeaendert(QTableWidgetItem *i);
    void frageAusfall();
    void vermerke(const std::string &text);
    QString wrName(int id) const;

    const Veranstaltung &m_v;
    const Regelwerk &m_regeln;
    Turnier m_t;
    int m_ri = 0;
    int m_beginn = 0; // Runde beim Öffnen (m_ri wechselt mit der Folgerunde)
    std::vector<std::string> m_vermerke;
    bool m_fuellt = false;
    bool m_eingegeben = false; // seit dem Öffnen etwas erfasst
    std::function<bool()> m_frage;
    QTabWidget *m_tabs = nullptr;
    QLabel *m_geltung = nullptr;
    QComboBox *m_toleranz = nullptr;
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
