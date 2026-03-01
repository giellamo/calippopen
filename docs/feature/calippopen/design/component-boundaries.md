# Component Boundaries — calippopen

**Epic**: calippopen — CANopen FD stack in modern C++20
**Wave**: DESIGN
**Date**: 2026-03-01

---

## 1. Boundary Model

calippopen has four CMake library targets, each with strict membership rules. Violations produce compile errors on the MCU target — the boundary is mechanically enforced, not just documented.

```
┌─────────────────────────────────────────────────────────────┐
│                     User Application                        │
│   od/device_od.hpp (user-owned)  McuCanDriver (user-owned)  │
└────────────┬──────────────────────────────────┬─────────────┘
             │ links                             │ links
             ▼                                   ▼
┌────────────────────────┐      ┌─────────────────────────────┐
│  calippopen::linux     │      │  calippopen::core            │
│  (hosted, Linux only)  │──────│  (freestanding, both targets)│
└────────────────────────┘      └─────────────────────────────┘
             ▲
             │ links
┌────────────────────────┐
│  calippopen::vcan      │
│  (test/CI only)        │
└────────────────────────┘
```

---

## 2. calippopen::core

### 2.1 Responsibility

Protocol logic as pure transformations. Type definitions for frames, states, and OD entries. Concept definitions for ports. No I/O, no OS calls, no allocation.

### 2.2 What Lives Here

| Component | File | Responsibility |
|-----------|------|---------------|
| CanFdFrame | `include/calippopen/can_fd_frame.hpp` | Value type: payload array, id, dlc, brs, esi flags |
| CanDriver concept | `include/calippopen/can_driver.hpp` | Port definition for CAN hardware abstraction |
| Executor concept | `include/calippopen/executor.hpp` | Port definition for async timer/dispatch |
| OD DSL types | `include/calippopen/od/dsl.hpp` | OdEntry<>, OdMap<>, access enums |
| OD queries | `include/calippopen/od/query.hpp` | Compile-time OD lookup: `get<Index, SubIndex>(od)` |
| NMT transform | `include/calippopen/protocol/nmt.hpp` | `process(NmtState, NmtFrame) -> NmtState` |
| SDO codec | `include/calippopen/protocol/sdo.hpp` | Encode/decode SDO request/response frames |
| PDO engine | `include/calippopen/protocol/pdo.hpp` | Map/unpack PDO frames, validate mapping |
| Heartbeat | `include/calippopen/protocol/heartbeat.hpp` | `make_heartbeat_frame(NodeId, NmtState)` |
| SdoAbortCode | `include/calippopen/protocol/sdo_abort.hpp` | CiA 301 abort code enum + description lookup |
| Node (composition root) | `include/calippopen/node.hpp` | `Node<OD, Driver>` template; owns NmtState + writable OD storage |

### 2.3 What Is Forbidden Here

- Any `#include <thread>`, `<mutex>`, `<iostream>`, `<fstream>`, `<string>`, `<vector>` or other hosted-only headers
- Any dynamic allocation (`new`, `delete`, `malloc`, `std::make_shared`)
- Any `virtual` functions or virtual destructors
- Any `#ifdef` platform guards
- Any platform-specific type (e.g., `sockaddr_can`, `struct can_frame`)
- C++20 coroutines (`co_await`, `co_yield`) — coroutines belong in calippopen::linux

### 2.4 Permitted std Headers in Freestanding Context

See ADR-003 for the verified allowlist. Summary:

| Header | Status |
|--------|--------|
| `<cstdint>` | Permitted |
| `<cstddef>` | Permitted |
| `<type_traits>` | Permitted |
| `<concepts>` | Permitted |
| `<array>` | Permitted |
| `<span>` | Permitted |
| `<optional>` | Permitted |
| `<expected>` | Permitted (GCC 12+ freestanding-compatible) |
| `<utility>` (pair, move, forward) | Permitted |
| `<limits>` | Permitted |
| `<cstring>` (memcpy, memset) | Permitted with care |

---

## 3. calippopen::linux

### 3.1 Responsibility

Linux-specific implementations of the CanDriver and Executor ports. Async Node wrapper with coroutine-based SDO client. NMT commander for master nodes.

### 3.2 What Lives Here

| Component | File | Responsibility |
|-----------|------|---------------|
| SocketCanFdDriver | `include/calippopen/linux/socketcan_fd.hpp` + `src/linux/socketcan_fd.cpp` | SocketCAN FD implementation of CanDriver concept |
| AsyncNode | `include/calippopen/linux/async_node.hpp` + `src/linux/async_node.cpp` | Wraps Node<OD,Driver> with Executor-driven receive loop |
| SdoClient awaitables | `include/calippopen/linux/sdo_client.hpp` | Coroutine-returning SDO upload/download operations |
| NmtCommander | `include/calippopen/linux/nmt_commander.hpp` | Send NMT commands via Executor dispatch |
| ExecutorAdapters | `include/calippopen/linux/executor_adapters.hpp` | Thin wrappers adapting Asio io_context to Executor concept |

