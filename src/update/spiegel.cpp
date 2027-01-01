#include "spiegel.h"

#include "netz/rundruf.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUuid>

#include <algorithm>
#include <filesystem>
#include <functional>

namespace tz {

namespace {

constexpr int kMeldungMax = 1200;    // passt sicher in ein Ethernet-Paket
constexpr int kNachbarnMax = 500;    // gegen Überfluten
constexpr int kVerbindungenMax = 64;
constexpr int kKopfMax = 8 * 1024;
constexpr qint64 kStueck = 256 * 1024;
constexpr int kLeerlauf = 20000; // ms ohne Bewegung auf einer Verbindung
constexpr char kGruppe[] = "239.255.42.100";
constexpr int kVersionenMax = 3; // je System in einer Meldung
const QString kVerzeichnis = QStringLiteral("aktuell.json");
QString verzeichnisVon(const QString &version) { return version + QStringLiteral(".json"); }

bool gueltigeVersion(const QString &v) { return v.size() <= 32 && neuereVersion(v, QStringLiteral("0")); }

} // namespace

QStringList updateSysteme()
{
    return {QStringLiteral("windows-x64"), QStringLiteral("windows-arm64"), QStringLiteral("mac"), QStringLiteral("mac-intel"),
            QStringLiteral("linux-deb"),   QStringLiteral("linux-rpm"),     QStringLiteral("linux-appimage"),
            QStringLiteral("android")};
}

QByteArray Spiegelmeldung::kodiere() const
{
    QJsonObject p, w, l;
    for (auto i = pakete.begin(); i != pakete.end(); ++i) {
        p.insert(i.key(), i.value().value(0));
        if (i.value().size() > 1)
            w.insert(i.key(), QJsonArray::fromStringList(i.value().mid(1, kVersionenMax - 1)));
    }
    for (auto i = laedt.begin(); i != laedt.end(); ++i)
        l.insert(i.key(), QJsonArray{i.value().version, i.value().prozent});
    QJsonObject o{{QStringLiteral("programm"), QStringLiteral("tanzturnier-updates")},
                  {QStringLiteral("format"), 1},
                  {QStringLiteral("rechner"), rechner},
                  {QStringLiteral("port"), port},
                  {QStringLiteral("zustand"), int(zustand)},
                  {QStringLiteral("pakete"), p},
                  {QStringLiteral("laedt"), l}};
    if (!w.isEmpty())
        o.insert(QStringLiteral("weitere"), w);
    if (frage)
        o.insert(QStringLiteral("frage"), true);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

std::optional<Spiegelmeldung> Spiegelmeldung::dekodiere(const QByteArray &daten)
{
    if (daten.size() > kMeldungMax)
        return {};
    const QJsonObject o = QJsonDocument::fromJson(daten).object();
    Spiegelmeldung m;
    m.rechner = o.value(QLatin1String("rechner")).toString();
    const int port = o.value(QLatin1String("port")).toInt(), zustand = o.value(QLatin1String("zustand")).toInt(-1);
    if (o.value(QLatin1String("programm")).toString() != QLatin1String("tanzturnier-updates")
        || o.value(QLatin1String("format")).toInt() != 1 || m.rechner.isEmpty() || m.rechner.size() > 64 || port <= 0 || port > 65535
        || zustand < 0 || zustand > int(Zustand::Ende))
        return {};
    m.port = quint16(port);
    m.zustand = Zustand(zustand);
    m.frage = o.value(QLatin1String("frage")).toBool();
    const QJsonObject p = o.value(QLatin1String("pakete")).toObject(), l = o.value(QLatin1String("laedt")).toObject(),
                      w = o.value(QLatin1String("weitere")).toObject();
    for (const QString &s : updateSysteme()) {
        QStringList versionen{p.value(s).toString()};
        for (const QJsonValue &v : w.value(s).toArray())
            if (versionen.size() < kVersionenMax)
                versionen.append(v.toString());
        if (std::all_of(versionen.cbegin(), versionen.cend(), gueltigeVersion))
            m.pakete.insert(s, versionen);
        const QJsonArray a = l.value(s).toArray();
        if (const QString v = a.at(0).toString(); gueltigeVersion(v))
            m.laedt.insert(s, {v, std::clamp(a.at(1).toInt(-1), -1, 100)});
    }
    return m;
}

// Gibt die Dateien der Ablage aus, sonst nichts: Der angefragte Pfad wird nur mit dem
// Bestand verglichen und nie zu einem Dateinamen. Lebt im eigenen Faden.
class Auslieferung final : public QTcpServer {
public:
    struct Datei {
        QString system, version, pfad;
        QByteArray inhalt, sha256; // Verzeichnis: inhalt; Paket: pfad und sha256
    };
    std::function<void(const QString &, const QString &)> kaputt; // System, Version; aus diesem Faden

    Auslieferung()
    {
        setProxy(QNetworkProxy::NoProxy);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection())
                nimmAn(s);
        });
    }
    void setzeBestand(const QHash<QByteArray, Datei> &b) { m_bestand = b; }

