#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "build.h"

void Log(const char* message);
bool InstallTimers(HMODULE game, GameBuild build);
bool InstallTileIndices(HMODULE game, GameBuild build);
bool InstallHomeLAN(HMODULE game, GameBuild build);
