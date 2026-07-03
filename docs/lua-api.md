# cheat_dll Lua API Reference

## Overview

`cheat_dll` registers 12 C functions into the Lua 5.4 VM at initialization, plus 6 pre-computed global variables for shared memory access. The script `scripts/main.lua` defines `on_command(cmd)` and `on_tick()` which are called by the DLL.

---

## Pre-set Globals

These are computed by `PushSharedStateToLua()` in `dllmain.cpp` before the script loads, based on the address returned by `MapViewOfFile` on `Local\CheatDemo_GS`.

| Global | Type | Value | Points to |
|--------|------|-------|-----------|
| `GS_ADDR` | integer | base address | GameState struct base |
| `HP_ADDR` | integer | base + 0 | `int32_t hp` |
| `AMMO_ADDR` | integer | base + 4 | `int32_t ammo` |
| `SPEED_ADDR` | integer | base + 8 | `float speed` |
| `POS_X_ADDR` | integer | base + 12 | `int32_t x` |
| `POS_Y_ADDR` | integer | base + 16 | `int32_t y` |

All values are 64-bit integers (`LUA_INTEGER = long long` on MSVC x64).

---

## Memory Read/Write

### `WriteInt(addr, value)`

Write a 32-bit signed integer to any readable/writable address in the target process.

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Target memory address |
| `value` | integer | 32-bit value to write (truncated if larger) |

**Returns:** nothing

```lua
WriteInt(HP_ADDR, 999999)          -- set HP
WriteInt(HP_ADDR + 4, 9999)       -- set Ammo (manual offset)
WriteInt(0x7FF6A1B2C000, 0x90)   -- patch code at absolute address
```

**C++ implementation** (`lua_api.cpp:20`):
```cpp
*(int32_t*)addr = val;
```

---

### `ReadInt(addr)`

Read a 32-bit signed integer from any readable address.

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Target memory address |

**Returns:** `integer` — the 32-bit value at that address

```lua
local hp = ReadInt(HP_ADDR)
local x  = ReadInt(POS_X_ADDR)
```

---

### `WriteFloat(addr, value)`

Write a 32-bit float to any address.

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Target memory address |
| `value` | number | Float value to write |

**Returns:** nothing

```lua
WriteFloat(SPEED_ADDR, 3.0)
WriteFloat(SPEED_ADDR + 8, 100.5)  -- write past speed (padding)
```

---

### `ReadFloat(addr)`

Read a 32-bit float from any readable address.

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Target memory address |

**Returns:** `number` — the float value at that address

```lua
local speed = ReadFloat(SPEED_ADDR)
```

---

### `WriteString(addr, str)`

Write a null-terminated ASCII string to memory (includes the trailing `\0`).

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Target memory address |
| `str` | string | Null-terminated string to write |

**Returns:** nothing

```lua
WriteString(addr, "Hello")
WriteString(GetModuleBase("test_target.exe") + 0x1000, "CheatEngine")
```

**Note:** The string must fit in writable memory at `addr`. No bounds checking.

---

### `ReadString(addr)`

Read a null-terminated ASCII string from memory.

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Target memory address |

**Returns:** `string` — the string starting at that address (up to first `\0`)

```lua
local name = ReadString(0x7FF6A1B20000)
```

**Note:** Reads until a null byte. Dangerous if the address doesn't point to a valid string — may read far or crash on unmapped memory.

---

### `WriteBytes(addr, data)`

Write raw bytes to memory. The data string can contain null bytes (`\0`) and arbitrary binary data.

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Target memory address |
| `data` | string | Raw bytes to write (preserves embedded nulls) |

**Returns:** nothing

```lua
-- NOP out 5 bytes at a function entry
WriteBytes(0x7FF6A1B20000, "\x90\x90\x90\x90\x90")

-- Write a shellcode stub
WriteBytes(alloc_addr, "\x48\x31\xC0\xC3")  -- xor rax,rax; ret
```

**C++ implementation** (`lua_api.cpp:62`):
```cpp
memcpy((void*)addr, bytes, len);
```

---

## Code Modification

### `Nop(addr, len)`

Fill a region of memory with `0x90` (x86 NOP instruction). Changes page protection to `PAGE_EXECUTE_READWRITE` automatically.

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Starting address |
| `len` | integer | Number of bytes to NOP |

**Returns:** nothing

```lua
-- NOP out a 10-byte function call
Nop(0x7FF6A1B20000, 10)
```

**C++ implementation** (`lua_api.cpp:50`):
```cpp
VirtualProtect((void*)addr, len, PAGE_EXECUTE_READWRITE, &old);
memset((void*)addr, 0x90, len);
VirtualProtect((void*)addr, len, old, &old);
```

---

## Memory Management

### `Allocate(size)`

Allocate a region of memory in the target process with `PAGE_EXECUTE_READWRITE` protection (readable, writable, executable).

