#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#include "ClientAPI.h"
#include <iostream>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace std;

// ClientTunnel <echo|time|rand|другое_слово> [count] [delay_ms] [позывной] [hops]
int main(int argc, char* argv[])
{
    const char* service = argc > 1 ? argv[1] : "echo";
    int count = argc > 2 ? atoi(argv[2]) : 3;
    int delay = argc > 3 ? atoi(argv[3]) : 0;
    const char* call = argc > 4 ? argv[4] : CS_CALL;
    int hops = argc > 5 ? atoi(argv[5]) : 1;
    const char* bcast = argc > 6 ? argv[6] : NULL;

    try
    {
        CsInit();
        SOCKADDR_IN serv;
        memset(&serv, 0, sizeof(serv));
        if (!CsGetServer(call, CS_UDP_PORT, &serv, 3000, bcast))
        {
            cout << "server not found" << endl;
            CsCleanup();
            return 1;
        }
        cout << "server found: " << inet_ntoa(serv.sin_addr) << endl;
        SOCKET s = CsConnect(&serv, CS_TCP_PORT, "tunnel");
        for (int i = 1; i < hops; i++)
        {
            CsSend(s, "tunnel", 7);
            Sleep(200);
        }
        CsSend(s, service, (int)strlen(service) + 1);
        Sleep(200);

        char buf[100];
        if (strcmp(service, "echo") == 0)
        {
            for (int i = 1; i <= count; i++)
            {
                sprintf(buf, "Hello from Client %d", i);
                CsSend(s, buf, (int)strlen(buf) + 1);
                CsRecv(s, buf, sizeof(buf));
                cout << buf << endl;
                if (delay > 0) Sleep(delay);
            }
        }
        else if (strcmp(service, "time") == 0)
        {
            for (int i = 0; i < count; i++)
            {
                CsSend(s, "time", 5);
                CsRecv(s, buf, sizeof(buf));
                cout << buf << endl;
                if (delay > 0) Sleep(delay);
            }
        }
        else if (strcmp(service, "rand") == 0)
        {
            for (int i = 0; i < count; i++)
            {
                int r = 0;
                CsSend(s, "rand", 5);
                CsRecv(s, (char*)&r, sizeof(r));
                cout << r << endl;
                if (delay > 0) Sleep(delay);
            }
        }
        else
        {
            int n = CsRecv(s, buf, sizeof(buf));
            if (n > 0) cout << "server: " << buf << endl;
            else       cout << "server closed connection" << endl;
        }
        CsClose(s);
        CsCleanup();
    }
    catch (string errorMsgText)
    {
        cout << endl << errorMsgText << endl;
    }
    return 0;
}