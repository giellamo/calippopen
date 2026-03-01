# ADR-003: Freestanding Standard Library Header Allowlist

**Status**: Accepted
**Date**: 2026-03-01
**Deciders**: Morgan (solution architect), project owner
**References**: FR-11, NFR-01, NFR-02, NFR-03, J1, J3

---

## Context

calippopen::core shared headers must compile on both:
- Linux: g++ 12+ / clang 14+, hosted C++ standard library
- MCU: arm-none-eabi-g++ 12+, freestanding C++20 (`-ffreestanding`, `-fno-exceptions`, `-fno-rtti`)

The C++20 standard distinguishes between freestanding and hosted implementations. The freestanding subset (C++20 [compliance] section 16.4.2.4) is a formally defined set of headers that must be available in freestanding implementations. However, the reality is compiler-specific: arm-none-eabi-g++ 12 provides access to more headers than the formal freestanding minimum by including libstdc++ headers that do not require the C runtime.

This ADR establishes the verified allowlist of standard library headers that calippopen::core may include, confirmed to compile on arm-none-eabi-g++ 12+ with `-ffreestanding -fno-exceptions -fno-rtti`.

---

## Decision

The following headers are **permitted** in calippopen::core (shared, freestanding-safe):

### Verified Permitted Headers

| Header | C++20 Freestanding Status | Use in calippopen |
|--------|--------------------------|-------------------|
| `<cstdint>` | Formally freestanding | `uint8_t`, `uint16_t`, `uint32_t`, `uint64_t`, fixed-width types |
| `<cstddef>` | Formally freestanding | `std::size_t`, `std::byte`, `nullptr_t` |
| `<type_traits>` | Formally freestanding (partial in C++17, full in C++20) | Template constraints: `std::is_same_v`, `std::is_integral_v`, etc. |
| `<concepts>` | Formally freestanding (C++20) | `std::same_as`, `std::integral`, `std::invocable` — used in CanDriver, Executor concepts |
| `<array>` | Formally freestanding (C++20) | `std::array<uint8_t, 64>` for CanFdFrame payload; OD storage |
| `<span>` | Formally freestanding (C++20) | Read-only views over frame payloads in PDO engine |
| `<optional>` | Freestanding in C++23; on GCC 12 arm-none-eabi: usable with care | `std::optional<CanFdFrame>` for nullable receive results |
| `<expected>` | Freestanding in C++23; GCC 12 libstdc++ ships it freestanding-compatible | `std::expected<T, DriverError>` for error propagation |
| `<utility>` | Formally freestanding | `std::move`, `std::forward`, `std::pair` (pair avoided in favor of struct) |
| `<limits>` | Formally freestanding | `std::numeric_limits<uint16_t>::max()` for validation |
| `<compare>` | Formally freestanding (C++20) | Three-way comparison for OD entry ordering |
| `<cstring>` | Formally freestanding | `std::memcpy`, `std::memset` for frame payload manipulation |
| `<climits>` | Formally freestanding | `UINT8_MAX`, etc. |
| `<bit>` | Formally freestanding (C++20) | `std::endian`, `std::bit_cast` for frame byte manipulation |

### Headers Conditionally Permitted (with verification note)

| Header | Status | Condition |
|--------|--------|-----------|
| `<iterator>` | Partially freestanding | Only iterator_traits, begin/end — not range-based algorithms |
| `<functional>` | Not formally freestanding | `std::invoke` is safe; `std::function` is heap-allocating — FORBIDDEN |
| `<tuple>` | Partially freestanding | Simple tuple use acceptable; avoid tuple_cat and complex operations |

### Headers Explicitly Forbidden in calippopen::core

