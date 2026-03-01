# ADR-004: Programming Paradigm — FP-Style Pure Core / Effect Shell

**Status**: Accepted
**Date**: 2026-03-01
**Deciders**: Morgan (solution architect), project owner
**References**: All FRs, NFR-01, NFR-03, NFR-06, J1, J2, J3

---

## Context

C++ is multi-paradigm. calippopen must choose a coherent internal design philosophy that guides how protocol components are structured, how state is managed, and how the library is tested. Two main options exist:

1. **OOP-style**: Protocol services as classes with identity, mutable state via methods, polymorphism via virtual dispatch. The "classic" C++ library design.
2. **FP-style pure-core / effect-shell**: Protocol logic as pure transformations on value types. No mutation inside protocol functions. Side effects (frame transmission, OD writes) realized only at the adapter boundary.

This decision is foundational — it shapes every protocol component and the testing strategy.

---

## Decision

**FP-style pure-core / effect-shell** for all protocol logic in calippopen::core. OOP-style class hierarchies and virtual dispatch are excluded from the core.

The pure-core / effect-shell pattern is applied as follows:

- **Pure core**: Protocol functions take state and input, return new state and a description of effects. No side effects inside the function body. No mutation of shared state.
- **Effect shell (Node<OD, Driver>)**: The `Node` composition root interprets the effects returned by pure protocol functions and realizes them: calling `Driver::send()`, updating writable OD storage, posting to the Executor.
- **State as value types**: `NmtState`, `SdoState`, `PdoState` are value types. Transitions produce new values; they do not mutate in place.
- **Concepts as ports**: `CanDriver` and `Executor` are concept-based ports (driving ports). No virtual base classes.
- **Composition over inheritance**: `Node<OD, Driver>` composes protocol functions. No class hierarchy. No base class for "Node" with virtual methods to override.

---

## Rationale

### Why FP-style Wins for This Constraint Profile

The calippopen constraint profile strongly favors FP-style over OOP:

**1. Zero allocation requirement (NFR-01)**

Virtual dispatch requires vtables. Vtables are pointers stored in object headers at runtime. More importantly, polymorphism via virtual dispatch incentivizes heap allocation (storing polymorphic objects as `Base*` to base class, requiring dynamic allocation for type erasure). FP-style with template parameters (`Node<OD, Driver>`) achieves polymorphism at zero runtime cost — the driver type is a template parameter, resolved at compile time, zero pointer indirection.

**2. Freestanding requirement (NFR-03)**

`-fno-rtti` is the standard MCU compile flag. RTTI is required for `dynamic_cast` and `typeid`. OOP hierarchies with virtual dispatch technically work without RTTI if `dynamic_cast` is not used, but the design pressure toward inheritance and polymorphism creates fragile boundaries. FP-style eliminates virtual dispatch entirely — RTTI is simply irrelevant to the core.

**3. Testability (NFR-06)**

Pure functions are trivially testable: pass state + input, assert on output. No driver stubs, no mock objects, no async machinery, no test doubles for the NMT state machine or SDO codec. This is the most significant testability advantage. An OOP NmtStateMachine object with mutable internal state requires test setup to reach the state-under-test and teardown to reset. A pure `nmt::process(NmtState, NmtCommand) -> NmtTransition` function is tested with a single call.

**4. Compile-time validation (FR-01, FR-03, FR-04)**

FP-style naturally leads to types-first design. OD entries are types. PDO mappings are types. Protocol state transitions are pure functions on type-level inputs. This enables compile-time validation (duplicate OD entries, invalid PDO mappings) that would be awkward to express in OOP style where the "object" is constructed at runtime.

**5. Zero-overhead abstraction**

Template-based polymorphism (concepts + `if constexpr`) produces the same binary as hand-written platform-specific code. A virtual dispatch call is one indirect function call per frame — on a 64-MHz MCU processing Heartbeat at 1 Hz this is negligible, but on a PDO-heavy node receiving 1000 frames/sec it adds up. The FP-style approach eliminates the indirection by resolving all dispatch at compile time.

### What "Pure" Means in This Context

