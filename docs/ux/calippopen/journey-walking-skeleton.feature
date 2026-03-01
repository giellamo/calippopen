Feature: Walking Skeleton — Heartbeat on Linux and MCU from shared codebase
  As a developer starting a calippopen-based project
  I want a single shared C++20 codebase that compiles and runs on both Linux and MCU
  So that I can validate cross-target parity before building any real protocol logic

  Background:
    Given calippopen is added as a CMake dependency via FetchContent
    And the build system targets both "linux" and "mcu" configurations
    And arm-none-eabi-g++ 12 or later is installed for the MCU target

  # ── OD DEFINITION ──────────────────────────────────────────────────────────

  Scenario: OD defined at compile time is validated by the compiler
    Given a file "od/device_od.hpp" containing a constexpr OD definition
    When the developer runs "cmake --build . --target linux_test"
    Then the build succeeds with zero warnings on -Wall -Wextra -Werror
    And no runtime OD validation code is present in the binary

  Scenario: Malformed OD entry produces a readable compile-time error
    Given an OD entry at index 0x1017 declared with type uint32_t instead of uint16_t
    When the developer runs "cmake --build . --target linux_test"
    Then the compiler emits a static_assert failure
    And the error message names the offending index and expected type

  # ── LINUX / VCAN SMOKE TEST ─────────────────────────────────────────────────

  Scenario: Heartbeat frame transmitted on vcan0
    Given vcan0 is up on the Linux host
    And a calippopen node is configured with Node-ID 1 and Heartbeat period 1000ms
    When the linux binary runs for 2 seconds
    Then at least one CAN FD frame with COB-ID 0x701 is observed on vcan0
    And the first payload byte is 0x05 (NMT Operational state)

  Scenario: Heartbeat frame absent when node is in Pre-Operational state
    Given vcan0 is up on the Linux host
    And a calippopen node is configured with Node-ID 1 and initial state Pre-Operational
    When the linux binary runs for 2 seconds
    Then no frame with COB-ID 0x701 is transmitted
    And a frame with COB-ID 0x701 is transmitted after the node transitions to Operational

  Scenario: Graceful error when vcan0 interface is not up
    Given vcan0 is NOT up on the Linux host
    When the linux binary attempts to open the vcan0 CanDriver
    Then the process exits with a non-zero exit code
    And the error output contains "vcan0 not found"
    And a remediation command is printed to stderr

  # ── MCU CROSS-COMPILATION ───────────────────────────────────────────────────

  Scenario: Shared headers compile for arm-none-eabi without modification
    Given the same "od/device_od.hpp" and "protocol/heartbeat_producer.hpp" from the Linux build
    When the developer runs "cmake --build . --target mcu"
    Then the build succeeds with arm-none-eabi-g++ 12+
    And the output ELF binary links without errors

  Scenario: MCU binary contains no heap allocation
    Given the MCU binary is built with the walking skeleton
    When the linker map is inspected for heap symbols (_malloc_r, __heap_start, operator new)
    Then none of those symbols appear in the map
    And all stack-allocated objects are confirmed in .bss or .data

  Scenario: Concept violation on MCU driver produces a clear compile-time error
    Given a McuCanDriver that is missing the required "send(CanFdFrame)" method
    When the developer runs "cmake --build . --target mcu"
    Then the compiler emits a concept satisfaction error
    And the error message names "CanDriver" concept and the missing method "send"

  # ── CROSS-TARGET PARITY ─────────────────────────────────────────────────────

  Scenario: No #ifdef guards needed in shared headers
    Given the shared headers od/device_od.hpp and protocol/heartbeat_producer.hpp
    When searched for preprocessor directives "#ifdef" and "#if defined"
    Then none are found in the shared headers
    And platform differences are isolated to driver implementations only

  Scenario: Walking Skeleton Definition of Done
    Given all previous scenarios pass
    Then the walking skeleton is complete
    And the project is ready for full protocol implementation (NMT, SDO, PDO)
