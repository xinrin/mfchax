#define WIN32_LEAN_AND_MEAN
#include <windows.h>

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) {
        return 1;
    }
    // Map the target for PE/code validation without running its entry point.
    if (argc == 3 && !LoadLibraryExA(argv[2], nullptr, DONT_RESOLVE_DLL_REFERENCES)) {
        return 2;
    }
    if (!LoadLibraryA(argv[1])) {
        return 3;
    }
    // The worker runs after DllMain. CTest checks the worker's output.
    Sleep(800);
    return 0;
}
