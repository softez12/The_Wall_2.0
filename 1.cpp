#pragma once
#include <string>

struct Config {
    std::string serverUrl;      // https://example.com/cheats/
    std::string manifestFile;   // manifest.json
    std::string gameProcess;    // cs2.exe
    std::string dllName;        // cheat.dll
    std::string injectMethod;   // "LoadLibrary" or "ManualMap"
    int theme;                  // 0 = newyear
    bool autoUpdate;
    std::string savePath;       // %APPDATA%\CSP2Launcher

    static Config& get();
    void load();
    void save();
};