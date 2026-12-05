
#include <iostream>
#include <iomanip>
#include "process.h"

using namespace std;

PCB createProcess()
{
    static int nextPID = 1001;

    PCB p{};

    p.pid = nextPID++;
    p.ppid = 0;
    p.processName = "New Process";
    p.executablePath = "";
    p.sourceLanguage = "C++";

    p.state = "New";
    p.priority = 5;

    p.programCounter = 0;

    p.registers = CPURegisters{};

    p.ax = p.bx = p.cx = p.dx = 0;

    p.memorySize = 0;
    p.stackPointer = 0;
    p.framePointer = 0;

    p.codeMemory = 0;
    p.stackMemory = 0;
    p.heapMemory = 0;

    p.stackDepth = 0;

    p.currentFunction = "";
    p.currentSourceFile = "";
    p.currentLineNumber = 0;

    p.arrivalTime = 0;
    p.burstTime = 0;
    p.remainingTime = 0;
    p.completionTime = 0;
    p.waitingTime = 0;
    p.turnaroundTime = 0;
    p.responseTime = 0;

    p.isRealProcess = false;
    p.registersAvailable = false;
    p.stackAddressAvailable = false;
    p.responseRecorded = false;
    p.debuggingActive = false;

    p.contextSwitchCount = 0;
    p.functionCallCount = 0;
    p.ioRequestCount = 0;
    p.instructionCount = 0;

    return p;
}

