#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "debugger.h"

#include <windows.h>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <map>

using namespace std;

// =====================================================
// INTERNAL HELPERS
// =====================================================

static string trimText(const string& s)
{
    size_t a = s.find_first_not_of(" \t\r\n");

    if (a == string::npos)
        return "";

    size_t b = s.find_last_not_of(" \t\r\n");

    return s.substr(a, b - a + 1);
}

static string lowerText(string s)
{
    transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return (char)tolower(c); });

    return s;
}

static string quoteMI(const string& value)
{
    string result = "\"";

    for (char c : value)
    {
        if (c == '\\' || c == '"')
            result += '\\';

        if (c == '\n')
            result += "\\n";
        else if (c == '\r')
            result += "\\r";
        else
            result += c;
    }

    result += "\"";
    return result;
}

static string unquoteMI(const string& value)
{
    string s = trimText(value);

    if (s.size() < 2 || s.front() != '"')
        return s;

    string result;
    bool escaped = false;

    for (size_t i = 1; i < s.size(); ++i)
    {
        char c = s[i];

        if (escaped)
        {
            if (c == 'n') result += '\n';
            else if (c == 'r') result += '\r';
            else if (c == 't') result += '\t';
            else result += c;

            escaped = false;
        }
        else if (c == '\\')
        {
            escaped = true;
        }
        else if (c == '"')
        {
            break;
        }
        else
        {
            result += c;
        }
    }

    return result;
}

static string getMIValue(const string& text, const string& key)
{
    string search = key + "=";
    size_t pos = text.find(search);

    if (pos == string::npos)
        return "";

    pos += search.size();

    if (pos >= text.size())
        return "";

    if (text[pos] == '"')
    {
        size_t end = pos + 1;
        bool escaped = false;

        while (end < text.size())
        {
            if (escaped)
                escaped = false;
            else if (text[end] == '\\')
                escaped = true;
            else if (text[end] == '"')
                break;

            ++end;
        }

        return unquoteMI(text.substr(pos, end - pos + 1));
    }

    size_t end = pos;

    while (end < text.size() &&
           text[end] != ',' &&
           text[end] != '}' &&
           text[end] != ']')
    {
        ++end;
    }

    return trimText(text.substr(pos, end - pos));
}

static vector<string> splitMI(const string& text)
{
    vector<string> result;

    int braces = 0;
    int brackets = 0;
    bool quoted = false;
    bool escaped = false;

    size_t start = 0;

    for (size_t i = 0; i < text.size(); ++i)
    {
        char c = text[i];

        if (escaped)
        {
            escaped = false;
            continue;
        }

        if (quoted && c == '\\')
        {
            escaped = true;
            continue;
        }

        if (c == '"')
        {
            quoted = !quoted;
            continue;
        }

        if (quoted)
            continue;

        if (c == '{') braces++;
        else if (c == '}') braces--;
        else if (c == '[') brackets++;
        else if (c == ']') brackets--;

        if (c == ',' && braces == 0 && brackets == 0)
        {
            result.push_back(trimText(text.substr(start, i - start)));
            start = i + 1;
        }
    }

    if (start < text.size())
        result.push_back(trimText(text.substr(start)));

    return result;
}

static bool parseNumber(const string& value, uintptr_t& number)
{
    if (value.empty())
        return false;

    char* end = nullptr;

    unsigned long long result =
        strtoull(value.c_str(), &end, 0);

    if (end == value.c_str())
        return false;

    number = (uintptr_t)result;
    return true;
}

static string extractObject(const string& text, size_t start)
{
    if (start >= text.size() || text[start] != '{')
        return "";

    int depth = 0;
    bool quoted = false;
    bool escaped = false;

    for (size_t i = start; i < text.size(); ++i)
    {
        char c = text[i];

        if (escaped)
        {
            escaped = false;
            continue;
        }

        if (quoted && c == '\\')
        {
            escaped = true;
            continue;
        }

        if (c == '"')
            quoted = !quoted;

        if (quoted)
            continue;

        if (c == '{')
            depth++;

        if (c == '}')
        {
            depth--;

            if (depth == 0)
                return text.substr(start, i - start + 1);
        }
    }

    return "";
}

