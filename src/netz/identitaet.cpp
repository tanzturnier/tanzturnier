#include "netz/identitaet.h"
#include "kern/qsatz.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSslSocket>
#include <QStringList>

#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/x509.h>

#include <memory>

namespace tz::netz {

namespace {
constexpr const char *kSchluesselDatei = "netz-schluessel.pem";
constexpr const char *kZertifikatDatei = "netz-zertifikat.pem";

template <typename T, void (*F)(T *)>
struct Frei {
    void operator()(T *p) const { F(p); }
};
using PKey = std::unique_ptr<EVP_PKEY, Frei<EVP_PKEY, EVP_PKEY_free>>;
using X509p = std::unique_ptr<X509, Frei<X509, X509_free>>;
using Bio = std::unique_ptr<BIO, Frei<BIO, BIO_free_all>>;

QByteArray bioInhalt(BIO *b)
{
    char *daten = nullptr;
    const long n = BIO_get_mem_data(b, &daten);
    return QByteArray(daten, static_cast<qsizetype>(n));
}

void setze(QString *fehler, const QString &text)
{
    if (fehler)
        *fehler = text;
}

bool schreibeGeschuetzt(const QString &pfad, const QByteArray &inhalt, bool geheim)
{
    const QString tmp = pfad + QStringLiteral(".neu");
    QFile::remove(tmp);
    QFile f(tmp);
    const auto rechte = geheim ? (QFileDevice::ReadOwner | QFileDevice::WriteOwner)
                               : (QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                  | QFileDevice::ReadGroup | QFileDevice::ReadOther);
    // Mit Rechten anlegen: der Schlüssel ist nie für andere lesbar.
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly, rechte))
        return false;
    if (f.write(inhalt) != inhalt.size() || !f.flush()) {
        f.close();
        QFile::remove(tmp);
        return false;
    }
    f.close();
    QFile::remove(pfad);
    return QFile::rename(tmp, pfad);
}

// QSslKey braucht den Algorithmus vorab; PKCS#8 („BEGIN PRIVATE KEY“) nennt
// ihn nicht im Kopf, also EC und RSA probieren.
QSslKey leseSchluessel(const QByteArray &pem)
{
    if (pem.contains("BEGIN RSA PRIVATE KEY"))
        return QSslKey(pem, QSsl::Rsa, QSsl::Pem, QSsl::PrivateKey);
    QSslKey k(pem, QSsl::Ec, QSsl::Pem, QSsl::PrivateKey);
    if (k.isNull())
        k = QSslKey(pem, QSsl::Rsa, QSsl::Pem, QSsl::PrivateKey);
    return k;
}
} // namespace

QSsl::KeyAlgorithm schluesseltypFuerBackend()
{
    const QByteArray env = qgetenv("TANZTURNIER_NETZ_SCHLUESSEL").trimmed().toLower();
    if (env == "rsa")
        return QSsl::Rsa;
    if (env == "ec")
        return QSsl::Ec;
    return QSslSocket::activeBackend() == QLatin1String("openssl") ? QSsl::Ec : QSsl::Rsa;
}

QString tlsUmgebung()
{
    QStringList f;
    const std::pair<QSsl::SupportedFeature, const char *> merkmale[] = {
        {QSsl::SupportedFeature::CertificateVerification, "Zertifikatsprüfung"},
        {QSsl::SupportedFeature::ServerSideAlpn, "ALPN-Server"},
        {QSsl::SupportedFeature::Alerts, "Alerts"},
    };
    for (const auto &[m, name] : merkmale)
        if (QSslSocket::isFeatureSupported(m))
            f << QString::fromUtf8(name);
    return QSATZ("TLS-Backend „%1“ (verfügbar: %2), Bibliothek: %3, QSslSocket: %4, Funktionen: %5, "
                          "Schlüsseltyp neu: %6")
        .arg(QSslSocket::activeBackend(), QSslSocket::availableBackends().join(QStringLiteral(", ")),
             QSslSocket::sslLibraryVersionString().isEmpty() ? QStringLiteral("–") : QSslSocket::sslLibraryVersionString(),
             QSslSocket::implementedClasses().contains(QSsl::ImplementedClass::Socket) ? QStringLiteral("ja")
                                                                                        : QStringLiteral("nein"),
             f.isEmpty() ? QStringLiteral("–") : f.join(QStringLiteral(", ")),
             schluesseltypFuerBackend() == QSsl::Rsa ? QStringLiteral("RSA 3072") : QStringLiteral("EC P-256"));
}

