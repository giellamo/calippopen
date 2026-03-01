# Architecture Design — calippopen

**Epic**: calippopen — CANopen FD stack in modern C++20
**Wave**: DESIGN
**Date**: 2026-03-01
**Architect**: Morgan (nw-solution-architect)
**Status**: Approved (post peer review)

---

## 1. System Context

### 1.1 Purpose

calippopen is a C++20 CANopen FD protocol stack targeting both Linux (gateways, masters, test tools) and MCU firmware (bare-metal Cortex-M, RISC-V, RTOS). Its primary differentiator is a single shared codebase — same Object Dictionary header, same protocol logic — compiling unchanged on both targets without `#ifdef` guards.

### 1.2 Quality Attribute Priorities (from JTBD analysis)

| Attribute | Priority | Driver |
|-----------|----------|--------|
| Portability (cross-target parity) | Critical | J3 (score 15) — no existing stack achieves this |
| Correctness / compile-time safety | Critical | J1 (score 17) — OD errors must be compiler errors |
| Zero-allocation on MCU | Critical | J1 — linker map verified |
| API ergonomics (Linux async) | High | J2 (score 14) — co_await SDO, typed RPDO |
| Maintainability | High | Solo developer, quality over speed |
| Testability | High | vcan CI, cross-compile verification |
| Performance efficiency | Medium | Deterministic MCU timing; Linux is async not high-throughput |
| Security | Low | CANopen is a fieldbus protocol; security is application-layer concern |

### 1.3 Architectural Paradigm

**FP-style pure-core / effect-shell** (see ADR-004).

Protocol logic is expressed as pure transformations: `(State, Frame) → (State, [Effect])`. No virtual dispatch. No mutation inside protocol functions. State held in value types. Effects (sending frames, updating OD writable entries) are realized at the adapter/driver boundary only. Concepts serve as function-signature ports.

---

## 2. C4 System Context Diagram (L1)

```mermaid
C4Context
    title calippopen — System Context

    Person(mcu_dev, "MCU Firmware Engineer", "Writes bare-metal C++20 firmware for CANopen device nodes. Provides MCU CanDriver. Consumes calippopen::core.")
    Person(linux_dev, "Linux Systems Engineer", "Writes async C++20 gateways and master tools. Consumes calippopen::linux and calippopen::vcan.")

    System(calippopen, "calippopen", "C++20 CANopen FD protocol stack. Shared protocol logic compiles on both Linux and MCU without #ifdef. Provides: OD DSL, NMT, SDO, PDO, Heartbeat.")

    System_Ext(can_bus, "CAN FD Bus", "ISO 11898-1:2015 physical + data link layer. Up to 64-byte payloads, BRS bit rate switching.")
    System_Ext(socketcan, "SocketCAN / vcan", "Linux kernel CAN subsystem. Provides can0, vcan0 network interfaces.")
    System_Ext(mcu_hal, "MCU CAN Peripheral HAL", "User-provided driver satisfying CanDriver concept. Wraps SPI/CAN controller registers.")
    System_Ext(cmake, "CMake Build System", "FetchContent integration. Toolchain files for Linux and arm-none-eabi targets.")
    System_Ext(ci, "CI Pipeline", "Runs: Linux tests on vcan0, MCU cross-compile with arm-none-eabi-g++, linker map heap check.")

    Rel(mcu_dev, calippopen, "includes headers, instantiates templates, provides McuCanDriver")
    Rel(linux_dev, calippopen, "links calippopen::linux, co_awaits SDO, subscribes to RPDO")
    Rel(calippopen, can_bus, "sends/receives CAN FD frames via injected CanDriver")
    Rel(calippopen, socketcan, "Linux drivers use SocketCAN FD socket API")
    Rel(calippopen, mcu_hal, "user-provided McuCanDriver satisfies CanDriver concept")
    Rel(calippopen, cmake, "ships CMakeLists.txt, toolchain files, FetchContent support")
    Rel(ci, calippopen, "builds and tests both targets in one cmake invocation")
```

