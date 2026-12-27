#define _CRT_SECURE_NO_WARNINGS
#include <Windows.h>
#include <objbase.h>
#include <map>
#include <mutex>
#include <new>
#include <cstring>
#include "HT.h"
#include "OS13_IFACE.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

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

	namespace
	{
		struct ComContext
		{
			IUnknown* pUnknown;
			bool uninit;
		};

		std::mutex g_mtx;
		std::map<const HTHANDLE*, ComContext> g_contexts;

		template<class I>
		I* Query(const HTHANDLE* ht, REFIID iid)
		{
			IUnknown* pUnk = nullptr;
			{
				std::lock_guard<std::mutex> lk(g_mtx);
				auto it = g_contexts.find(ht);
				if (it == g_contexts.end()) return nullptr;
				pUnk = it->second.pUnknown;
			}
			I* p = nullptr;
			HRESULT hr = pUnk->QueryInterface(iid, reinterpret_cast<void**>(&p));
			if (FAILED(hr)) return nullptr;
			return p;
		}
	}

	HTHANDLE* Create(int Capacity, int SecSnapshotInterval, int MaxKeyLength, int MaxPayloadLength, const char FileName[512])
	{
		HRESULT hr = CoInitialize(NULL);
		bool uninit = SUCCEEDED(hr);
		if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return nullptr;

		IUnknown* pUnk = nullptr;
		hr = CoCreateInstance(CLSID_OS13, NULL, CLSCTX_INPROC_SERVER, IID_IUnknown, reinterpret_cast<void**>(&pUnk));
		if (FAILED(hr) || !pUnk)
		{
			if (uninit) CoUninitialize();
			return nullptr;
		}

		IHTManager* pMgr = nullptr;
		hr = pUnk->QueryInterface(IID_IHTManager, reinterpret_cast<void**>(&pMgr));
		if (FAILED(hr) || !pMgr)
		{
			pUnk->Release();
			if (uninit) CoUninitialize();
			return nullptr;
		}

		HTHANDLE* ht = nullptr;
		hr = pMgr->Create(Capacity, SecSnapshotInterval, MaxKeyLength, MaxPayloadLength, FileName, &ht);
		pMgr->Release();

		if (FAILED(hr) || !ht)
		{
			pUnk->Release();
			if (uninit) CoUninitialize();
			return nullptr;
		}

		std::lock_guard<std::mutex> lk(g_mtx);
		g_contexts[ht] = { pUnk, uninit };
		return ht;
	}

	HTHANDLE* Open(const char FileName[512], bool isStart)
	{
		HRESULT hr = CoInitialize(NULL);
		bool uninit = SUCCEEDED(hr);
		if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return nullptr;

		IUnknown* pUnk = nullptr;
		hr = CoCreateInstance(CLSID_OS13, NULL, CLSCTX_INPROC_SERVER, IID_IUnknown, reinterpret_cast<void**>(&pUnk));
		if (FAILED(hr) || !pUnk)
		{
			if (uninit) CoUninitialize();
			return nullptr;
		}

		IHTManager* pMgr = nullptr;
		hr = pUnk->QueryInterface(IID_IHTManager, reinterpret_cast<void**>(&pMgr));
		if (FAILED(hr) || !pMgr)
		{
			pUnk->Release();
			if (uninit) CoUninitialize();
			return nullptr;
		}

		HTHANDLE* ht = nullptr;
		hr = pMgr->Open(FileName, isStart, &ht);
		pMgr->Release();

		if (FAILED(hr) || !ht)
		{
			pUnk->Release();
			if (uninit) CoUninitialize();
			return nullptr;
		}

		std::lock_guard<std::mutex> lk(g_mtx);
		g_contexts[ht] = { pUnk, uninit };
		return ht;
	}

	BOOL Snap(const HTHANDLE* hthandle)
	{
		IHTManager* pMgr = Query<IHTManager>(hthandle, IID_IHTManager);
		if (!pMgr) return FALSE;
		BOOL res = FALSE;
		pMgr->Snap(hthandle, &res);
		pMgr->Release();
		return res;
	}

	BOOL Stop(const HTHANDLE* hthandle)
	{
		IHTManager* pMgr = Query<IHTManager>(hthandle, IID_IHTManager);
		if (!pMgr) return FALSE;
		BOOL res = FALSE;
		pMgr->Stop(hthandle, &res);
		pMgr->Release();
		return res;
	}

	BOOL IsStopped(const HTHANDLE* hthandle)
	{
		IHTManager* pMgr = Query<IHTManager>(hthandle, IID_IHTManager);
		if (!pMgr) return TRUE;
		BOOL res = TRUE;
		pMgr->IsStopped(hthandle, &res);
		pMgr->Release();
		return res;
	}

	BOOL Close(const HTHANDLE* hthandle)
	{
		ComContext ctx{ nullptr, false };
		{
			std::lock_guard<std::mutex> lk(g_mtx);
			auto it = g_contexts.find(hthandle);
			if (it == g_contexts.end()) return FALSE;
			ctx = it->second;
			g_contexts.erase(it);
		}

		IHTManager* pMgr = nullptr;
		BOOL res = FALSE;
		if (SUCCEEDED(ctx.pUnknown->QueryInterface(IID_IHTManager, reinterpret_cast<void**>(&pMgr))) && pMgr)
		{
			pMgr->Close(hthandle, &res);
			pMgr->Release();
		}

		ctx.pUnknown->Release();
		if (ctx.uninit) CoUninitialize();
		return res;
	}

	BOOL Insert(const HTHANDLE* hthandle, const Element* element)
	{
		IHTData* pData = Query<IHTData>(hthandle, IID_IHTData);
		if (!pData) return FALSE;
		BOOL res = FALSE;
		pData->Insert(hthandle, element, &res);
		pData->Release();
		return res;
	}

	BOOL Delete(const HTHANDLE* hthandle, const Element* element)
	{
		IHTData* pData = Query<IHTData>(hthandle, IID_IHTData);
		if (!pData) return FALSE;
		BOOL res = FALSE;
		pData->Delete(hthandle, element, &res);
		pData->Release();
		return res;
	}

	Element* Get(const HTHANDLE* hthandle, const Element* element)
	{
		IHTData* pData = Query<IHTData>(hthandle, IID_IHTData);
		if (!pData) return nullptr;

		Element* dllEl = nullptr;
		pData->Get(hthandle, element, &dllEl);

		Element* localEl = nullptr;
		if (dllEl != nullptr)
		{
			localEl = new (std::nothrow) Element();
			if (localEl)
			{
				char* k = new (std::nothrow) char[dllEl->keylength];
				char* p = new (std::nothrow) char[dllEl->payloadlength];
				if (k && p)
				{
					memcpy(k, dllEl->key, dllEl->keylength);
					memcpy(p, dllEl->payload, dllEl->payloadlength);
					localEl->key = k;
					localEl->keylength = dllEl->keylength;
					localEl->payload = p;
					localEl->payloadlength = dllEl->payloadlength;
				}
				else
				{
					delete[] k;
					delete[] p;
					delete localEl;
					localEl = nullptr;
				}
			}
			pData->FreeElement(dllEl);
		}

		pData->Release();
		return localEl;
	}

	BOOL Update(const HTHANDLE* hthandle, const Element* oldelement, const void* newpayload, int newpayloadlength)
	{
		IHTData* pData = Query<IHTData>(hthandle, IID_IHTData);
		if (!pData) return FALSE;
		BOOL res = FALSE;
		pData->Update(hthandle, oldelement, newpayload, newpayloadlength, &res);
		pData->Release();
		return res;
	}

	char* GetLastError(HTHANDLE* ht)
	{
		IHTManager* pMgr = Query<IHTManager>(ht, IID_IHTManager);
		if (!pMgr) return nullptr;
		char* res = nullptr;
		pMgr->GetLastError(ht, &res);
		pMgr->Release();
		return res;
	}

	void print(const Element* element)
	{
		HRESULT hr = CoInitialize(NULL);
		bool uninit = SUCCEEDED(hr);
		IHTData* pData = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_OS13, NULL, CLSCTX_INPROC_SERVER, IID_IHTData, reinterpret_cast<void**>(&pData))) && pData)
		{
			pData->Print(element);
			pData->Release();
		}
		if (uninit) CoUninitialize();
	}
}