#include "lizenz/lizenzablage.h"

#include <QSettings>

// kGeheim, kGeheimAnzahl: von src/lizenz/CMakeLists.txt aus TANZTURNIER_LIZENZ_GEHEIMNIS
// erzeugt, mit einer festen Folge verknüpft. Das hält nur `strings` ab, sonst nichts.
#include "lizenzgeheimnis.inc"

namespace tz {

namespace {
const QString kName = QStringLiteral("lizenz/inhaber");
const QString kSchluessel = QStringLiteral("lizenz/schluessel");
}

const QList<QByteArray> &eingebauteLizenzgeheimnisse()
{
    static const QList<QByteArray> alle = [] {
        QList<QByteArray> l;
        for (int k = 0; k < kGeheimAnzahl; ++k) {
            QByteArray g(kLizenzGeheimnisBytes, '\0');
            for (int j = 0; j < kLizenzGeheimnisBytes; ++j) {
                const int i = k * kLizenzGeheimnisBytes + j;
                g[j] = static_cast<char>(kGeheim[i] ^ ((i * 167 + 89) % 256));
            }
            l << g;
        }
        return l;
    }();
    return alle;
}

GespeicherteLizenz gespeicherteLizenz()
{
    const QSettings s;
    return {s.value(kName).toString(), s.value(kSchluessel).toString()};
}

void speichereLizenz(const QString &inhaber, const QString &schluessel)
{
    QSettings s;
    if (schluessel.trimmed().isEmpty()) {
        s.remove(kName);
        s.remove(kSchluessel);
    } else {
        s.setValue(kName, inhaber.simplified());
        s.setValue(kSchluessel, schluessel.simplified().toUpper());
    }
}

Lizenzpruefung eingetrageneLizenz(const QDate &tag)
{
    const GespeicherteLizenz g = gespeicherteLizenz();
    return pruefeLizenz(g.inhaber, g.schluessel, eingebauteLizenzgeheimnisse(), tag);
}

} // namespace tz
