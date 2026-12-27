#include "diagnose/absturz.h"

#include <QFile>

#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

#include <execinfo.h>
#include <fcntl.h>
#include <sys/types.h>
#include <unistd.h>
#ifdef Q_OS_MACOS
#include <mach-o/dyld.h>
#endif

namespace tz {

namespace {

// Alles vorab belegt: In einer Signalbehandlung darf nichts Speicher anfordern.
char g_absturz[1024], g_haenger[1024], g_aussen[1024], g_kopf[512];
alignas(16) char g_stapel[128 * 1024];
volatile sig_atomic_t g_drin = 0;

void schreib(int fd, const char *t)
{
    size_t n = std::strlen(t);
    while (n > 0) {
        const ssize_t k = ::write(fd, t, n);
        if (k <= 0)
            return;
        t += k;
        n -= size_t(k);
    }
}

void zahl(int fd, std::uint64_t z, unsigned basis)
{
    char b[24];
    int i = sizeof b - 1;
    b[i] = 0;
    do {
        b[--i] = "0123456789abcdef"[z % basis];
        z /= basis;
    } while (z);
    schreib(fd, b + i);
}

const char *name(int s)
{
    switch (s) {
    case SIGSEGV: return "SIGSEGV (Speicherzugriff)";
    case SIGABRT: return "SIGABRT (Abbruch)";
    case SIGBUS: return "SIGBUS";
    case SIGFPE: return "SIGFPE (Rechenfehler)";
    case SIGILL: return "SIGILL (Befehl)";
    case SIGTRAP: return "SIGTRAP";
    default: return "";
    }
}

void stapel(const char *datei, int s, const siginfo_t *info)
{
    const int fd = ::open(datei, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (fd < 0)
        return;
    schreib(fd, g_kopf);
    schreib(fd, "Signal ");
    zahl(fd, std::uint64_t(s), 10);
    schreib(fd, " ");
    schreib(fd, name(s));
    schreib(fd, ", Adresse 0x");
    zahl(fd, info ? std::uint64_t(reinterpret_cast<std::uintptr_t>(info->si_addr)) : 0, 16);
    schreib(fd, ", Zeit ");
    zahl(fd, std::uint64_t(::time(nullptr)), 10);
    schreib(fd, "\n");
    void *rahmen[128];
    ::backtrace_symbols_fd(rahmen, ::backtrace(rahmen, 128), fd);
    schreib(fd, "\n");
    ::close(fd);
}

void absturz(int s, siginfo_t *info, void *)
{
    // Stürzt auch das hier ab oder ein zweiter Faden: nicht noch einmal.
    if (!g_drin) {
        g_drin = 1;
        stapel(g_absturz, s, info);
    }
    std::signal(s, SIG_DFL);
    ::raise(s); // blockiert, bis die Behandlung endet; dann beendet das System wie gewohnt
}

void haenger(int s, siginfo_t *info, void *)
{
    const int fehler = errno;
    stapel(g_haenger, s, info);
    errno = fehler;
}

void vonAussen(int s)
{
    const int fd = ::open(g_aussen, O_WRONLY | O_CREAT, 0600);
    if (fd >= 0)
        ::close(fd);
    std::signal(s, SIG_DFL);
    ::raise(s);
}

void merke(char (&ziel)[1024], const QString &lauf, const char *datei)
{
    std::snprintf(ziel, sizeof ziel, "%s/%s", QFile::encodeName(lauf).constData(), datei);
}

} // namespace

void richteAbsturzfangEin(const QString &lauf, const QString &version, const QString &)
{
    merke(g_absturz, lauf, kAbsturzText);
    merke(g_haenger, lauf, kHaengerText);
    merke(g_aussen, lauf, kVonAussen);
    std::uint64_t basis = 0;
#ifdef Q_OS_MACOS
    basis = std::uint64_t(reinterpret_cast<std::uintptr_t>(_dyld_get_image_header(0))); // für atos -l
#endif
    std::snprintf(g_kopf, sizeof g_kopf, "Tanzturnier %s, Ladeadresse 0x%llx\n", version.toUtf8().constData(),
                  static_cast<unsigned long long>(basis));

    void *probe[4];
    ::backtrace(probe, 4); // lädt libgcc jetzt, nicht erst im Absturz

    stack_t eigener{};
    eigener.ss_sp = g_stapel;
    eigener.ss_size = sizeof g_stapel;
    ::sigaltstack(&eigener, nullptr); // auch ein übergelaufener Stapel meldet sich noch

    struct sigaction a{};
    a.sa_sigaction = absturz;
    a.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&a.sa_mask);
    for (const int s : {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL, SIGTRAP})
        ::sigaction(s, &a, nullptr);
    a.sa_sigaction = haenger;
    a.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART;
    ::sigaction(SIGUSR2, &a, nullptr);
    struct sigaction t{};
    t.sa_handler = vonAussen;
    sigemptyset(&t.sa_mask);
    for (const int s : {SIGTERM, SIGHUP, SIGINT}) {
        struct sigaction bisher{};
        if (::sigaction(s, nullptr, &bisher) == 0 && bisher.sa_handler == SIG_DFL)
            ::sigaction(s, &t, nullptr);
    }
}

void halteStapelFest(qint64 pid, const QString &)
{
    ::kill(pid_t(pid), SIGUSR2); // nimmt der Hauptfaden an
}

} // namespace tz
