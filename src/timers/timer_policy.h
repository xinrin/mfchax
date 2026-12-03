#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "generated_config.h"

namespace mfc_menu_timers {

using Countdown = unsigned char(__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t*);
using CountdownF32 = unsigned char(__cdecl*)(std::uint32_t, float, float*);

inline bool IsAllowedRva(std::uint32_t caller_rva, const std::uint32_t* allowed, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        if (allowed[i] == caller_rva) {
            return true;
        }
    }
    return false;
}

inline bool IsAllowedCaller(std::uintptr_t caller, std::uintptr_t module_base, std::uint32_t image_size,
                            const std::uint32_t* allowed, std::size_t count) {
    if (caller < module_base || caller - module_base >= image_size) {
        return false;
    }
    return IsAllowedRva(static_cast<std::uint32_t>(caller - module_base), allowed, count);
}

inline unsigned char DispatchCountdown(std::uint32_t started, std::uint32_t duration, std::uint32_t* remaining,
                                      Countdown original, std::uintptr_t caller, std::uintptr_t module_base,
                                      std::uint32_t image_size, const std::uint32_t* allowed, std::size_t count) {
    if (duration >= 10 && IsAllowedCaller(caller, module_base, image_size, allowed, count)) {
        // Let native introductory timer gates progress for three seconds.
        // Some menu input is enabled only after the countdown has advanced.
        std::uint32_t native_remaining = 0;
        original(started, duration, &native_remaining);
        if (remaining != nullptr) {
            const auto floor = duration - 3;
            *remaining = native_remaining > floor ? native_remaining : floor;
        }
        return 0;
    }
    return original(started, duration, remaining);
}

inline unsigned char DispatchGutilCountdown(std::uint32_t started, std::uint32_t duration,
                                           std::uint32_t* remaining, Countdown original,
                                           std::uintptr_t caller, std::uintptr_t module_base,
                                           const config::TimerProfile& profile) {
    if (caller == module_base + profile.paseli_entry_caller) {
        if (remaining == nullptr) {
            return original(started, duration, remaining);
        }
        // This site's original arguments point to W+0x50. Only the entry dialog
        // (kind 0 at W+0xAC) should freeze. Other PASELI prompts share the helper.
        constexpr std::size_t window_kind_offset = 0xAC - 0x50;
        std::uint32_t window_kind = 0;
        const auto* window_kind_field = reinterpret_cast<const void*>(
            reinterpret_cast<std::uintptr_t>(remaining) + window_kind_offset);
        std::memcpy(&window_kind, window_kind_field, sizeof(window_kind));
        if (window_kind != 0) {
            return original(started, duration, remaining);
        }
    }
    return DispatchCountdown(started, duration, remaining, original, caller, module_base,
                             profile.image_size, profile.gutil.callers, profile.gutil.caller_count);
}

inline unsigned char DispatchCountdownF32(std::uint32_t started, float duration, float* remaining,
                                         CountdownF32 original, std::uintptr_t caller, std::uintptr_t module_base,
                                         std::uint32_t image_size, const std::uint32_t* allowed, std::size_t count) {
    if (duration >= 10.0f && IsAllowedCaller(caller, module_base, image_size, allowed, count)) {
        float native_remaining = 0.0f;
        original(started, duration, &native_remaining);
        if (remaining != nullptr) {
            const auto floor = duration - 3.0f;
            *remaining = native_remaining > floor ? native_remaining : floor;
        }
        return 0;
    }
    return original(started, duration, remaining);
}

inline std::uint8_t LobbyTimerStopValue(std::uint8_t stop, std::uintptr_t caller, std::uintptr_t module_base) {
    return caller == module_base + config::kLobbyTimerResumeCaller ? 1 : stop;
}

inline int RecordViewDuration(int duration, std::uint8_t timed_overlay, std::uintptr_t caller,
                              std::uintptr_t module_base, const config::TimerProfile& profile) {
    return timed_overlay == 0 && IsAllowedCaller(caller, module_base, profile.image_size,
                                                profile.record_init.callers, profile.record_init.caller_count)
               ? -1 : duration;
}

} // namespace mfc_menu_timers
