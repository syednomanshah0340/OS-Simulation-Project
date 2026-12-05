
#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <cstdlib>
#include <cstdint>
#include <new>
#include <algorithm>

#include "memory.h"

using namespace std;

// EDUCATIONAL MEMORY CONFIGURATION
static const int TOTAL_MEMORY = 1024 * 1024;

static int* heapMemory = nullptr;
static int heapSize = 0;

static vector<MemoryBlock> memoryBlocks;
static vector<MemoryRegionInfo> debuggerRegions;

static int nextBlockID = 1;

// INITIALIZE MEMORY
void initializeMemory()
{
    if (heapMemory != nullptr)
        releaseHeap();

    memoryBlocks.clear();
    debuggerRegions.clear();

    nextBlockID = 1;

    MemoryBlock code{};
    code.blockID = nextBlockID++;
    code.segmentName = "Code/Text";
    code.description = "Program instructions";
    code.allocated = true;
    memoryBlocks.push_back(code);

    MemoryBlock data{};
    data.blockID = nextBlockID++;
    data.segmentName = "Data";
    data.description = "Initialized global variables";
    data.allocated = true;
    memoryBlocks.push_back(data);

    MemoryBlock bss{};
    bss.blockID = nextBlockID++;
    bss.segmentName = "BSS";
    bss.description = "Uninitialized global variables";
    bss.allocated = true;
    memoryBlocks.push_back(bss);
}

// ADD ACTUAL DEBUGGER MEMORY REGION
void addMemoryRegion(const MemoryRegionInfo& region)
{
    debuggerRegions.push_back(region);
}

// UPDATE MEMORY FROM PCB
void updateMemoryFromDebugger(const PCB& p)
{
    debuggerRegions = p.memoryRegions;
}

// GET DEBUGGER MEMORY REGIONS
vector<MemoryRegionInfo> getMemoryRegions()
{
    return debuggerRegions;
}

// DISPLAY MEMORY
void showMemory()
{
    cout << "\n========== EDUCATIONAL MEMORY MAP ==========\n";

    int codeVariable = 0;
    int dataVariable = 10;
    static int bssVariable = 0;
    int stackVariable = 20;

    cout << "\nLOCAL MEMORY ADDRESSES\n";

    cout << "Code Reference: "
         << static_cast<const void*>(&codeVariable) << '\n';

    cout << "Data Reference: "
         << static_cast<const void*>(&dataVariable) << '\n';

    cout << "BSS Reference: "
         << static_cast<const void*>(&bssVariable) << '\n';

    cout << "Stack Variable: "
         << static_cast<const void*>(&stackVariable) << '\n';

    if (heapMemory != nullptr)
    {
        cout << "Heap Address: "
             << static_cast<void*>(heapMemory) << '\n';

        cout << "Heap Size: "
             << heapSize * sizeof(int) << " bytes\n";
    }
    else
    {
        cout << "Heap: Not allocated\n";
    }

    cout << "\nMEMORY BLOCK RECORDS\n";

    for (const MemoryBlock& block : memoryBlocks)
    {
        cout << "\nBlock ID: " << block.blockID << '\n';
        cout << "Segment: " << block.segmentName << '\n';

        cout << "Address: 0x"
             << hex << block.address << dec << '\n';

        cout << "Size: " << block.size << " bytes\n";

        cout << "Status: "
             << (block.allocated ? "Allocated" : "Released")
             << '\n';

        cout << "Description: "
             << block.description << '\n';
    }

    cout << "\nUsed Educational Memory: "
         << getUsedMemory() << " bytes\n";

    cout << "Free Educational Memory: "
         << getFreeMemory() << " bytes\n";

    cout << "Total Educational Memory: "
         << getTotalMemory() << " bytes\n";

    cout << "============================================\n";
}

// DISPLAY MEMORY WITH PCB
void showMemory(const PCB& p)
{
    cout << "\n========== PROCESS MEMORY INFORMATION ==========\n";

    cout << "PID: " << p.pid << '\n';
    cout << "Process: " << p.processName << '\n';

    cout << "\nMEMORY USAGE\n";

    cout << "Code Memory: "
         << p.codeMemory << " bytes\n";

    cout << "Stack Memory: "
         << p.stackMemory << " bytes\n";

    cout << "Heap Memory: "
         << p.heapMemory << " bytes\n";

    cout << "Total Recorded Memory: "
         << p.memorySize << " bytes\n";

    showMemoryRegions(p);

    cout << "=================================================\n";
}

