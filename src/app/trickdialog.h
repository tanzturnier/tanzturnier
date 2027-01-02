// „Trickbegrenzung“ (Formation): Verwarnung oder Disqualifikation, in einer Runde oder bei der Probe festgestellt.
#pragma once

#include "ablaufdialog.h"

#include <optional>
#include <string>

class QLabel;
class QPushButton;

namespace tz {

class TrickDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    // `rundeIndex`: laufende Runde oder kTrickProbe; `fundstelle` der Regel.
    TrickDialog(Ablaufzugriff zugriff, const Turnier &t, int rundeIndex, const std::string &fundstelle, QWidget *eltern);
    int ort() const; // Runde oder kTrickProbe
    int startnummer() const; // -1 = keine gewählt (0: Meldung ohne Nummer)
    bool disqualifikation() const;
    bool zuruecknehmen() const { return m_zurueckgenommen; }

private:
    void fuelleFormationen();
    void waehleVorschlag(); // nach der Regel; die Turnierleitung kann abweichen
    void zeige();
    QString vorschlagstext(int startnummer) const;
    std::optional<bool> vorhanden(int startnummer) const; // Vermerk an der gewählten Stelle: Disqualifikation?

    const Turnier &m_t;
    const QString m_fundstelle;
    QComboBox *m_wo = nullptr, *m_formation = nullptr, *m_art = nullptr;
    QLabel *m_vorschlag = nullptr;
    QPushButton *m_ok = nullptr, *m_zurueck = nullptr;
    bool m_zurueckgenommen = false;
};

} // namespace tz
