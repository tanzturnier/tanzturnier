#include "summenschutz.h"

#include <QJsonDocument>

#include <memory>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace tz {

namespace {

constexpr int kRunden = 100'000, kSalz = 16, kNonce = 12, kTag = 16, kSchluessel = 32;

struct Frei {
    void operator()(EVP_CIPHER_CTX *c) const { EVP_CIPHER_CTX_free(c); }
};

const unsigned char *u(const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); }
unsigned char *u(QByteArray &b) { return reinterpret_cast<unsigned char *>(b.data()); }

QByteArray zufall(int n)
{
    QByteArray b(n, Qt::Uninitialized);
    return RAND_bytes(u(b), n) == 1 ? b : QByteArray();
}

// Mitgeprüft: Ein Block gilt nur für seinen Wertungsrichter.
QByteArray kopf(int wertungsrichterId) { return "tanzturnier-digi-summen|" + QByteArray::number(wertungsrichterId); }

} // namespace

Summenschluessel summenschluessel(const QString &pin, const QByteArray &salz)
{
    Summenschluessel s;
    s.pin = pin;
    s.salz = salz.size() == kSalz ? salz : zufall(kSalz);
    if (!pin.isEmpty() && s.salz.size() == kSalz) {
        // OpenSSL statt QPasswordDigestor: derselbe Schlüssel in einem Bruchteil der Zeit. Beim ersten Bogen jedes Wertungsrichters
        // wartet der Turnierrechner darauf; senden drei Säle zugleich, summierte es sich auf Sekunden.
        const QByteArray p = pin.toUtf8();
        QByteArray k(kSchluessel, Qt::Uninitialized);
        if (PKCS5_PBKDF2_HMAC(p.constData(), static_cast<int>(p.size()), u(s.salz), kSalz, kRunden, EVP_sha256(), kSchluessel, u(k)) == 1)
            s.schluessel = k;
    }
    return s;
}

QByteArray salzVon(const QJsonObject &block) { return QByteArray::fromBase64(block["salz"].toString().toLatin1()); }

QJsonObject verschluessleSummen(const Summenschluessel &s, int wr, const QJsonArray &summen)
{
    const QByteArray klar = QJsonDocument(summen).toJson(QJsonDocument::Compact), k = kopf(wr), nonce = zufall(kNonce);
    const std::unique_ptr<EVP_CIPHER_CTX, Frei> c(EVP_CIPHER_CTX_new());
    QByteArray aus(klar.size(), Qt::Uninitialized), tag(kTag, Qt::Uninitialized);
    int n = 0;
    if (!c || s.schluessel.size() != kSchluessel || nonce.size() != kNonce
        || EVP_EncryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, u(s.schluessel), u(nonce)) != 1
        || EVP_EncryptUpdate(c.get(), nullptr, &n, u(k), static_cast<int>(k.size())) != 1
        || EVP_EncryptUpdate(c.get(), u(aus), &n, u(klar), static_cast<int>(klar.size())) != 1
        || EVP_EncryptFinal_ex(c.get(), u(aus) + n, &n) != 1
        || EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_GET_TAG, kTag, tag.data()) != 1)
        return {};
    return {{"wr", wr}, {"salz", QString::fromLatin1(s.salz.toBase64())}, {"daten", QString::fromLatin1((nonce + tag + aus).toBase64())}};
}

std::optional<QJsonArray> entschluessleSummen(const Summenschluessel &s, const QJsonObject &block)
{
    const QByteArray alles = QByteArray::fromBase64(block["daten"].toString().toLatin1()), k = kopf(block["wr"].toInt());
    if (s.schluessel.size() != kSchluessel || alles.size() <= kNonce + kTag)
        return std::nullopt;
    const QByteArray nonce = alles.first(kNonce), ein = alles.mid(kNonce + kTag);
    QByteArray tag = alles.mid(kNonce, kTag), aus(ein.size(), Qt::Uninitialized);
    const std::unique_ptr<EVP_CIPHER_CTX, Frei> c(EVP_CIPHER_CTX_new());
    int n = 0;
    if (!c || EVP_DecryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, u(s.schluessel), u(nonce)) != 1
        || EVP_DecryptUpdate(c.get(), nullptr, &n, u(k), static_cast<int>(k.size())) != 1
        || EVP_DecryptUpdate(c.get(), u(aus), &n, u(ein), static_cast<int>(ein.size())) != 1
        || EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_SET_TAG, kTag, tag.data()) != 1
        || EVP_DecryptFinal_ex(c.get(), u(aus) + n, &n) != 1)
        return std::nullopt;
    return QJsonDocument::fromJson(aus).array();
}

} // namespace tz
