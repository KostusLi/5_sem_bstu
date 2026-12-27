#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

int main(int argc, char** argv)
{
    unsigned long long seconds = 10;
    if (argc > 1)
        seconds = strtoull(argv[1], NULL, 10);

    printf("User-c066fbe2 (PID %d, %llu s)\n", (int)getpid(), seconds);

    double start = now();
    unsigned long long n = 2, idx = 0;

    while (now() - start < (double)seconds)
    {
        int prime = 1;
        for (unsigned long long d = 2; d * d <= n; d++)
        {
            if (n % d == 0)
            {
                prime = 0;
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

    printf("Elapsed: %.3f s, primes found: %llu\n", now() - start, idx);
    return 0;
}