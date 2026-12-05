
#ifndef STACK_H
#define STACK_H

#include <string>
#include <vector>
#include <cstdint>

#include "process.h"

using namespace std;

// Stack frame information
struct StackFrame
{
    int frameID = 0;
    string functionName;

    uintptr_t frameAddress = 0;
    uintptr_t stackAddress = 0;
    uintptr_t returnAddress = 0;

    string sourceFile;
    int lineNumber = 0;

    vector<string> parameters;
    vector<string> localVariables;
};

// STACK OPERATIONS
void pushFrame(const char functionName[]);
void pushFrame(const string& functionName);
void popFrame();
void showStack();

// ADVANCED FRAME OPERATIONS
void addParameter(const string& parameter);
void addLocalVariable(const string& variable);

// ACTUAL DEBUGGER STACK OPERATIONS
void updateStackFromDebugger(const PCB& p);
void addDebuggerFrame(const StackFrameInfo& frame);
void showDebuggerStack(const PCB& p);

// STACK INFORMATION
vector<StackFrame> getStackFrames();
int getStackSize();
void clearStack();

// ADDRESS INFORMATION
uintptr_t getCurrentStackPointer();
uintptr_t getCurrentFramePointer();

#endif
