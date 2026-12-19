#include "gui.hpp"
#include "config.hpp"
#include <windows.h>
#include <shellapi.h>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uxtheme.lib")

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    // Применяем DPI-awareness
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    // Загружаем конфиг
    Config::get().load();

    // Инициализация GUI
    auto& gui = GUI::get();
    if (!gui.initialize(hInst)) {
        MessageBoxW(NULL, L"Не удалось инициализировать GUI", L"Ошибка", MB_ICONERROR);
        return 1;
    }

    int ret = gui.run();
    gui.shutdown();
    return ret;
}