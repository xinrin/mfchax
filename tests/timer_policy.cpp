#undef NDEBUG
#include <cassert>
#include <cstdint>

#include "../src/timers/generated_config.h"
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
}  // namespace

int main() {
    using namespace mfc_menu_timers;
    constexpr std::uintptr_t base = 0x32000000;

    // Preserve initial menu input gates, then freeze at duration - 3.
    constexpr auto menu = base + config::kGutilCallers[0];
    std::uint32_t remaining = 0;
    native_remaining<std::uint32_t> = 59;
    assert(DispatchCountdown(100, 60, &remaining, Original<std::uint32_t>, menu, base,
                             config::kImageSize, config::kGutilCallers, config::kGutilCallerCount) == 0);
    assert(remaining == 59);
    native_remaining<std::uint32_t> = 0;
    assert(DispatchCountdown(100, 60, &remaining, Original<std::uint32_t>, menu, base,
                             config::kImageSize, config::kGutilCallers, config::kGutilCallerCount) == 0);
    assert(remaining == 57);

    // Automatic short transitions still expire, even in a supported menu.
    assert(DispatchCountdown(100, 1, &remaining, Original<std::uint32_t>, menu, base,
                             config::kImageSize, config::kGutilCallers, config::kGutilCallerCount) == 1);
    assert(remaining == 0);

    // The PASELI countdown helper is shared. Freeze only its entry window.
    constexpr auto paseli_entry = base + 0x009EF6DB;
    std::uint32_t paseli_window[24]{};
    assert(DispatchGutilCountdown(100, 30, paseli_window, Original<std::uint32_t>, paseli_entry, base) == 0);
    assert(paseli_window[0] == 27);
    paseli_window[23] = 1;
    assert(DispatchGutilCountdown(100, 30, paseli_window, Original<std::uint32_t>, paseli_entry, base) == 1);
    assert(paseli_window[0] == 0);

    constexpr auto card_menu = base + config::kIcCardCallers[0];
    assert(DispatchCountdown(100, 60, nullptr, Original<std::uint32_t>, card_menu, base,
                             config::kImageSize, config::kIcCardCallers, config::kIcCardCallerCount) == 0);
    constexpr std::uint32_t card_wrapper = 0x003298B4;
    assert(DispatchCountdown(100, 60, nullptr, Original<std::uint32_t>, base + card_wrapper, base,
                             config::kImageSize, config::kGutilCallers, config::kGutilCallerCount) == 1);
    assert(received_null_output);

    constexpr auto float_menu = base + config::kGutilF32Callers[0];
    float float_remaining = -1.0f;
    native_remaining<float> = 59.5f;
    assert(DispatchCountdownF32(100, 60.0f, &float_remaining, Original<float>, float_menu, base,
                                config::kImageSize, config::kGutilF32Callers, config::kGutilF32CallerCount) == 0);
    assert(float_remaining == 59.5f);
    native_remaining<float> = 0.0f;
    assert(DispatchCountdownF32(100, 60.0f, &float_remaining, Original<float>, float_menu, base,
                                config::kImageSize, config::kGutilF32Callers, config::kGutilF32CallerCount) == 0);
    assert(float_remaining == 57.0f);

    // Verified return RVAs in the tile decision and online game setup paths.
    constexpr std::uint32_t gameplay[] = {0x0051B885, 0x006A3EAC};
    for (const auto caller : gameplay) {
        assert(DispatchCountdownF32(100, 60.0f, &float_remaining, Original<float>, base + caller, base,
                                    config::kImageSize, config::kGutilF32Callers, config::kGutilF32CallerCount) == 1);
        assert(float_remaining == 0.0f);
    }

    // The matching wait calls online_get_matching_left_time directly.
    constexpr std::uint32_t matching_wait = 0x006A2319;
    assert(!IsAllowedRva(matching_wait, config::kGutilCallers, config::kGutilCallerCount));
    assert(!IsAllowedRva(matching_wait, config::kIcCardCallers, config::kIcCardCallerCount));
    assert(!IsAllowedRva(matching_wait, config::kGutilF32Callers, config::kGutilF32CallerCount));

    // Keep the AFP timer stopped when the main lobby enables mode selection.
    assert(LobbyTimerStopValue(0, base + 0x004C5830, base) == 1);
    assert(LobbyTimerStopValue(1, base + 0x004C4BB5, base) == 1);
    assert(LobbyTimerStopValue(0, base + matching_wait, base) == 0);

    // Only the standalone post-game record viewer uses its native unlimited mode.
    constexpr auto after_game_records = base + 0x00837B7C;
    constexpr auto matching_records = base + 0x0084C8BB;
    assert(RecordViewDuration(80, 0, after_game_records, base) == -1);
    assert(RecordViewDuration(80, 1, after_game_records, base) == 80);
    assert(RecordViewDuration(15, 1, matching_records, base) == 15);
    assert(RecordViewDuration(15, 0, matching_records, base) == 15);
    assert(!IsAllowedCaller(menu + 1, base, config::kImageSize, config::kGutilCallers, config::kGutilCallerCount));
    assert(!IsAllowedCaller(base - 1, base, config::kImageSize, config::kGutilCallers, config::kGutilCallerCount));
    assert(!IsAllowedCaller(base + config::kImageSize, base, config::kImageSize,
                            config::kGutilCallers, config::kGutilCallerCount));
}
