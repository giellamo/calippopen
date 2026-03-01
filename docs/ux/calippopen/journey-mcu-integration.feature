Feature: MCU Firmware Engineer — Implement a CANopen FD device node
  As a firmware engineer
  I want a C++20 CANopen FD stack with zero dynamic allocation
  So that I can deploy deterministic, type-safe firmware on any embedded target

  Background:
    Given calippopen is available as a CMake dependency
    And arm-none-eabi-g++ 12 or later is installed
    And the project includes the shared OD header "od/device_od.hpp"

  # ── PORTING ────────────────────────────────────────────────────────────────

  Scenario: CanDriver concept satisfied by a new MCU CAN peripheral
    Given a developer creates "drivers/stm32_fdcan_driver.hpp"
    And implements all methods required by the CanDriver concept
    When the developer builds the MCU target
    Then the concept check passes at compile time
    And no runtime concept validation overhead is present in the binary

  Scenario: Missing concept method produces a named compile error
    Given "drivers/stm32_fdcan_driver.hpp" is missing the "send(CanFdFrame const&)" method
    When the developer builds the MCU target
    Then the compiler emits a concept satisfaction error
    And the error names "calippopen::CanDriver" and "send(CanFdFrame const&)"

  # ── OD DEFINITION ──────────────────────────────────────────────────────────

  Scenario: Object Dictionary validated entirely at compile time
    Given "od/device_od.hpp" contains a complete device OD with Device Type, Heartbeat, and one TPDO
    When the MCU target is built
    Then no OD initialization calls exist in the generated binary
    And the OD data resides in .rodata (flash), not .data or .bss

  Scenario: Duplicate OD index detected at compile time
    Given "od/device_od.hpp" contains two entries at index 0x1017
    When the MCU target is built
    Then the compiler emits a static_assert failure naming the duplicate index

  # ── PROTOCOL OPERATION ─────────────────────────────────────────────────────

  Scenario: NMT state machine transitions from Initializing to Operational
    Given a calippopen node with Node-ID 1 is running on the MCU
    When it completes initialization
    Then it transitions to Pre-Operational automatically
    And sends a Boot-Up message (COB-ID 0x701, payload 0x00)

  Scenario: NMT Start command transitions node to Operational
    Given the node is in Pre-Operational state
    When a NMT Start Remote Node command is received for Node-ID 1
    Then the node transitions to Operational state
    And begins transmitting Heartbeat frames at the configured interval

  Scenario: TPDO transmitted at configured interval in Operational state
    Given a TPDO mapped to OD entry 0x6000 sub0 (uint8_t)
    And the node is in Operational state
    When 100ms elapses
    Then a CAN FD frame is sent with the correct COB-ID and the value of 0x6000 sub0

  Scenario: RPDO updates OD entry on reception
    Given a RPDO mapped to OD entry 0x6200 sub0 (uint8_t)
    When a CAN FD frame with the RPDO COB-ID is received
    Then OD entry 0x6200 sub0 is updated to the received value

  Scenario: SDO upload responds with OD entry value
    Given OD entry 0x1000 sub0 (Device Type) = 0x00000000
    When an SDO upload request for 0x1000 sub0 is received from Node-ID 127
    Then the SDO response contains 0x00000000 as a 4-byte expedited reply

  # ── ZERO ALLOCATION GUARANTEE ──────────────────────────────────────────────

  Scenario: MCU binary contains no heap allocation
    Given the walking skeleton or any protocol scenario is built for MCU
    When the linker map is inspected
    Then no heap symbols (_malloc_r, __heap_start, operator new) appear in the map

  # ── LINUX SIMULATION BEFORE FLASH ──────────────────────────────────────────

  Scenario: Protocol logic tested on Linux with vcan before hardware flash
    Given the same "od/device_od.hpp" is built for Linux with VcanDriver
    And vcan0 is up on the Linux host
    When all protocol scenarios (NMT, PDO, SDO) are executed against vcan0
    Then all scenarios pass without physical MCU hardware
    And the Linux binary is built from the same shared headers as the MCU binary
