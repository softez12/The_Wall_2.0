#include "gui.hpp"
#include "config.hpp"
#include "injector.hpp"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cmath>
#include <ctime>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

GUI* GUI::instance = nullptr;

static ID3D11VertexShader* g_vs = nullptr;
static ID3D11PixelShader* g_ps = nullptr;
static ID3D11InputLayout* g_layout = nullptr;
static ID3D11Buffer* g_vb = nullptr;
static ID3D11Buffer* g_cb = nullptr;
static ID3D11BlendState* g_blend = nullptr;
static ID3D11RasterizerState* g_rs = nullptr;

// Шейдеры
static const char* VSH = R"(
cbuffer CB : register(b0) {
    float2 screenSize;
    float2 _pad;
};
struct VS_IN { float2 pos : POSITION; float4 col : COLOR; };
struct PS_IN { float4 pos : SV_POSITION; float4 col : COLOR; };
PS_IN main(VS_IN i) {
    PS_IN o;
    float2 ndc = float2(i.pos.x / screenSize.x * 2.0 - 1.0, 1.0 - i.pos.y / screenSize.y * 2.0);
    o.pos = float4(ndc, 0, 1);
    o.col = i.col;
    return o;
}
)";

static const char* PSH = R"(
struct PS_IN { float4 pos : SV_POSITION; float4 col : COLOR; };
float4 main(PS_IN i) : SV_TARGET { return i.col; }
)";

struct Vertex { float x, y; float r, g, b, a; };
struct CB { float sw, sh, px, py; };

static DWORD toColor(float r, float g, float b, float a = 1.0f) {
    return 0;
}

static Vertex makeV(float x, float y, DWORD col) {
    Vertex v;
    v.x = x; v.y = y;
    v.r = ((col >> 16) & 0xFF) / 255.0f;
    v.g = ((col >> 8) & 0xFF) / 255.0f;
    v.b = (col & 0xFF) / 255.0f;
    v.a = ((col >> 24) & 0xFF) / 255.0f;
    return v;
}

bool GUI::initialize(HINSTANCE hInst) {
    instance = this;
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)CreateSolidBrush(RGB(10, 15, 25));
    wc.lpszClassName = L"CSP2Launcher";
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    RECT rc = {0, 0, 900, 620};
    AdjustWindowRect(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    hwnd = CreateWindowExW(0, L"CSP2Launcher", L"CSP2 Launcher — New Year Edition",
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                           200, 150, rc.right - rc.left, rc.bottom - rc.top,
                           NULL, NULL, hInst, NULL);
    if (!hwnd) return false;

    if (!createDevice()) return false;

    // Инициализация снежинок
    srand((unsigned)time(nullptr));
    for (int i = 0; i < 80; i++) {
        snowX[i] = (float)(rand() % 900);
        snowY[i] = (float)(rand() % 620);
        snowSpeed[i] = 0.3f + (rand() % 100) / 100.0f;
        snowSize[i] = 2.0f + (rand() % 4);
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    // Автозагрузка манифеста
    updateCheats();
    return true;
}

bool GUI::createDevice() {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 900;
    sd.BufferDesc.Height = 620;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL fl;
    const D3D_FEATURE_LEVEL fls[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0,
                                                fls, 2, D3D11_SDK_VERSION, &sd, &swapChain,
                                                &device, &fl, &context);
    if (FAILED(hr)) return false;

    ID3D11Texture2D* back = nullptr;
    swapChain->GetBuffer(0, IID_PPV_ARGS(&back));
    device->CreateRenderTargetView(back, NULL, &rtv);
    back->Release();

    // Шейдеры
    ID3DBlob *vsBlob, *psBlob, *errBlob;
    D3DCompile(VSH, strlen(VSH), NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &errBlob);
    device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &g_vs);

    D3DCompile(PSH, strlen(PSH), NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, &errBlob);
    device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &g_ps);

    D3D11_INPUT_ELEMENT_DESC ied[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0}
    };
    device->CreateInputLayout(ied, 2, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_layout);
    vsBlob->Release(); psBlob->Release();

    // Vertex buffer
    D3D11_BUFFER_DESC bd = {};
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.ByteWidth = sizeof(Vertex) * 6 * 1024; // до 1024 квадов
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    device->CreateBuffer(&bd, NULL, &g_vb);

    // Constant buffer
    D3D11_BUFFER_DESC cbd = {};
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.ByteWidth = sizeof(CB);
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    device->CreateBuffer(&cbd, NULL, &g_cb);

    // Blend
    D3D11_BLEND_DESC bld = {};
    bld.RenderTarget[0].BlendEnable = TRUE;
    bld.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bld.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bld.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bld.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bld.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bld.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    device->CreateBlendState(&bld, &g_blend);

    // Rasterizer (no culling)
    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    device->CreateRasterizerState(&rd, &g_rs);
    return true;
}