private:
    struct Lieferung {
        QByteArray kopf;
        Datei datei;
        QFile quelle;
        QCryptographicHash summe{QCryptographicHash::Sha256};
        bool begonnen = false, fertig = false;
    };

    void nimmAn(QTcpSocket *s)
    {
        if (m_offen >= kVerbindungenMax) {
            s->abort();
            s->deleteLater();
            return;
        }
        ++m_offen;
        s->setReadBufferSize(kKopfMax);
        auto l = std::make_shared<Lieferung>();
        auto *frist = new QTimer(s);
        frist->setSingleShot(true);
        frist->start(kLeerlauf);
        connect(frist, &QTimer::timeout, s, &QTcpSocket::abort);
        connect(s, &QTcpSocket::disconnected, this, [this, s] {
            --m_offen;
            s->deleteLater();
        });
        connect(s, &QTcpSocket::readyRead, this, [this, s, l] {
            const QByteArray neu = s->readAll();
            if (l->begonnen)
                return;
            l->kopf += neu;
            if (l->kopf.contains("\r\n\r\n"))
                antworte(s, *l);
            else if (l->kopf.size() >= kKopfMax)
                s->abort();
        });
        connect(s, &QTcpSocket::bytesWritten, this, [this, s, l, frist] {
            frist->start(kLeerlauf);
            if (l->begonnen)
                fuelleNach(s, *l);
        });
        if (s->state() == QAbstractSocket::UnconnectedState) { // schon wieder weg
            --m_offen;
            s->deleteLater();
        }
    }

    void antworte(QTcpSocket *s, Lieferung &l)
    {
        l.begonnen = true;
        const QList<QByteArray> anfrage = l.kopf.left(l.kopf.indexOf("\r\n")).split(' ');
        const auto i = anfrage.size() == 3 && anfrage[0] == "GET" ? m_bestand.constFind(anfrage[1]) : m_bestand.constEnd();
        bool ok = i != m_bestand.constEnd();
        qint64 groesse = 0;
        if (ok) {
            l.datei = *i;
            groesse = l.datei.inhalt.size();
            if (!l.datei.pfad.isEmpty()) {
                l.quelle.setFileName(l.datei.pfad);
                ok = l.quelle.open(QIODevice::ReadOnly);
                groesse = l.quelle.size();
            }
        }
        s->write((ok ? QByteArray("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n") : QByteArray("HTTP/1.1 404 Not Found\r\n"))
                 + "Connection: close\r\nContent-Length: " + QByteArray::number(groesse) + "\r\n\r\n" + (ok ? l.datei.inhalt : QByteArray()));
        if (!l.quelle.isOpen()) {
            l.fertig = true;
            s->disconnectFromHost();
        }
    }

    void fuelleNach(QTcpSocket *s, Lieferung &l)
    {
        while (!l.fertig && s->bytesToWrite() < 2 * kStueck) {
            const QByteArray b = l.quelle.read(kStueck);
            l.summe.addData(b);
            if (!b.isEmpty()) {
                s->write(b);
                continue;
            }
            l.fertig = true;
            l.quelle.close(); // sonst ließe sie sich unter Windows nicht löschen
            // Eine auf der Platte beschädigte Datei hielte sonst jeden Nachbarn einmal auf.
            if (l.summe.result() != l.datei.sha256)
                kaputt(l.datei.system, l.datei.version);
            s->disconnectFromHost();
        }
    }

    QHash<QByteArray, Datei> m_bestand;
    int m_offen = 0;
};