### 3.3 What Is Forbidden Here

- Any `#ifdef` platform guard between Linux and MCU targets (linux headers are Linux-only by definition)
- Modifying protocol logic — all protocol transforms remain in calippopen::core
- Embedding business rules in drivers — drivers only translate frame bytes, no protocol interpretation

### 3.4 Dependencies

- `calippopen::core` (includes all core headers)
- `<linux/can.h>`, `<linux/can/raw.h>` (Linux kernel CAN headers)
- `<sys/socket.h>`, `<net/if.h>` (POSIX socket API)
- No third-party runtime libraries — Executor is caller-provided

---

## 4. calippopen::vcan

### 4.1 Responsibility

VcanDriver for CI and integration testing. Uses the vcan kernel module (virtual CAN). Not for production use.

### 4.2 What Lives Here

| Component | File | Responsibility |
|-----------|------|---------------|
| VcanDriver | `include/calippopen/vcan/vcan_driver.hpp` | CanDriver implementation using vcan0 / vcanX socket |

### 4.3 Rules

- Depends on `calippopen::linux` (uses SocketCAN structures)
- Must not be linked into production MCU or Linux deployments
- CMake `EXCLUDE_FROM_ALL` or explicit `BUILD_TESTING` guard recommended

---

## 5. User-Owned Artifacts (Outside Library)

| Artifact | Owner | Rule |
|----------|-------|------|
| `od/device_od.hpp` | Application developer | Uses calippopen OD DSL types. Single source of truth for both targets. |
| `McuCanDriver` | Application developer | Must satisfy `CanDriver<McuCanDriver>` concept at `Node<OD, McuCanDriver>` instantiation. |
| `Executor` instance | Application developer | Must satisfy `Executor<E>` concept. Asio `io_context`, stdexec, or custom bare-metal timer. |

---

## 6. Dependency Rules Summary

| Layer | May include | May not include |
|-------|-------------|----------------|
| calippopen::core | Freestanding C++ std headers (allowlist) | Any hosted header, platform header, third-party |
| calippopen::linux | calippopen::core, Linux POSIX headers | Hosted stdlib beyond POSIX, any third-party runtime |
| calippopen::vcan | calippopen::linux, vcan-specific kernel headers | Everything else |
| User application | Any of the above | N/A |

---

## 7. Cross-Cutting Concerns

### 7.1 Error Handling

All errors in calippopen::core are communicated via `std::expected<T, E>` return values. No exceptions thrown in the freestanding core. The Linux layer may wrap these in coroutine-compatible exception types (SdoTimeoutError, SdoAbortError) at the awaitable boundary where the caller is in a hosted environment.

### 7.2 Logging / Observability

calippopen has no built-in logging in the freestanding core — logging requires hosted IO. The Linux layer may optionally accept a logger concept (a future extension point). For v1: no logging API; application developers instrument at the adapter level by wrapping drivers.

### 7.2a Thread Safety Contract for AsyncNode

`AsyncNode<OD, Driver, Executor>` is **single-execution-context safe**: all calippopen callbacks (RPDO callbacks, SDO awaitable resumptions, Heartbeat timer callbacks) are dispatched on the injected Executor's execution context. calippopen does not serialize concurrent calls from different contexts.

**User responsibility**: If the injected Executor runs multiple threads concurrently (e.g., Asio `thread_pool`), the caller must wrap the Executor with a strand or equivalent serialization primitive before injecting it into AsyncNode. The recommended pattern for Asio users is `asio::strand<asio::io_context::executor_type>`.

**calippopen provides no internal locking** for the Linux async path. This is intentional: internal locking would impose overhead and preclude executor-native serialization strategies. The contract is documented in `include/calippopen/linux/async_node.hpp` as a comment on the class template.

### 7.3 Compile-Time Contract Checking

Every template in calippopen::core that accepts a user type (OD, Driver, Executor) applies `requires` constraints or `static_assert` with a human-readable message. This is the primary API contract enforcement mechanism. Crafter must ensure all public template entry points (`Node<>`, `OdMap<>`) produce informative diagnostics for the three most common mistakes:

1. Missing CanDriver method → concept error naming the method
2. Duplicate OD entry → static_assert with index in hex
3. Wrong type for OD entry → static_assert naming expected and actual types
