#include "wachhalten.h"

#include <QtGlobal>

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
    Teil() { SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED); }
    ~Teil() { SetThreadExecutionState(ES_CONTINUOUS); }
};
#elif defined(Q_OS_MACOS)
struct Wachhalter::Teil {
    Teil()
    {
        gut = IOPMAssertionCreateWithName(kIOPMAssertionTypeNoDisplaySleep, kIOPMAssertionLevelOn, CFSTR("Videoausgabe läuft"), &id)
            == kIOReturnSuccess;
    }
    ~Teil() { if (gut) IOPMAssertionRelease(id); }
    IOPMAssertionID id = 0;
    bool gut = false;
};
#else
struct Wachhalter::Teil {
    Teil()
    {
        p.start(QStringLiteral("systemd-inhibit"),
                {QStringLiteral("--what=idle:sleep"), QStringLiteral("--who=Tanzturnier"), QStringLiteral("--why=Videoausgabe läuft"),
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

Wachhalter::Wachhalter() : m(std::make_unique<Teil>()) {}
Wachhalter::~Wachhalter() = default;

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
