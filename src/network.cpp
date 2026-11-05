#include "features.h"
#include "network_patch.h"

#include <cstring>

namespace mfchax {

HomeLanPatchResult PatchHomeLanPrefixes(void* table, std::size_t size) {
    // nic_init rejects these two-octet prefixes before doing connectivity checks.
    constexpr std::uint8_t original[] = {0, 0, 169, 254, 192, 168};
    constexpr std::uint8_t enabled[] = {0, 0, 169, 254, 0, 0};
    if (!table || size != sizeof(original)) {
        return HomeLanPatchResult::UnexpectedTable;
    }
    MEMORY_BASIC_INFORMATION region{};
    const auto address = reinterpret_cast<std::uintptr_t>(table);
    if (!VirtualQuery(table, &region, sizeof(region)) || region.State != MEM_COMMIT ||
        (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
        address - reinterpret_cast<std::uintptr_t>(region.BaseAddress) > region.RegionSize ||
        size > region.RegionSize - (address - reinterpret_cast<std::uintptr_t>(region.BaseAddress))) {
        return HomeLanPatchResult::UnexpectedTable;
    }
    if (std::memcmp(table, enabled, size) == 0) {
        return HomeLanPatchResult::AlreadyApplied;
    }
    if (std::memcmp(table, original, size) != 0) {
        return HomeLanPatchResult::UnexpectedTable;
    }

    auto* prefix = static_cast<std::uint8_t*>(table) + 4;
    DWORD protection = 0;
    if (!VirtualProtect(prefix, 2, PAGE_READWRITE, &protection)) {
        return HomeLanPatchResult::ProtectionError;
    }
    // Replace only 192.168 with a duplicate 0.0 entry; other checks stay intact.
    std::memcpy(prefix, enabled + 4, 2);
    DWORD ignored = 0;
    if (!VirtualProtect(prefix, 2, protection, &ignored)) {
        return HomeLanPatchResult::ProtectionError;
    }
    return HomeLanPatchResult::Applied;
}

} // namespace mfchax

bool InstallHomeLAN(HMODULE game) {
    // The caller has already validated the complete PE identity and image size.
    auto* table = reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(game) +
                                        mfchax::kHomeLanPrefixTableRva);
    switch (mfchax::PatchHomeLanPrefixes(table, mfchax::kHomeLanPrefixTableSize)) {
    case mfchax::HomeLanPatchResult::Applied:
        Log("AllowHomeLAN: 192.168 networks accepted by the startup NIC check.");
        return true;
    case mfchax::HomeLanPatchResult::AlreadyApplied:
        Log("AllowHomeLAN: compatible LAN patch already active.");
        return true;
    case mfchax::HomeLanPatchResult::UnexpectedTable:
        Log("AllowHomeLAN: unexpected or unreadable NIC prefix table; no patch applied.");
        return false;
    case mfchax::HomeLanPatchResult::ProtectionError:
        Log("AllowHomeLAN: unable to update or restore prefix table protection.");
        return false;
    }
    return false;
}
