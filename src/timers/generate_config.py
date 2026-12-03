"""Generate separate exact caller profiles from the two audited manifests."""

import json
from pathlib import Path


def byte_list(value: str) -> str:
    return ", ".join(f"0x{byte:02X}" for byte in bytes.fromhex(value))


def main() -> None:
    root = Path(__file__).resolve().parent
    profiles = [
        ("KK9_2025082500", "verified_hook_calls_2025082500.json"),
        ("KK9_2025082501", "verified_hook_calls.json"),
    ]
    manifests = [(build, json.loads((root / filename).read_text(encoding="utf-8")))
                 for build, filename in profiles]
    first = manifests[0][1]
    lobby = first["afp_lobby"]
    records = first["record_viewer"]
    paseli_entry, = [call for menu in first["menus"] for call in menu["calls"]
                     if "paseli_entry_arguments" in call]
    for _, manifest in manifests:
        if manifest["afp_lobby"] != lobby:
            raise ValueError("Expected the same audited AFP lobby hook in both builds")
        for field in ("init_export", "init_prefix"):
            if manifest["record_viewer"][field] != records[field]:
                raise ValueError(f"Record initializer {field} differs between builds")

    parts = [
        "#pragma once",
        "// Generated from the two verified_hook_calls manifests; do not edit addresses by hand.",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "../build.h"',
        "namespace mfc_menu_timers::config {",
        "struct ExportedTimer {",
        "    std::uint32_t rva;",
        "    const char* symbol;",
        "    std::uint8_t prefix[8];",
        "    const std::uint32_t* callers;",
        "    std::size_t caller_count;",
        "};",
        "struct TimerProfile {",
        "    std::uint32_t image_size;",
        "    ExportedTimer gutil;",
        "    ExportedTimer ic_card;",
        "    ExportedTimer gutil_f32;",
        "    ExportedTimer record_init;",
        "    std::uint32_t paseli_entry_caller;",
        "    std::size_t site_count;",
        "};",
        "inline constexpr std::uint8_t kPaseliEntryArguments[] = {" + byte_list(paseli_entry["paseli_entry_arguments"]) + "};",
        f"inline constexpr std::uint32_t kLobbyTimerSetterRva = 0x{lobby['setter_rva']:08X};",
        "inline constexpr std::uint8_t kLobbyTimerSetterPrefix[] = {" + byte_list(lobby["setter_prefix"]) + "};",
        f"inline constexpr std::uint32_t kLobbyTimerResumeCaller = 0x{lobby['resume_return_rva']:08X};",
        "inline constexpr std::uint8_t kLobbyTimerResumeBytes[] = {" + byte_list(lobby["resume_bytes"]) + "};",
    ]
    for build, manifest in manifests:
        parts += [f"namespace {build} {{", f"// Audited source DLL SHA256: {manifest['dll_sha256']}"]
        entries = []
        total = 2  # AFP lobby resume and standalone record viewer.
        for key, name in (("gutil", "Gutil"), ("iccard", "IcCard"), ("float", "GutilF32")):
            target = manifest["targets"][key]
            callers = target["callers"]
            audited = {call["return_rva"] for menu in manifest["menus"] for call in menu["calls"]
                       if call["target"] == key}
            if not callers or len(callers) != len(set(callers)) or set(callers) != audited:
                raise ValueError(f"Expected unique audited callers for {build}/{key}")
            if len(bytes.fromhex(target["prefix"])) != 8:
                raise ValueError(f"Expected an eight-byte prologue for {build}/{key}")
            parts += [f"inline constexpr std::uint32_t k{name}Callers[] = {{",
                      *[f"    0x{caller:08X}," for caller in callers], "};"]
            entries.append(f"    {{0x{target['rva']:08X}, {json.dumps(target['export'])}, "
                           + "{" + byte_list(target["prefix"]) + "}, "
                           + f"k{name}Callers, {len(callers)}}},")
            total += len(callers)
        record = manifest["record_viewer"]
        parts += ["inline constexpr std::uint32_t kRecordCallers[] = {"
                  + f"0x{record['after_game_return_rva']:08X}" + "};"]
        entries.append(f"    {{0x{record['init_rva']:08X}, {json.dumps(record['init_export'])}, "
                       + "{" + byte_list(record["init_prefix"]) + "}, kRecordCallers, 1},")
        paseli, = [call for menu in manifest["menus"] for call in menu["calls"]
                   if "paseli_entry_arguments" in call]
        if paseli["paseli_entry_arguments"] != paseli_entry["paseli_entry_arguments"]:
            raise ValueError(f"PASELI call arguments differ for {build}")
        parts += ["inline constexpr TimerProfile kProfile = {",
                  f"    0x{manifest['image_size']:08X},", *entries,
                  f"    0x{paseli['return_rva']:08X}, {total}", "};", f"}} // namespace {build}"]
        print(f"Generated {build} profile for {total} verified menu call sites.")
    parts += [
        "inline const TimerProfile* ProfileForBuild(GameBuild build) {",
        "    switch (build) {",
        "    case GameBuild::KK9_2025082500: return &KK9_2025082500::kProfile;",
        "    case GameBuild::KK9_2025082501: return &KK9_2025082501::kProfile;",
        "    }",
        "    return nullptr;",
        "}",
        "} // namespace mfc_menu_timers::config", "",
    ]
    (root / "generated_config.h").write_text("\n".join(parts), encoding="utf-8")


if __name__ == "__main__":
    main()
