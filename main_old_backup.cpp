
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

#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "stack.h"
#include "io.h"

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
HBRUSH hBackground = NULL;

const int TIMER_ID = 1;

// =====================================================
// UI HELPERS
// =====================================================

void refreshPCB();
void refreshProgramList();
void refreshStack();
void refreshMemory();
void refreshIO();
void showSchedulingInformation();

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
        "STATIC", text,
        WS_CHILD | WS_VISIBLE,
        x, y, w, h,
        parent, NULL,
        GetModuleHandleA(NULL), NULL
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
        "BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        x, y, w, h,
        parent,
        (HMENU)(INT_PTR)id,
        GetModuleHandleA(NULL), NULL
    );

    setFont(control);
    return control;
}

HWND makeOutput(
    HWND parent,
    int x, int y, int w, int h)
{
    HWND control = CreateWindowA(
        "EDIT", "",
        WS_CHILD | WS_VISIBLE |
        WS_BORDER | WS_VSCROLL |
        ES_MULTILINE | ES_AUTOVSCROLL |
        ES_READONLY,
        x, y, w, h,
        parent, NULL,
        GetModuleHandleA(NULL), NULL
    );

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
            ShowWindow(pages[i], i == page ? SW_SHOW : SW_HIDE);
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

        item += entry.launched ?
            to_string(entry.pcb.pid) : "Not started";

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
                "Unsupported file skipped: " + path + "\r\n"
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

    appendOutput(
        hProgramOutput,
        "\r\nFiles added: " + to_string(added) + "\r\n"
    );

    setStatus(to_string(added) + " file(s) added.");
}

// =====================================================
// COMPILE PROGRAM
// =====================================================

