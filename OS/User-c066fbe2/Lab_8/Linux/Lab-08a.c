#include <inttypes.h>
#include <stdio.h>
#include <unistd.h>

int global_initialized = 11;
int global_uninitialized;

static int global_static_initialized = 22;
static int global_static_uninitialized;

static int sample_function(void)
{
    return 42;
}

#define PRINT_ADDRESS(value) \
    printf("%-29s 0x%" PRIxPTR "\n", #value, (uintptr_t)&(value))

int main(int argc, char *argv[])
{
    int local_initialized = 33;
    int local_uninitialized;

    static int local_static_initialized = 44;
    static int local_static_uninitialized;

    printf("Lab-08a | PID = %ld\n\n", (long)getpid());

    PRINT_ADDRESS(global_initialized);
    PRINT_ADDRESS(global_uninitialized);
    PRINT_ADDRESS(global_static_initialized);
    PRINT_ADDRESS(global_static_uninitialized);
    PRINT_ADDRESS(local_initialized);
    PRINT_ADDRESS(local_uninitialized);
    PRINT_ADDRESS(local_static_initialized);
    PRINT_ADDRESS(local_static_uninitialized);
    PRINT_ADDRESS(argc);
    PRINT_ADDRESS(argv);
    PRINT_ADDRESS(sample_function);
    PRINT_ADDRESS(main);

    puts("\nPress Enter to exit...");
    fflush(stdout);
    (void)getchar();
    return 0;
}
