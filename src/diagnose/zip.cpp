#include "diagnose/zip.h"

#include <QDateTime>
#include <QtEndian>

#include <array>

namespace tz {

namespace {

constexpr quint32 kLokal = 0x04034b50, kEintrag = 0x02014b50, kEnde = 0x06054b50;
constexpr quint16 kUtf8 = 1 << 11;
constexpr quint16 kDeflate = 8;
constexpr quint16 kZusatz = 0x5a54; // „TZ“

quint32 crc32(const QByteArray &b)
{
    static const auto tafel = [] {
        std::array<quint32, 256> t{};
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k)
                c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    quint32 c = ~0u;
    for (const char x : b)
        c = tafel[(c ^ quint8(x)) & 0xff] ^ (c >> 8);
    return ~c;
}

template <typename T>
void an(QByteArray &aus, T wert)
{
    const T le = qToLittleEndian(wert);
    aus.append(reinterpret_cast<const char *>(&le), sizeof le);
}

template <typename T>
T lies(const QByteArray &b, qsizetype stelle)
{
    return stelle + qsizetype(sizeof(T)) <= b.size() ? qFromLittleEndian<T>(b.constData() + stelle) : T(0);
}

} // namespace

QByteArray packeZip(const Dateiliste &dateien)
{
    const QDateTime jetzt = QDateTime::currentDateTime();
    const QDate d = jetzt.date();
    const QTime u = jetzt.time();
    const quint16 zeit = quint16(u.hour() << 11 | u.minute() << 5 | u.second() / 2);
    const quint16 datum = quint16((d.year() - 1980) << 9 | d.month() << 5 | d.day());
    QByteArray aus, verzeichnis;
    for (const auto &[name, inhalt] : dateien) {
        // qCompress: 4 Byte Länge, 2 Byte zlib-Kopf, Deflate, 4 Byte Prüfsumme.
        const QByteArray z = qCompress(inhalt.isEmpty() ? QByteArray() : inhalt);
        const QByteArray roh = inhalt.isEmpty() ? QByteArray("\x03\x00", 2) : z.mid(6).chopped(4);
        // Die Prüfsumme von zlib braucht qUncompress wieder; ZIP kennt sie nicht, also als Zusatzfeld.
        QByteArray zusatz;
        an(zusatz, kZusatz);
        an(zusatz, quint16(4));
        zusatz += inhalt.isEmpty() ? QByteArray(4, '\0') : z.right(4);
        const QByteArray n = name.toUtf8();
        QByteArray gemeinsam; // bis zur Länge des Namens in beiden Köpfen gleich
        for (const quint16 w : {quint16(20), kUtf8, kDeflate, zeit, datum})
            an(gemeinsam, w);
        an(gemeinsam, crc32(inhalt));
        an(gemeinsam, quint32(roh.size()));
        an(gemeinsam, quint32(inhalt.size()));
        an(gemeinsam, quint16(n.size()));
        const quint32 stelle = quint32(aus.size());
        an(aus, kLokal);
        aus += gemeinsam;
        an(aus, quint16(zusatz.size()));
        aus += n + zusatz + roh;
        an(verzeichnis, kEintrag);
        an(verzeichnis, quint16(20));
        verzeichnis += gemeinsam;
        an(verzeichnis, quint16(0)); // Zusatzfeld
        an(verzeichnis, quint16(0)); // Kommentar
        an(verzeichnis, quint16(0)); // Datenträger
        an(verzeichnis, quint16(0));
        an(verzeichnis, quint32(0));
        an(verzeichnis, stelle);
        verzeichnis += n;
    }
    const quint32 beginn = quint32(aus.size());
    aus += verzeichnis;
    an(aus, kEnde);
    an(aus, quint32(0));
    an(aus, quint16(dateien.size()));
    an(aus, quint16(dateien.size()));
    an(aus, quint32(verzeichnis.size()));
    an(aus, beginn);
    an(aus, quint16(0));
    return aus;
}

Dateiliste entpackeZip(const QByteArray &zip, qint64 hoechstens)
{
    Dateiliste aus;
    qsizetype i = 0;
    while (lies<quint32>(zip, i) == kLokal) {
        const quint32 summe = lies<quint32>(zip, i + 14);
        const quint32 gepackt = lies<quint32>(zip, i + 18);
        const quint32 gross = lies<quint32>(zip, i + 22);
        const quint16 n = lies<quint16>(zip, i + 26);
        const qsizetype daten = i + 30 + n + lies<quint16>(zip, i + 28);
        hoechstens -= gross;
        if (daten + qsizetype(gepackt) > zip.size() || hoechstens < 0)
            return {};
        QByteArray inhalt;
        if (gross) {
            QByteArray kopf(4, '\0');
            qToBigEndian(gross, kopf.data());
            inhalt = qUncompress(kopf + QByteArray("\x78\x9c", 2) + zip.mid(daten, gepackt) + zip.mid(daten - 4, 4));
            if (crc32(inhalt) != summe)
                return {};
        }
        aus.append({QString::fromUtf8(zip.mid(i + 30, n)), inhalt});
        i = daten + gepackt;
    }
    return aus;
}

} // namespace tz
