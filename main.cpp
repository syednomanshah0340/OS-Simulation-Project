
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commdlg.h>
#include <psapi.h>

#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <iomanip>
#include <cstdint>

#include "process.h"
#include "cpu.h"
#include "scheduler.h"
#include "memory.h"
#include "stack.h"
#include "io.h"
#include "debugger.h"

using namespace std;

// =====================================================
// CONSTANTS
// =====================================================

#define PAGE_COUNT 7

#define PAGE_DASHBOARD 0
#define PAGE_PROGRAM   1
#define PAGE_PCB       2
#define PAGE_SCHED     3
#define PAGE_STACK     4
#define PAGE_MEMORY    5
#define PAGE_IO        6

#define BTN_DASH       501
#define BTN_PROGRAM    502
#define BTN_PCB        503
#define BTN_SCHED      504
#define BTN_STACK      505
#define BTN_MEMORY     506
#define BTN_IO         507

#define BTN_SELECT     601
#define BTN_REMOVE     602
#define BTN_CLEAR      603
#define BTN_COMPILE    604
#define BTN_RUN        605
#define BTN_REFRESH    606

#define BTN_PUSH       610
#define BTN_POP        611
#define BTN_RESET      612

#define BTN_HEAP       620
#define BTN_RELEASE    621

#define BTN_IOREQUEST  630
#define BTN_IOCOMPLETE 631
#define BTN_INTERRUPT  632

#define BTN_MEASURE_BURST 640
#define BTN_RUN_SCHED     641

#define COMBO_ALGORITHM 642
#define EDIT_QUANTUM    643

#define BTN_DEBUG_START    650
#define BTN_DEBUG_CONTINUE 651
#define BTN_DEBUG_PAUSE    652
#define BTN_DEBUG_OVER     653
#define BTN_DEBUG_INTO     654
#define BTN_DEBUG_OUT      655

// =====================================================
// PROGRAM DATA
// =====================================================

struct ProgramEntry
{
    PCB pcb;

    string sourcePath;
    string executablePath;

    PROCESS_INFORMATION processInfo{};

    bool compiled = false;
    bool launched = false;
    bool terminated = false;

    double measuredCPUms = 0.0;

    DebuggerSession debugger;
    DebuggerSnapshot snapshot;

    bool debugSessionStarted = false;
};

vector<ProgramEntry> programs;

int selectedIndex = -1;

// =====================================================
// GLOBAL WINDOWS
// =====================================================

HWND pages[PAGE_COUNT]{};

HWND hFileList = NULL;
HWND hStatus = NULL;

HWND hDashboardInfo = NULL;
HWND hPCBOutput = NULL;
HWND hScheduleOutput = NULL;
HWND hStackOutput = NULL;
HWND hMemoryOutput = NULL;
HWND hIOOutput = NULL;
HWND hProgramOutput = NULL;

HWND hAlgorithmCombo = NULL;
HWND hQuantumEdit = NULL;

HFONT hFont = NULL;
HFONT hMonoFont = NULL;
HBRUSH hBackground = NULL;

const int TIMER_ID = 1;

// =====================================================
// FUNCTION DECLARATIONS
// =====================================================

void refreshPCB();
void refreshProgramList();
void refreshStack();
void refreshMemory();
void refreshIO();
void refreshDashboard();
void showSchedulingInformation();

bool compileProgram(ProgramEntry& entry);
bool startSelectedDebugging();

void monitorProcesses();
void applyDebuggerSnapshot(ProgramEntry& entry);

// =====================================================
// UI HELPERS
// =====================================================

void setFont(HWND control)
{
    if (control && hFont)
        SendMessageA(control, WM_SETFONT, (WPARAM)hFont, TRUE);
}

void setStatus(const string& message)
{
    if (hStatus)
        SetWindowTextA(hStatus, message.c_str());
}

HWND makeLabel(
    HWND parent,
    const char* text,
    int x, int y, int w, int h)
{
    HWND control = CreateWindowA(
        "STATIC",
        text,
        WS_CHILD | WS_VISIBLE,
        x, y, w, h,
        parent,
        NULL,
        GetModuleHandleA(NULL),
        NULL
    );

    setFont(control);
    return control;
}

HWND makeButton(
    HWND parent,
    const char* text,
    int id,
    int x, int y, int w, int h)
{
    HWND control = CreateWindowA(
        "BUTTON",
        text,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        x, y, w, h,
        parent,
        (HMENU)(INT_PTR)id,
        GetModuleHandleA(NULL),
        NULL
    );

    setFont(control);
    return control;
}

HWND makeOutput(
    HWND parent,
    int x, int y, int w, int h)
{
    HWND control = CreateWindowA(
        "EDIT",
        "",
        WS_CHILD | WS_VISIBLE |
        WS_BORDER | WS_VSCROLL |
        ES_MULTILINE | ES_AUTOVSCROLL |
        ES_READONLY,
        x, y, w, h,
        parent,
        NULL,
        GetModuleHandleA(NULL),
        NULL
    );

    if (hMonoFont)
        SendMessageA(control, WM_SETFONT, (WPARAM)hMonoFont, TRUE);
    else
        setFont(control);

    return control;
}

void writeOutput(HWND output, const string& text)
{
    if (output)
        SetWindowTextA(output, text.c_str());
}

void appendOutput(HWND output, const string& text)
{
    if (!output)
        return;

    int length = GetWindowTextLengthA(output);

    SendMessageA(output, EM_SETSEL, length, length);

    SendMessageA(
        output,
        EM_REPLACESEL,
        FALSE,
        (LPARAM)text.c_str()
    );

    SendMessageA(output, EM_SCROLLCARET, 0, 0);
}

template <typename Function>
void captureOutput(HWND output, Function function)
{
    ostringstream buffer;

    streambuf* oldBuffer = cout.rdbuf(buffer.rdbuf());

    function();

    cout.rdbuf(oldBuffer);

    writeOutput(output, buffer.str());
}

string getFileName(const string& path)
{
    size_t pos = path.find_last_of("\\/");

    if (pos == string::npos)
        return path;

    return path.substr(pos + 1);
}

string getDirectory(const string& path)
{
    size_t pos = path.find_last_of("\\/");

    if (pos == string::npos)
        return "";

    return path.substr(0, pos);
}

string getExtension(const string& path)
{
    size_t pos = path.find_last_of('.');

    if (pos == string::npos)
        return "";

    string ext = path.substr(pos);

    transform(
        ext.begin(),
        ext.end(),
        ext.begin(),
        ::tolower
    );

    return ext;
}

string formatAddress(uintptr_t address)
{
    if (address == 0)
        return "Unavailable";

    stringstream s;

    s << "0x"
      << hex << uppercase
      << address;

    return s.str();
}

// =====================================================
// PAGE NAVIGATION
// =====================================================

void showPage(int page)
{
    if (page < 0 || page >= PAGE_COUNT)
        return;

    for (int i = 0; i < PAGE_COUNT; i++)
    {
        if (pages[i])
        {
            ShowWindow(
                pages[i],
                i == page ? SW_SHOW : SW_HIDE
            );
        }
    }

    const char* names[] =
    {
        "Dashboard",
        "Program Manager",
        "Process Control Block",
        "CPU Scheduling",
        "Stack Visualizer",
        "Memory Manager",
        "I/O and Interrupts"
    };

    setStatus(names[page]);

    if (page == PAGE_DASHBOARD)
        refreshDashboard();

    if (page == PAGE_PCB)
        refreshPCB();

    if (page == PAGE_STACK)
        refreshStack();

    if (page == PAGE_MEMORY)
        refreshMemory();

    if (page == PAGE_IO)
        refreshIO();
}

// =====================================================
// SELECTED PROGRAM
// =====================================================

ProgramEntry* getSelectedProgram()
{
    if (selectedIndex < 0 ||
        selectedIndex >= (int)programs.size())
        return NULL;

    return &programs[selectedIndex];
}

// =====================================================
// PROGRAM LIST
// =====================================================

void refreshProgramList()
{
    if (!hFileList)
        return;

    SendMessageA(hFileList, LB_RESETCONTENT, 0, 0);

    for (int i = 0; i < (int)programs.size(); i++)
    {
        const ProgramEntry& entry = programs[i];

        string item = getFileName(entry.sourcePath);

        item += " | PID: ";

        if (entry.debugSessionStarted &&
            entry.debugger.inferiorPID != 0)
        {
            item += to_string(entry.debugger.inferiorPID);
        }
        else if (entry.launched)
        {
            item += to_string(entry.pcb.pid);
        }
        else
        {
            item += "Not started";
        }

        item += " | ";
        item += entry.pcb.state;

        item += " | Burst: ";

        item += entry.pcb.burstTime > 0 ?
            to_string(entry.pcb.burstTime) + " ms" :
            "Not measured";

        SendMessageA(
            hFileList,
            LB_ADDSTRING,
            0,
            (LPARAM)item.c_str()
        );
    }

    if (selectedIndex >= 0 &&
        selectedIndex < (int)programs.size())
    {
        SendMessageA(
            hFileList,
            LB_SETCURSEL,
            selectedIndex,
            0
        );
    }
}

