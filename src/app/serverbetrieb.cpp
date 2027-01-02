#include "serverbetrieb.h"

#include "diagnose/flugschreiber.h"
#include "digiseite.h"
#include "displaysdialog.h"
#include "netzeinstellungen.h"
#include "server/webserver.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDesktopServices>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QPushButton>
#include <QTimer>
#include <QUrl>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

constexpr quint16 kStartPort = 8090;
constexpr int kPortVersuche = 20;

QString lokaleAdresse()
{
    for (const QHostAddress &a : QNetworkInterface::allAddresses()) {
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback())
            return a.toString();
    }
    return QStringLiteral("localhost");
}

} // namespace

Serverbetrieb::Serverbetrieb(const Fensterzugang &fenster, Webserver &server)
    : m_f(fenster), m_server(server), m_adresse(new QPushButton(Texte::tr("Webserver: nicht gestartet"))), m_takt(new QTimer(fenster.fenster))
{
    m_adresse->setObjectName(QStringLiteral("webserveradresse"));
    m_adresse->setEnabled(false); // bis der Server läuft
    QObject::connect(m_adresse, &QPushButton::clicked, m_adresse, [this] { QDesktopServices::openUrl(QUrl(webadresse(m_server))); });
    m_takt->setSingleShot(true);
    m_takt->setInterval(300);
    QObject::connect(m_takt, &QTimer::timeout, m_f.fenster, [this] { m_server.setzeVeranstaltung(m_f.v); });
}

void Serverbetrieb::reicheWeiter() { m_takt->start(); }

void Serverbetrieb::reicheSofortWeiter()
{
    m_takt->stop();
    m_server.setzeVeranstaltung(m_f.v);
}

QString Serverbetrieb::webadresse(const Webserver &server)
{
    return server.port() ? QStringLiteral("http://%1:%2").arg(lokaleAdresse()).arg(server.port()) : QString();
}

// Unlesbares bleibt weg.
void Serverbetrieb::ladeAnzeigebilderNeu()
{
    const Anzeigebilder b = ladeAnzeigebilder(m_f.v);
    QList<QByteArray> sponsoren;
    for (const QString &p : b.sponsoren)
        sponsoren << leseAnzeigebild(p);
    m_server.setzeAnzeigebilder(b.logo.isEmpty() ? QByteArray() : leseAnzeigebild(b.logo), sponsoren);
}

bool Serverbetrieb::starte()
{
    for (int i = 0; i < kPortVersuche; ++i) {
        const quint16 port = static_cast<quint16>(kStartPort + 2 * i);
        if (m_server.starte(port)) {
            m_server.setzeVeranstaltung(m_f.v);
            if (!QCoreApplication::arguments().contains(QStringLiteral("--selbsttest"))) { // keine Testturniere auf echten Geräten
                m_server.setzeTerminal(ladeTerminaleinstellung());
                m_server.setzeTabletAnwesenheit(ladeTabletAnwesenheit());
                m_server.setzeBrowserwertung(browserwertungErlaubt());
                if (QString fehler; !m_server.starteApp(Netzeinstellungen::standardOrdner(), &fehler))
                    qWarning().noquote() << "Digi-App:" << fehler;
                else
                    m_digiSuche.starte(m_server.appPort(), m_server.kennung());
            }
            m_adresse->setText(Texte::tr("Webserver: http://%1:%2/").arg(lokaleAdresse()).arg(port));
            m_adresse->setToolTip(Texte::tr("Seite im Browser öffnen"));
            m_adresse->setCursor(Qt::PointingHandCursor);
            m_adresse->setEnabled(true);
            Flugschreiber::vermerke(QStringLiteral("Webserver an Port %1, Digi-App an %2").arg(port).arg(m_server.appPort()));
            return true;
        }
    }
    m_adresse->setText(Texte::tr("Webserver: kein freier Port"));
    Flugschreiber::vermerke(QStringLiteral("FEHLER Webserver: kein freier Port ab %1").arg(kStartPort));
    return false;
}

} // namespace tz
