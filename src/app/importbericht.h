// Fenster nach einer Übernahme aus ESV oder WDSF: Zusammenfassung, darunter höchstens
// eine Zeile je Punkt; Einzelheiten zugeklappt und kopierbar.
#pragma once

#include "abgleich/importpunkt.h"

#include <QDialog>

class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace tz {

class ImportberichtDialog : public QDialog {
    Q_OBJECT
public:
    ImportberichtDialog(const QString &titel, const QString &zusammenfassung, const QList<Importpunkt> &punkte, QWidget *eltern = nullptr);

    // Für den Test
    QLabel *punkte() const { return m_punkte; }
    QPlainTextEdit *einzelheiten() const { return m_feld; }
    QPushButton *einzelheitenKnopf() const { return m_knopf; }

private:
    QLabel *m_punkte;
    QPlainTextEdit *m_feld;
    QPushButton *m_knopf, *m_kopieren;
};

void zeigeImportbericht(QWidget *eltern, const QString &titel, const QString &zusammenfassung, const QList<Importpunkt> &punkte);

// Bis zu drei kurze Hinweise stehen als Punkte da; mehr werden zu einer Zeile mit Anzahl, der Wortlaut unter den
// Einzelheiten. Gleichlautende nur einmal.
QList<Importpunkt> punkteAusHinweisen(QStringList hinweise);

} // namespace tz
