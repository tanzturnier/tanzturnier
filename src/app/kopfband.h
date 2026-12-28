#pragma once

#include <QWidget>

namespace tz {

// Randloses Farbband oben im Check-in-Fenster, in den Farben des Logos und der Digi-App. Der Verlauf läuft nur
// waagerecht, deshalb gehen zwei gleich breite Bänder übereinander nahtlos ineinander über. In Hell und Dunkel gleich.
class Kopfband final : public QWidget {
    Q_OBJECT
public:
    explicit Kopfband(QWidget *eltern = nullptr);

protected:
    void paintEvent(QPaintEvent *e) override;
};

} // namespace tz
