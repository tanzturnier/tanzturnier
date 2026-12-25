// Kopf des AppImage: steht vor dem SquashFS-Abbild, packt es beim ersten Start
// nach ~/.cache/tanzturnier-appimage/<Kennung> aus und startet dort AppRun.
//
// Eigenes Programm statt der Laufzeit des AppImage-Projekts: Die gibt es in
// Debian nicht, sie müsste als fremde Binärdatei aus dem Netz kommen. Ohne
// Einhängen (FUSE) läuft es auch dort, wo fusermount fehlt.
//
// Jeder Start vergleicht die Größe aller Dateien und ersetzt fehlende, damit ein
// halb geleerter Cache das Programm nicht dauerhaft unbrauchbar macht. Fassungen,
// die gerade niemand benutzt, werden gelöscht (Sperre über <Kennung>.lock).
//
//   --appimage-extract   nach ./squashfs-root auspacken, nicht starten
//   --appimage-offset    Beginn des Abbilds in Byte
#define _GNU_SOURCE
#include <dirent.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include <squashfuse/squashfuse.h>
#include <squashfuse/util.h>

#ifndef KENNUNG
#error "KENNUNG fehlt (paket.sh)"
#endif

// Das Abbild ist mit zstd gepackt. libsquashfuse.a verweist auch auf die anderen
// Verfahren; LZO steht unter der GPL und soll nicht mit hinein.
int lzo1x_decompress_safe(void) { return -1; }
int LZ4_decompress_safe(void) { return -1; }
int lzma_stream_buffer_decode(void) { return 11; }
int lzma_alone_decoder(void) { return 11; }
int lzma_code(void) { return 11; }
void lzma_end(void) {}
int uncompress(void) { return -2; }

static void ende(const char *was)
{
    fprintf(stderr, "Tanzturnier (AppImage): %s: %s\n", was, errno ? strerror(errno) : "beschädigt");
    exit(127);
}

static int pfad(char *ziel, const char *a, const char *b)
{
    if (snprintf(ziel, PATH_MAX, "%s/%s", a, b) >= PATH_MAX) {
        errno = ENAMETOOLONG;
        ende(a);
    }
    return 0;
}

static size_t abbildBeginn(const char *selbst)
{
    Elf64_Ehdr k;
    const int fd = open(selbst, O_RDONLY | O_CLOEXEC);
    if (fd < 0 || read(fd, &k, sizeof k) != (ssize_t)sizeof k)
        ende(selbst);
    close(fd);
    return k.e_shoff + (size_t)k.e_shnum * k.e_shentsize;
}

static void ordner(const char *p)
{
    if (mkdir(p, 0700) != 0 && errno != EEXIST)
        ende(p);
}

static void datei(sqfs *fs, sqfs_inode *n, const char *ziel)
{
    static char puffer[256 * 1024];
    char neu[PATH_MAX];
    if (snprintf(neu, sizeof neu, "%s.neu%d", ziel, (int)getpid()) >= (int)sizeof neu) {
        errno = ENAMETOOLONG;
        ende(ziel);
    }
    const int fd = open(neu, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0)
        ende(neu);
    const sqfs_off_t groesse = (sqfs_off_t)n->xtra.reg.file_size;
    for (sqfs_off_t da = 0; da < groesse;) {
        sqfs_off_t stueck = sizeof puffer;
        errno = 0;
        if (sqfs_read_range(fs, n, da, &stueck, puffer) != SQFS_OK || stueck <= 0) {
            unlink(neu);
            ende("Abbild nicht lesbar, bitte neu herunterladen");
        }
        for (sqfs_off_t w = 0; w < stueck;) {
            const ssize_t s = write(fd, puffer + w, (size_t)(stueck - w));
            if (s < 0) {
                const int e = errno;
                unlink(neu);
                errno = e;
                ende(ziel);
            }
            w += s;
        }
        da += stueck;
    }
    if (fchmod(fd, n->base.mode & 0755) != 0 || close(fd) != 0 || rename(neu, ziel) != 0)
        ende(ziel);
}

