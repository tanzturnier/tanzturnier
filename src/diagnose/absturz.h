// Letzte Worte bei einem Absturz (docs/diagnose.md). Im abstürzenden Programm ist
// fast nichts mehr erlaubt; es schreibt deshalb nur den Stapel in den Ordner des
// Laufs. Alles Weitere tut der Wächter, ein eigener Prozess (waechter.h).
//   Linux, macOS  Signalbehandlung, Stapel als Text (absturz.txt)
//   Windows       der Wächter schreibt ein Minidump (absturz.dmp), dazu absturz.txt
#pragma once

#include <QString>

namespace tz {

constexpr auto kAbsturzText = "absturz.txt";
constexpr auto kAbsturzDump = "absturz.dmp";
constexpr auto kHaengerText = "haenger.txt";
constexpr auto kHaengerDump = "haenger.dmp";
constexpr auto kWindowsText = "windows-eintrag.txt";  // was Windows selbst zum Absturz vermerkt hat
constexpr auto kVonAussen = "beendet-von-aussen.txt"; // Abmelden, Herunterfahren, kill

// Im Programm, nach Flugschreiber::starte. `marke` verbindet unter Windows mit dem Wächter.
void richteAbsturzfangEin(const QString &lauf, const QString &version, const QString &marke);

// Im Wächter: Stapel eines hängenden Programms festhalten.
void halteStapelFest(qint64 pid, const QString &lauf);

// Liest den Eintrag „Application Error“ (als XML) des Prozesses `pid` von `programm`; leer, wenn er
// zu einem anderen gehört. Ohne Pfade: Darin steht der Name des Benutzers.
QString windowsEintrag(const QString &xml, const QString &programm, qint64 pid);

#ifdef Q_OS_WIN
// Im Wächter: der Eintrag zum Prozess im Windows-Protokoll „Anwendung“, leer, wenn (noch) keiner da ist.
QString holeWindowsEintrag(const QString &programm, qint64 pid);

// Im Wächter: wartet auf das Zeichen des abstürzenden Programms und schreibt das Minidump.
class Dumpwache {
public:
    Dumpwache(qint64 pid, const QString &lauf, const QString &marke);
    ~Dumpwache();
    Dumpwache(const Dumpwache &) = delete;
    Dumpwache &operator=(const Dumpwache &) = delete;

private:
    struct Teil;
    Teil *m;
};
#endif

} // namespace tz
