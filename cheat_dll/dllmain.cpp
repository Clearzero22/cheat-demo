#include <windows.h>
#include <string>
#include <thread>
#include <mutex>
#include <fstream>
#include <sstream>
#include <cstdint>
#include <cstdio>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

extern void RegisterLuaFunctions(lua_State* L);

static lua_State* g_L = nullptr;
static bool g_running = false;
static std::mutex g_luaMutex;

// Shared memory address (from test_target's file mapping)
static uintptr_t g_sharedStateAddr = 0;

// Script path for hot-reload
static std::string g_scriptPath;

bool InitLuaVM() {
    g_L = luaL_newstate();
    if (!g_L) return false;
    luaL_openlibs(g_L);
    RegisterLuaFunctions(g_L);
    return true;
}

void InitSharedState() {
    HANDLE hMap = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Local\\CheatDemo_GS");
    if (!hMap) return;
    void* ptr = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    CloseHandle(hMap);
    if (!ptr) return;
    g_sharedStateAddr = (uintptr_t)ptr;
}

void PushSharedStateToLua() {
    if (!g_L) return;
    std::lock_guard<std::mutex> lock(g_luaMutex);
    lua_pushinteger(g_L, (lua_Integer)g_sharedStateAddr);
    lua_setglobal(g_L, "GS_ADDR");
    // Also push pre-computed field addresses
    lua_pushinteger(g_L, (lua_Integer)(g_sharedStateAddr + 0));
    lua_setglobal(g_L, "HP_ADDR");
    lua_pushinteger(g_L, (lua_Integer)(g_sharedStateAddr + 4));
    lua_setglobal(g_L, "AMMO_ADDR");
    lua_pushinteger(g_L, (lua_Integer)(g_sharedStateAddr + 8));
    lua_setglobal(g_L, "SPEED_ADDR");
    lua_pushinteger(g_L, (lua_Integer)(g_sharedStateAddr + 12));
    lua_setglobal(g_L, "POS_X_ADDR");
    lua_pushinteger(g_L, (lua_Integer)(g_sharedStateAddr + 16));
    lua_setglobal(g_L, "POS_Y_ADDR");
}

bool LoadLuaScript(const std::string& path) {
    if (!g_L) return false;

    std::ifstream file(path);
    if (!file) {
        char buf[256];
        snprintf(buf, sizeof(buf), "cheat_dll: LoadLuaScript failed to open: %s\n", path.c_str());
        OutputDebugStringA(buf);
        return false;
    }

    std::stringstream ss;
    ss << file.rdbuf();
    std::string src = ss.str();

    std::lock_guard<std::mutex> lock(g_luaMutex);
    if (luaL_loadstring(g_L, src.c_str()) || lua_pcall(g_L, 0, 0, 0)) {
        const char* err = lua_tostring(g_L, -1);
        OutputDebugStringA(err);
        lua_pop(g_L, 1);
        return false;
    }
    return true;
}

std::string GetScriptPath(HMODULE hModule) {
    wchar_t dllPath[MAX_PATH];
    GetModuleFileNameW(hModule, dllPath, MAX_PATH);

    std::wstring dir(dllPath);
    size_t pos = dir.find_last_of(L'\\');
    if (pos != std::wstring::npos)
        dir.resize(pos + 1);
    std::wstring scriptPath = dir + L"scripts\\main.lua";

    int size = WideCharToMultiByte(CP_UTF8, 0, scriptPath.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string result(size - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, scriptPath.c_str(), -1, &result[0], size, nullptr, nullptr);
    return result;
}

// CallLua: returns nullptr on success, error string on failure
// Thread-safe (locks mutex). Error string is in a thread_local static buffer.
const char* CallLua(const char* func, const char* arg) {
    if (!g_L) return "Lua VM not initialized";

    thread_local char errBuf[512];
    std::lock_guard<std::mutex> lock(g_luaMutex);
    lua_getglobal(g_L, func);
    if (!lua_isfunction(g_L, -1)) {
        lua_pop(g_L, 1);
        snprintf(errBuf, sizeof(errBuf), "function '%s' not found", func);
        return errBuf;
    }
    if (arg) lua_pushstring(g_L, arg);
    if (lua_pcall(g_L, arg ? 1 : 0, 0, 0)) {
        const char* err = lua_tostring(g_L, -1);
        if (err) {
            snprintf(errBuf, sizeof(errBuf), "%s", err);
            lua_pop(g_L, 1);
            return errBuf;
        }
        lua_pop(g_L, 1);
    }
    return nullptr; // success
}

void TickThread() {
    while (g_running) {
        Sleep(1000);
        std::lock_guard<std::mutex> lock(g_luaMutex);
        lua_getglobal(g_L, "on_tick");
        if (lua_isfunction(g_L, -1)) {
            if (lua_pcall(g_L, 0, 0, 0)) {
                const char* err = lua_tostring(g_L, -1);
                OutputDebugStringA(err);
                lua_pop(g_L, 1);
            }
        } else {
            lua_pop(g_L, 1);
        }
    }
}

void PipeServer() {
    const wchar_t* PIPE_NAME = L"\\\\.\\pipe\\cheat_pipe";
    while (g_running) {
        HANDLE hPipe = CreateNamedPipeW(
            PIPE_NAME, PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES, 1024, 1024, 0, NULL
        );
        if (hPipe == INVALID_HANDLE_VALUE) { Sleep(1000); continue; }
        if (!ConnectNamedPipe(hPipe, NULL)) { CloseHandle(hPipe); continue; }

        // Inner loop: keep reading until client disconnects
        while (g_running) {
            char cmd[256] = {0};
            DWORD bytesRead;
            if (!ReadFile(hPipe, cmd, sizeof(cmd) - 1, &bytesRead, NULL))
                break; // client disconnected or error

            cmd[bytesRead] = '\0';
            size_t len = strlen(cmd);
            while (len > 0 && (cmd[len-1] == '\n' || cmd[len-1] == '\r'))
                cmd[--len] = '\0';

            const char* reply = "OK";

            // Reload command is handled by C++ (not Lua)
            if (strcmp(cmd, "reload") == 0) {
                if (!g_scriptPath.empty()) {
                    if (LoadLuaScript(g_scriptPath))
                        reply = "reload OK";
                    else
                        reply = "reload FAILED";
                } else {
                    reply = "reload: no script path";
                }
            } else {
                const char* luaErr = CallLua("on_command", cmd);
                if (luaErr) reply = luaErr;
            }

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
        g_running = true;

        if (!InitLuaVM()) {
            g_running = false;
            return FALSE;
        }

        // Open shared memory from test_target
        InitSharedState();

        // Expose GS_ADDR to Lua BEFORE loading script
        PushSharedStateToLua();

        // Load script from directory where cheat_dll.dll lives
        g_scriptPath = GetScriptPath(hModule);
        LoadLuaScript(g_scriptPath);

        // Start pipe server + tick thread
        std::thread(PipeServer).detach();
        std::thread(TickThread).detach();
    }
    else if (reason == DLL_PROCESS_DETACH) {
        g_running = false;
        if (g_L) { lua_close(g_L); g_L = nullptr; }
    }
    return TRUE;
}
