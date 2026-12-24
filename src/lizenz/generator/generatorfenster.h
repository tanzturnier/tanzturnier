// Fenster des Lizenzgenerators: Geheimnis anlegen, öffnen, Lizenzen ausstellen.
// Nur für den Aussteller, deshalb nur deutsch.
#pragma once

#include "lizenz/ausgabe.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

namespace tz {

class Generatorfenster : public QWidget {
    Q_OBJECT
public:
    explicit Generatorfenster(const QString &ordner, QWidget *eltern = nullptr);
    bool oeffne(); // Geheimnis anlegen oder öffnen; false = abgebrochen

private:
    void rechneEnde();
    void stelleAus();

    QString m_ordner;
    Aussteller m_aussteller;
    QLineEdit *m_inhaber;
    QList<QCheckBox *> m_module;
    QDateEdit *m_ab, *m_bis;
    QComboBox *m_laufzeit;
    QSpinBox *m_zahl;
    QPushButton *m_ausstellen, *m_kopieren;
    QLabel *m_ergebnis, *m_meldung, *m_pruefzeichen;
};

} // namespace tz
