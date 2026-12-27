#include <iostream>
#include <cstdlib>
#include <Windows.h>
#include "HT.h"

#pragma comment(lib, "D:\\5_sem_bstu\\SP\\Lab_5\\OS13\\x64\\Debug\\OS13_HTCOM_LIB.lib")

using namespace std;

int main(int argc, char* argv[])
{
	const char* filename = (argc > 1) ? argv[1] : "file.ht";
	srand(GetCurrentProcessId());

	HT::HTHANDLE* ht = HT::Open(filename);
	if (!ht)
	{
		cout << "Error: Cannot open HT-Storage. Is OS13_START running?\n";
		return 1;
	}

	cout << "OS13_0402 (INSERT) STARTED. Press Ctrl+C or run OS13_STOP to stop.\n\n";

	while (!HT::IsStopped(ht))
	{
		int keyNum = rand() % 50;
		int payload = 0;

		HT::Element* el = new HT::Element(&keyNum, 4, &payload, 4);

		if (HT::Insert(ht, el))
		{
			cout << "[INSERT] Key: " << keyNum << " | Payload: " << payload << " -> SUCCESS\n";
		}
		else
		{
			const char* err = HT::GetLastError(ht);
			cout << "[INSERT] Key: " << keyNum << " -> FAILED (" << (err ? err : "error") << ")\n";
		}

		delete el;
		Sleep(1000);
	}

	cout << "\n[OS13_0402] Access stopped by OS13_STOP. Exiting.\n";
	HT::Close(ht);
	return 0;
}