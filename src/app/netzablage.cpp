#include "netzablage.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

namespace tz {

static constexpr int kTage = 7; // so lange bleibt Bestätigtes liegen
static constexpr auto kNurEigentuemer = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

static QByteArray zeile(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n'; }

static bool veraltet(const QFileInfo &fi) { return fi.lastModified().daysTo(QDateTime::currentDateTime()) > kTage; }

bool schreibeGeschuetzt(const QString &pfad, const QByteArray &inhalt, QString *fehler)
{
    QSaveFile f(pfad);
    const bool ok = f.open(QIODevice::WriteOnly) && f.setPermissions(kNurEigentuemer) && f.write(inhalt) >= 0 && f.commit();
    if (!ok && fehler)
        *fehler = f.errorString();
    return ok;
}

QJsonObject liesObjekt(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

bool Merkliste::haengeAn(const QJsonObject &eintrag, QString *fehler) const
{
    QDir().mkpath(QFileInfo(m_pfad).path());
    QFile f(m_pfad);
    const bool neu = !f.exists();
    const bool ok = f.open(QIODevice::WriteOnly | QIODevice::Append) && (!neu || f.setPermissions(kNurEigentuemer)) && f.write(zeile(eintrag)) >= 0 && f.flush();
    if (!ok && fehler)
        *fehler = f.errorString();
    return ok;
}

std::optional<QList<QJsonObject>> Merkliste::lies() const
{
    QFile f(m_pfad);
    if (!f.open(QIODevice::ReadOnly))
        return std::nullopt;
    QList<QJsonObject> l;
    const QDateTime grenze = QDateTime::currentDateTimeUtc().addDays(-kTage);
    while (!f.atEnd()) {
        const QJsonObject o = QJsonDocument::fromJson(f.readLine()).object();
        if (!o.isEmpty() && QDateTime::fromString(o.value(QStringLiteral("zeit")).toString(), Qt::ISODate) >= grenze)
            l << o;
    }
    return l;
}

bool Merkliste::schreibe(const QList<QJsonObject> &eintraege, QString *fehler) const
{
    QByteArray zeilen;
    for (const QJsonObject &o : eintraege)
        zeilen += zeile(o);
    return schreibeGeschuetzt(m_pfad, zeilen, fehler);
}

Netzablage::Netzablage(QString datenOrdner, const QString &veranstaltung)
    : m_ordner(std::move(datenOrdner)),
      m_kuerzel(QString::fromLatin1(QCryptographicHash::hash(veranstaltung.toUtf8(), QCryptographicHash::Sha256).toHex().left(16)))
{
}

QString Netzablage::pfad(const char *ordner, const QString &rest) const
{
    return QDir(m_ordner).filePath(QLatin1String(ordner) + u'/' + m_kuerzel + u'-' + rest);
}

QString Netzablage::laufend(int turnierId) const { return pfad(kLaufend, QStringLiteral("%1.json").arg(turnierId)); }
QString Netzablage::kopfLaufend(const QString &bereich) const { return pfad(kLaufend, QStringLiteral("kopf-%1.json").arg(bereich)); }
QString Netzablage::bestaetigt(int turnierId) const { return pfad(kBestaetigt, QStringLiteral("%1.json").arg(turnierId)); }
QString Netzablage::kopfverlauf() const { return pfad(kBestaetigt, QStringLiteral("kopf.json")); }
Merkliste Netzablage::merkliste(const QString &art) const { return Merkliste(pfad(kBestaetigt, art + QStringLiteral(".jsonl"))); }

QList<Netzablage::Datei> Netzablage::dateien(const char *ordner) const
{
    QList<Datei> l;
    const QString anfang = m_kuerzel + u'-';
    for (const QFileInfo &fi : QDir(QDir(m_ordner).filePath(QLatin1String(ordner))).entryInfoList({anfang + QStringLiteral("*.json")}, QDir::Files)) {
        const QString rest = fi.completeBaseName().mid(anfang.size());
        bool zahl = false;
        const int id = rest.toInt(&zahl);
        if (zahl)
            l.append({fi.filePath(), id, {}});
        else if (rest.startsWith(QLatin1String("kopf-")))
            l.append({fi.filePath(), 0, rest.mid(5)});
    }
    return l;
}

QList<Netzablage::Datei> Netzablage::laufende() const { return dateien(kLaufend); }
QList<Netzablage::Datei> Netzablage::bestaetigte() const { return dateien(kBestaetigt); }

void Netzablage::raeumeAuf(const QString &muster) const
{
    for (const QFileInfo &fi : QDir(QDir(m_ordner).filePath(QLatin1String(kBestaetigt))).entryInfoList({muster}, QDir::Files))
        if (veraltet(fi))
            QFile::remove(fi.filePath());
}

void Netzablage::raeumeBestaetigteAuf() const { raeumeAuf(QStringLiteral("*.json")); }
void Netzablage::raeumeMerklistenAuf() const { raeumeAuf(QStringLiteral("*.jsonl")); }

} // namespace tz
