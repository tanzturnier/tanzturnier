#include "zugangsdaten.h"

#include "kern/qsatz.h"

#include <QSettings>

#if defined(Q_OS_MACOS)
#include <Security/Security.h>
#elif defined(Q_OS_WIN)
#include <windows.h>
#include <wincred.h>
#elif defined(TANZTURNIER_MIT_LIBSECRET)
// libsecret bringt GLib mit; deren Makro "signals" verträgt sich nicht mit Qt.
#undef signals
#include <libsecret/secret.h>
#define signals Q_SIGNALS
#endif

namespace tz {

// ---------------------------------------------------------------------------
// Sitzung

std::optional<QString> SitzungsGeheimspeicher::lies(const QString &konto, bool)
{
    std::lock_guard<std::mutex> sperre(m_mutex);
    const auto it = m_kennwoerter.find(konto);
    if (it == m_kennwoerter.end())
        return std::nullopt;
    return it->second;
}

bool SitzungsGeheimspeicher::schreibe(const QString &konto, const QString &kennwort, bool, QString *)
{
    std::lock_guard<std::mutex> sperre(m_mutex);
    m_kennwoerter[konto] = kennwort;
    return true;
}

void SitzungsGeheimspeicher::entferne(const QString &konto)
{
    std::lock_guard<std::mutex> sperre(m_mutex);
    m_kennwoerter.erase(konto);
}

QString SitzungsGeheimspeicher::name() const { return QSATZ("nur für diese Sitzung"); }

namespace {

// Kennzeichnung der Einträge im Speicher des Systems.
const QString kDienst = QStringLiteral("Tanzturnier Hochladen");

// ---------------------------------------------------------------------------
// System

class SystemGeheimspeicher final : public Geheimspeicher {
public:
    std::optional<QString> lies(const QString &konto, bool rueckfrageErlaubt) override
    {
        if (auto k = m_sitzung.lies(konto, false))
            return k;
        auto k = liesSystem(konto, rueckfrageErlaubt);
        if (k)
            m_sitzung.schreibe(konto, *k, false, nullptr);
        return k;
    }
    bool schreibe(const QString &konto, const QString &kennwort, bool dauerhaft, QString *fehler) override
    {
        m_sitzung.schreibe(konto, kennwort, false, nullptr);
        if (!dauerhaft) {
            entferneSystem(konto); // „nicht merken“ heißt auch: kein alter Eintrag bleibt stehen
            return true;
        }
        return schreibeSystem(konto, kennwort, fehler);
    }
    void entferne(const QString &konto) override
    {
        m_sitzung.entferne(konto);
        entferneSystem(konto);
    }
    bool dauerhaftMoeglich() const override
    {
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN) || defined(TANZTURNIER_MIT_LIBSECRET)
        return true;
#else
        return false;
#endif
    }
    QString name() const override
    {
#if defined(Q_OS_MACOS)
        return QSATZ("Schlüsselbund");
#elif defined(Q_OS_WIN)
        return QSATZ("Windows-Anmeldeinformationsverwaltung");
#elif defined(TANZTURNIER_MIT_LIBSECRET)
        return QSATZ("Schlüsselring des Systems");
#else
        return m_sitzung.name();
#endif
    }

private:
    SitzungsGeheimspeicher m_sitzung;

#if defined(Q_OS_MACOS)
    static CFStringRef cf(const QString &s) { return s.toCFString(); }

    static CFMutableDictionaryRef anfrage(const QString &konto)
    {
        CFMutableDictionaryRef d = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                                             &kCFTypeDictionaryValueCallBacks);
        CFStringRef dienst = cf(kDienst), name = cf(konto);
        CFDictionarySetValue(d, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(d, kSecAttrService, dienst);
        CFDictionarySetValue(d, kSecAttrAccount, name);
        CFRelease(dienst);
        CFRelease(name);
        return d;
    }

