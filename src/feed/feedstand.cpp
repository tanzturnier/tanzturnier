#include "feed/feedstand.h"

#include "feed/odf.h"

#include "kern/qsatz.h"
#include "kern/testmodus.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>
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

// Dateien, die dieses Programm in einen Ergebnisordner schreibt.
bool istDokumentdatei(const QString &name)
{
    static const QRegularExpression muster(QStringLiteral("^t\\d+(\\.[rs]\\d+)?\\.(entries|round|ranking)\\.(json|xml)$"));
    return muster.match(name).hasMatch();
}

const QStringList kDokumentmuster{QStringLiteral("t*.json"), QStringLiteral("t*.xml")};

// Liegen in diesem Ordner Daten des anderen Zugangs, gleich welcher Veranstaltung? Fehlt das
// Verzeichnis (gelöscht, kopiert), ist der Zugang unbekannt und gilt als der andere.
bool andererZugang(const QString &ordner, const QString &zugang)
{
    const QString pfad = QDir(ordner).filePath(QLatin1String(kFeedIndex));
    if (!QFile::exists(pfad)) {
        const QStringList l = QDir(ordner).entryList(kDokumentmuster, QDir::Files);
        return std::any_of(l.begin(), l.end(), istDokumentdatei);
    }
    const QJsonObject o = liesObjekt(pfad);
    return o.contains("stream") && o.contains("documents") && o["access"].toString() != zugang;
}

// Ordner über `ordner` mit Daten des anderen Zugangs; leer = keiner. Verweise sind aufgelöst.
QString andererDarueber(const QString &ordner, const QString &zugang)
{
    QDir d(QDir::cleanPath(QDir(ordner).absolutePath()));
    while (!d.exists() && !d.isRoot())
        d = QDir(QFileInfo(d.path()).path());
    const QString da = d.canonicalPath();
    d = QDir(da);
    if (da != QFileInfo(ordner).canonicalFilePath() && andererZugang(da, zugang))
        return da; // den Ordner selbst gibt es noch nicht
    while (!d.isRoot() && d.cdUp())
        if (andererZugang(d.path(), zugang))
            return d.path();
    return {};
}

// Dasselbe darunter, begrenzt: Wer ein ganzes Laufwerk wählt, soll nicht warten.
QString andererDarunter(const QString &ordner, const QString &zugang)
{
    QStringList offen{ordner};
    for (int i = 0; i < offen.size() && i < 500; ++i) {
        if (i > 0 && andererZugang(offen[i], zugang))
            return offen[i];
        const QDir d(offen[i]);
        for (const QString &x : d.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks))
            offen << d.filePath(x);
    }
    return {};
}

// Gehört die Dokumentdatei zu dieser Veranstaltung?
bool gehoertZu(const QString &pfad, const QString &veranstaltung)
{
    if (!pfad.endsWith(QLatin1String(".xml")))
        return liesObjekt(pfad)["event"].toString() == veranstaltung;
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) && istOdfNachrichtVon(f.read(4096), veranstaltung);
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
                        x["status"].toString(), x["art"].toString(), x["kennung"].toString(), x["code"].toString(), x["berichtigt"].toBool()};
        // Ein halber Zähler ist schlimmer als keiner: Er vergäbe Versionen doppelt.
        // Der Name wird zum Dateinamen, darum nur, was dieses Programm selbst vergibt.
        if (e.version < 1 || it.key() != e.kennung + u'.' + e.art || !istDokumentdatei(it.key() + QStringLiteral(".json")))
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
                              {"status", e.status}, {"art", e.art}, {"kennung", e.kennung}, {"code", e.code}, {"berichtigt", e.berichtigt}};
    return kompakt({{"format", kFeedFormat}, {"stream", m_stream}, {"dokumente", l}});
}

FeedPlan FeedStand::fuehreFort(const Veranstaltung &v, FeedZugang zugang, const std::vector<FeedDokument> &dokumente, const QDateTime &jetzt, bool xml)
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
            e = {e.version + 1, summe, zeit, d.status, d.art, d.kennung, e.code, e.berichtigt || e.status == QLatin1String("official")};
        const QString code = odfCode(d);
        if (!code.isEmpty())
            e.code = code;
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
        if (xml && !e.code.isEmpty()) {
            const QByteArray nachricht = odfNachricht(code.isEmpty() ? FeedDokument{d.art, d.kennung, zurueckgezogen, false, {}} : d, e.code, {plan.veranstaltung, e.version, QDateTime::fromString(e.erstellt, Qt::ISODate),
                                                                  istTestveranstaltung(v), e.berichtigt});
            const QString name = d.name() + QStringLiteral(".xml");
            plan.dateien[name] = nachricht;
            plan.behalten << name;
            x["xml"] = QJsonObject{{"file", name}, {"sha256", QString::fromLatin1(sha256(nachricht))}};
        }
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

