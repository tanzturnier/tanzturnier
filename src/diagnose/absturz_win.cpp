#include "diagnose/absturz.h"

#include <QDir>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// dbghelp.h braucht windows.h davor
#include <dbghelp.h>
#include <winevt.h>

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <thread>

namespace tz {

namespace {

constexpr DWORD kEigenerCode = 0xE0545A31; // abort, terminate, ungültige Angabe an die Laufzeit

struct Nachricht { // im gemeinsamen Speicher
    DWORD faden;
    ULONG64 zeiger; // EXCEPTION_POINTERS im abstürzenden Prozess
};

std::wstring w(const QString &s) { return s.toStdWString(); }
QString nameVon(const QString &marke, const char *was) { return QStringLiteral("Local\\Tanzturnier-%1-%2").arg(marke, QLatin1String(was)); }

wchar_t g_text[MAX_PATH * 2];
char g_version[64];
Nachricht *g_nachricht = nullptr;
HANDLE g_frage = nullptr, g_fertig = nullptr;
LONG g_drin = 0;

void schreibeText(const EXCEPTION_POINTERS *p)
{
    const HANDLE f = CreateFileW(g_text, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    const EXCEPTION_RECORD *r = p->ExceptionRecord;
    HMODULE modul = nullptr;
    char datei[MAX_PATH] = "";
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       static_cast<LPCWSTR>(r->ExceptionAddress), &modul);
    if (modul)
        GetModuleFileNameA(modul, datei, MAX_PATH);
    const char *kurz = std::strrchr(datei, '\\');
    char b[512];
    const int n = std::snprintf(b, sizeof b, "Tanzturnier %s\r\nAusnahme 0x%08lx in %s+0x%llx, Faden %lu\r\n", g_version, r->ExceptionCode,
                                kurz ? kurz + 1 : datei,
                                static_cast<unsigned long long>(reinterpret_cast<ULONG_PTR>(r->ExceptionAddress) - reinterpret_cast<ULONG_PTR>(modul)),
                                GetCurrentThreadId());
    DWORD geschrieben = 0;
    if (n > 0)
        WriteFile(f, b, DWORD(n), &geschrieben, nullptr);
    CloseHandle(f);
}

LONG WINAPI absturz(EXCEPTION_POINTERS *p)
{
    if (InterlockedExchange(&g_drin, 1))
        Sleep(INFINITE); // zweiter Faden: Der erste beendet das Programm
    schreibeText(p);
    if (g_nachricht && g_frage && g_fertig) {
        g_nachricht->faden = GetCurrentThreadId();
        g_nachricht->zeiger = reinterpret_cast<ULONG_PTR>(p);
        SetEvent(g_frage);
        WaitForSingleObject(g_fertig, 20'000);
    }
    return EXCEPTION_EXECUTE_HANDLER; // ohne das Fenster „funktioniert nicht mehr“
}

[[noreturn]] void wirf()
{
    RaiseException(kEigenerCode, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    std::_Exit(3);
}

bool schreibeDump(HANDLE prozess, DWORD pid, const QString &datei, MINIDUMP_EXCEPTION_INFORMATION *info)
{
    const HANDLE f = CreateFileW(w(QDir::toNativeSeparators(datei)).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    // Nur die Aufrufkette: FilterMemory nullt im Stapel alles, was dafür nicht nötig ist. Dort
    // stünden sonst PINs, Kennwörter und Namen, und das Abbild geht ohne Rückfrage hinaus.
    const auto art = MINIDUMP_TYPE(MiniDumpNormal | MiniDumpFilterMemory | MiniDumpFilterModulePaths | MiniDumpWithThreadInfo
                                   | MiniDumpWithUnloadedModules);
    const bool ok = MiniDumpWriteDump(prozess, pid, f, art, info, nullptr, nullptr);
    CloseHandle(f);
    return ok;
}

} // namespace

void richteAbsturzfangEin(const QString &lauf, const QString &version, const QString &marke)
{
    const std::wstring text = w(QDir::toNativeSeparators(lauf + QLatin1Char('/') + QLatin1String(kAbsturzText)));
    if (text.size() >= std::size(g_text))
        return;
    std::copy(text.c_str(), text.c_str() + text.size() + 1, g_text);
    std::snprintf(g_version, sizeof g_version, "%s", version.toUtf8().constData());

    // Angelegt vom Programm, geöffnet vom Wächter: Es gibt sie also vor dessen Start.
    if (const HANDLE s = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Nachricht), w(nameVon(marke, "daten")).c_str()))
        g_nachricht = static_cast<Nachricht *>(MapViewOfFile(s, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Nachricht)));
    g_frage = CreateEventW(nullptr, FALSE, FALSE, w(nameVon(marke, "frage")).c_str());
    g_fertig = CreateEventW(nullptr, FALSE, FALSE, w(nameVon(marke, "fertig")).c_str());

