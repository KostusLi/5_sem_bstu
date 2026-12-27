#pragma once
#include <windows.h>
#include <string>

HANDLE      RcOpen(const char* host, const char* pipeName);
void        RcSend(HANDLE h, const char* command);
std::string RcRecv(HANDLE h);
void        RcClose(HANDLE h);