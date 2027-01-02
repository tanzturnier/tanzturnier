#include "videobetrieb.h"

#include "freiesfenster.h"
#include "seiten.h"
#include "videoausgabe.h"
#include "videovorlage.h"

#include <QScreen>

namespace tz {

Videobetrieb::Videobetrieb(const Fensterzugang &fenster) : QObject(fenster.fenster), m_f(fenster) {}
Videobetrieb::~Videobetrieb() = default;

VideoSteuerung *Videobetrieb::steuerung() const { return m_video; }

VideoSteuerung *Videobetrieb::oeffne(int turnier)
{
    if (m_f.zeigtAuswahl())
        return nullptr;
    if (!m_video) {
        m_video = new VideoSteuerung(m_f.v, m_f.fenster);
        machFrei(m_video);
        m_video->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_video, &QDialog::finished, this, [this] { m_video = nullptr; });
        // Videovorlagen gehören zur Veranstaltung; in der Ansicht bleiben sie, wie sie sind.
        if (!m_f.nurAnsicht())
            m_video->speichereVorlagen = [this](const QList<Videovorlage> &vorlagen, const QString &gewaehlt) {
                if (setzeVideovorlagen(m_f.v, vorlagen, gewaehlt))
                    m_f.kontext.geaendert();
            };
        if (!m_f.nurAnsicht())
            m_video->speichereTurniervorlage = [this](int turnier, const QString &gewaehlt) {
                std::string &alt = m_f.v.turniere.at(static_cast<std::size_t>(turnier)).videovorlage;
                if (alt == gewaehlt.toStdString())
                    return;
                alt = gewaehlt.toStdString();
                m_f.kontext.geaendert();
            };
        // So groß wie möglich: Vorschau und Sendebild bekommen den ganzen Zuwachs.
        const QSize platz = m_f.fenster->screen()->availableSize();
        m_video->resize(m_video->sizeHint().expandedTo(QSize(1680, 980)).boundedTo(platz * 9 / 10));
    }
    m_video->aktualisiere(); // auch neu: Die Turniervorlage ist erst mit den Rückrufen oben wählbar.
    if (turnier >= 0)
        m_video->setzeTurnier(turnier);
    holeNachVorn(m_video);
    return m_video;
}

void Videobetrieb::aktualisiere()
{
    if (m_video)
        m_video->aktualisiere();
}

void Videobetrieb::schliesse()
{
    if (!m_video)
        return;
    m_video->close();
    m_video = nullptr;
}

bool Videobetrieb::darfEnden() const { return !m_video || m_video->darfEnden(); }

} // namespace tz
