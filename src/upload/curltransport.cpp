#include "curltransport.h"
#include "kern/qsatz.h"

#include <QFile>
#include <QRegularExpression>
#include <QUrl>

#include <curl/curl.h>

#include <cstring>
#include <mutex>

namespace tz {

namespace {

void initialisiere()
{
    static std::once_flag einmal;
    std::call_once(einmal, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

bool sftp(const UploadZugang &z) { return z.protokoll == UploadProtokoll::Sftp; }

#if !defined(Q_OS_MACOS) && !defined(Q_OS_WIN)
// Linux: Ein mitgeliefertes libcurl kennt nur den Zertifikatspfad der Distribution,
// auf der es gebaut wurde. Fehlt er hier, den üblichen Pfad dieses Systems nehmen.
// Leer = Vorgabe von libcurl passt.
QByteArray zertifikatsdatei()
{
    static const QByteArray datei = [] {
        CURL *c = curl_easy_init();
        char *vorgabe = nullptr;
        bool vorhanden = false;
        if (c && curl_easy_getinfo(c, CURLINFO_CAINFO, &vorgabe) == CURLE_OK && vorgabe)
            vorhanden = QFile::exists(QString::fromLocal8Bit(vorgabe));
        if (c)
            curl_easy_cleanup(c);
        if (vorhanden)
            return QByteArray();
        for (const char *p : {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt",
                              "/etc/ssl/ca-bundle.pem", "/etc/pki/tls/cacert.pem", "/etc/ssl/cert.pem"})
            if (QFile::exists(QString::fromLatin1(p)))
                return QByteArray(p);
        return QByteArray();
    }();
    return datei;
}
#endif

// Server ohne Schema, Pfad, Benutzer oder Steuerzeichen; IPv6 in Klammern.
bool serverGueltig(const QString &s)
{
    static const QRegularExpression muster(QStringLiteral("^[A-Za-z0-9._:-]+$"));
    return muster.match(s).hasMatch();
}

QString hostTeil(const UploadZugang &z)
{
    const QString s = z.server.trimmed();
    return s.contains(QLatin1Char(':')) ? QLatin1Char('[') + s + QLatin1Char(']') : s;
}

// Keine Steuerzeichen in Pfaden (FTP-Befehle sind zeilenweise).
bool pfadGueltig(const QString &p)
{
    for (const QChar c : p)
        if (c.unicode() < 0x20 || c.unicode() == 0x7f)
            return false;
    return true;
}

// Pfad auf dem Server → URL-Pfad (Bestandteile kodiert).
QString urlPfad(const UploadZugang &z, const QString &pfad, bool verzeichnis)
{
    const bool absolut = pfad.startsWith(QLatin1Char('/'));
    QStringList teile;
    for (const QString &t : pfad.split(QLatin1Char('/'), Qt::SkipEmptyParts))
        teile << QString::fromLatin1(QUrl::toPercentEncoding(t));
    QString p = teile.join(QLatin1Char('/'));
    if (sftp(z))
        p = absolut ? QLatin1Char('/') + p : QStringLiteral("/~/") + p; // relativ = im Anmeldeverzeichnis
    else
        p = absolut ? QStringLiteral("/%2F") + p : QLatin1Char('/') + p; // FTP: %2F = Wurzel
    if (verzeichnis && !p.endsWith(QLatin1Char('/')))
        p += QLatin1Char('/');
    return p;
}

QByteArray url(const UploadZugang &z, const QString &pfad, bool verzeichnis)
{
    const QString schema = sftp(z) ? QStringLiteral("sftp") : QStringLiteral("ftp");
    return QStringLiteral("%1://%2:%3%4")
        .arg(schema, hostTeil(z))
        .arg(z.portOderVorgabe())
        .arg(urlPfad(z, pfad, verzeichnis))
        .toUtf8();
}

// Absoluter Pfad für einen Befehl (CURLOPT_QUOTE), für SFTP in
// Anführungszeichen. libcurl löst "/~/" in Anführungszeichen nicht auf, und
// eine wiederverwendete FTP-Verbindung steht noch im Verzeichnis der letzten
// Datei: relative Pfade deshalb hier mit dem Anmeldeverzeichnis ergänzen.
QByteArray befehlsPfad(const UploadZugang &z, const QString &pfad, const QString &anmeldeverzeichnis)
{
    QString p = pfad;
    if (!p.startsWith(QLatin1Char('/')))
        p = anmeldeverzeichnis + (anmeldeverzeichnis.endsWith(QLatin1Char('/')) ? QString() : QStringLiteral("/")) + p;
    if (sftp(z)) {
        p.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        p.replace(QLatin1Char('"'), QStringLiteral("\\\""));
        return (QLatin1Char('"') + p + QLatin1Char('"')).toUtf8();
    }
    return p.toUtf8();
}

struct Lesen {
    const QByteArray *daten;
    qsizetype pos = 0;
};

size_t liesUpload(char *ziel, size_t groesse, size_t anzahl, void *nutzer)
{
    auto *l = static_cast<Lesen *>(nutzer);
    const qsizetype rest = l->daten->size() - l->pos;
    const qsizetype n = std::min<qsizetype>(rest, static_cast<qsizetype>(groesse * anzahl));
    if (n > 0)
        std::memcpy(ziel, l->daten->constData() + l->pos, static_cast<size_t>(n));
    l->pos += n;
    return static_cast<size_t>(n);
}

// Kleine Datei lesen; alles über der Grenze bricht die Übertragung ab.
constexpr qsizetype kLesegrenze = 16 * 1024;
size_t sammle(char *daten, size_t groesse, size_t anzahl, void *nutzer)
{
    auto *ziel = static_cast<QByteArray *>(nutzer);
    const auto n = static_cast<qsizetype>(groesse * anzahl);
    if (ziel->size() + n > kLesegrenze)
        return 0;
    ziel->append(daten, n);
    return groesse * anzahl;
}

size_t verwerfe(char *, size_t groesse, size_t anzahl, void *) { return groesse * anzahl; }

int fortschritt(void *nutzer, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    const auto *abbruch = static_cast<const std::atomic<bool> *>(nutzer);
    return abbruch && abbruch->load() ? 1 : 0;
}

struct Probe {
    QString fingerabdruck;
    int typ = CURLKHTYPE_UNKNOWN;
};

int probeSchluessel(void *nutzer, int typ, const char *schluessel, size_t laenge)
{
    auto *p = static_cast<Probe *>(nutzer);
    p->fingerabdruck = hostschluesselFingerabdruck(QByteArray(schluessel, static_cast<qsizetype>(laenge)));
    p->typ = typ;
    return CURLKHMATCH_MISMATCH; // nie anmelden: nur lesen
}

// Lesbarer Fehler ohne Zugangsdaten.
UploadFehler fehlerAus(CURLcode code, const char *puffer, const UploadZugang &z, const QString &kennwort)
{
    QString detail = QString::fromUtf8(puffer).trimmed();
    if (detail.isEmpty())
        detail = QString::fromUtf8(curl_easy_strerror(code));
    if (!kennwort.isEmpty())
        detail.replace(kennwort, QStringLiteral("***"));
    detail.remove(QRegularExpression(QStringLiteral("[\\x00-\\x1f\\x7f]")));
    detail = detail.left(200);
    using A = UploadFehler::Art;
    A art = A::Datei;
    QString text;
    switch (code) {
    case CURLE_ABORTED_BY_CALLBACK:
        return {A::Abgebrochen, QSATZ("Hochladen abgebrochen."), {}};
    case CURLE_COULDNT_RESOLVE_HOST:
        art = A::Verbindung;
        text = QSATZ("Server „%1“ nicht gefunden.").arg(z.server.trimmed());
        break;
    case CURLE_COULDNT_CONNECT:
    case CURLE_OPERATION_TIMEDOUT:
    case CURLE_SEND_ERROR:
    case CURLE_RECV_ERROR:
    case CURLE_GOT_NOTHING:
    case CURLE_WEIRD_SERVER_REPLY:
    case CURLE_FTP_ACCEPT_TIMEOUT:
    case CURLE_FTP_CANT_GET_HOST:
    case CURLE_FTP_WEIRD_PASV_REPLY:
    case CURLE_SSH:
        art = A::Verbindung;
        text = QSATZ("Keine Verbindung zum Server (%1).").arg(detail);
        break;
    case CURLE_LOGIN_DENIED:
        art = A::Anmeldung;
        text = QSATZ("Anmeldung abgelehnt (Benutzer, Kennwort oder Schlüssel prüfen).");
        break;
    case CURLE_PEER_FAILED_VERIFICATION:
        if (sftp(z)) {
            art = A::HostschluesselGeaendert;
            text = QSATZ("Der Hostschlüssel des Servers stimmt nicht mit dem bestätigten überein. Verbindung "
                                  "abgebrochen, nichts übertragen.");
        } else {
            art = A::Zertifikat;
            text = QSATZ("Das TLS-Zertifikat des Servers ist ungültig oder nicht vertrauenswürdig (%1). "
                                  "Verbindung abgebrochen.")
                       .arg(detail);
        }
        break;
    case CURLE_SSL_CONNECT_ERROR: // Handschlag abgerissen (WLAN), das Zertifikat selbst meldet sich oben
        art = A::Verbindung;
        text = QSATZ("Sichere Verbindung (TLS) gescheitert (%1).").arg(detail);
        break;
    case CURLE_SSL_CACERT_BADFILE:
    case CURLE_SSL_CERTPROBLEM:
    case CURLE_SSL_ISSUER_ERROR:
        art = A::Zertifikat;
        text = QSATZ("Sichere Verbindung (TLS) gescheitert (%1).").arg(detail);
        break;
    case CURLE_USE_SSL_FAILED:
        art = A::Zertifikat;
        text = QSATZ("Der Server bietet keine verschlüsselte Verbindung (AUTH TLS) an. Ohne Verschlüsselung "
                              "wird nicht übertragen.");
        break;
    case CURLE_UNSUPPORTED_PROTOCOL:
    case CURLE_NOT_BUILT_IN:
    case CURLE_URL_MALFORMAT:
        art = A::Konfiguration;
        text = QSATZ("Angaben zum Server ungültig (%1).").arg(detail);
        break;
    case CURLE_REMOTE_DISK_FULL:
        text = QSATZ("Kein Platz mehr auf dem Server.");
        break;
    default:
        text = QSATZ("Vom Server abgelehnt (%1).").arg(detail);
        break;
    }
    return {art, text, {}};
}

} // namespace

struct CurlTransport::Impl {
    UploadZugang zugang;
    QString kennwort;
    QByteArray kennwortUtf8;
    QString fingerabdruck;
    QString anmeldeverzeichnis; // absolut, nach verbinde()
    CURL *curl = nullptr;
    char puffer[CURL_ERROR_SIZE] = {};

    // Gemeinsame Einstellungen jeder Anfrage. `probe`: nur Hostschlüssel lesen.
    void grundeinstellungen(CURL *c, const std::atomic<bool> *abbruch, bool probe, Probe *p)
    {
        puffer[0] = '\0';
        curl_easy_setopt(c, CURLOPT_ERRORBUFFER, puffer);
        curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(c, CURLOPT_VERBOSE, 0L);
        curl_easy_setopt(c, CURLOPT_PROXY, ""); // nie über einen Proxy aus der Umgebung
        curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 20L);
        curl_easy_setopt(c, CURLOPT_SERVER_RESPONSE_TIMEOUT, 30L);
        curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
        curl_easy_setopt(c, CURLOPT_TIMEOUT, 600L);
        curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, fortschritt);
        curl_easy_setopt(c, CURLOPT_XFERINFODATA, abbruch);
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, verwerfe);
        curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, sftp(zugang) ? "sftp" : "ftp");
        const QByteArray benutzer = zugang.benutzer.trimmed().toUtf8();
        curl_easy_setopt(c, CURLOPT_USERNAME, benutzer.constData()); // libcurl kopiert Zeichenketten
        if (sftp(zugang)) {
            if (probe) {
                curl_easy_setopt(c, CURLOPT_SSH_HOSTKEYFUNCTION, probeSchluessel);
                curl_easy_setopt(c, CURLOPT_SSH_HOSTKEYDATA, p);
                curl_easy_setopt(c, CURLOPT_SSH_AUTH_TYPES, static_cast<long>(CURLSSH_AUTH_PASSWORD));
                return; // keine Zugangsdaten
            }
            const QByteArray pin = fingerabdruck.toLatin1();
            curl_easy_setopt(c, CURLOPT_SSH_HOST_PUBLIC_KEY_SHA256, pin.constData());
            curl_easy_setopt(c, CURLOPT_NEW_FILE_PERMS, 0644L);
            curl_easy_setopt(c, CURLOPT_NEW_DIRECTORY_PERMS, 0755L);
            if (!zugang.schluesseldatei.trimmed().isEmpty()) {
                const QByteArray datei = zugang.schluesseldatei.trimmed().toLocal8Bit();
                curl_easy_setopt(c, CURLOPT_SSH_AUTH_TYPES, static_cast<long>(CURLSSH_AUTH_PUBLICKEY));
                curl_easy_setopt(c, CURLOPT_SSH_PRIVATE_KEYFILE, datei.constData());
                curl_easy_setopt(c, CURLOPT_SSH_PUBLIC_KEYFILE, ""); // aus dem privaten Schlüssel ableiten
                if (!kennwortUtf8.isEmpty())
                    curl_easy_setopt(c, CURLOPT_KEYPASSWD, kennwortUtf8.constData());
                return;
            }
            curl_easy_setopt(c, CURLOPT_SSH_AUTH_TYPES,
                             static_cast<long>(CURLSSH_AUTH_PASSWORD | CURLSSH_AUTH_KEYBOARD));
        } else {
            curl_easy_setopt(c, CURLOPT_USE_SSL, static_cast<long>(CURLUSESSL_ALL));
            curl_easy_setopt(c, CURLOPT_FTPSSLAUTH, static_cast<long>(CURLFTPAUTH_TLS));
            curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L);
            curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
            // Zertifikate des Systems (Schlüsselbund bzw. Windows-Zertifikatspeicher):
            // der Zertifikatspfad aus Homebrew bzw. vcpkg fehlt auf anderen Rechnern.
            curl_easy_setopt(c, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));
