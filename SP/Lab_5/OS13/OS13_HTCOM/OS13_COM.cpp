#define _CRT_SECURE_NO_WARNINGS
#include <Windows.h>
#include <objbase.h>
#include <new>
#include <iostream>
#include <string>
#include <cstring>
#include <cctype>
#include "OS13_IFACE.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")

HRESULT RegisterServer(HMODULE hModule, const CLSID& clsid, const WCHAR* szFriendlyName, const WCHAR* szVerIndProgID, const WCHAR* szProgID);
HRESULT UnregisterServer(const CLSID& clsid, const WCHAR* szVerIndProgID, const WCHAR* szProgID);

HMODULE g_hModule = nullptr;
volatile LONG g_Components = 0;
volatile LONG g_ServerLocks = 0;

namespace HT
{
	HTHANDLE::HTHANDLE()
	{
		Capacity = 0; SecSnapshotInterval = 0; MaxKeyLength = 0; MaxPayloadLength = 0;
		File = NULL; FileMapping = NULL; Addr = NULL; lastsnaptime = 0;
		Mutex = NULL; ActiveEvent = NULL; SnapshotThread = NULL; StopThreadEvent = NULL;
		isStopped = false;
		memset(FileName, 0, sizeof(FileName));
		memset(LastErrorMessage, 0, sizeof(LastErrorMessage));
	}

	HTHANDLE::HTHANDLE(int c, int s, int mk, int mp, const char fn[512])
	{
		Capacity = c; SecSnapshotInterval = s; MaxKeyLength = mk; MaxPayloadLength = mp;
		File = NULL; FileMapping = NULL; Addr = NULL; lastsnaptime = time(NULL);
		Mutex = NULL; ActiveEvent = NULL; SnapshotThread = NULL; StopThreadEvent = NULL;
		isStopped = false;
		strcpy_s(FileName, fn);
		memset(LastErrorMessage, 0, sizeof(LastErrorMessage));
	}

	Element::Element() { key = nullptr; keylength = 0; payload = nullptr; payloadlength = 0; }
	Element::Element(const void* k, int kl) { key = k; keylength = kl; payload = nullptr; payloadlength = 0; }
	Element::Element(const void* k, int kl, const void* p, int pl) { key = k; keylength = kl; payload = p; payloadlength = pl; }
	Element::Element(Element* oldelement, const void* newpayload, int newpayloadlength)
	{
		key = oldelement->key; keylength = oldelement->keylength;
		payload = newpayload; payloadlength = newpayloadlength;
	}
}

namespace
{
	struct StoredItem
	{
		bool isOccupied;
		bool isDeleted;
		int keyLength;
		int payloadLength;
	};

	int GetItemSize(const HT::HTHANDLE* ht)
	{
		return sizeof(StoredItem) + ht->MaxKeyLength + ht->MaxPayloadLength;
	}

	StoredItem* GetItem(const HT::HTHANDLE* ht, int index)
	{
		char* baseAddr = (char*)ht->Addr + sizeof(HT::HTHANDLE);
		return (StoredItem*)(baseAddr + index * GetItemSize(ht));
	}

	int Hash(const void* key, int keylength, int capacity)
	{
		const char* p = (const char*)key;
		unsigned int hash = 0;
		for (int i = 0; i < keylength; i++) hash += (unsigned char)p[i];
		return hash % capacity;
	}

	void MakeObjectName(const char* prefix, const char* filename, char* outBuf, size_t bufSize)
	{
		char fullPath[MAX_PATH] = { 0 };
		if (GetFullPathNameA(filename, MAX_PATH, fullPath, NULL) == 0)
		{
			strcpy_s(fullPath, filename);
		}
		std::string clean(fullPath);
		for (size_t i = 0; i < clean.length(); i++)
		{
			unsigned char ch = (unsigned char)clean[i];
			if (ch == '\\' || ch == '/' || ch == ':' || ch == '.' || ch == ' ')
				clean[i] = '_';
			else
				clean[i] = (char)std::tolower(ch);
		}
		sprintf_s(outBuf, bufSize, "%s%s", prefix, clean.c_str());
	}

