#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <random>
#include <thread>

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr int ProcessCount = 10;
constexpr int VirtualSize = 1024;
constexpr int RamSize = 1024;
constexpr int SwapSize = 2048;

enum class Location { Free, Zero, Ram, Swap };

struct Page {
    Location location = Location::Free;
    int slot = -1;
};

struct Process {
    std::array<Page, VirtualSize> pages{};
    bool alive = true;
    int turns = 0;
    int misses = 0;
    int swapMs = 0;
};

struct AccessResult {
    int delayMs = 0;
    int swapMs = 0;
    bool miss = false;
};

struct Memory {
    std::array<Process, ProcessCount> processes{};
    std::array<int, RamSize> ram{};
    std::array<int, SwapSize> swap{};
    std::array<int, RamSize> owner{};
    std::array<bool, SwapSize> swapUsed{};
    int nextVictim = 0;
    std::mt19937 random{ std::random_device{}() };

    Memory()
    {
        owner.fill(-1);
        int frame = 0;
        int slot = 0;
        for (int pid = 0; pid < ProcessCount; ++pid) {
            const int initialSize = 112 + 8 * pid;
            const int initialResident = 84 + 4 * pid + (pid < 4 ? 1 : 0);

            for (int address = 0; address < initialSize; ++address) {
                const int value = pid * VirtualSize + address;
                if (address < initialResident) {
                    ram[frame] = value;
                    owner[frame] = value;
                    processes[pid].pages[address] = { Location::Ram, frame++ };
                }
                else {
                    swap[slot] = value;
                    swapUsed[slot] = true;
                    processes[pid].pages[address] = { Location::Swap, slot++ };
                }
            }
        }
    }

    int draw(int low, int high)
    {
        return std::uniform_int_distribution<int>(low, high)(random);
    }

    void allocate(Process& process, int count)
    {
        auto first = std::search_n(
            process.pages.begin(), process.pages.end(), count, Location::Free,
            [](const Page& page, Location state) {
                return page.location == state;
            });

        if (first != process.pages.end()) {
            std::fill_n(first, count, Page{ Location::Zero, -1 });
        }
    }

    void release(Process& process, int count)
    {
        for (Page& page : process.pages) {
            if (count == 0) {
                break;
            }
            if (page.location == Location::Free) {
                continue;
            }

            if (page.location == Location::Ram) {
                owner[page.slot] = -1;
            }
            else if (page.location == Location::Swap) {
                swapUsed[page.slot] = false;
            }

            page = {};
            --count;
        }
    }

    AccessResult access(int pid)
    {
        Process& process = processes[pid];
        std::array<int, VirtualSize> candidates{};
        int count = 0;

        // Each process demonstrates a page-in on its first turn.
        for (int address = 0; address < VirtualSize; ++address) {
            const Location where = process.pages[address].location;
            if (process.turns == 0 ? where == Location::Swap
                : where != Location::Free) {
                candidates[count++] = address;
            }
        }
        if (count == 0) {
            return {};
        }

        const int address = candidates[draw(0, count - 1)];
        Page& page = process.pages[address];
        const int memoryMs = draw(30, 40);
        const bool inSwap = page.location == Location::Swap;
        int ioMs = 0;

        if (page.location != Location::Ram) {
            const int incomingSlot = inSwap ? page.slot : -1;
            int value = 0;
            if (inSwap) {
                value = swap[incomingSlot];
                ioMs += draw(300, 400);
            }

            const auto freeFrame = std::find(owner.begin(), owner.end(), -1);
            int frame = static_cast<int>(freeFrame - owner.begin());

            if (freeFrame == owner.end()) {
                const auto freeSlot = std::find(swapUsed.begin(), swapUsed.end(), false);
                if (!inSwap && freeSlot == swapUsed.end()) {
                    return { memoryMs, 0, false };
                }

                const int slot = inSwap ? incomingSlot
                    : static_cast<int>(freeSlot - swapUsed.begin());

                frame = nextVictim;
                nextVictim = (nextVictim + 1) % RamSize;
                const int oldOwner = owner[frame];

                swap[slot] = ram[frame];
                swapUsed[slot] = true;
                processes[oldOwner / VirtualSize].pages[oldOwner % VirtualSize] =
                { Location::Swap, slot };
                ioMs += draw(300, 400);
            }
            else if (inSwap) {
                swapUsed[incomingSlot] = false;
            }

            ram[frame] = value;
            owner[frame] = pid * VirtualSize + address;
            page = { Location::Ram, frame };
        }

        ++ram[page.slot];
        return { memoryMs + ioMs, ioMs, inSwap };
    }

