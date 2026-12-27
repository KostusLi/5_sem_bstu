#include <windows.h>
#include <cstdio>
#include <cstring>

static bool Start(const char* dir, DWORD sec, PROCESS_INFORMATION& pi)
{
    char cmd[MAX_PATH * 2];
    sprintf_s(cmd, "\"%sLab_07x.exe\" %lu", dir, sec);

    STARTUPINFOA si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    return CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi) != 0;
}

static void Report(const char* name, PROCESS_INFORMATION& pi)
{
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);

    FILETIME c, e, k, u;
    GetProcessTimes(pi.hProcess, &c, &e, &k, &u);
    ULARGE_INTEGER cu, eu;
    cu.LowPart = c.dwLowDateTime; cu.HighPart = c.dwHighDateTime;
    eu.LowPart = e.dwLowDateTime; eu.HighPart = e.dwHighDateTime;
    unsigned long long ms = (eu.QuadPart - cu.QuadPart) / 10000ULL;

    printf("%s: PID %lu, exit code %lu, lifetime %llu.%03llu s\n",
        name, pi.dwProcessId, code, ms / 1000, ms % 1000);
}

int main()
{
    printf("User-c066fbe2\n");

    char dir[MAX_PATH];
    GetModuleFileNameA(NULL, dir, MAX_PATH);
    char* p = strrchr(dir, '\\');
    p[1] = 0;

    PROCESS_INFORMATION pi1, pi2;

    if (!Start(dir, 60, pi1))
    {
        printf("Child 1 start error: %lu\n", GetLastError());
        return 1;
    }
    printf("Child 1 started: PID %lu, 60 s\n", pi1.dwProcessId);

    if (!Start(dir, 120, pi2))
    {
        printf("Child 2 start error: %lu\n", GetLastError());
        WaitForSingleObject(pi1.hProcess, INFINITE);
        CloseHandle(pi1.hProcess);
        CloseHandle(pi1.hThread);
        return 1;
    }
    printf("Child 2 started: PID %lu, 120 s\n", pi2.dwProcessId);

    printf("Waiting for children...\n");
    HANDLE h[2] = { pi1.hProcess, pi2.hProcess };
    WaitForMultipleObjects(2, h, TRUE, INFINITE);

    Report("Child 1", pi1);
    Report("Child 2", pi2);
    printf("Both children finished\n");

    CloseHandle(pi1.hProcess);
    CloseHandle(pi1.hThread);
    CloseHandle(pi2.hProcess);
    CloseHandle(pi2.hThread);
    return 0;
}