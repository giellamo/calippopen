# Data Models — calippopen

**Epic**: calippopen — CANopen FD stack in modern C++20
**Wave**: DESIGN
**Date**: 2026-03-01

All types below reside in `calippopen::core` unless noted. No implementation code — this document defines WHAT the types are (their shape and semantics), not HOW they are implemented.

---

## 1. Core Frame Type

### 1.1 CanFdFrame

The fundamental unit of communication. Shared by all protocol layers and both targets.

**File**: `include/calippopen/can_fd_frame.hpp`
**Freestanding**: Yes

| Field | Type | Semantics |
|-------|------|-----------|
| `id` | `uint32_t` | 11-bit or 29-bit CAN identifier (COB-ID). Bit 31 = extended frame flag. |
| `dlc` | `uint8_t` | Data Length Code. Classical CAN: 0–8. CAN FD: 0–15 (encoding per ISO 11898-1 table). |
| `brs` | `bool` | Bit Rate Switch. True = data phase uses faster bit rate (CAN FD only). |
| `esi` | `bool` | Error State Indicator (CAN FD only). |
| `payload` | `std::array<uint8_t, 64>` | Up to 64 bytes of frame data. For DLC ≤ 8 only bytes 0..DLC-1 are valid. |

**Invariant**: `dlc` value maps to actual byte count per ISO 11898-1 Table 1 (DLC 9→12, 10→16, 11→20, 12→24, 13→32, 14→48, 15→64). A helper function `dlc_to_bytes(uint8_t dlc) -> uint8_t` provides this mapping.

---

## 2. Object Dictionary DSL Types

### 2.1 Access Enum

**File**: `include/calippopen/od/dsl.hpp`

| Value | Semantics |
|-------|-----------|
| `Access::ReadOnly` | SDO upload allowed; SDO download rejected with abort 0x06010002 |
| `Access::WriteOnly` | SDO download allowed; SDO upload rejected |
| `Access::ReadWrite` | Both allowed; TPDO mapping requires ReadOnly or ReadWrite |
| `Access::ReadWriteOnInit` | Writable only before NMT Operational state |

### 2.2 OdEntry<Index, SubIndex, Type, Access, Default>

A type-level representation of a single Object Dictionary entry. Not a runtime object — it is a type. All information encoded as template parameters.

**Template parameters**:

| Parameter | Kind | Semantics |
|-----------|------|-----------|
| `Index` | `uint16_t` (NTTP) | CANopen OD index, e.g. `0x1017` |
| `SubIndex` | `uint8_t` (NTTP) | CANopen subindex, e.g. `0x00` |
| `Type` | typename | C++ type of the entry value, e.g. `uint16_t`, `uint32_t` |
| `Access` | `Access` enum (NTTP) | Access policy (ReadOnly, ReadWrite, etc.) |
| `Default` | NTTP (value of Type) | Default value, placed in `.rodata` on MCU |

**Example OD entries** (semantic representation, not code):
- `OdEntry<0x1000, 0, uint32_t, ReadOnly, 0x00020192>` — Device Type
- `OdEntry<0x1017, 0, uint16_t, ReadWrite, 1000>` — Heartbeat Producer Time (ms)
- `OdEntry<0x1018, 0, uint8_t, ReadOnly, 4>` — Identity Object, highest subindex

### 2.3 OdMap<Entries...>

A type-level ordered map from (Index, SubIndex) pairs to `OdEntry` types. Expressed as a template parameter pack.

**Properties enforced at compile time**:
- No two entries may share the same (Index, SubIndex) pair → `static_assert` with message `"duplicate OD entry at index 0xXXXX subXX"`
- Entries are traversed in declaration order for SDO server dispatch
- `OdMap::get<Index, SubIndex>()` resolves to the correct `OdEntry` type at compile time
- `OdMap::has<Index, SubIndex>()` is a `constexpr bool` for conditional logic without branching

