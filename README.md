# Cheat Demo

A Windows cheat engine demo framework — DLL injection, Lua scripting, named pipe communication, and shared memory.

## Architecture

```
console.exe ──pipe──> cheat_dll.dll ──Lua──> scripts/main.lua
                         │                        │
                         ▼                        ▼
                    shared memory GameState    HP_ADDR/AMMO_ADDR/SPEED_ADDR
                         │
                         ▼
                   test_target.exe (game window)
```

## Build

```bash
cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

## Run

```bash
cd build/bin/Release

# 1. Start target
test_target.exe

# 2. Inject DLL (requires admin or inject via PowerShell with explicit PID)
injector.exe <PID>

# 3. Launch console (F1=god, F2=ammo, F3=speed, ESC=exit)
console.exe
```

## Projects

| Project | Description |
|---------|-------------|
| `test_target` | Simulated game — shows HP/Ammo/Speed in window title |
| `cheat_dll` | Injected DLL — Lua 5.4 VM + pipe server + memory R/W API |
| `console` | Pipe client — F1-F5 hotkeys to send commands |
| `injector` | `CreateRemoteThread` + `LoadLibraryW` injector |
| `scripts/main.lua` | User-editable cheat logic per game |

## Lua API (registered by cheat_dll)

See [docs/lua-api.md](docs/lua-api.md) for full reference.

| Function | Description |
|----------|-------------|
| `WriteInt(addr, val)` | Write 32-bit int to memory |
| `ReadInt(addr)` | Read 32-bit int from memory |
| `WriteFloat(addr, val)` | Write float to memory |
| `ReadFloat(addr)` | Read float from memory |
| `Nop(addr, len)` | Fill bytes with 0x90 |
| `WriteBytes(addr, str)` | Write raw bytes |
| `GetModuleBase(name)` | Get module base address |

Pre-set Lua globals: `GS_ADDR`, `HP_ADDR`, `AMMO_ADDR`, `SPEED_ADDR`.

## Commands (handled by main.lua)

| Command | Effect |
|---------|--------|
| `god` | HP→999999, Ammo→9999, Speed→3.0x |
| `ammo` | Ammo→999 |
| `speed` | Speed toggle 1.0x ↔ 3.0x |
| `teleport` | Position to (500,300) |
| `show_status` | Read all fields (visible on title) |

## Auto-Heal

`on_tick()` runs every 1 second — if HP drops below 50000, it auto-restores to 999999.

## Notes

- Windows x64 only, MSVC 2022, Lua 5.4 embedded.
- Shared memory via `Local\CheatDemo_GS` file mapping.
- Pipe name: `\\.\pipe\cheat_pipe` (byte mode).
- Script path resolved relative to `cheat_dll.dll` location.
- Educational project — understand cheating to build better anti-cheat.