#else
            if (const QByteArray ca = zertifikatsdatei(); !ca.isEmpty())
                curl_easy_setopt(c, CURLOPT_CAINFO, ca.constData());
#endif
            curl_easy_setopt(c, CURLOPT_FTP_SKIP_PASV_IP, 1L);
            curl_easy_setopt(c, CURLOPT_FTP_USE_EPSV, 1L);
        }
        curl_easy_setopt(c, CURLOPT_PASSWORD, kennwortUtf8.constData());
    }

    bool fuehreAus(const std::atomic<bool> &abbruch, UploadFehler &fehler)
    {
        if (abbruch) {
            fehler = {UploadFehler::Art::Abgebrochen, QSATZ("Hochladen abgebrochen."), {}};
            return false;
        }
        const CURLcode code = curl_easy_perform(curl);
        if (code == CURLE_OK)
            return true;
        fehler = fehlerAus(code, puffer, zugang, kennwort);
        return false;
    }

    bool vorbereitet(UploadFehler &fehler)
    {
        if (!serverGueltig(zugang.server.trimmed())) {
            fehler = {UploadFehler::Art::Konfiguration,
                      QSATZ("Servername ungültig (nur Name oder Adresse, ohne „sftp://“ und Pfad)."), {}};
            return false;
        }
        if (sftp(zugang) && fingerabdruck.isEmpty()) {
            fehler = {UploadFehler::Art::HostschluesselUnbekannt,
                      QSATZ("Der Hostschlüssel des Servers ist noch nicht bestätigt."), {}};
            return false;
        }
        if (!curl) {
            fehler = {UploadFehler::Art::Konfiguration, QSATZ("libcurl nicht verfügbar."), {}};
            return false;
        }
        return true;
    }
};

