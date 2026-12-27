#pragma once
#include "Winsock2.h"

#define CS_CALL     "Hello"
#define CS_UDP_PORT 2000
#define CS_TCP_PORT 2000

void   CsInit();
void   CsCleanup();
SOCKET CsConnect(SOCKADDR_IN* serv, short port, const char* service);
int    CsSend(SOCKET s, const char* buf, int len);
int    CsRecv(SOCKET s, char* buf, int len);
void   CsClose(SOCKET s);

bool   CsGetServer(const char* call, short port, SOCKADDR_IN* from, int timeoutMs, const char* bcast = NULL);