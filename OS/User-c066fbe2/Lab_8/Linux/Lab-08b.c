#define _DEFAULT_SOURCE

#include <inttypes.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

static void pause_step(const char *message)
{
    int ch;

    puts(message);
    puts("Press Enter to continue.");
    fflush(stdout);

    do {
        ch = getchar();
    } while (ch != '\n' && ch != EOF);
}

static int fail(const char *operation, void *base, size_t length)
{
    perror(operation);
    if (length != 0) {
        munmap(base, length);
    }
    return 1;
}

int main(void)
{
    const long page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0) {
        fputs("Failed to determine page size.\n", stderr);
        return 1;
    }

    const size_t half_size = 128 * (size_t)page_size;
    const size_t total_size = 2 * half_size;

    unsigned char *base = mmap(NULL, total_size, PROT_NONE,
                               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED) {
        return fail("mmap", NULL, 0);
    }

    unsigned char *second = base + half_size;
    printf("Lab-08b | PID = %ld\n", (long)getpid());
    printf("Page size: %ld bytes\n", page_size);
    printf("Base: %p\n", (void *)base);
    printf("Second half: %p\n", (void *)second);
    printf("Limit: %p (exclusive)\n\n", (void *)(base + total_size));

    pause_step("[1/6] Mapped 256 pages as PROT_NONE.");

    if (mprotect(second, half_size, PROT_READ | PROT_WRITE) == -1) {
        return fail("mprotect READ|WRITE", base, total_size);
    }
    pause_step("[2/6] Enabled read and write on the second half.");

    volatile int32_t *numbers = (volatile int32_t *)second;
    const size_t count = half_size / sizeof(*numbers);
    for (size_t i = 0; i < count; ++i) {
        numbers[i] = (int32_t)i;
    }
    printf("Wrote %zu integers. First = %" PRId32 ", last = %" PRId32 ".\n",
           count, numbers[0], numbers[count - 1]);
    pause_step("[3/6] Filled the second half.");

    if (mprotect(second, half_size, PROT_READ) == -1) {
        return fail("mprotect READ", base, total_size);
    }
    pause_step("[4/6] Changed the second half to read-only.");

    if (munmap(second, half_size) == -1) {
        return fail("munmap second half", base, total_size);
    }
    pause_step("[5/6] Unmapped the second half.");

    if (munmap(base, half_size) == -1) {
        return fail("munmap first half", NULL, 0);
    }
    pause_step("[6/6] Unmapped the first half.");

    return 0;
}
