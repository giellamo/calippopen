# tests/CMakeLists.txt
# Test suite root — only active on the Linux target.
#
# Test organization:
#   tests/unit/          — pure function unit tests (no vcan, no IO)
#   tests/integration/   — vcan integration tests (require NET_ADMIN + vcan0 up)
#   tests/acceptance/    — acceptance/walking-skeleton tests (mix of integration + compile-time)

# ── Catch2 discovery ──────────────────────────────────────────────────────────
# Strategy: prefer an installed Catch2 v3 (Docker image installs v3.7.1 from source).
# Fall back to FetchContent if not found, so the preset also works on developer hosts
# that have not yet built the container.

find_package(Catch2 3 QUIET)
if(NOT Catch2_FOUND)
    message(STATUS "Catch2 v3 not found via find_package — fetching v3.7.1 from GitHub")
    include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.7.1
        GIT_SHALLOW    ON
    )
    FetchContent_MakeAvailable(Catch2)
endif()

include(Catch)

# ── Subdirectories ────────────────────────────────────────────────────────────

add_subdirectory(unit)
add_subdirectory(acceptance)
