#include "find_game.h"
#include <Windows.h>
#include <TlHelp32.h>

unsigned long find_game()
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof pe;
    unsigned long pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (!wcscmp(pe.szExeFile, L"ROB RUN.exe")) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}
