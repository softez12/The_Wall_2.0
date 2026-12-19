#include "network.hpp"
#include "json.hpp"
#include <windows.h>
#include <winhttp.h>
#include <urlmon.h>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <wincrypt.h>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "urlmon.lib")
#pragma comment(lib, "crypt32.lib")

// Простой fetch через WinHTTP
std::string Network::fetchString(const std::string& url) {
    std::wstring wurl(url.begin(), url.end());
    HINTERNET hSession = WinHttpOpen(L"CSP2Launcher/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return "";

    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256], path[2048];
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(wurl.c_str(), (DWORD)wurl.size(), 0, &uc)) {
        WinHttpCloseHandle(hSession);
        return "";
    }

    HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return ""; }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path, NULL, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) { WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession); return ""; }

    WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    WinHttpReceiveResponse(hRequest, NULL);

    std::string result;
    DWORD dwSize = 0;
    do {
        DWORD dwDownloaded = 0;
        WinHttpQueryDataAvailable(hRequest, &dwSize);
        if (!dwSize) break;
        std::vector<char> buf(dwSize);
        WinHttpReadData(hRequest, buf.data(), dwSize, &dwDownloaded);
        result.append(buf.data(), dwDownloaded);
    } while (dwSize > 0);

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return result;
}

bool Network::downloadFile(const std::string& url, const std::string& outPath,
                           std::function<void(size_t, size_t)> progress) {
    std::wstring wurl(url.begin(), url.end());
    std::wstring wout(outPath.begin(), outPath.end());
    HRESULT hr = URLDownloadToFileW(NULL, wurl.c_str(), wout.c_str(), 0, NULL);
    return SUCCEEDED(hr);
}

std::vector<CheatInfo> Network::fetchManifest(const std::string& serverUrl, const std::string& manifestFile) {
    std::vector<CheatInfo> result;
    std::string url = serverUrl;
    if (!url.empty() && url.back() != '/') url += '/';
    url += manifestFile;
    std::string jsonStr = fetchString(url);
    if (jsonStr.empty()) return result;
    try {
        Json j = Json::parse(jsonStr);
        if (!j["cheats"].isArray()) return result;
        for (const auto& c : j["cheats"].asArray()) {
            CheatInfo info;
            info.name = c["name"].asString();
            info.version = c["version"].asString();
            info.downloadUrl = c["downloadUrl"].asString();
            info.hash = c["hash"].asString();
            info.description = c["description"].asString();
            info.installed = false;
            result.push_back(info);
        }
    } catch (...) {}
    return result;
}

std::string Network::sha256File(const std::string& path) {
    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    HANDLE hFile = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return "";
    if (!CryptAcquireContext(&hProv, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
        CloseHandle(hFile); return "";
    }
    if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
        CryptReleaseContext(hProv, 0); CloseHandle(hFile); return "";
    }
    BYTE buf[4096];
    DWORD dwRead = 0;
    while (ReadFile(hFile, buf, sizeof(buf), &dwRead, NULL) && dwRead > 0)
        CryptHashData(hHash, buf, dwRead, 0);
    BYTE hash[32];
    DWORD dwHashLen = 32;
    CryptGetHashParam(hHash, HP_HASHVAL, hash, &dwHashLen, 0);
    std::ostringstream oss;
    for (int i = 0; i < 32; i++)
        oss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);
    CloseHandle(hFile);
    return oss.str();
}