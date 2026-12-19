#pragma once
#include <string>
#include <vector>
#include <functional>

struct CheatInfo {
    std::string name;
    std::string version;
    std::string downloadUrl;
    std::string hash;       // sha256
    std::string description;
    bool installed;
    std::string localPath;
};

class Network {
public:
    static bool downloadFile(const std::string& url, const std::string& outPath,
                             std::function<void(size_t, size_t)> progress = nullptr);
    static std::string fetchString(const std::string& url);
    static std::vector<CheatInfo> fetchManifest(const std::string& serverUrl, const std::string& manifestFile);
    static std::string sha256File(const std::string& path);
};