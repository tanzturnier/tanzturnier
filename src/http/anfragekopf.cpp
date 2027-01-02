#include "http/anfragekopf.h"

#include <QUrl>

#include <algorithm>

namespace tz {

namespace {

std::optional<HttpMethode> methodeAus(QByteArrayView name)
{
    static constexpr std::pair<const char *, HttpMethode> alle[] = {
        {"GET", HttpMethode::Get},       {"HEAD", HttpMethode::Head},       {"POST", HttpMethode::Post},
        {"PUT", HttpMethode::Put},       {"DELETE", HttpMethode::Delete},   {"OPTIONS", HttpMethode::Options},
        {"PATCH", HttpMethode::Patch},
    };
    for (const auto &[n, m] : alle)
        if (name == QByteArrayView(n))
            return m;
    return std::nullopt;
}

bool istNamenszeichen(char c) // „tchar“, RFC 9110 5.6.2
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
           || QByteArrayView("!#$%&'*+-.^_`|~").contains(c);
}

// Enthält eine Kommaliste (z. B. Connection) dieses Wort?
bool nennt(const QByteArray &liste, QByteArrayView wort)
{
    for (const QByteArray &teil : liste.split(','))
        if (gleicherKopfname(teil.trimmed(), wort))
            return true;
    return false;
}

// Zeilen ohne ihr Zeilenende; nichts bei einzelnem LF, CR oder NUL.
std::optional<QList<QByteArray>> kopfzeilen(const QByteArray &kopf)
{
    QList<QByteArray> zeilen = kopf.split('\n');
    for (qsizetype i = 0; i < zeilen.size(); ++i) {
        if (i + 1 < zeilen.size()) {
            if (!zeilen[i].endsWith('\r'))
                return std::nullopt; // einzelnes LF
            zeilen[i].chop(1);
        }
        if (!istKopfwert(zeilen[i])) // auch einzelnes CR und NUL
            return std::nullopt;
    }
    return zeilen;
}

// Anfragezeile: genau „METHODE /ziel HTTP/1.x“
std::optional<HttpStatus> pruefeAnfragezeile(const QList<QByteArray> &erste)
{
    if (erste.size() != 3 || !istKopfname(erste[0]) || !erste[1].startsWith('/') || !erste[2].startsWith("HTTP/"))
        return HttpStatus::BadRequest;
    if (erste[2] != "HTTP/1.1" && erste[2] != "HTTP/1.0")
        return HttpStatus::VersionNotSupported;
    return std::nullopt;
}

bool liesFelder(const QList<QByteArray> &zeilen, HttpKoepfe &koepfe)
{
    for (const QByteArray &zeile : zeilen) {
        const qsizetype p = zeile.indexOf(':');
        // Fortsetzungszeilen und Leerzeichen vor dem Doppelpunkt fallen hier durch.
        if (p < 0 || !istKopfname(QByteArrayView(zeile).first(p)))
            return false;
        koepfe.append({zeile.first(p), zeile.mid(p + 1).trimmed()});
    }
    return true;
}

// Ein Content-Length, nur aus Ziffern und höchstens `grenze`.
std::optional<HttpStatus> liesLaenge(const QByteArray &wert, qsizetype grenze, qsizetype &laenge)
{
    if (wert.isEmpty() || !std::all_of(wert.begin(), wert.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return HttpStatus::BadRequest;
    bool ok = false;
    const qulonglong n = wert.toULongLong(&ok);
    if (!ok || n > static_cast<qulonglong>(grenze))
        return HttpStatus::PayloadTooLarge;
    laenge = static_cast<qsizetype>(n);
    return std::nullopt;
}

// Länge des Rumpfs: Unklares wird abgelehnt, nie geraten.
std::optional<HttpStatus> liesRumpfangaben(qsizetype grenze, Anfragekopf &k)
{
    bool genannt = false;
    for (const auto &[name, wert] : std::as_const(k.koepfe)) {
        if (gleicherKopfname(name, "Transfer-Encoding"))
            return HttpStatus::NotImplemented;
        if (gleicherKopfname(name, "Expect") && gleicherKopfname(wert, "100-continue"))
            k.verlaengert = true;
        if (!gleicherKopfname(name, "Content-Length"))
            continue;
        qsizetype n = 0;
        if (const auto fehler = liesLaenge(wert, grenze, n))
            return fehler;
        if (genannt && k.rumpfLaenge != n)
            return HttpStatus::BadRequest;
        k.rumpfLaenge = n;
        genannt = true;
    }
    return std::nullopt;
}

// Erst zerlegen, dann entschlüsseln: %2F bleibt innerhalb eines Abschnitts.
void liesZiel(const QByteArray &angabe, Anfragekopf &k)
{
    const QByteArray ziel = angabe.first(angabe.contains('#') ? angabe.indexOf('#') : angabe.size());
    const qsizetype frage = ziel.indexOf('?');
    const QByteArray pfad = frage < 0 ? ziel : ziel.first(frage);
    for (const QByteArray &teil : pfad.mid(1).split('/'))
        k.pfad.append(QString::fromUtf8(QByteArray::fromPercentEncoding(teil)));
    if (frage >= 0)
        k.query = QUrlQuery(QUrl::fromEncoded("http://x/" + ziel.mid(frage)));
}

// Erster Kopf „Connection“, sonst leer.
QByteArray verbindungswunsch(const HttpKoepfe &koepfe)
{
    for (const auto &[n, w] : koepfe)
        if (gleicherKopfname(n, "Connection"))
            return w;
    return {};
}

} // namespace

bool istKopfname(QByteArrayView s)
{
    return !s.isEmpty() && std::all_of(s.begin(), s.end(), istNamenszeichen);
}

bool istKopfwert(QByteArrayView s)
{
    return std::all_of(s.begin(), s.end(), [](char c) {
        const auto u = static_cast<unsigned char>(c);
        return u == '\t' || (u >= 0x20 && u != 0x7f);
    });
}

bool gleicherKopfname(QByteArrayView a, QByteArrayView b)
{
    return a.compare(b, Qt::CaseInsensitive) == 0;
}

std::optional<HttpStatus> zerlegeAnfragekopf(const QByteArray &kopf, qsizetype rumpfGrenze, Anfragekopf &aus)
{
    std::optional<QList<QByteArray>> zeilen = kopfzeilen(kopf);
    if (!zeilen)
        return HttpStatus::BadRequest;
    const QList<QByteArray> erste = zeilen->takeFirst().split(' ');
    if (const auto fehler = pruefeAnfragezeile(erste))
        return fehler;

    Anfragekopf k;
    if (!liesFelder(*zeilen, k.koepfe))
        return HttpStatus::BadRequest;
    if (const auto fehler = liesRumpfangaben(rumpfGrenze, k))
        return fehler;
    const std::optional<HttpMethode> methode = methodeAus(erste[0]);
    if (!methode)
        return HttpStatus::NotImplemented;
    k.methode = *methode;
    liesZiel(erste[1], k);

    const QByteArray verbindung = verbindungswunsch(k.koepfe);
    k.offenHalten = erste[2] == "HTTP/1.1" ? !nennt(verbindung, "close") : nennt(verbindung, "keep-alive");
    aus = std::move(k);
    return std::nullopt;
}

} // namespace tz
