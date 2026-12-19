#pragma once
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <string>
#include <vector>
#include "network.hpp"

class GUI {
public:
    static GUI& get();
    bool initialize(HINSTANCE hInst);
    int run();
    void shutdown();

private:
    HWND hwnd = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    IDXGISwapChain* swapChain = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;

    std::vector<CheatInfo> cheats;
    int selectedCheat = -1;
    float progress = 0.0f;
    std::string statusText = "Готов";
    int activeTab = 0;
    float snowX[80], snowY[80], snowSpeed[80], snowSize[80];
    float animTime = 0.0f;

    bool createDevice();
    void destroyDevice();
    void render();
    void renderSnow();
    void renderMainPanel();
    void renderCheatList();
    void renderButtons();
    void updateCheats();
    void drawText(const std::string& text, float x, float y, float scale, DWORD color);
    void drawRect(float x, float y, float w, float h, DWORD color);
    void drawGradientRect(float x, float y, float w, float h, DWORD c1, DWORD c2);
    void drawTextCentered(const std::string& text, float cx, float y, float scale, DWORD color);
    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    static GUI* instance;
};