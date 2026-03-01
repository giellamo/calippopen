# tests/unit/CMakeLists.txt
# Unit test suite for calippopen::core pure functions.
#
# All unit tests:
#   - Test pure domain logic only (no vcan, no IO, no hardware)
#   - Compile with the same freestanding-compatible headers as production code
#   - Are registered with CTest under the "unit" label
#
# Catch2 is provided by the parent tests/CMakeLists.txt via find_package.

add_subdirectory(core)