---

## 3. C4 Container Diagram (L2)

```mermaid
C4Container
    title calippopen — Container View

    Person(mcu_dev, "MCU Firmware Engineer")
    Person(linux_dev, "Linux Systems Engineer")

    Container_Boundary(calippopen, "calippopen library") {
        Container(core, "calippopen::core", "C++20 headers (freestanding-safe)", "OD DSL, CanDriver concept, Executor concept, NMT, SDO encode/decode, PDO engine, Heartbeat. Zero runtime deps. Compiles freestanding.")
        Container(linux_lib, "calippopen::linux", "C++20 headers + compiled units (hosted)", "SocketCAN FD driver, async SDO client with coroutines, NMT commander. Depends on Linux syscalls and calippopen::core.")
        Container(vcan, "calippopen::vcan", "C++20 headers (test/CI only)", "VcanDriver using vcan kernel interface. Depends on calippopen::linux. Used in CI and integration tests only.")
        Container(drivers, "calippopen::drivers", "CMake interface target", "Groups provided drivers (SocketCanFdDriver, VcanDriver). Convenience link target.")
    }

    Container_Ext(user_od, "od/device_od.hpp", "User-provided header", "Application-specific Object Dictionary. Uses calippopen OD DSL types. Single source of truth for both targets.")
    Container_Ext(mcu_driver, "McuCanDriver", "User-provided header", "Board-specific CAN peripheral driver. Satisfies CanDriver concept.")
    Container_Ext(vcan0, "vcan0 interface", "Linux kernel virtual CAN", "Virtual CAN interface for CI testing.")
    Container_Ext(can0, "can0 / canX interface", "Linux SocketCAN FD", "Real CAN FD interface for production.")

    Rel(mcu_dev, core, "includes headers, provides McuCanDriver, instantiates Node<OD, Driver>")
    Rel(mcu_dev, user_od, "writes od/device_od.hpp using OD DSL")
    Rel(linux_dev, linux_lib, "links calippopen::linux, uses async Node API")
    Rel(linux_dev, vcan, "links calippopen::vcan for test builds")
    Rel(linux_dev, user_od, "same od/device_od.hpp included in Linux build")

    Rel(core, user_od, "reads OD type via template parameter")
    Rel(linux_lib, core, "depends on calippopen::core (includes)")
    Rel(vcan, linux_lib, "depends on calippopen::linux")
    Rel(linux_lib, can0, "opens SocketCAN FD socket via SocketCanFdDriver")
    Rel(vcan, vcan0, "opens vcan socket via VcanDriver")
    Rel(core, mcu_driver, "concept-checks McuCanDriver at instantiation")
```

---

## 4. C4 Component Diagram — calippopen::core (L3)

calippopen::core has 7+ internal components with non-trivial relationships. L3 diagram is warranted.

