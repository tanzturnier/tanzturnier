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
    r.hilfe = static_cast<Assistentstufe>(std::clamp(s.value(QStringLiteral("hilfe"), static_cast<int>(r.hilfe)).toInt(), 0, static_cast<int>(Assistentstufe::Lesen)));
    r.vorbereitung = static_cast<Assistentstufe>(
        std::clamp(s.value(QStringLiteral("vorbereitung"), static_cast<int>(r.vorbereitung)).toInt(), 0, static_cast<int>(Assistentstufe::Vorschlagen)));
    // „Nur ansehen“ gab es hier bis 2026-12-28 zur Wahl. Der Haken kennt nur an und aus: Dann aus, nie still mehr.
    for (Assistentstufe *x : {&r.video, &r.vorbereitung})
        if (*x == Assistentstufe::Lesen)
            *x = Assistentstufe::Aus;
    r.bilder = s.value(QStringLiteral("bilder"), false).toBool();
    return r;
}

void Assistentrechte::speichern() const
{
    QSettings s;
    s.beginGroup(QStringLiteral("assistent"));
    s.setValue(QStringLiteral("an"), an);
    s.setValue(QStringLiteral("video"), static_cast<int>(video));
    s.setValue(QStringLiteral("hilfe"), static_cast<int>(hilfe));
    s.setValue(QStringLiteral("vorbereitung"), static_cast<int>(vorbereitung));
    s.setValue(QStringLiteral("bilder"), bilder);
}

bool Assistentrechte::erlaubt(Assistentbereich b, Assistentstufe s) const
{
    switch (b) {
    case Assistentbereich::Video: return an && video >= s;
    case Assistentbereich::Hilfe: return an && hilfe >= s && s <= Assistentstufe::Lesen;
    case Assistentbereich::Vorbereitung: return an && vorbereitung >= s && s <= Assistentstufe::Vorschlagen;
    }
    return false;
}

} // namespace tz
