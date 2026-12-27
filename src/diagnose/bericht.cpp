#include "diagnose/bericht.h"

#include "diagnose/flugschreiber.h"
#include "diagnose/versiegelung.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QUuid>

#include <algorithm>

namespace tz {

namespace {
constexpr auto kAutomatisch = "diagnose/automatisch";
constexpr char kBuchstaben[] = "ABCDEFGHKLMNPRSTUWXYZ"; // ohne I/J, O/Q, V (klingt wie W oder F)
constexpr qsizetype kDateiMax = 12 * 1024 * 1024;
constexpr qsizetype kGesamtMax = 40 * 1024 * 1024;
constexpr int kAmTag = 10; // automatische Berichte je Rechner
constexpr int kAusgangTage = 90;

QByteArray g_schluessel = QByteArray::fromHex(TZ_BERICHTSCHLUESSEL);
} // namespace

QString neueBerichtsnummer()
{
    auto *z = QRandomGenerator::system();
    QString s;
    for (int i = 0; i < 3; ++i)
        s += QLatin1Char(kBuchstaben[z->bounded(int(sizeof kBuchstaben) - 1)]);
    return s + QStringLiteral("-%1").arg(z->bounded(1000), 3, 10, QLatin1Char('0'));
}

QString berichtsnummerAus(const QString &eingabe)
{
    static const QRegularExpression r(QStringLiteral("^([A-Z]{3})[\\s-]*(\\d{3})$"));
    const auto m = r.match(eingabe.trimmed().toUpper());
    return m.hasMatch() ? m.captured(1) + QLatin1Char('-') + m.captured(2) : QString();
}

Bericht::Bericht() : kennung(QUuid::createUuid().toString(QUuid::WithoutBraces)), version(QCoreApplication::applicationVersion()) {}

void Bericht::nimm(const QString &name, const QByteArray &inhalt)
{
    qsizetype frei = kGesamtMax;
    for (const auto &d : std::as_const(dateien))
        frei -= d.second.size();
    const qsizetype platz = std::min(kDateiMax, frei);
    if (inhalt.size() <= platz)
        dateien.append({name, inhalt});
    else if (name.endsWith(QLatin1String(".log")) && platz > 64 * 1024)
        dateien.append({name, "(gekürzt)\n" + inhalt.right(platz - 64)});
    else
        dateien.append({name + QStringLiteral(".fehlt.txt"), QStringLiteral("zu groß: %1 Bytes\n").arg(inhalt.size()).toUtf8()});
}

void Bericht::nimmLaeufe(const QString &basis, int laeufe)
{
    const QStringList alle = Flugschreiber::laeufe(basis);
    for (const QString &o : alle.mid(0, laeufe)) {
        const QDir d(o);
        for (const QString &n : d.entryList({QStringLiteral("*.log"), QStringLiteral("*.txt"), QStringLiteral("*.json"),
                                             QStringLiteral("*.dmp"), QStringLiteral("*.ips")},
                                            QDir::Files, QDir::Name)) {
            QFile f(d.filePath(n));
            if (f.open(QIODevice::ReadOnly))
                nimm(QStringLiteral("laeufe/%1/%2").arg(d.dirName(), n), f.readAll());
        }
    }
}

QJsonObject Bericht::kopf() const
{
    return {{QStringLiteral("nummer"), nummer},
            {QStringLiteral("kennung"), kennung},
            {QStringLiteral("art"), art},
            {QStringLiteral("version"), version},
            {QStringLiteral("system"), QSysInfo::productType()},
            {QStringLiteral("zeit"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
}

QByteArray Bericht::zip() const
{
    Dateiliste l = dateien;
    l.prepend({QStringLiteral("bericht.json"), QJsonDocument(kopf()).toJson()});
    return packeZip(l);
}

QByteArray berichtSchluessel() { return g_schluessel.size() == 32 ? g_schluessel : QByteArray(); }
void setzeBerichtSchluessel(const QByteArray &oeffentlich) { g_schluessel = oeffentlich; }
QString berichtsendung() { return QStringLiteral(".tzbericht"); }

QByteArray verschlossen(const Bericht &b)
{
    const QByteArray k = berichtSchluessel();
    return k.isEmpty() ? QByteArray() : versiegele(b.kopf(), b.zip(), k);
}

bool legeInAusgang(const Bericht &b, const QString &basis, QString *fehler)
{
    const auto nein = [&](const QString &t) {
        if (fehler)
            *fehler = t;
        return false;
    };
    const QByteArray d = verschlossen(b);
    if (d.isEmpty())
        return nein(QStringLiteral("kein Berichtsschlüssel in diesem Programm"));
    const QString ordner = basis + QStringLiteral("/ausgang");
    QDir().mkpath(ordner);
    // Zeit vorneweg: Reihenfolge des Sendens.
    QSaveFile f(ordner + QStringLiteral("/%1_%2_%3%4").arg(QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddHHmmsszzz")), b.art, b.nummer,
                                                           berichtsendung()));
    if (!f.open(QIODevice::WriteOnly) || f.write(d) != d.size() || !f.commit())
        return nein(f.errorString());
    return true;
}

QStringList ausgang(const QString &basis)
{
    const QDir d(basis + QStringLiteral("/ausgang"));
    QStringList aus;
    const QDateTime alt = QDateTime::currentDateTime().addDays(-kAusgangTage);
    for (const QFileInfo &i : d.entryInfoList({QLatin1Char('*') + berichtsendung()}, QDir::Files, QDir::Name)) {
        if (i.lastModified() < alt)
            QFile::remove(i.filePath());
        else
            aus << i.filePath();
    }
    return aus;
}

bool berichteAutomatisch() { return QSettings().value(QLatin1String(kAutomatisch), true).toBool(); }
void verwirfAutomatische(const QString &basis)
{
    for (const QString &d : ausgang(basis)) {
        QFile f(d);
        if (!f.open(QIODevice::ReadOnly) || siegelkopf(f.readAll())[QStringLiteral("art")].toString() == QLatin1String("problem"))
            continue;
        f.close();
        QFile::remove(d);
    }
}

void setzeBerichteAutomatisch(bool an) { QSettings().setValue(QLatin1String(kAutomatisch), an); }

bool automatischErlaubt(const QString &basis)
{
    if (!berichteAutomatisch() || berichtSchluessel().isEmpty())
        return false;
    int heute = 0;
    const QDateTime seit = QDateTime::currentDateTime().addDays(-1);
    for (const QString &o : Flugschreiber::laeufe(basis))
        for (const QFileInfo &i : QDir(o).entryInfoList({QStringLiteral("automatisch-*.txt")}, QDir::Files)) // je Bericht, schreibt der Wächter
            heute += i.lastModified() > seit;
    return heute < kAmTag;
}

} // namespace tz
