
#ifndef IO_H
#define IO_H

#include <string>
#include <vector>

#include "process.h"

using namespace std;

struct IORequest
{
    int requestID = 0;
    int pid = 0;

    string device;
    string state;

    int requestTime = 0;
    int completionTime = 0;
    int waitingTime = 0;

    int interruptID = 0;

    string inputData;
    string outputData;

    bool requiresUserInput = false;
};

// I/O OPERATIONS
void requestIO(int pid, const char device[]);
void requestIO(int pid, const string& device);

void completeIO();
void completeIO(int requestID);

void showIOQueue();

// INTERRUPT MANAGEMENT
void handleInterrupt(int interruptID);

// I/O INFORMATION
vector<IORequest> getIORequests();
int getIOQueueSize();
void clearIOQueue();

// PROCESS I/O STATE
void setProcessWaiting(PCB& p);
void setProcessReady(PCB& p);

// GUI INPUT SUPPORT
void requestUserInput(int pid);
void submitUserInput(int requestID, const string& input);
string getUserInput(int requestID);

// I/O REQUEST INFORMATION
IORequest getIORequest(int requestID);
bool hasPendingIO(int pid);

#endif
