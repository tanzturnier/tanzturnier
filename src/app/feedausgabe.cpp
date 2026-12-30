#include "feedausgabe.h"

#include "kern/qsatz.h"
#include "kern/testmodus.h"
#include "upload/zugangsdaten.h"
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
    e.adresse = s.value(schluessel(v, z, "adresse")).toString();
    e.senden = !e.adresse.isEmpty() && s.value(schluessel(v, z, "senden"), false).toBool();
    e.sendenXml = s.value(schluessel(v, z, "sendenXml"), false).toBool();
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
    s.setValue(schluessel(v, z, "senden"), e.senden);
    s.setValue(schluessel(v, z, "adresse"), e.adresse.trimmed());
    s.setValue(schluessel(v, z, "sendenXml"), e.sendenXml);
    s.setValue(schluessel(v, z, "datei"), datei);
}

QString feedKonto(const Veranstaltung &v, FeedZugang z, const QString &adresse)
{
    const QUrl u = feedAdresse(adresse);
    return u.isValid() ? QStringLiteral("ergebnisdaten|%1|%2|%3").arg(u.toString(), QString::fromStdString(v.kennung), feedZugangName(z)) : QString();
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
    connect(&m_sender, &FeedSender::standGeaendert, this, [this] {
        const FeedSender::Stand s = m_sender.stand();
        if (s == FeedSender::Stand::Fehler && !m_sendefehler)
            emit meldung(tr("%1 nicht gesendet: %2").arg(name(), m_sender.text()), true);
        else if (s == FeedSender::Stand::Aktuell && m_sendefehler)
            emit meldung(tr("%1: Das Senden klappt wieder.").arg(name()), false);
        if (s != FeedSender::Stand::Sendet)
            m_sendefehler = s == FeedSender::Stand::Fehler;
        emit standGeaendert();
    });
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
    const FeedEinstellung e = ladeFeedEinstellung(m_v, m_zugang);
    if ((e.an || e.senden) && !andereDatei()) {
        m_takt.start(); // beginnt bei jeder Änderung neu
    } else {
        m_takt.stop();
        m_neuversuch.stop();
        vonVorn();
        m_sender.halteAn();
    }
}

void FeedAusgabe::neueVeranstaltung(bool nurAnsicht)
{
    m_sender.halteAn();
    if (!nurAnsicht && ladeFeedEinstellung(m_v, m_zugang).senden)
        aenderung();
}

void FeedAusgabe::ladeZaehler()
{
    if (m_zaehler && m_zaehlerFuer == m_v.kennung)
        return;
    QFile f(zaehlerDatei());
    m_zaehler = f.open(QIODevice::ReadOnly) ? FeedStand::lies(f.readAll()) : std::nullopt;
    m_zaehlerGesichert = m_zaehler ? m_zaehler->alsJson() : QByteArray();
    if (!m_zaehler)
        m_zaehler = FeedStand::neu();
    m_zaehlerFuer = m_v.kennung;
}

FeedSendung FeedAusgabe::sendung() const
{
    return {QString::fromStdString(m_v.kennung), m_zaehler->stream(), feedZugangName(m_zugang), istTestveranstaltung(m_v), {}};
}

void FeedAusgabe::pruefeEmpfaenger(const FeedZiel &ziel)
{
    ladeZaehler();
    QString fehler;
    if (sichereZaehler(&fehler)) // auch das Lebenszeichen nennt den `stream`
        m_sender.pruefe(ziel, sendung());
    else
        emit m_sender.geprueft(false, kernText(fehler));
}

void FeedAusgabe::sende(const FeedEinstellung &e, const std::vector<FeedDokument> &dokumente)
{
    FeedSendung s = sendung();
    // Dieselben Fassungen wie in den Dateien: Ohne neuen Inhalt vergibt fuehreFort() keine neue Version.
    for (auto &[datei, inhalt] : m_zaehler->fuehreFort(m_v, m_zugang, dokumente, QDateTime::currentDateTime(), e.sendenXml).dateien)
        if (datei.endsWith(QLatin1String(".xml")) == e.sendenXml)
            s.dokumente[datei] = inhalt;
    const QString konto = feedKonto(m_v, m_zugang, e.adresse);
    m_sender.sende({e.adresse, konto.isEmpty() ? QString() : geheimspeicher().lies(konto, false).value_or(QString()), e.sendenXml}, s);
}

bool FeedAusgabe::ausloesen()
{
    m_takt.stop();
    m_neuversuch.stop();
    const FeedEinstellung e = ladeFeedEinstellung(m_v, m_zugang);
    if ((!e.an && !e.senden) || andereDatei()) {
        m_sender.halteAn();
        return false;
    }
    if (!e.senden)
        m_sender.halteAn();
    if (m_laeuft && !e.senden) {
        m_nochmal = true;
        return true;
    }
    if (!m_datei.isEmpty())
        QSettings().setValue(schluessel(m_v, m_zugang, "datei"), m_datei);
    if (const QString ziel = QString::fromStdString(m_v.kennung) + u'|' + e.ordner; !m_laeuft && ziel != m_ziel) {
        m_ziel = ziel;
        m_stand.clear();
        m_fehler.clear();
        m_zuletzt = {};
    }
    ladeZaehler();
    FeedOptionen o;
    o.zugang = m_zugang;
    o.einzelwertungen = e.einzelwertungen;
    const std::vector<FeedDokument> dokumente = feedDokumente(m_v, o);
    FeedPlan plan = m_zaehler->fuehreFort(m_v, m_zugang, dokumente, QDateTime::currentDateTime(), e.xml);
    FeedErgebnis ohne;
    const bool gesichert = sichereZaehler(&ohne.fehler);
    if (gesichert && e.senden)
        sende(e, dokumente);
    if (m_laeuft) { // der Ordner ist noch beschäftigt
        m_nochmal = true;
        return true;
    }
    m_nochmal = false;
    if (gesichert && !e.an) { // nur senden
        const bool warFehler = !m_fehler.isEmpty();
        m_fehler.clear();
        if (warFehler)
            emit meldung(tr("%1: Das Schreiben klappt wieder.").arg(name()), false);
        emit standGeaendert();
        return true;
    }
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
    if (!gesichert) {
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
    const bool frei = m_pool.waitForDone(ms); // sonst antwortet der Ordner nicht
    if (offen) {
        if (frei && m_laeuft) { // fertig, aber die Rückmeldung steht noch aus: sie verfällt
            m_laeuft = false;
            m_stand.clear();
        }
        if (frei || ladeFeedEinstellung(m_v, m_zugang).senden)
            ausloesen();
        m_nochmal = false;
        if (frei)
            m_pool.waitForDone(ms);
    }
    m_sender.schliesseAb(ms);
}

} // namespace tz
