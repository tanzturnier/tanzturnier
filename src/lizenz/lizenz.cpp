#include "lizenz/lizenz.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <openssl/evp.h>

#include <algorithm>
#include <memory>
#include <optional>

namespace tz {

namespace {

constexpr qsizetype kLaengster = 100'000; // eingefügter Text; ein Schlüssel hat etwa 250 Zeichen

struct Frei {
    void operator()(EVP_PKEY *p) const { EVP_PKEY_free(p); }
    void operator()(EVP_MD_CTX *p) const { EVP_MD_CTX_free(p); }
};

bool unterschriftStimmt(const QByteArray &daten, const QByteArray &unterschrift, const QByteArray &oeffentlich)
{
    const auto *k = reinterpret_cast<const unsigned char *>(oeffentlich.constData());
    const std::unique_ptr<EVP_PKEY, Frei> schluessel(
        EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, k, static_cast<size_t>(oeffentlich.size())));
    const std::unique_ptr<EVP_MD_CTX, Frei> c(EVP_MD_CTX_new());
    return schluessel && c && EVP_DigestVerifyInit(c.get(), nullptr, nullptr, nullptr, schluessel.get()) == 1
           && EVP_DigestVerify(c.get(), reinterpret_cast<const unsigned char *>(unterschrift.constData()),
                               static_cast<size_t>(unterschrift.size()),
                               reinterpret_cast<const unsigned char *>(daten.constData()),
                               static_cast<size_t>(daten.size()))
                  == 1;
}

std::optional<Lizenz> liesAngaben(const QByteArray &json)
{
    const QJsonDocument d = QJsonDocument::fromJson(json);
    if (!d.isObject())
        return std::nullopt;
    const QJsonObject o = d.object();
    Lizenz l;
    l.nummer = o["nr"].toString();
    l.inhaber = o["inhaber"].toString();
    l.ab = QDate::fromString(o["ab"].toString(), Qt::ISODate);
    if (o.contains("bis")) {
        l.bis = QDate::fromString(o["bis"].toString(), Qt::ISODate);
        if (!l.bis.isValid())
            return std::nullopt; // sonst würde aus einem kaputten Ende „unbefristet“
    }
    for (const auto &m : o["module"].toArray())
        l.module << m.toString();
    if (l.inhaber.trimmed().isEmpty() || !l.ab.isValid())
        return std::nullopt;
    return l;
}

} // namespace

const QList<Lizenzmodulinfo> &lizenzmodule()
{
    static const QList<Lizenzmodulinfo> alle = {
        {Lizenzmodul::Dtv, QStringLiteral("dtv"), QStringLiteral("DTV")},
        {Lizenzmodul::Wdsf, QStringLiteral("wdsf"), QStringLiteral("WDSF")},
    };
    return alle;
}

bool Lizenz::enthaelt(Lizenzmodul m) const
{
    const auto &alle = lizenzmodule();
    return std::any_of(alle.begin(), alle.end(),
                       [&](const Lizenzmodulinfo &i) { return i.modul == m && module.contains(i.kennung); });
}

QByteArray lizenzAngaben(const Lizenz &l)
{
    if (l.inhaber.trimmed().isEmpty() || !l.ab.isValid() || l.module.isEmpty() || (l.bis.isValid() && l.bis < l.ab))
        return {};
    QJsonObject o{{"nr", l.nummer}, {"inhaber", l.inhaber}, {"module", QJsonArray::fromStringList(l.module)},
                  {"ab", l.ab.toString(Qt::ISODate)}};
    if (l.bis.isValid())
        o["bis"] = l.bis.toString(Qt::ISODate);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

Lizenzpruefung pruefeLizenz(const QString &text, const QList<QByteArray> &oeffentlich, const QDate &tag)
{
    if (text.trimmed().isEmpty())
        return {Lizenzbefund::Fehlt, {}};
    if (oeffentlich.isEmpty())
        return {Lizenzbefund::KeinAussteller, {}};
    if (text.size() > kLaengster)
        return {Lizenzbefund::Unlesbar, {}};
    // Mailprogramme brechen lange Zeilen um: Zwischenraum zählt nicht.
    static const QRegularExpression leer(QStringLiteral("[\\s\\x{200B}\\x{FEFF}]+"));
    static const QRegularExpression muster(QStringLiteral("TZ([0-9]+)\\.([A-Za-z0-9_-]+)\\.([A-Za-z0-9_-]{86})"));
    static const QRegularExpression fassung(QStringLiteral("TZ([0-9]+)\\.[A-Za-z0-9_-]{8}"));
    QString glatt = text;
    glatt.remove(leer);
    const auto neuer = [&] {
        const auto f = fassung.match(glatt);
        return f.hasMatch() && f.captured(1) != QLatin1String("1");
    };
    const auto m = muster.match(glatt);
    if (!m.hasMatch())
        return {neuer() ? Lizenzbefund::NeueresFormat : Lizenzbefund::Unlesbar, {}};
    if (m.captured(1) != QLatin1String("1"))
        return {Lizenzbefund::NeueresFormat, {}};

    const QByteArray unterschrieben = QByteArray("TZ1.") + m.captured(2).toLatin1();
    const QByteArray unterschrift = QByteArray::fromBase64(m.captured(3).toLatin1(), QByteArray::Base64UrlEncoding);
    const bool echt = std::any_of(oeffentlich.begin(), oeffentlich.end(), [&](const QByteArray &k) {
        return unterschriftStimmt(unterschrieben, unterschrift, k);
    });
    if (!echt)
        return {Lizenzbefund::Unterschrift, {}};
    // Erst jetzt lesen: Ungeprüfte Angaben erreichen das Programm nie.
    const auto l = liesAngaben(QByteArray::fromBase64(m.captured(2).toLatin1(), QByteArray::Base64UrlEncoding));
    if (!l)
        return {Lizenzbefund::Unlesbar, {}};
    const Lizenzbefund b = tag < l->ab                          ? Lizenzbefund::NochNicht
                           : l->bis.isValid() && tag > l->bis ? Lizenzbefund::Abgelaufen
                                                              : Lizenzbefund::Gueltig;
    return {b, *l};
}

} // namespace tz
