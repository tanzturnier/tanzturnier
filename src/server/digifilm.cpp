#include "digifilm.h"

#include <QCryptographicHash>
#include <QJsonDocument>

#include <memory>
#include <openssl/evp.h>

namespace tz {

namespace {

constexpr int kNonce = 12, kTag = 16, kKopf = 1 + kFilmKennung;
constexpr int kAusgepackt = 1024 * 1024; // mehr packt kein Digi ein

struct Frei {
    void operator()(EVP_CIPHER_CTX *c) const { EVP_CIPHER_CTX_free(c); }
};

const unsigned char *u(const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); }

QByteArray ableitung(const char *zweck, const QString &sitzung)
{
    return QCryptographicHash::hash(QByteArray(zweck) + sitzung.toUtf8(), QCryptographicHash::Sha256);
}

QByteArray packeAus(const QByteArray &zlib)
{
    // qUncompress erwartet die Länge davor. Sie ist nur ein Anhalt: Fehlt Platz, nimmt es mehr.
    QByteArray b(4, '\0');
    b[2] = char(0x40); // 16 KB
    const QByteArray aus = qUncompress(b + zlib);
    return aus.size() <= kAusgepackt ? aus : QByteArray();
}

} // namespace

QByteArray filmKennung(const QString &sitzung) { return ableitung("tz-film-kennung|", sitzung).first(kFilmKennung); }

QByteArray filmKennungAus(const QByteArray &film)
{
    if (film.size() <= kKopf + kNonce + kTag || film.size() > kFilmHoechstens || film[0] != char(kFilmFassung))
        return {};
    return film.mid(1, kFilmKennung);
}

std::optional<QJsonObject> oeffneFilm(const QByteArray &film, const QString &sitzung)
{
    if (sitzung.isEmpty() || filmKennungAus(film) != filmKennung(sitzung))
        return std::nullopt;
    const QByteArray k = ableitung("tz-film-schluessel|", sitzung), kopf = film.first(kKopf), nonce = film.mid(kKopf, kNonce);
    const QByteArray ein = film.sliced(kKopf + kNonce, film.size() - kKopf - kNonce - kTag);
    QByteArray tag = film.last(kTag), klar(ein.size(), Qt::Uninitialized);
    auto *ziel = reinterpret_cast<unsigned char *>(klar.data());
    const std::unique_ptr<EVP_CIPHER_CTX, Frei> c(EVP_CIPHER_CTX_new());
    int n = 0;
    if (!c || EVP_DecryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, u(k), u(nonce)) != 1
        || EVP_DecryptUpdate(c.get(), nullptr, &n, u(kopf), static_cast<int>(kopf.size())) != 1
        || EVP_DecryptUpdate(c.get(), ziel, &n, u(ein), static_cast<int>(ein.size())) != 1
        || EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_SET_TAG, kTag, tag.data()) != 1
        || EVP_DecryptFinal_ex(c.get(), ziel + n, &n) != 1)
        return std::nullopt;
    const QJsonDocument d = QJsonDocument::fromJson(packeAus(klar));
    return d.isObject() ? std::optional(d.object()) : std::nullopt;
}

} // namespace tz
