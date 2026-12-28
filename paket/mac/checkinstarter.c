// „Tanzturnier Check-in.app“: öffnet Tanzturnier mit --checkin (checkinplatz.h).
// Sucht das Programm neben sich, dann unter Programme, sonst über seine Kennung:
// macOS startet geladene Apps teils aus einem Zufallsordner, daneben liegt dann nichts.
#include <libproc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char pfad[PROC_PIDPATHINFO_MAXSIZE + 64] = "";
    if (proc_pidpath(getpid(), pfad, PROC_PIDPATHINFO_MAXSIZE) > 0) {
        for (int i = 0; i < 4; ++i) { // …/Tanzturnier Check-in.app/Contents/MacOS/checkin
            char *s = strrchr(pfad, '/');
            if (s)
                *s = 0;
        }
        strlcat(pfad, "/Tanzturnier.app", sizeof pfad);
    }
    const char *orte[] = {pfad, "/Applications/Tanzturnier.app"};
    for (int i = 0; i < 2; ++i)
        if (access(orte[i], F_OK) == 0)
            execl("/usr/bin/open", "open", "-n", "-a", orte[i], "--args", "--checkin", (char *)0);
    execl("/bin/sh", "sh", "-c",
          "/usr/bin/open -n -b " TANZTURNIER_KENNUNG " --args --checkin || /usr/bin/osascript -e "
          "'display alert \"Tanzturnier wurde nicht gefunden\" message "
          "\"Bitte Tanzturnier und Tanzturnier Check-in zusammen in den Ordner Programme ziehen.\"'",
          (char *)0);
    return 1;
}