CurlTransport::CurlTransport(UploadZugang zugang, QString kennwort, QString fingerabdruck) : d(new Impl)
{
    initialisiere();
    d->zugang = std::move(zugang);
    d->kennwort = std::move(kennwort);
    d->kennwortUtf8 = d->kennwort.toUtf8();
    d->fingerabdruck = std::move(fingerabdruck);
    d->curl = curl_easy_init();
}

CurlTransport::~CurlTransport()
{
    if (d->curl)
        curl_easy_cleanup(d->curl);
    d->kennwortUtf8.fill('\0');
    delete d;
}

bool CurlTransport::verbinde(UploadFehler &fehler)
{
    if (!d->vorbereitet(fehler))
        return false;
    curl_easy_reset(d->curl);
    d->grundeinstellungen(d->curl, &m_abbruch, false, nullptr);
    const QByteArray u = url(d->zugang, QString(), true); // Anmeldeverzeichnis
    curl_easy_setopt(d->curl, CURLOPT_URL, u.constData());
    curl_easy_setopt(d->curl, CURLOPT_NOBODY, 1L);
    if (!d->fuehreAus(m_abbruch, fehler))
        return false;
    const char *start = nullptr;
    if (curl_easy_getinfo(d->curl, CURLINFO_FTP_ENTRY_PATH, &start) == CURLE_OK && start)
        d->anmeldeverzeichnis = QString::fromUtf8(start);
    return true;
}