    std::optional<QString> liesSystem(const QString &konto, bool rueckfrageErlaubt)
    {
        CFMutableDictionaryRef d = anfrage(konto);
        CFDictionarySetValue(d, kSecReturnData, kCFBooleanTrue);
        CFDictionarySetValue(d, kSecMatchLimit, kSecMatchLimitOne);
        if (!rueckfrageErlaubt) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            CFDictionarySetValue(d, kSecUseAuthenticationUI, kSecUseAuthenticationUIFail);
#pragma clang diagnostic pop
        }
        CFTypeRef daten = nullptr;
        const OSStatus st = SecItemCopyMatching(d, &daten);
        CFRelease(d);
        if (st != errSecSuccess || !daten)
            return std::nullopt;
        const auto *bytes = reinterpret_cast<const char *>(CFDataGetBytePtr(static_cast<CFDataRef>(daten)));
        const QString k = QString::fromUtf8(bytes, CFDataGetLength(static_cast<CFDataRef>(daten)));
        CFRelease(daten);
        return k;
    }

    bool schreibeSystem(const QString &konto, const QString &kennwort, QString *fehler)
    {
        const QByteArray utf8 = kennwort.toUtf8();
        CFDataRef daten = CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(utf8.constData()), utf8.size());
        CFMutableDictionaryRef such = anfrage(konto);
        CFMutableDictionaryRef neu = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                                               &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(neu, kSecValueData, daten);
        OSStatus st = SecItemUpdate(such, neu);
        if (st == errSecItemNotFound) {
            CFDictionarySetValue(such, kSecValueData, daten);
            // Nur auf diesem Gerät, nur entsperrt lesbar.
            CFDictionarySetValue(such, kSecAttrAccessible, kSecAttrAccessibleWhenUnlockedThisDeviceOnly);
            CFStringRef label = cf(kDienst);
            CFDictionarySetValue(such, kSecAttrLabel, label);
            CFRelease(label);
            st = SecItemAdd(such, nullptr);
        }
        CFRelease(neu);
        CFRelease(such);
        CFRelease(daten);
        if (st != errSecSuccess && fehler) {
            CFStringRef text = SecCopyErrorMessageString(st, nullptr);
            *fehler = text ? QString::fromCFString(text) : QSATZ("Fehler %1").arg(st);
            if (text)
                CFRelease(text);
        }
        return st == errSecSuccess;
    }

    void entferneSystem(const QString &konto)
    {
        CFMutableDictionaryRef d = anfrage(konto);
        SecItemDelete(d);
        CFRelease(d);
    }
#elif defined(Q_OS_WIN)
    static std::wstring ziel(const QString &konto) { return (kDienst + QLatin1Char('/') + konto).toStdWString(); }

    std::optional<QString> liesSystem(const QString &konto, bool)
    {
        PCREDENTIALW cred = nullptr;
        const std::wstring z = ziel(konto);
        if (!CredReadW(z.c_str(), CRED_TYPE_GENERIC, 0, &cred) || !cred)
            return std::nullopt;
        const QString k = QString::fromUtf8(reinterpret_cast<const char *>(cred->CredentialBlob),
                                            static_cast<qsizetype>(cred->CredentialBlobSize));
        CredFree(cred);
        return k;
    }

    bool schreibeSystem(const QString &konto, const QString &kennwort, QString *fehler)
    {
        QByteArray utf8 = kennwort.toUtf8();
        std::wstring z = ziel(konto);
        std::wstring benutzer = konto.toStdWString();
        CREDENTIALW c{};
        c.Type = CRED_TYPE_GENERIC;
        c.TargetName = z.data();
        c.UserName = benutzer.data();
        c.CredentialBlobSize = static_cast<DWORD>(utf8.size());
        c.CredentialBlob = reinterpret_cast<LPBYTE>(utf8.data());
        c.Persist = CRED_PERSIST_LOCAL_MACHINE;
        const bool ok = CredWriteW(&c, 0);
        if (!ok && fehler)
            *fehler = QSATZ("Windows-Fehler %1").arg(GetLastError());
        utf8.fill('\0');
        return ok;
    }

    void entferneSystem(const QString &konto)
    {
        const std::wstring z = ziel(konto);
        CredDeleteW(z.c_str(), CRED_TYPE_GENERIC, 0);
    }
