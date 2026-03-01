# User Stories — calippopen

**Epic**: calippopen — CANopen FD stack in C++20 (Linux + MCU)
**Date**: 2026-02-28
**Wave**: DISCUSS
**Format**: LeanUX — As a [persona], I want [capability], so that [outcome]. Traces to JTBD job.

---

## Epic 0 — Walking Skeleton

### US-01 — CMake Bootstrap
**Job trace**: J3 | **Requirement**: FR-12

> As a developer starting a new calippopen-based project,
> I want to add calippopen via CMake `FetchContent` and have both Linux and MCU targets configured automatically,
> so that I can compile my first shared OD header on both toolchains without manual build system setup.

**Size**: S | **Priority**: Critical (blocks all other stories)

---

### US-02 — Cross-Target Parity Proof
**Job trace**: J3 | **Requirement**: FR-11, FR-12

> As a developer,
> I want the same `od/device_od.hpp` header to compile without `#ifdef` guards on both g++ 12 and arm-none-eabi-g++ 12,
> so that I have proof-of-concept of cross-target parity before building any real protocol logic.

**Size**: S | **Priority**: Critical

---

## Epic 1 — Object Dictionary DSL

### US-03 — Compile-Time OD Definition
**Job trace**: J1 | **Requirement**: FR-01

> As a firmware engineer,
> I want to define my CANopen Object Dictionary as a `constexpr` C++20 struct with typed entries (index, subindex, data type, access type),
> so that my OD is validated by the compiler and lives entirely in flash with no runtime initialization cost.

**Size**: M | **Priority**: Critical

---

### US-04 — Compile-Time OD Error Messages
**Job trace**: J1 | **Requirement**: FR-01

> As a firmware engineer,
> I want OD misconfigurations (duplicate indices, wrong data types, illegal access types) to produce readable `static_assert` messages at compile time,
> so that I find OD bugs in seconds during development instead of hours of runtime debugging on hardware.

**Size**: S | **Priority**: High

---

## Epic 2 — CAN Driver Abstraction

### US-05 — MCU CanDriver Concept
**Job trace**: J1 | **Requirement**: FR-02

> As a firmware engineer,
> I want to implement a thin driver struct that satisfies the `CanDriver` C++20 concept for my MCU's CAN peripheral,
> so that I can port calippopen to a new target by implementing only the required API surface — nothing more.

**Size**: S | **Priority**: Critical

---

### US-06 — SocketCAN FD Driver
**Job trace**: J2 | **Requirement**: FR-02, FR-03

> As a Linux systems engineer,
> I want to instantiate `SocketCanFdDriver::open("can0")` and get a CAN FD-capable driver with no boilerplate,
> so that I can focus on protocol logic rather than raw socket programming.

**Size**: S | **Priority**: High

---

### US-07 — VcanDriver for CI
**Job trace**: J3 | **Requirement**: FR-02

> As any developer,
> I want a `VcanDriver` that connects to a Linux virtual CAN interface (vcan0),
> so that I can run full protocol tests in CI without physical CAN hardware.

**Size**: S | **Priority**: High

---

## Epic 3 — NMT

### US-08 — NMT State Machine (Device)
**Job trace**: J1 | **Requirement**: FR-04

> As a firmware engineer,
> I want calippopen to manage my device's NMT state machine (Initializing → Pre-Op → Operational ↔ Stopped) and respond to incoming NMT commands,
> so that I don't implement a state machine from scratch and my node is CiA 301-compliant out of the box.

**Size**: M | **Priority**: High

---

### US-09 — NMT Commander (Master)
**Job trace**: J2 | **Requirement**: FR-05

> As a Linux systems engineer building a CANopen master,
> I want to call `node.nmt_start(node_id)` and `node.nmt_reset_communication(node_id)` from my C++ code,
> so that I can orchestrate the network lifecycle from a single place without raw CAN frame construction.

**Size**: S | **Priority**: Medium

---

## Epic 4 — Heartbeat

### US-10 — Heartbeat Producer
**Job trace**: J1, J2 | **Requirement**: FR-06

> As a developer (MCU or Linux),
> I want the stack to automatically send Heartbeat frames at the interval configured in OD entry 0x1017 sub0 when the node is Operational or Pre-Operational,
> so that other nodes on the network can monitor my node's health without any application code.

**Size**: S | **Priority**: High

---

### US-11 — Heartbeat Consumer
**Job trace**: J2 | **Requirement**: FR-06

> As a Linux systems engineer building a master,
> I want to receive a notification (callback or awaitable) when a monitored node's Heartbeat is late or missing,
> so that my gateway can detect and respond to node failures in real time.

**Size**: S | **Priority**: Medium

---

## Epic 5 — SDO

### US-12 — SDO Server (Device)
**Job trace**: J1 | **Requirement**: FR-07