QString fingerabdruck(const QSslCertificate &zertifikat)
{
    if (zertifikat.isNull())
        return {};
    return QString::fromLatin1(
        QCryptographicHash::hash(zertifikat.toDer(), QCryptographicHash::Sha256).toHex());
}

QString Identitaet::fingerabdruck() const { return tz::netz::fingerabdruck(zertifikat); }

std::optional<Identitaet> identitaetErzeugen(const QString &rechnerName, QString *fehler)
{
    const QSsl::KeyAlgorithm typ = schluesseltypFuerBackend();
    PKey schluessel(typ == QSsl::Rsa ? EVP_RSA_gen(3072) : EVP_EC_gen("P-256"));
    if (!schluessel) {
        setze(fehler, QSATZ("Schlüsselpaar konnte nicht erzeugt werden (OpenSSL)"));
        return std::nullopt;
    }
    X509p x(X509_new());
    if (!x) {
        setze(fehler, QSATZ("Zertifikat konnte nicht angelegt werden (OpenSSL)"));
        return std::nullopt;
    }
    X509_set_version(x.get(), 2); // X.509 v3
    unsigned char serie[16];
    RAND_bytes(serie, sizeof serie);
    serie[0] &= 0x7f; // positiv
    BIGNUM *bn = BN_bin2bn(serie, sizeof serie, nullptr);
    BN_to_ASN1_INTEGER(bn, X509_get_serialNumber(x.get()));
    BN_free(bn);
    X509_gmtime_adj(X509_getm_notBefore(x.get()), -3600);
    X509_gmtime_adj(X509_getm_notAfter(x.get()), 10L * 365 * 24 * 3600);
    X509_set_pubkey(x.get(), schluessel.get());
    // Eigener Name statt X509_get_subject_name(): das liefert ab OpenSSL 4 einen const-Zeiger.
    // X509_set_subject_name/X509_set_issuer_name kopieren den Namen.
    X509_NAME *name = X509_NAME_new();
    const QByteArray cn = (rechnerName.isEmpty() ? QStringLiteral("Tanzturnier") : rechnerName)
                              .left(60).toUtf8();
    X509_NAME_add_entry_by_txt(name, "O", MBSTRING_UTF8,
                               reinterpret_cast<const unsigned char *>("Tanzturnier Mehrplatz"), -1, -1, 0);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_UTF8,
                               reinterpret_cast<const unsigned char *>(cn.constData()),
                               static_cast<int>(cn.size()), -1, 0);
    X509_set_subject_name(x.get(), name);
    X509_set_issuer_name(x.get(), name);
    X509_NAME_free(name);
    if (X509_sign(x.get(), schluessel.get(), EVP_sha256()) <= 0) {
        setze(fehler, QSATZ("Zertifikat konnte nicht signiert werden (OpenSSL)"));
        return std::nullopt;
    }
    Bio bk(BIO_new(BIO_s_mem())), bz(BIO_new(BIO_s_mem()));
    // RSA als PKCS#1 („BEGIN RSA PRIVATE KEY“): Qts Schannel-Backend dekodiert
    // den Schlüssel-DER als PKCS#1 (Annahme, unter Windows noch ungeprüft).
    // EC bleibt PKCS#8 wie bisher (OpenSSL-Backend).
    const int ok = !bk ? 0
        : typ == QSsl::Rsa
        ? PEM_write_bio_PrivateKey_traditional(bk.get(), schluessel.get(), nullptr, nullptr, 0, nullptr, nullptr)
        : PEM_write_bio_PrivateKey(bk.get(), schluessel.get(), nullptr, nullptr, 0, nullptr, nullptr);
    if (!bk || !bz || ok != 1 || PEM_write_bio_X509(bz.get(), x.get()) != 1) {
        setze(fehler, QSATZ("PEM-Ausgabe fehlgeschlagen (OpenSSL)"));
        return std::nullopt;
    }
    Identitaet id;
    id.schluessel = QSslKey(bioInhalt(bk.get()), typ, QSsl::Pem, QSsl::PrivateKey);
    id.zertifikat = QSslCertificate(bioInhalt(bz.get()), QSsl::Pem);
    if (!id.gueltig()) {
        setze(fehler, QSATZ("Qt kann Schlüssel/Zertifikat nicht lesen (TLS-Backend?)"));
        return std::nullopt;
    }
    return id;
}

