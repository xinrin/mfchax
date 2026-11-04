"""Generate the build guard and exact caller tables from the audited manifest."""

import json
from pathlib import Path


def main() -> None:
    root = Path(__file__).resolve().parent
    manifest = json.loads((root / "verified_hook_calls.json").read_text(encoding="utf-8"))
    paseli_entry, = [call for menu in manifest["menus"] for call in menu["calls"]
                     if "paseli_entry_arguments" in call]
    paseli_arguments = bytes.fromhex(paseli_entry["paseli_entry_arguments"])
    lobby = manifest["afp_lobby"]
    lobby_setter = bytes.fromhex(lobby["setter_prefix"])
    lobby_resume = bytes.fromhex(lobby["resume_bytes"])
    records = manifest["record_viewer"]
    record_init = bytes.fromhex(records["init_prefix"])
    parts = [
        "#pragma once",
        "// Generated from verified_hook_calls.json; do not edit caller addresses by hand.",
        f"// Audited source DLL SHA256: {manifest['dll_sha256']}",
        "#include <cstddef>",
        "#include <cstdint>",
        "namespace mfc_menu_timers::config {",
        f"inline constexpr std::uint32_t kTimeDateStamp = 0x{manifest['timestamp']:08X};",
        f"inline constexpr std::uint32_t kEntryPoint = 0x{manifest['entrypoint']:08X};",
        f"inline constexpr std::uint32_t kImageSize = 0x{manifest['image_size']:08X};",
        f"inline constexpr std::uint32_t kPaseliEntryCaller = 0x{paseli_entry['return_rva']:08X};",
        "inline constexpr std::uint8_t kPaseliEntryArguments[] = {" + ", ".join(f"0x{b:02X}" for b in paseli_arguments) + "};",
        f"inline constexpr std::uint32_t kLobbyTimerSetterRva = 0x{lobby['setter_rva']:08X};",
        "inline constexpr std::uint8_t kLobbyTimerSetterPrefix[] = {" + ", ".join(f"0x{b:02X}" for b in lobby_setter) + "};",
        f"inline constexpr std::uint32_t kLobbyTimerResumeCaller = 0x{lobby['resume_return_rva']:08X};",
        "inline constexpr std::uint8_t kLobbyTimerResumeBytes[] = {" + ", ".join(f"0x{b:02X}" for b in lobby_resume) + "};",
        f"inline constexpr std::uint32_t kRecordInitRva = 0x{records['init_rva']:08X};",
        f"inline constexpr char kRecordInitExport[] = {json.dumps(records['init_export'])};",
        "inline constexpr std::uint8_t kRecordInitPrefix[] = {" + ", ".join(f"0x{b:02X}" for b in record_init) + "};",
        f"inline constexpr std::uint32_t kRecordAfterGameCaller = 0x{records['after_game_return_rva']:08X};",
    ]
    total = 0
    for target, prefix in (("gutil", "Gutil"), ("iccard", "IcCard"), ("float", "GutilF32")):
        data = manifest["targets"][target]
        callers = data["callers"]
        if len(callers) != len(set(callers)) or not callers:
            raise ValueError(f"Expected unique nonempty verified caller list: {target}")
        total += len(callers)
        original = bytes.fromhex(data["prefix"])
        parts += [
            f"inline constexpr std::uint32_t k{prefix}Rva = 0x{data['rva']:08X};",
            f"inline constexpr char k{prefix}Export[] = {json.dumps(data['export'])};",
            f"inline constexpr std::uint8_t k{prefix}Prefix[] = {{" + ", ".join(f"0x{b:02X}" for b in original) + "};",
            f"inline constexpr std::uint32_t k{prefix}Callers[] = {{",
            *[f"    0x{caller:08X}," for caller in callers],
            "};",
            f"inline constexpr std::size_t k{prefix}CallerCount = {len(callers)};",
        ]
    parts += ["} // namespace mfc_menu_timers::config", ""]
    (root / "generated_config.h").write_text("\n".join(parts), encoding="utf-8")
    print(f"Generated verified configuration for {total + 2} exact menu call sites.")


if __name__ == "__main__":
    main()