static string extractArray(const string& text, size_t start)
{
    if (start >= text.size() || text[start] != '[')
        return "";

    int depth = 0;
    bool quoted = false;
    bool escaped = false;

    for (size_t i = start; i < text.size(); ++i)
    {
        char c = text[i];

        if (escaped)
        {
            escaped = false;
            continue;
        }

        if (quoted && c == '\\')
        {
            escaped = true;
            continue;
        }

        if (c == '"')
            quoted = !quoted;

        if (quoted)
            continue;

        if (c == '[')
            depth++;

        if (c == ']')
        {
            depth--;

            if (depth == 0)
                return text.substr(start, i - start + 1);
        }
    }

    return "";
}

static string getObjectForKey(const string& text, const string& key)
{
    size_t pos = text.find(key + "={");

    if (pos == string::npos)
        return "";

    pos += key.size() + 1;

    return extractObject(text, pos);
}

static string getArrayForKey(const string& text, const string& key)
{
    size_t pos = text.find(key + "=[");

    if (pos == string::npos)
        return "";

    pos += key.size() + 1;

    return extractArray(text, pos);
}

// =====================================================
// DEBUGGER OUTPUT READING
// =====================================================

static bool readAvailable(DebuggerSession& session, string& output)
{
    if (!session.outputRead)
        return false;

    bool received = false;

    while (true)
    {
        DWORD available = 0;

        if (!PeekNamedPipe(
            session.outputRead,
            NULL,
            0,
            NULL,
            &available,
            NULL))
        {
            break;
        }

        if (available == 0)
            break;

        char buffer[4096];

        DWORD toRead = min<DWORD>(
            available,
            sizeof(buffer) - 1
        );

        DWORD readCount = 0;

        if (!ReadFile(
            session.outputRead,
            buffer,
            toRead,
            &readCount,
            NULL) || readCount == 0)
        {
            break;
        }

        buffer[readCount] = '\0';
        output.append(buffer, readCount);
        received = true;
    }

    return received;
}

static void processAsyncEvents(DebuggerSession& session,
                               const string& output)
{
    istringstream stream(output);
    string line;

    while (getline(stream, line))
    {
        line = trimText(line);

        if (line.find("*running") == 0)
        {
            session.state = DebuggerState::Running;
            session.targetStopped = false;
        }
        else if (line.find("*stopped") == 0)
        {
            string reason = getMIValue(line, "reason");

            session.targetStopped = true;

            if (reason == "exited" ||
                reason == "exited-normally" ||
                reason == "exited-signalled")
            {
                session.state = DebuggerState::Finished;

                string code = getMIValue(line, "exit-code");

                if (!code.empty())
                    session.exitCode = atoi(code.c_str());
            }
            else
            {
                session.state = DebuggerState::Paused;
            }

            string frame = getObjectForKey(line, "frame");

            if (!frame.empty())
            {
                session.currentFunction =
                    getMIValue(frame, "func");

                session.currentSourceFile =
                    getMIValue(frame, "fullname");

                if (session.currentSourceFile.empty())
                    session.currentSourceFile =
                        getMIValue(frame, "file");

                string lineNumber = getMIValue(frame, "line");

                if (!lineNumber.empty())
                    session.currentLineNumber =
                        atoi(lineNumber.c_str());
            }
        }
        else if (line.find("=thread-group-started") == 0)
        {
            string pid = getMIValue(line, "pid");

            if (!pid.empty())
                session.inferiorPID =
                    (DWORD)strtoul(pid.c_str(), nullptr, 10);

            session.inferiorStarted = true;
        }
        else if (line.find("=thread-group-exited") == 0)
        {
            session.state = DebuggerState::Finished;
            session.targetStopped = false;

            string code = getMIValue(line, "exit-code");

            if (!code.empty())
                session.exitCode = atoi(code.c_str());
        }
    }
}
static bool sendCommandInternal(
    DebuggerSession& session,
    const string& command,
    string& response,
    DWORD timeout = 5000)
{
    if (!session.active || !session.inputWrite)
        return false;

    int token = session.commandToken++;

    string fullCommand =
        to_string(token) + command + "\n";

    DWORD written = 0;

    if (!WriteFile(
        session.inputWrite,
        fullCommand.c_str(),
        (DWORD)fullCommand.size(),
        &written,
        NULL))
    {
        session.lastError = "Unable to write command to GDB.";
        return false;
    }

    response.clear();

    DWORD elapsed = 0;

    while (elapsed < timeout)
    {
        string fresh;

        readAvailable(session, fresh);

        if (!fresh.empty())
        {
            session.pendingOutput += fresh;
        }

        size_t tokenPos =
            session.pendingOutput.find(to_string(token) + "^");

        if (tokenPos != string::npos)
        {
            size_t end =
                session.pendingOutput.find('\n', tokenPos);

            if (end != string::npos)
            {
                response =
                    session.pendingOutput.substr(
                        tokenPos,
                        end - tokenPos
                    );

                session.pendingOutput.erase(
                    tokenPos,
                    end - tokenPos + 1
                );

                processAsyncEvents(session, response);

                size_t remaining = session.pendingOutput.find('\n');

                if (remaining != string::npos)
                {
                    string events =
                        session.pendingOutput.substr(0, remaining + 1);

                    processAsyncEvents(session, events);
                }

                if (response.find("^error") != string::npos)
                {
                    session.lastError =
                        getMIValue(response, "msg");

                    return false;
                }

                return response.find("^done") != string::npos ||
                       response.find("^running") != string::npos ||
                       response.find("^connected") != string::npos ||
                       response.find("^exit") != string::npos;
            }
        }

        processAsyncEvents(session, session.pendingOutput);

        Sleep(10);
        elapsed += 10;
    }

    session.lastError = "GDB command timed out.";
    return false;
}

