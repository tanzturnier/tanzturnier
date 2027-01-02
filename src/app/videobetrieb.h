// Das Fenster der Videoausgabe (Einblendungen), höchstens eines; rein lesend, auch am Arbeitsplatz „nur Ansicht“.
#pragma once

#include "fensterzugang.h"

#include <QObject>
#include <QPointer>

namespace tz {

class VideoSteuerung;

class Videobetrieb final : public QObject {
public:
    explicit Videobetrieb(const Fensterzugang &fenster);
    ~Videobetrieb() override;

    VideoSteuerung *steuerung() const; // nullptr = zu
    VideoSteuerung *oeffne(int turnier);
    void aktualisiere(); // wenn offen
    void schliesse();
    bool darfEnden() const; // fragt, wenn noch gesendet wird

private:
    Fensterzugang m_f;
    QPointer<VideoSteuerung> m_video;
};

} // namespace tz
