#include "wachhalten.h"

#include <QtGlobal>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(Q_OS_MACOS)
#include <IOKit/pwr_mgt/IOPMLib.h>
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

} // namespace tz
