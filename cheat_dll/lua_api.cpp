#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cctype>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

// --- helper: write to any memory address (shmem is already writable) ---
template <typename T>
void WriteMemory(uintptr_t addr, T value) {
    *(T*)addr = value;
}

// --- Lua bindings ---

static int lua_WriteInt(lua_State* L) {
    uintptr_t addr = (uintptr_t)luaL_checkinteger(L, 1);
    int32_t   val  = (int32_t)luaL_checkinteger(L, 2);
    WriteMemory(addr, val);
    return 0;
}

static int lua_WriteFloat(lua_State* L) {
    uintptr_t addr = (uintptr_t)luaL_checkinteger(L, 1);
    float     val  = (float)luaL_checknumber(L, 2);
    WriteMemory(addr, val);
    return 0;
}

static int lua_ReadInt(lua_State* L) {
    uintptr_t addr = (uintptr_t)luaL_checkinteger(L, 1);
    lua_pushinteger(L, *(int32_t*)addr);
    return 1;
}

static int lua_ReadFloat(lua_State* L) {
    uintptr_t addr = (uintptr_t)luaL_checkinteger(L, 1);
    lua_pushnumber(L, *(float*)addr);
    return 1;
}

static int lua_Nop(lua_State* L) {
    uintptr_t addr  = (uintptr_t)luaL_checkinteger(L, 1);
    int       len   = (int)luaL_checkinteger(L, 2);
    DWORD oldProtect;
    VirtualProtect((LPVOID)addr, len, PAGE_EXECUTE_READWRITE, &oldProtect);
    memset((void*)addr, 0x90, len);
    VirtualProtect((LPVOID)addr, len, oldProtect, &oldProtect);
    return 0;
}

static int lua_WriteBytes(lua_State* L) {
    uintptr_t  addr  = (uintptr_t)luaL_checkinteger(L, 1);
    size_t     len;
    const char* bytes = luaL_checklstring(L, 2, &len);
    DWORD oldProtect;
    VirtualProtect((LPVOID)addr, len, PAGE_EXECUTE_READWRITE, &oldProtect);
    memcpy((void*)addr, bytes, len);
    VirtualProtect((LPVOID)addr, len, oldProtect, &oldProtect);
    return 0;
}

static int lua_MessageBox(lua_State* L) {
    const char* text = luaL_checkstring(L, 1);
    MessageBoxA(NULL, text, "Lua Script", MB_OK);
    return 0;
}

static int lua_GetModuleBase(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    HMODULE hMod = GetModuleHandleA(name);
    if (!hMod) {
        hMod = GetModuleHandleA(NULL);
    }
    lua_pushinteger(L, (uintptr_t)hMod);
    return 1;
}

static int lua_GetSharedState(lua_State* L) {
    HANDLE hMap = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Local\\CheatDemo_GS");
    if (!hMap) {
        lua_pushnil(L);
        return 1;
    }
    void* ptr = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    CloseHandle(hMap);
    if (!ptr) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushinteger(L, (uintptr_t)ptr);
    return 1;
}

// --- new: VirtualAlloc / VirtualFree ---
static int lua_Allocate(lua_State* L) {
    size_t size = (size_t)luaL_checkinteger(L, 1);
    void* ptr = VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    lua_pushinteger(L, (uintptr_t)ptr);
    return 1;
}

static int lua_Free(lua_State* L) {
    uintptr_t addr = (uintptr_t)luaL_checkinteger(L, 1);
    VirtualFree((void*)addr, 0, MEM_RELEASE);
    return 0;
}

// --- new: read/write strings ---
static int lua_ReadString(lua_State* L) {
    uintptr_t addr = (uintptr_t)luaL_checkinteger(L, 1);
    lua_pushstring(L, (const char*)addr);
    return 1;
}

static int lua_WriteString(lua_State* L) {
    uintptr_t addr = (uintptr_t)luaL_checkinteger(L, 1);
    const char* str = luaL_checkstring(L, 2);
    size_t len = strlen(str) + 1;
    memcpy((void*)addr, str, len);
    return 0;
}

