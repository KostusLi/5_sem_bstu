#pragma once
#include <Windows.h>
#include <Unknwn.h>
#include "HT.h"

static const GUID CLSID_OS13 =
{ 0x4b91e210, 0x7a34, 0x4c89,{ 0x91, 0x22, 0xab, 0xcd, 0x10, 0x20, 0x30, 0x41 } };

static const GUID IID_IHTManager =
{ 0x5c82f321, 0x8b45, 0x4d9a,{ 0x92, 0x33, 0xbc, 0xde, 0x11, 0x21, 0x31, 0x42 } };

static const GUID IID_IHTData =
{ 0x6d73a432, 0x9c56, 0x4eab,{ 0x93, 0x44, 0xcd, 0xef, 0x12, 0x22, 0x32, 0x43 } };

struct IHTManager : public IUnknown
{
	virtual HRESULT __stdcall Create(int Capacity, int SecSnapshotInterval, int MaxKeyLength, int MaxPayloadLength, const char* FileName, HT::HTHANDLE** result) = 0;
	virtual HRESULT __stdcall Open(const char* FileName, bool isStart, HT::HTHANDLE** result) = 0;
	virtual HRESULT __stdcall Snap(const HT::HTHANDLE* hthandle, BOOL* result) = 0;
	virtual HRESULT __stdcall Close(const HT::HTHANDLE* hthandle, BOOL* result) = 0;
	virtual HRESULT __stdcall Stop(const HT::HTHANDLE* hthandle, BOOL* result) = 0;
	virtual HRESULT __stdcall IsStopped(const HT::HTHANDLE* hthandle, BOOL* result) = 0;
	virtual HRESULT __stdcall GetLastError(HT::HTHANDLE* ht, char** result) = 0;
};

struct IHTData : public IUnknown
{
	virtual HRESULT __stdcall Insert(const HT::HTHANDLE* hthandle, const HT::Element* element, BOOL* result) = 0;
	virtual HRESULT __stdcall Delete(const HT::HTHANDLE* hthandle, const HT::Element* element, BOOL* result) = 0;
	virtual HRESULT __stdcall Get(const HT::HTHANDLE* hthandle, const HT::Element* element, HT::Element** result) = 0;
	virtual HRESULT __stdcall Update(const HT::HTHANDLE* hthandle, const HT::Element* oldelement, const void* newpayload, int newpayloadlength, BOOL* result) = 0;
	virtual HRESULT __stdcall Print(const HT::Element* element) = 0;
	virtual HRESULT __stdcall FreeElement(HT::Element* element) = 0;
};