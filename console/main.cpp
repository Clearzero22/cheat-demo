#include <windows.h>
#include <iostream>
#include <string>
#include <thread>
#include <chrono>

// --- Pipe communication ---
bool SendCommand(const std::string& cmd) {
    HANDLE hPipe = CreateFileW(
        L"\\\\.\\pipe\\cheat_pipe",
        GENERIC_READ | GENERIC_WRITE,
        0, NULL, OPEN_EXISTING, 0, NULL
    );
    if (hPipe == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PIPE_BUSY) {
        }
        return false;
    }

    DWORD written;
    BOOL ok = WriteFile(hPipe, cmd.c_str(), (DWORD)cmd.size() + 1, &written, NULL);
    if (!ok) {
        CloseHandle(hPipe);
        return false;
    }

    char reply[64] = {0};
    DWORD read;
    if (ReadFile(hPipe, reply, sizeof(reply) - 1, &read, NULL)) {
        reply[read] = '\0';
    }

    CloseHandle(hPipe);
    return ok != FALSE;
}

// --- Hotkey monitor thread ---
void HotkeyThread() {
    while (true) {
        if (GetAsyncKeyState(VK_F1) & 1) {
            std::cout << "[F1] -> god" << std::endl;
            SendCommand("god");
        }
        if (GetAsyncKeyState(VK_F2) & 1) {
            std::cout << "[F2] -> ammo" << std::endl;
            SendCommand("ammo");
        }
        if (GetAsyncKeyState(VK_F3) & 1) {
            std::cout << "[F3] -> speed" << std::endl;
            SendCommand("speed");
        }
        if (GetAsyncKeyState(VK_F4) & 1) {
            std::cout << "[F4] -> teleport" << std::endl;
            SendCommand("teleport");
        }
        if (GetAsyncKeyState(VK_F5) & 1) {
            std::cout << "[F5] -> show_status" << std::endl;
            SendCommand("show_status");
        }

        if (GetAsyncKeyState(VK_ESCAPE) & 1) {
            std::cout << "[ESC] exit" << std::endl;
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

// --- entry ---
int main() {
    std::cout <<
        "=================================\n"
        "   Cheat Demo - Control Console\n"
        "=================================\n"
        "  F1  = God Mode\n"
        "  F2  = Ammo 999\n"
        "  F3  = Speed 3x (toggle)\n"
        "  F4  = Teleport\n"
        "  F5  = Show Status\n"
        "  ESC = Exit\n"
        "=================================\n" << std::flush;

    for (int i = 0; i < 10; ++i) {
        if (SendCommand("ping")) {
            std::cout << "[+] Connected to DLL" << std::endl;
            break;
        }
        std::cout << "[*] Waiting for DLL..." << std::endl;
        Sleep(500);
    }

    HotkeyThread();
    return 0;
}
