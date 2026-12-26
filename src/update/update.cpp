#include "update.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSslError>
#include <QSysInfo>
#include <QVersionNumber>

#include <openssl/evp.h>

namespace tz {

namespace {

// Öffentlicher Schlüssel zu ~/.config/tanzturnier/update-signatur.pem (docs/updates.md).
constexpr char kSchluessel[] = "098c6a0be899e81761c8652cdc702cd4508311a50f5d3c58b4ef3354230747c7";
constexpr char kVorVorgaben[] = "26.1226.1234"; // letzter Stand vor ADR-34
constexpr qint64 kVerzeichnisMax = 256 * 1024;
constexpr qint64 kPaketMax = qint64(1) << 30;
constexpr qint64 kTempoFenster = 5000; // ms, über die das Tempo gemittelt wird
constexpr qint64 kTempoMindestens = 1000;

bool unterschriftGilt(const QByteArray &daten, const QByteArray &signatur, const QByteArray &schluessel)
{
    if (signatur.size() != 64 || schluessel.size() != 32)
        return false;
    const auto roh = [](const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); };
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pk(
        EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, roh(schluessel), size_t(schluessel.size())), &EVP_PKEY_free);
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> k(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
    return pk && k && EVP_DigestVerifyInit(k.get(), nullptr, nullptr, nullptr, pk.get()) == 1
           && EVP_DigestVerify(k.get(), roh(signatur), size_t(signatur.size()), roh(daten), size_t(daten.size())) == 1;
}

bool adresseErlaubt(const QUrl &u)
{
    const bool hier = u.host() == QLatin1String("127.0.0.1") || u.host() == QLatin1String("localhost");
    return u.isValid() && (u.scheme() == QLatin1String("https") || (hier && u.scheme() == QLatin1String("http")));
}

QNetworkRequest anfrage(const QUrl &u, bool nachbar)
{
    QNetworkRequest a(u);
    a.setHeader(QNetworkRequest::UserAgentHeader,
                QStringLiteral("Tanzturnier/%1 (%2)").arg(QCoreApplication::applicationVersion(), updateSystem()));
    a.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    a.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    a.setTransferTimeout(nachbar ? 8000 : 20000); // Stillstand, nicht Gesamtdauer
    return a;
}

} // namespace

QString updateSystem()
{
    const bool x64 = QSysInfo::buildCpuArchitecture() == QLatin1String("x86_64");
#if defined(Q_OS_MACOS)
    return x64 ? QStringLiteral("mac-intel") : QStringLiteral("mac");
#elif defined(Q_OS_WIN)
    return x64 ? QStringLiteral("windows-x64") : QStringLiteral("windows-arm64");
#else
    if (!x64)
        return QStringLiteral("linux-") + QSysInfo::buildCpuArchitecture(); // dafür gibt es keine Pakete
    if (qEnvironmentVariableIsSet("APPIMAGE"))
        return QStringLiteral("linux-appimage");
    return QFile::exists(QStringLiteral("/etc/debian_version")) ? QStringLiteral("linux-deb") : QStringLiteral("linux-rpm");
#endif
}

bool neuereVersion(const QString &angebot, const QString &installiert)
{
    qsizetype ende = 0;
    const QVersionNumber a = QVersionNumber::fromString(angebot, &ende);
    if (a.isNull() || ende != angebot.size())
        return false;
    const QVersionNumber b = QVersionNumber::fromString(installiert);
    return !b.isNull() && a > b;
}

bool vorgabeErlaubt(const QString &version) { return neuereVersion(version, QString::fromLatin1(kVorVorgaben)); }

