
#include <windows.h>
#include <commdlg.h>
#include <iostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>

#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "stack.h"
#include "io.h"

using namespace std;

void executeProcess(PCB &p);

HWND pages[7];
HWND hStatus, hProgram, hDashboardProgram;
HWND hPCB, hStackFrames[8];
HWND hSchedOutput, hMemoryOutput;
HWND hIOOutput, hCompileOutput;

HFONT hFont;

string selectedFile;
string compiledExe;
PCB currentProcess;
vector<string> visualStack;

#define PAGE_DASHBOARD 0
#define PAGE_PROGRAM   1
#define PAGE_PCB       2
#define PAGE_SCHED     3
#define PAGE_STACK     4
#define PAGE_MEMORY    5
#define PAGE_IO        6

#define NAV_DASH       501
#define NAV_PROGRAM    502
#define NAV_PCB        503
#define NAV_SCHED      504
#define NAV_STACK      505
#define NAV_MEMORY     506
#define NAV_IO         507

#define BTN_SELECT     601
#define BTN_COMPILE    602
#define BTN_RUN        603
#define BTN_FCFS       610
#define BTN_SJF        611
#define BTN_SRTF       612
#define BTN_PRIORITY   613
#define BTN_RR         614
#define BTN_STEP       620
#define BTN_PUSH       630
#define BTN_POP        631
#define BTN_STACKRESET 632
#define BTN_HEAP       640
#define BTN_RELEASE    641
#define BTN_IOREQUEST  650
#define BTN_IOCOMPLETE 651
#define BTN_INTERRUPT  652
#define BTN_REFRESHPCB 660

// STATUS
void setStatus(const char* message)
{
    if (hStatus)
        SetWindowTextA(hStatus, message);
}

// UI HELPERS
void setFont(HWND control)
{
    SendMessageA(control, WM_SETFONT, (WPARAM)hFont, TRUE);
}

HWND makeLabel(HWND parent, const char* text,
               int x, int y, int w, int h)
{
    HWND control = CreateWindowA(
        "STATIC", text, WS_CHILD | WS_VISIBLE,
        x, y, w, h, parent, NULL,
        GetModuleHandleA(NULL), NULL
    );
    setFont(control);
    return control;
}

HWND makeButton(HWND parent, const char* text, int id,
                int x, int y, int w, int h)
{
    HWND control = CreateWindowA(
        "BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        x, y, w, h, parent, (HMENU)(INT_PTR)id,
        GetModuleHandleA(NULL), NULL
    );
    setFont(control);
    return control;
}

HWND makeOutput(HWND parent, int x, int y, int w, int h)
{
    HWND control = CreateWindowA(
        "EDIT", "",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL |
        ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
        x, y, w, h, parent, NULL,
        GetModuleHandleA(NULL), NULL
    );
    setFont(control);
    return control;
}

void appendOutput(HWND output, const string& text)
{
    int length = GetWindowTextLengthA(output);
    SendMessageA(output, EM_SETSEL, length, length);
    SendMessageA(output, EM_REPLACESEL, FALSE, (LPARAM)text.c_str());
    SendMessageA(output, EM_SCROLLCARET, 0, 0);
}

template <typename Function>
void captureOutput(HWND output, Function function)
{
    ostringstream buffer;
    streambuf* oldBuffer = cout.rdbuf(buffer.rdbuf());
    function();
    cout.rdbuf(oldBuffer);
    appendOutput(output, buffer.str());
}

void showPage(int page)
{
    for (int i = 0; i < 7; i++)
        ShowWindow(pages[i], i == page ? SW_SHOW : SW_HIDE);

    const char* names[] = {
        "Dashboard", "Program Manager", "Process & PCB",
        "CPU Scheduling", "Stack Visualizer",
        "Memory Manager", "I/O & Interrupts"
    };
    setStatus(names[page]);
}

