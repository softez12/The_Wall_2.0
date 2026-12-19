#pragma once
#include <string>

class Injector {
public:
    static bool inject(const std::string& processName, const std::string& dllPath);
    static DWORD getProcessId(const std::string& processName);
private:
    static bool loadLibraryInject(HANDLE hProcess, const std::string& dllPath);
};