void GUI::destroyDevice() {
    if (g_vb) { g_vb->Release(); g_vb = nullptr; }
    if (g_cb) { g_cb->Release(); g_cb = nullptr; }
    if (g_blend) { g_blend->Release(); g_blend = nullptr; }
    if (g_rs) { g_rs->Release(); g_rs = nullptr; }
    if (g_layout) { g_layout->Release(); g_layout = nullptr; }
    if (g_vs) { g_vs->Release(); g_vs = nullptr; }
    if (g_ps) { g_ps->Release(); g_ps = nullptr; }
    if (rtv) { rtv->Release(); rtv = nullptr; }
    if (swapChain) { swapChain->Release(); swapChain = nullptr; }
    if (context) { context->Release(); context = nullptr; }
    if (device) { device->Release(); device = nullptr; }
}

void GUI::drawRect(float x, float y, float w, float h, DWORD color) {
    // рисуем через вершины
    static std::vector<Vertex> verts;
    verts.clear();
    verts.push_back(makeV(x, y, color));
    verts.push_back(makeV(x + w, y, color));
    verts.push_back(makeV(x + w, y + h, color));
    verts.push_back(makeV(x, y, color));
    verts.push_back(makeV(x + w, y + h, color));
    verts.push_back(makeV(x, y + h, color));

    D3D11_MAPPED_SUBRESOURCE ms;
    context->Map(g_vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
    memcpy(ms.pData, verts.data(), verts.size() * sizeof(Vertex));
    context->Unmap(g_vb, 0);

    UINT stride = sizeof(Vertex), offset = 0;
    context->IASetVertexBuffers(0, 1, &g_vb, &stride, &offset);
    context->IASetInputLayout(g_layout);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(g_vs, NULL, 0);
    context->PSSetShader(g_ps, NULL, 0);
    context->Draw(6, 0);
}

void GUI::drawGradientRect(float x, float y, float w, float h, DWORD c1, DWORD c2) {
    static std::vector<Vertex> verts;
    verts.clear();
    // левая сторона c1, правая c2
    verts.push_back(makeV(x, y, c1));
    verts.push_back(makeV(x + w, y, c2));
    verts.push_back(makeV(x + w, y + h, c2));
    verts.push_back(makeV(x, y, c1));
    verts.push_back(makeV(x + w, y + h, c2));
    verts.push_back(makeV(x, y + h, c1));

    D3D11_MAPPED_SUBRESOURCE ms;
    context->Map(g_vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
    memcpy(ms.pData, verts.data(), verts.size() * sizeof(Vertex));
    context->Unmap(g_vb, 0);

    UINT stride = sizeof(Vertex), offset = 0;
    context->IASetVertexBuffers(0, 1, &g_vb, &stride, &offset);
    context->IASetInputLayout(g_layout);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(g_vs, NULL, 0);
    context->PSSetShader(g_ps, NULL, 0);
    context->Draw(6, 0);
}

void GUI::drawText(const std::string& text, float x, float y, float scale, DWORD color) {
    // рисуем через GDI в текстуру — но проще: используем GDI напрямую в окно
    // Для простоты используем GDI-отрисовку поверх D3D (через BeginPaint не выйдет)
    // Так что используем DrawTextW на HDC окна после Present — но это мерцает.
    // Лучше: рисуем через спрайты. Но для простоты — GDI через собственный HDC.
    // Решение: кэшируем текст в битмап. Слишком сложно для одного файла.
    // Используем простой подход: DrawTextW на HDC окна после Present.
    // (мерцание минимально при 60fps и двойной буферизации)
    HDC hdc = GetDC(hwnd);
    if (!hdc) return;
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF));
    HFONT font = CreateFontW((int)(14 * scale), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT old = (HFONT)SelectObject(hdc, font);
    std::wstring wtext(text.begin(), text.end());
    RECT rc = {(LONG)x, (LONG)y, (LONG)x + 800, (LONG)y + 60};
    DrawTextW(hdc, wtext.c_str(), -1, &rc, DT_LEFT | DT_NOCLIP | DT_SINGLELINE);
    SelectObject(hdc, old);
    DeleteObject(font);
    ReleaseDC(hwnd, hdc);
}

void GUI::drawTextCentered(const std::string& text, float cx, float y, float scale, DWORD color) {
    HDC hdc = GetDC(hwnd);
    if (!hdc) return;
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF));
    HFONT font = CreateFontW((int)(14 * scale), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT old = (HFONT)SelectObject(hdc, font);
    std::wstring wtext(text.begin(), text.end());
    RECT rc = {(LONG)(cx - 400), (LONG)y, (LONG)(cx + 400), (LONG)y + 60};
    DrawTextW(hdc, wtext.c_str(), -1, &rc, DT_CENTER | DT_NOCLIP | DT_SINGLELINE);
    SelectObject(hdc, old);
    DeleteObject(font);
    ReleaseDC(hwnd, hdc);
}

