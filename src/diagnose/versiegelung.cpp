#include "diagnose/versiegelung.h"

#include <QJsonDocument>

#include <openssl/evp.h>
#include <openssl/kdf.h>

#include <memory>

namespace tz {

namespace {

const QByteArray kKennung = QByteArrayLiteral("TZBERICHT1\n");
constexpr qsizetype kMarke = 16, kSchluessel = 32;

using Schluessel = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using Kontext = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
using Chiffre = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

const unsigned char *u(const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); }
unsigned char *u(QByteArray &b) { return reinterpret_cast<unsigned char *>(b.data()); }

Schluessel privater(const QByteArray &b)
{
    return {b.size() == kSchluessel ? EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, nullptr, u(b), size_t(b.size())) : nullptr, &EVP_PKEY_free};
}

Schluessel oeffentlicher(const QByteArray &b)
{
    return {b.size() == kSchluessel ? EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, nullptr, u(b), size_t(b.size())) : nullptr, &EVP_PKEY_free};
}

QByteArray roh(EVP_PKEY *k, bool privat)
{
    QByteArray aus(kSchluessel, '\0');
    size_t n = size_t(aus.size());
    const int ok = k ? (privat ? EVP_PKEY_get_raw_private_key : EVP_PKEY_get_raw_public_key)(k, u(aus), &n) : 0;
    return ok == 1 ? aus : QByteArray();
}

Schluessel erzeuge()
{
    EVP_PKEY *k = nullptr;
    const Kontext c(EVP_PKEY_CTX_new_id(EVP_PKEY_X25519, nullptr), &EVP_PKEY_CTX_free);
    if (c && EVP_PKEY_keygen_init(c.get()) == 1)
        EVP_PKEY_keygen(c.get(), &k);
    return {k, &EVP_PKEY_free};
}

// Gemeinsames Geheimnis über HKDF; `einmal` und `ziel` binden den Schlüssel an diesen Bericht.
QByteArray ableite(EVP_PKEY *eigen, EVP_PKEY *fremd, const QByteArray &einmal, const QByteArray &ziel)
{
    const Kontext c(eigen && fremd ? EVP_PKEY_CTX_new(eigen, nullptr) : nullptr, &EVP_PKEY_CTX_free);
    QByteArray geheim(kSchluessel, '\0'), aus(kSchluessel, '\0');
    size_t n = size_t(geheim.size()), m = size_t(aus.size());
    if (!c || EVP_PKEY_derive_init(c.get()) != 1 || EVP_PKEY_derive_set_peer(c.get(), fremd) != 1
        || EVP_PKEY_derive(c.get(), u(geheim), &n) != 1)
        return {};
    const QByteArray salz = einmal + ziel, zweck = "tanzturnier-bericht-1";
    const Kontext h(EVP_PKEY_CTX_new_id(EVP_PKEY_HKDF, nullptr), &EVP_PKEY_CTX_free);
    if (!h || EVP_PKEY_derive_init(h.get()) != 1 || EVP_PKEY_CTX_set_hkdf_md(h.get(), EVP_sha256()) != 1
        || EVP_PKEY_CTX_set1_hkdf_salt(h.get(), u(salz), int(salz.size())) != 1
        || EVP_PKEY_CTX_set1_hkdf_key(h.get(), u(geheim), int(n)) != 1
        || EVP_PKEY_CTX_add1_hkdf_info(h.get(), u(zweck), int(zweck.size())) != 1 || EVP_PKEY_derive(h.get(), u(aus), &m) != 1)
        return {};
    return aus;
}

// Jeder Schlüssel verschließt genau einen Bericht, deshalb darf die Nonce fest sein.
const QByteArray kNonce(12, '\0');

// Kennung und Kopfzeile samt Zeilenende; 0, wenn es kein Bericht ist.
qsizetype kopfende(const QByteArray &d)
{
    if (!d.startsWith(kKennung))
        return 0;
    const qsizetype e = d.left(64 * 1024).indexOf('\n', kKennung.size());
    return e < 0 ? 0 : e + 1;
}

} // namespace

Schluesselpaar neuesSchluesselpaar()
{
    const Schluessel k = erzeuge();
    return {roh(k.get(), false), roh(k.get(), true)};
}

QByteArray oeffentlicherSchluessel(const QByteArray &privat) { return roh(privater(privat).get(), false); }

QByteArray versiegele(const QJsonObject &kopf, const QByteArray &inhalt, const QByteArray &oeffentlich)
{
    const Schluessel ziel = oeffentlicher(oeffentlich), einmal = erzeuge();
    const QByteArray e = roh(einmal.get(), false);
    const QByteArray k = ableite(einmal.get(), ziel.get(), e, oeffentlich);
    const QByteArray vorne = kKennung + QJsonDocument(kopf).toJson(QJsonDocument::Compact) + '\n';
    const Chiffre c(EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free);
    QByteArray aus(inhalt.size(), '\0'), marke(kMarke, '\0');
    int n = 0;
    if (k.isEmpty() || !c || inhalt.size() > INT_MAX || EVP_EncryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, u(k), u(kNonce)) != 1
        || EVP_EncryptUpdate(c.get(), nullptr, &n, u(vorne), int(vorne.size())) != 1
        || EVP_EncryptUpdate(c.get(), u(aus), &n, u(inhalt), int(inhalt.size())) != 1 || EVP_EncryptFinal_ex(c.get(), u(marke), &n) != 1
        || EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_GET_TAG, int(kMarke), marke.data()) != 1)
        return {};
    return vorne + e + aus + marke;
}

std::optional<Geoeffnet> entsiegele(const QByteArray &datei, const QByteArray &privat)
{
    const qsizetype a = kopfende(datei);
    const qsizetype laenge = datei.size() - a - kSchluessel - kMarke;
    if (!a || laenge < 0 || laenge > INT_MAX)
        return {};
    const QByteArray e = datei.mid(a, kSchluessel), gesperrt = datei.mid(a + kSchluessel, laenge);
    QByteArray marke = datei.right(kMarke);
    const Schluessel ich = privater(privat), einmal = oeffentlicher(e);
    const QByteArray k = ableite(ich.get(), einmal.get(), e, roh(ich.get(), false));
    const Chiffre c(EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free);
    QByteArray aus(laenge, '\0'), rest(16, '\0');
    int n = 0;
    if (k.isEmpty() || !c || EVP_DecryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, u(k), u(kNonce)) != 1
        || EVP_DecryptUpdate(c.get(), nullptr, &n, u(datei), int(a)) != 1
        || EVP_DecryptUpdate(c.get(), u(aus), &n, u(gesperrt), int(laenge)) != 1
        || EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_SET_TAG, int(kMarke), marke.data()) != 1
        || EVP_DecryptFinal_ex(c.get(), u(rest), &n) != 1)
        return {};
    return Geoeffnet{siegelkopf(datei), aus};
}

QJsonObject siegelkopf(const QByteArray &datei)
{
    const qsizetype a = kopfende(datei);
    return a ? QJsonDocument::fromJson(datei.mid(kKennung.size(), a - kKennung.size() - 1)).object() : QJsonObject();
}

} // namespace tz