// FILE SELECTION
void selectProgram(HWND hwnd)
{
    char fileName[MAX_PATH] = "";

    OPENFILENAMEA ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter =
        "All Files (*.*)\0*.*\0"
        "C++ Files (*.cpp;*.cc;*.cxx)\0*.cpp;*.cc;*.cxx\0"
        "C Files (*.c)\0*.c\0"
        "Text Files (*.txt)\0*.txt\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST |
                OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn))
    {
        selectedFile = fileName;
        compiledExe.clear();

        SetWindowTextA(hProgram, selectedFile.c_str());
        SetWindowTextA(hDashboardProgram, selectedFile.c_str());

        appendOutput(hCompileOutput,
            "\r\nSelected file:\r\n" + selectedFile + "\r\n");

        setStatus("File selected successfully.");
    }
    else
    {
        if (CommDlgExtendedError() != 0)
            setStatus("File dialog error.");
        else
            setStatus("File selection cancelled.");
    }
}

bool isCppFile()
{
    size_t dot = selectedFile.find_last_of('.');
    if (dot == string::npos) return false;

    string ext = selectedFile.substr(dot);
    transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    return ext == ".cpp" || ext == ".cc" ||
           ext == ".cxx" || ext == ".c";
}

void compileProgram()
{
    if (selectedFile.empty())
    {
        setStatus("Select a file first.");
        return;
    }

    if (!isCppFile())
    {
        appendOutput(hCompileOutput,
            "\r\nSelected file is not C/C++ source code.\r\n");
        setStatus("Only C/C++ files can be compiled.");
        return;
    }

    size_t dot = selectedFile.find_last_of('.');
    compiledExe = selectedFile.substr(0, dot) + ".exe";

    string command = "g++ \"" + selectedFile +
                     "\" -o \"" + compiledExe + "\"";

    appendOutput(hCompileOutput, "\r\nCompiling...\r\n");

    int result = system(command.c_str());

    if (result == 0)
    {
        appendOutput(hCompileOutput, "Compilation successful!\r\n");
        appendOutput(hCompileOutput, "Executable: " + compiledExe + "\r\n");
        setStatus("Compilation successful.");
    }
    else
    {
        appendOutput(hCompileOutput, "Compilation failed.\r\n");
        setStatus("Compilation failed.");
    }
}

void runProgram()
{
    if (compiledExe.empty())
    {
        setStatus("Compile a C++ program first.");
        return;
    }

    string command = "cmd.exe /c start \"OS Program\" \"" +
                     compiledExe + "\"";

    int result = system(command.c_str());
    setStatus(result == 0 ?
        "Program launched successfully." :
        "Unable to launch program.");
}

// PCB
void refreshPCB()
{
    stringstream s;

    s << "PROCESS CONTROL BLOCK\n\n";
    s << "PID: " << currentProcess.pid << "\n";
    s << "PPID: " << currentProcess.ppid << "\n";
    s << "Name: " << currentProcess.processName << "\n";
    s << "State: " << currentProcess.state << "\n";
    s << "Priority: " << currentProcess.priority << "\n";

    s << "\nCPU REGISTERS\n";
    s << "AX: " << currentProcess.ax << "\n";
    s << "BX: " << currentProcess.bx << "\n";
    s << "CX: " << currentProcess.cx << "\n";
    s << "DX: " << currentProcess.dx << "\n";

    s << "\nMEMORY\n";
    s << "Memory Size: " << currentProcess.memorySize << " bytes\n";
    s << "Stack Pointer: 0x" << hex
      << currentProcess.stackPointer << dec << "\n";

    s << "\nSCHEDULING\n";
    s << "Arrival: " << currentProcess.arrivalTime << "\n";
    s << "Burst: " << currentProcess.burstTime << "\n";
    s << "Remaining: " << currentProcess.remainingTime << "\n";
    s << "Completion: " << currentProcess.completionTime << "\n";
    s << "Waiting: " << currentProcess.waitingTime << "\n";
    s << "Turnaround: " << currentProcess.turnaroundTime << "\n";
    s << "Response: " << currentProcess.responseTime << "\n";

    SetWindowTextA(hPCB, s.str().c_str());
}

void cpuStep()
{
    captureOutput(hSchedOutput, []()
    {
        cout << "\n===== CPU STEP =====\n";
        executeProcess(currentProcess);
        showPCB(currentProcess);
    });
    refreshPCB();
}

