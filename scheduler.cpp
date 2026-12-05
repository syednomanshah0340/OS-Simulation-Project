
#include <iostream>
#include <queue>
#include <deque>
#include <vector>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>

#include "process.h"
#include "scheduler.h"

using namespace std;

// =====================================================
// PROCESS QUEUES
// =====================================================

static queue<PCB> readyQueue;
static queue<PCB> waitingQueue;
static queue<PCB> terminatedQueue;

// Scheduling results
static vector<SchedulingResult> schedulingResults;
static vector<GanttEntry> ganttChart;

// =====================================================
// QUEUE OPERATIONS
// =====================================================

void addToReadyQueue(PCB p)
{
    p.state = "Ready";
    readyQueue.push(p);
}

void addToWaitingQueue(PCB p)
{
    p.state = "Waiting";
    waitingQueue.push(p);
}

void addToTerminatedQueue(PCB p)
{
    p.state = "Terminated";
    terminatedQueue.push(p);
}

void addProcess(PCB p)
{
    addToReadyQueue(p);
}

int getProcessCount()
{
    return static_cast<int>(readyQueue.size());
}

vector<PCB> getReadyQueue()
{
    queue<PCB> temp = readyQueue;
    vector<PCB> result;

    while (!temp.empty())
    {
        result.push_back(temp.front());
        temp.pop();
    }

    return result;
}

vector<PCB> getWaitingQueue()
{
    queue<PCB> temp = waitingQueue;
    vector<PCB> result;

    while (!temp.empty())
    {
        result.push_back(temp.front());
        temp.pop();
    }

    return result;
}

vector<PCB> getTerminatedQueue()
{
    queue<PCB> temp = terminatedQueue;
    vector<PCB> result;

    while (!temp.empty())
    {
        result.push_back(temp.front());
        temp.pop();
    }

    return result;
}

void clearQueues()
{
    while (!readyQueue.empty())
        readyQueue.pop();

    while (!waitingQueue.empty())
        waitingQueue.pop();

    while (!terminatedQueue.empty())
        terminatedQueue.pop();
}

void resetScheduler()
{
    clearQueues();
    clearSchedulingResults();
}

void showQueues()
{
    cout << "\n========== PROCESS QUEUES ==========\n";

    cout << "Ready Queue: "
         << readyQueue.size() << '\n';

    cout << "Waiting Queue: "
         << waitingQueue.size() << '\n';

    cout << "Terminated Queue: "
         << terminatedQueue.size() << '\n';

    cout << "====================================\n";
}

// =====================================================
// SCHEDULING DATA
// =====================================================

static void addSegment(
    int pid,
    const string& name,
    int start,
    int end)
{
    if (end <= start)
        return;

    if (!ganttChart.empty() &&
        ganttChart.back().pid == pid &&
        ganttChart.back().endTime == start)
    {
        ganttChart.back().endTime = end;
        return;
    }

    GanttEntry entry{};

    entry.pid = pid;
    entry.processName = name;
    entry.startTime = start;
    entry.endTime = end;

    ganttChart.push_back(entry);
}

static void initializeProcesses(vector<PCB>& processes)
{
    for (PCB& p : processes)
    {
        if (p.burstTime < 1)
            p.burstTime = 1;

        if (p.arrivalTime < 0)
            p.arrivalTime = 0;

        p.remainingTime = p.burstTime;
        p.completionTime = 0;
        p.waitingTime = 0;
        p.turnaroundTime = 0;
        p.responseTime = -1;
        p.responseRecorded = false;
        p.state = "Ready";
    }
}

static void finishProcess(PCB& p, int time)
{
    p.completionTime = time;

    p.turnaroundTime =
        p.completionTime - p.arrivalTime;

    p.waitingTime =
        p.turnaroundTime - p.burstTime;

    if (p.waitingTime < 0)
        p.waitingTime = 0;

    if (p.responseTime < 0)
        p.responseTime = 0;

    p.remainingTime = 0;
    p.responseRecorded = true;
    p.state = "Terminated";
}