void selectListItem()
{
    if (!hFileList)
        return;

    int index = (int)SendMessageA(
        hFileList,
        LB_GETCURSEL,
        0,
        0
    );

    if (index == LB_ERR)
        return;

    if (index >= 0 && index < (int)programs.size())
    {
        selectedIndex = index;

        refreshPCB();
        refreshStack();
        refreshMemory();
        refreshDashboard();
    }
}

// =====================================================
// ADD SOURCE FILES
// =====================================================

void addSelectedFiles(HWND hwnd)
{
    char buffer[32768] = {};

    OPENFILENAMEA ofn = {};

    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;

    ofn.lpstrFilter =
        "C/C++ Source Files\0"
        "*.cpp;*.cc;*.cxx;*.c\0"
        "All Files\0"
        "*.*\0";

    ofn.lpstrFile = buffer;
    ofn.nMaxFile = sizeof(buffer);

    ofn.Flags =
        OFN_EXPLORER |
        OFN_FILEMUSTEXIST |
        OFN_PATHMUSTEXIST |
        OFN_ALLOWMULTISELECT |
        OFN_NOCHANGEDIR;

    if (!GetOpenFileNameA(&ofn))
    {
        setStatus("File selection cancelled.");
        return;
    }

    vector<string> selectedPaths;

    string firstPart = buffer;

    char* next = buffer + firstPart.length() + 1;

    if (*next == '\0')
    {
        selectedPaths.push_back(firstPart);
    }
    else
    {
        string directory = firstPart;

        while (*next != '\0')
        {
            string fileName = next;

            selectedPaths.push_back(
                directory + "\\" + fileName
            );

            next += fileName.length() + 1;
        }
    }

    int added = 0;

    for (const string& path : selectedPaths)
    {
        string ext = getExtension(path);

        if (ext != ".cpp" &&
            ext != ".cc" &&
            ext != ".cxx" &&
            ext != ".c")
        {
            appendOutput(
                hProgramOutput,
                "Unsupported file skipped: " +
                path + "\r\n"
            );

            continue;
        }

        bool duplicate = false;

        for (const auto& item : programs)
        {
            if (item.sourcePath == path)
            {
                duplicate = true;
                break;
            }
        }

        if (duplicate)
            continue;

        ProgramEntry entry;

        entry.pcb = createProcess();

        entry.sourcePath = path;

        entry.pcb.processName = getFileName(path);
        entry.pcb.executablePath = path;
        entry.pcb.sourceLanguage = "C/C++";
        entry.pcb.state = "New";

        programs.push_back(entry);

        added++;
    }

    if (added > 0 && selectedIndex == -1)
        selectedIndex = 0;

    refreshProgramList();
    refreshPCB();
    refreshDashboard();

    appendOutput(
        hProgramOutput,
        "\r\nFiles added: " +
        to_string(added) + "\r\n"
    );

    setStatus(to_string(added) + " file(s) added.");
}

// =====================================================
// COMPILE PROGRAM
// =====================================================

bool compileProgram(ProgramEntry& entry)
{
    if (entry.launched && !entry.terminated)
    {
        setStatus("This program is already running.");
        return false;
    }

    string ext = getExtension(entry.sourcePath);

    if (ext != ".cpp" &&
        ext != ".cc" &&
        ext != ".cxx" &&
        ext != ".c")
        return false;

    size_t dot = entry.sourcePath.find_last_of('.');

    entry.executablePath =
        entry.sourcePath.substr(0, dot) + "_OS.exe";

    string command =
        "g++ -std=c++17 -g -O0 "
        "-fno-omit-frame-pointer "
        "\"" + entry.sourcePath +
        "\" -o \"" + entry.executablePath + "\"";

    appendOutput(
        hProgramOutput,
        "\r\nCompiling with debug symbols:\r\n" +
        getFileName(entry.sourcePath) + "\r\n"
    );

    int result = system(command.c_str());

    if (result == 0)
    {
        entry.compiled = true;

        entry.pcb.executablePath = entry.executablePath;

        appendOutput(
            hProgramOutput,
            "Compilation successful.\r\n"
            "Debug symbols enabled.\r\n"
        );

        return true;
    }

    entry.compiled = false;

    appendOutput(
        hProgramOutput,
        "Compilation failed. Check compiler errors.\r\n"
    );

    return false;
}

bool compileSelectedProgram()
{
    ProgramEntry* entry = getSelectedProgram();

    if (!entry)
    {
        setStatus("Select a program first.");
        return false;
    }

    bool result = compileProgram(*entry);

    setStatus(
        result ?
        "Compilation successful." :
        "Compilation failed."
    );

    refreshProgramList();

    return result;
}

// =====================================================
// NORMAL PROGRAM EXECUTION
// =====================================================

bool launchSelectedProgram()
{
    ProgramEntry* selected = getSelectedProgram();

    if (!selected)
    {
        setStatus("Select a program first.");
        return false;
    }

    ProgramEntry& entry = *selected;

    if (entry.launched && !entry.terminated)
    {
        setStatus("This process is already running.");
        return false;
    }

    if (entry.debugger.active)
    {
        setStatus("Close the debugger session first.");
        return false;
    }

    if (!entry.compiled && !compileProgram(entry))
    {
        setStatus("Compile the program first.");
        return false;
    }

    STARTUPINFOA startup = {};
    startup.cb = sizeof(startup);

    PROCESS_INFORMATION pi = {};

    string command = "\"" + entry.executablePath + "\"";

    vector<char> commandBuffer(
        command.begin(),
        command.end()
    );

    commandBuffer.push_back('\0');

    string directory = getDirectory(entry.executablePath);

    BOOL result = CreateProcessA(
        NULL,
        commandBuffer.data(),
        NULL,
        NULL,
        FALSE,
        CREATE_NEW_CONSOLE,
        NULL,
        directory.empty() ? NULL : directory.c_str(),
        &startup,
        &pi
    );

    if (!result)
    {
        setStatus(
            "Process launch failed. Windows error: " +
            to_string(GetLastError())
        );

        return false;
    }

    entry.processInfo = pi;

    entry.launched = true;
    entry.terminated = false;
    entry.debugSessionStarted = false;

    entry.pcb.pid = (int)pi.dwProcessId;
    entry.pcb.ppid = (int)GetCurrentProcessId();

    entry.pcb.isRealProcess = true;
    entry.pcb.processName = getFileName(entry.sourcePath);
    entry.pcb.executablePath = entry.executablePath;
    entry.pcb.state = "Running";

    appendOutput(
        hProgramOutput,
        "\r\nNORMAL PROCESS STARTED\r\n"
        "Program: " + entry.pcb.processName + "\r\n"
        "Windows PID: " + to_string(entry.pcb.pid) + "\r\n"
    );

    refreshProgramList();
    refreshPCB();
    refreshDashboard();

    setStatus(
        "Process started. PID: " +
        to_string(entry.pcb.pid)
    );

    return true;
}

// =====================================================
// START GDB DEBUGGING
// =====================================================

