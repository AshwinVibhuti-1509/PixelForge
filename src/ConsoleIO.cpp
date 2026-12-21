#include "ConsoleIO.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#endif

std::vector<std::string> arguments(int argc, ArgumentChar** argv) {
    std::vector<std::string> args;
    for (int i = 0; i < argc; ++i) {
#ifdef _WIN32
        args.push_back(std::filesystem::path(argv[i]).u8string());
#else
        args.emplace_back(argv[i]);
#endif
    }
    return args;
}

ConsoleOutput::ConsoleOutput() {
#ifdef _WIN32
    DWORD mode;
    if (GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) ||
        GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode)) {
        auto old = GetConsoleOutputCP();
        if (old && old != CP_UTF8 && SetConsoleOutputCP(CP_UTF8)) previousCodePage = old;
    }
#endif
}
ConsoleOutput::~ConsoleOutput() {
#ifdef _WIN32
    if (previousCodePage) SetConsoleOutputCP(previousCodePage);
#endif
}

bool readConsoleLine(std::string& line) {
#ifdef _WIN32
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(input, &mode)) {
        std::wstring wide;
        wchar_t buffer[512];
        for (;;) {
            DWORD count = 0;
            if (!ReadConsoleW(input, buffer, 512, &count, nullptr))
                throw std::runtime_error("Windows console input failed.");
            if (!count) return false;
            wide.append(buffer, count);
            if (wide.back() == L'\n') break;
        }
        if (wide.front() == L'\x1a') return false;
        while (!wide.empty() && (wide.back() == L'\r' || wide.back() == L'\n')) wide.pop_back();
        line = std::filesystem::path(wide).u8string();
        return true;
    }
#endif
    return static_cast<bool>(std::getline(std::cin, line));
}