Updatespiegel::Updatespiegel(const QString &ordner, QObject *eltern)
    : QObject(eltern)
    , m_ordner(ordner.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/updates") : ordner)
{
    m_ich.rechner = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_uhr.start();
    connect(&m_takt, &QTimer::timeout, this, &Updatespiegel::takt);
    m_antwort.setSingleShot(true);
    connect(&m_antwort, &QTimer::timeout, this, [this] { melde(); });
}

Updatespiegel::~Updatespiegel() { stoppe(); }

bool Updatespiegel::starte(quint16 udpPort, quint16 tcpPort)
{
    if (aktiv())
        return true;
    if (!QDir().mkpath(m_ordner))
        return false;
    m_auslieferung = new Auslieferung;
    m_auslieferung->kaputt = [this](const QString &system, const QString &version) {
        QMetaObject::invokeMethod(this, [this, system, version] { verwirf(system, version); }, Qt::QueuedConnection);
    };
    m_auslieferung->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_auslieferung, &QObject::deleteLater);
    m_thread.start(QThread::LowPriority);
    quint16 port = 0;
    QMetaObject::invokeMethod(m_auslieferung, [a = m_auslieferung, tcpPort, &port] {
        if (a->listen(QHostAddress::AnyIPv4, tcpPort) || a->listen(QHostAddress::AnyIPv4))
            port = a->serverPort();
    }, Qt::BlockingQueuedConnection);
    if (udpPort) {
        m_rundruf = new netz::Rundruf(kMeldungMax, this);
        connect(m_rundruf, &netz::Rundruf::empfangen, this, &Updatespiegel::empfange);
        connect(this, &Updatespiegel::gesendet, m_rundruf, &netz::Rundruf::senden);
    }
    if (!port || (m_rundruf && !m_rundruf->starte(udpPort, QHostAddress(QString::fromLatin1(kGruppe))))) {
        stoppe();
        return false;
    }
    m_ich.port = port;
    m_ich.zustand = Spiegelmeldung::Zustand::Da;
    liesAblage();
    m_takt.start(m_zeiten.takt);
    frage();
    return true;
}

void Updatespiegel::stoppe()
{
    if (!aktiv())
        return;
    if (m_takt.isActive() && m_ich.zustand != Spiegelmeldung::Zustand::Neustart) {
        m_ich.zustand = Spiegelmeldung::Zustand::Ende;
        melde();
    }
    m_takt.stop();
    m_antwort.stop();
    m_thread.quit();
    m_thread.wait();
    m_auslieferung = nullptr;
    delete m_rundruf;
    m_rundruf = nullptr;
    m_nachbarn.clear();
    m_ich.laedt.clear();
}

void Updatespiegel::liesAblage()
{
    m_pakete.clear();
    // Reste abgebrochener Downloads. Frische gehören vielleicht einem zweiten Programm oder dem Installer.
    const auto reste = QDir(m_ordner).entryInfoList({QStringLiteral("tanzturnier-update-*")}, QDir::Dirs);
    for (const QFileInfo &r : reste)
        if (r.lastModified().daysTo(QDateTime::currentDateTime()) > 1)
            QDir(r.absoluteFilePath()).removeRecursively();
    for (const QString &system : updateSysteme()) {
        const QString ordner = m_ordner + QLatin1Char('/') + system + QLatin1Char('/');
        const QStringList verzeichnisse = QDir(ordner).entryList({QStringLiteral("*.json")}, QDir::Files);
        for (const QString &name : verzeichnisse) {
            QFile v(ordner + name);
            if (!v.open(QIODevice::ReadOnly))
                continue;
            const Updateauskunft r =
                Updatedienst::lies(v.readAll(), Updatedienst::verzeichnisUrl(system), system, QStringLiteral("0"), m_schluessel);
            const Updateangebot &a = r.angebot;
            // Nur die Größe: Alles zu lesen dauerte auf alten Rechnern lange. Die Prüfsumme rechnet, wer das Paket holt.
            if (r.art == Updateauskunft::Art::Neu && name == verzeichnisVon(a.version)
                && QFileInfo(ordner + a.url.fileName()).size() == a.groesse)
                m_pakete[system].append({a.version, a.url.fileName(), a.huelle, a.sha256});
        }
        raeumeAuf(system);
    }
    gibBestandWeiter();
}

