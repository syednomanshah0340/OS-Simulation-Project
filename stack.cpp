
#include <iostream>
#include <deque>
#include <string>
#include <vector>
#include <cstdint>
#include <iomanip>

#include "stack.h"

using namespace std;

// Stack storage
static deque<StackFrame> callStack;

static int nextFrameID = 1;

// Educational simulated address only
static uintptr_t nextStackAddress = 0x70000000;

// Actual stack pointers captured from debugger
static uintptr_t currentStackPointer = 0;
static uintptr_t currentFramePointer = 0;

// Convert debugger frame information
static StackFrame convertFrame(const StackFrameInfo& info)
{
    StackFrame frame{};

    frame.frameID = info.level;
    frame.functionName = info.functionName;
    frame.sourceFile = info.sourceFile;
    frame.lineNumber = info.lineNumber;

    frame.frameAddress = info.frameAddress;
    frame.stackAddress = info.stackAddress;
    frame.returnAddress = info.returnAddress;

    frame.parameters = info.arguments;
    frame.localVariables = info.localVariables;

    return frame;
}

// PUSH FRAME
void pushFrame(const char functionName[])
{
    pushFrame(string(functionName));
}

void pushFrame(const string& functionName)
{
    StackFrame frame{};

    frame.frameID = nextFrameID++;
    frame.functionName = functionName;

    // Educational simulated address, not actual CPU address
    frame.frameAddress = 0;
    frame.stackAddress = nextStackAddress;
    frame.returnAddress = 0;

    nextStackAddress -= 0x100;

    callStack.push_back(frame);

    cout << "\nFunction Called: " << functionName << '\n';
    cout << "New Educational Stack Frame Created!\n";

    showStack();
}

// ADD PARAMETERS
void addParameter(const string& parameter)
{
    if (callStack.empty())
    {
        cout << "No active stack frame!\n";
        return;
    }

    callStack.back().parameters.push_back(parameter);
}

// ADD LOCAL VARIABLES
void addLocalVariable(const string& variable)
{
    if (callStack.empty())
    {
        cout << "No active stack frame!\n";
        return;
    }

    callStack.back().localVariables.push_back(variable);
}

// POP FRAME
void popFrame()
{
    if (callStack.empty())
    {
        cout << "Stack is empty!\n";
        return;
    }

    cout << "\nFunction Returned: "
         << callStack.back().functionName << '\n';

    callStack.pop_back();

    showStack();
}

// DISPLAY EDUCATIONAL STACK
void showStack()
{
    cout << "\n========== EDUCATIONAL CALL STACK ==========\n";

    if (callStack.empty())
    {
        cout << "Stack is empty!\n";
        return;
    }

    for (int i = static_cast<int>(callStack.size()) - 1; i >= 0; i--)
    {
        const StackFrame& frame = callStack[i];

        cout << "\n-----------------------------------\n";

        cout << "Frame ID: " << frame.frameID << '\n';
        cout << "Function: " << frame.functionName << '\n';

        cout << "Simulated Stack Address: 0x"
             << hex << frame.stackAddress << dec << '\n';

        cout << "Frame Address: 0x"
             << hex << frame.frameAddress << dec << '\n';

        cout << "Return Address: 0x"
             << hex << frame.returnAddress << dec << '\n';

        cout << "Source: " << frame.sourceFile << '\n';
        cout << "Line: " << frame.lineNumber << '\n';

        cout << "Parameters:\n";

        if (frame.parameters.empty())
            cout << "  None\n";

        for (const string& param : frame.parameters)
            cout << "  " << param << '\n';

        cout << "Local Variables:\n";

        if (frame.localVariables.empty())
            cout << "  None\n";

        for (const string& variable : frame.localVariables)
            cout << "  " << variable << '\n';
    }

    cout << "\nTotal Stack Frames: " << callStack.size() << '\n';
    cout << "============================================\n";
}

// UPDATE STACK FROM DEBUGGER
void updateStackFromDebugger(const PCB& p)
{
    callStack.clear();

    currentStackPointer = p.stackPointer;
    currentFramePointer = p.framePointer;

    for (const StackFrameInfo& info : p.stackFrames)
    {
        callStack.push_back(convertFrame(info));
    }
}

// ADD ONE DEBUGGER FRAME
void addDebuggerFrame(const StackFrameInfo& frame)
{
    callStack.push_back(convertFrame(frame));
}

// DISPLAY ACTUAL DEBUGGER STACK
void showDebuggerStack(const PCB& p)
{
    cout << "\n========== DEBUGGER CALL STACK ==========\n";

    cout << "PID: " << p.pid << '\n';

    cout << "Stack Pointer: 0x"
         << hex << p.stackPointer << '\n';

    cout << "Frame Pointer: 0x"
         << p.framePointer << dec << '\n';

    if (p.stackFrames.empty())
    {
        cout << "\nNo debugger stack frames captured.\n";
        return;
    }

    for (const StackFrameInfo& frame : p.stackFrames)
    {
        cout << "\n-----------------------------------\n";

        cout << "Frame Level: " << frame.level << '\n';
        cout << "Function: " << frame.functionName << '\n';

        cout << "Source File: " << frame.sourceFile << '\n';
        cout << "Line Number: " << frame.lineNumber << '\n';

        cout << "Frame Address: 0x"
             << hex << frame.frameAddress << '\n';

        cout << "Stack Address: 0x"
             << frame.stackAddress << '\n';

        cout << "Return Address: 0x"
             << frame.returnAddress << dec << '\n';

        cout << "Arguments:\n";

        if (frame.arguments.empty())
            cout << "  None\n";

        for (const string& arg : frame.arguments)
            cout << "  " << arg << '\n';

        cout << "Local Variables:\n";

        if (frame.localVariables.empty())
            cout << "  None\n";

        for (const string& variable : frame.localVariables)
            cout << "  " << variable << '\n';
    }

    cout << "\nTotal Debugger Frames: "
         << p.stackFrames.size() << '\n';

    cout << "=========================================\n";
}

// GET STACK FRAMES
vector<StackFrame> getStackFrames()
{
    return vector<StackFrame>(
        callStack.begin(),
        callStack.end()
    );
}

// GET STACK SIZE
int getStackSize()
{
    return static_cast<int>(callStack.size());
}

// GET STACK POINTER
uintptr_t getCurrentStackPointer()
{
    return currentStackPointer;
}

// GET FRAME POINTER
uintptr_t getCurrentFramePointer()
{
    return currentFramePointer;
}

// CLEAR STACK
void clearStack()
{
    callStack.clear();

    nextFrameID = 1;
    nextStackAddress = 0x70000000;

    currentStackPointer = 0;
    currentFramePointer = 0;
}
