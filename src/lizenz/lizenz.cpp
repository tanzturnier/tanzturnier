#include "lizenz/lizenz.h"

#include <QMessageAuthenticationCode>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>

namespace tz {

namespace {

constexpr char kZeichen[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; // Crockford
constexpr int kSymbole = 25;
constexpr int kNutzBits = 2 + 10 + 15 + 15; // 42
constexpr int kMacBits = 78;
constexpr int kPruefBits = kNutzBits + kMacBits; // 120, davon das Prüfzeichen
constexpr int kTageHoechstens = (1 << 15) - 1;

class Bits {
public:
    void schreibe(quint64 wert, int n)
    {
        for (int i = n - 1; i >= 0; --i)
            setze(m_pos++, (wert >> i) & 1);
    }
    quint64 lies(int n)
    {
        quint64 v = 0;
        for (int i = 0; i < n; ++i)
            v = (v << 1) | static_cast<quint64>(bit(m_pos++));
        return v;
    }
    void schreibeVon(const QByteArray &quelle, int n)
    {
        for (int i = 0; i < n; ++i)
            setze(m_pos++, (static_cast<quint8>(quelle[i / 8]) >> (7 - i % 8)) & 1);
    }
    bool bit(int i) const { return (m_b[static_cast<size_t>(i / 8)] >> (7 - i % 8)) & 1; }
    void setze(int i, bool an)
    {
        if (an)
            m_b[static_cast<size_t>(i / 8)] |= static_cast<quint8>(0x80 >> (i % 8));
    }
    void springe(int pos) { m_pos = pos; }
    QByteArray erste(int bytes) const { return QByteArray(reinterpret_cast<const char *>(m_b.data()), bytes); }

private:
    std::array<quint8, 16> m_b{};
    int m_pos = 0;
};

// CRC-5 (x⁵ + x² + 1): erkennt jedes falsch getippte Zeichen (≤ 5 Bit am Stück).
quint64 crc5(const Bits &b)
{
    unsigned r = 0x1F;
    for (int i = 0; i < kPruefBits; ++i) {
        const bool oben = (((r >> 4) & 1) != 0) != b.bit(i);
        r = (r << 1) & 0x1F;
        if (oben)
            r ^= 0x05;
    }
    return r;
}

// Die 40 Bit Angaben sind mit dem Geheimnis überdeckt, abhängig vom Prüfwert:
// Ohne Geheimnis sieht man einem Schlüssel weder Module noch Daten an, und
// ähnliche Lizenzen haben keine ähnlichen Schlüssel.
quint64 ueberdeckung(const QByteArray &geheimnis, const QByteArray &mac)
{
    QByteArray wert = mac.first(10);
    wert[9] = static_cast<char>(wert[9] & 0xFC); // nur die 78 Bit im Schlüssel
    const QByteArray h = QMessageAuthenticationCode::hash("TZ-MASKE-1\n" + wert, geheimnis, QCryptographicHash::Sha256);
    quint64 m = 0;
    for (int i = 0; i < 5; ++i)
        m = (m << 8) | static_cast<quint8>(h[i]);
    return m; // 40 Bit
}

QByteArray mac(const QByteArray &geheimnis, const Bits &nutz, const QString &inhaber)
{
    QMessageAuthenticationCode m(QCryptographicHash::Sha256, geheimnis);
    m.addData("TZ-LIZENZ-1\n");
    m.addData(nutz.erste(6)); // die 42 Bit, Rest Nullen
    m.addData("\n");
    m.addData(vergleichsname(inhaber).toUtf8());
    return m.result();
}

std::optional<Bits> dekodiere(const QString &text)
{
    QString s = text.trimmed().toUpper();
    s.remove(QRegularExpression(QStringLiteral("[\\s\\x{200B}\\x{FEFF}\\-–—]")));
    if (s.size() != kSymbole)
        return std::nullopt;
    Bits b;
    for (QChar c : std::as_const(s)) {
        if (c == QLatin1Char('O'))
            c = QLatin1Char('0');
        else if (c == QLatin1Char('I') || c == QLatin1Char('L'))
            c = QLatin1Char('1');
        const char *p = c.unicode() < 128 ? std::strchr(kZeichen, c.toLatin1()) : nullptr;
        if (!p || !*p)
            return std::nullopt;
        b.schreibe(static_cast<quint64>(p - kZeichen), 5);
    }
    return b;
}

QStringList moduleAus(quint64 maske)
{
    QStringList l;
    for (int bit = 0; bit < 10; ++bit) {
        if (!((maske >> bit) & 1))
            continue;
        const auto &alle = lizenzmodule();
        const auto i = std::find_if(alle.begin(), alle.end(), [&](const Lizenzmodulinfo &m) { return m.bit == bit; });
        l << (i != alle.end() ? i->kennung : QStringLiteral("modul-%1").arg(bit));
    }
    return l;
}

std::optional<int> bitVon(const QString &kennung)
{
    for (const Lizenzmodulinfo &m : lizenzmodule())
        if (m.kennung == kennung)
            return m.bit;
    static const QRegularExpression frei(QStringLiteral("^modul-([0-9])$"));
    if (const auto t = frei.match(kennung); t.hasMatch())
        return t.captured(1).toInt();
    return std::nullopt;
}

} // namespace

const QList<Lizenzmodulinfo> &lizenzmodule()
{
    static const QList<Lizenzmodulinfo> alle = {
        {Lizenzmodul::Dtv, 0, QStringLiteral("dtv"), QStringLiteral("DTV")},
        {Lizenzmodul::Wdsf, 1, QStringLiteral("wdsf"), QStringLiteral("WDSF")},
    };
    return alle;
}

const QDate &lizenzBeginnFruehestens()
{
    static const QDate d(2026, 1, 1);
    return d;
}

bool Lizenz::enthaelt(Lizenzmodul m) const
{
    const auto &alle = lizenzmodule();
    return std::any_of(alle.begin(), alle.end(),
                       [&](const Lizenzmodulinfo &i) { return i.modul == m && module.contains(i.kennung); });
}

QString vergleichsname(const QString &name)
{
    QString s = name.normalized(QString::NormalizationForm_KC).toCaseFolded();
    s.replace(QChar(0x00DF), QLatin1String("ss"));
    s.removeIf([](QChar c) { return !c.isLetterOrNumber(); });
    return s;
}

QString lizenzschluessel(const Lizenz &l, const QByteArray &geheimnis, int fassung)
{
    if (geheimnis.size() != kLizenzGeheimnisBytes || vergleichsname(l.inhaber).isEmpty() || l.module.isEmpty()
        || !l.ab.isValid() || fassung < 0 || fassung > 3)
        return {};
    const qint64 beginn = lizenzBeginnFruehestens().daysTo(l.ab);
    const qint64 dauer = l.bis.isValid() ? l.ab.daysTo(l.bis) + 1 : 0;
    if (beginn < 0 || beginn > kTageHoechstens || (l.bis.isValid() && (dauer < 1 || dauer > kTageHoechstens)))
        return {};
    quint64 maske = 0;
    for (const QString &k : l.module) {
        const auto bit = bitVon(k);
        if (!bit)
            return {};
        maske |= quint64(1) << *bit;
    }
    const quint64 angaben = (maske << 30) | (static_cast<quint64>(beginn) << 15) | static_cast<quint64>(dauer);
    Bits klar;
    klar.schreibe(static_cast<quint64>(fassung), 2);
    klar.schreibe(angaben, 40);
    const QByteArray m = mac(geheimnis, klar, l.inhaber);
    Bits b;
    b.schreibe(static_cast<quint64>(fassung), 2);
    b.schreibe(angaben ^ ueberdeckung(geheimnis, m), 40);
    b.schreibeVon(m, kMacBits);
    b.schreibe(crc5(b), 5);
    b.springe(0);
    QString aus;
    for (int i = 0; i < kSymbole; ++i) {
        if (i && i % 5 == 0)
            aus += QLatin1Char('-');
        aus += QLatin1Char(kZeichen[b.lies(5)]);
    }
    return aus;
}

namespace {

// Die Angaben im Klartext, wenn eines der Geheimnisse zum Prüfwert passt.
std::optional<quint64> entschluessele(const Bits &b, quint64 fassung, quint64 verdeckt, const QString &inhaber,
                                      const QList<QByteArray> &geheimnisse)
{
    QByteArray wert(10, '\0'); // die 78 Bit Prüfwert, aufgefüllt
    for (int i = 0; i < kMacBits; ++i)
        if (b.bit(kNutzBits + i))
            wert[i / 8] = static_cast<char>(wert[i / 8] | (0x80 >> (i % 8)));

    std::optional<quint64> angaben;
    for (const QByteArray &g : geheimnisse) {
        if (g.size() != kLizenzGeheimnisBytes)
            continue;
        const quint64 kandidat = verdeckt ^ ueberdeckung(g, wert);
        Bits klar;
        klar.schreibe(fassung, 2);
        klar.schreibe(kandidat, 40);
        const QByteArray soll = mac(g, klar, inhaber);
        unsigned unterschied = 0; // ohne frühen Ausstieg
        for (int i = 0; i < kMacBits; ++i)
            unterschied |= unsigned(b.bit(kNutzBits + i) != ((static_cast<quint8>(soll[i / 8]) >> (7 - i % 8)) & 1));
        if (unterschied == 0)
            angaben = kandidat;
    }
    return angaben;
}

} // namespace

Lizenzpruefung pruefeLizenz(const QString &inhaber, const QString &schluessel, const QList<QByteArray> &geheimnisse,
                            const QDate &tag)
{
    if (schluessel.trimmed().isEmpty())
        return {Lizenzbefund::Fehlt, {}};
    if (geheimnisse.isEmpty())
        return {Lizenzbefund::KeinGeheimnis, {}};
    auto b = dekodiere(schluessel.left(200));
    if (!b)
        return {Lizenzbefund::Unlesbar, {}};
    b->springe(kPruefBits);
    if (b->lies(5) != crc5(*b))
        return {Lizenzbefund::Tippfehler, {}};
    if (vergleichsname(inhaber).isEmpty())
        return {Lizenzbefund::NameFehlt, {}};
    b->springe(0);
    const quint64 fassung = b->lies(2);
    const quint64 verdeckt = b->lies(40);
    if (fassung != 1)
        return {Lizenzbefund::NeueresFormat, {}};
    const std::optional<quint64> angaben = entschluessele(*b, fassung, verdeckt, inhaber, geheimnisse);
    const quint64 maske = angaben ? (*angaben >> 30) & 0x3FF : 0;
    const quint64 beginn = angaben ? (*angaben >> 15) & 0x7FFF : 0;
    const quint64 dauer = angaben ? *angaben & 0x7FFF : 0;
    if (!angaben || maske == 0)
        return {Lizenzbefund::PasstNicht, {}};

    Lizenz l;
    l.inhaber = inhaber.simplified();
    l.module = moduleAus(maske);
    l.ab = lizenzBeginnFruehestens().addDays(static_cast<qint64>(beginn));
    if (dauer > 0)
        l.bis = l.ab.addDays(static_cast<qint64>(dauer) - 1);
    const Lizenzbefund e = tag < l.ab                          ? Lizenzbefund::NochNicht
                           : l.bis.isValid() && tag > l.bis ? Lizenzbefund::Abgelaufen
                                                            : Lizenzbefund::Gueltig;
    return {e, l};
}

} // namespace tz