bool startSelectedDebugging()
{
    ProgramEntry* selected = getSelectedProgram();

    if (!selected)
    {
        setStatus("Select a program first.");
        return false;
    }

    ProgramEntry& entry = *selected;

    if (entry.launched && !entry.terminated)
    {
        setStatus("This program is already running.");
        return false;
    }

    if (entry.debugger.active)
        shutdownDebugger(entry.debugger);

    if (entry.processInfo.hProcess)
    {
        CloseHandle(entry.processInfo.hProcess);
        entry.processInfo.hProcess = NULL;
    }

    if (entry.processInfo.hThread)
    {
        CloseHandle(entry.processInfo.hThread);
        entry.processInfo.hThread = NULL;
    }

    entry.launched = false;
    entry.terminated = false;
    entry.debugSessionStarted = false;

    entry.snapshot = DebuggerSnapshot{};
    entry.pcb.stackFrames.clear();
    entry.pcb.stackDepth = 0;

    entry.pcb.registersAvailable = false;
    entry.pcb.stackAddressAvailable = false;
    entry.pcb.debuggingActive = false;

    if (!entry.compiled && !compileProgram(entry))
    {
        setStatus("Compilation failed.");
        return false;
    }

    appendOutput(
        hProgramOutput,
        "\r\n============================================\r\n"
        "STARTING GDB DEBUGGER\r\n"
        "Program: " + entry.pcb.processName + "\r\n"
        "============================================\r\n"
    );

    if (!initializeDebugger(
        entry.debugger,
        entry.executablePath))
    {
        appendOutput(
            hProgramOutput,
            "Debugger initialization failed:\r\n" +
            entry.debugger.lastError + "\r\n"
        );

        setStatus("GDB initialization failed.");
        return false;
    }

    if (!insertBreakpoint(entry.debugger, "main"))
    {
        string error = entry.debugger.lastError;

        appendOutput(
            hProgramOutput,
            "Could not insert breakpoint at main().\r\n" +
            error + "\r\n"
        );

        shutdownDebugger(entry.debugger);

        setStatus("Breakpoint insertion failed.");
        return false;
    }

    appendOutput(
        hProgramOutput,
        "Breakpoint successfully inserted at main().\r\n"
    );

    if (!startDebuggedProgram(entry.debugger))
    {
        appendOutput(
            hProgramOutput,
            "Could not start debugged program.\r\n"
            "GDB response: " +
            entry.debugger.lastError + "\r\n"
        );

        shutdownDebugger(entry.debugger);

        setStatus("Could not start debugging.");
        return false;
    }

    entry.debugSessionStarted = true;
    entry.launched = true;

    entry.pcb.debuggingActive = true;
    entry.pcb.isRealProcess = true;
    entry.pcb.processName = getFileName(entry.sourcePath);
    entry.pcb.executablePath = entry.executablePath;
    entry.pcb.state = "Running";

    appendOutput(
        hProgramOutput,
        "GDB session started.\r\n"
        "Waiting for the main() breakpoint...\r\n"
        "Use Pause, Continue and Step controls to inspect execution.\r\n"
    );

    refreshProgramList();
    refreshPCB();
    refreshDashboard();

    setStatus("GDB debugging started.");

    return true;
}

// =====================================================
// APPLY DEBUGGER SNAPSHOT TO PCB
// =====================================================

void applyDebuggerSnapshot(ProgramEntry& entry)
{
    PCB& p = entry.pcb;

    DebuggerSession& debugger = entry.debugger;
    DebuggerSnapshot& snapshot = entry.snapshot;

    if (debugger.inferiorPID != 0)
    {
        p.pid = (int)debugger.inferiorPID;
        p.ppid = (int)GetCurrentProcessId();
    }

    p.isRealProcess = true;
    p.debuggingActive =
        debugger.active &&
        snapshot.state != DebuggerState::Finished;

    p.state = getDebuggerStateText(snapshot.state);

    if (snapshot.registersAvailable)
    {
        p.registers = snapshot.registers;
        p.registersAvailable = true;

        p.ax = (int)snapshot.registers.rax;
        p.bx = (int)snapshot.registers.rbx;
        p.cx = (int)snapshot.registers.rcx;
        p.dx = (int)snapshot.registers.rdx;

        updateCPURegisters(p, snapshot.registers);

        updateProgramCounter(
            p,
            snapshot.programCounter
        );

        p.programCounter = snapshot.programCounter;

        p.stackPointer = snapshot.stackPointer;
        p.framePointer = snapshot.framePointer;

        p.stackAddressAvailable =
            snapshot.stackPointer != 0;
    }

    if (snapshot.stackAvailable)
    {
        p.stackFrames = snapshot.stackFrames;
        p.stackDepth = (int)snapshot.stackFrames.size();
    }
    else if (snapshot.state == DebuggerState::Finished)
    {
        p.stackFrames.clear();
        p.stackDepth = 0;
    }

    p.currentFunction = snapshot.currentFunction;
    p.currentSourceFile = snapshot.sourceFile;
    p.currentLineNumber = snapshot.lineNumber;

    if (!snapshot.currentFunction.empty())
    {
        updateCPUState(
            p,
            snapshot.currentFunction,
            snapshot.sourceFile,
            snapshot.lineNumber
        );
    }

    updateStackFromDebugger(p);
    updateMemoryFromDebugger(p);

    if (snapshot.state == DebuggerState::Finished)
    {
        p.state = "Terminated";
        p.debuggingActive = false;
        entry.terminated = true;
        entry.launched = false;
    }
    else if (snapshot.state == DebuggerState::Error)
    {
        p.state = "Debugger Error";
    }
}

// =====================================================
// DEBUGGER BUTTON ACTIONS
// =====================================================

void continueSelectedDebugging()
{
    ProgramEntry* entry = getSelectedProgram();

    if (!entry || !entry->debugger.active)
    {
        setStatus("No active debugger session.");
        return;
    }

    if (continueDebuggedProgram(entry->debugger))
        setStatus("Program continued.");
    else
        setStatus("Continue failed. Check debugger state.");
}

void pauseSelectedDebugging()
{
    ProgramEntry* entry = getSelectedProgram();

    if (!entry || !entry->debugger.active)
    {
        setStatus("No active debugger session.");
        return;
    }

    if (interruptDebuggedProgram(entry->debugger))
        setStatus("Pause request sent.");
    else
        setStatus("Pause request failed.");
}

void stepSelectedOver()
{
    ProgramEntry* entry = getSelectedProgram();

    if (!entry || !entry->debugger.active)
    {
        setStatus("No active debugger session.");
        return;
    }

    if (stepOver(entry->debugger))
        setStatus("Step Over request sent.");
    else
        setStatus("Step Over failed. Program must be paused.");
}

void stepSelectedInto()
{
    ProgramEntry* entry = getSelectedProgram();

    if (!entry || !entry->debugger.active)
    {
        setStatus("No active debugger session.");
        return;
    }

    if (stepInto(entry->debugger))
        setStatus("Step Into request sent.");
    else
        setStatus("Step Into failed. Program must be paused.");
}

void stepSelectedOut()
{
    ProgramEntry* entry = getSelectedProgram();

    if (!entry || !entry->debugger.active)
    {
        setStatus("No active debugger session.");
        return;
    }

    if (stepOut(entry->debugger))
        setStatus("Step Out request sent.");
    else
        setStatus("Step Out failed. Program must be paused.");
}

// =====================================================
// MONITOR PROCESSES AND DEBUGGER
// =====================================================

void monitorProcesses()
{
    bool changed = false;

    for (auto& entry : programs)
    {
        if (entry.debugSessionStarted &&
            entry.debugger.active)
        {
            DebuggerState oldState = entry.snapshot.state;
            int oldLine = entry.snapshot.lineNumber;
            string oldFunction = entry.snapshot.currentFunction;
            uintptr_t oldPC = entry.snapshot.programCounter;

            if (updateDebuggerSnapshot(
                entry.debugger,
                entry.snapshot))
            {
                applyDebuggerSnapshot(entry);

                if (entry.snapshot.state != oldState ||
                    entry.snapshot.lineNumber != oldLine ||
                    entry.snapshot.currentFunction != oldFunction ||
                    entry.snapshot.programCounter != oldPC)
                {
                    changed = true;
                }

                if (entry.snapshot.state == DebuggerState::Finished)
                {
                    appendOutput(
                        hProgramOutput,
                        "\r\nDEBUGGED PROGRAM FINISHED\r\n"
                        "Program: " + entry.pcb.processName + "\r\n"
                        "Exit Code: " +
                        to_string(entry.snapshot.exitCode) + "\r\n"
                    );

                    changed = true;
                }
            }

            continue;
        }

        if (!entry.launched ||
            entry.terminated ||
            !entry.processInfo.hProcess)
            continue;

        DWORD exitCode = STILL_ACTIVE;

        if (!GetExitCodeProcess(
            entry.processInfo.hProcess,
            &exitCode))
            continue;

        if (exitCode != STILL_ACTIVE)
        {
            entry.terminated = true;
            entry.pcb.state = "Terminated";

            appendOutput(
                hProgramOutput,
                "\r\nPROCESS TERMINATED\r\n"
                "Program: " + entry.pcb.processName + "\r\n"
                "PID: " + to_string(entry.pcb.pid) + "\r\n"
                "Exit Code: " + to_string(exitCode) + "\r\n"
            );

            CloseHandle(entry.processInfo.hThread);
            CloseHandle(entry.processInfo.hProcess);

            entry.processInfo.hThread = NULL;
            entry.processInfo.hProcess = NULL;

            changed = true;
        }
    }

    if (changed)
    {
        refreshProgramList();
        refreshPCB();
        refreshStack();
        refreshMemory();
        refreshDashboard();
    }
}

