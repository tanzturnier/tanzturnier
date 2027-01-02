#include "heatdrawtoken.h"

// kToken, kTokenLaenge: von src/heatdraw/CMakeLists.txt erzeugt
#include "heatdrawtoken.inc"

namespace tz {

QString eingebautesHeatdrawToken()
{
    QByteArray b;
    for (int i = 0; i < kTokenLaenge; ++i)
        b += static_cast<char>(kToken[i] ^ ((i * 167 + 89) & 0xff));
    return QString::fromLatin1(b);
}

} // namespace tz
