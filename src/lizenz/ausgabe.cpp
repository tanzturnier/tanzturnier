#include "lizenz/ausgabe.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/pkcs12.h>
#include <openssl/x509.h>

#include <algorithm>
#include <cstring>

namespace tz {

namespace {

const QString kGeheim = QStringLiteral("lizenz-geheim.pem");
const QString kVerzeichnis = QStringLiteral("lizenzen.csv");
constexpr int kRunden = 600'000; // PBKDF2 mit SHA-256 (Vorgabe von OpenSSL: nur 2048)

template <typename T, void (*F)(T *)>
struct Loesche {
    void operator()(T *p) const { F(p); }
};
using Bio = std::unique_ptr<BIO, Loesche<BIO, BIO_free_all>>;
using Pkcs8 = std::unique_ptr<PKCS8_PRIV_KEY_INFO, Loesche<PKCS8_PRIV_KEY_INFO, PKCS8_PRIV_KEY_INFO_free>>;
using Verschluesselt = std::unique_ptr<X509_SIG, Loesche<X509_SIG, X509_SIG_free>>;
using Digest = std::unique_ptr<EVP_MD_CTX, Loesche<EVP_MD_CTX, EVP_MD_CTX_free>>;

bool melde(QString *fehler, const QString &text)
{
    if (fehler)
        *fehler = text;
    return false;
}

QByteArray base64url(const QByteArray &b)
{
    return b.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

// Nie im Terminal nachfragen (Vorgabe von OpenSSL ohne Rückruf).
int kennwortRueckruf(char *puffer, int groesse, int, void *u)
{
    const auto *k = static_cast<const QByteArray *>(u);
    if (k->isEmpty() || k->size() > groesse)
        return -1;
    std::memcpy(puffer, k->constData(), static_cast<size_t>(k->size()));
    return static_cast<int>(k->size());
}

QString csv(QString s)
{
    s.replace(QLatin1Char('"'), QLatin1String("\"\""));
    return QLatin1Char('"') + s + QLatin1Char('"');
}

} // namespace

void Aussteller::Frei::operator()(evp_pkey_st *p) const
{
    EVP_PKEY_free(p);
}

bool Aussteller::vorhanden(const QString &ordner)
{
    return QFile::exists(QDir(ordner).filePath(kGeheim));
}

bool Aussteller::erzeuge(const QString &ordner, const QString &kennwort, QString *fehler)
{
    if (kennwort.size() < kKennwortMindestens)
        return melde(fehler, QStringLiteral("Das Kennwort braucht mindestens %1 Zeichen.").arg(kKennwortMindestens));
    const QByteArray k = kennwort.toUtf8();
    if (k.size() > PEM_BUFSIZE)
        return melde(fehler, QStringLiteral("Das Kennwort ist zu lang."));
    if (vorhanden(ordner))
        return melde(fehler, QStringLiteral("Im Ordner liegt schon ein Schlüssel; er wird nicht überschrieben."));
    if (!QDir().mkpath(ordner))
        return melde(fehler, QStringLiteral("Der Ordner %1 lässt sich nicht anlegen.").arg(ordner));

    const std::unique_ptr<EVP_PKEY, Frei> neu(EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"));
    const Pkcs8 klar(neu ? EVP_PKEY2PKCS8(neu.get()) : nullptr);
    // Gehört nach PKCS8_set0_pbe dem Ergebnis.
    X509_ALGOR *verfahren = PKCS5_pbe2_set_iv(EVP_aes_256_cbc(), kRunden, nullptr, 0, nullptr, NID_hmacWithSHA256);
    const Verschluesselt zu(klar && verfahren
                                ? PKCS8_set0_pbe(k.constData(), static_cast<int>(k.size()), klar.get(), verfahren)
                                : nullptr);
    if (!zu)
        X509_ALGOR_free(verfahren);
    const Bio b(BIO_new(BIO_s_mem()));
    if (!zu || !b || PEM_write_bio_PKCS8(b.get(), zu.get()) != 1)
        return melde(fehler, QStringLiteral("OpenSSL konnte keinen Schlüssel erzeugen."));
    char *daten = nullptr;
    const long n = BIO_get_mem_data(b.get(), &daten);

    QFile f(QDir(ordner).filePath(kGeheim));
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        return melde(fehler, QStringLiteral("%1 lässt sich nicht schreiben: %2").arg(f.fileName(), f.errorString()));
    if (f.write(daten, n) != n || !f.flush()) {
        const QString grund = f.errorString();
        f.remove(); // eben selbst angelegt, unvollständig
        return melde(fehler, QStringLiteral("Der Schlüssel ließ sich nicht schreiben: %1").arg(grund));
    }
    return true;
}

bool Aussteller::oeffne(const QString &ordner, const QString &kennwort, QString *fehler)
{
    m_geheim.reset();
    m_ordner = ordner;
    QFile f(QDir(ordner).filePath(kGeheim));
    if (!f.open(QIODevice::ReadOnly))
        return melde(fehler, QStringLiteral("Kein Schlüssel in %1.").arg(ordner));
    const QByteArray pem = f.readAll();
    QByteArray k = kennwort.toUtf8();
    const Bio b(BIO_new_mem_buf(pem.constData(), static_cast<int>(pem.size())));
    m_geheim.reset(b ? PEM_read_bio_PrivateKey(b.get(), nullptr, kennwortRueckruf, &k) : nullptr);
    if (!m_geheim)
        return melde(fehler, QStringLiteral("Das Kennwort stimmt nicht, oder die Schlüsseldatei ist beschädigt."));
    if (EVP_PKEY_get_base_id(m_geheim.get()) != EVP_PKEY_ED25519) {
        m_geheim.reset();
        return melde(fehler, QStringLiteral("Die Datei enthält keinen Ed25519-Schlüssel."));
    }
    return true;
}

QByteArray Aussteller::oeffentlich() const
{
    QByteArray roh(32, '\0');
    size_t n = static_cast<size_t>(roh.size());
    if (!m_geheim || EVP_PKEY_get_raw_public_key(m_geheim.get(), reinterpret_cast<unsigned char *>(roh.data()), &n) != 1)
        return {};
    return roh;
}

QString Aussteller::oeffentlichText() const
{
    return QString::fromLatin1(base64url(oeffentlich()));
}

QString Aussteller::verzeichnis() const
{
    return QDir(m_ordner).filePath(kVerzeichnis);
}

QString Aussteller::naechsteNummer(int jahr) const
{
    int hoechste = 0;
    QFile f(verzeichnis());
    if (f.open(QIODevice::ReadOnly)) {
        // Excel und Numbers lassen die Anführungszeichen beim Speichern weg.
        const QRegularExpression zeile(QStringLiteral("^\"?%1-(\\d+)\"?[;,]").arg(jahr), QRegularExpression::MultilineOption);
        for (auto it = zeile.globalMatch(QString::fromUtf8(f.readAll())); it.hasNext();)
            hoechste = std::max(hoechste, it.next().captured(1).toInt());
    }
    return QStringLiteral("%1-%2").arg(jahr).arg(hoechste + 1, 4, 10, QLatin1Char('0'));
}

QString Aussteller::stelleAus(Lizenz l, QString *fehler)
{
    if (!m_geheim) {
        melde(fehler, QStringLiteral("Der Schlüssel ist nicht geöffnet."));
        return {};
    }
    l.inhaber = l.inhaber.simplified().normalized(QString::NormalizationForm_C);
    if (l.nummer.isEmpty())
        l.nummer = naechsteNummer(QDate::currentDate().year());
    const QByteArray angaben = lizenzAngaben(l);
    if (angaben.isEmpty()) {
        melde(fehler, QStringLiteral("Inhaber, mindestens ein Modul und ein Beginn vor dem Ende sind nötig."));
        return {};
    }
    const QByteArray daten = "TZ1." + base64url(angaben);
    QByteArray unterschrift(64, '\0');
    size_t n = static_cast<size_t>(unterschrift.size());
    const Digest c(EVP_MD_CTX_new());
    if (!c || EVP_DigestSignInit(c.get(), nullptr, nullptr, nullptr, m_geheim.get()) != 1
        || EVP_DigestSign(c.get(), reinterpret_cast<unsigned char *>(unterschrift.data()), &n,
                          reinterpret_cast<const unsigned char *>(daten.constData()), static_cast<size_t>(daten.size()))
               != 1) {
        melde(fehler, QStringLiteral("OpenSSL konnte nicht unterschreiben."));
        return {};
    }
    const QString schluessel = QString::fromLatin1(daten + '.' + base64url(unterschrift));
    // Gegenprobe mit derselben Prüfung wie im Programm.
    if (const auto p = pruefeLizenz(schluessel, {oeffentlich()}, l.ab); p.befund != Lizenzbefund::Gueltig || p.lizenz != l) {
        melde(fehler, QStringLiteral("Die Gegenprobe der Lizenz ist gescheitert."));
        return {};
    }

    // Erst eintragen, dann herausgeben: keine Lizenz ohne Nachweis.
    QFile f(verzeichnis());
    const bool neu = !f.exists();
    bool umbruchFehlt = false; // von anderen Programmen ohne letzten Umbruch gespeichert
    if (!neu && f.open(QIODevice::ReadOnly)) {
        umbruchFehlt = f.size() > 0 && f.seek(f.size() - 1) && f.read(1) != "\n";
        f.close();
    }
    if (!f.open(QIODevice::Append, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        melde(fehler, QStringLiteral("Das Verzeichnis %1 lässt sich nicht schreiben: %2").arg(f.fileName(), f.errorString()));
        return {};
    }
    QByteArray zeile = umbruchFehlt ? "\n" : "";
    if (neu)
        zeile = "\xEF\xBB\xBFNummer;Inhaber;Module;Ab;Bis;Ausgestellt;Lizenzschluessel\n"; // BOM für Excel
    zeile += (QStringList{csv(l.nummer), csv(l.inhaber), csv(l.module.join(QLatin1Char(','))), l.ab.toString(Qt::ISODate),
                          l.bis.isValid() ? l.bis.toString(Qt::ISODate) : QStringLiteral("unbefristet"),
                          QDate::currentDate().toString(Qt::ISODate), schluessel}
                  .join(QLatin1Char(';'))
              + QLatin1Char('\n'))
                 .toUtf8();
    if (f.write(zeile) != zeile.size() || !f.flush()) {
        melde(fehler, QStringLiteral("Das Verzeichnis ließ sich nicht schreiben: %1").arg(f.errorString()));
        return {};
    }
    return schluessel;
}

QDate lizenzendeNachMonaten(const QDate &ab, int monate)
{
    // 31.1. + 1 Monat: addMonths kürzt auf den 28.2.; das ist schon der letzte Tag.
    const QDate d = ab.addMonths(monate);
    return d.day() < ab.day() ? d : d.addDays(-1);
}

QDate lizenzendeNachTagen(const QDate &ab, int tage)
{
    return ab.addDays(tage - 1);
}

} // namespace tz
