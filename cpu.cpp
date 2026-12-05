
#include <iostream>
#include <iomanip>
#include <string>
#include <algorithm>

#include "process.h"
#include "cpu.h"

using namespace std;

// Helper: Record process event
static void addCPUEvent(PCB& p, const string& type,
                        const string& description)
{
    ProcessEvent event;

    event.eventID = static_cast<int>(p.eventHistory.size()) + 1;
    event.eventType = type;
    event.description = description;
    event.functionName = p.currentFunction;
    event.instructionAddress = p.programCounter;

    p.eventHistory.push_back(event);
}

// Initialize CPU
void initializeCPU(PCB& p)
{
    p.ax = p.bx = p.cx = p.dx = 0;
    p.programCounter = 0;

    p.registers = CPURegisters{};
    p.registersAvailable = false;

    p.instructionCount = 0;
    p.currentFunction = "";

    addCPUEvent(p, "CPU", "CPU initialized");
}

// Update actual debugger registers
void updateCPURegisters(PCB& p, const CPURegisters& registers)
{
    p.registers = registers;

    p.registersAvailable = registers.available;
    p.registersAvailable = p.registersAvailable;

    if (registers.available)
    {
        p.programCounter = registers.rip;
        p.stackPointer = registers.rsp;
        p.framePointer = registers.rbp;

        p.ax = registers.rax;
        p.bx = registers.rbx;
        p.cx = registers.rcx;
        p.dx = registers.rdx;

        p.stackAddressAvailable = true;
    }
}

// Update program counter
void updateProgramCounter(PCB& p, uintptr_t address)
{
    p.programCounter = address;
}

// Update current execution location
void updateCPUState(
    PCB& p,
    const string& functionName,
    const string& sourceFile,
    int lineNumber)
{
    p.currentFunction = functionName;
    p.currentSourceFile = sourceFile;
    p.currentLineNumber = lineNumber;

    addCPUEvent(
        p,
        "EXECUTION",
        "Execution at " + functionName +
        " line " + to_string(lineNumber)
    );
}

// Display CPU registers
void showCPU(const PCB& p)
{
    cout << "\n========================================\n";
    cout << "              CPU REGISTERS\n";
    cout << "========================================\n";

    if (p.registersAvailable)
    {
        cout << hex << showbase;

        cout << "RAX: " << p.registers.rax << '\n';
        cout << "RBX: " << p.registers.rbx << '\n';
        cout << "RCX: " << p.registers.rcx << '\n';
        cout << "RDX: " << p.registers.rdx << '\n';

        cout << "RSI: " << p.registers.rsi << '\n';
        cout << "RDI: " << p.registers.rdi << '\n';

        cout << "R8 : " << p.registers.r8 << '\n';
        cout << "R9 : " << p.registers.r9 << '\n';
        cout << "R10: " << p.registers.r10 << '\n';
        cout << "R11: " << p.registers.r11 << '\n';

        cout << "R12: " << p.registers.r12 << '\n';
        cout << "R13: " << p.registers.r13 << '\n';
        cout << "R14: " << p.registers.r14 << '\n';
        cout << "R15: " << p.registers.r15 << '\n';

        cout << "RIP: " << p.registers.rip << '\n';
        cout << "RSP: " << p.registers.rsp << '\n';
        cout << "RBP: " << p.registers.rbp << '\n';

        cout << "EFLAGS: " << p.registers.eflags << '\n';

        cout << dec << noshowbase;
    }
    else
    {
        cout << "Actual debugger registers not captured.\n";
        cout << "\nEducational Registers:\n";

        cout << "AX: " << p.ax << '\n';
        cout << "BX: " << p.bx << '\n';
        cout << "CX: " << p.cx << '\n';
        cout << "DX: " << p.dx << '\n';
    }

    cout << "Program Counter: 0x"
         << hex << p.programCounter << dec << '\n';

    cout << "========================================\n";
}

// Display execution details
void showCPUDetails(const PCB& p)
{
    cout << "\n========== CPU EXECUTION DETAILS ==========\n";

    cout << "PID: " << p.pid << '\n';
    cout << "Process: " << p.processName << '\n';
    cout << "State: " << p.state << '\n';

    cout << "Current Function: "
         << p.currentFunction << '\n';

    cout << "Source File: "
         << p.currentSourceFile << '\n';

    cout << "Source Line: "
         << p.currentLineNumber << '\n';

    cout << "Instructions: "
         << p.instructionCount << '\n';

    cout << "Function Calls: "
         << p.functionCallCount << '\n';

    cout << "===========================================\n";
}

// Reset CPU
void resetCPU(PCB& p)
{
    p.ax = p.bx = p.cx = p.dx = 0;
    p.programCounter = 0;

    p.registers = CPURegisters{};
    p.registersAvailable = false;

    p.instructionCount = 0;
    p.currentFunction.clear();

    addCPUEvent(p, "CPU", "CPU reset");
}

// Educational instruction execution
void executeInstruction(PCB& p, const string& instruction)
{
    string command = instruction;

    cout << "\nInstruction: " << command << '\n';

    if (command == "MOV AX, 10")
    {
        p.ax = 10;
    }
    else if (command == "MOV BX, 20")
    {
        p.bx = 20;
    }
    else if (command == "ADD CX, AX, BX")
    {
        p.cx = p.ax + p.bx;
    }
    else if (command == "MOV DX, CX")
    {
        p.dx = p.cx;
    }
    else
    {
        cout << "Unsupported educational instruction.\n";
        return;
    }

    p.programCounter += 4;
    p.instructionCount++;

    cout << "AX: " << p.ax << '\n';
    cout << "BX: " << p.bx << '\n';
    cout << "CX: " << p.cx << '\n';
    cout << "DX: " << p.dx << '\n';

    cout << "PC: 0x"
         << hex << p.programCounter << dec << '\n';

    addCPUEvent(p, "INSTRUCTION", command);
}

// Return CPU register information
CPURegisters getCPURegisters(const PCB& p)
{
    return p.registers;
}

// Increment instruction counter
void incrementInstructionCount(PCB& p)
{
    p.instructionCount++;
}

// Record function call
void recordFunctionCall(PCB& p, const string& functionName)
{
    p.functionCallCount++;

    p.currentFunction = functionName;

    addCPUEvent(
        p,
        "FUNCTION CALL",
        "Function entered: " + functionName
    );
}

// Record function return
void recordFunctionReturn(PCB& p, const string& functionName)
{
    addCPUEvent(
        p,
        "FUNCTION RETURN",
        "Function returned: " + functionName
    );
}

// Existing educational CPU execution
void executeProcess(PCB& p)
{
    p.state = "Running";

    cout << "\n========== CPU EXECUTION ==========\n";

    cout << "PID: " << p.pid << '\n';
    cout << "Process: " << p.processName << '\n';

    cout << "\n[1] MOV AX, 10\n";
    executeInstruction(p, "MOV AX, 10");

    cout << "\n[2] MOV BX, 20\n";
    executeInstruction(p, "MOV BX, 20");

    cout << "\n[3] ADD CX, AX, BX\n";
    executeInstruction(p, "ADD CX, AX, BX");

    cout << "\n[4] MOV DX, CX\n";
    executeInstruction(p, "MOV DX, CX");

    cout << "\n========== FINAL CPU STATE ==========\n";

    cout << "AX: " << p.ax << '\n';
    cout << "BX: " << p.bx << '\n';
    cout << "CX: " << p.cx << '\n';
    cout << "DX: " << p.dx << '\n';

    cout << "CPU execution simulation completed.\n";

    p.state = "Ready";
}