bool compileProgram(ProgramEntry& entry)
{
    if (entry.launched && !entry.terminated)
        return false;

    string ext = getExtension(entry.sourcePath);

    if (ext != ".cpp" && ext != ".cc" &&
        ext != ".cxx" && ext != ".c")
        return false;

    size_t dot = entry.sourcePath.find_last_of('.');

    entry.executablePath =
        entry.sourcePath.substr(0, dot) + "_OS.exe";

    string command =
        "g++ \"" + entry.sourcePath +
        "\" -o \"" + entry.executablePath + "\"";

    appendOutput(
        hProgramOutput,
        "\r\nCompiling: " +
        getFileName(entry.sourcePath) + "\r\n"
    );

    int result = system(command.c_str());

    if (result == 0)
    {
        entry.compiled = true;

        appendOutput(
            hProgramOutput,
            "Compilation successful.\r\n"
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
    if (selectedIndex < 0 ||
        selectedIndex >= (int)programs.size())
    {
        setStatus("Select a program first.");
        return false;
    }

    bool result = compileProgram(programs[selectedIndex]);

    setStatus(
        result ? "Compilation successful." :
                 "Compilation failed."
    );

    return result;
}

// =====================================================
// RUN SELECTED PROGRAM
// =====================================================

bool launchSelectedProgram()
{
    if (selectedIndex < 0 ||
        selectedIndex >= (int)programs.size())
    {
        setStatus("Select a program first.");
        return false;
    }

    ProgramEntry& entry = programs[selectedIndex];

    if (entry.launched && !entry.terminated)
    {
        setStatus("This process is already running.");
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

    entry.pcb.pid = (int)pi.dwProcessId;
    entry.pcb.ppid = (int)GetCurrentProcessId();

    entry.pcb.isRealProcess = true;
    entry.pcb.processName = getFileName(entry.sourcePath);
    entry.pcb.executablePath = entry.executablePath;
    entry.pcb.state = "Running";

    appendOutput(
        hProgramOutput,
        "\r\nPROCESS STARTED\r\n"
        "Program: " + entry.pcb.processName + "\r\n"
        "Windows PID: " + to_string(entry.pcb.pid) + "\r\n"
    );

    refreshProgramList();
    refreshPCB();

    setStatus("Process started. PID: " + to_string(entry.pcb.pid));

    return true;
}

// =====================================================
// MONITOR RUNNING PROCESSES
// =====================================================

void monitorProcesses()
{
    bool changed = false;

    for (auto& entry : programs)
    {
        if (!entry.launched || entry.terminated)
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
    }
}

// =====================================================
// REMOVE AND CLEAR PROGRAMS
// =====================================================

void removeSelectedFile()
{
    if (selectedIndex < 0 ||
        selectedIndex >= (int)programs.size())
    {
        setStatus("Select a program first.");
        return;
    }

    ProgramEntry& entry = programs[selectedIndex];

    if (entry.launched && !entry.terminated)
    {
        setStatus("Wait until the process terminates.");
        return;
    }

    programs.erase(programs.begin() + selectedIndex);

    selectedIndex = programs.empty() ? -1 : 0;

    refreshProgramList();
    refreshPCB();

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

    programs.clear();
    selectedIndex = -1;

    refreshProgramList();
    refreshPCB();

    setStatus("Program list cleared.");
}

// =====================================================
// CPU BURST TIME MEASUREMENT
// =====================================================

bool measureProgramBurst(ProgramEntry& entry)
{
    if (entry.launched && !entry.terminated)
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

    // Profiling timeout: 10 seconds
    DWORD waitResult = WaitForSingleObject(
        pi.hProcess,
        10000
    );

    if (waitResult != WAIT_OBJECT_0)
    {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 2000);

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

        // Integer milliseconds for the scheduling simulation.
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

            appendOutput(
                hScheduleOutput,
                "CPU Time: " +
                to_string(entry.measuredCPUms) +
                " ms | Burst Time: " +
                to_string(entry.pcb.burstTime) +
                " ms\r\n\r\n"
            );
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

        // Same arrival time for a direct comparison.
        p.arrivalTime = 0;
        p.remainingTime = p.burstTime;

        schedulingProcesses.push_back(p);
    }

    if (schedulingProcesses.empty())
    {
        writeOutput(
            hScheduleOutput,
            "No measured Burst Times found.\r\n\r\n"
            "Go to this page and click Measure Burst Times first."
        );

        setStatus("Measure Burst Times first.");
        return;
    }

    string report = generateSchedulingReport(
        schedulingProcesses,
        algorithm,
        quantum
    );

    writeOutput(hScheduleOutput, report);

    setStatus(algorithm + " simulation completed.");
}

// =====================================================
// PCB DISPLAY
// =====================================================

void refreshPCB()
{
    if (!hPCBOutput)
        return;

    if (selectedIndex < 0 ||
        selectedIndex >= (int)programs.size())
    {
        writeOutput(hPCBOutput, "No program selected.\r\n");
        return;
    }

    ProgramEntry& entry = programs[selectedIndex];
    PCB& p = entry.pcb;

    stringstream s;

    s << "PROCESS CONTROL BLOCK\r\n";
    s << "============================================\r\n\r\n";

    s << "IDENTIFICATION\r\n";
    s << "Process Name: " << p.processName << "\r\n";
    s << "Source File: " << entry.sourcePath << "\r\n";
    s << "Executable: " << entry.executablePath << "\r\n";
    s << "PID: " << p.pid << "\r\n";
    s << "PPID: " << p.ppid << "\r\n";

    s << "\r\nPROCESS STATUS\r\n";
    s << "State: " << p.state << "\r\n";
    s << "Priority: " << p.priority << "\r\n";

    s << "Process Type: "
      << (p.isRealProcess ?
          "Actual Windows Process" :
          "Not launched")
      << "\r\n";

    s << "\r\nCPU INFORMATION\r\n";

    if (p.registersAvailable)
    {
        s << "AX: " << p.ax << "\r\n";
        s << "BX: " << p.bx << "\r\n";
        s << "CX: " << p.cx << "\r\n";
        s << "DX: " << p.dx << "\r\n";
    }
    else
    {
        s << "Registers: Not available from Windows API\r\n";
    }

    s << "Program Counter: ";

    if (p.programCounter)
        s << "0x" << hex << p.programCounter << dec;
    else
        s << "Not available";

    s << "\r\n";

    s << "\r\nMEMORY INFORMATION\r\n";

    if (entry.launched && !entry.terminated &&
        entry.processInfo.hProcess)
    {
        PROCESS_MEMORY_COUNTERS memoryInfo = {};
        memoryInfo.cb = sizeof(memoryInfo);

        if (GetProcessMemoryInfo(
            entry.processInfo.hProcess,
            &memoryInfo,
            sizeof(memoryInfo)))
        {
            s << "Working Set: "
              << memoryInfo.WorkingSetSize
              << " bytes\r\n";

            s << "Page File Usage: "
              << memoryInfo.PagefileUsage
              << " bytes\r\n";
        }
    }
    else
    {
        s << "Memory: Process not currently running\r\n";
    }

    s << "\r\nSTACK INFORMATION\r\n";

    if (p.stackAddressAvailable)
    {
        s << "Stack Pointer: 0x"
          << hex << p.stackPointer << dec << "\r\n";

        s << "Frame Pointer: 0x"
          << hex << p.framePointer << dec << "\r\n";
    }
    else
    {
        s << "Stack addresses: Not available\r\n";
    }

    s << "\r\nSCHEDULING INFORMATION\r\n";
    s << "Arrival Time: " << p.arrivalTime << "\r\n";
    s << "Measured CPU Time: " << entry.measuredCPUms << " ms\r\n";
    s << "Burst Time: " << p.burstTime << " ms\r\n";
    s << "Remaining Time: " << p.remainingTime << "\r\n";
    s << "Completion Time: " << p.completionTime << "\r\n";
    s << "Waiting Time: " << p.waitingTime << "\r\n";
    s << "Turnaround Time: " << p.turnaroundTime << "\r\n";

    s << "\r\nNOTE\r\n";
    s << "Windows does not expose its complete internal PCB, ";
    s << "registers or kernel stack through ordinary process APIs.\r\n";

    writeOutput(hPCBOutput, s.str());
}

// =====================================================
// STACK MODULE
// =====================================================

void refreshStack()
{
    captureOutput(hStackOutput, []()
    {
        cout << "STACK VISUALIZATION\n";
        cout << "====================================\n\n";

        cout << "Frames currently tracked: "
             << getStackSize() << "\n\n";

        showStack();

        cout << "\nNote: These are simulator-managed frames, ";
        cout << "not actual Windows process stack frames.\n";
    });
}

// =====================================================
// MEMORY MODULE
// =====================================================

void refreshMemory()
{
    captureOutput(hMemoryOutput, []()
    {
        cout << "MEMORY MANAGER\n";
        cout << "====================================\n\n";

        showMemory();

        cout << "\nMEMORY SUMMARY\n";
        cout << "Total: " << getTotalMemory() << " bytes\n";
        cout << "Used: " << getUsedMemory() << " bytes\n";
        cout << "Free: " << getFreeMemory() << " bytes\n";

        cout << "\nNote: Simulator-managed memory blocks ";
        cout << "are educational records, not the selected ";
        cout << "Windows process's complete memory map.\n";
    });
}

// =====================================================
// I/O MODULE
// =====================================================

void refreshIO()
{
    captureOutput(hIOOutput, []()
    {
        cout << "I/O MANAGEMENT\n";
        cout << "====================================\n\n";

        showIOQueue();

        cout << "\nTotal tracked requests: "
             << getIORequests().size() << "\n";

        cout << "Pending requests: "
             << getIOQueueSize() << "\n";

        cout << "\nNote: These are educational I/O requests, ";
        cout << "not captured hardware I/O events.\n";
    });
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
        "Burst Time is estimated from measured CPU execution time.\r\n"
        "Windows controls actual CPU scheduling.\r\n"
    );
}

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

    // ---------------- DASHBOARD ----------------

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
        "Select Programs",
        BTN_PROGRAM,
        30, 170, 190, 50
    );

    hDashboardInfo = makeOutput(
        pages[0],
        30, 250, 760, 300
    );

    // ---------------- PROGRAM MANAGER ----------------

    makeLabel(
        pages[1],
        "PROGRAM MANAGER",
        30, 25, 600, 35
    );

    makeButton(pages[1], "Add Files",
        BTN_SELECT, 30, 85, 120, 40);

    makeButton(pages[1], "Remove",
        BTN_REMOVE, 165, 85, 120, 40);

    makeButton(pages[1], "Clear All",
        BTN_CLEAR, 300, 85, 120, 40);

    makeButton(pages[1], "Compile",
        BTN_COMPILE, 435, 85, 120, 40);

    makeButton(pages[1], "Run Selected",
        BTN_RUN, 570, 85, 150, 40);

    makeLabel(
        pages[1],
        "SELECTED PROGRAMS",
        30, 150, 400, 25
    );

    hFileList = CreateWindowA(
        "LISTBOX",
        "",
        WS_CHILD | WS_VISIBLE |
        WS_BORDER | WS_VSCROLL |
        LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
        30, 185, 760, 180,
        pages[1],
        (HMENU)700,
        GetModuleHandleA(NULL),
        NULL
    );

    setFont(hFileList);

    makeLabel(
        pages[1],
        "PROGRAM ACTIVITY",
        30, 390, 400, 25
    );

    hProgramOutput = makeOutput(
        pages[1],
        30, 420, 760, 170
    );

    // ---------------- PCB ----------------

    makeLabel(
        pages[2],
        "PROCESS CONTROL BLOCK",
        30, 25, 600, 35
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

    // ---------------- SCHEDULING ----------------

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

    SendMessageA(
        hAlgorithmCombo,
        CB_SETCURSEL,
        0,
        0
    );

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

    // ---------------- STACK ----------------

    makeLabel(
        pages[4],
        "STACK VISUALIZER",
        30, 25, 600, 35
    );

    makeButton(
        pages[4],
        "PUSH FRAME",
        BTN_PUSH,
        30, 80, 130, 40
    );

    makeButton(
        pages[4],
        "POP FRAME",
        BTN_POP,
        175, 80, 130, 40
    );

    makeButton(
        pages[4],
        "RESET STACK",
        BTN_RESET,
        320, 80, 130, 40
    );

    hStackOutput = makeOutput(
        pages[4],
        30, 150, 760, 420
    );

    // ---------------- MEMORY ----------------

    makeLabel(
        pages[5],
        "MEMORY MANAGER",
        30, 25, 600, 35
    );

    makeButton(
        pages[5],
        "Allocate Heap",
        BTN_HEAP,
        30, 80, 140, 40
    );

    makeButton(
        pages[5],
        "Release Heap",
        BTN_RELEASE,
        185, 80, 140, 40
    );

    hMemoryOutput = makeOutput(
        pages[5],
        30, 150, 760, 420
    );

    // ---------------- I/O ----------------

    makeLabel(
        pages[6],
        "I/O AND INTERRUPTS",
        30, 25, 600, 35
    );

    makeButton(
        pages[6],
        "Request I/O",
        BTN_IOREQUEST,
        30, 80, 140, 40
    );

    makeButton(
        pages[6],
        "Complete I/O",
        BTN_IOCOMPLETE,
        185, 80, 140, 40
    );

    makeButton(
        pages[6],
        "Interrupt",
        BTN_INTERRUPT,
        340, 80, 140, 40
    );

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

            // Navigation buttons
            if (id >= BTN_DASH && id <= BTN_IO)
            {
                showPage(id - BTN_DASH);
                return 0;
            }

            // Program list selection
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
                    break;

                case BTN_MEASURE_BURST:
                    measureAllBurstTimes();
                    break;

                case BTN_RUN_SCHED:
                    runSelectedScheduling();
                    break;

                case BTN_PUSH:
                    pushFrame("Demo Function");
                    refreshStack();
                    break;

                case BTN_POP:
                    popFrame();
                    refreshStack();
                    break;

                case BTN_RESET:
                    clearStack();
                    refreshStack();
                    break;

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

                    if (selectedIndex >= 0 &&
                        selectedIndex < (int)programs.size())
                    {
                        pid = programs[selectedIndex].pcb.pid;
                    }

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
                if (entry.processInfo.hThread)
                    CloseHandle(entry.processInfo.hThread);

                if (entry.processInfo.hProcess)
                    CloseHandle(entry.processInfo.hProcess);
            }

            clearMemory();

            if (hFont)
                DeleteObject(hFont);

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
