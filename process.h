
#ifndef PROCESS_H
#define PROCESS_H

#include <string>
#include <cstdint>
#include <vector>

using namespace std;

// CPU REGISTER INFORMATION
struct CPURegisters
{
    uint64_t rax = 0, rbx = 0, rcx = 0, rdx = 0;
    uint64_t rsi = 0, rdi = 0;
    uint64_t r8 = 0, r9 = 0, r10 = 0, r11 = 0;
    uint64_t r12 = 0, r13 = 0, r14 = 0, r15 = 0;

    uintptr_t rip = 0;
    uintptr_t rsp = 0;
    uintptr_t rbp = 0;
    uint64_t eflags = 0;

    bool available = false;
};

// STACK FRAME INFORMATION
struct StackFrameInfo
{
    int level = 0;
    string functionName;
    string sourceFile;
    int lineNumber = 0;

    uintptr_t frameAddress = 0;
    uintptr_t stackAddress = 0;
    uintptr_t returnAddress = 0;

    vector<string> arguments;
    vector<string> localVariables;
};

// MEMORY REGION INFORMATION
struct MemoryRegionInfo
{
    string regionName;
    uintptr_t startAddress = 0;
    uintptr_t endAddress = 0;
    uint64_t size = 0;
    string permissions;
    string description;
};

// PROCESS EVENT INFORMATION
struct ProcessEvent
{
    int eventID = 0;
    string eventType;
    string description;
    string functionName;
    uintptr_t instructionAddress = 0;
    int timestamp = 0;
};

// PROCESS CONTROL BLOCK
struct PCB
{
    // PROCESS IDENTITY
    int pid = 0;
    int ppid = 0;
    string processName;
    string executablePath;
    string sourceLanguage;

    // PROCESS STATE
    string state = "New";
    int priority = 5;

    // CPU INFORMATION
    uintptr_t programCounter = 0;

    uint64_t ax = 0;
    uint64_t bx = 0;
    uint64_t cx = 0;
    uint64_t dx = 0;

    CPURegisters registers;

    // MEMORY INFORMATION
    int memorySize = 0;
    uintptr_t stackPointer = 0;
    uintptr_t framePointer = 0;

    uint64_t codeMemory = 0;
    uint64_t stackMemory = 0;
    uint64_t heapMemory = 0;

    vector<MemoryRegionInfo> memoryRegions;

    // STACK INFORMATION
    vector<StackFrameInfo> stackFrames;
    int stackDepth = 0;

    // FUNCTION INFORMATION
    string currentFunction;
    string currentSourceFile;
    int currentLineNumber = 0;

    // SCHEDULING INFORMATION
    int arrivalTime = 0;
    int burstTime = 0;
    int remainingTime = 0;
    int completionTime = 0;
    int waitingTime = 0;
    int turnaroundTime = 0;
    int responseTime = 0;

    // EXECUTION INFORMATION
    bool isRealProcess = false;
    bool registersAvailable = false;
    bool stackAddressAvailable = false;
    bool responseRecorded = false;
    bool debuggingActive = false;

    // PROCESS EVENT COUNTERS
    int contextSwitchCount = 0;
    int functionCallCount = 0;
    int ioRequestCount = 0;
    int instructionCount = 0;

    // PROCESS HISTORY
    vector<ProcessEvent> eventHistory;
};

// PCB FUNCTIONS
PCB createProcess();
void showPCB(const PCB& p);

#endif
