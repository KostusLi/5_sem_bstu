#include <iostream>
#include "HT.h"

#pragma comment(lib, "D:\\5_sem_bstu\\SP\\Lab_5\\OS13\\x64\\Debug\\OS13_HTCOM_LIB.lib")

using namespace std;

int main(int argc, char* argv[])
{
	if (argc != 2)
	{
		cout << "Usage: OS13_STOP <filename>\n";
		return 1;
	}

	const char* filename = argv[1];

	HT::HTHANDLE* ht = HT::Open(filename);
	if (ht)
	{
		HT::Snap(ht);
		HT::Stop(ht);
		HT::Close(ht);
		cout << "HT-Storage Stopped (snapshot completed, client access terminated).\n";
	}
	else
	{
		cout << "Error: HT-Storage is not running or cannot be opened.\n";
		return 1;
	}

	return 0;
}