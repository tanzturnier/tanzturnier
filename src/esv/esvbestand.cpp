#include "esvbestand.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtEndian>

#include <algorithm>

namespace tz {

namespace {
const QByteArray kKennung = "TZESV1\n";
constexpr int kZeit = 8, kNonce = 16, kPruef = 32;
QString g_datei;

QByteArray hmac(const QByteArray &daten, const QByteArray &schluessel)
{
    return QMessageAuthenticationCode::hash(daten, schluessel, QCryptographicHash::Sha256);
}
QByteArray zahl(qint64 n)
{
    QByteArray b(8, '\0');
    qToBigEndian(n, b.data());
    return b;
}
// Schlüsselstrom: HMAC(Schlüssel, Nonce | Zähler), Block für Block mit den Daten verknüpft; ver- und entschlüsselt.
QByteArray strom(QByteArray daten, const QByteArray &schluessel, const QByteArray &nonce)
{
    for (qsizetype i = 0, zaehler = 0; i < daten.size(); ++zaehler) {
        const QByteArray block = hmac(nonce + zahl(zaehler), schluessel);
        for (qsizetype k = 0; k < block.size() && i < daten.size(); ++k, ++i)
            daten[i] = static_cast<char>(daten.at(i) ^ block.at(k));
    }
    return daten;
}
QDateTime zeitAusKopf(const QByteArray &kopf)
{
    if (!kopf.startsWith(kKennung) || kopf.size() < kKennung.size() + kZeit)
        return {};
    return QDateTime::fromMSecsSinceEpoch(qFromBigEndian<qint64>(kopf.constData() + kKennung.size()), Qt::UTC);
}
bool gueltig(const QDateTime &geladen, const QDateTime &jetzt)
{
    // Aus der Zukunft: Uhr verstellt; der Bestand liefe sonst nie ab.
    return geladen.isValid() && geladen <= jetzt.addSecs(3600) && geladen.addDays(EsvBestand::kTage) > jetzt;
}
} // namespace

void EsvBestand::setzeLizenztraeger(const QList<EsvLizenztraeger> &liste, int lizenzjahr)
{
    m_lizenztraeger.clear();
    m_jahr = lizenzjahr;
    for (const EsvLizenztraeger &l : liste)
        if (!l.id.trimmed().isEmpty())
            m_lizenztraeger.insert(l.id.trimmed().toUpper(), l);
}

const EsvLizenztraeger *EsvBestand::lizenztraeger(const QString &deNummer) const
{
    const auto it = m_lizenztraeger.constFind(deNummer.trimmed().toUpper());
    return it == m_lizenztraeger.constEnd() ? nullptr : &*it;
}

QByteArray verpacke(const EsvBestand &b)
{
    QJsonArray l;
    for (const EsvLizenztraeger &x : b.m_lizenztraeger)
        l.append(QJsonArray{x.id, x.wdsfMin, x.titel, x.vorname, x.nachname, x.club.id, x.club.name, x.club.ltv.id, x.club.ltv.name, x.staat,
                            QJsonArray::fromStringList(x.lizenzen)});
    return qCompress(QJsonDocument(QJsonObject{{"jahr", b.m_jahr}, {"lizenztraeger", l}}).toJson(QJsonDocument::Compact));
}

bool entpacke(const QByteArray &daten, EsvBestand &b)
{
    const QJsonDocument d = QJsonDocument::fromJson(qUncompress(daten));
    if (!d.isObject())
        return false;
    QList<EsvLizenztraeger> liste;
    for (const auto &e : d.object()["lizenztraeger"].toArray()) {
        const QJsonArray a = e.toArray();
        EsvLizenztraeger x;
        x.id = a[0].toString();
        x.wdsfMin = a[1].toString();
        x.titel = a[2].toString();
        x.vorname = a[3].toString();
        x.nachname = a[4].toString();
        x.club.id = a[5].toInt();
        x.club.name = a[6].toString();
        x.club.ltv.id = a[7].toInt();
        x.club.ltv.name = a[8].toString();
        x.staat = a[9].toString();
        for (const auto &z : a[10].toArray())
            x.lizenzen << z.toString();
        liste << x;
    }
    b.setzeLizenztraeger(liste, d.object()["jahr"].toInt());
    return true;
}

QString esvBestandDatei()
{
    return g_datei.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/esv/bestand.tze") : g_datei;
}
void setzeEsvBestandDatei(const QString &pfad) { g_datei = pfad; }

bool speichereEsvBestand(const EsvBestand &b, const QByteArray &schluessel, const QString &datei)
{
    if (schluessel.size() < 32 || !b.geladen.isValid())
        return false;
    QByteArray nonce(kNonce, '\0');
    std::generate(nonce.begin(), nonce.end(), [] { return static_cast<char>(QRandomGenerator::system()->bounded(256)); });
    QByteArray alles = kKennung + zahl(b.geladen.toMSecsSinceEpoch()) + nonce + strom(verpacke(b), hmac("inhalt", schluessel), nonce);
    alles += hmac(alles, hmac("pruefung", schluessel));
    QDir().mkpath(QFileInfo(datei).absolutePath());
    QSaveFile f(datei);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return f.write(alles) == alles.size() && f.commit();
}

bool loescheAbgelaufenenEsvBestand(const QString &datei, const QDateTime &jetzt)
{
    QFile f(datei);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const bool gut = gueltig(zeitAusKopf(f.read(kKennung.size() + kZeit)), jetzt);
    f.close();
    return !gut && f.remove();
}

bool ladeEsvBestand(EsvBestand &b, const QByteArray &schluessel, const QString &datei, const QDateTime &jetzt)
{
    b = {};
    loescheAbgelaufenenEsvBestand(datei, jetzt);
    QFile f(datei);
    if (schluessel.size() < 32 || !f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray alles = f.readAll();
    const qsizetype kopf = kKennung.size() + kZeit + kNonce;
    if (alles.size() < kopf + kPruef || hmac(alles.chopped(kPruef), hmac("pruefung", schluessel)) != alles.right(kPruef))
        return false;
    if (!entpacke(strom(alles.mid(kopf, alles.size() - kopf - kPruef), hmac("inhalt", schluessel), alles.mid(kKennung.size() + kZeit, kNonce)), b))
        return false;
    b.geladen = zeitAusKopf(alles);
    return true;
}

} // namespace tz
