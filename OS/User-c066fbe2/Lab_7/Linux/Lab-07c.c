#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static volatile sig_atomic_t ticks = 0;
static volatile sig_atomic_t done = 0;

static void on_tick(int s)
{
    (void)s;
    ticks++;
}

static void on_fin(int s)
{
    (void)s;
    done = 1;
}

static timer_t make_timer(int signo, int first_sec, int interval_sec)
{
    struct sigevent sev;
    memset(&sev, 0, sizeof(sev));
    sev.sigev_notify = SIGEV_SIGNAL;
    sev.sigev_signo = signo;

    timer_t id;
    if (timer_create(CLOCK_MONOTONIC, &sev, &id) == -1)
    {
        perror("timer_create");
        exit(1);
    }

    struct itimerspec its;
    memset(&its, 0, sizeof(its));
    its.it_value.tv_sec = first_sec;
    its.it_interval.tv_sec = interval_sec;
    if (timer_settime(id, 0, &its, NULL) == -1)
    {
        perror("timer_settime");
        exit(1);
    }
    return id;
}

int main(void)
{
    printf("User-c066fbe2\n");

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);

    sa.sa_handler = on_tick;
    sigaction(SIGUSR1, &sa, NULL);
    sa.sa_handler = on_fin;
    sigaction(SIGUSR2, &sa, NULL);

    timer_t tick = make_timer(SIGUSR1, 3, 3);
    timer_t fin = make_timer(SIGUSR2, 15, 0);

    unsigned long long cnt = 0;
    int shown = 0;

    for (;;)
    {
        cnt++;
        if (done)
            break;
        if (ticks > shown)
        {
            shown++;
            if (shown * 3 < 15)
                printf("%2d s: %llu\n", shown * 3, cnt);
        }
    }

    printf("15 s (final): %llu\n", cnt);

    timer_delete(tick);
    timer_delete(fin);
    return 0;
}