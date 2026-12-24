// Dialog „Lizenzen und Stammdaten aus der ESV …“ der Seiten Wertungsrichter
// und Turnierleitung: fragt zu jeder Person mit DTV-ID den Lizenzträger bei
// der ESV ab (docs/schnittstelle-esv.md Abschnitt 9.8), zeigt Name, Verein und
// Lizenzen und übernimmt auf Wunsch die Stammdaten. Nur lesend.
//
// Ob eine Lizenz für ein Turnier ausreicht, beurteilt der Dialog nicht; er
// zeigt, was die ESV führt, und hebt Personen ohne Lizenz hervor.
#pragma once

#include "esv/esvclient.h"
#include "kern/modell.h"

#include <QDialog>

#include <functional>

class QLabel;
class QPushButton;
class QTableWidget;

namespace tz {

// Jahr, für das Lizenzen abgefragt werden: das der Veranstaltung, sonst das laufende.
int esvLizenzjahr(const Veranstaltung &v);

// Gespeicherter Stand als Text der Spalte „Lizenzen (ESV)“ und als Erläuterung.
QString esvLizenztext(const EsvLizenzstand &l);     // „WR-A-Std, WR-A-Lat“, „keine Lizenz“, „der ESV unbekannt“; nie abgefragt: leer
QString esvLizenzherkunft(const EsvLizenzstand &l); // Tag des Abrufs und Lizenzjahr
bool esvLizenzAuffaellig(const EsvLizenzstand &l);

// Einzelne Abfrage zu einer DTV-ID, ohne Dialog: Die Stammseiten prüfen damit
// von selbst, sobald eine DTV-ID eingetragen ist. Ist kein Zugang hinterlegt,
// geschieht nichts (keine Rückfrage, keine Meldung). Nur lesend.
class EsvIdPruefer : public QObject {
    Q_OBJECT
public:
    struct Ergebnis {
        bool gefunden = false, unbekannt = false;
        QString fehler; // Netz, Anmeldung …
        EsvLizenztraeger daten;
        int jahr = 0; // Lizenzjahr, für das die ESV geantwortet hat
        // Für die Datei: gefunden oder unbekannt ergibt einen Stand von heute, ein Fehler keinen.
        bool merke(EsvLizenzstand &ziel) const;
        bool auffaellig() const { return !gefunden || daten.lizenzen.isEmpty(); }
        QString text() const; // „Lizenzen: …“, „keine Lizenz“, „der ESV unbekannt“ oder der Fehler
    };
    using QObject::QObject;
    // false: kein Zugang hinterlegt, es wird nichts abgefragt.
    bool pruefe(const QString &dtvId, int jahr, std::function<void(const Ergebnis &)> antwort);
    bool laeuft() const { return m_offen > 0; }

private:
    EsvClient m_client;
    int m_offen = 0;
};

// Nur leere Felder der Person aus der ESV füllen; Eingetragenes bleibt stehen.
template <typename P>
bool ergaenzeEsvStammdaten(P &p, const EsvLizenztraeger &l, bool (*uebernimm)(P &, const EsvLizenztraeger &))
{
    P voll = p;
    uebernimm(voll, l);
    bool neu = false;
    const auto fuelle = [&](std::string &ziel, const std::string &wert) {
        if (ziel.empty() && !wert.empty()) {
            ziel = wert;
            neu = true;
        }
    };
    fuelle(p.name, voll.name);
    fuelle(p.verein.name, voll.verein.name);
    fuelle(p.verein.ltv, voll.verein.ltv);
    fuelle(p.verein.nation, voll.verein.nation);
    fuelle(p.wdsfId, voll.wdsfId);
    return neu;
}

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
