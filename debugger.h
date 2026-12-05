
#ifndef DEBUGGER_H
#define DEBUGGER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>

#include "process.h"

using namespace std;

// ============================================
// DEBUGGER STATES
// ============================================

enum class DebuggerState
{
    NotStarted,
    Starting,
    Running,
    Paused,
    WaitingForInput,
    Finished,
    Error
};

// ============================================
// DEBUGGER SNAPSHOT
// ============================================

struct DebuggerSnapshot
{
    DebuggerState state = DebuggerState::NotStarted;

    CPURegisters registers;

    vector<StackFrameInfo> stackFrames;
    vector<MemoryRegionInfo> memoryRegions;

    string currentFunction;
    string sourceFile;
    string lastError;

    int lineNumber = 0;
    int exitCode = -1;

    uintptr_t programCounter = 0;
    uintptr_t stackPointer = 0;
    uintptr_t framePointer = 0;

    bool registersAvailable = false;
    bool stackAvailable = false;
    bool memoryAvailable = false;

    bool processFinished = false;
};

// ============================================
// DEBUGGER SESSION
// ============================================

struct DebuggerSession
{
    // GDB process handles
    HANDLE processHandle = NULL;
    HANDLE threadHandle = NULL;

    // GDB communication pipes
    HANDLE inputWrite = NULL;
    HANDLE outputRead = NULL;

    // Process identifiers
    DWORD debuggerPID = 0;
    DWORD inferiorPID = 0;

    // Executable information
    string executablePath;

    // Debugger state
    DebuggerState state = DebuggerState::NotStarted;

    // Session flags
    bool active = false;
    bool inferiorStarted = false;
    bool targetStopped = false;
    bool commandPending = false;

    // MI command management
    int commandToken = 1;

    // Persistent output buffer
    string pendingOutput;
    string lastResponse;

    // Latest debugger information
    string currentFunction;
    string currentSourceFile;
    int currentLineNumber = 0;
    int exitCode = -1;

    // Error information
    string lastError;
};

// ============================================
// INITIALIZATION
// ============================================

bool initializeDebugger(
    DebuggerSession& session,
    const string& executablePath
);

bool isDebuggerAvailable();

string getDebuggerVersion();

void shutdownDebugger(DebuggerSession& session);

// ============================================
// GDB COMMUNICATION
// ============================================

bool sendDebuggerCommand(
    DebuggerSession& session,
    const string& command,
    string& response
);

// ============================================
// BREAKPOINTS
// ============================================

bool insertBreakpoint(
    DebuggerSession& session,
    const string& functionName
);

bool insertLineBreakpoint(
    DebuggerSession& session,
    const string& fileName,
    int lineNumber
);

// ============================================
// PROGRAM EXECUTION
// ============================================

bool startDebuggedProgram(DebuggerSession& session);

bool continueDebuggedProgram(DebuggerSession& session);

bool stepOver(DebuggerSession& session);

bool stepInto(DebuggerSession& session);

bool stepOut(DebuggerSession& session);

bool interruptDebuggedProgram(DebuggerSession& session);

// ============================================
// CPU REGISTERS
// ============================================

CPURegisters getDebuggerRegisters(
    DebuggerSession& session
);

// ============================================
// STACK INSPECTION
// ============================================

vector<StackFrameInfo> getDebuggerStack(
    DebuggerSession& session
);

vector<string> getDebuggerLocals(
    DebuggerSession& session
);

// ============================================
// MEMORY INSPECTION
// ============================================

string readDebuggerMemory(
    DebuggerSession& session,
    uintptr_t address,
    int byteCount
);

// ============================================
// CURRENT EXECUTION LOCATION
// ============================================

string getCurrentFunction(
    DebuggerSession& session
);

int getCurrentLine(
    DebuggerSession& session
);

// ============================================
// SNAPSHOT
// ============================================

bool updateDebuggerSnapshot(
    DebuggerSession& session,
    DebuggerSnapshot& snapshot
);

// ============================================
// PROGRAM INPUT
// ============================================

bool sendProgramInput(
    DebuggerSession& session,
    const string& input
);

// ============================================
// STATUS
// ============================================

DebuggerState getDebuggerState(
    const DebuggerSession& session
);

string getDebuggerStateText(
    DebuggerState state
);

#endif