**Writable storage**: For each entry with `Access::ReadWrite` or `Access::WriteOnly`, `OdMap` (or the `Node` that owns it) provides a single value-typed storage slot. On MCU, this storage is in `.bss`/`.data` (RAM), sized exactly to the entry's `Type`. No runtime map or hash table.

### 2.4 Standard OD Indices (v1 scope)

| Index | SubIndex | Type | Access | Description |
|-------|----------|------|--------|-------------|
| 0x1000 | 0x00 | uint32_t | ReadOnly | Device Type |
| 0x1001 | 0x00 | uint8_t | ReadOnly | Error Register |
| 0x1017 | 0x00 | uint16_t | ReadWrite | Heartbeat Producer Time (ms) |
| 0x1018 | 0x00 | uint8_t | ReadOnly | Identity: highest subindex |
| 0x1018 | 0x01 | uint32_t | ReadOnly | Identity: Vendor ID |
| 0x1018 | 0x02 | uint32_t | ReadOnly | Identity: Product Code |
| 0x1018 | 0x03 | uint32_t | ReadOnly | Identity: Revision Number |
| 0x1400+ | various | uint32_t/uint8_t | ReadWrite | RPDO Communication Parameters |
| 0x1600+ | various | uint32_t/uint8_t | ReadWrite | RPDO Mapping Parameters |
| 0x1800+ | various | uint32_t/uint8_t | ReadWrite | TPDO Communication Parameters |
| 0x1A00+ | various | uint32_t/uint8_t | ReadWrite | TPDO Mapping Parameters |
| 0x6000+ | — | application-defined | varies | Application-specific I/O entries |

---

## 3. NMT State Machine Types

**File**: `include/calippopen/protocol/nmt.hpp`

### 3.1 NmtState

| Value | Code (wire) | Semantics |
|-------|------------|-----------|
| `Initializing` | — | Internal only; not transmitted on bus |
| `PreOperational` | 0x7F | Boot-Up frame sent on entry; SDO server active; PDO inactive |
| `Operational` | 0x05 | All services active |
| `Stopped` | 0x04 | Only NMT and Heartbeat active |

### 3.2 NmtCommand (received from bus)

| Value | Code (wire) | Semantics |
|-------|------------|-----------|
| `StartNode` | 0x01 | Transition to Operational |
| `StopNode` | 0x02 | Transition to Stopped |
| `EnterPreOperational` | 0x80 | Transition to PreOperational |
| `ResetApplication` | 0x81 | Full reset |
| `ResetCommunication` | 0x82 | Comm reset (new Boot-Up, back to PreOperational) |

### 3.3 NmtTransition (pure transform output)

Output of `nmt::process(NmtState, NmtCommand)`. A value type containing:
- `new_state: NmtState`
- `effects: std::array<NmtEffect, MaxEffects>` with `effect_count: uint8_t`

`NmtEffect` is a discriminated union (variant-like, but allocation-free) encoding:
- `SendBootUp` — instruct Node to transmit Boot-Up frame
- `NoOp` — no side effect

---

## 4. SDO Types

**File**: `include/calippopen/protocol/sdo.hpp`

### 4.1 SdoRequest (decoded download request)

Result of `sdo::decode_download_request(CanFdFrame) -> std::expected<SdoRequest, SdoDecodeError>`.

| Field | Type | Semantics |
|-------|------|-----------|
| `index` | `uint16_t` | OD index targeted |
| `subindex` | `uint8_t` | OD subindex targeted |
| `data` | `std::array<uint8_t, 4>` | Expedited payload (≤ 4 bytes) |
| `byte_count` | `uint8_t` | Valid bytes in `data` |
| `transfer_type` | `SdoTransferType` | Expedited or Segmented |

### 4.2 SdoAbortCode

A `uint32_t` strongly typed as `enum class SdoAbortCode : uint32_t`. Values per CiA 301 Table 23.

Key values:

