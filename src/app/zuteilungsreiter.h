// Reiter „Wertungsrichter“ der Turnierseite: Ankreuzen aus der zentralen Liste, Übernahme eines Wertungspanels,
// Sperre nach der ersten Wertung und Warnungen zum Wertungsgericht.
#pragma once

#include <QCoreApplication>
#include <QString>
#include <QWidget>

#include <functional>

class QLabel;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;

namespace tz {

struct Kontext;
struct Turnier;

// Ohne Q_OBJECT, mit den Übersetzungen der Turnierseite.
class Zuteilungsreiter : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(tz::TurnierSeite)
public:
    // Was die Turnierseite beisteuert
    struct Zugang {
        std::function<Turnier *()> turnier; // das gezeigte, nullptr = keines
        std::function<void()> kopiere;      // Dialog „Zuteilung in andere Turniere kopieren“
        std::function<QString(const QString &titel, const QString &text)> begruendung;
    };
    Zuteilungsreiter(Kontext &k, Zugang zugang);

    void fuelle();
    void pruefe(); // Zähler und Warnungen
    bool uebernehmePanel(int panelId);

    QTableWidget *tabelle() const { return m_wr; }
    QPushButton *panelKnopf() const { return m_panelKnopf; }
    QLabel *gesperrt() const { return m_wrGesperrt; }
    QString warnung() const;

private:
    Turnier *turnier() const { return m_zugang.turnier(); }
    void angekreuzt(QTableWidgetItem *item);
    void fuellePanelmenue();

    Kontext &m_k;
    const Zugang m_zugang;
    QLabel *m_wrZaehler = nullptr, *m_wrGesperrt = nullptr, *m_wrWarnung = nullptr;
    QPushButton *m_panelKnopf = nullptr;
    QTableWidget *m_wr = nullptr;
    bool m_fuellt = false;
};

} // namespace tz