// =====================================================
// PUBLIC COMMAND
// =====================================================

bool sendDebuggerCommand(
    DebuggerSession& session,
    const string& command,
    string& response)
{
    return sendCommandInternal(
        session,
        command,
        response
    );
}

// =====================================================
// INITIALIZATION
// =====================================================

bool initializeDebugger(
    DebuggerSession& session,
    const string& executablePath)
{
    shutdownDebugger(session);

    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    HANDLE childStdoutRead = NULL;
    HANDLE childStdoutWrite = NULL;
    HANDLE childStdinRead = NULL;
    HANDLE childStdinWrite = NULL;

    if (!CreatePipe(
        &childStdoutRead,
        &childStdoutWrite,
        &security,
        0))
    {
        session.lastError = "Cannot create GDB output pipe.";
        return false;
    }

    SetHandleInformation(
        childStdoutRead,
        HANDLE_FLAG_INHERIT,
        0
    );

    if (!CreatePipe(
        &childStdinRead,
        &childStdinWrite,
        &security,
        0))
    {
        CloseHandle(childStdoutRead);
        CloseHandle(childStdoutWrite);

        session.lastError = "Cannot create GDB input pipe.";
        return false;
    }

    SetHandleInformation(
        childStdinWrite,
        HANDLE_FLAG_INHERIT,
        0
    );

    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = childStdinRead;
    startup.hStdOutput = childStdoutWrite;
    startup.hStdError = childStdoutWrite;

    PROCESS_INFORMATION process{};

    char commandLine[] =
        "gdb --interpreter=mi2 --quiet";

    BOOL created = CreateProcessA(
        NULL,
        commandLine,
        NULL,
        NULL,
        TRUE,
        CREATE_NO_WINDOW,
        NULL,
        NULL,
        &startup,
        &process
    );

    CloseHandle(childStdoutWrite);
    CloseHandle(childStdinRead);

    if (!created)
    {
        CloseHandle(childStdoutRead);
        CloseHandle(childStdinWrite);

        session.lastError =
            "GDB could not start. Check whether GDB is installed and PATH is configured.";

        return false;
    }

    session.processHandle = process.hProcess;
    session.threadHandle = process.hThread;
    session.inputWrite = childStdinWrite;
    session.outputRead = childStdoutRead;
    session.debuggerPID = process.dwProcessId;
    session.executablePath = executablePath;
    session.active = true;
    session.state = DebuggerState::Starting;
    session.targetStopped = false;
    session.inferiorStarted = false;
    session.commandToken = 1;

    string response;

    sendCommandInternal(session, "-gdb-set pagination off", response);
    sendCommandInternal(session, "-gdb-set confirm off", response);
    sendCommandInternal(session, "-gdb-set print pretty on", response);
    sendCommandInternal(session, "-gdb-set mi-async on", response);

    string fileCommand =
        "-file-exec-and-symbols " + quoteMI(executablePath);

    if (!sendCommandInternal(session, fileCommand, response))
    {
        string error = session.lastError;
        shutdownDebugger(session);
        session.lastError = error;
        return false;
    }

    session.state = DebuggerState::Paused;
    session.lastError.clear();

    return true;
}

// =====================================================
// GDB AVAILABILITY
// =====================================================

bool isDebuggerAvailable()
{
    return system("gdb --version >NUL 2>&1") == 0;
}

