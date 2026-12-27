#include "RConsoleAPI.h"
#include <iostream>
#include <string>
using namespace std;

// RConsole [имя_компьютера] [имя_канала]
int main(int argc, char* argv[])
{
    const char* host = argc > 1 ? argv[1] : ".";
    const char* pipe = argc > 2 ? argv[2] : "Tube";
    HANDLE h = INVALID_HANDLE_VALUE;
    try
    {
        h = RcOpen(host, pipe);
        cout << "RConsole connected. Commands: start stop exit statistics wait shutdown, help, quit" << endl;
        string cmd;
        while (true)
        {
            cout << "> ";
            if (!(cin >> cmd)) break;
            if (cmd == "help")
            {
                cout << "start stop exit statistics wait shutdown | quit - leave console" << endl;
                continue;
            }
            if (cmd == "quit") break;
            RcSend(h, cmd.c_str());
            cout << RcRecv(h) << endl;
            if (cmd == "exit" || cmd == "shutdown") break;
        }
        RcClose(h);
    }
    catch (string errorMsgText)
    {
        cout << endl << errorMsgText << endl;
        if (h != INVALID_HANDLE_VALUE) RcClose(h);
    }
    return 0;
}