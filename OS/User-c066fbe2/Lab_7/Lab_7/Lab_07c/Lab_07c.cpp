#include <windows.h>
#include <cstdio>

int main()
{
    printf("User-c066fbe2\n");

    HANDLE tick = CreateWaitableTimerW(NULL, FALSE, NULL);
    HANDLE fin = CreateWaitableTimerW(NULL, TRUE, NULL);
    if (!tick || !fin)
    {
        printf("CreateWaitableTimer error: %lu\n", GetLastError());
        return 1;
    }

    LARGE_INTEGER due;
    due.QuadPart = -30000000LL;
    SetWaitableTimer(tick, &due, 3000, NULL, NULL, FALSE);
    due.QuadPart = -150000000LL;
    SetWaitableTimer(fin, &due, 0, NULL, NULL, FALSE);

    unsigned long long cnt = 0;
    int sec = 0;

    for (;;)
    {
        cnt++;
        if ((cnt & 0xFFFF) == 0)
        {
            if (WaitForSingleObject(fin, 0) == WAIT_OBJECT_0)
                break;
            if (WaitForSingleObject(tick, 0) == WAIT_OBJECT_0)
            {
                sec += 3;
                printf("%2d s: %llu\n", sec, cnt);
            }
        }
    }

    printf("15 s (final): %llu\n", cnt);

    CancelWaitableTimer(tick);
    CloseHandle(tick);
    CloseHandle(fin);
    return 0;
}