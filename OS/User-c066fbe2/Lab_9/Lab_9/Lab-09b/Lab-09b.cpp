#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <memory>
#include <algorithm>

using namespace std;

HANDLE hFile = INVALID_HANDLE_VALUE;
unique_ptr<char[]> buffer;
vector<string> rows;

const DWORD BUFFER_SIZE = 4096;

bool CheckFile(HANDLE file)
{
    if (file == INVALID_HANDLE_VALUE || file == NULL ||
        file != hFile)
    {
        cout << "Файл не открыт." << endl;
        return false;
    }

    return true;
}

bool ReadNumber(int& value)
{
    string input;

    if (!getline(cin, input))
        return false;

    stringstream ss(input);
    char extra;

    if (!(ss >> value) || (ss >> extra))
    {
        cout << "Ошибка ввода." << endl;
        return false;
    }

    return true;
}

bool SaveFile(HANDLE file, const vector<string>& data)
{
    LARGE_INTEGER position = {};

    if (!SetFilePointerEx(file, position, NULL, FILE_BEGIN))
    {
        cout << "Ошибка позиционирования: "
            << GetLastError() << endl;
        return false;
    }

    for (const string& row : data)
    {
        string line = row + "\r\n";
        size_t offset = 0;

        while (offset < line.size())
        {
            DWORD written = 0;

            DWORD size = static_cast<DWORD>(
                (min)(line.size() - offset,
                    static_cast<size_t>(BUFFER_SIZE))
                );

            if (!WriteFile(file, line.data() + offset,
                size, &written, NULL))
            {
                cout << "Ошибка записи: "
                    << GetLastError() << endl;
                return false;
            }

            if (written == 0)
            {
                cout << "Ошибка записи." << endl;
                return false;
            }

            offset += written;
        }
    }

    if (!SetEndOfFile(file))
    {
        cout << "Ошибка изменения размера файла: "
            << GetLastError() << endl;
        return false;
    }

    return true;
}