// =====================================================
// REMOVE AND CLEAR PROGRAMS
// =====================================================

void removeSelectedFile()
{
    ProgramEntry* selected = getSelectedProgram();

    if (!selected)
    {
        setStatus("Select a program first.");
        return;
    }

    if (selected->launched && !selected->terminated)
    {
        setStatus("Wait until the process terminates.");
        return;
    }

    if (selected->debugger.active)
        shutdownDebugger(selected->debugger);

    if (selected->processInfo.hThread)
        CloseHandle(selected->processInfo.hThread);

    if (selected->processInfo.hProcess)
        CloseHandle(selected->processInfo.hProcess);

    programs.erase(programs.begin() + selectedIndex);

    selectedIndex = programs.empty() ? -1 : 0;

    refreshProgramList();
    refreshPCB();
    refreshStack();
    refreshMemory();
    refreshDashboard();

    setStatus("Selected program removed.");
}

void clearPrograms()
{
    for (const auto& entry : programs)
    {
        if (entry.launched && !entry.terminated)
        {
            setStatus("Terminate running processes first.");
            return;
        }
    }

    for (auto& entry : programs)
    {
        if (entry.debugger.active)
            shutdownDebugger(entry.debugger);

        if (entry.processInfo.hThread)
            CloseHandle(entry.processInfo.hThread);

        if (entry.processInfo.hProcess)
            CloseHandle(entry.processInfo.hProcess);
    }

    programs.clear();
    selectedIndex = -1;

    clearStack();

    refreshProgramList();
    refreshPCB();
    refreshStack();
    refreshMemory();
    refreshDashboard();

    setStatus("Program list cleared.");
}

// =====================================================
// CPU BURST TIME MEASUREMENT
// =====================================================

bool measureProgramBurst(ProgramEntry& entry)
{
    if (entry.launched && !entry.terminated)
        return false;

    if (entry.debugger.active)
        return false;

    if (!entry.compiled)
    {
        if (!compileProgram(entry))
            return false;
    }

    STARTUPINFOA startup = {};
    startup.cb = sizeof(startup);

    PROCESS_INFORMATION pi = {};

    string directory = getDirectory(entry.executablePath);

    BOOL created = CreateProcessA(
        entry.executablePath.c_str(),
        NULL,
        NULL,
        NULL,
        FALSE,
        CREATE_NO_WINDOW,
        NULL,
        directory.empty() ? NULL : directory.c_str(),
        &startup,
        &pi
    );

    if (!created)
        return false;

    DWORD waitResult = WaitForSingleObject(
        pi.hProcess,
        10000
    );

    if (waitResult != WAIT_OBJECT_0)
    {
        TerminateProcess(pi.hProcess, 1);

        WaitForSingleObject(
            pi.hProcess,
            2000
        );

        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);

        return false;
    }

    FILETIME creationTime = {};
    FILETIME exitTime = {};
    FILETIME kernelTime = {};
    FILETIME userTime = {};

    bool measured = GetProcessTimes(
        pi.hProcess,
        &creationTime,
        &exitTime,
        &kernelTime,
        &userTime
    );

    if (measured)
    {
        ULARGE_INTEGER kernel = {};
        ULARGE_INTEGER user = {};

        kernel.LowPart = kernelTime.dwLowDateTime;
        kernel.HighPart = kernelTime.dwHighDateTime;

        user.LowPart = userTime.dwLowDateTime;
        user.HighPart = userTime.dwHighDateTime;

        entry.measuredCPUms =
            (kernel.QuadPart + user.QuadPart) / 10000.0;

        entry.pcb.burstTime = max(
            1,
            (int)llround(entry.measuredCPUms)
        );

        entry.pcb.remainingTime = entry.pcb.burstTime;
        entry.pcb.arrivalTime = 0;

        entry.pcb.completionTime = 0;
        entry.pcb.waitingTime = 0;
        entry.pcb.turnaroundTime = 0;
        entry.pcb.responseTime = 0;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    return measured;
}

void measureAllBurstTimes()
{
    if (programs.empty())
    {
        setStatus("Add programs before measuring.");
        return;
    }

    writeOutput(
        hScheduleOutput,
        "CPU BURST TIME PROFILING\r\n"
        "============================================\r\n"
        "Running separate profiling tests...\r\n\r\n"
    );

    int successful = 0;
    int failed = 0;

    for (auto& entry : programs)
    {
        appendOutput(
            hScheduleOutput,
            "Testing: " + entry.pcb.processName + "\r\n"
        );

        if (measureProgramBurst(entry))
        {
            successful++;

            stringstream line;
            line << fixed << setprecision(2);

            line << "CPU Time: "
                 << entry.measuredCPUms
                 << " ms | Burst Time: "
                 << entry.pcb.burstTime
                 << " ms\r\n\r\n";

            appendOutput(hScheduleOutput, line.str());
        }
        else
        {
            failed++;

            appendOutput(
                hScheduleOutput,
                "Measurement failed or timed out.\r\n\r\n"
            );
        }
    }

    appendOutput(
        hScheduleOutput,
        "PROFILING SUMMARY\r\n"
        "============================================\r\n"
        "Successful: " + to_string(successful) +
        "\r\nFailed: " + to_string(failed) +
        "\r\n\r\n"
        "CPU time is measured during a separate profiling run.\r\n"
        "Programs requiring keyboard input may time out.\r\n"
    );

    refreshProgramList();
    refreshPCB();

    setStatus(
        "Burst measurement completed. Successful: " +
        to_string(successful)
    );
}

// =====================================================
// PART 2 CONTINUES WITH SCHEDULING, PCB, STACK AND MEMORY
// =====================================================

// =====================================================
// RUN SCHEDULING ALGORITHM
// =====================================================

void runSelectedScheduling()
{
    int algorithmIndex = (int)SendMessageA(
        hAlgorithmCombo,
        CB_GETCURSEL,
        0,
        0
    );

    if (algorithmIndex == CB_ERR)
    {
        setStatus("Select an algorithm.");
        return;
    }

    const char* algorithms[] =
    {
        "FCFS",
        "SJF",
        "SRTF",
        "Priority",
        "Round Robin"
    };

    string algorithm = algorithms[algorithmIndex];

    int quantum = 2;

    if (algorithm == "Round Robin")
    {
        char buffer[32] = {};

        GetWindowTextA(
            hQuantumEdit,
            buffer,
            sizeof(buffer)
        );

        quantum = atoi(buffer);

        if (quantum <= 0)
        {
            setStatus("Enter a valid Time Quantum.");
            return;
        }
    }

    vector<PCB> schedulingProcesses;

    for (const auto& entry : programs)
    {
        if (entry.pcb.burstTime <= 0)
            continue;

        PCB p = entry.pcb;

        p.arrivalTime = 0;
        p.remainingTime = p.burstTime;

        schedulingProcesses.push_back(p);
    }

    if (schedulingProcesses.empty())
    {
        writeOutput(
            hScheduleOutput,
            "No measured Burst Times found.\r\n\r\n"
            "Click Measure Burst Times first."
        );

        setStatus("Measure Burst Times first.");
        return;
    }

    string report = generateSchedulingReport(
        schedulingProcesses,
        algorithm,
        quantum
    );

    // Copy scheduler results into the original PCB objects.
    vector<SchedulingResult> results = getSchedulingResults();

    vector<bool> alreadyMatched(programs.size(), false);

    for (const auto& result : results)
    {
        int matchedIndex = -1;

        // First try matching by PID and process name.
        if (result.pid != 0)
        {
            for (int i = 0; i < (int)programs.size(); i++)
            {
                if (alreadyMatched[i])
                    continue;

                if (programs[i].pcb.pid == result.pid &&
                    programs[i].pcb.processName == result.processName)
                {
                    matchedIndex = i;
                    break;
                }
            }
        }

        // If PID is unavailable, match by name and burst time.
        if (matchedIndex == -1)
        {
            for (int i = 0; i < (int)programs.size(); i++)
            {
                if (alreadyMatched[i])
                    continue;

                if (programs[i].pcb.processName == result.processName &&
                    programs[i].pcb.burstTime == result.burstTime)
                {
                    matchedIndex = i;
                    break;
                }
            }
        }

        if (matchedIndex == -1)
            continue;

        alreadyMatched[matchedIndex] = true;

        PCB& p = programs[matchedIndex].pcb;

        p.arrivalTime = 0;
        p.burstTime = result.burstTime;
        p.remainingTime = 0;

        p.completionTime = result.completionTime;
        p.waitingTime = result.waitingTime;
        p.turnaroundTime = result.turnaroundTime;
        p.responseTime = result.responseTime;
    }

    // Add clear final metrics to the report.
    stringstream summary;

    summary << "\r\n\r\n";
    summary << "============================================================\r\n";
    summary << "                 FINAL SCHEDULING METRICS\r\n";
    summary << "============================================================\r\n";

    summary << fixed << setprecision(2);

    summary << "Algorithm                 : " << algorithm << "\r\n";

    if (algorithm == "Round Robin")
        summary << "Time Quantum              : " << quantum << "\r\n";

    summary << "Average Waiting Time      : "
            << getAverageWaitingTime() << " ms\r\n";

    summary << "Average Turnaround Time   : "
            << getAverageTurnaroundTime() << " ms\r\n";

    summary << "Average Response Time     : "
            << getAverageResponseTime() << " ms\r\n";

    summary << "============================================================\r\n";

    report += summary.str();

    writeOutput(hScheduleOutput, report);

    refreshPCB();
    refreshProgramList();
    refreshDashboard();

    setStatus(algorithm + " simulation completed.");
}

