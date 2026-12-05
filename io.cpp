
#include <iostream>
#include <queue>
#include <vector>
#include <string>

#include "io.h"

using namespace std;

// I/O QUEUES
static queue<IORequest> ioQueue;
static vector<IORequest> completedRequests;

static int nextRequestID = 1;
static int systemTime = 0;

// Store submitted input
static vector<pair<int, string>> userInputs;

// ---------------- FIND REQUEST ----------------

static bool findRequest(int requestID, IORequest& result)
{
    queue<IORequest> temp = ioQueue;

    while (!temp.empty())
    {
        if (temp.front().requestID == requestID)
        {
            result = temp.front();
            return true;
        }

        temp.pop();
    }

    for (const auto& request : completedRequests)
    {
        if (request.requestID == requestID)
        {
            result = request;
            return true;
        }
    }

    return false;
}

// ---------------- CREATE I/O REQUEST ----------------

void requestIO(int pid, const char device[])
{
    requestIO(pid, string(device));
}

void requestIO(int pid, const string& device)
{
    IORequest request{};

    request.requestID = nextRequestID++;
    request.pid = pid;
    request.device = device;
    request.state = "Waiting";

    request.requestTime = systemTime;
    request.completionTime = -1;
    request.waitingTime = 0;
    request.interruptID = -1;

    request.requiresUserInput = false;

    ioQueue.push(request);

    cout << "\n========== I/O REQUEST ==========\n";
    cout << "Request ID: " << request.requestID << '\n';
    cout << "PID: " << request.pid << '\n';
    cout << "Device: " << request.device << '\n';
    cout << "Status: Waiting for I/O\n";
}

// ---------------- COMPLETE I/O REQUEST ----------------

void completeIO()
{
    if (ioQueue.empty())
    {
        cout << "\nNo pending I/O requests!\n";
        return;
    }

    IORequest request = ioQueue.front();
    ioQueue.pop();

    systemTime++;

    request.state = "Completed";
    request.completionTime = systemTime;

    request.waitingTime =
        request.completionTime - request.requestTime;

    completedRequests.push_back(request);

    cout << "\n========== I/O COMPLETED ==========\n";
    cout << "Request ID: " << request.requestID << '\n';
    cout << "PID: " << request.pid << '\n';
    cout << "Device: " << request.device << '\n';
    cout << "Waiting Time: " << request.waitingTime << '\n';

    cout << "Process can return to Ready Queue.\n";
}

// ---------------- COMPLETE SPECIFIC REQUEST ----------------

void completeIO(int requestID)
{
    if (ioQueue.empty())
        return;

    queue<IORequest> temp;
    bool found = false;

    while (!ioQueue.empty())
    {
        IORequest request = ioQueue.front();
        ioQueue.pop();

        if (request.requestID == requestID)
        {
            systemTime++;

            request.state = "Completed";
            request.completionTime = systemTime;

            request.waitingTime =
                request.completionTime - request.requestTime;

            completedRequests.push_back(request);
            found = true;

            cout << "\nI/O Request " << requestID
                 << " completed successfully.\n";
        }
        else
        {
            temp.push(request);
        }
    }

    ioQueue = temp;

    if (!found)
        cout << "\nRequest not found or already completed.\n";
}

// ---------------- DISPLAY I/O QUEUE ----------------

void showIOQueue()
{
    cout << "\n========== I/O WAITING QUEUE ==========\n";

    if (ioQueue.empty())
    {
        cout << "No pending requests!\n";
    }
    else
    {
        queue<IORequest> temp = ioQueue;

        while (!temp.empty())
        {
            const IORequest& request = temp.front();

            cout << "\nRequest ID: " << request.requestID << '\n';
            cout << "PID: " << request.pid << '\n';
            cout << "Device: " << request.device << '\n';
            cout << "State: " << request.state << '\n';

            if (request.requiresUserInput)
                cout << "Waiting for user input: Yes\n";

            temp.pop();
        }
    }

    cout << "\n========== COMPLETED REQUESTS ==========\n";

    for (const auto& request : completedRequests)
    {
        cout << "Request ID: " << request.requestID
             << " | PID: " << request.pid
             << " | Device: " << request.device
             << " | Waiting: " << request.waitingTime << '\n';
    }
}

// ---------------- INTERRUPT HANDLING ----------------

