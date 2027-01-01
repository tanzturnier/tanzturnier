#include "wachhalten.h"

#include "server/webserver.h"

#include <QtGlobal>

#include <algorithm>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(Q_OS_MACOS)
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <objc/message.h>
#include <objc/runtime.h>
#else
#include <QProcess>
#endif

namespace tz {

#if defined(Q_OS_WIN)
struct Wachhalter::Teil {
    explicit Teil(bool b) : bildschirm(b) { zaehler().nimm(bildschirm); }
    ~Teil() { zaehler().gib(bildschirm); }
    static Wachzaehler &zaehler()
    {
        static Wachzaehler z([](Wachzaehler::Zustand s) {
            using Z = Wachzaehler::Zustand;
            SetThreadExecutionState(ES_CONTINUOUS | (s == Z::Frei ? 0 : ES_SYSTEM_REQUIRED) | (s == Z::RechnerUndBildschirm ? ES_DISPLAY_REQUIRED : 0));
        });
        return z;
    }
    bool bildschirm;
};
#elif defined(Q_OS_MACOS)
struct Wachhalter::Teil {
    explicit Teil(bool bildschirm)
    {
        gut = IOPMAssertionCreateWithName(bildschirm ? kIOPMAssertionTypeNoDisplaySleep : kIOPMAssertionTypeNoIdleSleep, kIOPMAssertionLevelOn,
                                          bildschirm ? CFSTR("Videoausgabe läuft") : CFSTR("Digis und Arbeitsplätze verbunden"), &id)
            == kIOReturnSuccess;
    }
    ~Teil() { if (gut) IOPMAssertionRelease(id); }
    IOPMAssertionID id = 0;
    bool gut = false;
};
#else
struct Wachhalter::Teil {
    explicit Teil(bool)
    {
        p.start(QStringLiteral("systemd-inhibit"),
                {QStringLiteral("--what=idle:sleep"), QStringLiteral("--who=Tanzturnier"), QStringLiteral("--why=Turnierbetrieb läuft"),
                 QStringLiteral("cat")}); // cat endet mit unserer Eingabeleitung, auch nach einem Absturz
    }
    ~Teil()
    {
        p.closeWriteChannel();
        p.waitForFinished(500);
    }
    QProcess p;
};
#endif

Wachhalter::Wachhalter(bool bildschirm) : m(std::make_unique<Teil>(bildschirm)) {}
Wachhalter::~Wachhalter() = default;

void Wachzaehler::nimm(bool bildschirm)
{
    ++(bildschirm ? m_bildschirm : m_rechner);
    setze();
}

void Wachzaehler::gib(bool bildschirm)
{
    --(bildschirm ? m_bildschirm : m_rechner);
    setze();
}

void Wachzaehler::setze() const
{
    m_setze(m_bildschirm > 0 ? Zustand::RechnerUndBildschirm : m_rechner > 0 ? Zustand::Rechner : Zustand::Frei);
}

bool mussWachBleiben(const Webserver &server, int arbeitsplaetze)
{
    auto &s = const_cast<Webserver &>(server); // verbindungen() ist nicht const
    const auto digis = s.verbindungen().digis();
    return arbeitsplaetze > 0 || !server.digi().freigaben().isEmpty() || server.browserDigis() > 0 || server.checkinTerminals() > 0 || server.gegenstellen() > 0
           || std::ranges::any_of(digis, &DigiGeraet::verbunden);
}

std::function<std::shared_ptr<void>()> &wachhalterFabrik()
{
    static std::function<std::shared_ptr<void>()> fabrik;
    return fabrik;
}

Wachbedarf::Wachbedarf(std::function<bool()> noetig, QObject *eltern) : QObject(eltern), m_noetig(std::move(noetig))
{
    connect(&m_takt, &QTimer::timeout, this, [this] { pruefe(); });
    m_takt.start(10 * 1000);
}

void Wachbedarf::pruefe()
{
    if (!m_noetig())
        m_wach.reset();
    else if (!m_wach)
        m_wach = wachhalterFabrik() ? wachhalterFabrik()() : std::make_shared<Wachhalter>(false);
}

void verhindereDrosselung()
{
#ifdef Q_OS_MACOS
    // [[NSProcessInfo.processInfo beginActivityWithOptions:reason:] retain], ohne Objective-C im Bau.
    static id vorgang = nil;
    const Class info = objc_getClass("NSProcessInfo");
    if (vorgang || !info)
        return;
    constexpr unsigned long long kOptionen = 0x00FFFFFFULL & ~(1ULL << 20); // NSActivityUserInitiatedAllowingIdleSystemSleep
    const id prozess = reinterpret_cast<id (*)(Class, SEL)>(objc_msgSend)(info, sel_registerName("processInfo"));
    const id neu = reinterpret_cast<id (*)(id, SEL, unsigned long long, CFStringRef)>(objc_msgSend)(
        prozess, sel_registerName("beginActivityWithOptions:reason:"), kOptionen, CFSTR("Digis und Arbeitsplätze verbunden halten"));
    vorgang = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(neu, sel_registerName("retain"));
#endif
}

} // namespace tz
