#include <windows.h>
#include <iostream>
#include <string>
#include <fcntl.h>
#include <io.h>

using namespace std;

bool PrintDirectory(const wstring& path)
{
    WIN32_FIND_DATAW data;

    wstring searchPath = path;

    if (searchPath.back() != L'\\' && searchPath.back() != L'/')
        searchPath += L'\\';

    searchPath += L'*';

    HANDLE hFind = FindFirstFileW(searchPath.c_str(), &data);

    if (hFind == INVALID_HANDLE_VALUE)
    {
        DWORD error = GetLastError();

        if (error == ERROR_FILE_NOT_FOUND)
        {
            wcout << L"Каталог пуст." << endl;
            return true;
        }

        wcout << L"Ошибка чтения каталога: " << error << endl;
        return false;
    }

    bool empty = true;

    do
    {
        wstring name = data.cFileName;

        if (name == L"." || name == L"..")
            continue;

        empty = false;

        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            wcout << L"[Каталог] " << name << endl;
        else
            wcout << L"[Файл] " << name << endl;

    } while (FindNextFileW(hFind, &data));

    DWORD error = GetLastError();

    FindClose(hFind);

    if (error != ERROR_NO_MORE_FILES)
    {
        wcout << L"Ошибка чтения каталога: " << error << endl;
        return false;
    }

    if (empty)
        wcout << L"Каталог пуст." << endl;

    return true;
}

void PrintEvent(DWORD action, const wstring& name)
{
    switch (action)
    {
    case FILE_ACTION_ADDED:
        wcout << L"Создано: " << name << endl;
        break;

    case FILE_ACTION_REMOVED:
        wcout << L"Удалено: " << name << endl;
        break;

    case FILE_ACTION_MODIFIED:
        wcout << L"Изменено: " << name << endl;
        break;

    case FILE_ACTION_RENAMED_OLD_NAME:
        wcout << L"Старое имя: " << name << endl;
        break;

    case FILE_ACTION_RENAMED_NEW_NAME:
        wcout << L"Новое имя: " << name << endl;
        break;

    default:
        wcout << L"Неизвестное событие: " << name << endl;
        break;
    }
}

bool WatchDirectory(HANDLE hDirectory)
{
    alignas(DWORD) BYTE buffer[65536];

    DWORD bytesReturned;

    DWORD filter =
        FILE_NOTIFY_CHANGE_FILE_NAME |
        FILE_NOTIFY_CHANGE_DIR_NAME |
        FILE_NOTIFY_CHANGE_ATTRIBUTES |
        FILE_NOTIFY_CHANGE_SIZE |
        FILE_NOTIFY_CHANGE_LAST_WRITE |
        FILE_NOTIFY_CHANGE_LAST_ACCESS |
        FILE_NOTIFY_CHANGE_CREATION |
        FILE_NOTIFY_CHANGE_SECURITY;

    while (true)
    {
        BOOL result = ReadDirectoryChangesW(
            hDirectory,
            buffer,
            sizeof(buffer),
            FALSE,
            filter,
            &bytesReturned,
            NULL,
            NULL
        );

        if (!result)
        {
            wcout << L"Ошибка мониторинга: "
                << GetLastError() << endl;

            return false;
        }

        if (bytesReturned == 0)
        {
            wcout << L"Переполнение буфера событий." << endl;
            continue;
        }

        DWORD offset = 0;

        while (true)
        {
            FILE_NOTIFY_INFORMATION* info =
                reinterpret_cast<FILE_NOTIFY_INFORMATION*>(
                    buffer + offset
                    );

            wstring name(
                info->FileName,
                info->FileNameLength / sizeof(WCHAR)
            );

            PrintEvent(info->Action, name);

            if (info->NextEntryOffset == 0)
                break;

            offset += info->NextEntryOffset;
        }
    }
}

int wmain(int argc, wchar_t* argv[])
{
    _setmode(_fileno(stdout), _O_U16TEXT);

    if (argc != 2 || argv[1][0] == L'\0')
    {
        wcout << L"Использование: Lab-09c.exe <путь к каталогу>"
            << endl;

        return 1;
    }

    wstring path = argv[1];

    DWORD attributes = GetFileAttributesW(path.c_str());

    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        DWORD error = GetLastError();

        wcout << L"Ошибка доступа к каталогу: "
            << error << endl;

        return 1;
    }

    if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        wcout << L"Указанный путь не является каталогом." << endl;
        return 1;
    }

    HANDLE hDirectory = CreateFileW(
        path.c_str(),
        FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS,
        NULL
    );

    if (hDirectory == INVALID_HANDLE_VALUE)
    {
        wcout << L"Ошибка открытия каталога: "
            << GetLastError() << endl;

        return 1;
    }

    if (!PrintDirectory(path))
    {
        CloseHandle(hDirectory);
        return 1;
    }

    bool result = WatchDirectory(hDirectory);

    CloseHandle(hDirectory);

    return result ? 0 : 1;
}