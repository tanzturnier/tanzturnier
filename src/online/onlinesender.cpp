#include "onlinesender.h"

#include "onlineplan.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <algorithm>

namespace tz {

namespace {

constexpr int kFrist = 15000; // ms je Übertragung
constexpr qint64 kMaxAntwort = 64 * 1024;

int status(const QNetworkReply *a) { return a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(); }

// Grund für die Nutzerin oder den Nutzer; Text des Servers nur gekürzt und einzeilig.
QString fehlertext(QNetworkReply *a, const QByteArray &antwort)
{
    const int s = status(a);
    const QString vomServer = QJsonDocument::fromJson(antwort).object()["fehler"].toString().simplified().left(200);
    if (s == 0)
        return a->error() == QNetworkReply::OperationCanceledError || a->error() == QNetworkReply::TimeoutError
                   ? OnlineSender::tr("Das Online-Tool antwortet nicht.")
               : a->error() == QNetworkReply::SslHandshakeFailedError
                   ? OnlineSender::tr("Das Zertifikat des Online-Tools ist nicht gültig. Es wurde nichts übertragen.")
                   : OnlineSender::tr("Das Online-Tool ist nicht erreichbar.");
    if (s == 401 || s == 403)
        return OnlineSender::tr("Das Online-Tool nimmt den Zugangsschlüssel nicht an.");
    if (s == 404 || s == 405)
        return OnlineSender::tr("Unter dieser Adresse gibt es den Aufruf für das Turnierprogramm nicht.");
    if (s >= 300 && s < 400)
        return OnlineSender::tr("Die Adresse leitet weiter. Bitte die endgültige Adresse eintragen.");
    if (!vomServer.isEmpty())
        return OnlineSender::tr("Das Online-Tool meldet: %1").arg(vomServer);
    return OnlineSender::tr("Das Online-Tool meldet Fehler %1.").arg(s);
}

bool vorlaeufig(int s) { return s == 0 || s == 408 || s == 429 || s >= 500; }

} // namespace

QUrl onlineAdresse(const QString &eingabe, QString *grund)
{
    const auto ohne = [&](const QString &g) {
        if (grund)
            *grund = g;
        return QUrl();
    };
    QString s = eingabe.trimmed();
    if (s.isEmpty())
        return ohne(OnlineSender::tr("Bitte die Adresse des Online-Tools eintragen."));
    if (!s.contains(QStringLiteral("://")))
        s.prepend(QStringLiteral("https://"));
    QUrl u(s, QUrl::StrictMode);
    if (!u.isValid() || u.host().isEmpty() || !u.userInfo().isEmpty() || u.hasQuery() || u.hasFragment())
        return ohne(OnlineSender::tr("Das ist keine brauchbare Adresse. Beispiel: https://plan.example.org"));
    const bool hier = u.host() == QLatin1String("localhost") || QHostAddress(u.host()).isLoopback();
    if (u.scheme() != QLatin1String("https") && !(hier && u.scheme() == QLatin1String("http")))
        return ohne(OnlineSender::tr("Die Adresse muss mit https:// beginnen, sonst ginge der Zugangsschlüssel offen durchs Netz."));
    QString pfad = u.path();
    while (pfad.endsWith(QLatin1Char('/')))
        pfad.chop(1);
    u.setPath(pfad + QStringLiteral("/api/turnierprogramm/zeitplan"));
    return u;
}

OnlineSender::OnlineSender(const Veranstaltung &v, QObject *eltern) : QObject(eltern), m_v(v)
{
    m_netz.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
    m_sammeln.setSingleShot(true);
    m_sammeln.setInterval(500);
    m_wiederholen.setSingleShot(true);
    m_minute.setInterval(30000); // Pausen beginnen und enden von selbst
    connect(&m_sammeln, &QTimer::timeout, this, &OnlineSender::uebertrage);
    connect(&m_wiederholen, &QTimer::timeout, this, &OnlineSender::uebertrage);
    connect(&m_minute, &QTimer::timeout, this, [this] {
        if (!m_wiederholen.isActive())
            uebertrage();
    });
}

OnlineSender::~OnlineSender()
{
    for (QPointer<QNetworkReply> *p : {&m_laufend, &m_pruefung})
        if (QNetworkReply *a = *p) {
            a->disconnect(this);
            a->abort();
        }
}

void OnlineSender::setzeAbstaende(int sammeln, const QList<int> &wiederholen)
{
    m_sammeln.setInterval(sammeln);
    m_abstaende = wiederholen;
}

void OnlineSender::melde(Stand s, const QString &text)
{
    if (s == m_stand && text == m_text)
        return;
    m_stand = s;
    m_text = text;
    emit standGeaendert();
}

QNetworkRequest OnlineSender::anfrage(const QUrl &url, const QString &schluessel) const
{
    QNetworkRequest r(url);
    r.setRawHeader("Authorization", "Bearer " + schluessel.toUtf8());
    r.setRawHeader("Accept", "application/json");
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Tanzturnier"));
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    r.setTransferTimeout(kFrist);
    return r;
}

void OnlineSender::setzeZugang(const OnlineZugang &z)
{
    if (QNetworkReply *a = m_laufend) {
        m_laufend = nullptr; // Antwort gehört zu alten Einstellungen
        a->abort();
    }
    m_zugang = z;
    m_kennung = m_v.kennung;
    m_bestaetigt.clear();
    m_abgelehnt.clear();
    m_versuche = 0;
    m_zuletzt = {};
    m_wiederholen.stop();
    m_sammeln.stop();
    if (!z.an) {
        m_minute.stop();
        melde(Stand::Aus, {});
        return;
    }
    m_minute.start();
    melde(Stand::Wartet, tr("Noch nichts übertragen."));
    aenderung();
}

void OnlineSender::aenderung()
{
    if (m_zugang.an && !m_sammeln.isActive())
        m_sammeln.start();
}

void OnlineSender::uebertrage()
{
    if (!m_zugang.an || m_laufend || (m_erlaubt && !m_erlaubt()))
        return; // läuft gerade eine, prüft fertig() danach erneut
    if (m_v.kennung != m_kennung) { // „Speichern unter“: nie eine fremde Veranstaltung überschreiben
        m_wiederholen.stop();
        melde(Stand::Fehler, tr("Die Veranstaltung ist neu gespeichert. Bitte das Online-Tool dafür neu einrichten."));
        return;
    }
    if (m_v.zeitplan.veroeffentlichtUm.empty()) {
        melde(Stand::Wartet, tr("Übertragen wird, sobald der Zeitplan veröffentlicht ist."));
        return;
    }
    QString grund;
    const QUrl url = onlineAdresse(m_zugang.adresse, &grund);
    if (!url.isValid() || m_zugang.schluessel.isEmpty()) {
        melde(Stand::Fehler, url.isValid() ? tr("Der Zugangsschlüssel fehlt.") : grund);
        return;
    }
    const QDateTime jetzt = m_uhr ? m_uhr() : QDateTime::currentDateTime();
    const QByteArray inhalt = QJsonDocument(onlinePlan(m_v, jetzt.toString(Qt::ISODate).left(19))).toJson(QJsonDocument::Compact);
    if (inhalt == m_bestaetigt || inhalt == m_abgelehnt) {
        if (inhalt == m_bestaetigt && m_stand != Stand::Aktuell) { // Änderung vor der Übertragung zurückgenommen
            m_wiederholen.stop();
            m_versuche = 0;
            melde(Stand::Aktuell, tr("Das Online-Tool ist auf dem aktuellen Stand."));
        }
        return;
    }
    m_wiederholen.stop();
    if (m_stand != Stand::Fehler) // ein Fehler bleibt sichtbar, bis es wieder klappt
        melde(Stand::Uebertraegt, tr("Der Zeitplan wird übertragen."));
    QNetworkRequest r = anfrage(url, m_zugang.schluessel);
    r.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    QNetworkReply *a = m_netz.put(r, inhalt);
    m_laufend = a;
    connect(a, &QNetworkReply::finished, this, [this, a, inhalt] {
        a->deleteLater();
        if (a == m_laufend)
            fertig(a, inhalt);
    });
}

void OnlineSender::fertig(QNetworkReply *a, const QByteArray &inhalt)
{
    m_laufend = nullptr;
    const int s = status(a);
    if (a->error() == QNetworkReply::NoError && s >= 200 && s < 300) {
        m_bestaetigt = inhalt;
        m_abgelehnt.clear();
        m_versuche = 0;
        m_zuletzt = QDateTime::currentDateTime();
        melde(Stand::Aktuell, tr("Das Online-Tool ist auf dem aktuellen Stand."));
        uebertrage(); // was sich inzwischen geändert hat
        return;
    }
    const QString text = fehlertext(a, a->read(kMaxAntwort));
    if (vorlaeufig(s)) {
        m_wiederholen.start(m_abstaende.at(std::min<qsizetype>(m_versuche, m_abstaende.size() - 1)));
        ++m_versuche;
        melde(Stand::Fehler, text + QLatin1Char(' ') + tr("Es wird weiter versucht."));
        return;
    }
    m_abgelehnt = inhalt;
    melde(Stand::Fehler, text);
    uebertrage();
}

void OnlineSender::pruefeVerbindung(const OnlineZugang &z)
{
    if (QNetworkReply *a = m_pruefung) {
        m_pruefung = nullptr;
        a->abort();
    }
    QString grund;
    const QUrl url = onlineAdresse(z.adresse, &grund);
    if (!url.isValid() || z.schluessel.isEmpty()) {
        emit geprueft(false, url.isValid() ? tr("Der Zugangsschlüssel fehlt.") : grund);
        return;
    }
    QNetworkReply *a = m_netz.get(anfrage(url, z.schluessel));
    m_pruefung = a;
    connect(a, &QNetworkReply::finished, this, [this, a] {
        a->deleteLater();
        if (a != m_pruefung)
            return;
        m_pruefung = nullptr;
        const QByteArray antwort = a->read(kMaxAntwort);
        const int s = status(a);
        if (a->error() != QNetworkReply::NoError || s < 200 || s >= 300) {
            emit geprueft(false, fehlertext(a, antwort));
            return;
        }
        const QString titel = QJsonDocument::fromJson(antwort).object()["veranstaltung"].toString().simplified().left(200);
        if (titel.isEmpty())
            emit geprueft(false, tr("Unter dieser Adresse antwortet etwas anderes als das Online-Tool."));
        else
            emit geprueft(true, tr("Verbunden. Der Schlüssel gehört zur Veranstaltung „%1“.").arg(titel));
    });
}

} // namespace tz
