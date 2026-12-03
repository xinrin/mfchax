#pragma once

#include <cstddef>
#include <cstdint>

#include "build.h"

namespace mfchax {

inline constexpr std::size_t kHomeLanPrefixTableSize = 6;

struct HomeLanBuild {
    std::uintptr_t nic_init_rva;
    std::uintptr_t prefix_table_rva;
};

inline constexpr HomeLanBuild kHomeLan2500{0x00B0B6A0, 0x01A15678};
inline constexpr HomeLanBuild kHomeLan2501{0x00B0B550, 0x01A15600};

constexpr const HomeLanBuild* HomeLanConfig(GameBuild build) {
    switch (build) {
    case GameBuild::KK9_2025082500:
        return &kHomeLan2500;
    case GameBuild::KK9_2025082501:
        return &kHomeLan2501;
    default:
        return nullptr;
    }
}

enum class HomeLanPatchResult { Applied, AlreadyApplied, UnexpectedTable, ProtectionError };

HomeLanPatchResult PatchHomeLanPrefixes(void* table, std::size_t size);

} // namespace mfchax
