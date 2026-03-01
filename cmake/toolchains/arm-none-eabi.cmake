# cmake/toolchains/arm-none-eabi.cmake
# ARM Cortex-M bare-metal toolchain for calippopen::core MCU builds.
#
# Targets: arm-none-eabi-g++ 12+ (Ubuntu 24.04 package: gcc-arm-none-eabi)
# Flags:   -ffreestanding -fno-exceptions -fno-rtti (required by CLAUDE.md)
# No hosted std headers permitted in calippopen::core (ADR-003)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Tell the top-level CMakeLists.txt we are in freestanding MCU mode.
# This suppresses tests and hosted-only library targets.
set(CALIPPOPEN_TARGET "mcu" CACHE STRING "calippopen build target: linux | mcu")

# Locate the cross-compiler. Prefer explicit path, fall back to PATH lookup.
find_program(ARM_GCC   arm-none-eabi-gcc   REQUIRED)
find_program(ARM_GXX   arm-none-eabi-g++   REQUIRED)
find_program(ARM_AR    arm-none-eabi-ar     REQUIRED)
find_program(ARM_STRIP arm-none-eabi-strip  REQUIRED)

set(CMAKE_C_COMPILER   "${ARM_GCC}")
set(CMAKE_CXX_COMPILER "${ARM_GXX}")
set(CMAKE_AR           "${ARM_AR}")
set(CMAKE_STRIP        "${ARM_STRIP}")

# Assembler
set(CMAKE_ASM_COMPILER "${ARM_GCC}")

# Skip compiler test that requires a complete hosted runtime — not available in freestanding mode.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Language standard: C++20 everywhere.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Core freestanding flags — applied to every target that links calippopen::core.
# Individual targets may add -mcpu / -mthumb / -mfpu flags via target_compile_options.
set(CALIPPOPEN_MCU_FLAGS
    "-ffreestanding"
    "-fno-exceptions"
    "-fno-rtti"
    "-ffunction-sections"
    "-fdata-sections"
    "-Wall"
    "-Wextra"
)

# Default CPU flags for CI — can be overridden by the application CMakeLists.
# Using Cortex-M4 as the CI representative target.
set(CALIPPOPEN_MCU_CPU_FLAGS
    "-mcpu=cortex-m4"
    "-mthumb"
)

# Linker: discard unused sections, generate map file for heap symbol inspection.
set(CMAKE_EXE_LINKER_FLAGS_INIT
    "-Wl,--gc-sections -Wl,-Map=${CMAKE_BINARY_DIR}/calippopen_mcu.map"
)

# Search only in the sysroot — do not look in the host's lib directories.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
