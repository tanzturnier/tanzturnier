// Anzeige unter einem laufenden Abruf von der ESV: Wie lange schweigt sie schon,
// und wann bricht das Programm ab? Voll ist der Balken genau bei Ablauf der Frist
// (EsvClient::frist). Kommen Daten an, beginnt die Frist von vorn; der Balken läuft
// dann ohne Füllstand, weil die ESV die Gesamtgröße nicht nennt.
#pragma once

#include <QTimer>
#include <QWidget>

class QLabel;
class QProgressBar;

namespace tz {

class EsvClient;

class EsvWartebalken : public QWidget {
    Q_OBJECT
public:
    // Zeigt sich von selbst, solange `client` arbeitet. Der Platz bleibt sonst frei, damit nichts springt.
    explicit EsvWartebalken(EsvClient &client, QWidget *eltern = nullptr);

    // Für den Test
    QProgressBar *balken() const { return m_balken; }
    QLabel *text() const { return m_text; }

private:
    void aktualisiere();

    EsvClient &m_client;
    QProgressBar *m_balken;
    QLabel *m_text;
    QTimer m_takt;
};

} // namespace tz
