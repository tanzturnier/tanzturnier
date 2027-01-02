// Ausfall oder Tausch eines Wertungsrichters während der Runden: wer geht, ob ohne ihn weitergewertet, ein Ersatz
// eingesetzt oder nur vermerkt wird, und ob das schon für die laufende Runde gilt.
#pragma once

#include "ablaufdialog.h"

#include "kern/personalplan.h"
#include "kern/sonderfaelle.h"

#include <map>
#include <optional>
#include <vector>

class QCheckBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QRadioButton;
class QVBoxLayout;

namespace tz {

class WrAusfallDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    static constexpr int kZuruecknehmen = 2; // Ergebnis von exec(): den letzten Wechsel zurücknehmen

    struct Vorgaben {
        int soll = 0;        // Wertungsrichter nach dem Regelwerk
        QString neuGesperrt; // warum hier keine neue Person eingetragen werden kann; leer = möglich
        std::string jetzt;
    };
    struct Auswahl {
        int wer = 0;
        QString werText;          // wie in der Liste
        bool nurLaufend = false;  // sein Wechsel gilt schon, es geht nur noch um die laufende Runde
        bool einruecken = false;  // schon ohne Ersatz ausgefallen, jetzt rückt jemand ein
        bool weiter = false, ersetzen = false;
        bool streichen = false;   // auch aus der laufenden Runde
        int ersatzId = 0;
        std::optional<Wertungsrichter> neu; // neue Person (Name und Verein, noch ohne Id und Kennung)
        bool bestaetigt = false;  // von der Chairperson
        QString entschieden, grund;
    };

    // Das Turnier muss in einer Runde stehen.
    WrAusfallDialog(Ablaufzugriff zugriff, const Vorgaben &vorgaben, QWidget *eltern);
    Auswahl auswahl() const;

private:
    void baueWer(const Turnier &t, const Runde &r);
    void baueWeiter(const Turnier &t);
    void baueKandidaten();
    void baueNeuePerson();
    void baueEntscheidung(const Turnier &t);
    QLabel *warnung(const QString &name, const QString &text);
    void beschrifteErsetzen();
    void verbinde();
    void ordne(const Turnier &t, QVBoxLayout *aussen);
    void ordneLetztenWechsel(const Turnier &t);

    bool einruecken() const;
    bool nurLaufend() const;
    bool istNeu() const;
    void reiheErsatz();   // die Geeigneten zuerst
    void zeigeWirkung();  // was zur Wahl passt: Felder, Zeilen, Warnungen
    void zeigeEignung();
    void zeigeGeltung();  // folgt dem Haken und dem gewählten Wertungsrichter
    void zeigeFreigabe();
    void pruefeUndSchliesse();
    bool stehtSchonInDerListe(); // dann ausgewählt und gemeldet

    const Vorgaben m_vorgaben;
    Ersatzpruefung m_ersatz;
    std::vector<int> m_gericht, m_ausgefallen; // beim Öffnen
    bool m_wdsf = false, m_streichbar = false, m_genug = false, m_ersatzMoeglich = false, m_gruppenUngleich = false;
    Personalplan m_plan;
    std::map<int, Eignung> m_eignung;

    QFormLayout *m_form = nullptr;
    QComboBox *m_wer = nullptr, *m_kandidat = nullptr;
    QWidget *m_regeln = nullptr, *m_neuePerson = nullptr;
    QLabel *m_geltung = nullptr, *m_weniger = nullptr, *m_eignungsHinweis = nullptr, *m_neuHinweis = nullptr;
    QLabel *m_warnung = nullptr, *m_zahlWarnung = nullptr, *m_gruppenWarnung = nullptr;
    QRadioButton *m_weiter = nullptr, *m_ersetzen = nullptr, *m_offen = nullptr;
    QCheckBox *m_streichen = nullptr, *m_bestaetigt = nullptr;
    QLineEdit *m_neuName = nullptr, *m_neuVerein = nullptr, *m_neuLtv = nullptr, *m_neuNation = nullptr;
    QLineEdit *m_entschieden = nullptr, *m_grund = nullptr;
    QDialogButtonBox *m_knoepfe = nullptr;
};

} // namespace tz
