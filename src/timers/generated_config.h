#pragma once
// Generated from the two verified_hook_calls manifests; do not edit addresses by hand.
#include <cstddef>
#include <cstdint>
#include "../build.h"
namespace mfc_menu_timers::config {
struct ExportedTimer {
    std::uint32_t rva;
    const char* symbol;
    std::uint8_t prefix[8];
    const std::uint32_t* callers;
    std::size_t caller_count;
};
struct TimerProfile {
    std::uint32_t image_size;
    ExportedTimer gutil;
    ExportedTimer ic_card;
    ExportedTimer gutil_f32;
    ExportedTimer record_init;
    std::uint32_t paseli_entry_caller;
    std::size_t site_count;
};
inline constexpr std::uint8_t kPaseliEntryArguments[] = {0x8B, 0x45, 0x08, 0x83, 0xC0, 0x50, 0x50, 0x8B, 0x4D, 0x08, 0x8B, 0x51, 0x5C, 0x52, 0x8B, 0x45, 0x08, 0x8B, 0x48, 0x54, 0x51};
inline constexpr std::uint32_t kLobbyTimerSetterRva = 0x004C8AB0;
inline constexpr std::uint8_t kLobbyTimerSetterPrefix[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08};
inline constexpr std::uint32_t kLobbyTimerResumeCaller = 0x004C5830;
inline constexpr std::uint8_t kLobbyTimerResumeBytes[] = {0x6A, 0x00, 0x8B, 0x45, 0x08, 0x50, 0xE8, 0x80, 0x32, 0x00, 0x00};
namespace KK9_2025082500 {
// Audited source DLL SHA256: 18b5b515189e3919975461f2eae69eafda681275cc639da121c8a2ae96e262c5
inline constexpr std::uint32_t kGutilCallers[] = {
    0x00314263,
    0x0031DAC8,
    0x003206AD,
    0x00370120,
    0x00374D50,
    0x00380B58,
    0x00383A80,
    0x00384DD8,
    0x00399C18,
    0x003FD9B0,
    0x00494518,
    0x004A4EBC,
    0x004A5DFF,
    0x004ACED5,
    0x004B9E98,
    0x004C29B6,
    0x004CA2B0,
    0x004D22F0,
    0x004F2D10,
    0x008657C0,
    0x0086675D,
    0x0086BB88,
    0x0086DA08,
    0x0086F530,
    0x008709D8,
    0x008728E2,
    0x00875D72,
    0x00877BA8,
    0x00878CF8,
    0x008798C8,
    0x0087CA68,
    0x00882028,
    0x00885CB8,
    0x00887050,
    0x0088A0C0,
    0x0088BA68,
    0x00892BE2,
    0x0089A298,
    0x0089F8C0,
    0x008A37C0,
    0x008A6330,
    0x0092725A,
    0x009EF5AB,
};
inline constexpr std::uint32_t kIcCardCallers[] = {
    0x00326558,
    0x00327A18,
    0x003313BF,
    0x0033211F,
};
inline constexpr std::uint32_t kGutilF32Callers[] = {
    0x004B04E0,
};
inline constexpr std::uint32_t kRecordCallers[] = {0x00837B7C};
inline constexpr TimerProfile kProfile = {
    0x042D7000,
    {0x004E3ED0, "?gutil_timer_countdown@@YAEIIPAI@Z", {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0xA1, 0x58}, kGutilCallers, 43},
    {0x003298A0, "?ic_card_timer_countdown@@YAEIIPAI@Z", {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x10, 0x50, 0x8B}, kIcCardCallers, 4},
    {0x004E4020, "?gutil_timer_countdown_f@@YAEIMPAM@Z", {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x30, 0xA1, 0x58}, kGutilF32Callers, 1},
    {0x00AA4300, "?mfc6_record_init@@YAXPAX0HE@Z", {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x30, 0x06, 0x00}, kRecordCallers, 1},
    0x009EF5AB, 50
};
} // namespace KK9_2025082500
namespace KK9_2025082501 {
// Audited source DLL SHA256: 5b40ed08f233c92656ec519bf533d8be82423e3264a1f8c4ef959dfe2733bb88
inline constexpr std::uint32_t kGutilCallers[] = {
    0x00314263,
    0x0031DAC8,
    0x003206AD,
    0x00370120,
    0x00374D50,
    0x00380B58,
    0x00383A80,
    0x00384DD8,
    0x00399C18,
    0x003FD9B0,
    0x00494518,
    0x004A4EBC,
    0x004A5DFF,
    0x004ACED5,
    0x004B9E98,
    0x004C29B6,
    0x004CA2B0,
    0x004D22F0,
    0x004F2D10,
    0x008657C0,
    0x0086675D,
    0x0086BB88,
    0x0086DA08,
    0x0086F530,
    0x008709D8,
    0x008728E2,
    0x00875D72,
    0x00877BA8,
    0x00878CF8,
    0x008798C8,
    0x0087CA68,
    0x00882028,
    0x00885CB8,
    0x00887050,
    0x0088A0C0,
    0x0088BA68,
    0x00892BE2,
    0x0089A2C8,
    0x0089F8F0,
    0x008A37C0,
    0x008A6330,
    0x0092732A,
    0x009EF6DB,
};
inline constexpr std::uint32_t kIcCardCallers[] = {
    0x00326558,
    0x00327A18,
    0x003313BF,
    0x0033211F,
};
inline constexpr std::uint32_t kGutilF32Callers[] = {
    0x004B04E0,
};
inline constexpr std::uint32_t kRecordCallers[] = {0x00837B7C};
inline constexpr TimerProfile kProfile = {
    0x0426D000,
    {0x004E3ED0, "?gutil_timer_countdown@@YAEIIPAI@Z", {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C, 0xA1, 0x90}, kGutilCallers, 43},
    {0x003298A0, "?ic_card_timer_countdown@@YAEIIPAI@Z", {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x10, 0x50, 0x8B}, kIcCardCallers, 4},
    {0x004E4020, "?gutil_timer_countdown_f@@YAEIMPAM@Z", {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x30, 0xA1, 0x90}, kGutilF32Callers, 1},
    {0x00AA4490, "?mfc6_record_init@@YAXPAX0HE@Z", {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x30, 0x06, 0x00}, kRecordCallers, 1},
    0x009EF6DB, 50
};
} // namespace KK9_2025082501
inline const TimerProfile* ProfileForBuild(GameBuild build) {
    switch (build) {
    case GameBuild::KK9_2025082500: return &KK9_2025082500::kProfile;
    case GameBuild::KK9_2025082501: return &KK9_2025082501::kProfile;
    }
    return nullptr;
}
} // namespace mfc_menu_timers::config
