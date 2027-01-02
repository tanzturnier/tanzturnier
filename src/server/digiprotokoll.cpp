#include "digiprotokoll.h"
#include "daten/speicher.h"
#include "kern/qsatz.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>

namespace tz {

namespace {

QString zeitText(qint64 ms)
{
    const QDateTime t = QDateTime::fromMSecsSinceEpoch(ms);
    return t.toOffsetFromUtc(t.offsetFromUtc()).toString(Qt::ISODateWithMs);
}

constexpr QFileDevice::Permissions kNurBesitzer = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

} // namespace

QString digiZeilenHash(const QByteArray &zeile)
{
    return QString::fromLatin1(QCryptographicHash::hash(zeile, QCryptographicHash::Sha256).toHex());
}

DigiProtokollPruefung pruefeDigiProtokoll(const QByteArray &inhalt, qint64 ankerNr, const QString &ankerHash)
{
    DigiProtokollPruefung p;
    const auto fehler = [&p](int zeile, const QString &text) {
        p.ok = false;
        p.fehlerZeile = zeile;
        p.text = text;
        return p;
    };
    QList<QByteArray> zeilen = inhalt.split('\n');
    if (!zeilen.isEmpty() && zeilen.last().isEmpty())
        zeilen.removeLast();
    else if (!zeilen.isEmpty())
        return fehler(static_cast<int>(zeilen.size()), QSATZ("Letzte Zeile ist unvollständig (kein Zeilenende)."));
    QString vorher;
    qint64 nr = 0;
    for (int i = 0; i < zeilen.size(); ++i) {
        const QByteArray &z = zeilen[i];
        QJsonParseError pe{};
        const QJsonDocument d = QJsonDocument::fromJson(z, &pe);
        if (pe.error != QJsonParseError::NoError || !d.isObject())
            return fehler(i + 1, QSATZ("Zeile %1 ist kein gültiges JSON.").arg(i + 1));
        const QJsonObject o = d.object();
        if (o.value(QStringLiteral("vorher")).toString() != vorher)
            return fehler(i + 1, QSATZ("Zeile %1: Verkettung unterbrochen – die Zeile davor wurde "
                                                "geändert, entfernt oder eingefügt.")
                                     .arg(i + 1));
        const qint64 n = o.value(QStringLiteral("nr")).toInteger(-1);
        if (n != nr + 1)
            return fehler(i + 1, QSATZ("Zeile %1: laufende Nummer %2 statt %3.").arg(i + 1).arg(n).arg(nr + 1));
        nr = n;
        vorher = digiZeilenHash(z);
        ++p.eintraege;
        if (nr == ankerNr && !ankerHash.isEmpty() && vorher != ankerHash)
            return fehler(i + 1, QSATZ("Zeile Nr. %1 passt nicht zum Anker im Digi-Zustand – sie wurde "
                                                "geändert.")
                                     .arg(nr));
    }
    if (ankerNr >= 0 && nr < ankerNr)
        return fehler(int(nr) + 1, QSATZ("Protokoll endet bei Nr. %1, der Digi-Zustand kennt Einträge "
                                                 "bis Nr. %2 – das Ende fehlt.")
                                       .arg(nr)
                                       .arg(ankerNr));
    p.text = p.eintraege ? QSATZ("Kette vollständig geprüft: %1 Einträge, keine Änderung erkannt.")
                               .arg(p.eintraege)
                         : QSATZ("Protokoll ist leer.");
    return p;
}

void DigiProtokoll::leere()
{
    schreibeOffene();
    m_pfad.clear();
    m_offen.clear();
    m_zeilen.clear();
    m_eintraege.clear();
    m_nr = 0;
    m_hash.clear();
    m_fehler.clear();
}

QByteArray DigiProtokoll::baueZeile(const QString &art, const QString &text, QJsonObject daten, qint64 ms) const
{
    daten.insert(QStringLiteral("nr"), m_nr + 1);
    daten.insert(QStringLiteral("zeit"), zeitText(ms));
    daten.insert(QStringLiteral("ms"), double(ms));
    daten.insert(QStringLiteral("art"), art);
    daten.insert(QStringLiteral("text"), text);
    daten.insert(QStringLiteral("vorher"), m_hash);
    return QJsonDocument(daten).toJson(QJsonDocument::Compact);
}

void DigiProtokoll::merke(const QByteArray &zeile)
{
    m_zeilen.append(zeile);
    m_eintraege.append(QJsonDocument::fromJson(zeile).object());
    m_nr = m_eintraege.last().value(QStringLiteral("nr")).toInteger(m_nr + 1);
    m_hash = digiZeilenHash(zeile);
}

bool DigiProtokoll::schreibe(const QByteArray &zeilen, bool neu)
{
    if (m_pfad.isEmpty())
        return true;
    QFile f(m_pfad);
    if (neu)
        m_offen.clear();
    const QByteArray alles = m_offen + zeilen;
    m_offen = alles; // bleibt stehen, bis es in der Datei ist
    if (!f.open((neu ? QIODevice::WriteOnly | QIODevice::Truncate : QIODevice::WriteOnly | QIODevice::Append) | QIODevice::Unbuffered)) {
        m_fehler = QSATZ("Protokoll nicht schreibbar: %1").arg(mitPlattenursache(m_pfad, f.errorString()));
        return false;
    }
    f.setPermissions(kNurBesitzer); // auch bei einer Datei von früher (R2-DS-4)
    const qint64 vorher = f.size();
    if (f.write(alles) != alles.size() || !f.flush()) {
        // R4-DB-2: Bei voller Platte schreibt das System oft nur einen Teil und nennt dafür keinen Fehler.
        const QString grund = f.error() == QFileDevice::NoError ? QSATZ("Es wurde nur ein Teil geschrieben.") : f.errorString();
        m_fehler = QSATZ("Protokoll nicht schreibbar: %1").arg(mitPlattenursache(m_pfad, grund));
        // Volle Platte: den halben Teil abschneiden, sonst klebt die nächste Zeile daran.
        f.resize(vorher);
        return false;
    }
    m_offen.clear();
    m_fehler.clear(); // die Datei ist wieder vollständig
    return true;
}

bool DigiProtokoll::schreibeOffene()
{
    return m_offen.isEmpty() || schreibe({}, false);
}

QJsonObject DigiProtokoll::haengeAn(const QString &art, const QString &text, QJsonObject daten, qint64 ms)
{
    const QByteArray zeile = baueZeile(art, text, std::move(daten), ms);
    merke(zeile);
    schreibe(zeile + '\n', false);
    return m_eintraege.last();
}

bool DigiProtokoll::setzeDatei(const QString &pfad, qint64 jetztMs)
{
    if (pfad == m_pfad)
        return true;
    schreibeOffene(); // noch in die bisherige Datei
    m_fehler.clear();
    m_offen.clear();
    m_pfad = pfad;
    if (pfad.isEmpty())
        return true;
    QFile f(pfad);
    if (!f.exists()) {
        QByteArray alles;
        for (const QByteArray &z : std::as_const(m_zeilen))
            alles += z + '\n';
        return schreibe(alles, true);
    }
    if (!f.open(QIODevice::ReadOnly)) {
        m_fehler = QSATZ("Protokoll nicht lesbar: %1").arg(f.errorString());
        m_pfad.clear(); // nicht blind anhängen
        return false;
    }
    QByteArray inhalt = f.readAll();
    f.close();
    // Beim Absturz abgerissene letzte Zeile abtrennen und vermerken.
    QByteArray abgerissen;
    if (!inhalt.isEmpty() && !inhalt.endsWith('\n')) {
        const qsizetype schnitt = inhalt.lastIndexOf('\n') + 1;
        abgerissen = inhalt.mid(schnitt);
        inhalt.truncate(schnitt);
        QFile k(pfad);
        if (!k.open(QIODevice::ReadWrite) || !k.resize(schnitt)) {
            m_fehler = QSATZ("Abgerissene Protokollzeile nicht abtrennbar: %1").arg(k.errorString());
            m_pfad.clear();
            return false;
        }
    }
    const QList<QJsonObject> nurImSpeicher = m_eintraege;
    m_zeilen.clear();
    m_eintraege.clear();
    m_nr = 0;
    m_hash.clear();
    for (const QByteArray &z : inhalt.split('\n'))
        if (!z.isEmpty())
            merke(z);
    if (!abgerissen.isEmpty())
        haengeAn(QStringLiteral("protokoll_abgerissen"),
                 QSATZ("Unvollständige letzte Zeile nach Absturz abgetrennt (%1 Bytes, hier aufbewahrt).")
                     .arg(abgerissen.size()),
                 QJsonObject{{QStringLiteral("rest"), QString::fromLatin1(abgerissen.toBase64())}}, jetztMs);
    // Vorher nur im Speicher gesammelte Einträge neu verkettet anhängen.
    for (QJsonObject o : nurImSpeicher) {
        const QString art = o.take(QStringLiteral("art")).toString();
        const QString text = o.take(QStringLiteral("text")).toString();
        const qint64 ms = o.take(QStringLiteral("ms")).toInteger();
        for (const char *feld : {"nr", "zeit", "vorher"})
            o.remove(QLatin1String(feld));
        o.insert(QStringLiteral("nachgetragen"), true);
        haengeAn(art, text, o, ms);
    }
    return m_fehler.isEmpty();
}

DigiProtokollPruefung DigiProtokoll::pruefe(qint64 ankerNr, const QString &ankerHash) const
{
    if (m_pfad.isEmpty()) {
        QByteArray alles;
        for (const QByteArray &z : m_zeilen)
            alles += z + '\n';
        return pruefeDigiProtokoll(alles, ankerNr, ankerHash);
    }
    QFile f(m_pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        DigiProtokollPruefung p;
        p.ok = false;
        p.text = QSATZ("Protokolldatei nicht lesbar: %1").arg(f.errorString());
        return p;
    }
    return pruefeDigiProtokoll(f.readAll(), ankerNr, ankerHash);
}

} // namespace tz
