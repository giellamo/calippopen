# ADR-005: Header-Only vs. Compiled Split

**Status**: Accepted
**Date**: 2026-03-01
**Deciders**: Morgan (solution architect), project owner
**References**: FR-12, NFR-03, NFR-07, J1, J2, J3

---

## Context

calippopen must decide how to distribute its implementation: as header-only template code, as compiled `.cpp` units, or as a hybrid. This affects:

- **Build integration**: FetchContent users get either template instantiation in their binary, or a pre-compiled calippopen library
- **Freestanding compliance**: Compiled units must specify which toolchain they compile with; headers are compiled by the user's toolchain
- **MCU compatibility**: arm-none-eabi compiled units would need to be pre-compiled for every supported MCU target — impractical. Headers let the MCU toolchain compile with appropriate flags.
- **Template visibility**: C++ templates must be defined in headers (or explicit instantiations provided). Protocol logic using `OdMap<...>` is necessarily templated on the user's OD type — it cannot be pre-compiled without knowing the OD.

---

## Decision

**Split: header-only for `calippopen::core`, compiled units for platform-specific `calippopen::linux` code.**

### calippopen::core — Header-Only

All of calippopen::core is header-only. This is architecturally required, not merely convenient:

- Protocol functions are templates on `OD` and `Driver` — they cannot be compiled without knowing the user's concrete OD and driver types
- Freestanding MCU toolchain must compile these headers with its own flags (`-ffreestanding`, `-fno-exceptions`) — pre-compilation by a hosted toolchain would produce incompatible object files
- Header-only means FetchContent integration is zero-link-step for MCU users: include the headers, the compiler does the rest

The `calippopen::core` CMake target is an `INTERFACE` library with no compiled sources.

### calippopen::linux — Compiled Units for Non-Templated Platform Code

Components in calippopen::linux that are not templated on user types are compiled as `.cpp` units:

| Component | Compiled unit | Reason |
|-----------|--------------|--------|
| `SocketCanFdDriver` | `src/linux/socketcan_fd.cpp` | SocketCAN syscalls; not templated on OD type; same implementation for all users |
| Core of `AsyncNode` | `src/linux/async_node.cpp` | Non-templated receive loop boilerplate |
| `NmtCommander` | `src/linux/nmt_commander.cpp` | Non-templated NMT command encoding |

The template-on-OD parts of AsyncNode (typed RPDO subscription, SDO client awaitable instantiation) remain in headers. The non-templated infrastructure goes in `.cpp`.

This split reduces the amount of code recompiled for every user build while keeping template instantiation where it is required.

---

## Rationale

### Why Not Fully Compiled for Core

A fully compiled calippopen::core library would require:
1. Explicit instantiations of every template combination the user might use (impossible — the OD type is user-defined)
2. Or: a runtime type-erased API that discards the typed SDO and typed RPDO benefits (defeats J2)
3. Or: separate pre-compiled binaries per toolchain per MCU target (impractical for a general-purpose library)

None of these paths is compatible with the typed-OD architecture (ADR-002) and the freestanding requirement (ADR-003).

### Why Not Fully Header-Only for Linux

SocketCanFdDriver's implementation includes `<linux/can.h>`, `<sys/socket.h>`, and system call wrappers. These are stable, non-templated, and always identical for all calippopen::linux users. Compiling them once (rather than in every user's build) reduces build time for Linux users with large codebases. The implementation is also testable as a compiled unit via the cmake `linux_test` target.

### Why INTERFACE CMake Target for Core

The `INTERFACE` library target is the correct CMake mechanism for header-only libraries. It propagates include directories and compile options to consumers without producing a `.a` or `.so` file. FetchContent + INTERFACE means calippopen::core adds zero link-time overhead to MCU builds.

---

## Consequences

**Positive**:
- MCU users: zero binary compatibility concerns — headers compiled by their own arm-none-eabi toolchain with their own flags
- Linux users: SocketCAN driver compiled once, linked into linux_test and integration_test
- Template instantiation happens exactly once per user binary (ODR-safe with C++20 modules or traditional headers + one-definition-rule compliance)
- No pre-built binary distribution required; FetchContent sources are sufficient

**Negative**:
- calippopen::core headers are compiled as part of every user's build — large OD type or many template instantiations may slow user builds (mitigated by: typical OD < 100 entries; MCU builds already slow due to cross-compilation)
- Changes to core headers require recompilation of all consuming targets (standard for header-only libraries)
- Debugging compiled calippopen::linux units requires debug symbols to be available (standard practice: build with `-g` in Debug mode)

---

## Alternatives Considered

### Alternative 1: Fully header-only (core + linux)
- What: All of calippopen (including SocketCanFdDriver, AsyncNode) delivered as headers
- Expected impact: Maximum simplicity for distribution; single include path
- Why insufficient: SocketCanFdDriver's implementation of SocketCAN syscalls belongs in a `.cpp` file — recompiling it for every user build adds unnecessary work. It also risks ODR violations if multiple translation units include the implementation without include guards (solvable but awkward). Correct practice for non-templated implementation is `.cpp`.

### Alternative 2: Fully compiled library (core + linux)
- What: calippopen ships pre-compiled static or shared libraries
- Expected impact: Fastest user builds; no template recompilation
- Why insufficient: Requires pre-compilation for every MCU target triplet and toolchain version (arm-none-eabi-g++ 12, 13, 14; IAR; RISC-V gcc...). Impractical. More importantly, the OD DSL requires template instantiation with the user's OD type — this cannot be pre-compiled. A pre-compiled library would require a type-erased runtime OD API, which contradicts ADR-002.

### Alternative 3: C++20 modules
- What: Replace headers with module units; use BMI (Binary Module Interface) for distribution
- Expected impact: Faster recompilation; better symbol isolation; cleaner include semantics
- Why insufficient: arm-none-eabi-g++ 12 module support is incomplete and not production-ready as of 2026. Module build system integration in CMake 3.28 requires careful handling. This is the correct long-term direction for calippopen v2, but premature for v1 given MCU toolchain module support gaps. The header-only design is modular-friendly: headers can be migrated to module interfaces in a future release.