| Code | Semantics |
|------|-----------|
| `0x05040000` | SDO protocol timed out |
| `0x06010001` | Attempt to read a write-only object |
| `0x06010002` | Attempt to write to a read-only object |
| `0x06020000` | Object does not exist in OD |
| `0x06040041` | Object cannot be mapped to PDO |
| `0x06090011` | Subindex does not exist |
| `0x06090030` | Value range exceeded |
| `0x08000000` | General error |

`sdo::abort_description(SdoAbortCode) -> std::string_view` maps each code to a human-readable string (string literals, no heap).

### 4.3 SdoDecodeError

`enum class SdoDecodeError : uint8_t`:
- `UnknownCommandSpecifier`
- `FrameTooShort`
- `InvalidTransferType`

---

## 5. PDO Types

**File**: `include/calippopen/protocol/pdo.hpp`

### 5.1 PdoMapping<OdIndex, OdSubIndex, BitOffset, BitLength>

Type-level description of a single mapped variable within a PDO. Validated at compile time:
- OD entry at (OdIndex, OdSubIndex) must exist in OD
- For TPDO: OD entry must have Access::ReadOnly or ReadWrite
- For RPDO: OD entry must have Access::WriteOnly or ReadWrite
- `BitOffset + BitLength <= 512` (64 bytes × 8 bits)

### 5.2 TpdoConfig<COB-ID, TransmissionType, Mappings...>

Type-level TPDO descriptor. `Mappings...` is a parameter pack of `PdoMapping` types.

### 5.3 RpdoConfig<COB-ID, Mappings...>

Type-level RPDO descriptor analogous to TpdoConfig.

### 5.4 PDO Snapshot

An `OdSnapshot` is a value-typed copy of the current values of all OD entries referenced by a TPDO, captured atomically (in the context of the protocol tick). This avoids reading live OD storage in the middle of frame construction.

---

## 6. Heartbeat Types

**File**: `include/calippopen/protocol/heartbeat.hpp`

### 6.1 HeartbeatFrame

Produced by `heartbeat::make_heartbeat_frame(NodeId, NmtState) -> CanFdFrame`.

Wire format:
- COB-ID: `0x700 + NodeId`
- DLC: 1
- Payload byte 0: NMT state code (0x7F PreOp, 0x05 Operational, 0x04 Stopped)
- BRS: false (Heartbeat is classical CAN compatible)

---

## 7. Error Types

### 7.1 DriverError

`enum class DriverError : uint8_t`:
- `InterfaceNotFound`
- `PermissionDenied`
- `FdNotSupported` — interface does not support CAN FD
- `SendFailed`
- `ReceiveFailed`
- `NotOpen`

### 7.2 SdoTimeoutError (Linux layer only)

Type in `calippopen::linux`. Contains:
- `node_id: uint8_t`
- `index: uint16_t`
- `subindex: uint8_t`
- `timeout_ms: uint32_t`

### 7.3 SdoAbortError (Linux layer only)

Type in `calippopen::linux`. Contains:
- `node_id: uint8_t`
- `index: uint16_t`
- `subindex: uint8_t`
- `abort_code: SdoAbortCode`
- `message() -> std::string_view` (delegates to `sdo::abort_description`)

---

## 8. Node State (Composition Root)

**File**: `include/calippopen/node.hpp`

`Node<OD, Driver>` is the composition root. Its internal state (held as value types, no heap):

| State field | Type | Semantics |
|------------|------|-----------|
| NMT state | `NmtState` | Current NMT state machine value |
| Node-ID | `uint8_t` | Configured at construction time |
| OD writable storage | `OdStorage<OD>` | Statically-sized tuple of writable OD entry values |
| Driver instance | `Driver` (by value or reference) | User-provided, injected at construction |
| Heartbeat timer state | `uint32_t` | Tick counter for heartbeat scheduling |
| PDO timer state | `uint32_t` | Tick counter for TPDO scheduling |

`OdStorage<OD>` is a compile-time-sized aggregate derived from the parameter pack of writable entries in `OD`. Size = sum of `sizeof(Type)` for all ReadWrite/WriteOnly entries. No dynamic sizing.
