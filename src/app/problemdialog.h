// „Problem melden“ (docs/diagnose.md): ein Satz genügt, den Rest sammelt das Programm.
// Danach steht hier groß die Berichtsnummer zum Vorlesen am Telefon.
#pragma once

#include "diagnose/bericht.h"

#include <QDialog>
#include <QImage>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;

namespace tz {

class DiagnoseAnbindung;

class ProblemDialog final : public QDialog {
    Q_OBJECT
public:
    ProblemDialog(DiagnoseAnbindung &a, const QList<QImage> &bilder, bool veranstaltungOffen, QWidget *eltern);

    QPlainTextEdit *text() const { return m_text; } // Selbsttest
    void sende();
    void speichere(QString pfad = {}); // leer: fragen
    QString nummer() const { return m_nummer; }

private:
    void baueEingabe(bool veranstaltungOffen, bool sendbar);
    void baueErgebnis();
    void stelleZusammen(std::function<void(const Bericht &)> weiter);
    void zeigeErgebnis(const QString &nummer, const QString &stand);

    DiagnoseAnbindung &m_a;
    QList<QImage> m_bilder;
    QStackedWidget *m_seiten;
    QPlainTextEdit *m_text;
    QLineEdit *m_kontakt;
    QCheckBox *m_mitBild, *m_mitDatei;
    QLabel *m_lage, *m_grosseNummer, *m_stand;
    QPushButton *m_senden, *m_speichern;
    QString m_nummer;
};

} // namespace tz
