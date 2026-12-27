#include "RConsoleAPI.h"
#include <cstring>
using namespace std;

static string SetPipeError(string msg, DWORD code)
{
    return msg + to_string((unsigned long)code);
}

HANDLE RcOpen(const char* host, const char* pipeName)
{
    string pn = string("\\\\") + host + "\\pipe\\" + pipeName;
    HANDLE h = CreateFileA(pn.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        throw SetPipeError("CreateFile:", GetLastError());
    return h;
}

void RcSend(HANDLE h, const char* command)
{
    DWORD wb;
    if (!WriteFile(h, command, (DWORD)strlen(command) + 1, &wb, NULL))
        throw SetPipeError("WriteFile:", GetLastError());
}

string RcRecv(HANDLE h)
{
    char buf[256];
    DWORD rb;
    if (!ReadFile(h, buf, sizeof(buf) - 1, &rb, NULL))
        throw SetPipeError("ReadFile:", GetLastError());
    buf[rb] = 0;
    return buf;
}

void RcClose(HANDLE h)
{
    CloseHandle(h);
}