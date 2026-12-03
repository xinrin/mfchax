#include "features.h"

#include <MinHook.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "timers/generated_config.h"
#include "timers/timer_policy.h"

#if defined(_MSC_VER)
#include <intrin.h>
#define MFC_NOINLINE __declspec(noinline)
#define MFC_RETURN_ADDRESS() _ReturnAddress()
#else
#define MFC_NOINLINE __attribute__((noinline))
#define MFC_RETURN_ADDRESS() __builtin_return_address(0)
#endif

namespace {
using namespace mfc_menu_timers;
using SetLobbyTimerStop = void(__cdecl*)(void*, std::uint8_t);
using RecordInit = void(__cdecl*)(void*, void*, int, std::uint8_t);

std::uintptr_t module_base = 0;
const config::TimerProfile* active_profile = nullptr;
Countdown original_gutil = nullptr;
Countdown original_ic_card = nullptr;
CountdownF32 original_gutil_f32 = nullptr;
SetLobbyTimerStop original_lobby_timer_stop = nullptr;
RecordInit original_record_init = nullptr;

MFC_NOINLINE unsigned char __cdecl GutilCountdown(
    std::uint32_t started, std::uint32_t duration, std::uint32_t* remaining) {
    const auto caller = reinterpret_cast<std::uintptr_t>(MFC_RETURN_ADDRESS());
    return DispatchGutilCountdown(started, duration, remaining, original_gutil, caller, module_base, *active_profile);
}

MFC_NOINLINE unsigned char __cdecl IcCardCountdown(
    std::uint32_t started, std::uint32_t duration, std::uint32_t* remaining) {
    const auto caller = reinterpret_cast<std::uintptr_t>(MFC_RETURN_ADDRESS());
    return DispatchCountdown(started, duration, remaining, original_ic_card, caller, module_base,
                             active_profile->image_size, active_profile->ic_card.callers,
                             active_profile->ic_card.caller_count);
}

MFC_NOINLINE unsigned char __cdecl GutilCountdownF32(
    std::uint32_t started, float duration, float* remaining) {
    const auto caller = reinterpret_cast<std::uintptr_t>(MFC_RETURN_ADDRESS());
    return DispatchCountdownF32(started, duration, remaining, original_gutil_f32, caller, module_base,
                                active_profile->image_size, active_profile->gutil_f32.callers,
                                active_profile->gutil_f32.caller_count);
}

MFC_NOINLINE void __cdecl LobbyTimerStop(void* lobby, std::uint8_t stop) {
    const auto caller = reinterpret_cast<std::uintptr_t>(MFC_RETURN_ADDRESS());
    original_lobby_timer_stop(lobby, LobbyTimerStopValue(stop, caller, module_base));
}

MFC_NOINLINE void __cdecl RecordViewerInit(void* work, void* buffer, int duration, std::uint8_t timed_overlay) {
    const auto caller = reinterpret_cast<std::uintptr_t>(MFC_RETURN_ADDRESS());
    original_record_init(work, buffer, RecordViewDuration(duration, timed_overlay, caller, module_base,
                                                          *active_profile), timed_overlay);
}

bool VerifyExportedCalls(HMODULE game, const config::ExportedTimer& timer, std::uint32_t image_size) {
    const auto base = reinterpret_cast<std::uintptr_t>(game);
    if (timer.rva >= image_size || sizeof(timer.prefix) > image_size - timer.rva) {
        return false;
    }
    const auto target = base + timer.rva;
    if (reinterpret_cast<std::uintptr_t>(GetProcAddress(game, timer.symbol)) != target ||
        std::memcmp(reinterpret_cast<const void*>(target), timer.prefix, sizeof(timer.prefix)) != 0) {
        return false;
    }

    for (std::size_t i = 0; i < timer.caller_count; ++i) {
        const auto rva = timer.callers[i];
        if (rva < 5 || rva >= image_size) {
            return false;
        }
        const auto* call = reinterpret_cast<const std::uint8_t*>(base + rva - 5);
        std::int32_t relative = 0;
        std::memcpy(&relative, call + 1, sizeof(relative));
        if (call[0] != 0xE8 || static_cast<std::int64_t>(rva) + relative != timer.rva) {
            return false;
        }
    }
    return true;
}

struct TimerHook {
    void* target;
    void* detour;
    void** original;
};
}  // namespace

