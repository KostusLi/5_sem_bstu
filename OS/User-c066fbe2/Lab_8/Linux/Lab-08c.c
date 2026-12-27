#define _DEFAULT_SOURCE

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

enum { BLOCK_COUNT = 10, BLOCK_SIZE = 512 * 1024 };

typedef struct {
    unsigned char *base;
    bool busy[BLOCK_COUNT];
} Heap;

static void *heap_alloc(Heap *heap)
{
    for (size_t i = 0; i < BLOCK_COUNT; ++i) {
        if (!heap->busy[i]) {
            heap->busy[i] = true;
            return heap->base + i * BLOCK_SIZE;
        }
    }

    return NULL;
}

static int heap_free(Heap *heap, void *block)
{
    const size_t index = ((unsigned char *)block - heap->base) / BLOCK_SIZE;

    if (madvise(block, BLOCK_SIZE, MADV_DONTNEED) == -1) {
        return -1;
    }

    heap->busy[index] = false;
    return 0;
}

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

int main(void)
{
    const long page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0 || BLOCK_SIZE % page_size != 0) {
        fputs("Unexpected system page size.\n", stderr);
        return 1;
    }

    const size_t heap_size = (size_t)BLOCK_COUNT * BLOCK_SIZE;
    const size_t mapped_size = heap_size + 2 * (size_t)page_size;

    unsigned char *mapping = mmap(NULL, mapped_size, PROT_NONE,
                                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mapping == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    // Guard pages keep this arena separate in the process map.
    Heap heap = { .base = mapping + page_size };
    if (mprotect(heap.base, heap_size, PROT_READ | PROT_WRITE) == -1) {
        perror("mprotect");
        munmap(mapping, mapped_size);
        return 1;
    }

    printf("Lab-08c | PID = %ld\n", (long)getpid());
    printf("Heap base: %p\n", (void *)heap.base);
    printf("Heap limit: %p (exclusive)\n\n", (void *)(heap.base + heap_size));

    void *blocks[BLOCK_COUNT];
    for (size_t i = 0; i < BLOCK_COUNT; ++i) {
        blocks[i] = heap_alloc(&heap);
        if (blocks[i] == NULL) {
            fputs("Heap is full.\n", stderr);
            munmap(mapping, mapped_size);
            return 1;
        }
        printf("Block %2zu: %p\n", i + 1, blocks[i]);
    }
    pause_step("[1/4] Allocated 10 blocks of 512 KiB.");

    const size_t count = BLOCK_SIZE / sizeof(int32_t);
    for (size_t i = 0; i < BLOCK_COUNT; ++i) {
        volatile int32_t *numbers = blocks[i];
        for (size_t j = 0; j < count; ++j) {
            numbers[j] = (int32_t)j;
        }
    }
    pause_step("[2/4] Filled each block with 131072 integers.");

    for (size_t i = 0; i < BLOCK_COUNT; ++i) {
        if (heap_free(&heap, blocks[i]) == -1) {
            perror("madvise");
            munmap(mapping, mapped_size);
            return 1;
        }
    }
    pause_step("[3/4] Freed all 10 blocks. The heap still exists.");

    if (munmap(mapping, mapped_size) == -1) {
        perror("munmap");
        return 1;
    }
    pause_step("[4/4] Destroyed the private heap.");
    return 0;
}
