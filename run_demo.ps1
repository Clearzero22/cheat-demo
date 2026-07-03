param([switch]$NoWait)

$root = Split-Path $MyInvocation.MyCommand.Path -Parent
$bin = "$root\build\bin\Release"

Write-Host "=== Cheat Demo ===" -ForegroundColor Cyan
Write-Host ""

# 1. Start target
Write-Host "[1/3] Starting test_target.exe..." -NoNewline
$target = Start-Process "$bin\test_target.exe" -PassThru
Start-Sleep -Seconds 2
Write-Host " PID=$($target.Id)" -ForegroundColor Green

# 2. Inject DLL via PowerShell
Write-Host "[2/3] Injecting cheat_dll.dll..." -NoNewline
Add-Type @'
using System;using System.Runtime.InteropServices;public class Inj{
[DllImport("kernel32.dll")]static extern IntPtr OpenProcess(uint m,bool i,int p);
[DllImport("kernel32.dll")]static extern IntPtr VirtualAllocEx(IntPtr h,IntPtr a,uint s,uint t,uint p);
[DllImport("kernel32.dll")]static extern bool WriteProcessMemory(IntPtr h,IntPtr a,byte[] b,uint s,out uint w);
[DllImport("kernel32.dll")]static extern IntPtr GetProcAddress(IntPtr m,string n);
[DllImport("kernel32.dll")]static extern IntPtr GetModuleHandle(string n);
[DllImport("kernel32.dll")]static extern IntPtr CreateRemoteThread(IntPtr h,IntPtr a,uint s,IntPtr f,IntPtr p,uint f2,out uint t);
[DllImport("kernel32.dll")]static extern uint WaitForSingleObject(IntPtr h,uint m);
[DllImport("kernel32.dll")]static extern bool CloseHandle(IntPtr h);
public static bool Go(int pid,string dll){
var h=OpenProcess(0x1F0FFF,false,pid);if(h==IntPtr.Zero)return false;
var b=System.Text.Encoding.Unicode.GetBytes(dll+"\0");
var m=VirtualAllocEx(h,IntPtr.Zero,(uint)b.Length,0x3000,4);
uint w1=0;WriteProcessMemory(h,m,b,(uint)b.Length,out w1);
uint tid=0;var t=CreateRemoteThread(h,IntPtr.Zero,0,GetProcAddress(GetModuleHandle("kernel32.dll"),"LoadLibraryW"),m,0,out tid);
WaitForSingleObject(t,5000);CloseHandle(t);CloseHandle(h);return true;}}
'@
$ok = [Inj]::Go($target.Id, "$bin\cheat_dll.dll")
if (-not $ok) { Write-Host " FAILED" -ForegroundColor Red; exit 1 }
Start-Sleep -Seconds 1
Write-Host " OK" -ForegroundColor Green

# Verify
$proc = Get-Process -Id $target.Id -ErrorAction SilentlyContinue
if (-not $proc) { Write-Host "Process died!" -ForegroundColor Red; exit 1 }
Write-Host "       Title: $($proc.MainWindowTitle.Replace('  ',' '))" -ForegroundColor Gray

# 3. Launch console
Write-Host "[3/3] Launching console.exe..." -NoNewline
Start-Process "$bin\console.exe"
Write-Host " OK" -ForegroundColor Green

Write-Host ""
Write-Host "=== Controls ===" -ForegroundColor Cyan
Write-Host "  F1 = God Mode  (HP+Am+Sp)"
Write-Host "  F2 = Ammo 999"
Write-Host "  F3 = Speed toggle"
Write-Host "  F4 = Teleport to (500,300)"
Write-Host "  F5 = Show Status"
Write-Host "  ESC = Exit"
Write-Host ""

if (-not $NoWait) {
    Write-Host "Press any key to terminate..." -ForegroundColor DarkGray
    $null = $Host.UI.RawUI.ReadKey("NoEcho,IncludeKeyDown")
    $target.Kill()
    Get-Process console -ErrorAction SilentlyContinue | ForEach-Object { $_.Kill() }
}
