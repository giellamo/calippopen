# Requirements — calippopen

**Epic**: calippopen — CANopen FD stack in C++20 (Linux + MCU)
**Date**: 2026-02-28
**Wave**: DISCUSS
**Source**: JTBD analysis (J1–J3) + journey maps (Walking Skeleton, MCU Integration, Linux Gateway)

---

## Functional Requirements

### FR-01 — Object Dictionary DSL
The stack shall provide a compile-time Object Dictionary (OD) definition mechanism using C++20 `constexpr`, templates, and concepts.

- OD entries shall be typed (index, subindex, data type, access type, default value)
- Duplicate entries at the same index/subindex shall be detected at compile time
- Type mismatches (e.g., `uint32_t` for a `uint16_t` entry) shall be compile-time errors
- The OD shall reside entirely in `.rodata` (flash) on MCU targets — no runtime initialization
- **Source**: J1 (MCU), J3 (shared headers)

### FR-02 — CanDriver Abstraction
The stack shall define a `CanDriver` C++20 concept that decouples protocol logic from hardware.

- Drivers shall implement: `send(CanFdFrame const&)`, `receive() -> CanFdFrame`, plus lifecycle methods
- Concept satisfaction shall be checked at compile time (not runtime)
- Provided implementations: `VcanDriver` (Linux CI), `SocketCanFdDriver` (Linux production)
- MCU drivers are user-provided and must satisfy the concept
- **Source**: J1, J2, J3

### FR-03 — CAN FD Support
The stack shall support CAN FD (ISO 11898-1:2015) as a first-class, transparent feature.

- `CanFdFrame` shall carry up to 64-byte payload, DLC, BRS flag, and ESI flag
- Protocol layers (SDO, PDO) shall handle FD payloads without a special code path
- CAN FD is available on both MCU and Linux targets
- **Source**: J1, J2 (original project description: "open to FD")

### FR-04 — NMT State Machine (Device Role)
The stack shall implement a CiA 301-compliant NMT state machine for device (slave) nodes.

- States: Initializing → Pre-Operational → Operational ↔ Stopped
- Boot-Up message sent on transition from Initializing to Pre-Operational
- NMT commands received and processed: Start, Stop, Enter Pre-Op, Reset App, Reset Comm
- **Source**: J1

### FR-05 — NMT Commander (Master Role)
The stack shall provide an `NmtCommander` for master/gateway use on Linux.

- Send NMT commands to specific Node-IDs or all nodes (broadcast)
- Async API compatible with the executor model (FR-10)
- **Source**: J2

### FR-06 — Heartbeat Producer and Consumer
The stack shall implement CiA 301 Heartbeat protocol.

- Heartbeat period configurable via OD entry 0x1017 sub0
- Producer: sends Heartbeat frame at configured interval when Operational or Pre-Operational
- Consumer: monitors remote node heartbeats; reports loss events
- **Source**: J1, J2

### FR-07 — SDO Server
The stack shall implement a CiA 301 SDO server for device (slave) nodes.

- Expedited transfer for entries ≤ 4 bytes
- Segmented transfer for entries > 4 bytes
- Block transfer (CiA 301 section 7.2.4.3) optional in first release
- All OD entries automatically served; no per-entry registration required
- **Source**: J1

### FR-08 — SDO Client (Async)
The stack shall provide an async SDO client for master/gateway nodes.

- Upload: `co_await node.sdo_upload<OD::Index::X>(node_id)` returns typed value
- Download: `co_await node.sdo_download<OD::Index::X>(node_id, value)`
- Timeout: configurable per call; throws `SdoTimeoutError` on expiry
- Abort: throws `SdoAbortError` with CiA abort code and human-readable description
- **Source**: J2

### FR-09 — PDO Engine
The stack shall implement CiA 301 Process Data Object protocol.

- TPDO and RPDO support
- Transmission types: synchronous (on SYNC), event-driven (on change or timer)
- PDO mappings defined in OD at compile time; consistency validated against OD entries
- Typed RPDO subscription API: `node.on_rpdo<OD::Index::X>(node_id, callback)`
- **Source**: J1, J2

### FR-10 — Async Executor API (Linux)
The Linux API shall support executor-based async programming.

- SDO client returns awaitables compatible with C++20 coroutines
- Executor injected by caller; calippopen does not mandate a specific runtime
- Supported executors: Asio `io_context`, P2300-compliant `std::execution` scheduler, custom executor satisfying the `Executor` concept
- **Source**: J2

### FR-11 — Cross-Target Shared Headers
Shared protocol headers shall compile unchanged on both Linux (hosted) and MCU (freestanding) targets.

- No hosted standard library headers (`<iostream>`, `<fstream>`, `<thread>`, etc.) in shared headers
- Permitted in shared headers: `<cstdint>`, `<cstddef>`, `<type_traits>`, `<concepts>`, `<array>`, `<span>`, `<expected>`, `<optional>`
- No `#ifdef` platform guards in shared OD or protocol headers
- **Source**: J3

### FR-12 — CMake Integration
The stack shall ship first-class CMake support.

- `FetchContent`-compatible CMake package
- Separate CMake targets: `calippopen::core` (shared, freestanding), `calippopen::linux` (hosted, SocketCAN), `calippopen::vcan` (test/CI)
- Provided toolchain files: `cmake/toolchain-linux.cmake`, `cmake/toolchain-arm-none-eabi.cmake`
- **Source**: J1, J2, J3

---

## Non-Functional Requirements

### NFR-01 — Zero Heap Allocation (MCU target)
The MCU build shall produce zero dynamic heap allocation in protocol logic. No calls to `new`, `delete`, `malloc`, or `free` shall appear in the MCU binary's protocol code.

### NFR-02 — Compiler Compatibility
- MCU: arm-none-eabi-g++ 12+, IAR Embedded Workbench (C++20 mode)
- Linux: g++ 12+, clang 14+
- All with `-std=c++20 -Wall -Wextra -Werror`

### NFR-03 — Freestanding C++20
Shared headers shall be freestanding-compatible. The MCU build shall compile with `-ffreestanding`. No exceptions or RTTI required (but not prohibited) in the core.

### NFR-04 — CiA 301 Compliance
Protocol behavior shall conform to CiA 301 v4.2 (CANopen Application Layer and Communication Profile).

### NFR-05 — Thread Safety (Linux)
The Linux driver and protocol engine shall be safe for concurrent use from multiple threads. SDO transfers and PDO subscriptions shall be protected against data races (verified with ThreadSanitizer).

### NFR-06 — Test Coverage
- Unit tests for OD DSL, NMT state machine, SDO encode/decode, PDO mapping
- Integration tests on vcan for full protocol flows
- Walking Skeleton CI check: Linux test + MCU cross-compile in one CMake invocation

### NFR-07 — No External Runtime Dependencies
The `calippopen::core` target shall have zero runtime dependencies beyond the C++ standard library (freestanding subset). The `calippopen::linux` target may depend on Linux system calls (`<linux/can.h>`, `<sys/socket.h>`).

---

## Out of Scope (v1)

| Feature | Rationale |
|---------|-----------|
| SDO Block Transfer | Low priority for v1; expedited + segmented covers 95% of use cases |
| SYNC protocol | Can be added post-skeleton; not required for basic PDO |
| EMCY (Emergency) protocol | Important but not part of walking skeleton or core journeys |
| LSS (Layer Setting Services) | Advanced use case; defer to v2 |
| CANopen Safety (CiA 304) | Separate certification effort |
| DS402 (CiA 402 drives profile) | Application-layer profile; can be built on top |
| GUI / EDS file generator | Tooling; separate concern |
