# src/CMakeLists.txt
# Compiled (non-header-only) calippopen libraries.
# Only built on the Linux target — MCU builds calippopen::core headers only.

if(NOT CALIPPOPEN_TARGET STREQUAL "linux")
    return()
endif()

# ── calippopen::linux (hosted, SocketCAN, coroutines) ─────────────────────────
# Static library — compiled sources only for the Linux platform layer.
# Headers live under include/calippopen/linux/ and are included by consumers.
# Source files are added here as they are implemented in later steps.

add_library(calippopen_linux STATIC)
add_library(calippopen::linux ALIAS calippopen_linux)

target_link_libraries(calippopen_linux PUBLIC calippopen::core)

target_include_directories(calippopen_linux PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(calippopen_linux PUBLIC cxx_std_20)

# Suppress the ABI note about hardware_destructive_interference_size
# on some g++ versions — not a real warning for this project.
target_compile_options(calippopen_linux PRIVATE
    -Wall
    -Wextra
    $<$<CXX_COMPILER_ID:GNU>:-Wno-interference-size>
)

# Source files are collected from the linux/ subdirectory.
# The glob is intentionally left empty at bootstrap time —
# files are added as the Linux layer is implemented.
file(GLOB_RECURSE LINUX_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/linux/*.cpp"
)
if(LINUX_SOURCES)
    target_sources(calippopen_linux PRIVATE ${LINUX_SOURCES})
else()
    # Add a placeholder .cpp so the static library target is non-empty.
    # This avoids CMake/linker complaints about empty archives.
    # Replaced by real sources in later implementation steps.
    target_sources(calippopen_linux PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/linux/placeholder.cpp"
    )
endif()

# ── calippopen::vcan (test/CI only, depends on calippopen::linux) ─────────────
# Static library used exclusively by integration tests and CI.
# Headers live under include/calippopen/vcan/.

add_library(calippopen_vcan STATIC)
add_library(calippopen::vcan ALIAS calippopen_vcan)

target_link_libraries(calippopen_vcan PUBLIC calippopen::linux)

target_compile_features(calippopen_vcan PUBLIC cxx_std_20)

target_compile_options(calippopen_vcan PRIVATE
    -Wall
    -Wextra
    $<$<CXX_COMPILER_ID:GNU>:-Wno-interference-size>
)

file(GLOB_RECURSE VCAN_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/vcan/*.cpp"
)
if(VCAN_SOURCES)
    target_sources(calippopen_vcan PRIVATE ${VCAN_SOURCES})
else()
    target_sources(calippopen_vcan PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/vcan/placeholder.cpp"
    )
endif()
