# tests/acceptance/calippopen/CMakeLists.txt
#
# Acceptance test suite for calippopen Walking Skeleton (Feature 0).
# Uses Catch2 v3. Tests are tagged [integration], [compile-time], [cross-compile].
#
# Requirements:
#   - vcan0 available for [integration] tests (CAP_NET_ADMIN or root)
#   - arm-none-eabi-g++ 12+ in PATH for [cross-compile] tests
#   - CMAKE_SOURCE_DIR available via target_compile_definitions
#
# Catch2 is provided by the parent tests/CMakeLists.txt via find_package.
# The Docker image installs Catch2 v3.7.1 from source (see Dockerfile).

# ─── Acceptance test binary ───────────────────────────────────────────────────

add_executable(calippopen_acceptance_tests
    walking_skeleton_test.cpp
    ci_infrastructure_test.cpp
)

target_compile_features(calippopen_acceptance_tests PRIVATE cxx_std_20)

target_compile_options(calippopen_acceptance_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    # Suppress Catch2 internal warnings that are not our concern.
    -Wno-unused-parameter
)

# Inject CMake paths so test code can locate source and build directories.
# These are used by compile-time tests (snippet compilation, artifact checks).
target_compile_definitions(calippopen_acceptance_tests PRIVATE
    CMAKE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    CMAKE_BINARY_DIR="${CMAKE_BINARY_DIR}"
)

target_include_directories(calippopen_acceptance_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/include   # calippopen headers
    ${CMAKE_CURRENT_SOURCE_DIR}   # helpers/ relative to test source
)

target_link_libraries(calippopen_acceptance_tests PRIVATE
    calippopen::vcan    # VcanDriver — the CanDriver driving port for Linux CI
    calippopen::core    # Node, OdMap, OdEntry, NmtState, CanFdFrame
    Catch2::Catch2WithMain
)

# ─── CTest integration ────────────────────────────────────────────────────────

include(Catch)

# Register all discovered Catch2 scenarios as CTest tests.
catch_discover_tests(calippopen_acceptance_tests
    TEST_PREFIX "acceptance::"
    # Run [integration] tests separately so CI can skip them on hosts without vcan.
    # Default CTest run excludes [integration] and [cross-compile] to keep unit CI fast.
    # To run integration tests: ctest -L integration
    PROPERTIES LABELS "acceptance"
)

# ─── Named test targets for developer workflow ────────────────────────────────

# Run all acceptance tests.
add_custom_target(run_acceptance_tests
    COMMAND calippopen_acceptance_tests --reporter console --colour-mode ansi
    DEPENDS calippopen_acceptance_tests
    COMMENT "Running all acceptance tests (including [pending] which will be skipped)"
)

# Run only integration tests (requires vcan0 up).
add_custom_target(run_integration_tests
    COMMAND calippopen_acceptance_tests [integration] --reporter console --colour-mode ansi
    DEPENDS calippopen_acceptance_tests
    COMMENT "Running [integration] acceptance tests — vcan0 must be up"
)

# Run only compile-time tests (no vcan needed).
add_custom_target(run_compile_time_tests
    COMMAND calippopen_acceptance_tests [compile-time] --reporter console --colour-mode ansi
    DEPENDS calippopen_acceptance_tests
    COMMENT "Running [compile-time] acceptance tests"
)

# ─── vcan0 setup helper target ────────────────────────────────────────────────
# Convenience target to bring up vcan0 before running integration tests.
# Requires sudo / CAP_NET_ADMIN.

add_custom_target(vcan_up
    COMMAND bash -c "modprobe vcan 2>/dev/null || true"
    COMMAND bash -c "ip link add vcan0 type vcan 2>/dev/null || true"
    COMMAND bash -c "ip link set vcan0 up"
    COMMENT "Bringing up vcan0 virtual CAN interface"
)

add_custom_target(vcan_down
    COMMAND bash -c "ip link set vcan0 down 2>/dev/null || true"
    COMMAND bash -c "ip link delete vcan0 2>/dev/null || true"
    COMMENT "Tearing down vcan0 virtual CAN interface"
)

# ─── CI composite target ──────────────────────────────────────────────────────
# cmake --build . --target ci
# Runs:
#   1. Walking skeleton Linux acceptance tests (Heartbeat on vcan)
#   2. Compile-time tests (concept violations, OD errors, no-#ifdef check)
# MCU cross-compile is handled by the top-level mcu target (separate CMake config).

add_custom_target(ci
    # Step 1: ensure vcan0 is up.
    COMMAND bash -c "modprobe vcan 2>/dev/null || true"
    COMMAND bash -c "ip link add vcan0 type vcan 2>/dev/null || true"
    COMMAND bash -c "ip link set vcan0 up"
    # Step 2: run the first walking skeleton and compile-time scenarios.
    COMMAND calippopen_acceptance_tests
        "[walking_skeleton],[compile-time]"
        --reporter console
        --colour-mode ansi
    # Step 3: tear down vcan0.
    COMMAND bash -c "ip link set vcan0 down 2>/dev/null || true"
    COMMAND bash -c "ip link delete vcan0 2>/dev/null || true"
    DEPENDS calippopen_acceptance_tests
    COMMENT "CI: running walking skeleton + compile-time acceptance tests"
)