```mermaid
C4Component
    title calippopen::core — Component View

    Container_Boundary(core, "calippopen::core") {
        Component(od_dsl, "OD DSL", "C++20 template metaprogramming", "OdEntry<Index, SubIndex, Type, Access, Default> type. OdMap<Entries...> parameter pack. Compile-time duplicate detection. Typed access by index.")
        Component(can_driver_concept, "CanDriver Concept", "C++20 concept (can_driver.hpp)", "Defines the port: send, receive, open, close. Checked at Node<> instantiation. Zero runtime overhead.")
        Component(executor_concept, "Executor Concept", "C++20 concept (executor.hpp)", "Defines minimal async port: post, schedule_after. Satisfied by Asio io_context, stdexec scheduler, bare-metal timer ISR wrapper.")
        Component(can_fd_frame, "CanFdFrame", "Value type (can_fd_frame.hpp)", "std::array<uint8_t,64> payload, uint32_t id, uint8_t dlc, bool brs, bool esi. Freestanding-safe.")
        Component(nmt, "NMT State Machine", "Pure transform (nmt.hpp)", "process(NmtState, NmtFrame) -> NmtState. State is a value type. No side effects inside transform. Boot-up, Start, Stop, Reset transitions.")
        Component(sdo_codec, "SDO Codec", "Pure transforms (sdo.hpp)", "encode_upload_response<T>(index, subindex, value) -> CanFdFrame. decode_download_request(frame) -> SdoDownloadRequest. Stateless encode/decode only.")
        Component(pdo_engine, "PDO Engine", "Pure transform (pdo.hpp)", "map_tpdo(OdSnapshot, TpdoConfig) -> CanFdFrame. unpack_rpdo<T>(frame, RpdoConfig) -> T. Mapping validated against OD at compile time.")
        Component(heartbeat, "Heartbeat Producer", "Pure transform (heartbeat.hpp)", "make_heartbeat_frame(NodeId, NmtState) -> CanFdFrame. Period read from OD entry 0x1017 at compile time or runtime.")
        Component(node, "Node<OD, Driver>", "Composition root (node.hpp)", "Top-level template. Owns NmtState value. Dispatches received frames to correct protocol handler. Calls Driver::send for outgoing frames. Drives Executor for timers.")
    }

    Rel(node, od_dsl, "reads OD type parameters")
    Rel(node, can_driver_concept, "concept-checks Driver type at instantiation")
    Rel(node, executor_concept, "concept-checks Executor type at instantiation")
    Rel(node, can_fd_frame, "sends/receives CanFdFrame values")
    Rel(node, nmt, "delegates received NMT frames to pure NMT transform")
    Rel(node, sdo_codec, "delegates SDO frames to encode/decode pipeline")
    Rel(node, pdo_engine, "delegates PDO frames to PDO transform")
    Rel(node, heartbeat, "calls make_heartbeat_frame on timer tick")
    Rel(nmt, can_fd_frame, "consumes/produces CanFdFrame values")
    Rel(sdo_codec, od_dsl, "reads OD entry type and access via OD type parameter")
    Rel(pdo_engine, od_dsl, "validates PDO mapping against OD at compile time")
    Rel(heartbeat, od_dsl, "reads 0x1017 sub0 (HeartbeatProducerTime) from OD")
```

---

## 5. Component Architecture with Boundaries

### 5.1 Dependency Direction Rules

```
calippopen::vcan
    └── depends on → calippopen::linux
calippopen::linux
    └── depends on → calippopen::core
calippopen::core
    └── depends on → nothing (freestanding C++ only)

User application
    ├── depends on → calippopen::core (MCU build)
    └── depends on → calippopen::linux (Linux build)
    └── provides    → od/device_od.hpp (both builds)
    └── provides    → McuCanDriver (MCU build only)
```

All dependencies point inward toward `calippopen::core`. This is the dependency-inversion principle applied at the CMake target level.

### 5.2 Layer Membership Rules

| Header path | Layer | Freestanding safe | Notes |
|-------------|-------|:---:|-------|
| `include/calippopen/can_fd_frame.hpp` | core | Yes | Value type only |
| `include/calippopen/can_driver.hpp` | core | Yes | Concept definition |
| `include/calippopen/executor.hpp` | core | Yes | Concept definition |
| `include/calippopen/od/dsl.hpp` | core | Yes | Template metaprogramming |
| `include/calippopen/protocol/nmt.hpp` | core | Yes | Pure transform |
| `include/calippopen/protocol/sdo.hpp` | core | Yes | Pure encode/decode |
| `include/calippopen/protocol/pdo.hpp` | core | Yes | Pure transform |
| `include/calippopen/protocol/heartbeat.hpp` | core | Yes | Pure transform |
| `include/calippopen/node.hpp` | core | Yes | Composition root |
| `include/calippopen/linux/socketcan_fd.hpp` | linux | No | Requires `<sys/socket.h>` |
| `include/calippopen/linux/async_node.hpp` | linux | No | Requires coroutines + Executor |
| `include/calippopen/linux/nmt_commander.hpp` | linux | No | Requires Executor |
| `include/calippopen/vcan/vcan_driver.hpp` | vcan | No | Requires vcan kernel module |

