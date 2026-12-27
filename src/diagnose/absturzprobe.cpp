// Testprogramm für den Wächter: führt den Flugschreiber wie Tanzturnier und endet auf die gewünschte Art.
//   absturzprobe geordnet|absturz|abort|weg|haenger|term
#include "diagnose/bericht.h"
#include "diagnose/flugschreiber.h"
#include "diagnose/waechter.h"

#include <QCoreApplication>
#include <QThread>
#include <QTimer>

#include <csignal>
#include <cstdlib>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

int main(int argc, char *argv[])
{
    tz::setzeBerichtSchluessel(QByteArray::fromHex(qgetenv("TZ_PROBE_SCHLUESSEL")));
    for (int i = 1; i < argc; ++i)
        if (qstrcmp(argv[i], tz::Bewacht::kSchalter) == 0)
            return tz::waechterProzess(argc, argv, QStringLiteral("99.1"));
    QCoreApplication app(argc, argv);
    const QString art = app.arguments().value(1);
    if (!tz::Flugschreiber::starte(tz::Flugschreiber::standardBasis(), QStringLiteral("99.1")))
        return 9;
    {
        tz::Bewacht b(QStringLiteral("99.1"));
        qInfo("Probe: %s", qPrintable(art));
        QTimer::singleShot(700, &app, [&] {
            if (art == QLatin1String("absturz")) {
                volatile int *p = nullptr;
                *p = 1; // NOLINT
            } else if (art == QLatin1String("abort")) {
                std::abort();
            } else if (art == QLatin1String("weg")) {
#ifdef Q_OS_WIN
                TerminateProcess(GetCurrentProcess(), 1);
#else
                ::raise(SIGKILL);
#endif
            } else if (art == QLatin1String("term")) {
#ifndef Q_OS_WIN
                ::raise(SIGTERM);
#endif
            } else if (art == QLatin1String("haenger")) {
                QThread::sleep(5);
                QTimer::singleShot(2500, &app, &QCoreApplication::quit);
                return;
            }
            app.quit();
        });
        app.exec();
    }
    tz::Flugschreiber::beende();
    return 0;
}