QString feedOrdnerBelegt(const QString &ordner, const QString &veranstaltung, const QString &zugang, bool auchDarunter)
{
    QString anderer = andererDarueber(ordner, zugang);
    if (anderer.isEmpty() && auchDarunter)
        anderer = andererDarunter(ordner, zugang);
    if (!anderer.isEmpty())
        return QSATZ("Öffentliche Daten und Vorabdaten für die Regie dürfen nicht ineinander liegen. Schon belegt: %1").arg(QDir::toNativeSeparators(anderer));
    const QDir hier(ordner);
    const QString pfad = hier.filePath(QLatin1String(kFeedIndex));
    if (!QFile::exists(pfad)) {
        // Ohne Verzeichnis (gelöscht, abgebrochen): eigene Dateien ja, fremde gleichen Namens nicht.
        for (const QString &name : hier.entryList(kDokumentmuster, QDir::Files))
            if (istDokumentdatei(name) && !gehoertZu(hier.filePath(name), veranstaltung))
                return QSATZ("Im Ordner liegt schon eine fremde Datei %1. Bitte einen eigenen Ordner wählen.").arg(name);
            else if (zugang == QLatin1String("public") && name.endsWith(QLatin1String(".json")) && istDokumentdatei(name) && liesObjekt(hier.filePath(name)).contains("embargo"))
                return QSATZ("Im Ordner liegen Vorabdaten für die Regie. Bitte für die öffentlichen Daten einen anderen Ordner wählen.");
        return {};
    }
    const QJsonObject o = liesObjekt(pfad);
    if (!o.contains("stream") || !o.contains("documents"))
        return QSATZ("Im Ordner liegt schon eine fremde Datei %1. Bitte einen eigenen Ordner wählen.").arg(QLatin1String(kFeedIndex));
    if (o["event"].toString() != veranstaltung)
        return QSATZ("Im Ordner liegen Ergebnisdaten einer anderen Veranstaltung. Bitte einen eigenen Ordner wählen.");
    if (o["access"].toString() != zugang)
        return zugang == QLatin1String("public")
                   ? QSATZ("Im Ordner liegen Vorabdaten für die Regie. Bitte für die öffentlichen Daten einen anderen Ordner wählen.")
                   : QSATZ("Im Ordner liegen die öffentlichen Daten. Bitte für die Regie einen anderen Ordner wählen.");
    return {};
}

// Schreibt eine Datei des Feeds in den Zielordner; sonst steht der Grund in erg.fehler.
static bool schreibeDatei(const FeedPlan &plan, const QString &name, const QByteArray &inhalt, FeedErgebnis &erg)
{
    const QString pfad = QDir(plan.zielordner).filePath(name);
    QSaveFile f(pfad);
    // Fremde Dateien gleichen Namens bleiben; geprüft wird beim ersten Schreiben in den Ordner.
    if (plan.aufraeumen && istDokumentdatei(name) && QFileInfo(pfad).size() > 0 && !gehoertZu(pfad, plan.veranstaltung)) {
        erg.fehler = QSATZ("Im Ordner liegt schon eine fremde Datei %1. Bitte einen eigenen Ordner wählen.").arg(name);
        return false;
    }
    // Ein Verweis führte aus dem Ordner hinaus und überschriebe dort etwas.
    if (!QFileInfo(pfad).isSymLink() && f.open(QIODevice::WriteOnly) && f.write(inhalt) == inhalt.size() && f.commit()) {
        erg.dateien << name;
        return true;
    }
    erg.fehler = QSATZ("Die Datei lässt sich nicht schreiben: %1").arg(QDir::toNativeSeparators(pfad));
    return false;
}

static bool raeumeVeralteteAuf(const FeedPlan &plan, FeedErgebnis &erg)
{
    const QDir ziel(plan.zielordner);
    for (const QString &name : ziel.entryList(kDokumentmuster, QDir::Files)) {
        if (plan.behalten.contains(name) || !istDokumentdatei(name) || !gehoertZu(ziel.filePath(name), plan.veranstaltung))
            continue;
        if (!QFile::remove(ziel.filePath(name))) {
            erg.fehler = QSATZ("Eine veraltete Datei lässt sich nicht löschen: %1").arg(QDir::toNativeSeparators(ziel.filePath(name)));
            return false;
        }
    }
    return true;
}

FeedErgebnis schreibeFeed(const FeedPlan &plan)
{
    FeedErgebnis erg;
    const QDir ziel(plan.zielordner);
    if (plan.zielordner.isEmpty() || (!ziel.exists() && !QDir().mkpath(plan.zielordner))) {
        erg.fehler = QSATZ("Der Ordner lässt sich nicht anlegen: %1").arg(QDir::toNativeSeparators(plan.zielordner));
        return erg;
    }
    erg.fehler = feedOrdnerBelegt(plan.zielordner, plan.veranstaltung, plan.zugang, plan.aufraeumen);
    if (!erg.fehler.isEmpty())
        return erg;
    // Ein leeres Verzeichnis vorweg: Bricht das erste Schreiben ab, ist der Ordner trotzdem als öffentlich oder vorab zu erkennen.
    if (!plan.index.isEmpty() && !QFile::exists(ziel.filePath(QLatin1String(kFeedIndex)))) {
        QJsonObject leer = QJsonDocument::fromJson(plan.index).object();
        leer["documents"] = QJsonArray();
        if (!schreibeDatei(plan, QLatin1String(kFeedIndex), QJsonDocument(leer).toJson(), erg))
            return erg;
        erg.dateien.clear();
    }
    for (const auto &[name, inhalt] : plan.dateien)
        if (!schreibeDatei(plan, name, inhalt, erg))
            return erg;
    if (!plan.index.isEmpty() && !schreibeDatei(plan, QLatin1String(kFeedIndex), plan.index, erg))
        return erg;
    erg.ok = !plan.aufraeumen || raeumeVeralteteAuf(plan, erg);
    return erg;
}

} // namespace tz