	HANDLE OpenOrCreateMutexForFile(const char* filename)
	{
		char mutexName[512];
		MakeObjectName("HT_MUTEX_", filename, mutexName, sizeof(mutexName));
		return CreateMutexA(NULL, FALSE, mutexName);
	}

	DWORD WINAPI SnapshotThreadProc(LPVOID lpParam)
	{
		HT::HTHANDLE* ht = (HT::HTHANDLE*)lpParam;
		DWORD intervalMs = (ht->SecSnapshotInterval > 0) ? (DWORD)(ht->SecSnapshotInterval * 1000) : 1000;
		while (WaitForSingleObject(ht->StopThreadEvent, intervalMs) == WAIT_TIMEOUT)
		{
			if (ht->Addr != NULL && ht->Mutex != NULL)
			{
				WaitForSingleObject(ht->Mutex, INFINITE);
				HT::HTHANDLE* memHt = (HT::HTHANDLE*)ht->Addr;
				if (!memHt->isStopped)
				{
					memHt->lastsnaptime = time(NULL);
					FlushViewOfFile(ht->Addr, 0);
				}
				ReleaseMutex(ht->Mutex);
			}
		}
		return 0;
	}
}

class OS13 : public IHTManager, public IHTData
{
public:
	OS13() : m_ref(1) { InterlockedIncrement(&g_Components); }
	~OS13() { InterlockedDecrement(&g_Components); }

	HRESULT __stdcall QueryInterface(REFIID riid, void** ppv) override
	{
		if (ppv == nullptr) return E_POINTER;
		if (riid == IID_IUnknown) *ppv = static_cast<IHTManager*>(this);
		else if (riid == IID_IHTManager) *ppv = static_cast<IHTManager*>(this);
		else if (riid == IID_IHTData) *ppv = static_cast<IHTData*>(this);
		else { *ppv = nullptr; return E_NOINTERFACE; }
		static_cast<IUnknown*>(*ppv)->AddRef();
		return S_OK;
	}

	ULONG __stdcall AddRef() override { return InterlockedIncrement(&m_ref); }

	ULONG __stdcall Release() override
	{
		LONG n = InterlockedDecrement(&m_ref);
		if (n == 0) delete this;
		return n;
	}

