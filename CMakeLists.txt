# Own engine for Future Cop: L.A.P.D. (engine/, app/, tests/). Build: uv run --no-project python -I tools/build.py
# Windows XP SP3 (32 bit) and later: Visual Studio 2022 with toolset v141_xp, Win32, C++17, static runtime.
# macOS on Apple Silicon: clang and SDL2, sh tools/build-mac.sh (docs/macos.md).
# Linux: clang or gcc and SDL2, sh tools/build-linux.sh (docs/linux.md).
cmake_minimum_required(VERSION 3.20)
project(futurecop LANGUAGES CXX)

# The check builds of tools/check.py (RE_CHECK = asan or leak) run with v143 and Ninja.
if(WIN32 AND (NOT MSVC OR (NOT RE_CHECK AND (NOT CMAKE_GENERATOR_TOOLSET STREQUAL "v141_xp" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4))))
  message(FATAL_ERROR "Configure with Visual Studio 2022, -A Win32 -T v141_xp (tools/build.py)")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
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
else()
  # No fused multiply-add: the simulation has to come out as on Windows.
  add_compile_options(-ffp-contract=off)
  set(ANVIL_SDL ON)
endif()

# Shared code of the rebuilds, always on a fixed tag. Local checkout: -DFETCHCONTENT_SOURCE_DIR_ANVIL=<path>.
include(FetchContent)
FetchContent_Declare(anvil GIT_REPOSITORY https://github.com/maluramichael/anvil.git GIT_TAG v0.55.1)
set(ANVIL_BUILD_TESTS OFF)
FetchContent_MakeAvailable(anvil)
# The licence of the launcher's fonts at a fixed place, for the portable zip (tools/build_setup.py).
configure_file("${anvil_SOURCE_DIR}/third_party/archivo/OFL.txt" "${CMAKE_BINARY_DIR}/OFL.txt" COPYONLY)

# Warnings as errors for our own code only (after anvil, which sets its own).
if(MSVC)
  add_compile_options(/W4 /WX)
else()
  # Fields left out of an initialiser take their default, as MSVC accepts at /W4.
  add_compile_options(-Wall -Wextra -Wno-missing-field-initializers -Werror)
endif()

# Errors of MSVC that clang reports only on request.
set(RE_ALLOW_INT_TO_FLOAT ON)  # many old places in arithmetic, MSVC accepts them
include(cmake/ReWarnings.cmake)

set(FUTURECOP_VERSION "0.0.0-dev" CACHE STRING "version of launcher and setup, tools/build.py --version")

add_subdirectory(engine)
add_subdirectory(app)
add_subdirectory(launcher)
if(WIN32)
  add_subdirectory(setup)
endif()
add_subdirectory(tests)