// =====================================================
// PCB DISPLAY
// =====================================================

void refreshPCB()
{
    if (!hPCBOutput)
        return;

    ProgramEntry* selected = getSelectedProgram();

    if (!selected)
    {
        writeOutput(hPCBOutput, "No program selected.\r\n");
        return;
    }

    ProgramEntry& entry = *selected;
    PCB& p = entry.pcb;

    stringstream s;

    s << "============================================================\r\n";
    s << "                  PROCESS CONTROL BLOCK\r\n";
    s << "============================================================\r\n";

    s << "\r\n[ 1. PROCESS IDENTIFICATION ]\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Process Name       : " << p.processName << "\r\n";
    s << "Source File        : " << entry.sourcePath << "\r\n";
    s << "Executable         : " << entry.executablePath << "\r\n";
    s << "Process ID (PID)   : " << p.pid << "\r\n";
    s << "Parent PID         : " << p.ppid << "\r\n";
    s << "Language           : " << p.sourceLanguage << "\r\n";

    s << "\r\n[ 2. PROCESS STATUS ]\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "State              : " << p.state << "\r\n";
    s << "Priority           : " << p.priority << "\r\n";
    s << "Compiled           : " << (entry.compiled ? "Yes" : "No") << "\r\n";
    s << "Launched           : " << (entry.launched ? "Yes" : "No") << "\r\n";
    s << "Terminated         : " << (entry.terminated ? "Yes" : "No") << "\r\n";
    s << "Real Process       : " << (p.isRealProcess ? "Yes" : "No") << "\r\n";
    s << "Debugger Active    : " << (p.debuggingActive ? "Yes" : "No") << "\r\n";

    s << "\r\n[ 3. CPU REGISTERS ]\r\n";
    s << "------------------------------------------------------------\r\n";

    if (p.registersAvailable)
    {
        s << "RAX   : " << formatAddress(p.registers.rax) << "\r\n";
        s << "RBX   : " << formatAddress(p.registers.rbx) << "\r\n";
        s << "RCX   : " << formatAddress(p.registers.rcx) << "\r\n";
        s << "RDX   : " << formatAddress(p.registers.rdx) << "\r\n";

        s << "RSI   : " << formatAddress(p.registers.rsi) << "\r\n";
        s << "RDI   : " << formatAddress(p.registers.rdi) << "\r\n";

        s << "R8    : " << formatAddress(p.registers.r8) << "\r\n";
        s << "R9    : " << formatAddress(p.registers.r9) << "\r\n";
        s << "R10   : " << formatAddress(p.registers.r10) << "\r\n";
        s << "R11   : " << formatAddress(p.registers.r11) << "\r\n";

        s << "R12   : " << formatAddress(p.registers.r12) << "\r\n";
        s << "R13   : " << formatAddress(p.registers.r13) << "\r\n";
        s << "R14   : " << formatAddress(p.registers.r14) << "\r\n";
        s << "R15   : " << formatAddress(p.registers.r15) << "\r\n";

        s << "RIP   : " << formatAddress(p.registers.rip) << "\r\n";
        s << "RSP   : " << formatAddress(p.registers.rsp) << "\r\n";
        s << "RBP   : " << formatAddress(p.registers.rbp) << "\r\n";
        s << "EFLAGS: " << formatAddress(p.registers.eflags) << "\r\n";
    }
    else
    {
        s << "Register values are not currently available.\r\n";
        s << "Start debugging and pause at a breakpoint.\r\n";
    }

    s << "\r\n[ 4. EXECUTION INFORMATION ]\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Program Counter     : " << formatAddress(p.programCounter) << "\r\n";
    s << "Current Function    : " << (p.currentFunction.empty() ? "Unavailable" : p.currentFunction) << "\r\n";
    s << "Source File         : " << (p.currentSourceFile.empty() ? "Unavailable" : p.currentSourceFile) << "\r\n";
    s << "Source Line         : " << p.currentLineNumber << "\r\n";
    s << "Stack Pointer       : " << formatAddress(p.stackPointer) << "\r\n";
    s << "Frame Pointer       : " << formatAddress(p.framePointer) << "\r\n";

    s << "\r\n[ 5. MEMORY INFORMATION ]\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Memory Size         : " << p.memorySize << " bytes\r\n";
    s << "Code Memory         : " << p.codeMemory << " bytes\r\n";
    s << "Stack Memory        : " << p.stackMemory << " bytes\r\n";
    s << "Heap Memory         : " << p.heapMemory << " bytes\r\n";
    s << "Memory Regions      : " << p.memoryRegions.size() << "\r\n";

    for (const auto& region : p.memoryRegions)
    {
        s << "\r\n  Region            : " << region.regionName << "\r\n";
        s << "  Start Address     : " << formatAddress(region.startAddress) << "\r\n";
        s << "  End Address       : " << formatAddress(region.endAddress) << "\r\n";
        s << "  Size              : " << region.size << " bytes\r\n";
        s << "  Permissions       : " << region.permissions << "\r\n";
        s << "  Description       : " << region.description << "\r\n";
    }

    s << "\r\n[ 6. CPU SCHEDULING INFORMATION ]\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Arrival Time        : " << p.arrivalTime << "\r\n";
    s << "Measured CPU Time   : " << fixed << setprecision(2) << entry.measuredCPUms << " ms\r\n";
    s << "Burst Time          : " << p.burstTime << " ms\r\n";
    s << "Remaining Time      : " << p.remainingTime << " ms\r\n";
    s << "Completion Time     : " << p.completionTime << " ms\r\n";
    s << "Waiting Time        : " << p.waitingTime << " ms\r\n";
    s << "Turnaround Time     : " << p.turnaroundTime << " ms\r\n";
    s << "Response Time       : " << p.responseTime << " ms\r\n";

    s << "\r\n[ 7. STACK INFORMATION ]\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Tracked Stack Frames : " << p.stackDepth << "\r\n";
    s << "Debugger Stack Frames: " << p.stackFrames.size() << "\r\n";

    s << "\r\n[ 8. PROCESS ACTIVITY ]\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Context Switches    : " << p.contextSwitchCount << "\r\n";
    s << "Function Calls      : " << p.functionCallCount << "\r\n";
    s << "I/O Requests        : " << p.ioRequestCount << "\r\n";
    s << "Instructions        : " << p.instructionCount << "\r\n";
    s << "Process Events      : " << p.eventHistory.size() << "\r\n";

    s << "\r\n[ 9. DEBUGGER INFORMATION ]\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Session Started     : " << (entry.debugSessionStarted ? "Yes" : "No") << "\r\n";
    s << "Debugger State      : "
      << (entry.debugSessionStarted ?
          getDebuggerStateText(entry.snapshot.state) : "Not started")
      << "\r\n";

    s << "Debugger Error      : "
      << (entry.snapshot.lastError.empty() ?
          "None" : entry.snapshot.lastError)
      << "\r\n";

    s << "\r\n============================================================\r\n";
    s << "NOTE: GDB provides user-mode process information, not the\r\n";
    s << "actual Windows kernel PCB or kernel stack.\r\n";
    s << "============================================================\r\n";

    writeOutput(hPCBOutput, s.str());
}

// =====================================================
// STACK DISPLAY
// =====================================================

