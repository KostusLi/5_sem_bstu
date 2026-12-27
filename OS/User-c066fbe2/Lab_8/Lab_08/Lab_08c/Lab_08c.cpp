#include <cstdint>
#include <cstdio>
#include <windows.h>

static void Pause()
{
    char line[32];
    std::puts("Press Enter to continue.");
    std::fflush(stdout);
    (void)std::fgets(line, sizeof(line), stdin);
}

static bool HeapInfo(HANDLE heap)
{
    if (heap == nullptr) {
        std::puts("Heap destroyed. Total: 0 bytes.");
        return true;
    }

    if (!HeapLock(heap)) {
        std::printf("HeapLock failed: %lu\n", GetLastError());
        return false;
    }

    SIZE_T committed = 0;
    SIZE_T uncommitted = 0;
    PROCESS_HEAP_ENTRY entry{};

    std::puts("Start address          Bytes  Type");
    while (HeapWalk(heap, &entry)) {
        if (entry.wFlags & PROCESS_HEAP_REGION) {
            const SIZE_T regionCommitted = entry.Region.dwCommittedSize;
            const SIZE_T regionUncommitted = entry.Region.dwUnCommittedSize;
            committed += regionCommitted;
            uncommitted += regionUncommitted;

            std::printf("0x%p %9zu  Region (committed: %zu, uncommitted: %zu)\n",
                entry.lpData, regionCommitted + regionUncommitted,
                regionCommitted, regionUncommitted);
        }
        else {
            const char* type = "Free";
            if (entry.wFlags & PROCESS_HEAP_ENTRY_BUSY) {
                type = "Busy";
            }
            else if (entry.wFlags & PROCESS_HEAP_UNCOMMITTED_RANGE) {
                type = "Uncommitted";
            }

            std::printf("0x%p %9lu  %s\n", entry.lpData, entry.cbData, type);
        }
    }

    const DWORD walkError = GetLastError();
    const BOOL unlocked = HeapUnlock(heap);
    if (walkError != ERROR_NO_MORE_ITEMS) {
        std::printf("HeapWalk failed: %lu\n", walkError);
        return false;
    }
    if (!unlocked) {
        std::printf("HeapUnlock failed: %lu\n", GetLastError());
        return false;
    }

    std::printf("Total: %zu bytes | committed: %zu | uncommitted: %zu\n",
        committed + uncommitted, committed, uncommitted);
    return true;
}

int main()
{
    constexpr SIZE_T KiB = 1024;
    constexpr SIZE_T MiB = 1024 * KiB;

    std::puts("Lab-08c");
    std::puts("1 - 10 blocks x 512 KiB");
    std::puts("2 -  5 blocks x   1 MiB");
    std::printf("Choose 1 or 2 and press Enter: ");
    std::fflush(stdout);

    char choice[32];
    if (!std::fgets(choice, sizeof(choice), stdin) ||
        (choice[0] != '1' && choice[0] != '2')) {
        std::puts("Invalid selection.");
        return 1;
    }

    const int blockCount = choice[0] == '1' ? 10 : 5;
    const SIZE_T blockSize = choice[0] == '1' ? 512 * KiB : MiB;
    void* blocks[10]{};
    int allocated = 0;
    int released = 0;

    HANDLE heap = HeapCreate(0, MiB, 8 * MiB);
    if (heap == nullptr) {
        std::printf("HeapCreate failed: %lu\n", GetLastError());
        Pause();
        return 1;
    }

    std::printf("\nLab-08c | PID = %lu | %d x %zu KiB\n",
        GetCurrentProcessId(), blockCount, blockSize / KiB);
    std::puts("[1/5] Heap created. Initial: 1 MiB, maximum: 8 MiB.");
    bool ok = HeapInfo(heap);
    Pause();

    for (int i = 0; i < blockCount; ++i) {
        blocks[i] = HeapAlloc(heap, 0, blockSize);
        if (blocks[i] != nullptr) {
            ++allocated;
        }

        std::printf("\n[2/5] HeapAlloc %d/%d: %zu KiB -> %s",
            i + 1, blockCount, blockSize / KiB,
            blocks[i] == nullptr ? "FAILED (NULL)" : "OK");
        if (blocks[i] != nullptr) {
            std::printf(" at 0x%p", blocks[i]);
        }
        std::putchar('\n');

        ok &= HeapInfo(heap);
        Pause();
    }

    const SIZE_T elementCount = blockSize / sizeof(std::uint32_t);
    for (int i = 0; i < blockCount; ++i) {
        if (blocks[i] == nullptr) {
            continue;
        }

        auto* data = static_cast<volatile std::uint32_t*>(blocks[i]);
        for (SIZE_T j = 0; j < elementCount; ++j) {
            data[j] = static_cast<std::uint32_t>(j);
        }
    }
    std::printf("\n[3/5] Filled %d block(s) with %zu integers each.\n",
        allocated, elementCount);

    for (int i = 0; i < blockCount; ++i) {
        if (blocks[i] != nullptr && HeapFree(heap, 0, blocks[i])) {
            ++released;
        }
    }
    std::printf("[4/5] HeapFree: %d/%d allocated block(s) released.\n",
        released, allocated);
    ok &= HeapInfo(heap);
    Pause();

    if (!HeapDestroy(heap)) {
        std::printf("HeapDestroy failed: %lu\n", GetLastError());
        Pause();
        return 1;
    }

    std::printf("\n[5/5] HeapDestroy succeeded. HeapAlloc: %d/%d OK.\n",
        allocated, blockCount);
    HeapInfo(nullptr);
    Pause();
    return ok && released == allocated ? 0 : 1;
}