void GUI::renderSnow() {
    for (int i = 0; i < 80; i++) {
        snowY[i] += snowSpeed[i];
        snowX[i] += sinf(animTime + i) * 0.3f;
        if (snowY[i] > 620) { snowY[i] = -5; snowX[i] = (float)(rand() % 900); }
        if (snowX[i] < 0) snowX[i] = 900;
        if (snowX[i] > 900) snowX[i] = 0;
        DWORD alpha = (DWORD)(180 + (i % 3) * 30);
        DWORD col = (alpha << 24) | 0xFFFFFF;
        drawRect(snowX[i], snowY[i], snowSize[i], snowSize[i], col);
    }
}

void GUI::renderMainPanel() {
    // Градиентный фон: тёмно-синий -> чёрный
    drawGradientRect(0, 0, 900, 620, 0xFF0A1428, 0xFF050810);

    // Верхняя панель
    drawGradientRect(0, 0, 900, 60, 0xFF1A2A4A, 0xFF0D1A30);
    drawRect(0, 60, 900, 1, 0xFF3A5A8A);

    // Заголовок
    drawTextCentered("CSP2 LAUNCHER", 450, 15, 1.6f, 0xFFFFFFFF);
    drawTextCentered("* New Year Edition *", 450, 42, 0.9f, 0xFF88CCFF);

    // Левая панель — список читов
    drawRect(20, 80, 400, 420, 0x80102030);
    drawRect(20, 80, 400, 1, 0xFF3A5A8A);
    drawRect(20, 499, 400, 1, 0xFF3A5A8A);
    drawText("Доступные читы", 30, 88, 1.0f, 0xFFAADDFF);

    // Список
    for (size_t i = 0; i < cheats.size(); i++) {
        float y = 115 + i * 48;
        DWORD bg = (i == (size_t)selectedCheat) ? 0xFF2A4A7A : 0xFF152535;
        drawRect(28, y, 384, 42, bg);
        drawRect(28, y, 3, 42, (i == (size_t)selectedCheat) ? 0xFF66CCFF : 0xFF3A5A8A);

        drawText(cheats[i].name, 40, y + 4, 1.0f, 0xFFE0F0FF);
        std::string sub = "v" + cheats[i].version + (cheats[i].installed ? "  [установлен]" : "  [не установлен]");
        drawText(sub, 40, y + 24, 0.75f, cheats[i].installed ? 0xFF88FF88 : 0xFF8899AA);
    }

    // Правая панель — детали
    drawRect(440, 80, 440, 420, 0x80102030);
    drawRect(440, 80, 440, 1, 0xFF3A5A8A);
    drawRect(440, 499, 440, 1, 0xFF3A5A8A);
    drawText("Информация", 450, 88, 1.0f, 0xFFAADDFF);

    if (selectedCheat >= 0 && selectedCheat < (int)cheats.size()) {
        auto& c = cheats[selectedCheat];
        drawText(c.name, 460, 120, 1.3f, 0xFFFFFFFF);
        drawText("Версия: " + c.version, 460, 160, 0.95f, 0xFFAADDFF);
        drawText("Статус: " + std::string(c.installed ? "установлен" : "не установлен"), 460, 185, 0.95f,
                 c.installed ? 0xFF88FF88 : 0xFFFFAA88);
        drawText("Описание:", 460, 215, 0.95f, 0xFFAADDFF);
        drawText(c.description, 460, 240, 0.85f, 0xFFCCDDEE);
    } else {
        drawText("Выбери чит слева", 460, 120, 1.0f, 0xFF667788);
    }

    // Нижняя панель — кнопки
    drawRect(0, 520, 900, 100, 0xFF0A1428);
    drawRect(0, 520, 900, 1, 0xFF3A5A8A);

    // Кнопка "Обновить"
    drawGradientRect(20, 540, 200, 50, 0xFF1A4A7A, 0xFF0D2A4A);
    drawRect(20, 540, 200, 1, 0xFF3A7AAA);
    drawTextCentered("Обновить список", 120, 556, 1.0f, 0xFFFFFFFF);

    // Кнопка "Установить"
    drawGradientRect(240, 540, 200, 50, 0xFF1A7A3A, 0xFF0D4A1A);
    drawRect(240, 540, 200, 1, 0xFF3AAA5A);
    drawTextCentered("Установить", 340, 556, 1.0f, 0xFFFFFFFF);

    // Кнопка "Инжект"
    drawGradientRect(460, 540, 200, 50, 0xFF7A1A1A, 0xFF4A0D0D);
    drawRect(460, 540, 200, 1, 0xFFAA3A3A);
    drawTextCentered("Инжект в CS2", 560, 556, 1.0f, 0xFFFFFFFF);

    // Кнопка "Настройки"
    drawGradientRect(680, 540, 200, 50, 0xFF4A4A1A, 0xFF2A2A0D);
    drawRect(680, 540, 200, 1, 0xFF8A8A3A);
    drawTextCentered("Настройки", 780, 556, 1.0f, 0xFFFFFFFF);

    // Статус
    drawText(statusText, 20, 600, 0.85f, 0xFF88AACC);

    // Прогресс-бар
    if (progress > 0.0f) {
        drawRect(20, 595, 860, 4, 0xFF1A2A3A);
        drawRect(20, 595, 860 * progress, 4, 0xFF66CCFF);
    }
}