### 5.3 Freestanding Boundary Enforcement

The MCU CMake target is built with `-ffreestanding`. Any inclusion of a hosted header in `calippopen::core` will produce a compiler error on the MCU target. This is the mechanical enforcement of the boundary — no policy documents needed.

---

## 6. Integration Patterns

### 6.1 CanDriver Port (Driving Concept)

Every driver satisfies the `CanDriver<D>` concept. The concept defines the API surface:

```
concept CanDriver<D>:
  D::open(interface_name) -> std::expected<void, DriverError>   [lifecycle]
  D::close() -> void                                              [lifecycle]
  D::send(CanFdFrame const&) -> std::expected<void, DriverError> [outbound]
  D::receive() -> std::expected<CanFdFrame, DriverError>         [inbound, blocking on MCU, async on Linux]
```

The concept is checked at `Node<OD, Driver>` instantiation. MCU drivers satisfy it synchronously; Linux drivers satisfy it via async wrappers.

### 6.2 Executor Port (Async Boundary)

The `Executor<E>` concept defines the minimal async surface for Linux-side timers and deferred work:

```
concept Executor<E>:
  E::post(Callable&&) -> void                  [run callable on executor thread]
  E::schedule_after(Duration, Callable&&) -> CancellationHandle  [timer]
```

This is satisfied by Asio `io_context` via a thin wrapper, by P2300 schedulers via adapter, and by bare-metal ISR wrappers on RTOS targets. calippopen ships no Executor implementation — callers inject their runtime.

### 6.3 Frame Flow — Device (MCU/Slave) Node

```
CAN bus → Driver::receive() → Node::on_frame_received(CanFdFrame)
    ├── COB-ID 0x000 (NMT)    → nmt::process(state, frame) → new NmtState
    ├── COB-ID 0x600+NodeID   → sdo::decode_download / sdo::encode_upload_response → Driver::send()
    └── COB-ID 0x200+...      → pdo::unpack_rpdo<T>(frame) → callback

Timer tick (Executor) → Node::on_tick()
    └── heartbeat_due?  → heartbeat::make_heartbeat_frame() → Driver::send()
    └── tpdo_due?       → pdo::map_tpdo(OdSnapshot) → Driver::send()
```

### 6.4 Frame Flow — Master/Gateway (Linux) Node

```
co_await node.sdo_upload<OD::Index::DeviceType>(slave_id)
    → sdo::encode_upload_request() → Driver::send()
    → Executor::schedule_after(timeout, ...)
    → co_await response_awaitable
    → sdo::decode_upload_response<uint32_t>(frame)
    → returns uint32_t

node.on_rpdo<OD::Index::StatusWord>(slave_id, callback)
    → registers typed RPDO filter
    → on frame arrival: pdo::unpack_rpdo<uint16_t>(frame) → callback(uint16_t)
```

### 6.5 OD Access Pattern

The OD is a type, not an object. `OdMap<E1, E2, ...>` is a type-level map. Access is via `OdMap::get<Index, SubIndex>()` which returns a `constexpr` reference to the entry's default/stored value. OD entries that are writable have a runtime storage slot (a value-type field in the `Node` composition root). The OD type encodes which entries are writable — the Node allocates storage for exactly those entries, statically.

---

## 7. Walking Skeleton Design

The walking skeleton validates the riskiest assumptions (J3: cross-target parity) before building protocol features. It is a vertical slice through the full stack, end-to-end, deliberately thin.

### 7.1 Walking Skeleton Scope

- `od/device_od.hpp`: two OD entries (DeviceType, HeartbeatProducerTime) using OD DSL
- `HeartbeatProducer<OD, Driver>`: single protocol component
- `VcanDriver`: satisfies CanDriver concept on Linux
- `McuCanDriverStub`: satisfies CanDriver concept on arm-none-eabi, logs to UART
- Both targets compile the same `device_od.hpp` and `heartbeat_producer.hpp` with zero `#ifdef`
- Linux smoke test: Heartbeat frame visible on vcan0 with correct COB-ID and payload
- MCU cross-compile: ELF links with zero heap symbols in linker map

