# Acceptance Criteria — calippopen

**Epic**: calippopen — CANopen FD stack in C++20 (Linux + MCU)
**Date**: 2026-02-28
**Wave**: DISCUSS
**Format**: Given-When-Then (Gherkin-style)

All criteria are directly traceable to user stories in `user-stories.md`.

---

## US-01 — CMake Bootstrap

**AC-01a** — FetchContent integration
```gherkin
Given a CMakeLists.txt that includes calippopen via FetchContent_Declare
When cmake . is run with a Linux toolchain
Then cmake --build . --target linux_test compiles successfully
```

**AC-01b** — MCU toolchain auto-configured
```gherkin
Given a CMakeLists.txt that includes calippopen via FetchContent_Declare
When cmake . is run with the provided arm-none-eabi toolchain file
Then cmake --build . --target mcu compiles successfully
```

**AC-01c** — Minimum CMake version enforced
```gherkin
Given CMake version < 3.28 is used
When cmake . is run
Then cmake emits an error naming the minimum required version
```

---

## US-02 — Cross-Target Parity Proof

**AC-02a** — No #ifdef in shared headers
```gherkin
Given the source tree of calippopen::core and any user-provided od/device_od.hpp
When searched for #ifdef and #if defined directives
Then none are found in any shared header
```

**AC-02b** — Same file included on both targets
```gherkin
Given od/device_od.hpp is included by both linux_test and mcu CMake targets
When both targets are built
Then both builds succeed without modification to the shared header
```

---

## US-03 — Compile-Time OD Definition

**AC-03a** — OD is constexpr
```gherkin
Given a valid od/device_od.hpp
When the MCU target is built
Then the OD data appears in .rodata in the linker map
And no OD initialization function appears in .text
```

**AC-03b** — Typed OD entries
```gherkin
Given an OD entry defined as HeartbeatProducerTime at index 0x1017 with type uint16_t
When the OD is accessed via the stack API
Then the returned value is of type uint16_t, not void* or uint8_t*
```

---

## US-04 — Compile-Time OD Error Messages

**AC-04a** — Duplicate index error
```gherkin
Given two OD entries at the same index 0x1017 sub0
When the target is compiled
Then the compiler emits a static_assert failure
And the message contains "duplicate OD entry" and the index "0x1017"
```

**AC-04b** — Type mismatch error
```gherkin
Given an OD entry at 0x1017 sub0 declared with uint32_t instead of uint16_t
When the target is compiled
Then the compiler emits a static_assert failure naming the expected type uint16_t
```

---

## US-05 — MCU CanDriver Concept

**AC-05a** — Concept satisfied by correct driver
```gherkin
Given a driver struct implementing send(CanFdFrame const&), receive(), open(), and close()
When instantiated as CanDriver<MyDriver>
Then the build succeeds with no concept-related errors
```

**AC-05b** — Concept violation named at compile time
```gherkin
Given a driver struct missing the send() method
When instantiated as CanDriver<MyDriver>
Then the compiler names the missing method and the concept in the error output
```

---

## US-06 — SocketCAN FD Driver

**AC-06a** — Opens CAN FD socket
```gherkin
Given a CAN FD capable interface "can0" is up
When SocketCanFdDriver::open("can0") is called
Then it returns a ready driver with std::expected value (not std::unexpected)
```

**AC-06b** — Non-FD interface returns error
```gherkin
Given a classical CAN-only interface "can0"
When SocketCanFdDriver::open("can0") is called
Then it returns std::unexpected with message containing "does not support CAN FD"
```

---

## US-07 — VcanDriver for CI

**AC-07a** — Connects to vcan0
```gherkin
Given vcan0 is up (modprobed and linked)
When VcanDriver::open("vcan0") is called
Then it returns a ready driver
And CAN FD frames can be sent and received via the driver
```

---

## US-08 — NMT State Machine

**AC-08a** — Boot-Up message on init
```gherkin
Given a calippopen node with Node-ID 1 starts on vcan0
When the node completes initialization
Then a CAN frame with COB-ID 0x701 and payload 0x00 is transmitted on vcan0
```

**AC-08b** — NMT Start transitions to Operational
```gherkin
Given the node is in Pre-Operational state
When a NMT Start Remote Node command is sent to Node-ID 1
Then the node transitions to Operational state
And begins transmitting Heartbeat frames
```

**AC-08c** — NMT Reset Communication restarts comms
```gherkin
Given the node is in Operational state
When a NMT Reset Communication command is received
Then the node sends a new Boot-Up message
And its state is Pre-Operational
```

---

## US-09 — NMT Commander

**AC-09a** — Start command sent correctly
```gherkin
Given a master node connected to vcan0
When node.nmt_start(2) is called
Then a CAN frame with COB-ID 0x000 and payload [0x01, 0x02] is sent on vcan0
```

---

## US-10 — Heartbeat Producer

