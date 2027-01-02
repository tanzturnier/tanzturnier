#include "assistent/zugang.h"

#include "assistent/mcpserver.h"
#include "assistent/ort.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QTimer>
#include <QUuid>

namespace tz::assistent {

namespace {

constexpr int kHalloFristMs = 5000;

qint64 uhrMs()
{
    static const QElapsedTimer u = [] {
        QElapsedTimer t;
        t.start();
        return t;
    }();
    return u.elapsed();
}

} // namespace

void Zeilensammler::nimm(const QByteArray &daten, const std::function<void(const QByteArray &)> &zeile, const std::function<void()> &zuLang)
{
    qsizetype ab = 0;
    while (ab < daten.size()) {
        const qsizetype ende = daten.indexOf('\n', ab);
        const qsizetype n = (ende < 0 ? daten.size() : ende) - ab;
        if (!m_verwirft && m_puffer.size() + n > m_hoechstens) {
            m_verwirft = true;
            m_puffer.clear();
            zuLang();
        }
        if (!m_verwirft)
            m_puffer += QByteArrayView(daten).sliced(ab, n);
        if (ende < 0)
            return;
        ab = ende + 1;
        if (std::exchange(m_verwirft, false))
            continue;
        const QByteArray fertig = std::exchange(m_puffer, {});
        zeile(fertig);
    }
}

Zugang::Zugang(QObject *eltern) : QObject(eltern) {}
Zugang::~Zugang()
{
    // Nichts mehr melden: Beim Abbau des Hauptfensters ist die Statuszeile schon gelöscht,
    // und wer zuhört, griffe ins Leere (Absturz beim Beenden mit verbundenem KI-Programm).
    blockSignals(true);
    beende();
}

bool Zugang::starte(QString *fehler)
{
    if (m_server)
        return true;
    // Läuft schon ein zweites Tanzturnier mit Zugang? Vor dem Lauschen fragen: Unter Unix
    // ersetzte listen() mit UserAccessOption dessen Sockel ohne Fehler.
    const QString name = sockelname();
    {
        QLocalSocket probe;
        probe.connectToServer(name);
        if (probe.waitForConnected(300)) {
            if (fehler)
                *fehler = QCoreApplication::translate("Zugang", "Ein zweites Tanzturnier auf diesem Rechner ist schon für den KI-Assistenten geöffnet.");
            return false;
        }
    }
    QLocalServer::removeServer(name); // Rest eines abgestürzten Programms
    auto s = std::make_unique<QLocalServer>();
    s->setSocketOptions(QLocalServer::UserAccessOption);
    s->setMaxPendingConnections(kVerbindungenHoechstens);
    if (!s->listen(name)) {
        if (fehler)
            *fehler = s->errorString();
        return false;
    }
    connect(s.get(), &QLocalServer::newConnection, this, &Zugang::neueVerbindung);
    m_server = std::move(s);
    m_gesperrt = false;
    return true;
}

void Zugang::beende()
{
    m_marken.clear();
    m_aufrufe.clear();
    m_server.reset();
    auto alte = std::exchange(m_verbindungen, {});
    for (const auto &v : alte) {
        v->sockel->disconnect(this);
        v->sockel->disconnectFromServer();
        v->sockel->deleteLater();
    }
    if (!alte.empty())
        emit geaendert();
}

void Zugang::neueVerbindung()
{
    while (m_server && m_server->hasPendingConnections()) {
        QLocalSocket *s = m_server->nextPendingConnection();
        if (static_cast<int>(m_verbindungen.size()) >= kVerbindungenHoechstens) {
            s->abort();
            s->deleteLater();
            continue;
        }
        s->setParent(this);
        s->setReadBufferSize(2 * kHoechstlaenge);
        const int nr = ++m_nr;
        m_verbindungen.push_back(std::make_unique<Verbindung>(Verbindung{nr, s, Zeilensammler(2 * kHoechstlaenge), Zustand::Neu, {}, {}}));
        connect(s, &QLocalSocket::disconnected, this, [this, nr] { vergiss(nr); });
        const auto lies = [this, nr, s] {
            const QPointer<QLocalSocket> da(s);
            QList<QByteArray> zeilen;
            bool zuLang = false;
            if (Verbindung *v = finde(nr))
                v->sammler.nimm(s->readAll(), [&zeilen](const QByteArray &z) { zeilen << z; }, [&zuLang] { zuLang = true; });
            for (const QByteArray &z : std::as_const(zeilen)) {
                Verbindung *v = finde(nr); // eine Zeile kann die Verbindung beenden
                if (!v)
                    return;
                nimm(*v, z);
            }
            if (zuLang && da) // die Brücke schickt so etwas nie
                da->abort();
        };
        connect(s, &QLocalSocket::readyRead, this, lies);
        QTimer::singleShot(kHalloFristMs, s, [this, nr] {
            if (const Verbindung *v = finde(nr); v && v->zustand == Zustand::Neu)
                v->sockel->abort();
        });
        if (s->bytesAvailable())
            lies();
    }
}

Zugang::Verbindung *Zugang::finde(int nr)
{
    for (const auto &v : m_verbindungen)
        if (v->nr == nr)
            return v.get();
    return nullptr;
}

void Zugang::vergiss(int nr)
{
    for (auto it = m_verbindungen.begin(); it != m_verbindungen.end(); ++it)
        if ((*it)->nr == nr) {
            (*it)->sockel->deleteLater();
            m_verbindungen.erase(it);
            emit geaendert();
            return;
        }
}

void Zugang::sende(QLocalSocket *s, const QJsonObject &o)
{
    s->write(QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n');
}

void Zugang::sendeStand(Verbindung &v, const QString &marke)
{
    QJsonObject o{{"m", "stand"}, {"protokoll", kZwischenprotokoll}};
    o["zustand"] = v.zustand == Zustand::Verbunden ? "verbunden" : v.zustand == Zustand::Wartet ? "wartet" : "abgelehnt";
    if (v.zustand == Zustand::Verbunden)
        o["werkzeuge"] = werkzeuge ? werkzeuge() : QJsonArray();
    if (!marke.isEmpty())
        o["marke"] = marke;
    sende(v.sockel, o);
}

bool Zugang::zuViele()
{
    const qint64 jetzt = uhrMs();
    m_aufrufe.removeIf([jetzt](qint64 t) { return jetzt - t >= 60000; });
    if (m_aufrufe.size() >= kAufrufeJeMinute)
        return true;
    m_aufrufe << jetzt;
    return false;
}

void Zugang::begruesse(Verbindung &v, const QJsonObject &o)
{
    if (v.zustand != Zustand::Neu)
        return;
    if (o["protokoll"].toInt() != kZwischenprotokoll) {
        sende(v.sockel, {{"m", "stand"}, {"protokoll", kZwischenprotokoll}, {"zustand", "veraltet"}});
        v.sockel->disconnectFromServer();
        return;
    }
    // Der Name steht gleich in einer Rückfrage: ohne Zeichen, die umbrechen, Text umdrehen oder ihn beenden.
    v.name = o["client"].toString().left(200);
    v.name.removeIf([](QChar c) { return !c.isPrint() || QStringLiteral("<>()[]{}&\"„“”‚‘«»").contains(c); });
    v.name = v.name.simplified().left(40);
    const QString marke = o["marke"].toString();
    v.zustand = !marke.isEmpty() && m_marken.contains(marke) ? Zustand::Verbunden : m_gesperrt ? Zustand::Abgelehnt : Zustand::Wartet;
    sendeStand(v);
    emit geaendert();
}

void Zugang::nimm(Verbindung &v, const QByteArray &zeile)
{
    const QJsonObject o = QJsonDocument::fromJson(zeile).object();
    const QString art = o["m"].toString();
    if (art == QLatin1String("hallo"))
        return begruesse(v, o);
    if (art == QLatin1String("abbruch")) {
        v.offen.remove(o["id"].toString());
        return;
    }
    if (art != QLatin1String("aufruf"))
        return;
    const QString id = o["id"].toString();
    const auto antworte = [s = QPointer<QLocalSocket>(v.sockel), id](const Ergebnis &e) {
        if (!s)
            return;
        QJsonObject a{{"m", "antwort"}, {"id", id}};
        if (e.unbekannt)
            a["unbekannt"] = true;
        else
            a["ergebnis"] = e.ergebnis;
        sende(s, a);
    };
    if (v.zustand != Zustand::Verbunden || !rufe)
        return antworte({{}, true});
    if (zuViele())
        return antworte({McpServer::textergebnis(QStringLiteral("Zu viele Aufrufe, höchstens %1 je Minute. Bitte kurz warten.").arg(kAufrufeJeMinute), true)});
    v.offen.insert(id);
    rufe(o["name"].toString(), o["eingabe"].toObject(), [this, nr = v.nr, id, antworte, da = QPointer<Zugang>(this)](const Ergebnis &e) {
        if (!da)
            return;
        if (Verbindung *w = finde(nr); w && w->offen.remove(id) && w->zustand == Zustand::Verbunden)
            antworte(e);
    });
}

QList<Zugang::Anfrage> Zugang::anfragen() const
{
    QList<Anfrage> a;
    for (const auto &v : m_verbindungen)
        if (v->zustand == Zustand::Wartet)
            a << Anfrage{v->nr, v->name};
    return a;
}

QStringList Zugang::verbundene() const
{
    QStringList n;
    for (const auto &v : m_verbindungen)
        if (v->zustand == Zustand::Verbunden)
            n << v->name;
    return n;
}

void Zugang::lasseZu(int nr)
{
    Verbindung *v = finde(nr);
    if (!v || v->zustand != Zustand::Wartet)
        return;
    v->zustand = Zustand::Verbunden;
    const QString marke = QUuid::createUuid().toString(QUuid::WithoutBraces); // damit eine kurze Unterbrechung nicht neu fragt
    m_marken.insert(marke);
    sendeStand(*v, marke);
    emit geaendert();
}

void Zugang::lehneAb(int nr)
{
    m_gesperrt = true;
    if (!finde(nr))
        return;
    for (const auto &v : m_verbindungen)
        if (v->zustand == Zustand::Wartet) {
            v->zustand = Zustand::Abgelehnt;
            sendeStand(*v);
        }
    emit geaendert();
}

void Zugang::trenneAlle()
{
    m_gesperrt = true;
    m_marken.clear();
    for (const auto &v : m_verbindungen) {
        v->offen.clear();
        v->zustand = Zustand::Abgelehnt;
        sendeStand(*v);
    }
    emit geaendert();
}

void Zugang::erlaubeWieder()
{
    m_gesperrt = false;
    for (const auto &v : m_verbindungen)
        if (v->zustand == Zustand::Abgelehnt) {
            v->zustand = Zustand::Wartet;
            sendeStand(*v);
        }
    emit geaendert();
}

void Zugang::werkzeugeGeaendert()
{
    for (const auto &v : m_verbindungen)
        if (v->zustand == Zustand::Verbunden)
            sendeStand(*v);
}

} // namespace tz::assistent
