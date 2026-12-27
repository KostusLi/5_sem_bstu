#include <windows.h>

static ULONGLONG ToU64(const SYSTEMTIME& st)
{
    FILETIME ft;
    SystemTimeToFileTime(&st, &ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return u.QuadPart;
}

static void Out(const char* s)
{
    DWORD w;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, lstrlenA(s), &w, NULL);
}

int main()
{
    SYSTEMTIME utc, loc;
    GetSystemTime(&utc);
    GetLocalTime(&loc);

    LONGLONG diff = (LONGLONG)ToU64(loc) - (LONGLONG)ToU64(utc);
    LONGLONG half = 300000000LL;
    LONGLONG minutes = (diff + (diff >= 0 ? half : -half)) / 600000000LL;

    char sign = minutes < 0 ? '-' : '+';
    if (minutes < 0) minutes = -minutes;

    char buf[128];
    Out("User-c066fbe2\r\n");
    wsprintfA(buf, "%04d-%02d-%02d-T-%02d:%02d:%02d%c%02d:%02d\r\n",
        loc.wYear, loc.wMonth, loc.wDay,
        loc.wHour, loc.wMinute, loc.wSecond,
        sign, (int)(minutes / 60), (int)(minutes % 60));
    Out(buf);
    return 0;
}