#include "feedausgabe.h"

#include "kern/qsatz.h"
#include "anzeigenamen.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

namespace tz {

namespace {

constexpr int kRuhe = 2 * 1000;        // nach der letzten Änderung
constexpr int kNeuversuch = 30 * 1000; // nach einem Fehler (Netzlaufwerk weg)

QString schluessel(const Veranstaltung &v, FeedZugang z, const char *name)
{
    return QStringLiteral("ergebnisdaten/veranstaltung/%1/%2/%3").arg(QString::fromStdString(v.kennung), feedZugangName(z), QLatin1String(name));
}

} // namespace

FeedEinstellung ladeFeedEinstellung(const Veranstaltung &v, FeedZugang z)
{
    FeedEinstellung e;
    if (v.kennung.empty())
        return e;
    const QSettings s;
    e.ordner = s.value(schluessel(v, z, "ordner")).toString();
    e.an = !e.ordner.isEmpty() && s.value(schluessel(v, z, "an"), false).toBool();
    e.einzelwertungen = s.value(schluessel(v, z, "einzelwertungen"), true).toBool();
    e.xml = s.value(schluessel(v, z, "xml"), false).toBool();
    return e;
}

void speichereFeedEinstellung(const Veranstaltung &v, FeedZugang z, const FeedEinstellung &e, const QString &datei)
{
    if (v.kennung.empty())
        return;
    QSettings s;
    s.setValue(schluessel(v, z, "an"), e.an);
    s.setValue(schluessel(v, z, "ordner"), e.ordner.trimmed());
    s.setValue(schluessel(v, z, "einzelwertungen"), e.einzelwertungen);
    s.setValue(schluessel(v, z, "xml"), e.xml);
    s.setValue(schluessel(v, z, "datei"), datei);
}

FeedAusgabe::FeedAusgabe(const Veranstaltung &v, FeedZugang zugang, QObject *eltern)
    : QObject(eltern), m_v(v), m_zugang(zugang),
      m_zaehlerOrdner(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/ergebnisdaten"))
{
    m_pool.setMaxThreadCount(1);
    m_takt.setSingleShot(true);
    m_takt.setInterval(kRuhe);
    connect(&m_takt, &QTimer::timeout, this, [this] { ausloesen(); });
    m_neuversuch.setSingleShot(true);
    m_neuversuch.setInterval(kNeuversuch);
    connect(&m_neuversuch, &QTimer::timeout, this, [this] { ausloesen(); });
}

FeedAusgabe::~FeedAusgabe() { m_pool.waitForDone(); }

QString FeedAusgabe::name() const
{
    return m_zugang == FeedZugang::Regie ? tr("Ergebnisdaten für die Regie") : tr("Ergebnisdaten");
}

bool FeedAusgabe::andereDatei() const
{
    const QString bisher = QSettings().value(schluessel(m_v, m_zugang, "datei")).toString();
    // Ein verschobenes Original gibt es am alten Ort nicht mehr: dann ist dies die Datei.
    return !m_datei.isEmpty() && !bisher.isEmpty() && QFileInfo::exists(bisher)
           && QFileInfo(bisher).canonicalFilePath() != QFileInfo(m_datei).canonicalFilePath();
}

// Die Kennung kommt aus der Datei und gehört nicht ungeprüft in einen Pfad.
QString FeedAusgabe::zaehlerDatei() const
{
    const QByteArray h = QCryptographicHash::hash(QByteArray::fromStdString(m_v.kennung), QCryptographicHash::Sha256).toHex().left(32);
    return QDir(m_zaehlerOrdner).filePath(QString::fromLatin1(h) + u'-' + feedZugangName(m_zugang) + QStringLiteral(".json"));
}

bool FeedAusgabe::sichereZaehler(QString *fehler)
{
    const QByteArray neu = m_zaehler->alsJson();
    if (neu == m_zaehlerGesichert)
        return true;
    QDir().mkpath(m_zaehlerOrdner);
    QSaveFile f(zaehlerDatei());
    if (f.open(QIODevice::WriteOnly) && f.write(neu) == neu.size() && f.commit()) {
        m_zaehlerGesichert = neu;
        return true;
    }
    *fehler = QSATZ("Die Datei lässt sich nicht schreiben: %1").arg(QDir::toNativeSeparators(zaehlerDatei()));
    return false;
}

void FeedAusgabe::aenderung()
{
    if (ladeFeedEinstellung(m_v, m_zugang).an && !andereDatei()) {
        m_takt.start(); // beginnt bei jeder Änderung neu
    } else {
        m_takt.stop();
        m_neuversuch.stop();
        vonVorn();
    }
}

bool FeedAusgabe::ausloesen()
{
    m_takt.stop();
    m_neuversuch.stop();
    const FeedEinstellung e = ladeFeedEinstellung(m_v, m_zugang);
    if (!e.an || andereDatei())
        return false;
    if (m_laeuft) {
        m_nochmal = true;
        return true;
    }
    m_nochmal = false;
    if (!m_datei.isEmpty())
        QSettings().setValue(schluessel(m_v, m_zugang, "datei"), m_datei);
    if (const QString ziel = QString::fromStdString(m_v.kennung) + u'|' + e.ordner; ziel != m_ziel) {
        m_ziel = ziel;
        m_stand.clear();
        m_fehler.clear();
        m_zuletzt = {};
    }
    if (!m_zaehler || m_zaehlerFuer != m_v.kennung) {
        QFile f(zaehlerDatei());
        m_zaehler = f.open(QIODevice::ReadOnly) ? FeedStand::lies(f.readAll()) : std::nullopt;
        m_zaehlerGesichert = m_zaehler ? m_zaehler->alsJson() : QByteArray();
        if (!m_zaehler)
            m_zaehler = FeedStand::neu();
        m_zaehlerFuer = m_v.kennung;
    }
    FeedOptionen o;
    o.zugang = m_zugang;
    o.einzelwertungen = e.einzelwertungen;
    FeedPlan plan = m_zaehler->fuehreFort(m_v, m_zugang, feedDokumente(m_v, o), QDateTime::currentDateTime(), e.xml);
    plan.zielordner = e.ordner;
    plan.aufraeumen = m_stand.empty();
    std::map<QString, QByteArray> stand = plan.dateien;
    stand[QLatin1String(kFeedIndex)] = plan.index;
    for (const auto &[datei, inhalt] : m_stand) {
        if (const auto it = plan.dateien.find(datei); it != plan.dateien.end() && it->second == inhalt)
            plan.dateien.erase(it);
        else if (datei == QLatin1String(kFeedIndex) && inhalt == plan.index)
            plan.index.clear();
    }
    m_laeuft = true;
    const int lauf = ++m_lauf;
    FeedErgebnis ohne;
    if (!sichereZaehler(&ohne.fehler)) {
        QMetaObject::invokeMethod(this, [this, lauf, stand, ohne] { fertig(lauf, stand, ohne); }, Qt::QueuedConnection);
        return true;
    }
    m_pool.start([this, plan = std::move(plan), lauf, stand = std::move(stand)] {
        const FeedErgebnis erg = schreibeFeed(plan);
        QMetaObject::invokeMethod(this, [this, lauf, stand, erg] { fertig(lauf, stand, erg); }, Qt::QueuedConnection);
    });
    return true;
}

void FeedAusgabe::fertig(int lauf, const std::map<QString, QByteArray> &stand, const FeedErgebnis &erg)
{
    if (lauf != m_lauf)
        return; // schliesseAb() hat schon einen neueren Stand geschrieben
    m_laeuft = false;
    const bool warFehler = !m_fehler.isEmpty();
    m_fehler = erg.fehler;
    if (erg.ok) {
        m_stand = stand;
        m_zuletzt = QDateTime::currentDateTime();
        if (warFehler)
            emit meldung(tr("%1: Das Schreiben klappt wieder.").arg(name()), false);
    } else {
        m_stand.clear(); // beim nächsten Mal alles schreiben
        if (!warFehler)
            emit meldung(tr("%1 nicht geschrieben, das Programm versucht es weiter: %2").arg(name(), kernText(m_fehler)), true);
    }
    emit geschrieben(erg.dateien);
    emit standGeaendert();
    if (m_nochmal)
        ausloesen();
    else if (!erg.ok)
        m_neuversuch.start();
}

void FeedAusgabe::schliesseAb(int ms)
{
    m_neuversuch.stop();
    const bool offen = m_takt.isActive() || m_nochmal;
    m_takt.stop();
    m_nochmal = false;
    if (!m_pool.waitForDone(ms) || !offen)
        return; // Ordner antwortet nicht, oder alles ist geschrieben
    if (m_laeuft) { // fertig, aber die Rückmeldung steht noch aus: sie verfällt
        m_laeuft = false;
        m_stand.clear();
    }
    ausloesen();
    m_pool.waitForDone(ms);
}

} // namespace tz