const Updatespiegel::Paket *Updatespiegel::paket(const QString &system, const QString &version) const
{
    const auto i = m_pakete.constFind(system);
    if (aktiv() && i != m_pakete.constEnd())
        for (const Paket &p : *i)
            if (p.version == version)
                return &p;
    return nullptr;
}

// Sortiert und behält die neueste Version, die dieses Programms und `dazu`.
void Updatespiegel::raeumeAuf(const QString &system, const QString &dazu)
{
    QList<Paket> &l = m_pakete[system];
    std::sort(l.begin(), l.end(), [](const Paket &a, const Paket &b) { return neuereVersion(a.version, b.version); });
    const QString neueste = l.isEmpty() ? QString() : l.first().version, eigene = QCoreApplication::applicationVersion();
    l.removeIf([&](const Paket &p) { return p.version != neueste && p.version != eigene && p.version != dazu; });
    QStringList bleibt;
    for (const Paket &p : std::as_const(l))
        bleibt << p.datei << verzeichnisVon(p.version);
    // Was sich nicht löschen lässt (Windows, wird gerade ausgeliefert), geht beim nächsten Mal.
    const QDir ordner(m_ordner + QLatin1Char('/') + system);
    const QStringList alle = ordner.exists() ? ordner.entryList(QDir::Files) : QStringList();
    for (const QString &d : alle)
        if (!bleibt.contains(d))
            QFile::remove(ordner.filePath(d));
    if (l.isEmpty())
        m_pakete.remove(system);
}

void Updatespiegel::gibBestandWeiter()
{
    m_ich.pakete.clear();
    QHash<QByteArray, Auslieferung::Datei> b;
    for (auto i = m_pakete.cbegin(); i != m_pakete.cend(); ++i) {
        const QString pfad = QLatin1Char('/') + i.key() + QLatin1Char('/');
        b.insert((pfad + kVerzeichnis).toLatin1(), {i.key(), i->first().version, {}, i->first().huelle, {}});
        for (const Paket &p : *i) {
            m_ich.pakete[i.key()].append(p.version);
            b.insert((pfad + verzeichnisVon(p.version)).toLatin1(), {i.key(), p.version, {}, p.huelle, {}});
            b.insert((pfad + p.datei).toLatin1(), {i.key(), p.version, m_ordner + pfad + p.datei, {}, p.sha256});
        }
    }
    if (m_auslieferung)
        QMetaObject::invokeMethod(m_auslieferung, [a = m_auslieferung, b] { a->setzeBestand(b); }, Qt::QueuedConnection);
}

bool Updatespiegel::nimmAuf(const Updateangebot &a, const QString &paket)
{
    if (!aktiv() || a.huelle.isEmpty() || !updateSysteme().contains(a.system))
        return false;
    if (hat(a.system, a.version))
        return true;
    const QString ordner = m_ordner + QLatin1Char('/') + a.system, name = a.url.fileName(), ziel = ordner + QLatin1Char('/') + name;
    if (!QDir().mkpath(ordner))
        return false;
    // Erst das Paket, dann das Verzeichnis: Ein Abbruch dazwischen hinterlässt keine falsche Zusage.
    QFile::remove(ziel);
    std::error_code fehler;
    std::filesystem::create_hard_link(QFileInfo(paket).filesystemAbsoluteFilePath(), QFileInfo(ziel).filesystemAbsoluteFilePath(), fehler);
    if (fehler && !QFile::copy(paket, ziel))
        return false;
    QSaveFile v(ordner + QLatin1Char('/') + verzeichnisVon(a.version));
    if (!v.open(QIODevice::WriteOnly) || v.write(a.huelle) != a.huelle.size() || !v.commit())
        return false;
    m_pakete[a.system].append({a.version, name, a.huelle, a.sha256});
    raeumeAuf(a.system, a.version);
    m_ich.laedt.remove(a.system); // in einer Meldung: fertig geladen und abholbereit
    gibBestandWeiter();
    melde();
    return true;
}

