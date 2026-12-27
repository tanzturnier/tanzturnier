#include "assistentrechte.h"

#include <QSettings>

#include <algorithm>

namespace tz {

Assistentrechte Assistentrechte::laden()
{
    QSettings s;
    s.beginGroup(QStringLiteral("assistent"));
    Assistentrechte r;
    r.an = s.value(QStringLiteral("an"), false).toBool();
    // Höchstens „vorschlagen“, auch wenn in den Einstellungen mehr steht.
    r.video = static_cast<Assistentstufe>(std::clamp(s.value(QStringLiteral("video"), static_cast<int>(r.video)).toInt(), 0,
                                                     static_cast<int>(Assistentstufe::Vorschlagen)));
    r.bilder = s.value(QStringLiteral("bilder"), false).toBool();
    return r;
}

void Assistentrechte::speichern() const
{
    QSettings s;
    s.beginGroup(QStringLiteral("assistent"));
    s.setValue(QStringLiteral("an"), an);
    s.setValue(QStringLiteral("video"), static_cast<int>(video));
    s.setValue(QStringLiteral("bilder"), bilder);
}

bool Assistentrechte::erlaubt(Assistentbereich b, Assistentstufe s) const
{
    switch (b) {
    case Assistentbereich::Video: return an && video >= s;
    }
    return false;
}

} // namespace tz
