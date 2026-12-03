#undef NDEBUG
#include <cassert>
#include <cstdint>

#include "../src/timers/timer_policy.h"

namespace {
template <typename Time>
Time native_remaining = 0;

bool received_null_output = false;

template <typename Time>
unsigned char __cdecl Original(std::uint32_t, Time, Time* remaining) {
    received_null_output = remaining == nullptr;
    if (remaining != nullptr) {
        *remaining = native_remaining<Time>;
    }
    return native_remaining<Time> == 0 ? 1 : 0;
}

void CheckProfile(GameBuild build, const std::uint32_t (&moved_callers)[4],
                  const std::uint32_t (&other_build_callers)[4], std::uint32_t record_init_rva) {
    using namespace mfc_menu_timers;
    const auto* selected = config::ProfileForBuild(build);
    assert(selected != nullptr);
    const auto& profile = *selected;
    constexpr std::uintptr_t base = 0x32000000;
    assert(profile.site_count == 50 && profile.record_init.rva == record_init_rva);

    const config::ExportedTimer* integer_timers[] = {&profile.gutil, &profile.ic_card};
    std::uint32_t remaining = 0;
    native_remaining<std::uint32_t> = 0;
    for (const auto* timer : integer_timers) {
        for (std::size_t i = 0; i < timer->caller_count; ++i) {
            assert(DispatchCountdown(100, 60, &remaining, Original<std::uint32_t>, base + timer->callers[i],
                                     base, profile.image_size, timer->callers, timer->caller_count) == 0);
            assert(remaining == 57);
        }
    }
    constexpr auto started = 100;
    const auto menu = base + profile.gutil.callers[0];
    native_remaining<std::uint32_t> = 59;
    assert(DispatchGutilCountdown(started, 60, &remaining, Original<std::uint32_t>, menu, base, profile) == 0);
    assert(remaining == 59);
    native_remaining<std::uint32_t> = 0;
    assert(DispatchGutilCountdown(started, 1, &remaining, Original<std::uint32_t>, menu, base, profile) == 1);
    assert(remaining == 0);

    for (const auto caller : moved_callers) {
        assert(IsAllowedRva(caller, profile.gutil.callers, profile.gutil.caller_count));
    }
    for (const auto caller : other_build_callers) {
        assert(DispatchGutilCountdown(started, 60, &remaining, Original<std::uint32_t>, base + caller,
                                      base, profile) == 1);
        assert(remaining == 0);
    }

    // Both builds pass W+0x50 at their own PASELI site. Entry kind is W+0xAC.
    assert(profile.paseli_entry_caller == moved_callers[3]);
    std::uint32_t paseli_window[24]{};
    const auto paseli_entry = base + profile.paseli_entry_caller;
    assert(DispatchGutilCountdown(started, 30, paseli_window, Original<std::uint32_t>, paseli_entry, base, profile) == 0);
    assert(paseli_window[0] == 27);
    paseli_window[23] = 1;
    assert(DispatchGutilCountdown(started, 30, paseli_window, Original<std::uint32_t>, paseli_entry, base, profile) == 1);
    assert(paseli_window[0] == 0);
    assert(DispatchGutilCountdown(started, 30, nullptr, Original<std::uint32_t>, paseli_entry, base, profile) == 1);
    assert(received_null_output);

    constexpr std::uint32_t card_wrapper = 0x003298B4;
    assert(DispatchGutilCountdown(started, 60, nullptr, Original<std::uint32_t>, base + card_wrapper,
                                  base, profile) == 1);
    assert(received_null_output);

    float float_remaining = -1.0f;
    const auto float_menu = base + profile.gutil_f32.callers[0];
    native_remaining<float> = 59.5f;
    assert(DispatchCountdownF32(started, 60.0f, &float_remaining, Original<float>, float_menu, base,
                                profile.image_size, profile.gutil_f32.callers, profile.gutil_f32.caller_count) == 0);
    assert(float_remaining == 59.5f);
    native_remaining<float> = 0.0f;
    assert(DispatchCountdownF32(started, 60.0f, &float_remaining, Original<float>, float_menu, base,
                                profile.image_size, profile.gutil_f32.callers, profile.gutil_f32.caller_count) == 0);
    assert(float_remaining == 57.0f);
    assert(DispatchCountdownF32(started, 1.0f, &float_remaining, Original<float>, float_menu, base,
                                profile.image_size, profile.gutil_f32.callers, profile.gutil_f32.caller_count) == 1);
    assert(float_remaining == 0.0f);

    constexpr std::uint32_t gameplay[] = {0x0051B885, 0x006A3EAC};
    for (const auto caller : gameplay) {
        assert(DispatchCountdownF32(started, 60.0f, &float_remaining, Original<float>, base + caller, base,
                                    profile.image_size, profile.gutil_f32.callers, profile.gutil_f32.caller_count) == 1);
        assert(float_remaining == 0.0f);
    }
    constexpr std::uint32_t matching_wait = 0x006A2319;
    assert(DispatchGutilCountdown(started, 60, &remaining, Original<std::uint32_t>, base + matching_wait,
                                  base, profile) == 1);
    assert(remaining == 0);
    assert(LobbyTimerStopValue(0, base + 0x004C5830, base) == 1);
    assert(LobbyTimerStopValue(1, base + 0x004C4BB5, base) == 1);
    assert(LobbyTimerStopValue(0, base + matching_wait, base) == 0);

    constexpr auto after_game_records = base + 0x00837B7C;
    constexpr auto matching_records = base + 0x0084C8BB;
    assert(RecordViewDuration(80, 0, after_game_records, base, profile) == -1);
    assert(RecordViewDuration(80, 1, after_game_records, base, profile) == 80);
    assert(RecordViewDuration(15, 1, matching_records, base, profile) == 15);
    assert(RecordViewDuration(15, 0, matching_records, base, profile) == 15);
    assert(!IsAllowedCaller(menu + 1, base, profile.image_size, profile.gutil.callers, profile.gutil.caller_count));
    assert(!IsAllowedCaller(base - 1, base, profile.image_size, profile.gutil.callers, profile.gutil.caller_count));
    assert(!IsAllowedCaller(base + profile.image_size, base, profile.image_size,
                            profile.gutil.callers, profile.gutil.caller_count));
}
} // namespace

int main() {
    constexpr std::uint32_t callers_2500[] = {0x0089F8C0, 0x0089A298, 0x0092725A, 0x009EF5AB};
    constexpr std::uint32_t callers_2501[] = {0x0089F8F0, 0x0089A2C8, 0x0092732A, 0x009EF6DB};
    CheckProfile(GameBuild::KK9_2025082500, callers_2500, callers_2501, 0x00AA4300);
    CheckProfile(GameBuild::KK9_2025082501, callers_2501, callers_2500, 0x00AA4490);
    assert(mfc_menu_timers::config::ProfileForBuild(static_cast<GameBuild>(-1)) == nullptr);
}