void refreshStack()
{
    if (!hStackOutput)
        return;

    ProgramEntry* selected = getSelectedProgram();

    stringstream s;

    s << "============================================================\r\n";
    s << "                    STACK VISUALIZER\r\n";
    s << "============================================================\r\n";

    if (!selected)
    {
        s << "\r\nNo program selected.\r\n";
        writeOutput(hStackOutput, s.str());
        return;
    }

    PCB& p = selected->pcb;

    s << "\r\nPROCESS INFORMATION\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Program          : " << p.processName << "\r\n";
    s << "PID              : " << p.pid << "\r\n";
    s << "Current Function : " << (p.currentFunction.empty() ? "Unavailable" : p.currentFunction) << "\r\n";
    s << "Source File      : " << (p.currentSourceFile.empty() ? "Unavailable" : p.currentSourceFile) << "\r\n";
    s << "Source Line      : " << p.currentLineNumber << "\r\n";
    s << "Stack Pointer    : " << formatAddress(p.stackPointer) << "\r\n";
    s << "Frame Pointer    : " << formatAddress(p.framePointer) << "\r\n";

    if (selected->debugSessionStarted)
    {
        s << "\r\nACTUAL GDB STACK FRAMES\r\n";
        s << "============================================================\r\n";

        const vector<StackFrameInfo>& frames = p.stackFrames;

        if (frames.empty())
        {
            s << "\r\nNo stack frames currently available.\r\n";
            s << "Pause execution at a breakpoint to inspect frames.\r\n";
        }

        for (const auto& frame : frames)
        {
            s << "\r\n";
            s << "+----------------------------------------------------------+\r\n";
            s << "| STACK FRAME #" << frame.level << "\r\n";
            s << "+----------------------------------------------------------+\r\n";

            s << "| Function       : " << (frame.functionName.empty() ? "Unknown" : frame.functionName) << "\r\n";
            s << "| Source File    : " << (frame.sourceFile.empty() ? "Unavailable" : frame.sourceFile) << "\r\n";
            s << "| Line Number    : " << frame.lineNumber << "\r\n";

            s << "|\r\n";
            s << "| FRAME ADDRESS\r\n";
            s << "| " << formatAddress(frame.frameAddress) << "\r\n";

            s << "|\r\n";
            s << "| STACK ADDRESS\r\n";
            s << "| " << formatAddress(frame.stackAddress) << "\r\n";

            s << "|\r\n";
            s << "| RETURN ADDRESS\r\n";
            s << "| " << formatAddress(frame.returnAddress) << "\r\n";

            s << "|\r\n";
            s << "| ARGUMENTS\r\n";

            if (frame.arguments.empty())
                s << "|   No arguments reported by GDB.\r\n";

            for (const string& argument : frame.arguments)
                s << "|   " << argument << "\r\n";

            s << "|\r\n";
            s << "| LOCAL VARIABLES\r\n";

            if (frame.localVariables.empty())
                s << "|   No local variables reported by GDB.\r\n";

            for (const string& local : frame.localVariables)
                s << "|   " << local << "\r\n";

            s << "+----------------------------------------------------------+\r\n";
        }

        s << "\r\nGDB provides the available user-mode stack frames.\r\n";
        s << "Unavailable addresses are not estimated or fabricated.\r\n";
    }
    else
    {
        s << "\r\nEDUCATIONAL STACK (SIMULATED)\r\n";
        s << "============================================================\r\n";

        captureOutput(hStackOutput, [&]()
        {
            cout << s.str();
            cout << "Frames currently tracked: " << getStackSize() << "\n\n";

            showStack();

            cout << "\nNOTE: This stack is simulated by the OS Simulator.\n";
            cout << "It is not the actual Windows process stack.\n";
        });

        return;
    }

    writeOutput(hStackOutput, s.str());
}

// =====================================================
// MEMORY MODULE
// =====================================================

void refreshMemory()
{
    if (!hMemoryOutput)
        return;

    ProgramEntry* selected = getSelectedProgram();

    if (selected && selected->debugSessionStarted)
        updateMemoryFromDebugger(selected->pcb);

    stringstream s;

    s << "============================================================\r\n";
    s << "                     MEMORY MANAGER\r\n";
    s << "============================================================\r\n";

    if (selected)
    {
        PCB& p = selected->pcb;

        s << "\r\nPROCESS INFORMATION\r\n";
        s << "------------------------------------------------------------\r\n";
        s << "Program          : " << p.processName << "\r\n";
        s << "PID              : " << p.pid << "\r\n";
        s << "Process State    : " << p.state << "\r\n";
        s << "Debugger Active  : " << (p.debuggingActive ? "Yes" : "No") << "\r\n";

        s << "\r\nADDRESS INFORMATION\r\n";
        s << "------------------------------------------------------------\r\n";
        s << "Program Counter  : " << formatAddress(p.programCounter) << "\r\n";
        s << "Stack Pointer    : " << formatAddress(p.stackPointer) << "\r\n";
        s << "Frame Pointer    : " << formatAddress(p.framePointer) << "\r\n";

        s << "\r\nPROCESS MEMORY REGIONS\r\n";
        s << "------------------------------------------------------------\r\n";

        if (p.memoryRegions.empty())
            s << "No debugger memory regions reported.\r\n";

        for (const auto& region : p.memoryRegions)
        {
            s << "\r\nRegion Name   : " << region.regionName << "\r\n";
            s << "Start Address : " << formatAddress(region.startAddress) << "\r\n";
            s << "End Address   : " << formatAddress(region.endAddress) << "\r\n";
            s << "Region Size   : " << region.size << " bytes\r\n";
            s << "Permissions   : " << region.permissions << "\r\n";
            s << "Description   : " << region.description << "\r\n";
        }

        s << "\r\nMEMORY USAGE INFORMATION\r\n";
        s << "------------------------------------------------------------\r\n";
        s << "Code Memory   : " << p.codeMemory << " bytes\r\n";
        s << "Stack Memory  : " << p.stackMemory << " bytes\r\n";
        s << "Heap Memory   : " << p.heapMemory << " bytes\r\n";
        s << "Total Tracked : " << p.memorySize << " bytes\r\n";
    }
    else
    {
        s << "\r\nNo program selected.\r\n";
    }

    s << "\r\nSIMULATOR MEMORY SUMMARY\r\n";
    s << "------------------------------------------------------------\r\n";
    s << "Total Memory : " << getTotalMemory() << " bytes\r\n";
    s << "Used Memory  : " << getUsedMemory() << " bytes\r\n";
    s << "Free Memory  : " << getFreeMemory() << " bytes\r\n";

    s << "\r\nSIMULATOR MEMORY BLOCKS\r\n";
    s << "------------------------------------------------------------\r\n";

    ostringstream memoryBuffer;
    streambuf* oldBuffer = cout.rdbuf(memoryBuffer.rdbuf());

    if (selected)
        showMemory(selected->pcb);
    else
        showMemory();

    cout.rdbuf(oldBuffer);

    string memoryText = memoryBuffer.str();

    if (memoryText.empty())
    {
        s << "No additional memory block information.\r\n";
    }
    else
    {
        s << memoryText;

        if (memoryText.back() != '\n')
            s << "\r\n";
    }

    s << "\r\n============================================================\r\n";
    s << "NOTE: Simulator-managed blocks are educational.\r\n";
    s << "This is not a complete Windows virtual memory map.\r\n";

    writeOutput(hMemoryOutput, s.str());
}

// =====================================================
// I/O MODULE
// =====================================================

void refreshIO()
{
    captureOutput(hIOOutput, []()
    {
        cout << "I/O MANAGEMENT\n";
        cout << "============================================\n\n";

        showIOQueue();

        cout << "\nTotal tracked requests: "
             << getIORequests().size() << "\n";

        cout << "Pending requests: "
             << getIOQueueSize() << "\n";

        cout << "\nNote: These are educational I/O requests.\n";
    });
}

// =====================================================
// DASHBOARD
// =====================================================

