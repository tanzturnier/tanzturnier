#include "netz/protokoll.h"

#include <QCryptographicHash>
#include <QJsonDocument>
#include <QMessageAuthenticationCode>
#include <QPasswordDigestor>
#include <QRandomGenerator>

namespace tz::netz {

namespace {
constexpr const char *kKennzeichen = "TZNETZ";
constexpr const char *kAlphabet = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; // ohne I L O 0 1
} // namespace

QString rolleText(Rolle r)
{
    switch (r) {
    case Rolle::Getrennt: return QStringLiteral("getrennt");
    case Rolle::Arbeitsplatz: return QStringLiteral("Arbeitsplatz");
    case Rolle::Hauptrechner: return QStringLiteral("Hauptrechner");
    case Rolle::Konflikt: return QStringLiteral("Konflikt");
    }
    return {};
}

namespace {
QJsonObject ankuendigungJson(const Ankuendigung &a);
}

QByteArray Ankuendigung::kanonisch() const
{
    return QJsonDocument(ankuendigungJson(*this)).toJson(QJsonDocument::Compact);
}

bool Ankuendigung::echt(const QByteArray &schluessel) const
{
    return !mac.isEmpty() && gleichKonstant(mac, hmac(schluessel, kanonisch()));
}

QByteArray Ankuendigung::kodieren() const
{
    QJsonObject o = ankuendigungJson(*this);
    if (!programm.isEmpty())
        o[QStringLiteral("pv")] = programm;
    if (!lauf.isEmpty())
        o[QStringLiteral("l")] = lauf;
    if (!mac.isEmpty())
        o[QStringLiteral("m")] = QString::fromLatin1(mac.toHex());
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

namespace {
QJsonObject ankuendigungJson(const Ankuendigung &a)
{
    const int protokoll = a.protokoll;
    const QString &veranstaltung = a.veranstaltung, &veranstaltungName = a.veranstaltungName,
                  &veranstaltungDatum = a.veranstaltungDatum, &rechner = a.rechner,
                  &rechnerName = a.rechnerName, &fingerabdruck = a.fingerabdruck;
    const bool nimmtAn = a.nimmtAn;
    const quint64 amtszeit = a.amtszeit, stand = a.stand;
    const quint16 port = a.port;
    QJsonObject o;
    o[QStringLiteral("k")] = QString::fromLatin1(kKennzeichen);
    o[QStringLiteral("p")] = protokoll;
    o[QStringLiteral("v")] = veranstaltung;
    o[QStringLiteral("vn")] = veranstaltungName;
    o[QStringLiteral("vd")] = veranstaltungDatum;
    o[QStringLiteral("r")] = rechner;
    o[QStringLiteral("rn")] = rechnerName;
    o[QStringLiteral("an")] = nimmtAn;
    o[QStringLiteral("a")] = QString::number(amtszeit);
    o[QStringLiteral("port")] = port;
    o[QStringLiteral("fp")] = fingerabdruck;
    o[QStringLiteral("s")] = QString::number(stand);
    return o;
}
} // namespace

std::optional<Ankuendigung> Ankuendigung::dekodieren(const QByteArray &daten)
{
    if (daten.isEmpty() || daten.size() > kAnkuendigungMaxBytes)
        return std::nullopt;
    QJsonParseError fehler{};
    const QJsonDocument d = QJsonDocument::fromJson(daten, &fehler);
    if (fehler.error != QJsonParseError::NoError || !d.isObject())
        return std::nullopt;
    const QJsonObject o = d.object();
    if (o.value(QStringLiteral("k")).toString() != QLatin1String(kKennzeichen))
        return std::nullopt;
    Ankuendigung a;
    a.protokoll = o.value(QStringLiteral("p")).toInt(-1);
    a.programm = o.value(QStringLiteral("pv")).toString().left(32);
    a.lauf = o.value(QStringLiteral("l")).toString().left(40);
    if (a.protokoll != kProtokollVersion && (a.protokoll <= 0 || a.programm.isEmpty()))
        return std::nullopt;
    a.veranstaltung = o.value(QStringLiteral("v")).toString();
    a.rechner = o.value(QStringLiteral("r")).toString();
    bool ok1 = false, ok2 = false;
    a.amtszeit = o.value(QStringLiteral("a")).toString().toULongLong(&ok1);
    a.stand = o.value(QStringLiteral("s")).toString().toULongLong(&ok2);
    const int port = o.value(QStringLiteral("port")).toInt(-1);
    if (a.veranstaltung.isEmpty() || a.rechner.isEmpty() || !ok1 || !ok2
        || a.amtszeit == 0 || port < 0 || port > 65535)
        return std::nullopt;
    a.port = static_cast<quint16>(port);
    a.veranstaltungName = o.value(QStringLiteral("vn")).toString();
    a.veranstaltungDatum = o.value(QStringLiteral("vd")).toString();
    a.rechnerName = o.value(QStringLiteral("rn")).toString();
    a.nimmtAn = o.value(QStringLiteral("an")).toBool(true);
    a.fingerabdruck = o.value(QStringLiteral("fp")).toString();
    a.mac = QByteArray::fromHex(o.value(QStringLiteral("m")).toString().toLatin1());
    return a;
}

QString kopplungscodeErzeugen()
{
    const QByteArray alphabet(kAlphabet);
    QString code;
    for (int i = 0; i < 12; ++i) {
        if (i > 0 && i % 3 == 0)
            code += QLatin1Char('-');
        code += QLatin1Char(alphabet.at(static_cast<int>(
            QRandomGenerator::system()->bounded(static_cast<quint32>(alphabet.size())))));
    }
    return code;
}

QString kopplungscodeNormalisieren(const QString &code)
{
    QString s;
    for (const QChar c : code)
        if (c.isLetterOrNumber())
            s += c.toUpper();
    return s;
}

QByteArray kopplungsschluessel(const QString &code, const QString &veranstaltung)
{
    return QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256, kopplungscodeNormalisieren(code).toUtf8(),
        (QStringLiteral("tz-netz|") + veranstaltung).toUtf8(), 20000, 32);
}

QByteArray hmac(const QByteArray &schluessel, const QByteArray &daten)
{
    return QMessageAuthenticationCode::hash(daten, schluessel, QCryptographicHash::Sha256);
}

bool gleichKonstant(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    int d = 0;
    for (qsizetype i = 0; i < a.size(); ++i)
        d |= a[i] ^ b[i];
    return d == 0;
}

QByteArray zufall(int bytes)
{
    QByteArray b(bytes, Qt::Uninitialized);
    for (int i = 0; i < bytes; ++i)
        b[i] = static_cast<char>(QRandomGenerator::system()->bounded(256));
    return b;
}

QString Rahmenschutz::verpacken(QJsonObject nachricht)
{
    nachricht[QStringLiteral("z")] = QString::number(++m_ausZaehler);
    const QByteArray json = QJsonDocument(nachricht).toJson(QJsonDocument::Compact);
    return QString::fromLatin1(hmac(m_schluessel, json).toHex()) + QLatin1Char('.')
        + QString::fromUtf8(json);
}

std::optional<QJsonObject> Rahmenschutz::entpacken(const QString &rahmen)
{
    const qsizetype punkt = rahmen.indexOf(QLatin1Char('.'));
    if (punkt != 64)
        return std::nullopt;
    const QByteArray mac = QByteArray::fromHex(rahmen.left(punkt).toLatin1());
    const QByteArray json = rahmen.mid(punkt + 1).toUtf8();
    if (!gleichKonstant(mac, hmac(m_schluessel, json)))
        return std::nullopt;
    const QJsonDocument d = QJsonDocument::fromJson(json);
    if (!d.isObject())
        return std::nullopt;
    bool ok = false;
    const qint64 z = d.object().value(QStringLiteral("z")).toString().toLongLong(&ok);
    if (!ok || z <= m_einZaehler)
        return std::nullopt; // wiedereingespielt oder vertauscht
    m_einZaehler = z;
    return d.object();
}

} // namespace tz::netz
