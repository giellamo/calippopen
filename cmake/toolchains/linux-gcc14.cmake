# cmake/toolchains/linux-gcc14.cmake
# Linux hosted toolchain for calippopen::linux and calippopen::vcan targets.
#
# Targets: g++-14 on Ubuntu 24.04 (Docker image)
# Standard: C++20 with hosted stdlib
# Flags: -Wall -Wextra -Werror (applied via preset or parent CMakeLists)

set(CMAKE_SYSTEM_NAME Linux)

# Prefer g++-14 explicitly; if not found fall back to the default g++.
find_program(GXX_14 g++-14)
if(GXX_14)
    set(CMAKE_CXX_COMPILER "${GXX_14}")
    find_program(GCC_14 gcc-14)
    if(GCC_14)
        set(CMAKE_C_COMPILER "${GCC_14}")
    endif()
else()
    message(WARNING
        "g++-14 not found — falling back to default g++. "
        "Install via: sudo apt-get install g++-14"
    )
endif()

# Language standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags for calippopen Linux targets.
# -Wno-interference-size: silences std::hardware_destructive_interference_size
# ABI warning on some g++ versions — noise, not a real issue.
set(CALIPPOPEN_LINUX_FLAGS
    "-Wall"
    "-Wextra"
    "-Wno-interference-size"
)
