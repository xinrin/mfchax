#include "features.h"
#include "tiles_art.h"

#include <MinHook.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <span>

#if defined(_MSC_VER)
#include <intrin.h>
#define MFC_NOINLINE __declspec(noinline)
#define MFC_RETURN_ADDRESS() _ReturnAddress()
#else
#define MFC_NOINLINE __attribute__((noinline))
#define MFC_RETURN_ADDRESS() __builtin_return_address(0)
#endif

namespace {

using UploadTexture = std::uint32_t(__cdecl*)(void*, std::uint32_t, std::uint32_t, std::uint32_t);

constexpr char kUploadExport[] = "?pcg_create_from_memory@@YAIPAXW4e_pcg_srcfmt@@II@Z";
constexpr std::uintptr_t kUploadRva = 0x468310;
constexpr std::size_t kTdxtHeaderSize = 0x40;
constexpr std::size_t kTdxtLengthOffset = 0x0c;
constexpr std::uint8_t kUploadPrefix[] = {
    0x55, 0x8b, 0xec, 0x8b, 0x45, 0x14, 0x50, 0x8b, 0x4d, 0x10, 0x51, 0x8b, 0x55, 0x0c,
};
// Both TXP2 loaders pass height, width, format, and TDXT payload + 0x40.
constexpr std::uint8_t kAtlasArguments[] = {
    0x8b, 0x55, 0xec, 0x0f, 0xbf, 0x42, 0x12, 0x50, 0x8b, 0x4d, 0xec, 0x0f, 0xbf,
    0x51, 0x10, 0x52, 0x8b, 0x45, 0xe0, 0x50, 0x8b, 0x4d, 0xec, 0x83, 0xc1, 0x40, 0x51,
};
constexpr std::uint8_t kStackCleanup[] = {0x83, 0xc4, 0x10};

std::uintptr_t atlas_return_address = 0;
UploadTexture original_upload = nullptr;
std::atomic_flag logged_atlas = ATOMIC_FLAG_INIT;

MFC_NOINLINE std::uint32_t __cdecl UploadWithTileIndices(
    void* pixels, std::uint32_t format, std::uint32_t width, std::uint32_t height) {
    const auto caller = reinterpret_cast<std::uintptr_t>(MFC_RETURN_ADDRESS());
    if (!pixels || caller != atlas_return_address) {
        return original_upload(pixels, format, width, height);
    }

    const auto size = mfchax::TileAtlasSize(format, width, height);
    if (size == 0) {
        return original_upload(pixels, format, width, height);
    }

    // This caller advances past the native-endian TDXT header before uploading.
    const auto* header = static_cast<const std::uint8_t*>(pixels) - kTdxtHeaderSize;
    if (std::memcmp(header, "TDXT", 4) != 0) {
        return original_upload(pixels, format, width, height);
    }
    std::uint32_t declared_size = 0;
    std::memcpy(&declared_size, header + kTdxtLengthOffset, sizeof(declared_size));
    if (declared_size != size && declared_size != size + kTdxtHeaderSize) {
        return original_upload(pixels, format, width, height);
    }

    std::unique_ptr<std::uint8_t[]> copy(new (std::nothrow) std::uint8_t[size]);
    if (!copy) {
        return original_upload(pixels, format, width, height);
    }
    std::memcpy(copy.get(), pixels, size);
    if (!mfchax::PaintTileLabels(std::span(copy.get(), size), format, width, height)) {
        return original_upload(pixels, format, width, height);
    }

    // The loader reuses its decode buffer after this call, so the upload consumes the pixels here.
    const auto texture = original_upload(copy.get(), format, width, height);
    if (!logged_atlas.test_and_set(std::memory_order_relaxed)) {
        Log("TileIndices: uploaded a labeled tile atlas.");
    }
    return texture;
}

} // namespace

bool InstallTileIndices(HMODULE game, GameBuild build) {
    std::uintptr_t atlas_call_rva = 0;
    switch (build) {
    case GameBuild::KK9_2025082500:
        atlas_call_rva = 0x471b04;
        break;
    case GameBuild::KK9_2025082501:
        atlas_call_rva = 0x471ae4;
        break;
    default:
        return false;
    }
    const auto base = reinterpret_cast<std::uintptr_t>(game);
    auto* target = reinterpret_cast<void*>(base + kUploadRva);
    const auto* call = reinterpret_cast<const std::uint8_t*>(base + atlas_call_rva);
    std::int32_t relative = 0;
    if (!game) {
        return false;
    }
    std::memcpy(&relative, call + 1, sizeof(relative));
    if (reinterpret_cast<void*>(GetProcAddress(game, kUploadExport)) != target ||
        std::memcmp(target, kUploadPrefix, sizeof(kUploadPrefix)) != 0 ||
        std::memcmp(call - sizeof(kAtlasArguments), kAtlasArguments,
                    sizeof(kAtlasArguments)) != 0 ||
        call[0] != 0xe8 ||
        static_cast<std::int64_t>(atlas_call_rva) + 5 + relative != kUploadRva ||
        std::memcmp(call + 5, kStackCleanup, sizeof(kStackCleanup)) != 0) {
        Log("TileIndices: the texture upload or atlas call site did not match.");
        return false;
    }

    atlas_return_address = base + atlas_call_rva + 5;
    void* trampoline = nullptr;
    if (MH_CreateHook(target, reinterpret_cast<void*>(&UploadWithTileIndices), &trampoline) != MH_OK) {
        return false;
    }
    original_upload = reinterpret_cast<UploadTexture>(trampoline);
    if (MH_EnableHook(target) != MH_OK) {
        MH_RemoveHook(target);
        return false;
    }
    Log("TileIndices: the tile atlas upload is hooked.");
    return true;
}