"Pure" does not mean Haskell-style referential transparency enforced by the type system. It means:

- Protocol transformation functions have no side effects visible to callers outside `Node`
- State parameters are passed by value (or const reference); no global mutable state
- Functions return new state values; they do not modify their arguments
- I/O (sending frames, reading time) happens only in `Node::on_tick()` and `Node::on_frame_received()` — the effect boundary

The pure functions are `constexpr`-eligible where possible, enabling compile-time tests of protocol logic (e.g., verifying NMT state machine transition tables at compile time via static_assert).

---

## Applied to Each Protocol Component

| Component | Pure function signature (semantic) | Effects (returned, not performed) |
|-----------|-----------------------------------|----------------------------------|
| NMT SM | `process(NmtState, NmtCommand) -> NmtTransition` | SendBootUp frame |
| SDO server | `handle_download(OD, SdoRequest) -> SdoResult` | SendResponse frame, WriteOdEntry |
| SDO server | `handle_upload<T>(OD, Index, SubIndex) -> SdoUploadResult` | SendResponse frame |
| PDO engine | `map_tpdo(OdSnapshot, TpdoConfig) -> CanFdFrame` | (frame is the output, no side effect) |
| PDO engine | `unpack_rpdo<T>(CanFdFrame, RpdoConfig) -> T` | (value is the output) |
| Heartbeat | `make_heartbeat_frame(NodeId, NmtState) -> CanFdFrame` | (frame is the output) |

All effects are collected as value types and realized by `Node` (the effect shell), which calls `Driver::send()` for each frame effect, and `OdStorage::write<I,S>(value)` for each WriteOdEntry effect.

---

## Consequences

**Positive**:
- Protocol functions are trivially unit-testable as pure functions (no stubs, no mocks, no async)
- Zero virtual dispatch → zero vtable ROM overhead on MCU
- Zero heap: value-type state fits in `Node`'s stack/static storage
- Freestanding-safe: no RTTI requirements, no exception requirements in core
- Compile-time test of protocol transitions via `static_assert` and `constexpr` is natural
- Protocol logic is fully decoupled from I/O — any driver satisfying the concept works

**Negative**:
- Developers unfamiliar with FP-style may find the "pass state, return new state + effects" pattern unusual. Mitigation: architectural documentation (this ADR + component-boundaries.md) establishes the pattern explicitly.
- Effect collection (returning effect descriptors rather than performing effects) adds one indirection layer in the effect shell. This is negligible overhead but adds code that must be maintained.
- Functional decomposition does not map 1:1 to CANopen spec sections, which describe behavior in stateful, imperative terms. Translating the spec into pure transforms requires deliberate design; the crafter must understand both the pattern and the CANopen spec.

---

## Alternatives Considered

### Alternative 1: OOP-style (class hierarchy, virtual dispatch)
- What: `NmtStateMachine`, `SdoServer`, `PdoEngine` as classes with identity, mutable state, virtual method overrides for driver integration.
- Expected impact: Familiar C++ OOP pattern. Well-known to most C++ developers. Direct mapping from CANopen spec objects to C++ class objects.
- Why insufficient:
  - Virtual dispatch requires vtables → ROM overhead on MCU
  - OOP mutation-in-place pattern creates friction with freestanding / `-fno-rtti` requirements
  - Protocol classes with internal state require setup/teardown for testing (mocking, fixtures) vs. trivial pure function tests
  - `std::shared_ptr<CanDriver>` for polymorphic driver injection → heap allocation violating NFR-01
  - Template-parameter drivers (concepts) achieve the same polymorphism at zero runtime cost without virtual dispatch

### Alternative 2: C-style procedural (free functions, global state)
- What: Protocol logic as free C-style functions operating on global or static structs. Used by CANopenNode.
- Expected impact: Maximum simplicity, compatible with any C++ compiler.
- Why insufficient: Global/static mutable state is untestable in isolation, not thread-safe (J2 NFR-05), and prevents multiple simultaneous node instances on the same executable. Drops all C++20 type safety benefits. calippopen's key differentiator is C++20 ergonomics — this alternative discards that entirely.
