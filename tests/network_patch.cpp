#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "../src/network_patch.h"

#include <cstdio>
#include <cstring>

void Log(const char*) {}

int main() {
    using mfchax::HomeLanPatchResult;
    using mfchax::PatchHomeLanPrefixes;
    constexpr unsigned char original[] = {0, 0, 169, 254, 192, 168};
    constexpr unsigned char enabled[] = {0, 0, 169, 254, 0, 0};
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    auto* page = static_cast<unsigned char*>(VirtualAlloc(
        nullptr, info.dwPageSize * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!page) return 1;
    int failures = 0;
    const auto check = [&](bool success, const char* name) {
        if (!success) { std::fprintf(stderr, "%s failed\n", name); ++failures; }
    };
    std::memset(page, 0xA5, info.dwPageSize);
    auto* table = page + 32;
    std::memcpy(table, original, sizeof(original));
    DWORD ignored = 0;
    if (!VirtualProtect(page, info.dwPageSize, PAGE_READONLY, &ignored)) return 2;
    check(PatchHomeLanPrefixes(table, 6) == HomeLanPatchResult::Applied, "read-only table patch");
    check(std::memcmp(table, enabled, 6) == 0 && table[-1] == 0xA5 && table[6] == 0xA5,
          "reserved ranges and surrounding memory preserved");
    MEMORY_BASIC_INFORMATION region{};
    VirtualQuery(table, &region, sizeof(region));
    check(region.Protect == PAGE_READONLY, "page protection restored");
    check(PatchHomeLanPrefixes(table, 6) == HomeLanPatchResult::AlreadyApplied,
          "external Spice patch accepted without a second write");

    if (!VirtualProtect(page, info.dwPageSize, PAGE_READWRITE, &ignored)) return 3;
    std::memcpy(table, original, 6);
    table[2] = 168;
    check(PatchHomeLanPrefixes(table, 6) == HomeLanPatchResult::UnexpectedTable && table[4] == 192,
          "unexpected build table untouched");
    check(PatchHomeLanPrefixes(nullptr, 6) == HomeLanPatchResult::UnexpectedTable,
          "null table rejected");
    check(PatchHomeLanPrefixes(table, 5) == HomeLanPatchResult::UnexpectedTable,
          "truncated table rejected");
    if (!VirtualProtect(page + info.dwPageSize, info.dwPageSize, PAGE_NOACCESS, &ignored)) return 4;
    check(PatchHomeLanPrefixes(page + info.dwPageSize, 6) == HomeLanPatchResult::UnexpectedTable,
          "unreadable page rejected");
    check(PatchHomeLanPrefixes(page + info.dwPageSize - 2, 6) == HomeLanPatchResult::UnexpectedTable,
          "table crossing inaccessible page rejected");
    VirtualFree(page, 0, MEM_RELEASE);
    return failures ? 5 : 0;
}
