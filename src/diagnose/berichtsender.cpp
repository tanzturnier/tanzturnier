#include "berichtsender.h" // ohne Ordner: lupdate fände den Namensraum sonst nicht

#include "diagnose/bericht.h"
#include "diagnose/flugschreiber.h"
#include "diagnose/versiegelung.h"

#include <QCoreApplication>
#include <QFile>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <algorithm>

namespace tz {

QUrl Berichtsender::adresse()
{
    const QUrl u(qEnvironmentVariable("TANZTURNIER_BERICHT_URL", QStringLiteral("https://download.tanzturnier.app/berichte/")));
    const bool hier = u.host() == QLatin1String("127.0.0.1") || u.host() == QLatin1String("localhost");
    return u.scheme() == QLatin1String("https") || (hier && u.scheme() == QLatin1String("http")) ? u : QUrl();
}

bool Berichtsender::netzErlaubt() { return qEnvironmentVariableIntValue("TANZTURNIER_KEIN_NETZ") == 0; }

Berichtsender::Berichtsender(QString basis, QObject *eltern) : QObject(eltern), m_basis(std::move(basis))
{
    m_netz.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
    m_wieder.setSingleShot(true);
    connect(&m_wieder, &QTimer::timeout, this, &Berichtsender::sende);
}

Berichtsender::~Berichtsender()
{
    if (QNetworkReply *a = m_laufend) {
        a->disconnect(this);
        a->abort();
    }
}

void Berichtsender::sende()
{
    if (m_laufend || !netzErlaubt() || !adresse().isValid())
        return;
    m_wieder.stop();
    QByteArray inhalt;
    QString datei, nummer;
    for (const QString &d : ausgang(m_basis)) {
        QFile f(d);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        inhalt = f.readAll();
        f.close();
        nummer = siegelkopf(inhalt)[QStringLiteral("nummer")].toString();
        if (!nummer.isEmpty()) {
            datei = d;
            break;
        }
        QFile::remove(d); // kein Bericht
    }
    if (datei.isEmpty()) {
        m_versuche = 0;
        emit leer();
        return;
    }
    QNetworkRequest r(adresse());
    r.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Tanzturnier/%1").arg(QCoreApplication::applicationVersion()));
    r.setTransferTimeout(30'000); // Stillstand, nicht Gesamtdauer
    QNetworkReply *a = m_netz.put(r, inhalt);
    m_laufend = a;
    connect(a, &QNetworkReply::finished, this, [this, a, datei, nummer] { fertig(a, datei, nummer); });
}

void Berichtsender::fertig(QNetworkReply *a, const QString &datei, const QString &nummer)
{
    a->deleteLater();
    m_laufend = nullptr;
    const int s = a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    // Nur eine Antwort des Empfängers selbst zählt: Das Anmeldefenster eines Hotel-WLANs
    // antwortet auch mit 200.
    const bool unserer = a->read(4096).contains("tzbericht");
    if (a->error() == QNetworkReply::NoError && s >= 200 && s < 300 && unserer) {
        QFile::remove(datei);
        m_versuche = 0;
        Flugschreiber::vermerke(QStringLiteral("Bericht %1 gesendet").arg(nummer));
        emit gesendet(nummer);
        sende();
        return;
    }
    if (unserer && (s == 400 || s == 413)) { // wird nie angenommen: nicht den Rest aufhalten
        QFile::rename(datei, datei + QStringLiteral(".abgelehnt"));
        Flugschreiber::vermerke(QStringLiteral("Bericht %1 vom Server abgelehnt (%2)").arg(nummer).arg(s));
        emit verschoben(nummer, tr("Der Server nimmt den Bericht nicht an."));
        sende();
        return;
    }
    const QString grund = s ? tr("Der Server antwortet mit Fehler %1.").arg(s) : tr("Keine Verbindung zum Internet.");
    Flugschreiber::vermerke(QStringLiteral("Bericht %1 noch nicht gesendet: %2 (%3)").arg(nummer, grund, a->errorString()));
    m_wieder.start(m_abstaende.at(std::min<qsizetype>(m_versuche++, m_abstaende.size() - 1)));
    emit verschoben(nummer, grund);
}

} // namespace tz
