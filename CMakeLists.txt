cmake_minimum_required(VERSION 3.28)

project(calippopen
    VERSION 0.1.0
    DESCRIPTION "C++20 CANopen FD protocol stack — zero-allocation pure core with Linux hosted layers"
    LANGUAGES CXX
)

# ── Global language standard ─────────────────────────────────────────────────

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ── Build mode detection ─────────────────────────────────────────────────────
# CALIPPOPEN_TARGET is set by the preset or by the toolchain file.
# Allowed values: linux | mcu
# Default: linux (safe for desktop development)

if(NOT DEFINED CALIPPOPEN_TARGET)
    set(CALIPPOPEN_TARGET "linux")
endif()

message(STATUS "calippopen build target: ${CALIPPOPEN_TARGET}")

# ── calippopen::core (INTERFACE — freestanding, zero system links) ───────────
# Header-only library. No .cpp files. No link dependencies.
# Compiles on both Linux (hosted) and MCU (freestanding) — ADR-005.

add_library(calippopen_core INTERFACE)
add_library(calippopen::core ALIAS calippopen_core)

target_include_directories(calippopen_core INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(calippopen_core INTERFACE cxx_std_20)

# MCU preset adds freestanding flags to every consumer of calippopen::core.
if(CALIPPOPEN_TARGET STREQUAL "mcu")
    target_compile_options(calippopen_core INTERFACE
        -ffreestanding
        -fno-exceptions
        -fno-rtti
        -ffunction-sections
        -fdata-sections
        -mcpu=cortex-m4
        -mthumb
    )
endif()

# ── Subdirectories ────────────────────────────────────────────────────────────

add_subdirectory(src)

# ── Tests ─────────────────────────────────────────────────────────────────────
# Tests are only built on the Linux target — MCU target compiles headers only.

if(CALIPPOPEN_TARGET STREQUAL "linux")
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