static std::optional<Identitaet> liesIdentitaet(const QDir &d)
{
    QFile fs(d.filePath(QString::fromLatin1(kSchluesselDatei))), fz(d.filePath(QString::fromLatin1(kZertifikatDatei)));
    if (!fs.open(QIODevice::ReadOnly) || !fz.open(QIODevice::ReadOnly))
        return std::nullopt;
    Identitaet id;
    id.schluessel = leseSchluessel(fs.readAll());
    id.zertifikat = QSslCertificate(fz.readAll(), QSsl::Pem);
    return id.gueltig() ? std::optional(id) : std::nullopt;
}

static bool identitaetVorhanden(const QDir &d)
{
    return d.exists(QString::fromLatin1(kSchluesselDatei)) && d.exists(QString::fromLatin1(kZertifikatDatei));
}

bool identitaetBeschaedigt(const QString &verzeichnis)
{
    return identitaetVorhanden(QDir(verzeichnis)) && !liesIdentitaet(QDir(verzeichnis));
}

std::optional<Identitaet> identitaetLadenOderErzeugen(const QString &verzeichnis,
                                                      const QString &rechnerName, QString *fehler)
{
    const QDir d(verzeichnis);
    const QString ps = d.filePath(QString::fromLatin1(kSchluesselDatei));
    const QString pz = d.filePath(QString::fromLatin1(kZertifikatDatei));
    if (identitaetVorhanden(d)) {
        if (const auto id = liesIdentitaet(d)) {
            // Zu offene Rechte am Schlüssel nachträglich einschränken.
            const auto r = QFileInfo(ps).permissions();
            if (r & (QFileDevice::ReadGroup | QFileDevice::ReadOther | QFileDevice::WriteGroup
                     | QFileDevice::WriteOther))
                QFile::setPermissions(ps, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
            return id;
        }
        setze(fehler, QSATZ("Gespeicherte Netz-Identität ist unlesbar: %1").arg(verzeichnis));
        return std::nullopt; // nicht still überschreiben: Fingerabdruck würde wechseln
    }
    if (!d.exists() && !QDir().mkpath(verzeichnis)) {
        setze(fehler, QSATZ("Verzeichnis nicht anlegbar: %1").arg(verzeichnis));
        return std::nullopt;
    }
    auto id = identitaetErzeugen(rechnerName, fehler);
    if (!id)
        return std::nullopt;
    if (!schreibeGeschuetzt(ps, id->schluessel.toPem(), true)
        || !schreibeGeschuetzt(pz, id->zertifikat.toPem(), false)) {
        setze(fehler, QSATZ("Netz-Identität nicht speicherbar: %1").arg(verzeichnis));
        return std::nullopt;
    }
    return id;
}

} // namespace tz::netz