// =====================================================
// NON-PREEMPTIVE SCHEDULING
// FCFS, SJF, PRIORITY
// =====================================================

static void runNonPreemptive(
    vector<PCB>& processes,
    const string& algorithm)
{
    int completed = 0;
    int n = static_cast<int>(processes.size());
    int time = 0;

    while (completed < n)
    {
        int selected = -1;

        for (int i = 0; i < n; i++)
        {
            PCB& p = processes[i];

            if (p.remainingTime <= 0 ||
                p.arrivalTime > time)
                continue;

            if (selected == -1)
            {
                selected = i;
                continue;
            }

            PCB& current = processes[selected];

            bool better = false;

            if (algorithm == "FCFS")
            {
                better =
                    p.arrivalTime < current.arrivalTime;
            }
            else if (algorithm == "SJF")
            {
                better =
                    p.burstTime < current.burstTime;
            }
            else if (algorithm == "Priority")
            {
                // Smaller number = higher priority
                better =
                    p.priority < current.priority;
            }

            if (better)
                selected = i;
        }

        // CPU is idle: jump to next arrival
        if (selected == -1)
        {
            int nextArrival = -1;

            for (const PCB& p : processes)
            {
                if (p.remainingTime > 0 &&
                    (nextArrival == -1 ||
                     p.arrivalTime < nextArrival))
                {
                    nextArrival = p.arrivalTime;
                }
            }

            if (nextArrival == -1)
                break;

            time = nextArrival;
            continue;
        }

        PCB& p = processes[selected];

        int start = time;

        if (p.responseTime == -1)
            p.responseTime = start - p.arrivalTime;

        p.state = "Running";

        time += p.remainingTime;

        addSegment(
            p.pid,
            p.processName,
            start,
            time
        );

        finishProcess(p, time);
        completed++;
    }
}

// =====================================================
// SHORTEST REMAINING TIME FIRST
// =====================================================

static void runSRTF(vector<PCB>& processes)
{
    int n = static_cast<int>(processes.size());
    int completed = 0;
    int time = 0;

    while (completed < n)
    {
        int selected = -1;

        for (int i = 0; i < n; i++)
        {
            PCB& p = processes[i];

            if (p.remainingTime <= 0 ||
                p.arrivalTime > time)
                continue;

            if (selected == -1 ||
                p.remainingTime <
                processes[selected].remainingTime)
            {
                selected = i;
            }
        }

        if (selected == -1)
        {
            int nextArrival = -1;

            for (const PCB& p : processes)
            {
                if (p.remainingTime > 0 &&
                    (nextArrival == -1 ||
                     p.arrivalTime < nextArrival))
                {
                    nextArrival = p.arrivalTime;
                }
            }

            if (nextArrival == -1)
                break;

            time = nextArrival;
            continue;
        }

        PCB& p = processes[selected];

        if (p.responseTime == -1)
            p.responseTime = time - p.arrivalTime;

        p.state = "Running";

        int start = time;

        p.remainingTime--;
        time++;

        addSegment(
            p.pid,
            p.processName,
            start,
            time
        );

        if (p.remainingTime == 0)
        {
            finishProcess(p, time);
            completed++;
        }
    }
}

// =====================================================
// ROUND ROBIN
// =====================================================

