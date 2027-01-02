#include "assistent/mcpserver.h"

#include <QJsonDocument>
#include <QPointer>

namespace tz::assistent {

namespace {

constexpr char kMeta[] = "_meta";
constexpr char kMetaFassung[] = "io.modelcontextprotocol/protocolVersion";
constexpr char kMetaClient[] = "io.modelcontextprotocol/clientInfo";
constexpr char kMetaFaehig[] = "io.modelcontextprotocol/clientCapabilities";
constexpr char kMetaServer[] = "io.modelcontextprotocol/serverInfo";
constexpr char kMetaAbo[] = "io.modelcontextprotocol/subscriptionId";
constexpr qsizetype kAnfragenHoechstens = 32, kAbosHoechstens = 8;

// JSON-RPC
constexpr int kKeinJson = -32700, kUngueltig = -32600, kMethodeFehlt = -32601, kFalscheWerte = -32602, kFassungFehlt = -32022;

const QStringList &alteFassungen()
{
    static const QStringList f = {QStringLiteral("2025-11-25"), QStringLiteral("2025-06-18")};
    return f;
}

// Zahl und Text sind verschiedene IDs: 1 ist nicht "1".
QString schluessel(const QJsonValue &id)
{
    return id.isString() ? QLatin1Char('s') + id.toString() : QLatin1Char('n') + QString::number(id.toDouble(), 'g', 17);
}

} // namespace

McpServer::McpServer(QString version, QString anleitung, Liste liste, Aufruf aufruf, QObject *eltern)
    : QObject(eltern), m_version(std::move(version)), m_anleitung(std::move(anleitung)), m_liste(std::move(liste)), m_aufruf(std::move(aufruf))
{
}

QJsonObject McpServer::textergebnis(const QString &text, bool fehler)
{
    return {{"content", QJsonArray{QJsonObject{{"type", "text"}, {"text", text}}}}, {"isError", fehler}};
}

void McpServer::schicke(const QJsonObject &o) { emit sende(QJsonDocument(o).toJson(QJsonDocument::Compact)); }

void McpServer::fehler(const QJsonValue &id, int code, const QString &text, const QJsonObject &daten)
{
    QJsonObject f{{"code", code}, {"message", text}};
    if (!daten.isEmpty())
        f["data"] = daten;
    schicke({{"jsonrpc", "2.0"}, {"id", id}, {"error", f}});
}

QJsonObject McpServer::serverInfo() const
{
    return {{"name", "tanzturnier"}, {"title", "Tanzturnier"}, {"version", m_version}};
}

QJsonObject McpServer::faehigkeiten() const { return {{"tools", QJsonObject{{"listChanged", true}}}}; }

void McpServer::antworte(const QJsonValue &id, QJsonObject ergebnis, bool neu)
{
    if (neu) {
        ergebnis["resultType"] = "complete";
        QJsonObject meta = ergebnis[kMeta].toObject();
        meta[kMetaServer] = serverInfo();
        ergebnis[kMeta] = meta;
    }
    schicke({{"jsonrpc", "2.0"}, {"id", id}, {"result", ergebnis}});
}

void McpServer::merkeClient(const QJsonObject &info)
{
    QString n = info["title"].toString();
    if (n.isEmpty())
        n = info["name"].toString();
    // Steht in einer Rückfrage am Bildschirm: kein Umbruch, keine Steuer- oder Richtungszeichen.
    QString sauber;
    for (const QChar c : n.left(200))
        if (c.isPrint())
            sauber += c;
    if (sauber = sauber.simplified().left(40); !sauber.isEmpty())
        m_client = sauber;
}

void McpServer::meldeZuLang()
{
    fehler(QJsonValue::Null, kUngueltig, QStringLiteral("Nachricht zu lang, höchstens %1 Bytes.").arg(kHoechstlaenge));
}

void McpServer::nimm(const QByteArray &zeile)
{
    if (zeile.trimmed().isEmpty())
        return;
    if (zeile.size() > kHoechstlaenge)
        return meldeZuLang();
    QJsonParseError p;
    const QJsonDocument d = QJsonDocument::fromJson(zeile, &p);
    if (p.error != QJsonParseError::NoError)
        return fehler(QJsonValue::Null, kKeinJson, QStringLiteral("Kein gültiges JSON."));
    const QJsonObject o = d.object();
    const QJsonValue id = o["id"];
    const bool idGueltig = id.isString() || id.isDouble();
    if (!d.isObject() || o["jsonrpc"].toString() != QLatin1String("2.0"))
        return fehler(idGueltig ? id : QJsonValue(QJsonValue::Null), kUngueltig, QStringLiteral("Keine JSON-RPC-2.0-Nachricht."));
    if (!o.contains("method")) // Antworten erwartet dieser Server nie
        return;
    const QString methode = o["method"].toString();
    const QJsonObject params = o["params"].toObject();
    if (!o.contains("id"))
        return mitteilung(methode, params);
    if (!idGueltig || methode.isEmpty() || (o.contains("params") && !o["params"].isObject()))
        return fehler(idGueltig ? id : QJsonValue(QJsonValue::Null), kUngueltig, QStringLiteral("Ungültige Anfrage."));
    anfrage(id, methode, params);
}

void McpServer::mitteilung(const QString &methode, const QJsonObject &params)
{
    if (methode != QLatin1String("notifications/cancelled"))
        return;
    const QJsonValue id = params["requestId"];
    m_offen.remove(schluessel(id));
    m_abos.removeIf([&id](const QJsonValue &a) { return schluessel(a) == schluessel(id); });
}

namespace {

QString listenfehler(const QJsonObject &params)
{
    return params.contains("cursor") ? QStringLiteral("Unbekannter cursor; die Liste kommt in einem Stück.") : QString();
}

QString aufruffehler(const QJsonObject &params)
{
    const bool gut = params["name"].isString() && (!params.contains("arguments") || params["arguments"].isObject());
    return gut ? QString() : QStringLiteral("name (Text) und arguments (Objekt) erwartet.");
}

} // namespace

// Passt die Fassung der Anfrage? Sonst ist der Fehler schon beantwortet.
bool McpServer::pruefeFassung(const QJsonValue &id, const QJsonObject &meta)
{
    if (!meta.contains(kMetaFassung)) {
        if (!m_alt)
            fehler(id, kFalscheWerte,
                   QStringLiteral("_meta.%1 fehlt. Unterstützt: %2, mit initialize auch %3.")
                       .arg(QLatin1String(kMetaFassung), QLatin1String(kFassung), alteFassungen().join(QStringLiteral(", "))));
        return m_alt;
    }
    if (const QString f = meta[kMetaFassung].toString(); f != QLatin1String(kFassung)) {
        fehler(id, kFassungFehlt, QStringLiteral("Unsupported protocol version"),
               {{"supported", QJsonArray{QLatin1String(kFassung)}}, {"requested", f}});
        return false;
    }
    if (!meta[kMetaFaehig].isObject()) {
        fehler(id, kFalscheWerte, QStringLiteral("_meta.%1 fehlt.").arg(QLatin1String(kMetaFaehig)));
        return false;
    }
    merkeClient(meta[kMetaClient].toObject());
    return true;
}

void McpServer::abonniere(const QJsonValue &id, const QJsonObject &params)
{
    const bool liste = params["notifications"].toObject()["toolsListChanged"].toBool();
    if (m_abos.size() >= kAbosHoechstens)
        return fehler(id, kUngueltig, QStringLiteral("Zu viele Abonnements."));
    QJsonObject zugesagt;
    if (liste)
        zugesagt["toolsListChanged"] = true;
    schicke({{"jsonrpc", "2.0"},
             {"method", "notifications/subscriptions/acknowledged"},
             {"params", QJsonObject{{kMeta, QJsonObject{{kMetaAbo, id}}}, {"notifications", zugesagt}}}});
    if (liste)
        m_abos << id;
    else // nichts zu melden: gleich ordentlich beenden
        antworte(id, {{kMeta, QJsonObject{{kMetaAbo, id}}}}, true);
}

void McpServer::fuehreEin(const QJsonValue &id, const QJsonObject &params)
{
    m_alt = true;
    merkeClient(params["clientInfo"].toObject());
    const QString gewuenscht = params["protocolVersion"].toString();
    antworte(id,
             {{"protocolVersion", alteFassungen().contains(gewuenscht) ? gewuenscht : alteFassungen().first()},
              {"capabilities", faehigkeiten()},
              {"serverInfo", serverInfo()},
              {"instructions", m_anleitung}},
             false);
}

// Anfragen ohne Rückfrage beim Programm; false: eine andere Anfrage.
bool McpServer::beantworteSofort(const QJsonValue &id, const QString &methode, bool neu)
{
    if (neu && methode == QLatin1String("server/discover")) {
        antworte(id,
                        {{"supportedVersions", QJsonArray{QLatin1String(kFassung)}},
                         {"capabilities", faehigkeiten()},
                         {"instructions", m_anleitung},
                         {"ttlMs", 3600000},
                         {"cacheScope", "private"}},
                        true);
        return true;
    }
    if (!neu && methode == QLatin1String("ping")) {
        antworte(id, {}, false);
        return true;
    }
    return false;
}

bool McpServer::vergeben(const QString &k) const
{
    return m_offen.contains(k) || std::any_of(m_abos.cbegin(), m_abos.cend(), [&k](const QJsonValue &a) { return schluessel(a) == k; });
}

void McpServer::anfrage(const QJsonValue &id, const QString &methode, const QJsonObject &params)
{
    const QJsonObject meta = params[kMeta].toObject();
    const bool neu = meta.contains(kMetaFassung);
    if (methode == QLatin1String("initialize") && !neu)
        return fuehreEin(id, params);
    if (!pruefeFassung(id, meta))
        return;

    if (beantworteSofort(id, methode, neu))
        return;

    const QString k = schluessel(id);
    if (vergeben(k))
        return fehler(id, kUngueltig, QStringLiteral("Diese id gehört zu einer laufenden Anfrage."));

    if (neu && methode == QLatin1String("subscriptions/listen"))
        return abonniere(id, params);
    const bool liste = methode == QLatin1String("tools/list");
    if (!liste && methode != QLatin1String("tools/call"))
        return fehler(id, kMethodeFehlt, QStringLiteral("Unbekannte Methode."));
    if (const QString f = liste ? listenfehler(params) : aufruffehler(params); !f.isEmpty())
        return fehler(id, kFalscheWerte, f);
    if (m_offen.size() >= kAnfragenHoechstens)
        return fehler(id, kUngueltig, QStringLiteral("Zu viele Anfragen gleichzeitig."));

    m_offen.insert(k);
    const QPointer<McpServer> da(this);
    // true = noch erwartet; nach dem Abbruch darf nichts mehr kommen.
    const auto erwartet = [da, k] { return da && da->m_offen.remove(k); };
    if (liste) {
        m_liste([=, this](const QJsonArray &werkzeuge) {
            if (!erwartet())
                return;
            QJsonObject e{{"tools", werkzeuge}};
            if (neu) { // ändert sich mit jeder Freigabe, also nicht zwischenspeichern
                e["ttlMs"] = 0;
                e["cacheScope"] = "private";
            }
            antworte(id, e, neu);
        });
        return;
    }
    const QString name = params["name"].toString();
    m_aufruf(name, params["arguments"].toObject(), [=, this](const Antwort &a) {
        if (!erwartet())
            return;
        if (a.unbekannt)
            fehler(id, kFalscheWerte, QStringLiteral("Unknown tool: %1").arg(name.left(128)));
        else
            antworte(id, a.ergebnis, neu);
    });
}

void McpServer::werkzeugeGeaendert()
{
    const QString m = QStringLiteral("notifications/tools/list_changed");
    if (m_alt)
        schicke({{"jsonrpc", "2.0"}, {"method", m}});
    for (const QJsonValue &a : std::as_const(m_abos))
        schicke({{"jsonrpc", "2.0"}, {"method", m}, {"params", QJsonObject{{kMeta, QJsonObject{{kMetaAbo, a}}}}}});
}

} // namespace tz::assistent
