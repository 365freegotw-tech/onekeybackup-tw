/* OneKeyBackup TW Win7 WinRE launcher — keelungIT — MIT */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <stdio.h>

int wmain(void) {
    wchar_t cmd[] = L"X:\\Windows\\System32\\cmd.exe /k X:\\OKB\\start-okb.cmd";
    STARTUPINFOW s = {0};
    PROCESS_INFORMATION p = {0};
    s.cb = sizeof(s);
    wprintf(L"OneKeyBackup TW Win7 WinRE launcher: starting native cmd dispatcher\n");
    fflush(stdout);
    if (!CreateProcessW(0, cmd, 0, 0, TRUE, 0, 0, 0, &s, &p)) {
        wprintf(L"CreateProcess error=%lu\n", GetLastError());
        Sleep(INFINITE);
        return 1;
    }
    CloseHandle(p.hThread);
    WaitForSingleObject(p.hProcess, INFINITE);
    CloseHandle(p.hProcess);
    return 0;
}
