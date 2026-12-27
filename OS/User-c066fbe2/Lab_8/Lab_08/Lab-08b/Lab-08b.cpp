#include <stdint.h>
#include <stdio.h>
#include <windows.h>

static void pause_step(const char* message)
{
    int ch;

    puts(message);
    puts("Press Enter.");
    fflush(stdout);

    do {
        ch = getchar();
    } while (ch != '\n' && ch != EOF);
}

static int fail(const char* operation, void* base)
{
    DWORD error = GetLastError();

    fprintf(stderr, "%s failed. GetLastError = %lu\n",
        operation, (unsigned long)error);

    if (base != NULL) {
        VirtualFree(base, 0, MEM_RELEASE);
    }

    return 1;
}

int main(void)
{
    SYSTEM_INFO info;
    GetSystemInfo(&info);

    const SIZE_T half_size = 128 * (SIZE_T)info.dwPageSize;
    const SIZE_T total_size = 2 * half_size;

    unsigned char* base = (unsigned char*)VirtualAlloc(NULL, total_size, MEM_RESERVE, PAGE_NOACCESS);    
    if (base == NULL) {
        return fail("VirtualAlloc(MEM_RESERVE)", NULL);
    }

    unsigned char* second_half = base + half_size;

    printf("Lab-08b | PID = %lu\n", (unsigned long)GetCurrentProcessId());
    printf("Page size: %lu bytes\n", (unsigned long)info.dwPageSize);
    printf("Full range:   [0x%p, 0x%p) | %zu bytes\n",
        (void*)base, (void*)(base + total_size), total_size);
    printf("Second half:  [0x%p, 0x%p) | %zu bytes\n\n",
        (void*)second_half, (void*)(base + total_size), half_size);

    pause_step("[1/6] Reserved 256 pages.");

    if (VirtualAlloc(second_half, half_size, MEM_COMMIT, PAGE_READWRITE) == NULL) {
        return fail("VirtualAlloc(MEM_COMMIT)", base);
    }
    pause_step("[2/6] Committed the second half as READWRITE.");

    volatile int32_t* numbers = (volatile int32_t*)second_half;
    const SIZE_T count = half_size / sizeof(*numbers);
    for (SIZE_T i = 0; i < count; ++i) {
        numbers[i] = (int32_t)i;
    }

    printf("Wrote %zu integers. First = %d, last = %d.\n",
        count, (int)numbers[0], (int)numbers[count - 1]);
    pause_step("[3/6] Filled all 128 committed pages.");

    DWORD old_protection;
    if (!VirtualProtect(second_half, half_size, PAGE_READONLY, &old_protection)) {
        return fail("VirtualProtect(PAGE_READONLY)", base);
    }
    pause_step("[4/6] Changed the second half to READONLY.");

    if (!VirtualFree(second_half, half_size, MEM_DECOMMIT)) {
        return fail("VirtualFree(MEM_DECOMMIT)", base);
    }
    pause_step("[5/6] Decommitted the second half. All 256 pages are reserved.");

    if (!VirtualFree(base, 0, MEM_RELEASE)) {
        return fail("VirtualFree(MEM_RELEASE)", NULL);
    }
    pause_step("[6/6] Released the entire region.");

    return 0;
}