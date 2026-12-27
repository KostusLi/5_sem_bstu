#define NOMINMAX
#include <windows.h>
#include <iostream>
#include <iomanip>
#include <cstring>

using namespace std;

void PrintError(const char* message)
{
    DWORD error = GetLastError();

    cout << "Ошибка: " << message << endl;
    cout << "Код ошибки: " << error << endl;
}

void PrintTime(const char* title, FILETIME fileTime)
{
    SYSTEMTIME utcTime;
    SYSTEMTIME localTime;

    if (!FileTimeToSystemTime(&fileTime, &utcTime) ||
        !SystemTimeToTzSpecificLocalTime(NULL, &utcTime, &localTime))
    {
        PrintError("Не удалось преобразовать время");
        return;
    }

    cout << title
        << setfill('0')
        << setw(2) << localTime.wDay << "."
        << setw(2) << localTime.wMonth << "."
        << setw(4) << localTime.wYear << " "
        << setw(2) << localTime.wHour << ":"
        << setw(2) << localTime.wMinute << ":"
        << setw(2) << localTime.wSecond
        << setfill(' ') << endl;
}

const char* GetFileTypeName(DWORD type)
{
    switch (type)
    {
    case FILE_TYPE_DISK:
        return "Дисковый файл";

    case FILE_TYPE_CHAR:
        return "Символьное устройство";

    case FILE_TYPE_PIPE:
        return "Канал";

    default:
        return "Неизвестный тип";
    }
}

const char* GetBinaryTypeName(DWORD type)
{
    switch (type)
    {
    case SCS_32BIT_BINARY:
        return "32-разрядное приложение Windows";

    case SCS_64BIT_BINARY:
        return "64-разрядное приложение Windows";

    case SCS_DOS_BINARY:
        return "Приложение MS-DOS";

    case SCS_WOW_BINARY:
        return "16-разрядное приложение Windows";

    case SCS_PIF_BINARY:
        return "Файл PIF";

    case SCS_POSIX_BINARY:
        return "Приложение POSIX";

    case SCS_OS216_BINARY:
        return "16-разрядное приложение OS/2";

    default:
        return "Неизвестный бинарный тип";
    }
}

int IsBinaryFile(HANDLE hFile)
{
    BYTE buffer[4096];
    DWORD bytesRead;

    LARGE_INTEGER position = {};

    if (!SetFilePointerEx(hFile, position, NULL, FILE_BEGIN))
    {
        PrintError("Ошибка установки указателя файла");
        return -1;
    }

    while (true)
    {
        if (!ReadFile(hFile, buffer, sizeof(buffer),
            &bytesRead, NULL))
        {
            PrintError("Ошибка чтения файла");
            return -1;
        }

        if (bytesRead == 0)
            break;

        for (DWORD i = 0; i < bytesRead; i++)
        {
            BYTE symbol = buffer[i];

            if (symbol < 32 &&
                symbol != '\n' &&
                symbol != '\r' &&
                symbol != '\t' &&
                symbol != '\f')
            {
                return 1;
            }
        }
    }

    return 0;
}