void refreshDashboard()
{
    if (!hDashboardInfo)
        return;

    int total = (int)programs.size();
    int compiled = 0;
    int running = 0;
    int terminated = 0;
    int debugging = 0;

    for (const auto& entry : programs)
    {
        if (entry.compiled)
            compiled++;

        if (entry.launched && !entry.terminated)
            running++;

        if (entry.terminated)
            terminated++;

        if (entry.debugger.active)
            debugging++;
    }

    stringstream s;

    s << "SYSTEM OVERVIEW\r\n";
    s << "============================================\r\n\r\n";

    s << "Total Programs: " << total << "\r\n";
    s << "Compiled Programs: " << compiled << "\r\n";
    s << "Running Programs: " << running << "\r\n";
    s << "Terminated Programs: " << terminated << "\r\n";
    s << "Active Debugger Sessions: " << debugging << "\r\n";

    s << "\r\nSELECTED PROGRAM\r\n";
    s << "============================================\r\n";

    ProgramEntry* selected = getSelectedProgram();

    if (selected)
    {
        s << "Name: " << selected->pcb.processName << "\r\n";
        s << "PID: " << selected->pcb.pid << "\r\n";
        s << "State: " << selected->pcb.state << "\r\n";

        s << "Debugger: "
          << (selected->debugSessionStarted ?
              getDebuggerStateText(selected->snapshot.state) :
              "Not started")
          << "\r\n";

        s << "Function: "
          << selected->pcb.currentFunction
          << "\r\n";

        s << "Source Line: "
          << selected->pcb.currentLineNumber
          << "\r\n";

        s << "Stack Frames: "
          << selected->pcb.stackDepth
          << "\r\n";
    }
    else
    {
        s << "No program selected.\r\n";
    }

    s << "\r\nDEBUGGER WORKFLOW\r\n";
    s << "============================================\r\n";
    s << "1. Add a C/C++ source file.\r\n";
    s << "2. Compile the program.\r\n";
    s << "3. Start Debugging.\r\n";
    s << "4. GDB stops at main().\r\n";
    s << "5. Use Step Over / Into / Out.\r\n";
    s << "6. Inspect PCB and Stack pages.\r\n";

    writeOutput(hDashboardInfo, s.str());
}

// =====================================================
// SCHEDULING PAGE INFORMATION
// =====================================================

void showSchedulingInformation()
{
    writeOutput(
        hScheduleOutput,
        "CPU SCHEDULING SIMULATOR\r\n"
        "============================================\r\n\r\n"
        "1. Add C/C++ programs in Program Manager.\r\n"
        "2. Click Measure Burst Times.\r\n"
        "3. Select your scheduling algorithm.\r\n"
        "4. Enter Time Quantum for Round Robin.\r\n"
        "5. Click Run Scheduling.\r\n\r\n"
        "Available Algorithms:\r\n"
        "FCFS | SJF | SRTF | Priority | Round Robin\r\n\r\n"
        "Burst time is estimated from a separate profiling run.\r\n"
        "Windows controls actual CPU scheduling.\r\n"
    );
}

// =====================================================
// PART 3 CONTINUES WITH GUI CREATION AND WINMAIN
// =====================================================

// =====================================================
// CREATE ALL PAGES
// =====================================================

void createPages(HWND hwnd)
{
    for (int i = 0; i < PAGE_COUNT; i++)
    {
        pages[i] = CreateWindowA(
            "OSSimulatorPage",
            "",
            WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
            220, 0, 850, 670,
            hwnd,
            NULL,
            GetModuleHandleA(NULL),
            NULL
        );
    }

    // DASHBOARD

    makeLabel(
        pages[0],
        "OPERATING SYSTEM SIMULATOR",
        30, 35, 700, 40
    );

    makeLabel(
        pages[0],
        "PROCESS MONITORING DASHBOARD",
        30, 105, 600, 30
    );

    makeButton(
        pages[0],
        "Open Program Manager",
        BTN_PROGRAM,
        30, 170, 210, 50
    );

    hDashboardInfo = makeOutput(
        pages[0],
        30, 250, 760, 330
    );

    // PROGRAM MANAGER

    makeLabel(
        pages[1],
        "PROGRAM MANAGER",
        30, 20, 600, 35
    );

    makeButton(pages[1], "Add Files", BTN_SELECT, 30, 65, 115, 38);
    makeButton(pages[1], "Remove", BTN_REMOVE, 155, 65, 105, 38);
    makeButton(pages[1], "Clear All", BTN_CLEAR, 270, 65, 105, 38);
    makeButton(pages[1], "Compile", BTN_COMPILE, 385, 65, 105, 38);
    makeButton(pages[1], "Run Normally", BTN_RUN, 500, 65, 135, 38);

    makeLabel(
        pages[1],
        "DEBUGGER CONTROLS",
        30, 115, 300, 25
    );

    makeButton(pages[1], "Start Debugging", BTN_DEBUG_START, 30, 145, 135, 38);
    makeButton(pages[1], "Continue", BTN_DEBUG_CONTINUE, 175, 145, 100, 38);
    makeButton(pages[1], "Pause", BTN_DEBUG_PAUSE, 285, 145, 85, 38);
    makeButton(pages[1], "Step Over", BTN_DEBUG_OVER, 380, 145, 100, 38);
    makeButton(pages[1], "Step Into", BTN_DEBUG_INTO, 490, 145, 100, 38);
    makeButton(pages[1], "Step Out", BTN_DEBUG_OUT, 600, 145, 100, 38);

    makeLabel(
        pages[1],
        "SELECTED PROGRAMS",
        30, 200, 400, 25
    );

    hFileList = CreateWindowA(
        "LISTBOX",
        "",
        WS_CHILD | WS_VISIBLE |
        WS_BORDER | WS_VSCROLL |
        LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
        30, 230, 760, 145,
        pages[1],
        (HMENU)700,
        GetModuleHandleA(NULL),
        NULL
    );

    setFont(hFileList);

    makeLabel(
        pages[1],
        "PROGRAM ACTIVITY",
        30, 395, 400, 25
    );

    hProgramOutput = makeOutput(
        pages[1],
        30, 425, 760, 155
    );

    // PCB

    makeLabel(
        pages[2],
        "PROCESS CONTROL BLOCK / CPU REGISTERS",
        30, 25, 700, 35
    );

    makeButton(
        pages[2],
        "Refresh",
        BTN_REFRESH,
        30, 80, 130, 40
    );

    hPCBOutput = makeOutput(
        pages[2],
        30, 140, 760, 460
    );

    // SCHEDULING

    makeLabel(
        pages[3],
        "CPU SCHEDULING SIMULATOR",
        30, 20, 600, 35
    );

    makeLabel(
        pages[3],
        "Scheduling Algorithm:",
        30, 65, 170, 30
    );

    hAlgorithmCombo = CreateWindowA(
        "COMBOBOX",
        "",
        WS_CHILD | WS_VISIBLE |
        CBS_DROPDOWNLIST | WS_VSCROLL,
        200, 60, 220, 200,
        pages[3],
        (HMENU)COMBO_ALGORITHM,
        GetModuleHandleA(NULL),
        NULL
    );

    setFont(hAlgorithmCombo);

    const char* algorithmNames[] =
    {
        "FCFS",
        "SJF",
        "SRTF",
        "Priority",
        "Round Robin"
    };

    for (const char* name : algorithmNames)
    {
        SendMessageA(
            hAlgorithmCombo,
            CB_ADDSTRING,
            0,
            (LPARAM)name
        );
    }

    SendMessageA(hAlgorithmCombo, CB_SETCURSEL, 0, 0);

    makeLabel(
        pages[3],
        "Time Quantum:",
        440, 65, 120, 30
    );

    hQuantumEdit = CreateWindowA(
        "EDIT",
        "2",
        WS_CHILD | WS_VISIBLE |
        WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL,
        560, 60, 80, 30,
        pages[3],
        (HMENU)EDIT_QUANTUM,
        GetModuleHandleA(NULL),
        NULL
    );

    setFont(hQuantumEdit);

    makeButton(
        pages[3],
        "Measure Burst Times",
        BTN_MEASURE_BURST,
        30, 110, 210, 40
    );

    makeButton(
        pages[3],
        "Run Scheduling",
        BTN_RUN_SCHED,
        255, 110, 190, 40
    );

    hScheduleOutput = makeOutput(
        pages[3],
        30, 170, 760, 420
    );

    // STACK

    makeLabel(
        pages[4],
        "STACK VISUALIZER",
        30, 25, 600, 35
    );

    makeButton(pages[4], "PUSH FRAME", BTN_PUSH, 30, 80, 130, 40);
    makeButton(pages[4], "POP FRAME", BTN_POP, 175, 80, 130, 40);
    makeButton(pages[4], "RESET STACK", BTN_RESET, 320, 80, 130, 40);

    hStackOutput = makeOutput(
        pages[4],
        30, 150, 760, 420
    );

    // MEMORY

    makeLabel(
        pages[5],
        "MEMORY MANAGER",
        30, 25, 600, 35
    );

    makeButton(pages[5], "Allocate Heap", BTN_HEAP, 30, 80, 140, 40);
    makeButton(pages[5], "Release Heap", BTN_RELEASE, 185, 80, 140, 40);

    hMemoryOutput = makeOutput(
        pages[5],
        30, 150, 760, 420
    );

    // I/O

    makeLabel(
        pages[6],
        "I/O AND INTERRUPTS",
        30, 25, 600, 35
    );

    makeButton(pages[6], "Request I/O", BTN_IOREQUEST, 30, 80, 140, 40);
    makeButton(pages[6], "Complete I/O", BTN_IOCOMPLETE, 185, 80, 140, 40);
    makeButton(pages[6], "Interrupt", BTN_INTERRUPT, 340, 80, 140, 40);

    hIOOutput = makeOutput(
        pages[6],
        30, 150, 760, 420
    );
}

