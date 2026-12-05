
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "process.h"

#include <vector>
#include <string>

// SCHEDULING RESULT
struct SchedulingResult
{
    int pid = 0;
    string processName;

    int startTime = 0;
    int completionTime = 0;
    int burstTime = 0;
    int waitingTime = 0;
    int turnaroundTime = 0;
    int responseTime = 0;
};

// GANTT CHART ENTRY
struct GanttEntry
{
    int pid = 0;
    string processName;

    int startTime = 0;
    int endTime = 0;
};

// PROCESS QUEUES
void addToReadyQueue(PCB p);
void addToWaitingQueue(PCB p);
void addToTerminatedQueue(PCB p);

void showQueues();

vector<PCB> getReadyQueue();
vector<PCB> getWaitingQueue();
vector<PCB> getTerminatedQueue();

void clearQueues();
void resetScheduler();

// PROCESS MANAGEMENT
void addProcess(PCB p);
int getProcessCount();

// SCHEDULING ALGORITHMS
void runFCFS();
void runSJF();
void runSRTF();
void runRoundRobin(int quantum);
void runPriority();

// GUI-COMPATIBLE REPORT
string generateSchedulingReport(
    vector<PCB> processes,
    const string& algorithm,
    int quantum
);

// ADVANCED SCHEDULING
vector<SchedulingResult> getSchedulingResults();
vector<GanttEntry> getGanttChart();

void clearSchedulingResults();

// ALGORITHM INFORMATION
vector<string> getAvailableAlgorithms();

// SCHEDULING METRICS
double getAverageWaitingTime();
double getAverageTurnaroundTime();
double getAverageResponseTime();

#endif
