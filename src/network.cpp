#include "features.h"
#include "network_patch.h"

#include <cstring>

namespace {

bool VerifyNicPrefixReader(HMODULE game, const mfchax::HomeLanBuild& build) {
    constexpr std::uint8_t kNicPrefix[] = {0x55, 0x8b, 0xec, 0x81, 0xec, 0x48, 0x03, 0x00, 0x00};
    constexpr std::uint8_t kPairCount[] = {0x83, 0x7d, 0xe4, 0x03};
    constexpr std::uint8_t kFirstLoad[] = {0x0f, 0xb6, 0x84, 0x50};
    constexpr std::uint8_t kSecondLoad[] = {0x0f, 0xb6, 0x94, 0x42};
    const auto base = reinterpret_cast<std::uintptr_t>(game);
    const auto* nic = reinterpret_cast<const std::uint8_t*>(base + build.nic_init_rva);
    if (GetProcAddress(game, "?nic_init@@YAEXZ") != reinterpret_cast<FARPROC>(nic) ||
        std::memcmp(nic, kNicPrefix, sizeof(kNicPrefix)) != 0 ||
        std::memcmp(nic + 0x139, kPairCount, sizeof(kPairCount)) != 0 ||
        std::memcmp(nic + 0x162, kFirstLoad, sizeof(kFirstLoad)) != 0 ||
        std::memcmp(nic + 0x191, kSecondLoad, sizeof(kSecondLoad)) != 0) {
        return false;
    }
    std::uint32_t first_table = 0;
    std::uint32_t second_table = 0;
    std::memcpy(&first_table, nic + 0x166, sizeof(first_table));
    std::memcpy(&second_table, nic + 0x195, sizeof(second_table));
    // These indexed absolute operands have already received the PE base relocation.
    return first_table == base + build.prefix_table_rva && second_table == first_table;
}

} // namespace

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

bool InstallHomeLAN(HMODULE game, GameBuild build) {
    // The caller has already validated the complete PE identity and image size.
    const auto* config = mfchax::HomeLanConfig(build);
    if (!game || !config || !VerifyNicPrefixReader(game, *config)) {
        Log("AllowHomeLAN: the NIC prefix reader did not match; no patch applied.");
        return false;
    }
    auto* table = reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(game) +
                                        config->prefix_table_rva);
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
