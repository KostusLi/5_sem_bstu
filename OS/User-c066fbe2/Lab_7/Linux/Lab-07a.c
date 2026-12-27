#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <time.h>

static long long days_from_civil(long long y, int m, int d)
{
    y -= (m <= 2);
    long long era = (y >= 0 ? y : y - 399) / 400;
    long long yoe = y - era * 400;
    long long mp = (m > 2) ? (m - 3) : (m + 9);
    long long doy = (153 * mp + 2) / 5 + d - 1;
    long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static long long to_secs(const struct tm* t)
{
    return days_from_civil(t->tm_year + 1900, t->tm_mon + 1, t->tm_mday) * 86400LL
        + t->tm_hour * 3600LL + t->tm_min * 60LL + t->tm_sec;
}

int main(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);

    time_t now = ts.tv_sec;
    struct tm loc, utc;
    localtime_r(&now, &loc);
    gmtime_r(&now, &utc);

    long long minutes = (to_secs(&loc) - to_secs(&utc)) / 60;
    char sign = minutes < 0 ? '-' : '+';
    if (minutes < 0)
        minutes = -minutes;

    printf("User-c066fbe2\n");
    printf("%04d-%02d-%02d-T-%02d:%02d:%02d%c%02d:%02d\n",
        loc.tm_year + 1900, loc.tm_mon + 1, loc.tm_mday,
        loc.tm_hour, loc.tm_min, loc.tm_sec,
        sign, (int)(minutes / 60), (int)(minutes % 60));
    return 0;
}