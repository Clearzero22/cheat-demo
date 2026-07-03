@echo off
chcp 65001 >nul
title CheatDemo Build

echo === Cheat Demo Builder ===
echo.

set ARCH=%1
if "%ARCH%"=="" set ARCH=x64

echo [*] Architecture: %ARCH%
echo.

mkdir build 2>nul
pushd build

echo [*] Running CMake (%ARCH%)...
cmake .. -A %ARCH% -DCMAKE_BUILD_TYPE=Release
if %ERRORLEVEL% neq 0 (
    echo [-] CMake failed.
    popd
    pause
    exit /b 1
)

echo.
echo [*] Building...
cmake --build . --config Release
if %ERRORLEVEL% neq 0 (
    echo [-] Build failed.
    popd
    pause
    exit /b 1
)

popd

echo.
echo === Build Successful! ===
echo.
echo All outputs in: build\bin\Release\
echo.
echo Usage:
echo   1. Run test_target.exe        (double-click the window)
echo   2. injector test_target.exe cheat_dll.dll
echo   3. console.exe               (press F1~F5 in that window)
echo.
pause
