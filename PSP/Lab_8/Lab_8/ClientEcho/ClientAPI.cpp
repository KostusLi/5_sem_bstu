#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#include "ClientAPI.h"
#include <string>
#include <cstring>
#include <iphlpapi.h>
#include <vector>
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "WS2_32.lib")
using namespace std;
#include "WsaErrors.h"

void CsInit()
{
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 0), &wsaData) != 0)
        throw SetErrorMsgText("Startup:", WSAGetLastError());
}

void CsCleanup()
{
    if (WSACleanup() == SOCKET_ERROR)
        throw SetErrorMsgText("Cleanup:", WSAGetLastError());
}

SOCKET CsConnect(SOCKADDR_IN* serv, short port, const char* service)
{
    SOCKET s;
    if ((s = socket(AF_INET, SOCK_STREAM, NULL)) == INVALID_SOCKET)
        throw SetErrorMsgText("socket:", WSAGetLastError());
    SOCKADDR_IN a = *serv;
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    if (connect(s, (sockaddr*)&a, sizeof(a)) == SOCKET_ERROR)
    {
        int e = WSAGetLastError();
        closesocket(s);
        throw SetErrorMsgText("connect:", e);
    }
    if (send(s, service, (int)strlen(service) + 1, 0) == SOCKET_ERROR)
    {
        int e = WSAGetLastError();
        closesocket(s);
        throw SetErrorMsgText("send:", e);
    }
    Sleep(200);
    return s;
}

int CsSend(SOCKET s, const char* buf, int len)
{
    int n;
    if ((n = send(s, buf, len, 0)) == SOCKET_ERROR)
        throw SetErrorMsgText("send:", WSAGetLastError());
    return n;
}

int CsRecv(SOCKET s, char* buf, int len)
{
    int n;
    if ((n = recv(s, buf, len, 0)) == SOCKET_ERROR)
        throw SetErrorMsgText("recv:", WSAGetLastError());
    return n;
}

void CsClose(SOCKET s)
{
    if (closesocket(s) == SOCKET_ERROR)
        throw SetErrorMsgText("closesocket:", WSAGetLastError());
}

bool CsGetServer(const char* call, short port, SOCKADDR_IN* from, int timeoutMs, const char* bcast) {
    bool rc = false;
    SOCKET s;
    if ((s = socket(AF_INET, SOCK_DGRAM, NULL)) == INVALID_SOCKET)
        throw SetErrorMsgText("socket:", WSAGetLastError());
    try
    {
        int optval = 1;
        if (setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char*)&optval, sizeof(int)) == SOCKET_ERROR)
            throw SetErrorMsgText("opt:", WSAGetLastError());
        u_long nonblk = 1;
        if (ioctlsocket(s, FIONBIO, &nonblk) == SOCKET_ERROR)
            throw SetErrorMsgText("ioctlsocket:", WSAGetLastError());

        SOCKADDR_IN all;
        all.sin_family = AF_INET;
        all.sin_port = htons(port);
        all.sin_addr.s_addr = bcast != NULL ? inet_addr(bcast) : INADDR_BROADCAST;

        DWORD start = GetTickCount(), lastSend = 0;
        bool sent = false;
        while (!rc && GetTickCount() - start < (DWORD)timeoutMs)
        {
            if (!sent || GetTickCount() - lastSend >= 1000)
            {
                if (sendto(s, call, (int)strlen(call) + 1, 0, (sockaddr*)&all, sizeof(all)) == SOCKET_ERROR)
                    throw SetErrorMsgText("sendto:", WSAGetLastError());
                sent = true;
                lastSend = GetTickCount();
            }
            char ibuf[50];
            int lfrom = sizeof(SOCKADDR_IN);
            int lb = recvfrom(s, ibuf, sizeof(ibuf) - 1, 0, (sockaddr*)from, &lfrom);
            if (lb == SOCKET_ERROR)
            {
                int e = WSAGetLastError();
                if (e == WSAEWOULDBLOCK || e == WSAECONNRESET) Sleep(10);
                else throw SetErrorMsgText("recvfrom:", e);
            }
            else
            {
                ibuf[lb] = 0;
                if (strcmp(ibuf, call) == 0) rc = true;
            }
        }
    }
    catch (string)
    {
        closesocket(s);
        throw;
    }
    closesocket(s);
    return rc;
}