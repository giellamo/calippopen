# Shared Artifacts Registry — calippopen

**Epic**: calippopen | **Date**: 2026-02-28
**Purpose**: Every variable or artifact shared across journeys or targets is documented here with its single source of truth.

---

## Artifact Table

| Artifact | File / Symbol | Single Source of Truth | Consumed By | Notes |
|----------|--------------|------------------------|-------------|-------|
| **Object Dictionary** | `od/device_od.hpp` | `od/device_od.hpp` | MCU build, Linux build, integration tests | `constexpr` struct; no runtime twin |
| **CanDriver concept** | `calippopen/can_driver.hpp` | calippopen headers | All platform drivers | Concept defines required API surface |
| **VcanDriver** | `drivers/vcan_driver.hpp` | calippopen repo | Linux tests, CI | Implements CanDriver for virtual CAN |
| **SocketCanFdDriver** | `drivers/socketcan_fd.hpp` | calippopen repo | Linux production | Implements CanDriver for SocketCAN FD |
| **McuCanDriver** | User-provided per-board | Project repo (not calippopen) | MCU firmware | Must satisfy CanDriver concept |
| **HeartbeatProducer** | `protocol/heartbeat_producer.hpp` | calippopen headers | Both targets | Templated on OD + CanDriver |
| **NmtStateMachine** | `protocol/nmt.hpp` | calippopen headers | Both targets | State transitions validated at compile time |
| **NmtCommander** | `protocol/nmt_commander.hpp` | calippopen headers | Linux master | Sends NMT commands; requires Executor |
| **SdoServer** | `protocol/sdo_server.hpp` | calippopen headers | Both targets | Auto-handles all OD entries |
| **SdoClient** | `protocol/sdo_client.hpp` | calippopen headers | Linux master | Returns awaitables for upload/download |
| **PdoEngine** | `protocol/pdo.hpp` | calippopen headers | Both targets | TPDO/RPDO; mapping validated from OD |
| **Node-ID** | Configured at runtime (not compile-time) | Caller / application code | All nodes | Not baked into OD — allows multi-node reuse of same OD type |
| **CAN FD frame type** | `calippopen/can_fd_frame.hpp` | calippopen headers | All drivers, all protocol layers | Carries `std::array<uint8_t, 64>` payload + DLC + BRS flag |
| **Executor concept** | `calippopen/executor.hpp` | calippopen headers | Linux async API | Satisfied by Asio io_context, P2300 scheduler, custom |
| **CMake toolchain — Linux** | `cmake/toolchain-linux.cmake` | calippopen repo | Linux builds | Sets -std=c++20, hosted stdlib |
| **CMake toolchain — MCU** | `cmake/toolchain-arm-none-eabi.cmake` | calippopen repo | MCU builds | Sets -std=c++20, -ffreestanding, no-exceptions option |

---

## Ownership Rules

1. **`od/device_od.hpp`** is owned by the application developer, not calippopen. calippopen provides the OD DSL (concepts + helpers); the application provides the definition.
2. **Platform drivers** (`SocketCanFdDriver`, `VcanDriver`) are owned by calippopen and are not expected to be modified by users.
3. **MCU driver** is always user-provided and must satisfy `CanDriver` concept.
4. **Protocol headers** are owned by calippopen; users instantiate templates, not modify internals.

---

## Traceability to Jobs

| Artifact | J1 (MCU node) | J2 (Linux gateway) | J3 (Cross-target) |
|----------|:---:|:---:|:---:|
| OD header | ✓ | ✓ | ✓ (core) |
| CanDriver concept | ✓ | ✓ | ✓ |
| VcanDriver | | ✓ | ✓ (CI testing) |
| SocketCanFdDriver | | ✓ | |
| McuCanDriver | ✓ | | |
| Protocol headers | ✓ | ✓ | ✓ |
| CMake toolchains | ✓ | ✓ | ✓ |
