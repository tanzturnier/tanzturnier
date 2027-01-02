#include "server/digiverbindungen.h"

#include "diagnose/flugschreiber.h"
#include "kern/qsatz.h"
#include "server/digidienst.h"

#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkProxy>
#include <QSslConfiguration>
#include <QTimer>
#include <QWebSocket>

#include <algorithm>

namespace tz {

namespace {

constexpr int kHoechstens = 300; // Verbindungen
// R2-DS-2: noch ohne „hallo“, je Adresse. Abgewiesene Digis versuchen es von selbst wieder.
constexpr int kOhneHalloJeAdresse = 100;
constexpr int kNachrichtBytes = 8 * 1024;
const QString kKanal = QStringLiteral("digis");

void sende(QWebSocket *s, const QJsonObject &o)
{
    s->sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
}

QString kurz(const QJsonObject &o, const char *feld, int zeichen)
{
    return o[QLatin1String(feld)].toString().simplified().left(zeichen);
}

} // namespace

QString digiKennung(const QString &digi, const QString &geheimnis)
{
    const QByteArray h = QCryptographicHash::hash("tzdigi|" + geheimnis.toUtf8(), QCryptographicHash::Sha256);
    return digi + QLatin1Char('-') + QString::fromLatin1(h.toHex().left(16));
}

QString lesbareAdresse(const QHostAddress &a)
{
    bool v4 = false;
    const QHostAddress kurz(a.toIPv4Address(&v4));
    return v4 ? kurz.toString() : a.toString();
}

void vermerkeGeraeteprotokoll(const QString &wer, const QJsonArray &zeilen)
{
    constexpr int kZeilen = 100, kZeichen = 300;
    for (int i = 0; i < std::min<int>(kZeilen, zeilen.size()); ++i)
        // Eigener Kanal: Ein Gerät, das viel schickt, soll die Vermerke dieses Rechners nicht verdrängen.
        Flugschreiber::vermerke(QStringLiteral("digi-geraete"), wer + QStringLiteral(" | ") + zeilen.at(i).toString().simplified().left(kZeichen));
}

DigiVerbindungen::DigiVerbindungen(DigiDienst &dienst, QObject *eltern)
    : QObject(eltern)
    , m_dienst(dienst)
    , m_server(QStringLiteral("Tanzturnier"), QWebSocketServer::SecureMode)
    , m_takt(new QTimer(this))
{
    QElapsedTimer uhr; // läuft weiter, wenn die Rechneruhr gestellt wird
    uhr.start();
    m_uhr = [uhr] { return uhr.elapsed(); };
    m_server.setProxy(QNetworkProxy::NoProxy);
    m_server.setMaxPendingConnections(64);
    connect(&m_server, &QWebSocketServer::newConnection, this, &DigiVerbindungen::neueVerbindung);
    m_takt->setInterval(kDigiPulsMs);
    connect(m_takt, &QTimer::timeout, this, &DigiVerbindungen::takt);
    connect(&dienst, &DigiDienst::statusGeaendert, this, [this] {
        sendeStaende();
        emit geaendert();
    });
}

DigiVerbindungen::~DigiVerbindungen()
{
    disconnect(&m_dienst, nullptr, this, nullptr);
    stoppe();
}

bool DigiVerbindungen::starte(quint16 port, const QSslConfiguration &tls, const QString &kennung, const QString &rechner)
{
    stoppe();
    m_kennung = kennung;
    m_rechner = rechner;
    m_server.setSslConfiguration(tls);
    if (!m_server.listen(QHostAddress::Any, port))
        return false;
    m_takt->start();
    return true;
}

void DigiVerbindungen::stoppe()
{
    m_takt->stop();
    m_server.close();
    const auto offen = m_sockets.keys();
    for (QWebSocket *s : offen)
        trenne(s);
    m_digis.clear();
}

void DigiVerbindungen::trenne(QWebSocket *s)
{
    const QString geraet = m_sockets.take(s);
    m_seit.remove(s);
    if (const auto it = m_digis.find(geraet); it != m_digis.end() && it->socket == s)
        it->socket = nullptr;
    s->disconnect(this);
    s->abort(); // close() wartet auf eine Gegenstelle, die gerade nicht antwortet
    s->deleteLater();
}

void DigiVerbindungen::neueVerbindung()
{
    while (QWebSocket *s = m_server.nextPendingConnection()) {
        s->setParent(this);
        const QHostAddress adresse = s->peerAddress();
        int wartend = 0;
        for (auto it = m_sockets.cbegin(); it != m_sockets.cend(); ++it)
            wartend += it.value().isEmpty() && it.key()->peerAddress() == adresse;
        if (m_sockets.size() >= kHoechstens || wartend >= kOhneHalloJeAdresse) {
            Flugschreiber::vermerke(kKanal, QStringLiteral("Zu viele Verbindungen, abgewiesen: %1").arg(lesbareAdresse(s->peerAddress())));
            s->abort();
            s->deleteLater();
            continue;
        }
        s->setMaxAllowedIncomingMessageSize(kNachrichtBytes);
        m_sockets.insert(s, {});
        m_seit.insert(s, m_uhr());
        connect(s, &QWebSocket::textMessageReceived, this, [this, s](const QString &t) { empfange(s, t); });
        connect(s, &QWebSocket::disconnected, this, [this, s] {
            if (const QString g = m_sockets.value(s); !g.isEmpty())
                Flugschreiber::vermerke(kKanal, QStringLiteral("%1: Verbindung beendet (%2 %3)").arg(anzeige(g)).arg(s->closeCode()).arg(s->errorString()));
            trenne(s);
            emit geaendert();
        });
    }
}

void DigiVerbindungen::uebernimm(const QString &geraet, const QJsonObject &o, bool hallo)
{
    Stand &st = m_digis[geraet];
    const bool vorherWertung = st.daten["zustand"].toString() == QLatin1String("wertung");
    st.daten = o;
    st.wertetBei.clear();
    // Gehört es inzwischen einem anderen Rechner? Der erste behält es.
    if (const QString besitzer = fremderBesitzer(geraet); !besitzer.isEmpty() && m_dienst.digiFest(geraet))
        m_dienst.loeseDigi(geraet, QSATZ("fest zugeordnet bei %1").arg(besitzer));
    if (o["zustand"].toString() != QLatin1String("wertung") && (hallo || vorherWertung))
        m_dienst.digiZurueck(geraet);
}

// Erste Nachricht einer Verbindung: Das Digi nennt sich und sein Geheimnis.
void DigiVerbindungen::meldeAn(QWebSocket *s, const QJsonObject &o)
{
    const QString geheimnis = o["geraet"].toString();
    const QString digi = kurz(o, "digi", 8);
    if (o["art"].toString() != QLatin1String("hallo") || geheimnis.size() < 16 || geheimnis.size() > 128 || digi.isEmpty()) {
        Flugschreiber::vermerke(kKanal, QStringLiteral("Unverständliche Anmeldung von %1").arg(lesbareAdresse(s->peerAddress())));
        trenne(s);
        return;
    }
    const QString geraet = digiKennung(digi, geheimnis);
    if (QWebSocket *alt = m_digis.value(geraet).socket)
        trenne(alt); // das Digi hat sich neu verbunden, bevor wir den Abbruch bemerkt haben
    m_sockets[s] = geraet;
    Stand &st = m_digis[geraet];
    st.socket = s;
    st.kontakt = m_uhr();
    st.gesendet.clear();
    sende(s, {{"art", "hallo"}, {"version", kDigiSchnittstelle}, {"kennung", m_kennung}, {"rechner", m_rechner},
              {"veranstaltung", QString::fromStdString(m_dienst.veranstaltung().titel)}});
    QJsonObject daten = o;
    daten.remove("geraet"); // das Geheimnis nicht aufheben
    uebernimm(geraet, daten, true);
    Flugschreiber::vermerke(kKanal, QStringLiteral("%1: verbunden von %2, %3, App %4, WLAN %5 %6 %, Akku %7 %")
                                        .arg(anzeige(geraet), lesbareAdresse(s->peerAddress()), kurz(o, "system", 40), kurz(o, "app", 20), kurz(o, "wlan", 40))
                                        .arg(o["signal"].toInt(-1)).arg(o["akku"].toInt(-1)));
    sendeStand(m_digis[geraet], geraet);
    sendePuls(m_digis[geraet], geraet);
    emit geaendert();
}

void DigiVerbindungen::empfange(QWebSocket *s, const QString &text)
{
    const QJsonObject o = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString art = o["art"].toString();
    const QString geraet = m_sockets.value(s);
    m_seit[s] = m_uhr();
    if (geraet.isEmpty()) {
        meldeAn(s, o);
        return;
    }
    m_digis[geraet].kontakt = m_uhr();
    if (art == QLatin1String("stand")) {
        uebernimm(geraet, o, false);
        emit geaendert();
    } else if (art == QLatin1String("pin") || art == QLatin1String("werten")) {
        QJsonObject a = art == QLatin1String("pin") ? m_dienst.fragePin(o["pin"].toString().left(12), geraet, s->peerAddress())
                                                    : m_dienst.werteOhnePin(geraet);
        Flugschreiber::vermerke(kKanal, QStringLiteral("%1: %2, %3").arg(anzeige(geraet), art == QLatin1String("pin") ? QStringLiteral("Anmeldung") : QStringLiteral("wertet zugeordnet"),
                                                                       a["gefunden"].toBool() ? QStringLiteral("angenommen") : QStringLiteral("abgelehnt")));
        a["art"] = "pin";
        a["nr"] = o["nr"];
        sende(s, a);
    } else if (art == QLatin1String("loesen")) {
        m_dienst.loeseDigi(geraet, QSATZ("im Menü der Turnierleitung am Digi gelöst"));
        sendePuls(m_digis[geraet], geraet);
    } else if (art == QLatin1String("protokoll")) {
        // Nach einem Abbruch schickt das Digi unbestätigte Zeilen noch einmal.
        Stand &st = m_digis[geraet];
        const qint64 ab = o["ab"].toInteger();
        QJsonArray neu = o["zeilen"].toArray();
        constexpr qint64 kNummerMax = 1LL << 53;
        constexpr int kJeGeraet = 400, kAlle = 4000; // Zeilen je Minute; ein Digi hält höchstens 300 vor
        if (ab < 0 || ab > kNummerMax)
            return;
        const qint64 minute = m_uhr() / 60'000;
        if (st.protokollMinute != minute)
            st.protokollMinute = minute, st.protokollZeilen = 0;
        if (m_protokollMinute != minute)
            m_protokollMinute = minute, m_protokollZeilen = 0;
        st.protokollZeilen += int(neu.size());
        m_protokollZeilen += int(neu.size());
        if (st.protokollZeilen > kJeGeraet || m_protokollZeilen > kAlle)
            return; // ohne Antwort wiederholt es das Digi später
        const qint64 bis = ab + neu.size() - 1;
        for (qint64 n = ab; n <= st.protokollBis && !neu.isEmpty(); ++n)
            neu.removeFirst();
        vermerkeGeraeteprotokoll(anzeige(geraet), neu);
        st.protokollBis = std::max(st.protokollBis, bis);
        sende(s, {{"art", "protokoll"}, {"bis", bis}});
    } else if (art == QLatin1String("tschuess")) {
        Flugschreiber::vermerke(kKanal, QStringLiteral("%1: wertet jetzt bei %2").arg(anzeige(geraet), kurz(o, "bei", 60)));
        m_digis[geraet].wertetBei = kurz(o, "bei", 60);
        trenne(s);
        emit geaendert();
    }
}

void DigiVerbindungen::sendeStand(Stand &st, const QString &geraet)
{
    if (!st.socket)
        return;
    QJsonObject o = m_dienst.digiStand(geraet);
    o["art"] = "stand";
    const QString text = QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
    if (text == st.gesendet)
        return;
    st.gesendet = text;
    st.socket->sendTextMessage(text);
}

void DigiVerbindungen::sendePuls(const Stand &st, const QString &geraet)
{
    if (st.socket)
        sende(st.socket, {{"art", "puls"}, {"fest", m_dienst.digiFest(geraet)}});
}

void DigiVerbindungen::sendeStaende()
{
    for (auto it = m_digis.begin(); it != m_digis.end(); ++it)
        sendeStand(*it, it.key());
}

void DigiVerbindungen::takt()
{
    const qint64 nun = m_uhr();
    QList<QWebSocket *> stumm;
    for (auto it = m_seit.cbegin(); it != m_seit.cend(); ++it)
        if (nun - it.value() > kDigiGetrenntMs)
            stumm << it.key();
    for (QWebSocket *s : std::as_const(stumm)) {
        if (const QString g = m_sockets.value(s); !g.isEmpty())
            Flugschreiber::vermerke(kKanal, QStringLiteral("%1: seit %2 s kein Lebenszeichen, getrennt").arg(anzeige(g)).arg((nun - m_seit.value(s)) / 1000));
        trenne(s);
    }
    sendeStaende(); // die Veranstaltung ändert sich auch ohne statusGeaendert
    for (auto it = m_digis.cbegin(); it != m_digis.cend(); ++it)
        sendePuls(*it, it.key());
    if (!stumm.isEmpty())
        emit geaendert();
}

QString DigiVerbindungen::digiVon(const QString &geraet) const
{
    const QString aus = kurz(m_digis.value(geraet).daten, "digi", 8);
    return aus.isEmpty() ? m_dienst.digis().value(geraet).digi : aus;
}

QString DigiVerbindungen::anzeige(const QString &geraet) const
{
    const QString hier = m_dienst.digis().value(geraet).name;
    const QString name = hier.isEmpty() ? kurz(m_digis.value(geraet).daten, "name", 40) : hier;
    const QString digi = digiVon(geraet);
    return name.isEmpty() ? digi : QStringLiteral("%1 (%2)").arg(name, digi);
}

QString DigiVerbindungen::fremderBesitzer(const QString &geraet) const
{
    const QJsonObject fest = m_digis.value(geraet).daten["fest"].toObject();
    const QString k = fest["kennung"].toString();
    if (k.isEmpty() || k == m_kennung)
        return {};
    const QString name = kurz(fest, "rechner", 60);
    return name.isEmpty() ? QSATZ("einem anderen Rechner") : name;
}

QString DigiVerbindungen::binde(const QString &geraet, const QString &wer)
{
    if (const QString b = fremderBesitzer(geraet); !b.isEmpty())
        return QSATZ("Das Digi ist fest zugeordnet bei %1. Lösen geht nur dort oder am Digi selbst.").arg(b);
    m_dienst.bindeDigi(geraet, digiVon(geraet), wer);
    sendePuls(m_digis.value(geraet), geraet);
    return {};
}

QString DigiVerbindungen::ordneZu(const QString &geraet, int wertungsrichterId, const QString &wer)
{
    if (const QString b = binde(geraet, wer); !b.isEmpty())
        return b;
    return m_dienst.ordneDigiZu(geraet, digiVon(geraet), wertungsrichterId, wer) ? QString() : QSATZ("Diesen Wertungsrichter gibt es nicht mehr.");
}

void DigiVerbindungen::loese(const QString &geraet, const QString &wer)
{
    m_dienst.loeseDigi(geraet, QSATZ("am Turnierrechner gelöst von %1").arg(wer));
    sendePuls(m_digis.value(geraet), geraet);
}

void DigiVerbindungen::benenne(const QString &geraet, const QString &name, const QString &wer)
{
    m_dienst.benenneDigi(geraet, digiVon(geraet), name, wer);
}

QList<DigiGeraet> DigiVerbindungen::digis() const
{
    const auto fuer = [this](const QString &geraet) {
        const Stand st = m_digis.value(geraet);
        const QJsonObject &o = st.daten;
        DigiGeraet g;
        g.geraet = geraet;
        g.digi = digiVon(geraet);
        const QString hier = m_dienst.digis().value(geraet).name;
        g.name = hier.isEmpty() ? kurz(o, "name", 40) : hier;
        g.system = kurz(o, "system", 40);
        g.app = kurz(o, "app", 20);
        g.ip = kurz(o, "ip", 45);
        g.wlan = kurz(o, "wlan", 40);
        g.signal = std::clamp(o["signal"].toInt(-1), -1, 100);
        g.akku = std::clamp(o["akku"].toInt(-1), -1, 100);
        g.laedt = o["laedt"].toBool();
        g.verbunden = st.socket != nullptr;
        g.wertet = g.verbunden && o["zustand"].toString() == QLatin1String("wertung");
        g.wertetBei = st.wertetBei;
        g.gehoert = fremderBesitzer(geraet);
        g.fest = m_dienst.digiFest(geraet);
        g.wertungsrichterId = g.fest ? m_dienst.digiWertungsrichter(geraet) : 0;
        g.sekunden = m_digis.contains(geraet) ? (m_uhr() - st.kontakt) / 1000 : -1;
        return g;
    };
    QList<DigiGeraet> liste;
    for (auto it = m_digis.cbegin(); it != m_digis.cend(); ++it)
        liste << fuer(it.key());
    for (auto it = m_dienst.digis().cbegin(); it != m_dienst.digis().cend(); ++it)
        if (it->fest && !m_digis.contains(it.key()))
            liste << fuer(it.key());
    std::sort(liste.begin(), liste.end(), [](const DigiGeraet &a, const DigiGeraet &b) {
        if (a.name.isEmpty() != b.name.isEmpty())
            return !a.name.isEmpty();
        return std::tie(a.name, a.digi, a.geraet) < std::tie(b.name, b.digi, b.geraet);
    });
    return liste;
}

} // namespace tz