	HRESULT __stdcall Create(int Capacity, int SecSnapshotInterval, int MaxKeyLength, int MaxPayloadLength, const char* FileName, HT::HTHANDLE** result) override
	{
		if (result == nullptr || FileName == nullptr) return E_POINTER;
		*result = nullptr;
		if (Capacity <= 0 || MaxKeyLength <= 0 || MaxPayloadLength <= 0) return E_INVALIDARG;

		HT::HTHANDLE* ht = new (std::nothrow) HT::HTHANDLE(Capacity, SecSnapshotInterval, MaxKeyLength, MaxPayloadLength, FileName);
		if (!ht) return E_OUTOFMEMORY;

		ht->File = CreateFileA(FileName, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
			NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		if (ht->File == INVALID_HANDLE_VALUE)
		{
			delete ht;
			return E_FAIL;
		}

		int fileSize = sizeof(HT::HTHANDLE) + (Capacity * GetItemSize(ht));
		ht->FileMapping = CreateFileMappingA(ht->File, NULL, PAGE_READWRITE, 0, fileSize, NULL);
		if (!ht->FileMapping)
		{
			CloseHandle(ht->File);
			delete ht;
			return E_FAIL;
		}

		ht->Addr = MapViewOfFile(ht->FileMapping, FILE_MAP_ALL_ACCESS, 0, 0, fileSize);
		if (!ht->Addr)
		{
			CloseHandle(ht->FileMapping);
			CloseHandle(ht->File);
			delete ht;
			return E_FAIL;
		}

		ht->isStopped = false;
		memcpy(ht->Addr, ht, sizeof(HT::HTHANDLE));

		for (int i = 0; i < Capacity; i++)
		{
			StoredItem* item = GetItem(ht, i);
			item->isOccupied = false;
			item->isDeleted = false;
			item->keyLength = 0;
			item->payloadLength = 0;
		}

		ht->Mutex = OpenOrCreateMutexForFile(FileName);
		FlushViewOfFile(ht->Addr, 0);

		*result = ht;
		return S_OK;
	}

	HRESULT __stdcall Open(const char* FileName, bool isStart, HT::HTHANDLE** result) override
	{
		if (result == nullptr || FileName == nullptr) return E_POINTER;
		*result = nullptr;

		char activeName[512];
		MakeObjectName("HT_ACTIVE_", FileName, activeName, sizeof(activeName));

		HANDLE hActive = NULL;
		if (!isStart)
		{
			hActive = OpenEventA(SYNCHRONIZE, FALSE, activeName);
			if (hActive == NULL) return E_FAIL;
			if (WaitForSingleObject(hActive, 0) != WAIT_OBJECT_0)
			{
				CloseHandle(hActive);
				return E_FAIL;
			}
		}

		HANDLE hFile = CreateFileA(FileName, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
			NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		if (hFile == INVALID_HANDLE_VALUE)
		{
			if (hActive) CloseHandle(hActive);
			return E_FAIL;
		}

		HT::HTHANDLE tempHt;
		DWORD bytesRead = 0;
		if (!ReadFile(hFile, &tempHt, sizeof(HT::HTHANDLE), &bytesRead, NULL) || bytesRead != sizeof(HT::HTHANDLE))
		{
			CloseHandle(hFile);
			if (hActive) CloseHandle(hActive);
			return E_FAIL;
		}

		int fileSize = sizeof(HT::HTHANDLE) + (tempHt.Capacity * GetItemSize(&tempHt));
		HANDLE hMapping = CreateFileMappingA(hFile, NULL, PAGE_READWRITE, 0, fileSize, NULL);
		if (!hMapping)
		{
			CloseHandle(hFile);
			if (hActive) CloseHandle(hActive);
			return E_FAIL;
		}

		LPVOID addr = MapViewOfFile(hMapping, FILE_MAP_ALL_ACCESS, 0, 0, fileSize);
		if (!addr)
		{
			CloseHandle(hMapping);
			CloseHandle(hFile);
			if (hActive) CloseHandle(hActive);
			return E_FAIL;
		}

		HT::HTHANDLE* ht = new (std::nothrow) HT::HTHANDLE();
		if (!ht)
		{
			UnmapViewOfFile(addr);
			CloseHandle(hMapping);
			CloseHandle(hFile);
			if (hActive) CloseHandle(hActive);
			return E_OUTOFMEMORY;
		}

		memcpy(ht, addr, sizeof(HT::HTHANDLE));
		strcpy_s(ht->FileName, FileName);
		ht->File = hFile;
		ht->FileMapping = hMapping;
		ht->Addr = addr;
		ht->Mutex = OpenOrCreateMutexForFile(FileName);
		ht->SnapshotThread = NULL;
		ht->StopThreadEvent = NULL;
		ht->ActiveEvent = NULL;
		memset(ht->LastErrorMessage, 0, sizeof(ht->LastErrorMessage));

		if (isStart)
		{
			ht->ActiveEvent = CreateEventA(NULL, TRUE, TRUE, activeName);
			if (ht->ActiveEvent) SetEvent(ht->ActiveEvent);

			WaitForSingleObject(ht->Mutex, INFINITE);
			HT::HTHANDLE* memHt = (HT::HTHANDLE*)ht->Addr;
			memHt->isStopped = false;
			ht->isStopped = false;
			ReleaseMutex(ht->Mutex);

			ht->StopThreadEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
			ht->SnapshotThread = CreateThread(NULL, 0, SnapshotThreadProc, ht, 0, NULL);
		}
		else
		{
			ht->ActiveEvent = hActive;
			WaitForSingleObject(ht->Mutex, INFINITE);
			bool stopped = ((HT::HTHANDLE*)ht->Addr)->isStopped;
			ReleaseMutex(ht->Mutex);

			if (stopped)
			{
				CloseHandle(ht->ActiveEvent);
				CloseHandle(ht->Mutex);
				UnmapViewOfFile(ht->Addr);
				CloseHandle(ht->FileMapping);
				CloseHandle(ht->File);
				delete ht;
				return E_FAIL;
			}
		}

		*result = ht;
		return S_OK;
	}

	HRESULT __stdcall Snap(const HT::HTHANDLE* hthandle, BOOL* result) override
	{
		if (result == nullptr) return E_POINTER;
		*result = FALSE;
		if (!hthandle || !hthandle->Addr) return E_INVALIDARG;

		WaitForSingleObject(hthandle->Mutex, INFINITE);
		HT::HTHANDLE* memHt = (HT::HTHANDLE*)hthandle->Addr;
		memHt->lastsnaptime = time(NULL);
		BOOL ok = FlushViewOfFile(hthandle->Addr, 0);
		ReleaseMutex(hthandle->Mutex);

		*result = ok;
		return S_OK;
	}

	HRESULT __stdcall Stop(const HT::HTHANDLE* hthandle, BOOL* result) override
	{
		if (result == nullptr) return E_POINTER;
		*result = FALSE;
		if (!hthandle || !hthandle->Addr) return E_INVALIDARG;

		WaitForSingleObject(hthandle->Mutex, INFINITE);
		HT::HTHANDLE* memHt = (HT::HTHANDLE*)hthandle->Addr;
		memHt->isStopped = true;
		memHt->lastsnaptime = time(NULL);
		FlushViewOfFile(hthandle->Addr, 0);

		char activeName[512];
		MakeObjectName("HT_ACTIVE_", hthandle->FileName, activeName, sizeof(activeName));
		HANDLE hActive = OpenEventA(EVENT_MODIFY_STATE, FALSE, activeName);
		if (hActive)
		{
			ResetEvent(hActive);
			CloseHandle(hActive);
		}
		ReleaseMutex(hthandle->Mutex);

		*result = TRUE;
		return S_OK;
	}

	HRESULT __stdcall IsStopped(const HT::HTHANDLE* hthandle, BOOL* result) override
	{
		if (result == nullptr) return E_POINTER;
		if (!hthandle || !hthandle->Addr)
		{
			*result = TRUE;
			return S_OK;
		}
		WaitForSingleObject(hthandle->Mutex, INFINITE);
		HT::HTHANDLE* memHt = (HT::HTHANDLE*)hthandle->Addr;
		*result = memHt->isStopped ? TRUE : FALSE;
		ReleaseMutex(hthandle->Mutex);
		return S_OK;
	}

	HRESULT __stdcall Close(const HT::HTHANDLE* hthandle, BOOL* result) override
	{
		if (result == nullptr) return E_POINTER;
		*result = FALSE;
		if (!hthandle) return E_INVALIDARG;

		HT::HTHANDLE* mutableHt = const_cast<HT::HTHANDLE*>(hthandle);

		if (mutableHt->SnapshotThread != NULL)
		{
			if (mutableHt->StopThreadEvent != NULL)
			{
				SetEvent(mutableHt->StopThreadEvent);
				WaitForSingleObject(mutableHt->SnapshotThread, INFINITE);
				CloseHandle(mutableHt->StopThreadEvent);
			}
			CloseHandle(mutableHt->SnapshotThread);

			if (mutableHt->Addr && mutableHt->Mutex)
			{
				WaitForSingleObject(mutableHt->Mutex, INFINITE);
				HT::HTHANDLE* memHt = (HT::HTHANDLE*)mutableHt->Addr;
				memHt->lastsnaptime = time(NULL);
				FlushViewOfFile(mutableHt->Addr, 0);
				ReleaseMutex(mutableHt->Mutex);
			}

			if (mutableHt->ActiveEvent != NULL)
			{
				ResetEvent(mutableHt->ActiveEvent);
			}
		}

		if (mutableHt->ActiveEvent != NULL) CloseHandle(mutableHt->ActiveEvent);
		if (mutableHt->Mutex != NULL) CloseHandle(mutableHt->Mutex);
		if (mutableHt->Addr != NULL) UnmapViewOfFile(mutableHt->Addr);
		if (mutableHt->FileMapping != NULL) CloseHandle(mutableHt->FileMapping);
		if (mutableHt->File != NULL && mutableHt->File != INVALID_HANDLE_VALUE) CloseHandle(mutableHt->File);

		delete mutableHt;
		*result = TRUE;
		return S_OK;
	}

	HRESULT __stdcall GetLastError(HT::HTHANDLE* ht, char** result) override
	{
		if (result == nullptr) return E_POINTER;
		if (!ht)
		{
			*result = nullptr;
			return E_INVALIDARG;
		}
		*result = ht->LastErrorMessage;
		return S_OK;
	}

	HRESULT __stdcall Insert(const HT::HTHANDLE* hthandle, const HT::Element* element, BOOL* result) override
	{
		if (result == nullptr) return E_POINTER;
		*result = FALSE;
		if (!hthandle || !hthandle->Addr || !element) return E_INVALIDARG;

		HT::HTHANDLE* mutableHt = const_cast<HT::HTHANDLE*>(hthandle);

		if (element->keylength > hthandle->MaxKeyLength || element->payloadlength > hthandle->MaxPayloadLength)
		{
			strcpy_s(mutableHt->LastErrorMessage, "Key or payload length exceeds limit");
			return S_OK;
		}

		WaitForSingleObject(hthandle->Mutex, INFINITE);

		HT::HTHANDLE* memHt = (HT::HTHANDLE*)hthandle->Addr;
		if (memHt->isStopped)
		{
			strcpy_s(mutableHt->LastErrorMessage, "HT-Storage is stopped");
			ReleaseMutex(hthandle->Mutex);
			return S_OK;
		}

		int index = Hash(element->key, element->keylength, hthandle->Capacity);
		int startIndex = index;
		int insertIndex = -1;

		while (true)
		{
			StoredItem* item = GetItem(hthandle, index);

			if (!item->isOccupied && !item->isDeleted)
			{
				if (insertIndex == -1) insertIndex = index;
				break;
			}

			if (item->isOccupied)
			{
				char* itemKey = (char*)item + sizeof(StoredItem);
				if (item->keyLength == element->keylength && memcmp(itemKey, element->key, element->keylength) == 0)
				{
					strcpy_s(mutableHt->LastErrorMessage, "Key already exists");
					ReleaseMutex(hthandle->Mutex);
					return S_OK;
				}
			}
			else if (item->isDeleted && insertIndex == -1)
			{
				insertIndex = index;
			}

			index = (index + 1) % hthandle->Capacity;
			if (index == startIndex) break;
		}

		if (insertIndex != -1)
		{
			StoredItem* item = GetItem(hthandle, insertIndex);
			item->isOccupied = true;
			item->isDeleted = false;
			item->keyLength = element->keylength;
			item->payloadLength = element->payloadlength;
			memcpy((char*)item + sizeof(StoredItem), element->key, element->keylength);
			memcpy((char*)item + sizeof(StoredItem) + hthandle->MaxKeyLength, element->payload, element->payloadlength);
			*result = TRUE;
		}
		else
		{
			strcpy_s(mutableHt->LastErrorMessage, "HT-Storage is full");
		}

		ReleaseMutex(hthandle->Mutex);
		return S_OK;
	}

	HRESULT __stdcall Get(const HT::HTHANDLE* hthandle, const HT::Element* element, HT::Element** result) override
	{
		if (result == nullptr) return E_POINTER;
		*result = nullptr;
		if (!hthandle || !hthandle->Addr || !element) return E_INVALIDARG;

		HT::HTHANDLE* mutableHt = const_cast<HT::HTHANDLE*>(hthandle);
		WaitForSingleObject(hthandle->Mutex, INFINITE);

		HT::HTHANDLE* memHt = (HT::HTHANDLE*)hthandle->Addr;
		if (memHt->isStopped)
		{
			strcpy_s(mutableHt->LastErrorMessage, "HT-Storage is stopped");
			ReleaseMutex(hthandle->Mutex);
			return S_OK;
		}

		int index = Hash(element->key, element->keylength, hthandle->Capacity);
		int startIndex = index;

		while (true)
		{
			StoredItem* item = GetItem(hthandle, index);
			if (!item->isOccupied && !item->isDeleted) break;

			if (item->isOccupied)
			{
				char* itemKey = (char*)item + sizeof(StoredItem);
				if (item->keyLength == element->keylength && memcmp(itemKey, element->key, element->keylength) == 0)
				{
					HT::Element* res = new (std::nothrow) HT::Element();
					if (res)
					{
						res->keylength = item->keyLength;
						res->payloadlength = item->payloadLength;
						char* retKey = new (std::nothrow) char[item->keyLength];
						char* retPayload = new (std::nothrow) char[item->payloadLength];
						if (retKey && retPayload)
						{
							memcpy(retKey, itemKey, item->keyLength);
							memcpy(retPayload, itemKey + hthandle->MaxKeyLength, item->payloadLength);
							res->key = retKey;
							res->payload = retPayload;
							*result = res;
						}
						else
						{
							delete[] retKey;
							delete[] retPayload;
							delete res;
						}
					}
					break;
				}
			}

			index = (index + 1) % hthandle->Capacity;
			if (index == startIndex) break;
		}

		if (*result == nullptr) strcpy_s(mutableHt->LastErrorMessage, "Key not found");
		ReleaseMutex(hthandle->Mutex);
		return S_OK;
	}

	HRESULT __stdcall Delete(const HT::HTHANDLE* hthandle, const HT::Element* element, BOOL* result) override
	{
		if (result == nullptr) return E_POINTER;
		*result = FALSE;
		if (!hthandle || !hthandle->Addr || !element) return E_INVALIDARG;

		HT::HTHANDLE* mutableHt = const_cast<HT::HTHANDLE*>(hthandle);
		WaitForSingleObject(hthandle->Mutex, INFINITE);

		HT::HTHANDLE* memHt = (HT::HTHANDLE*)hthandle->Addr;
		if (memHt->isStopped)
		{
			strcpy_s(mutableHt->LastErrorMessage, "HT-Storage is stopped");
			ReleaseMutex(hthandle->Mutex);
			return S_OK;
		}

		int index = Hash(element->key, element->keylength, hthandle->Capacity);
		int startIndex = index;

		while (true)
		{
			StoredItem* item = GetItem(hthandle, index);
			if (!item->isOccupied && !item->isDeleted) break;

			if (item->isOccupied)
			{
				char* itemKey = (char*)item + sizeof(StoredItem);
				if (item->keyLength == element->keylength && memcmp(itemKey, element->key, element->keylength) == 0)
				{
					item->isOccupied = false;
					item->isDeleted = true;
					*result = TRUE;
					break;
				}
			}

			index = (index + 1) % hthandle->Capacity;
			if (index == startIndex) break;
		}

		if (!(*result)) strcpy_s(mutableHt->LastErrorMessage, "Key not found");
		ReleaseMutex(hthandle->Mutex);
		return S_OK;
	}

	HRESULT __stdcall Update(const HT::HTHANDLE* hthandle, const HT::Element* oldelement, const void* newpayload, int newpayloadlength, BOOL* result) override
	{
		if (result == nullptr) return E_POINTER;
		*result = FALSE;
		if (!hthandle || !hthandle->Addr || !oldelement || !newpayload) return E_INVALIDARG;

		HT::HTHANDLE* mutableHt = const_cast<HT::HTHANDLE*>(hthandle);
		if (newpayloadlength > hthandle->MaxPayloadLength)
		{
			strcpy_s(mutableHt->LastErrorMessage, "New payload exceeds limit");
			return S_OK;
		}

		WaitForSingleObject(hthandle->Mutex, INFINITE);

		HT::HTHANDLE* memHt = (HT::HTHANDLE*)hthandle->Addr;
		if (memHt->isStopped)
		{
			strcpy_s(mutableHt->LastErrorMessage, "HT-Storage is stopped");
			ReleaseMutex(hthandle->Mutex);
			return S_OK;
		}

		int index = Hash(oldelement->key, oldelement->keylength, hthandle->Capacity);
		int startIndex = index;

		while (true)
		{
			StoredItem* item = GetItem(hthandle, index);
			if (!item->isOccupied && !item->isDeleted) break;

			if (item->isOccupied)
			{
				char* itemKey = (char*)item + sizeof(StoredItem);
				if (item->keyLength == oldelement->keylength && memcmp(itemKey, oldelement->key, oldelement->keylength) == 0)
				{
					item->payloadLength = newpayloadlength;
					memcpy(itemKey + hthandle->MaxKeyLength, newpayload, newpayloadlength);
					*result = TRUE;
					break;
				}
			}

			index = (index + 1) % hthandle->Capacity;
			if (index == startIndex) break;
		}

		if (!(*result)) strcpy_s(mutableHt->LastErrorMessage, "Key not found");
		ReleaseMutex(hthandle->Mutex);
		return S_OK;
	}

	HRESULT __stdcall Print(const HT::Element* element) override
	{
		if (!element) return E_INVALIDARG;
		std::string keyStr((const char*)element->key, element->keylength);
		std::string payloadStr((const char*)element->payload, element->payloadlength);
		std::cout << "Key: " << keyStr << " | Payload: " << payloadStr << std::endl;
		return S_OK;
	}

	HRESULT __stdcall FreeElement(HT::Element* element) override
	{
		if (!element) return S_OK;
		delete[](char*)element->key;
		delete[](char*)element->payload;
		delete element;
		return S_OK;
	}

private:
	volatile LONG m_ref;
};

class OS13Factory : public IClassFactory
{
public:
	OS13Factory() : m_ref(1) {}
	
	HRESULT __stdcall QueryInterface(REFIID riid, void** ppv) override
	{
		if (ppv == nullptr) return E_POINTER;
		if (riid == IID_IUnknown || riid == IID_IClassFactory) *ppv = static_cast<IClassFactory*>(this);
		else { *ppv = nullptr; return E_NOINTERFACE; }
		static_cast<IUnknown*>(*ppv)->AddRef();
		return S_OK;
	}

	ULONG __stdcall AddRef() override { return InterlockedIncrement(&m_ref); }

	ULONG __stdcall Release() override
	{
		LONG n = InterlockedDecrement(&m_ref);
		if (n == 0) delete this;
		return n;
	}

	HRESULT __stdcall CreateInstance(IUnknown* pOuter, REFIID riid, void** ppv) override
	{
		if (ppv == nullptr) return E_POINTER;
		*ppv = nullptr;
		if (pOuter != nullptr) return CLASS_E_NOAGGREGATION;
		OS13* p = new (std::nothrow) OS13();
		if (p == nullptr) return E_OUTOFMEMORY;
		HRESULT hr = p->QueryInterface(riid, ppv);
		p->Release();
		return hr;
	}

	HRESULT __stdcall LockServer(BOOL bLock) override
	{
		if (bLock) InterlockedIncrement(&g_ServerLocks);
		else InterlockedDecrement(&g_ServerLocks);
		return S_OK;
	}

private:
	volatile LONG m_ref;
};

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv)
{
	if (ppv == nullptr) return E_POINTER;
	*ppv = nullptr;
	if (rclsid != CLSID_OS13) return CLASS_E_CLASSNOTAVAILABLE;
	OS13Factory* f = new (std::nothrow) OS13Factory();
	if (f == nullptr) return E_OUTOFMEMORY;
	HRESULT hr = f->QueryInterface(riid, ppv);
	f->Release();
	return hr;
}
	
STDAPI DllCanUnloadNow()
{
	return (g_Components == 0 && g_ServerLocks == 0) ? S_OK : S_FALSE;
}

STDAPI DllRegisterServer()
{
	return RegisterServer(g_hModule, CLSID_OS13, L"OS13 HT COM Component", L"OS13.HTComponent", L"OS13.HTComponent.1");
}

STDAPI DllUnregisterServer()
{
	return UnregisterServer(CLSID_OS13, L"OS13.HTComponent", L"OS13.HTComponent.1");
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		g_hModule = hModule;
		DisableThreadLibraryCalls(hModule);
	}
	return TRUE;
}