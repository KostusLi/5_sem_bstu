#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <time.h>

static double cpu_now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static double real_now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

int main(void)
{
    printf("User-c066fbe2\n");

    volatile unsigned long long cnt = 0;
    int p5 = 0, p10 = 0;
    double real_start = real_now();
    double cpu_start = cpu_now();
    double el = 0;

    for (;;)
    {
        cnt = cnt + 1;
        if ((cnt & 0x3FF) == 0)
        {
            el = cpu_now() - cpu_start;

            if (!p5 && el >= 5.0)
            {
                printf("5 s (CPU): %llu\n", (unsigned long long)cnt);
                p5 = 1;
            }
            if (!p10 && el >= 10.0)
            {
                printf("10 s (CPU): %llu\n", (unsigned long long)cnt);
                p10 = 1;
            }
            if (el >= 15.0)
                break;
        }
    }

    double real_el = real_now() - real_start;
    printf("15 s (CPU, final): %llu\n", (unsigned long long)cnt);
    printf("CPU time: %.3f s, real time: %.3f s\n", el, real_el);
    return 0;
}