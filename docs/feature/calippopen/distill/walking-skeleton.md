# Walking Skeleton Strategy — calippopen Feature 0

**Wave**: DISTILL
**Date**: 2026-03-01
**Author**: acceptance-designer

---

## What the Walking Skeleton Proves

The riskiest assumption in calippopen is J3: **the same OD header compiles on both
g++ 12 and arm-none-eabi-g++ 12 without any #ifdef**. If this fails, the entire
cross-target value proposition fails before any protocol code is written.

The walking skeleton is the smallest possible slice that proves this assumption
while delivering observable user value:

1. A developer can add calippopen via `cmake FetchContent` and immediately build.
2. A Heartbeat frame appears on vcan0 — observable, demo-able, no faith required.
3. The same shared OD header compiled the MCU binary — zero heap, zero #ifdef.

The skeleton does not prove protocol correctness. It proves the foundation holds.

---

## Two Walking Skeleton Scenarios

### WS-01 (ENABLED): Heartbeat on vcan0

**Scenario**: "Developer sees the first Heartbeat frame after node starts on vcan0"

**Litmus test** (per test-design-mandates):
- Title describes user goal: yes ("developer sees... Heartbeat frame")
- Given/When are user actions: yes (vcan0 is up, node is configured, node starts)
- Then describes user observation: yes (frame visible on vcan0 with correct payload)
- Non-technical stakeholder can confirm this is what developers need: yes

**Why first**: Requires only Linux toolchain + vcan. Immediately demo-able. Proves the
CanDriver driving port is wired end-to-end. Failure is meaningful — it points to
VcanDriver, Node wiring, or HeartbeatProducer, not to ARM toolchain setup.

**Expected implementation sequence**:
1. `calippopen::CanFdFrame` and `calippopen::DriverError` types
2. `calippopen::CanDriver` concept definition
3. `calippopen::VcanDriver` — SocketCAN binding
4. `calippopen::OdEntry` and `calippopen::OdMap` with minimal template machinery
5. `calippopen::Node<OD, Driver>` — effect shell, start() / spin_once()
6. `calippopen::HeartbeatProducer` — pure function returning CanFdFrame
7. WS-01 goes green

### WS-02 (Pending): Zero-heap MCU binary

**Scenario**: "MCU binary produced from the same shared OD header contains zero heap allocation"

**Litmus test**:
- Title describes user goal: yes ("developer confirms zero heap allocation")
- Given describes observable precondition: yes (MCU binary is built)
- Then describes observable artifact: yes (linker map checked for malloc symbols)
- Stakeholder validation: yes — J1 persona cares deeply about zero-heap proof

**Why second**: Requires arm-none-eabi-g++ and a MCU CMake target. Depends on WS-01
path being clean (shared OD compiles). Enable after WS-01 is green and MCU target is
wired in CMake.

---

## Implementation Sequence (One Test at a Time)

| Step | Scenario | What must exist to enable it |
|------|----------|------------------------------|
| 1 | WS-01 (ENABLED NOW) | VcanDriver, OdMap, Node, HeartbeatProducer |
| 2 | HB-03 (Boot-Up) | NMT state machine, initialize() |
| 3 | ERR-01 (vcan0 not up) | VcanDriver error path in open() |
| 4 | CI-02 (#ifdef check) | at least one core header exists to scan |
| 5 | CI-04 (concept violation) | CanDriver concept definition |
| 6 | CI-05 (duplicate OD) | OdMap duplicate-detection static_assert |
| 7 | CI-06 (type mismatch) | OdEntry type-enforcement static_assert |
| 8 | WS-02 (MCU binary) | MCU CMake target, linker map output |
| 9 | CI-03 (both toolchains) | arm-none-eabi-g++ in CI |
| 10 | HB-01 (2100ms, 2 frames) | HeartbeatProducer timing |
| 11 | HB-02 (no HB in Pre-Op) | NMT Pre-Operational state |
| 12 | OD-01 (constexpr default) | OdMap::default_value<I,S>() |
| 13 | CI-01 (CMake min version) | root CMakeLists.txt with cmake_minimum_required |
| 14 | CI-07 (build artifacts exist) | CI pipeline writes artifacts to CMAKE_BINARY_DIR |
| 15 | CI-08 (all headers freestanding) | all core headers present, MCU toolchain in CI |
| 16 | CI-09 (wrong interface name) | VcanDriver error message quality |

---

## Driving Port Identification

All acceptance tests enter through exactly one of these two ports:

| Port | Type | Used by |
|------|------|---------|
| `calippopen::VcanDriver::open()` | implements CanDriver concept | WS-01, WS-02, HB-01–03, ERR-01, CI-09 |
| `calippopen::Node<OD, Driver>` | public Node API (effect shell) | WS-01, HB-01–03 |

Compile-time tests invoke the compiler as a subprocess — the "port" is the C++ compiler
invoked with `-std=c++20`. This is the correct entry point for diagnostic tests: we are
testing what the compiler tells the developer, which is the observable outcome.

Internal components never imported in acceptance tests:
- `nmt_state_machine.hpp` — exercised indirectly through `Node::start()` and `Node::initialize()`
- `heartbeat_producer.hpp` — exercised indirectly through `Node::spin_once()`
- `od_map_impl.hpp` — exercised indirectly through `OdMap<...>` template instantiation

---

## Walking Skeleton Milestone Ordering for Stakeholder Demos

**Milestone 1** (WS-01 green): Show stakeholder a live terminal where
`cmake --build . --target linux_test && ./linux_test` outputs a Catch2 green test,
and a parallel `candump vcan0` window shows frames arriving at COB-ID 0x701.

**Milestone 2** (WS-02 green + CI-03 green): Show stakeholder that the same OD header
compiled both the Linux binary (which produced the Heartbeat) and the ARM ELF (which
has zero malloc in the linker map). Cross-target parity proved without #ifdef.

These two milestones constitute Feature 0 complete.
