// Testprogramm für den Wächter: führt den Flugschreiber wie Tanzturnier und endet auf die gewünschte Art.
//   absturzprobe geordnet|absturz|abort|startabbruch|speicher|weg|haenger|angehalten|ueberlast|term
#include "diagnose/bericht.h"
#include "diagnose/flugschreiber.h"
#include "diagnose/waechter.h"

#include <QCoreApplication>
#include <QThread>
#include <QTimer>

#include <csignal>
#include <cstdlib>
#include <optional>
#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <unistd.h>
#endif

#ifndef Q_OS_WIN
// Zerstörte Speicherverwaltung beim Abbau, nach dem Ende der Ereignisschleife: Den Abbruch
// löst hier free() selbst aus, wie bei einem Zugriff auf freigegebene Daten im Destruktor.
struct Doppeltfrei {
    bool an = false;
    ~Doppeltfrei()
    {
        if (!an)
            return;
        void *volatile p = std::malloc(4000);
        void *volatile q = p;
        std::free(p);
        std::free(q); // NOLINT
    }
};
#endif

int main(int argc, char *argv[])
{
    tz::setzeBerichtSchluessel(QByteArray::fromHex(qgetenv("TZ_PROBE_SCHLUESSEL")));
    for (int i = 1; i < argc; ++i)
        if (qstrcmp(argv[i], tz::Bewacht::kSchalter) == 0)
            return tz::waechterProzess(argc, argv, QStringLiteral("99.1"));
    std::optional<tz::Startwache> startwache(std::in_place, QStringLiteral("99.1"));
    QCoreApplication app(argc, argv);
    const QString art = app.arguments().value(1);
    if (art == QLatin1String("startabbruch"))
        qFatal("Probe: startabbruch");
    startwache.reset();
    if (!tz::Flugschreiber::starte(tz::Flugschreiber::standardBasis(), QStringLiteral("99.1")))
        return 9;
    {
        tz::Bewacht b(QStringLiteral("99.1"));
#ifndef Q_OS_WIN
        const Doppeltfrei speicher{art == QLatin1String("speicher")};
#endif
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
#ifdef Q_OS_WIN
            } else if (art == QLatin1String("sofort")) {
                __fastfail(7); // FAST_FAIL_FATAL_APP_EXIT, geht am Absturzfang vorbei
#endif
            } else if (art == QLatin1String("term")) {
#ifndef Q_OS_WIN
                ::raise(SIGTERM);
#endif
            } else if (art == QLatin1String("haenger")) {
                QThread::sleep(5);
                QTimer::singleShot(2500, &app, &QCoreApplication::quit);
                return;
#ifndef Q_OS_WIN
            } else if (art == QLatin1String("angehalten")) {
                // Der ganze Prozess steht, wie bei App Nap; ein Helfer lässt ihn weiterlaufen.
                const QByteArray weiter = "(sleep 6; kill -CONT " + QByteArray::number(qint64(::getpid())) + ") &";
                if (std::system(weiter.constData()) == 0)
                    ::raise(SIGSTOP);
                QTimer::singleShot(2500, &app, &QCoreApplication::quit);
                return;
            } else if (art == QLatin1String("ueberlast")) {
                // Das Programm hängt, und der Wächter (Kindprozess desselben Namens) bekommt
                // einen Teil der Zeit keine Rechenzeit.
                const QByteArray ziel = "-P " + QByteArray::number(qint64(::getpid())) + " absturzprobe";
                const QByteArray bremse = "(sleep 1; pkill -STOP " + ziel + "; sleep 5; pkill -CONT " + ziel + ") &";
                if (std::system(bremse.constData()) == 0)
                    QThread::sleep(13);
                QTimer::singleShot(2500, &app, &QCoreApplication::quit);
                return;
#endif
            }
            app.quit();
        });
        app.exec();
    }
    tz::Flugschreiber::beende();
    return 0;
}
