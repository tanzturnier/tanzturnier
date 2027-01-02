// Reiter „Festlegung“ der absoluten Wertung (ajsdialog.h): Verfahren, Toleranz, Werte je Gruppentanz, Kreuze und Gruppen
// der Wertungsrichter. Zeigt den Stand und meldet, was gewählt wurde; geändert wird die Runde im Dialog.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QWidget>

#include <functional>
#include <string>

class QComboBox;
class QFormLayout;
class QLabel;
class QPushButton;
class QSpinBox;
class QTableWidget;

namespace tz {

struct AjsRegeln;
class AjsFestlegung;

class AjsFestlegungsseite final : public QWidget
{
    Q_DECLARE_TR_FUNCTIONS(tz::AjsRundenDialog)
public:
    // Wohin eine Wahl geht; alle müssen gesetzt sein.
    struct Wege {
        std::function<void(int hundertstel)> toleranz;
        std::function<void(const std::string &)> fassung;
        std::function<void(int)> kriterien;
        std::function<void(int)> kreuze;
        std::function<void()> vorschlag;
        std::function<void(int wertungsrichterId, int gruppe)> gruppe;
        std::function<void(int wertungsrichterId, bool aus)> ausgefallen;
        std::function<QString(int wertungsrichterId)> wrName;
    };
    AjsFestlegungsseite(Wege wege, QWidget *eltern);

    void zeige(const AjsFestlegung &f, const Turnier &t, const Runde &r);
    QLabel *stand() const { return m_festStand; }

private:
    void fuelleVerfahren(const AjsFestlegung &f, const Runde &r);
    void fuelleKriterien(const AjsFestlegung &f, const Runde &r);
    void fuelleGruppen(const AjsRegeln &regeln, const Turnier &t, const Runde &r);

    Wege m_wege;
    bool m_fuellt = false;
    QLabel *m_geltung = nullptr;
    QComboBox *m_toleranz = nullptr;
    QFormLayout *m_festForm = nullptr;
    QComboBox *m_fassung = nullptr;
    QComboBox *m_kriterien = nullptr;
    QSpinBox *m_kreuze = nullptr;
    QTableWidget *m_gruppen = nullptr;
    QPushButton *m_vorschlag = nullptr;
    QLabel *m_festStand = nullptr;
};

} // namespace tz