bool CurlTransport::lies(const QString &pfad, QByteArray &inhalt, bool &vorhanden, UploadFehler &fehler)
{
    inhalt.clear();
    vorhanden = false;
    if (!d->vorbereitet(fehler))
        return false;
    if (!pfadGueltig(pfad) || pfad.endsWith(QLatin1Char('/'))) {
        fehler = {UploadFehler::Art::Konfiguration, QSATZ("Ungültiger Pfad auf dem Server."), {}};
        return false;
    }
    if (m_abbruch) {
        fehler = {UploadFehler::Art::Abgebrochen, QSATZ("Hochladen abgebrochen."), {}};
        return false;
    }
    curl_easy_reset(d->curl);
    d->grundeinstellungen(d->curl, &m_abbruch, false, nullptr);
    const QByteArray u = url(d->zugang, pfad, false);
    curl_easy_setopt(d->curl, CURLOPT_URL, u.constData());
    curl_easy_setopt(d->curl, CURLOPT_WRITEFUNCTION, sammle);
    curl_easy_setopt(d->curl, CURLOPT_WRITEDATA, &inhalt);
    const CURLcode code = curl_easy_perform(d->curl);
    if (code == CURLE_OK || code == CURLE_WRITE_ERROR) { // größer als die Grenze: jedenfalls vorhanden
        vorhanden = true;
        return true;
    }
    // Datei fehlt; bei FTP meldet ein fehlendes Verzeichnis „kein Zugriff“ (CWD).
    if (code == CURLE_REMOTE_FILE_NOT_FOUND || (!sftp(d->zugang) && code == CURLE_REMOTE_ACCESS_DENIED))
        return true;
    fehler = fehlerAus(code, d->puffer, d->zugang, d->kennwort);
    return false;
}