string getDebuggerVersion()
{
    FILE* pipe = _popen("gdb --version 2>NUL", "r");

    if (!pipe)
        return "GDB not available";

    char buffer[256] = {};
    string result;

    if (fgets(buffer, sizeof(buffer), pipe))
        result = trimText(buffer);

    _pclose(pipe);

    return result.empty() ? "GDB version unavailable" : result;
}

// =====================================================
// BREAKPOINTS
// =====================================================

bool insertBreakpoint(
    DebuggerSession& session,
    const string& functionName)
{
    string response;

    return sendCommandInternal(
        session,
        "-break-insert " + quoteMI(functionName),
        response
    );
}

bool insertLineBreakpoint(
    DebuggerSession& session,
    const string& file,
    int line)
{
    if (line <= 0)
        return false;

    string location = file + ":" + to_string(line);

    string response;

    return sendCommandInternal(
        session,
        "-break-insert " + quoteMI(location),
        response
    );
}

// =====================================================
// PROGRAM EXECUTION
// =====================================================

bool startDebuggedProgram(DebuggerSession& session)
{
    string response;

    session.state = DebuggerState::Starting;

    bool success = sendCommandInternal(
        session,
        "-exec-run",
        response,
        15000
    );

    if (success)
        session.state = DebuggerState::Running;

    return success;
}

bool continueDebuggedProgram(DebuggerSession& session)
{
    if (!session.active)
        return false;

    string response;

    return sendCommandInternal(
        session,
        "-exec-continue",
        response
    );
}

bool stepOver(DebuggerSession& session)
{
    if (!session.active || !session.targetStopped)
        return false;

    string response;

    return sendCommandInternal(
        session,
        "-exec-next",
        response
    );
}

bool stepInto(DebuggerSession& session)
{
    if (!session.active || !session.targetStopped)
        return false;

    string response;

    return sendCommandInternal(
        session,
        "-exec-step",
        response
    );
}

bool stepOut(DebuggerSession& session)
{
    if (!session.active || !session.targetStopped)
        return false;

    string response;

    return sendCommandInternal(
        session,
        "-exec-finish",
        response
    );
}

bool interruptDebuggedProgram(DebuggerSession& session)
{
    if (!session.active)
        return false;

    string response;

    return sendCommandInternal(
        session,
        "-exec-interrupt",
        response
    );
}
// =====================================================
// CPU REGISTERS
// =====================================================

CPURegisters getDebuggerRegisters(DebuggerSession& session)
{
    CPURegisters registers{};

    if (!session.active || !session.targetStopped)
        return registers;

    string response;

    if (!sendCommandInternal(
        session,
        "-data-list-register-names",
        response))
    {
        return registers;
    }

    string namesArray = getArrayForKey(response, "register-names");

    if (namesArray.empty())
        return registers;

    vector<string> names = splitMI(
        namesArray.substr(1, namesArray.size() - 2)
    );

    if (!sendCommandInternal(
        session,
        "-data-list-register-values x",
        response))
    {
        return registers;
    }

    string valuesArray =
        getArrayForKey(response, "register-values");

    if (valuesArray.empty())
        return registers;

    vector<string> values = splitMI(
        valuesArray.substr(1, valuesArray.size() - 2)
    );

    map<string, uintptr_t> data;

    for (const string& item : values)
    {
        string number = getMIValue(item, "number");
        string value = getMIValue(item, "value");

        if (number.empty() || value.empty())
            continue;

        int index = atoi(number.c_str());

        if (index < 0 || index >= (int)names.size())
            continue;

        uintptr_t parsed = 0;

        if (parseNumber(value, parsed))
            data[lowerText(unquoteMI(names[index]))] = parsed;
    }

    auto get = [&](const string& name) -> uintptr_t
    {
        auto it = data.find(name);

        return it == data.end() ? 0 : it->second;
    };

    registers.rax = get("rax");
    registers.rbx = get("rbx");
    registers.rcx = get("rcx");
    registers.rdx = get("rdx");
    registers.rsi = get("rsi");
    registers.rdi = get("rdi");
    registers.r8 = get("r8");
    registers.r9 = get("r9");
    registers.r10 = get("r10");
    registers.r11 = get("r11");
    registers.r12 = get("r12");
    registers.r13 = get("r13");
    registers.r14 = get("r14");
    registers.r15 = get("r15");
    registers.rip = get("rip");
    registers.rsp = get("rsp");
    registers.rbp = get("rbp");
    registers.eflags = get("eflags");

    registers.available = true;

    return registers;
}

