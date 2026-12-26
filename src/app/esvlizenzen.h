// Dialog „Lizenzen und Stammdaten aus der ESV …“ der Seiten Wertungsrichter
// und Turnierleitung: fragt zu jeder Person mit DTV-ID den Lizenzträger bei
// der ESV ab (docs/schnittstelle-esv.md Abschnitt 9.8), zeigt Name, Verein und
// Lizenzen und übernimmt auf Wunsch die Stammdaten. Nur lesend.
//
// Ob eine Lizenz für ein Turnier ausreicht, beurteilt der Dialog nicht; er
// zeigt, was die ESV führt, und hebt Personen ohne Lizenz hervor.
#pragma once

#include "esv/esvbestand.h"
#include "esv/esvclient.h"
#include "esv/esvimport.h"
#include "kern/modell.h"

#include <QDialog>

#include <functional>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace tz {

// Jahr, für das Lizenzen abgefragt werden: das der Veranstaltung, sonst das laufende.
int esvLizenzjahr(const Veranstaltung &v);

// Gespeicherter Stand als Text der Spalte „Lizenzen (ESV)“ und als Erläuterung.
QString esvLizenztext(const EsvLizenzstand &l);     // „WR-A-Std, WR-A-Lat“, „keine Lizenz“, „der ESV unbekannt“; nie abgefragt: leer
QString esvLizenzherkunft(const EsvLizenzstand &l); // Tag des Abrufs und Lizenzjahr
bool esvLizenzAuffaellig(const EsvLizenzstand &l);

// Örtlicher, verschlüsselter Bestand der Lizenzträger (esv/esvbestand.h). Der
// Schlüssel entsteht beim ersten Speichern und liegt im Geheimspeicher; ohne
// dauerhaften Geheimspeicher ist der Bestand nach dem Beenden nicht mehr lesbar.
void merkeEsvBestand(const EsvVeranstaltungsdaten &daten);
EsvBestand esvBestand(); // leer, wenn keiner da oder er abgelaufen ist

// Turnierleiter, Beisitzer und Chairperson brauchen eine Turnierleiterlizenz (docs/anforderungen-dtv.md 1.4.2).
// Leer = in Ordnung oder nicht zu prüfen (WDSF; von Hand angelegtes Turnier ohne Lizenzdaten).
QString leitungslizenzWarnung(const Funktionaer &f, const Turnier &t, const EsvBestand &bestand);
// Warnt zu jeder neu gewählten Person; `vorher` = Rollen vor der Änderung.
void warneLeitungslizenz(QWidget *eltern, const Veranstaltung &v, const Turnier &t, const Rollen &vorher);
// Selbsttest: nimmt die Warnung statt des Meldungsfensters entgegen.
std::function<void(const QString &)> &leitungslizenzErsatz();

// Zuerst im örtlichen Bestand, sonst einzeln bei der ESV. Einzelne Abfrage zu einer DTV-ID, ohne Dialog: Die Stammseiten prüfen damit
// von selbst, sobald eine DTV-ID eingetragen ist. Ist kein Zugang hinterlegt,
// geschieht nichts (keine Rückfrage, keine Meldung). Nur lesend.
class EsvIdPruefer : public QObject {
    Q_OBJECT
public:
    struct Ergebnis {
        bool gefunden = false, unbekannt = false;
        QString fehler; // Netz, Anmeldung …
        bool aussichtslos = false; // Zugang, Netz oder Fassung: weitere Abfragen scheitern genauso
        EsvLizenztraeger daten;
        int jahr = 0; // Lizenzjahr, für das die ESV geantwortet hat
        // Für die Datei: gefunden oder unbekannt ergibt einen Stand von heute, ein Fehler keinen.
        bool merke(EsvLizenzstand &ziel) const;
        bool auffaellig() const { return !gefunden || daten.lizenzen.isEmpty(); }
        QString text() const; // „Lizenzen: …“, „keine Lizenz“, „der ESV unbekannt“ oder der Fehler
    };
    using QObject::QObject;
    // false: weder im Bestand noch ein Zugang hinterlegt, es wird nichts abgefragt.
    bool pruefe(const QString &dtvId, int jahr, std::function<void(const Ergebnis &)> antwort);
    // Dasselbe für mehrere, je DTV-ID eine Antwort; Bestand und Zugang werden dafür nur einmal geöffnet.
    // Liefert, wie viele abgefragt werden. `rueckfrage`: Der Schlüsselspeicher darf nachfragen.
    int pruefeAlle(const QStringList &dtvIds, int jahr, bool rueckfrage, std::function<void(const QString &dtvId, const Ergebnis &)> antwort);
    void abbrechen(); // die offenen Antworten kommen nicht mehr
    bool laeuft() const { return m_offen > 0; }

private:
    EsvClient m_client;
    int m_offen = 0, m_lauf = 0;
};

// Lizenzträger nach DE-Nummer suchen (1.4.1). Nur die vollständige Nummer; eine
// Suche vom Namen zur Nummer ist verboten und fehlt deshalb.
class EsvLizenzsucheDialog : public QDialog {
    Q_OBJECT
public:
    explicit EsvLizenzsucheDialog(int lizenzjahr, QWidget *eltern = nullptr);

    // Für den Selbsttest
    QLineEdit *nummer() const { return m_nummer; }
    QPushButton *sucheKnopf() const { return m_suchen; }
    QLabel *ergebnis() const { return m_ergebnis; }

private:
    void suche();
    int m_jahr;
    EsvIdPruefer m_pruefer;
    QLineEdit *m_nummer;
    QPushButton *m_suchen;
    QLabel *m_ergebnis;
};

class EsvLizenzDialog : public QDialog {
    Q_OBJECT
public:
    EsvLizenzDialog(Veranstaltung &v, QWidget *eltern = nullptr);

    bool geaendert() const { return m_geaendert; } // Stammdaten wurden übernommen

    // Für den Selbsttest
    QTableWidget *tabelle() const { return m_tabelle; }
    QPushButton *abrufKnopf() const { return m_abrufen; }
    QPushButton *uebernehmKnopf() const { return m_uebernehmen; }
    QLabel *meldung() const { return m_meldung; }
    bool laeuft() const { return m_offen > 0; }

    void reject() override;

private:
    struct Zeile {
        bool richter = false;
        int id = 0; // der Person in der Veranstaltung
        bool gefunden = false;
        EsvLizenztraeger daten;
    };
    void fuelle();
    void rufeAb();
    void uebernimm();
    void setzeStand(int zeile, const QString &text, bool fehler);
    void aktualisiere();

    Veranstaltung &m_v;
    EsvClient m_client;
    QList<Zeile> m_zeilen;
    int m_offen = 0, m_lauf = 0, m_jahr = 0;
    bool m_geaendert = false;
    QTableWidget *m_tabelle;
    QPushButton *m_abrufen, *m_uebernehmen;
    QLabel *m_meldung;
};

} // namespace tz