bool OpenFile(LPSTR filePath)
{
    if (hFile != INVALID_HANDLE_VALUE)
    {
        cout << "Файл уже открыт." << endl;
        return false;
    }

    if (filePath == NULL || filePath[0] == '\0')
    {
        cout << "Неверный путь." << endl;
        return false;
    }

    hFile = CreateFileA(
        filePath,
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE)
    {
        cout << "Ошибка открытия файла: "
            << GetLastError() << endl;
        return false;
    }

    buffer.reset(new (nothrow) char[BUFFER_SIZE]);

    if (!buffer)
    {
        cout << "Ошибка выделения памяти." << endl;
        CloseHandle(hFile);
        hFile = INVALID_HANDLE_VALUE;
        return false;
    }

    rows.clear();

    string content;
    DWORD bytesRead;

    while (true)
    {
        if (!ReadFile(hFile, buffer.get(),
            BUFFER_SIZE, &bytesRead, NULL))
        {
            cout << "Ошибка чтения: "
                << GetLastError() << endl;

            CloseHandle(hFile);
            hFile = INVALID_HANDLE_VALUE;
            buffer.reset();

            return false;
        }

        if (bytesRead == 0)
            break;

        content.append(buffer.get(), bytesRead);
    }

    if (content.compare(0, 3, "\xEF\xBB\xBF") == 0)
        content.erase(0, 3);

    stringstream ss(content);
    string line;

    while (getline(ss, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        rows.push_back(line);
    }

    cout << "Файл открыт." << endl;

    return true;
}

bool AddRow(HANDLE file, LPSTR row, INT pos)
{
    if (!CheckFile(file))
        return false;

    if (row == NULL || row[0] == '\0')
    {
        cout << "Неверная строка." << endl;
        return false;
    }

    int count = static_cast<int>(rows.size());
    int index;

    if (pos == 0)
        index = 0;
    else if (pos == -1)
        index = count;
    else if (pos > 0 && pos <= count + 1)
        index = pos - 1;
    else
    {
        cout << "Неверная позиция." << endl;
        return false;
    }

    vector<string> newRows = rows;
    newRows.insert(newRows.begin() + index, row);

    if (!SaveFile(file, newRows))
    {
        SaveFile(file, rows);
        return false;
    }

    rows.swap(newRows);

    cout << "Строка добавлена." << endl;

    return true;
}

bool RemRow(HANDLE file, INT pos)
{
    if (!CheckFile(file))
        return false;

    int count = static_cast<int>(rows.size());

    if (count == 0)
    {
        cout << "Файл пуст." << endl;
        return false;
    }

    int index;

    if (pos == 0)
        index = 0;
    else if (pos == -1)
        index = count - 1;
    else if (pos > 0 && pos <= count)
        index = pos - 1;
    else
    {
        cout << "Неверная позиция." << endl;
        return false;
    }

    vector<string> newRows = rows;
    newRows.erase(newRows.begin() + index);

    if (!SaveFile(file, newRows))
    {
        SaveFile(file, rows);
        return false;
    }

    rows.swap(newRows);

    cout << "Строка удалена." << endl;

    return true;
}

bool PrintRow(HANDLE file, INT pos)
{
    if (!CheckFile(file))
        return false;

    int count = static_cast<int>(rows.size());

    if (count == 0)
    {
        cout << "Файл пуст." << endl;
        return false;
    }

    int index;

    if (pos == 0)
        index = 0;
    else if (pos == -1)
        index = count - 1;
    else if (pos > 0 && pos <= count)
        index = pos - 1;
    else
    {
        cout << "Неверная позиция." << endl;
        return false;
    }

    cout << index + 1 << ". " << rows[index] << endl;

    return true;
}

bool PrintRows(HANDLE file)
{
    if (!CheckFile(file))
        return false;

    if (rows.empty())
    {
        cout << "Файл пуст." << endl;
        return true;
    }

    for (size_t i = 0; i < rows.size(); i++)
    {
        cout << i + 1 << ". " << rows[i] << endl;
    }

    return true;
}

bool CloseFile(HANDLE file)
{
    if (!CheckFile(file))
        return false;

    if (!CloseHandle(file))
    {
        cout << "Ошибка закрытия файла: "
            << GetLastError() << endl;
        return false;
    }

    hFile = INVALID_HANDLE_VALUE;

    buffer.reset();
    vector<string>().swap(rows);

    cout << "Файл закрыт." << endl;

    return true;
}

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    int choice;
    int pos;

    string path;
    string row;

    cout << "Выберите выполняемую операцию:" << endl;
    cout << "1. Открыть файл." << endl;
    cout << "2. Вставить строку." << endl;
    cout << "3. Удалить строку." << endl;
    cout << "4. Вывести строку." << endl;
    cout << "5. Вывести файл." << endl;
    cout << "6. Закрыть файл." << endl;
    cout << "0. Выход." << endl;

    while (true)
    {
        cout << "\n> ";

        if (!ReadNumber(choice))
        {
            if (cin.eof())
                break;

            continue;
        }

        switch (choice)
        {
        case 1:
            cout << "Путь: ";
            getline(cin, path);

            if (path.size() >= 2 &&
                path.front() == '"' &&
                path.back() == '"')
            {
                path = path.substr(1, path.size() - 2);
            }

            OpenFile(path.data());
            break;

        case 2:
            if (!CheckFile(hFile))
                break;

            cout << "Строка: ";
            getline(cin, row);

            cout << "Позиция: ";

            if (ReadNumber(pos))
                AddRow(hFile, row.data(), pos);

            break;

        case 3:
            if (!CheckFile(hFile))
                break;

            cout << "Позиция: ";

            if (ReadNumber(pos))
                RemRow(hFile, pos);

            break;

        case 4:
            if (!CheckFile(hFile))
                break;

            cout << "Позиция: ";

            if (ReadNumber(pos))
                PrintRow(hFile, pos);

            break;

        case 5:
            PrintRows(hFile);
            break;

        case 6:
            CloseFile(hFile);
            break;

        case 0:
            if (hFile != INVALID_HANDLE_VALUE)
                CloseFile(hFile);

            return 0;

        default:
            cout << "Неверный пункт меню." << endl;
        }
    }

    if (hFile != INVALID_HANDLE_VALUE)
        CloseFile(hFile);

    return 0;
}