// =====================================================
// STACK FRAMES
// =====================================================

vector<StackFrameInfo> getDebuggerStack(DebuggerSession& session)
{
    vector<StackFrameInfo> frames;

    if (!session.active || !session.targetStopped)
        return frames;

    string response;

    if (!sendCommandInternal(
        session,
        "-stack-list-frames",
        response))
    {
        return frames;
    }

    string array = getArrayForKey(response, "stack");

    if (array.empty())
        return frames;

    vector<string> entries = splitMI(
        array.substr(1, array.size() - 2)
    );

    // Read stack frame information returned by GDB.
    for (const string& entry : entries)
    {
        string frameText = getObjectForKey(entry, "frame");

        if (frameText.empty())
            continue;

        StackFrameInfo frame{};

        string level = getMIValue(frameText, "level");
        string line = getMIValue(frameText, "line");

        frame.level = level.empty() ? 0 : atoi(level.c_str());
        frame.lineNumber = line.empty() ? 0 : atoi(line.c_str());

        frame.functionName = getMIValue(frameText, "func");
        frame.sourceFile = getMIValue(frameText, "fullname");

        if (frame.sourceFile.empty())
            frame.sourceFile = getMIValue(frameText, "file");

        // GDB "addr" is the instruction address, not the stack address.
        string address = getMIValue(frameText, "addr");
        parseNumber(address, frame.frameAddress);

        frames.push_back(frame);
    }

    // Read the stack pointer, arguments and local variables for each frame.
    for (auto& frame : frames)
    {
        string selectResponse;

        bool frameSelected = sendCommandInternal(
            session,
            "-stack-select-frame " + to_string(frame.level),
            selectResponse
        );

        if (frameSelected)
        {
            // Get the real stack pointer for the selected frame.
            string registerResponse;

            if (sendCommandInternal(
                session,
                "-data-evaluate-expression \"$rsp\"",
                registerResponse))
            {
                string stackValue = getMIValue(
                    registerResponse,
                    "value"
                );

                parseNumber(stackValue, frame.stackAddress);
            }

            // Get function arguments for this frame.
            string command =
                "-stack-list-arguments 1 " +
                to_string(frame.level) + " " +
                to_string(frame.level);

            if (sendCommandInternal(session, command, response))
            {
                string arrayText = getArrayForKey(
                    response,
                    "stack-args"
                );

                if (!arrayText.empty())
                {
                    size_t pos = arrayText.find("args=[");

                    if (pos != string::npos)
                    {
                        string args = extractArray(
                            arrayText,
                            arrayText.find('[', pos)
                        );

                        if (!args.empty())
                        {
                            for (const string& arg : splitMI(
                                args.substr(1, args.size() - 2)))
                            {
                                string name = getMIValue(arg, "name");
                                string value = getMIValue(arg, "value");

                                if (!name.empty())
                                {
                                    frame.arguments.push_back(
                                        name + " = " + value
                                    );
                                }
                            }
                        }
                    }
                }
            }

            // Preserve the existing behavior: read locals for frame 0.
            if (frame.level == 0 &&
                sendCommandInternal(
                    session,
                    "-stack-list-locals 1",
                    response))
            {
                string locals = getArrayForKey(response, "locals");

                if (!locals.empty())
                {
                    for (const string& item : splitMI(
                        locals.substr(1, locals.size() - 2)))
                    {
                        string name = getMIValue(item, "name");
                        string value = getMIValue(item, "value");

                        if (!name.empty())
                        {
                            frame.localVariables.push_back(
                                name + " = " + value
                            );
                        }
                    }
                }
            }
        }
    }

    // Restore GDB's selected frame to the current frame (frame 0).
    string restoreResponse;

    sendCommandInternal(
        session,
        "-stack-select-frame 0",
        restoreResponse
    );

    return frames;
}

// =====================================================
// LOCAL VARIABLES
// =====================================================

vector<string> getDebuggerLocals(DebuggerSession& session)
{
    vector<string> result;

    if (!session.active || !session.targetStopped)
        return result;

    string response;

    if (!sendCommandInternal(
        session,
        "-stack-list-locals 1",
        response))
    {
        return result;
    }

    string locals = getArrayForKey(response, "locals");

    if (locals.empty())
        return result;

    for (const string& item : splitMI(
        locals.substr(1, locals.size() - 2)))
    {
        string name = getMIValue(item, "name");
        string value = getMIValue(item, "value");

        if (!name.empty())
            result.push_back(name + " = " + value);
    }

    return result;
}