### 7.2 Walking Skeleton Success Criteria

- `cmake --build . --target linux_test` passes (Heartbeat received on vcan0)
- `cmake --build . --target mcu` succeeds with arm-none-eabi-g++ 12+
- Zero heap allocation in MCU binary (linker map shows no `__malloc_av_` or `sbrk`)
- `od/device_od.hpp` included by both targets — no ifdef guards present
- Zero warnings with `-Wall -Wextra -Werror` on both targets

---

## 8. Quality Attribute Strategies

### 8.1 Portability (Cross-Target Parity)

Strategy: mechanical enforcement via `-ffreestanding` on MCU target + restricted std header allowlist in `calippopen::core` (see ADR-003). Any hosted-only feature in core fails the MCU build immediately. No reliance on policy or convention.

### 8.2 Compile-Time Safety

Strategy: static_assert inside OD DSL metafunctions for duplicate detection and type mismatch. C++20 concepts for CanDriver and Executor checked at template instantiation. Compile errors are the primary safety mechanism for J1.

### 8.3 Zero Heap Allocation

Strategy: all protocol state held in value types inside `Node<OD, Driver>` (stack or static storage). `std::array` for fixed-size collections. No `std::vector`, `std::string`, or allocating containers in core. Verified post-build via CMake custom target that greps linker map for heap symbols.

### 8.4 Testability

Strategy: pure-core / effect-shell paradigm makes every protocol function a pure transformation that is testable with no driver stubs or async machinery. NMT, SDO codec, PDO engine, Heartbeat are all tested as pure functions. Integration tests use VcanDriver on vcan0.

### 8.5 API Ergonomics (Linux Async)

Strategy: coroutine-returning awaitables for SDO client. Typed RPDO callbacks via template subscription. Executor-injected so callers bring their preferred runtime. No callback soup.

### 8.6 Thread Safety (Linux)

Strategy: Linux `Node` (AsyncNode) uses the Executor's thread model. All callbacks dispatched on the Executor. SDO client state guarded by the Executor's single-thread guarantee (like Asio's `io_context`). ThreadSanitizer runs in CI.

---

## 9. Deployment Architecture

### 9.1 MCU Deployment

```
[Firmware binary (ELF/hex)]
    ├── calippopen::core (template instantiations → .text + .rodata)
    ├── od/device_od.hpp → .rodata (OD entries in flash)
    ├── McuCanDriver (user-provided, platform-specific)
    └── Application code
```

Flash layout: OD in `.rodata` (read-only, flash). Node state (writable OD entries, NMT state) in `.bss`/`.data` (RAM). Protocol functions in `.text`. Zero heap.

### 9.2 Linux Deployment

```
[Linux process]
    ├── calippopen::linux (compiled units: SocketCanFdDriver, AsyncNode)
    ├── calippopen::core (template instantiations)
    ├── od/device_od.hpp (same file as MCU build)
    └── Executor (user-provided: Asio io_context, stdexec, etc.)
```

### 9.3 CI Deployment

```
[CI pipeline — single cmake --build . --target ci]
    ├── Step 1: g++ (Linux, hosted) → linux_test binary → run on vcan0
    ├── Step 2: arm-none-eabi-g++ (freestanding) → mcu ELF → linker map check
    └── Step 3: clang-tidy + ThreadSanitizer on Linux target
```

---

## 10. Architecture Decision Records (ADRs)

See `docs/adrs/` for full ADRs:

| ADR | Decision |
|-----|----------|
| ADR-001 | Async executor model: custom `Executor` concept, zero runtime deps |
| ADR-002 | OD DSL: template parameter pack `OdEntry<Index, SubIndex, Type, Access>` |
| ADR-003 | Freestanding std headers: safe allowlist for arm-none-eabi-g++ 12 |
| ADR-004 | Programming paradigm: FP-style pure-core / effect-shell |
| ADR-005 | Header-only for core, compiled units for linux platform code |
