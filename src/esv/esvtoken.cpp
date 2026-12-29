#include "esvtoken.h"

// kToken, kTokenLaenge: von src/esv/CMakeLists.txt erzeugt
#include "esvtoken.inc"

namespace tz {

QString eingebauterEsvToken()
{
    QByteArray b;
    for (int i = 0; i < kTokenLaenge; ++i)
        b += static_cast<char>(kToken[i] ^ ((i * 167 + 89) & 0xff));
    return QString::fromLatin1(b);
}

} // namespace tz
