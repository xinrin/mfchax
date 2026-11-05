#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

void Log(const char* message);
bool InstallTimers(HMODULE game);
bool InstallTileIndices(HMODULE game);
bool InstallHomeLAN(HMODULE game);
