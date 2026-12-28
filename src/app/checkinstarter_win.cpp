// „Tanzturnier Check-in.exe“: startet das daneben liegende tanzturnier.exe mit
// --checkin (checkinplatz.h). Kein zweites Programm: So gibt es weiter nur eine
// Version, und die Datei bleibt klein.
#include <windows.h>

#include <string>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR parameter, int)
{
    std::wstring ordner(32768, L'\0');
    ordner.resize(GetModuleFileNameW(nullptr, ordner.data(), static_cast<DWORD>(ordner.size())));
    ordner.resize(ordner.find_last_of(L'\\') + 1);
    const std::wstring programm = ordner + L"tanzturnier.exe";
    std::wstring zeile = L"\"" + programm + L"\" --checkin";
    if (parameter && *parameter)
        zeile += std::wstring(L" ") + parameter;
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION prozess{};
    if (!CreateProcessW(programm.c_str(), zeile.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &prozess)) {
        MessageBoxW(nullptr,
                    (L"Das Programm wurde nicht gefunden oder l\u00e4sst sich nicht starten:\n" + programm
                     + L"\n\nDiese Datei muss im Installationsordner von Tanzturnier liegen. F\u00fcr den Desktop bitte eine Verkn\u00fcpfung anlegen.")
                        .c_str(),
                    L"Tanzturnier Check-in", MB_OK | MB_ICONERROR);
        return 1;
    }
    AllowSetForegroundWindow(prozess.dwProcessId); // das Fenster soll vorn erscheinen
    CloseHandle(prozess.hThread);
    CloseHandle(prozess.hProcess);
    return 0;
}
