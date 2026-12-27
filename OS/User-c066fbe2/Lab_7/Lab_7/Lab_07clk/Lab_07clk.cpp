#include <windows.h>
#include <mmsystem.h>
#include <intrin.h>
#include <cstdio>

#pragma comment(lib, "winmm.lib")

static double gQpcNs = 1.0;
static double gTscNs = 1.0;
static double gBase = 0.0;
static const long long M = 10000000LL;

template <typename F>
static void Step(F f, long long K, unsigned long long& minD, double& meanD)
{
    unsigned long long prev = f();
    unsigned long long first = prev;
    unsigned long long best = ~0ULL;
    long long changes = 0;

    while (changes < K)
    {
        unsigned long long cur = f();
        if (cur != prev)
        {
            unsigned long long d = cur - prev;
            if (d < best)
                best = d;
            prev = cur;
            changes++;
        }
    }

    minD = best;
    meanD = (double)(prev - first) / (double)K;
}

template <typename F>
static double Overhead(F f)
{
    double best = 1e18;

    for (int r = 0; r < 5; r++)
    {
        volatile unsigned long long sink = 0;
        LARGE_INTEGER a, b;

        QueryPerformanceCounter(&a);
        for (long long i = 0; i < M; i++)
            sink = sink + f();
        QueryPerformanceCounter(&b);

        double t = (double)(b.QuadPart - a.QuadPart) * gQpcNs / (double)M;
        if (t < best)
            best = t;
    }

    return best;
}

template <typename F>
static void Row(const char* name, const char* nominal, double unitNs, F f, long long K)
{
    unsigned long long minD = 0;
    double meanD = 0;
    Step(f, K, minD, meanD);

    double ov = Overhead(f) - gBase;
    if (ov < 0)
        ov = 0;

    printf("%-34s | %-14s | %14.1f | %14.1f | %10.1f\n",
        name, nominal, (double)minD * unitNs, meanD * unitNs, ov);
}

static unsigned long long Tick() { return GetTickCount64(); }

static unsigned long long Qpc()
{
    LARGE_INTEGER x;
    QueryPerformanceCounter(&x);
    return (unsigned long long)x.QuadPart;
}

static unsigned long long Ft()
{
    FILETIME f;
    GetSystemTimeAsFileTime(&f);
    return ((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime;
}

static unsigned long long FtPrecise()
{
    FILETIME f;
    GetSystemTimePreciseAsFileTime(&f);
    return ((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime;
}

static unsigned long long Tgt() { return timeGetTime(); }
static unsigned long long Tsc() { return __rdtsc(); }
static unsigned long long One() { return 1; }

int main()
{
    printf("User-c066fbe2\n");

    LARGE_INTEGER fr;
    QueryPerformanceFrequency(&fr);
    gQpcNs = 1e9 / (double)fr.QuadPart;

    LARGE_INTEGER q0, q1;
    QueryPerformanceCounter(&q0);
    unsigned long long c0 = __rdtsc();
    do
    {
        QueryPerformanceCounter(&q1);
    } while ((q1.QuadPart - q0.QuadPart) < fr.QuadPart / 2);
    unsigned long long c1 = __rdtsc();
    double seconds = (double)(q1.QuadPart - q0.QuadPart) / (double)fr.QuadPart;
    double tscHz = (double)(c1 - c0) / seconds;
    gTscNs = 1e9 / tscHz;

    printf("QPC frequency: %lld Hz, TSC frequency (calibrated by QPC): %.0f Hz\n",
        (long long)fr.QuadPart, tscHz);
    printf("tBP(1) = timeBeginPeriod(1); all step and overhead values in ns\n");

    gBase = Overhead([]() { return One(); });

    printf("%-34s | %-14s | %14s | %14s | %10s\n",
        "Clock", "Nominal unit", "min step", "mean step", "overhead");

    Row("GetTickCount64", "1 ms", 1e6, []() { return Tick(); }, 100);
    Row("QueryPerformanceCounter", "1/freq", gQpcNs, []() { return Qpc(); }, 100000);
    Row("GetSystemTimeAsFileTime", "100 ns", 100.0, []() { return Ft(); }, 100);
    Row("GetSystemTimePreciseAsFileTime", "100 ns", 100.0, []() { return FtPrecise(); }, 100000);
    Row("timeGetTime", "1 ms", 1e6, []() { return Tgt(); }, 100);
    Row("__rdtsc", "1 cycle", gTscNs, []() { return Tsc(); }, 100000);

    timeBeginPeriod(1);
    Row("GetTickCount64 + tBP(1)", "1 ms", 1e6, []() { return Tick(); }, 100);
    Row("GetSystemTimeAsFileTime + tBP(1)", "100 ns", 100.0, []() { return Ft(); }, 100);
    Row("timeGetTime + tBP(1)", "1 ms", 1e6, []() { return Tgt(); }, 100);
    timeEndPeriod(1);

    printf("Done\n");
    return 0;
}