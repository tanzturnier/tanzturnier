#include "updateholer.h"

#include <QCoreApplication>
#include <QNetworkInformation>
#include <QStorageInfo>

namespace tz {

namespace {
constexpr int kWartetakt = 1000;                      // ms
constexpr int kNachbarnFragen = 5;
constexpr qint64 kFreiBleiben = qint64(2) << 30;      // Vorrat nur, wenn danach so viel Platz bleibt

// Mobilfunk oder Tarif mit Obergrenze. Unbekannt gilt als nein.
bool getaktet()
{
    return QNetworkInformation::loadBackendByFeatures(QNetworkInformation::Feature::Metered)
           && QNetworkInformation::instance()->isMetered();
}
} // namespace

Updateholer::Updateholer(Updatespiegel *spiegel, QObject *eltern) : QObject(eltern), m_spiegel(spiegel), m_dienst(this)
{
    m_warte.setSingleShot(true);
    connect(&m_warte, &QTimer::timeout, this, &Updateholer::suche);
    connect(&m_dienst, &Updatedienst::fortschritt, this, [this](qint64 n, qint64 gesamt) {
        if (m_weg == Weg::Internet && m_angemeldet && gesamt > 0)
            m_spiegel->beanspruche(m_angebot.system, m_angebot.version, int(n * 100 / gesamt));
        emit fortschritt(n, gesamt, m_weg == Weg::Netz);
    });
    connect(&m_dienst, &Updatedienst::geladen, this, [this](const QString &pfad) {
        m_spiegel->nimmAuf(m_angebot, pfad);
        if (m_angemeldet)
            m_spiegel->gibFrei(m_angebot.system);
        m_angemeldet = m_taetig = false;
        emit geladen(pfad);
    });
    connect(&m_dienst, &Updatedienst::fehlgeschlagen, this, [this](const QString &fehler) {
        if (m_weg == Weg::Internet)
            gescheitert(fehler);
        else
            suche(); // nächste Quelle
    });
    connect(&m_dienst, &Updatedienst::geprueft, this, [this](const Updateauskunft &a) {
        if (a.art != Updateauskunft::Art::Neu && (!m_verzeichnisse.isEmpty() || (!m_version.isEmpty() && !m_serverGefragt))) {
            frageNaechsten();
            return;
        }
        m_taetig = false;
        emit geprueft(a);
    });
}

void Updateholer::hole(const Updateangebot &a, bool internetErlaubt)
{
    if (m_taetig)
        return;
    m_taetig = true;
    m_angebot = a;
    m_internet = internetErlaubt;
    m_versucht.clear();
    // Auf demselben Datenträger wie die Ablage: Das Paket kommt dann ohne Kopieren hinein.
    m_dienst.setzeAblage(m_spiegel->aktiv() ? m_spiegel->ordner() : QString());
    suche();
}

void Updateholer::suche()
{
    m_weg = Weg::Netz;
    const auto quellen = m_spiegel->quellen(m_angebot);
    for (const Updatespiegel::Quelle &q : quellen) {
        if (m_versucht.contains(q.rechner))
            continue;
        m_versucht.insert(q.rechner);
        if (m_angemeldet)
            m_spiegel->gibFrei(m_angebot.system);
        m_angemeldet = false;
        m_dienst.ladeVonNachbar(m_angebot, q.url);
        return;
    }
    if (const auto stand = m_spiegel->andererLaedt(m_angebot.system, m_angebot.version)) {
        if (m_angemeldet)
            m_spiegel->gibFrei(m_angebot.system);
        m_angemeldet = false;
        m_warte.start(std::min(kWartetakt, m_spiegel->zeiten().takt));
        emit wartet(*stand);
        return;
    }
    if (!m_internet) {
        gescheitert(tr("Das Paket ist im lokalen Netz nicht vorhanden."));
        return;
    }
    if (m_spiegel->aktiv() && !m_angemeldet) {
        // Starten viele Rechner zugleich, soll nur einer laden.
        m_angemeldet = true;
        m_spiegel->beanspruche(m_angebot.system, m_angebot.version);
        m_warte.start(m_spiegel->zeiten().anmeldung);
        return;
    }
    m_weg = Weg::Internet;
    if (m_angemeldet)
        m_spiegel->beanspruche(m_angebot.system, m_angebot.version, 0);
    m_dienst.lade(m_angebot);
}

bool Updateholer::frageNachbarn(const QString &system)
{
    if (m_taetig)
        return false;
    m_verzeichnisse = m_spiegel->verzeichnisse(system, QCoreApplication::applicationVersion()).mid(0, kNachbarnFragen);
    if (m_verzeichnisse.isEmpty())
        return false;
    m_taetig = true;
    m_system = system;
    m_version.clear();
    m_dienst.setzeSchluessel(m_spiegel->schluessel());
    frageNaechsten();
    return true;
}

void Updateholer::frageVersion(const QString &version, const QString &system)
{
    if (m_taetig)
        return;
    m_verzeichnisse = m_spiegel->verzeichnisseFuer(system, version).mid(0, kNachbarnFragen);
    m_taetig = true;
    m_system = system;
    m_version = version;
    m_serverGefragt = false;
    m_dienst.setzeSchluessel(m_spiegel->schluessel());
    frageNaechsten();
}

void Updateholer::frageNaechsten()
{
    if (m_version.isEmpty()) {
        m_dienst.pruefeNachbar(m_verzeichnisse.takeFirst(), m_system);
    } else if (!m_verzeichnisse.isEmpty()) {
        m_dienst.pruefeNachbarVersion(m_verzeichnisse.takeFirst(), m_system, m_version);
    } else {
        m_serverGefragt = true;
        m_dienst.pruefeVersion(m_system, m_version);
    }
}

void Updateholer::gescheitert(const QString &fehler)
{
    if (m_angemeldet)
        m_spiegel->gibFrei(m_angebot.system);
    m_angemeldet = m_taetig = false;
    emit fehlgeschlagen(fehler);
}

void Updateholer::brichAb()
{
    m_warte.stop();
    m_dienst.brichAb();
    if (m_angemeldet)
        m_spiegel->gibFrei(m_angebot.system);
    m_angemeldet = m_taetig = false;
}

Updatevorrat::Updatevorrat(Updatespiegel *spiegel, QObject *eltern)
    : QObject(eltern), m_spiegel(spiegel), m_dienst(this), m_holer(spiegel, this)
{
    connect(&m_dienst, &Updatedienst::geprueft, this, [this](const Updateauskunft &a) {
        if (a.art != Updateauskunft::Art::Neu || m_spiegel->hat(a.angebot.system, a.angebot.version)
            || QStorageInfo(m_spiegel->ordner()).bytesAvailable() < a.angebot.groesse + kFreiBleiben) {
            naechstes();
            return;
        }
        m_holer.hole(a.angebot, !getaktet());
    });
    connect(&m_holer, &Updateholer::geladen, this, [this] {
        m_holer.brichAb(); // liegt in der Ablage, die Datei daneben kann weg
        naechstes();
    });
    connect(&m_holer, &Updateholer::fehlgeschlagen, this, [this](const QString &fehler) {
        qInfo("Update-Vorrat: %s", qPrintable(fehler));
        naechstes();
    });
}

void Updatevorrat::starte()
{
    if (m_laeuft || !m_spiegel->aktiv())
        return;
    m_laeuft = true;
    m_offen = updateSysteme();
    if (const qsizetype i = m_offen.indexOf(updateSystem()); i > 0)
        m_offen.move(i, 0); // das eigene zuerst: Danach fragen die Nachbarn am ehesten
    naechstes();
}

void Updatevorrat::naechstes()
{
    if (m_offen.isEmpty()) {
        m_laeuft = false;
        emit fertig();
        return;
    }
    m_dienst.pruefe(m_offen.takeFirst(), QStringLiteral("0"));
}

void Updatevorrat::brichAb()
{
    m_offen.clear();
    m_dienst.brichAb();
    m_holer.brichAb();
    m_laeuft = false;
}

} // namespace tz
