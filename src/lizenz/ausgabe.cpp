#include "lizenz/ausgabe.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QtEndian>

#include <openssl/evp.h>
#include <openssl/rand.h>

#include <algorithm>
#include <memory>

namespace tz {

namespace {

const QString kDatei = QStringLiteral("lizenz-geheimnis.tzg");
const QString kVerzeichnis = QStringLiteral("lizenzen.csv");
constexpr char kKennung[] = "TZG1";
constexpr int kSalz = 16, kIv = 12, kTag = 16;
constexpr quint32 kRunden = 600'000; // PBKDF2-HMAC-SHA-256

struct Frei {
    void operator()(EVP_CIPHER_CTX *c) const { EVP_CIPHER_CTX_free(c); }
};

bool melde(QString *fehler, const QString &text)
{
    if (fehler)
        *fehler = text;
    return false;
}

QByteArray schluesselAus(const QString &kennwort, const QByteArray &salz, quint32 runden)
{
    const QByteArray k = kennwort.toUtf8();
    QByteArray aus(32, '\0');
    if (PKCS5_PBKDF2_HMAC(k.constData(), static_cast<int>(k.size()), reinterpret_cast<const unsigned char *>(salz.constData()),
                          static_cast<int>(salz.size()), static_cast<int>(runden), EVP_sha256(), static_cast<int>(aus.size()),
                          reinterpret_cast<unsigned char *>(aus.data()))
        != 1)
        return {};
    return aus;
}

// Ver- oder entschlüsselt `ein` mit AES-256-GCM; `tag` wird geschrieben bzw. geprüft.
bool gcm(bool verschluesseln, const QByteArray &schluessel, const QByteArray &iv, const QByteArray &kopf,
         const QByteArray &ein, QByteArray &aus, QByteArray &tag)
{
    const std::unique_ptr<EVP_CIPHER_CTX, Frei> c(EVP_CIPHER_CTX_new());
    const auto *k = reinterpret_cast<const unsigned char *>(schluessel.constData());
    const auto *v = reinterpret_cast<const unsigned char *>(iv.constData());
    int n = 0;
    aus.resize(ein.size());
    if (!c || schluessel.size() != 32)
        return false;
    if ((verschluesseln ? EVP_EncryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, k, v)
                        : EVP_DecryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, k, v))
        != 1)
        return false;
    const auto *kp = reinterpret_cast<const unsigned char *>(kopf.constData());
    const auto *ep = reinterpret_cast<const unsigned char *>(ein.constData());
    auto *ap = reinterpret_cast<unsigned char *>(aus.data());
    if (verschluesseln) {
        tag.resize(kTag);
        return EVP_EncryptUpdate(c.get(), nullptr, &n, kp, static_cast<int>(kopf.size())) == 1
               && EVP_EncryptUpdate(c.get(), ap, &n, ep, static_cast<int>(ein.size())) == 1
               && EVP_EncryptFinal_ex(c.get(), ap + n, &n) == 1
               && EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_GET_TAG, kTag, tag.data()) == 1;
    }
    return EVP_DecryptUpdate(c.get(), nullptr, &n, kp, static_cast<int>(kopf.size())) == 1
           && EVP_DecryptUpdate(c.get(), ap, &n, ep, static_cast<int>(ein.size())) == 1
           && EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_SET_TAG, kTag, tag.data()) == 1
           && EVP_DecryptFinal_ex(c.get(), ap + n, &n) == 1;
}

QByteArray zufall(int n)
{
    QByteArray b(n, '\0');
    return RAND_bytes(reinterpret_cast<unsigned char *>(b.data()), n) == 1 ? b : QByteArray();
}

QString csv(QString s)
{
    s.replace(QLatin1Char('"'), QLatin1String("\"\""));
    return QLatin1Char('"') + s + QLatin1Char('"');
}

} // namespace

bool Aussteller::vorhanden(const QString &ordner)
{
    return QFile::exists(QDir(ordner).filePath(kDatei));
}

bool Aussteller::erzeuge(const QString &ordner, const QString &kennwort, QString *fehler)
{
    if (kennwort.size() < kKennwortMindestens)
        return melde(fehler, QStringLiteral("Das Kennwort braucht mindestens %1 Zeichen.").arg(kKennwortMindestens));
    if (vorhanden(ordner))
        return melde(fehler, QStringLiteral("Im Ordner liegt schon ein Geheimnis; es wird nicht überschrieben."));
    if (!QDir().mkpath(ordner))
        return melde(fehler, QStringLiteral("Der Ordner %1 lässt sich nicht anlegen.").arg(ordner));

    const QByteArray geheimnis = zufall(kLizenzGeheimnisBytes), salz = zufall(kSalz), iv = zufall(kIv);
    QByteArray runden(4, '\0');
    qToBigEndian(kRunden, runden.data());
    const QByteArray kopf = QByteArray(kKennung) + salz + runden;
    QByteArray zu, tag;
    if (geheimnis.isEmpty() || salz.isEmpty() || iv.isEmpty()
        || !gcm(true, schluesselAus(kennwort, salz, kRunden), iv, kopf, geheimnis, zu, tag))
        return melde(fehler, QStringLiteral("OpenSSL konnte kein Geheimnis erzeugen."));

    const QByteArray inhalt = kopf + iv + zu + tag;
    QFile f(QDir(ordner).filePath(kDatei));
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        return melde(fehler, QStringLiteral("%1 lässt sich nicht schreiben: %2").arg(f.fileName(), f.errorString()));
    if (f.write(inhalt) != inhalt.size() || !f.flush()) {
        const QString grund = f.errorString();
        f.remove(); // eben selbst angelegt, unvollständig
        return melde(fehler, QStringLiteral("Das Geheimnis ließ sich nicht schreiben: %1").arg(grund));
    }
    return true;
}

