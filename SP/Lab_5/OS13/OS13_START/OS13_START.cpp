#include <iostream>
#include <conio.h>
#include <Windows.h>
#include "HT.h"

#pragma comment(lib, "D:\\5_sem_bstu\\SP\\Lab_5\\OS13\\x64\\Debug\\OS13_HTCOM_LIB.lib")

using namespace std;

int main(int argc, char* argv[])
{
	if (argc != 2)
	{
		cout << "Usage: OS13_START <filename>\n";
		return 1;
	}

	const char* filename = argv[1];

	HT::HTHANDLE* ht = HT::Open(filename, true);
	if (ht)
	{
		cout << "HT-Storage Start filename=" << filename
			<< ", snapshotinterval=" << ht->SecSnapshotInterval
			<< " capacity=" << ht->Capacity
			<< ", maxkeylength=" << ht->MaxKeyLength
			<< ", maxdatalength = " << ht->MaxPayloadLength << endl;

		cout << "Press any key or run OS13_STOP to stop...\n";

		while (!HT::IsStopped(ht))
		{
			if (_kbhit())
			{
				_getch();
				HT::Stop(ht);
				break;
			}
			Sleep(100);
		}

		HT::Close(ht);
		cout << "HT-Storage Stopped and Closed.\n";
	}
	else
	{
		cout << "Error starting HT-Storage\n";
		return 1;
	}

	return 0;
}