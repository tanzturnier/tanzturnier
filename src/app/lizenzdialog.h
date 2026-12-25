// Dialog „Programmlizenz …“ im Menü „Hilfe“: Schlüssel eintragen, Inhaber, Laufzeit und
// freigeschaltete Module zeigen (docs/lizenzschluessel.md). Geprüft wird ohne
// Internet, auch am Turniertag.
#pragma once

#include "lizenz/lizenzablage.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;

namespace tz {

// Ein Satz für „Über Tanzturnier“; leer ohne Lizenz.
QString lizenzzeile(const Lizenzpruefung &p);
// Hinweis für das Menü ab 30 Tagen vor dem Ablauf („läuft in 12 Tagen ab“), sonst leer.
QString lizenzablaufHinweis(const Lizenzpruefung &p, const QDate &heute);

// Warum das Modul mit dieser Lizenz nicht frei ist, ein Satz für den Nutzer; leer = frei.
QString lizenzmangel(const Lizenzpruefung &p, Lizenzmodul modul);

class LizenzDialog : public QDialog {
    Q_OBJECT
public:
    explicit LizenzDialog(QWidget *eltern = nullptr, const QList<QByteArray> &geheimnisse = eingebauteLizenzgeheimnisse());

    // Für das Senden eines Ergebnisses: Es zählt der Tag des Turniers. Eine Lizenz, die an ihm
    // galt, lässt sich dann auch nach ihrem Ablauf noch eintragen.
    void setzeTurniertag(const QDate &tag);

    // Für den Selbsttest
    QLineEdit *name() const { return m_name; }
    QLineEdit *eingabe() const { return m_eingabe; }
    QPushButton *eintragen() const { return m_eintragen; }
    QPushButton *entfernen() const { return m_entfernen; }
    QString standText() const;

private:
    void zeigeStand();
    void pruefeEingabe();

    QList<QByteArray> m_geheimnisse;
    QDate m_turniertag;
    QLabel *m_stand, *m_module, *m_meldung;
    QLineEdit *m_name, *m_eingabe;
    QPushButton *m_eintragen, *m_entfernen;
};

} // namespace tz