QByteArray unterschreibeVerzeichnis(const QByteArray &daten, const QByteArray &privat)
{
    if (privat.size() != 32)
        return {};
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pk(
        EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, nullptr, reinterpret_cast<const unsigned char *>(privat.constData()), 32),
        &EVP_PKEY_free);
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> k(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
    QByteArray s(64, '\0');
    size_t n = 64;
    if (!pk || !k || EVP_DigestSignInit(k.get(), nullptr, nullptr, nullptr, pk.get()) != 1
        || EVP_DigestSign(k.get(), reinterpret_cast<unsigned char *>(s.data()), &n,
                          reinterpret_cast<const unsigned char *>(daten.constData()), size_t(daten.size())) != 1)
        return {};
    return QJsonDocument(QJsonObject{{QStringLiteral("daten"), QString::fromLatin1(daten.toBase64())},
                                     {QStringLiteral("signatur"), QString::fromLatin1(s.toBase64())}}).toJson();
}

void Ladetempo::melde(qint64 ms, qint64 bytes)
{
    m_messungen.push_back({ms, bytes});
    while (m_messungen.size() > 2 && ms - m_messungen[1].ms >= kTempoFenster)
        m_messungen.pop_front();
}

qint64 Ladetempo::bytesJeSekunde() const
{
    if (m_messungen.empty())
        return -1;
    const qint64 ms = m_messungen.back().ms - m_messungen.front().ms;
    return ms < kTempoMindestens ? -1 : (m_messungen.back().bytes - m_messungen.front().bytes) * 1000 / ms;
}

qint64 Ladetempo::restSekunden(qint64 gesamt) const
{
    const qint64 tempo = bytesJeSekunde();
    if (tempo <= 0)
        return -1;
    const qint64 rest = qMax<qint64>(0, gesamt - m_messungen.back().bytes);
    return (rest + tempo - 1) / tempo;
}

Updatedienst::Updatedienst(QObject *eltern) : QObject(eltern) {}
Updatedienst::~Updatedienst() { brichAb(); }

QUrl Updatedienst::verzeichnisUrl(const QString &system, const QString &version)
{
    QString u = qEnvironmentVariable("TANZTURNIER_UPDATE_URL", QStringLiteral("https://download.tanzturnier.app/"));
    if (!u.endsWith(QLatin1Char('/')))
        u += QLatin1Char('/');
    return QUrl(u + system + QLatin1Char('/') + (version.isEmpty() ? QStringLiteral("aktuell") : version) + QStringLiteral(".json"));
}

QUrl Updatedienst::downloadSeite() { return QUrl(QStringLiteral("https://download.tanzturnier.app/")); }

Updateauskunft Updatedienst::lies(const QByteArray &huelle, const QUrl &quelle, const QString &system,
                                  const QString &installiert, const QByteArray &schluessel)
{
    Updateauskunft r;
    const QJsonObject h = QJsonDocument::fromJson(huelle).object();
    const QByteArray daten = QByteArray::fromBase64(h.value(QLatin1String("daten")).toString().toLatin1());
    const QByteArray signatur = QByteArray::fromBase64(h.value(QLatin1String("signatur")).toString().toLatin1());
    if (daten.isEmpty()) {
        r.fehler = tr("Die Antwort des Update-Servers ist nicht lesbar.");
        return r;
    }
    if (!unterschriftGilt(daten, signatur, schluessel.isEmpty() ? QByteArray::fromHex(kSchluessel) : schluessel)) {
        r.fehler = tr("Die Angaben des Update-Servers sind nicht gültig unterschrieben. Es wird nichts installiert.");
        return r;
    }
    const QJsonObject e = QJsonDocument::fromJson(daten).object();
    // Das System steht mit unter der Unterschrift: Ein Paket lässt sich nicht für ein anderes ausgeben.
    if (e.value(QLatin1String("programm")).toString() != QLatin1String("tanzturnier")
        || e.value(QLatin1String("system")).toString() != system) {
        r.fehler = tr("Die Angaben des Update-Servers passen nicht zu diesem Programm.");
        return r;
    }
    Updateangebot a;
    a.version = e.value(QLatin1String("version")).toString();
    if (!neuereVersion(a.version, installiert)) {
        r.art = Updateauskunft::Art::Aktuell;
        return r;
    }
    // Nur ein Dateiname neben dem Verzeichnis: kein fremder Rechner, kein anderer Ordner.
    static const QRegularExpression pfad(QStringLiteral("^[A-Za-z0-9_-][A-Za-z0-9._-]*$"));
    const QString datei = e.value(QLatin1String("datei")).toString();
    a.url = quelle.resolved(QUrl(datei));
    a.groesse = qint64(e.value(QLatin1String("groesse")).toDouble());
    a.sha256 = QByteArray::fromHex(e.value(QLatin1String("sha256")).toString().toLatin1());
    a.hinweise = e.value(QLatin1String("hinweise")).toString();
    if (!pfad.match(datei).hasMatch() || a.groesse <= 0 || a.groesse > kPaketMax || a.sha256.size() != 32) {
        r.fehler = tr("Die Angaben zum Update sind unvollständig.");
        return r;
    }
    a.system = system;
    a.huelle = huelle;
    r.art = Updateauskunft::Art::Neu;
    r.angebot = a;
    return r;
}