void Updatespiegel::verwirf(const QString &system, const QString &version)
{
    if (!hat(system, version))
        return;
    qWarning("Update-Ablage: Paket für %s ist beschädigt und wird verworfen", qPrintable(system));
    m_pakete[system].removeIf([&](const Paket &p) { return p.version == version; });
    raeumeAuf(system);
    gibBestandWeiter();
    melde();
}

bool Updatespiegel::hat(const QString &system, const QString &version) const
{
    return paket(system, version) != nullptr;
}

std::optional<Updatespiegel::Datei> Updatespiegel::datei(const QString &system, const QString &hoechstens) const
{
    if (aktiv())
        for (const Paket &p : m_pakete.value(system)) // die neueste zuerst
            if (!neuereVersion(p.version, hoechstens))
                return Datei{p.version, m_ordner + QLatin1Char('/') + system + QLatin1Char('/') + p.datei, p.sha256};
    return {};
}

QString Updatespiegel::neueste(const QString &system) const
{
    const auto i = m_pakete.constFind(system);
    return aktiv() && i != m_pakete.constEnd() ? i->first().version : QString();
}

QList<Updatespiegel::Quelle> Updatespiegel::quellen(const Updateangebot &a) const
{
    QList<Quelle> r;
    const auto url = [&a](const QString &adresse, quint16 port) {
        return QUrl(QStringLiteral("http://%1:%2/%3/%4").arg(adresse).arg(port).arg(a.system, a.url.fileName()));
    };
    for (const Nachbar &n : m_nachbarn)
        if (n.meldung.zustand == Spiegelmeldung::Zustand::Da && n.meldung.pakete.value(a.system).contains(a.version))
            r.append({n.meldung.rechner, url(n.adresse, n.meldung.port)});
    std::shuffle(r.begin(), r.end(), *QRandomGenerator::global());
    if (hat(a.system, a.version))
        r.prepend({m_ich.rechner, url(QStringLiteral("127.0.0.1"), m_ich.port)});
    return r;
}

QList<QUrl> Updatespiegel::verzeichnisse(const QString &system, const QString &installiert) const
{
    QList<const Nachbar *> r;
    for (const Nachbar &n : m_nachbarn)
        if (n.meldung.zustand == Spiegelmeldung::Zustand::Da && neuereVersion(n.meldung.pakete.value(system).value(0), installiert))
            r.append(&n);
    std::sort(r.begin(), r.end(), [&system](const Nachbar *a, const Nachbar *b) {
        return neuereVersion(a->meldung.pakete.value(system).value(0), b->meldung.pakete.value(system).value(0));
    });
    QList<QUrl> u;
    for (const Nachbar *n : std::as_const(r))
        u.append(QUrl(QStringLiteral("http://%1:%2/%3/%4").arg(n->adresse).arg(n->meldung.port).arg(system, kVerzeichnis)));
    return u;
}

QList<QUrl> Updatespiegel::verzeichnisseFuer(const QString &system, const QString &version) const
{
    const auto url = [&](const QString &adresse, quint16 port) {
        return QUrl(QStringLiteral("http://%1:%2/%3/%4").arg(adresse).arg(port).arg(system, verzeichnisVon(version)));
    };
    QList<QUrl> u;
    for (const Nachbar &n : m_nachbarn)
        if (n.meldung.zustand == Spiegelmeldung::Zustand::Da && n.meldung.pakete.value(system).contains(version))
            u.append(url(n.adresse, n.meldung.port));
    std::shuffle(u.begin(), u.end(), *QRandomGenerator::global());
    if (hat(system, version))
        u.prepend(url(QStringLiteral("127.0.0.1"), m_ich.port));
    return u;
}