// SCHEDULING
void loadSampleProcesses()
{
    PCB a = createProcess();
    a.pid = 1001; a.processName = "Process A";
    a.arrivalTime = 0; a.burstTime = 7;
    a.remainingTime = 7; a.priority = 3;

    PCB b = createProcess();
    b.pid = 1002; b.processName = "Process B";
    b.arrivalTime = 0; b.burstTime = 4;
    b.remainingTime = 4; b.priority = 1;

    PCB c = createProcess();
    c.pid = 1003; c.processName = "Process C";
    c.arrivalTime = 0; c.burstTime = 2;
    c.remainingTime = 2; c.priority = 2;

    addToReadyQueue(a);
    addToReadyQueue(b);
    addToReadyQueue(c);
}

void runAlgorithm(int algorithm)
{
    captureOutput(hSchedOutput, [algorithm]()
    {
        cout << "\n===== SCHEDULING SIMULATION =====\n";
        loadSampleProcesses();

        switch (algorithm)
        {
            case BTN_FCFS: runFCFS(); break;
            case BTN_SJF: runSJF(); break;
            case BTN_SRTF: runSRTF(); break;
            case BTN_PRIORITY: runPriority(); break;
            case BTN_RR: runRoundRobin(2); break;
        }
    });
    setStatus("Scheduling simulation completed.");
}

// STACK
void updateStackVisual()
{
    for (int i = 0; i < 8; i++)
    {
        if (i < (int)visualStack.size())
        {
            string text = "FRAME " + to_string(i + 1) +
                          " | " + visualStack[i];
            SetWindowTextA(hStackFrames[i], text.c_str());
            ShowWindow(hStackFrames[i], SW_SHOW);
        }
        else
        {
            SetWindowTextA(hStackFrames[i], "");
            ShowWindow(hStackFrames[i], SW_HIDE);
        }
    }
}

void pushStack()
{
    if (visualStack.size() >= 8) return;

    string name = "function_" + to_string(visualStack.size() + 1);
    visualStack.push_back(name);
    pushFrame(name.c_str());
    updateStackVisual();
}

void popStack()
{
    if (visualStack.empty()) return;

    visualStack.pop_back();
    popFrame();
    updateStackVisual();
}

void resetStack()
{
    while (!visualStack.empty())
    {
        popFrame();
        visualStack.pop_back();
    }
    updateStackVisual();
}


// PAGE WINDOW PROCEDURE
// Forwards button clicks from each page to the main window.
LRESULT CALLBACK PageProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
        case WM_COMMAND:
            SendMessageA(GetParent(hwnd), WM_COMMAND, wParam, lParam);
            return 0;

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
            return SendMessageA(GetParent(hwnd), message, wParam, lParam);
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

