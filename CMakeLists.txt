# Own engine for Future Cop: L.A.P.D. (engine/, app/, tests/). Build: pwsh -File tools/build.ps1
# Windows XP SP3 (32 bit) and later: Visual Studio 2022 with toolset v141_xp, Win32, C++17, static runtime.
cmake_minimum_required(VERSION 3.20)
project(futurecop LANGUAGES CXX)

# The check builds of tools/check.ps1 (RE_CHECK = asan or leak) run with v143 and Ninja.
if(NOT MSVC OR (NOT RE_CHECK AND (NOT CMAKE_GENERATOR_TOOLSET STREQUAL "v141_xp" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)))
  message(FATAL_ERROR "Configure with Visual Studio 2022, -A Win32 -T v141_xp (tools/build.ps1)")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static runtime: the exe runs without an installed VC redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# /Zc:threadSafeInit-: thread-safe static locals need TLS calls that XP does not have.
add_compile_options(/utf-8 /EHsc /Zc:threadSafeInit- /Zc:__cplusplus)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0501 WINVER=0x0501 UNICODE _UNICODE
                        _CRT_SECURE_NO_WARNINGS)
# /permissive- breaks with SDK 7.1A (objbase.h) and is for the v143 check builds only.
if(RE_CHECK)
  add_compile_options(/permissive-)
endif()

# Check builds (asan, leak) after our own settings, because they replace the runtime.
include(cmake/ReCheck.cmake)
# /MP only in the normal build: Ninja spreads the check builds itself, and clang-tidy reports the switch per file.
if(NOT RE_CHECK)
  add_compile_options(/MP4)
endif()

# Shared code of the rebuilds, always on a fixed tag. Local checkout: -DFETCHCONTENT_SOURCE_DIR_ANVIL=<path>.
include(FetchContent)
FetchContent_Declare(anvil GIT_REPOSITORY https://github.com/maluramichael/anvil.git GIT_TAG v0.3.0)
set(ANVIL_BUILD_TESTS OFF)
FetchContent_MakeAvailable(anvil)

# Warnings as errors for our own code only (after anvil, which sets its own).
add_compile_options(/W4 /WX)

add_subdirectory(engine)
add_subdirectory(app)
add_subdirectory(setup)
add_subdirectory(tests)
