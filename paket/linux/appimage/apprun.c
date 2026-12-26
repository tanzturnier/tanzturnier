// AppRun: startet usr/bin/tanzturnier und hilft aus, wo dem System Bibliotheken fehlen.
//
// Unter ersatz/<SONAME>/<SONAME> liegt jede Bibliothek, die das .deb vom System
// verlangt. Genommen wird sie nur, wenn das System sie nicht hat: Zwei Fassungen
// derselben Bibliothek in einem Programm (OpenSSL, glib …) vertragen sich nicht.
// Passt das Ergebnis nicht zusammen (Ersatz verlangt Neueres, als das System hat),
// kommen alle aus dem Paket.
//
// Auch glibc und libstdc++ kommen vom System, solange sie neu genug sind. Sonst
// (Rocky/Alma/RHEL 9, Debian 12, Ubuntu 22.04) startet das Programm mit denen aus
// grundlage/ und deren Lader. Der Lader liegt als usr/bin/tanzturnier-lader neben dem
// Programm: /proc/self/exe zeigt dann auf ihn, und Qt sucht daneben qt.conf. Die
// Pfade bekommt er als Argument; über LD_LIBRARY_PATH erbten sie auch Browser und
// xdg-open, und die liefen mit der fremden glibc nicht.
//
// Dieses Programm selbst läuft mit der glibc des Systems (paket.sh prüft: ab 2.34).
//
// TANZTURNIER_APPIMAGE_ZEIGEN=1 nennt die Bibliotheken aus dem Paket.
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static const char PROBE[] = "--appimage-probe";
static char app[PATH_MAX];
static char lader[PATH_MAX + 32];

static int laedt(const char *name)
{
    return dlopen(name, RTLD_LAZY | RTLD_LOCAL) != NULL;
}

// Eigener Aufruf mit gesetztem LD_LIBRARY_PATH: Lädt alles, was das Programm braucht?
static int probe(void)
{
    static const char *const teile[] = {"lib/libcurl.so.4", "lib/libQt6Network.so.6", "lib/libQt6WebSockets.so.6",
                                        "lib/libQt6PrintSupport.so.6", "plugins/platforms/libqxcb.so",
                                        "plugins/printsupport/libcupsprintersupport.so"};
    char p[PATH_MAX + 64];
    for (size_t i = 0; i < sizeof teile / sizeof *teile; ++i) {
        snprintf(p, sizeof p, "%s/usr/%s", app, teile[i]);
        if (!laedt(p))
            return 1;
    }
    return !laedt("libsecret-1.so.0");
}

static int probeMit(const char *pfade)
{
    const pid_t kind = fork();
    if (kind == 0) {
        setenv("LD_LIBRARY_PATH", pfade, 1);
        execl("/proc/self/exe", "AppRun", PROBE, (char *)NULL);
        _exit(1);
    }
    int s = 1;
    return kind > 0 && waitpid(kind, &s, 0) == kind && s == 0;
}

// Pfade der Ersatzbibliotheken, mit „:“ am Ende: alle oder nur die, die dem System fehlen.
static char *ersatz(int alle)
{
    char *text = NULL, ordner[PATH_MAX + 8];
    size_t laenge = 0;
    int rohr[2];
    FILE *aus = open_memstream(&text, &laenge);
    if (!aus || pipe(rohr) != 0)
        exit(127);
    snprintf(ordner, sizeof ordner, "%s/ersatz", app);
    // Im Kindprozess: Von den probeweise geladenen soll hier nichts übrig bleiben.
    const pid_t kind = fork();
    if (kind == 0) {
        close(rohr[0]);
        DIR *d = opendir(ordner);
        for (struct dirent *e; d && (e = readdir(d));)
            if (e->d_name[0] != '.' && (alle || !laedt(e->d_name)))
                dprintf(rohr[1], "%s/%s:", ordner, e->d_name);
        // OpenSSL gibt es zwar, aber vielleicht zu alt für das mitgelieferte libcurl
        // (Ubuntu 24.04: 3.0). Ein neueres stört die Bibliotheken des Systems nicht.
        char curl[PATH_MAX + 32];
        snprintf(curl, sizeof curl, "%s/usr/lib/libcurl.so.4", app);
        if (!alle && !laedt(curl))
            dprintf(rohr[1], "%s/libssl.so.3:%s/libcrypto.so.3:", ordner, ordner);
        _exit(0);
    }
    close(rohr[1]);
    char puffer[4096];
    for (ssize_t n; (n = read(rohr[0], puffer, sizeof puffer)) > 0 || (n < 0 && errno == EINTR);)
        if (n > 0)
            fwrite(puffer, 1, (size_t)n, aus);
    close(rohr[0]);
    if (kind > 0)
        waitpid(kind, NULL, 0);
    fclose(aus);
    return text;
}

int main(int argc, char **argv)
{
    const ssize_t l = readlink("/proc/self/exe", app, sizeof app - 1);
    if (l <= 0)
        return 127;
    app[l] = 0;
    *strrchr(app, '/') = 0;
    if (argc == 2 && strcmp(argv[1], PROBE) == 0)
        return probe();
    snprintf(lader, sizeof lader, "%s/usr/bin/tanzturnier-lader", app);

    const char *alt = getenv("LD_LIBRARY_PATH");
    char *text = NULL;
    int stufe = 0; // 0: was fehlt, 1: alle, 2: alle samt glibc und libstdc++
    for (;; ++stufe) {
        const char *e = ersatz(stufe > 0);
        // Ein leerer Eintrag hieße „aktueller Ordner“, deshalb ohne „:“ am Ende.
        if (asprintf(&text, "%s%s%s%s", stufe == 2 ? app : "", stufe == 2 ? "/grundlage:" : "", e, alt ? alt : "") < 0)
            return 127;
        const size_t n = strlen(text);
        if (n && text[n - 1] == ':')
            text[n - 1] = 0;
        // Passt auch Stufe 2 nicht, nennt ihr Start, was dem System wirklich fehlt.
        if (stufe == 2 || probeMit(text))
            break;
    }
    if (stufe < 2 && *text)
        setenv("LD_LIBRARY_PATH", text, 1);
    if (getenv("TANZTURNIER_APPIMAGE_ZEIGEN"))
        fprintf(stderr, "Aus dem Paket: %s\n", text);

    // Liberation Sans zum Drucken (docs/bauen.md), zusätzlich zu den Schriften des Systems.
    char *schriften = NULL, *programm = NULL;
    if (asprintf(&schriften, "%s/schriften/fonts.conf", app) < 0 || asprintf(&programm, "%s/usr/bin/tanzturnier", app) < 0)
        return 127;
    setenv("FONTCONFIG_FILE", schriften, 0);
    argv[0] = programm;
    if (stufe == 2) {
        char **a = calloc((size_t)argc + 6, sizeof *a);
        if (!a)
            return 127;
        a[0] = lader;
        a[1] = "--library-path";
        a[2] = text;
        a[3] = "--argv0";
        a[4] = programm;
        memcpy(a + 5, argv, (size_t)argc * sizeof *a); // argv[0] ist das Programm
        execv(lader, a);
        fprintf(stderr, "Tanzturnier (AppImage): %s: %s\n", lader, strerror(errno));
        return 127;
    }
    execv(programm, argv);
    fprintf(stderr, "Tanzturnier (AppImage): %s: %s\n", programm, strerror(errno));
    return 127;
}