void Updatedienst::pruefe(const QString &system, const QString &installiert)
{
    if (m_antwort)
        return;
    const QUrl url = verzeichnisUrl(system);
    if (!adresseErlaubt(url)) {
        emit geprueft({Updateauskunft::Art::Fehler, {}, tr("Die Adresse des Update-Servers ist ungültig.")});
        return;
    }
    frage(url, false, system, installiert);
}

void Updatedienst::pruefeVersion(const QString &system, const QString &version)
{
    if (m_antwort)
        return;
    // Die Version wird Teil der Adresse und kommt aus dem Netz: nur Ziffern und Punkte.
    const QUrl url = verzeichnisUrl(system, version);
    if (!neuereVersion(version, QStringLiteral("0")) || !adresseErlaubt(url)) {
        emit geprueft({Updateauskunft::Art::Fehler, {}, tr("Die Adresse des Update-Servers ist ungültig.")});
        return;
    }
    frage(url, false, system, QStringLiteral("0"), version);
}

void Updatedienst::pruefeNachbarVersion(const QUrl &verzeichnis, const QString &system, const QString &version)
{
    if (!m_antwort)
        frage(verzeichnis, true, system, QStringLiteral("0"), version);
}

void Updatedienst::pruefeNachbar(const QUrl &verzeichnis, const QString &system, const QString &installiert)
{
    if (!m_antwort)
        frage(verzeichnis, true, system, installiert);
}

void Updatedienst::frage(const QUrl &url, bool nachbar, const QString &system, const QString &installiert, const QString &genau)
{
    // Ein Rechner im selben Netz ist nie über einen Proxy zu erreichen.
    m_netz.setProxy(nachbar ? QNetworkProxy::NoProxy : QNetworkProxy::DefaultProxy);
    QNetworkReply *antwort = m_netz.get(anfrage(url, nachbar));
    m_antwort = antwort;
    connect(antwort, &QNetworkReply::downloadProgress, antwort, [antwort](qint64 n) {
        if (n > kVerzeichnisMax)
            antwort->abort();
    });
    connect(antwort, &QNetworkReply::finished, this, [this, antwort, nachbar, system, installiert, genau] {
        antwort->deleteLater();
        m_antwort = nullptr;
        if (antwort->error() == QNetworkReply::ContentNotFoundError) {
            // Vor ADR-34 hochgeladen: Dann steht die Version nur in aktuell.json, solange sie die neueste ist.
            if (!nachbar && !genau.isEmpty() && antwort->request().url() != verzeichnisUrl(system)) {
                frage(verzeichnisUrl(system), false, system, installiert, genau);
                return;
            }
            emit geprueft({Updateauskunft::Art::KeinPaket, {}, {}});
            return;
        }
        if (antwort->error() != QNetworkReply::NoError) {
            emit geprueft({Updateauskunft::Art::Fehler, {},
                           tr("Der Update-Server ist nicht erreichbar. Besteht eine Internetverbindung?")});
            return;
        }
        const Updateauskunft r = lies(antwort->readAll(), verzeichnisUrl(system), system,
                                      installiert.isEmpty() ? QCoreApplication::applicationVersion() : installiert, m_schluessel);
        const bool andere = !genau.isEmpty() && r.art == Updateauskunft::Art::Neu && r.angebot.version != genau;
        emit geprueft(andere ? Updateauskunft{Updateauskunft::Art::KeinPaket, {}, {}} : r);
    });
}

