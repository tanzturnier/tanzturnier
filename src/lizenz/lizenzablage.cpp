#include "lizenz/lizenzablage.h"

#include <QSettings>

namespace tz {

namespace {
const QString kEintrag = QStringLiteral("lizenz/schluessel");
}

const QList<QByteArray> &eingebauteLizenzschluessel()
{
    static const QList<QByteArray> alle = [] {
        QList<QByteArray> l;
        for (const QByteArray &k : QByteArray(TZ_LIZENZ_OEFFENTLICH).split(','))
            if (const QByteArray roh = QByteArray::fromBase64(k, QByteArray::Base64UrlEncoding); roh.size() == 32)
                l << roh;
        return l;
    }();
    return alle;
}

QString gespeicherteLizenz()
{
    return QSettings().value(kEintrag).toString();
}

void speichereLizenz(const QString &text)
{
    QSettings s;
    if (text.trimmed().isEmpty())
        s.remove(kEintrag);
    else
        s.setValue(kEintrag, text.simplified());
}

Lizenzpruefung eingetrageneLizenz(const QDate &tag)
{
    return pruefeLizenz(gespeicherteLizenz(), eingebauteLizenzschluessel(), tag);
}

} // namespace tz
