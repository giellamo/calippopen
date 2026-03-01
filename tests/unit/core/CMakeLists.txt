# tests/unit/core/CMakeLists.txt
# Unit tests for calippopen::core foundational value types.
#
# Tests: CanFdFrame, DriverError, AccessType.
# No vcan, no IO, no driver stubs needed — pure value type tests.

add_executable(calippopen_unit_tests
    test_core_types.cpp
)

target_compile_features(calippopen_unit_tests PRIVATE cxx_std_20)

target_compile_options(calippopen_unit_tests PRIVATE
    -Wall
    -Wextra
    -Werror
    -Wno-unused-parameter
)

target_link_libraries(calippopen_unit_tests PRIVATE
    calippopen::core
    Catch2::Catch2WithMain
)

# ─── CTest integration ────────────────────────────────────────────────────────

include(Catch)

catch_discover_tests(calippopen_unit_tests
    TEST_PREFIX "unit::"
    PROPERTIES LABELS "unit"
)
