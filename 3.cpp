#include "config.hpp"
#include "json.hpp"
#include <fstream>
#include <windows.h>
#include <shlobj.h>

Config& Config::get() {
    static Config c;
    return c;
}

static std::string getAppData() {
    char path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_APPDATA, NULL, 0, path)))
        return std::string(path) + "\\CSP2Launcher";
    return "C:\\CSP2Launcher";
}

void Config::load() {
    savePath = getAppData();
    CreateDirectoryA(savePath.c_str(), NULL);
    std::string file = savePath + "\\config.json";
    std::ifstream f(file);
    if (!f) {
        serverUrl = "https://your-server.example/cheats/";
        manifestFile = "manifest.json";
        gameProcess = "cs2.exe";
        dllName = "cheat.dll";
        injectMethod = "LoadLibrary";
        theme = 0;
        autoUpdate = true;
        save();
        return;
    }
    std::string content((std::istreambuf_iterator<char>(f)), {});
    Json j = Json::parse(content);
    if (j["serverUrl"].isString()) serverUrl = j["serverUrl"].asString();
    if (j["manifestFile"].isString()) manifestFile = j["manifestFile"].asString();
    if (j["gameProcess"].isString()) gameProcess = j["gameProcess"].asString();
    if (j["dllName"].isString()) dllName = j["dllName"].asString();
    if (j["injectMethod"].isString()) injectMethod = j["injectMethod"].asString();
    if (j["theme"].isNumber()) theme = (int)j["theme"].asNumber();
    if (j["autoUpdate"].isBool()) autoUpdate = j["autoUpdate"].asBool();
}

void Config::save() {
    if (savePath.empty()) savePath = getAppData();
    CreateDirectoryA(savePath.c_str(), NULL);
    std::string file = savePath + "\\config.json";
    std::ofstream f(file);
    f << "{\n";
    f << "  \"serverUrl\": \"" << serverUrl << "\",\n";
    f << "  \"manifestFile\": \"" << manifestFile << "\",\n";
    f << "  \"gameProcess\": \"" << gameProcess << "\",\n";
    f << "  \"dllName\": \"" << dllName << "\",\n";
    f << "  \"injectMethod\": \"" << injectMethod << "\",\n";
    f << "  \"theme\": " << theme << ",\n";
    f << "  \"autoUpdate\": " << (autoUpdate ? "true" : "false") << "\n";
    f << "}\n";
}