// HEAP ALLOCATION
void allocateHeap(int size)
{
    if (size <= 0)
    {
        cout << "Invalid heap allocation size!\n";
        return;
    }

    if (heapMemory != nullptr)
        releaseHeap();

    heapMemory = new(nothrow) int[size]();

    if (heapMemory == nullptr)
    {
        cout << "Heap allocation failed!\n";
        return;
    }

    heapSize = size;

    MemoryBlock block{};

    block.blockID = nextBlockID++;
    block.segmentName = "Heap";

    block.address =
        reinterpret_cast<uintptr_t>(heapMemory);

    block.size = size * sizeof(int);
    block.allocated = true;
    block.description = "Educational dynamic heap allocation";

    memoryBlocks.push_back(block);

    cout << "\nHeap Memory Allocated!\n";

    cout << "Block ID: " << block.blockID << '\n';

    cout << "Size: "
         << block.size << " bytes\n";

    cout << "Address: 0x"
         << hex << block.address << dec << '\n';
}

// HEAP RELEASE
void releaseHeap()
{
    if (heapMemory == nullptr)
    {
        cout << "No heap memory to release!\n";
        return;
    }

    uintptr_t releasedAddress =
        reinterpret_cast<uintptr_t>(heapMemory);

    int releasedSize = heapSize * sizeof(int);

    delete[] heapMemory;

    heapMemory = nullptr;
    heapSize = 0;

    for (MemoryBlock& block : memoryBlocks)
    {
        if (block.segmentName == "Heap" &&
            block.address == releasedAddress &&
            block.allocated)
        {
            block.allocated = false;
            break;
        }
    }

    cout << "\nHeap Memory Released!\n";

    cout << "Released Size: "
         << releasedSize << " bytes\n";
}

// GET MEMORY BLOCKS
vector<MemoryBlock> getMemoryBlocks()
{
    return memoryBlocks;
}

// TOTAL MEMORY
int getTotalMemory()
{
    return TOTAL_MEMORY;
}

// USED MEMORY
int getUsedMemory()
{
    int used = 0;

    for (const MemoryBlock& block : memoryBlocks)
    {
        if (block.allocated)
            used += block.size;
    }

    return used;
}

// FREE MEMORY
int getFreeMemory()
{
    int freeMemory = TOTAL_MEMORY - getUsedMemory();

    return freeMemory > 0 ? freeMemory : 0;
}

// CHECK ADDRESS
bool isAddressValid(uintptr_t address)
{
    for (const MemoryRegionInfo& region : debuggerRegions)
    {
        if (address >= region.startAddress &&
            address < region.endAddress)
        {
            return true;
        }
    }

    return false;
}

// FIND MEMORY BLOCK
MemoryBlock* findMemoryBlock(uintptr_t address)
{
    for (MemoryBlock& block : memoryBlocks)
    {
        if (block.allocated &&
            block.size > 0 &&
            address >= block.address &&
            address - block.address <
                static_cast<uintptr_t>(block.size))
        {
            return &block;
        }
    }

    return nullptr;
}

// DISPLAY ACTUAL MEMORY REGIONS
void showMemoryRegions(const PCB& p)
{
    cout << "\n========== DEBUGGER MEMORY REGIONS ==========\n";

    if (p.memoryRegions.empty())
    {
        cout << "No actual debugger memory regions captured.\n";
        return;
    }

    for (const MemoryRegionInfo& region : p.memoryRegions)
    {
        cout << "\nRegion: "
             << region.regionName << '\n';

        cout << "Start Address: 0x"
             << hex << region.startAddress << '\n';

        cout << "End Address: 0x"
             << region.endAddress << dec << '\n';

        cout << "Size: "
             << region.size << " bytes\n";

        cout << "Permissions: "
             << region.permissions << '\n';

        cout << "Description: "
             << region.description << '\n';
    }

    cout << "==============================================\n";
}

// MEMORY USAGE REPORT
void showMemoryUsage(const PCB& p)
{
    cout << "\n========== MEMORY USAGE REPORT ==========\n";

    cout << "Code: " << p.codeMemory << " bytes\n";
    cout << "Stack: " << p.stackMemory << " bytes\n";
    cout << "Heap: " << p.heapMemory << " bytes\n";

    cout << "Total: " << p.memorySize << " bytes\n";

    cout << "========================================\n";
}

// CLEAR MEMORY
void clearMemory()
{
    if (heapMemory != nullptr)
        releaseHeap();

    memoryBlocks.clear();
    debuggerRegions.clear();

    nextBlockID = 1;
}
