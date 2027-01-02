// „Paar nachmelden“: Namen und Verein, auf Wunsch aus der Starterliste der ESV oder der Veranstaltung ergänzt.
#pragma once

#include "ablaufdialog.h"

#include "esv/esvbestand.h"
#include "esv/esvimport.h"

#include <optional>
#include <vector>

class QLabel;
class QLineEdit;

namespace tz {

struct Nachmeldung {
    const Turnier *zu = nullptr; // bei gemeinsam getanzten Turnieren das gewählte
    StarterArt art = StarterArt::Paar;
    QString name, partnerin, verein; // `name`: Partner, Starter oder Team
    Sonderstart sonderstart = Sonderstart::Keine;
    std::optional<EsvStarter> esv; // Fund in der Starterliste der ESV
};
// Denselben Starter melden, nicht verdoppeln: derselbe wie der Fund der ESV, sonst dieselben Namen und kein anderer
// Verein. nullptr = noch nicht in der Veranstaltung.
Starter *vorhandenerStarter(Veranstaltung &v, const Nachmeldung &n);

class NachmeldeDialog : public Ablaufdialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    NachmeldeDialog(Ablaufzugriff zugriff, const Turnier &t, QWidget *eltern);
    Nachmeldung nachmeldung() const;

private:
    void baueTurnierwahl();
    void baueNamen();
    void baueArt();
    void baueEsvSuche();
    void ergaenzeAusEsv(const EsvBestand &bestand);
    QString esvText(const EsvStarter &es) const;
    void baueVorschlaege();
    void baueKnoepfe();
    void zeigeArten(); // was die ESV erlaubt, gilt je Turnier
    const Turnier &ursprung() const;

    const Turnier &m_t;
    const StarterArt m_starterart;
    std::vector<const Turnier *> m_gemeinsam;
    std::optional<EsvStarter> m_esvStarter;
    QFormLayout *m_form = nullptr;
    QComboBox *m_zuTurnier = nullptr, *m_art = nullptr;
    QLineEdit *m_partner = nullptr, *m_partnerin = nullptr, *m_verein = nullptr, *m_nummer = nullptr;
    QLabel *m_esvGesperrt = nullptr, *m_befund = nullptr;
};

} // namespace tz