> As a firmware engineer,
> I want an SDO server that automatically handles upload and download requests for every entry in my OD without per-entry registration,
> so that commissioning tools (e.g., CANopen DeviceDesigner) can read and write my OD immediately after flashing.

**Size**: M | **Priority**: High

---

### US-13 — Async SDO Client (Master)
**Job trace**: J2 | **Requirement**: FR-08

> As a Linux systems engineer,
> I want to write `co_await node.sdo_upload<OD::Index::DeviceType>(node_id)` and get a typed result back,
> so that my gateway code reads like straightforward sequential logic instead of callback chains.

**Size**: M | **Priority**: High

---

### US-14 — SDO Error Propagation
**Job trace**: J2 | **Requirement**: FR-08

> As a Linux systems engineer,
> I want SDO timeout and abort conditions to propagate as typed exceptions (`SdoTimeoutError`, `SdoAbortError`) with the CiA abort code and a human-readable description,
> so that I can handle errors precisely without interpreting raw abort codes from a table.

**Size**: S | **Priority**: Medium

---

## Epic 6 — PDO

### US-15 — Compile-Time PDO Mapping
**Job trace**: J1 | **Requirement**: FR-09

> As a firmware engineer,
> I want to define TPDO and RPDO mappings as part of my OD `constexpr` definition,
> so that the compiler validates PDO consistency (mapped entries exist, sizes match, access types correct) before I flash the device.

**Size**: M | **Priority**: High

---

### US-16 — Typed RPDO Subscription
**Job trace**: J2 | **Requirement**: FR-09

> As a Linux systems engineer,
> I want to subscribe to RPDO data with `node.on_rpdo<OD::Index::StatusWord>(node_id, callback)` and receive a `uint16_t` directly,
> so that I never manually extract bytes from a raw CAN frame payload again.

**Size**: S | **Priority**: High

---

## Epic 7 — CAN FD

### US-17 — Transparent CAN FD
**Job trace**: J1, J2 | **Requirement**: FR-03

> As a developer (MCU or Linux),
> I want to configure my device's data rate and payload size once, and have the stack transparently handle FD frames (up to 64 bytes, BRS flag) in all protocol layers,
> so that I can use CAN FD without a special FD code path in my application.

**Size**: M | **Priority**: Critical (core design constraint from day one)

---

## Epic 8 — CI and Testing

### US-18 — Walking Skeleton CI Check
**Job trace**: J3 | **Requirement**: NFR-06

> As a developer,
> I want a single `cmake --build . --target ci` that runs the Linux smoke test (Heartbeat on vcan) and cross-compiles the MCU target,
> so that every commit validates cross-target parity automatically.

**Size**: S | **Priority**: High

---

### US-19 — Full Integration Test Suite on vcan
**Job trace**: J2, J3 | **Requirement**: NFR-06

> As a Linux systems engineer,
> I want a comprehensive integration test suite that runs calippopen master and slave in-process over vcan0,
> so that all SDO, PDO, NMT, and Heartbeat behaviors are covered in CI without physical hardware.

**Size**: L | **Priority**: High

---

## Story Map Summary

| Story | Epic | Job | Size | Priority |
|-------|------|-----|------|----------|
| US-01 CMake bootstrap | 0 — Skeleton | J3 | S | Critical |
| US-02 Cross-target parity proof | 0 — Skeleton | J3 | S | Critical |
| US-03 Compile-time OD | 1 — OD | J1 | M | Critical |
| US-04 OD error messages | 1 — OD | J1 | S | High |
| US-05 MCU CanDriver concept | 2 — Driver | J1 | S | Critical |
| US-06 SocketCAN FD driver | 2 — Driver | J2 | S | High |
| US-07 VcanDriver for CI | 2 — Driver | J3 | S | High |
| US-08 NMT state machine | 3 — NMT | J1 | M | High |
| US-09 NMT commander | 3 — NMT | J2 | S | Medium |
| US-10 Heartbeat producer | 4 — HB | J1, J2 | S | High |
| US-11 Heartbeat consumer | 4 — HB | J2 | S | Medium |
| US-12 SDO server | 5 — SDO | J1 | M | High |
| US-13 Async SDO client | 5 — SDO | J2 | M | High |
| US-14 SDO error propagation | 5 — SDO | J2 | S | Medium |
| US-15 Compile-time PDO mapping | 6 — PDO | J1 | M | High |
| US-16 Typed RPDO subscription | 6 — PDO | J2 | S | High |
| US-17 Transparent CAN FD | 7 — FD | J1, J2 | M | Critical |
| US-18 Walking Skeleton CI | 8 — CI | J3 | S | High |
| US-19 Integration test suite | 8 — CI | J2, J3 | L | High |
