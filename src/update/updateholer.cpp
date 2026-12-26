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
    // Erst alle Verzeichnisse, dann die Pakete: So steht von Anfang an fest, wie viele es sind.
    connect(&m_dienst, &Updatedienst::geprueft, this, [this](const Updateauskunft &a) {
        using Z = Eintrag::Zustand;
        const Updateangebot &x = a.angebot;
        if (a.art == Updateauskunft::Art::Fehler)
            setze(m_fragt, {Z::Fehlt, {}, -1, false, a.fehler});
        else if (a.art != Updateauskunft::Art::Neu)
            setze(m_fragt, {Z::KeinPaket, {}, -1, false, {}});
        else if (m_spiegel->hat(x.system, x.version))
            setze(m_fragt, {Z::Da, x.version, -1, false, {}});
        else {
            setze(m_fragt, {Z::Geplant, x.version, -1, false, {}});
            m_zuLaden.append(x);
        }
        pruefeNaechstes();
    });
    connect(&m_holer, &Updateholer::fortschritt, this, [this](qint64 n, qint64 gesamt, bool ausNetz) {
        setze(m_aktuell.system, {Eintrag::Zustand::Laedt, m_aktuell.version, gesamt > 0 ? int(n * 100 / gesamt) : -1, ausNetz, {}});
    });
    connect(&m_holer, &Updateholer::wartet, this, [this](int prozent) {
        setze(m_aktuell.system, {Eintrag::Zustand::Wartet, m_aktuell.version, prozent, true, {}});
    });
    connect(&m_holer, &Updateholer::geladen, this, [this] {
        m_holer.brichAb(); // liegt in der Ablage, die Datei daneben kann weg
        const bool da = m_spiegel->hat(m_aktuell.system, m_aktuell.version);
        m_hatGeladen = m_hatGeladen || da;
        setze(m_aktuell.system, {da ? Eintrag::Zustand::Da : Eintrag::Zustand::Fehlt, m_aktuell.version, -1, false,
                                 da ? QString() : tr("Das Paket lässt sich nicht speichern.")});
        naechstes();
    });
    connect(&m_holer, &Updateholer::fehlgeschlagen, this, [this](const QString &fehler) {
        qInfo("Update-Vorrat: %s", qPrintable(fehler));
        setze(m_aktuell.system, {Eintrag::Zustand::Fehlt, m_aktuell.version, -1, false,
                                 m_getaktet ? tr("Getaktete Verbindung: Es wird nichts aus dem Internet geladen.") : fehler});
        naechstes();
    });
}

void Updatevorrat::starte()
{
    if (m_laeuft || !m_spiegel->aktiv())
        return;
    m_laeuft = true;
    m_hatGeladen = false;
    m_zuLaden.clear();
    m_stand.clear();
    m_getaktet = getaktet();
    m_offen = updateSysteme();
    for (const QString &s : std::as_const(m_offen))
        m_stand.insert(s, {});
    if (const qsizetype i = m_offen.indexOf(updateSystem()); i > 0)
        m_offen.move(i, 0); // das eigene zuerst: Danach fragen die Nachbarn am ehesten
    emit geaendert();
    pruefeNaechstes();
}

void Updatevorrat::setze(const QString &system, const Eintrag &e)
{
    Eintrag &alt = m_stand[system];
    const bool gleich = alt.zustand == e.zustand && alt.version == e.version && alt.prozent == e.prozent && alt.ausNetz == e.ausNetz
                        && alt.grund == e.grund;
    alt = e;
    if (!gleich)
        emit geaendert();
}

void Updatevorrat::pruefeNaechstes()
{
    if (m_offen.isEmpty()) {
        naechstes();
        return;
    }
    m_fragt = m_offen.takeFirst();
    m_dienst.pruefe(m_fragt, QStringLiteral("0"));
}

void Updatevorrat::naechstes()
{
    while (!m_zuLaden.isEmpty()) {
        m_aktuell = m_zuLaden.takeFirst();
        if (QStorageInfo(m_spiegel->ordner()).bytesAvailable() < m_aktuell.groesse + kFreiBleiben) {
            setze(m_aktuell.system, {Eintrag::Zustand::Fehlt, m_aktuell.version, -1, false, tr("Zu wenig freier Speicherplatz.")});
            continue;
        }
        m_holer.hole(m_aktuell, !m_getaktet);
        return;
    }
    m_laeuft = false;
    emit fertig();
    emit geaendert();
}

void Updatevorrat::brichAb()
{
    m_offen.clear();
    m_zuLaden.clear();
    m_dienst.brichAb();
    m_holer.brichAb();
    m_laeuft = false;
    m_stand.clear();
    emit geaendert();
}

} // namespace tz
