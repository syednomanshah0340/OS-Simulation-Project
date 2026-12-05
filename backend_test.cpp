#include <iostream>

#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "stack.h"
#include "io.h"

using namespace std;

// Load fresh processes for every scheduling test
void loadProcesses(bool staggered = false)
{
    PCB p1 = createProcess();

    p1.pid = 1001;
    p1.processName = "Process A";
    p1.arrivalTime = 0;
    p1.burstTime = 7;
    p1.remainingTime = 7;
    p1.priority = 3;

    PCB p2 = createProcess();

    p2.pid = 1002;
    p2.processName = "Process B";
    p2.arrivalTime = staggered ? 2 : 0;
    p2.burstTime = 4;
    p2.remainingTime = 4;
    p2.priority = 1;

    PCB p3 = createProcess();

    p3.pid = 1003;
    p3.processName = "Process C";
    p3.arrivalTime = staggered ? 1 : 0;
    p3.burstTime = 2;
    p3.remainingTime = 2;
    p3.priority = 2;

    addToReadyQueue(p1);
    addToReadyQueue(p2);
    addToReadyQueue(p3);
}

int main()
{
    cout << "\n========================================\n";
    cout << "       OS SIMULATOR BACKEND TEST\n";
    cout << "========================================\n";

    // FCFS
    cout << "\n\n========== TEST 1: FCFS ==========\n";
    loadProcesses();
    runFCFS();

    // SJF
    cout << "\n\n========== TEST 2: SJF ==========\n";
    loadProcesses();
    runSJF();

    // SRTF
    cout << "\n\n========== TEST 3: SRTF ==========\n";
    loadProcesses(true);
    runSRTF();

    // Priority
    cout << "\n\n========== TEST 4: PRIORITY ==========\n";
    loadProcesses();
    runPriority();

    // Round Robin
    cout << "\n\n========== TEST 5: ROUND ROBIN ==========\n";
    loadProcesses();
    runRoundRobin(2);

    // Memory
    cout << "\n\n========== TEST 6: MEMORY ==========\n";

    showMemory();

    allocateHeap(5);

    showMemory();

    releaseHeap();

    // Stack
    cout << "\n\n========== TEST 7: STACK ==========\n";

    pushFrame("main");
    pushFrame("calculate");
    pushFrame("add");

    popFrame();
    popFrame();
    popFrame();

    // I/O
    cout << "\n\n========== TEST 8: I/O ==========\n";

    requestIO(1001, "Keyboard");
    showIOQueue();
    completeIO();

    // Interrupts
    cout << "\n\n========== TEST 9: INTERRUPTS ==========\n";

    handleInterrupt(1);

    // Final queues
    showQueues();

    cout << "\n========================================\n";
    cout << "      ALL BACKEND TESTS COMPLETED\n";
    cout << "========================================\n";

    return 0;
}