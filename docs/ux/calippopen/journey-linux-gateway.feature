Feature: Linux Systems Engineer — Build a CANopen FD gateway / master node
  As a Linux systems engineer
  I want an async C++20 API over SocketCAN with native CAN FD support
  So that I can write clean event-driven CANopen protocol code in a C++ codebase

  Background:
    Given calippopen is available as a CMake dependency
    And a CAN FD capable SocketCAN interface is available (or vcan0 for testing)
    And the project includes the shared OD header "od/device_od.hpp"
    And an executor (Asio io_context or P2300 scheduler) is provided to the calippopen node

  # ── SOCKETCAN FD SETUP ─────────────────────────────────────────────────────

  Scenario: SocketCAN FD driver opens in one call
    Given a physical or virtual CAN FD interface named "can0"
    When the developer writes:
      """cpp
      auto driver = calippopen::SocketCanFdDriver::open("can0").value();
      """
    Then the driver is ready to send and receive CAN FD frames
    And the CanDriver concept is satisfied by SocketCanFdDriver

  Scenario: Error returned when interface does not support CAN FD
    Given a SocketCAN interface that only supports classical CAN (not FD)
    When SocketCanFdDriver::open("can0") is called
    Then it returns std::unexpected with message containing "does not support CAN FD"

  # ── SHARED OD ──────────────────────────────────────────────────────────────

  Scenario: MCU OD header reused on Linux without modification
    Given "od/device_od.hpp" is included in the Linux build
    When the Linux target is compiled with g++ 12+
    Then it compiles successfully with zero warnings
    And no #ifdef guards are present in "od/device_od.hpp"

  # ── ASYNC SDO ──────────────────────────────────────────────────────────────

  Scenario: Typed coroutine SDO upload returns correct value
    Given a CANopen slave on the bus with Node-ID 1
    And OD entry 0x1000 sub0 (Device Type) = 0x00020192 on the slave
    When the Linux master executes:
      """cpp
      uint32_t dt = co_await node.sdo_upload<OD::Index::DeviceType>(1);
      """
    Then dt equals 0x00020192
    And the coroutine resumed after the SDO response was received

  Scenario: SDO upload timeout throws SdoTimeoutError
    Given no slave is responding on Node-ID 5
    When the master awaits sdo_upload for Node-ID 5 with a 500ms timeout
    Then the coroutine throws calippopen::SdoTimeoutError
    And the error contains the Node-ID (5) and OD index

  Scenario: SDO abort code throws SdoAbortError with CiA description
    Given a slave that aborts SDO with code 0x06090011 (subindex does not exist)
    When the master awaits sdo_upload for that entry
    Then the coroutine throws calippopen::SdoAbortError
    And the error message contains "subindex does not exist"

  Scenario: Typed coroutine SDO download updates slave OD entry
    Given a CANopen slave on the bus with Node-ID 1
    When the Linux master executes:
      """cpp
      co_await node.sdo_download<OD::Index::HeartbeatProducerTime>(1, uint16_t{500});
      """
    Then the slave's Heartbeat period changes to 500ms
    And the slave sends Heartbeat frames at the new interval

  # ── ASYNC PDO ──────────────────────────────────────────────────────────────

  Scenario: Typed RPDO subscription delivers correct value
    Given a slave transmitting TPDO with StatusWord (uint16_t) at COB-ID 0x181
    When the master registers:
      """cpp
      node.on_rpdo<OD::Index::StatusWord>(1, [](uint16_t status) { ... });
      """
    Then the lambda receives the correct uint16_t StatusWord value
    And no manual byte offset arithmetic is needed

  Scenario: CAN FD payload handled transparently in PDO
    Given a TPDO with 36 bytes of mapped data (requires CAN FD)
    When the slave sends a CAN FD frame with BRS flag set
    Then the PDO engine on the master receives and decodes all 36 bytes correctly
    And no special FD-specific code path is required in the application

  # ── NMT COMMANDER ──────────────────────────────────────────────────────────

  Scenario: NMT Start transitions remote node to Operational
    Given a slave in Pre-Operational state with Node-ID 2
    When the master calls node.nmt_start(2)
    Then the slave transitions to Operational state
    And begins transmitting configured TPDOs

  Scenario: NMT Reset Communication restarts slave communication parameters
    Given a slave in Operational state with Node-ID 2
    When the master calls node.nmt_reset_communication(2)
    Then the slave sends a Boot-Up message (COB-ID 0x702, payload 0x00)
    And its NMT state is Pre-Operational after reset

  # ── CI TESTING WITH VCAN ───────────────────────────────────────────────────

  Scenario: Integration tests run on vcan0 without physical hardware
    Given vcan0 is up
    And a calippopen slave node is launched in-process with VcanDriver
    And a calippopen master node is launched in-process with VcanDriver on the same vcan0
    When the integration test suite runs
    Then all SDO, PDO, and NMT scenarios pass
    And no physical CAN hardware is required

  Scenario: Integration tests are reproducible in a CI pipeline
    Given a GitHub Actions (or equivalent) CI workflow
    When the workflow runs "cmake --build . --target linux_integration_test"
    Then vcan0 is set up via pre-test script
    And all integration tests pass
    And the workflow produces a JUnit XML report