void Updatedienst::lade(const Updateangebot &a, const QUrl &quelle, bool nachbar)
{
    if (m_antwort)
        return;
    m_angebot = a;
    m_summe.reset();
    // Eigener Ordner nur für diesen Benutzer; verschwindet mit diesem Objekt, außer nach behalteDatei().
    m_ordner = std::make_unique<QTemporaryDir>((m_ablage.isEmpty() ? QDir::tempPath() : m_ablage)
                                                + QStringLiteral("/tanzturnier-update-XXXXXX"));
    m_datei.setFileName(m_ordner->filePath(a.url.fileName()));
    if (!m_ordner->isValid() || !m_datei.open(QIODevice::WriteOnly)) {
        emit fehlgeschlagen(tr("Das Update lässt sich nicht speichern: %1").arg(m_datei.errorString()));
        return;
    }
    m_netz.setProxy(nachbar ? QNetworkProxy::NoProxy : QNetworkProxy::DefaultProxy);
    QNetworkReply *antwort = m_netz.get(anfrage(quelle, nachbar));
    m_antwort = antwort;
    connect(antwort, &QNetworkReply::readyRead, this, &Updatedienst::schreibe);
    connect(antwort, &QNetworkReply::finished, this, &Updatedienst::beendet);
}

void Updatedienst::schreibe()
{
    const QByteArray b = m_antwort->readAll();
    m_summe.addData(b);
    if (m_datei.write(b) != b.size() || m_datei.pos() > m_angebot.groesse) {
        m_antwort->abort(); // -> beendet()
        return;
    }
    emit fortschritt(m_datei.pos(), m_angebot.groesse);
}

void Updatedienst::beendet()
{
    QNetworkReply *antwort = m_antwort;
    if (!antwort)
        return;
    if (antwort->error() == QNetworkReply::NoError && antwort->bytesAvailable() > 0)
        schreibe();
    antwort->deleteLater();
    m_antwort = nullptr;
    const bool geschrieben = m_datei.flush() && m_datei.error() == QFileDevice::NoError;
    const QString schreibfehler = m_datei.errorString();
    const qint64 groesse = m_datei.size();
    m_datei.close();
    QString fehler;
    if (!geschrieben)
        fehler = tr("Das Update lässt sich nicht speichern: %1").arg(schreibfehler);
    else if (antwort->error() != QNetworkReply::NoError && groesse <= m_angebot.groesse)
        fehler = tr("Das Herunterladen wurde unterbrochen. Bitte später erneut versuchen.");
    else if (groesse != m_angebot.groesse || m_summe.result() != m_angebot.sha256)
        fehler = tr("Die heruntergeladene Datei ist beschädigt. Es wird nichts installiert.");
    if (!fehler.isEmpty()) {
        m_ordner.reset();
        emit fehlgeschlagen(fehler);
        return;
    }
    emit geladen(m_datei.fileName());
}

void Updatedienst::behalteDatei()
{
    if (m_ordner)
        m_ordner->setAutoRemove(false);
}

void Updatedienst::brichAb()
{
    if (QNetworkReply *antwort = m_antwort) {
        m_antwort = nullptr;
        antwort->disconnect(this);
        antwort->abort();
        antwort->deleteLater();
    }
    m_datei.close();
    m_ordner.reset();
}

} // namespace tz
