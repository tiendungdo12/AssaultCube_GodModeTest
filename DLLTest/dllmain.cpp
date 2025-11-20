#include "pch.h"
#include <windows.h>
#include <tlhelp32.h>

void PatchBytes(LPVOID targetAddress, const char* patch, size_t patchSize)
{
    DWORD oldProtect;
    if (VirtualProtect(targetAddress, patchSize, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        memcpy(targetAddress, patch, patchSize);
        VirtualProtect(targetAddress, patchSize, oldProtect, &oldProtect);
    }
}

DWORD WINAPI MainHookThread(LPVOID lpParam)
{
    // 1. Lấy địa chỉ
    DWORD baseAddress = (DWORD)GetModuleHandleA("ac_client.exe");
    if (baseAddress == 0) return 1;

    DWORD pPlayerObjectStatic_Address = baseAddress + 0x195404;
    LPVOID targetAddress = (LPVOID)(baseAddress + 0x1C223);
    DWORD returnJmpAddress = baseAddress + 0x1C228;

    // 2. Cấp phát Code Cave
    const size_t caveSize = 100;
    LPVOID codeCaveAddress = VirtualAlloc(NULL, caveSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (codeCaveAddress == NULL) return 1;

    // 3. Khuôn Code Cave
    BYTE codeCaveTemplate[] = {
        // --- 1. Lưu thanh ghi ---
        0x50,                               // PUSH EAX
        0x53,                               // PUSH EBX

        // --- 2. Lấy PlayerObject của "TÔI" ---
        0xBB, 0xAA, 0xAA, 0xAA, 0xAA,       // MOV EBX, 0xAAAAAAAA (Placeholder P5 Addr)
        0x8B, 0x1B,                         // MOV EBX, [EBX]

        // --- 3. Tính "EBX của TÔI" ---
        0x8D, 0x9B, 0xE8, 0x00, 0x00, 0x00, // LEA EBX, [EBX + 0xE8] (EC - 4)

        // --- 4. So sánh ---
        // SỬA LỖI (FIX): [ESP+8] (SAI) -> [ESP] (ĐÚNG)
        0x3B, 0x5C, 0x24, 0x00,             // CMP EBX, [ESP]
        0x5B,                               // POP EBX
        0x58,                               // POP EAX
        0x74, 0x09,                         // JE skip_damage (+9 bytes)

        // --- 5. (Nếu là BOT) Thực thi code gốc ---
        0x29, 0x73, 0x04,                   // SUB [EBX+04], ESI
        0x8B, 0xC6,                         // MOV EAX, ESI
        0xEB, 0x02,                         // JMP short return_gate (+2 bytes)

        // --- 6. (Nếu là "TÔI") Bỏ qua ---
    // skip_damage:
        0x8B, 0xC6,                         // MOV EAX, ESI

        // --- 7. Quay về (Dùng PUSH + RET) ---
    // return_gate:
        0x68, 0xBB, 0xBB, 0xBB, 0xBB,       // PUSH 0xBBBBBBBB (Placeholder Return Addr)
        0xC3                                // RET
    };

    const size_t codeSize = sizeof(codeCaveTemplate); // Kích thước là 39 bytes

    // 4. Vá Khuôn (Patch Template)

    // Vá P5 Address (Offset +3)
    memcpy(&codeCaveTemplate[3], &pPlayerObjectStatic_Address, 4);

    // Vá Return Address (Offset +33, như bạn đã sửa)
    memcpy(&codeCaveTemplate[33], &returnJmpAddress, 4);

    // 5. Ghi vào Game
    HANDLE hProcess = OpenProcess(PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, GetCurrentProcessId());
    if (hProcess) {
        WriteProcessMemory(hProcess, codeCaveAddress, codeCaveTemplate, codeSize, NULL);
        CloseHandle(hProcess);
    }

    // 6. Vá Game (JMP đến Code Cave)
    DWORD relativeOffset = (DWORD)codeCaveAddress - (DWORD)targetAddress - 5;
    char jmpPatch[5];
    jmpPatch[0] = (char)0xE9;
    memcpy(&jmpPatch[1], &relativeOffset, 4);

    PatchBytes(targetAddress, jmpPatch, 5);

    MessageBoxA(NULL, "God Mode Activated!", "Success", MB_OK);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
        CloseHandle(CreateThread(NULL, 0, MainHookThread, hModule, 0, NULL));
    return TRUE;
}