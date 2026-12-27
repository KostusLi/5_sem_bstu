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

	cout << "OS13_0404 (UPDATE) STARTED. Press Ctrl+C or run OS13_STOP to stop.\n\n";

	while (!HT::IsStopped(ht))
	{
		int keyNum = rand() % 50;
		HT::Element* searchEl = new HT::Element(&keyNum, 4);

		HT::Element* readEl = HT::Get(ht, searchEl);
		if (readEl)
		{
			int currentPayload = *(int*)readEl->payload;
			int newPayload = currentPayload + 1;

			if (HT::Update(ht, readEl, &newPayload, 4))
			{
				cout << "[UPDATE] Key: " << keyNum << " | " << currentPayload << " -> " << newPayload << " SUCCESS\n";
			}
			else
			{
				const char* err = HT::GetLastError(ht);
				cout << "[UPDATE] Key: " << keyNum << " -> FAILED (" << (err ? err : "error") << ")\n";
			}

			delete[](char*)readEl->key;
			delete[](char*)readEl->payload;
			delete readEl;
		}
		else
		{
			const char* err = HT::GetLastError(ht);
			cout << "[UPDATE] Key: " << keyNum << " -> FAILED (" << (err ? err : "error") << ")\n";
		}

		delete searchEl;
		Sleep(1000);
	}

	cout << "\n[OS13_0404] Access stopped by OS13_STOP. Exiting.\n";
	HT::Close(ht);
	return 0;
}