bool Aussteller::oeffne(const QString &ordner, const QString &kennwort, QString *fehler)
{
    m_geheimnis.clear();
    m_ordner = ordner;
    QFile f(QDir(ordner).filePath(kDatei));
    if (!f.open(QIODevice::ReadOnly))
        return melde(fehler, QStringLiteral("Kein Geheimnis in %1.").arg(ordner));
    const QByteArray d = f.read(1024);
    const int laenge = 4 + kSalz + 4 + kIv + kLizenzGeheimnisBytes + kTag;
    if (d.size() != laenge || !d.startsWith(kKennung))
        return melde(fehler, QStringLiteral("Die Datei %1 ist beschädigt.").arg(f.fileName()));
    const QByteArray salz = d.mid(4, kSalz);
    const quint32 runden = qFromBigEndian<quint32>(d.constData() + 4 + kSalz);
    const QByteArray kopf = d.first(4 + kSalz + 4);
    const QByteArray iv = d.mid(kopf.size(), kIv);
    const QByteArray zu = d.mid(kopf.size() + kIv, kLizenzGeheimnisBytes);
    QByteArray tag = d.right(kTag), klar;
    if (runden < 10'000 || runden > 100'000'000
        || !gcm(false, schluesselAus(kennwort, salz, runden), iv, kopf, zu, klar, tag))
        return melde(fehler, QStringLiteral("Das Kennwort stimmt nicht, oder die Datei ist beschädigt."));
    m_geheimnis = klar;
    return true;
}

QString Aussteller::geheimnisText() const
{
    return QString::fromLatin1(m_geheimnis.toHex());
}

QString lizenzPruefzeichen(const QString &hex)
{
    return QString::fromLatin1(QCryptographicHash::hash(hex.toLower().toLatin1(), QCryptographicHash::Sha256).toHex().left(8));
}

QString Aussteller::pruefzeichen() const
{
    return offen() ? lizenzPruefzeichen(geheimnisText()) : QString();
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

QString Aussteller::stelleAus(Lizenz l, QString *nummer, QString *fehler)
{
    if (!offen()) {
        melde(fehler, QStringLiteral("Das Geheimnis ist nicht geöffnet."));
        return {};
    }
    l.inhaber = l.inhaber.simplified().normalized(QString::NormalizationForm_C);
    // In Bitfolge, wie die Prüfung sie zurückgibt.
    std::sort(l.module.begin(), l.module.end(), [](const QString &a, const QString &b) {
        const auto bit = [](const QString &k) {
            for (const Lizenzmodulinfo &m : lizenzmodule())
                if (m.kennung == k)
                    return m.bit;
            return k.mid(6).toInt();
        };
        return bit(a) < bit(b);
    });
    l.module.removeDuplicates();
    const QString schluessel = lizenzschluessel(l, m_geheimnis);
    if (schluessel.isEmpty()) {
        melde(fehler, QStringLiteral("Inhaber, mindestens ein Modul und ein Beginn ab 2026 vor dem Ende sind nötig."));
        return {};
    }
    // Gegenprobe mit derselben Prüfung wie im Programm.
    if (const auto p = pruefeLizenz(l.inhaber, schluessel, {m_geheimnis}, l.ab); p.befund != Lizenzbefund::Gueltig || p.lizenz != l) {
        melde(fehler, QStringLiteral("Die Gegenprobe der Lizenz ist gescheitert."));
        return {};
    }
    const QString nr = naechsteNummer(QDate::currentDate().year());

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
        zeile += "\xEF\xBB\xBFNummer;Inhaber;Module;Ab;Bis;Ausgestellt;Lizenzschluessel\n"; // BOM für Excel
    zeile += (QStringList{csv(nr), csv(l.inhaber), csv(l.module.join(QLatin1Char(','))), l.ab.toString(Qt::ISODate),
                          l.bis.isValid() ? l.bis.toString(Qt::ISODate) : QStringLiteral("unbefristet"),
                          QDate::currentDate().toString(Qt::ISODate), schluessel}
                  .join(QLatin1Char(';'))
              + QLatin1Char('\n'))
                 .toUtf8();
    if (f.write(zeile) != zeile.size() || !f.flush()) {
        melde(fehler, QStringLiteral("Das Verzeichnis ließ sich nicht schreiben: %1").arg(f.errorString()));
        return {};
    }
    if (nummer)
        *nummer = nr;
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
