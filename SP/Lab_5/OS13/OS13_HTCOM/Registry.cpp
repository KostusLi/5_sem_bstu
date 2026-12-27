#define _CRT_SECURE_NO_WARNINGS
#include <Windows.h>
#include <objbase.h>
#include <assert.h>

BOOL setKeyAndValue(const WCHAR* szKey, const WCHAR* szSubkey, const WCHAR* szValue);
void CLSIDtochar(const CLSID& clsid, WCHAR* szCLSID, int length);
LONG recursiveDeleteKey(HKEY hKeyParent, const WCHAR* szKeyChild);

const int CLSID_STRING_SIZE = 39;

HRESULT RegisterServer(HMODULE hModule,
	const CLSID& clsid,
	const WCHAR* szFriendlyName,
	const WCHAR* szVerIndProgID,
	const WCHAR* szProgID)
{
	WCHAR szModule[512];
	DWORD dwResult = GetModuleFileNameW(hModule, szModule, sizeof(szModule) / sizeof(WCHAR));
	assert(dwResult != 0);

	WCHAR szCLSID[CLSID_STRING_SIZE];
	CLSIDtochar(clsid, szCLSID, CLSID_STRING_SIZE);

	WCHAR szKey[264];
	wcscpy_s(szKey, L"CLSID\\");
	wcscat_s(szKey, szCLSID);

	setKeyAndValue(szKey, NULL, szFriendlyName);
	setKeyAndValue(szKey, L"InprocServer32", szModule);
	setKeyAndValue(szKey, L"ProgID", szProgID);
	setKeyAndValue(szKey, L"VersionIndependentProgID", szVerIndProgID);
	setKeyAndValue(szVerIndProgID, NULL, szFriendlyName);
	setKeyAndValue(szVerIndProgID, L"CLSID", szCLSID);
	setKeyAndValue(szVerIndProgID, L"CurVer", szProgID);
	setKeyAndValue(szProgID, NULL, szFriendlyName);
	setKeyAndValue(szProgID, L"CLSID", szCLSID);

	return S_OK;
}

HRESULT UnregisterServer(const CLSID& clsid,
	const WCHAR* szVerIndProgID,
	const WCHAR* szProgID)
{
	WCHAR szCLSID[CLSID_STRING_SIZE];
	CLSIDtochar(clsid, szCLSID, CLSID_STRING_SIZE);

	WCHAR szKey[264];
	wcscpy_s(szKey, L"CLSID\\");
	wcscat_s(szKey, szCLSID);

	LONG lResult = recursiveDeleteKey(HKEY_CLASSES_ROOT, szKey);
	assert((lResult == ERROR_SUCCESS) || (lResult == ERROR_FILE_NOT_FOUND));
	lResult = recursiveDeleteKey(HKEY_CLASSES_ROOT, szVerIndProgID);
	assert((lResult == ERROR_SUCCESS) || (lResult == ERROR_FILE_NOT_FOUND));
	lResult = recursiveDeleteKey(HKEY_CLASSES_ROOT, szProgID);
	assert((lResult == ERROR_SUCCESS) || (lResult == ERROR_FILE_NOT_FOUND));

	return S_OK;
}

void CLSIDtochar(const CLSID& clsid, WCHAR* szCLSID, int length)
{
	assert(length >= CLSID_STRING_SIZE);
	LPOLESTR wszCLSID = NULL;
	HRESULT hr = StringFromCLSID(clsid, &wszCLSID);
	assert(SUCCEEDED(hr));
	wcscpy_s(szCLSID, CLSID_STRING_SIZE, wszCLSID);
	CoTaskMemFree(wszCLSID);
}

LONG recursiveDeleteKey(HKEY hKeyParent, const WCHAR* lpszKeyChild)
{
	HKEY hKeyChild;
	LONG lRes = RegOpenKeyExW(hKeyParent, lpszKeyChild, 0, KEY_ALL_ACCESS, &hKeyChild);
	if (lRes != ERROR_SUCCESS) return lRes;

	FILETIME time;
	WCHAR szBuffer[256];
	DWORD dwSize = 256;
	while (RegEnumKeyExW(hKeyChild, 0, szBuffer, &dwSize, NULL, NULL, NULL, &time) == S_OK)
	{
		lRes = recursiveDeleteKey(hKeyChild, szBuffer);
		if (lRes != ERROR_SUCCESS)
		{
			RegCloseKey(hKeyChild);
			return lRes;
		}
		dwSize = 256;
	}

	RegCloseKey(hKeyChild);
	return RegDeleteKeyW(hKeyParent, lpszKeyChild);
}

BOOL setKeyAndValue(const WCHAR* szKey, const WCHAR* szSubkey, const WCHAR* szValue)
{
	HKEY hKey;
	WCHAR szKeyBuf[1024];
	wcscpy_s(szKeyBuf, szKey);

	if (szSubkey != NULL)
	{
		wcscat_s(szKeyBuf, L"\\");
		wcscat_s(szKeyBuf, szSubkey);
	}
	long lResult = RegCreateKeyExW(HKEY_CLASSES_ROOT, szKeyBuf, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, NULL);
	if (lResult != ERROR_SUCCESS) return FALSE;

	if (szValue != NULL)
	{
		RegSetValueExW(hKey, NULL, 0, REG_SZ, (const BYTE*)szValue, (DWORD)((wcslen(szValue) + 1) * sizeof(WCHAR)));
	}

	RegCloseKey(hKey);
	return TRUE;
}