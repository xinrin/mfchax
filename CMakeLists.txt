cmake_minimum_required(VERSION 3.20)
project(mfchax LANGUAGES C CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "mfchax requires a 32-bit Windows target (Visual Studio: -A Win32).")
endif()

if(MSVC)
    # The hook is loaded into the game; do not require an extra CRT installation.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(minhook STATIC
    third_party/minhook/src/buffer.c
    third_party/minhook/src/hook.c
    third_party/minhook/src/trampoline.c
    third_party/minhook/src/hde/hde32.c)
target_include_directories(minhook PUBLIC third_party/minhook/include)

add_library(mfchax SHARED src/mfchax.cpp src/timers.cpp src/tiles.cpp src/tiles_art.cpp src/network.cpp)
target_compile_features(mfchax PRIVATE cxx_std_20)
target_link_libraries(mfchax PRIVATE minhook)
set_target_properties(mfchax PROPERTIES PREFIX "")
if(MSVC)
    target_compile_options(mfchax PRIVATE /W4 /permissive-)
elseif(MINGW)
    target_link_options(mfchax PRIVATE -static-libgcc -static-libstdc++)
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    README.md third_party/minhook/LICENSE.txt)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/README.md" package_readme)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook/LICENSE.txt" minhook_license)
set(package_readme_path "${CMAKE_CURRENT_BINARY_DIR}/mfchax-release-readme.md")
file(CONFIGURE OUTPUT "${package_readme_path}"
    CONTENT "${package_readme}\n## Third-party license\n\n```text\n${minhook_license}\n```\n"
    @ONLY NEWLINE_STYLE LF)

install(TARGETS mfchax RUNTIME DESTINATION .)
install(FILES mfchax.ini DESTINATION .)
install(FILES "${package_readme_path}" DESTINATION . RENAME README.md)

include(CTest)
if(BUILD_TESTING)
    add_executable(timer_policy_test tests/timer_policy.cpp)
    target_compile_features(timer_policy_test PRIVATE cxx_std_17)
    add_test(NAME timer_policy COMMAND timer_policy_test)

    add_executable(network_patch_test tests/network_patch.cpp src/network.cpp)
    target_compile_features(network_patch_test PRIVATE cxx_std_20)
    add_test(NAME home_lan_patch COMMAND network_patch_test)

    add_executable(load_hook_test tests/load_hook.cpp)
    add_library(load_hook_fixture SHARED tests/load_fixture.cpp)
    set_target_properties(load_hook_fixture PROPERTIES OUTPUT_NAME system PREFIX "")
    add_test(NAME dll_startup
        COMMAND "${CMAKE_COMMAND}"
            "-DHOOK=$<TARGET_FILE:mfchax>"
            "-DLOADER=$<TARGET_FILE:load_hook_test>"
            "-DFIXTURE=$<TARGET_FILE:load_hook_fixture>"
            "-DROOT=${CMAKE_CURRENT_BINARY_DIR}/startup-test"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/startup.cmake")

    foreach(datecode IN ITEMS 2025082500 2025082501)
        set(module_var "MFCHAX_SYSTEM_DLL_${datecode}")
        set(${module_var} "" CACHE FILEPATH "Optional original KK9 ${datecode} system.dll for compatibility tests")
        if(${module_var})
            add_test(NAME compatibility_${datecode}
                COMMAND "${CMAKE_COMMAND}"
                    "-DHOOK=$<TARGET_FILE:mfchax>"
                    "-DLOADER=$<TARGET_FILE:load_hook_test>"
                    "-DGAME=${${module_var}}"
                    "-DDATECODE=${datecode}"
                    "-DINI=${CMAKE_CURRENT_SOURCE_DIR}/mfchax.ini"
                    "-DROOT=${CMAKE_CURRENT_BINARY_DIR}/compat-${datecode}-$<CONFIG>"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/compatibility.cmake")
        endif()
    endforeach()
endif()
