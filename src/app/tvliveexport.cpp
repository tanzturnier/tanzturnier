#include "tvliveexport.h"

#include <QFileInfo>
#include <QSettings>

namespace tz {

namespace {

constexpr int kRuhe = 2 * 1000;        // nach der letzten Änderung
constexpr int kNeuversuch = 30 * 1000; // nach einem Fehler (Netzlaufwerk weg)

QString schluessel(const Veranstaltung &v, const char *name)
{
    return QStringLiteral("tvExport/veranstaltung/%1/%2").arg(QString::fromStdString(v.kennung), QLatin1String(name));
}

} // namespace

QString tvExportOrdner(const Veranstaltung &v)
{
    return v.kennung.empty() ? QString() : QSettings().value(schluessel(v, "ordner")).toString();
}

void speichereTvExportOrdner(const Veranstaltung &v, const QString &ordner, const QString &datei)
{
    if (v.kennung.empty())
        return;
    QSettings s;
    if (ordner.trimmed().isEmpty()) {
        s.remove(schluessel(v, "ordner"));
        s.remove(schluessel(v, "datei"));
        return;
    }
    s.setValue(schluessel(v, "ordner"), ordner.trimmed());
    s.setValue(schluessel(v, "datei"), datei);
}

TvLiveExport::TvLiveExport(const Veranstaltung &v, QObject *eltern) : QObject(eltern), m_v(v)
{
    m_pool.setMaxThreadCount(1);
    m_takt.setSingleShot(true);
    m_takt.setInterval(kRuhe);
    connect(&m_takt, &QTimer::timeout, this, [this] { ausloesen(); });
    m_neuversuch.setSingleShot(true);
    m_neuversuch.setInterval(kNeuversuch);
    connect(&m_neuversuch, &QTimer::timeout, this, [this] { ausloesen(); });
}

TvLiveExport::~TvLiveExport() { m_pool.waitForDone(); }

bool TvLiveExport::andereDatei() const
{
    const QString bisher = QSettings().value(schluessel(m_v, "datei")).toString();
    // Ein verschobenes Original gibt es am alten Ort nicht mehr: dann ist dies die Datei.
    return !m_datei.isEmpty() && !bisher.isEmpty() && QFileInfo::exists(bisher)
           && QFileInfo(bisher).canonicalFilePath() != QFileInfo(m_datei).canonicalFilePath();
}

void TvLiveExport::aenderung()
{
    if (!tvExportOrdner(m_v).isEmpty() && !andereDatei())
        m_takt.start(); // beginnt bei jeder Änderung neu
    else
        m_takt.stop();
}

bool TvLiveExport::ausloesen()
{
    m_takt.stop();
    m_neuversuch.stop();
    const QString ordner = tvExportOrdner(m_v);
    if (ordner.isEmpty() || andereDatei())
        return false;
    if (m_laeuft) {
        m_nochmal = true;
        return true;
    }
    m_nochmal = false;
    if (!m_datei.isEmpty())
        QSettings().setValue(schluessel(m_v, "datei"), m_datei);
    const QString ziel = QString::fromStdString(m_v.kennung) + QLatin1Char('|') + ordner;
    if (ziel != m_ziel) {
        m_ziel = ziel;
        m_stand.clear();
        m_fehlerGemeldet = false;
    }
    TvExportPlan plan = planeTvExport(m_v, ordner);
    const std::map<QString, QByteArray> stand = plan.dateien;
    for (const auto &[name, inhalt] : m_stand)
        if (const auto it = plan.dateien.find(name); it != plan.dateien.end() && it->second == inhalt)
            plan.dateien.erase(it);
    m_laeuft = true;
    m_pool.start([this, plan = std::move(plan), lauf = ++m_lauf, stand] {
        const TvExportErgebnis erg = schreibeTvExport(plan);
        QMetaObject::invokeMethod(this, [this, lauf, stand, erg] { fertig(lauf, stand, erg); }, Qt::QueuedConnection);
    });
    return true;
}

void TvLiveExport::fertig(int lauf, const std::map<QString, QByteArray> &stand, const TvExportErgebnis &erg)
{
    if (lauf != m_lauf)
        return; // schliesseAb() hat schon einen neueren Stand geschrieben
    m_laeuft = false;
    if (erg.ok)
        m_stand = stand;
    else
        m_stand.clear(); // beim nächsten Mal alles schreiben
    if (erg.ok) {
        if (m_fehlerGemeldet)
            emit meldung(tr("TV-Grafik-Export läuft wieder."), false);
        m_fehlerGemeldet = false;
    } else if (!m_fehlerGemeldet) {
        m_fehlerGemeldet = true;
        emit meldung(tr("TV-Grafik-Export fehlgeschlagen, das Programm versucht es weiter: %1").arg(erg.fehler.value(0)), true);
    }
    emit geschrieben(erg.dateien);
    if (m_nochmal)
        ausloesen();
    else if (!erg.ok)
        m_neuversuch.start();
}

void TvLiveExport::schliesseAb(int ms)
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