// --- AobScan: search memory for byte pattern ---
// Pattern format: "48 8B 05 ?? ?? ?? ??"  (hex byte pairs, space separated, ?? = wildcard)
static int lua_AobScan(lua_State* L) {
    const char* patternStr = luaL_checkstring(L, 1);
    size_t patternLen = strlen(patternStr);

    // Parse pattern into bytes[] and mask[]
    uint8_t bytes[256];
    uint8_t mask[256];
    int len = 0;

    const char* p = patternStr;
    while (*p && len < 256) {
        // skip spaces
        while (*p == ' ') p++;
        if (!*p) break;

        if (p[0] == '?' && (p[1] == '?' || p[1] == ' ' || p[1] == '\0')) {
            bytes[len] = 0;
            mask[len] = 0; // wildcard
            len++;
            p += (p[1] == '?' ? 2 : 1);
        } else if (isxdigit(p[0]) && isxdigit(p[1])) {
            unsigned int v;
            sscanf_s(p, "%2x", &v);
            bytes[len] = (uint8_t)v;
            mask[len] = 1; // must match
            len++;
            p += 2;
        } else {
            return luaL_error(L, "AobScan: invalid pattern at '%s'", p);
        }
    }

    if (len == 0)
        return luaL_error(L, "AobScan: empty pattern");

    // Result table
    lua_newtable(L);
    int resultIdx = 1;

    // Walk memory regions
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uintptr_t addr = (uintptr_t)si.lpMinimumApplicationAddress;
    uintptr_t maxAddr = (uintptr_t)si.lpMaximumApplicationAddress;

    while (addr < maxAddr) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery((LPCVOID)addr, &mbi, sizeof(mbi)) == 0)
            break;

        // Check if region is committed and readable
        bool readable = (mbi.State == MEM_COMMIT) &&
            (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE |
             PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)) != 0;

            if (readable && mbi.RegionSize >= (SIZE_T)len) {
                uintptr_t scanStart = (uintptr_t)mbi.BaseAddress;
                uintptr_t scanEnd = scanStart + mbi.RegionSize - len;
                uint8_t* base = (uint8_t*)mbi.BaseAddress;

                for (uintptr_t s = scanStart; s <= scanEnd; s++) {
                    bool found = true;
                    __try {
                        for (int i = 0; i < len; i++) {
                            if (mask[i] && base[s - scanStart + i] != bytes[i]) {
                                found = false;
                                break;
                            }
                        }
                    } __except(EXCEPTION_EXECUTE_HANDLER) {
                        found = false;
                    }
                    if (found) {
                        lua_pushinteger(L, (lua_Integer)s);
                        lua_rawseti(L, -2, resultIdx++);
                    }
                }
            }

        addr += mbi.RegionSize;
    }

    return 1; // return the table
}

// --- debug: ping back a value ---
static int lua_TestAddr(lua_State* L) {
    lua_getglobal(L, "HP_ADDR");
    if (lua_isnil(L, -1)) {
        lua_pushstring(L, "HP_ADDR=nil");
    } else {
        char buf[64];
        snprintf(buf, sizeof(buf), "HP_ADDR=0x%llX", (unsigned long long)lua_tointeger(L, -1));
        lua_pushstring(L, buf);
    }
    return 1;
}

// --- register all functions ---
void RegisterLuaFunctions(lua_State* L) {
    lua_register(L, "WriteInt",       lua_WriteInt);
    lua_register(L, "WriteFloat",     lua_WriteFloat);
    lua_register(L, "ReadInt",        lua_ReadInt);
    lua_register(L, "ReadFloat",      lua_ReadFloat);
    lua_register(L, "Nop",            lua_Nop);
    lua_register(L, "WriteBytes",     lua_WriteBytes);
    lua_register(L, "MessageBox",     lua_MessageBox);
    lua_register(L, "GetModuleBase",  lua_GetModuleBase);
    lua_register(L, "GetSharedState", lua_GetSharedState);
    lua_register(L, "TestAddr",       lua_TestAddr);
    lua_register(L, "Allocate",       lua_Allocate);
    lua_register(L, "Free",           lua_Free);
    lua_register(L, "ReadString",     lua_ReadString);
    lua_register(L, "WriteString",    lua_WriteString);
    lua_register(L, "AobScan",        lua_AobScan);
}
