# JTBD Job Stories — calippopen

**Epic**: calippopen — CANopen FD stack in C++20 (Linux + MCU)
**Date**: 2026-02-28
**Wave**: DISCUSS

---

## Job Story Format

> When [situation], I want to [motivation], so I can [outcome].

---

## J1 — MCU Firmware Engineer: Zero-Allocation CANopen FD Node

**Situation**: I am implementing a CANopen device node on a resource-constrained MCU (bare-metal or RTOS) where heap allocation is either forbidden by safety requirements or impractical due to RAM limits.

**Motivation**: Configure the entire Object Dictionary and protocol stack at compile-time using C++20 features (constexpr, concepts, templates, RAII) with zero dynamic allocation.

**Outcome**: A CANopen FD node that compiles to a deterministic binary, is type-safe by construction, and runs reliably on any target (Cortex-M, RISC-V, bare-metal, FreeRTOS, Zephyr) without porting effort beyond wiring a thin CAN driver abstraction.

### Job Story (canonical form)

> When implementing a CANopen FD device node on an MCU, I want a C++20 stack where the Object Dictionary and all protocol state are defined at compile-time with zero heap allocation, so I can deploy deterministic, type-safe firmware on any embedded target without porting a C-era library.

### Job Dimensions

| Dimension | Description |
|-----------|-------------|
| **Functional** | Define OD entries, configure NMT state machine, send/receive PDO and SDO frames — all at compile time |
| **Emotional** | Feel confident the protocol is correct before the first flash; trust the compiler, not runtime assertions |
| **Social** | Be perceived as a team using modern, professional-grade embedded C++ rather than "the usual C CANopen library" |

---

## J2 — Linux Systems Engineer: Async CANopen FD Gateway / Master

**Situation**: I am building a CANopen master node or gateway on Linux (SocketCAN) that needs to handle FD frames and integrate naturally with an async C++ event loop (coroutines, executor, io_context).

**Motivation**: An executor-friendly C++20 API over SocketCAN with native CAN FD support — no callback soup, no Python bridges, no runtime-only OD configuration.

**Outcome**: A CANopen master/gateway daemon written entirely in modern C++ that handles FD payloads, consumes and produces typed OD values, and composes cleanly with std::execution or Asio-style executors.

### Job Story (canonical form)

> When building a CANopen FD gateway or master node on Linux, I want an async C++20 API over SocketCAN with native FD support and an executor-friendly event model, so I can write clean, testable, event-driven protocol code without maintaining a separate C or Python CANopen implementation.

### Job Dimensions

| Dimension | Description |
|-----------|-------------|
| **Functional** | Open a SocketCAN FD socket, register PDO callbacks, drive SDO transfers, handle NMT events — all through a typed C++ API |
| **Emotional** | Feel in control of the event loop; no surprises about threading or callback re-entrancy |
| **Social** | Deliver a production-quality C++ daemon rather than a Python prototype that "works but can't go to production" |

---

## J3 — Both Personas: Single Codebase, Two Targets

**Situation**: A product ships with an MCU firmware node and a Linux host tool/gateway that must share the same CANopen Object Dictionary definitions and protocol logic to avoid divergence bugs.

**Motivation**: Define OD structure, SDO state machines, and PDO mappings once in shared C++20 headers that compile without modification on both arm-gcc and g++/clang.

**Outcome**: Zero duplication of protocol logic; OD changes propagate to both targets automatically; integration tests can run on Linux with vcan before flashing the MCU.

### Job Story (canonical form)

> When maintaining both an MCU node and a Linux host that speak CANopen FD, I want shared C++20 headers defining the Object Dictionary and core protocol logic that compile on both targets unchanged, so I eliminate duplication-driven divergence bugs and enable Linux-side simulation of MCU behavior.

### Job Dimensions

| Dimension | Description |
|-----------|-------------|
| **Functional** | Include the same `<calippopen/od.hpp>` on both targets; compile with arm-none-eabi-g++ and g++/clang without `#ifdef` pollution |
| **Emotional** | Feel confident that what passes CI on Linux accurately reflects MCU behavior |
| **Social** | Present a single authoritative OD definition to reviewers and safety auditors |

---

## Traceability

| Job | Primary Persona | Feature Area |
|-----|----------------|--------------|
| J1  | MCU Firmware Engineer | Protocol stack core, OD DSL, HAL abstraction |
| J2  | Linux Systems Engineer | SocketCAN driver, async executor API |
| J3  | Both | Shared headers, cross-compilation, CI harness |