| Param | Type | Description |
|-------|------|-------------|
| `size` | integer | Number of bytes to allocate |

**Returns:** `integer` — base address of the allocated memory, or `0` if allocation fails

```lua
local buf = Allocate(1024)
if buf ~= 0 then
    WriteInt(buf, 12345)
    Free(buf)
end
```

**C++ implementation** (`lua_api.cpp:101`):
```cpp
VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
```

---

### `Free(addr)`

Release memory previously allocated with `Allocate`.

| Param | Type | Description |
|-------|------|-------------|
| `addr` | integer | Address returned by `Allocate` |

**Returns:** nothing

```lua
Free(buf)
```

**C++ implementation** (`lua_api.cpp:108`):
```cpp
VirtualFree((void*)addr, 0, MEM_RELEASE);
```

---

## Module & System

### `GetModuleBase(name)`

Get the base address of a loaded module (DLL or EXE) in the target process.

| Param | Type | Description |
|-------|------|-------------|
| `name` | string | Module name (e.g. `"test_target.exe"`, `"kernel32.dll"`) |

**Returns:** `integer` — module base address. Falls back to `GetModuleHandleA(NULL)` if the named module is not found.

```lua
local base = GetModuleBase("test_target.exe")
local kernel32 = GetModuleBase("kernel32.dll")
```

---

### `MessageBox(text)`

Display a Win32 message box from within the Lua script. Useful for debugging.

| Param | Type | Description |
|-------|------|-------------|
| `text` | string | Message text |

**Returns:** nothing

```lua
MessageBox("Hello from injected DLL!")
```

---

## Script Callbacks

### `on_command(cmd)`

Called by the DLL's pipe server whenever a command string is received from the named pipe.

| Param | Type | Description |
|-------|------|-------------|
| `cmd` | string | Command string (without null terminator) |

The pipe server calls `CallLua("on_command", cmd)` and always replies `"OK"` regardless of what the function does.

```lua
function on_command(cmd)
    if cmd == "god" then
        WriteInt(HP_ADDR, 999999)
    end
end
```

---

### `on_tick()`

Called approximately every 1 second by the `TickThread`. Uses the same Lua mutex as `on_command`, so it will never run concurrently with pipe commands.

```lua
function on_tick()
    local hp = ReadInt(HP_ADDR)
    if hp < 50000 then
        WriteInt(HP_ADDR, 999999)
    end
end
```

**Note:** The tick thread is detached at startup. If `on_tick` is not defined, the call is silently skipped.

---

## Lua's Built-in Standard Libraries

Because `luaL_openlibs(g_L)` is called during initialization, all Lua 5.4 standard libraries are available:

| Library | Common Functions | Use |
|---------|-----------------|-----|
| `math` | `math.random`, `math.floor` | Calculations |
| `string` | `string.format`, `string.byte` | String manipulation |
| `table` | `table.insert`, `table.sort` | Data structures |
| `io` | `io.open`, `io.lines` | **File I/O** (runs in target process) |
| `os` | `os.date`, `os.clock` | Time & system info |

```lua
-- Example: save state to file
function on_command(cmd)
    if cmd == "save" then
        local f = io.open("C:\\temp\\state.txt", "w")
        f:write(string.format("HP=%d AMMO=%d\n", ReadInt(HP_ADDR), ReadInt(AMMO_ADDR)))
        f:close()
    end
end
```

**⚠️ Security note:** `io` and `os` libraries run in the **target process**, not the injector/console. Any file operations use the target's permissions and working directory.

---

## Memory Layout: GameState

```
Offset  Size  Type    Field
------  ----  ------  -----
 0       4    int32   hp
 4       4    int32   ammo
 8       4    float   speed
12       4    int32   x          (position)
16       4    int32   y          (position)
-------
Total: 20 bytes
```

The `pad[2]` field was replaced by `x, y` in v1.0.0. Total struct size unchanged (20 bytes).

---

## Error Handling

All Lua errors (type mismatches, nil values, etc.) are caught by `lua_pcall` in `CallLua` and logged via `OutputDebugStringA`. The pipe server always replies `"OK"` to the client regardless of Lua errors.

If `InitSharedState()` fails (shared memory not found), all pre-set globals (`HP_ADDR`, etc.) are **0**. The script should guard against this:

```lua
function on_command(cmd)
    if HP_ADDR == 0 then return end
    -- ... normal processing
end
```

---

## Thread Safety

| Thread | What it does | Uses Lua? |
|--------|-------------|-----------|
| **PipeServer** | Reads pipe, calls `on_command` | Yes (mutex) |
| **TickThread** | Sleeps 1s, calls `on_tick` | Yes (mutex) |

Both threads share `std::mutex g_luaMutex`. `on_tick` and `on_command` will never run concurrently.