void Updatespiegel::beanspruche(const QString &system, const QString &version, int prozent)
{
    const auto i = m_ich.laedt.constFind(system);
    // Fortschritt geht mit dem Takt hinaus, Anmeldung und Beginn sofort.
    const bool sofort = i == m_ich.laedt.constEnd() || i->version != version || (i->prozent < 0) != (prozent < 0);
    m_ich.laedt.insert(system, {version, prozent});
    if (sofort)
        melde();
}

void Updatespiegel::gibFrei(const QString &system)
{
    if (m_ich.laedt.remove(system))
        melde();
}

std::optional<int> Updatespiegel::andererLaedt(const QString &system, const QString &version) const
{
    std::optional<int> r;
    const bool angemeldet = m_ich.laedt.contains(system);
    for (const Nachbar &n : m_nachbarn) {
        if (n.meldung.zustand == Spiegelmeldung::Zustand::Neustart) {
            if (n.meldung.pakete.value(system).contains(version))
                r = std::max(r.value_or(-1), -1);
            continue;
        }
        const auto l = n.meldung.laedt.constFind(system);
        if (l == n.meldung.laedt.constEnd() || l->version != version || m_uhr.elapsed() - n.bewegt.value(system) > m_zeiten.stillstand)
            continue;
        if (l->prozent >= 0 || !angemeldet || n.meldung.rechner < m_ich.rechner)
            r = std::max(r.value_or(-1), l->prozent);
    }
    return r;
}

void Updatespiegel::meldeNeustart()
{
    if (!aktiv())
        return;
    m_ich.zustand = Spiegelmeldung::Zustand::Neustart;
    m_ich.laedt.clear();
    melde();
    melde(); // UDP kann verloren gehen, und danach kommt nichts mehr
}

void Updatespiegel::frage() { melde(true); }

void Updatespiegel::melde(bool frage)
{
    if (!aktiv())
        return;
    m_ich.frage = frage;
    m_gemeldet = m_uhr.elapsed();
    emit gesendet(m_ich.kodiere());
}

void Updatespiegel::takt()
{
    const qint64 jetzt = m_uhr.elapsed();
    m_nachbarn.removeIf([&](const auto &i) {
        const bool neustart = i.value().meldung.zustand == Spiegelmeldung::Zustand::Neustart;
        return jetzt - i.value().gehoert > (neustart ? m_zeiten.neustart : m_zeiten.verschollen);
    });
    if (!m_ich.laedt.isEmpty() || jetzt - m_gemeldet >= m_zeiten.meldung)
        melde();
}

void Updatespiegel::empfange(const QByteArray &daten, const QString &adresse)
{
    const auto m = Spiegelmeldung::dekodiere(daten);
    if (!aktiv() || !m || m->rechner == m_ich.rechner)
        return;
    if (m->zustand == Spiegelmeldung::Zustand::Ende) {
        m_nachbarn.remove(m->rechner);
        return;
    }
    const bool neu = !m_nachbarn.contains(m->rechner);
    if (neu && m_nachbarn.size() >= kNachbarnMax)
        return;
    Nachbar &n = m_nachbarn[m->rechner];
    const qint64 jetzt = m_uhr.elapsed();
    for (auto i = m->laedt.begin(); i != m->laedt.end(); ++i)
        if (!n.meldung.laedt.contains(i.key()) || n.meldung.laedt.value(i.key()) != i.value())
            n.bewegt.insert(i.key(), jetzt);
    n.meldung = *m;
    n.adresse = adresse;
    n.gehoert = jetzt;
    // Verzögert und gebündelt, damit nicht alle im selben Augenblick antworten.
    if ((neu || m->frage) && !m_antwort.isActive())
        m_antwort.start(QRandomGenerator::global()->bounded(50, 400));
}

} // namespace tz
