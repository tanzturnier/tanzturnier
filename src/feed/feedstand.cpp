#include "feed/feedstand.h"

#include "kern/qsatz.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

#include <set>

namespace tz {

namespace {

QByteArray sha256(const QByteArray &b) { return QCryptographicHash::hash(b, QCryptographicHash::Sha256).toHex(); }
QByteArray kompakt(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); } // Schlüssel sind sortiert

QJsonObject liesObjekt(const QString &pfad)
{
    QFile f(pfad);
    return f.size() < 16 * 1024 * 1024 && f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

} // namespace

QString feedZugangName(FeedZugang z) { return z == FeedZugang::Regie ? QStringLiteral("director") : QStringLiteral("public"); }

FeedStand FeedStand::neu()
{
    FeedStand s;
    s.m_stream = QUuid::createUuid().toString(QUuid::WithoutBraces);
    return s;
}

std::optional<FeedStand> FeedStand::lies(const QByteArray &json)
{
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    FeedStand s;
    s.m_stream = o["stream"].toString();
    if (o["format"].toInt() != kFeedFormat || s.m_stream.isEmpty() || !o["dokumente"].isObject())
        return std::nullopt;
    const QJsonObject l = o["dokumente"].toObject();
    for (auto it = l.begin(); it != l.end(); ++it) {
        const QJsonObject x = it.value().toObject();
        const Eintrag e{x["version"].toInt(), x["pruefsumme"].toString().toLatin1(), x["erstellt"].toString(),
                        x["status"].toString(), x["art"].toString(), x["kennung"].toString()};
        // Ein halber Zähler ist schlimmer als keiner: Er vergäbe Versionen doppelt.
        if (e.version < 1 || it.key() != e.kennung + u'.' + e.art)
            return std::nullopt;
        s.m_eintraege[it.key()] = e;
    }
    return s;
}

QByteArray FeedStand::alsJson() const
{
    QJsonObject l;
    for (const auto &[name, e] : m_eintraege)
        l[name] = QJsonObject{{"version", e.version}, {"pruefsumme", QString::fromLatin1(e.pruefsumme)}, {"erstellt", e.erstellt},
                              {"status", e.status}, {"art", e.art}, {"kennung", e.kennung}};
    return kompakt({{"format", kFeedFormat}, {"stream", m_stream}, {"dokumente", l}});
}

FeedPlan FeedStand::fuehreFort(const Veranstaltung &v, FeedZugang zugang, const std::vector<FeedDokument> &dokumente, const QDateTime &jetzt)
{
    const QString zurueckgezogen = QStringLiteral("withdrawn");
    std::vector<FeedDokument> alle = dokumente;
    std::set<QString> da;
    for (const FeedDokument &d : dokumente)
        da.insert(d.name());
    for (const auto &[name, e] : m_eintraege)
        if (!da.count(name))
            alle.push_back({e.art, e.kennung, zurueckgezogen, false, {}});

    FeedPlan plan;
    plan.veranstaltung = QString::fromStdString(v.kennung);
    plan.zugang = feedZugangName(zugang);
    const QString zeit = jetzt.toOffsetFromUtc(jetzt.offsetFromUtc()).toString(Qt::ISODate);
    std::map<QString, QJsonObject> verzeichnis;
    for (const FeedDokument &d : alle) {
        QJsonObject o = d.inhalt;
        o["status"] = d.status;
        if (d.vorab)
            o["embargo"] = true;
        const QByteArray summe = sha256(kompakt(o));
        Eintrag &e = m_eintraege[d.name()];
        if (e.pruefsumme != summe)
            e = {e.version + 1, summe, zeit, d.status, d.art, d.kennung};
        o["format"] = kFeedFormat;
        o["event"] = plan.veranstaltung;
        o["stream"] = m_stream;
        o["type"] = d.art;
        o["code"] = d.kennung;
        o["version"] = e.version;
        o["created"] = e.erstellt;
        const QByteArray inhalt = QJsonDocument(o).toJson();
        const QString datei = d.name() + QStringLiteral(".json");
        plan.dateien[datei] = inhalt;
        QJsonObject x{{"file", datei}, {"type", d.art}, {"code", d.kennung}, {"version", e.version}, {"status", d.status},
                      {"sha256", QString::fromLatin1(sha256(inhalt))}};
        if (d.vorab)
            x["embargo"] = true;
        verzeichnis[datei] = x;
    }
    QJsonArray l;
    for (const auto &[datei, x] : verzeichnis) {
        l.append(x);
        plan.behalten << datei;
    }
    plan.index = QJsonDocument(QJsonObject{{"format", kFeedFormat}, {"event", plan.veranstaltung}, {"title", QString::fromStdString(v.titel)},
                                           {"stream", m_stream}, {"access", plan.zugang}, {"documents", l}}).toJson();
    return plan;
}

QString feedOrdnerBelegt(const QString &ordner, const QString &veranstaltung, const QString &zugang)
{
    const QString pfad = QDir(ordner).filePath(QLatin1String(kFeedIndex));
    if (!QFile::exists(pfad))
        return {};
    const QJsonObject o = liesObjekt(pfad);
    if (!o.contains("stream") || !o.contains("documents"))
        return QSATZ("Im Ordner liegt schon eine fremde Datei index.json. Bitte einen eigenen Ordner wählen.");
    if (o["event"].toString() != veranstaltung)
        return QSATZ("Im Ordner liegen Ergebnisdaten einer anderen Veranstaltung. Bitte einen eigenen Ordner wählen.");
    if (o["access"].toString() != zugang)
        return zugang == QLatin1String("public")
                   ? QSATZ("Im Ordner liegen Vorabdaten für die Regie. Bitte für die öffentlichen Daten einen anderen Ordner wählen.")
                   : QSATZ("Im Ordner liegen die öffentlichen Daten. Bitte für die Regie einen anderen Ordner wählen.");
    return {};
}

FeedErgebnis schreibeFeed(const FeedPlan &plan)
{
    FeedErgebnis erg;
    const QDir ziel(plan.zielordner);
    if (plan.zielordner.isEmpty() || (!ziel.exists() && !QDir().mkpath(plan.zielordner))) {
        erg.fehler = QSATZ("Der Ordner lässt sich nicht anlegen: %1").arg(QDir::toNativeSeparators(plan.zielordner));
        return erg;
    }
    erg.fehler = feedOrdnerBelegt(plan.zielordner, plan.veranstaltung, plan.zugang);
    if (!erg.fehler.isEmpty())
        return erg;
    const auto schreibe = [&](const QString &name, const QByteArray &inhalt) {
        QSaveFile f(ziel.filePath(name));
        if (f.open(QIODevice::WriteOnly) && f.write(inhalt) == inhalt.size() && f.commit()) {
            erg.dateien << name;
            return true;
        }
        erg.fehler = QSATZ("Die Datei lässt sich nicht schreiben: %1").arg(QDir::toNativeSeparators(ziel.filePath(name)));
        return false;
    };
    for (const auto &[name, inhalt] : plan.dateien)
        if (!schreibe(name, inhalt))
            return erg;
    if (!plan.index.isEmpty() && !schreibe(QLatin1String(kFeedIndex), plan.index))
        return erg;
    if (plan.aufraeumen) {
        static const QRegularExpression muster(QStringLiteral("^t\\d+(\\.[rs]\\d+)?\\.(entries|round|ranking)\\.json$"));
        for (const QString &name : ziel.entryList({QStringLiteral("t*.json")}, QDir::Files)) {
            if (plan.behalten.contains(name) || !muster.match(name).hasMatch()
                || liesObjekt(ziel.filePath(name))["event"].toString() != plan.veranstaltung)
                continue;
            if (!QFile::remove(ziel.filePath(name))) {
                erg.fehler = QSATZ("Eine veraltete Datei lässt sich nicht löschen: %1").arg(QDir::toNativeSeparators(ziel.filePath(name)));
                return erg;
            }
        }
    }
    erg.ok = true;
    return erg;
}

} // namespace tz
