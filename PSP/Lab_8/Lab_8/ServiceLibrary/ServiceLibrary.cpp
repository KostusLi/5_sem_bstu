#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#include "Contact.h"
#include <ctime>
#include <cstdlib>
#include <cstdio>
#include "DefineTableService.h"
#pragma comment(lib, "WS2_32.lib")

Contact* SvcBegin(LPVOID prm, const char* name)
{
    Contact* c = (Contact*)prm;
    strcpy_s(c->srvname, sizeof(c->srvname), name);
    srand((unsigned)(GetTickCount() ^ GetCurrentThreadId()));
    QueueUserAPC(c->ASStart, c->hAcceptServer, (ULONG_PTR)c);
    return c;
}

int SvcRecv(Contact* c, char* buf, int len)
{
    int n = recv(c->s, buf, len - 1, 0);
    if (n > 0) buf[n] = 0;
    return n;
}

bool SvcSend(Contact* c, const char* buf, int len)
{
    return send(c->s, buf, len, 0) != SOCKET_ERROR;
}

void SvcEnd(Contact* c, Contact::ST st, const char* msg)
{
    closesocket(c->s);
    c->SetST(st, msg);
    QueueUserAPC(c->ASFinish, c->hAcceptServer, (ULONG_PTR)c);
}

DWORD WINAPI EchoServer(LPVOID prm)
{
    Contact* c = SvcBegin(prm, "EchoServer");
    char buf[256];
    int n;
    while ((n = SvcRecv(c, buf, sizeof(buf))) > 0)
    {
        if (!SvcSend(c, buf, n))
        {
            SvcEnd(c, Contact::ABORT, "send error");
            return 1;
        }
    }
    if (n == 0) SvcEnd(c, Contact::FINISH, "ok");
    else        SvcEnd(c, Contact::ABORT, "recv error");
    return 0;
}

DWORD WINAPI TimeServer(LPVOID prm)
{
    Contact* c = SvcBegin(prm, "TimeServer");
    char buf[256], out[40];
    int n;
    while ((n = SvcRecv(c, buf, sizeof(buf))) > 0)
    {
        if (strcmp(buf, "time") != 0)
        {
            SvcEnd(c, Contact::FINISH, "other request");
            return 0;
        }
        time_t t = time(NULL);
        tm lt;
        localtime_s(&lt, &t);
        strftime(out, sizeof(out), "%d.%m.%Y/%H:%M:%S", &lt);
        if (!SvcSend(c, out, (int)strlen(out) + 1))
        {
            SvcEnd(c, Contact::ABORT, "send error");
            return 1;
        }
    }
    if (n == 0) SvcEnd(c, Contact::FINISH, "ok");
    else SvcEnd(c, Contact::ABORT, "recv error");
    return 0;
}

DWORD WINAPI RandServer(LPVOID prm)
{
    Contact* c = SvcBegin(prm, "RandServer");
    char buf[256];
    int n;
    while ((n = SvcRecv(c, buf, sizeof(buf))) > 0)
    {
        if (strcmp(buf, "rand") != 0)
        {
            SvcEnd(c, Contact::FINISH, "other request");
            return 0;
        }
        int r = (int)(((unsigned)rand() << 17) ^ ((unsigned)rand() << 2) ^ (unsigned)rand());
        if (!SvcSend(c, (const char*)&r, sizeof(r)))
        {
            SvcEnd(c, Contact::ABORT, "send error");
            return 1;
        }
    }
    if (n == 0) SvcEnd(c, Contact::FINISH, "ok");
    else SvcEnd(c, Contact::ABORT, "recv error");
    return 0;
}

static char g_thost[100] = "127.0.0.1";
static int  g_tport = 2001;

extern "C" __declspec(dllexport) void TunnelTarget(const char* host, int port)
{
    strcpy_s(g_thost, sizeof(g_thost), host);
    g_tport = port;
}

static bool SendAll(SOCKET s, const char* buf, int len)
{
    int sent = 0;
    while (sent < len)
    {
        int n = send(s, buf + sent, len - sent, 0);
        if (n == SOCKET_ERROR) return false;
        sent += n;
    }
    return true;
}

DWORD WINAPI TunnelServer(LPVOID prm)
{
    Contact* c = SvcBegin(prm, "TunnelServer");
    SOCKET t = socket(AF_INET, SOCK_STREAM, NULL);
    hostent* h = gethostbyname(g_thost);
    if (t == INVALID_SOCKET || h == NULL)
    {
        if (t != INVALID_SOCKET) closesocket(t);
        SvcEnd(c, Contact::ABORT, "tunnel host");
        return 1;
    }
    SOCKADDR_IN peer;
    memset(&peer, 0, sizeof(peer));
    peer.sin_family = AF_INET;
    peer.sin_port = htons((u_short)g_tport);
    memcpy(&peer.sin_addr, h->h_addr_list[0], h->h_length);
    if (connect(t, (sockaddr*)&peer, sizeof(peer)) == SOCKET_ERROR)
    {
        closesocket(t);
        SvcEnd(c, Contact::ABORT, "tunnel connect");
        return 1;
    }
    c->sp = t;

    char buf[512];
    Contact::ST st = Contact::FINISH;
    const char* msg = "ok";
    while (true)
    {
        fd_set rd;
        FD_ZERO(&rd);
        FD_SET(c->s, &rd);
        FD_SET(t, &rd);
        if (select(0, &rd, NULL, NULL, NULL) == SOCKET_ERROR)
        {
            st = Contact::ABORT;
            msg = "select error";
            break;
        }
        if (FD_ISSET(c->s, &rd))
        {
            int n = recv(c->s, buf, sizeof(buf), 0);
            if (n <= 0)
            {
                if (n < 0) { st = Contact::ABORT; msg = "client recv"; }
                break;
            }
            printf("Tunnel: client -> server %d bytes\n", n);
            if (!SendAll(t, buf, n)) { st = Contact::ABORT; msg = "server send"; break; }
        }
        if (FD_ISSET(t, &rd))
        {
            int n = recv(t, buf, sizeof(buf), 0);
            if (n <= 0)
            {
                if (n < 0) { st = Contact::ABORT; msg = "server recv"; }
                break;
            }
            printf("Tunnel: server -> client %d bytes\n", n);
            if (!SendAll(c->s, buf, n)) { st = Contact::ABORT; msg = "client send"; break; }
        }
    }
    closesocket(t);
    c->sp = INVALID_SOCKET;
    SvcEnd(c, st, msg);
    return st == Contact::FINISH ? 0 : 1;
}

BEGIN_TABLESERVICE
ENTRYSERVICE("echo", EchoServer),
ENTRYSERVICE("time", TimeServer),
ENTRYSERVICE("rand", RandServer),
ENTRYSERVICE("tunnel", TunnelServer)
END_TABLESERVICE;

extern "C" __declspec(dllexport) HANDLE SSS(char* id, LPVOID prm)
{
    HANDLE rc = NULL;
    size_t i = 0;
    while (i < SIZETS && strcmp(TABLESERVICE_ID(i), id) != 0) i++;
    if (i < SIZETS)
    {
        rc = CreateThread(NULL, 0, TABLESERVICE_FN(i), prm, CREATE_SUSPENDED, NULL);
        if (rc != NULL) SetThreadPriority(rc, THREAD_PRIORITY_NORMAL);
    }
    return rc;
}

BOOL APIENTRY DllMain(HMODULE hinst, DWORD rcall, LPVOID wres)
{
    return TRUE;
}