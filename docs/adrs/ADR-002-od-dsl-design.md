# ADR-002: Object Dictionary DSL Design

**Status**: Accepted
**Date**: 2026-03-01
**Deciders**: Morgan (solution architect), project owner
**References**: FR-01, NFR-01, NFR-03, J1, J3

---

## Context

calippopen requires a compile-time Object Dictionary (OD) definition mechanism. The OD is the heart of any CANopen node: it maps (index, subindex) pairs to typed values with access policies. Every protocol service — SDO server, PDO engine, Heartbeat — reads the OD to know what entries exist, their types, and their current values.

The requirements impose four hard constraints that make this a non-trivial design problem:

1. **Zero heap**: OD data must reside in `.rodata` (MCU flash). No runtime initialization, no dynamic allocation.
2. **Per-entry type information preserved**: SDO upload must return `uint16_t` not `void*`. Typed RPDO callbacks require type at compile time. Type erasure at the OD level defeats the primary API ergonomics goal (J2).
3. **Compile-time duplicate detection**: Two entries at the same (index, subindex) must be a compiler error, not a runtime bug.
4. **Freestanding-safe**: The OD DSL must compile on arm-none-eabi-g++ 12 with `-ffreestanding`. No hosted standard library.
5. **Single-source-of-truth**: One `od/device_od.hpp` compiles on both Linux and MCU without `#ifdef`.

The OD is provided by the user (application developer), not by calippopen. calippopen provides the DSL types; the user writes `od/device_od.hpp` using those types.

---

## Decision

**Option B: Template parameter pack of `OdEntry<Index, SubIndex, Type, Access, Default>` types, composed into `OdMap<Entries...>`.**

The Object Dictionary is encoded entirely as a C++ type. `OdMap<E1, E2, ..., En>` is a type where `E1..En` are `OdEntry` instantiations. The type carries full per-entry information — index, subindex, C++ type, access policy, default value — without type erasure, without heap, without macros.

---

## Rationale

### The Type-Level Encoding Problem

CANopen OD entries have heterogeneous types: an entry at 0x1000 is `uint32_t`, an entry at 0x1017 is `uint16_t`, an entry at 0x6000 might be `uint8_t`. A runtime representation (e.g., `struct OdEntry { uint16_t index; void* data; }` array) erases type information, forcing SDO responses and PDO unpack operations to use `memcpy` from `void*` — losing typed access and making it impossible for the compiler to validate TPDO mappings.

To preserve type information at zero runtime cost, the OD must be a **type**, not an object. Template parameter packs are the standard C++20 mechanism for this.

### Why Option B Over the Alternatives

**Option A: `constexpr struct` with `std::array` of type-erased entries**

```
// Conceptual shape — not implementation
struct OdEntryRuntime { uint16_t index; uint8_t subindex; uint8_t type_tag; ... };
constexpr std::array<OdEntryRuntime, N> od_entries = { ... };
```

What it achieves: OD in `.rodata`, compile-time duplicate detection possible (consteval loop).
What it fails: **type information is erased at the OD level**. SDO upload for index 0x1017 cannot return `uint16_t` without a runtime type tag and cast. Typed RPDO callbacks require the type at `on_rpdo<OD::Index::HeartbeatTime>()` to be resolved at compile time — impossible with a type-erased array. Fails J2 typed API requirement.

**Option B: `OdEntry<Index, SubIndex, Type, Access, Default>` parameter pack (THIS DECISION)**

```
// Conceptual shape — not implementation
using DeviceOd = OdMap<
    OdEntry<0x1000, 0, uint32_t, ReadOnly,  0x00020192>,
    OdEntry<0x1017, 0, uint16_t, ReadWrite, 1000>,
    OdEntry<0x1018, 0, uint8_t,  ReadOnly,  4>
>;
```

What it achieves:
- Per-entry type preserved: `OdMap::get<0x1017, 0>()` resolves statically to the `OdEntry<0x1017, 0, uint16_t, ...>` type. SDO upload can return `uint16_t` without cast.
- Duplicate detection: A `requires` clause or `static_assert` in `OdMap` checks uniqueness of (index, subindex) pairs across the pack at compile time.
- Default values in `.rodata`: `Default` is a non-type template parameter; its value lives in the type, materialized to flash when the type is instantiated.
- Writable storage: `OdMap` can derive a `Storage` type that is a tuple/aggregate of `Type` for each `ReadWrite`/`WriteOnly` entry. This storage is `sizeof(uint16_t) + sizeof(uint8_t) + ...` with no runtime map overhead.
- Zero heap, freestanding-safe: template metaprogramming only; no hosted headers required.
- Typed RPDO: `node.on_rpdo<OD::Index::StatusWord>()` can resolve the `Type` of the entry at instantiation time and enforce callback signature compatibility.

**Option C: `consteval` factory functions building a type-erased OD at compile time**