void handleInterrupt(int interruptID)
{
    cout << "\n========== INTERRUPT HANDLER ==========\n";
    cout << "Interrupt ID: " << interruptID << '\n';
    cout << "CPU execution interrupted!\n";

    if (!ioQueue.empty())
    {
        IORequest request = ioQueue.front();

        cout << "Associated Request: "
             << request.requestID << '\n';

        cout << "Associated PID: "
             << request.pid << '\n';

        // Update the matching request
        queue<IORequest> temp;

        while (!ioQueue.empty())
        {
            IORequest current = ioQueue.front();
            ioQueue.pop();

            if (current.requestID == request.requestID)
                current.interruptID = interruptID;

            temp.push(current);
        }

        ioQueue = temp;
    }
    else
    {
        cout << "No pending I/O request associated.\n";
    }

    cout << "Interrupt handled successfully!\n";
    cout << "CPU can resume execution.\n";
}

// ---------------- PROCESS WAITING STATE ----------------

void setProcessWaiting(PCB& p)
{
    p.state = "Waiting";
    p.ioRequestCount++;

    cout << "\nProcess " << p.pid
         << " moved to Waiting state.\n";
}

// ---------------- PROCESS READY STATE ----------------

void setProcessReady(PCB& p)
{
    p.state = "Ready";

    cout << "\nProcess " << p.pid
         << " moved to Ready state.\n";
}

// ---------------- REQUEST USER INPUT ----------------

void requestUserInput(int pid)
{
    IORequest request{};

    request.requestID = nextRequestID++;
    request.pid = pid;

    request.device = "Keyboard";
    request.state = "Waiting";

    request.requestTime = systemTime;
    request.completionTime = -1;
    request.waitingTime = 0;
    request.interruptID = -1;

    request.requiresUserInput = true;

    ioQueue.push(request);

    cout << "\n========== USER INPUT REQUEST ==========\n";
    cout << "Request ID: " << request.requestID << '\n';
    cout << "PID: " << pid << '\n';
    cout << "Device: Keyboard\n";
    cout << "Process is waiting for user input.\n";
}

// ---------------- SUBMIT USER INPUT ----------------

void submitUserInput(int requestID, const string& input)
{
    queue<IORequest> temp;
    bool found = false;

    while (!ioQueue.empty())
    {
        IORequest request = ioQueue.front();
        ioQueue.pop();

        if (request.requestID == requestID)
        {
            request.inputData = input;
            request.state = "Completed";

            systemTime++;

            request.completionTime = systemTime;
            request.waitingTime =
                request.completionTime - request.requestTime;

            completedRequests.push_back(request);

            userInputs.push_back(
                make_pair(requestID, input)
            );

            found = true;
        }
        else
        {
            temp.push(request);
        }
    }

    ioQueue = temp;

    if (found)
    {
        cout << "\nUser input submitted successfully.\n";
        cout << "Request ID: " << requestID << '\n';
        cout << "Input: " << input << '\n';
        cout << "Process can return to Ready state.\n";
    }
    else
    {
        cout << "\nInvalid or completed input request.\n";
    }
}

// ---------------- GET USER INPUT ----------------

string getUserInput(int requestID)
{
    for (const auto& item : userInputs)
    {
        if (item.first == requestID)
            return item.second;
    }

    return "";
}

// ---------------- GET SPECIFIC REQUEST ----------------

IORequest getIORequest(int requestID)
{
    IORequest result{};

    if (findRequest(requestID, result))
        return result;

    result.requestID = -1;
    result.state = "Not Found";

    return result;
}

// ---------------- CHECK PENDING I/O ----------------

bool hasPendingIO(int pid)
{
    queue<IORequest> temp = ioQueue;

    while (!temp.empty())
    {
        if (temp.front().pid == pid)
            return true;

        temp.pop();
    }

    return false;
}

// ---------------- I/O INFORMATION ----------------

vector<IORequest> getIORequests()
{
    vector<IORequest> requests;

    queue<IORequest> temp = ioQueue;

    while (!temp.empty())
    {
        requests.push_back(temp.front());
        temp.pop();
    }

    requests.insert(
        requests.end(),
        completedRequests.begin(),
        completedRequests.end()
    );

    return requests;
}

int getIOQueueSize()
{
    return (int)ioQueue.size();
}

// ---------------- RESET I/O ----------------

void clearIOQueue()
{
    while (!ioQueue.empty())
        ioQueue.pop();

    completedRequests.clear();
    userInputs.clear();

    nextRequestID = 1;
    systemTime = 0;
}
