# JTBD Four Forces Analysis — calippopen

**Epic**: calippopen — CANopen FD stack in C++20 (Linux + MCU)
**Date**: 2026-02-28
**Wave**: DISCUSS

> The Four Forces model explains why users adopt a new solution:
> **Push** (pain with status quo) + **Pull** (attraction to new) overcome **Habit** (inertia) and **Anxiety** (adoption risk).

---

## J1 — MCU Firmware Engineer

### Push — Current Frustrations (status quo pain)

| # | Frustration |
|---|-------------|
| P1 | Existing stacks (CANopenNode, MicroCANopen, Lely CANopen) are written in C — no templates, no constexpr, no RAII, no concepts |
| P2 | Object Dictionary configured via runtime C struct tables; mistakes caught only at runtime, often on target hardware |
| P3 | Implicit heap allocation in SDO transfer buffers, string values, and internal queues — unusable in safety-critical contexts |
| P4 | Platform coupling: stack assumes a specific HAL or RTOS interrupt model; porting requires patching internals |
| P5 | No CAN FD support in most MCU-targeted stacks — limited to 8-byte classical frames |

### Pull — Desired Future State

| # | Attraction |
|---|------------|
| A1 | Object Dictionary defined as a `constexpr` structure — compile-time validation, IDE autocomplete, no magic numbers |
| A2 | C++20 concepts enforce correct OD entry types at instantiation; misuse is a compile error, not a runtime assert |
| A3 | All protocol state held in stack-allocated objects; no `new`, no `malloc`, no fragmentation |
| A4 | HAL abstraction is a one-file concept (`CanDriver` concept); porting is wiring, not surgery |
| A5 | Native CAN FD: 64-byte payloads, configurable bit-rate switching, transparent to upper layers |

### Anxiety — Adoption Risks

| # | Concern |
|---|---------|
| R1 | Will C++20 (-std=c++20) compile correctly on arm-none-eabi-g++ 12+ and IAR? |
| R2 | Does the stack fit in ROM/RAM budgets of Cortex-M0/M4 targets? |
| R3 | Is there a migration path from an existing CANopenNode-based project? |
| R4 | What happens if the compiler doesn't support `std::span`, `std::expected`, or coroutines? |

### Habit — Current Behavior to Displace

| # | Inertia |
|---|---------|
| H1 | Teams copy-paste the CANopenNode OD generator output into C structs every release cycle |
| H2 | Runtime `assert()` used to catch OD misconfiguration; rarely fires until target hardware |
| H3 | Manual allocation pools hand-crafted per project for SDO buffers |

---

## J2 — Linux Systems Engineer

### Push — Current Frustrations (status quo pain)

| # | Frustration |
|---|-------------|
| P1 | No production-quality C++ CANopen stack for Linux; python-can + canopen is the de facto standard but cannot go into a C++ product |
| P2 | Existing C-based stacks (Lely, CANopenNode) expose callback-soup APIs that don't compose with modern C++ async patterns |
| P3 | CAN FD support is absent or bolted on; FD frames silently truncated or require a separate code path |
| P4 | SocketCAN integration is raw: users write their own `socket(PF_CAN, ...)` boilerplate per project |
| P5 | Testing requires physical hardware or a CAN bus simulator; no vcan-based simulation out of the box |

### Pull — Desired Future State

| # | Attraction |
|---|------------|
| A1 | `CanDriver` concept implemented for SocketCAN FD — one include, zero boilerplate |
| A2 | Async API returns awaitables (coroutine-compatible) or works with any executor satisfying P2300 `std::execution` |
| A3 | CAN FD is a first-class citizen: `CanFdFrame` type, bit-rate switch flag, 64-byte payload — no separate path |
| A4 | vcan driver ships in the repo: `CanDriver<Vcan>` for CI and desktop testing without hardware |
| A5 | Shared OD headers compile identically on Linux — same types, same SDO logic, no platform ifdefs |

### Anxiety — Adoption Risks

| # | Concern |
|---|---------|
| R1 | Which async runtime does calippopen target? (Asio? std::execution P2300? liburing? custom?) |
| R2 | Is the Linux driver thread-safe? Can multiple threads call SDO transfer? |
| R3 | What is the minimum kernel version for CAN FD SocketCAN support? |
| R4 | Does it support both master (NMT commander) and slave (device) roles on Linux? |

### Habit — Current Behavior to Displace

| # | Inertia |
|---|---------|
| H1 | Python script drives CANopen on Linux; "we'll rewrite it in C++ later" has been the plan for 2 years |
| H2 | SDO transfers driven by synchronous blocking calls in a thread per node |
| H3 | CAN FD handled by a separate SocketCAN wrapper unrelated to the CANopen stack |

---

## J3 — Both Personas: Cross-Target Code Sharing

### Push — Current Frustrations (status quo pain)

| # | Frustration |
|---|-------------|
| P1 | OD defined twice: once in a C struct for the MCU, once in Python/YAML for the Linux tool — divergence is inevitable |
| P2 | Bug fixed on MCU side often not propagated to Linux side due to separate codebases |
| P3 | Integration testing on hardware is slow; no way to run protocol logic in Linux CI without a physical CAN bus |

### Pull — Desired Future State

| # | Attraction |
|---|------------|
| A1 | Single `od.hpp` header included by both MCU and Linux builds with zero `#ifdef` |
| A2 | SDO and PDO state machines compile and run on Linux with vcan — exact same binary as MCU build, just different driver |
| A3 | CI pipeline runs full protocol integration tests on vcan; hardware is only needed for final validation |

### Anxiety — Adoption Risks

| # | Concern |
|---|---------|
| R1 | Will the shared headers require `std::` features unavailable in freestanding (MCU) mode? |
| R2 | How are platform-specific types (`uint32_t` sizes, endianness) handled in shared headers? |
| R3 | Can CMake (or equivalent) cross-compile and test the same headers for both targets in one invocation? |

### Habit — Current Behavior to Displace

| # | Inertia |
|---|---------|
| H1 | OD changes tracked manually in a spreadsheet shared between firmware and software teams |
| H2 | "Linux simulation" means a separate Python mock of the MCU node, not the actual stack |