void showPCB(const PCB& p)
{
    cout << "\n";
    cout << "====================================================\n";
    cout << "              PROCESS CONTROL BLOCK\n";
    cout << "====================================================\n";

    cout << "\n[1] PROCESS IDENTITY\n";
    cout << "PID              : " << p.pid << '\n';
    cout << "PPID             : " << p.ppid << '\n';
    cout << "Process Name     : " << p.processName << '\n';
    cout << "Source Language  : " << p.sourceLanguage << '\n';
    cout << "Executable       : " << p.executablePath << '\n';

    cout << "\n[2] PROCESS STATUS\n";
    cout << "State            : " << p.state << '\n';
    cout << "Priority         : " << p.priority << '\n';
    cout << "Process Type     : "
         << (p.isRealProcess ? "Actual Windows Process" : "Managed Simulation")
         << '\n';
    cout << "Debugging        : "
         << (p.debuggingActive ? "Active" : "Inactive") << '\n';

    cout << "\n[3] CPU INFORMATION\n";

    if (p.registersAvailable)
    {
        cout << hex << showbase;

        cout << "Program Counter  : " << p.programCounter << '\n';
        cout << "RIP              : " << p.registers.rip << '\n';
        cout << "RSP              : " << p.registers.rsp << '\n';
        cout << "RBP              : " << p.registers.rbp << '\n';

        cout << "RAX              : " << p.registers.rax << '\n';
        cout << "RBX              : " << p.registers.rbx << '\n';
        cout << "RCX              : " << p.registers.rcx << '\n';
        cout << "RDX              : " << p.registers.rdx << '\n';

        cout << "RSI              : " << p.registers.rsi << '\n';
        cout << "RDI              : " << p.registers.rdi << '\n';

        cout << "R8               : " << p.registers.r8 << '\n';
        cout << "R9               : " << p.registers.r9 << '\n';
        cout << "R10              : " << p.registers.r10 << '\n';
        cout << "R11              : " << p.registers.r11 << '\n';
        cout << "R12              : " << p.registers.r12 << '\n';
        cout << "R13              : " << p.registers.r13 << '\n';
        cout << "R14              : " << p.registers.r14 << '\n';
        cout << "R15              : " << p.registers.r15 << '\n';

        cout << "EFLAGS           : " << p.registers.eflags << '\n';

        cout << dec << noshowbase;
    }
    else
    {
        cout << "Registers        : Not captured yet\n";
    }

    cout << "\n[4] MEMORY INFORMATION\n";
    cout << "Total Memory     : " << p.memorySize << " bytes\n";
    cout << "Code Memory      : " << p.codeMemory << " bytes\n";
    cout << "Stack Memory     : " << p.stackMemory << " bytes\n";
    cout << "Heap Memory      : " << p.heapMemory << " bytes\n";

    cout << "\n[5] STACK INFORMATION\n";

    if (p.stackAddressAvailable)
    {
        cout << hex << showbase;
        cout << "Stack Pointer    : " << p.stackPointer << '\n';
        cout << "Frame Pointer    : " << p.framePointer << '\n';
        cout << dec << noshowbase;
    }
    else
    {
        cout << "Stack addresses  : Not captured yet\n";
    }

    cout << "Stack Depth      : " << p.stackDepth << '\n';

    for (const auto& frame : p.stackFrames)
    {
        cout << "\n  Frame Level    : " << frame.level << '\n';
        cout << "  Function       : " << frame.functionName << '\n';
        cout << "  Source File    : " << frame.sourceFile << '\n';
        cout << "  Line Number    : " << frame.lineNumber << '\n';

        cout << hex << showbase;
        cout << "  Frame Address  : " << frame.frameAddress << '\n';
        cout << "  Stack Address  : " << frame.stackAddress << '\n';
        cout << "  Return Address : " << frame.returnAddress << '\n';
        cout << dec << noshowbase;

        for (const auto& arg : frame.arguments)
            cout << "  Argument       : " << arg << '\n';

        for (const auto& local : frame.localVariables)
            cout << "  Local Variable : " << local << '\n';
    }

    cout << "\n[6] MEMORY REGIONS\n";

    for (const auto& region : p.memoryRegions)
    {
        cout << "\n  Region         : " << region.regionName << '\n';

        cout << hex << showbase;
        cout << "  Start Address  : " << region.startAddress << '\n';
        cout << "  End Address    : " << region.endAddress << '\n';
        cout << dec << noshowbase;

        cout << "  Size           : " << region.size << " bytes\n";
        cout << "  Permissions    : " << region.permissions << '\n';
        cout << "  Description    : " << region.description << '\n';
    }

    cout << "\n[7] FUNCTION INFORMATION\n";
    cout << "Current Function: " << p.currentFunction << '\n';
    cout << "Source File      : " << p.currentSourceFile << '\n';
    cout << "Current Line     : " << p.currentLineNumber << '\n';
    cout << "Function Calls   : " << p.functionCallCount << '\n';

    cout << "\n[8] SCHEDULING INFORMATION\n";
    cout << "Arrival Time     : " << p.arrivalTime << '\n';
    cout << "Burst Time       : " << p.burstTime << '\n';
    cout << "Remaining Time   : " << p.remainingTime << '\n';
    cout << "Completion Time  : " << p.completionTime << '\n';
    cout << "Waiting Time     : " << p.waitingTime << '\n';
    cout << "Turnaround Time  : " << p.turnaroundTime << '\n';

    if (p.responseRecorded)
        cout << "Response Time    : " << p.responseTime << '\n';
    else
        cout << "Response Time    : Not recorded\n";

    cout << "\n[9] EXECUTION COUNTERS\n";
    cout << "Instructions     : " << p.instructionCount << '\n';
    cout << "Context Switches : " << p.contextSwitchCount << '\n';
    cout << "I/O Requests     : " << p.ioRequestCount << '\n';

    cout << "\n[10] PROCESS EVENT HISTORY\n";

    for (const auto& event : p.eventHistory)
    {
        cout << "\n  Event ID       : " << event.eventID << '\n';
        cout << "  Event Type     : " << event.eventType << '\n';
        cout << "  Description    : " << event.description << '\n';
        cout << "  Function       : " << event.functionName << '\n';

        cout << hex << showbase;
        cout << "  Instruction   : " << event.instructionAddress << '\n';
        cout << dec << noshowbase;
    }

    cout << "\n====================================================\n";
    cout << "                 END OF PCB\n";
    cout << "====================================================\n";
}
