# Technology Stack — calippopen

**Epic**: calippopen — CANopen FD stack in modern C++20
**Wave**: DESIGN
**Date**: 2026-03-01

---

## 1. Language: C++20

**Standard**: ISO/IEC 14882:2020 (`-std=c++20`)
**License**: N/A (language standard)

### C++20 Feature Usage

| Feature | Used For | Notes |
|---------|----------|-------|
| **Concepts** (`<concepts>`) | `CanDriver`, `Executor` ports | Checked at template instantiation; named errors replace SFINAE noise |
| **`std::expected<T,E>`** | Driver return types; SDO results | Replaces error-code + out-param patterns; freestanding-safe in GCC 12+ |
| **`std::span<const uint8_t>`** | PDO payload view over CAN FD data | Zero-copy, bounds-checked view; freestanding-safe |
| **`std::optional<T>`** | Optional OD values, receive results | Freestanding-safe; no heap |
| **`constexpr` / `consteval`** | OD entry validation, frame constants | OD entries in `.rodata`; duplicate/type checks at compile time |
| **Template parameter packs** | `OdMap<Entry1, Entry2, ...>` | Type-level OD encoding; enables typed SDO without reflection |
| **`static_assert` + `requires`** | OD constraint messages | Human-readable compile errors for OD violations |
| **Coroutines** (`co_await`) | SDO client awaitables (Linux only) | Stays in `calippopen::linux`; never in freestanding core |
| **`std::array<T,N>`** | `CanFdFrame` payload (64 bytes fixed) | Zero-heap fixed-size container; freestanding-safe |
| **`if constexpr`** | Expedited vs. segmented SDO dispatch | Compile-time branching without virtual dispatch |
| **Abbreviated function templates** | Protocol transform signatures | Cleaner than `template <typename T>` for short transforms |
| **`[[nodiscard]]`** | `send()`, `receive()`, `open()` | Enforces error checking at call sites |

### Features Explicitly Avoided in calippopen::core

| Feature | Reason |
|---------|--------|
| Exceptions | MCU freestanding targets typically disable exceptions (`-fno-exceptions`). Core must work without. |
| RTTI / `typeid` / `dynamic_cast` | Incompatible with `-fno-rtti` (common on MCU). No virtual dispatch in core. |
| `std::thread`, `std::mutex` | Hosted-only; not freestanding. Threading belongs in Linux adapter layer. |
| `std::vector`, `std::string`, `std::map` | Heap-allocating. Replaced by `std::array`, `std::span`, template parameter packs. |
| `<iostream>`, `<fstream>` | Hosted-only. Never in shared headers. |
| Virtual dispatch / vtables | Incompatible with zero-overhead, freestanding, and FP-style paradigm. |

---

## 2. Compilers and Toolchains

### 2.1 Linux / Desktop

| Compiler | Minimum version | Flags |
|----------|----------------|-------|
| GCC (g++) | 12.0 | `-std=c++20 -Wall -Wextra -Werror -O2` |
| Clang | 14.0 | `-std=c++20 -Wall -Wextra -Werror -O2` |

Notes:
- GCC 12 is the first version with complete C++20 including `std::expected` (via `<expected>`)
- Clang 14 has full concepts and coroutine support
- Both used in CI to catch compiler-specific regressions

### 2.2 MCU / Embedded

| Compiler | Minimum version | Additional flags |
|----------|----------------|-----------------|
| arm-none-eabi-g++ | 12.0 | `-std=c++20 -ffreestanding -fno-exceptions -fno-rtti -Wall -Wextra -Werror` |
| IAR Embedded Workbench | 9.40 (C++20 mode) | Equivalent freestanding flags |

Notes:
- arm-none-eabi-g++ 12 ships `std::expected` in the freestanding subset (libstdc++ headers usable without full hosted runtime when included carefully)
- `-ffreestanding` does not automatically remove all hosted headers; the allowlist in ADR-003 and the `-ffreestanding` flag together enforce the boundary
- `-fno-exceptions` required: SDO errors returned as `std::expected`, not thrown

### 2.3 Compiler Feature Matrix

| Feature | GCC 12 | Clang 14 | arm-none-eabi-g++ 12 |
|---------|:---:|:---:|:---:|
| Concepts | Yes | Yes | Yes |
| `std::expected` | Yes | Yes | Yes (freestanding-safe headers) |
| `std::span` | Yes | Yes | Yes |
| `std::optional` | Yes | Yes | Yes |
| Coroutines | Yes | Yes | N/A (linux-only) |
| `consteval` | Yes | Yes | Yes |

---

## 3. Build System: CMake

**Version**: 3.28+ (minimum)
**License**: BSD 3-Clause (OSS)
**Rationale**: Industry standard for C++ embedded and Linux projects. FetchContent is CMake 3.28+ for proper dependency isolation. No alternatives evaluated — CMake is the de facto standard for this domain.

### 3.1 CMake Target Structure