void GUI::render() {
    float clearCol[4] = { 0.03f, 0.05f, 0.10f, 1.0f };
    context->ClearRenderTargetView(rtv, clearCol);
    context->OMSetRenderTargets(1, &rtv, NULL);

    D3D11_VIEWPORT vp = {};
    vp.Width = 900; vp.Height = 620;
    vp.MinDepth = 0; vp.MaxDepth = 1;
    context->RSSetViewports(1, &vp);

    CB cb = { 900.0f, 620.0f, 0, 0 };
    D3D11_MAPPED_SUBRESOURCE ms;
    context->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms);
    memcpy(ms.pData, &cb, sizeof(cb));
    context->Unmap(g_cb, 0);
    context->VSSetConstantBuffers(0, 1, &g_cb);

    float blendFactor[4] = {0, 0, 0, 0};
    context->OMSetBlendState(g_blend, blendFactor, 0xFFFFFFFF);
    context->RSSetState(g_rs);

    renderMainPanel();
    renderSnow();

    swapChain->Present(1, 0);
}

void GUI::updateCheats() {
    statusText = "Загрузка манифеста...";
    auto& cfg = Config::get();
    cheats = Network::fetchManifest(cfg.serverUrl, cfg.manifestFile);
    for (auto& c : cheats) {
        std::string localFile = cfg.savePath + "\\cheats\\" + c.name + ".dll";
        c.localPath = localFile;
        c.installed = GetFileAttributesA(localFile.c_str()) != INVALID_FILE_ATTRIBUTES;
    }
    statusText = cheats.empty() ? "Манифест не загружен" : "Загружено читов: " + std::to_string(cheats.size());
}

