#define NOMINMAX

#include <windows.h>
#include <iostream>
#include <filesystem>
#include <vector>
#include <string>
#include <atomic>
#include <thread>
#include <iomanip>
#include <algorithm>
#include <fcntl.h>
#include <io.h>

using namespace std;
namespace fs = std::filesystem;

constexpr DWORD BLOCK_SIZE = 64 * 1024;
constexpr int MAX_FILES = 4;

atomic<bool> stopRequested(false);
atomic<bool> finished(false);
atomic<unsigned long long> copiedBytes(0);
atomic<int> activeFiles(0);
atomic<int> completedFiles(0);

unsigned long long totalBytes = 0;

struct FileInfo
{
    fs::path source;
    fs::path destination;
    unsigned long long size;
};

struct CopyTask
{
    HANDLE source = INVALID_HANDLE_VALUE;
    HANDLE destination = INVALID_HANDLE_VALUE;
    HANDLE event = NULL;

    OVERLAPPED overlapped = {};

    BYTE buffer[BLOCK_SIZE];

    unsigned long long offset = 0;
    unsigned long long size = 0;

    DWORD blockLength = 0;
    DWORD blockWritten = 0;

    bool writing = false;
    bool active = false;

    wstring name;
};

struct CopyError
{
    wstring name;
    DWORD code;
};

vector<CopyError> errors;

BOOL WINAPI CtrlHandler(DWORD type)
{
    if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT)
    {
        stopRequested = true;
        return TRUE;
    }

    return FALSE;
}

void CloseTask(CopyTask& task)
{
    if (task.source != INVALID_HANDLE_VALUE)
    {
        CloseHandle(task.source);
        task.source = INVALID_HANDLE_VALUE;
    }

    if (task.destination != INVALID_HANDLE_VALUE)
    {
        CloseHandle(task.destination);
        task.destination = INVALID_HANDLE_VALUE;
    }

    if (task.event != NULL)
    {
        CloseHandle(task.event);
        task.event = NULL;
    }

    if (task.active)
    {
        task.active = false;
        activeFiles--;
    }
}

void RegisterError(CopyTask& task, DWORD code)
{
    errors.push_back({ task.name, code });
    CloseTask(task);
}

void PrepareOperation(CopyTask& task,
    unsigned long long position)
{
    task.overlapped = {};

    task.overlapped.Offset =
        static_cast<DWORD>(position);

    task.overlapped.OffsetHigh =
        static_cast<DWORD>(position >> 32);

    task.overlapped.hEvent = task.event;

    ResetEvent(task.event);
}

bool StartRead(CopyTask& task)
{
    PrepareOperation(task, task.offset);

    task.writing = false;

    DWORD size = static_cast<DWORD>(
        min<unsigned long long>(
            BLOCK_SIZE,
            task.size - task.offset
        )
        );

    BOOL result = ReadFile(
        task.source,
        task.buffer,
        size,
        NULL,
        &task.overlapped
    );

    if (!result)
    {
        DWORD error = GetLastError();

        if (error != ERROR_IO_PENDING)
        {
            RegisterError(task, error);
            return false;
        }
    }

    return true;
}

bool StartWrite(CopyTask& task)
{
    PrepareOperation(
        task,
        task.offset + task.blockWritten
    );

    task.writing = true;

    BOOL result = WriteFile(
        task.destination,
        task.buffer + task.blockWritten,
        task.blockLength - task.blockWritten,
        NULL,
        &task.overlapped
    );

    if (!result)
    {
        DWORD error = GetLastError();

        if (error != ERROR_IO_PENDING)
        {
            RegisterError(task, error);
            return false;
        }
    }

    return true;
}

void OpenTask(CopyTask& task, const FileInfo& file)
{
    task.name = file.source.filename().wstring();
    task.offset = 0;
    task.size = file.size;
    task.blockLength = 0;
    task.blockWritten = 0;
    task.writing = false;

    task.source = CreateFileW(
        file.source.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED | FILE_FLAG_SEQUENTIAL_SCAN,
        NULL
    );

    if (task.source == INVALID_HANDLE_VALUE)
    {
        RegisterError(task, GetLastError());
        return;
    }

    task.event = CreateEventW(
        NULL,
        TRUE,
        FALSE,
        NULL
    );

    if (task.event == NULL)
    {
        RegisterError(task, GetLastError());
        return;
    }

    task.destination = CreateFileW(
        file.destination.c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        CREATE_NEW,
        FILE_FLAG_OVERLAPPED,
        NULL
    );

    if (task.destination == INVALID_HANDLE_VALUE)
    {
        RegisterError(task, GetLastError());
        return;
    }

    task.active = true;
    activeFiles++;

    if (task.size == 0)
    {
        completedFiles++;
        CloseTask(task);
        return;
    }

    StartRead(task);
}