static void auspacken(const char *selbst, size_t beginn, const char *wohin)
{
    sqfs fs;
    sqfs_traverse t;
    sqfs_err f = SQFS_OK;
    ordner(wohin);
    errno = 0;
    if (sqfs_open_image(&fs, selbst, beginn) != SQFS_OK || sqfs_traverse_open(&t, &fs, sqfs_inode_root(&fs)) != SQFS_OK)
        ende("Abbild nicht lesbar, bitte neu herunterladen");
    while (sqfs_traverse_next(&t, &f)) {
        if (t.dir_end)
            continue;
        char ziel[PATH_MAX];
        struct stat s;
        sqfs_inode n;
        pfad(ziel, wohin, t.path);
        if (sqfs_inode_get(&fs, &n, sqfs_dentry_inode(&t.entry)) != SQFS_OK)
            ende("Abbild nicht lesbar, bitte neu herunterladen");
        if (S_ISDIR(n.base.mode)) {
            ordner(ziel);
        } else if (S_ISLNK(n.base.mode)) {
            char nach[PATH_MAX];
            size_t l = sizeof nach;
            if (sqfs_readlink(&fs, &n, nach, &l) != SQFS_OK)
                ende(ziel);
            if (symlink(nach, ziel) != 0 && errno != EEXIST)
                ende(ziel);
        } else if (S_ISREG(n.base.mode)) {
            if (lstat(ziel, &s) != 0 || !S_ISREG(s.st_mode) || (uint64_t)s.st_size != n.xtra.reg.file_size)
                datei(&fs, &n, ziel);
        }
    }
    errno = 0;
    if (f != SQFS_OK)
        ende("Abbild nicht lesbar, bitte neu herunterladen");
    sqfs_traverse_close(&t);
}

static int weg(const char *p, const struct stat *s, int art, struct FTW *w)
{
    (void)s, (void)art, (void)w;
    remove(p);
    return 0;
}

static void alteFassungenLoeschen(const char *cache)
{
    DIR *d = opendir(cache);
    if (!d)
        return;
    for (struct dirent *e; (e = readdir(d));) {
        const size_t l = strlen(e->d_name);
        char sperre[PATH_MAX], alt[PATH_MAX];
        if (l < 6 || strcmp(e->d_name + l - 5, ".lock") != 0 || strcmp(e->d_name, KENNUNG ".lock") == 0)
            continue;
        pfad(sperre, cache, e->d_name);
        const int fd = open(sperre, O_RDWR | O_CLOEXEC | O_NOFOLLOW);
        if (fd < 0)
            continue;
        if (flock(fd, LOCK_EX | LOCK_NB) == 0) {
            memcpy(alt, sperre, strlen(sperre) - 5);
            alt[strlen(sperre) - 5] = 0;
            nftw(alt, weg, 16, FTW_DEPTH | FTW_PHYS);
            unlink(sperre);
        }
        close(fd);
    }
    closedir(d);
}

int main(int argc, char **argv)
{
    char selbst[PATH_MAX], cache[PATH_MAX], app[PATH_MAX], apprun[PATH_MAX], hier[PATH_MAX];
    const ssize_t l = readlink("/proc/self/exe", selbst, sizeof selbst - 1);
    if (l <= 0)
        ende("/proc/self/exe");
    selbst[l] = 0;
    const size_t beginn = abbildBeginn(selbst);

    if (argc > 1 && strcmp(argv[1], "--appimage-offset") == 0) {
        printf("%zu\n", beginn);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--appimage-extract") == 0) {
        auspacken(selbst, beginn, "squashfs-root");
        puts("squashfs-root");
        return 0;
    }

    const char *xdg = getenv("XDG_CACHE_HOME"), *heim = getenv("HOME");
    if (xdg && xdg[0] == '/') {
        ordner(xdg);
        pfad(cache, xdg, "tanzturnier-appimage");
    } else {
        if (!heim || heim[0] != '/') {
            errno = ENOENT;
            ende("HOME");
        }
        pfad(app, heim, ".cache");
        ordner(app);
        pfad(cache, app, "tanzturnier-appimage");
    }
    ordner(cache);
    // Darin liegen Programme: Der Ordner muss dem Benutzer gehören und nur ihm.
    struct stat s;
    if (lstat(cache, &s) != 0 || !S_ISDIR(s.st_mode) || s.st_uid != geteuid() || chmod(cache, 0700) != 0) {
        errno = EPERM;
        ende(cache);
    }

    // Ohne O_CLOEXEC: Die Sperre bleibt, solange das Programm läuft.
    pfad(app, cache, KENNUNG ".lock");
    const int sperre = open(app, O_RDWR | O_CREAT | O_NOFOLLOW, 0600);
    if (sperre < 0 || flock(sperre, LOCK_SH) != 0)
        ende(app);
    pfad(app, cache, KENNUNG);
    auspacken(selbst, beginn, app);
    alteFassungenLoeschen(cache);

    setenv("APPIMAGE", selbst, 1); // daran erkennt updateSystem() das Paket
    setenv("APPDIR", app, 1);
    setenv("ARGV0", argv[0], 1);
    if (getcwd(hier, sizeof hier))
        setenv("OWD", hier, 1);
    pfad(apprun, app, "AppRun");
    execv(apprun, argv);
    ende(apprun);
}
