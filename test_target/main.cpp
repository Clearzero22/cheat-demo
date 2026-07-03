#include <windows.h>
#include <stdio.h>
#include <string>
#include <cstdint>

#pragma region "Game State (simulated game memory)"
struct GameState {
    int32_t hp;
    int32_t ammo;
    float   speed;
    int32_t x;   // position X
    int32_t y;   // position Y
};

const char* SHARED_MEM_NAME = "Local\\CheatDemo_GS";

HANDLE    g_hMap  = NULL;
GameState* g_pState = NULL;

bool InitSharedState() {
    g_hMap = CreateFileMappingA(
        INVALID_HANDLE_VALUE, NULL,
        PAGE_READWRITE, 0, sizeof(GameState),
        SHARED_MEM_NAME
    );
    if (!g_hMap) return false;

    g_pState = (GameState*)MapViewOfFile(
        g_hMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(GameState)
    );
    if (!g_pState) {
        CloseHandle(g_hMap);
        return false;
    }
    return true;
}
#pragma endregion

#pragma region "Window"
const char* WND_CLASS = "CheatDemoTarget";
const char* WND_TITLE = "Cheat Demo - Target Process";

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(hWnd, msg, wParam, lParam);
}

HWND CreateMainWindow(HINSTANCE hInst) {
    WNDCLASSEXA wc = { sizeof(wc) };
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = WND_CLASS;
    RegisterClassExA(&wc);

    HWND hWnd = CreateWindowExA(
        0, WND_CLASS, WND_TITLE,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        100, 100, 420, 300,
        NULL, NULL, hInst, NULL
    );
    return hWnd;
}
#pragma endregion

#pragma region "Timer - refresh window title with current state"
void CALLBACK UpdateTimer(HWND hWnd, UINT, UINT_PTR, DWORD) {
    if (!g_pState) return;

    char buf[256];
    snprintf(buf, sizeof(buf),
        "HP: %-6d  Ammo: %-4d  Speed: %.1fx  Pos: (%d,%d)  |  State @ 0x%p",
        g_pState->hp, g_pState->ammo, g_pState->speed,
        g_pState->x, g_pState->y,
        (void*)g_pState
    );
    SetWindowTextA(hWnd, buf);
}
#pragma endregion

#pragma region "WinMain"
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nShow) {
    if (!InitSharedState()) {
        MessageBoxA(NULL, "Failed to create shared memory", "Error", MB_ICONERROR);
        return 1;
    }

    g_pState->hp    = 100;
    g_pState->ammo  = 30;
    g_pState->speed = 1.0f;
    g_pState->x     = 0;
    g_pState->y     = 0;

    HWND hWnd = CreateMainWindow(hInst);
    if (!hWnd) return 1;

    ShowWindow(hWnd, nShow);

    SetTimer(hWnd, 1, 200, UpdateTimer);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    if (g_pState) UnmapViewOfFile(g_pState);
    if (g_hMap)   CloseHandle(g_hMap);

    return 0;
}
#pragma endregion
