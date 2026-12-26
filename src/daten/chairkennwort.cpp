#include "chairkennwort.h"

#include <QMessageAuthenticationCode>
#include <QRandomGenerator>

namespace tz {

namespace {

constexpr int kDurchlaeufe = 100000;

// PBKDF2 (RFC 8018), ein Block: SHA-256 liefert genau die 32 Byte.
QByteArray pbkdf2(const QByteArray &kennwort, const QByteArray &salz, int durchlaeufe)
{
    QMessageAuthenticationCode mac(QCryptographicHash::Sha256, kennwort);
    mac.addData(salz);
    mac.addData(QByteArray("\0\0\0\1", 4));
    QByteArray u = mac.result(), t = u;
    for (int i = 1; i < durchlaeufe; ++i) {
        mac.reset();
        mac.addData(u);
        u = mac.result();
        for (int b = 0; b < t.size(); ++b)
            t[b] = static_cast<char>(t[b] ^ u[b]);
    }
    return t;
}

QByteArray bereit(const QString &kennwort) { return kennwort.normalized(QString::NormalizationForm_KC).toUtf8(); }

} // namespace

bool hatChairKennwort(const Veranstaltung &v) { return !v.chairKennwort.wert.empty(); }

bool setzeChairKennwort(Veranstaltung &v, const QString &kennwort)
{
    if (kennwort.size() < kChairMindestlaenge)
        return false;
    QByteArray salz(16, '\0');
    QRandomGenerator::system()->generate(reinterpret_cast<quint32 *>(salz.data()), reinterpret_cast<quint32 *>(salz.data() + salz.size()));
    v.chairKennwort = {salz.toHex().toStdString(), pbkdf2(bereit(kennwort), salz, kDurchlaeufe).toHex().toStdString(), kDurchlaeufe};
    return true;
}

bool pruefeChairKennwort(const Veranstaltung &v, const QString &kennwort)
{
    const auto &k = v.chairKennwort;
    if (!hatChairKennwort(v) || k.durchlaeufe < 1 || k.durchlaeufe > 10000000)
        return false;
    const QByteArray ist = pbkdf2(bereit(kennwort), QByteArray::fromHex(QByteArray::fromStdString(k.salz)), k.durchlaeufe),
                     soll = QByteArray::fromHex(QByteArray::fromStdString(k.wert));
    if (ist.size() != soll.size())
        return false;
    int anders = 0;
    for (int i = 0; i < ist.size(); ++i)
        anders |= ist[i] ^ soll[i];
    return anders == 0;
}

} // namespace tz