#elif defined(TANZTURNIER_MIT_LIBSECRET)
    static const SecretSchema *schema()
    {
        static const SecretSchema s = {"de.tanzturnier.Hochladen",
                                       SECRET_SCHEMA_NONE,
                                       {{"konto", SECRET_SCHEMA_ATTRIBUTE_STRING}, {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING}},
                                       0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
        return &s;
    }

    std::optional<QString> liesSystem(const QString &konto, bool)
    {
        GError *fehler = nullptr;
        const QByteArray k = konto.toUtf8();
        gchar *wert = secret_password_lookup_sync(schema(), nullptr, &fehler, "konto", k.constData(), nullptr);
        if (fehler)
            g_error_free(fehler);
        if (!wert)
            return std::nullopt;
        const QString ergebnis = QString::fromUtf8(wert);
        secret_password_free(wert);
        return ergebnis;
    }

    bool schreibeSystem(const QString &konto, const QString &kennwort, QString *fehlerText)
    {
        GError *fehler = nullptr;
        const QByteArray k = konto.toUtf8(), w = kennwort.toUtf8(), label = (kDienst + QStringLiteral(": ") + konto).toUtf8();
        const gboolean ok = secret_password_store_sync(schema(), SECRET_COLLECTION_DEFAULT, label.constData(), w.constData(),
                                                       nullptr, &fehler, "konto", k.constData(), nullptr);
        if (fehler) {
            if (fehlerText)
                *fehlerText = QString::fromUtf8(fehler->message);
            g_error_free(fehler);
        }
        return ok;
    }

    void entferneSystem(const QString &konto)
    {
        const QByteArray k = konto.toUtf8();
        secret_password_clear_sync(schema(), nullptr, nullptr, "konto", k.constData(), nullptr);
    }
#else
    std::optional<QString> liesSystem(const QString &, bool) { return std::nullopt; }
    bool schreibeSystem(const QString &, const QString &, QString *) { return true; } // Sitzung genügt
    void entferneSystem(const QString &) {}
#endif
};

std::mutex g_speicherMutex;
std::unique_ptr<Geheimspeicher> &speicherZeiger()
{
    static std::unique_ptr<Geheimspeicher> s;
    return s;
}

QString hostSchluessel(const QString &server, int port)
{
    // QSettings-Schlüssel ohne "/" und Leerzeichen.
    QString s = server.trimmed().toLower();
    s.replace(QLatin1Char('/'), QLatin1Char('_'));
    return QStringLiteral("hochladen/hostschluessel/%1:%2").arg(s).arg(port);
}

} // namespace

Geheimspeicher &geheimspeicher()
{
    std::lock_guard<std::mutex> sperre(g_speicherMutex);
    auto &s = speicherZeiger();
    if (!s)
        s = qEnvironmentVariableIsSet("TANZTURNIER_OHNE_SCHLUESSELBUND") ? std::unique_ptr<Geheimspeicher>(std::make_unique<SitzungsGeheimspeicher>())
                                                                        : std::make_unique<SystemGeheimspeicher>();
    return *s;
}

void setzeGeheimspeicher(std::unique_ptr<Geheimspeicher> speicher)
{
    std::lock_guard<std::mutex> sperre(g_speicherMutex);
    speicherZeiger() = std::move(speicher);
}

QString bestaetigterHostschluessel(const QString &server, int port)
{
    return QSettings().value(hostSchluessel(server, port)).toString();
}

void bestaetigeHostschluessel(const QString &server, int port, const QString &fingerabdruck)
{
    QSettings().setValue(hostSchluessel(server, port), fingerabdruck);
}

void vergissHostschluessel(const QString &server, int port) { QSettings().remove(hostSchluessel(server, port)); }

} // namespace tz