```
calippopen (root CMakeLists.txt)
├── calippopen::core          INTERFACE library (header-only)
│   ├── include/calippopen/   All freestanding-safe headers
│   ├── -std=c++20            Propagated compile option
│   └── (no runtime deps)
│
├── calippopen::linux         INTERFACE library (header-only + compiled units)
│   ├── include/calippopen/linux/
│   ├── src/linux/            SocketCanFdDriver.cpp, AsyncNode.cpp
│   ├── Links: calippopen::core
│   └── (Linux syscalls via system headers)
│
├── calippopen::vcan          INTERFACE library (header-only)
│   ├── include/calippopen/vcan/
│   ├── Links: calippopen::linux
│   └── (test/CI only — depends on vcan kernel module)
│
└── calippopen::drivers       INTERFACE library (convenience)
    └── Links: calippopen::linux, calippopen::vcan
```

### 3.2 FetchContent Integration (User Side)

```cmake
# Minimum version in user's CMakeLists.txt
cmake_minimum_required(VERSION 3.28)

include(FetchContent)
FetchContent_Declare(
    calippopen
    GIT_REPOSITORY https://github.com/user/calippopen.git
    GIT_TAG        v0.1.0
)
FetchContent_MakeAvailable(calippopen)

# MCU target
target_link_libraries(my_mcu_firmware PRIVATE calippopen::core)

# Linux target
target_link_libraries(my_linux_node PRIVATE calippopen::linux)

# Test/CI target
target_link_libraries(my_integration_test PRIVATE calippopen::vcan)
```

### 3.3 Provided Toolchain Files

**`cmake/toolchain-linux.cmake`**:
- Targets g++/clang with `-std=c++20`, hosted stdlib
- Enables AddressSanitizer, ThreadSanitizer for test builds

**`cmake/toolchain-arm-none-eabi.cmake`**:
- Sets `CMAKE_SYSTEM_NAME Generic` (freestanding)
- Compiler: `arm-none-eabi-g++`
- Required flags: `-std=c++20 -ffreestanding -fno-exceptions -fno-rtti`
- Linker: `arm-none-eabi-ld` or `arm-none-eabi-g++` with `-nostartfiles`
- Post-build: custom target runs `arm-none-eabi-nm` on ELF and greps for `malloc`/`sbrk`

### 3.4 CI CMake Targets

| Target | What it does |
|--------|-------------|
| `cmake --build . --target linux_test` | Builds + runs Heartbeat smoke test on vcan0 |
| `cmake --build . --target mcu` | Cross-compiles MCU ELF, runs linker map heap check |
| `cmake --build . --target linux_integration_test` | Full NMT, SDO, PDO test suite on vcan0 |
| `cmake --build . --target ci` | Sequentially runs linux_test + mcu + integration_test |

---

## 4. Test Infrastructure

### 4.1 Unit Testing: Catch2 v3

**License**: BSL-1.0 (OSS, permissive)
**URL**: https://github.com/catchorg/Catch2
**Integration**: FetchContent

Rationale: header-friendly, no heap required for basic test cases, excellent C++20 support, no macro bloat for simple assertions. Alternatives considered: GoogleTest (heavier, harder to integrate as FetchContent), doctest (viable but smaller community).

### 4.2 Integration Testing: vcan + candump

**vcan**: Linux kernel virtual CAN module. Zero additional dependencies. Used in CI to run full protocol flows without physical CAN hardware.

**can-utils** (`candump`, `cansend`): OSS, GPL-2.0. Used for frame inspection in smoke tests.

### 4.3 Static Analysis

| Tool | Purpose |
|------|---------|
| `clang-tidy` | C++20 best practices, performance, modernize checks |
| `cppcheck` | Complementary static analysis (GPL-3.0) |
| `-fsanitize=address,undefined` | Runtime correctness on Linux test builds |
| `-fsanitize=thread` | Thread safety on Linux async tests |

---

## 5. No External Runtime Dependencies

`calippopen::core` has zero runtime dependencies. The full dependency graph:

| Layer | Runtime deps |
|-------|-------------|
| calippopen::core | None (freestanding C++20 standard library only) |
| calippopen::linux | Linux syscalls (`<linux/can.h>`, `<sys/socket.h>`) |
| calippopen::vcan | Linux kernel vcan module (runtime, not link-time) |

All external test tooling (Catch2, can-utils) is development/CI only — not shipped to library consumers.

---

## 6. License Strategy

calippopen itself: MIT License (to be declared in `LICENSE`).

| Dependency | License | Usage |
|-----------|---------|-------|
| C++20 standard library | (compiler license) | Core + Linux |
| Catch2 v3 | BSL-1.0 | Test only |
| can-utils | GPL-2.0 | Test only (not linked) |
| vcan kernel module | GPL-2.0 | Test only (kernel module, not linked) |
| CMake | BSD 3-Clause | Build tool |

No GPL or LGPL code is linked into the library or any user binary. Test tools (can-utils) are invoked as external processes, not linked.
