#include "feedsender.h" // ohne „feed/“, sonst findet lupdate den Namensraum nicht

#include "feed/feedstand.h"
#include "feed/odf.h"

#include <QEventLoop>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QtEndian>

#include <algorithm>

namespace tz {

namespace {

constexpr int kFrist = 10 * 1000;         // ms je Dokument
constexpr int kLebenszeichen = 30 * 1000; // solange nichts anderes hinausgeht

int status(const QNetworkReply *a) { return a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(); }
bool gelungen(const QNetworkReply *a) { return a->error() == QNetworkReply::NoError && status(a) >= 200 && status(a) < 300; }

// Liegt es am Dokument und nicht an Verbindung, Adresse oder Schlüssel?
bool dokumentAbgewiesen(int s) { return s == 400 || s == 409 || s == 413 || s == 422; }

// Der Text des Empfängers bleibt außen vor: Er ist fremd, und sein Format ist nicht festgelegt.
QString fehlertext(const QNetworkReply *a)
{
    const int s = status(a);
    if (s == 0)
        return a->error() == QNetworkReply::OperationCanceledError || a->error() == QNetworkReply::TimeoutError
                   ? FeedSender::tr("Der Empfänger antwortet nicht.")
               : a->error() == QNetworkReply::SslHandshakeFailedError
                   ? FeedSender::tr("Das Zertifikat des Empfängers ist nicht gültig. Es wurde nichts gesendet.")
                   : FeedSender::tr("Der Empfänger ist nicht erreichbar.");
    if (s == 401 || s == 403)
        return FeedSender::tr("Der Empfänger nimmt den Schlüssel nicht an.");
    if (s == 404 || s == 405)
        return FeedSender::tr("Unter dieser Adresse nimmt der Empfänger keine Ergebnisdaten an.");
    if (s >= 300 && s < 400)
        return FeedSender::tr("Die Adresse leitet weiter. Bitte die endgültige Adresse eintragen.");
    return FeedSender::tr("Der Empfänger meldet Fehler %1.").arg(s);
}

QByteArray gzip(const QByteArray &b)
{
    quint32 c = ~0u;
    for (const char x : b) {
        c ^= quint8(x);
        for (int k = 0; k < 8; ++k)
            c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
    }
    char ende[8];
    qToLittleEndian(quint32(~c), ende);
    qToLittleEndian(quint32(b.size()), ende + 4);
    // qCompress: 4 Byte Länge, 2 Byte zlib-Kopf, Deflate, 4 Byte Prüfsumme.
    return QByteArray("\x1f\x8b\x08\0\0\0\0\0\0\xff", 10) + qCompress(b).mid(6).chopped(4) + QByteArray(ende, 8);
}

} // namespace

QByteArray feedLebenszeichen(const FeedZiel &z, const FeedSendung &s)
{
    const QDateTime jetzt = QDateTime::currentDateTime();
    if (z.xml)
        return odfLebenszeichen({s.veranstaltung, 1, jetzt, s.test, false});
    return QJsonDocument(QJsonObject{{"format", kFeedFormat}, {"event", s.veranstaltung}, {"stream", s.stream}, {"type", "alive"},
                                     {"access", s.zugang}, {"test", s.test},
                                     {"created", jetzt.toOffsetFromUtc(jetzt.offsetFromUtc()).toString(Qt::ISODate)}}).toJson();
}

QUrl feedAdresse(const QString &eingabe, QString *grund)
{
    const auto ohne = [&](const QString &g) {
        if (grund)
            *grund = g;
        return QUrl();
    };
    QString s = eingabe.trimmed();
    if (s.isEmpty())
        return ohne(FeedSender::tr("Bitte die Adresse des Empfängers eintragen."));
    if (!s.contains(QStringLiteral("://")))
        s.prepend(QStringLiteral("https://"));
    const QUrl u(s, QUrl::StrictMode);
    if (!u.isValid() || u.host().isEmpty() || !u.userInfo().isEmpty() || u.hasQuery() || u.hasFragment())
        return ohne(FeedSender::tr("Das ist keine brauchbare Adresse. Beispiel: https://grafik.example.org/ergebnisse"));
    const bool hier = u.host() == QLatin1String("localhost") || QHostAddress(u.host()).isLoopback();
    if (u.scheme() != QLatin1String("https") && !(hier && u.scheme() == QLatin1String("http")))
        return ohne(FeedSender::tr("Die Adresse muss mit https:// beginnen, sonst gingen Schlüssel und Ergebnisse offen durchs Netz."));
    return u;
}

FeedSender::FeedSender(QObject *eltern) : QObject(eltern)
{
    m_netz.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
    m_wiederholen.setSingleShot(true);
    m_leben.setInterval(kLebenszeichen);
    // Nach einem Fehler ohne offenes Dokument zeigt ein Lebenszeichen, ob es wieder geht.
    connect(&m_wiederholen, &QTimer::timeout, this, [this] { weiter(true); });
    connect(&m_leben, &QTimer::timeout, this, [this] {
        if (!m_wiederholen.isActive())
            weiter(true);
    });
}

FeedSender::~FeedSender()
{
    brichAb(m_laufend);
    brichAb(m_pruefung);
}

void FeedSender::brichAb(QPointer<QNetworkReply> &p)
{
    if (QNetworkReply *a = p) {
        p = nullptr;
        a->disconnect(this);
        a->abort();
        a->deleteLater();
    }
}

void FeedSender::setzeAbstaende(int leben, const QList<int> &wiederholen)
{
    m_leben.setInterval(leben);
    m_abstaende = wiederholen;
}

void FeedSender::melde(Stand s, const QString &text)
{
    if (s == m_stand && text == m_text)
        return;
    m_stand = s;
    m_text = text;
    emit standGeaendert();
}

void FeedSender::halteAn()
{
    brichAb(m_laufend);
    m_an = false;
    m_ziel = {};
    m_sendung = {};
    vonVorn();
    m_versuche = 0;
    m_zuletzt = {};
    m_wiederholen.stop();
    m_leben.stop();
    melde(Stand::Aus, {});
}

void FeedSender::sende(const FeedZiel &ziel, const FeedSendung &sendung)
{
    if (!m_an || ziel != m_ziel || sendung.veranstaltung != m_sendung.veranstaltung || sendung.stream != m_sendung.stream) {
        brichAb(m_laufend); // die Antwort gehört zum alten Ziel
        vonVorn();
        m_versuche = 0;
        m_zuletzt = {};
        m_wiederholen.stop();
        m_ziel = ziel;
        m_an = true;
        m_leben.start();
    }
    m_sendung = sendung;
    weiter(false);
}

QString FeedSender::naechstes() const
{
    const auto gleich = [](const std::map<QString, QByteArray> &m, const auto &d) {
        const auto it = m.find(d.first);
        return it != m.end() && it->second == d.second;
    };
    for (const auto &d : m_sendung.dokumente)
        if (!gleich(m_bestaetigt, d) && !gleich(m_abgelehnt, d))
            return d.first;
    return {};
}

void FeedSender::meldeRuhe()
{
    int abgewiesen = 0;
    for (const auto &[name, inhalt] : m_sendung.dokumente)
        if (const auto it = m_abgelehnt.find(name); it != m_abgelehnt.end() && it->second == inhalt)
            ++abgewiesen;
    if (abgewiesen > 0)
        melde(Stand::Fehler, tr("Der Empfänger weist Dokumente ab, Anzahl: %1. Zuletzt: %2").arg(abgewiesen).arg(m_ablehnung));
    else
        melde(Stand::Aktuell, tr("Der Empfänger ist auf dem aktuellen Stand."));
}

QNetworkReply *FeedSender::schicke(const FeedZiel &ziel, const QUrl &url, const QByteArray &inhalt)
{
    QNetworkRequest r(url);
    if (ziel.xml) {
        r.setRawHeader("X-API-KEY", ziel.schluessel.toUtf8());
        r.setRawHeader("Content-Encoding", "gzip");
        r.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/xml; charset=UTF-8"));
    } else {
        r.setRawHeader("Authorization", "Bearer " + ziel.schluessel.toUtf8());
        r.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    }
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Tanzturnier"));
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    r.setTransferTimeout(kFrist);
    if (m_an)
        m_leben.start(); // jede Sendung zählt als Lebenszeichen
    return m_netz.post(r, ziel.xml ? gzip(inhalt) : inhalt);
}

void FeedSender::weiter(bool mitLebenszeichen)
{
    if (!m_an || m_laufend || (m_erlaubt && !m_erlaubt()))
        return; // läuft gerade eines, macht fertig() weiter
    QString grund;
    const QUrl url = feedAdresse(m_ziel.adresse, &grund);
    if (!url.isValid() || m_ziel.schluessel.isEmpty()) {
        melde(Stand::Fehler, url.isValid() ? tr("Der Schlüssel fehlt.") : grund);
        return;
    }
    const QString name = naechstes();
    if (name.isEmpty() && !mitLebenszeichen) {
        if (!m_wiederholen.isActive())
            meldeRuhe();
        return;
    }
    m_wiederholen.stop();
    if (!name.isEmpty() && m_stand != Stand::Fehler) // ein Fehler bleibt sichtbar, bis es wieder klappt
        melde(Stand::Sendet, tr("Die Ergebnisdaten werden gesendet."));
    const QByteArray inhalt = name.isEmpty() ? feedLebenszeichen(m_ziel, m_sendung) : m_sendung.dokumente.at(name);
    QNetworkReply *a = schicke(m_ziel, url, inhalt);
    m_laufend = a;
    connect(a, &QNetworkReply::finished, this, [this, a, name, inhalt] { fertig(a, name, inhalt); });
}

void FeedSender::fertig(QNetworkReply *a, const QString &name, const QByteArray &inhalt)
{
    m_laufend = nullptr;
    a->deleteLater();
    const bool abgewiesen = dokumentAbgewiesen(status(a));
    if (!gelungen(a) && !abgewiesen) {
        m_wiederholen.start(m_abstaende.at(std::min<qsizetype>(m_versuche, m_abstaende.size() - 1)));
        ++m_versuche;
        melde(Stand::Fehler, fehlertext(a) + QLatin1Char(' ') + tr("Es wird weiter versucht."));
        emit pause();
        return;
    }
    m_versuche = 0;
    if (!abgewiesen) {
        m_zuletzt = QDateTime::currentDateTime();
        if (!name.isEmpty())
            m_bestaetigt[name] = inhalt;
    } else if (!name.isEmpty()) { // ein Lebenszeichen muss der Empfänger nicht verstehen
        m_abgelehnt[name] = inhalt;
        m_ablehnung = name + QStringLiteral(" (") + QString::number(status(a)) + u')';
    }
    weiter(false);
    if (!m_laufend)
        emit pause();
}

void FeedSender::schliesseAb(int ms)
{
    if (m_laufend || !naechstes().isEmpty()) {
        QEventLoop warten;
        QTimer frist;
        frist.setSingleShot(true);
        connect(&frist, &QTimer::timeout, &warten, &QEventLoop::quit);
        connect(this, &FeedSender::pause, &warten, &QEventLoop::quit);
        weiter(false);
        if (m_laufend) { // sonst nicht erlaubt oder Adresse unbrauchbar
            frist.start(ms);
            warten.exec(QEventLoop::ExcludeUserInputEvents);
        }
    }
    halteAn();
}

void FeedSender::pruefe(const FeedZiel &ziel, const FeedSendung &sendung)
{
    brichAb(m_pruefung);
    QString grund;
    const QUrl url = feedAdresse(ziel.adresse, &grund);
    if (!url.isValid() || ziel.schluessel.isEmpty()) {
        emit geprueft(false, url.isValid() ? tr("Der Schlüssel fehlt.") : grund);
        return;
    }
    QNetworkReply *a = schicke(ziel, url, feedLebenszeichen(ziel, sendung));
    m_pruefung = a;
    connect(a, &QNetworkReply::finished, this, [this, a] {
        m_pruefung = nullptr;
        a->deleteLater();
        if (gelungen(a))
            emit geprueft(true, tr("Verbunden. Der Empfänger hat ein Lebenszeichen angenommen."));
        else if (dokumentAbgewiesen(status(a)))
            emit geprueft(true, tr("Der Empfänger antwortet, kennt aber keine Lebenszeichen (%1). Ob er Ergebnisse annimmt, zeigt sich beim Senden.").arg(status(a)));
        else
            emit geprueft(false, fehlertext(a));
    });
}

} // namespace tz