**AC-10a** — Heartbeat sent at configured interval
```gherkin
Given a node with Node-ID 1 and Heartbeat period 1000ms in Operational state
When 2100ms elapses
Then at least 2 CAN frames with COB-ID 0x701 are observed on vcan0
```

**AC-10b** — Heartbeat not sent in Stopped state
```gherkin
Given the node is in Stopped state
When 2000ms elapses
Then no CAN frame with COB-ID 0x701 is observed on vcan0
```

---

## US-12 — SDO Server

**AC-12a** — Expedited upload responds correctly
```gherkin
Given OD entry 0x1000 sub0 = 0x00020192 (uint32_t)
When an SDO upload request for 0x1000 sub0 arrives from master Node-ID 127
Then the node sends an SDO expedited response containing 0x00020192
```

**AC-12b** — SDO download updates OD entry
```gherkin
Given OD entry 0x1017 sub0 (Heartbeat period) = 1000ms
When an SDO download request sets 0x1017 sub0 = 500 (uint16_t)
Then the node's Heartbeat period changes to 500ms
And the next Heartbeat frame is transmitted within 600ms
```

**AC-12c** — SDO abort on read-only entry write
```gherkin
Given OD entry 0x1000 sub0 is read-only
When an SDO download request targets 0x1000 sub0
Then the node sends an SDO abort with code 0x06010002 (attempt to write to read-only)
```

---

## US-13 — Async SDO Client

**AC-13a** — Coroutine SDO upload returns typed value
```gherkin
Given a slave on Node-ID 1 with Device Type 0x00020192
When the master executes co_await node.sdo_upload<OD::Index::DeviceType>(1)
Then the coroutine returns uint32_t value 0x00020192
And the coroutine did not block the executor thread
```

**AC-13b** — SDO download confirmed
```gherkin
Given a slave on Node-ID 1
When the master executes co_await node.sdo_download<OD::Index::HeartbeatProducerTime>(1, uint16_t{500})
Then the coroutine completes without exception
And the slave's Heartbeat period is 500ms
```

---

## US-14 — SDO Error Propagation

**AC-14a** — Timeout throws SdoTimeoutError
```gherkin
Given no slave is present on Node-ID 5
When co_await node.sdo_upload is called for Node-ID 5 with 500ms timeout
Then SdoTimeoutError is thrown
And the error object contains node_id=5 and the requested OD index
```

**AC-14b** — Abort throws SdoAbortError with description
```gherkin
Given a slave that aborts SDO with code 0x06090011
When the master awaits the SDO upload
Then SdoAbortError is thrown
And error.message() contains "subindex does not exist"
```

---

## US-15 — Compile-Time PDO Mapping

**AC-15a** — Valid PDO mapping compiles
```gherkin
Given a TPDO mapped to OD entry 0x6000 sub1 (uint8_t, readable)
When the MCU target is compiled
Then the build succeeds
```

**AC-15b** — Invalid PDO mapping (write-only entry) fails at compile time
```gherkin
Given a TPDO mapped to OD entry 0x6200 sub1 (uint8_t, write-only)
When the MCU target is compiled
Then a static_assert failure is emitted: "TPDO mapping requires readable OD entry"
```

---

## US-16 — Typed RPDO Subscription

**AC-16a** — Callback receives correct typed value
```gherkin
Given a slave transmitting TPDO with StatusWord (uint16_t = 0x0037) at COB-ID 0x181
When the master has registered on_rpdo<OD::Index::StatusWord>(1, callback)
Then the callback receives uint16_t value 0x0037
And no byte offset arithmetic is present in application code
```

---

## US-17 — Transparent CAN FD

**AC-17a** — 36-byte PDO transmitted as FD frame
```gherkin
Given a TPDO with 36 mapped bytes
When the node transmits the TPDO
Then the transmitted CAN frame has DLC 36 and BRS flag set
And no application-level FD-specific code was required
```

**AC-17b** — FD and classical CAN coexist on the same bus
```gherkin
Given a mixed network with one FD-capable and one classical CAN node
When both nodes communicate
Then the FD node sends FD frames to FD peers
And falls back to classical frames (≤ 8 bytes, BRS not set) for classical peers
```

---

## US-18 — Walking Skeleton CI

**AC-18a** — CI target validates cross-target parity
```gherkin
Given cmake --build . --target ci is run
When the target completes
Then it has run the Linux Heartbeat smoke test on vcan0
And cross-compiled the MCU target with arm-none-eabi-g++
And both steps reported success
```

---

## US-19 — Integration Test Suite

**AC-19a** — Full protocol coverage on vcan
```gherkin
Given cmake --build . --target linux_integration_test is run
When all tests complete
Then NMT lifecycle, SDO upload/download, TPDO/RPDO exchange, and Heartbeat monitoring are all exercised
And all tests pass
And a JUnit XML report is produced
```