// =====================================================
// PAGE WINDOW PROCEDURE
// =====================================================

LRESULT CALLBACK PageProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam)
{
    if (message == WM_COMMAND)
    {
        SendMessageA(
            GetParent(hwnd),
            WM_COMMAND,
            wParam,
            lParam
        );

        return 0;
    }

    return DefWindowProcA(
        hwnd,
        message,
        wParam,
        lParam
    );
}

// =====================================================
// MAIN WINDOW PROCEDURE
// =====================================================

LRESULT CALLBACK WindowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam)
{
    switch (message)
    {
        case WM_CREATE:
        {
            hFont = CreateFontA(
                17, 0, 0, 0, FW_NORMAL,
                FALSE, FALSE, FALSE,
                DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY,
                DEFAULT_PITCH,
                "Segoe UI"
            );

            // Fixed-width font for PCB, Stack and Memory output.
            hMonoFont = CreateFontA(
                16, 0, 0, 0, FW_NORMAL,
                FALSE, FALSE, FALSE,
                DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY,
                FIXED_PITCH | FF_MODERN,
                "Consolas"
            );

            const char* navNames[] =
            {
                "Dashboard",
                "Program Manager",
                "Process & PCB",
                "CPU Scheduling",
                "Stack Visualizer",
                "Memory Manager",
                "I/O & Interrupts"
            };

            int navIDs[] =
            {
                BTN_DASH,
                BTN_PROGRAM,
                BTN_PCB,
                BTN_SCHED,
                BTN_STACK,
                BTN_MEMORY,
                BTN_IO
            };

            makeLabel(
                hwnd,
                "OS SIMULATOR",
                20, 25, 180, 35
            );

            for (int i = 0; i < PAGE_COUNT; i++)
            {
                makeButton(
                    hwnd,
                    navNames[i],
                    navIDs[i],
                    15,
                    90 + i * 65,
                    185,
                    45
                );
            }

            hStatus = makeLabel(
                hwnd,
                "Ready",
                15, 610, 185, 35
            );

            createPages(hwnd);

            initializeMemory();

            showPage(PAGE_DASHBOARD);

            SetTimer(hwnd, TIMER_ID, 500, NULL);

            refreshProgramList();
            refreshPCB();
            refreshStack();
            refreshMemory();
            refreshIO();
            refreshDashboard();
            showSchedulingInformation();

            return 0;
        }

        case WM_TIMER:
        {
            if (wParam == TIMER_ID)
                monitorProcesses();

            return 0;
        }

        case WM_COMMAND:
        {
            int id = LOWORD(wParam);

            if (id >= BTN_DASH && id <= BTN_IO)
            {
                showPage(id - BTN_DASH);
                return 0;
            }

            if (id == 700)
            {
                if (HIWORD(wParam) == LBN_SELCHANGE)
                    selectListItem();

                return 0;
            }

            switch (id)
            {
                case BTN_SELECT:
                    addSelectedFiles(hwnd);
                    break;

                case BTN_REMOVE:
                    removeSelectedFile();
                    break;

                case BTN_CLEAR:
                    clearPrograms();
                    break;

                case BTN_COMPILE:
                    compileSelectedProgram();
                    break;

                case BTN_RUN:
                    launchSelectedProgram();
                    break;

                case BTN_REFRESH:
                    monitorProcesses();
                    refreshPCB();
                    refreshStack();
                    refreshMemory();
                    break;

                case BTN_DEBUG_START:
                    startSelectedDebugging();
                    break;

                case BTN_DEBUG_CONTINUE:
                    continueSelectedDebugging();
                    break;

                case BTN_DEBUG_PAUSE:
                    pauseSelectedDebugging();
                    break;

                case BTN_DEBUG_OVER:
                    stepSelectedOver();
                    break;

                case BTN_DEBUG_INTO:
                    stepSelectedInto();
                    break;

                case BTN_DEBUG_OUT:
                    stepSelectedOut();
                    break;

                case BTN_MEASURE_BURST:
                    measureAllBurstTimes();
                    break;

                case BTN_RUN_SCHED:
                    runSelectedScheduling();
                    break;

                case BTN_PUSH:
                {
                    ProgramEntry* selected = getSelectedProgram();

                    if (selected && selected->debugSessionStarted)
                    {
                        setStatus("Debugger stack is read-only. Use Step Into.");
                    }
                    else
                    {
                        pushFrame("Demo Function");
                        refreshStack();
                    }

                    break;
                }

                case BTN_POP:
                {
                    ProgramEntry* selected = getSelectedProgram();

                    if (selected && selected->debugSessionStarted)
                    {
                        setStatus("Debugger stack is read-only. Use Step Out.");
                    }
                    else
                    {
                        popFrame();
                        refreshStack();
                    }

                    break;
                }

                case BTN_RESET:
                {
                    ProgramEntry* selected = getSelectedProgram();

                    if (selected && selected->debugSessionStarted)
                    {
                        setStatus("Debugger stack cannot be manually reset.");
                    }
                    else
                    {
                        clearStack();
                        refreshStack();
                    }

                    break;
                }

                case BTN_HEAP:
                    allocateHeap(5);
                    refreshMemory();
                    break;

                case BTN_RELEASE:
                    releaseHeap();
                    refreshMemory();
                    break;

                case BTN_IOREQUEST:
                {
                    int pid = 0;

                    ProgramEntry* selected = getSelectedProgram();

                    if (selected)
                        pid = selected->pcb.pid;

                    requestIO(pid, "Keyboard");

                    refreshIO();
                    break;
                }

                case BTN_IOCOMPLETE:
                    completeIO();
                    refreshIO();
                    break;

                case BTN_INTERRUPT:
                    handleInterrupt(1);
                    refreshIO();
                    break;
            }

            refreshProgramList();
            refreshDashboard();

            return 0;
        }

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        {
            HDC hdc = (HDC)wParam;

            SetTextColor(hdc, RGB(225, 232, 245));
            SetBkColor(hdc, RGB(24, 34, 52));

            return (LRESULT)hBackground;
        }

        case WM_DESTROY:
        {
            KillTimer(hwnd, TIMER_ID);

            for (auto& entry : programs)
            {
                if (entry.debugger.active)
                    shutdownDebugger(entry.debugger);

                if (entry.processInfo.hThread)
                    CloseHandle(entry.processInfo.hThread);

                if (entry.processInfo.hProcess)
                    CloseHandle(entry.processInfo.hProcess);
            }

            clearMemory();

            if (hFont)
                DeleteObject(hFont);

            if (hMonoFont)
                DeleteObject(hMonoFont);

            if (hBackground)
                DeleteObject(hBackground);

            PostQuitMessage(0);
            return 0;
        }
    }

    return DefWindowProcA(
        hwnd,
        message,
        wParam,
        lParam
    );
}

// =====================================================
// WINDOWS ENTRY POINT
// =====================================================

int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE,
    LPSTR,
    int nCmdShow)
{
    hBackground = CreateSolidBrush(
        RGB(24, 34, 52)
    );

    WNDCLASSA wc = {};

    wc.hInstance = hInstance;
    wc.lpszClassName = "OSSimulatorWindow";
    wc.lpfnWndProc = WindowProcedure;
    wc.hbrBackground = hBackground;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    RegisterClassA(&wc);

    WNDCLASSA pageClass = {};

    pageClass.hInstance = hInstance;
    pageClass.lpszClassName = "OSSimulatorPage";
    pageClass.lpfnWndProc = PageProcedure;
    pageClass.hbrBackground = hBackground;
    pageClass.hCursor = LoadCursor(NULL, IDC_ARROW);

    RegisterClassA(&pageClass);

    HWND hwnd = CreateWindowA(
        "OSSimulatorWindow",
        "OS Simulator | Process Monitoring System",
        WS_OVERLAPPEDWINDOW,
        100, 50,
        1100, 730,
        NULL,
        NULL,
        hInstance,
        NULL
    );

    if (!hwnd)
        return 0;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};

    while (GetMessageA(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    return (int)msg.wParam;
}
