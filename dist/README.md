# mfchax

An x86 hook for **Mahjong Fight Club Series**.

## Supported datecodes

- KK9 `2025082500`
- KK9 `2025082501`

## Usage

1. Keep `mfchax.dll` and `mfchax.ini` in the same directory.
2. Configure your launcher or DLL loader to load `mfchax.dll` into the x86
   game process after `system.dll` loads and before the game starts. Startup
   messages begin with `[mfchax]`.

The supplied `mfchax.ini` enables `FreezeTimer`, `TileIndices`, and
`AllowHomeLAN` by default.

```ini
[Patches]
FreezeTimer=1
TileIndices=1
AllowHomeLAN=1
```

Set an option to `1` to enable it or `0` to disable it. The hook reads the
INI at startup, so restart the game after changing a setting.

`FreezeTimer` covers verified menu timers, including card, name, PIN, region,
and the Standard/Premium PASELI entry screen. These countdowns can run for
three seconds before freezing so their input controls can become active.
For example, a 60-second countdown freezes at 57. The league and ranked
mode lobby uses its native pause control to hold the initial count. The
standalone player statistics viewer opens without a countdown. Short
transitions, network waits, matchmaking, and gameplay clocks run normally.

`TileIndices` adds a red label to the face of supported tiles. The labels use
`1` through `9` for suited tiles, `5` for red fives, `E S W N` for winds, and
`Wh`, `G`, and `R` for the white, green, and red dragons. The patch recognizes
the standard and OnlyHG tile faces, the Party set, and supported custom
designs by their atlas fingerprints. Labels rotate with the tile faces.
Tile backs and unrecognized atlases keep their original artwork.

`AllowHomeLAN` accepts `192.168.*.*` addresses in the game's initial NIC
validation. It is enabled by default to prevent error **5-2000-0000** at
**CHECKING NETWORK** on otherwise working home LANs. An existing INI file
without this key also defaults to enabled; an explicit `AllowHomeLAN=0`
disables the patch. Restart the game after changing the setting.

The patch removes only the `192.168` prefix rejection from the in-memory
table. Checks for `0.0` and `169.254`, real IP addresses, DNS, and later
connectivity checks remain active. It validates the expected table before
writing and also accepts an already patched table.
Adapter selection is separate: ensure the game uses the intended interface
if ZeroTier, VirtualBox, or a VPN is installed. Set `AllowHomeLAN=0` to
restore the original prefix validation.

## Build

Install CMake 3.20 or newer, Visual Studio with the Desktop development with C++
workload, and the Windows SDK. Run these commands from the repository root.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
Compress-Archive -Path dist/mfchax.dll, dist/mfchax.ini, dist/README.md -DestinationPath mfchax.zip -Force
```

The `dist` folder and `mfchax.zip` contain the same three files for both game builds. MinHook is vendored under `third_party/minhook`, and the
packaged README includes its license.

The supported `system.dll` files have the following SHA-256 hashes.

| KK9 build | SHA-256 |
| --- | --- |
| 2025082500 | `18b5b515189e3919975461f2eae69eafda681275cc639da121c8a2ae96e262c5` |
| 2025082501 | `5b40ed08f233c92656ec519bf533d8be82423e3264a1f8c4ef959dfe2733bb88` |

The hook checks the PE headers, and each patch verifies the instructions it
uses. Supporting a different game build requires checking its addresses and
tile atlases.

To include the original game modules in CTest, pass
`-DMFCHAX_SYSTEM_DLL_2025082500=<path-to-system.dll>` and
`-DMFCHAX_SYSTEM_DLL_2025082501=<path-to-system.dll>` to CMake at configure
time. Each path enables an independent test. The test maps the game module
and checks that all three patches install without starting the game.

The generated headers are checked in. To regenerate the timer profiles from
both manifests, run `python src/timers/generate_config.py`. To regenerate
the tile coordinates and hashes, supply both installations' `data/tex`
directories in the following order.

```powershell
python tools/generate_tile_data.py "<2025082501>/contents/data/tex" --additional-tex-dir "<2025082500>/contents/data/tex"
```

## Third-party license

```text
﻿MinHook - The Minimalistic API Hooking Library for x64/x86
Copyright (C) 2009-2017 Tsuda Kageyu.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

================================================================================
Portions of this software are Copyright (c) 2008-2009, Vyacheslav Patkov.
================================================================================
Hacker Disassembler Engine 32 C
Copyright (c) 2008-2009, Vyacheslav Patkov.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

-------------------------------------------------------------------------------
Hacker Disassembler Engine 64 C
Copyright (c) 2008-2009, Vyacheslav Patkov.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

```
