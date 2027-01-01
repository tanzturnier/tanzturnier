#include "esvbestand.h"

#include "kern/jmc.h"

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

// Bestände von vor dem 2026-12-26 führen noch JMD.
QString jmc(const QJsonValue &w) { return QString::fromStdString(jmcStattJmd(w.toString().toStdString())); }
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

void EsvBestand::setzeLizenztraeger(const QList<EsvLizenztraeger> &liste, int lizenzjahr, int gefragt)
{
    m_lizenztraeger.clear();
    m_jahr = lizenzjahr;
    m_gefragt = gefragt == lizenzjahr ? 0 : gefragt;
    for (const EsvLizenztraeger &l : liste)
        if (!l.id.trimmed().isEmpty())
            m_lizenztraeger.insert(l.id.trimmed().toUpper(), l);
}

bool EsvBestand::beantwortet(int jahr, int laufendes) const
{
    return hatLizenztraeger() && (m_jahr == jahr || (m_gefragt > 0 && m_gefragt == jahr && m_jahr == laufendes));
}

const EsvLizenztraeger *EsvBestand::lizenztraeger(const QString &deNummer) const
{
    const auto it = m_lizenztraeger.constFind(deNummer.trimmed().toUpper());
    return it == m_lizenztraeger.constEnd() ? nullptr : &*it;
}

QList<EsvStarter> EsvBestand::nachmelder(const QString &wettbewerbsart, const QString &nummer) const
{
    const QString n = nummer.trimmed().toUpper();
    QList<EsvStarter> r;
    if (n.isEmpty())
        return r;
    for (const EsvStarter &s : m_nachmelder.value(wettbewerbsart))
        if (QString::number(s.id) == n
            || std::any_of(s.personen.begin(), s.personen.end(), [&](const EsvPerson &p) { return p.id.compare(n, Qt::CaseInsensitive) == 0; }))
            r << s;
    return r;
}

namespace {
QJsonArray vereinText(const EsvVerein &c) { return {c.id, c.name, c.ltv.id, c.ltv.name}; }
EsvVerein vereinAus(const QJsonArray &a)
{
    EsvVerein c;
    c.id = a[0].toInt();
    c.name = a[1].toString();
    c.ltv = {a[2].toInt(), a[3].toString()};
    return c;
}
QJsonArray starterText(const EsvStarter &s)
{
    QJsonArray personen, buch;
    for (const EsvPerson &p : s.personen)
        personen.append(QJsonArray{p.id, p.titel, p.vorname, p.nachname, p.geschlecht, p.wdsfMin, p.nationalitaet, p.startaufstellung});
    for (const EsvStartbuch &b : s.startbuch)
        buch.append(QJsonArray{b.wettbewerbsart, b.turnierart, b.startgruppe, b.startliga, b.startklasse, b.naechsteStartklasse, b.punkteIst, b.punkteZiel,
                               b.platzierungenIst, b.platzierungenZiel, b.minPunkte, b.platzierungBis, b.laufzettel, b.verwarnungSchrittbegrenzung});
    return {s.id, s.team, s.teamName, s.kapitaen, s.trainer, s.musikTitel, personen, vereinText(s.club), s.staat, buch,
            s.aufstellungMin, s.aufstellungMax, s.aufstellungAusland, s.aufstellungVersion};
}
EsvStarter starterAus(const QJsonArray &a)
{
    EsvStarter s;
    s.id = a[0].toInt();
    s.team = a[1].toBool();
    s.teamName = a[2].toString();
    s.kapitaen = a[3].toString();
    s.trainer = a[4].toString();
    s.musikTitel = a[5].toString();
    for (const auto &e : a[6].toArray()) {
        const QJsonArray p = e.toArray();
        s.personen << EsvPerson{p[0].toString(), p[1].toString(), p[2].toString(), p[3].toString(),
                                p[4].toString(), p[5].toString(), p[6].toString(), p[7].toBool()};
    }
    s.club = vereinAus(a[7].toArray());
    s.staat = a[8].toString();
    for (const auto &e : a[9].toArray()) {
        const QJsonArray b = e.toArray();
        s.startbuch << EsvStartbuch{jmc(b[0]), jmc(b[1]), b[2].toString(), b[3].toString(), b[4].toString(), b[5].toString(), b[6].toInt(-1),
                                    b[7].toInt(-1),  b[8].toInt(-1),  b[9].toInt(-1),  b[10].toInt(-1), b[11].toInt(-1), b[12].toBool(),  b[13].toBool()};
    }
    s.aufstellungMin = a[10].toInt(-1);
    s.aufstellungMax = a[11].toInt(-1);
    s.aufstellungAusland = a[12].toInt(-1);
    s.aufstellungVersion = a[13].toInt(-1); // fehlt in älteren Beständen
    return s;
}
} // namespace

QByteArray verpacke(const EsvBestand &b)
{
    QJsonObject nachmelder;
    for (auto it = b.m_nachmelder.cbegin(); it != b.m_nachmelder.cend(); ++it) {
        QJsonArray starter;
        for (const EsvStarter &s : it.value())
            starter.append(starterText(s));
        nachmelder.insert(it.key(), starter);
    }
    QJsonArray l;
    for (const EsvLizenztraeger &x : b.m_lizenztraeger)
        l.append(QJsonArray{x.id, x.wdsfMin, x.titel, x.vorname, x.nachname, x.club.id, x.club.name, x.club.ltv.id, x.club.ltv.name, x.staat,
                            QJsonArray::fromStringList(x.lizenzen)});
    QJsonObject o{{"jahr", b.m_jahr}, {"lizenztraeger", l}, {"nachmelder", nachmelder}};
    if (b.m_gefragt > 0) // additiv 2027-01-01
        o["gefragt"] = b.m_gefragt;
    if (b.lizenzenGeladen.isValid())
        o["lizenzenGeladen"] = b.lizenzenGeladen.toUTC().toString(Qt::ISODate);
    return qCompress(QJsonDocument(o).toJson(QJsonDocument::Compact));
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
            x.lizenzen << jmc(z);
        liste << x;
    }
    b.setzeLizenztraeger(liste, d.object()["jahr"].toInt(), d.object()["gefragt"].toInt());
    b.lizenzenGeladen = QDateTime::fromString(d.object()["lizenzenGeladen"].toString(), Qt::ISODate);
    const QJsonObject nachmelder = d.object()["nachmelder"].toObject();
    for (auto it = nachmelder.begin(); it != nachmelder.end(); ++it) {
        QList<EsvStarter> starter;
        for (const auto &e : it.value().toArray())
            starter << starterAus(e.toArray());
        b.setzeNachmelder(it.key(), starter);
    }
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