bool PrintInfo(LPSTR FileName)
{
    if (FileName == NULL || strlen(FileName) == 0)
    {
        cout << "Ошибка: неверное имя файла." << endl;
        return false;
    }

    HANDLE hFile = CreateFileA(
        FileName,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE)
    {
        PrintError("Не удалось открыть файл");
        return false;
    }

    LARGE_INTEGER fileSize;

    if (!GetFileSizeEx(hFile, &fileSize))
    {
        PrintError("Не удалось получить размер файла");
        CloseHandle(hFile);
        return false;
    }

    FILETIME creationTime;
    FILETIME accessTime;
    FILETIME writeTime;

    if (!GetFileTime(hFile, &creationTime,
        &accessTime, &writeTime))
    {
        PrintError("Не удалось получить время файла");
        CloseHandle(hFile);
        return false;
    }

    DWORD fileType = GetFileType(hFile);

    const char* name = strrchr(FileName, '\\');

    if (name != NULL)
        name++;
    else
        name = FileName;

    cout << "========================================" << endl;
    cout << "ИНФОРМАЦИЯ О ФАЙЛЕ" << endl;
    cout << "========================================" << endl;

    cout << "Имя файла: " << name << endl;
    cout << "Путь: " << FileName << endl;

    cout << "\nРазмер файла:" << endl;
    cout << "  " << fileSize.QuadPart << " Б" << endl;

    cout << fixed << setprecision(6);

    cout << "  " << fileSize.QuadPart / 1024.0
        << " КиБ" << endl;

    cout << "  " << fileSize.QuadPart / (1024.0 * 1024.0)
        << " МиБ" << endl;

    cout << "  " << fileSize.QuadPart / 1000.0
        << " КБ" << endl;

    cout << "  " << fileSize.QuadPart / 1000000.0
        << " МБ" << endl;

    cout << "\nТип файла: "
        << GetFileTypeName(fileType) << endl;

    cout << endl;

    PrintTime("Время создания:           ", creationTime);
    PrintTime("Время последнего доступа: ", accessTime);
    PrintTime("Время изменения:          ", writeTime);

    cout << endl;

    DWORD binaryType;

    if (GetBinaryTypeA(FileName, &binaryType))
    {
        cout << "Бинарный файл: Да" << endl;
        cout << "Тип бинарного файла: "
            << GetBinaryTypeName(binaryType) << endl;
    }
    else
    {
        int result = IsBinaryFile(hFile);

        if (result == -1)
        {
            CloseHandle(hFile);
            return false;
        }

        if (result == 1)
        {
            cout << "Бинарный файл: Да" << endl;
            cout << "Тип бинарного файла: "
                << "Неизвестный бинарный формат" << endl;
        }
        else
        {
            cout << "Бинарный файл: Нет" << endl;
            cout << "Формат: Текстовый файл" << endl;
        }
    }

    cout << "========================================" << endl;

    CloseHandle(hFile);

    return true;
}

bool PrintText(LPSTR FileName)
{
    if (FileName == NULL || strlen(FileName) == 0)
    {
        cout << "Ошибка: неверное имя файла." << endl;
        return false;
    }

    HANDLE hFile = CreateFileA(
        FileName,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE)
    {
        PrintError("Не удалось открыть файл");
        return false;
    }

    cout << "\nСодержимое файла:" << endl;
    cout << "----------------------------------------" << endl;

    DWORD binaryType;

    int result = IsBinaryFile(hFile);

    if (result == -1)
    {
        CloseHandle(hFile);
        return false;
    }

    if (GetBinaryTypeA(FileName, &binaryType) || result == 1)
    {
        cout << "Файл не является текстовым." << endl;
        cout << "Вывод содержимого невозможен." << endl;

        CloseHandle(hFile);
        return true;
    }

    LARGE_INTEGER position = {};

    if (!SetFilePointerEx(hFile, position, NULL, FILE_BEGIN))
    {
        PrintError("Ошибка установки указателя файла");
        CloseHandle(hFile);
        return false;
    }

    char buffer[4096];
    DWORD bytesRead;

    while (true)
    {
        if (!ReadFile(hFile, buffer, sizeof(buffer),
            &bytesRead, NULL))
        {
            PrintError("Ошибка чтения файла");
            CloseHandle(hFile);
            return false;
        }

        if (bytesRead == 0)
            break;

        cout.write(buffer, bytesRead);
    }

    cout << endl;
    cout << "----------------------------------------" << endl;

    CloseHandle(hFile);

    return true;
}

int main(int argc, char* argv[])
{
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    if (argc != 2)
    {
        cout << "Ошибка: неверное количество аргументов."
            << endl;

        cout << "Использование: Lab-09a.exe <путь к файлу>"
            << endl;

        return 1;
    }

    if (!PrintInfo(argv[1]))
        return 1;

    if (!PrintText(argv[1]))
        return 1;

    return 0;
}