static void runRR(
    vector<PCB>& processes,
    int quantum)
{
    if (quantum < 1)
        quantum = 1;

    stable_sort(
        processes.begin(),
        processes.end(),
        [](const PCB& a, const PCB& b)
        {
            return a.arrivalTime < b.arrivalTime;
        }
    );

    int n = static_cast<int>(processes.size());

    int completed = 0;
    int nextProcess = 0;
    int time = 0;

    deque<int> ready;

    while (completed < n)
    {
        while (nextProcess < n &&
               processes[nextProcess].arrivalTime <= time)
        {
            ready.push_back(nextProcess);
            nextProcess++;
        }

        if (ready.empty())
        {
            if (nextProcess < n)
            {
                time = processes[nextProcess].arrivalTime;
                continue;
            }

            break;
        }

        int index = ready.front();
        ready.pop_front();

        PCB& p = processes[index];

        if (p.responseTime == -1)
            p.responseTime = time - p.arrivalTime;

        p.state = "Running";

        int start = time;

        int execution =
            min(quantum, p.remainingTime);

        p.remainingTime -= execution;
        time += execution;

        addSegment(
            p.pid,
            p.processName,
            start,
            time
        );

        // Add newly arrived processes
        while (nextProcess < n &&
               processes[nextProcess].arrivalTime <= time)
        {
            ready.push_back(nextProcess);
            nextProcess++;
        }

        if (p.remainingTime == 0)
        {
            finishProcess(p, time);
            completed++;
        }
        else
        {
            p.state = "Ready";
            ready.push_back(index);
        }
    }
}

// =====================================================
// SAVE SCHEDULING RESULTS
// =====================================================

static void saveResults(const vector<PCB>& processes)
{
    schedulingResults.clear();

    for (const PCB& p : processes)
    {
        SchedulingResult result{};

        result.pid = p.pid;
        result.processName = p.processName;

        result.startTime =
            p.arrivalTime + p.responseTime;

        result.completionTime = p.completionTime;
        result.burstTime = p.burstTime;
        result.waitingTime = p.waitingTime;
        result.turnaroundTime = p.turnaroundTime;
        result.responseTime = p.responseTime;

        schedulingResults.push_back(result);
    }
}

// =====================================================
// GUI SCHEDULING REPORT
// =====================================================

string generateSchedulingReport(
    vector<PCB> processes,
    const string& algorithm,
    int quantum)
{
    ostringstream out;

    clearSchedulingResults();

    if (processes.empty())
    {
        return "No processes available for scheduling.\r\n"
               "Add processes before running an algorithm.\r\n";
    }

    initializeProcesses(processes);

    out << "CPU SCHEDULING SIMULATION\r\n";
    out << "============================================\r\n";

    out << "Algorithm: " << algorithm << "\r\n";

    if (algorithm == "Round Robin")
        out << "Time Quantum: " << quantum << "\r\n";

    out << "Process Count: "
        << processes.size() << "\r\n";

    out << "Time Unit: Simulated time units\r\n\r\n";

    if (algorithm == "FCFS" ||
        algorithm == "SJF" ||
        algorithm == "Priority")
    {
        runNonPreemptive(processes, algorithm);
    }
    else if (algorithm == "SRTF")
    {
        runSRTF(processes);
    }
    else if (algorithm == "Round Robin")
    {
        if (quantum <= 0)
        {
            return "Invalid Time Quantum. "
                   "Enter a value greater than zero.\r\n";
        }

        runRR(processes, quantum);
    }
    else
    {
        return "Unknown scheduling algorithm selected.\r\n";
    }

    saveResults(processes);

    // PROCESS TABLE
    out << "PROCESS DETAILS\r\n";

    out << "--------------------------------------------------------------------------\r\n";

    out << left
        << setw(9) << "PID"
        << setw(10) << "Arrival"
        << setw(10) << "Burst"
        << setw(10) << "Priority"
        << setw(10) << "CT"
        << setw(10) << "WT"
        << setw(10) << "TAT"
        << setw(10) << "RT"
        << "\r\n";

    double totalWT = 0;
    double totalTAT = 0;
    double totalRT = 0;

    for (const PCB& p : processes)
    {
        out << left
            << setw(9) << p.pid
            << setw(10) << p.arrivalTime
            << setw(10) << p.burstTime
            << setw(10) << p.priority
            << setw(10) << p.completionTime
            << setw(10) << p.waitingTime
            << setw(10) << p.turnaroundTime
            << setw(10) << p.responseTime
            << "\r\n";

        totalWT += p.waitingTime;
        totalTAT += p.turnaroundTime;
        totalRT += p.responseTime;
    }

    int count = static_cast<int>(processes.size());

    out << fixed << setprecision(2);

    // AVERAGE METRICS
    out << "\r\nAVERAGE METRICS\r\n";
    out << "--------------------------------------------\r\n";

    out << "Average Waiting Time: "
        << totalWT / count << "\r\n";

    out << "Average Turnaround Time: "
        << totalTAT / count << "\r\n";

    out << "Average Response Time: "
        << totalRT / count << "\r\n";

    // GANTT CHART
    out << "\r\nGANTT CHART\r\n";
    out << "--------------------------------------------\r\n";

    for (const GanttEntry& entry : ganttChart)
    {
        out << "| P" << entry.pid << " ";
    }

    out << "|\r\n";

    if (!ganttChart.empty())
    {
        out << ganttChart.front().startTime;

        for (const GanttEntry& entry : ganttChart)
        {
            out << setw(7) << entry.endTime;
        }

        out << "\r\n";
    }

    out << "\r\nSCHEDULING NOTES\r\n";
    out << "--------------------------------------------\r\n";

    out << "CT  = Completion Time\r\n";
    out << "WT  = Waiting Time\r\n";
    out << "TAT = Turnaround Time\r\n";
    out << "RT  = Response Time\r\n";

    if (algorithm == "Priority")
        out << "Smaller priority number means higher priority.\r\n";

    out << "\r\nEducational scheduling simulation only.\r\n";
    out << "It does not control the actual Windows CPU scheduler.\r\n";

    return out.str();
}

