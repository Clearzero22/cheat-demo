#include <windows.h>
#include <tlhelp32.h>
#include <iostream>
#include <string>
#include <vector>

// --- util ---
DWORD FindProcessId(const wchar_t* name) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32W pe = { sizeof(pe) };
    DWORD pid = 0;
    for (BOOL ok = Process32FirstW(hSnap, &pe); ok; ok = Process32NextW(hSnap, &pe)) {
        if (_wcsicmp(pe.szExeFile, name) == 0) {
            pid = pe.th32ProcessID;
            break;
        }
    }
    CloseHandle(hSnap);
    return pid;
}

std::wstring GetFullPath(const std::string& relative) {
    char full[MAX_PATH];
    GetFullPathNameA(relative.c_str(), MAX_PATH, full, NULL);
    int len = MultiByteToWideChar(CP_ACP, 0, full, -1, NULL, 0);
    std::wstring wpath(len, L'\0');
    MultiByteToWideChar(CP_ACP, 0, full, -1, &wpath[0], len);
    wpath.resize(len - 1);
    return wpath;
}

// --- inject via LoadLibraryW ---
bool Inject(DWORD pid, const std::wstring& dllPath) {
    HANDLE hProcess = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
        PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE, pid
    );
    if (!hProcess) {
        std::cerr << "[-] OpenProcess failed, error=" << GetLastError() << std::endl;
        return false;
    }

    size_t pathSize = (dllPath.size() + 1) * sizeof(wchar_t);
    LPVOID pRemotePath = VirtualAllocEx(hProcess, NULL, pathSize,
                                        MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!pRemotePath) {
        std::cerr << "[-] VirtualAllocEx failed" << std::endl;
        CloseHandle(hProcess);
        return false;
    }
    WriteProcessMemory(hProcess, pRemotePath, dllPath.c_str(), pathSize, NULL);

    LPVOID pLoadLib = (LPVOID)GetProcAddress(
        GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"
    );
    HANDLE hThread = CreateRemoteThread(
        hProcess, NULL, 0,
        (LPTHREAD_START_ROUTINE)pLoadLib,
        pRemotePath, 0, NULL
    );
    if (!hThread) {
        std::cerr << "[-] CreateRemoteThread failed, error=" << GetLastError() << std::endl;
        VirtualFreeEx(hProcess, pRemotePath, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    WaitForSingleObject(hThread, INFINITE);

    DWORD exitCode = 0;
    GetExitCodeThread(hThread, &exitCode);

    VirtualFreeEx(hProcess, pRemotePath, 0, MEM_RELEASE);
    CloseHandle(hThread);
    CloseHandle(hProcess);

    std::cout << "[+] LoadLibraryW returned 0x" << std::hex << exitCode << std::dec << std::endl;
    return exitCode != 0;
}

// --- entry ---
int main(int argc, char* argv[]) {
    std::cout << "=== Cheat Demo: Injector ===" << std::endl;

    std::string procName = (argc > 1) ? argv[1] : "test_target.exe";
    std::string dllName  = (argc > 2) ? argv[2] : "cheat_dll.dll";

    std::wstring wProcName(procName.begin(), procName.end());

    DWORD pid = FindProcessId(wProcName.c_str());
    if (!pid) {
        std::cerr << "[-] Process not found: " << procName << std::endl;
        std::cerr << "    Please start " << procName << " first" << std::endl;
        return 1;
    }
    std::cout << "[+] Target: " << procName << " (PID: " << pid << ")" << std::endl;

    std::wstring dllPath = GetFullPath(dllName);
    std::wcout << L"[+] DLL path: " << dllPath << std::endl;

    if (Inject(pid, dllPath)) {
        std::cout << "[+] Injection successful!" << std::endl;
    } else {
        std::cerr << "[-] Injection failed" << std::endl;
        return 1;
    }

    return 0;
}
