#pragma once

#include <cstddef>
#include <cstdint>

namespace mfchax {

inline constexpr std::uintptr_t kHomeLanPrefixTableRva = 0x01A15600;
inline constexpr std::size_t kHomeLanPrefixTableSize = 6;

enum class HomeLanPatchResult { Applied, AlreadyApplied, UnexpectedTable, ProtectionError };

HomeLanPatchResult PatchHomeLanPrefixes(void* table, std::size_t size);

} // namespace mfchax