    void print(const char* caption, Clock::time_point start) const
    {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now() - start).count();

        std::printf("\n%s | elapsed %.2f s\n", caption, elapsed / 1000.0);
        std::puts("ID    RAM   SWAP   MISSES    WORK ms    SWAP ms    STATE");

        int totalRam = 0;
        int totalSwap = 0;
        for (int pid = 0; pid < ProcessCount; ++pid) {
            const Process& process = processes[pid];
            int ramCount = 0;
            int swapCount = 0;

            for (const Page& page : process.pages) {
                ramCount += page.location == Location::Ram;
                swapCount += page.location == Location::Swap;
            }

            totalRam += ramCount;
            totalSwap += swapCount;
            std::printf("%2d %6d %6d %8d %10d %10d    %s\n",
                pid + 1, ramCount, swapCount, process.misses,
                process.turns * 1000, process.swapMs,
                process.alive ? "alive" : "finished");
        }

        std::printf("RAM %d/%d | SWAP %d/%d elements\n",
            totalRam, RamSize, totalSwap, SwapSize);
        std::fflush(stdout);
    }
};

int main()
{
    Memory memory;
    std::mutex mutex;
    std::condition_variable changed;
    std::array<std::thread, ProcessCount> workers;

    int remaining = ProcessCount;
    int active = memory.draw(0, ProcessCount - 1);
    const auto started = Clock::now();

    memory.print("Initial state", started);

    for (int pid = 0; pid < ProcessCount; ++pid) {
        workers[pid] = std::thread([&, pid] {
            std::unique_lock<std::mutex> lock(mutex);
            Process& process = memory.processes[pid];

            while (process.alive) {
                changed.wait(lock, [&] { return active == pid; });

                const auto began = Clock::now();
                const AccessResult access = memory.access(pid);
                const int action = memory.draw(1, 100);

                if (action <= 40) {
                    memory.allocate(process, memory.draw(64, 128));
                }
                else if (action <= 80) {
                    memory.release(process, memory.draw(32, 64));
                }

                lock.unlock();
                std::this_thread::sleep_for(std::chrono::milliseconds(access.delayMs));
                std::this_thread::sleep_until(began + 1000ms);
                lock.lock();

                ++process.turns;
                process.misses += access.miss;
                process.swapMs += access.swapMs;

                if (action > 80) {
                    memory.release(process, VirtualSize);
                    process.alive = false;
                    --remaining;
                }

                active = -1;
                if (remaining != 0) {
                    std::array<int, ProcessCount> alive{};
                    int count = 0;

                    for (int next = 0; next < ProcessCount; ++next) {
                        if (memory.processes[next].alive) {
                            alive[count++] = next;
                        }
                    }
                    active = alive[memory.draw(0, count - 1)];
                }

                changed.notify_all();
            }
            });
    }

    {
        std::unique_lock<std::mutex> lock(mutex);
        auto nextReport = started + 10s;

        while (remaining != 0) {
            if (!changed.wait_until(lock, nextReport, [&] { return remaining == 0; })) {
                memory.print("Periodic statistics", started);
                nextReport += 10s;
            }
        }

        memory.print("Final statistics", started);
    }

    for (auto& worker : workers) {
        worker.join();
    }
}