#include <windows.h>
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv)
{
    unsigned long long seconds = 10;
    if (argc > 1)
        seconds = strtoull(argv[1], NULL, 10);

    printf("User-c066fbe2 (PID %lu, %llu s)\n", GetCurrentProcessId(), seconds);

    ULONGLONG start = GetTickCount64();
    ULONGLONG limit = seconds * 1000ULL;
    unsigned long long n = 2, idx = 0;

    while (GetTickCount64() - start < limit)
    {
        bool prime = true;
        for (unsigned long long d = 2; d * d <= n; d++)
        {
            if (n % d == 0)
            {
                prime = false;
                break;
            }
        }
        if (prime)
        {
            idx++;
            printf("%llu: %llu\n", idx, n);
        }
        n++;
    }

    ULONGLONG el = GetTickCount64() - start;
    printf("Elapsed: %llu.%03llu s, primes found: %llu\n", el / 1000, el % 1000, idx);
    return 0;
}