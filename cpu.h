
#ifndef CPU_H
#define CPU_H

#include "process.h"
#include <string>
#include <vector>
#include <cstdint>

// Initialize CPU information
void initializeCPU(PCB& p);

// Update CPU registers from debugger
void updateCPURegisters(PCB& p, const CPURegisters& registers);

// Update Program Counter
void updateProgramCounter(PCB& p, uintptr_t address);

// Update CPU execution information
void updateCPUState(
    PCB& p,
    const std::string& functionName,
    const std::string& sourceFile,
    int lineNumber
);

// Display CPU registers
void showCPU(const PCB& p);

// Display CPU execution details
void showCPUDetails(const PCB& p);

// Reset CPU information
void resetCPU(PCB& p);

// Educational instruction execution
void executeInstruction(
    PCB& p,
    const std::string& instruction
);

// Get CPU register information
CPURegisters getCPURegisters(const PCB& p);

// Increment instruction counter
void incrementInstructionCount(PCB& p);

// Record function call
void recordFunctionCall(
    PCB& p,
    const std::string& functionName
);

// Record function return
void recordFunctionReturn(
    PCB& p,
    const std::string& functionName
);

#endif
