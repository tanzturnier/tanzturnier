#include "heatdrawausgabe.h"

#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTimeZone>
#include <QUuid>

#include <algorithm>
#include <utility>

namespace tz {

namespace {

constexpr int kRuhe = 2 * 1000;  // sammelt, was kurz hintereinander geändert wird
constexpr int kTakt = 30 * 1000; // Prognose und laufender Tanz ändern sich auch von selbst

// Die Datei, aus der dieser Rechner sendet.
QString schluessel(const Veranstaltung &v) { return QStringLiteral("heatdraw/veranstaltung/%1/datei").arg(QString::fromStdString(v.kennung)); }

// Kennungen, deren Veranstaltung beim Dienst noch zurückzuziehen ist; unabhängig von der offenen Datei.
QString rueckzugSchluessel() { return QStringLiteral("heatdraw/zurueckziehen"); }

// Letzter Tag, ISO 8601; leer ohne jedes Datum.
std::string letzterTag(const Veranstaltung &v)
{
    std::string tag = std::max(v.datumVon, v.datumBis);
    for (const Turnier &t : v.turniere)
        tag = std::max(tag, t.datum);
    return tag;
}

std::string neueEventId() { return QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(); }

} // namespace

HeatdrawAusgabe::HeatdrawAusgabe(Veranstaltung &v, QObject *eltern)
    : QObject(eltern), m_v(v), m_sender(heatdrawZugang()),
      m_ordner(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/heatdraw"))
{
    m_ruhe.setSingleShot(true);
    m_ruhe.setInterval(kRuhe);
    m_takt.setInterval(kTakt);
    connect(&m_ruhe, &QTimer::timeout, this, &HeatdrawAusgabe::sende);
    connect(&m_takt, &QTimer::timeout, this, &HeatdrawAusgabe::sende);
    connect(&m_sender, &HeatdrawSender::standGeaendert, this, &HeatdrawAusgabe::standGeaendert);
    connect(&m_sender, &HeatdrawSender::fremdeKennung, this, &HeatdrawAusgabe::neueKennung);
    connect(&m_sender, &HeatdrawSender::kennzeichenFest, this, &HeatdrawAusgabe::kennzeichenFest);
    connect(&m_sender, &HeatdrawSender::veranstaltungZurueckgezogen, this, &HeatdrawAusgabe::zurueckgezogen);
    m_aufraeumen.setSingleShot(true);
    connect(&m_aufraeumen, &QTimer::timeout, this, &HeatdrawAusgabe::raeumeAuf);
    m_aufraeumen.start(kRuhe); // vom letzten Mal
    m_sender.setzeSicherung([this](const HeatdrawStand &s) { sichere(s); });
}

HeatdrawAusgabe::Schalter HeatdrawAusgabe::schalter() const
{
    if (!m_v.heatdraw.an || m_v.kennung.empty() || m_v.heatdraw.fuer != m_v.kennung || m_v.heatdraw.eventId.empty())
        return Schalter::Aus;
    const QString hier = QSettings().value(schluessel(m_v)).toString();
    if (hier.isEmpty())
        return Schalter::AndereStelle;
    // Ein verschobenes Original gibt es am alten Ort nicht mehr: dann ist dies die Datei.
    const bool dieselbe = !QFileInfo::exists(hier) || QFileInfo(hier).canonicalFilePath() == QFileInfo(m_datei).canonicalFilePath();
    return dieselbe ? Schalter::An : Schalter::AndereStelle;
}

HeatdrawAusgabe::Wahl HeatdrawAusgabe::wahl() const
{
    const bool gilt = m_v.heatdraw.fuer == m_v.kennung;
    // Die Kopie einer Probe bleibt eine Probe; das Einverständnis der Offiziellen gilt nur für das Original.
    return {schalter() == Schalter::An, m_v.heatdraw.test, gilt && m_v.heatdraw.offizielle};
}

void HeatdrawAusgabe::schalte(const Wahl &w)
{
    if (m_v.kennung.empty())
        return;
    HeatdrawZuordnung z = m_v.heatdraw;
    if (z.fuer != m_v.kennung || z.eventId.empty())
        z = {m_v.kennung, neueEventId()};
    else if (z.test != w.test) {
        // Nur was von hier kam: Eine Kopie, in der jemand probt, darf das laufende Turnier nicht zurückziehen.
        if (schalter() != Schalter::AndereStelle && QFile::exists(standDatei(z.eventId)))
            merkeRueckzug(z.eventId);
        z.eventId = neueEventId();
    }
    z.an = w.an;
    z.test = w.test;
    z.offizielle = w.offizielle;
    QSettings s;
    if (w.an)
        s.setValue(schluessel(m_v), m_datei.isEmpty() ? QStringLiteral("-") : m_datei);
    else
        s.remove(schluessel(m_v));
    m_neuVergeben = false;
    m_laufend.clear(); // auch nach einer Sperre von vorn
    if (!(z == m_v.heatdraw)) {
        m_v.heatdraw = z;
        emit geaendert();
    }
    aenderung();
    emit standGeaendert();
}

bool HeatdrawAusgabe::beginne()
{
    if (schalter() != Schalter::An || !erlaubt()) {
        m_ruhe.stop();
        m_takt.stop();
        m_laufend.clear();
        if (m_sender.laeuft())
            m_sender.halteAn();
        return false;
    }
    if (m_laufend == m_v.heatdraw.eventId)
        return true;
    m_laufend = m_v.heatdraw.eventId;
    QSettings().setValue(schluessel(m_v), m_datei.isEmpty() ? QStringLiteral("-") : m_datei); // verschoben
    const QString id = QString::fromStdString(m_laufend);
    QFile f(standDatei(m_laufend));
    m_sender.starte(f.open(QIODevice::ReadOnly) ? HeatdrawStand::lies(f.readAll(), id) : HeatdrawStand(id));
    m_takt.start();
    return true;
}

void HeatdrawAusgabe::aenderung()
{
    if (beginne() && !m_ruhe.isActive())
        m_ruhe.start();
}

bool HeatdrawAusgabe::vorgabeGilt() const
{
    const std::string tag = letzterTag(m_v);
    const HeatdrawZuordnung &z = m_v.heatdraw;
    const bool offen = z.fuer.empty() || (z.fuer != m_v.kennung && z.an); // Kopie: wie beim Original
    return m_vorgabe && offen && !m_v.kennung.empty() && erlaubt() && m_sender.moeglich()
           && (tag.empty() || tag >= QDate::currentDate().toString(Qt::ISODate).toStdString());
}

void HeatdrawAusgabe::bearbeitet()
{
    aenderung();
    if (vorgabeGilt() && !m_v.turniere.empty() && !letzterTag(m_v).empty()) {
        m_vorgabeFaellig = true; // nicht mitten in der Änderung, die das hier meldet
        m_ruhe.start();
    }
}

void HeatdrawAusgabe::sende()
{
    m_ruhe.stop();
    if (std::exchange(m_vorgabeFaellig, false) && vorgabeGilt()) {
        schalte(true); // und kurz darauf wieder hierher
        emit vorgabeGreift();
        return;
    }
    if (beginne())
        m_sender.setzeSoll(heatdrawDokumente(m_v, {QDateTime::currentDateTime().toString(Qt::ISODate).left(19),
                                                   QString::fromLatin1(QTimeZone::systemTimeZoneId())}));
}

void HeatdrawAusgabe::schliesseAb(int ms)
{
    if (!m_sender.laeuft())
        return;
    if (m_ruhe.isActive())
        sende();
    using Stand = HeatdrawSender::Stand;
    const auto offen = [this] { return m_sender.stand() == Stand::Uebertraegt; };
    if (offen()) { // ohne Netz nicht warten: Nach dem nächsten Öffnen geht es hinaus
        QEventLoop schleife;
        QTimer::singleShot(ms, &schleife, &QEventLoop::quit);
        connect(&m_sender, &HeatdrawSender::standGeaendert, &schleife, [&] {
            if (!offen())
                schleife.quit();
        });
        schleife.exec(QEventLoop::ExcludeUserInputEvents);
    }
}

// Die Kennung ist Zufall und trotzdem vergeben: einmal eine neue, sonst liefe es im Kreis.
void HeatdrawAusgabe::neueKennung()
{
    if (m_neuVergeben)
        return;
    m_neuVergeben = true;
    m_v.heatdraw.eventId = neueEventId();
    emit geaendert();
    aenderung();
}

// Dort steht sie ohne oder mit dem anderen Kennzeichen, etwa weil der Dienst es beim Anlegen noch nicht kannte.
void HeatdrawAusgabe::kennzeichenFest()
{
    if (!m_neuVergeben)
        merkeRueckzug(m_v.heatdraw.eventId);
    neueKennung();
}

void HeatdrawAusgabe::merkeRueckzug(const std::string &eventId)
{
    QSettings s;
    QStringList l = s.value(rueckzugSchluessel()).toStringList();
    l << QString::fromStdString(eventId);
    s.setValue(rueckzugSchluessel(), l);
    m_aufraeumen.start(m_ruhe.interval());
}

void HeatdrawAusgabe::raeumeAuf()
{
    if (const QStringList l = QSettings().value(rueckzugSchluessel()).toStringList(); !l.isEmpty())
        m_sender.zieheVeranstaltungZurueck(l.first());
}

void HeatdrawAusgabe::zurueckgezogen(const QString &eventId, bool weg, int warteSekunden)
{
    if (!weg) {
        m_aufraeumen.start(std::max(kTakt, warteSekunden * 1000));
        return;
    }
    QSettings s;
    QStringList l = s.value(rueckzugSchluessel()).toStringList();
    l.removeAll(eventId);
    l.isEmpty() ? s.remove(rueckzugSchluessel()) : s.setValue(rueckzugSchluessel(), l);
    QFile::remove(standDatei(eventId.toStdString()));
    m_aufraeumen.start(m_ruhe.interval());
}

// Die Kennung ist vertraulich und gehört in keinen Dateinamen.
QString HeatdrawAusgabe::standDatei(const std::string &eventId) const
{
    const QByteArray h = QCryptographicHash::hash(QByteArray::fromStdString(eventId), QCryptographicHash::Sha256).toHex().left(32);
    return QDir(m_ordner).filePath(QString::fromLatin1(h) + QStringLiteral(".json"));
}

// Scheitert das Schreiben, ist nichts verloren: Beim nächsten Mal nennt der Server seine Version.
void HeatdrawAusgabe::sichere(const HeatdrawStand &s) const
{
    const QByteArray neu = s.alsJson();
    QDir().mkpath(m_ordner);
    QSaveFile f(standDatei(m_laufend));
    if (f.open(QIODevice::WriteOnly) && f.write(neu) == neu.size())
        f.commit();
}

} // namespace tz