| Header | Reason |
|--------|--------|
| `<iostream>` | Hosted only. I/O not available freestanding. |
| `<fstream>` | Hosted only. File I/O not available freestanding. |
| `<string>` | `std::string` heap-allocating. Forbidden by NFR-01. |
| `<vector>` | Heap-allocating. Forbidden by NFR-01. |
| `<map>`, `<unordered_map>` | Heap-allocating. Forbidden by NFR-01. |
| `<thread>` | Hosted only. Threading not available freestanding. |
| `<mutex>`, `<atomic>` | `<mutex>` hosted only. `<atomic>` partially freestanding — avoid in core. |
| `<memory>` | `std::shared_ptr`, `std::unique_ptr` usable in hosted only; heap implied. |
| `<exception>` | Hosted only. Exceptions disabled in MCU build. |
| `<stdexcept>` | Hosted only. |
| `<chrono>` | Partially freestanding on GCC 12 arm-none-eabi — AVOID in core, use in linux layer only |
| `<format>` | Hosted only (C++20). Not freestanding. |
| `<coroutine>` | Hosted only practical use. Coroutines only in calippopen::linux. |

---

## Verification Requirement

The walking skeleton (Feature 0) must confirm that `od/device_od.hpp` — which includes the core OD DSL headers — compiles successfully on arm-none-eabi-g++ 12 with the following flags:

```
-std=c++20 -ffreestanding -fno-exceptions -fno-rtti -Wall -Wextra -Werror
```

Any header added to the allowlist after the walking skeleton must be verified by adding a compilation check to the MCU CMake target. Failure must be a CI-blocking error.

---

## Notes on `<optional>` and `<expected>` on arm-none-eabi-g++ 12

GCC 12's arm-none-eabi libstdc++ ships `<optional>` and `<expected>` in a form that does not pull in hosted runtime symbols when compiled with `-ffreestanding`. Specifically:

- `std::optional<T>` for trivially-destructible `T` (e.g., `uint32_t`, `CanFdFrame`) compiles clean
- `std::expected<T, E>` for trivial `T` and `E` compiles clean
- The danger arises if `T` has a non-trivial destructor that pulls in exception handling infrastructure

calippopen::core uses `std::optional` and `std::expected` only with types that are trivially destructible or have `noexcept` destructors. This constraint is enforced by `static_assert(std::is_trivially_destructible_v<...>)` on the relevant types.

---

## Rationale

Establishing a formal allowlist eliminates ambiguity for both the crafter (what can I include in a core header?) and for future contributors. The allowlist is minimal — it includes only what calippopen actually needs, not everything that happens to compile. This conservative stance reduces the risk of accidentally pulling in hosted features on future compiler versions that may be stricter about freestanding compliance.

The mechanical enforcement — MCU CMake target compiled with `-ffreestanding` as part of every CI run — means violations are caught immediately, not during code review.

---

## Consequences

**Positive**:
- Shared headers are guaranteed to compile on both targets
- No `#ifdef` platform guards required in core headers
- Violations caught at build time, not during deployment
- Allowlist documents institutional knowledge about arm-none-eabi-g++ 12 freestanding behavior

**Negative**:
- Developers must consult allowlist before adding any standard header to core headers
- Some convenient C++ standard library facilities (`std::chrono`, `std::atomic`) are unavailable in core; workarounds required (e.g., tick-count interface for timing, `_Atomic` or volatile for MCU shared state)
- Allowlist must be re-verified when upgrading arm-none-eabi-g++ to version 13+

---

## Alternatives Considered

### Alternative 1: No formal allowlist — rely on developer discipline
- What: Developers consult C++20 standard freestanding annex and use judgment
- Expected impact: Eliminates allowlist maintenance burden
- Why insufficient: C++20 freestanding annex does not match arm-none-eabi-g++ 12 reality (the compiler provides more than the formal minimum, creating false confidence). Without a verified list, freestanding violations will be caught only when the MCU CI target is run — acceptable if CI runs on every commit, but the allowlist makes the contract explicit and searchable.

### Alternative 2: C-only shared layer with C++ wrapper per target
- What: Shared protocol logic in plain C; C++ wrapper per platform
- Expected impact: Maximum portability — C is trivially freestanding
- Why insufficient: Loses all C++20 benefits: no concepts for CanDriver, no typed OD DSL, no `std::expected`, no parameter packs for OdMap. Eliminates the primary differentiator of calippopen (J1, J3). This alternative would make calippopen equivalent to CANopenNode (C99 stack) — the exact push factor J1 users are fleeing.