// CREATE PAGES
void createPages(HWND hwnd)
{
    for (int i = 0; i < 7; i++)
        pages[i] = CreateWindowA("OSSimulatorPage", "", WS_CHILD | WS_VISIBLE,
            210, 0, 870, 680, hwnd, NULL, GetModuleHandleA(NULL), NULL);

    // DASHBOARD
    makeLabel(pages[0], "OPERATING SYSTEM SIMULATOR", 35, 35, 650, 40);
    makeLabel(pages[0], "SELECT A PROGRAM FROM THIS PC", 35, 140, 500, 30);
    makeButton(pages[0], "SELECT FILE FROM THIS PC",
               BTN_SELECT, 35, 180, 240, 50);

    hDashboardProgram = makeLabel(
        pages[0], "No file selected", 35, 245, 780, 40);

    makeButton(pages[0], "Program Manager", NAV_PROGRAM, 35, 320, 200, 55);
    makeButton(pages[0], "Process & PCB", NAV_PCB, 255, 320, 200, 55);
    makeButton(pages[0], "CPU Scheduling", NAV_SCHED, 475, 320, 200, 55);
    makeButton(pages[0], "Stack Visualizer", NAV_STACK, 35, 400, 200, 55);
    makeButton(pages[0], "Memory Manager", NAV_MEMORY, 255, 400, 200, 55);
    makeButton(pages[0], "I/O & Interrupts", NAV_IO, 475, 400, 200, 55);

    // PROGRAM
    makeLabel(pages[1], "PROGRAM MANAGER", 30, 25, 600, 35);
    makeLabel(pages[1], "Selected file:", 30, 90, 250, 25);
    hProgram = makeLabel(pages[1], "No file selected", 30, 125, 780, 40);
    makeButton(pages[1], "Select File", BTN_SELECT, 30, 190, 140, 45);
    makeButton(pages[1], "Compile", BTN_COMPILE, 185, 190, 130, 45);
    makeButton(pages[1], "Run Program", BTN_RUN, 330, 190, 140, 45);
    makeLabel(pages[1], "PROGRAM OUTPUT", 30, 275, 350, 25);
    hCompileOutput = makeOutput(pages[1], 30, 310, 780, 270);

    // PCB
    makeLabel(pages[2], "PROCESS CONTROL BLOCK", 30, 25, 600, 35);
    makeButton(pages[2], "CPU Step", BTN_STEP, 30, 105, 130, 40);
    makeButton(pages[2], "Refresh PCB", BTN_REFRESHPCB, 175, 105, 140, 40);
    hPCB = makeOutput(pages[2], 30, 170, 780, 420);

    // SCHEDULING
    makeLabel(pages[3], "CPU SCHEDULING", 30, 25, 600, 35);
    makeButton(pages[3], "FCFS", BTN_FCFS, 30, 115, 110, 40);
    makeButton(pages[3], "SJF", BTN_SJF, 150, 115, 110, 40);
    makeButton(pages[3], "SRTF", BTN_SRTF, 270, 115, 110, 40);
    makeButton(pages[3], "Priority", BTN_PRIORITY, 390, 115, 110, 40);
    makeButton(pages[3], "Round Robin", BTN_RR, 510, 115, 140, 40);
    makeLabel(pages[3], "SCHEDULING RESULTS", 30, 185, 400, 25);
    hSchedOutput = makeOutput(pages[3], 30, 220, 780, 370);

    // STACK
    makeLabel(pages[4], "STACK VISUALIZER", 30, 25, 600, 35);
    makeButton(pages[4], "PUSH FRAME", BTN_PUSH, 30, 115, 140, 45);
    makeButton(pages[4], "POP FRAME", BTN_POP, 185, 115, 140, 45);
    makeButton(pages[4], "RESET STACK", BTN_STACKRESET, 340, 115, 140, 45);
    makeLabel(pages[4], "ACTIVE STACK FRAMES", 30, 190, 400, 25);

    for (int i = 0; i < 8; i++)
    {
        hStackFrames[i] = CreateWindowA("STATIC", "",
            WS_CHILD | WS_VISIBLE | SS_CENTER,
            40, 230 + i * 45, 400, 40,
            pages[4], NULL, GetModuleHandleA(NULL), NULL);
        setFont(hStackFrames[i]);
        ShowWindow(hStackFrames[i], SW_HIDE);
    }

    makeLabel(pages[4], "TOP OF STACK", 480, 230, 250, 30);

    // MEMORY
    makeLabel(pages[5], "MEMORY MANAGER", 30, 25, 600, 35);
    makeButton(pages[5], "Allocate Heap", BTN_HEAP, 30, 120, 150, 45);
    makeButton(pages[5], "Release Heap", BTN_RELEASE, 195, 120, 150, 45);
    hMemoryOutput = makeOutput(pages[5], 30, 200, 780, 380);

    // I/O
    makeLabel(pages[6], "I/O AND INTERRUPTS", 30, 25, 700, 35);
    makeButton(pages[6], "Request Keyboard I/O", BTN_IOREQUEST, 30, 120, 190, 45);
    makeButton(pages[6], "Complete I/O", BTN_IOCOMPLETE, 235, 120, 150, 45);
    makeButton(pages[6], "Handle Interrupt", BTN_INTERRUPT, 400, 120, 160, 45);
    hIOOutput = makeOutput(pages[6], 30, 210, 780, 370);
}

