#include <windows.h>
#include <cstdio>

int main()
{
    printf("User-c066fbe2\n");

    volatile unsigned long long cnt = 0;
    bool p5 = false, p10 = false;
    ULONGLONG start = GetTickCount64();

    for (;;)
    {
        cnt = cnt + 1;
        ULONGLONG el = GetTickCount64() - start;

        if (!p5 && el >= 5000)
        {
            printf("5 s: %llu\n", (unsigned long long)cnt);
            p5 = true;
        }
        if (!p10 && el >= 10000)
        {
            printf("10 s: %llu\n", (unsigned long long)cnt);
            p10 = true;
        }
        if (el >= 15000)
            break;
    }

    printf("15 s (final): %llu\n", (unsigned long long)cnt);
    return 0;
}