// =====================================================
// MEMORY READING
// =====================================================

string readDebuggerMemory(
    DebuggerSession& session,
    uintptr_t address,
    int length)
{
    if (!session.active ||
        !session.targetStopped ||
        length <= 0)
    {
        return "";
    }

    string response;

    string command =
        "-data-read-memory-bytes " +
        to_string(address) + " " +
        to_string(length);

    if (!sendCommandInternal(session, command, response))
        return "";

    string memory = getArrayForKey(response, "memory");

    if (memory.empty())
        return "";

    string contents = getMIValue(memory, "contents");

    return contents;
}

// =====================================================
// CURRENT LOCATION
// =====================================================

string getCurrentFunction(DebuggerSession& session)
{
    return session.currentFunction;
}

int getCurrentLine(DebuggerSession& session)
{
    return session.currentLineNumber;
}

// =====================================================
// SNAPSHOT UPDATE
// =====================================================

bool updateDebuggerSnapshot(
    DebuggerSession& session,
    DebuggerSnapshot& snapshot)
{
    if (!session.active)
        return false;

    string fresh;

    readAvailable(session, fresh);

    if (!fresh.empty())
    {
        session.pendingOutput += fresh;
        processAsyncEvents(session, fresh);
    }

    snapshot = DebuggerSnapshot{};

    snapshot.state = session.state;
    snapshot.currentFunction = session.currentFunction;
    snapshot.sourceFile = session.currentSourceFile;
    snapshot.lineNumber = session.currentLineNumber;
    snapshot.exitCode = session.exitCode;
    snapshot.lastError = session.lastError;
    snapshot.processFinished =
        session.state == DebuggerState::Finished;

    if (session.inferiorPID != 0)
        snapshot.programCounter = 0;

    if (session.targetStopped)
    {
        snapshot.registers = getDebuggerRegisters(session);

        snapshot.registersAvailable =
            snapshot.registers.available;

        if (snapshot.registersAvailable)
        {
            snapshot.programCounter =
                snapshot.registers.rip;

            snapshot.stackPointer =
                snapshot.registers.rsp;

            snapshot.framePointer =
                snapshot.registers.rbp;
        }

        snapshot.stackFrames = getDebuggerStack(session);

        snapshot.stackAvailable =
            !snapshot.stackFrames.empty();

        // Full process memory map is not supplied by GDB MI.
        snapshot.memoryAvailable = false;
    }

    return true;
}

// =====================================================
// USER INPUT
// =====================================================

bool sendProgramInput(
    DebuggerSession&,
    const string&)
{
    // Interactive program input requires a PTY.
    // This pipe-based debugger does not provide one yet.
    return false;
}

// =====================================================
// STATE
// =====================================================

DebuggerState getDebuggerState(const DebuggerSession& session)
{
    return session.state;
}

string getDebuggerStateText(DebuggerState state)
{
    switch (state)
    {
        case DebuggerState::NotStarted:
            return "Not Started";

        case DebuggerState::Starting:
            return "Starting";

        case DebuggerState::Running:
            return "Running";

        case DebuggerState::Paused:
            return "Paused";

        case DebuggerState::WaitingForInput:
            return "Waiting For Input";

        case DebuggerState::Finished:
            return "Finished";

        case DebuggerState::Error:
            return "Error";
    }

    return "Unknown";
}

// =====================================================
// SHUTDOWN
// =====================================================

void shutdownDebugger(DebuggerSession& session)
{
    if (session.active && session.inputWrite)
    {
        string response;

        sendCommandInternal(
            session,
            "-gdb-exit",
            response,
            1000
        );
    }

    if (session.processHandle)
    {
        DWORD result = WaitForSingleObject(
            session.processHandle,
            1000
        );

        if (result == WAIT_TIMEOUT)
        {
            TerminateProcess(session.processHandle, 0);
            WaitForSingleObject(session.processHandle, 1000);
        }
    }

    if (session.inputWrite)
        CloseHandle(session.inputWrite);

    if (session.outputRead)
        CloseHandle(session.outputRead);

    if (session.threadHandle)
        CloseHandle(session.threadHandle);

    if (session.processHandle)
        CloseHandle(session.processHandle);

    session = DebuggerSession{};
}