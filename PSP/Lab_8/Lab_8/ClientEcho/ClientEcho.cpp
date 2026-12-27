#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#include "ClientAPI.h"
#include <iostream>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace std;

// ClientEcho [count] [delay_ms] [badreq]
int main(int argc, char* argv[])
{
    int count = argc > 1 ? atoi(argv[1]) : 5;
    int delay = argc > 2 ? atoi(argv[2]) : 0;
    bool badreq = argc > 3 && strcmp(argv[3], "badreq") == 0;
    const char* call = argc > 4 ? argv[4] : CS_CALL;
    const char* bcast = argc > 5 ? argv[5] : NULL;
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
        SOCKET s = CsConnect(&serv, CS_TCP_PORT, badreq ? "ech" : "echo");
        char buf[100];
        if (badreq)
        {
            int n = CsRecv(s, buf, sizeof(buf));
            if (n > 0) cout << "server: " << buf << endl;
            else       cout << "server closed connection" << endl;
        }
        else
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
        CsClose(s);
        CsCleanup();
    }
    catch (string errorMsgText)
    {
        cout << endl << errorMsgText << endl;
    }
    return 0;
}