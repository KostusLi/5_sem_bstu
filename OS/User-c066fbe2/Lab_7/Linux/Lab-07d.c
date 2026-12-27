#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static pid_t start_child(const char* secs, const char* outfile)
{
    pid_t pid = fork();
    if (pid < 0)
    {
        perror("fork");
        exit(1);
    }
    if (pid == 0)
    {
        int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0)
        {
            perror("open");
            _exit(127);
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
        execl("./Lab-07x", "Lab-07x", secs, (char*)NULL);
        perror("execl");
        _exit(127);
    }
    return pid;
}

int main(int argc, char** argv)
{
    const char* s1 = argc > 2 ? argv[1] : "60";
    const char* s2 = argc > 2 ? argv[2] : "120";

    printf("User-c066fbe2\n");

    double t0 = now();
    pid_t p1 = start_child(s1, "out_child1.txt");
    pid_t p2 = start_child(s2, "out_child2.txt");

    printf("Child 1 started: PID %d, %s s\n", (int)p1, s1);
    printf("Child 2 started: PID %d, %s s\n", (int)p2, s2);
    printf("Waiting for children...\n");
    fflush(stdout);

    for (int i = 0; i < 2; i++)
    {
        int st = 0;
        pid_t p = waitpid(-1, &st, 0);
        if (p < 0)
        {
            perror("waitpid");
            return 1;
        }
        double el = now() - t0;
        int code = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
        printf("%s: PID %d, exit code %d, lifetime %.3f s\n",
            p == p1 ? "Child 1" : "Child 2", (int)p, code, el);
        fflush(stdout);
    }

    printf("Both children finished\n");
    return 0;
}