Combines consteval computation with a runtime-layout OD table (similar to Option A but computed at compile time). Achieves `.rodata` placement and compile-time validation, but still erases type information in the output table. SDO upload and typed RPDO require either a type tag + switch, or a separate type registry. More complex to implement than B, does not add capability over B for the typed-access requirement.

**Option D: Macro DSL (Zephyr DTS / CANopenNode-style)**

```c
// Rejected — not C++, not idiomatic
OD_ENTRY(0x1017, 0, UINT16, RW, 1000)
```

Macros do not produce types. No compile-time type checking. No typed SDO. No C++20 concept integration. Inconsistent with project paradigm. Rejected without further analysis.

---

## OD DSL Shape (Architecture-Level, Not Implementation)

The following describes the OD DSL's semantic structure. The crafter decides internal template machinery, concept syntax, and storage layout details.

### OdEntry semantics

An `OdEntry` encodes:
- `index`: OD index (0x0001–0xFFFF)
- `subindex`: OD subindex (0x00–0xFF)
- `type`: C++ type of the stored value
- `access`: Access policy (ReadOnly, WriteOnly, ReadWrite, ReadWriteOnInit)
- `default_value`: Default value of type `type`; materializes in `.rodata`

### OdMap semantics

`OdMap<E1, E2, ..., En>` is a type-level OD. It provides:
- **Duplicate guard**: compile error if any two entries share (index, subindex)
- **Type query**: `OdMap::entry_type<Index, SubIndex>` resolves to the C++ type of that entry
- **Access query**: `OdMap::access<Index, SubIndex>` resolves to the Access enum value
- **Exists query**: `OdMap::has<Index, SubIndex>` is a `constexpr bool`
- **Storage derivation**: `OdMap::WritableStorage` is a statically-sized aggregate of one field per ReadWrite/WriteOnly entry
- **Iteration**: for SDO server dispatch, the OdMap must support compile-time fold/iteration over all entries to generate a dispatch table or equivalent

### Compile-Time Duplicate Detection

When the user declares two entries at the same (index, subindex), `OdMap` must emit a static_assert with a message identifying the conflicting index. The constraint check runs when `OdMap` is instantiated (i.e., at user's `od/device_od.hpp` include time).

The duplicate check must identify the exact index in hexadecimal. Example message:
`"calippopen: duplicate OD entry at index 0x1017 subindex 0x00"`

### Type Mismatch Detection

When the user writes to a writable OD entry with a value of the wrong type (e.g., writing a `uint32_t` to a `uint16_t` entry), the typed write accessor on `Node` must emit a static_assert identifying the expected and actual types. Example message:
`"calippopen: OD entry 0x1017/0x00 expects uint16_t, got uint32_t"`

---

## Performance Characteristics

| Characteristic | Outcome |
|---------------|---------|
| Runtime overhead | Zero — all OD structure is compile-time |
| Flash (`.rodata`) usage | Exactly `sum(sizeof(Type) for all entries)` for defaults |
| RAM usage | Exactly `sum(sizeof(Type) for all ReadWrite/WriteOnly entries)` |
| Binary size impact | Comparable to hand-written `const` arrays |
| Compile time | Increases with OD size (template expansion). Acceptable for typical OD (<100 entries). |

---

## Consequences

**Positive**:
- Full per-entry type preservation enables typed SDO and typed RPDO callbacks
- Compile-time duplicate detection prevents a class of OD configuration bugs
- Zero runtime overhead; all information resolved at compile time
- Freestanding-compatible; compiles on arm-none-eabi-g++ without modification
- OD structure is the single source of truth; no runtime twin, no EDS file required for runtime access

**Negative**:
- Compile errors for OD violations can be verbose without careful `static_assert` message design (mitigated by explicit messages)
- Compile time increases with OD size; a 200-entry OD may add seconds to cold builds (acceptable for embedded; hot rebuild is fast)
- C++20 template metaprogramming is advanced; the crafter must be comfortable with parameter packs and `requires` clauses
- OD entries are fixed at compile time; runtime addition of entries is not supported (this is a requirement, not a limitation)

---

## Alternatives Considered

### Alternative 1: constexpr struct array (Option A)
- What: `constexpr std::array` of type-erased structs with runtime type tags
- Expected impact: Achieves zero-alloc and `.rodata`. Solves ~60% of the problem.
- Why insufficient: Type erasure at OD level prevents typed SDO return and typed RPDO callbacks. SDO upload must cast from `void*` — loses compiler-enforced type safety. Typed RPDO (`on_rpdo<OD::Index::StatusWord>`) impossible without parallel type registry.

### Alternative 2: consteval factory (Option C)
- What: `consteval` function returns a type-erased OD descriptor computed at compile time
- Expected impact: Same as Option A for type erasure — achieves `.rodata`, achieves compile-time validation, but loses type information in output.
- Why insufficient: Same root problem as A: typed API for SDO and RPDO requires per-entry type at instantiation time, which a type-erased output table cannot provide. More implementation complexity than Option B for no additional capability.
