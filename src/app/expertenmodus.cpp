#include "app/expertenmodus.h"

#include <QSettings>

namespace tz {

namespace {
const QString kSchluessel = QStringLiteral("expertenmodus");
}

Expertenmodus &Expertenmodus::instanz()
{
    static Expertenmodus e;
    return e;
}

bool expertenmodus()
{
    return QSettings().value(kSchluessel, false).toBool();
}

void setzeExpertenmodus(bool an)
{
    if (an == expertenmodus())
        return;
    if (an)
        QSettings().setValue(kSchluessel, true);
    else
        QSettings().remove(kSchluessel);
    emit Expertenmodus::instanz().geaendert();
}

std::function<bool(const QString &)> &expertenfrageErsatz()
{
    static std::function<bool(const QString &)> ersatz;
    return ersatz;
}

} // namespace tz