bool InstallTimers(HMODULE game, GameBuild build) {
    const auto* profile = config::ProfileForBuild(build);
    if (!game || !profile ||
        !VerifyExportedCalls(game, profile->gutil, profile->image_size) ||
        !VerifyExportedCalls(game, profile->ic_card, profile->image_size) ||
        !VerifyExportedCalls(game, profile->gutil_f32, profile->image_size)) {
        Log("FreezeTimer: countdown function or caller bytes do not match.");
        return false;
    }

    if (!VerifyExportedCalls(game, profile->record_init, profile->image_size)) {
        Log("FreezeTimer: record viewer initializer or caller bytes do not match.");
        return false;
    }

    module_base = reinterpret_cast<std::uintptr_t>(game);
    const auto* paseli_arguments = reinterpret_cast<const void*>(
        module_base + profile->paseli_entry_caller - 5 - sizeof(config::kPaseliEntryArguments));
    if (std::memcmp(paseli_arguments, config::kPaseliEntryArguments, sizeof(config::kPaseliEntryArguments)) != 0) {
        Log("FreezeTimer: PASELI entry call arguments do not match.");
        return false;
    }
    const auto* lobby_setter = reinterpret_cast<const void*>(module_base + config::kLobbyTimerSetterRva);
    const auto* lobby_resume = reinterpret_cast<const void*>(
        module_base + config::kLobbyTimerResumeCaller - sizeof(config::kLobbyTimerResumeBytes));
    if (std::memcmp(lobby_setter, config::kLobbyTimerSetterPrefix, sizeof(config::kLobbyTimerSetterPrefix)) != 0 ||
        std::memcmp(lobby_resume, config::kLobbyTimerResumeBytes, sizeof(config::kLobbyTimerResumeBytes)) != 0) {
        Log("FreezeTimer: AFP lobby timer setter or caller bytes do not match.");
        return false;
    }
    active_profile = profile;
    const TimerHook hooks[] = {
        {reinterpret_cast<void*>(module_base + profile->gutil.rva),
         reinterpret_cast<void*>(&GutilCountdown), reinterpret_cast<void**>(&original_gutil)},
        {reinterpret_cast<void*>(module_base + profile->ic_card.rva),
         reinterpret_cast<void*>(&IcCardCountdown), reinterpret_cast<void**>(&original_ic_card)},
        {reinterpret_cast<void*>(module_base + profile->gutil_f32.rva),
         reinterpret_cast<void*>(&GutilCountdownF32), reinterpret_cast<void**>(&original_gutil_f32)},
        {reinterpret_cast<void*>(module_base + config::kLobbyTimerSetterRva),
         reinterpret_cast<void*>(&LobbyTimerStop), reinterpret_cast<void**>(&original_lobby_timer_stop)},
        {reinterpret_cast<void*>(module_base + profile->record_init.rva),
         reinterpret_cast<void*>(&RecordViewerInit), reinterpret_cast<void**>(&original_record_init)},
    };
    constexpr std::size_t hook_count = sizeof(hooks) / sizeof(hooks[0]);

    std::size_t created = 0;
    for (const auto& hook : hooks) {
        if (MH_CreateHook(hook.target, hook.detour, hook.original) != MH_OK) {
            break;
        }
        ++created;
    }

    std::size_t queued = 0;
    while (created == hook_count && queued < hook_count &&
           MH_QueueEnableHook(hooks[queued].target) == MH_OK) {
        ++queued;
    }
    if (queued == hook_count && MH_ApplyQueued() == MH_OK) {
        char message[64];
        std::snprintf(message, sizeof(message), "FreezeTimer: %zu verified menu call sites.",
                      profile->site_count);
        Log(message);
        return true;
    }

    while (created > 0) {
        --created;
        MH_RemoveHook(hooks[created].target);
    }
    Log("FreezeTimer: could not install the menu hooks.");
    return false;
}
