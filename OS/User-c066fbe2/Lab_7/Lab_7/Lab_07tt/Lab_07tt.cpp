#include <windows.h>
#include <mmsystem.h>
#include <cstdio>
#include <vector>
#include <algorithm>

#pragma comment(lib, "winmm.lib")

static const int N = 1000;
static const int Values[5] = { 1, 5, 10, 15, 20 };
static double gFreq = 1.0;

static void Run(const char* mode)
{
    for (int i = 0; i < 5; i++)
    {
        std::vector<double> t;
        t.reserve(N);

        for (int k = 0; k < N; k++)
        {
            LARGE_INTEGER a, b;
            QueryPerformanceCounter(&a);
            Sleep(Values[i]);
            QueryPerformanceCounter(&b);
            t.push_back((double)(b.QuadPart - a.QuadPart) * 1000.0 / gFreq);
        }

        double sum = 0;
        for (size_t k = 0; k < t.size(); k++)
            sum += t[k];

        std::sort(t.begin(), t.end());
        double median = (t[N / 2 - 1] + t[N / 2]) / 2.0;

        printf("%-24s | %8d | %9.3f | %9.3f | %9.3f | %9.3f\n",
            mode, Values[i], t.front(), t.back(), sum / N, median);
    }
}

int main()
{
    printf("User-c066fbe2\n");

    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    gFreq = (double)f.QuadPart;

    printf("Iterations per value: %d, all times in ms\n", N);
    printf("%-24s | %8s | %9s | %9s | %9s | %9s\n",
        "Mode", "Sleep", "min", "max", "mean", "median");

    Run("without timeBeginPeriod");

    timeBeginPeriod(1);
    Run("timeBeginPeriod(1)");
    timeEndPeriod(1);

    printf("Done\n");
    return 0;
}