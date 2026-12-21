cmake_minimum_required(VERSION 3.22)
project(NINAIVU VERSION 0.1.0 LANGUAGES CXX)

# Core-only by default: the first configure never fetches or requires the VST3 SDK (§14.3).
option(NNV_BUILD_PLUGIN "Build the VST3 plug-in (requires NNV_SDK_ROOT)" OFF)
option(NNV_BUILD_TOOLS "Build nnv_render and nnv_bench" ON)
option(NNV_BUILD_TESTS "Build nnv_tests and register CTest cases" ON)
option(NNV_SANITIZE "Build with address and undefined behaviour sanitizers (GCC/Clang)" OFF)
set(NNV_SDK_ROOT "" CACHE PATH "Pinned VST3 SDK checkout (with submodules)")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# One C runtime everywhere: the VST3 SDK links the static CRT (SMTG_USE_STATIC_CRT), so the engine, presets and
# tools must too, or MSVC refuses to link the plug-in (LNK2038 RuntimeLibrary mismatch).
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(cmake/NnvCompilerFlags.cmake)
include(cmake/NnvVersion.cmake)

add_subdirectory(engine)
add_subdirectory(presets)
if(NNV_BUILD_TOOLS)
  add_subdirectory(tools)
endif()
if(NNV_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
if(NNV_BUILD_PLUGIN)
  add_subdirectory(plugin)
endif()
