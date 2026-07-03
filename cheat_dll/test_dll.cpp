// Minimal test DLL - no Lua, just pipe server
#include <windows.h>
#include <string>
#include <thread>
#include <cstdio>

void PipeServer() {
    const wchar_t* PIPE_NAME = L"\\\\.\\pipe\\cheat_pipe";
    while (true) {
        HANDLE hPipe = CreateNamedPipeW(PIPE_NAME, PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES, 1024, 1024, 0, NULL);
        if (hPipe == INVALID_HANDLE_VALUE) { Sleep(1000); continue; }
        if (!ConnectNamedPipe(hPipe, NULL)) { CloseHandle(hPipe); continue; }

        char buf[256] = {0};
        DWORD read;
        if (ReadFile(hPipe, buf, sizeof(buf) - 1, &read, NULL)) {
            buf[read] = '\0';
            const char* reply = "OK";
            DWORD written;
            WriteFile(hPipe, reply, (DWORD)strlen(reply) + 1, &written, NULL);
        }
        DisconnectNamedPipe(hPipe);
        CloseHandle(hPipe);
    }
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        std::thread(PipeServer).detach();
    }
    return TRUE;
}
