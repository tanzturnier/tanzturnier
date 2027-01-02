// Anzeige am Arbeitsplatz „nur Ansicht“ (Mehrplatz 2a): gelbe Netzwerkleiste mit Hinweis und die
// Sperre der Eingaben im Arbeitsbereich. Ob die Ansicht gilt, weiß das Hauptfenster.
#pragma once

#include "fensterzugang.h"

#include <QObject>

class QLabel;
class QMainWindow;
class QToolBar;

namespace tz {

class Nuransicht final : public QObject {
public:
    Nuransicht(const Fensterzugang &fenster, QMainWindow *hauptfenster);

    void schalteEin(QWidget *bereich, std::function<bool(QWidget *, bool)> schlucken); // siehe Ansichtssperre
    void schalteAus();
    QString text() const; // mit dem Namen des Hauptrechners, soweit bekannt
    void setzeHinweis(const QString &text);

private:
    Fensterzugang m_f;
    QMainWindow *m_fenster;
    QToolBar *m_netzLeiste = nullptr;
    QLabel *m_netzHinweis = nullptr;
    QObject *m_ansichtsSperre = nullptr;
};

} // namespace tz
