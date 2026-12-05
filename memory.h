
#ifndef MEMORY_H
#define MEMORY_H

#include <string>
#include <vector>
#include <cstdint>

#include "process.h"

using namespace std;

struct MemoryBlock
{
    int blockID = 0;
    string segmentName;

    uintptr_t address = 0;
    int size = 0;

    bool allocated = false;
    string description;
};

// MEMORY DISPLAY
void showMemory();
void showMemory(const PCB& p);

// HEAP MANAGEMENT
void allocateHeap(int size);
void releaseHeap();

// MEMORY INFORMATION
vector<MemoryBlock> getMemoryBlocks();

int getTotalMemory();
int getUsedMemory();
int getFreeMemory();

// MEMORY OPERATIONS
void initializeMemory();
void clearMemory();

// DEBUGGER MEMORY INFORMATION
void updateMemoryFromDebugger(const PCB& p);
void addMemoryRegion(const MemoryRegionInfo& region);
vector<MemoryRegionInfo> getMemoryRegions();

// MEMORY ADDRESS INFORMATION
bool isAddressValid(uintptr_t address);
MemoryBlock* findMemoryBlock(uintptr_t address);

// MEMORY REPORT
void showMemoryRegions(const PCB& p);
void showMemoryUsage(const PCB& p);

#endif