    ULONG platz = 64 * 1024; // auch ein übergelaufener Stapel meldet sich noch
    SetThreadStackGuarantee(&platz);
    SetUnhandledExceptionFilter(absturz);
    std::set_terminate([] { wirf(); });
    _set_invalid_parameter_handler([](const wchar_t *, const wchar_t *, const wchar_t *, unsigned, uintptr_t) { wirf(); });
    _set_purecall_handler([] { wirf(); });
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    std::signal(SIGABRT, [](int) { wirf(); });
}

QString holeWindowsEintrag(const QString &programm, qint64 pid)
{
    // Nur die letzten fünf Minuten: Prozessnummern werden wieder vergeben.
    const EVT_HANDLE suche = EvtQuery(nullptr, L"Application",
                                      L"*[System[Provider[@Name='Application Error'] and EventID=1000 and TimeCreated[timediff(@SystemTime) <= 300000]]]",
                                      EvtQueryChannelPath | EvtQueryReverseDirection);
    if (!suche)
        return {};
    QString fund;
    EVT_HANDLE e = nullptr;
    for (DWORD n = 0; fund.isEmpty() && EvtNext(suche, 1, &e, 1000, 0, &n) && n; EvtClose(e)) {
        DWORD bytes = 0, werte = 0;
        EvtRender(nullptr, e, EvtRenderEventXml, 0, nullptr, &bytes, &werte); // nennt nur die Länge
        std::wstring xml(bytes / sizeof(wchar_t) + 1, L'\0');
        if (bytes && EvtRender(nullptr, e, EvtRenderEventXml, DWORD(xml.size() * sizeof(wchar_t)), xml.data(), &bytes, &werte))
            fund = windowsEintrag(QString::fromWCharArray(xml.c_str()), programm, pid);
    }
    EvtClose(suche);
    return fund;
}

void halteStapelFest(qint64 pid, const QString &lauf)
{
    if (const HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_DUP_HANDLE, FALSE, DWORD(pid))) {
        schreibeDump(p, DWORD(pid), lauf + QLatin1Char('/') + QLatin1String(kHaengerDump), nullptr);
        CloseHandle(p);
    }
}

struct Dumpwache::Teil {
    HANDLE prozess = nullptr, speicher = nullptr, frage = nullptr, fertig = nullptr, ende = nullptr;
    std::thread faden;
};

Dumpwache::Dumpwache(qint64 pid, const QString &lauf, const QString &marke) : m(new Teil)
{
    m->prozess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_DUP_HANDLE | SYNCHRONIZE, FALSE, DWORD(pid));
    m->speicher = OpenFileMappingW(FILE_MAP_READ, FALSE, w(nameVon(marke, "daten")).c_str());
    m->frage = OpenEventW(SYNCHRONIZE, FALSE, w(nameVon(marke, "frage")).c_str());
    m->fertig = OpenEventW(EVENT_MODIFY_STATE, FALSE, w(nameVon(marke, "fertig")).c_str());
    m->ende = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!m->prozess || !m->speicher || !m->frage || !m->fertig || !m->ende)
        return;
    m->faden = std::thread([t = m, pid, datei = lauf + QLatin1Char('/') + QLatin1String(kAbsturzDump)] {
        const HANDLE auf[] = {t->frage, t->ende};
        if (WaitForMultipleObjects(2, auf, FALSE, INFINITE) != WAIT_OBJECT_0)
            return;
        if (const auto *n = static_cast<const Nachricht *>(MapViewOfFile(t->speicher, FILE_MAP_READ, 0, 0, sizeof(Nachricht)))) {
            MINIDUMP_EXCEPTION_INFORMATION info{n->faden, reinterpret_cast<EXCEPTION_POINTERS *>(ULONG_PTR(n->zeiger)), TRUE};
            schreibeDump(t->prozess, DWORD(pid), datei, &info);
            UnmapViewOfFile(n);
        }
        SetEvent(t->fertig);
    });
}

Dumpwache::~Dumpwache()
{
    if (m->ende)
        SetEvent(m->ende);
    if (m->faden.joinable())
        m->faden.join();
    for (const HANDLE h : {m->prozess, m->speicher, m->frage, m->fertig, m->ende})
        if (h)
            CloseHandle(h);
    delete m;
}

} // namespace tz