bool CurlTransport::legeAb(const QString &pfad, const QByteArray &inhalt, UploadFehler &fehler)
{
    if (!d->vorbereitet(fehler))
        return false;
    if (!pfadGueltig(pfad) || pfad.endsWith(QLatin1Char('/'))) {
        fehler = {UploadFehler::Art::Konfiguration, QSATZ("Ungültiger Pfad auf dem Server."), {}};
        return false;
    }
    curl_easy_reset(d->curl);
    d->grundeinstellungen(d->curl, &m_abbruch, false, nullptr);
    const QByteArray u = url(d->zugang, pfad, false);
    Lesen l{&inhalt};
    curl_easy_setopt(d->curl, CURLOPT_URL, u.constData());
    curl_easy_setopt(d->curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(d->curl, CURLOPT_READFUNCTION, liesUpload);
    curl_easy_setopt(d->curl, CURLOPT_READDATA, &l);
    curl_easy_setopt(d->curl, CURLOPT_INFILESIZE_LARGE, static_cast<curl_off_t>(inhalt.size()));
    curl_easy_setopt(d->curl, CURLOPT_FTP_CREATE_MISSING_DIRS, static_cast<long>(CURLFTP_CREATE_DIR));
    return d->fuehreAus(m_abbruch, fehler);
}

bool CurlTransport::entferne(const QString &pfad, UploadFehler &fehler)
{
    if (!d->vorbereitet(fehler))
        return false;
    if (!pfadGueltig(pfad)) {
        fehler = {UploadFehler::Art::Konfiguration, QSATZ("Ungültiger Pfad auf dem Server."), {}};
        return false;
    }
    if (d->anmeldeverzeichnis.isEmpty() && !pfad.startsWith(QLatin1Char('/')) && !verbinde(fehler))
        return false;
    if (d->anmeldeverzeichnis.isEmpty() && !pfad.startsWith(QLatin1Char('/'))) {
        // Nie raten: ein falscher absoluter Pfad träfe eine andere Datei.
        fehler = {UploadFehler::Art::Datei, QSATZ("Der Server nennt sein Anmeldeverzeichnis nicht; bitte das Zielverzeichnis mit „/“ am Anfang angeben."), {}};
        return false;
    }
    curl_easy_reset(d->curl);
    d->grundeinstellungen(d->curl, &m_abbruch, false, nullptr);
    const QByteArray u = url(d->zugang, QString(), true);
    const QByteArray befehl =
        (sftp(d->zugang) ? QByteArray("rm ") : QByteArray("DELE ")) + befehlsPfad(d->zugang, pfad, d->anmeldeverzeichnis);
    curl_slist *liste = curl_slist_append(nullptr, befehl.constData());
    curl_easy_setopt(d->curl, CURLOPT_URL, u.constData());
    curl_easy_setopt(d->curl, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(d->curl, CURLOPT_QUOTE, liste);
    const bool ok = d->fuehreAus(m_abbruch, fehler);
    curl_easy_setopt(d->curl, CURLOPT_QUOTE, nullptr);
    curl_slist_free_all(liste);
    if (ok)
        return true;
    // Abgelehnt: War die Datei schon weg, ist das Ziel erreicht; sonst ein Fehler.
    if (fehler.art == UploadFehler::Art::Datei) {
        QByteArray egal;
        bool vorhanden = true;
        UploadFehler pruefung;
        if (lies(pfad, egal, vorhanden, pruefung) && !vorhanden) {
            fehler = {};
            return true;
        }
    }
    return false;
}

QString CurlTransport::holeHostschluessel(const UploadZugang &zugang, UploadFehler &fehler, const std::atomic<bool> *abbruch)
{
    initialisiere();
    if (zugang.protokoll != UploadProtokoll::Sftp)
        return {};
    if (!serverGueltig(zugang.server.trimmed())) {
        fehler = {UploadFehler::Art::Konfiguration, QSATZ("Servername ungültig."), {}};
        return {};
    }
    Impl d;
    d.zugang = zugang;
    d.curl = curl_easy_init();
    if (!d.curl) {
        fehler = {UploadFehler::Art::Konfiguration, QSATZ("libcurl nicht verfügbar."), {}};
        return {};
    }
    Probe p;
    d.grundeinstellungen(d.curl, abbruch, true, &p);
    const QByteArray u = url(zugang, QString(), true);
    curl_easy_setopt(d.curl, CURLOPT_URL, u.constData());
    curl_easy_setopt(d.curl, CURLOPT_NOBODY, 1L);
    const CURLcode code = curl_easy_perform(d.curl);
    curl_easy_cleanup(d.curl);
    d.curl = nullptr;
    if (!p.fingerabdruck.isEmpty())
        return p.fingerabdruck; // Abbruch nach dem Lesen ist gewollt
    fehler = fehlerAus(code == CURLE_OK ? CURLE_SSH : code, d.puffer, zugang, {});
    if (code == CURLE_OK || code == CURLE_PEER_FAILED_VERIFICATION)
        fehler = {UploadFehler::Art::Verbindung, QSATZ("Der Server hat keinen Hostschlüssel gezeigt."), {}};
    return {};
}

bool CurlTransport::verfuegbar(QString *grund)
{
    initialisiere();
    const curl_version_info_data *info = curl_version_info(CURLVERSION_NOW);
    bool sftpDa = false, ftpDa = false;
    for (const char *const *p = info->protocols; p && *p; ++p) {
        sftpDa |= std::strcmp(*p, "sftp") == 0;
        ftpDa |= std::strcmp(*p, "ftp") == 0;
    }
    const bool tls = (info->features & CURL_VERSION_SSL) != 0;
    const bool libssh2 = info->libssh_version && std::strncmp(info->libssh_version, "libssh2", 7) == 0;
    QString g;
    if (info->version_num < 0x075400)
        g = QSATZ("libcurl %1 ist zu alt (mindestens 7.84).").arg(QString::fromLatin1(info->version));
    else if (!sftpDa || !libssh2)
        g = QSATZ("libcurl ohne SFTP über libssh2.");
    else if (!ftpDa || !tls)
        g = QSATZ("libcurl ohne FTP mit TLS.");
    if (grund)
        *grund = g;
    return g.isEmpty();
}

UploadTransportFabrik curlTransportFabrik(const UploadZugang &zugang, const QString &kennwort, const QString &fingerabdruck)
{
    return [zugang, kennwort, fingerabdruck]() -> std::unique_ptr<UploadTransport> {
        return std::make_unique<CurlTransport>(zugang, kennwort, fingerabdruck);
    };
}

} // namespace tz