// MAIN WINDOW
LRESULT CALLBACK WindowProcedure(
    HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
        case WM_CREATE:
        {
            hFont = CreateFontA(17, 0, 0, 0, FW_NORMAL,
                FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");

            makeLabel(hwnd, "OS SIMULATOR", 20, 20, 175, 40);

            const char* names[] = {
                "Dashboard", "Program Manager", "Process & PCB",
                "CPU Scheduling", "Stack Visualizer",
                "Memory Manager", "I/O & Interrupts"
            };

            int ids[] = {
                NAV_DASH, NAV_PROGRAM, NAV_PCB,
                NAV_SCHED, NAV_STACK, NAV_MEMORY, NAV_IO
            };

            for (int i = 0; i < 7; i++)
                makeButton(hwnd, names[i], ids[i],
                    15, 95 + i * 65, 180, 48);

            hStatus = makeLabel(hwnd, "Dashboard", 15, 620, 180, 30);

            createPages(hwnd);
            currentProcess = createProcess();
            refreshPCB();
            showPage(PAGE_DASHBOARD);
            return 0;
        }

        case WM_COMMAND:
        {
            int id = LOWORD(wParam);

            if (id >= NAV_DASH && id <= NAV_IO)
            {
                showPage(id - NAV_DASH);
                return 0;
            }

            switch (id)
            {
                case BTN_SELECT: selectProgram(hwnd); break;
                case BTN_COMPILE: compileProgram(); break;
                case BTN_RUN: runProgram(); break;
                case BTN_STEP:
                    captureOutput(hSchedOutput, []()
                    {
                        executeProcess(currentProcess);
                        showPCB(currentProcess);
                    });
                    refreshPCB();
                    break;

                case BTN_REFRESHPCB: refreshPCB(); break;

                case BTN_FCFS:
                case BTN_SJF:
                case BTN_SRTF:
                case BTN_PRIORITY:
                case BTN_RR:
                    runAlgorithm(id);
                    break;

                case BTN_PUSH: pushStack(); break;
                case BTN_POP: popStack(); break;
                case BTN_STACKRESET: resetStack(); break;

                case BTN_HEAP:
                    captureOutput(hMemoryOutput, []()
                    {
                        showMemory();
                        allocateHeap(5);
                        showMemory();
                    });
                    break;

                case BTN_RELEASE:
                    captureOutput(hMemoryOutput, []()
                    {
                        releaseHeap();
                        showMemory();
                    });
                    break;

                case BTN_IOREQUEST:
                    captureOutput(hIOOutput, []()
                    {
                        requestIO(1001, "Keyboard");
                        showIOQueue();
                    });
                    break;

                case BTN_IOCOMPLETE:
                    captureOutput(hIOOutput, []()
                    {
                        completeIO();
                        showIOQueue();
                    });
                    break;

                case BTN_INTERRUPT:
                    captureOutput(hIOOutput, []()
                    {
                        handleInterrupt(1);
                    });
                    break;
            }
            return 0;
        }

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(225, 232, 245));
            SetBkColor(hdc, RGB(24, 34, 52));

            static HBRUSH brush =
                CreateSolidBrush(RGB(24, 34, 52));

            return (LRESULT)brush;
        }

        case WM_DESTROY:
            if (hFont) DeleteObject(hFont);
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE,
                   LPSTR, int nCmdShow)
{
    WNDCLASSA wc = {};
    wc.hInstance = hInstance;
    wc.lpszClassName = "OSSimulatorWindow";
    wc.lpfnWndProc = WindowProcedure;
    wc.hbrBackground = CreateSolidBrush(RGB(24, 34, 52));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    RegisterClassA(&wc);

    // Register a page class that forwards child-button clicks to the main window.
    WNDCLASSA pageClass = {};
    pageClass.hInstance = hInstance;
    pageClass.lpszClassName = "OSSimulatorPage";
    pageClass.lpfnWndProc = PageProcedure;
    pageClass.hbrBackground = CreateSolidBrush(RGB(24, 34, 52));
    pageClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&pageClass);

    HWND hwnd = CreateWindowA(
        "OSSimulatorWindow",
        "OS Simulator | Process Management System",
        WS_OVERLAPPEDWINDOW,
        100, 50, 1100, 730,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) return 0;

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