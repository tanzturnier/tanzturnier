#include "feed/feedempfaenger.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QXmlStreamReader>
#include <QtEndian>

#include <algorithm>
#include <array>

namespace tz {

namespace {

// Deflate nach RFC 1951. Qt packt nur zlib mit dessen Prüfsumme aus, die in gzip fehlt.
class Auspacker {
public:
    explicit Auspacker(const QByteArray &b) : m_b(b) {}
    bool packeAus(QByteArray &aus)
    {
        for (bool letzter = false; !letzter;) {
            letzter = bits(1);
            const int art = bits(2);
            if (m_fehler || art == 3 || !(art == 0 ? roh(aus) : block(aus, art == 2)))
                return false;
        }
        return !m_fehler;
    }

private:
    struct Baum {
        std::array<int, 16> anzahl{};
        std::vector<int> zeichen;
        explicit Baum(const std::vector<int> &laengen)
        {
            for (int l : laengen)
                ++anzahl[std::size_t(l)];
            anzahl[0] = 0;
            for (int l = 1; l < 16; ++l)
                for (std::size_t i = 0; i < laengen.size(); ++i)
                    if (laengen[i] == l)
                        zeichen.push_back(int(i));
        }
    };
    int bits(int n)
    {
        int w = 0;
        for (int i = 0; i < n; ++i, ++m_stelle) {
            if (m_stelle / 8 >= m_b.size()) {
                m_fehler = true;
                return 0;
            }
            w |= ((quint8(m_b[m_stelle / 8]) >> (m_stelle % 8)) & 1) << i;
        }
        return w;
    }
    int lies(const Baum &b)
    {
        int code = 0, erster = 0, stelle = 0;
        for (std::size_t l = 1; l < 16; ++l) {
            code |= bits(1);
            const int n = b.anzahl[l];
            if (code - n < erster)
                return b.zeichen[std::size_t(stelle + code - erster)];
            stelle += n;
            erster = (erster + n) << 1;
            code <<= 1;
        }
        m_fehler = true;
        return 0;
    }
    bool roh(QByteArray &aus)
    {
        m_stelle = (m_stelle + 7) / 8 * 8;
        const int n = bits(16);
        bits(16);
        if (m_fehler || m_stelle / 8 + n > m_b.size())
            return false;
        aus += m_b.mid(m_stelle / 8, n);
        m_stelle += qsizetype(n) * 8;
        return true;
    }
    // Codelängen eines Blocks mit eigenen Tabellen (RFC 1951, 3.2.7).
    bool eigeneLaengen(std::vector<int> &l, std::vector<int> &d)
    {
        const int nl = bits(5) + 257, nd = bits(5) + 1, nc = bits(4) + 4;
        std::vector<int> c(19, 0), alle;
        for (int i = 0; i < nc; ++i)
            c[std::array<std::size_t, 19>{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15}[std::size_t(i)]] = bits(3);
        const Baum b(c);
        while (!m_fehler && int(alle.size()) < nl + nd) {
            const int z = lies(b);
            if (z < 16)
                alle.push_back(z);
            else if (z == 16 && alle.empty())
                return false;
            else
                alle.insert(alle.end(), std::size_t(z == 16 ? 3 + bits(2) : z == 17 ? 3 + bits(3) : 11 + bits(7)), z == 16 ? int(alle.back()) : 0);
        }
        if (m_fehler || int(alle.size()) != nl + nd)
            return false;
        l.assign(alle.begin(), alle.begin() + nl);
        d.assign(alle.begin() + nl, alle.end());
        return true;
    }
    // Wiederholt schon Geschriebenes; `i`: Stelle in der Längentabelle.
    bool wiederhole(QByteArray &aus, std::size_t i, const Baum &weiten)
    {
        static constexpr std::array<int, 29> laenge{3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static constexpr std::array<int, 29> lbits{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        static constexpr std::array<int, 30> weite{1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
        if (i >= laenge.size())
            return false;
        const int n = laenge[i] + bits(lbits[i]);
        const int w = lies(weiten);
        if (w >= 30)
            return false;
        const int zurueck = weite[std::size_t(w)] + bits(w < 2 ? 0 : w / 2 - 1);
        if (zurueck > aus.size())
            return false;
        for (int k = 0; k < n; ++k)
            aus += char(aus[aus.size() - zurueck]);
        return true;
    }
    bool block(QByteArray &aus, bool eigene)
    {
        std::vector<int> l(288, 8), d(30, 5);
        std::fill(l.begin() + 144, l.begin() + 256, 9);
        std::fill(l.begin() + 256, l.begin() + 280, 7);
        if (eigene && !eigeneLaengen(l, d))
            return false;
        const Baum bl(l), bd(d);
        while (!m_fehler) {
            const int z = lies(bl);
            if (z == 256)
                return !m_fehler;
            if (z < 256)
                aus += char(z);
            else if (!wiederhole(aus, std::size_t(z - 257), bd))
                return false;
        }
        return false;
    }

    const QByteArray &m_b;
    qsizetype m_stelle = 0; // in Bits
    bool m_fehler = false;
};

// gzip ohne Zusatzfelder, wie es das Programm schreibt; leer bei Fehlern.
QByteArray entpacke(const QByteArray &b)
{
    if (b.size() < 18 || !b.startsWith(QByteArray("\x1f\x8b\x08\0", 4)))
        return {};
    QByteArray aus;
    const QByteArray roh = b.mid(10).chopped(8);
    return Auspacker(roh).packeAus(aus) && quint32(aus.size()) == qFromLittleEndian<quint32>(b.constData() + b.size() - 4) ? aus : QByteArray();
}

} // namespace

FeedEmpfaenger::FeedEmpfaenger(const QByteArray &schluessel)
{
    HttpGrenzen g;
    g.rumpfBytes = 10 * 1024 * 1024;
    m_http.setzeGrenzen(g);
    m_http.route(QStringLiteral("/ergebnisse"), HttpMethode::Post, [this, schluessel](const HttpAnfrage &a) {
        ++anfragen;
        Eingang e;
        e.xml = a.value("Content-Type").startsWith("application/xml");
        if ((e.xml ? a.value("X-API-KEY") : a.value("Authorization")) != (e.xml ? schluessel : "Bearer " + schluessel))
            return HttpAntwort(HttpStatus::Unauthorized);
        if (e.xml) {
            e.inhalt = a.value("Content-Encoding") == "gzip" ? entpacke(a.body()) : a.body();
            QXmlStreamReader x(e.inhalt);
            if (!x.readNextStartElement() || x.name() != QLatin1String("OdfBody"))
                return HttpAntwort(HttpStatus::BadRequest);
            const auto w = [&](const char *n) { return x.attributes().value(QLatin1String(n)).toString(); };
            e.art = w("DocumentType");
            e.kennung = w("DocumentCode");
            e.version = w("Version").toInt();
            e.status = w("ResultStatus");
        } else {
            e.inhalt = a.body();
            const QJsonObject o = QJsonDocument::fromJson(e.inhalt).object();
            if (o["format"].toInt() != 1)
                return HttpAntwort(HttpStatus::BadRequest);
            e.art = o["type"].toString();
            e.kennung = o["code"].toString();
            e.version = o["version"].toInt();
            e.status = o["status"].toString();
        }
        if (const int s = antworte ? antworte(e) : 0)
            return HttpAntwort(static_cast<HttpStatus>(s));
        eingaenge.push_back(e);
        if (neuerEingang)
            neuerEingang(e);
        return HttpAntwort(HttpStatus::Ok);
    });
}

} // namespace tz
