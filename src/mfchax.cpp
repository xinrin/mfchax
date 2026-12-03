#include "features.h"

#include <MinHook.h>
#include <psapi.h>

#include <cstdio>
#include <cwchar>
#include <iterator>
#include <optional>

namespace {

std::optional<GameBuild> DetectBuild(HMODULE game) {
    MODULEINFO image{};
    if (!game || !K32GetModuleInformation(GetCurrentProcess(), game, &image, sizeof(image)) ||
        image.SizeOfImage < sizeof(IMAGE_DOS_HEADER) + sizeof(IMAGE_NT_HEADERS32)) {
        return std::nullopt;
    }
    const auto* base = reinterpret_cast<const unsigned char*>(game);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew < static_cast<LONG>(sizeof(IMAGE_DOS_HEADER)) ||
        static_cast<DWORD>(dos->e_lfanew) > image.SizeOfImage - sizeof(IMAGE_NT_HEADERS32)) {
        return std::nullopt;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        nt->FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER32) ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
        nt->OptionalHeader.SizeOfImage != image.SizeOfImage) {
        return std::nullopt;
    }
    struct Identity {
        GameBuild build;
        DWORD timestamp, entry_point, image_size;
    };
    constexpr Identity supported[] = {
        {GameBuild::KK9_2025082500, 0x68A42955, 0x00BCF4FF, 0x042D7000},
        {GameBuild::KK9_2025082501, 0x68A54B35, 0x00BCF3CF, 0x0426D000},
    };
    for (const auto& id : supported) {
        if (nt->FileHeader.TimeDateStamp == id.timestamp &&
            nt->OptionalHeader.AddressOfEntryPoint == id.entry_point && image.SizeOfImage == id.image_size) {
            return id.build;
        }
    }
    return std::nullopt;
}

bool ReadSwitch(const wchar_t* key, const wchar_t* path, const char* invalid,
                bool enabled_by_default = false) {
    wchar_t value[16]{};
    const auto size = GetPrivateProfileStringW(L"Patches", key, enabled_by_default ? L"1" : L"0", value,
                                              static_cast<DWORD>(std::size(value)), path);
    if (size == 1 && value[0] == L'1') {
        return true;
    }
    if (size != 1 || value[0] != L'0') {
        Log(invalid);
    }
    return false;
}

DWORD WINAPI Initialize(void*) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&Initialize), &self)) {
        Log("Could not pin the hook DLL.");
        return 0;
    }

    wchar_t ini[MAX_PATH]{};
    const auto len = GetModuleFileNameW(self, ini, static_cast<DWORD>(std::size(ini)));
    if (!len || len >= std::size(ini)) {
        Log("Could not locate mfchax.ini beside the DLL.");
        return 0;
    }
    auto* filename = std::wcsrchr(ini, L'\\');
    constexpr wchar_t kIniName[] = L"mfchax.ini";
    if (!filename || static_cast<std::size_t>(filename + 1 - ini) + std::size(kIniName) > std::size(ini)) {
        Log("Could not locate mfchax.ini beside the DLL.");
        return 0;
    }
    std::wmemcpy(filename + 1, kIniName, std::size(kIniName));

    const DWORD attributes = GetFileAttributesW(ini);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        Log("mfchax.ini is missing; patches are disabled.");
        return 0;
    }
    const bool timers = ReadSwitch(L"FreezeTimer", ini, "FreezeTimer must be 0 or 1; disabled.");
    const bool tiles = ReadSwitch(L"TileIndices", ini, "TileIndices must be 0 or 1; disabled.");
    const bool home_lan = ReadSwitch(L"AllowHomeLAN", ini, "AllowHomeLAN must be 0 or 1; disabled.", true);
    if (!timers && !tiles && !home_lan) {
        Log("All patches are disabled.");
        return 0;
    }

    const HMODULE game = GetModuleHandleW(L"system.dll");
    const auto build = DetectBuild(game);
    if (!build) {
        Log("Expected KK9 2025082500 or 2025082501 system.dll; no patches installed.");
        return 0;
    }
    Log(*build == GameBuild::KK9_2025082500 ? "Detected KK9 2025082500." : "Detected KK9 2025082501.");
    if (home_lan && !InstallHomeLAN(game, *build)) {
        Log("AllowHomeLAN could not be installed.");
    }
    if (!timers && !tiles) {
        return 0;
    }
    if (MH_Initialize() != MH_OK) {
        Log("Could not initialize MinHook.");
        return 0;
    }
    if (timers && !InstallTimers(game, *build)) {
        Log("FreezeTimer could not be installed.");
    }
    if (tiles && !InstallTileIndices(game, *build)) {
        Log("TileIndices could not be installed.");
    }
    return 0;
}

} // namespace

void Log(const char* message) {
    char line[400]{};
    std::snprintf(line, sizeof(line), "[mfchax] %s\n", message);
    OutputDebugStringA(line);
    std::fputs(line, stderr);
    std::fflush(stderr);
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        // MinHook suspends other threads; do this after the loader lock is released.
        const HANDLE worker = CreateThread(nullptr, 0, &Initialize, nullptr, 0, nullptr);
        if (worker) {
            CloseHandle(worker);
        } else {
            OutputDebugStringA("[mfchax] Could not start the initialization worker.\n");
        }
    }
    return TRUE;
}
