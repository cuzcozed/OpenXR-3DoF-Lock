#include <windows.h>
#include "shared.h"

static ControlBlock* g_cb          = nullptr;
static HWND          g_hwnd        = nullptr;
static HWND          g_btnLock     = nullptr;
static HWND          g_statusLabel = nullptr;
static HWND          g_layerLabel  = nullptr;

static void updateUI() {
    if (!g_cb) return;
    const bool on = g_cb->enabled != 0;
    SetWindowTextW(g_btnLock, on ? L"Unlock   (Ctrl+Alt+F11)" : L"Lock   (Ctrl+Alt+F11)");
    SetWindowTextW(g_statusLabel, on ? L"Status: LOCKED" : L"Status: UNLOCKED");
    SetWindowTextW(g_layerLabel, g_cb->layerAttached ? L"Layer: CONNECTED" : L"Layer: not attached");
}

static void toggleLock() {
    if (!g_cb) return;
    InterlockedExchange(&g_cb->enabled, !g_cb->enabled);
    InterlockedIncrement(&g_cb->generation);
    updateUI();
}

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g_btnLock = CreateWindowW(L"BUTTON", L"Lock   (Ctrl+Alt+F11)",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 20, 20, 260, 40, h, (HMENU)1, nullptr, nullptr);
        g_statusLabel = CreateWindowW(L"STATIC", L"Status: UNLOCKED",
            WS_CHILD | WS_VISIBLE, 20, 80, 260, 20, h, nullptr, nullptr, nullptr);
        g_layerLabel = CreateWindowW(L"STATIC", L"Layer: not attached",
            WS_CHILD | WS_VISIBLE, 20, 105, 260, 20, h, nullptr, nullptr, nullptr);
        RegisterHotKey(h, 1, MOD_CONTROL | MOD_ALT, VK_F11);
        SetTimer(h, 1, 500, nullptr);
        updateUI();
        return 0;
    case WM_HOTKEY:  if (wp == 1) { toggleLock(); return 0; } break;
    case WM_COMMAND: if (LOWORD(wp) == 1) { toggleLock(); return 0; } break;
    case WM_TIMER:   if (wp == 1) { updateUI(); return 0; } break;
    case WM_DESTROY:
        UnregisterHotKey(h, 1); KillTimer(h, 1); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, GetSharedMemSecurityAttributes(), PAGE_READWRITE, 0, sizeof(ControlBlock), kSharedMemName);
    if (!h) { MessageBoxW(nullptr, L"Could not open shared memory.",
        L"OpenXR 3DoF Lock", MB_ICONERROR); return 1; }
    g_cb = static_cast<ControlBlock*>(
        MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(ControlBlock)));
    CloseHandle(h);
    if (!g_cb) return 2;
    if (g_cb->generation == 0 && g_cb->enabled == 0 && g_cb->layerAttached == 0)
        InterlockedExchange(&g_cb->generation, 1);

    WNDCLASSW wc{};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = L"OpenXR3DoFLockPanel";
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    RegisterClassW(&wc);

    g_hwnd = CreateWindowW(L"OpenXR3DoFLockPanel", L"OpenXR 3DoF Lock",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 320, 170,
        nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return 3;

    ShowWindow(g_hwnd, nShow);
    UpdateWindow(g_hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    UnmapViewOfFile(g_cb);
    return 0;
}