// =====================================================
// GET RESULTS
// =====================================================

vector<SchedulingResult> getSchedulingResults()
{
    return schedulingResults;
}

vector<GanttEntry> getGanttChart()
{
    return ganttChart;
}

void clearSchedulingResults()
{
    schedulingResults.clear();
    ganttChart.clear();
}

// =====================================================
// AVAILABLE ALGORITHMS
// =====================================================

vector<string> getAvailableAlgorithms()
{
    return {
        "FCFS",
        "SJF",
        "SRTF",
        "Round Robin",
        "Priority"
    };
}

// =====================================================
// AVERAGE METRICS
// =====================================================

double getAverageWaitingTime()
{
    if (schedulingResults.empty())
        return 0.0;

    double total = 0;

    for (const SchedulingResult& r : schedulingResults)
        total += r.waitingTime;

    return total / schedulingResults.size();
}

double getAverageTurnaroundTime()
{
    if (schedulingResults.empty())
        return 0.0;

    double total = 0;

    for (const SchedulingResult& r : schedulingResults)
        total += r.turnaroundTime;

    return total / schedulingResults.size();
}

double getAverageResponseTime()
{
    if (schedulingResults.empty())
        return 0.0;

    double total = 0;

    for (const SchedulingResult& r : schedulingResults)
        total += r.responseTime;

    return total / schedulingResults.size();
}

// =====================================================
// BACKWARD-COMPATIBLE SCHEDULING FUNCTIONS
// =====================================================

static void runQueueAlgorithm(
    const string& algorithm,
    int quantum = 1)
{
    vector<PCB> processes = getReadyQueue();

    if (processes.empty())
    {
        cout << "\nNo processes in Ready Queue.\n";
        return;
    }

    while (!readyQueue.empty())
        readyQueue.pop();

    string report = generateSchedulingReport(
        processes,
        algorithm,
        quantum
    );

    cout << report;
}

void runFCFS()
{
    runQueueAlgorithm("FCFS");
}

void runSJF()
{
    runQueueAlgorithm("SJF");
}

void runSRTF()
{
    runQueueAlgorithm("SRTF");
}

void runRoundRobin(int quantum)
{
    runQueueAlgorithm("Round Robin", quantum);
}

void runPriority()
{
    runQueueAlgorithm("Priority");
}
