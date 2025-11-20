#include <windows.h>
#include <tlhelp32.h>
#include <string.h>
#include <stdlib.h>
#include <string> // Cần để lấy đường dẫn đầy đủ

// --- Hàm này tự động lấy đường dẫn đầy đủ của DLL.dll ---
// Nó giả định DLL.dll nằm cùng thư mục với Injector.exe
std::string GetFullDllPath(const char* dllName)
{
    char injectorPath[MAX_PATH];
    GetModuleFileNameA(NULL, injectorPath, MAX_PATH);

    // Xóa tên "Injector.exe" để lấy tên thư mục
    char* lastSlash = strrchr(injectorPath, '\\');
    if (lastSlash)
    {
        *(lastSlash + 1) = '\0';
    }

    // Nối tên thư mục với tên DLL
    std::string fullPath = injectorPath;
    fullPath += dllName;
    return fullPath;
}

// --- Hàm GetProcessIdByName của bạn (Giữ nguyên) ---
DWORD GetProcessIdByName(const char* processName)
{
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (Process32First(snapshot, &entry) == TRUE)
    {
        while (Process32Next(snapshot, &entry) == TRUE)
        {
            char exeFileAnsi[MAX_PATH];
            size_t charsConverted = 0;
            wcstombs_s(&charsConverted, exeFileAnsi, MAX_PATH, entry.szExeFile, MAX_PATH);
            if (_stricmp(exeFileAnsi, processName) == 0)
            {
                CloseHandle(snapshot);
                return entry.th32ProcessID;
            }
        }
    }
    CloseHandle(snapshot);
    return 0;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
    LPSTR lpCmdLine, int nCmdShow)
{
    // --- SỬA LỖI ĐƯỜNG DẪN ---
    const char* dllName = "DLLTest.dll";
    std::string fullDllPath = GetFullDllPath(dllName); // Tự động lấy đường dẫn đầy đủ
    const char* gameExeName = "ac_client.exe";
    // -----------------

    DWORD pid = 0;
    HANDLE hProcess = NULL;

    while (true)
    {
        pid = GetProcessIdByName(gameExeName);
        if (pid != 0)
        {
            hProcess = OpenProcess(
                PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
                PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
                FALSE,
                pid
            );

            // --- THÊM BÁO LỖI 1 ---
            if (hProcess == NULL)
            {
                MessageBoxA(NULL, "Loi: OpenProcess that bai! (Hay chay bang Admin?)", "Injector Error", MB_OK | MB_ICONERROR);
                break; // Thoát
            }

            LPVOID remoteMemory = VirtualAllocEx(hProcess, NULL, fullDllPath.length() + 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

            // --- THÊM BÁO LỖI 2 ---
            if (remoteMemory == NULL)
            {
                MessageBoxA(NULL, "Loi: VirtualAllocEx that bai!", "Injector Error", MB_OK | MB_ICONERROR);
                CloseHandle(hProcess);
                break;
            }

            // --- THÊM BÁO LỖI 3 ---
            // Sử dụng fullDllPath.c_str() để lấy chuỗi char*
            if (!WriteProcessMemory(hProcess, remoteMemory, fullDllPath.c_str(), fullDllPath.length() + 1, NULL))
            {
                MessageBoxA(NULL, "Loi: WriteProcessMemory that bai!", "Injector Error", MB_OK | MB_ICONERROR);
                VirtualFreeEx(hProcess, remoteMemory, 0, MEM_RELEASE);
                CloseHandle(hProcess);
                break;
            }

            LPVOID loadLibraryAddr = (LPVOID)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA");
            HANDLE hRemoteThread = CreateRemoteThread(hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)loadLibraryAddr, remoteMemory, 0, NULL);

            // --- THÊM BÁO LỖI 4 ---
            if (hRemoteThread == NULL)
            {
                MessageBoxA(NULL, "Loi: CreateRemoteThread that bai! (Antivirus?)", "Injector Error", MB_OK | MB_ICONERROR);
            }
            else
            {
                WaitForSingleObject(hRemoteThread, INFINITE);
                CloseHandle(hRemoteThread);
            }

            VirtualFreeEx(hProcess, remoteMemory, 0, MEM_RELEASE);
            CloseHandle(hProcess);
            break; // Đã xong (dù thành công hay thất bại), thoát vòng lặp
        }

        Sleep(1000); // Giảm thời gian chờ xuống 1 giây
    }

    return 0;
}