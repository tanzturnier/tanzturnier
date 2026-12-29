#include "esvwartebalken.h"

#include "esv/esvclient.h"
#include "sprache.h"
#include "systemfarben.h"

#include <QLabel>
#include <QProgressBar>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {
constexpr int kTakt = 200;         // ms
constexpr qint64 kFliesst = 2000;  // ms seit dem letzten Byte, solange gilt der Empfang als laufend
} // namespace

EsvWartebalken::EsvWartebalken(EsvClient &client, QWidget *eltern) : QWidget(eltern), m_client(client)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    m_balken = new QProgressBar(this);
    m_balken->setTextVisible(false); // macOS zeigt dort nie Text, die Zahlen stehen darunter
    layout->addWidget(m_balken);
    m_text = new QLabel(this);
    setzeTextrolle(m_text, Farbrolle::Gedaempft);
    layout->addWidget(m_text);

    QSizePolicy platz = sizePolicy();
    platz.setVerticalPolicy(QSizePolicy::Fixed);
    platz.setRetainSizeWhenHidden(true);
    setSizePolicy(platz);

    m_takt.setInterval(kTakt);
    connect(&m_takt, &QTimer::timeout, this, &EsvWartebalken::aktualisiere);
    connect(&m_client, &EsvClient::wartendGeaendert, this, &EsvWartebalken::aktualisiere);
    aktualisiere();
}

void EsvWartebalken::aktualisiere()
{
    const bool laeuft = m_client.wartend() > 0;
    setVisible(laeuft);
    if (!laeuft) {
        m_takt.stop();
        return;
    }
    if (!m_takt.isActive())
        m_takt.start();
    const int frist = m_client.frist();
    const qint64 stille = std::min<qint64>(m_client.stille(), frist), empfangen = m_client.empfangen();
    if (empfangen > 0 && stille < kFliesst) {
        m_balken->setRange(0, 0);
        m_text->setText(tr("Daten kommen an: %1").arg(anzeigeLocale().formattedDataSize(empfangen, 1, QLocale::DataSizeTraditionalFormat)));
        return;
    }
    m_balken->setRange(0, frist);
    m_balken->setValue(static_cast<int>(stille));
    const QString muster = empfangen > 0 ? tr("Keine weiteren Daten seit %1 s, Abbruch nach %2 s") : tr("Warte auf Antwort seit %1 s, Abbruch nach %2 s");
    m_text->setText(muster.arg(stille / 1000).arg(frist / 1000));
}

} // namespace tz
