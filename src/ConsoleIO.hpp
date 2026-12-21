#pragma once
#include <string>
#include <vector>

// Both front ends consume UTF-8 strings. Windows obtains argv directly from its wide CRT entry.
#ifdef _WIN32
using ArgumentChar = wchar_t;
#else
using ArgumentChar = char;
#endif
std::vector<std::string> arguments(int argc, ArgumentChar** argv);
bool readConsoleLine(std::string& line);

class ConsoleOutput {
public:
    ConsoleOutput();
    ~ConsoleOutput();
    ConsoleOutput(const ConsoleOutput&) = delete;
    ConsoleOutput& operator=(const ConsoleOutput&) = delete;
private:
#ifdef _WIN32
    unsigned previousCodePage = 0;
#endif
};
