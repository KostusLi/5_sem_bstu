#include <stdint.h>
#include <stdio.h>
#include <windows.h>

int global_initialized = 11;
int global_uninitialized;

static int global_static_initialized = 22;
static int global_static_uninitialized;

static int sample_function(void)
{
    return 42;
}

int main(int argc, char* argv[])
{
    int local_initialized = 33;
    int local_uninitialized;

    static int local_static_initialized = 44;
    static int local_static_uninitialized;

    printf("Lab-08a | PID = %lu\n\n", (unsigned long)GetCurrentProcessId());

    printf("global_initialized           0x%p\n", (void*)&global_initialized);
    printf("global_uninitialized         0x%p\n", (void*)&global_uninitialized);
    printf("global_static_initialized    0x%p\n", (void*)&global_static_initialized);
    printf("global_static_uninitialized  0x%p\n", (void*)&global_static_uninitialized);

    printf("local_initialized            0x%p\n", (void*)&local_initialized);
    printf("local_uninitialized          0x%p\n", (void*)&local_uninitialized);
    printf("local_static_initialized     0x%p\n", (void*)&local_static_initialized);
    printf("local_static_uninitialized   0x%p\n", (void*)&local_static_uninitialized);

    printf("argc                         0x%p\n", (void*)&argc);
    printf("argv                         0x%p\n", (void*)&argv);
    printf("sample_function              0x%p\n", (void*)(uintptr_t)&sample_function);
    printf("main                         0x%p\n", (void*)(uintptr_t)&main);

    puts("\nPress Enter to exit...");
    fflush(stdout);
    (void)getchar();

    return 0;
}