int GUI::run() {
    MSG msg = {};
    while (msg.message != WM_QUIT) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        animTime += 0.016f;
        render();
        Sleep(16);
    }
    return (int)msg.wParam;
}

LRESULT CALLBACK GUI::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_LBUTTONDOWN: {
            int x = LOWORD(lp), y = HIWORD(lp);
            auto& g = GUI::get();
            // Клик по списку
            for (size_t i = 0; i < g.cheats.size(); i++) {
                int ry = 115 + (int)i * 48;
                if (x >= 28 && x <= 412 && y >= ry && y <= ry + 42) {
                    g.selectedCheat = (int)i;
                    return 0;
                }
            }
            // Кнопка "Обновить"
            if (x >= 20 && x <= 220 && y >= 540 && y <= 590) {
                g.updateCheats();
                return 0;
            }
            // Кнопка "Установить"
            if (x >= 240 && x <= 440 && y >= 540 && y <= 590) {
                if (g.selectedCheat >= 0 && g.selectedCheat < (int)g.cheats.size()) {
                    auto& c = g.cheats[g.selectedCheat];
                    auto& cfg = Config::get();
                    std::string dir = cfg.savePath + "\\cheats";
                    CreateDirectoryA(dir.c_str(), NULL);
                    g.statusText = "Скачивание " + c.name + "...";
                    g.progress = 0.3f;
                    if (Network::downloadFile(c.downloadUrl, c.localPath)) {
                        g.progress = 1.0f;
                        c.installed = true;
                        g.statusText = "Установлен: " + c.name;
                        // проверка хеша
                        std::string h = Network::sha256File(c.localPath);
                        if (!c.hash.empty() && _stricmp(h.c_str(), c.hash.c_str()) != 0) {
                            g.statusText = "ОШИБКА: хеш не совпал";
                        }
                    } else {
                        g.statusText = "Ошибка скачивания";
                    }
                    g.progress = 0.0f;
                }
                return 0;
            }
            // Кнопка "Инжект"
            if (x >= 460 && x <= 660 && y >= 540 && y <= 590) {
                if (g.selectedCheat >= 0 && g.selectedCheat < (int)g.cheats.size()) {
                    auto& c = g.cheats[g.selectedCheat];
                    if (!c.installed) {
                        g.statusText = "Чит не установлен";
                    } else {
                        auto& cfg = Config::get();
                        DWORD pid = Injector::getProcessId(cfg.gameProcess);
                        if (!pid) {
                            g.statusText = "CS2 не запущен";
                        } else {
                            g.statusText = "Инжект...";
                            bool ok = Injector::inject(cfg.gameProcess, c.localPath);
                            g.statusText = ok ? "Инжект успешен" : "Ошибка инжекта";
                        }
                    }
                }
                return 0;
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_F5) {
                GUI::get().updateCheats();
                return 0;
            }
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

GUI& GUI::get() {
    static GUI g;
    return g;
}

void GUI::shutdown() {
    destroyDevice();
    if (hwnd) { DestroyWindow(hwnd); hwnd = nullptr; }
}