void ProcessTask(CopyTask& task)
{
    DWORD transferred = 0;

    HANDLE file = task.writing
        ? task.destination
        : task.source;

    BOOL result = GetOverlappedResult(
        file,
        &task.overlapped,
        &transferred,
        FALSE
    );

    if (!result)
    {
        DWORD error = GetLastError();

        if (error != ERROR_IO_INCOMPLETE)
            RegisterError(task, error);

        return;
    }

    if (transferred == 0)
    {
        RegisterError(
            task,
            task.writing ? ERROR_WRITE_FAULT : ERROR_HANDLE_EOF
        );

        return;
    }

    if (!task.writing)
    {
        if (stopRequested)
        {
            CloseTask(task);
            return;
        }

        task.blockLength = transferred;
        task.blockWritten = 0;

        StartWrite(task);
    }
    else
    {
        task.blockWritten += transferred;
        copiedBytes += transferred;

        if (task.blockWritten < task.blockLength)
        {
            StartWrite(task);
            return;
        }

        task.offset += task.blockLength;

        if (task.offset >= task.size)
        {
            completedFiles++;
            CloseTask(task);
            return;
        }

        if (stopRequested)
        {
            CloseTask(task);
            return;
        }

        StartRead(task);
    }
}

void CopyFiles(const vector<FileInfo>& files)
{
    vector<CopyTask> tasks(MAX_FILES);

    size_t nextFile = 0;

    while (true)
    {
        for (auto& task : tasks)
        {
            while (!task.active &&
                nextFile < files.size() &&
                !stopRequested)
            {
                OpenTask(task, files[nextFile]);
                nextFile++;
            }
        }

        HANDLE events[MAX_FILES];

        DWORD count = 0;

        for (auto& task : tasks)
        {
            if (task.active)
                events[count++] = task.event;
        }

        if (count == 0)
            break;

        DWORD result = WaitForMultipleObjects(
            count,
            events,
            FALSE,
            INFINITE
        );

        if (result == WAIT_FAILED)
        {
            DWORD error = GetLastError();

            for (auto& task : tasks)
            {
                if (!task.active)
                    continue;

                HANDLE file = task.writing
                    ? task.destination
                    : task.source;

                CancelIoEx(file, &task.overlapped);

                DWORD transferred;

                GetOverlappedResult(
                    file,
                    &task.overlapped,
                    &transferred,
                    TRUE
                );

                RegisterError(task, error);
            }

            break;
        }

        for (auto& task : tasks)
        {
            if (task.active &&
                WaitForSingleObject(task.event, 0) == WAIT_OBJECT_0)
            {
                ProcessTask(task);
            }
        }
    }

    finished = true;
}

void PrintProgress(size_t fileCount)
{
    const int width = 30;

    unsigned long long copied = copiedBytes.load();

    double progress;

    if (totalBytes == 0)
        progress = finished && completedFiles == fileCount
        ? 1.0 : 0.0;
    else
        progress = static_cast<double>(copied) / totalBytes;

    int filled = static_cast<int>(progress * width);

    wcout << L"\r[";

    for (int i = 0; i < width; i++)
        wcout << (i < filled ? L'#' : L'-');

    wcout << L"] "
        << fixed << setprecision(1)
        << progress * 100.0 << L"%  "
        << copied / (1024.0 * 1024.0) << L"/"
        << totalBytes / (1024.0 * 1024.0) << L" МиБ  "
        << L"Файлов: " << completedFiles.load()
        << L"/" << fileCount
        << L"  Активно: " << activeFiles.load()
        << L"   " << flush;
}

int wmain(int argc, wchar_t* argv[])
{
    _setmode(_fileno(stdout), _O_U16TEXT);

    if (argc != 3)
    {
        wcout << L"Использование: Lab-09-async.exe "
            << L"<источник> <назначение>" << endl;

        return 1;
    }

    fs::path source = argv[1];
    fs::path destination = argv[2];

    vector<FileInfo> files;

    try
    {
        if (!fs::is_directory(source))
        {
            wcout << L"Каталог источника не существует."
                << endl;

            return 1;
        }

        if (!fs::exists(destination))
            fs::create_directories(destination);

        if (!fs::is_directory(destination))
        {
            wcout << L"Неверный каталог назначения."
                << endl;

            return 1;
        }

        if (fs::equivalent(source, destination))
        {
            wcout << L"Каталоги совпадают." << endl;
            return 1;
        }

        for (const auto& entry :
            fs::directory_iterator(source))
        {
            if (!entry.is_regular_file())
                continue;

            FileInfo file;

            file.source = entry.path();
            file.destination =
                destination / entry.path().filename();

            file.size = entry.file_size();

            totalBytes += file.size;

            files.push_back(file);
        }
    }
    catch (const fs::filesystem_error& error)
    {
        wcout << L"Ошибка файловой системы: "
            << error.code().value() << endl;

        return 1;
    }

    if (files.empty())
    {
        wcout << L"Каталог пуст." << endl;
        return 0;
    }

    if (!SetConsoleCtrlHandler(CtrlHandler, TRUE))
    {
        DWORD error = GetLastError();

        wcout << L"Ошибка установки обработчика: "
            << error << endl;

        return 1;
    }

    thread worker(CopyFiles, cref(files));

    while (!finished)
    {
        PrintProgress(files.size());
        Sleep(100);
    }

    worker.join();

    PrintProgress(files.size());
    wcout << endl;

    SetConsoleCtrlHandler(CtrlHandler, FALSE);

    for (const auto& error : errors)
    {
        wcout << error.name
            << L": ошибка " << error.code << endl;
    }

    if (stopRequested)
    {
        wcout << L"Копирование прервано." << endl;
        return 2;
    }

    if (!errors.empty())
        return 1;

    wcout << L"Копирование завершено." << endl;

    return 0;
}