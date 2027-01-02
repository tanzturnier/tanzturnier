#include "heatdrawattrappe.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QUuid>

namespace tz {

namespace {

constexpr qsizetype kHoechstens = 2'097'152;
constexpr int kFristTage = 7;

QString schemaName(const QString &pfad)
{
    if (pfad.endsWith(QLatin1String("/schedule")))
        return QStringLiteral("Schedule");
    if (pfad.endsWith(QLatin1String("/result")))
        return QStringLiteral("Result");
    if (pfad.contains(QLatin1String("/rounds/")))
        return QStringLiteral("Round");
    return pfad.contains(QLatin1String("/competitions/")) ? QStringLiteral("Competition") : QStringLiteral("Event");
}

QString veranstaltung(const QString &pfad) { return pfad.section(u'/', 0, 2); } // „/events/<id>“
QString turnier(const QString &pfad) { return pfad.section(u'/', 0, 4); }

QSet<QString> kennungen(const QJsonArray &a, const char *feld)
{
    QSet<QString> s;
    for (const auto &x : a)
        s.insert(x.toObject()[QLatin1String(feld)].toString());
    return s;
}

// Regeln, die das Schema nicht ausdrückt.
QString inhaltsfehler(const QString &art, const QJsonObject &o)
{
    const QJsonArray entries = o["entries"].toArray();
    if (art != QLatin1String("Schedule") && art != QLatin1String("Event") && kennungen(entries, "entryId").size() != entries.size())
        return QStringLiteral("/entries: doppelt");
    for (const auto &x : entries) {
        const QJsonObject e = x.toObject();
        const auto personen = e["persons"].toArray().size();
        if (art == QLatin1String("Competition") && ((e["kind"] == QLatin1String("couple") && personen != 2) || (e["kind"] == QLatin1String("single") && personen != 1)))
            return QStringLiteral("/entries/persons");
        if (e.contains("rankTo") && e["rankTo"].toInt() <= e["rank"].toInt())
            return QStringLiteral("/entries/rankTo");
        if (art == QLatin1String("Result") && e.contains("rank") == e.contains("irm"))
            return QStringLiteral("/entries/rank");
    }
    if (art == QLatin1String("Event") && o["endDate"].toString() < o["startDate"].toString())
        return QStringLiteral("/endDate");
    if (art == QLatin1String("Schedule") && kennungen(o["items"].toArray(), "itemId").size() != o["items"].toArray().size())
        return QStringLiteral("/items: doppelt");
    QSet<QString> offizielle; // im Turnier darf dieselbe Person mehrere Aufgaben haben
    for (const auto &x : o["officials"].toArray())
        offizielle.insert(x[u"officialId"].toString() + u' ' + x[u"role"].toString());
    if (offizielle.size() != o["officials"].toArray().size())
        return QStringLiteral("/officials: doppelt");
    if (art == QLatin1String("Round") && kennungen(o["dances"].toArray(), "code").size() != o["dances"].toArray().size())
        return QStringLiteral("/dances: doppelt");
    return {};
}

} // namespace

HeatdrawAttrappe::HeatdrawAttrappe(QObject *eltern)
    : QObject(eltern), m_token(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    HttpGrenzen g;
    g.rumpfBytes = 4 * kHoechstens; // die Grenze der Schnittstelle prüft die Attrappe selbst
    m_http.setzeGrenzen(g);
    for (const HttpMethode m : {HttpMethode::Get, HttpMethode::Put, HttpMethode::Delete})
        for (const char *p : {"/client", "/events/<arg>", "/events/<arg>/schedule", "/events/<arg>/competitions/<arg>",
                              "/events/<arg>/competitions/<arg>/result", "/events/<arg>/competitions/<arg>/rounds/<arg>"})
            route(QLatin1String(p), m);
}

bool HeatdrawAttrappe::oeffne(quint16 port) { return m_http.oeffne(QHostAddress::LocalHost, port); }

void HeatdrawAttrappe::route(const QString &pfad, HttpMethode m)
{
    const QString ganz = QStringLiteral("/v1") + pfad;
    const auto setze = [pfad](const QStringList &werte) {
        QString p = pfad;
        for (const QString &w : werte)
            p.replace(p.indexOf(QLatin1String("<arg>")), 5, w);
        return p;
    };
    switch (pfad.count(QLatin1String("<arg>"))) {
    case 0: m_http.route(ganz, m, [this, setze](const HttpAnfrage &a) { return beantworte(setze({}), a); }); break;
    case 1: m_http.route(ganz, m, [this, setze](const QString &x, const HttpAnfrage &a) { return beantworte(setze({x}), a); }); break;
    case 2:
        m_http.route(ganz, m, [this, setze](const QString &x, const QString &y, const HttpAnfrage &a) { return beantworte(setze({x, y}), a); });
        break;
    default:
        m_http.route(ganz, m, [this, setze](const QString &x, const QString &y, const QString &z, const HttpAnfrage &a) {
            return beantworte(setze({x, y, z}), a);
        });
    }
}

QStringList HeatdrawAttrappe::pfade() const
{
    QStringList l;
    for (auto it = m_dokumente.begin(); it != m_dokumente.end(); ++it)
        if (!it->zurueckgezogen)
            l << it.key().mid(veranstaltung(it.key()).size());
    return l;
}

HttpAntwort HeatdrawAttrappe::beantworte(const QString &pfad, const HttpAnfrage &a)
{
    QJsonObject inhalt;
    int status = 200;
    Fehler f = zugang(a);
    const Dokument d = m_dokumente.value(pfad);
    if (f.status == 0 && pfad == QLatin1String("/client"))
        inhalt = {{"name", "Attrappe"}, {"status", gesperrt ? "suspended" : "active"}};
    else if (f.status == 0 && a.methode() == HttpMethode::Put)
        f = schreibe(pfad, a, &inhalt, &status);
    else if (f.status == 0 && d.version == 0)
        f = {404, QStringLiteral("document_not_found"), {}, 0, 0};
    else if (f.status == 0 && a.methode() == HttpMethode::Get)
        d.zurueckgezogen ? void(f = {404, QStringLiteral("document_not_found"), {}, 0, 0}) : void(inhalt = d.inhalt);
    else if (f.status == 0) {
        status = 204;
        m_dokumente[pfad].zurueckgezogen = true;
        m_dokumente.removeIf([&](auto it) { return it.key().startsWith(pfad + u'/'); }); // Unterdokumente samt Versionen
    }
    if (f.status) {
        status = f.status;
        inhalt = {{"code", f.code}, {"message", "attrappe"}, {"requestId", "r1"}};
        if (f.aktuelle)
            inhalt["currentVersion"] = f.aktuelle;
        if (!f.stelle.isEmpty())
            inhalt["details"] = QJsonArray{QJsonObject{{"path", f.stelle}, {"code", "invalid_value"}, {"message", "attrappe"}}};
    }
    const QString methode = a.methode() == HttpMethode::Put ? QStringLiteral("PUT") : a.methode() == HttpMethode::Get ? QStringLiteral("GET") : QStringLiteral("DELETE");
    anfragen.push_back({methode, pfad, status, f.code + (f.stelle.isEmpty() ? QString() : u' ' + f.stelle), QJsonDocument::fromJson(a.body()).object()});
    emit angefragt();
    HttpAntwort antwort = status == 204 ? HttpAntwort(HttpStatus::NoContent) : HttpAntwort(inhalt, static_cast<HttpStatus>(status));
    if (f.retryAfter)
        antwort.setzeKopf("Retry-After", QByteArray::number(f.retryAfter));
    return antwort;
}

HeatdrawAttrappe::Fehler HeatdrawAttrappe::zugang(const HttpAnfrage &a)
{
    static const QRegularExpression programm(QStringLiteral("^[^/\\s][^/]*/\\S+"));
    const QString agent = QString::fromUtf8(a.value("User-Agent"));
    if (!programm.match(agent).hasMatch() || agent.size() > 200)
        return {400, QStringLiteral("user_agent_missing"), {}, 0, 0};
    if (a.value("Authorization") != "Bearer " + m_token.toUtf8())
        return {401, QStringLiteral("unauthenticated"), {}, 0, 0};
    if (!stoerungen.isEmpty()) {
        const Stoerung s = stoerungen.takeFirst();
        return {s.status, s.code, {}, 0, s.retryAfter};
    }
    return {};
}

HeatdrawAttrappe::Fehler HeatdrawAttrappe::besitz(const QString &pfad) const
{
    const QString v = veranstaltung(pfad), t = turnier(pfad);
    if (gesperrt)
        return {403, QStringLiteral("client_suspended"), {}, 0, 0};
    if (fremd.contains(v.section(u'/', -1)))
        return {403, QStringLiteral("event_owned_by_other_client"), {}, 0, 0};
    const auto da = [&](const QString &p) { return m_dokumente.contains(p) && !m_dokumente[p].zurueckgezogen; };
    if (pfad != v && !da(v))
        return {404, QStringLiteral("event_not_found"), {}, 0, 0};
    if (pfad != v && pfad != t && pfad.contains(QLatin1String("/competitions/")) && !da(t))
        return {404, QStringLiteral("competition_not_found"), {}, 0, 0};
    return {};
}

static bool andererTest(const QString &art, const HeatdrawAttrappe::Dokument &alt, const QJsonObject &neu)
{
    return art == QLatin1String("Event") && alt.version && !alt.zurueckgezogen && neu["test"].toBool() != alt.inhalt["test"].toBool();
}

HeatdrawAttrappe::Fehler HeatdrawAttrappe::schreibe(const QString &pfad, const HttpAnfrage &a, QJsonObject *antwort, int *status)
{
    static const QRegularExpression kennung(QStringLiteral("^[A-Za-z0-9._-]{1,64}$"));
    const QStringList teile = pfad.split(u'/', Qt::SkipEmptyParts);
    if (QUuid::fromString(teile.value(1)).isNull())
        return {400, QStringLiteral("bad_request"), QStringLiteral("eventId"), 0, 0};
    for (const QString &x : teile)
        if (!kennung.match(x).hasMatch())
            return {400, QStringLiteral("bad_request"), x, 0, 0};
    if (!a.value("Content-Type").startsWith("application/json"))
        return {415, QStringLiteral("unsupported_media_type"), {}, 0, 0};
    if (a.body().size() > kHoechstens)
        return {413, QStringLiteral("payload_too_large"), {}, 0, 0};
    const QJsonDocument json = QJsonDocument::fromJson(a.body());
    if (!json.isObject())
        return {400, QStringLiteral("malformed_json"), {}, 0, 0};
    const QJsonObject o = json.object();
    const QString art = schemaName(pfad);
    QString e = m_schema.pruefe(o, art);
    if (e.isEmpty())
        e = inhaltsfehler(art, o);
    if (!e.isEmpty())
        return {422, QStringLiteral("validation_failed"), e, 0, 0};
    if (const Fehler f = besitz(pfad); f.status)
        return f;
    const QJsonObject v = art == QLatin1String("Event") ? o : inhalt(veranstaltung(pfad));
    if (QDate::fromString(v["endDate"].toString(), Qt::ISODate).addDays(kFristTage) < heute)
        return {422, QStringLiteral("event_expired"), {}, 0, 0};
    const Dokument alt = m_dokumente.value(pfad);
    const qint64 version = o["version"].toInteger();
    QJsonObject ohne = o, altOhne = alt.inhalt;
    ohne.remove("version");
    altOhne.remove("version");
    if (alt.zurueckgezogen ? version <= alt.version : version < alt.version)
        return {409, alt.zurueckgezogen ? QStringLiteral("document_withdrawn") : QStringLiteral("version_outdated"), {}, alt.version, 0};
    if (!alt.zurueckgezogen && version == alt.version && ohne != altOhne)
        return {409, QStringLiteral("version_conflict"), {}, alt.version, 0};
    if (andererTest(art, alt, o))
        return {409, QStringLiteral("test_flag_immutable"), {}, 0, 0};
    if (const Fehler f = verweise(pfad, o); f.status)
        return f;
    const bool neu = alt.version == 0 || alt.zurueckgezogen;
    *status = neu ? 201 : 200;
    *antwort = {{"outcome", neu ? "created" : ohne == altOhne ? "unchanged" : "updated"}, {"version", version},
                {"receivedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}, {"warnings", QJsonArray()}};
    m_dokumente[pfad] = {version, o, false};
    return {};
}

HeatdrawAttrappe::Fehler HeatdrawAttrappe::verweise(const QString &pfad, const QJsonObject &o) const
{
    const QString art = schemaName(pfad);
    if (const Fehler f = offizielle(pfad, o); f.status)
        return f;
    if (art == QLatin1String("Event") || art == QLatin1String("Competition"))
        return nochGebraucht(pfad, o);
    if (art == QLatin1String("Round"))
        return rundenverweise(pfad, o);
    if (art == QLatin1String("Result")) {
        const QSet<QString> starter = kennungen(inhalt(turnier(pfad))["entries"].toArray(), "entryId");
        if (!starter.contains(kennungen(o["entries"].toArray(), "entryId")))
            return {422, QStringLiteral("unknown_reference"), QStringLiteral("/entries"), 0, 0};
        return {};
    }
    const QSet<QString> flaechen = kennungen(inhalt(veranstaltung(pfad))["floors"].toArray(), "floorId");
    for (const auto &x : o["items"].toArray())
        if (x.toObject().contains("floorId") && !flaechen.contains(x.toObject()["floorId"].toString()))
            return {422, QStringLiteral("unknown_reference"), QStringLiteral("/items/floorId"), 0, 0};
    return {};
}

// Turnier und Zeitplan nennen nur Offizielle, die an der Veranstaltung stehen; dort bleibt, wer noch genannt ist.
HeatdrawAttrappe::Fehler HeatdrawAttrappe::offizielle(const QString &pfad, const QJsonObject &o) const
{
    const auto genannt = [](const QJsonObject &d) {
        QSet<QString> s = kennungen(d["officials"].toArray(), "officialId");
        for (const auto &x : d["items"].toArray())
            for (const auto &id : x[u"officialIds"].toArray())
                s.insert(id.toString());
        return s;
    };
    if (schemaName(pfad) != QLatin1String("Event")) {
        if (!genannt(inhalt(veranstaltung(pfad))).contains(genannt(o)))
            return {422, QStringLiteral("unknown_reference"), QStringLiteral("/officials"), 0, 0};
        return {};
    }
    for (auto it = m_dokumente.begin(); it != m_dokumente.end(); ++it)
        if (!it->zurueckgezogen && it.key().startsWith(pfad + u'/') && !genannt(o).contains(genannt(it->inhalt)))
            return {409, QStringLiteral("reference_in_use"), QStringLiteral("/officials"), 0, 0};
    return {};
}

HeatdrawAttrappe::Fehler HeatdrawAttrappe::rundenverweise(const QString &pfad, const QJsonObject &o) const
{
    const auto unbekannt = [](const char *wo) { return Fehler{422, QStringLiteral("unknown_reference"), QLatin1String(wo), 0, 0}; };
    const QSet<QString> starter = kennungen(inhalt(turnier(pfad))["entries"].toArray(), "entryId");
    const QSet<QString> flaechen = kennungen(inhalt(veranstaltung(pfad))["floors"].toArray(), "floorId");
    const QSet<QString> dabei = kennungen(o["entries"].toArray(), "entryId"), taenze = kennungen(o["dances"].toArray(), "code");
    if (!starter.contains(dabei))
        return unbekannt("/entries");
    QSet<QString> gesehen; // „tanz starter“
    for (const auto &x : o["heats"].toArray()) {
        const QJsonObject h = x.toObject();
        if (h.contains("floorId") && !flaechen.contains(h["floorId"].toString()))
            return unbekannt("/heats/floorId");
        if (h.contains("dance") && !taenze.contains(h["dance"].toString()))
            return unbekannt("/heats/dance");
        for (const auto &s : h["entryIds"].toArray()) {
            const QString merk = h["dance"].toString() + u' ' + s.toString();
            if (!dabei.contains(s.toString()) || gesehen.contains(merk))
                return unbekannt("/heats/entryIds");
            gesehen.insert(merk);
        }
    }
    if (const QJsonObject c = o["current"].toObject(); !c.isEmpty() && !taenze.contains(c["dance"].toString()))
        return unbekannt("/current/dance");
    return {};
}

// Starter und Flächen dürfen nicht verschwinden, solange ein gespeichertes Dokument sie nennt.
HeatdrawAttrappe::Fehler HeatdrawAttrappe::nochGebraucht(const QString &pfad, const QJsonObject &o) const
{
    const bool v = schemaName(pfad) == QLatin1String("Event");
    const QSet<QString> da = v ? kennungen(o["floors"].toArray(), "floorId") : kennungen(o["entries"].toArray(), "entryId");
    for (auto it = m_dokumente.begin(); it != m_dokumente.end(); ++it) {
        if (it->zurueckgezogen || !it.key().startsWith(pfad + u'/'))
            continue;
        QSet<QString> gebraucht = v ? kennungen(it->inhalt["heats"].toArray(), "floorId") + kennungen(it->inhalt["items"].toArray(), "floorId")
                                    : kennungen(it->inhalt["entries"].toArray(), "entryId");
        gebraucht.remove(QString());
        if (!da.contains(gebraucht))
            return {409, QStringLiteral("reference_in_use"), v ? QStringLiteral("/floors") : QStringLiteral("/entries"), 0, 0};
    }
    return {};
}

} // namespace tz
